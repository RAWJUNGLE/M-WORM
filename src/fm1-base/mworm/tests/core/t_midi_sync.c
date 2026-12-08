/* MIDI sync (USB): GLO > SYNC (вкладка 10, confirm 13), персист в proj_t.rsv[4].
 * Мастер шлёт 24 PPQN + START/STOP; при приходе внешних часов становится ведомым и часы не шлёт.
 * Транспорт из MIDI IN не возвращается в USB (нет петли START/STOP). Сборка: scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
static int c_f8, c_fa, c_fb, c_fc;
void worm_midi_out(int s, int a, int b){(void)a; (void)b;
    if (s == 0xF8) c_f8++; else if (s == 0xFA) c_fa++; else if (s == 0xFB) c_fb++; else if (s == 0xFC) c_fc++;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static int16_t out[256 * 2];
static void render(uint32_t n){uint32_t done = 0; while (done < n) {uint32_t b = n - done; if (b > 256) b = 256; worm_render(out, (int)b); done += b;}}
static void reset_counts(void){c_f8 = c_fa = c_fb = c_fc = 0;}
static void btn(int b){worm_ui_button(b, 1); worm_ui_button(b, 0);}

int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); worm_ui_now = 1000;

    /* по умолчанию синхронизация выключена: ни часов, ни транспорта */
    CK(W.sync == 0, "MIDI sync is OFF by default");
    CK(worm_sync_state() == 0, "sync state OFF");
    reset_counts(); render(44100);
    CK(c_f8 == 0 && c_fa == 0 && c_fc == 0, "sync OFF sends nothing");
    worm_play(); render(512);
    CK(c_fa == 0, "sync OFF does not send START");
    worm_stop(); render(512);
    CK(c_fc == 0, "sync OFF does not send STOP");

    /* мастер: 24 PPQN при 132 BPM ~= 52.8 импульса в секунду */
    W.bpm = 132.f; W.sync = 1; worm_sync_apply();
    CK(worm_sync_state() == 1, "sync ON without external clock is master");
    reset_counts(); render(44100);
    CK(c_f8 >= 50 && c_f8 <= 56, "master sends 24 PPQN (~53 clocks/s at 132 BPM)");

    /* транспорт мастера */
    reset_counts(); worm_play(); render(1024);
    CK(c_fa == 1, "master PLAY sends START");
    reset_counts(); worm_stop(); render(1024);
    CK(c_fc == 1, "master STOP sends STOP");

    /* внешние часы: темп подхватывается, свои часы не шлются */
    worm_sync_apply(); worm_sync_ext_clock(120.f);
    CK(W.bpm >= 119.5f && W.bpm <= 120.5f, "external clock sets 120 BPM");
    CK(worm_sync_state() == 2, "external clock makes the FM-1 slave");
    reset_counts();
    for (int i = 0; i < 86; i++) { render(256); worm_sync_ext_clock(120.f); }
    CK(c_f8 == 0, "slave does not send its own clock");
    reset_counts(); render(44100);   /* внешние часы пропали -> снова мастер */
    CK(c_f8 > 0, "without external clock the FM-1 becomes master again");

    /* транспорт из MIDI IN не возвращается в USB */
    worm_sync_apply(); reset_counts(); worm_sync_ext_start(); render(512);
    CK(c_fa == 0, "START from MIDI IN is not echoed to USB");
    reset_counts(); worm_sync_ext_stop(); render(512);
    CK(c_fc == 0, "STOP from MIDI IN is not echoed to USB");
    reset_counts(); worm_sync_ext_continue(); render(512);
    CK(c_fa == 0 && c_fb == 0, "CONTINUE from MIDI IN is not echoed to USB");

    /* чужой транспорт не «съедает» следующий свой START: FM-1 остаётся мастером */
    worm_sync_apply(); worm_sync_ext_start(); render(512);
    reset_counts(); worm_play(); render(512);
    CK(c_fa == 1, "own START still goes out after an external START");

    /* CONTINUE продолжает с текущей позиции, а не с начала */
    W.sync = 1; worm_sync_apply(); worm_play(); render(44100);   /* ~8 шагов при 132 BPM */
    int step_before = W.trk_step[0];
    CK(step_before > 0, "sequencer advanced before STOP");
    worm_stop(); render(512);
    worm_sync_ext_continue(); render(512);
    CK(W.run == 1, "CONTINUE starts the sequencer");
    /* pos уже сдвинут на следующий шаг после сыгранного: CONTINUE играет его сразу (без trk_reset);
     * сброс дал бы шаг 0, продолжение — step_before+1 */
    CK(W.trk_step[0] == step_before + 1, "CONTINUE resumes at the next step (no reset to 0)");
    CK(c_fb == 0, "CONTINUE is not echoed to USB");
    worm_stop(); render(512);

    /* GLO > SYNC: вкладка 10, SELECT выбирает, OCT+ применяет */
    W.sync = 0; to(S_NOTE); btn(7); U.tab = 9; CK(U.scr == S_SET, "GLO opens");
    CK(ntabs() == 10, "GLO has ten tabs");
    worm_ui_enc(0, 1);
    CK(U.confirm == 13 && W.sync == 0, "SYNC knob asks for OCT+");
    btn(0);
    CK(!U.confirm && W.sync == 0, "OCT- cancels SYNC");
    to(S_NOTE); btn(7); U.tab = 9; worm_ui_enc(0, 1); btn(1);
    CK(!U.confirm && W.sync == 1, "OCT+ applies SYNC ON");

    /* персист: rsv[4] (смещение 15 в proj_t) */
    W.sync = 1; worm_store_proj_save();
    W.sync = 0; worm_store_proj_load();
    CK(W.sync == 1, "SYNC ON survives project reload");
    W.sync = 0; worm_store_proj_save();
    nor[0xDF00F] = 0xFF; W.sync = 1; worm_store_proj_load();
    CK(W.sync == 0, "unset/garbage sync byte loads OFF");
    worm_store_proj_save();
    W.sync = 1; worm_store_proj_load();
    CK(W.sync == 0, "project saved with SYNC OFF reloads OFF");

    printf(ok ? "MIDI SYNC OK\n" : "MIDI SYNC FAIL\n");
    return !ok;
}
