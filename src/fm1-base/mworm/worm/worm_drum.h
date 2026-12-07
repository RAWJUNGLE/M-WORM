/* Движки FM-DRUM (Larsson, «Synthesis of drums and percussion with FM») и MD (Elektron Machinedrum TRX, модели TR-808).
 * Оба — ударные «в один выстрел»: у голоса свои внутренние огибающие, ворота (LEN) игнорируются, голос сам заканчивается.
 * Параметры лежат в слотах OSC1/OSC2 PLIST (как у FM; формат банков/пресетов/p-lock не меняется): worm_drum_slot[k].
 * Параметры: k=0 MODEL, k=1..8 — ручки K1..K8 (смысл зависит от модели), k=9 HPF (финальный ФВЧ), k=10 TUNE (±12 пт). */
#ifndef WORM_DRUM_H
#define WORM_DRUM_H
#include <stdint.h>
#define DR_NK 8
#define DR_N 11
#define DR_FD_NM 7     /* BD SD TOM CLAP RIM COWB CYMB */
#define DR_MD_NM 12    /* BD SD XT XC RS CP CL CB CH OH CY MA */
typedef struct {
  float ea, eb, em, ef, en, es, live;   /* огибающие (экспоненциальный спад), live — сумма для детекта конца */
  float lastout, xv, xf;                /* ретриг: последний выход, замороженное значение прошлого удара и позиция кроссфейда 0..1 */
  float fb[8], fb2[8], f[16];           /* память обратной связи (fb2 — предыдущий выход: в петле берётся среднее двух); состояния фильтров */
  uint32_t p[8], rng;                   /* фазы (FM: 4 пары несущая/модулятор; MD-шум: 6 прямоугольных) */
  int cnt, bn;                          /* счётчики: промежуток/хлопки */
} dr_t;
void worm_drum_reset(dr_t *s, int algo, const float *k);   /* новый удар: k[DR_N] — сырые значения слотов */
int  worm_drum_gen(float *o, int n, dr_t *s, int algo, const float *k, float pf, float g, float dg);   /* += n сэмплов; 1 = удар закончился */
#endif
