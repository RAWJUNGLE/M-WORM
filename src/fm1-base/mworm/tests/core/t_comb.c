/* COMB-фильтр (тип 4, только сборка без зеркала: WORM_COMB): период из CUTOFF, обратная связь из RESO.
 * Проверки: выход ограничен и конечен при RESO=max, звук COMB отличается от BP, голос завершается
 * после note-off (ring-check учитывает хвост гребёнки), имя типа в списке — "COMB".
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
void worm_midi_out(int s, int a, int b){(void)s; (void)a; (void)b;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static int16_t out[256 * 2];
static void render(uint32_t n){uint32_t done = 0; while (done < n) {uint32_t b = n - done; if (b > 256) b = 256; worm_render(out, (int)b); done += b;}}
static float peak(void){float m = 0.f; for (int i = 0; i < 512; i++) { float a = fabsf((float)out[i] / 32768.f); if (a > m) m = a; } return m;}
static void note_off_silence(void){worm_live_off(60); render(8192);}

int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); worm_ui_now = 1000;
    worm_select_track(0); U.chan = 0;
    char b[16];
    worm_fmt(P_F1T, 4, b); CK(!strcmp(b, "COMB"), "filter type 4 is COMB");

    wt(P_OW, 2);            /* SAW */
    wt(P_OL, 127);
    wt(P_F1C, 57);          /* ~443 Гц -> D ~ 100 сэмплов */
    wt(P_F1R, 127);         /* RESO max -> feedback g = 0.97 */
    wt(P_F1W, 127);         /* wet полностью */
    wt(P_F1E, 64);          /* ENV amount нейтрально */
    wt(P_F1T, 4);           /* COMB */

    /* звук есть, выход конечен и не взрывается */
    worm_live_on(60, 100);
    float mx = 0.f; int finite = 1;
    for (int i = 0; i < 43; i++) { render(1024); float p = peak(); if (!(p < 10.f)) finite = 0; if (p > mx) mx = p; }
    CK(finite, "COMB output bounded at RESO max");
    CK(mx > 0.02f, "COMB passes sound");
    static int16_t comb_ref[256 * 2];
    worm_live_on(60, 100); render(8192); memcpy(comb_ref, out, sizeof out);
    note_off_silence();

    /* COMB != BP на том же входе */
    wt(P_F1T, 3);
    worm_live_on(60, 100); render(8192);
    CK(memcmp(comb_ref, out, sizeof out) != 0, "COMB differs from BP");
    note_off_silence();

    /* голос завершается после note-off: хвост гребёнки затухает (g=0.97) и ring-check его видит */
    wt(P_F1T, 4);
    worm_live_on(60, 100); render(4096);
    CK(worm_synth_active_trk(0) > 0, "voice alive while gated");
    worm_live_off(60);
    int ended = 0;
    for (int i = 0; i < 800 && !ended; i++) { render(4096); if (worm_synth_active_trk(0) == 0) ended = 1; }
    CK(ended, "voice ends after release with COMB ringing (no hang)");

    /* длинный гейт: резонанс набирается за время удержания; после note-off хвост умирает вместе
     * с AMP (фидбек демпфируется огибающей) — без демпфирования звон гребёнки висит заметно дольше */
    wt(P_E0R, 40);
    worm_live_on(57, 100);
    float pk = 0.f;
    for (int i = 0; i < 86; i++) { render(1024); float p = peak(); if (p > pk) pk = p; }
    CK(pk > 0.5f, "long gate: comb resonance builds up");
    worm_live_off(57);
    int quiet_after = -1;
    for (int i = 0; i < 44; i++) { render(1024); if (peak() < 0.01f) { quiet_after = i; break; } }
    CK(quiet_after >= 0 && quiet_after < 10, "long gate: comb tail dies with the amp env (no hang)");

    printf(ok ? "COMB OK\n" : "COMB FAIL\n");
    return !ok;
}
