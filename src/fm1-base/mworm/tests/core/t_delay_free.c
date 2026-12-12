/* DELAY TIME: 0..4 — прежние деления от темпа (совместимость патчей), >=5 — свободное время 10 мс..0.5 с.
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "worm_ui.c"
int worm_flash_read(uint32_t a,void*b,uint32_t l){(void)a;memset(b,0xFF,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s,int a,int b){(void)s;(void)a;(void)b;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
int main(void){char b[16];
 CK(fabsf(worm_delay_free(5)-.01f)<.002f,"free time starts at 10ms");
 CK(fabsf(worm_delay_free(127)-.5f)<.02f,"free time ends at 0.5s (buffer)");
 float prev=0; int mono=1;
 for(int v=5;v<=127;v++){float t=worm_delay_free(v); if(t<prev)mono=0; prev=t;}
 CK(mono,"free time monotonic");
 worm_fmt(P_XT,0,b); CK(!strcmp(b,"1/16"),"XT 0 = 1/16 division");
 worm_fmt(P_XT,2,b); CK(!strcmp(b,"3/16"),"XT 2 = 3/16 division");
 worm_fmt(P_XT,4,b); CK(!strcmp(b,"1/2"),"XT 4 = 1/2 division");
 worm_fmt(P_XT,127,b); CK(!strcmp(b,"500ms"),"XT 127 = 500ms");
 worm_fmt(P_XT,5,b); CK(!strcmp(b,"10ms"),"XT 5 = 10ms");
 /* HOME в FX: sync <-> free без скачка и с памятью свободного значения */
 worm_init(); worm_ui_init(); W.bpm=120.f;
 W.p[P_XT]=1; xt_toggle(); CK(W.p[P_XT]>=5,"HOME: sync 1/8 -> free");
 xt_toggle(); CK(W.p[P_XT]==1,"HOME: free -> back to 1/8");
 wt(P_XT,90); xt_toggle(); CK(W.p[P_XT]<5,"free 90 -> sync");
 xt_toggle(); CK(W.p[P_XT]==90,"free value remembered after round trip");
 /* ручка DELAY TIME не пересекает границу режимов; HOME (кнопка 8) режимы переключает */
 to(S_FX); U.tab=0;
 wt(P_XT,4); enc_rate_reset(0); knob(0,1); CK(W.p[P_XT]==4,"knob at sync endstop (1/2) stays sync");
 enc_rate_reset(0); knob(0,-1); CK(W.p[P_XT]==3,"knob steps sync divisions");
 worm_ui_button(8,1); worm_ui_button(8,0); CK(W.p[P_XT]>=5,"HOME button: sync -> free");
 wt(P_XT,5); enc_rate_reset(0); knob(0,-1); CK(W.p[P_XT]==5,"knob at free endstop (10ms) stays free");
 worm_ui_button(8,1); worm_ui_button(8,0); CK(W.p[P_XT]<5,"HOME button: free -> sync");
 printf(ok?"DELAY FREE OK\n":"DELAY FREE FAIL\n");return !ok;}
