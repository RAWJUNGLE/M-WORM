/* Live Record: чёрные клавиши MONO/POLY не листают страницы секвенсора (в STEP SEQUENCER — листают); белые пишут ноты. */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1<<20];
int worm_flash_read(uint32_t a,void*b,uint32_t l){memcpy(b,nor+a,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){for(uint32_t i=0;i<l;i++)nor[a+i]&=((const uint8_t*)b)[i];return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){memset(nor+a,0xFF,l);return 0;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
static int16_t out[256*2];
int main(void){
 memset(nor,0xFF,sizeof nor);worm_init();worm_ui_init();worm_ui_now=1000;W.mid=0;worm_select_track(0);
 W.p[P_GPG]=3;W.p[P_GVP]=2;W.tr[0].len=48;to(S_NOTE);
 /* STEP SEQUENCER: MONO назад, POLY вперёд */
 U.rec=1;U.live=0;worm_ui_key(KEY_POLY,1);worm_ui_key(KEY_POLY,0);CK(W.p[P_GVP]==3,"STEP SEQ: POLY = next page");
 worm_ui_key(KEY_MONO,1);worm_ui_key(KEY_MONO,0);CK(W.p[P_GVP]==2,"STEP SEQ: MONO = previous page");
 /* Live Record: страницы не меняются, ноты не пишутся от чёрных */
 worm_play();for(int i=0;i<40;i++)worm_render(out,256);U.rec=1;U.live=1;worm_cursor_run(1);
 for(int k=0;k<2;k++){const int key=k?KEY_POLY:KEY_MONO;worm_ui_key(key,1);worm_ui_key(key,0);}
 CK(W.p[P_GVP]==2,"Live Record: MONO/POLY do not change the page");
 { uint32_t a=0,b=0,c=0,d=0,e=0,f=0;worm_ui_now+=10;worm_ui_lights(&a,&b,&c,&d,&e,&f);CK(!(b&(1u<<KEY_MONO))&&!(b&(1u<<KEY_POLY)),"Live Record: page keys are not lit"); }
 int n0=0;for(int s=0;s<64;s++)n0+=W.pats[0].s[s].on;
 worm_ui_key(KEY_MONO,1);worm_ui_key(KEY_MONO,0);int n1=0;for(int s=0;s<64;s++)n1+=W.pats[0].s[s].on;CK(n1==n0,"Live Record: black key writes nothing");
 worm_stop();printf(ok?"LIVEKEYS OK\n":"LIVEKEYS FAIL\n");return !ok;}
