/* worm_fmt: DEST-списки короче диапазона параметра (0..127): значения вне списка не читают за концом L_LD.
 * Битые значения приходят из пресетов/файлов банков и LIVE-макросов.
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include "worm.h"
int worm_flash_read(uint32_t a,void*b,uint32_t l){(void)a;memset(b,0xFF,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){(void)a;(void)b;(void)l;return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){(void)a;(void)l;return 0;}
void worm_midi_out(int s,int a,int b){(void)s;(void)a;(void)b;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
int main(void){char b[32];
 for(int id=P_L0D;id<=P_L3D;id+=9){worm_fmt(id,127,b);CK(b[0],"DEST 127 formats");worm_fmt(id,100,b);CK(b[0],"DEST 100 formats");worm_fmt(id,-5,b);CK(b[0],"DEST -5 formats");}
 worm_fmt(P_E4M,127,b);CK(b[0],"E4M 127 formats");
 worm_fmt(P_L0D,14,b);CK(!strcmp(b,"FBMIX"),"DEST 14 = last L_LD entry");
 worm_fmt(P_L0D,15,b);CK(!strcmp(b,"FBMIX"),"DEST 15 clamps to last entry");
 worm_fmt(P_NR,-3,b);CK(strchr(b,'-')!=NULL||b[0],"negative NOTE formats without OOB");
 worm_fmt(99999,1,b);CK(b[0]=='?'&&!b[1],"out-of-range id formats as ?");
 worm_lm_fmt(P_L0D,120,b);CK(b[0],"lm_fmt DEST formats");
 printf(ok?"FMT CLAMP OK\n":"FMT CLAMP FAIL\n");return !ok;}
