/* AMP / ENV / LFO: вкладки и страницы переключаются ТОЛЬКО удержанием кнопки + белой клавишей; повторный клик ничего не листает. */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1<<20];
int worm_flash_read(uint32_t a,void*b,uint32_t l){memcpy(b,nor+a,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){for(uint32_t i=0;i<l;i++)nor[a+i]&=((const uint8_t*)b)[i];return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){memset(nor+a,0xFF,l);return 0;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
static int white_key(int m){int w=0;for(int i=0;i<27;i++){int pc=(53+i)%12;int bl=pc==1||pc==3||pc==6||pc==8||pc==10;if(!bl){if(w==m)return i;w++;}}return -1;}
static void tap(int b){worm_ui_button(b,1);worm_ui_now+=60;worm_ui_button(b,0);}
static void tick(int n){uint32_t a,b,c,d,e,f;for(int i=0;i<n;i++){worm_ui_now+=20;worm_ui_lights(&a,&b,&c,&d,&e,&f);}}
/* удержать кнопку/клавишу, нажать белую клавишу m, отпустить */
static void hold_btn_key(int b,int m){worm_ui_button(b,1);tick(40);worm_ui_key(white_key(m),1);worm_ui_key(white_key(m),0);worm_ui_button(b,0);}
int main(void){
 memset(nor,0xFF,sizeof nor);worm_init();worm_ui_init();worm_ui_now=1000;W.mid=0;worm_select_track(0);W.p[P_OA]=0;W.tr[0].p[P_OA]=0;
 /* ENV */
 tap(4);CK(U.scr==S_ENV&&U.env==0,"ENV opens page 0");tap(4);tap(4);CK(U.scr==S_ENV&&U.env==0,"ENV: repeated click does not turn pages");
 hold_btn_key(4,2);CK(U.env==2,"ENV: hold + key 3 = FREE ENV");hold_btn_key(4,1);CK(U.env==1,"ENV: hold + key 2 = OSC2");
 /* LFO */
 tap(5);CK(U.scr==S_LFO,"LFO opens");int l0=U.lfo;tap(5);tap(5);CK(U.scr==S_LFO&&U.lfo==l0,"LFO: repeated click does not change LFO");
 hold_btn_key(5,3);CK(U.scr==S_LFO&&U.lfo==3,"LFO: hold + key 4 = LFO 4");hold_btn_key(5,NLFO-1);CK(U.lfo==NLFO-1,"LFO: hold + last key = last LFO");
 /* AMP = OP3 (черная клавиша A#3, m=18) */
 { int i=-1;for(int k=0;k<27;k++)if(krole(k)==18){i=k;break;}CK(i>=0,"OP3 key exists");
   U.rec=1;U.live=0;worm_ui_key(i,1);worm_ui_key(i,0);CK(U.scr==S_AMP,"OP3 opens AMP");int t0=U.tab;worm_ui_key(i,1);worm_ui_key(i,0);worm_ui_key(i,1);worm_ui_key(i,0);CK(U.scr==S_AMP&&U.tab==t0,"AMP: repeated click does not turn tabs");
   worm_ui_key(i,1);tick(40);worm_ui_key(white_key(2),1);worm_ui_key(white_key(2),0);worm_ui_key(i,0);CK(U.scr==S_AMP&&U.tab==2,"AMP: hold OP3 + key 3 = tab 3 (SEND)"); }
 /* подсветка ENV: горят 3 клавиши страниц */
 U.rec=0;to(S_ENV);U.env=0;worm_ui_button(4,1);tick(40);{uint32_t b=0,k=0,db=0,dk=0,bb=0,bk=0;worm_ui_lights(&b,&k,&db,&dk,&bb,&bk);int n=0;for(int j=0;j<27;j++)if((bk>>j)&1||(dk>>j)&1)n++;CK(n==3,"ENV hold: three page keys shown");}worm_ui_button(4,0);
 printf(ok?"MENUTABS OK\n":"MENUTABS FAIL\n");return !ok;}
