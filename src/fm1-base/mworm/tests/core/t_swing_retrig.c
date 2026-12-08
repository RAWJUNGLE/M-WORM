/* Свинг + ретриггер: повторы ретриггера не должны обрезаться следующим шагом при свинге
 * (раньше fire_step убивал запись по времени запуска шага, а не звучания — на swing 75 серия умирала после 1-го удара).
 * worm_seq.c включён в тест, синт заменён счётчиком note-on.
 * Сборка (хост): см. scripts/run_core_tests.sh */
/* repro: swing + retrigger over many bars; counts note-ons via synth stub */
#include <stdio.h>
#include <string.h>
#include "worm.h"
#include "worm_seq.c"
/* flash stubs */
static uint8_t nor[1<<20];
int worm_flash_read(uint32_t a,void*b,uint32_t l){memcpy(b,nor+a,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s,int a,int b){(void)s;(void)a;(void)b;}
uint32_t worm_ui_now;
/* synth stubs: count note-ons */
static int n_on;
static uint32_t last_on[100000];
int worm_synth_note_on_v(const int16_t *e,int note,int vel,int gate,int trk,int primary,int lv){(void)e;(void)note;(void)vel;(void)gate;(void)trk;(void)primary;(void)lv; if(n_on<100000)last_on[n_on]=NOW; n_on++; return 0;}
void worm_synth_note_off(int i){(void)i;}
void worm_synth_note_off_lv(int n){(void)n;}
void worm_synth_note_off_lv_trk(int n,int t){(void)n;(void)t;}
void worm_synth_off_trk(int t){(void)t;}
void worm_synth_retrig_hint(int h){(void)h;}
int worm_synth_active_trk(int t){(void)t;return 0;}
void worm_synth_set_patch(const int16_t *p){(void)p;}
void worm_synth_i16(int on){(void)on;}
void worm_synth_offset(int f){(void)f;}
const int32_t *worm_synth_out24(void){static int32_t z[2];return z;}
void worm_tap_mode(int m){(void)m;}
int worm_synth_lim_take(void){return 0;}
void worm_synth_click(int a,int v){(void)a;(void)v;}
uint32_t worm_clk_(void){return 0;}

volatile int worm_prs_busy;
void worm_synth_init(void){}
void worm_synth_release_live_all(void){}
void worm_synth_render(int16_t *o,int n){(void)o;(void)n;}
/* misc externs worm_seq/worm_midi may reference */

static int16_t out[512];
static int steady50,steady75,steady50b,steady75b;
static void run_case(int swing,int rtr,int rtl,const char *label){
 worm_init();
 W.bpm=120; W.run=1;
 worm_select_track(0);
 W.tr[0].swg=(int16_t)swing; W.p[P_GSW]=(int16_t)swing;
 W.tr[0].len=16; W.p[P_GLN]=16;
 for(int t=0;t<NTRK;t++){ W.tr[t].p[P_AVOL]=100; }
 memset(W.pats[0].s,0,sizeof W.pats[0].s);
 for(int i=0;i<16;i++){ step_t *s=&W.pats[0].s[i]; worm_step_init(s); s->on=1; s->note=60; s->vel=100; s->len=9; s->rtr=(uint8_t)rtr; s->rtl=(uint8_t)rtl; }
 worm_trk_reload();
 /* arm: first render starts clocks */
 n_on=0;
 int bars=40;
 uint32_t bar_samples = worm_step_len()*16;
 int per_bar[64]={0};
 for(int b=0;b<bars;b++){
   int before=n_on;
   uint32_t done=0;
   while(done<bar_samples){int f=256; if(bar_samples-done<(uint32_t)f)f=(int)(bar_samples-done); worm_render(out,f); done+=(uint32_t)f;}
   per_bar[b]=n_on-before;
 }
 int st=(per_bar[bars-1]+per_bar[bars-2]+per_bar[bars-3])/3;
 if(swing==50&&rtr==9)steady50=st; if(swing==75&&rtr==9)steady75=st;
 if(swing==50&&rtr==6)steady50b=st; if(swing==75&&rtr==6)steady75b=st;
 printf("%s swing=%d rtr=%d steady=%d/bar\n",label,swing,rtr,st);
}
int main(void){
 memset(nor,0xFF,sizeof nor);
 run_case(50,9,0,"r1/4 len1");
 run_case(75,9,0,"r1/4 len1");
 run_case(50,6,0,"r24 len1");
 run_case(75,6,0,"r24 len1");
 /* свинг не должен резать ретриггер: hits при swing=75 не ниже, чем без свинга (минус допуск на округление сегментов),
  * и не взрываются (наложение серий) */
 if(steady75 < steady50*9/10) { printf("FAIL swing75 cuts retrig: %d vs %d\n",steady75,steady50); return 1; }
 if(steady75 > steady50*13/10+4) { printf("FAIL swing75 overlaps retrig: %d vs %d\n",steady75,steady50); return 1; }
 if(steady75b < steady50b*9/10 || steady75b > steady50b*13/10+4) { printf("FAIL rtr6 swing: %d vs %d\n",steady75b,steady50b); return 1; }
 printf("SWING RETRIG OK\n");
 return 0;
}
