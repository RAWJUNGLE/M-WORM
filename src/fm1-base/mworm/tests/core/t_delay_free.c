/* DELAY TIME: 0..9 — деления от темпа (1/16, 1/12T, 1/16., 1/8, 1/6T, 1/8., 1/4, 1/2T, 1/4., 1/2), >=10 — свободное время 10 мс..0.5 с.
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "worm_ui.c"
int worm_flash_read(uint32_t a,void*b,uint32_t l){(void)a;memset(b,0xFF,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s,int a,int b){(void)s;(void)a;(void)b;}
static int16_t dout[256 * 2]; static float dprev; static uint32_t dpos;
static float render_md(uint32_t n){float m = 0.f; uint32_t done = 0; while (done < n) {uint32_t b = n - done; if (b > 256) b = 256; worm_render(dout, (int)b); done += b; dpos += b;
 for (int i = 0; i < (int)b; i++) { float l = (float)dout[i * 2] / 32768.f; float d = fabsf(l - dprev); if (d > m) m = d; dprev = l; }} return m;}
static void winrms(uint32_t at, uint32_t len, double *pl, double *pr){double sl = 0, sr = 0; uint32_t done = 0;
 if (dpos < at) render_md(at - dpos);
 while (done < len) { uint32_t b = len - done; if (b > 256) b = 256; worm_render(dout, (int)b); done += b; dpos += b;
  for (int i = 0; i < (int)b; i++) { double l = dout[i * 2] / 32768.0, r = dout[i * 2 + 1] / 32768.0; sl += l * l; sr += r * r; } }
 *pl = sqrt(sl / len); *pr = sqrt(sr / len);}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
int main(void){char b[16];
 CK(fabsf(worm_delay_free(10)-.01f)<.002f,"free time starts at 10ms");
 CK(fabsf(worm_delay_free(127)-.5f)<.02f,"free time ends at 0.5s (buffer)");
 float prev=0; int mono=1;
 for(int v=10;v<=127;v++){float t=worm_delay_free(v); if(t<prev)mono=0; prev=t;}
 CK(mono,"free time monotonic");
 worm_fmt(P_XT,0,b); CK(!strcmp(b,"1/16"),"XT 0 = 1/16 division");
 worm_fmt(P_XT,1,b); CK(!strcmp(b,"1/12T"),"XT 1 = 1/12 triplet eighth");
 worm_fmt(P_XT,2,b); CK(!strcmp(b,"1/16."),"XT 2 = 1/16. dotted sixteenth");
 worm_fmt(P_XT,3,b); CK(!strcmp(b,"1/8"),"XT 3 = 1/8 division");
 worm_fmt(P_XT,4,b); CK(!strcmp(b,"1/6T"),"XT 4 = 1/6 triplet quarter");
 worm_fmt(P_XT,5,b); CK(!strcmp(b,"1/8."),"XT 5 = 1/8. dotted eighth");
 worm_fmt(P_XT,8,b); CK(!strcmp(b,"1/4."),"XT 8 = 1/4. dotted quarter");
 worm_fmt(P_XT,9,b); CK(!strcmp(b,"1/2"),"XT 9 = 1/2 division");
 worm_fmt(P_XT,127,b); CK(!strcmp(b,"500ms"),"XT 127 = 500ms");
 worm_fmt(P_XT,10,b); CK(!strcmp(b,"10ms"),"XT 10 = 10ms");
 /* HOME в FX: sync <-> free без скачка и с памятью свободного значения */
 worm_init(); worm_ui_init(); W.bpm=120.f;
 W.p[P_XT]=1; xt_toggle(); CK(W.p[P_XT]>=10,"HOME: sync 1/12T -> free");
 xt_toggle(); CK(W.p[P_XT]==1,"HOME: free -> back to 1/12T");
 wt(P_XT,90); xt_toggle(); CK(W.p[P_XT]<10,"free 90 -> sync");
 xt_toggle(); CK(W.p[P_XT]==90,"free value remembered after round trip");
 /* ручка DELAY TIME не пересекает границу режимов; HOME (кнопка 8) режимы переключает */
 to(S_FX); U.tab=0;
 wt(P_XT,9); enc_rate_reset(0); knob(0,1); CK(W.p[P_XT]==9,"knob at sync endstop (1/2) stays sync");
 enc_rate_reset(0); knob(0,-1); CK(W.p[P_XT]==8,"knob steps sync divisions");
 worm_ui_button(8,1); worm_ui_button(8,0); CK(W.p[P_XT]>=10,"HOME button: sync -> free");
 wt(P_XT,10); enc_rate_reset(0); knob(0,-1); CK(W.p[P_XT]==10,"knob at free endstop (10ms) stays free");
 worm_ui_button(8,1); worm_ui_button(8,0); CK(W.p[P_XT]<10,"HOME button: free -> sync");
 /* переключение TIME под сигналом: без кроссфейда отводов — щелчок (скачок фазы). Синус: базовый наклон мал. */
 worm_store_bank_load(0); worm_select_track(0); U.chan = 0; W.bpm = 120.f;
 wt(P_OW, 0); wt(P_OL, 127); wt(P_SDL, 127); wt(P_SRV, 0); wt(P_SCH, 0);
 wt(P_XMX, 127); wt(P_XFB, 0); wt(P_C0L + 0, 100); wt(P_XT, 3);
 dprev = 0.f; worm_live_on(69, 100);
 render_md(22050);
 float base = render_md(4096);
 wt(P_XT, 100);
 float sw = render_md(8192);
 CK(sw < base * 2.f, "delay TIME switch: no click (tap crossfade)");
 worm_live_off(69); render_md(4096);
 /* дуга ручки TIME считается внутри текущего режима */
 CK(fabsf(knob_frac(P_XT, 0.f)) < 1e-6f && fabsf(knob_frac(P_XT, 9.f) - 1.f) < 1e-6f, "knob arc: sync mode spans full arc");
 CK(fabsf(knob_frac(P_XT, 10.f)) < 1e-6f && fabsf(knob_frac(P_XT, 127.f) - 1.f) < 1e-6f && fabsf(knob_frac(P_XT, 68.5f) - .5f) < 1e-6f, "knob arc: free mode spans full arc");
 /* пинг-понг: короткий всплеск шума, повторы чередуют стороны (ОС с правого отвода);
  * XT=6 (1/4 при 120 BPM -> 0.5 с = 22050 сэмплов, spread 2048) */
 worm_store_bank_load(0); worm_synth_init(); worm_select_track(0); U.chan = 0; W.bpm = 120.f;
 wt(P_OW, 5); wt(P_OL, 127); wt(P_SDL, 127); wt(P_SRV, 0); wt(P_SCH, 0);
 wt(P_XMX, 127); wt(P_XFB, 100); wt(P_XFL, 0); wt(P_C0L + 0, 100); wt(P_XT, 6);
 dpos = 0; dprev = 0.f; worm_live_on(69, 100); render_md(2048); worm_live_off(69);
 { double l1, r1, l2, r2;
   winrms(21500, 2048, &l1, &r1);   /* первое эхо — левый отвод (22050) */
   winrms(48200, 2048, &l2, &r2);   /* повтор R2 (2T+2S=48196) — правый отвод */
   CK(l1 > r1 * 2.f, "ping-pong: first echo dominates left");
   CK(r2 > l2 * 1.15f, "ping-pong: later echo dominates right"); }
 /* деления 1/4 и 1/2 не складываются в одно время: буфер ~1 с (44104 int16), без ОС — одно эхо.
  * Раньше (float 0.5 с) при 120 BPM оба делились на 0.25 с и звучали одинаково */
 { double e6a, e6b, e9a, e9b;
   for (int sc = 0; sc < 2; sc++) {
     worm_store_bank_load(0); worm_synth_init(); worm_select_track(0); U.chan = 0; W.bpm = 120.f;
     wt(P_OW, 5); wt(P_OL, 127); wt(P_SDL, 127); wt(P_SRV, 0); wt(P_SCH, 0);
     wt(P_XMX, 127); wt(P_XFB, 0); wt(P_XFL, 0); wt(P_C0L + 0, 100); wt(P_XT, sc ? 9 : 6);
     dpos = 0; dprev = 0.f; worm_live_on(69, 100); render_md(2048); worm_live_off(69);
     double ea, eb, l, r;
     winrms(21000, 4096, &l, &r); ea = l + r;    /* окно эха 1/4 (22050) */
     winrms(43000, 4096, &l, &r); eb = l + r;    /* окно эха 1/2 (44100) */
     if (sc) { e9a = ea; e9b = eb; } else { e6a = ea; e6b = eb; }
   }
   /* окна сравниваются между сценариями: сухой хвост голоса длинный, абсолютной тишины в окнах нет */
   CK(e6a > .1 && e6a > e9a * 2.f, "delay 1/4 at 120 BPM echoes at 0.5 s (early window wins in 1/4)");
   CK(e9b > .1 && e9b > e6b * 2.f, "delay 1/2 at 120 BPM echoes at 1.0 s (late window wins in 1/2)"); }
 /* LFO -> DELAY TIME: время дилея обязано двигаться модуляцией (раньше XT читался из PP без fxp — тишина) */
 { static float lA[44100], lB[44100];
   for (int sc = 0; sc < 2; sc++) {
     worm_store_bank_load(0); worm_synth_init(); worm_select_track(0); U.chan = 0; W.bpm = 120.f;
     wt(P_OW, 5); wt(P_OL, 127); wt(P_SDL, 127); wt(P_SRV, 0); wt(P_SCH, 0);
     wt(P_XMX, 127); wt(P_XFB, 0); wt(P_C0L + 0, 100); wt(P_XT, 6);
     wt(P_L0D, worm_dest_index(P_XT)); wt(P_L0P, sc ? 127 : 0); wt(P_L0S, 60); wt(P_L0W, 0); wt(P_L0M, 0);
     worm_live_on(69, 100);
     float *dst = sc ? lB : lA; uint32_t done = 0; int nn = 0;
     while (done < 44100) { uint32_t b = 44100 - done; if (b > 256) b = 256; worm_render(dout, (int)b); done += b;
       for (uint32_t i = 0; i < b; i++) dst[nn++] = (float)dout[i * 2] / 32768.f; }
     worm_live_off(69);
   }
   double sd = 0, sa = 0;
   for (int i = 0; i < 44100; i++) { double d = lB[i] - lA[i]; sd += d * d; sa += (double)lA[i] * lA[i]; }
   CK(sa > 0 && sqrt(sd / sa) > 0.3, "LFO assigned to DELAY TIME modulates the delay time"); }
 printf(ok?"DELAY FREE OK\n":"DELAY FREE FAIL\n");return !ok;}
