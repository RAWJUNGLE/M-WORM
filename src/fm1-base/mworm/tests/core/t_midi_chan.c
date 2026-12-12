/* MIDI IN по каналу: T1-T6 = CH1-6, каналы 7-16 игнорируются, выбранный трек остаётся доступен
 * (GLO > MIDI IN: SELECTED TRACK / BY CHANNEL), режим хранится в проекте. По умолчанию BY CHANNEL;
 * внешние ноты никогда не уходят в M1-M4 (нет петли MIDI IN -> MIDI OUT -> MIDI IN). */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
static int midi_out_calls;
void worm_midi_out(int s, int a, int b){(void)s; (void)a; (void)b; midi_out_calls++;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static int16_t out[256 * 2];
static void render(uint32_t n){uint32_t done = 0; while (done < n) {uint32_t b = n - done; if (b > 256) b = 256; worm_render(out, (int)b); done += b;}}
static int voices(int t){return worm_synth_active_trk(t);}
static void silence_all(void){for (int t = 0; t < NTRK; t++) worm_synth_off_trk(t); render(8192);}
static void btn(int b){worm_ui_button(b, 1); worm_ui_button(b, 0);}

int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); worm_ui_now = 1000;
    W.mid = 0; worm_select_track(0);
    /* быстрый release, чтобы отпущенная нота гарантированно освобождала голос */
    for (int t = 0; t < NTRK; t++) { W.tr[t].p[P_E0S] = 0; W.tr[t].p[P_E0R] = 0; }

    CK(W.midi_in_ch == 1, "default MIDI IN = BY CHANNEL");

    /* BY CHANNEL: CH3 -> T3, остальные треки молчат */
    W.midi_in_ch = 1;
    silence_all();
    CK(worm_live_on_ch(2, 60, 100) == 2, "CH3 routed to T3");
    render(256);
    CK(voices(2) > 0, "CH3 plays track 3");
    for (int t = 0; t < NTRK; t++) if (t != 2) CK(voices(t) == 0, "CH3 does not play another track");
    worm_live_off_ch(2, 60);
    render(8192);
    CK(voices(2) == 0, "CH3 note off releases track 3");

    /* channels 7..16 are outside T1-T6 and ignored */
    silence_all();
    CK(worm_live_on_ch(6, 60, 100) == -1, "CH7 is ignored");
    CK(worm_live_on_ch(15, 60, 100) == -1, "CH16 is ignored");
    worm_live_off_ch(15, 60);
    render(256);
    for (int t = 0; t < NTRK; t++) CK(voices(t) == 0, "ignored channel plays nothing");

    /* selected track does not matter in BY CHANNEL */
    worm_select_track(4);
    silence_all();
    worm_live_on_ch(0, 64, 100); render(256);
    CK(voices(0) > 0 && voices(4) == 0, "BY CHANNEL follows the channel, not the selected track");
    worm_live_off_ch(0, 64); render(8192);

    /* two channels: releasing one leaves the other held */
    silence_all();
    worm_live_on_ch(1, 72, 100); worm_live_on_ch(3, 72, 100); render(256);
    CK(voices(1) > 0 && voices(3) > 0, "two channels play two tracks");
    worm_live_off_ch(1, 72); render(8192);
    CK(voices(1) == 0 && voices(3) > 0, "note off is per channel");
    worm_live_off_ch(3, 72); render(8192);
    CK(voices(3) == 0, "second channel releases too");

    /* SELECTED TRACK: channel is ignored, note plays the selected sound track */
    W.midi_in_ch = 0;
    worm_select_track(2);
    silence_all();
    worm_live_on_ch(5, 67, 100); render(256);
    CK(voices(2) > 0 && voices(5) == 0, "SELECTED TRACK ignores the channel");
    worm_live_off_ch(5, 67); render(8192);
    CK(voices(2) == 0, "SELECTED TRACK note off releases the selected track");

    /* SELECTED TRACK + MIDI track: external input is ignored, never sent to MIDI OUT */
    worm_select_mtrack(0);
    silence_all();
    midi_out_calls = 0;
    int vb[NTRK];   /* a release tail from an earlier step may still be fading on a track: only a NEW voice is a leak */
    for (int t = 0; t < NTRK; t++) vb[t] = voices(t);
    CK(worm_live_on_ch(0, 60, 100) == -1, "SELECTED TRACK + M1 ignores external MIDI");
    render(256);
    for (int t = 0; t < NTRK; t++) CK(voices(t) <= vb[t], "M1 selected: external note starts no sound track");
    CK(midi_out_calls == 0, "M1 selected: external note does not echo to MIDI OUT");
    worm_live_off_ch(0, 60); render(8192);

    /* BY CHANNEL + MIDI track: channel still plays its sound track, no MIDI OUT */
    W.midi_in_ch = 1;
    silence_all();
    midi_out_calls = 0;
    CK(worm_live_on_ch(2, 60, 100) == 2, "BY CHANNEL works with M1 selected");
    render(256);
    CK(voices(2) > 0, "BY CHANNEL plays T3 with M1 selected");
    CK(midi_out_calls == 0, "BY CHANNEL does not echo to MIDI OUT");
    worm_live_off_ch(2, 60); render(8192);
    W.mid = 0; worm_select_track(0);

    /* UI: GLO tab 7 asks, OCT+ applies and persists */
    to(S_NOTE); btn(7); U.tab = 6; CK(U.scr == S_SET, "GLO opens");
    CK(ntabs() == 10, "GLO has ten tabs");
    worm_ui_enc(0, -1);
    CK(U.confirm == 10 && W.midi_in_ch == 1, "MIDI IN knob asks for OCT+");
    btn(0);
    CK(!U.confirm && W.midi_in_ch == 1, "OCT- cancels MIDI IN");
    to(S_NOTE); btn(7); U.tab = 6; worm_ui_enc(0, -1); btn(1);
    CK(!U.confirm && W.midi_in_ch == 0, "OCT+ applies SELECTED TRACK");
    W.midi_in_ch = 0; worm_store_proj_save();
    W.midi_in_ch = 1; worm_store_proj_load();
    CK(W.midi_in_ch == 0, "SELECTED TRACK survives project reload");
    W.midi_in_ch = 1; worm_store_proj_save();
    W.midi_in_ch = 0; worm_store_proj_load();
    CK(W.midi_in_ch == 1, "BY CHANNEL survives project reload");
    W.midi_in_ch = 0; worm_store_proj_save();
    nor[0xDF00D] = 0;   /* rsv[2] старого проекта: PROJ_ADDR + 13 (proj_t лежит в начале сектора, PRS_OFF — это заголовок пресетов) */
    W.midi_in_ch = 0; worm_store_proj_load();
    CK(W.midi_in_ch == 1, "old project (zero reserve) loads BY CHANNEL");

    /* IN ROUTE: произвольный роутинг каналов (уникальные), остальное игнорируется */
    W.midi_in_ch = 1; W.mid = 0;
    { static const uint8_t m[6] = {3,0,1,2,0,0}; memcpy(worm_midi_in_map, m, 6); }
    silence_all();
    CK(worm_live_on_ch(2, 60, 100) == 0, "route CH3 -> T1");
    render(256); CK(voices(0) > 0, "routed CH3 plays T1");
    worm_live_off_ch(2, 60); render(8192);
    CK(worm_live_on_ch(0, 61, 100) == 2, "route CH1 -> T3");
    render(256); CK(voices(2) > 0, "routed CH1 plays T3");
    worm_live_off_ch(0, 61); render(8192);
    CK(worm_live_on_ch(5, 62, 100) == -1, "unassigned CH6 ignored");
    CK(worm_live_on_ch(9, 62, 100) == -1, "unassigned CH10 ignored");
    worm_live_off_ch(5, 62);
    /* сохранение/загрузка роутинга через сектор проекта */
    { static const uint8_t m[6] = {6,5,4,3,2,1}; memcpy(worm_midi_in_map, m, 6); }
    worm_store_proj_save();
    { static const uint8_t m[6] = {1,2,3,4,5,6}; memcpy(worm_midi_in_map, m, 6); }
    worm_store_proj_load();
    CK(worm_midi_in_map[0] == 6 && worm_midi_in_map[5] == 1, "route survives project reload");
    { static const uint8_t m[6] = {1,2,3,4,5,6}; memcpy(worm_midi_in_map, m, 6); }

    /* смена канала из VOICES: RETRIG-подменю не переезжает — возврат на NOTE TRIG по умолчанию */
    W.mid = 0; worm_select_track(0); U.chan = 0;
    to(S_NOTE); U.tc = 1; U.tab = 0;
    worm_ui_button(3, 1); worm_ui_button(3, 0); CK(U.scr == S_VOX, "SEL opens TRACKS");
    worm_ui_key(2, 1);   /* клавиша с ролью T2 (krole(2)=1; клавиша 1 — OP1) */
    CK(W.pat == 1 && U.chan == 1, "T2 selected in TRACKS");
    CK(U.scr == S_VOX && U.tc == 0, "channel switch clears the RETRIG window");
    worm_ui_key(2, 0);
    worm_ui_button(3, 1); worm_ui_button(3, 0);
    CK(U.scr == S_NOTE && U.tab == 0 && U.tc == 0, "back from TRACKS lands on default NOTE TRIG");

    /* IN ROUTE: канал строки меняет K4 (enc id=5); SELECT (id=0) не действует */
    { static const uint8_t m0[6] = {1,2,3,4,5,6}; memcpy(worm_midi_in_map, m0, 6); }
    to(S_SET); U.tab = 7; U.confirm = 0; route_row = 0;
    worm_ui_enc(0, 1); CK(U.confirm == 0, "IN ROUTE: SELECT does not open edit");
    worm_ui_enc(5, 1); CK(U.confirm == 11 && route_pend[0] == 7, "IN ROUTE: K4 steps channel (1 -> 7, 2..6 busy)");
    worm_ui_key(2, 1); worm_ui_key(2, 0); CK(route_row == 1, "IN ROUTE: white key picks row T2");
    worm_ui_enc(5, 1); CK(route_pend[1] == 8, "IN ROUTE: K4 edits row T2 (2 -> 8, 3..7 busy)");
    btn(1); CK(!U.confirm && worm_midi_in_map[0] == 7 && worm_midi_in_map[1] == 8, "IN ROUTE: OCT+ applies K4 edits");
    { static const uint8_t m0[6] = {1,2,3,4,5,6}; memcpy(worm_midi_in_map, m0, 6); worm_store_proj_save(); }

    printf(ok ? "MIDI CHAN OK\n" : "MIDI CHAN FAIL\n");
    return !ok;
}
