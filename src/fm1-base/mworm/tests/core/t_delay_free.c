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
static int16_t dout[256 * 2]; static float dprev;
static float render_md(uint32_t n){float m = 0.f; uint32_t done = 0; while (done < n) {uint32_t b = n - done; if (b > 256) b = 256; worm_render(dout, (int)b); done += b;
 for (int i = 0; i < (int)b; i++) { float l = (float)dout[i * 2] / 32768.f; float d = fabsf(l - dprev); if (d > m) m = d; dprev = l; }} return m;}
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
 printf(ok?"DELAY FREE OK\n":"DELAY FREE FAIL\n");return !ok;}
