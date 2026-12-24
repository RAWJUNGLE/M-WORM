/* M-WORM compact audio engine (written from scratch; replaces the old synth/filters/lag/smp).
 *
 * Budget rules (the FM-1 has a single-precision FPU, no libm, no second core worth counting on):
 *   - per SAMPLE only add/mul/compare: no sin/exp/tan/div/sqrt, no table lookups, no lag objects;
 *   - everything else (envelopes, LFOs, p-locks, filter coefficients, pitch, FX constants) is computed once per
 *     BL-sample block and the audio path ramps linearly between block values (no zipper clicks);
 *   - oscillators are 32-bit integer phase accumulators; sine is a parabola (+1 refinement), FM is phase modulation
 *     done on the integer phase, so a carrier+modulator pair costs two parabolas;
 *   - one mono voice per track (NVOICE == NTRK), two engines: VA (sine/tri/saw/square/pulse/noise + sub) and FM;
 *   - per track: 2 oscillators, 2 TPT-SVF filters (OFF/LP/HP/BP), 5 ADSR, 4 LFO, distortion, pan, 3 sends;
 *   - shared FX: tempo delay (feedback LPF), 4-comb/2-allpass reverb, 1-voice chorus, each skipped while idle;
 *   - master: DC block + block look-ahead peak limiter (the whole block is known before it is output).
 * Public API is unchanged (worm.h), so UI / sequencer / MIDI / store are untouched. */
#include <math.h>
#include <string.h>
#include "worm.h"
#include "worm_wt.h"
#include "worm_drum.h"

#define BL 64                         /* control block, samples (1.45 ms) */
#define PI2 6.2831853f
#define LN20 2.9957323f               /* ln(20 Hz) */
#define OUTMAX 512                    /* frames of OUT24 kept (a worm_render call longer than this is clamped); аудио-блок платформы — 256 кадров */

float worm_master = 0.7f;

/* Второе ядро (CPU1): мост ставит app.c (worm_smp_init). Без него — как раньше, всё на CPU0. */
int (*worm_smp_run)(void (*fn)(uint32_t), uint32_t);
int (*worm_smp_wait)(void);
int worm_smp_on;

/* ------------------------------------------------------------------------------------------ state ---- */
typedef struct {
 uint8_t act, rel, init, rs, st[NENV];   /* rs: легато-перезапуск — огибающие на этом блоке гасим к нулю и атакуют заново */
 int gate, note, lv, trk;
 float vel, f, fcur, gl;
 uint32_t ph[4], sph, rng;               /* ph[0..1] — OSC1/OSC2, у FM — фазы операторов C, A, B1, B2 */
 float fbm[2];                        /* FM: память обратной связи (fbm[0]); fbm[1] — уровень B2 конца прошлого блока (рампы LEV B) */
 float ft[2], fl[2], fmx;                  /* FM: время ENV A / ENV B от триггера, с; fl — уровни A / B в конце прошлого блока (сглаживание скачков) */
 float env[NENV], envo[NENV];         /* envelope now / at the previous block end */
 float svf[2][2], fcl[2];             /* SVF states; smoothed ln(cutoff) */
 float rp[5], lvp[2];                 /* ramped gains (L,R,sendD,sendR,sendC); osc levels */
 float tf, ts, tgs;                   /* TRANSIENT: быстрая / медленная огибающие |x|, сглаженное усиление */
 float pwp[2];                       /* POS (PW) прошлого блока: рампа до нового значения */
 float pk[4], pf[3];                  /* pitch cache: octave offsets / detune, resulting factors */
 int16_t e[NP];                       /* snapshot of the step's effective patch (p-locks) */
 dr_t d;                              /* FM-DRUM / MD: drum hit state (worm_drum.c) */
 float dks[DR_N]; int8_t dmod;         /* ударные: сглаженные ручки движка (без ступенек при кручении), текущая модель */
 uint8_t lk[(NP + 7) / 8];            /* bit = parameter locked by the step: read from e[], the rest live from the track */
} voice_t;

/* шесть голосов заняли бы ~3.4 КБ пула; пул нужен BSP (буферы USB/BT), поэтому голоса живут в .bss
 * (tam же инициализируются worm_synth_init(): memset(V, 0, sizeof V)). */
static voice_t V[NVOICE];
static uint8_t fm_pend[NVOICE];   /* PHRT: маска сброса фаз, отложенная на блок после ретриггера (амп-огибающая к тому блоку идёт от нуля — без щелчка) */
static int16_t PP[NP];
static int age_ctr;
static float last_f[NTRK];
static int ldst[NTRK][NLFO];
static int16_t ldx[NTRK][NLFO][2];    /* дополнительные цели составного DEST (worm_dest_ext), -1 = нет */
static float lph[NTRK][NLFO], lfo_v[NTRK][NLFO], lfo_holdv[NTRK][NLFO];
static uint8_t lfo_on[NTRK][NLFO];
static float lfo_mod[NTRK][NP + NVDEST];   /* + виртуальные цели (Pitch All / Pitch A+B2) */       /* sum of LFO modulation per parameter (normalised), valid for this block */
static float chv[NTRK];               /* smoothed channel level */
/* VU экрана AMP: пик дорожки ПОСЛЕ amp (VOL/PAN), до посылов и мастера. Пишет аудио-поток, читает UI. */
static volatile float vu_env[NTRK][2], vu_hold[NTRK][2];
static uint16_t vu_hold_n[NTRK][2];
#define VU_REL 0.9945f                 /* спад уровня за блок 64 сэмпла: ~260 мс */
#define VU_HOLD_N 450                  /* ~0.65 с держим планку пика */
#define VU_HOLD_REL 0.9975f            /* потом планка плавно опускается (~0.7 с) */
static int edst[NTRK]; static float edep[NTRK];
static int ms_i16 = 1;
static int rt_hint, out_off;
static int32_t OUT24[OUTMAX * 2];
/* USB-аудио: тап для режимов TRACK 1-3 / TRACK 4-6 / FX. Индекс кадра = out_off + сэмпл, 8 int16 на кадр (BSP берёт первые 6). */
static int tap_mode, tap_base;                        /* 0 = выкл, 1 = дорожки 1-3, 2 = дорожки 4-6 (стерео-парами), 3 = FX-возвраты; tap_base = первая дорожка группы */
static WORM_POOL int16_t TAP[OUTMAX * 8];
#define TAPN 3                                        /* дорожек в одной группе тапа (USB: 3 стерео-пары = 6 каналов) */
static WORM_POOL float TL[TAPN][BL], TRK_R[TAPN][BL]; /* сухие L/R дорожек выбранной группы за блок (индекс = дорожка - tap_base) */
/* возвраты delay/reverb/chorus берём в локальные fx* и сразу кладём в TAP */

/* automation cache (value of every automated parameter at the track's current step) */
#define NPB8 ((NP + 7) / 8)
static uint8_t aut_on[NTRK], aut_has[NTRK][NPB8];
static int16_t aut_val[NTRK][NP], aut_tgt[NTRK][NP];   /* val — сглаженное значение (его читает mp), tgt — цель на текущем шаге */
static int aut_key_step[NTRK]; static int16_t aut_key_n[NTRK]; static uint32_t aut_key_gen[NTRK];

/* ------------------------------------------------------------------------------------------ helpers ---- */
static inline float fclamp(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
/* sine of pi*x for x = int32 phase / 2^31: parabola + one refinement step (|err| < 0.001) */
static inline float psin(int32_t p) {
 float x = (float)p * (1.f / 2147483648.f), y = 4.f * (x - x * fabsf(x));
 return y * (.775f + .225f * fabsf(y));
}
static float ET(int v) { float x = v * (1.f / 127.f); return .002f + 5.f * x * x * x; }
/* cheap soft clip: odd cubic, flat at +-1 (no division) */
static inline float sknee(float x) { float a = fabsf(x); if (a <= .9f) return x; float u = (a - .9f) * 10.f; if (u > 1.f) u = 1.f; a = .9f + .1f * u * (2.f - u); return x < 0.f ? -a : a; }
static inline float sclip(float x) { x = fclamp(x, -1.f, 1.f); return x * (1.5f - .5f * x * x); }
/* тап 4 TRACK / FX идёт до мастера и лимитера: дорожка выше 1.0 раньше жёстко срезалась (треск в записи); теперь плавное колено 0.8 -> 1.0 (ниже 0.8 сигнал не тронут) */
static __attribute__((noinline)) int16_t tap16(float x) { const float a = fabsf(x); if (a > .8f) { float u = (a - .8f) * (1.f / .8f); if (u > 1.f) u = 1.f; x = (x < 0.f ? -1.f : 1.f) * (.8f + .2f * u * (2.f - u)); } return (int16_t)(int)(x * 32767.f); }   /* noinline: одно тело на все вызовы (слот приложения впритык) */
float worm_lfo_value(int lfo) { int t = W.pat; if (t < 0 || t >= NTRK) t = 0; return lfo >= 0 && lfo < NLFO ? lfo_v[t][lfo] : 0.f; }
void worm_synth_set_patch(const int16_t *p) { memcpy(PP, p, sizeof PP); }
void worm_synth_i16(int on) { ms_i16 = on ? 1 : 0; }
void worm_synth_offset(int f) { out_off = f < 0 ? 0 : f; }
const int32_t *worm_synth_out24(void) { return OUT24; }
void worm_tap_mode(int m) { tap_mode = m >= 0 && m <= 3 ? m : 0; tap_base = tap_mode == 2 ? 3 : 0; }
const int16_t *worm_synth_tap(void) { return TAP; }
void worm_synth_retrig_hint(int on) { rt_hint = on; }

/* ------------------------------------------------------------------------------------------ parameters ---- */
/* value of parameter id for the voice's track: step lock (snapshot) > automation > live track value, + LFO / free ENV. */
static uint8_t mmask[NTRK][(NP + NVDEST + 7) / 8];   /* bit = parameter is modulated (LFO / free ENV / automation) on this track right now */
static float mp_slow(const voice_t *v, int t, int id, float x, int lk) {
 float m = lfo_mod[t][id];
 if (!lk && aut_on[t] && ((aut_has[t][id >> 3] >> (id & 7)) & 1)) x = (float)aut_val[t][id];
 if (id == edst[t]) m += v->env[4] * edep[t];
 if (m != 0.f) { const pinfo_t *pi = &worm_pinfo[id]; x = fclamp(x + worm_mod_span(id, m) * (float)(pi->mx - pi->mn), (float)pi->mn, (float)pi->mx); }
 return x;
}
static inline float vmod(int t, int id) {   /* виртуальная цель LFO (Pitch All / Pitch A+B2), нормированная глубина */
 return ((mmask[t][id >> 3] >> (id & 7)) & 1) ? lfo_mod[t][id] : 0.f; }
static inline float mp(const voice_t *v, const int16_t *tp, int t, int id) {
 const int lk = (v->lk[id >> 3] >> (id & 7)) & 1;
 const float x = lk ? (float)v->e[id] : (float)tp[id];
 return ((mmask[t][id >> 3] >> (id & 7)) & 1) ? mp_slow(v, t, id, x, lk) : x;
}

/* ------------------------------------------------------------------------------------------ LFO (block rate) ---- */
static float lfo_wave(int w, float p, const int16_t *tp, int i) {
 p -= (float)(int)p; if (p < 0.f) p += 1.f;
 switch (w) {
  case 0: return 1.f - 4.f * fabsf(p - .5f);                              /* TRI */
  case 1: return -psin((int32_t)((p - .5f) * 4294967296.f));                  /* SIN */
  case 2: return p < .5f ? 1.f : -1.f;                                     /* SQR */
  case 3: return 2.f * p - 1.f;                                            /* SAW */
  case 4: { uint32_t h = (uint32_t)(p * 8.f) * 2654435761u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
            return (float)(int32_t)h * (1.f / 2147483648.f); }             /* RND: 8 steps per cycle */
  case 5: return expf(-p * 6.f) * 2.f - 1.f;                               /* EXP */
  case 6: return p;                                                        /* RAMP */
  default: { float s = fclamp(tp[P_L0Q + i * 9] * (1.f / 127.f), .01f, .99f);   /* TDS: slope / smooth / shift */
            float x = p < s ? p / s : (1.f - p) / (1.f - s), sn = x * x * (3.f - 2.f * x);
            x += (sn - x) * (tp[P_L0R + i * 9] * (1.f / 127.f));
            return fclamp(x * 2.f - 1.f + (tp[P_L0T + i * 9] - 64) * (1.f / 64.f), -1.f, 1.f); }
 }
}

static void lfo_block(int bl) {
 for (int t = 0; t < NTRK; t++) {
  const int16_t *tp = W.tr[t].p;
  for (int i = 0; i < NLFO; i++) { int d = ldst[t][i]; if (d >= 0) lfo_mod[t][d] = 0.f; for (int q = 0; q < 2; q++) { d = ldx[t][i][q]; if (d >= 0) lfo_mod[t][d] = 0.f; } }
  int need = 0;
  for (int i = 0; i < NVOICE; i++) if (V[i].act && V[i].trk == t) need = 1;
  for (int i = 0; i < NLFO; i++) { int d = worm_dest_param(tp[P_L0D + i * 9]); ldst[t][i] = d >= 0 && d < NP + NVDEST ? d : -1; ldx[t][i][0] = ldx[t][i][1] = -1; if (ldst[t][i] >= 0) worm_dest_ext(tp[P_L0D + i * 9], ldx[t][i]); }
  edst[t] = -1; { int d = worm_dest_param(tp[P_E4M]); if (d >= 0 && d < NP + NVDEST) edst[t] = d; }
  edep[t] = tp[P_E4P] * (1.f / 127.f);
  memset(mmask[t], 0, sizeof mmask[t]);
  if (aut_on[t]) for (int b = 0; b < (NP + 7) / 8; b++) mmask[t][b] = aut_has[t][b];
  for (int i = 0; i < NLFO; i++) for (int q = 0; q < 3; q++) { int d = q ? ldx[t][i][q - 1] : ldst[t][i]; if (d >= 0) mmask[t][d >> 3] |= (uint8_t)(1u << (d & 7)); }
  if (edst[t] >= 0) mmask[t][edst[t] >> 3] |= (uint8_t)(1u << (edst[t] & 7));
  if (need) for (int i = 0; i < NLFO; i++) {
   const int m = tp[P_L0M + i * 9], o = i * 9;
   if (ldst[t][i] < 0) { lfo_v[t][i] = 0.f; continue; }
   if (m == 1) { lfo_v[t][i] = lfo_holdv[t][i]; continue; }
   if (!lfo_on[t][i]) { lfo_v[t][i] = 0.f; continue; }
   float rmod = 1.f, dmod = 1.f, rate, prev = lph[t][i];
   for (int j = 0; j < NLFO; j++) { if (j == i) continue; int d = ldst[t][j];
    if (d == P_L0S + o) rmod += lfo_v[t][j] * 2.f; else if (d == P_L0P + o) dmod += lfo_v[t][j] * .5f; }
   if (rmod < .05f) rmod = .05f;
   if (tp[P_L0Y + o]) { static const float bt[7] = {.25f, .5f, 1.f, 2.f, 4.f, 8.f, 16.f};
    int di = (tp[P_L0S + o] + 9) / 19; if (di < 0) di = 0; if (di > 6) di = 6; rate = (W.bpm / 60.f) / bt[di];
   } else rate = worm_lfo_rate_free(tp[P_L0S + o]);
   lph[t][i] += bl * rate * rmod * (1.f / (float)WORM_FS);
   lfo_v[t][i] = fclamp(lfo_wave(tp[P_L0W + o], lph[t][i], tp, i) * tp[P_L0P + o] * (1.f / 127.f) * dmod, -1.f, 1.f);
   if (m == 2 && prev < 1.f && lph[t][i] >= 1.f) { lfo_on[t][i] = 0; lph[t][i] -= (float)(int)lph[t][i]; }
   else if (m == 3 && prev < .5f && lph[t][i] >= .5f) lfo_on[t][i] = 0;
   lph[t][i] -= (float)(int)lph[t][i];
  }
  for (int i = 0; i < NLFO; i++) { int d = ldst[t][i]; if (d >= 0) lfo_mod[t][d] += lfo_v[t][i]; for (int q = 0; q < 2; q++) { d = ldx[t][i][q]; if (d >= 0) lfo_mod[t][d] += lfo_v[t][i]; } }
 }
}

/* automation values at each track's current step: recomputed only when the step / points change */
static void aut_block(void) {
 for (int t = 0; t < NTRK; t++) {
  int na = W.tr[t].naut;
  if (!W.run || na <= 0) { aut_on[t] = 0; continue; }
  const int st = W.trk_step[t]; const uint32_t g = worm_aut_gen;
  const int was = aut_on[t];
  if (!was || st != aut_key_step[t] || na != aut_key_n[t] || g != aut_key_gen[t]) {
   aut_key_step[t] = st; aut_key_n[t] = (int16_t)na; aut_key_gen[t] = g; memset(aut_has[t], 0, sizeof aut_has[t]);
   if (na > NAUT) na = NAUT;
   /* один проход по точкам: для каждого параметра — ближайшая точка до шага (lo) и после (hi), затем интерполяция.
    * Было: на каждую точку — полный проход worm_aut_value (до 64 x 64 на дорожку за блок смены шага; PAGE DUP размножает точки,
    * и при USB-аудио этот всплеск съедал бюджет блока — секвенсор «зависал»). */
   const auto_pt_t *a = W.tr[t].aut; int8_t lo[NAUT], hi[NAUT]; uint8_t ids[NAUT]; int ni = 0; static int8_t slot[NP];
   for (int k = 0; k < na; k++) { const int id = a[k].id; if (id >= NP) continue;
    if (!((aut_has[t][id >> 3] >> (id & 7)) & 1)) { aut_has[t][id >> 3] |= (uint8_t)(1u << (id & 7)); slot[id] = (int8_t)ni; ids[ni] = (uint8_t)id; lo[ni] = hi[ni] = -1; ni++; }
    const int j = slot[id];
    if (a[k].step <= st && (lo[j] < 0 || a[k].step > a[lo[j]].step)) lo[j] = (int8_t)k;
    if (a[k].step >= st && (hi[j] < 0 || a[k].step < a[hi[j]].step)) hi[j] = (int8_t)k; }
   for (int j = 0; j < ni; j++) { const int l = lo[j], h = hi[j]; int av;
    if (l < 0) av = a[h].v; else if (h < 0 || l == h) av = a[l].v;
    else { const int ds = a[h].step - a[l].step; av = ds <= 0 ? a[l].v : a[l].v + (int16_t)(((int)(a[h].v - a[l].v)) * (st - a[l].step) / ds); }
    aut_tgt[t][ids[j]] = (int16_t)av; }
   if (!was) memcpy(aut_val[t], aut_tgt[t], sizeof aut_val[t]);   /* включение автоматизации — без скольжения от устаревших значений */
  } else {
   /* сглаживание к цели по блокам: без него значение прыгало ступенькой на границе шага (зиппер на cutoff/громкости) */
   for (int id = 0; id < NP; id++) if ((aut_has[t][id >> 3] >> (id & 7)) & 1) { const int e = (int)aut_tgt[t][id] - aut_val[t][id];
    if (e) aut_val[t][id] = (int16_t)(aut_val[t][id] + ((e * 3) >> 3)); }
  }
  aut_on[t] = 1;
 }
}

/* ------------------------------------------------------------------------------------------ voice control ---- */
static void rel_voice(voice_t *v) { v->rel = 1; for (int k = 0; k < NENV; k++) v->st[k] = 3; }

int worm_synth_note_on_v(const int16_t *eff, int note, int vel, int gate, int trk, int primary, int lvnote) {
 if (trk < 0 || trk >= NTRK) trk = 0;
 if (!primary) return -1;                                   /* mono tracks: no chords / unison voices */
 voice_t *v = &V[trk];
 const int legato = v->act && v->trk == trk;                /* same track still sounding: restart in place, no click */
 if (legato) { v->rel = 0; for (int k = 0; k < NENV; k++) v->st[k] = 0; memset(v->lk, 0, sizeof v->lk);
  /* нота на ещё звучащей дорожке: огибающие перезапускаются С НУЛЯ (короткий спад за один блок ~1.5 мс без щелчка, затем атака) —
   * каждый шаг получает полноценный удар. Раньше атака шла от текущего уровня sustain: ноты склеивались, звук был «плоским». PORTA on = настоящее легато. */
  if (rt_hint || !eff[P_NPO] || eff[P_OA] == ALGO_FD || eff[P_OA] == ALGO_MD) v->rs = 1; }
 else memset(v, 0, sizeof *v);
 v->rng = 0x9E3779B9u * (uint32_t)(trk + 1 + age_ctr * 7); if (!v->rng) v->rng = 1;
 age_ctr++; v->act = 1; v->trk = trk; v->gate = gate; v->note = note; v->vel = vel * (1.f / 127.f); v->lv = lvnote;
 memcpy(v->e, eff, sizeof v->e);
 { const int16_t *tp = W.tr[trk].p; for (int i = P_NPO + 1; i < NP; i++) if (eff[i] != tp[i]) v->lk[i >> 3] |= (uint8_t)(1u << (i & 7)); }
 if (!legato) { v->fcl[0] = LN20 + eff[P_F1C] * (1.f / 127.f) * 6.9077553f; v->fcl[1] = LN20 + eff[P_F2C] * (1.f / 127.f) * 6.9077553f; }
 v->f = 440.f * exp2f((note - 69) * (1.f / 12.f));
 v->fcur = (eff[P_NPO] && last_f[trk] > 0) ? last_f[trk] : v->f; last_f[trk] = v->f;   /* portamento is per track */
 if (eff[P_NLT]) for (int i = 0; i < NLFO; i++) { int m = eff[P_L0M + i * 9]; lfo_on[trk][i] = 1;
  if (m == 1) lfo_holdv[trk][i] = lfo_v[trk][i]; else lph[trk][i] = 0.f; }
 if (!eff[P_NFT]) for (int k = 1; k < 3; k++) { v->env[k] = eff[P_E0S + k * 4] * (1.f / 127.f); v->st[k] = 1; }   /* FLT.T off: filter envs sit on sustain */
 { float x = (float)BL / ((float)WORM_FS * (.01f + eff[P_NPT] * (1.f / 127.f) * .5f) * (1.f / 3.f)); v->gl = x / (1.f + x); }
 return trk;
}
int worm_synth_note_on(const int16_t *eff, int note, int vel, int gate) { return worm_synth_note_on_v(eff, note, vel, gate, 0, 1, -1); }
static int is_drum(const voice_t *v) { return v->e[P_OA] == ALGO_FD || v->e[P_OA] == ALGO_MD; }   /* ударные — one-shot: отпускание ноты их не обрывает */
void worm_synth_note_off(int i) { if (i >= 0 && i < NVOICE && V[i].act && !V[i].rel && !is_drum(&V[i])) rel_voice(&V[i]); }
__attribute__((noinline)) void worm_synth_note_off_lv_trk(int note, int trk) { for (int i = 0; i < NVOICE; i++) if (V[i].act && !V[i].rel && V[i].lv == note && (trk < 0 || V[i].trk == trk) && !is_drum(&V[i])) rel_voice(&V[i]); }
void worm_synth_note_off_lv(int note) { worm_synth_note_off_lv_trk(note, -1); }
void worm_synth_off_trk(int t) { for (int i = 0; i < NVOICE; i++) if (V[i].act && V[i].trk == t) worm_synth_note_off(i); }
void worm_synth_release_live_all(void) { for (int i = 0; i < NVOICE; i++) if (V[i].act && !V[i].rel && V[i].lv >= 0 && !is_drum(&V[i])) rel_voice(&V[i]); }   /* все зажатые live-ноты (USB-источник пропал — отпускать больше некому) */
int worm_synth_active(int v) { return v >= 0 && v < NVOICE ? V[v].act : 0; }
int worm_synth_active_trk(int t) { int n = 0; for (int i = 0; i < NVOICE; i++) if (V[i].act && V[i].trk == t) n++; return n; }
float worm_synth_env4(void) { for (int i = 0; i < NVOICE; i++) if (V[i].act && V[i].trk == W.pat) return V[i].env[4]; return 0.f; }
float worm_synth_vu(int t, int ch) { return (unsigned)t < NTRK ? vu_env[t][ch ? 1 : 0] : 0.f; }
float worm_synth_vu_hold(int t, int ch) { return (unsigned)t < NTRK ? vu_hold[t][ch ? 1 : 0] : 0.f; }

/* ------------------------------------------------------------------------------------------ shared buses ---- */
static float BL_L[BL], BR_[BL], BD[BL], BV[BL], BC[BL];   /* dry L/R, delay / reverb / chorus sends */
static int bus_d, bus_v, bus_c;                           /* a send was written this block */
/* Частичные суммы голосов CPU1: [голос][L,R,D,V,C][сэмпл]. По голосу, а не по ядру: так их можно
 * прибавить в исходном порядке 0..NVOICE-1 (сложение float не ассоциативно — иначе звук отличался бы). */
static float PB[NVOICE / 2][5][BL];                       /* по СЛОТУ CPU1 (порядковый номер среди отданных голосов), не по номеру голоса: в 2 раза меньше .bss */
static uint8_t PBf[NVOICE / 2][3];                            /* sends, посчитанные этим голосом */
static WORM_POOL voice_t SM[NVOICE / 2];                  /* снимок голосов CPU1 на случай брошенной задачи (в .pool) */
static uint8_t smp_mask;                                  /* биты голосов (== дорожек), отданных CPU1 */
static int smp_bl;                                        /* длина текущего блока для задачи CPU1 */
static uint32_t vcost[NVOICE];                    /* EMA стоимости голоса за блок, тики; 0 = неизвестно */
static volatile uint32_t vcost_new[NVOICE];       /* замер голоса на CPU1 (пишет задача, читает CPU0 после wait) */
static volatile uint8_t smp_snap;                 /* голоса, чьё состояние задача уже сняла в SM[] (откат при отказе CPU1) */
static int smp_m;                                 /* сколько старших активных голосов ушло на CPU1 в прошлом блоке */
static uint32_t st_a0, st_w1, st_w2;              /* последний блок: свои голоса CPU0, ожидание CPU1 после них, ожидание reverb */

/* one ADSR stage per block; ids 0 attack, 1 decay->sustain, 3 release */
static void env_step(voice_t *v, int k, const int16_t *tp, int t, int bl) {
 int src = k; const int lnk = W.tr[t].lnk;   /* FLT LINK: объединённые огибающие едут по временам главной */
 if (k < 4) { if (lnk & LNK_ALLENV) src = 0; else if (k == 3 && (lnk & LNK_AMPENV)) src = 0; else if (k == 2 && (lnk & LNK_FLTENV)) src = 1; }
 const int b = P_E0A + src * 4; const float bs = (float)bl * (1.f / (float)BL);
 float *e = &v->env[k];
 if (v->st[k] == 0) { *e += (float)BL / ((float)WORM_FS * ET((int)(mp(v, tp, t, b) + .5f))) * bs; if (*e >= 1.f) { *e = 1.f; v->st[k] = 1; } }
 else if (v->st[k] == 1) { float x = (float)BL / ((float)WORM_FS * (ET((int)(mp(v, tp, t, b + 1) + .5f)) * (1.f / 3.f))) * bs, c = x / (1.f + x);
  *e += (mp(v, tp, t, b + 2) * (1.f / 127.f) - *e) * c; }
 else { float tr = ET((int)(mp(v, tp, t, b + 3) + .5f)) * (1.f / 3.f); if (tr < .0025f) tr = .0025f;
  float x = (float)BL / ((float)WORM_FS * tr) * bs, c = x / (1.f + x); *e -= *e * c; }
}

/* ------------------------------------------------------------------------------------------ voice ---- */
/* Staged voice: every stage is a tight loop over the block with its state in registers; stages that are off cost nothing. */
#define K31 (1.f / 2147483648.f)
static inline float blep(float t, float dt, float idt) {
 if (t < dt) { t *= idt; return t + t - t * t - 1.f; }
 if (t > 1.f - dt) { t = (t - 1.f) * idt; return t * t + t + t + 1.f; }
 return 0.f;
}
/* VA oscillator: accumulates n samples of gain g (ramping by dg) into o.
 * w 0..5 — формы (sin/tri/saw/pulse/square/noise);
 * w 6..10 — MAIN: 64-кадровые таблицы, pos (0..1) листает кадры, между соседними — линейный морфинг;
 * w 11..57 — USER/LIB: таблица в один цикл, pos = BEND (фазовое искажение ph - k*sin(ph)/2pi: монотонно, концы цикла на месте).
 * pos плавно идёт от pos0 к pos за блок (никаких ступенек при модуляции LFO/ENV).
 * Фаза — uint32 на полный цикл: старшие 8 бит = отсчёт 0..255, следующие 16 — дробь (линейная интерполяция). */
/* значение таблицы на фазе ph: кубическая (Catmull-Rom) интерполяция между сэмплами вместо линейной —
 * линейная на 256-точках даёт лесенку и призрачные гармоники («8-бит»), кубика их глушит на ~20-30 дБ */
static inline float wt_at(const int16_t *fr, uint32_t ph) {
 const uint32_t x = ph >> 24, f = (ph >> 8) & 0xFFFFu;
 const float t = (float)f * (1.f / 65536.f), t2 = t * t;
 const float p0 = (float)fr[(x - 1u) & 255u], p1 = (float)fr[x], p2 = (float)fr[(x + 1u) & 255u], p3 = (float)fr[(x + 2u) & 255u];
 return .5f * ((2.f * p1) + (-p0 + p2) * t + (2.f * p0 - 5.f * p1 + 4.f * p2 - p3) * t2 + (-p0 + 3.f * p1 - 3.f * p2 + p3) * t2 * t);
}
static void gen_va(float *o, int n, uint32_t *php, uint32_t inc, float dt, int w, float pw, float pw0, uint32_t *rngp, float g, float dg) {
 uint32_t ph = *php; const float idt = dt > 1e-6f ? 1.f / dt : 0.f;
 if (w >= WAVE_MAIN0 && w < WAVE_USER0) {
  const int16_t (*T)[WT_N] = worm_wt_main[w - WAVE_MAIN0];
  float pp = pw0; const float dp = (pw - pw0) / (float)n;
  for (int i = 0; i < n; i++) {
   const float fp = fclamp(pp, 0.f, 1.f) * (float)(WT_FRAMES - 1);
   int f0 = (int)fp; const float mf = fp - (float)f0; const int f1 = f0 < WT_FRAMES - 1 ? f0 + 1 : f0;
   /* кубика в обе стороны: сэмплы внутри кадра (wt_at) и кадры между собой (Catmull-Rom по f0-1/f0/f1/f1+1) */
   const int fm1 = f0 > 0 ? f0 - 1 : f0, f2 = f1 < WT_FRAMES - 1 ? f1 + 1 : f1;
   const float sm = wt_at(T[fm1], ph), s0 = wt_at(T[f0], ph), s1 = wt_at(T[f1], ph), s2v = wt_at(T[f2], ph);
   const float m2 = mf * mf, v = .5f * ((2.f * s0) + (-sm + s1) * mf + (2.f * sm - 5.f * s0 + 4.f * s1 - s2v) * m2 + (-sm + 3.f * s0 - 3.f * s1 + s2v) * m2 * mf);
   o[i] += v * (1.f / 32768.f) * g;
   g += dg; ph += inc; pp += dp;
  }
  *php = ph; return;
 }
 if (w >= WAVE_USER0) {
  const int16_t *tab = worm_wave_cycle(w);
  float pp = pw0; const float dp = (pw - pw0) / (float)n;
  for (int i = 0; i < n; i++) {
   const float k = fclamp(pp, 0.f, 1.f) * .9f;
   const uint32_t pwp = ph - (uint32_t)(int32_t)(k * psin((int32_t)ph) * 683565275.f);   /* k/(2pi) * 2^32 */
   o[i] += wt_at(tab, pwp) * (1.f / 32768.f) * g;
   g += dg; ph += inc; pp += dp;
  }
  *php = ph; return;
 }
 switch (w) {
  case 0: for (int i = 0; i < n; i++) { o[i] += psin((int32_t)ph) * g; g += dg; ph += inc; } break;
  case 1: for (int i = 0; i < n; i++) { o[i] += (2.f * fabsf((float)(int32_t)ph * K31) - 1.f) * g; g += dg; ph += inc; } break;
  case 2: for (int i = 0; i < n; i++) { float x = (float)(int32_t)ph * K31; o[i] += (x - blep(x * .5f + .5f, dt, idt)) * g; g += dg; ph += inc; } break;
  case 5: { uint32_t r = *rngp; for (int i = 0; i < n; i++) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; o[i] += (float)(int32_t)r * K31 * g; g += dg; } *rngp = r; } break;
  default: { const float d = w == 3 ? .5f : .05f + .45f * pw;
   for (int i = 0; i < n; i++) { float t = (float)(int32_t)ph * K31 * .5f + .5f, q = t - d; if (q < 0.f) q += 1.f;
    o[i] += ((t < d ? 1.f : -1.f) + blep(t, dt, idt) - blep(q, dt, idt)) * g; g += dg; ph += inc; } }
 }
 *php = ph;
}
/* ---------------------------------------------------------------- FM: 4 оператора C, A, B1, B2 (как Digitone) ----
 * Топология алгоритмов — worm_fm_algo (worm_params.c, по Appendix A.3). У каждого алгоритма два выхода X и Y; MIX делает между ними
 * кроссфейд (равная мощность). ENV A -> уровень A, ENV B -> уровни B1/B2 по кривой LEV B (43/85, мануал 11.5.8);
 * HARM+: гармоники у A и B1, HARM−: у C (11.3.5); «сплошные» выходы
 * умножаются на этот уровень, «пунктирные» — нет. Амплитуду голоса ведёт общая амп-огибающая (E0). */
static float fm_tau(int dec) { return .005f + (float)(dec * dec) * (4.f / 16129.f); }   /* DEC=127 — без спада (особое значение, как до фикса и ждут пресеты): конечный tau уводил модуляцию в END за секунды */
static __attribute__((noinline)) float fm_env2(float t, int atk, int dec, int end, int del, int gated) {
 /* огибающие A/B (мануал 11.6.2): gated=0 (ATRG ON) — triggered ADE: задержка -> атака -> спад к END, гейт не держит;
  * gated=1 (ATRG OFF) — ASDE: t>=0 до note-off (delay/attack/sustain=1, уровень задаёт LEV), t<0 — спад после note-off
  * (|t| = время с отпускания, сдвиг фазы кодирует уровень в момент отпускания, см. fm_step). noinline: одно тело на все вызовы (слот впритык). */
 const float e = (float)end * (1.f / 127.f), tau = dec >= 127 ? 1e30f : fm_tau(dec);   /* DEC=127: tau=∞ — без спада (обе ветки спада дают 1) */
 if (gated && t < 0.f) return e + (1.f - e) * expf(t / tau);
 const float td = (float)(del * del) * (2.f / 16129.f); t -= td; if (t < 0.f) return 0.f;
 const float at = (float)(atk * atk) * (3.f / 16129.f); if (t < at) return t / at;
 return gated ? 1.f : e + (1.f - e) * expf(-(t - at) / tau);
}
static __attribute__((noinline)) void fm_step(float *ftp, int tg, int rel, int at, int dc, int en, int del, float dts, float *e0, float *e1) {
 /* один шаг огибающей A/B за блок: gated-переход в спад по note-off (уровень отпускания кодируется сдвигом фазы), значения в начале/конце блока */
 float ft = *ftp;
 if (!tg && rel && ft >= 0.f) {
  const float ec = fm_env2(ft, at, dc, en, del, 1), e = (float)en * (1.f / 127.f);
  if (ec <= e) ft = -1e9f;
  else { const float rr = (ec - e) / (1.f - e), sh = rr > 0.f ? -fm_tau(dc) * logf(rr) : 0.f; ft = sh > 0.f ? -sh : -1e-9f; } }
 *e0 = fm_env2(ft, at, dc, en, del, !tg);
 ft += (tg || ft >= 0.f) ? dts : -dts;   /* gated-спад: время течёт от отпускания (ft отрицательное) */
 *e1 = fm_env2(ft, at, dc, en, del, !tg);
 *ftp = ft;
}
static inline float htab(const int16_t *a, const int16_t *b, float fr, uint32_t ph) {
 const uint32_t i = ph >> 25, j = (i + 1) & 127; const float f = (float)(ph & 0x1FFFFFFu) * (1.f / 33554432.f);
 const float x0 = (float)a[i] + (float)(a[j] - a[i]) * f;
 if (fr <= 0.f) return x0 * (1.f / 32768.f);
 const float x1 = (float)b[i] + (float)(b[j] - b[i]) * f;
 return (x0 + (x1 - x0) * fr) * (1.f / 32768.f);
}
typedef struct { uint32_t inc[4]; int al, hm, fade; const int16_t *ha, *hb; float hf, fq, wx, wy, dwx, dwy, la, dla, lb1, dlb1, lb2, dlb2; } fm4_t;   /* hm: маска операторов с HARM-таблицей (бит op) */
static void gen_fm4(float *o, int n, uint32_t *ph, float *fbp, const fm4_t *c, float g, float dg) {
 const fmalg_t *A = &worm_fm_algo[c->al];
 unsigned used = A->xd | A->xs | A->yd | A->ys;   /* нужные операторы: выходы и (рекурсивно) их модуляторы */
 for (int r = 0; r < 3; r++) for (int op = 0; op < 4; op++) if (used >> op & 1) used |= A->mod[op];
 const int fo = A->fb; float fb = *fbp, la = c->la, lb1 = c->lb1, lb2 = c->lb2, wx = c->wx, wy = c->wy, z[4] = {0.f, 0.f, 0.f, 0.f}, y[4] = {0.f, 0.f, 0.f, 0.f};
 uint32_t p[4] = {ph[0], ph[1], ph[2], ph[3]};
 for (int i = 0; i < n; i++) {
  const float lev[4] = {1.f, la, lb1, lb2};
  for (int k = 0; k < 4; k++) {
   const int op = A->ord[k];
   if (!(used >> op & 1)) continue;
   uint32_t q = p[op]; float m = 0.f; const unsigned mm = A->mod[op];
   for (int j = 0; j < 4; j++) if (mm >> j & 1) m += z[j];
   if (m != 0.f) { float u = m * 1.5f; u -= (float)(int32_t)(u + (u > 0.f ? .5f : -.5f)); q += (uint32_t)(int32_t)(u * 4294967296.f * .999f); }
   if (op == fo && c->fq > 0.f) q += (uint32_t)(int32_t)(fb * c->fq * 2147483648.f * .999f);
   const float v = (c->hm >> op) & 1 ? htab(c->ha, c->hb, c->hf, q) : psin((int32_t)q);
   if (op == fo) fb = v;
   y[op] = v; z[op] = v * lev[op];
  }
  float x = 0.f, yy = 0.f;
  for (int op = 0; op < 4; op++) {
   const unsigned b = 1u << op;
   if (A->xd & b) x += y[op]; if (A->xs & b) x += z[op];
   if (A->yd & b) yy += y[op]; if (A->ys & b) yy += z[op];
  }
  o[i] += (x * wx + yy * wy) * g * (c->fade ? (float)(i + 1) / (float)n : 1.f); g += dg;   /* fade: короткий вход на новом голосе — без щелчка со случайной фазы */
  la += c->dla; lb1 += c->dlb1; lb2 += c->dlb2; wx += c->dwx; wy += c->dwy;
  for (int op = 0; op < 4; op++) p[op] += c->inc[op];
 }
 for (int op = 0; op < 4; op++) ph[op] = p[op];
 *fbp = fb;
}
#if WORM_COMB
#define COMB_N 128   /* период гребёнки 2..128 сэмплов: CUTOFF ниже ~344 Гц зажимается в длину линии */
static WORM_POOL float comb_buf[NVOICE][2][COMB_N], comb_tail[NVOICE][2];   /* кольца и пик выхода за блок (ring-check) */
static WORM_POOL int comb_w[NVOICE][2];
static WORM_POOL uint8_t comb_on[NVOICE][2];   /* кольцо уже обнулено под текущий заход в COMB */
/* feedback comb: y = in + g·y[n-D]; out = dry·cd + y·cw (как SVF: cd/cw уже с gain каскада). Возвращает пик |y| за блок. */
static float comb_stage(float *x, int n, float *buf, int *wp, float g, int D, float cd, float cw, float dr) {
 float tail = 0.f; int w = *wp;
 for (int i = 0; i < n; i++) { float xi = x[i]; float in = dr > 0.f ? sclip(xi * (1.f + dr)) : xi;
  float y = in + g * buf[(w - D) & (COMB_N - 1)];
  if (!(fabsf(y) < 16.f)) { for (int j = 0; j < COMB_N; j++) buf[j] = 0.f; y = in; }   /* blow-up guard со сбросом кольца */
  buf[w & (COMB_N - 1)] = y; w++;
  float ay = y < 0.f ? -y : y; if (ay > tail) tail = ay;
  x[i] = xi * cd + y * cw; }
 *wp = w & (COMB_N - 1);
 return tail;
}
#endif
/* TPT state-variable filter; ty 1 LP, 2 HP, 3 BP. out = dry*cd + filtered*cw (cd/cw already carry the stage volume) */
static void svf_stage(float *x, int n, float *st, float a1, float a2, float a3, float k, int ty, float cd, float cw, float dr) {
 float s1 = st[0], s2 = st[1];
#define SVFBODY(Y) for (int i = 0; i < n; i++) { float xi = x[i]; float in = dr > 0.f ? sclip(xi * (1.f + dr)) : xi; \
   float v3 = in - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3; s1 = v1 + v1 - s1; s2 = v2 + v2 - s2; x[i] = xi * cd + (Y) * cw; }
 if (ty == 1) { SVFBODY(v2) } else if (ty == 3) { SVFBODY(v1 * k) } else { SVFBODY(in - k * v1 - v2) }
#undef SVFBODY
 if (!(fabsf(s1) < 16.f && fabsf(s2) < 16.f)) s1 = s2 = 0.f;   /* blow-up guard (checked per block) */
 st[0] = s1; st[1] = s2;
}

/* Фильтр q (0 = F1, 1 = F2) на буфере x: cutoff (+ENV) сглажен в ln-Hz, коэффициенты TPT раз в блок. */
static void flt_run(voice_t *v, const int16_t *tp, int t, int q, float *x, int bl, const float *ev, const float *vl, const float *dr, int first, int vi) {
 const int b = q && !(W.tr[t].lnk & LNK_FLT) ? P_F2C : P_F1C;   /* FLT LINK: F2 берёт параметры F1 */ int ty = (int)(mp(v, tp, t, b + 2) + .5f);
 const float w = mp(v, tp, t, q && !(W.tr[t].lnk & LNK_FLT) ? P_F2W : P_F1W) * (1.f / 127.f);
#if WORM_COMB
 if (ty == 4) {   /* COMB: период — из CUTOFF (+ENV, сглаживание как у SVF), обратная связь — из RESO */
  memset(v->svf[q], 0, sizeof v->svf[q]);   /* SVF-состояния не трогаем в COMB: иначе ring-check вечно видит хвост прошлого типа */
  if (w <= 0.f) { if (comb_on[vi][q]) { memset(comb_buf[vi][q], 0, sizeof comb_buf[vi][q]); comb_on[vi][q] = 0; comb_w[vi][q] = 0; comb_tail[vi][q] = 0.f; } memset(v->svf[q], 0, sizeof v->svf[q]); return; }
  float lt = LN20 + mp(v, tp, t, b) * (1.f / 127.f) * 6.9077553f + (mp(v, tp, t, b + 3) - 64.f) * (1.f / 64.f) * 2.7725887f * ev[q + 1];
  lt = fclamp(lt, LN20, 9.8f); v->fcl[q] += (lt - v->fcl[q]) * (first ? 1.f : .84f);
  if (!comb_on[vi][q]) { memset(comb_buf[vi][q], 0, sizeof comb_buf[vi][q]); comb_w[vi][q] = 0; comb_on[vi][q] = 1; }
  int D = (int)((float)WORM_FS / expf(v->fcl[q]) + .5f); if (D < 2) D = 2; if (D > COMB_N) D = COMB_N;
  const float eva = (q && tp[P_OA] != ALGO_FM) ? ev[3] : ev[0];   /* AMP-огибающая этого тракта (у FM оба фильтра — за E0) */
  float damp = eva * 6.f; if (damp > 1.f) damp = 1.f; if (eva < .02f) damp = 0.f;   /* AMP закрылась — хвост гребёнки умирает сразу, не висит после длинного гейта */
  const float g = mp(v, tp, t, b + 1) * (1.f / 127.f) * .97f * damp;   /* фидбек гаснет вместе с AMP: после длинного гейта хвост не висит */
  comb_tail[vi][q] = comb_stage(x, bl, comb_buf[vi][q], &comb_w[vi][q], g, D, (1.f - w) * vl[q + 1], w * vl[q + 1], dr[q + 1]);
  return;
 }
 if (comb_on[vi][q]) { comb_on[vi][q] = 0; comb_tail[vi][q] = 0.f; }
#endif
 if (ty < 1 || w <= 0.f) { memset(v->svf[q], 0, sizeof v->svf[q]); return; }   /* выключен — состояние не замораживаем: иначе ring-check никогда не отпустит голос, а включение даст тычок */
 if (ty > 3) ty = 3;
 float lt = LN20 + mp(v, tp, t, b) * (1.f / 127.f) * 6.9077553f + (mp(v, tp, t, b + 3) - 64.f) * (1.f / 64.f) * 2.7725887f * ev[q + 1];
 lt = fclamp(lt, LN20, 9.8f); v->fcl[q] += (lt - v->fcl[q]) * (first ? 1.f : .84f);
 const float Q = .5f + mp(v, tp, t, b + 1) * (1.f / 127.f) * 18.f, g = tanf(3.14159265f * expf(v->fcl[q]) * (1.f / (float)WORM_FS)), kq = 1.f / Q;
 const float a1 = 1.f / (1.f + g * (g + kq)), a2 = g * a1, a3 = g * a2;
 svf_stage(x, bl, v->svf[q], a1, a2, a3, kq, ty, (1.f - w) * vl[q + 1], w * vl[q + 1], dr[q + 1]);
}

static void voice_run(voice_t *v, int bl, int dst, int vi) {
 const int t = v->trk; const int16_t *tp = W.tr[t].p;
 const float ibl = 1.f / (float)bl;
 /* dst 0 = общие шины CPU0; иначе частичная сумма голоса dst-1 в PB[]. */
 float *L = dst ? PB[dst - 1][0] : BL_L, *R = dst ? PB[dst - 1][1] : BR_;
 float *S[3] = { dst ? PB[dst - 1][2] : BD, dst ? PB[dst - 1][3] : BV, dst ? PB[dst - 1][4] : BC };
 const int drum0 = v->e[P_OA] == ALGO_FD || v->e[P_OA] == ALGO_MD;   /* drums are one-shot: the gate (LEN) does not cut them */
 int drum_end = 0;
 if (!drum0 && v->gate >= 0 && !v->rel) { v->gate -= bl; if (v->gate <= 0) rel_voice(v); }
 float ev0[NENV], ev[NENV];
 for (int k = 0; k < NENV; k++) { ev0[k] = v->env[k];
  if (drum0) v->env[k] = 0.f;   /* FM-DRUM / MD: огибающие голоса (ENV) не считаются — у движка своя огибающая удара */
  else if (v->rs && !((k == 1 || k == 2) && !v->e[P_NFT])) v->env[k] = 0.f;   /* перезапуск: этот блок — спад к нулю (ev0 -> 0), атака со следующего */
  else env_step(v, k, tp, t, bl);
  ev[k] = v->env[k]; }
 const int rs_now = v->rs; v->rs = 0;
 const int first = !v->init; v->init = 1;
 if (first) for (int k = 0; k < NENV; k++) ev0[k] = ev[k];
 const int al = v->e[P_OA] == ALGO_FM ? ALGO_FM : v->e[P_OA] == ALGO_WT ? ALGO_WT : drum0 ? v->e[P_OA] : ALGO_VA;
 const int one = al == ALGO_FM || drum0;   /* one voice on the OSC1 path, OSC2 off, F2 after F1 */
 float lvl, lvl2;
 { const float xm = one ? 0.f : fclamp(mp(v, tp, t, P_OL2) * (1.f / 127.f), 0.f, 1.f);   /* у FM слоты OSC значат другое (worm_fm_slot) */
   if (one) { lvl = 100.f / 127.f * .5f; lvl2 = 0.f; }   /* один 4-операторный голос -> тракт OSC1 */
   else { lvl = mp(v, tp, t, P_OL) * (1.f / 127.f) * .5f; lvl2 = al == ALGO_WT ? 0.f : xm * .5f; } }
 const float sub = one ? 0.f : mp(v, tp, t, P_OS) * (1.f / 127.f) * .5f,
             sub2 = al != ALGO_VA ? 0.f : mp(v, tp, t, P_OS2) * (1.f / 127.f) * .5f, subs = sub + sub2;
 /* the voice ends when the envelopes are down AND the filters have stopped ringing: a resonant filter keeps sounding after its input is
  * gone, and cutting it at once was an audible click (-40 dBFS with high RESO) */
 #if WORM_COMB
 const float ring = drum0 ? 0.f : fabsf(v->svf[0][0]) + fabsf(v->svf[0][1]) + fabsf(v->svf[1][0]) + fabsf(v->svf[1][1]) + comb_tail[vi][0] + comb_tail[vi][1]   /* vi — индекс голоса параметром voice_run (flt_run зовётся и со стековым голосом в тестах) */;
#else
 const float ring = drum0 ? 0.f : fabsf(v->svf[0][0]) + fabsf(v->svf[0][1]) + fabsf(v->svf[1][0]) + fabsf(v->svf[1][1]);
#endif
   /* sum of |states| (fmaxf is not in the project math.h) */
 if (!drum0 && v->rel && ((lvl + sub <= 0.f) || ev[0] < .0005f) && ((lvl2 + sub2 <= 0.f) || ev[3] < .0005f) && ring < 2e-5f) { v->act = 0; return; }
 if (first) { v->lvp[0] = lvl; v->lvp[1] = lvl2; }
 const int on1 = lvl > 0.f || v->lvp[0] > 0.f, on2 = lvl2 > 0.f || v->lvp[1] > 0.f;

 /* pitch */
 const int wmax = al == ALGO_FM ? 3 : al == ALGO_VA ? WAVE_SHAPES - 1 : WAVE_MAX, wmin = al == ALGO_WT ? WAVE_MAIN0 : 0;   /* VA — формы, WT — таблицы */ int wv[2] = {0, 0}; float pw[2] = {0.f, 0.f};
 for (int k = 0; k < 2; k++) { if (k ? !on2 : !on1) continue;
  int wi = (int)(mp(v, tp, t, k ? P_OW2 : P_OW) + .5f); wv[k] = wi < wmin ? wmin : wi > wmax ? wmax : wi;
  pw[k] = fclamp(mp(v, tp, t, k ? P_OP2 : P_OP) * (1.f / 127.f), 0.f, 1.f); if (first) v->pwp[k] = pw[k]; }
 v->fcur += (v->f - v->fcur) * v->gl;
 { const int fm = one;
   float exA = fm ? vmod(t, P_VPAL) * 2.f : mp(v, tp, t, P_OO) + (mp(v, tp, t, P_OT) - 64.f) * (1.f / 768.f) + mp(v, tp, t, P_OPI) * (1.f / 12.f), exB = 0.f, det2 = 0.f,
         det = fm ? 0.f : mp(v, tp, t, P_OD) * (1.f / 127.f) * 50.f;
   if (on2) { exB = mp(v, tp, t, P_OO2) + (mp(v, tp, t, P_OT2) - 64.f) * (1.f / 768.f) + mp(v, tp, t, P_OPI2) * (1.f / 12.f); det2 = mp(v, tp, t, P_OD2) * (1.f / 127.f) * 50.f; }
   if (first || exA != v->pk[0] || det != v->pk[1] || exB != v->pk[2] || det2 != v->pk[3]) {
    v->pk[0] = exA; v->pk[1] = det; v->pk[2] = exB; v->pk[3] = det2;
    v->pf[0] = exp2f(exA - det * (1.f / 1200.f)); v->pf[1] = exp2f(exB + det2 * (1.f / 1200.f)); v->pf[2] = exp2f(exA) * .5f; } }
 const float fi = v->fcur * (1.f / (float)WORM_FS);
 const float dA = fclamp(fi * v->pf[0], 0.f, .49f), dB = fclamp(fi * v->pf[1], 0.f, .49f), dS = fclamp(fi * v->pf[2], 0.f, .49f);
 /* per-envelope drive / volume / pan (E0 = OSC1+SUB, E1/E2 = filters, E3 = OSC2) */
 float dr[4], vl[4], pv = 0.f;
 for (int k = 0; k < 4; k++) { const int ix = k < 3 ? P_E0X + k * 3 : P_E3X; dr[k] = mp(v, tp, t, ix) * 8.f * (1.f / 127.f); vl[k] = mp(v, tp, t, ix + 2) * .01f; pv += mp(v, tp, t, ix + 1) - 64.f; }
 pv = fclamp(pv * (1.f / 64.f) + (mp(v, tp, t, P_APAN) - 64.f) * (1.f / 64.f), -1.f, 1.f);

 float X[BL], Y[BL], T[BL]; float *const B[2] = {X, Y};
 memset(X, 0, sizeof(float) * (size_t)bl); memset(Y, 0, sizeof(float) * (size_t)bl);
 /* ---- per oscillator: gen (+SUB) -> drive -> amp envelope -> its own filter (F1 on OSC1+SUB, F2 on OSC2) ---- */
 for (int k = 0; k < 2; k++) {
  const int on = k ? on2 : on1; if (!on) continue;
  const float l0 = v->lvp[k] * 2.f, l1 = (k ? lvl2 : lvl) * 2.f;
  const int e = k ? 3 : 0; const float a0 = ev0[e] * vl[e], a1 = ev[e] * vl[e];
  const int slow = !drum0 && (dr[e] > 0.f || (k == 0 && subs > 0.f));
  const uint32_t inc = (uint32_t)(int32_t)((k ? dB : dA) * 4294967296.f);
  float *dst = slow ? T : B[k]; if (slow) memset(T, 0, sizeof(float) * (size_t)bl);
  const float g0 = slow ? l0 : l0 * a0, g1 = slow ? l1 : l1 * a1, dg = (g1 - g0) * ibl;
  if (drum0) {   /* FM-DRUM / MD: 11 OSC slots -> worm_drum_gen */
    float kk[DR_N]; for (int q = 0; q < DR_N; q++) kk[q] = mp(v, tp, t, worm_drum_slot[q]);
    const int mi = (int)(kk[0] + .5f);
    if (first) { for (int q = 0; q < DR_N; q++) v->dks[q] = kk[q]; v->dmod = (int8_t)mi; v->d.rng = v->rng; worm_drum_reset(&v->d, al, kk); }
    else for (int q = 1; q < DR_N; q++) { const float df = kk[q] - v->dks[q]; v->dks[q] = (df < .02f && df > -.02f) ? kk[q] : v->dks[q] + df * .35f; }   /* ручки — плавно (~4 мс): шаг по блоку давал треск */
    v->dks[0] = kk[0];
    const int mchg = !first && mi != v->dmod;           /* сменили модель на звучащем ударе: этот блок гасим, новая модель — с нуля */
    const int fade = rs_now || mchg || v->rel;          /* блок затухания: перезапуск, смена модели, STOP/panic */
    /* ударные не идут через ENV голоса: уровень = LEVEL, на блоке затухания — рампа к нулю (без щелчка) */
    const float h0 = l0, h1 = fade ? 0.f : l1;
    const float pf = v->fcur * (1.f / 261.6256f) * exp2f(vmod(t, P_VPAL) * 2.f + (v->dks[10] - 64.f) * (1.f / 64.f));
    const int ended = worm_drum_gen(B[k], bl, &v->d, al, v->dks, pf, h0, (h1 - h0) * ibl);
    if (rs_now || mchg) { v->dmod = (int8_t)mi; worm_drum_reset(&v->d, al, v->dks); }   /* новый удар — со следующего блока */
    else if (ended || v->rel) drum_end = 1;             /* удар отзвучал (-76 дБ) или отпущен STOP: голос гасится, тишину не считаем */
   }
   else if (al != ALGO_FM) gen_va(dst, bl, &v->ph[k], inc, k ? dB : dA, wv[k], pw[k], v->pwp[k], &v->rng, g0, dg);
  else {   /* FM: 4 оператора. Слоты PLIST -> worm_fm_slot[FM_*] */
   #define FS(k_) mp(v, tp, t, worm_fm_slot[k_])
   if (!first && fm_pend[vi]) { const uint8_t pm2 = fm_pend[vi]; fm_pend[vi] = 0; for (int q = 0; q < 4; q++) if ((pm2 >> q) & 1) v->ph[q] = 0; }   /* отложенный PHRT прошлого ретриггера: амп-огибающая этого блока от нуля; vi всегда 0..NVOICE-1 (как comb_buf/PB выше) */
   fm4_t c; const int al4 = (int)(FS(FM_ALGO) + .5f) & 7;
   const int ic = (int)(FS(FM_RC) + .5f), ia = (int)(FS(FM_RA) + .5f), ib = (int)(FS(FM_RB) + .5f);
   const float rc = worm_fm_rc[ic < 0 ? 0 : ic >= FM_NRC ? FM_NRC - 1 : ic], ra = worm_fm_ra[ia < 0 ? 0 : ia >= FM_NRA ? FM_NRA - 1 : ia];
   const int ib1 = ib < 0 ? 0 : ib >= FM_NRB * FM_NRB ? FM_NRB * FM_NRB - 1 : ib;
   float r[4] = {rc + (FS(FM_OC) - 64.f) * (1.f / 16.f), ra + (FS(FM_OA) - 64.f) * (1.f / 16.f),
                 worm_fm_rb[ib1 / FM_NRB] + (FS(FM_OB1) - 64.f) * (1.f / 16.f), worm_fm_rb[ib1 % FM_NRB] + (FS(FM_OB2) - 64.f) * (1.f / 16.f)};
   const float dtv = FS(FM_DTUN) * (1.f / 127.f), dt = dtv * dtv * (60.f / 1200.f), pab = vmod(t, P_VPAB) * 2.f;   /* DTUN (мануал 11.3.6): смещение только A и B2, до ~64 едва заметное — кривая квадратичная; макс. 60 центов на A (30 центов было не слышно) */
   const float mul[4] = {1.f, exp2f(dt + pab), 1.f, exp2f(dt * .5f + pab)};
   for (int q = 0; q < 4; q++) { float x = dA * (r[q] < 0.f ? 0.f : r[q]) * mul[q]; c.inc[q] = (uint32_t)(int32_t)(fclamp(x, 0.f, .49f) * 4294967296.f); }
   /* огибающие A / B (мануал 11.6): TRG ON — triggered ADE, OFF — gated ASDE (sustain на уровне LEV, спад в END после note-off);
    * RST ON — рестарт с нуля, OFF — атака от текущего уровня; PHRT — сброс фаз операторов при каждом триггере */
   const int dl_[2] = {(int)(FS(FM_ADEL) + .5f), (int)(FS(FM_BDEL) + .5f)};
   const int tg_[2] = {(int)(FS(FM_ATRG) + .5f), (int)(FS(FM_BTRG) + .5f)}, rs_[2] = {(int)(FS(FM_ARST) + .5f), (int)(FS(FM_BRST) + .5f)};
   const int at_[2] = {(int)(FS(FM_ATKA) + .5f), (int)(FS(FM_ATKB) + .5f)}, dc_[2] = {(int)(FS(FM_DECA) + .5f), (int)(FS(FM_DECB) + .5f)}, en_[2] = {(int)(FS(FM_ENDA) + .5f), (int)(FS(FM_ENDB) + .5f)};
   const int ph_ = (int)(FS(FM_PHRT) + .5f); static const uint8_t PM[5] = {0, 15, 1, 14, 10};
   const int pm_ = PM[ph_ < 0 || ph_ > 4 ? 0 : ph_];   /* PHRT в слоте P_OPI: модуль может увести за 0..4 в обе стороны */
   if (first || rs_now) {
    for (int q = 0; q < 2; q++) {
     if (first) v->ft[q] = 0.f;
     else if (tg_[q]) { if (rs_[q]) v->ft[q] = 0.f;
      else { const float ec = fm_env2(v->ft[q], at_[q], dc_[q], en_[q], dl_[q], v->ft[q] < 0.f || !tg_[q]);
             v->ft[q] = (float)(dl_[q] * dl_[q]) * (2.f / 16129.f) + ec * (float)(at_[q] * at_[q]) * (3.f / 16129.f); } }   /* RST OFF: перемотка в точку атаки с текущим уровнем */
     else if (v->ft[q] < 0.f) v->ft[q] = 0.f; }   /* gated: прошлая нота отпущена и огибающая спадает — новый цикл; ещё звучащий sustain ретриггер не перезапускает */
    const uint32_t hs = v->rng + (uint32_t)v->note * 40503u;   /* детерминированно: rng задаётся при note-on */
    for (int q = 0; q < 4; q++) { uint32_t h = (hs + (uint32_t)q * 0x9E3779B9u) * 2246822519u; h ^= h >> 15;
     if (first) v->ph[q] = (pm_ >> q) & 1 ? 0 : h; }   /* PHRT и на ретриггерах (мануал 11.6.4) — но сбросом на следующем блоке (fm_pend): здесь голос ещё на хвосте прошлой ноты, мгновенный сброс фаз = щелчок */
    fm_pend[vi] = first ? 0 : (uint8_t)pm_;
   }
   const float dts = (float)bl * (1.f / (float)WORM_FS);
   float e0[2], e1[2];
   for (int q = 0; q < 2; q++) fm_step(&v->ft[q], tg_[q], v->rel, at_[q], dc_[q], en_[q], dl_[q], dts, &e0[q], &e1[q]);
   const float lbv = FS(FM_LEVB);   /* LEV B по кривой 43/85 (мануал 11.5.8): до 43 растёт B1, 43–85 кроссфейд, дальше только B2 — не общий уровень обоих B */
   float cb1 = lbv <= 0.f ? 0.f : lbv < 43.f ? lbv / 43.f : lbv < 85.f ? (85.f - lbv) / 42.f : 0.f;
   float cb2 = lbv <= 43.f ? 0.f : lbv < 85.f ? (lbv - 43.f) / 42.f : 1.f;
   const float lA = FS(FM_LEVA) * (1.f / 127.f);
   /* уровни A/B1/B2 идут от конца прошлого блока к концу этого: скачок огибающей (ретриггер, ручка LEV) не слышен как щелчок */
   c.la = first ? e0[0] * lA : v->fl[0]; c.lb1 = first ? e0[1] * cb1 : v->fl[1]; c.lb2 = first ? e0[1] * cb2 : v->fbm[1];
   v->fl[0] = e1[0] * lA; v->fl[1] = e1[1] * cb1; v->fbm[1] = e1[1] * cb2;
   c.dla = (v->fl[0] - c.la) * ibl; c.dlb1 = (v->fl[1] - c.lb1) * ibl; c.dlb2 = (v->fbm[1] - c.lb2) * ibl; c.fade = first;
   { const float m1 = fclamp(FS(FM_MIX) * (1.f / 127.f), 0.f, 1.f), m0 = first ? m1 : v->fmx; v->fmx = m1;   /* MIX: кроссфейд X<->Y, равная мощность; плавно по блоку */
     c.wx = sqrtf(1.f - m0); c.wy = sqrtf(m0); c.dwx = (sqrtf(1.f - m1) - c.wx) * ibl; c.dwy = (sqrtf(m1) - c.wy) * ibl; }
   c.al = al4;
   c.fq = fclamp(FS(FM_FDBK) * (1.f / 127.f) * .9f, 0.f, .9f);
   { const int h = (int)(FS(FM_HARM) + (FS(FM_HARM) < 0.f ? -.5f : .5f)); const int hh = h < 0 ? -h : h; const float fr = (float)(hh > 52 ? 52 : hh) * .5f; int i0 = (int)fr; if (i0 > FM_NH - 1) i0 = FM_NH - 1;
    const int i1 = i0 + 1 < FM_NH ? i0 + 1 : i0; c.hm = h > 0 ? 6 : h < 0 ? 1 : 0;   /* HARM+ -> A+B1 (биты 2|4), HARM- -> C (бит 1): мануал 11.3.5 */ c.ha = worm_fm_harm[i0]; c.hb = worm_fm_harm[i1]; c.hf = fr - (float)i0; }
   gen_fm4(dst, bl, v->ph, &v->fbm[0], &c, g0, dg);
   #undef FS
  }
  if (slow) {   /* SUB (OSC1 only) -> drive -> envelope */
   if (k == 0 && subs > 0.f) { uint32_t ps = v->sph; const uint32_t is = (uint32_t)(int32_t)(dS * 4294967296.f); for (int i = 0; i < bl; i++) { T[i] += psin((int32_t)ps) * subs; ps += is; } v->sph = ps; }
   if (dr[e] > 0.f) for (int i = 0; i < bl; i++) T[i] = sclip(T[i] * (1.f + dr[e]));
   float a = a0; const float da = (a1 - a0) * ibl; for (int i = 0; i < bl; i++) { B[k][i] += T[i] * a; a += da; }
  }
 /* ---- filters: cutoff (+ENV) smoothed in ln-Hz, TPT coefficients once per block ---- */
  if (!drum0) flt_run(v, tp, t, k, B[k], bl, ev, vl, dr, first, vi); }   /* у ударных фильтров нет: тракт без F1/F2 (меньше нагрузка) */
 if (one && !drum0) flt_run(v, tp, t, 1, X, bl, ev, vl, dr, first, vi);   /* FM: тракт OSC2 выключен, F2 идёт последовательно после F1 */
 for (int i = 0; i < bl; i++) X[i] += Y[i];
 /* ---- amp distortion ---- */
 const int ads = (int)(mp(v, tp, t, P_ADS) + .5f); const float adw = mp(v, tp, t, P_ADW) * (1.f / 127.f);
 if (ads && adw > 0.f) { const float adrv = mp(v, tp, t, P_ADR), g = 1.f + adrv * (1.f / 127.f) * (ads == 1 ? 3.f : ads == 2 ? 10.f : 30.f), dw = 1.f - adw;
  if (ads == 3) for (int i = 0; i < bl; i++) X[i] = X[i] * dw + fclamp(sclip(X[i] * g) * 1.3f + .1f, -.6f, .9f) * adw;
  else for (int i = 0; i < bl; i++) X[i] = X[i] * dw + sclip(X[i] * g) * adw; }
 /* ---- output: VOL / PAN / sends, with the transient boost folded into the gain ramps ---- */
 const float trn = mp(v, tp, t, P_TRN) * (1.f / 127.f);
 const float G = v->vel * chv[t] * mp(v, tp, t, P_AVOL) * (1.f / 127.f);
 /* TRANSIENT: следит за сигналом, а не за таймером ноты. Быстрая (~0.3 мс) и медленная (~20 мс) огибающие |x|: на атаке быстрая
  * выше медленной -> усиление до 1 + 1.6*AMOUNT, на спаде ниже -> сустейн приглушается до 1 - .4*AMOUNT. Усиление сглажено (~0.5 мс)
  * и ограничено. Раньше: таймер x3.3 на каждый note-on, и этот же множитель шёл в посылы — удар x3 в ревербе/дилэе звенел, лимитер
  * мастера качал. Теперь транзиент только в сухом сигнале, посылы получают ровный сигнал. */
 float TG[BL];   /* на стеке: voice_run идёт параллельно на CPU0 и CPU1 */
 const int trn_on = trn > 0.f;
 if (first) v->tgs = 1.f;
 if (trn_on) { float tf = v->tf, ts = v->ts, gs = v->tgs; const float inv = 1.f / (ts + 2e-4f), up = 1.6f * trn, dn = .4f * trn;
  for (int i = 0; i < bl; i++) { const float a = X[i] < 0.f ? -X[i] : X[i];
   tf += (a - tf) * .015f; ts += (a - ts) * .00075f;   /* ~1.5 мс / ~30 мс: быстрая не дрожит на периоде баса */
   float d = (tf - ts) * inv; d = d > 1.f ? 1.f : d < -1.f ? -1.f : d;
   gs += ((d > 0.f ? 1.f + up * d : 1.f + dn * d) - gs) * .045f; TG[i] = gs; }
  v->tf = tf; v->ts = ts; v->tgs = gs; }
 else { v->tf = v->ts = 0.f; v->tgs = 1.f; }
 const float tg[5] = {G * (pv > 0.f ? 1.f - pv : 1.f), G * (pv < 0.f ? 1.f + pv : 1.f), mp(v, tp, t, P_SDL) * (1.f / 127.f) * chv[t], mp(v, tp, t, P_SRV) * (1.f / 127.f) * chv[t], mp(v, tp, t, P_SCH) * (1.f / 127.f) * chv[t]};   /* посылы — после фейдера канала (SEL): уровень канала 0 = тишина и в эффектах */
 if (first) for (int i = 0; i < 5; i++) v->rp[i] = tg[i];
 { float gl = v->rp[0], gr = v->rp[1]; const float dl = (tg[0] - gl) * ibl, dr_ = (tg[1] - gr) * ibl;
   const int ti = t - tap_base; const int tapt = (tap_mode == 1 || tap_mode == 2) && ti >= 0 && ti < TAPN;
   float *tl = tapt ? TL[ti] : NULL, *tr = tapt ? TRK_R[ti] : NULL; float pl = 0.f, pr = 0.f;
   for (int i = 0; i < bl; i++) { float y = trn_on ? X[i] * TG[i] : X[i], l = y * gl, r = y * gr; L[i] += l; R[i] += r; if (tl) { tl[i] += l; tr[i] += r; }
    { const float al = fabsf(l), ar = fabsf(r); if (al > pl) pl = al; if (ar > pr) pr = ar; }
    gl += dl; gr += dr_; }
   if (pl > vu_env[t][0]) { vu_env[t][0] = pl; vu_hold[t][0] = pl; vu_hold_n[t][0] = VU_HOLD_N; }
   if (pr > vu_env[t][1]) { vu_env[t][1] = pr; vu_hold[t][1] = pr; vu_hold_n[t][1] = VU_HOLD_N; } }
 { for (int q = 0; q < 3; q++) { const float s0 = v->rp[2 + q], s1 = tg[2 + q]; if (s0 == 0.f && s1 == 0.f) continue;
    if (dst) PBf[dst - 1][q] = 1;
    else { if (q == 0) bus_d = 1; else if (q == 1) bus_v = 1; else bus_c = 1; }
    float g = s0; const float d = (s1 - g) * ibl; float *B = S[q]; for (int i = 0; i < bl; i++) { B[i] += X[i] * g; g += d; } } }
 for (int i = 0; i < 5; i++) v->rp[i] = tg[i];
 v->lvp[0] = lvl; v->lvp[1] = lvl2; if (on1) v->pwp[0] = pw[0]; if (on2) v->pwp[1] = pw[1];

 if (drum_end) v->act = 0;   /* ударный голос свободен: следующий удар стартует новым голосом (сброс модели, атака с нуля) */
}

/* ------------------------------------------------------------------------------------------ FX ---- */
#define DLY_N 44104                    /* ~1.0 s int16: те же байты пула, что 22050 float (0.5 с) */
static WORM_POOL int16_t dly_buf[DLY_N]; static int dly_w; static float dly_lp, dly_cur, dly_old; static int dly_tail, dly_fade;
static __attribute__((noinline)) float dly_tap(float cur, int w){ float rp = (float)w - cur; rp -= (float)DLY_N * floorf(rp / (float)DLY_N); int i0 = (int)rp; float fr = rp - (float)i0; float a = (float)dly_buf[i0]; return (a + ((float)dly_buf[i0 + 1 >= DLY_N ? 0 : i0 + 1] - a) * fr) * (1.f / 32768.f); }   /* один отвод кольца (нормализация позиции в [0,DLY_N)) */
#define RC0 1116
#define RC1 1277
#define RC2 1422
#define RC3 1557
#define RR0 1021
#define RR1 1177
#define RR2 1309
#define RR3 1393
#define RA0 556
#define RA1 341
#define RB0 337
#define RB1 283
/* 8 гребёнок: левый набор RC*, правый RR* (расстроен на 6–10% ради decorrelation стерео);
 * вход — 2 allpass-диффузора (rv_a), выход — по одному allpass на сторону (rv_b) */
static WORM_POOL float rv_c[RC0 + RC1 + RC2 + RC3 + RR0 + RR1 + RR2 + RR3], rv_a[RA0 + RA1], rv_b[RB0 + RB1];
static int rv_ci[8], rv_ai[2], rv_bi[2]; static float rv_lp[8]; static int rv_tail;
static const int rv_len[8] = {RC0, RC1, RC2, RC3, RR0, RR1, RR2, RR3}, rv_off[8] = {0, RC0, RC0 + RC1, RC0 + RC1 + RC2, RC0 + RC1 + RC2 + RC3, RC0 + RC1 + RC2 + RC3 + RR0, RC0 + RC1 + RC2 + RC3 + RR0 + RR1, RC0 + RC1 + RC2 + RC3 + RR0 + RR1 + RR2};
#define CH_N 2048
static WORM_POOL float ch_buf[CH_N]; static int ch_w, ch_tail; static uint32_t ch_ph;
static int clk_n; static float clk_f, clk_v; static uint32_t clk_ph;
static float dcx[2], dcy[2], lim_g = 1.f, lim_pk = 0.f, lim_gmin = 1.f; static int lim_hold;   /* лимитер: удерживаемый пик, остаток удержания (сэмплы), самое низкое усиление с прошлого опроса */
int worm_synth_lim_take(void) { const float g = lim_gmin; lim_gmin = 1.f; return g >= .999f ? 0 : (int)(-logf(g) * 86.8589f + .5f); }   /* самое сильное сжатие лимитера с прошлого вызова, 0.1 дБ (экран BPM, LIM) */

void worm_synth_click(int acc, int vol) { clk_n = 2200; clk_f = acc ? 1500.f : 1000.f; clk_v = vol * (1.f / 127.f) * .4f; clk_ph = 0; }

void worm_synth_init(void) {
 age_ctr = 0;   /* воспроизводимость: rng голосов (фазы FM при PHRT OFF) не зависит от прошлых прогонов */
 memset(V, 0, sizeof V); memset(fm_pend, 0, sizeof fm_pend); memset(aut_on, 0, sizeof aut_on); memset(lfo_mod, 0, sizeof lfo_mod); memset(lph, 0, sizeof lph); memset(lfo_v, 0, sizeof lfo_v);
 for (int t = 0; t < NTRK; t++) { aut_key_step[t] = -1; chv[t] = 1.f; last_f[t] = 0.f; edst[t] = -1; for (int i = 0; i < NLFO; i++) { lfo_on[t][i] = 1; lfo_holdv[t][i] = 0.f; ldst[t][i] = -1; ldx[t][i][0] = ldx[t][i][1] = -1; } }
 memset(dly_buf, 0, sizeof dly_buf); memset(rv_c, 0, sizeof rv_c); memset(rv_a, 0, sizeof rv_a); memset(rv_b, 0, sizeof rv_b); memset(ch_buf, 0, sizeof ch_buf);   /* .pool is not cleared */
 memset(rv_ci, 0, sizeof rv_ci); memset(rv_ai, 0, sizeof rv_ai); memset(rv_bi, 0, sizeof rv_bi); memset(rv_lp, 0, sizeof rv_lp); dly_cur = 0.f; dly_old = 0.f; dly_fade = 0;
#if WORM_COMB
 memset(comb_buf, 0, sizeof comb_buf); memset(comb_tail, 0, sizeof comb_tail); memset(comb_w, 0, sizeof comb_w); memset(comb_on, 0, sizeof comb_on);   /* .pool не обнуляется */
#endif
 memset(vcost, 0, sizeof vcost); smp_m = 0;
 memset(vu_env, 0, sizeof vu_env); memset(vu_hold, 0, sizeof vu_hold); memset(vu_hold_n, 0, sizeof vu_hold_n);
 dly_w = 0; dly_lp = 0.f; dly_tail = rv_tail = ch_tail = 0; ch_w = 0; ch_ph = 0; clk_n = 0; dcx[0] = dcx[1] = dcy[0] = dcy[1] = 0.f; lim_g = 1.f; lim_pk = 0.f; lim_hold = 0; lim_gmin = 1.f;
 worm_patch_default(PP);
}

/* суммарная LFO-модуляция FX-параметра id от всех дорожек (та же сумма, что применяет fxp) — для индикатора на экране FX */
float worm_fx_mod(int id) {
 float m = 0.f;
 for (int t = 0; t < NTRK; t++) for (int i = 0; i < NLFO; i++) if (ldst[t][i] == id) m += lfo_v[t][i];
 return m;
}
/* FX parameter with the LFO modulation of every track (full-range, like every other DEST) */
static float fxp(int id) {
 return fclamp(PP[id] + worm_fx_mod(id) * (float)(worm_pinfo[id].mx - worm_pinfo[id].mn), (float)worm_pinfo[id].mn, (float)worm_pinfo[id].mx);
}

/* ------------------------------------------------------------------------------------ два ядра ----
 * Блок (64 сэмпла) делится на две фазы, между которыми ядра синхронизируются (job + wait):
 *   1) голоса: старшие активные — на CPU1 (в свои PB[]), остальные на CPU0;
 *   2) FX: reverb (самый тяжёлый, своё состояние) — на CPU1; delay, chorus и слияние шин — на CPU0;
 *      потом CPU0 складывает возвраты в исходном порядке и ведёт мастер/лимитер (последовательная часть).
 * Порядок сложения float везде тот же, что на одном ядре, поэтому звук совпадает бит в бит при любом разбиении.
 * Разбиение голосов подбирается по ЗАМЕРЕННОЙ стоимости (таймер 24 МГц, EMA на голос), без таймера — поровну. */
uint32_t (*worm_clk)(void);                       /* тики для замера (plat_ticks24); NULL — баланс по числу голосов */

/* возврат reverb (CPU1 пишет, CPU0 читает после wait) и возвраты delay / chorus (CPU0) */
static float RVL[BL], RVR[BL], FDL[BL], FDR[BL], CVL[BL];
static float rv_rfb, rv_rdm, rv_rmx; static int rv_bl;   /* параметры блока для задачи reverb (ставит CPU0 до job) */
/* откат reverb: блок пишет по bl позиций в каждой линии (2 входных allpass + 8 comb + 2 выходных), начиная с их индексов.
 * RVS — в пуле: в .bss места нет, а снимок нужен только здесь */
static WORM_POOL float RVS[12][BL]; static float rvs_lp[8]; static int rvs_ci[8], rvs_ai[2], rvs_bi[2]; static volatile uint8_t rv_snap;

static void rv_save(int bl) {
 for (int c = 0; c < 8; c++) { const float *b = rv_c + rv_off[c]; int p = rv_ci[c]; rvs_ci[c] = p; rvs_lp[c] = rv_lp[c];
  for (int k = 0; k < bl; k++) { RVS[c][k] = b[p]; if (++p >= rv_len[c]) p = 0; } }
 for (int a = 0; a < 2; a++) { const float *b = rv_a + (a ? RA0 : 0); int p = rv_ai[a]; rvs_ai[a] = p;
  for (int k = 0; k < bl; k++) { RVS[8 + a][k] = b[p]; if (++p >= (a ? RA1 : RA0)) p = 0; } }
 for (int a = 0; a < 2; a++) { const float *b = rv_b + (a ? RB0 : 0); int p = rv_bi[a]; rvs_bi[a] = p;
  for (int k = 0; k < bl; k++) { RVS[10 + a][k] = b[p]; if (++p >= (a ? RB1 : RB0)) p = 0; } }
}
static void rv_restore(int bl) {
 for (int c = 0; c < 8; c++) { float *b = rv_c + rv_off[c]; int p = rvs_ci[c]; rv_ci[c] = p; rv_lp[c] = rvs_lp[c];
  for (int k = 0; k < bl; k++) { b[p] = RVS[c][k]; if (++p >= rv_len[c]) p = 0; } }
 for (int a = 0; a < 2; a++) { float *b = rv_a + (a ? RA0 : 0); int p = rvs_ai[a]; rv_ai[a] = p;
  for (int k = 0; k < bl; k++) { b[p] = RVS[8 + a][k]; if (++p >= (a ? RA1 : RA0)) p = 0; } }
 for (int a = 0; a < 2; a++) { float *b = rv_b + (a ? RB0 : 0); int p = rvs_bi[a]; rv_bi[a] = p;
  for (int k = 0; k < bl; k++) { b[p] = RVS[10 + a][k]; if (++p >= (a ? RB1 : RB0)) p = 0; } }
}

/* reverb блока: 2 входных allpass-диффузора -> 8 comb с затуханием (левый набор + расстроенный правый)
 * -> по выходному allpass на сторону. Стерео — из decorrelated comb-наборов, не из суммы/разности. */
static void rv_core(int bl, int snap) {
 if (snap) { rv_save(bl); rv_snap = 1; }
 const float rfb = rv_rfb, rdm = rv_rdm, rmx = rv_rmx;
 for (int s = 0; s < bl; s++) { float in = BV[s] * .15f, sumL = 0.f, sumR = 0.f;
  for (int a = 0; a < 2; a++) { float *buf = rv_a + (a ? RA0 : 0); int *ix = &rv_ai[a]; float bo = buf[*ix]; float y = bo - in; buf[*ix] = in + bo * .5f; in = y; if (++*ix >= (a ? RA1 : RA0)) *ix = 0; }
  for (int c = 0; c < 8; c++) { float *buf = rv_c + rv_off[c]; int *ix = &rv_ci[c]; float o = buf[*ix];
   rv_lp[c] += (1.f - rdm) * (o - rv_lp[c]); buf[*ix] = in + rv_lp[c] * rfb + 1e-18f; if (++*ix >= rv_len[c]) *ix = 0;
   if (c < 4) sumL += o; else sumR += o; }
  float l = sumL * .5f, r = sumR * .5f;
  { float *buf = rv_b; int *ix = &rv_bi[0]; float bo = buf[*ix]; float y = bo - l; buf[*ix] = l + bo * .5f; l = y; if (++*ix >= RB0) *ix = 0; }
  { float *buf = rv_b + RB0; int *ix = &rv_bi[1]; float bo = buf[*ix]; float y = bo - r; buf[*ix] = r + bo * .5f; r = y; if (++*ix >= RB1) *ix = 0; }
  RVL[s] = l * rmx; RVR[s] = r * rmx; }
}
static void rv_job(uint32_t arg) { (void)arg; rv_core(rv_bl, 1); }

/* голоса CPU1: снимок состояния (для отката), нули в свои PB[], расчёт, замер. Всё на CPU1 — CPU0 это время не тратит. */
static void smp_voices(int snap) {
 int j = 0;
 for (int i = 0; i < NVOICE; i++) if (smp_mask & (1u << i)) {
  const int k = j++;                                    /* слот: порядковый номер среди голосов CPU1 (SM[k], PB[k]) */
  if (snap) { SM[k] = V[i]; smp_snap = (uint8_t)(smp_snap | (1u << i)); }
  memset(PB[k], 0, sizeof PB[k]); memset(PBf[k], 0, sizeof PBf[k]);
  const uint32_t t0 = worm_clk ? worm_clk() : 0;
  voice_run(&V[i], smp_bl, k + 1, i);
  if (worm_clk) vcost_new[i] = worm_clk() - t0;
 }
}
static void smp_job(uint32_t arg) { (void)arg; smp_voices(1); }

/* Сколько СТАРШИХ активных голосов отдать CPU1: минимум max(CPU0, CPU1) по оценкам стоимости. Только старшие (суффикс) —
 * тогда суммы CPU1 прибавляются после голосов CPU0, в исходном порядке. Неизвестная стоимость = среднее известных;
 * без замеров все голоса равны (поровну). Гистерезис 10 %: разбиение не дёргается от шума замеров. */
static int smp_pick(const int *act, int n) {
 uint32_t c[NVOICE], sum = 0; int known = 0;
 for (int q = 0; q < n; q++) { c[q] = vcost[act[q]]; if (c[q]) { sum += c[q]; known++; } }
 const uint32_t avg = known ? sum / (uint32_t)known : 1u;
 sum = 0; for (int q = 0; q < n; q++) { if (!c[q]) c[q] = avg; sum += c[q]; }
 const int cap = n < NVOICE / 2 ? n : NVOICE / 2;     /* CPU1 не больше половины: так хватает SM[] и CPU0 остаётся FX */
 uint32_t pred[NVOICE / 2 + 1], hi = 0; pred[0] = sum;
 for (int m = 1; m <= cap; m++) { hi += c[n - m]; const uint32_t lo = sum - hi; pred[m] = lo > hi ? lo : hi; }
 int bm = 0; for (int m = 1; m <= cap; m++) if (pred[m] < pred[bm]) bm = m;
 const int cur = smp_m < cap ? smp_m : cap;
 if (bm != cur && pred[bm] * 10u >= pred[cur] * 9u) bm = cur;
 return bm;
}

void worm_synth_smp_info(int *m, uint32_t *a0, uint32_t *w1, uint32_t *w2) {   /* для отладки: разбиение и ожидания CPU0 (тики 24 МГц) */
 if (m) *m = smp_m; if (a0) *a0 = st_a0; if (w1) *w1 = st_w1; if (w2) *w2 = st_w2;
}

void worm_synth_render(int16_t *out, int frames) {
 for (int n = 0; n < frames; n += BL) {
  const int bl = frames - n < BL ? frames - n : BL;
  /* VU: спад за блок; планка пика сначала стоит, потом опускается. Голоса ниже только поднимают уровень. */
  for (int q = 0; q < NTRK; q++) for (int c = 0; c < 2; c++) {
   vu_env[q][c] *= VU_REL;
   if (vu_hold_n[q][c]) vu_hold_n[q][c]--; else vu_hold[q][c] *= VU_HOLD_REL; }
  aut_block(); lfo_block(bl);
  for (int t = 0; t < NTRK; t++) chv[t] += (PP[P_C0L + t] * .01f - chv[t]) * .25f;
  memset(BL_L, 0, sizeof(float) * bl); memset(BR_, 0, sizeof(float) * bl); memset(BD, 0, sizeof(float) * bl); memset(BV, 0, sizeof(float) * bl); memset(BC, 0, sizeof(float) * bl);
  bus_d = bus_v = bus_c = 0;
  if (tap_mode == 1 || tap_mode == 2) for (int t = 0; t < TAPN; t++) { memset(TL[t], 0, bl * sizeof(float)); memset(TRK_R[t], 0, bl * sizeof(float)); }
  /* ---- фаза 1: голоса. CPU1 берёт старших из активных (число — smp_pick), остальные считает CPU0 ---- */
  smp_mask = 0; smp_snap = 0;
  int act[NVOICE], n_act = 0, m1 = 0;
  for (int i = 0; i < NVOICE; i++) { if (V[i].act) act[n_act++] = i; else vcost[i] = 0; }
  uint32_t (*const clk)(void) = worm_smp_run ? worm_clk : 0;
  if (worm_smp_run && n_act >= 2) m1 = smp_pick(act, n_act);
  smp_m = m1;
  for (int q = n_act - m1; q < n_act; q++) smp_mask = (uint8_t)(smp_mask | (1u << act[q]));
  smp_bl = bl;
  const int two = smp_mask ? worm_smp_run(smp_job, 0) : 0;       /* 1 = ушла на CPU1; 0 — всё считает CPU0 */
  const uint32_t tA = clk ? clk() : 0;
  for (int q = 0; q < n_act; q++) { const int i = act[q];
   if (two && (smp_mask & (1u << i))) continue;
   const uint32_t t0 = clk ? clk() : 0;
   voice_run(&V[i], bl, 0, i);
   if (clk) { const uint32_t d = clk() - t0; vcost[i] = vcost[i] ? (vcost[i] * 3u + d) >> 2 : d | 1u; } }
  const uint32_t tB = clk ? clk() : 0;
  if (two) {
   if (worm_smp_wait && worm_smp_wait() != 0) {          /* задача брошена/не доказана: вернуть состояние и пересчитать на CPU0 */
    int j = 0;
    for (int i = 0; i < NVOICE; i++) if (smp_mask & (1u << i)) { if (smp_snap & (1u << i)) V[i] = SM[j]; j++; }
    smp_voices(0);
   } else if (clk) for (int i = 0; i < NVOICE; i++) if (smp_mask & (1u << i)) { const uint32_t d = vcost_new[i]; vcost[i] = vcost[i] ? (vcost[i] * 3u + d) >> 2 : d | 1u; }
  }
  const uint32_t tC = clk ? clk() : 0; st_a0 = tB - tA; st_w1 = tC - tB;
  /* частичные суммы CPU1 — по маске submit, а не по текущему act: голос мог завершить release внутри блока и погаснуть, но его
   * последний вклад всё равно должен попасть в шину. Сначала шина reverb (чтобы CPU1 сразу взял reverb), остальное — пока он считает. */
  if (two) for (int i = 0, k = 0; i < NVOICE; i++) if (smp_mask & (1u << i)) {
   for (int s = 0; s < bl; s++) BV[s] += PB[k][3][s];
   if (PBf[k][1]) bus_v = 1;
   k++;
  }

  /* ---- фаза 2: FX. reverb -> CPU1; delay + chorus + слияние остальных шин -> CPU0 ---- */
  /* reverb: 4 damped combs + 2 allpasses, stereo from comb sum / difference */
  const float rdec = fxp(P_RDC) * (1.f / 127.f), rdmp = fxp(P_RDM) * (1.f / 127.f), rsz = fxp(P_RSZ) * (1.f / 127.f), rmx = fxp(P_RMX) * (1.f / 127.f);
  const float rfb = .7f + rdec * .28f * (.6f + .4f * rsz), rdm = .05f + rdmp * .85f;
  if (bus_v) rv_tail = (int)(5.f * (float)RC3 / (float)WORM_FS / (-logf(rfb)) * (float)WORM_FS) + 2048;   /* 5 постоянных времени (~-43 дБ) — хвост не обрывается на слышимом уровне */
  const int run_v = bus_v || rv_tail > 0; if (!bus_v && rv_tail > 0) rv_tail -= bl;
  const float rvfade = bus_v ? 1.f : (rv_tail > 0 ? (rv_tail < 8192 ? rv_tail * (1.f / 8192.f) : 1.f) : 0.f);   /* последние ~185 мс — линейный фейд в ноль вместо рубки */
  rv_rfb = rfb; rv_rdm = rdm; rv_rmx = rmx * rvfade; rv_bl = bl; rv_snap = 0;
  int two2 = 0;
  if (run_v) { two2 = worm_smp_run ? worm_smp_run(rv_job, 0) : 0; if (!two2) rv_core(bl, 0); }
  if (two) for (int i = 0, k = 0; i < NVOICE; i++) if (smp_mask & (1u << i)) {
   for (int s = 0; s < bl; s++) { BL_L[s] += PB[k][0][s]; BR_[s] += PB[k][1][s]; BD[s] += PB[k][2][s]; BC[s] += PB[k][4][s]; }
   if (PBf[k][0]) bus_d = 1;
   if (PBf[k][2]) bus_c = 1;
   k++;
  }

  /* ---- delay: tempo-synced fractional tap, smoothed toward the target (no zipper when BPM/TIME moves),
   * второй отвод от того же кольца (время + половина, кламп 2048) — стерео-отскок без второй линии;
   * ОС — с правого отвода (ping-pong), через тот же LPF + мягкое насыщение.
   * Кольцо int16: 44104 сэмпла (~1.0 с) в тех же байтах пула, что 0.5 с float — деления 1/4 и 1/2
   * при типовых BPM не складываются в одно время ---- */
  float tm;   /* XT с LFO-модуляцией (fxp): sync — интерполяция между делениями worm_dly_sync, free — та же экспонента по дробному значению */
  { const float xtf = fxp(P_XT);
    if (xtf < (float)WORM_DLY_SYNC_N) {
      float xi = xtf < 0.f ? 0.f : xtf;
      int i0 = (int)xi; if (i0 > WORM_DLY_SYNC_N - 2) i0 = WORM_DLY_SYNC_N - 2;
      float fr = xi - (float)i0; if (fr < 0.f) fr = 0.f; if (fr > 1.f) fr = 1.f;
      tm = 60.f / W.bpm * (worm_dly_sync[i0] + (worm_dly_sync[i0 + 1] - worm_dly_sync[i0]) * fr);
      while (tm > (float)(DLY_N - 2) * (1.f / (float)WORM_FS)) tm *= .5f;
    } else tm = worm_delay_free((int)(xtf + .5f)); }
  const float dtgt = tm * (float)WORM_FS < 1.f ? 1.f : tm * (float)WORM_FS;
  const float dfb = fxp(P_XFB) * (1.f / 127.f) * .9f, xmx = fxp(P_XMX) * (1.f / 127.f);
  const float dlpa = fclamp((20.f + fxp(P_XFL) * (1.f / 127.f) * 19000.f) * (PI2 / (float)WORM_FS), .001f, 1.f);
  if (bus_d) { float nrep = dfb > .001f ? fclamp(9.2f / -logf(dfb) + 1.f, 1.f, 40.f) : 1.f; dly_tail = (int)(dtgt * nrep) + 1024; }
  const int run_d = bus_d || dly_tail > 0; if (!bus_d && dly_tail > 0) dly_tail -= bl;
  if (!run_d) { dly_cur = dtgt; dly_old = dtgt; dly_fade = 0; }   /* тишина — сразу на цель */
  else if (fabsf(dtgt - dly_cur) > 1.f) {   /* время уехало (ручка/HOME): кроссфейд отводов на 512 сэмплов вместо скачка позиции — без щелчка */
   float eff = dly_cur;
   if (dly_fade > 0) { float a = 1.f - (float)dly_fade * (1.f / 512.f); eff = dly_old + (dly_cur - dly_old) * a; }
   dly_old = eff; dly_cur = dtgt; dly_fade = 512;
   if (dly_old == dly_cur) dly_fade = 0;
  }
  if (run_d) {
   float spread = dly_cur * .5f < 2048.f ? dly_cur * .5f : 2048.f;
   float spread0 = dly_old * .5f < 2048.f ? dly_old * .5f : 2048.f;
   { const float room = (float)(DLY_N - 2) - dly_cur, room0 = (float)(DLY_N - 2) - dly_old;   /* правый отвод не выходит за кольцо: иначе modulo-подстановка читает свежий сигнал вместо эха */
     if (spread > room) spread = room < 0.f ? 0.f : room;
     if (spread0 > room0) spread0 = room0 < 0.f ? 0.f : room0; }
   const int fading = dly_fade > 0;
   const float fa0 = fading ? 1.f - (float)dly_fade * (1.f / 512.f) : 1.f;
   for (int s = 0; s < bl; s++) {
    float tl = dly_tap(dly_cur, dly_w), tr = dly_tap(dly_cur + spread, dly_w);
    if (fading) { float a = fa0 + (float)s * (1.f / 512.f); if (a > 1.f) a = 1.f;
     float tl0 = dly_tap(dly_old, dly_w), tr0 = dly_tap(dly_old + spread0, dly_w);
     tl = tl0 * (1.f - a) + tl * a; tr = tr0 * (1.f - a) + tr * a; }
    dly_lp += dlpa * (tr - dly_lp);   /* ping-pong: ОС — с правого (дальнего) отвода, повторы чередуют L/R */
    float fbv = dfb * dly_lp; fbv *= 1.f / (1.f + .3f * fabsf(fbv));   /* мягкое насыщение ОС: теплее и без самовозбуждения */
    dly_buf[dly_w] = tap16(BD[s] + fbv); if (++dly_w >= DLY_N) dly_w = 0;   /* int16-кольцо: мягкий клип на записи, без denormal */
    FDL[s] = tl * xmx; FDR[s] = tr * xmx;
   }
   if (fading) { dly_fade -= bl; if (dly_fade <= 0) { dly_fade = 0; dly_old = dly_cur; } }
  }
  /* ---- chorus ---- */
  const float cbase = (.005f + fxp(P_CDL) * (1.f / 127.f) * .02f) * (float)WORM_FS, cdep = fxp(P_CDP) * (1.f / 127.f) * .008f * (float)WORM_FS, cmx = fxp(P_CMX) * (1.f / 127.f);
  const uint32_t cinc = (uint32_t)(int32_t)((fxp(P_CRT) * (1.f / 20.f) + .1f) * (1.f / (float)WORM_FS) * 4294967296.f);
  if (bus_c) ch_tail = CH_N;
  const int run_c = bus_c || ch_tail > 0; if (!bus_c && ch_tail > 0) ch_tail -= bl;
  if (run_c) for (int s = 0; s < bl; s++) {
   ch_buf[ch_w] = BC[s]; ch_ph += cinc; float cd = cbase + psin((int32_t)ch_ph) * cdep, cp = (float)ch_w - cd; if (cp < 0.f) cp += (float)CH_N;
   int ci = (int)cp; float cf = cp - (float)ci; float cv = ch_buf[ci & (CH_N - 1)] * (1.f - cf) + ch_buf[(ci + 1) & (CH_N - 1)] * cf; ch_w = (ch_w + 1) & (CH_N - 1);
   CVL[s] = cv * cmx; }

  /* ---- reverb готов: откат состояния, если CPU1 отказал посреди задачи ---- */
  const uint32_t tD = clk ? clk() : 0;
  if (two2 && worm_smp_wait && worm_smp_wait() != 0) {
   if (rv_snap) rv_restore(bl);
   rv_core(bl, 0);
  }
  st_w2 = clk ? clk() - tD : 0;

  /* ---- сложение возвратов в исходном порядке (delay, reverb, chorus, click), мастер, DC-блок ---- */
  float pk = 0.f; static float OL[BL], OR_[BL];
  for (int s = 0; s < bl; s++) {
   float l = BL_L[s], r = BR_[s], fxdl = 0.f, fxdr = 0.f, fxvl = 0.f, fxvr = 0.f, fxcl = 0.f, fxcr = 0.f;
   if (run_d) { const float fdl = FDL[s], fdr = FDR[s]; l += fdl; r += fdr; fxdl = fdl; fxdr = fdr; }
   if (run_v) { fxvl = RVL[s]; fxvr = RVR[s]; l += fxvl; r += fxvr; }
   if (run_c) { fxcl = fxcr = CVL[s]; l += fxcl; r += fxcr; }
   if (clk_n > 0) { clk_ph += (uint32_t)(int32_t)(clk_f * (1.f / (float)WORM_FS) * 4294967296.f); float k = clk_v * psin((int32_t)clk_ph) * ((float)(--clk_n) * (1.f / 2200.f)); l += k; r += k; }
   if (tap_mode) { int ti = out_off + n + s; if (ti < OUTMAX) { int16_t *q = &TAP[ti * 8];
     if (tap_mode != 3) { for (int t = 0; t < TAPN; t++) { q[2 * t] = tap16(TL[t][s]); q[2 * t + 1] = tap16(TRK_R[t][s]); } q[6] = 0; q[7] = 0; }
     else { q[0]=tap16(fxdl); q[1]=tap16(fxdr); q[2]=tap16(fxvl); q[3]=tap16(fxvr); q[4]=tap16(fxcl); q[5]=tap16(fxcr); q[6]=0; q[7]=0; } } }
   l *= worm_master; r *= worm_master;
   { float yl = l - dcx[0] + .9995f * dcy[0]; dcx[0] = l; dcy[0] = yl; l = yl; float yr = r - dcx[1] + .9995f * dcy[1]; dcx[1] = r; dcy[1] = yr; r = yr; }
   OL[s] = l; OR_[s] = r; { float a = fabsf(l), b = fabsf(r); if (a > pk) pk = a; if (b > pk) pk = b; }
  }
  { const float p2 = worm_lfx_block(OL, OR_, bl); if (p2 >= 0.f) pk = p2; }   /* LIVE: эффекты мастера (idle = ничего не меняют) */
  /* ---- limiter: пик блока удерживается ~20 мс (дольше полупериода баса 41 Гц), потом плавно (~120 мс) возвращается к текущему;
   * усиление = потолок / удерживаемый пик. Раньше усиление отпускалось на 2% за блок (~70 мс), т.е. быстрее полупериода баса:
   * оно «качалось» внутри такта волны — THD 3-5% (-35..-26 дБ) на басу, это и были хрипы (в USB-записи, где уровень полный).
   * Атака: за первые 6 сэмплов блока; мягкое колено ловит остаток ---- */
  const float ceil_ = .89f;
  if (pk >= lim_pk) { lim_pk = pk; lim_hold = 880; }
  else if (lim_hold > 0) lim_hold -= bl;
  else { const float k = (float)bl * (1.f / 5300.f); lim_pk += (pk - lim_pk) * (k < 1.f ? k : 1.f); }
  const float need = lim_pk > ceil_ ? ceil_ / lim_pk : 1.f;
  const float g0 = lim_g, g1 = need;
  lim_g = g1; if (g1 < lim_gmin) lim_gmin = g1;
  { const int rl = bl < 6 ? bl : 6; const float gd = (g1 - g0) * (1.f / (float)rl); float g = g0;
   for (int s = 0; s < bl; s++) { if (s < rl) g += gd; else g = g1;
    const float l = sknee(OL[s] * g), r = sknee(OR_[s] * g);
    const int oi = out_off + n + s;
    if (oi < OUTMAX) { OUT24[oi * 2] = (int32_t)(l * 8388607.f); OUT24[oi * 2 + 1] = (int32_t)(r * 8388607.f); }
    if (ms_i16) { out[(n + s) * 2] = (int16_t)(int)(l * 32767.f); out[(n + s) * 2 + 1] = (int16_t)(int)(r * 32767.f); } } }
 }
}
