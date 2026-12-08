/* Индикатор модуляции: факт назначения LFO/E4 параметру (mod_assigned) — для кольца ручки и маркера
 * списочных ручек. Раньше кольцо показывалось только при мгновенно ненулевой модуляции и не показывалось
 * на selk-ручках (FLT TYPE, FM PHRT/RC..., WAVE) и на FX-странице от чужих дорожек.
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 16];
int worm_flash_read(uint32_t a, void *b, uint32_t l){(void)a;memcpy(b,nor,l);(void)l;return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s, int a, int b){(void)s;(void)a;(void)b;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
int main(void)
{
    worm_init(); worm_ui_init();
    worm_select_track(0);
    CK(!mod_assigned(P_F1C), "nothing assigned initially");
    /* LFO1 -> FLT1 CUT */
    wt(P_L0D, worm_dest_index(P_F1C)); wt(P_L0P, 80);
    CK(mod_assigned(P_F1C), "LFO1 -> F1C assigned");
    CK(!mod_assigned(P_F1R), "F1R not assigned");
    (void)mod_of(P_F1C);
    /* FREE ENV -> OSC1 POS: только при ненулевой глубине */
    wt(P_E4M, worm_dest_index(P_OP)); wt(P_E4P, 0);
    CK(!mod_assigned(P_OP), "E4 depth 0 = not assigned");
    wt(P_E4P, 90);
    CK(mod_assigned(P_OP), "E4 -> OP assigned");
    /* EXT: ALL OSC PITCH метит и P_OPI2 */
    int multi = -1;
    for (int i = 0; i < worm_dest_n; i++) { int16_t ex[2]; worm_dest_ext(i, ex); if (ex[0] == P_OPI2) { multi = i; break; } }
    CK(multi >= 0, "ALL OSC PITCH dest exists");
    wt(P_L1D, multi);
    CK(mod_assigned(P_OPI2), "EXT target assigned via ALL OSC PITCH");
    /* FX: назначение с другой дорожки видно на FX-параметре */
    CK(!mod_assigned(P_XFB), "FX FDBK unassigned initially");
    W.tr[3].p[P_L0D] = worm_dest_index(P_XFB);
    CK(mod_assigned(P_XFB), "FX assigned from another track");
    CK(!mod_assigned(P_XFL), "FX FILT unassigned");
    CK(worm_fx_mod(P_XFB) == 0.f, "fx mod zero before any voice (no crash)");
    /* LINK: двойной клик ENV — экран объединений; K1-K4 — прямые тумблеры; одиночный ENV — выход назад */
    worm_ui_init(); worm_select_track(0); W.tr[0].lnk = 0; U.scr = S_NOTE;
    worm_ui_now = 1000; worm_ui_button(4, 1); worm_ui_button(4, 0);
    CK(U.scr == S_ENV, "single ENV -> ENV screen");
    worm_ui_now += 150; worm_ui_button(4, 1); worm_ui_button(4, 0);
    CK(U.scr == S_LNK, "double ENV -> LINK screen");
    worm_ui_enc(2, 1);
    CK(W.tr[0].lnk & LNK_AMPENV, "K1 clockwise -> AMP ENV on");
    worm_ui_enc(2, 1);
    CK(W.tr[0].lnk & LNK_AMPENV, "K1 at ON endstop stays on");
    worm_ui_enc(2, -1);
    CK(!(W.tr[0].lnk & LNK_AMPENV), "K1 counterclockwise -> AMP ENV off");
    worm_ui_enc(5, 1);
    CK(W.tr[0].lnk & LNK_ALLENV, "K4 clockwise -> ALL ENV on");
    worm_ui_now += 1000; worm_ui_button(4, 1); worm_ui_button(4, 0);
    CK(U.scr == S_ENV, "single ENV exits LINK to ENV");
    printf(ok ? "MODMARK OK\n" : "MODMARK FAIL\n");
    return !ok;
}
