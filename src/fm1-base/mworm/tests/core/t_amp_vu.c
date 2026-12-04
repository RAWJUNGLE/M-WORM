/* AMP OUTPUT VU: уровень после amp (VOL/PAN) живёт, панорама двигает L/R, пик держится и спадает, экран AMP рисуется. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "worm_ui.c"
int worm_flash_read(uint32_t a,void*b,uint32_t l){memset(b,0xFF,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){return 0;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
int main(void){
 worm_init();worm_ui_init();static int16_t o[256*2];
 for(int t=0;t<NTRK;t++)worm_trk_mute(t,0);
 worm_select_track(0);
 W.p[P_OL]=W.tr[0].p[P_OL]=110;W.p[P_AVOL]=W.tr[0].p[P_AVOL]=110;
 W.p[P_APAN]=W.tr[0].p[P_APAN]=64;
 worm_live_on(60,100);
 for(int i=0;i<20;i++)worm_render(o,256);
 const float l0=worm_synth_vu(0,0),r0=worm_synth_vu(0,1),h0=worm_synth_vu_hold(0,0);
 CK(l0>0.02f,"VU follows post-amp level");
 CK(h0>=l0-.001f,"VU peak hold is not below the level");
 /* панорама вправо: правый канал выше левого */
 W.p[P_APAN]=W.tr[0].p[P_APAN]=112;
 for(int i=0;i<10;i++)worm_render(o,256);
 CK(worm_synth_vu(0,1)>worm_synth_vu(0,0),"VU L/R follows PAN");
 /* экран AMP с живым VU рисуется и заливает шкалу */
 {static uint8_t fb[240*240];U.scr=S_AMP;U.tab=0;worm_ui_render(fb);
  int lit=0;for(int y=45;y<110;y++)for(int x=154;x<176;x++)if(fb[y*240+x]==15)lit++;
  CK(lit>100,"AMP screen draws the VU bar");
  const char*d=getenv("FMUI_DIR");if(d){char p[256];snprintf(p,sizeof p,"%s/amp_vu.pgm",d);FILE*f=fopen(p,"wb");if(f){fprintf(f,"P5\n240 240\n255\n");for(int i=0;i<240*240;i++)fputc(fb[i]*17,f);fclose(f);}}}
 /* тишина: уровень спадает, планка пика ещё какое-то время стоит выше */
 worm_synth_off_trk(0);
 {const float l1=worm_synth_vu(0,0),p1=worm_synth_vu_hold(0,0);
  for(int i=0;i<20;i++)worm_render(o,256);
  CK(worm_synth_vu(0,0)<l1*.9f,"VU falls after the note stops");
  CK(worm_synth_vu_hold(0,0)>=worm_synth_vu(0,0)-.001f,"peak hold stays above the falling level");
  for(int i=0;i<400;i++)worm_render(o,256);
  CK(worm_synth_vu(0,0)<.001f,"VU returns to silence");
  CK(worm_synth_vu_hold(0,0)<p1*.9f,"peak hold falls too");}
 printf(ok?"AMP VU OK\n":"AMP VU FAIL\n");return !ok;}
