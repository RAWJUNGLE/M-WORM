/* Посылы после фейдера канала: уровень канала в SEL (P_C0L+t) гейтит не только сухую шину,
 * но и SENDS — при выкрученном в ноль канале звук не должен появляться через delay/reverb/chorus.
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

int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); worm_ui_now = 1000;
    worm_store_bank_load(0);
    worm_select_track(0); U.chan = 0;
    wt(P_OW, 2); wt(P_OL, 127);
    wt(P_SDL, 127); wt(P_SRV, 127); wt(P_SCH, 127);   /* все посылы на максимуме */

    /* канал в SEL выкручен в ноль: ни сухого, ни посланного звука.
     * chv сглаживается по блокам — сначала даём ему уйти в 0 без ноты (иначе первые
     * блоки успеют возбудить FX, и их хвост попадёт в замер). */
    wt(P_C0L + 0, 0);
    render(16384);
    worm_live_on(60, 100);
    render(4096);
    float p0 = 0.f;
    for (int i = 0; i < 8; i++) { render(1024); float p = peak(); if (p > p0) p0 = p; }
    CK(p0 < 0.002f, "channel level 0: sends silent too (no FX tail from the track)");

    /* канал поднят: тот же посыл теперь звучит */
    wt(P_C0L + 0, 100);
    render(16384);
    float p1 = 0.f;
    for (int i = 0; i < 8; i++) { render(1024); float p = peak(); if (p > p1) p1 = p; }
    CK(p1 > 0.02f, "channel level up: sends audible again");
    worm_live_off(60); render(4096);

    printf(ok ? "SEND GATE OK\n" : "SEND GATE FAIL\n");
    return !ok;
}
