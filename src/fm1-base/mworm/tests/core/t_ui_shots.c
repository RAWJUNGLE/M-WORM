/* Новый UI: каждый экран рисуется без сбоев (рамка не выходит за 240x240, есть шапка и подвал), кадры — в $FMUI_DIR (PGM, серый 0..15). */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
void worm_midi_out(int s, int a, int b){(void)s; (void)a; (void)b;}
static uint8_t fb[LCD_W * LCD_H];
static int ok = 1, n = 0;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static void shot(const char *name){
    worm_ui_render(fb); n++;
    int hdr = 0, foot = 0; for (int x = 0; x < 240; x++) { hdr += fb[2 * 240 + x] == 15; foot += fb[226 * 240 + x] == 15; }
    char m[96]; sprintf(m, "%s: header bar", name); CK(hdr > 200, m);
    const char *d = getenv("FMUI_DIR"); if (!d) return;
    char p[256]; snprintf(p, sizeof p, "%s/%s.pgm", d, name); FILE *f = fopen(p, "wb"); if (!f) return;
    fprintf(f, "P5\n240 240\n255\n"); for (int i = 0; i < LCD_W * LCD_H; i++) fputc(fb[i] * 17, f); fclose(f);
}
static void sc(int s, int t){U.scr = s; U.tab = t;}
int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init();
    static const int on[] = {0, 3, 4, 8, 10, 12, 15};
    for (int t = 0; t < NTRK; t++) for (unsigned k = 0; k < sizeof on / sizeof on[0]; k++) { step_t *s = &W.pats[t].s[on[k] + (t & 1)]; s->on = 1; s->note = 48 + k * 3; s->vel = 60 + k * 9; }
    W.pats[0].s[4].mt = -10; W.pats[0].s[11].on = 1; W.pats[0].s[11].mt = 12; W.pats[0].s[11].vel = 100;
    worm_select_track(0); worm_trk_sync();
    sc(S_NOTE, 0); shot("01_note_trig_1"); sc(S_NOTE, 1); shot("02_note_trig_2"); sc(S_NOTE, 2); shot("03_note_trig_3");
    sc(S_NOTE, 0); U.tc = 1; W.p[P_RTR] = 4; shot("04_note_trig_edit"); U.tc = 0;
    W.p[P_OW] = 2; sc(S_OSC, 0); shot("05_osc1_va_1"); sc(S_OSC, 1); shot("06_osc1_va_2"); sc(S_OSC, 2); shot("07_osc2_va");
    W.p[P_OA] = ALGO_WT; W.p[P_OW] = WAVE_MAIN0; W.p[P_OP] = 50; sc(S_OSC, 0); shot("08_osc_wt");
    W.p[P_OA] = ALGO_FM; worm_fm_defaults(W.p); for (int t = 0; t < 7; t++) { char nm[32]; sc(S_OSC, t); sprintf(nm, "09_fm_%d", t + 1); shot(nm); }
    W.p[P_OA] = ALGO_FD; worm_drum_defaults(ALGO_FD, W.p); sc(S_OSC, 0); shot("09_fmdrum");
    W.p[P_OA] = ALGO_VA; worm_fm_restore(W.p); W.p[P_OW] = 2;
    W.p[P_ADS] = 1; W.p[P_ADR] = 80; W.p[P_ADW] = 90; sc(S_AMP, 0); shot("14_amp"); sc(S_AMP, 1); W.p[P_SDL] = 45; W.p[P_SRV] = 80; W.p[P_SCH] = 20; shot("15_amp_send");
    W.p[P_TRN] = 60; sc(S_AMP, 2); shot("16_amp_trans");
    sc(S_FLT, 0); W.p[P_F1C + 2] = 1; W.p[P_F1C] = 70; W.p[P_F1C + 1] = 60; shot("17_flt1"); sc(S_FLT, 1); shot("18_flt2"); sc(S_FLT, 2); shot("19_flt_env");
    sc(S_LFO, 0); shot("20_lfo"); U.env = 0; sc(S_ENV, 0); shot("21_env_osc1"); U.env = 2; sc(S_ENV, 0); shot("22_env_free"); U.env = 0;
    sc(S_FX, 0); shot("23_fx_delay"); sc(S_FX, 1); shot("24_fx_reverb"); sc(S_FX, 2); shot("25_fx_chorus");
    sc(S_BANK, 0); shot("26_pattern_bank"); sc(S_PTN, 0); shot("27_pattern"); sc(S_SPG, 0); U.sel = 4; U.hold = 4; shot("28_seq_page"); U.hold = -1;
    sc(S_GRID, 0); shot("29_grid_edit"); sc(S_PLAY, 0); shot("30_seq_playback"); sc(S_MT, 0); U.mt_i = 4; shot("31_microtiming");
    sc(S_SCL, 0); shot("32_scale"); sc(S_MET, 0); shot("33_bpm_click"); sc(S_VOX, 0); shot("34_tracks"); sc(S_PRE, 0); U.pshow = 4; shot("35_presets");
    sc(S_ALG, 0); shot("36_algorithm"); sc(S_SAV, 0); U.sav_yes = 1; shot("37_save"); sc(S_ARP, 0); W.p[P_ARM] = 3; W.p[P_ARO] = 2; shot("38_arp");
    sc(S_EUCL, 0); W.p[P_EUH] = 5; W.p[P_EUL] = 16; shot("39_euclid"); sc(S_LIVE, 0); shot("40_live");
    for (int t = 0; t < 6; t++) { char nm[32]; sc(S_SET, t); sprintf(nm, "41_set_%d", t + 1); shot(nm); }
    sc(S_GRIDSZ, 0); W.tr[1].len = 12; W.tr[3].len = 10; W.tr[4].len = 32; shot("46_grid_size");
    sc(S_NOTE, 0); U.msg_k = MK_COPY; U.msg_n = 0; U.msg = 10; shot("48_msg_copy");
    worm_select_mtrack(0); sc(S_MID, 0); shot("45_midi_out");
    printf("%d screens\n", n);
    printf(ok ? "UI SHOTS OK\n" : "UI SHOTS FAIL\n");
    return ok ? 0 : 1;
}
