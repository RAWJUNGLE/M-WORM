/* FM-DRUM и MD: каждая модель звучит, не выходит за 0 dBFS, голос сам заканчивается; пресеты/DEST/границы.
 * Сборка (хост): gcc -O1 -DFM1_HOST_TEST -Iworm -I. -I../include tests/core/t_drum.c worm/worm_*.c div64.c -lm */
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
#define NF (44100*5)
static float buf[NF];
static void setp(int id,int v){W.tr[0].p[id]=(int16_t)v;if(W.pat==0)W.p[id]=(int16_t)v;}
static void render(void){static int16_t o[512];for(int k=0;k+256<=NF;k+=256){worm_render(o,256);for(int i=0;i<256;i++)buf[k+i]=o[2*i]/32768.f;}}   /* NF не кратен 256: последний неполный блок не пишем за buf */
static void setup(int algo,int model){worm_init();W.bpm=120.f;W.run=0;worm_select_track(0);
 setp(P_OA,algo);worm_drum_defaults(algo,W.tr[0].p);worm_drum_model(algo,W.tr[0].p,model);worm_drum_defaults(algo,W.p);worm_drum_model(algo,W.p,model);
 setp(P_SDL,0);setp(P_SRV,0);setp(P_SCH,0);setp(P_ADS,0);}
int main(void){
 for(int algo=6;algo<=7;algo++){const int nm=worm_drum_nmodel(algo);
  for(int m=0;m<nm;m++){setup(algo,m);worm_synth_note_on_v(W.tr[0].p,60,127,100,0,1,-1);memset(buf,0,sizeof buf);render();
   double pk=0,e1=0,e2=0;int bad=0,last=0;for(int i=0;i<NF;i++){float x=buf[i];if(x!=x||fabsf(x)>4.f)bad=1;if(fabsf(x)>pk)pk=fabsf(x);if(fabsf(x)>1e-4f)last=i;if(i<4410)e1+=x*x;else if(i>=22050&&i<26460)e2+=x*x;}
   printf("%s %-5s peak %.3f dBFS %6.1f  ends %4d ms  late/early %.4f\n",algo==6?"FD":"MD",worm_drum_mname(algo,m),pk,20*log10(pk+1e-9),last*1000/44100,e2/(e1+1e-12));
   CK(!bad,"NaN/overflow");CK(pk>.05,"too quiet");CK(pk<=1.0,"over 0 dBFS");CK(last<NF-2000,"voice must end by itself");CK(worm_synth_active_trk(0)==0,"voice still active after the hit");}}
 /* ретриггер без щелчка: второй удар на звучащем голосе, затем конец */
 setup(7,0);worm_synth_note_on_v(W.tr[0].p,60,127,100,0,1,-1);{static int16_t o[512];for(int k=0;k<20;k++)worm_render(o,256);}
 worm_synth_note_on_v(W.tr[0].p,60,127,100,0,1,-1);render();{double pk=0;for(int i=0;i<2048;i++)if(fabsf(buf[i])>pk)pk=fabsf(buf[i]);CK(pk>.05,"retrigger must hit again");}
 /* границы и подписи */
 CK(worm_drum_clamp(6,0,99)==6&&worm_drum_clamp(7,0,99)==11&&worm_drum_clamp(7,3,200)==127,"clamp");
 CK(worm_drum_of(P_OW)==0&&worm_drum_of(P_OL2)==10&&worm_drum_of(P_OA)==-1,"slots");
 { char b[16];worm_drum_fmt(7,1,0,worm_drum_clamp(7,1,50),b);CK(b[0],"fmt");printf("MD BD K1 = %s, label %s / %s\n",b,worm_drum_label(7,1,0),worm_drum_label(7,2,8)); }
 CK(worm_algo_ok(6)&&worm_algo_ok(7)&&!worm_algo_ok(3)&&worm_algo_fix(4)==0,"algo ok/fix");
 { uint8_t ix[DEST_VMAX],gr[DEST_VMAX];int n=worm_dest_order(7,ix,gr);CK(n>=13,"dest order size");for(int i=1;i<n;i++)CK(worm_dest_param(ix[i])>=0,"dest param");
   printf("MD DEST rows %d, first: %s / %s\n",n,worm_dest_item(ix[1],7),worm_dest_short(ix[2],7)); }
 for(int i=26;i<=31;i++){int16_t p[NP];worm_preset_load(p,i);printf("preset %d %s algo %d model %d\n",i,worm_preset_factory_name(i),p[P_OA],p[P_OW]);}
 printf(ok?"DRUM OK\n":"DRUM FAIL\n");return ok?0:1;}
