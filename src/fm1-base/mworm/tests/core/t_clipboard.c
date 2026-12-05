/* Буфер обмена: OP6 копировать, PIT вставить, GLO2 очистить — для канала (SEL / TRACKS), паттерна (PATTERN) и шага (STEP SEQ).
 * Плюс SEL без удержания и REC: короткое нажатие = STEP SEQ, удержание = запись на лету. */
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
static void tick(void){uint32_t a, b, c, d, e, f; worm_ui_lights(&a, &b, &c, &d, &e, &f);}
static int keyof(int role){for (int i = 0; i < 25; i++) if (krole(i) == role) return i; return -1;}
static void press(int i){worm_ui_key(i, 1);} static void rel(int i){worm_ui_key(i, 0);}
static void hold_do(int k, int op){press(k); press(op); rel(op); rel(k);}
enum { SEL = 3, REC = 13 };
int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); worm_store_bank_load(W.bank);   /* как при загрузке (app.c) */
    /* SEL: нажатие открывает TRACKS, второе закрывает (без удержания) */
    to(S_NOTE); worm_ui_button(SEL, 1); worm_ui_button(SEL, 0); CK(U.scr == S_VOX, "SEL tap opens TRACKS");
    /* канал: T1 -> T3 */
    const int k1 = keyof(0), k3 = keyof(2);
    CK(k1 >= 0 && k3 >= 0, "track keys");
    press(k1); W.p[P_ADW] = 99; W.p[P_F1C] = 17; worm_trk_sync(); W.pats[0].s[5].on = 1; rel(k1);
    const int16_t def_adw = W.tr[4].p[P_ADW];
    hold_do(k1, KEY_OP6); CK(U.msg_k == MK_COPY, "channel copied");
    hold_do(k3, KEY_PIT); CK(W.tr[2].p[P_ADW] == 99 && W.tr[2].p[P_F1C] == 17, "channel pasted into held channel");
    CK(U.msg_k == MK_PASTE && U.msg_n == 2, "paste message names T3");
    CK(W.tr[0].p[P_ADW] == 99, "source channel unchanged");
    hold_do(k1, KEY_GLO2); CK(W.tr[0].p[P_ADW] == def_adw && !W.pats[0].s[5].on, "channel cleared (sound + sequence)");
    /* MIDI-дорожку нельзя вставить в звуковую */
    worm_clip_ch_copy(NTRK); CK(worm_clip_ch_paste(1) < 0, "MIDI clip does not paste into a sound channel");
    worm_ui_button(SEL, 1); worm_ui_button(SEL, 0); CK(U.scr != S_VOX, "second SEL tap closes TRACKS");

    /* шаг: в STEP SEQ (REC) */
    worm_select_track(0); U.chan = 0; to(S_NOTE);
    worm_ui_button(REC, 1); worm_ui_now += 50; tick(); worm_ui_button(REC, 0); CK(U.rec && !U.live, "REC tap opens STEP SEQ");
    step_t *s0 = &W.pats[0].s[0], *s3 = &W.pats[0].s[3];
    memset(s0, 0, sizeof *s0); memset(s3, 0, sizeof *s3); s0->on = 1; s0->note = 61; s0->vel = 77; s0->mt = 5;
    const int ks0 = keyof(0), ks3 = keyof(3);
    /* подсказки COPY/CLEAR: короткий тап по шагу не мигает, удержание — показывает */
    {uint32_t b,k,db,dk,bb,bk;
     press(ks3); tick(); worm_ui_lights(&b,&k,&db,&dk,&bb,&bk);
     CK(!(k & (1u << KEY_OP6)) && (dk & (1u << KEY_OP6)), "copy hint stays dim on a short step tap");
     worm_ui_now += 401; tick(); worm_ui_lights(&b,&k,&db,&dk,&bb,&bk);
     CK((k & (1u << KEY_OP6)) && (k & (1u << KEY_GLO2)), "copy/clear hints light after holding a step");
     rel(ks3); memset(s3, 0, sizeof *s3);}
    hold_do(ks0, KEY_OP6); CK(s0->on, "copy does not toggle the held step");
    hold_do(ks3, KEY_PIT); CK(s3->on && s3->note == 61 && s3->vel == 77 && s3->mt == 5, "step pasted");
    hold_do(ks0, KEY_GLO2); CK(!s0->on && !s0->note, "step cleared");
    worm_ui_button(REC, 1); worm_ui_now += 50; tick(); worm_ui_button(REC, 0); CK(!U.rec, "REC tap closes STEP SEQ");
    /* REC удержание: запись на лету защёлкивается после отпускания, повторное нажатие — стоп */
    static int16_t ob[128];
    worm_ui_button(REC, 1); for (int i = 0; i < 30; i++) { worm_ui_now += 20; tick(); worm_render(ob, 64); }
    CK(U.live && W.run, "REC hold starts live recording");
    worm_ui_button(REC, 0); CK(U.live && U.rec, "REC release keeps live recording latched");
    worm_ui_button(REC, 1); worm_ui_button(REC, 0); CK(!U.live && !U.rec, "second REC tap ends live recording");
    worm_stop(); worm_render(ob, 64);

    /* паттерн: A01 (с данными) -> A05, очистка A05 */
    to(S_NOTE); W.pats[0].s[2].on = 1; W.pats[0].s[2].note = 50; worm_store_bank_save(W.bank);
    to(S_PTN); U.pick_prev = S_NOTE;
    const int p0 = keyof(0), p4 = keyof(4);
    hold_do(p0, KEY_OP6); CK(W.slot == 0 && U.msg_k == MK_COPY, "pattern copied, no switch");
    to(S_PTN); hold_do(p4, KEY_PIT); CK(U.msg_k == MK_PASTE && W.slot == 0, "pattern pasted, still on A01");
    CK((worm_store_bank_used() >> 4) & 1u, "A05 now has data");
    worm_store_pat_switch(4); CK(W.pats[0].s[2].on && W.pats[0].s[2].note == 50, "A05 holds the copy");
    worm_store_pat_switch(0); to(S_PTN); hold_do(p4, KEY_GLO2); CK(U.msg_k == MK_CLR, "pattern cleared");
    CK(!((worm_store_bank_used() >> 4) & 1u), "A05 empty after clear");
    printf(ok ? "CLIPBOARD OK\n" : "CLIPBOARD FAIL\n");
    return ok ? 0 : 1;
}
