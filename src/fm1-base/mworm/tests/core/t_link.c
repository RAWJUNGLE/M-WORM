/* FLT LINK: объединение огибающих/фильтров (E3 за E0, E2 за E1, F2 за F1, все за E0) + хвост 0xBA в записи паттерна.
 * worm_synth.c и worm_store.c включены в тест: env_step/flt_run/pack_rec — статики.
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "worm.h"
#include "worm_store.c"
#include "worm_synth.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); (void)l; return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s, int a, int b){(void)s;(void)a;(void)b;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static uint8_t big[60000];
int main(void)
{
    worm_init();
    int16_t *tp = W.tr[0].p;
    /* E0 быстрый, E3/E2 медленные */
    tp[P_E0A] = 0; tp[P_E1A] = 0; tp[P_E2A] = 127; tp[P_E3A] = 127;
    voice_t v; memset(&v, 0, sizeof v); v.trk = 0;
    W.tr[0].lnk = 0;
    env_step(&v, 3, tp, 0, 256);
    CK(v.env[3] < 0.05f, "unlinked E3 attacks slow");
    memset(&v, 0, sizeof v); v.trk = 0; W.tr[0].lnk = LNK_AMPENV;
    env_step(&v, 3, tp, 0, 256);
    CK(v.env[3] > 0.9f, "AMPENV: E3 follows E0 attack");
    memset(&v, 0, sizeof v); v.trk = 0; W.tr[0].lnk = LNK_ALLENV;
    env_step(&v, 2, tp, 0, 256);
    CK(v.env[2] > 0.9f, "ALLENV: E2 follows E0 attack");
    W.tr[0].lnk = LNK_FLTENV;
    memset(&v, 0, sizeof v); v.trk = 0;
    env_step(&v, 2, tp, 0, 256);
    CK(v.env[2] > 0.9f, "FLTENV: E2 follows E1 attack");
    /* FLT LINK: F2 берёт параметры F1 (открыт), сам F2 закрыт */
    tp[P_F1T] = 1; tp[P_F1C] = 127; tp[P_F1R] = 0; tp[P_F1W] = 127; tp[P_F1E] = 64;
    tp[P_F2T] = 1; tp[P_F2C] = 0; tp[P_F2R] = 0; tp[P_F2W] = 127; tp[P_F2E] = 64;
    float x[256], ev[5] = {0,0,0,0,0}, vl[5] = {0,1,1,0,0}, dr[5] = {0,0,0,0,0};
    memset(&v, 0, sizeof v); v.trk = 0;
    for (int i = 0; i < 256; i++) x[i] = i == 0 ? 1.f : 0.f;
    W.tr[0].lnk = 0;
    flt_run(&v, tp, 0, 1, x, 256, ev, vl, dr, 1, 0);
    double e_un = 0; for (int i = 0; i < 256; i++) e_un += fabs((double)x[i]);
    memset(&v, 0, sizeof v); v.trk = 0;
    for (int i = 0; i < 256; i++) x[i] = i == 0 ? 1.f : 0.f;
    W.tr[0].lnk = LNK_FLT;
    flt_run(&v, tp, 0, 1, x, 256, ev, vl, dr, 1, 0);
    double e_li = 0; for (int i = 0; i < 256; i++) e_li += fabs((double)x[i]);
    printf("flt energy unlinked=%.3f linked=%.3f\n", e_un, e_li);
    CK(e_li > e_un * 1.5, "FLT: F2 follows F1 (open) when linked");
    /* хвост 0xBA: pack/unpack линков */
    worm_step_init(&W.pats[0].s[0]); W.pats[0].s[0].on = 1;
    for (int t = 0; t < NTRK; t++) W.tr[t].lnk = 0;
    W.tr[2].lnk = 5; W.tr[5].lnk = 8;
    uint8_t *e = pack_rec(big, big + sizeof big);
    CK(e != NULL, "pack with links");
    for (int t = 0; t < NTRK; t++) W.tr[t].lnk = 0;
    CK(unpack_rec(big, e) == 0, "unpack with links");
    CK(W.tr[2].lnk == 5 && W.tr[5].lnk == 8 && W.tr[0].lnk == 0, "link bits round-trip");
    printf(ok ? "LINK OK\n" : "LINK FAIL\n");
    return !ok;
}
