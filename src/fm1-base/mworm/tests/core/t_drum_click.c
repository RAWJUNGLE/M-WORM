/* FM-DRUM: обратная связь модулятора (~0.2 цикла) на отрицательном наклоне синуса имела петлевое усиление < -1 — колебание на частоте
 * Найквиста в начале каждого удара BD/TOM/SD (щелчок «тик», шаг до 0.7 за сэмпл). Теперь у BD/TOM нет ВЧ-всплеска, а ретриг поверх
 * слышного хвоста (BD обеих машин) идёт через короткий кроссфейд без ступеньки.
 * Сборка: gcc -O1 -DFM1_HOST_TEST -Iworm -I. -I../include tests/core/t_drum_click.c $(ls worm/worm_*.c | grep -v worm_ui.c) div64.c -lm */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "worm.h"
int worm_flash_read(uint32_t a,void*b,uint32_t l){(void)a;memset(b,0xFF,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s,int a,int b){(void)s;(void)a;(void)b;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
static int16_t o[512];static float L[44100*4];
static int hit(int algo,int model,int every,double bpm){
 worm_init();W.bpm=(float)bpm;worm_select_track(0);W.mid=0;for(int u=1;u<NTRK;u++)W.tr[u].p[P_AVOL]=0;
 int16_t*p=W.tr[0].p;p[P_OA]=(int16_t)algo;worm_drum_defaults(algo,p);worm_drum_model(algo,p,model);p[P_SDL]=p[P_SRV]=p[P_SCH]=0;p[P_ADS]=0;p[P_AVOL]=100;
 memset(W.pats[0].s,0,sizeof W.pats[0].s);for(int i=0;i<16;i+=every){worm_step_init(&W.pats[0].s[i]);W.pats[0].s[i].on=1;W.pats[0].s[i].note=60;W.pats[0].s[i].vel=110;W.pats[0].s[i].len=LEN_DEF;}W.tr[0].len=16;
 worm_trk_reload();worm_play();int n=0;while(n<44100*3){worm_render(o,256);const int32_t*q=worm_synth_out24();for(int i=0;i<256;i++)L[n++]=q[2*i]/8388608.f;}
 worm_stop();return n;}
static double maxstep(int n,int from,int to){double m=0;for(int i=from+1;i<to&&i<n;i++){double d=fabs(L[i]-L[i-1]);if(d>m)m=d;}return m;}
int main(void){
 /* изолированный удар: FD BD и TOM — без всплеска у Найквиста */
 for(int m=0;m<3;m+=2){int n=hit(ALGO_FD,m,16,60);double ms=maxstep(n,0,44100);double e=0,d=0;for(int i=1;i<44100;i++){e+=L[i]*L[i];d+=(L[i]-L[i-1])*(L[i]-L[i-1]);}
  const double hf=sqrt(d/(e+1e-12));printf("FD %s: max step %.3f, HF ratio %.3f\n",worm_drum_mname(ALGO_FD,m),ms,hf);CK(ms<.4,"FD BD/TOM: no one-sample steps");CK(hf<.3,"FD BD/TOM: no Nyquist burst");}
 { int n=hit(ALGO_FD,1,16,60);double ms=maxstep(n,0,44100);printf("FD SD: max step %.3f\n",ms);CK(ms<.5,"FD SD: smaller attack steps");}
 /* ретриг каждого шага поверх хвоста: без ступеньки */
 for(int a=0;a<2;a++){const int algo=a?ALGO_MD:ALGO_FD;int n=hit(algo,0,1,132);const int ss=(int)worm_step_len();double w=0;
  for(int st=3;st<14;st++)w=fmax(w,maxstep(n,st*ss,st*ss+800));printf("%s BD retrigger: max step %.3f\n",a?"MD":"FD",w);CK(w<.2,"BD retrigger: no step");}
 printf(ok?"DRUMCLICK OK\n":"DRUMCLICK FAIL\n");return !ok;}
