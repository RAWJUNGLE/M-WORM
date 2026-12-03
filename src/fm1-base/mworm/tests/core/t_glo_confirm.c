/* GLO: подтверждение на всех 6 страницах (SELECT выбирает, OCT+ применяет, OCT- отменяет), значения по умолчанию,
 * чужое подтверждение (SAVE / ALGO) не переносится в GLO, настройки проекта во время игры пишутся во флеш только после STOP,
 * старый проект (нулевой резерв) не включает PAGE DUP. Плюс OP4 (FILTER) закрыта на ударных дорожках. */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
static int erases;
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){erases++; memset(nor + a, 0xFF, l); return 0;}
void worm_midi_out(int s, int a, int b){(void)s; (void)a; (void)b;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static void btn(int b){worm_ui_button(b, 1); worm_ui_button(b, 0);}
static void tick(void){uint32_t a, b, c, d, e, f; worm_ui_lights(&a, &b, &c, &d, &e, &f);}
static void glo(int tab){btn(7); U.tab = tab;}
enum { OCTM = 0, OCTP = 1, GLO = 7, SAVE = 9 };
int main(void)
{
    memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init();
    /* значения по умолчанию: MASTER / COMPUTER / ALWAYS ON / AUDIO+MIDI / DG1 / OFF */
    CK(W.usb_out == 0, "default AUDIO OUT = MASTER"); CK(W.usb_host == 0, "default USB MIDI = COMPUTER");
    CK(W.usb_local == 1, "default SPEAKER = ALWAYS ON"); CK(W.usb_mode == 1, "default USB MODE = AUDIO+MIDI");
    CK(W.theme == 0, "default COLOR = DG1"); CK(W.pg_nodup == 1, "default PAGE DUP = OFF");

    /* каждая страница: SELECT не применяет, OCT- отменяет, OCT+ применяет */
    struct { int tab, d; int8_t *v; int want; const char *n; } P[6] = {
        {0, 1, &W.usb_out, 1, "AUDIO OUT"}, {1, 1, &W.usb_host, 1, "USB MIDI"}, {2, -1, &W.usb_local, 0, "SPEAKER"},
        {3, -1, &W.usb_mode, 0, "USB MODE"}, {4, 1, &W.theme, 1, "COLOR"}, {5, -1, &W.pg_nodup, 0, "PAGE DUP"}};
    for (int i = 0; i < 6; i++) {
        char m[96]; const int8_t old = *P[i].v;
        to(S_NOTE); glo(P[i].tab); worm_ui_enc(0, P[i].d);
        sprintf(m, "%s: knob asks for OCT+", P[i].n); CK(U.confirm != 0, m);
        if (P[i].tab != 4) { sprintf(m, "%s: knob alone does not apply", P[i].n); CK(*P[i].v == old, m); }
        btn(OCTM); sprintf(m, "%s: OCT- cancels", P[i].n); CK(*P[i].v == old && !U.confirm, m);
        sprintf(m, "%s: OCT- returns to the last menu", P[i].n); CK(U.scr == S_NOTE, m);
        glo(P[i].tab); worm_ui_enc(0, P[i].d); btn(OCTP);
        sprintf(m, "%s: OCT+ applies", P[i].n); CK(*P[i].v == P[i].want && !U.confirm, m);
        *P[i].v = old;
    }

    /* SAVE-диалог открыт, жмём GLO: OCT+ в GLO не должен сохранять паттерн */
    to(S_NOTE); worm_ui_button(SAVE, 1); worm_ui_button(SAVE, 0); CK(U.scr == S_SAV && U.confirm == 2, "SAVE dialog");
    int e0 = erases; btn(GLO); CK(U.scr == S_SET && U.confirm == 0, "GLO cancels the pending SAVE");
    U.tab = 2; btn(OCTP); CK(erases == e0, "OCT+ in GLO does not save the pattern");
    /* ALGO-подтверждение тоже не переносится */
    to(S_OSC); worm_ui_enc(1, 1); CK(U.scr == S_ALG && U.confirm == 1, "ALGO dialog");
    const int oa = W.p[P_OA]; btn(GLO); CK(U.confirm == 0, "GLO cancels the pending ALGO");
    btn(OCTP); CK(W.p[P_OA] == oa, "OCT+ in GLO does not change ALGO");
    /* смена страницы GLO отменяет выбор (COLOR возвращает схему) */
    to(S_NOTE); glo(4); worm_ui_enc(0, 2); CK(W.theme == 2 && U.confirm == 7, "COLOR preview");
    btn(GLO); to(S_NOTE); CK(W.theme == 0 && !U.confirm, "leaving GLO restores the scheme");

    /* PAGE DUP во время игры: флеш не стирается до STOP */
    static int16_t o[128]; W.pg_nodup = 1; worm_store_proj_save(); worm_play(); worm_render(o, 64); CK(W.run, "playing"); e0 = erases; to(S_NOTE); glo(5); worm_ui_enc(0, -1); btn(OCTP);
    CK(W.pg_nodup == 0, "PAGE DUP ON applied"); tick(); CK(erases == e0, "no flash erase while playing");
    worm_stop(); worm_render(o, 64); tick(); CK(erases == e0 + 1, "saved after STOP");
    W.pg_nodup = 1; worm_store_proj_load(); CK(W.pg_nodup == 0, "PAGE DUP ON survives reload");
    /* старый проект: резервные байты нулевые -> OFF */
    W.pg_nodup = 1; worm_store_proj_save();   /* OFF пишется нулём — так же выглядит резерв старых проектов */
    W.pg_nodup = 0; worm_store_proj_load(); CK(W.pg_nodup == 1, "old project (zero reserve) loads PAGE DUP OFF");

    /* OP4 на ударной дорожке */
    worm_select_track(0); W.p[P_OA] = ALGO_FD; worm_trk_sync(); to(S_NOTE); U.rec = 1;
    op_menu(3); CK(U.scr != S_FLT, "OP4 does not open FILTER on FM-DRUM");
    W.p[P_OA] = ALGO_VA; op_menu(3); CK(U.scr == S_FLT, "OP4 opens FILTER on VA");
    W.p[P_OA] = ALGO_MD; tick(); CK(U.scr != S_FLT, "FILTER closes when the track becomes MD");
    printf(ok ? "GLO CONFIRM OK\n" : "GLO CONFIRM FAIL\n");
    return ok ? 0 : 1;
}
