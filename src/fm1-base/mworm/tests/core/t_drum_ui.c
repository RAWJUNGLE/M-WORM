/* UI FM-DRUM / MD: выбор движка, 3 страницы OSC, смена MODEL грузит ручки модели, возврат на VA, DEST-список, кадры экрана ($FMUI_DIR). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "worm_ui.c"
static uint8_t nor[1 << 20];
int worm_flash_read(uint32_t a, void *b, uint32_t l){memcpy(b, nor + a, l); return 0;}
int worm_flash_write(uint32_t a, const void *b, uint32_t l){for (uint32_t i = 0; i < l; i++) nor[a + i] &= ((const uint8_t *)b)[i]; return 0;}
int worm_flash_erase(uint32_t a, uint32_t l){memset(nor + a, 0xFF, l); return 0;}
static int ok = 1;
#define CK(c, m) do { if (!(c)) { printf("FAIL %s\n", m); ok = 0; } } while (0)
static uint8_t fb[LCD_W * LCD_H];
static void dump(const char *n){const char *d=getenv("FMUI_DIR");if(!d)return;char p[256];snprintf(p,sizeof p,"%s/%s.pgm",d,n);FILE *f=fopen(p,"wb");if(!f)return;fprintf(f,"P5\n240 240\n255\n");for(int i=0;i<LCD_W*LCD_H;i++)fputc(fb[i]?0:255,f);fclose(f);}
static void draw(void){worm_full_redraw=1;worm_ui_render(fb);}
int main(void)
{
 memset(nor, 0xFF, sizeof nor); worm_init(); worm_ui_init(); worm_ui_now = 1000;
 for(int al=6;al<=7;al++){
  setv(P_OA, al);CK(W.p[P_OA]==al&&W.tr[W.pat].p[P_OA]==al,"engine set");CK(W.p[P_E0S]==127,"drum amp SUS full");
  {uint32_t b2,k2,d2,dk2,bb2,bk2;worm_ui_lights(&b2,&k2,&d2,&dk2,&bb2,&bk2);
   CK(!((b2|d2|bb2)&(1u<<2)),"drum: ENV LED off (bit 2)");
   CK(((b2|d2|bb2)&(1u<<4))!=0,"drum: EDIT LED still on (bit 4)");}
  to(S_OSC);CK(ntabs()==3,"drum OSC has 3 pages");
  int w[4];U.tab=0;widgets(w);CK(w[0]==P_OW&&w[1]==worm_drum_slot[1]&&w[3]==worm_drum_slot[3],"page 1 = MODEL K1 K2 K3");
  U.tab=2;widgets(w);CK(w[0]==worm_drum_slot[8]&&w[2]==worm_drum_slot[10]&&w[3]==-1,"page 3 = K8 HPF TUNE");
  for(int m=0;m<worm_drum_nmodel(al);m++){U.tab=0;setv(P_OW,m);CK(W.p[P_OW]==m&&W.tr[W.pat].p[P_OW]==m,"model set");
   int16_t ref[NP];memcpy(ref,W.p,sizeof ref);worm_drum_model(al,ref,m);CK(ref[worm_drum_slot[1]]==W.p[worm_drum_slot[1]]&&ref[worm_drum_slot[5]]==W.p[worm_drum_slot[5]],"model loads its knob defaults");
   for(int t=0;t<3;t++){U.tab=t;draw();char n[24];sprintf(n,"drum%d_m%d_p%d",al,m,t);dump(n);}}
  setv(P_OW,99);CK(W.p[P_OW]==worm_drum_nmodel(al)-1,"model clamped");
  U.dest_lfo=0;U.dest_show=1;U.dest_t0=worm_ui_now;dest_al=-1;dest_order_init();CK(dest_vn>=13,"dest list");U.dest_sel=1;draw();char n[24];sprintf(n,"drum%d_dest",al);dump(n);
  CK(worm_dest_param(dest_vo[1])==P_OW,"first DEST row = MODEL");CK(strlen(worm_dest_short(dest_vo[2],al))<=5,"short DEST name");
 }
 setv(P_OA,ALGO_VA);CK(W.p[P_OW]==worm_pinfo[P_OW].def&&W.p[P_OS2]==worm_pinfo[P_OS2].def,"leaving drums restores OSC slots");
 {uint32_t b2,k2,d2,dk2,bb2,bk2;worm_ui_lights(&b2,&k2,&d2,&dk2,&bb2,&bk2);CK(((b2|d2|bb2)&(1u<<2))!=0,"VA: ENV LED lit again");}
 setv(P_OA,ALGO_FD);setv(P_OA,ALGO_FM);CK(W.p[P_FR2]==3,"drum -> FM loads FM defaults");
 printf(ok?"DRUM UI OK\n":"DRUM UI FAIL\n");return ok?0:1;}
