/* Live Record: удержание REC защёлкивает запись — после отпускания она продолжается;
 * повторное нажатие REC останавливает. REC мигает, пока идёт запись. */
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
static void render(uint32_t n){while (n) {uint32_t b = n > 256 ? 256 : n; worm_render(out, (int)b); n -= b;}}
static void lights(void){uint32_t b,k,db,dk,bb,bk;worm_ui_lights(&b,&k,&db,&dk,&bb,&bk);}
static void held(int ms){worm_ui_now += (uint32_t)ms; lights();}
static int white_key(int m){int w = 0; for (int i = 0; i < 27; i++) {int pc = (53 + i) % 12; int black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10; if (!black) {if (w == m) return i; w++;}} return -1;}
static void rec_down(void){worm_ui_button(13, 1);}
static void rec_up(void){worm_ui_button(13, 0);}
static void rec_tap(void){rec_down(); rec_up();}

int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init();
    W.mid = 0; W.pat = 0; W.run = 0; to(S_NOTE);
    W.p[P_GLN] = 16; W.p[P_GPG] = 1; W.p[P_GVP] = 1;
    memset(&W.pats[0], 0, sizeof W.pats[0]);
    worm_select_track(0); worm_ui_now = 1000;

    /* короткое нажатие, как раньше: вход/выход STEP SEQUENCER */
    rec_tap(); CK(U.rec && !U.live, "short tap enters STEP SEQUENCER");
    rec_tap(); CK(!U.rec && !U.live, "short tap leaves STEP SEQUENCER");

    /* удержание > 0.4 c: запись начинается и ОСТАЁТСЯ после отпускания */
    rec_down();
    held(402);
    CK(ui_rec_live && U.live, "hold REC starts live record");
    render(256);
    CK(W.run, "live record starts the sequencer");
    rec_up();
    CK(ui_rec_live && U.live && W.run, "release keeps live record latched");
    CK(U.rec, "latched live record stays in REC");

    /* идёт запись: белая клавиша пишет в текущий шаг */
    {int g = 0; while (W.cur < 0 && g++ < 1000) render(256);}
    CK(W.cur >= 0, "cursor runs while latched");
    {int k = white_key(0); int at = W.cur; worm_ui_key(k, 1); worm_ui_key(k, 0);
     CK(W.pats[0].s[at].on, "white key writes a note while latched");}

    /* REC мигает: ярко/погашено в соседних фазах 250 мс */
    {uint32_t b1,k1,d1,dk1,bb1,bk1,b2,k2,d2,dk2,bb2,bk2;
     worm_ui_now = 1500; worm_ui_lights(&b1,&k1,&d1,&dk1,&bb1,&bk1);
     worm_ui_now = 1750; worm_ui_lights(&b2,&k2,&d2,&dk2,&bb2,&bk2);
     CK((b1 & (1u << 11)) != (b2 & (1u << 11)), "REC blinks while recording");
     CK(!(d1 & (1u << 11)) && !(d2 & (1u << 11)), "REC does not sit dim while recording");}

    /* повторное нажатие REC останавливает запись (и выходит из REC, если пришли не из него) */
    rec_down(); CK(ui_rec_live, "second press keeps recording until release"); rec_up();
    CK(!ui_rec_live && !U.live, "second tap stops live record");
    CK(!U.rec, "auto-entered live record leaves REC on stop");
    CK(W.run, "playback continues after live record stops");

    /* из STEP SEQUENCER: запись защёлкивается, после стопа возвращаемся в STEP SEQ */
    worm_ui_button(12, 1); worm_ui_button(12, 0); render(256); CK(!W.run, "stop playback");
    rec_tap(); CK(U.rec && !U.live, "back in STEP SEQUENCER");
    rec_down(); held(402); rec_up();
    CK(ui_rec_live && U.live && U.rec, "latched from STEP SEQUENCER, REC stays on");
    rec_down(); rec_up();
    CK(!ui_rec_live && !U.live && U.rec, "stop returns to STEP SEQUENCER");
    rec_tap(); CK(!U.rec, "leave STEP SEQUENCER");

    /* STOP во время записи: гасит и запись, и воспроизведение */
    rec_down(); held(402); render(256); rec_up(); CK(ui_rec_live && W.run, "live again for STOP test");
    worm_ui_button(12, 1); worm_ui_button(12, 0); render(256);
    CK(!ui_rec_live && !U.live && !W.run && !U.rec, "STOP ends live record and playback");

    printf(ok ? "REC LATCH OK\n" : "REC LATCH FAIL\n");
    return !ok;
}
