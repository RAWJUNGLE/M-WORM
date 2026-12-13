/* Смена паттерна/банка во время игры: применяется в аудио-потоке на границе такта, до шагов чанка.
 * Раньше распаковка шла из UI-потока с опозданием до кадра — аудио читало наполовину новый патч (щелчки,
 * чужие/двойные триггеры на границе). Проверяем: слот меняется в том же чанке, что и граница такта,
 * не раньше; позиции треков сбрасываются; шаг 1 нового паттерна играет сразу после границы.
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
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
static void step_on(int t, int s, int note){step_t *st = &W.pats[t].s[s]; worm_step_init(st); st->on = 1; st->note = (uint8_t)note; st->vel = 100;}

int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); worm_ui_now = 1000;
    worm_store_bank_load(0);
    W.bpm = 120.f;   /* шаг 11025 сэмплов, такт 176400 */
    /* паттерн A (слот 0): шаги 0/4/8/12 нотой 60; паттерн B (слот 1): шаг 0 нотой 72 */
    for (int s = 0; s < 16; s += 4) step_on(0, s, 60);
    CK(worm_store_pat_switch(1) == 0, "to B");
    step_on(0, 0, 72);
    CK(worm_store_pat_switch(0) == 0, "back to A");
    CK(worm_store_bank_save(0) == 0, "save bank to flash mock");
    CK(worm_store_bank_clean(), "bank clean before play");

    worm_play();
    /* до первой границы такта */
    uint32_t b0 = worm_bar_count();
    for (int i = 0; i < 20000 && worm_bar_count() == b0; i++) render(256);
    CK(worm_bar_count() == b0 + 1, "first bar crossed");
    CK(W.slot == 0, "still pattern A");
    /* середина такта: очередь на B */
    for (int i = 0; i < 345; i++) render(256);   /* ~0.5 такта */
    pat_request(1);
    CK(pend_pat == 1 && W.slot == 0, "B queued, still playing A");
    /* чанками до смены: слот меняется ровно в чанке с приростом barn */
    int flipped = 0, flip_barn_ok = 0, early = 0;
    for (int i = 0; i < 4000 && !flipped; i++) {
        uint32_t bb = worm_bar_count();
        render(256);
        if (W.slot == 1 && !flipped) { flipped = 1; flip_barn_ok = (worm_bar_count() == bb + 1); }
        else if (W.slot == 1 && worm_bar_count() == bb) early = 1;
    }
    CK(flipped, "queued pattern applied while playing");
    CK(flip_barn_ok && !early, "switch lands exactly on the bar boundary chunk");
    CK(pend_pat == 1, "UI pend still shown until lights consumes result");
    { uint32_t b1; static uint32_t bb_[1]; (void)bb_; worm_ui_lights(&b1, &b1, &b1, &b1, &b1, &b1); }
    CK(pend_pat < 0, "UI pend cleared after lights consumed result");
    /* шаг 1 паттерна B играет сразу после границы (позиции сброшены) */
    int s0 = 0;
    for (int i = 0; i < 48 && !s0; i++) { render(256); if (W.trk_step[0] == 0 && worm_synth_active_trk(0) > 0) s0 = 1; }
    CK(s0, "pattern B step 1 fires and sounds right after the switch (positions reset)");

    /* чистый банк при игре: set_bank_safe ставит в аудио-очередь, применяется на границе такта */
    CK(worm_store_bank_clean(), "bank still clean (commits are RAM-only, saved above)");
    for (int i = 0; i < 345; i++) render(256);   /* ~середина такта */
    set_bank_safe(1);
    CK(W.bank == 0, "bank B queued, still on bank A");
    int bflip = 0, bflip_ok = 0;
    for (int i = 0; i < 4000 && !bflip; i++) {
        uint32_t bb = worm_bar_count();
        render(256);
        if (W.bank == 1) { bflip = 1; bflip_ok = (worm_bar_count() == bb + 1); }
    }
    CK(bflip && bflip_ok && W.slot == 0, "bank switch lands on the bar boundary, pattern 1");

    worm_stop(); render(1024);
    CK(!W.run, "stopped");
    printf(ok ? "PAT SWITCH OK\n" : "PAT SWITCH FAIL\n");
    return !ok;
}
