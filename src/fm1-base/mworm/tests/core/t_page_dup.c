/* PAGE DUP: PAGES вверх дублирует секвенцию (1 -> 2 -> ... 8; 3+ разных страниц — пустые). По умолчанию OFF, включается в GLO > SEQ. */
#include <stdio.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static void fill(int n){pattern_t *p=worm_sel_pat();for(int i=0;i<n*16;i++){memset(&p->s[i],0,sizeof p->s[i]);if(i%3==0){p->s[i].on=1;p->s[i].note=(uint8_t)(40+i);}}}
static int same(int a,int b){pattern_t *p=worm_sel_pat();return !memcmp(&p->s[a*16],&p->s[b*16],16*sizeof(step_t));}
int main(void)
{
    memset(nor,0xFF,sizeof nor);worm_init();worm_ui_init();W.mid=0;W.pat=0;
    CK(W.pg_nodup==1,"PAGE DUP default OFF");
    W.pg_nodup=0;   /* дальше проверяем режим ON */
    pattern_t *p=worm_sel_pat();
    /* 1 страница -> 2: копия */
    memset(p,0,sizeof *p);fill(1);worm_aut_rec(0,P_OA,3,5);
    setv(P_GPG,2);CK(W.p[P_GPG]==2&&W.tr[0].len==32,"2 pages, len 32");CK(same(0,1),"page2 = page1");
    CK(worm_aut_count(0,P_OA)==2,"automation duplicated");
    /* 2 -> 8 по одному: ABAB.. не нужен — тут AA..; дублируется все */
    for(int n=3;n<=8;n++){setv(P_GPG,n);CK(same(n-1,0),"page copy of page1");}
    CK(W.tr[0].len==128,"len 128");
    /* две разные страницы -> ABAB */
    memset(p,0,sizeof *p);setv(P_GPG,2);setv(P_GPG,1);fill(2);p->s[16].note=99;p->s[16].on=1;W.p[P_GPG]=2;W.tr[0].pg=2;
    setv(P_GPG,3);CK(same(2,0),"page3 = page1");setv(P_GPG,4);CK(same(3,1),"page4 = page2 (2-page block grows to 8)");
    setv(P_GPG,8);CK(same(6,0)&&same(7,1),"ABABABAB");
    /* 3 разных страницы: не дублируется */
    memset(p,0,sizeof *p);W.p[P_GPG]=3;W.tr[0].pg=3;fill(3);p->s[40].note=77;p->s[40].on=1;p->s[24].note=11;
    setv(P_GPG,4);{int e=1;for(int i=48;i<64;i++)if(p->s[i].on||p->s[i].note)e=0;CK(e,"3+ distinct pages: new page empty");}
    /* выключено в GLO */
    memset(p,0,sizeof *p);W.p[P_GPG]=1;W.tr[0].pg=1;fill(1);W.pg_nodup=1;
    setv(P_GPG,2);{int e=1;for(int i=16;i<32;i++)if(p->s[i].on||p->s[i].note)e=0;CK(e,"PAGE DUP off: empty page");}
    /* сохранение/загрузка настройки */
    worm_store_proj_save();W.pg_nodup=0;worm_store_proj_load();CK(W.pg_nodup==1,"setting persisted OFF");
    W.pg_nodup=0;worm_store_proj_save();W.pg_nodup=1;worm_store_proj_load();CK(W.pg_nodup==0,"setting persisted ON");
    /* GLO вкладка SEQ рисуется */
    {static uint8_t fb[LCD_W*LCD_H];U.scr=S_SET;U.tab=5;worm_ui_render(fb);CK(ntabs()==10,"GLO has 10 tabs");}
    printf(ok?"OK\n":"FAILED\n");return !ok;
}
