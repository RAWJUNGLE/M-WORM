/* FM-DRUM / MD на всех дорожках: каждый шаг каждой дорожки даёт новый удар (все модели, дефолтная LEN,
 * соседние дорожки тоже играют), атака каждого удара — с начала (перезапуск, а не продолжение хвоста). */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "worm.h"
int worm_flash_read(uint32_t a,void*b,uint32_t l){(void)a;memset(b,0xFF,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s,int a,int b){(void)s;(void)a;(void)b;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
#define NF (44100*6)
static int16_t o[512];
static float buf[NF];
static int nf;
static void drum_trk(int t,int algo,int model,int vol){
 int16_t *p=W.tr[t].p;p[P_OA]=(int16_t)algo;worm_drum_defaults(algo,p);worm_drum_model(algo,p,model);
 p[P_SDL]=p[P_SRV]=p[P_SCH]=0;p[P_ADS]=0;p[P_AVOL]=(int16_t)vol;}
static void steps(int t,int len,int every){
 step_t *s=&W.pats[t].s[0];memset(W.pats[t].s,0,sizeof W.pats[t].s);
 for(int i=0;i<len;i+=every){worm_step_init(&s[i]);s[i].on=1;s[i].note=60;s[i].vel=110;s[i].len=LEN_DEF;}
 W.tr[t].len=len;}
static void play(double secs){
 nf=0;worm_play();
 for(int k=0;k<(int)(WORM_FS*secs)&&nf<NF;k+=256){worm_render(o,256);for(int i=0;i<256&&nf<NF;i++)buf[nf++]=o[2*i]/32768.f;}
 worm_stop();for(int k=0;k<40;k++)worm_render(o,256);
}
/* у каждого шага: пик первых 3 мс после начала шага должен быть заметно выше, чем конец прошлого шага (новая атака) */
static int fresh_hits(int nsteps){
 const int ss=(int)worm_step_len();int n=0;
 for(int st=2;st<2+nsteps;st++){int a=st*ss;double pre=0,post=0;
  for(int i=a-400;i<a-100;i++)if(i>=0&&i<nf&&fabsf(buf[i])>pre)pre=fabsf(buf[i]);
  for(int i=a;i<a+ss/2&&i<nf;i++)if(fabsf(buf[i])>post)post=fabsf(buf[i]);
  if(post>0.02&&post>pre*1.3)n++;else if(getenv("DBG"))printf("   step %d pre %.3f post %.3f\n",st,pre,post);}
 return n;}
int main(void){
 const int NST=32;
 for(int algo=ALGO_FD;algo<=ALGO_MD;algo++)for(int m=0;m<worm_drum_nmodel(algo);m++)for(int t=0;t<NTRK;t++){
  worm_init();W.bpm=132.f;worm_select_track(t);W.mid=0;
  for(int u=0;u<NTRK;u++){drum_trk(u,algo,(m+u)%worm_drum_nmodel(algo),u==t?100:0);steps(u,16,1);}   /* соседи играют (нагрузка, CPU1), но беззвучно */
  worm_trk_reload();
  play(0.5+NST*worm_step_len()/(double)WORM_FS+0.3);
  int h=fresh_hits(NST);
  if(h!=NST)printf("%s %-4s trk %d: %d/%d fresh hits\n",algo==ALGO_FD?"FD":"MD",worm_drum_mname(algo,m),t+1,h,NST);
  CK(h==NST,"every trig restarts the drum");}
 /* тяжёлые условия: скорость 2x, самая короткая LEN, свинг, микротайминг, на всех дорожках сразу (каждая звучит) */
 for(int algo=ALGO_FD;algo<=ALGO_MD;algo++)for(int m=0;m<worm_drum_nmodel(algo);m++){
  worm_init();W.bpm=150.f;
  for(int u=0;u<NTRK;u++){drum_trk(u,algo,m,u==0?100:0);steps(u,16,1);W.tr[u].spd=2;W.tr[u].swg=62;
   for(int i=0;i<16;i++){W.pats[u].s[i].len=0;W.pats[u].s[i].mt=(int8_t)((i*37)%41-20);}}
  worm_select_track(0);W.mid=0;worm_trk_reload();
  /* окна: шаг 1/32 при 150 BPM = 4410 сэмплов; считаем удары по огибающей */
  nf=0;worm_play();for(int k=0;k<(int)(WORM_FS*3.0);k+=256){worm_render(o,256);for(int i=0;i<256&&nf<NF;i++)buf[nf++]=o[2*i]/32768.f;}
  worm_stop();for(int k=0;k<40;k++)worm_render(o,256);
  int hits=0;double env=0;int arm=1,last=-100000;for(int i=0;i<nf;i++){double x=fabs(buf[i]);env=x>env?x:env*.9995;
   if(arm&&x>0.03&&i-last>1500){hits++;last=i;arm=0;}if(!arm&&x<env*.5&&i-last>800)arm=1;}
  const double want=3.0*WORM_FS/(worm_step_len()/2.0)-1;   /* шагов за 3 с (первый — с задержкой mTime) */
  if(hits<want*0.9)printf("%s %-4s fast: %d hits, want ~%.0f\n",algo==ALGO_FD?"FD":"MD",worm_drum_mname(algo,m),hits,want);
  CK(hits>=want*0.9,"fast steps all hit");}
 printf(ok?"DRUM ALL OK\n":"DRUM ALL FAIL\n");return ok?0:1;}
