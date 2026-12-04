/* HOME + шаг = MUTE дорожки; SEL открывает TRACKS, белые клавиши 1-6 = T1..T6, 13-16 = M4..M1.
 * Подсветка в TRACKS: выбранная дорожка дышит, заглушённая — тускло, остальные — ярко. */
#include <stdio.h>
#include <string.h>
#include "worm.h"
int worm_flash_read(uint32_t a,void*b,uint32_t l){memset(b,0xFF,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){return 0;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
static int wk(int m){int w=0;for(int i=0;i<27;i++){int pc=(53+i)%12;int bl=pc==1||pc==3||pc==6||pc==8||pc==10;if(!bl){if(w==m)return i;w++;}}return -1;}
static void home_key(int k){worm_ui_button(8,1);worm_ui_key(k,1);worm_ui_key(k,0);worm_ui_button(8,0);}
int main(){worm_init();worm_ui_init();static int16_t o[256*2];
 uint32_t b,k,db,dk,bb,bk;
 for(int t=0;t<NTRK;t++)worm_trk_mute(t,0);
 for(int t=0;t<NMTRK;t++)worm_mtrk_mute(t,0);
 /* HOME + шаги 1-6 переключают MUTE звуковых дорожек T1..T6 */
 for(int t=0;t<NTRK;t++){home_key(wk(t));CK(worm_trk_muted(t),"HOME+step mutes audio track");}
 for(int t=0;t<NTRK;t++){home_key(wk(t));CK(!worm_trk_muted(t),"HOME+step unmutes audio track");}
 /* HOME + шаги 13-16 переключают MUTE MIDI-дорожек M4..M1 */
 {static const int idx[4]={3,2,1,0};for(int j=0;j<4;j++){home_key(wk(12+j));CK(worm_mtrk_muted(idx[j]),"HOME+step mutes MIDI track");}
  for(int j=0;j<4;j++){home_key(wk(12+j));CK(!worm_mtrk_muted(idx[j]),"HOME+step unmutes MIDI track");}}
 /* TRACKS: SEL открывает экран, отпускание SEL не гасит подсветку дорожек */
 worm_trk_mute(0,1);
 worm_ui_button(3,1);worm_ui_button(3,0);
 worm_ui_key(wk(2),1);worm_ui_key(wk(2),0);   /* выбрать T3: активная дорожка дышит */
 worm_ui_lights(&b,&k,&db,&dk,&bb,&bk);
 for(int t=0;t<NTRK;t++)CK((k|dk|bk)&(1u<<wk(t)),"TRACKS: audio track key lit");
 for(int j=0;j<4;j++)CK((k|dk|bk)&(1u<<wk(12+j)),"TRACKS: MIDI track key lit");
 CK(dk&(1u<<wk(0)),"TRACKS: muted track is dim");
 CK(bk&(1u<<wk(2)),"TRACKS: selected track breathes");
 CK(k&(1u<<wk(1)),"TRACKS: other track is bright");
 /* старые чёрные клавиши больше не мьютят: в TRACKS D#4 не трогает T5 */
 worm_trk_mute(4,0);worm_ui_key(10,1);worm_ui_key(10,0);CK(!worm_trk_muted(4),"TRACKS: D#4 no longer mutes T5");
 /* замьюченная дорожка не звучит */
 worm_select_track(0);W.p[P_OL]=W.tr[0].p[P_OL]=100;worm_live_on(60,100);for(int i=0;i<10;i++)worm_render(o,256);
 CK(worm_synth_active_trk(0)==0,"muted track produces no voices");
 worm_trk_mute(0,0);worm_live_on(60,100);for(int i=0;i<4;i++)worm_render(o,256);CK(worm_synth_active_trk(0)>0,"unmuted track plays");
 printf(ok?"MUTE OK\n":"MUTE FAIL\n");return !ok;}
