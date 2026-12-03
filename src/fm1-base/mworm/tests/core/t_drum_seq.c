/* FM-DRUM / MD в секвенсоре: каждый шаг должен давать удар, в том числе короткие модели,
 * повторный удар на звучащем/затухающем голосе, RETRIG и рестарт транспорта.
 * (регрессия: короткий удар терялся через шаг — «конец» старого удара гасил новый в блоке перезапуска) */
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
#define NF (44100*4)
static int16_t o[512];
static float buf[NF];
static int nf;

static void setup(int algo,int model){
 worm_init();W.bpm=120.f;worm_select_track(0);
 int16_t *p=W.tr[0].p;
 p[P_OA]=(int16_t)algo;worm_drum_defaults(algo,p);worm_drum_model(algo,p,model);
 W.p[P_OA]=(int16_t)algo;worm_drum_defaults(algo,W.p);worm_drum_model(algo,W.p,model);
 p[P_SDL]=p[P_SRV]=p[P_SCH]=0;p[P_ADS]=0;
 p[P_NR]=60;p[P_NV]=110;p[P_NL]=1;W.p[P_NR]=60;
}
static void steps(int len){
 step_t *s=&W.pats[0].s[0];memset(W.pats[0].s,0,sizeof W.pats[0].s);
 for(int i=0;i<len;i++){worm_step_init(&s[i]);s[i].on=1;s[i].note=60;s[i].vel=110;s[i].len=1;}
 W.tr[0].len=len;W.p[P_GLN]=len;
}
static void play(double secs){
 nf=0;worm_play();
 for(int k=0;k<(int)(WORM_FS*secs)&&nf<NF;k+=256){worm_render(o,256);for(int i=0;i<256&&nf<NF;i++)buf[nf++]=o[2*i]/32768.f;}
 worm_stop();worm_render(o,256);
}
/* RMS очередного шага сетки; первые удары идут со сдвигом mTime на шаг — смотрим окна 1..2*len */
static int hit_windows(int len){
 const int ss=(int)worm_step_len();int n=0;
 for(int st=1;st<=2*len;st++){double e=0;int c=0;
  for(int i=0;i<ss;i++){int x=st*ss+i;if(x<nf){e+=(double)buf[x]*buf[x];c++;}}
  if(c&&sqrt(e/c)>0.004) n++; }
 return n;
}
static int onsets(double thr,int min_gap){
 int n=0,prev=0,last=-min_gap;double env=0;
 for(int i=0;i<nf;i++){env=env*.92+(double)buf[i]*buf[i]*.08;int a=env>thr;
  if(a&&!prev&&i-last>=min_gap){n++;last=i;}prev=a;}
 return n;
}
int main(void){
 /* короткие модели: каждый шаг слышен (было: через шаг) */
 setup(ALGO_MD,8);steps(8);play(3.6);printf("MD CH steps: %d/16 hit windows\n",hit_windows(8));CK(hit_windows(8)==16,"MD CH every step");
 setup(ALGO_FD,4);steps(8);play(3.6);printf("FD RIM steps: %d/16 hit windows\n",hit_windows(8));CK(hit_windows(8)==16,"FD RIM every step");
 /* длинная модель не ломается */
 setup(ALGO_FD,6);steps(8);play(3.6);printf("FD CYMB steps: %d/16 hit windows\n",hit_windows(8));CK(hit_windows(8)==16,"FD CYMB every step");
 /* RETRIG 1/16 на шаге 1/4: 4 удара за проход, 2 прохода = 8 */
 setup(ALGO_MD,8);step_t *s=&W.pats[0].s[0];memset(W.pats[0].s,0,sizeof W.pats[0].s);
 worm_step_init(s);s->on=1;s->note=60;s->vel=110;s->len=1;s->rtr=5;s->rtl=3;
 W.tr[0].len=8;W.p[P_GLN]=8;play(3.6);
 {int n=onsets(1e-3,1500);printf("MD CH retrig: %d onsets in 3.6 s (want ~16: 4 per 1 s loop)\n",n);CK(n>=12&&n<=20,"retrig hits every interval");}
 /* STOP -> PLAY сразу: первый удар после рестарта не теряется */
 setup(ALGO_MD,8);steps(8);nf=0;worm_play();
 for(int k=0;k<20;k++){worm_render(o,256);for(int i=0;i<256&&nf<NF;i++)buf[nf++]=o[2*i]/32768.f;}
 worm_stop();worm_render(o,256);
 for(int i=0;i<NF;i++)buf[i]=0;nf=0;worm_play();
 for(int k=0;k<40;k++){worm_render(o,256);for(int i=0;i<256&&nf<NF;i++)buf[nf++]=o[2*i]/32768.f;}
 {double e=0;for(int i=0;i<nf&&i<20000;i++)e+=(double)buf[i]*buf[i];
  printf("restart first hit rms %.4f\n",sqrt(e/20000));CK(sqrt(e/20000)>0.004,"first hit after STOP/PLAY");}
 worm_stop();worm_render(o,256);
 printf(ok?"DRUM SEQ OK\n":"DRUM SEQ FAIL\n");return ok?0:1;
}
