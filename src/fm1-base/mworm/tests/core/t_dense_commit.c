/* Плотный паттерн: все 128 шагов заняты на всех 6 треках — запись > 8192 Б обязана коммититься и доезжать до флеша.
 * Сборка (хост): см. scripts/run_core_tests.sh */
#include <stdio.h>
#include <string.h>
#include "worm.h"
#include "worm_store.c"
static uint8_t DNOR[1<<20];
int worm_flash_read(uint32_t a,void*b,uint32_t l){(void)a;memcpy(b,DNOR+a,l);return 0;}
int worm_flash_write(uint32_t a,const void*b,uint32_t l){for(uint32_t i=0;i<l;i++)DNOR[a+i]&=((const uint8_t*)b)[i];return 0;}
int worm_flash_erase(uint32_t a,uint32_t l){(void)a;(void)l;memset(DNOR+a,0xFF,l);return 0;}
void worm_midi_out(int s,int a,int b){(void)s;(void)a;(void)b;}
static int ok=1;
#define CK(c,m) do{if(!(c)){printf("FAIL %s\n",m);ok=0;}}while(0)
int main(void){memset(DNOR,0xFF,sizeof DNOR);worm_init();
 W.run=0;W.bank=0;W.slot=0;worm_store_bank_load(0);
 for(int t=0;t<NTRK;t++){memset(&W.pats[t],0,sizeof W.pats[t]);W.tr[t].len=128;
  for(int i=0;i<NSTEP;i++){step_t *s=&W.pats[t].s[i];s->on=1;s->note=60;s->vel=100;s->len=9;}}
 for(int k=0;k<NMTRK;k++){memset(&W.mpats[k],0,sizeof W.mpats[k]);W.mt[k].len=128;
  for(int i=0;i<NSTEP;i++){step_t *s=&W.mpats[k].s[i];s->on=1;s->note=60;s->vel=100;s->len=9;}}
 CK(commit_cur()==0,"dense 128-step pattern commits (record > 8192)");
 int i=mru_find(W.slot);
 printf("packed len: %d (MRU_CAP %d)\n",i>=0?(int)mru[i].len:-1,(int)MRU_CAP);
 CK(i>=0&&mru[i].len>16900,"record really exceeds audio-only dense size (MIDI tracks too)");
 CK(worm_store_bank_save(0)==0,"dense pattern saves to flash");
 worm_store_bank_load(0);
 CK(W.pats[5].s[127].on&&W.pats[5].s[127].note==60,"dense pattern reloads from flash");
 CK(W.mpats[3].s[127].on&&W.mpats[3].s[127].note==60,"dense MIDI tracks reload from flash");
 printf(ok?"DENSE COMMIT OK\n":"DENSE COMMIT FAIL\n");return !ok;}
