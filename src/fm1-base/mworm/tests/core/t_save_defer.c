/* Запись во флеш стирает сектор: аудио и прерывания стоят десятки мс — в USB-записи дыра и щелчок. Пока играет PLAY, SAVE / пресет /
 * смена банка с несохранёнными правками не должны стирать флеш: запись откладывается до STOP. Банк без правок
 * переключается на границе такта в аудио-потоке (worm_bank_queue), не в UI.
 * Сборка: gcc -O1 -DFM1_HOST_TEST -Iworm -I. -I../include tests/core/t_save_defer.c $(ls worm/worm_*.c | grep -v worm_ui.c) div64.c -lm */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1<<20];static int erases;
int worm_flash_read(uint32_t a,void*b,uint32_t l){memcpy(b,nor+a,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){for(uint32_t i=0;i<l;i++)nor[a+i]&=((const uint8_t*)b)[i];return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){erases++;memset(nor+a,0xFF,l);return 0;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
static void press(int b){worm_ui_button(b,1);worm_ui_button(b,0);}
static void tick(void){uint32_t a,b,c,d,e,f;worm_ui_now+=10;worm_ui_lights(&a,&b,&c,&d,&e,&f);}
int main(void){
 memset(nor,0xFF,sizeof nor);worm_init();worm_ui_init();worm_ui_now=1000;W.bank=0;W.slot=0;worm_store_bank_load(0);
 worm_store_pat_switch(5);worm_step_init(&W.pats[0].s[0]);W.pats[0].s[0].on=1;W.pats[0].s[0].note=60;
 /* 1. SAVE во время игры: ни одного стирания, popup «SAVE AT STOP»; после STOP — запись */
 W.run=1;int e0=erases;press(9);CK(U.scr==S_SAV,"save dialog");press(1);
 CK(erases==e0,"SAVE while playing: no flash erase");CK(U.msg_k==MK_WAIT,"popup: save waits for stop");
 for(int i=0;i<20;i++)tick();CK(erases==e0,"still playing: still no erase");
 W.run=0;tick();CK(erases>e0,"after STOP the pattern is written");CK(U.msg_k==MK_PAT&&U.msg_n==5,"after STOP: PATTERN SAVED A06");
 worm_init();worm_ui_init();W.bank=0;worm_store_proj_load();worm_store_bank_load(0);CK(W.slot==5&&W.pats[0].s[0].note==60,"saved pattern is in flash");
 /* 2. смена банка во время игры: с несохранёнными правками — ждёт STOP, без правок — сразу */
 worm_ui_init();worm_ui_now+=5000;worm_store_pat_switch(2);W.pats[0].s[1].on=1;W.pats[0].s[1].note=67;W.run=1;e0=erases;
 set_bank_safe(3);CK(W.bank==0,"dirty bank while playing: switch waits");CK(erases==e0,"dirty bank while playing: no erase");CK(U.msg_k==MK_WAIT,"popup: wait");
 for(int i=0;i<20;i++)tick();CK(W.bank==0&&erases==e0,"still waiting while playing");
 W.run=0;tick();CK(W.bank==3,"after STOP the bank switches");CK(erases>e0,"after STOP the edit reached flash");
 W.bank=0;worm_store_bank_load(0);worm_store_pat_switch(2);CK(W.pats[0].s[1].on&&W.pats[0].s[1].note==67,"edit survived the bank change");
 worm_store_bank_save(0);W.run=1;e0=erases;set_bank_safe(1);CK(W.bank==0,"clean bank while playing: switch queued to bar boundary");
 {static int16_t o16[256*2];for(int i=0;i<20000&&W.bank==0;i++)worm_render(o16,256);CK(W.bank==1&&W.slot==0,"clean bank applied at bar boundary in audio thread");CK(erases==e0,"clean bank switch: no erase");}
 /* 3. пресет (удержание SAVE) во время игры */
 worm_ui_init();W.run=1;U.pre=7;W.tr[W.pat].p[P_F1C]=21;W.p[P_F1C]=21;e0=erases;
 worm_ui_button(9,1);worm_ui_now+=2500;{uint32_t a,b,c,d,e,f;worm_ui_lights(&a,&b,&c,&d,&e,&f);}worm_ui_button(9,0);
 CK(erases==e0,"preset save while playing: no erase");{uint8_t v[PRS_NVALS];CK(worm_store_preset_read(7,0,v)==0,"preset not written while playing");}
 W.run=0;tick();{uint8_t v[PRS_NVALS];CK(worm_store_preset_read(7,0,v)==1,"preset written after STOP");}
 printf(ok?"SAVEDEFER OK\n":"SAVEDEFER FAIL\n");return !ok;}
