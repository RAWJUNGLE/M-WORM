/* NOTE TRIG вкладка 3 (SCALE / ROOT / QUANT / TRANSP) и квантизация Live Record по времени. */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static int16_t out[256 * 2];
static uint8_t fb[LCD_W * LCD_H];
static void render(uint32_t n){uint32_t done = 0; while (done < n) {uint32_t b = n - done; if (b > 256) b = 256; worm_render(out, (int)b); done += b;}}
static int white_key(int m){int w = 0; for (int i = 0; i < 27; i++) {int pc = (53 + i) % 12; int black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; if (!black) {if (w == m) return i; w++;}} return -1;}

int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); worm_ui_now = 1000;
    W.mid = 0; worm_select_track(0); to(S_NOTE); U.tab = 2;

    int w[4]; widgets(w);
    CK(ntabs() == 3, "NOTE TRIG has three tabs");
    CK(w[0] == P_GSC && w[1] == P_GRT && w[2] == P_RS0 && w[3] == P_GTR, "tab 3 = SCALE / ROOT / QUANT / TRANSP");
    CK(!strcmp(worm_pinfo[P_RS0].name, "QUANT"), "record quant knob is named QUANT");
    W.p[P_GCH] = 2; W.p[P_RS0] = 0; setv(P_RS0, 1);
    CK(W.p[P_RS0] == 1, "QUANT is stored in the global patch");
    CK(W.p[P_GCH] == 2, "CHORD stays in the bank when its knob is gone");
    worm_select_mtrack(0); U.scr = S_NOTE; U.tab = 2; F = fb; screen();   /* framebuffer for screen() */
    CK(U.tab == 0, "switching to MIDI clamps the extra NOTE TRIG tab");
    CK(ntabs() == 2, "MIDI NOTE TRIG keeps two tabs");
    W.mid = 0; worm_select_track(0);

    /* Real step clock: OFF keeps the human offset, ON snaps to the nearest step boundary. */
    W.bpm = 120.f; worm_select_track(0);
    memset(&W.pats[0], 0, sizeof W.pats[0]);
    W.p[P_GLN] = 16; W.p[P_GPG] = 1; W.p[P_GVP] = 1;
    W.pats[0].s[0].on = 1; W.pats[0].s[0].note = 60;
    W.p[P_RS0] = 0;
    worm_play();
    uint32_t unit = worm_step_len();
    int guard = 0; while (W.cur != 0 && guard++ < 200) render(64);
    CK(W.cur == 0, "step 0 reached");
    int m0 = worm_rec_mt(0, 0);
    CK(m0 >= -MT_MAX && m0 <= -MT_MAX + 5, "note on the grid keeps mt=-100");

    render(unit / 4);                       /* ~25% into the step */
    int m1 = worm_rec_mt(0, 0), q1 = worm_rec_mt(0, 1);
    CK(m1 > -90 && m1 < -60, "OFF records the real early offset");
    CK(q1 == -MT_MAX, "ON snaps an early note back to the step start");

    render(unit / 2);                       /* ~75% into the step */
    int m2 = worm_rec_mt(0, 0), q2 = worm_rec_mt(0, 1);
    CK(m2 > -40 && m2 < -10, "OFF records the real late offset");
    CK(q2 == 0, "ON snaps a late note to the next step");

    /* The key path must write that value into the step, not just compute it. */
    int k = white_key(0);
    U.rec = 1; U.live = 1; to(S_NOTE);
    W.p[P_RS0] = 0; worm_ui_key(k, 1); worm_ui_key(k, 0);
    CK(W.pats[0].s[0].mt == worm_rec_mt(0, 0), "OFF key writes the real offset");
    W.p[P_RS0] = 1; worm_ui_key(k, 1); worm_ui_key(k, 0);
    CK(W.pats[0].s[0].mt == worm_rec_mt(0, 1), "ON key writes the snapped offset");
    worm_stop();

    printf(ok ? "LIVE QUANT OK\n" : "LIVE QUANT FAIL\n");
    return !ok;
}
