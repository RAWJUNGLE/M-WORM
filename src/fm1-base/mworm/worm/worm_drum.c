/* FM-DRUM и MD: таблицы параметров и DSP ударных (см. worm_drum.h). Per sample — только умножения/сложения; exp/pow — раз на блок. */
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "worm.h"
#include "worm_drum.h"
#define FS 44100.f
#define IFS (1.f / 44100.f)
#define K31 (1.f / 2147483648.f)

/* ------------------------------------------------------------------ таблицы параметров ---- */
/* kind: 'F' частота (экспонента, следует за нотой), 'H' частота фильтра (экспонента), 'T' время, с (экспонента),
 * 'R' отношение (экспонента), 'L' линейно a..b, ' ' ручки нет. def — физическое значение по умолчанию. */
typedef struct { const char *lb; char kind; float a, b, def; } kd_t;
typedef struct { const char *nm; kd_t k[DR_NK]; float hpf; } dm_t;
#define U_ {"-", ' ', 1, 2, 1}
static const dm_t FDM[DR_FD_NM] = {
 {"BD",  {{"FREQ",'F',30,200,55},{"DEC",'T',.05f,2,.35f},{"MFRQ",'R',.25f,8,1},{"MDPT",'L',0,2.5f,.5f},{"MDEC",'T',.004f,.3f,.04f},{"MFB",'L',0,1,.5f},{"FENV",'L',0,6,2.5f},{"FDEC",'T',.004f,.2f,.03f}}, 0},
 {"SD",  {{"FREQ",'F',120,500,190},{"DEC",'T',.04f,.6f,.12f},{"MFRQ",'R',.25f,8,2.3f},{"MDPT",'L',0,2.5f,.6f},{"MDEC",'T',.004f,.2f,.03f},{"NOIS",'L',0,1,.6f},{"NDEC",'T',.03f,.5f,.16f},{"NHPF",'H',800,9000,3500}}, 0},
 {"TOM", {{"FREQ",'F',60,500,120},{"DEC",'T',.08f,1,.4f},{"MFRQ",'R',.25f,8,1.4f},{"MDPT",'L',0,2.5f,.5f},{"MDEC",'T',.004f,.2f,.03f},{"FENV",'L',0,4,1},{"FDEC",'T',.004f,.2f,.04f},{"PHAS",'L',0,1,.3f}}, 0},
 {"CLAP",{{"FREQ",'F',400,3000,900},{"MFRQ",'R',.25f,8,1.7f},{"MDPT",'L',0,2.5f,1.5f},{"MDEC",'T',.004f,.2f,.02f},{"PDEC",'T',.002f,.03f,.008f},{"DEC",'T',.04f,.6f,.18f},{"NUM",'L',1,6,4},{"SPRD",'T',.004f,.03f,.011f}}, 600},
 {"RIM", {{"FRQB",'F',300,3000,1300},{"DECB",'T',.004f,.08f,.012f},{"MDPB",'L',0,2.5f,1},{"FRQA",'F',80,600,220},{"DECA",'T',.02f,.4f,.09f},{"MDPA",'L',0,2.5f,.5f},{"LEVA",'L',0,1,.6f},{"MDEC",'T',.004f,.2f,.02f}}, 300},
 {"COWB",{{"FREQ",'F',200,1500,540},{"DEC",'T',.05f,1.2f,.35f},{"MFRQ",'R',.25f,8,1},{"MDPT",'L',0,2.5f,1.2f},{"MDEC",'T',.004f,.3f,.05f},{"FB",'L',0,1,.8f},{"SHRP",'L',0,1,.5f},{"DETN",'L',1.2f,1.8f,1.48f}}, 0},
 {"CYMB",{{"FREQ",'F',80,800,300},{"DEC",'T',.03f,2.5f,.5f},{"MFRQ",'R',.25f,8,1.2f},{"MDPT",'L',0,2.5f,1.2f},{"MDEC",'T',.004f,.3f,.1f},{"FB",'L',0,1,.7f},{"SAT",'L',0,1,.3f},{"SPRD",'L',.3f,1.7f,1}}, 5000}};
#define TWO(f0,f1,fd,t0,t1,td,sn,no,to,tu,bu,cl) {{"PTCH",'F',f0,f1,fd},{"DEC",'T',t0,t1,td},{"SNAP",'L',0,1,sn},{"NOIS",'L',0,1,no},{"TONE",'L',0,1,to},{"TUNE",'R',.5f,4,tu},{"BUMP",'L',0,3,bu},{"CLIP",'L',0,1,cl}}
#define NOI(g0,g1,gd,t0,t1,td,l,h,pk,mt) {{"GAP",'T',g0,g1,gd},{"DEC",'T',t0,t1,td},{"LFP",'H',800,16000,l},{"HPF",'H',200,12000,h},{"PEAK",'L',0,1,pk},{"MTAL",'L',0,1,mt},{"CLIP",'L',0,1,0},U_}
static const dm_t MDM[DR_MD_NM] = {
 {"BD", {{"PTCH",'F',30,150,50},{"DEC",'T',.08f,1.5f,.4f},{"RAMP",'L',0,4,1.5f},{"RDEC",'T',.004f,.15f,.03f},{"STRT",'L',0,1,.3f},{"NOIS",'L',0,1,.1f},{"HARM",'L',0,1,.2f},{"CLIP",'L',0,1,.1f}}, 0},
 {"SD", TWO(100,500,185,.04f,.6f,.15f,.6f,.2f,.5f,1.6f,.5f,.3f), 0},
 {"XT", TWO(60,500,110,.08f,1,.35f,0,0,.2f,1.5f,.8f,0), 0},
 {"XC", TWO(150,900,330,.05f,.6f,.18f,0,0,.3f,1.5f,.3f,.1f), 0},
 {"RS", TWO(300,3000,1000,.01f,.15f,.04f,.3f,0,.5f,1.7f,0,.8f), 0},
 {"CP", NOI(.004f,.03f,.011f,.04f,.6f,.2f,9000,900,.3f,.1f), 0},
 {"CL", TWO(800,4000,2400,.01f,.2f,.05f,0,0,.2f,1.5f,0,.6f), 0},
 {"CB", TWO(250,1500,560,.05f,.8f,.3f,0,0,.5f,1.48f,0,.9f), 0},
 {"CH", NOI(.0005f,.03f,.001f,.01f,.3f,.05f,12000,6000,.3f,.8f), 0},
 {"OH", NOI(.0005f,.03f,.001f,.15f,1.5f,.5f,12000,6000,.3f,.8f), 0},
 {"CY", NOI(.0005f,.03f,.001f,.5f,3,1.5f,12000,5500,.3f,.9f), 0},
 {"MA", NOI(.004f,.04f,.015f,.01f,.2f,.04f,12000,2500,.2f,.3f), 0}};
static const kd_t HPFD = {"HPF", 'H', 20, 12000, 0};
const uint8_t worm_drum_slot[DR_N] = {P_OW, P_OP, P_OT, P_OD, P_OS, P_OL, P_OP2, P_OT2, P_OD2, P_OS2, P_OL2};

int worm_drum_algo(int a) { return a == ALGO_FD || a == ALGO_MD; }
int worm_drum_nmodel(int a) { return a == ALGO_MD ? DR_MD_NM : DR_FD_NM; }
static const dm_t *dmod(int a, int m) { const int n = worm_drum_nmodel(a); if (m < 0) m = 0; if (m >= n) m = n - 1; return a == ALGO_MD ? &MDM[m] : &FDM[m]; }
const char *worm_drum_mname(int a, int m) { return dmod(a, m)->nm; }
int worm_drum_of(int id) { for (int k = 0; k < DR_N; k++) if (worm_drum_slot[k] == id) return k; return -1; }
void worm_drum_range(int a, int k, int *mn, int *mx) { *mn = 0; *mx = k == 0 ? worm_drum_nmodel(a) - 1 : 127; }
int worm_drum_clamp(int a, int k, int v) { int mn, mx; worm_drum_range(a, k, &mn, &mx); return v < mn ? mn : v > mx ? mx : v; }
static float kvf(const kd_t *d, int v) { const float x = (float)v * (1.f / 127.f); return d->kind == 'L' ? d->a + (d->b - d->a) * x : d->a * expf(logf(d->b / d->a) * x); }
static int kdf(const kd_t *d) { if (d->kind == ' ') return 0; const float x = d->kind == 'L' ? (d->def - d->a) / (d->b - d->a) : logf(d->def / d->a) / logf(d->b / d->a); int v = (int)(x * 127.f + .5f); return v < 0 ? 0 : v > 127 ? 127 : v; }
static const kd_t *kdesc(int a, int k, int m) { return k == 9 ? &HPFD : dmod(a, m)->k + (k - 1); }
const char *worm_drum_label(int a, int k, int m) { if (k == 0) return "MODEL"; if (k == 9) return "HPF"; if (k == 10) return "TUNE"; return kdesc(a, k, m)->kind == ' ' ? "" : kdesc(a, k, m)->lb; }
const char *worm_drum_item(int a, int k, int m) {   /* имя строки в списке DEST (Title Case) */
 static char b[16]; const char *s = worm_drum_label(a, k, m); int n = 0;
 if (k == 0) return "Model"; if (!*s) return "-";
 for (; s[n] && n < 15; n++) b[n] = (char)(n && s[n] >= 'A' && s[n] <= 'Z' ? s[n] + 32 : s[n]); b[n] = 0; return b; }
void worm_drum_fmt(int a, int k, int m, int v, char *o) {
 v = worm_drum_clamp(a, k, v);
 if (k == 0) { strcpy(o, dmod(a, v)->nm); return; }
 if (k == 10) { sprintf(o, "%+d", ((v - 64) * 12 + (v < 64 ? -32 : 32)) / 64); return; }
 if (k == 9 && v < 2) { strcpy(o, "OFF"); return; }
 { const kd_t *d = kdesc(a, k, m); const float x = kvf(d, v);
  switch (d->kind) {
   case 'F': case 'H': if (x >= 1000.f) sprintf(o, "%d.%dk", (int)(x / 1000.f), (int)(x / 100.f) % 10); else sprintf(o, "%d", (int)(x + .5f)); break;
   case 'T': { const int ms = (int)(x * 1000.f + .5f); if (ms >= 1000) sprintf(o, "%d.%ds", ms / 1000, ms / 100 % 10); else sprintf(o, "%dms", ms); break; }
   case 'R': { const int r = (int)(x * 100.f + .5f); sprintf(o, "x%d.%02d", r / 100, r % 100); break; }
   case ' ': strcpy(o, "-"); break;
   default: sprintf(o, "%d%%", (v * 100 + 63) / 127); } } }
/* новая модель: ручки K1..K8 и HPF получают её заводские значения */
void worm_drum_model(int a, int16_t *p, int m) {
 const dm_t *d = dmod(a, m); p[worm_drum_slot[0]] = (int16_t)(m < 0 ? 0 : m >= worm_drum_nmodel(a) ? worm_drum_nmodel(a) - 1 : m);
 for (int k = 0; k < DR_NK; k++) p[worm_drum_slot[k + 1]] = (int16_t)kdf(&d->k[k]);
 { int v = d->hpf <= 20.f ? 0 : kdf(&(kd_t){"HPF", 'H', 20, 12000, d->hpf}); p[worm_drum_slot[9]] = (int16_t)v; } }
void worm_drum_defaults(int a, int16_t *p) { worm_drum_model(a, p, 0); p[worm_drum_slot[10]] = 64; p[P_E0S] = 127; }   /* ENV голоса у ударных не работает; E0S оставлен полным для совместимости банков */
void worm_drum_restore(int16_t *p) { for (int k = 0; k < DR_N; k++) p[worm_drum_slot[k]] = worm_pinfo[worm_drum_slot[k]].def; }

/* ------------------------------------------------------------------ DSP ---- */
static inline float psin(int32_t p) { float x = (float)p * K31, y = 4.f * (x - x * fabsf(x)); return y * (.775f + .225f * fabsf(y)); }
static inline float sclip(float x) { x = x < -1.f ? -1.f : x > 1.f ? 1.f : x; return x * (1.5f - .5f * x * x); }
static inline float nz(dr_t *s) { uint32_t x = s->rng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; s->rng = x; return (float)(int32_t)x * K31; }
static inline uint32_t incf(float f) { f *= IFS; if (f < 0.f) f = 0.f; if (f > .49f) f = .49f; return (uint32_t)(int32_t)(f * 4294967296.f); }
static inline uint32_t phadd(float x) { x -= (float)(int32_t)(x + (x > 0.f ? .5f : -.5f)); return (uint32_t)(int32_t)(x * 4294967296.f * .999f); }
static inline float dk(float T) { if (T < 1e-4f) T = 1e-4f; return expf(-6.9078f / (T * FS)); }   /* спад на -60 дБ за T секунд */
static inline float hpa(float f) { return expf(-6.2832f * f * IFS); }
static inline float hp1(float *st, float a, float x) { const float y = a * (st[1] + x - st[0]); st[0] = x; st[1] = y; return y; }
/* пара FM: модулятор (p[2b+1], обратная связь fbm) -> несущая (p[2b], обратная связь fbc); dev — индекс в циклах */
static inline float fmb(dr_t *s, int b, uint32_t ic, uint32_t im, float dev, float fbm, float fbc) {
 /* обратная связь МОДУЛЯТОРА — среднее двух последних выходов (как в DX7): без этого при петлевом усилении < -1 (отрицательный наклон синуса,
  * связь ~0.2 цикла) модулятор уходил в колебание на частоте Найквиста — щелчок «тик» в начале каждого удара FM-DRUM (BD, TOM, SD...).
  * Обратная связь несущей (COWB/CYMB: металлический хаос по замыслу) остаётся прежней. */
 const float fm_ = .5f * (s->fb[2 * b] + s->fb2[2 * b]);
 const float m = psin((int32_t)(s->p[2 * b + 1] + phadd(fm_ * fbm))); s->fb2[2 * b] = s->fb[2 * b]; s->fb[2 * b] = m; s->p[2 * b + 1] += im;
 const float y = psin((int32_t)(s->p[2 * b] + phadd(dev * m + s->fb[2 * b + 1] * fbc))); s->fb[2 * b + 1] = y; s->p[2 * b] += ic; return y; }

void worm_drum_reset(dr_t *s, int a, const float *k) {
 const int m = (int)(k[0] + .5f); const uint32_t seed = s->rng ? s->rng : 0x9E3779B9u; const float pv = s->lastout;
 memset(s, 0, sizeof *s); s->rng = seed;
 /* ретриг поверх слышного хвоста: старое значение держится и за ~0.7 мс переходит в новый удар — без ступеньки (CB: -0.34 -> +0.33 за 3 сэмпла = щелчок) */
 if (pv != 0.f) { s->xv = pv; s->xf = 0.f; } else s->xf = 1.f;   /* pv теперь пост-gain: после fade-блока он мал (gain/64) — порог .002 пропускал кроссфейд и новый удар стартовал ступенькой */
 s->ea = s->eb = s->em = s->ef = s->en = s->es = 1.f;
 /* бочки стартуют с нулевой фазы синуса: старт с пика (1<<30) давал ступеньку от 0 до 1 в первом сэмпле — щелчок на каждом ударе */
 if (a == ALGO_FD && m == 2) s->p[0] = s->p[1] = (uint32_t)(k[8] * (1.f / 127.f) * 1073741824.f); }

#define BLK 64
int worm_drum_gen(float *o, int n, dr_t *s, int a, const float *k, float pf, float g, float dg) {
 float y[BLK];
 if (n <= 0) return s->live < 1.5e-4f;
 if (n > BLK) { int d1 = worm_drum_gen(o, BLK, s, a, k, pf, g, dg); int d2 = worm_drum_gen(o + BLK, n - BLK, s, a, k, pf, g + dg * BLK, dg); return d1 && d2; }
 const int m = (int)(k[0] + .5f) < 0 ? 0 : (int)(k[0] + .5f) >= worm_drum_nmodel(a) ? worm_drum_nmodel(a) - 1 : (int)(k[0] + .5f);
 const dm_t *dm = dmod(a, m); float c[DR_NK];
 for (int i = 0; i < DR_NK; i++) { const kd_t *d = &dm->k[i]; c[i] = d->kind == ' ' ? 0.f : kvf(d, (int)(k[i + 1] + .5f)); if (d->kind == 'F') c[i] *= pf; }
 float live = 0.f; int nh = 0;
 if (a == ALGO_FD) {
  switch (m) {
  case 0: { const float ka = dk(c[1]), km = dk(c[4]), kf = dk(c[7]); const float fb = c[5] * .4f, I = c[3];
   for (int i = 0; i < n; i++) { const float fc = c[0] * (1.f + c[6] * s->ef); const uint32_t ic = incf(fc), im = incf(fc * c[2]);
    y[i] = fmb(s, 0, ic, im, I * s->em, fb, 0.f) * s->ea; s->ea *= ka; s->em *= km; s->ef *= kf; } live = s->ea; break; }
  case 1: { const float ka = dk(c[1]), km = dk(c[4]), kn = dk(c[6]), hn = hpa(c[7]), I = c[3], nl = c[5];
   for (int i = 0; i < n; i++) { const uint32_t ic = incf(c[0]), im = incf(c[0] * c[2]);
    const float nv = hp1(s->f, hn, nz(s)) * nl * s->en;
    y[i] = fmb(s, 0, ic, im, I * s->em, .32f, 0.f) * s->ea + nv * .8f; s->ea *= ka; s->em *= km; s->en *= kn; } live = s->ea + s->en * nl; break; }
  case 2: { const float ka = dk(c[1]), km = dk(c[4]), kf = dk(c[6]), I = c[3], hz = hpa(c[0] * .5f);
   for (int i = 0; i < n; i++) { const float fc = c[0] * (1.f + c[5] * s->ef); const uint32_t ic = incf(fc), im = incf(fc * c[2]);
    y[i] = hp1(s->f + 2, hz, fmb(s, 0, ic, im, I * s->em, .28f, 0.f) * s->ea); s->ea *= ka; s->em *= km; s->ef *= kf; } live = s->ea; break; }
  case 3: { const float km = dk(c[3]), kp = dk(c[4]), kd = dk(c[5]), I = c[2]; const int N = (int)(c[6] + .5f), P = (int)(c[7] * FS);
   for (int i = 0; i < n; i++) { const uint32_t ic = incf(c[0]), im = incf(c[0] * c[1]);
    if (s->bn < N - 1 && ++s->cnt >= P) { s->bn++; s->cnt = 0; s->ea = 1.f; }
    y[i] = fmb(s, 0, ic, im, I * s->em, .4f, 0.f) * s->ea; s->ea *= s->bn < N - 1 ? kp : kd; s->em *= km; } live = s->bn < N - 1 ? 1.f : s->ea; break; }
  case 4: { const float kA = dk(c[4]), kB = dk(c[1]), km = dk(c[7]);
   for (int i = 0; i < n; i++) { const float ya = fmb(s, 0, incf(c[3]), incf(c[3] * 1.5f), c[5] * s->em, .32f, 0.f), yb = fmb(s, 1, incf(c[0]), incf(c[0] * 2.3f), c[2] * s->em, .4f, 0.f);
    y[i] = (ya * s->ea * c[6] + yb * s->eb) * 1.05f; s->ea *= kA; s->eb *= kB; s->em *= km; } live = s->ea + s->eb; break; }
  case 5: { const float k1 = dk(c[1]), k2 = dk(c[1] * .25f), km = dk(c[4]), I = c[3], fc_ = c[5] * .35f, sh = c[6];
   for (int i = 0; i < n; i++) { const uint32_t i0 = incf(c[0]), i1 = incf(c[0] * c[7]);
    const float yy = fmb(s, 0, i0, incf(c[0] * c[2]), I * s->em, 0.f, fc_) + fmb(s, 1, i1, incf(c[0] * c[7] * c[2]), I * s->em, 0.f, fc_);
    y[i] = yy * .45f * ((1.f - sh) * s->ea + sh * s->eb); s->ea *= k1; s->eb *= k2; s->em *= km; } live = s->ea; break; }
  default: { static const float R[4] = {1.f, 1.411f, 1.8f, 2.7f}; const float ka = dk(c[1]), km = dk(c[4]), I = c[3], fc_ = c[5] * .35f, sat = 1.f + 3.f * c[6]; nh = 1;
   uint32_t ic[4], im[4]; for (int q = 0; q < 4; q++) { const float f = c[0] * (1.f + (R[q] - 1.f) * c[7]); ic[q] = incf(f); im[q] = incf(f * c[2]); }
   for (int i = 0; i < n; i++) { float yy = 0.f; for (int q = 0; q < 4; q++) yy += fmb(s, q, ic[q], im[q], I * s->em, 0.f, fc_);
    float e = s->ea * sat; if (e > 1.f) e = 1.f; y[i] = yy * .55f * e; s->ea *= ka; s->em *= km; } live = s->ea; break; }
  }
 } else {   /* ---- MD ---- */
  if (m == 0) {
   const float ka = dk(c[1]), kf = dk(c[3]), ks = dk(.0012f), kn = dk(.014f), strt = c[4], nl = c[5], h = c[6], cl = c[7];
   for (int i = 0; i < n; i++) { const float f = c[0] * (1.f + c[2] * s->ef); float sn = psin((int32_t)s->p[0]); s->p[0] += incf(f);
    sn = sn * (1.f - .3f * h) + h * .5f * (3.f * sn - 4.f * sn * sn * sn);
    float v = sn * s->ea + nz(s) * strt * s->es * .8f + nz(s) * nl * s->en * .5f;
    y[i] = cl > 0.f ? sclip(v * (1.f + cl * 5.f)) * .9f : v; s->ea *= ka; s->ef *= kf; s->es *= ks; s->en *= kn; } live = s->ea;
  } else if (m == 1 || m == 2 || m == 3 || m == 4 || m == 6 || m == 7) {
   const float ka = dk(c[1]), ks = dk(c[1] * .5f), kn = dk(c[1] * .6f), kf = dk(.02f), ha = hpa(4000.f), sn_ = c[2], nl = c[3], to = c[4], cl = c[7];
   for (int i = 0; i < n; i++) { const float f = c[0] * (1.f + c[6] * s->ef);
    const float o1 = psin((int32_t)s->p[0]), o2 = psin((int32_t)s->p[1]); s->p[0] += incf(f); s->p[1] += incf(f * c[5]);
    float v = ((1.f - to) * o1 + to * o2) * s->ea;
    if (sn_ > 0.f) v += hp1(s->f, ha, nz(s)) * sn_ * s->es * .7f;
    if (nl > 0.f) v += nz(s) * nl * s->en * .5f;
    y[i] = cl > 0.f ? sclip(v * (1.f + cl * 6.f)) * .9f : v; s->ea *= ka; s->es *= ks; s->en *= kn; s->ef *= kf; } live = s->ea + s->es * sn_ + s->en * nl;
  } else {   /* группа шума: CP CH OH CY MA */
   static const float SQ[6] = {306.f, 432.f, 512.f, 551.f, 743.f, 826.f};
   const int burst = m == 5 || m == 11, N = m == 5 ? 4 : 2, P = (int)(c[0] * FS), gapS = burst ? 0 : (int)(c[0] * FS);
   const float ka = dk(c[1]), kp = dk(burst ? .006f : .0006f), mt = c[5], cl = c[6];
   uint32_t sqi[6]; for (int q = 0; q < 6; q++) sqi[q] = incf(SQ[q] * pf);
   const float fcl = c[2] > 18000.f ? 18000.f : c[2], g = tanf(3.14159265f * fcl * IFS), q1 = .5f + c[4] * 8.f;
   const float k1 = 1.f / q1, k2 = 1.4142f, a1 = 1.f / (1.f + g * (g + k1)), a2 = g * a1, a3 = g * a2, b1 = 1.f / (1.f + g * (g + k2)), b2 = g * b1, b3 = g * b2;
   const float hv = hpa(c[3]), hf = hpa(600.f), ng = m == 5 ? .95f : m == 8 ? 9.f : m == 9 ? 5.8f : m == 10 ? 5.6f : 1.6f;   /* выравнивание уровней группы шума */
   for (int i = 0; i < n; i++) {
    float e;
    if (burst) { if (s->bn < N - 1 && ++s->cnt >= P) { s->bn++; s->cnt = 0; s->ea = 1.f; } e = s->ea; s->ea *= s->bn < N - 1 ? kp : ka; }
    else { if (s->cnt < gapS) { s->cnt++; e = s->es; } else { e = s->ea; s->ea *= ka; } s->es *= kp; if (s->es > e) e = s->es; }
    float sq = 0.f; for (int q = 0; q < 6; q++) { sq += (int32_t)s->p[q] >= 0 ? 1.f : -1.f; s->p[q] += sqi[q]; }
    float x = nz(s) * (1.f - mt) + sq * (1.f / 6.f) * 1.3f * mt;
    float v3 = x - s->f[1], v1 = a1 * s->f[0] + a2 * v3, v2 = s->f[1] + a2 * s->f[0] + a3 * v3; s->f[0] = v1 + v1 - s->f[0]; s->f[1] = v2 + v2 - s->f[1];
    x = v2; v3 = x - s->f[3]; v1 = b1 * s->f[2] + b2 * v3; v2 = s->f[3] + b2 * s->f[2] + b3 * v3; s->f[2] = v1 + v1 - s->f[2]; s->f[3] = v2 + v2 - s->f[3];
    x = v2;
    x = hp1(s->f + 4, hv, x); x = hp1(s->f + 6, hv, x); x = hp1(s->f + 8, hf, x); x = hp1(s->f + 10, hf, x);
    x *= e * ng; y[i] = cl > 0.f ? sclip(x * (1.f + cl * 4.f)) * .9f : x; }
   if (!(fabsf(s->f[0]) < 16.f && fabsf(s->f[1]) < 16.f && fabsf(s->f[2]) < 16.f && fabsf(s->f[3]) < 16.f)) { s->f[0] = s->f[1] = s->f[2] = s->f[3] = 0.f; }
   live = burst ? (s->bn < N - 1 ? 1.f : s->ea) : (s->cnt < gapS ? 1.f : s->ea) + s->es;
  }
 }
 { float *const ev[6] = {&s->ea, &s->eb, &s->em, &s->ef, &s->en, &s->es}; for (int q = 0; q < 6; q++) if (*ev[q] < 1e-9f) *ev[q] = 0.f;   /* денормалы в хвостах спада */
  for (int q = 0; q < 16; q++) if (fabsf(s->f[q]) < 1e-15f) s->f[q] = 0.f; for (int q = 0; q < 8; q++) { if (fabsf(s->fb[q]) < 1e-15f) s->fb[q] = 0.f; if (fabsf(s->fb2[q]) < 1e-15f) s->fb2[q] = 0.f; } }
 { const int hv = (int)(k[9] + .5f); const float hz = hv >= 2 ? kvf(&HPFD, hv) : 0.f;   /* финальный ФВЧ (у тарелки FM-DRUM — два звена) */
  if (hz > 0.f && !(a == ALGO_MD && (m == 5 || m >= 8))) { const float h = hpa(hz); for (int i = 0; i < n; i++) { float v = hp1(s->f + 12, h, y[i]); if (nh) v = hp1(s->f + 14, h, v); y[i] = v; } } }
 /* кроссфейд ретрига — в ПОСЛЕ-gain домене: xv/lastout хранят последний слышимый сэмпл (уже с gain вызывающего).
  * Раньше xv был сырым y до gain: после блока затухания (gain -> 0) следующий блок стартовал с полной амплитуды — ступенька ~62x. */
 for (int i = 0; i < n; i++) { float au = y[i] * g; g += dg;
  if (s->xf < 1.f) { s->xf += 1.f / 32.f; if (s->xf > 1.f) s->xf = 1.f; au = au * s->xf + s->xv * (1.f - s->xf); }
  o[i] += au; s->lastout = au; }
 s->live = live; return live < 1.5e-4f;
}

/* основное время спада (с) для экрана: DEC = K2, у FM-DRUM CLAP — K6, RIM — K5 (DECA) */
float worm_drum_decay(int a, const int16_t *p) {
 const int m = p[worm_drum_slot[0]]; const dm_t *d = dmod(a, m); const int ix = (a == ALGO_FD && m == 3) ? 5 : (a == ALGO_FD && m == 4) ? 4 : 1;
 return kvf(&d->k[ix], p[worm_drum_slot[ix + 1]]); }
