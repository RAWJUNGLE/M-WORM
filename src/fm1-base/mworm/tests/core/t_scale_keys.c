/* Synth-режим: клавиши гаммы подсвечены LED по своим позициям, ноты вне гаммы неактивны на клавиатуре.
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 16];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); (void)l; return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s, int a, int b){(void)s;(void)a;(void)b;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static uint32_t B,K,DB,DK,BB,BK;
int main(void)
{
    worm_init(); worm_ui_init();
    CK(scale_ok(60) && scale_ok(61) && scale_ok(99), "chromatic: all active");
    W.p[P_GSC] = 1; W.p[P_GRT] = 0;   /* MAJ, C */
    CK(scale_ok(60) && scale_ok(62) && scale_ok(64) && scale_ok(65) && scale_ok(67) && scale_ok(69) && scale_ok(71), "major tones active");
    CK(!scale_ok(61) && !scale_ok(63) && !scale_ok(66) && !scale_ok(70), "non-scale tones inactive");
    W.p[P_GRT] = 2;   /* D major */
    CK(scale_ok(62) && !scale_ok(60), "root transposition");
    W.p[P_GRT] = 0;
    /* LED: клавиша ноты 60 (i=7 при oct=0) подсвечена тускло, ноты 61 (i=8) — нет */
    U.scr = S_NOTE; U.rec = 0; U.oct = 0;
    worm_ui_lights(&B, &K, &DB, &DK, &BB, &BK);
    CK(K & (1u << 7), "LED: scale key C bright-lit");
    CK(!(K & (1u << 8)) && !(DK & (1u << 8)), "LED: off-scale key C# dark");
    CK(K & (1u << 9), "LED: scale key D bright-lit");
    /* клавиатура: внегаммовая нота не играет LV, гаммовая — триггерит */
    worm_ui_key(8, 1);   /* нота 61 */
    CK(U.lv[8] < 0, "off-scale key does not play");
    worm_ui_key(8, 0);
    worm_ui_key(7, 1);   /* нота 60 */
    CK(U.lv[7] == 60, "scale key plays");
    worm_ui_key(7, 0);
    /* хроматика — все клавиши активны */
    W.p[P_GSC] = 0;
    worm_ui_key(8, 1);
    CK(U.lv[8] == 61, "chromatic: any key plays");
    worm_ui_key(8, 0);
    /* в GLO (SETTINGS) гамма на клавишах не подсвечивается */
    W.p[P_GSC] = 1; W.p[P_GRT] = 0; U.scr = S_SET; U.rec = 0; U.hold_op = 0; U.hb = 0; U.oct = 0;
    worm_ui_lights(&B, &K, &DB, &DK, &BB, &BK);
    CK(!(K & (1u << 7)) && !(K & (1u << 9)), "LED: no scale highlight in GLO");
    U.scr = S_NOTE;
    worm_ui_lights(&B, &K, &DB, &DK, &BB, &BK);
    CK(K & (1u << 7), "LED: scale highlight back on NOTE TRIG");
    /* HOME в FX и GLO: карта мьютов (и гамма в FX) не подсвечиваются; в NOTE TRIG — остаются */
    W.p[P_GSC] = 1; W.p[P_GRT] = 0; U.rec = 0; U.hold_op = 0; U.oct = 0; U.hb = (1u << 8);
    U.scr = S_FX; worm_ui_lights(&B, &K, &DB, &DK, &BB, &BK);
    CK(!(K & (1u << 0)) && !(K & (1u << 7)), "LED: no mute map / scale in FX on HOME");
    U.scr = S_SET; worm_ui_lights(&B, &K, &DB, &DK, &BB, &BK);
    CK(!(K & (1u << 0)), "LED: no mute map in GLO on HOME");
    U.scr = S_NOTE; worm_ui_lights(&B, &K, &DB, &DK, &BB, &BK);
    CK(K & (1u << 0), "LED: mute map still lights on NOTE TRIG");
    U.hb = 0;
    printf(ok ? "SCALE KEYS OK\n" : "SCALE KEYS FAIL\n");
    return !ok;
}
