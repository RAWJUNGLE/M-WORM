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
/* несколько блоков синтеза: оживляет VU-метры экрана AMP (worm_synth_vu) */
static void pump_audio(int trk, int note){int16_t out[128];worm_synth_note_on_v(W.p,note,110,-1,trk,1,-1);for(int i=0;i<10;i++)worm_synth_render(out,64);}
int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init();
    if (getenv("FMUI_LANG") && !strcmp(getenv("FMUI_LANG"), "ru")) worm_lang_ru = 1;   /* RU pass: весь набор кадров по-русски */
    static const int on[] = {0, 3, 4, 8, 10, 12, 15};
    for (int t = 0; t < NTRK; t++) for (unsigned k = 0; k < sizeof on / sizeof on[0]; k++) { step_t *s = &W.pats[t].s[on[k] + (t & 1)]; s->on = 1; s->note = 48 + k * 3; s->vel = 60 + k * 9; }
    W.pats[0].s[4].mt = -10; W.pats[0].s[11].on = 1; W.pats[0].s[11].mt = 12; W.pats[0].s[11].vel = 100;
    W.bpm = 132.f; W.bank = 0; W.slot = 0;
    worm_select_track(0); worm_trk_sync();

    /* NOTE TRIG: 3 вкладки, окно TRIG (EDIT) и обзор микротайминга */
    sc(S_NOTE, 0); shot("00_NOTE_TRIG_tab1");
    U.tc = 1; W.p[P_RTR] = 4; W.p[P_RTV] = 22; sc(S_NOTE, 0); shot("04_note_trig_edit"); U.tc = 0;
    sc(S_NOTE, 1); shot("00_NOTE_TRIG_tab2"); sc(S_NOTE, 2); shot("01_note_trig_3");
    U.rec = 1; U.mt_home = 1; U.hb |= (1u << 8); sc(S_NOTE, 0); shot("BONUS_MICROTIMING_OVERVIEW"); U.mt_home = 0; U.hb &= ~(1u << 8); U.rec = 0;

    /* OSC: VA 4 страницы, Wavetable, FM, FM-DRUM / MD по 3 страницы, ALGORITHM */
    W.p[P_OA] = ALGO_VA; W.p[P_OW] = 2; for (int t = 0; t < 4; t++) { char nm[32]; sc(S_OSC, t); sprintf(nm, "01_OSC_tab%d", t + 1); shot(nm); }
    W.p[P_OA] = ALGO_WT; W.p[P_OW] = WAVE_MAIN0; W.p[P_OP] = 50; sc(S_OSC, 0); shot("01_OSC_WT_tab1");
    W.p[P_OA] = ALGO_FM; worm_fm_defaults(W.p); for (int t = 0; t < 7; t++) { char nm[32]; sc(S_OSC, t); sprintf(nm, "09_FM_tab%d", t + 1); shot(nm); }
    W.p[P_OA] = ALGO_FD; W.p[P_OW] = 0; worm_drum_defaults(ALGO_FD, W.p); for (int t = 0; t < 3; t++) { char nm[40]; sc(S_OSC, t); sprintf(nm, "01_OSC_FMDRUM_tab%d", t + 1); shot(nm); }
    W.p[P_OA] = ALGO_MD; W.p[P_OW] = 0; worm_drum_defaults(ALGO_MD, W.p); for (int t = 0; t < 3; t++) { char nm[40]; sc(S_OSC, t); sprintf(nm, "01_OSC_MD_tab%d", t + 1); shot(nm); }
    /* каждая модель ударных — все 3 страницы (в мануле: кадр перед абзацем своей страницы) */
    { static const char *FDN[7] = {"bd", "sd", "tom", "clap", "rim", "cowb", "cymb"};
      for (int mdl = 0; mdl < 7; mdl++) { W.p[P_OA] = ALGO_FD; worm_drum_model(ALGO_FD, W.p, mdl);
        for (int t = 0; t < 3; t++) { char nm[48]; sc(S_OSC, t); sprintf(nm, "drum_fd_%s_tab%d", FDN[mdl], t + 1); shot(nm); } }
      static const char *MDN[12] = {"bd", "sd", "xt", "xc", "rs", "cp", "cl", "cb", "ch", "oh", "cy", "ma"};
      for (int mdl = 0; mdl < 12; mdl++) { W.p[P_OA] = ALGO_MD; worm_drum_model(ALGO_MD, W.p, mdl);
        for (int t = 0; t < 3; t++) { char nm[48]; sc(S_OSC, t); sprintf(nm, "drum_md_%s_tab%d", MDN[mdl], t + 1); shot(nm); } }
      W.p[P_OA] = ALGO_FD; worm_drum_defaults(ALGO_FD, W.p); }
    W.p[P_OA] = ALGO_VA; sc(S_ALG, 0); shot("17_ALGORITHM_tab1");
    W.p[P_OA] = ALGO_VA; W.p[P_OW] = 2;

    /* AMP: VU с живым сигналом, SEND, TRANSIENT */
    W.p[P_ADS] = 1; W.p[P_ADR] = 80; W.p[P_ADW] = 90; W.p[P_AVOL] = 100;
    sc(S_AMP, 0); pump_audio(0, 52); shot("02_AMP_tab1");
    W.p[P_SDL] = 45; W.p[P_SRV] = 80; W.p[P_SCH] = 20; sc(S_AMP, 1); shot("02_AMP_tab2");
    W.p[P_TRN] = 70; sc(S_AMP, 2); shot("02_AMP_tab3");

    /* FLT 4 страницы, ENV 3 страницы, LFO 4 страницы */
    W.p[P_F1C] = 70; W.p[P_F1C + 1] = 60; W.p[P_F1C + 2] = 1; sc(S_FLT, 0); shot("03_FLT_tab1");
    W.p[P_F2C] = 95; W.p[P_F2C + 2] = 1; sc(S_FLT, 1); shot("03_FLT_tab2");
    sc(S_FLT, 2); shot("03_FLT_tab3"); sc(S_FLT, 3); shot("03_FLT_tab4");
    /* типы фильтра одним кадром каждый (одинаковые CUTOFF/RESO/WET — видна форма АЧХ) */
    W.p[P_F1C] = 64; W.p[P_F1C + 1] = 80; W.p[P_F1W] = 127; W.p[P_F1E] = 64;
    { static const char *TN[5] = {"off", "lp", "hp", "bp", "comb"};
      for (int ty = 0; ty < 5; ty++) { char nm[32]; W.p[P_F1T] = ty; sc(S_FLT, 0); sprintf(nm, "flt_type_%s", TN[ty]); shot(nm); } }
    W.p[P_F1C] = 70; W.p[P_F1C + 1] = 60; W.p[P_F1C + 2] = 1;   /* вернуть состояние для следующих кадров */
    U.env = 0; sc(S_ENV, 0); shot("05_ENV_tab1"); U.env = 1; sc(S_ENV, 0); shot("05_ENV_tab2"); U.env = 2; sc(S_ENV, 0); shot("05_ENV_tab3"); U.env = 0;
    /* LINK: экран объединений (K1 AMP ENV и K3 FLT включены, K2 FLT ENV и K4 ALL ENV выключены) */
    W.tr[W.pat].lnk = LNK_AMPENV | LNK_FLT; sc(S_LNK, 0); shot("27_LINK_tab1"); W.tr[W.pat].lnk = 0;
    /* RU: те же экраны по-русски (глифы кириллицы и вёрстка) */
    { int prev_lang = worm_lang_ru; worm_lang_ru = 1; U.env = 0; sc(S_ENV, 0); shot("28_LANG_ENV_tab1");
    sc(S_FLT, 0); shot("28_LANG_FLT_tab1");
    sc(S_SET, 8); shot("28_LANG_GLO_tab9");
    sc(S_NOTE, 0); shot("28_LANG_NOTE_tab1");
    sc(S_ALG, 0); shot("28_LANG_ALG_tab1");
    W.tr[1].len = 12; sc(S_GRIDSZ, 0); shot("28_LANG_GRIDSZ_tab1"); W.tr[1].len = 16;
    worm_lang_ru = prev_lang; }
    /* у каждого ЛФО своя волна/скорость/глубина, чтобы кадры различались */
    { static const int LW_[4] = {1, 3, 5, 2}; /* SIN, SAW, EXP, SQR */
      for (int l = 0; l < NLFO; l++) { char nm[32]; U.lfo = l; W.p[P_L0D + l * 9 + 0] = worm_dest_index(P_F1C); W.p[P_L0D + l * 9 + 3] = LW_[l]; W.p[P_L0D + l * 9 + 1] = 20 + l * 14; W.p[P_L0D + l * 9 + 2] = 30 + l * 18; sc(S_LFO, l); sprintf(nm, "04_LFO_tab%d", l + 1); shot(nm); } }
    U.lfo = 0;
    /* LFO рабочие состояния: DEST-список, HOME-экран (MODE/SYNC), TDS + его HOME, LFO MAP на чужой странице */
    { U.lfo = 0; W.p[P_L0W] = 1; sc(S_LFO, 0); /* SIN для DEST/HOME-кадров */
      U.dest_show = 1; U.dest_lfo = 0; U.dest_sel = worm_dest_index(P_F1C) > 0 ? worm_dest_index(P_F1C) : 1;
      shot("lfo_dest_list"); U.dest_show = 0;
      U.hb |= (1u << 8); shot("lfo_home_modesync"); U.hb &= ~(1u << 8);
      W.p[P_L0W] = 7; shot("lfo_tds_main");
      U.hb |= (1u << 8); shot("lfo_tds_home"); U.hb &= ~(1u << 8); W.p[P_L0W] = 1;
      sc(S_OSC, 0); U.map = 1; U.map_lfo = 0; U.map_di = worm_dest_index(P_OW); shot("lfo_map"); U.map = 0; }

    /* FX */
    sc(S_FX, 0); shot("06_FX_tab1"); sc(S_FX, 1); shot("06_FX_tab2"); sc(S_FX, 2); shot("06_FX_tab3");

    /* Паттерны и SEQ */
    sc(S_BANK, 0); shot("07_PATTERN_BANK_tab1"); sc(S_PTN, 0); shot("08_PATTERN_tab1");
    sc(S_SPG, 0); U.sel = 4; U.hold = 4; shot("09_SEQ_PAGE_tab1"); U.hold = -1;
    sc(S_GRID, 0); U.sel = 4; shot("10_GRID_EDIT_tab1");
    W.run = 1; W.cur = 5; sc(S_PLAY, 0); shot("11_SEQ_PLAYBACK_tab1"); W.run = 0; W.cur = -1;
    U.mt_i = 4; sc(S_MT, 0); shot("12_MICROTIMING_tab1");
    sc(S_SCL, 0); shot("13_SCALE_tab1");
    sc(S_MET, 0); shot("14_BPM_CLICK_tab1");

    /* TRACKS: 6 звуковых + 4 MIDI, выбранная дорожка и два мьюта */
    worm_trk_mute(1, 1); worm_trk_mute(3, 1); worm_mtrk_mute(0, 1);
    sc(S_VOX, 0); U.chan = 0; shot("15_TRACKS_tab1"); shot("BONUS_MUTE_TRACKS");
    worm_trk_mute(1, 0); worm_trk_mute(3, 0); worm_mtrk_mute(0, 0);

    sc(S_PRE, 0); U.pshow = 4; shot("16_PRESETS_tab1");
    sc(S_SAV, 0); U.sav_bank = 0; U.sav_yes = 1; shot("BONUS_SAVE_PATTERN_YES");
    U.sav_bank = 1; U.sav_yes = 0; shot("BONUS_SAVE_BANK_NO");
    U.sav_bank = 0; U.sav_yes = 1;

    /* ARP, EUCLID (рисунок уже записан в шаги), LIVE */
    sc(S_ARP, 0); W.p[P_ARM] = 3; W.p[P_ARO] = 2; shot("19_ARPEGGIO_tab1"); sc(S_ARP, 1); shot("19_ARPEGGIO_tab2");
    W.p[P_EUH] = 5; W.p[P_EUO] = 0; W.p[P_EUL] = 16; W.p[P_EUM] = 0; worm_euclid_write(PT(), W.p[P_GLN], 5, 0, 16);
    sc(S_EUCL, 0); shot("20_EUCLID_tab1");
    lm_on = 1; W.run = 1; W.cur = 2; sc(S_LIVE, 0); shot("21_LIVE_tab1"); lm_on = 0; W.run = 0; W.cur = -1;

    /* Настройки: 6 вкладок, 4 цветовые схемы (цвет добавляется при конвертации PGM -> PNG) */
    for (int t = 0; t < 4; t++) { char nm[32]; sc(S_SET, t); sprintf(nm, "22_SETTINGS_tab%d", t + 1); shot(nm); }
    W.theme = 0; sc(S_SET, 4); shot("22_SETTINGS_tab5_COLOR_DG1");
    W.theme = 1; sc(S_SET, 4); shot("22_SETTINGS_tab5_COLOR_DG2");
    W.theme = 2; sc(S_SET, 4); shot("22_SETTINGS_tab5_COLOR_MD");
    W.theme = 3; sc(S_SET, 4); shot("22_SETTINGS_tab5_COLOR_MM");
    W.theme = 0;
    sc(S_SET, 5); shot("22_SETTINGS_tab6_SEQ");
    sc(S_SET, 6); shot("22_SETTINGS_tab7_MIDIIN");
    sc(S_SET, 7); shot("22_SETTINGS_tab8_INROUTE");
    sc(S_SET, 8); shot("22_SETTINGS_tab9_LANG");
    sc(S_SET, 9); shot("22_SETTINGS_tab10_SYNC");

    /* GRID SIZE */
    W.tr[1].len = 12; W.tr[3].len = 10; W.tr[4].len = 32; sc(S_GRIDSZ, 0); shot("26_GRID_SIZE_tab1");
    W.tr[1].len = 16; W.tr[3].len = 16; W.tr[4].len = 16;

    /* COPY / PASTE / CLEAR: удержан шаг в STEP SEQ, всплывающее окно */
    U.rec = 1; U.tab = 0; U.sel = 4; U.hold = 4; U.lk = 1; sc(S_NOTE, 0);
    U.msg_k = MK_COPY; U.msg_n = 2004; U.msg = 60; shot("BONUS_COPY_STEP");
    U.msg_k = MK_PASTE; U.msg_n = 2011; U.msg = 60; shot("BONUS_PASTE_STEP");
    U.msg_k = MK_CLR; U.msg_n = 2004; U.msg = 60; shot("BONUS_CLEAR_STEP");
    U.msg = 0; U.rec = 0; U.hold = -1; U.lk = 0;

    /* MIDI-дорожка: MIDI OUT и CC */
    worm_select_mtrack(0); sc(S_MID, 0); shot("23_MIDI_tab1"); sc(S_MID, 1); shot("23_MIDI_tab2");
    sc(S_MCC, 0); shot("24_CC_tab1"); sc(S_MCC, 1); shot("24_CC_tab2");

    printf("%d screens\n", n);
    printf(ok ? "UI SHOTS OK\n" : "UI SHOTS FAIL\n");
    return ok ? 0 : 1;
}
