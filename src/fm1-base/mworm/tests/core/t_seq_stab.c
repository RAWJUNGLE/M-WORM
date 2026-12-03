/* Стабильность секвенсора на всех дорожках (6 звуковых + 4 MIDI): долгий прогон, правки во время игры
 * (PAGES вверх/вниз при PAGE DUP ON и OFF, выбор дорожек, страницы MIDI-дорожки, ALGO -> ударные).
 * Проверяется:
 *  - все дорожки 1x срабатывают в одних и тех же отрезках (никто не уезжает относительно других);
 *  - номер сыгранного шага = (число шагов с PLAY) mod длина дорожки — и после смены длины (сетка не сбивается);
 *  - интервал между шагами = длина шага (без выпавших и лишних шагов).
 * Сборка как у остальных: тест подключает worm_ui.c (setv, как крутит ручку пользователь). */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
static int ok = 1, fails = 0;
#define CK(c, ...) do { if (!(c)) { if (fails++ < 25) { printf("FAIL "); printf(__VA_ARGS__); printf("\n"); } ok = 0; } } while (0)

#define NT (NTRK + NMTRK)
static uint32_t chunk;                 /* номер отрезка 64 сэмпла */
static int mfire[NMTRK], mstep[NMTRK]; /* MIDI: сработал в этом отрезке, номер шага (по ноте) */
void worm_midi_out(int st, int d1, int d2)
{
    if ((st & 0xF0) == 0x90 && d2) { int k = (st & 15); if (k < NMTRK) { mfire[k] = 1; mstep[k] = d1 - 24; } }
}
static int16_t o[64 * 2];
static long cnt[NT];                   /* шагов с PLAY */
static uint32_t last_chunk[NT];
static int lens[NT];
static int mskip[NMTRK];   /* MIDI: нота шага, запланированного до смены длины, звучит после неё (задержка mTime) */
#define MAXF 1200
static uint32_t fire_at[NT][MAXF];   /* отрезок k-го шага дорожки */

static int tlen(int t){return t < NTRK ? W.tr[t].len : W.mt[t - NTRK].len;}
/* один отрезок: кто сработал и каким шагом */
static void tick(const char *phase)
{
    for (int k = 0; k < NMTRK; k++) mfire[k] = 0;
    worm_ui_now = chunk + 1u;
    worm_render(o, 64);
    int fired[NT], step[NT];
    for (int t = 0; t < NTRK; t++) { fired[t] = worm_trig_at(t) == chunk + 1u; step[t] = W.trk_step[t]; }
    for (int k = 0; k < NMTRK; k++) { fired[NTRK + k] = mfire[k]; step[NTRK + k] = mstep[k]; }
    for (int t = 0; t < NT; t++) if (fired[t]) {
        const int len = tlen(t);
        if (t >= NTRK && mskip[t - NTRK]) mskip[t - NTRK] = 0; else
        CK(step[t] == (int)(cnt[t] % len), "[%s] trk %d: step %d, want %ld (count %ld, len %d)", phase, t, step[t], cnt[t] % len, cnt[t], len);
        if (cnt[t] > 0) { const uint32_t gap = chunk - last_chunk[t], want = worm_step_len() / 64;
            CK(gap + 1 >= want && gap <= want + 1, "[%s] trk %d: %u chunks between steps, want %u", phase, t, gap, want); }
        if (cnt[t] < MAXF) fire_at[t][cnt[t]] = chunk;
        last_chunk[t] = chunk; cnt[t]++;
    }
    chunk++;
}
static void run_steps(int n, const char *phase){const uint32_t c = (uint32_t)(n * (long)worm_step_len() / 64); for (uint32_t i = 0; i < c; i++) tick(phase);}
static void fill_all(void)
{
    for (int t = 0; t < NTRK; t++) { memset(&W.pats[t], 0, sizeof W.pats[t]);
        for (int i = 0; i < NSTEP; i++) { step_t *s = &W.pats[t].s[i]; worm_step_init(s); s->on = 1; s->note = (uint8_t)(36 + (i % 40)); s->vel = 100; s->len = 2; } }
    for (int k = 0; k < NMTRK; k++) { memset(&W.mpats[k], 0, sizeof W.mpats[k]);
        for (int i = 0; i < NSTEP && i < 100; i++) { step_t *s = &W.mpats[k].s[i]; worm_step_init(s); s->on = 1; s->note = (uint8_t)(24 + i); s->vel = 100; s->len = 2; } }
}
/* как пользователь: выбрать дорожку и крутить PAGES */
static void pages(int trk, int pg)
{
    if (trk < NTRK) worm_select_track(trk); else worm_select_mtrack(trk - NTRK);
    while (W.p[P_GPG] != pg) setv(P_GPG, W.p[P_GPG] + (pg > W.p[P_GPG] ? 1 : -1));
    if (trk >= NTRK) { mskip[trk - NTRK] = 1;   /* PAGE DUP скопировал ноты страниц: номер шага в тесте берётся из ноты, вернуть уникальные */
        for (int i = 0; i < NSTEP && i < 100; i++) W.mpats[trk - NTRK].s[i].note = (uint8_t)(24 + i); }
}
static void scenario(int dup)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); W.bpm = 132.f; W.pg_nodup = dup ? 0 : 1;
    for (int k = 0; k < NMTRK; k++) worm_mtrk_default(k);
    fill_all();
    W.tr[2].p[P_OA] = ALGO_MD; worm_drum_defaults(ALGO_MD, W.tr[2].p);
    W.tr[3].p[P_OA] = ALGO_FD; worm_drum_defaults(ALGO_FD, W.tr[3].p);
    worm_select_track(0);
    memset(cnt, 0, sizeof cnt); chunk = 0;
    const char *ph = dup ? "DUP ON" : "DUP OFF";
    worm_play();
    run_steps(40, ph);
    pages(0, 2); run_steps(37, ph);
    pages(0, 3); run_steps(29, ph);
    pages(1, 4); run_steps(51, ph);
    pages(NTRK + 0, 2); run_steps(33, ph);        /* M1: 16 -> 32 шага на ходу */
    pages(NTRK + 1, 3); run_steps(45, ph);
    pages(0, 1); run_steps(20, ph);
    pages(NTRK + 0, 1); run_steps(27, ph);
    pages(5, 8); run_steps(70, ph);
    worm_select_track(4); run_steps(10, ph); worm_select_mtrack(2); run_steps(10, ph); worm_select_track(1);
    run_steps(400, ph);                            /* долгий прогон: ~1.5 минуты музыки */
    worm_stop(); worm_render(o, 64);
    long mn = cnt[0], mx = cnt[0]; for (int t = 0; t < NT; t++) { if (cnt[t] < mn) mn = cnt[t]; if (cnt[t] > mx) mx = cnt[t]; }
    printf("%s: %ld..%ld steps per track in %u chunks\n", ph, mn, mx, chunk);
    CK(mx - mn <= 1, "[%s] tracks played different numbers of steps", ph);
    /* k-й шаг всех дорожек — в одном отрезке, MIDI-движок может отставать/опережать на один (1.45 мс) */
    int worst = 0; const int lat = (int)((worm_step_len() + 32) / 64);   /* MIDI: note-on после задержки mTime=0 (шаг), звуковые — момент шага */
    for (long k = 0; k < mn && k < MAXF; k++) for (int t = 1; t < NT; t++) { int d = (int)fire_at[t][k] - (int)fire_at[0][k] - (t >= NTRK ? lat : 0); if (d < 0) d = -d; if (d > worst) worst = d; }
    for (int t = 0; t < NT; t++) { long k0 = -1; for (long k = 0; k < mn && k < MAXF; k++) { int d = (int)fire_at[t][k] - (int)fire_at[0][k] - (t >= NTRK ? lat : 0); if (d > 1 || d < -1) { k0 = k; break; } }
        if (k0 >= 0) printf("  trk %d: %ld steps, apart from trk 0 from step %ld (chunk %u vs %u)\n", t, cnt[t], k0, fire_at[t][k0], fire_at[0][k0]); }
    printf("%s: worst offset between tracks %d chunk(s)\n", ph, worst);
    CK(worst <= 1, "[%s] tracks drift apart: %d chunks", ph, worst);
}
int main(void)
{
    scenario(0);
    scenario(1);
    printf(ok ? "SEQ STABLE OK\n" : "SEQ STABLE FAIL\n");
    return ok ? 0 : 1;
}
