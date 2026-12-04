/* EUCLID — генератор: ручки E.HITS / E.OFS / E.LIMIT записывают рисунок Бьёрклунда в шаги дорожки (видны и правятся в STEP SEQ),
 * рисунок повторяется каждые LIMIT шагов по всей длине; уже стоящий шаг на пульсе сохраняет ноту и p-lock; HITS=0 — шаги пустые;
 * дальше играют обычные шаги (правка шага слышна); E.MUTE глушит дорожку. Звуковая и MIDI-дорожка. */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
static int mn;
void worm_midi_out(int s, int a, int b){(void)a; if ((s & 0xF0) == 0x90 && b) mn++;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static void row(const pattern_t *pt, int n, char *o){for (int k = 0; k < n; k++) o[k] = pt->s[k].on ? 'x' : '.'; o[n] = 0;}
static int16_t ob[512];
/* играть steps шагов; вернуть число блоков, где дорожка 0 звучала */
static int play(int steps){int act = 0; worm_play(); int fr = (int)(worm_step_len() * (uint32_t)steps) + 300;
 for (int f = 0; f < fr; f += 256) { worm_render(ob, 256); act += worm_synth_active_trk(0) > 0; } worm_stop(); worm_render(ob, 256); return act;}
int main(void)
{
    char s[140];
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); W.bpm = 120.f;
    for (int t = 1; t < NTRK; t++) worm_trk_mute(t, 1);
    worm_select_track(0); U.chan = 0; memset(&W.pats[0], 0, sizeof W.pats[0]); to(S_EUCL);
    setv(P_GLN, 16); setv(P_EUL, 16);
    setv(P_EUH, 5); row(&W.pats[0], 16, s); printf("E(5,16): %s\n", s);
    CK(!strcmp(s, "x..x..x..x..x..."), "E(5,16) written into the steps");
    CK(W.pats[0].s[0].note == W.p[P_NR] && W.pats[0].s[0].vel == W.p[P_NV], "new pulse steps take NOTE TRIG defaults");
    /* правка шага на пульсе переживает смену рисунка, если шаг остаётся пульсом */
    W.pats[0].s[0].note = 72; worm_step_lock_set(&W.pats[0].s[0], P_F1C, 33);
    setv(P_EUL, 8); setv(P_EUH, 3); row(&W.pats[0], 16, s); printf("E(3,8) in 16: %s\n", s);
    CK(!strcmp(s, "x..x..x.x..x..x."), "LIMIT 8: pattern repeats every 8 steps");
    { int v; CK(W.pats[0].s[0].note == 72 && worm_step_lock_get(&W.pats[0].s[0], P_F1C, &v) && v == 33, "edited pulse step keeps note and p-lock"); }
    setv(P_EUO, 1); row(&W.pats[0], 16, s); printf("E(3,8) ofs 1: %s\n", s); CK(s[0] == '.' && s[15] == 'x', "offset shifts the pattern");
    setv(P_EUO, 0);
    /* по всей длине (страницы) */
    setv(P_GPG, 2); setv(P_EUH, 4); row(&W.pats[0], 32, s); printf("E(4,8) in 32: %s\n", s);
    CK(!strncmp(s, s + 8, 8) && !strncmp(s, s + 24, 8), "pattern covers every page");
    /* шаги — обычные: правка в STEP SEQ слышна */
    setv(P_GPG, 1); setv(P_EUL, 16); setv(P_EUH, 16); for (int k = 1; k < 16; k++) memset(&W.pats[0].s[k], 0, sizeof(step_t));   /* только шаг 1 */
    worm_trk_sync(); int a1 = play(16); CK(a1 > 0, "euclid steps play");
    /* E.MUTE */
    setv(P_EUM, 1); worm_trk_sync(); int a2 = play(16); CK(a2 == 0, "E.MUTE silences the track"); setv(P_EUM, 0);
    /* HITS 0: шаги пустые */
    setv(P_EUH, 0); row(&W.pats[0], 16, s); CK(!strcmp(s, "................"), "HITS 0 clears the steps");
    /* STEP SEQ видит рисунок: экран SEQ PAGE рисует включённые шаги залитыми */
    setv(P_EUH, 4); to(S_SPG); { static uint8_t fb[LCD_W * LCD_H]; worm_ui_render(fb); CK(fb[(38 + 1) * LCD_W + 6 + 1] == 15 && fb[(38 + 1) * LCD_W + 6 + 28 + 1] == 0, "SEQ PAGE shows step 1 on, step 2 off"); }
    /* MIDI-дорожка */
    worm_select_mtrack(0); memset(&W.mpats[0], 0, sizeof W.mpats[0]); to(S_EUCL); setv(P_GLN, 16); setv(P_EUL, 16); setv(P_EUH, 5);
    row(&W.mpats[0], 16, s); printf("MIDI E(5,16): %s\n", s); CK(!strcmp(s, "x..x..x..x..x..."), "MIDI track: pattern written into its steps");
    printf(ok ? "EUCLID OK\n" : "EUCLID FAIL\n");
    return ok ? 0 : 1;
}
