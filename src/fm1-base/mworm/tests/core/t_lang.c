/* Язык UI: по умолчанию EN; RU — словарь ft() (lang_tr), глифы кириллицы в WF11/11B/12B/14B,
 * переключатель GLO > LANG (вкладка 9, confirm 12), персист в proj_t.rsv[3] (старые проекты = EN).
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
static uint8_t fb1[240 * 240], fb2[240 * 240];

int main(void)
{
    memset(nor, 0xFF, sizeof nor);
    worm_init(); worm_ui_init();
    CK(worm_lang_ru == 0, "default language is EN");
    /* EN mode: ft() itself skips lang_tr (flag gate), verified by the bit-identical EN shots */
    worm_lang_ru = 1;
    CK(!strcmp(lang_tr("ENV"), "\x8e\x83\x88\x81"), "RU: ENV -> ОГИБ");
    CK(!strcmp(lang_tr("CUTOFF"), "\x8e\x92\x91\x85\x97"), "RU: CUTOFF -> ОТСЕЧ");
    CK(!strcmp(lang_tr("ON"), "\x82\x8a\x8b"), "RU: ON -> ВКЛ");
    CK(!strcmp(lang_tr("ZZZZ"), "ZZZZ"), "RU: miss -> unchanged");
    CK(!strcmp(lang_tr("VA"), "\x82\x80"), "RU: VA -> ВА");
    CK(!strcmp(lang_tr("FM"), "\x94\x8c"), "RU: FM -> ФМ");
    CK(!strcmp(lang_tr("LFO"), "\x8b\x94\x8e"), "RU: LFO -> ЛФО");
    CK(!strcmp(lang_tr("GRID"), "\x84\x8b\x88\x8d\x80"), "RU: GRID (grid size) -> ДЛИНА");
    CK(!strcmp(lang_tr("PATTERN A01"), "\x8f\x80\x92\x92\x85\x90\x8d A01"), "RU token: PATTERN in composite");
    CK(!strcmp(lang_tr("LFO1 DEST"), "\x8b\x94\x8e" "1 " "\x96\x85\x8b\x9c"), "RU tokens: LFO1 DEST");
    CK(!strcmp(lang_tr("CH 3"), "\x8a\x8d 3"), "RU token: CH 3 -> КН 3");
    /* render: RU frame differs from EN and is not blank */
    worm_select_track(0);
    worm_lang_ru = 0; U.scr = S_ENV; U.env = 0; worm_ui_render(fb1);
    worm_lang_ru = 1; worm_ui_render(fb2);
    CK(memcmp(fb1, fb2, sizeof fb1) != 0, "RU render differs from EN");
    { int nz = 0; for (int i = 0; i < 240 * 240; i++) nz += fb2[i] != 0; CK(nz > 500, "RU render has pixels"); }
    /* persistence: proj save/load round-trips the language byte */
    worm_store_proj_save();
    worm_lang_ru = 0;
    worm_store_proj_load();
    CK(worm_lang_ru == 1, "language persists over proj save/load");
    /* GLO > LANG tab: SELECT picks, OCT+ applies */
    worm_lang_ru = 0; U.scr = S_SET; U.tab = 8; U.confirm = 0; U.set_prev = S_NOTE; U.set_tab = 0;
    CK(ntabs() == 10, "GLO has 10 tabs");
    worm_ui_enc(0, 1);
    CK(U.confirm == 12 && U.pending_usb == 1, "LANG: SELECT arms confirm 12");
    worm_ui_button(1, 1);
    CK(worm_lang_ru == 1, "LANG: OCT+ applies RU");
    printf(ok ? "LANG OK\n" : "LANG FAIL\n");
    return ok ? 0 : 1;
}
