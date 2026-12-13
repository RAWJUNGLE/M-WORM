/* WORM-FM1 UI: 240x240 1-bit framebuffer, Digitone-style pages, button/encoder/key logic (spec: WORM-FM1.rtf). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "worm.h"
#include "worm_drum.h"
#define DR_FD_MAX (DR_FD_NM-1)
#define DR_MD_MAX (DR_MD_NM-1)
#include "worm_wt.h"
#define GWHITE 15   /* «белый» в градациях серого (яркость кадра 0..15) */
enum { S_NOTE,S_OSC,S_AMP,S_FLT,S_LFO,S_ENV,S_FX,S_BANK,S_PTN,S_SPG,S_GRID,S_PLAY,S_MT,S_SCL,S_MET,S_VOX,S_PRE,S_ALG,S_SAV,S_ARP,S_EUCL,S_LIVE,S_SET,S_MID,S_MCC,S_GRIDSZ,S_LMAC,S_LSEQ,S_LNK };
unsigned worm_out_n = 0, worm_out_drop = 0, worm_usbh_txd = 0, worm_out_room = 0, worm_usbh_line = 0; unsigned worm_in_n = 0, worm_in_last = 0; int worm_in_rt = 0; unsigned worm_usbh_rx = 0, worm_usbh_raw = 0; unsigned worm_usbh_dbg = 0; int worm_usbh_msg = 0; int worm_usbh = 0; int worm_battery = -1; int worm_charging = 0;
int worm_uac_x[6];
int worm_uac_und = 0, worm_uac_miss = 0, worm_max_us = 0;   /* USB-запись: опустошения кольца / пропуски пакета; самый долгий блок рендера, мкс (app.c) */
int worm_lim_db = 0;   /* сжатие лимитера мастера, дБ (app.c) */
int worm_cpu_pct = 0; int worm_xruns = 0;   /* загрузка аудио-рендера (% бюджета блока) и число xruns: заполняет app.c, показывает экран BPM */
static int drum_trk(void){return !W.mid&&worm_drum_algo(W.p[P_OA]);}   /* FM-DRUM / MD: у дорожки нет фильтров — OP4 (FILTER) недоступна */
static uint8_t proj_pend;   /* настройки GLO, которые хранятся в проекте: во время игры пишем во флеш после STOP (стирание сектора останавливает аудио) */
static uint8_t route_pend[6]; static int route_row; static uint32_t env_dbl_t, env_press_t;   /* последний короткий тап ENV и момент нажатия — двойной клик открывает LINK, удержание — страницы */   /* LINK: выбранная строка; env_dbl_t — время последнего клика ENV (двойной клик — экран LINK) */   /* IN ROUTE: черновик роутинга + выбранная строка трека */
static int route_next(int t,int dir){int v=route_pend[t];for(int k=0;k<17;k++){v+=dir>0?1:-1;if(v>16)v=0;if(v<0)v=16;int used=0;for(int o=0;o<NTRK;o++)if(o!=t&&route_pend[o]==v)used=1;if(!used)return v;}return route_pend[t];}   /* следующий свободный канал (0 = выкл); повторы запрещены */
static int ui_chold=-1,ui_chold_i=-1,ui_phold=-1,ui_pact,ui_rec_live,ui_rec_auto,ui_rec_arm;static uint32_t ui_rec_t0;   /* удержанный канал (SEL) / паттерн (выбор); REC: удержание = запись на лету (защёлкивается по отпусканию) */
#define KEY_OP6 13    /* F#4 (нота 66): OP6 — копировать */
#define KEY_PIT 15    /* G#4 (нота 68): PIT — вставить */
#define KEY_GLO2 17   /* A#4 (нота 70): GLO (второй, на клавиатуре) — очистить */
#define REC_HOLD_MS 400u
#define CLIP_HINT_MS 400u   /* зажатый шаг: подсказки OP6/PIT/GLO2 появляются после удержания */
static int col_old;   /* схема до предпросмотра в GLO > COLOR */
static struct { int scr,tab,env,sel,hold,hold_k,lk,rec,oct,pre,sav_yes,sav_bank,save_long,save_bank,prev,lfo,chan,msg,live,hold_op,hold_op_t,confirm,pending_oa,pending_usb,pending_col,frame,tc,dest_sel,dest_lfo,dest_show,map,map_lfo,map_di,lfo_hold_t,lfo_pg,sel_k,sel_prev,edit_hold_t,edit_long; uint32_t tc_t0,dest_t0,save_t0,hold_t0; uint16_t hb; int8_t lv[27]; int edit_used,pick_prev; uint32_t pick_t0; int pshow,pre_prev,pre_tab,pre_step,set_prev,set_tab,mt_prev,mt_tab,mt_i,mt_home; uint32_t pre_t0; int msg_k,msg_n; } U;
/* ---- LIVE режим (HOME+GLO): состояние ---- */
#define LM_TRIG_MS 60    /* длительность вспышки LED на клавише мьюта: короче шага, чтобы мигание было видимым */
static int lm_on,lm_sel,lm_chan;static int8_t lm_pend=-1;static int lm_pcnt,lm_age,lm_beat=-1;static uint32_t lm_bar;static int lm_pscr,lm_ptab;
static void lm_tick(void);static int lm_enc(int id,int d);static void lm_key(int i,int dn);static int lm_fxkey(int i);static void rel_live(void);
static uint8_t *F;
/* DEST-меню: порядок и группы зависят от движка (worm_dest_order); индексы в W.p/W.tr (= worm_dest_list) не меняются -> банки совместимы. */
static uint8_t dest_vo[DEST_VMAX],dest_gr[DEST_VMAX];static int dest_vn,dest_al=-1;
static void dest_order_init(void){int al=W.p[P_OA];if(al==dest_al&&dest_vn)return;dest_al=al;dest_vn=worm_dest_order(al,dest_vo,dest_gr);}
static int dest_v2a(int v){dest_order_init();if(v<0)v=0;if(v>=dest_vn)v=dest_vn-1;return dest_vo[v];}
static int dest_a2v(int a){dest_order_init();for(int i=0;i<dest_vn;i++)if(dest_vo[i]==a)return i;return 0;}
/* Уведомление: что именно произошло и с каким номером (раньше заголовок выбирался по таймеру и менялся во время показа) */
enum{MK_DONE,MK_PAT,MK_BANK,MK_PRS,MK_FULL,MK_ERR,MK_COPY,MK_PASTE,MK_CLR,MK_NOPE,MK_WAIT};
static void say(int k,int n,int frames){U.msg_k=k;U.msg_n=n;U.msg=frames;}
static void say_save(int k,int n,int frames,int rc){if(rc==0)say(k,n,frames);else if(rc==-1)say(MK_FULL,0,80);else say(MK_ERR,0,80);}   /* -1 не влезло, прочее — ошибка флеши */
static int8_t pend_pat=-1;   /* ожидающий ПАТТЕРН (-1 нет): применяется аудио-потоком на границе такта (worm_pat_queue) */
/* паттерн = снимок всего (4 дорожки, звук, FX): переключается целиком. Не влез в банк -> остаёмся на текущем, "BANK FULL" */
static void pat_do(int m){if(worm_store_pat_switch(m)<0)say(MK_FULL,0,80);U.sel=-1;U.hold=-1;U.hold_k=-1;U.lk=0;}
static void pat_request(int m){if(m<0||m>=NPAT)return;if(m==W.slot){pend_pat=-1;worm_pat_queue(m);return;}if(!W.run){pat_do(m);pend_pat=-1;return;}pend_pat=(int8_t)m;worm_pat_queue(m);worm_store_prefetch(m);}   /* запись — в кэш уже сейчас; распаковка — в аудио-потоке на границе такта (UI-поток патч не трогает: там были щелчки) */
/* Запись во флеш стирает сектор: аудио и прерывания стоят десятки мс — в USB-записи дыра и щелчок. Пока играет PLAY, SAVE / пресет / смена
 * банка с несохранёнными правками откладываются до STOP (sv_pend / bank_pend); банк без правок переключается сразу — стирать нечего. */
static uint8_t sv_pend;static int8_t sv_pre,bank_pend=-1,bank_q=-1;   /* sv_pend: 1 = SAVE (паттерн+проект), 2 = только банк, 4 = пресет sv_pre; bank_q — чистый банк ждёт применения в аудио-потоке */
static int16_t sv_pre_p[NP];   /* снимок звука на момент запроса пресета: к STOP дорожка/паттерн могли смениться */
static void set_bank(int b){if(b==W.bank){bank_pend=-1;return;}bank_pend=-1;bank_q=-1;worm_bank_queue(-1);worm_pat_queue(-1);pend_pat=-1;int rc=worm_store_bank_save(W.bank);if(rc<0){say_save(MK_FULL,0,80,rc);return;}W.bank=b;W.slot=0;worm_store_bank_load(b);U.sel=-1;U.hold=-1;U.hold_k=-1;U.lk=0;}   /* СНАЧАЛА сохраняем покинутый банк; после смены банка играет паттерн 1 */
static void set_bank_safe(int b){if(b==W.bank){bank_pend=-1;bank_q=-1;worm_bank_queue(-1);return;}if(W.run&&!worm_store_bank_clean()){bank_pend=(int8_t)b;say(MK_WAIT,0,80);return;}bank_pend=-1;if(W.run){bank_q=(int8_t)b;pend_pat=-1;worm_pat_queue(-1);worm_bank_queue(b);return;}set_bank(b);}   /* чистый банк при игре: загрузка — на границе такта в аудио-потоке (worm_bank_queue), не в UI */
static void flash_pending(void){   /* вызывается, когда PLAY остановлен */
 if(sv_pend&1){int rc=worm_store_bank_save(W.bank);worm_store_proj_save();say_save(MK_PAT,W.bank*NPAT+W.slot,80,rc);}
 else if(sv_pend&2)say_save(MK_BANK,W.bank,80,worm_store_bank_save(W.bank));
 if(sv_pend&4)say_save(MK_PRS,sv_pre,120,worm_preset_save_p(sv_pre,sv_pre_p));   /* снимок на момент запроса, не текущий звук */
 sv_pend=0;
 if(worm_lm_dirty)worm_store_lm_save();   /* LIVE-настройки, изменённые и закрытые во время игры: записать теперь, до возможного переключения банка ниже */
 if(bank_pend>=0){int b=bank_pend;bank_pend=-1;set_bank(b);}
}
static void px(int x,int y,int c){if((unsigned)x<LCD_W&&(unsigned)y<LCD_H)F[y*LCD_W+x]=c?GWHITE:0;}
/* grayscale-примитивы для wavetable (яркость 0..15). gpx — max-комбинация: линии не темнеют при наложении. */
static void gpx(int x,int y,int v){if(v<0)v=0;if(v>15)v=15;if((unsigned)x<LCD_W&&(unsigned)y<LCD_H){uint8_t *p=&F[y*LCD_W+x];if(v>*p)*p=(uint8_t)v;}}
static float gfrac(float x){return x-floorf(x);}
static void gline(int x0,int y0,int x1,int y1,int lvl)   /* линия с антиалиасингом (алгоритм Ву) */
{
    int steep=abs(y1-y0)>abs(x1-x0),t;
    if(steep){t=x0;x0=y0;y0=t;t=x1;x1=y1;y1=t;}
    if(x0>x1){t=x0;x0=x1;x1=t;t=y0;y0=y1;y1=t;}
    float dx=(float)(x1-x0),dy=(float)(y1-y0),grad=dx==0.f?1.f:dy/dx;
    float xend=floorf((float)x0+.5f),yend=y0+grad*(xend-x0),xgap=1.f-gfrac((float)x0+.5f);
    int xp1=(int)xend,yp1=(int)floorf(yend);
    if(steep){gpx(yp1,xp1,(int)((1.f-gfrac(yend))*xgap*lvl+.5f));gpx(yp1+1,xp1,(int)(gfrac(yend)*xgap*lvl+.5f));}
    else{gpx(xp1,yp1,(int)((1.f-gfrac(yend))*xgap*lvl+.5f));gpx(xp1,yp1+1,(int)(gfrac(yend)*xgap*lvl+.5f));}
    float intery=yend+grad;
    xend=floorf((float)x1+.5f);yend=y1+grad*(xend-x1);xgap=gfrac((float)x1+.5f);
    int xp2=(int)xend,yp2=(int)floorf(yend);
    if(steep){gpx(yp2,xp2,(int)((1.f-gfrac(yend))*xgap*lvl+.5f));gpx(yp2+1,xp2,(int)(gfrac(yend)*xgap*lvl+.5f));}
    else{gpx(xp2,yp2,(int)((1.f-gfrac(yend))*xgap*lvl+.5f));gpx(xp2,yp2+1,(int)(gfrac(yend)*xgap*lvl+.5f));}
    if(steep){for(int x=xp1+1;x<xp2;x++){int iy=(int)floorf(intery);float fy=gfrac(intery);
        gpx(iy,x,(int)((1.f-fy)*lvl+.5f));gpx(iy+1,x,(int)(fy*lvl+.5f));intery+=grad;}}
    else{for(int x=xp1+1;x<xp2;x++){int iy=(int)floorf(intery);float fy=gfrac(intery);
        gpx(x,iy,(int)((1.f-fy)*lvl+.5f));gpx(x,iy+1,(int)(fy*lvl+.5f));intery+=grad;}}
}
static void rect(int x,int y,int w,int h,int fill){for(int j=0;j<h;j++)for(int i=0;i<w;i++)if(fill||i==0||j==0||i==w-1||j==h-1)px(x+i,y+j,1);}
static void line(int x0,int y0,int x1,int y1,int dot){int dx=abs(x1-x0),dy=-abs(y1-y0),sx=x0<x1?1:-1,sy=y0<y1?1:-1,e=dx+dy,n=0;
 for(;;){if(!dot||(n++%3)==0)px(x0,y0,1);if(x0==x1&&y0==y1)break;int e2=2*e;if(e2>=dy){e+=dy;x0+=sx;}if(e2<=dx){e+=dx;y0+=sy;}}}
/* ---- новый стиль UI: сглаженные шрифты JetBrains Mono (wfont.h) и примитивы с покрытием 0..15 ---- */
#include "wfont.h"
enum{FT11,FT11B,FT12B,FT14B,FT20B,FT36B,FT44B};
static const wfont_t *const WFS[7]={&WF11,&WF11B,&WF12B,&WF14B,&WF20B,&WF36B,&WF44B};
#include "worm_lang.h"
static const char *lang_tr(const char *s){ /* RU: точное совпадение словаря, иначе целые слова-токены в составных строках; промах -> как есть */
 int lo=0,hi=LANG_N-1;
 while(lo<=hi){int m=(lo+hi)>>1,c=strcmp(s,LANG_EN[m]);if(!c)return LANG_RU[m];if(c<0)hi=m-1;else lo=m+1;}
 static char buf[96];int o=0,ch=0;
 for(int i=0;s[i]&&o<94;){
  int hit=-1;
  if(i==0||!((s[i-1]>='A'&&s[i-1]<='Z')||(s[i-1]>='a'&&s[i-1]<='z')||(unsigned char)s[i-1]>=128))
   for(int t=0;t<TOK_N;t++){int tl=(int)strlen(TOK_EN[t]),eq=1;for(int k=0;k<tl;k++)if(s[i+k]!=TOK_EN[t][k]){eq=0;break;}if(eq){unsigned char a=(unsigned char)s[i+tl];if(!a||!((a>='A'&&a<='Z')||(a>='a'&&a<='z')||a>=128)){hit=t;break;}}}
  if(hit>=0){const char *r=TOK_RU[hit];int rl=(int)strlen(r);for(int k=0;k<rl&&o<95;k++)buf[o++]=r[k];i+=(int)strlen(TOK_EN[hit]);ch=1;}
  else buf[o++]=s[i++];
 }
 buf[o]=0;
 return ch?buf:s;}
#define GG 7   /* «серый» примеров (110/255) */
static void bpx(int x,int y,int a,int lvl){if(a<=0||(unsigned)x>=LCD_W||(unsigned)y>=LCD_H)return;if(a>15)a=15;uint8_t *p=&F[y*LCD_W+x];int v=*p;*p=(uint8_t)(v+((lvl-v)*a+(lvl>v?7:-7))/15);}   /* смешивание к цвету lvl с покрытием a */
static int fw(const char *s,int f){return (int)strlen(s)*WFS[f]->adv;}
/* текст: y — базовая линия, al 0/1/2 = лево/центр/право, lvl — цвет (15 белый, 0 чёрный на светлом) */
static void ft(int x,int y,const char *s,int f,int al,int lvl){if(worm_lang_ru)s=lang_tr(s);const wfont_t *W_=WFS[f];int w=fw(s,f);if(al==1)x-=w/2;else if(al==2)x-=w;
 for(;*s;s++,x+=W_->adv){int c=(unsigned char)*s,gi;
  if(W_->cs){gi=-1;for(int k=0;W_->cs[k];k++)if((unsigned char)W_->cs[k]==c){gi=k;break;}if(gi<0)continue;}else{if(c<32||c>126)c='?';gi=c-32;}
  if(c==' ')continue;const uint8_t *g=W_->bm+W_->off[gi];const int x0=x+W_->xo+g[0],y0=y-W_->base+g[1],gw=g[2],gh=g[3];const uint8_t *q=g+4;int lit=0,zl=0,pend=-1;
  for(int j=0;j<gh;j++)for(int i=0;i<gw;i++){int a;   /* packed glyph (bbox + PackBits, lossless): decode nibbles on the fly */
   if(lit){if(pend>=0){a=pend;pend=-1;}else{uint8_t v=*q++;a=v>>4;pend=v&15;}if(--lit==0)pend=-1;}
   else if(zl){a=0;zl--;}
   else{uint8_t t=*q++;if(t<128){zl=t;a=0;}else{lit=t-128;uint8_t v=*q++;a=v>>4;pend=v&15;if(--lit==0)pend=-1;}}
   if(a)bpx(x0+i,y0+j,a,lvl);}}}
/* старый вызов text(x, y-верх, s, масштаб, al, инверсия): масштаб 1 -> 11 px, 2 -> 20 px bold, 3 -> 36 px bold */
static void text(int x,int y,const char *s,int z,int al,int inv){if(z>=3)ft(x,y+26,s,FT36B,al,inv?0:15);else if(z==2)ft(x,y+15,s,FT20B,al,inv?0:15);else ft(x,y+8,s,FT11,al,inv?0:15);}
static void grect(int x,int y,int w,int h,int lvl){for(int j=0;j<h;j++)for(int i=0;i<w;i++)if((unsigned)(x+i)<LCD_W&&(unsigned)(y+j)<LCD_H)F[(y+j)*LCD_W+x+i]=(uint8_t)lvl;}
static void gbox(int x,int y,int w,int h,int lvl){grect(x,y,w,1,lvl);grect(x,y+h-1,w,1,lvl);grect(x,y,1,h,lvl);grect(x+w-1,y,1,h,lvl);}
static void dash_h(int x0,int x1,int y,int d,int lvl){for(int x=x0;x<=x1;x++)if(((x-x0)/d&1)==0)grect(x,y,1,1,lvl);}
static void dash_v(int x,int y0,int y1,int d,int lvl){for(int y=y0;y<=y1;y++)if(((y-y0)/d&1)==0)grect(x,y,1,1,lvl);}
/* толстая сглаженная линия (расстояние до отрезка) */
static void tline(float x0,float y0,float x1,float y1,float w,int lvl){float dx=x1-x0,dy=y1-y0,L2=dx*dx+dy*dy,h=w*.5f+1.f;
 int xa=(int)floorf((x0<x1?x0:x1)-h),xb=(int)floorf((x0>x1?x0:x1)+h)+1,ya=(int)floorf((y0<y1?y0:y1)-h),yb=(int)floorf((y0>y1?y0:y1)+h)+1;
 for(int y=ya;y<=yb;y++)for(int x=xa;x<=xb;x++){float px_=x+.5f-x0,py_=y+.5f-y0,t=L2>0.f?(px_*dx+py_*dy)/L2:0.f;if(t<0.f)t=0.f;if(t>1.f)t=1.f;
  float ex=px_-t*dx,ey=py_-t*dy,d=sqrtf(ex*ex+ey*ey),c=w*.5f+.5f-d;if(c>0.f){if(c>1.f)c=1.f;bpx(x,y,(int)(c*15.f+.5f),lvl);}}}
/* полилиния толщиной w (кривые превью) */
static void tpoly(const float *xs,const float *ys,int n,float w,int lvl){for(int i=1;i<n;i++)tline(xs[i-1],ys[i-1],xs[i],ys[i],w,lvl);}
static float fatan2d(float y,float x){float ax=fabsf(x),ay=fabsf(y),a=(ax>ay?ay/(ax+1e-9f):ax/(ay+1e-9f)),s=a*a,r=((-.0464964749f*s+.15931422f)*s-.327622764f)*s*a+a;
 if(ay>ax)r=1.57079637f-r;if(x<0)r=3.14159265f-r;if(y<0)r=-r;return r*57.2957795f;}   /* atan2 в градусах, ошибка < 0.01° */
/* сглаженная дуга радиуса r толщиной th от a0 до a1 градусов (0 = вправо, по часовой — как у PIL) */
static void arc_aa(float cx,float cy,float r,float th,float a0,float a1,int lvl){if(a1<=a0)return;const float h=th*.5f+1.f,ri2=(r-h)>0.f?(r-h)*(r-h):0.f,ro2=(r+h)*(r+h);
 for(int y=(int)(cy-r-h);y<=(int)(cy+r+h);y++)for(int x=(int)(cx-r-h);x<=(int)(cx+r+h);x++){float dx=x+.5f-cx,dy=y+.5f-cy,d2=dx*dx+dy*dy;if(d2<ri2||d2>ro2)continue;float d=sqrtf(d2),c=th*.5f+.5f-fabsf(d-r);if(c<=0.f)continue;if(c>1.f)c=1.f;
  float a=fatan2d(dy,dx);while(a<a0)a+=360.f;while(a>=a0+360.f)a-=360.f;float o=a-a1;if(o>0.f){float o2=a0+360.f-a;o=o<o2?o:o2;float px_=o*.01745f*d;c*=.5f-px_;if(c<=0.f)continue;}
  int q=(int)(c*15.f+.5f);if(q)bpx(x,y,q,lvl);}}
static void gdisc(float cx,float cy,float r,int lvl){for(int y=(int)(cy-r-1);y<=(int)(cy+r+1);y++)for(int x=(int)(cx-r-1);x<=(int)(cx+r+1);x++){float dx=x+.5f-cx,dy=y+.5f-cy,c=r+.5f-sqrtf(dx*dx+dy*dy);if(c>0.f){if(c>1.f)c=1.f;bpx(x,y,(int)(c*15.f+.5f),lvl);}}}
static void gring(float cx,float cy,float r,float th,int lvl){arc_aa(cx,cy,r,th,0.f,360.f,lvl);}
/* ---- компоненты стиля: панель графики, ручка, переключатель ---- */
enum{PX0=8,PY0=23,PW=224,PH=106,PMID=76};   /* рамка графики (над рядом ручек) */
enum{KCY=161,KR=16,KLAB=193,KVAL=207};      /* ряд ручек: центр, радиус, базовые линии подписи и значения */
static int kcx(int i){return 30+60*i;}
static void pbox(void){gbox(PX0,PY0,PW,PH,15);}
static void pmid(void){dash_h(PX0+1,PX0+PW-2,PMID,3,GG);}
/* mod: 0 нет; иначе диапазон модуляции [vb..vm] (0..1) на внешнем кольце, точка: kind 0 = LFO (сплошная), 1 = ENV (полая) */
static void gknob(int i,float v,const char *lab,const char *vs,int mod,float vm,int kind){const float cx=(float)kcx(i),cy=(float)KCY,r=(float)KR;if(v<0.f)v=0.f;if(v>1.f)v=1.f;
 arc_aa(cx,cy,r,2.f,135.f,405.f,GG);const float av=135.f+270.f*v;if(v>.001f)arc_aa(cx,cy,r,4.f,135.f,av,15);
 {float ar=av*.0174533f,c=cosf(ar),s=sinf(ar);tline(cx+(r-8.f)*c,cy+(r-8.f)*s,cx+(r-2.f)*c,cy+(r-2.f)*s,2.f,15);}
 if(mod){const float R=r+5.f;if(vm<0.f)vm=0.f;if(vm>1.f)vm=1.f;float lo=v<vm?v:vm,hi=v<vm?vm:v;arc_aa(cx,cy,R,1.f,135.f,405.f,4);if(hi-lo>.004f)arc_aa(cx,cy,R,2.f,135.f+270.f*lo,135.f+270.f*hi,15);
  float ac=(135.f+270.f*vm)*.0174533f,x=cx+R*cosf(ac),y=cy+R*sinf(ac);if(kind){gdisc(x,y,2.8f,15);gdisc(x,y,1.6f,0);}else gdisc(x,y,2.6f,15);}
 ft((int)cx,KLAB,lab,FT11,1,15);ft((int)cx,KVAL,vs,FT11B,1,15);}
static void selk(int i,const char *lab,const char *vs){const int cx=kcx(i),w=50;gbox(cx-w/2,KCY-9,w,18,15);ft(cx,KCY+4,vs,FT11B,1,15);ft(cx,KLAB,lab,FT11,1,15);}
static void knob_none(int i){const int cx=kcx(i);dash_h(cx-12,cx+12,KCY,2,GG);ft(cx,KLAB,"-",FT11,1,GG);}
/* строки подсказок в подвале (иначе — паттерн, BPM, дорожка) */
static const char *foot_l,*foot_r;
static int glo_back;   /* GLO нажат, когда GLO уже открыт: короткое отпускание вернёт назад */
/* строка статистики: подпись 5 символов + число правым краем в 5 колонок (+ "us"). Без sprintf — тот падал на этом экране. */
static pattern_t *PT(void){return worm_sel_pat();}   /* секвенция выбранной дорожки: звуковой или MIDI */
static void enc_rate_reset(int k);   /*below: ускорение K1..K4 */
/* запись параметра с сохранением в хранилище выбранной дорожки (звуковой W.tr[].p или MIDI W.mt[].p) */
static void wt(int id,int v){W.p[id]=(int16_t)v;if(W.mid){int q=worm_mpos(id);if(q>=0)W.mt[W.mpat].p[q]=(int16_t)v;}else if(worm_param_is_track(id))W.tr[W.pat].p[id]=(int16_t)v;}
static int vp(void){int v=W.p[P_GVP];if(v>W.p[P_GPG])v=W.p[P_GPG];return v-1;}
static step_t *sel(void){if(U.live&&W.run&&W.cur>=0)return &PT()->s[W.cur];
 return (U.hold>=0&&U.sel>=0)?&PT()->s[U.sel]:0;}   /* шаг только при parameter lock (зажат) */
/* Шаг, зажатый в STEP SEQUENCER (для ввода ноты ROOT и parameter lock). В Live Record на ходу — текущий шаг (sel()). */
static step_t *hold_step(void){if(U.live&&W.run&&W.cur>=0)return 0;return(U.hold>=0&&U.sel>=0)?&PT()->s[U.sel]:0;}
/* ROOT зажатого шага: энкодер ROOT пишет ноту в шаг (раньше показывался всегда глобальный ROOT, и крутить было «не видно») */
static int val(int id){step_t *s=sel();int v;if(U.live&&W.run&&W.cur>=0)s=&PT()->s[W.cur];   /* Live Record: текущий шаг */
 if(id==P_GST)return (U.sel<0?0:U.sel)+1;if(id==P_GMT)return s?s->mt:0;
 if(id==P_NR){step_t *h=hold_step();return(h&&h->note)?h->note:W.p[P_NR];}   /* ROOT: нота зажатого шага, иначе глобальная */
 if(P_IS_RTRG(id)){if(s&&s->note)return id==P_RTR?s->rtr:id==P_RTL?s->rtl:s->rtv;return W.p[id];}   /* RETRIG: поле зажатого шага, иначе значение для новых шагов */
 if(s){if(id==P_NV)return s->vel;if(id==P_NL)return s->len;if(id==P_NPR)return s->prob;if(id==P_NCD)return s->cond;if(worm_step_lock_get(s,id,&v))return v;}return W.p[id];}
/* WAVE по алгоритмам: VA — только формы 0..5 (SIN TRI SAW SQR PLS NOI); WAVETABLE — только таблицы 6..57 (6..10 MAIN 64 кадра, 11..17 USER, 18..57 LIB); FM — 0..3 */
static int wmax_of(int al){return al==ALGO_FD?DR_FD_MAX:al==ALGO_MD?DR_MD_MAX:al==ALGO_FM?7:al==ALGO_VA?WAVE_SHAPES-1:WAVE_MAX;}
static int wmin_of(int al){return al==ALGO_WT?WAVE_MAIN0:0;}
/* MIDI-параметр (id >= NP): зажатый шаг / Live Record -> p-lock шага (канал, PROG, BANK, VOL, PAN, BASE линии = MIDI на этом шаге), иначе значение дорожки */
static void mset(int id,int v){step_t *s=sel();
 if(id!=P_AMO&&s&&(U.hold>=0||(U.live&&W.run&&W.cur>=0))){worm_step_init(s);worm_step_lock_set(s,id,v);if(U.hold>=0)U.lk=1;return;}
 W.p[id]=(int16_t)v;{int q=worm_mpos(id);if(W.mid&&q>=0)W.mt[W.mpat].p[q]=(int16_t)v;}
 if(id==P_MMT)worm_mtrk_mute(W.mpat,v);}
static void setv(int id,int v){const pinfo_t *pi=&worm_pinfo[id];if(v<pi->mn)v=pi->mn;if(v>pi->mx)v=pi->mx;
 if(P_IS_RTRG(id)){step_t *s=sel();   /* RETRIG: в шаг (зажатый / текущий в Live Record), не p-lock; без шага — значение для новых шагов */
  if(s){worm_step_init(s);if(id==P_RTR)s->rtr=(uint8_t)v;else if(id==P_RTL)s->rtl=(uint8_t)v;else s->rtv=(int8_t)v;if(U.hold>=0)U.lk=1;}else W.p[id]=(int16_t)v;return;}
 if(id>=NP){mset(id,v);return;}{int k=W.p[P_OA]==ALGO_FM?worm_fm_of(id):-1;if(k>=0)v=worm_fm_clamp(k,v);}
 if(worm_drum_algo(W.p[P_OA])){const int al=W.p[P_OA],k=worm_drum_of(id);   /* FM-DRUM / MD: слоты OSC; смена MODEL выставляет заводские ручки модели */
  if(k>=0){v=worm_drum_clamp(al,k,v);if(k==0&&v!=W.p[P_OW]&&U.hold<0&&!(U.live&&W.run&&W.cur>=0)){worm_drum_model(al,W.p,v);worm_drum_model(al,W.tr[W.pat].p,v);}}}   /* у FM слоты OSC — параметры 4-оператора */
 if((id==P_OW||id==P_OW2)){const int al=W.p[P_OA];if(v>wmax_of(al))v=wmax_of(al);if(v<wmin_of(al))v=wmin_of(al);}   /* WAVE/WAVE2 в границах алгоритма */
 
 if(id==P_NR){wt(P_NR,v);   /* ROOT всегда = последняя выбранная нота (новые шаги наследуют её) */
  step_t *h=hold_step();if(h){worm_step_init(h);h->note=(uint8_t)v;h->on=1;U.lk=1;}return;}
 int pgold=W.p[P_GPG];if(id==P_GLN&&v>W.p[P_GPG]*16)v=W.p[P_GPG]*16;if(id==P_GVP&&v>W.p[P_GPG])v=W.p[P_GPG];step_t *s=sel();
 if(U.live&&W.run&&W.cur>=0)s=&PT()->s[W.cur];   /* Live Record: параметр-лок на текущем шаге */
 if(id==P_GST){U.sel=v-1;return;}if(id==P_GMT){if(s)s->mt=v;return;}
 if(id>=P_GSC){W.p[id]=v;if(worm_param_is_track(id))W.tr[W.pat].p[id]=v;}
 else if(id==P_OA){const int fm_prev=W.p[id];W.p[id]=v;W.tr[W.pat].p[id]=v;
  if(fm_prev!=v&&(fm_prev==ALGO_FM||worm_drum_algo(fm_prev))){worm_fm_restore(W.p);worm_fm_restore(W.tr[W.pat].p);}   /* уходим с FM / ударных: слоты OSC к PLIST */
   if(v==ALGO_FM&&fm_prev!=ALGO_FM){worm_fm_defaults(W.p);worm_fm_defaults(W.tr[W.pat].p);}
   else if(worm_drum_algo(v)&&fm_prev!=v){worm_drum_defaults(v,W.p);worm_drum_defaults(v,W.tr[W.pat].p);}   /* вход в FM-DRUM / MD: модель BD, амп-огибающая с полным SUS */   /* вход в FM: слоты OSC получают FM-значения */

  {int wm=wmax_of(v),wn=wmin_of(v),ow[2]={P_OW,P_OW2};for(int q=0;q<2;q++){
   int w=W.p[ow[q]];if(w>wm)w=v==ALGO_VA?2:wm;   /* таблица -> VA: SAW; FM: не выше 3 */
   if(w<wn)w=wn;                                  /* форма -> WAVETABLE: первая основная таблица (64 кадра) */
   W.p[ow[q]]=w;W.tr[W.pat].p[ow[q]]=w;
  }}
}   /* ALGO — per-track; WAVE подрезается под новый алгоритм */
 else if(s&&(U.hold>=0||id<=P_NPO)){worm_step_init(s);if(id==P_NV)s->vel=v;else if(id==P_NL)s->len=v;else if(id==P_NPR)s->prob=v;else if(id==P_NCD)s->cond=v;else worm_step_lock_set(s,id,v);if(U.hold>=0)U.lk=1;}   /* p-lock: только зажатый шаг (STEP SEQ) или NOTE-параметры; звуковые в Live Record -> automation (ниже) */
 else wt(id,v);
 if(id==P_GPG){if(v>pgold)worm_pages_dup(pgold,v);W.p[P_GLN]=v*16;}
 if(id>=P_EUH&&id<P_EUM){worm_euclid_write(PT(),W.p[P_GLN],W.p[P_EUH],W.p[P_EUO],W.p[P_EUL]);worm_full_redraw=1;}   /* EUCLID: рисунок сразу в шаги дорожки — виден и правится в STEP SEQ */   /* длина = страницы*16 (раньше LEN оставалась 16 — до 128 шагов не росла) */
 if(id==P_GLN||id==P_GDR||id==P_GSX||id==P_GSW||id==P_GPG||id==P_GVP)worm_trk_sync();
  /* Live Record: вращение ручки звукового параметра -> точка automation на текущем шаге */
  if(U.live&&W.run&&W.cur>=0&&id>=P_OA&&id<=P_E3V&&worm_param_is_track(id))worm_aut_rec(W.pat,id,W.cur,v);}   /* режимы секвенсора — у каждого канала свои */
/* Назначена ли модуляция параметру id (факт назначения, независимо от текущего значения LFO):
 * кольцо/точка ручки и маркер списочных ручек показываются по этому признаку, иначе назначение
 * «пропадает» на нуле синусоиды, при остановленном транспорте и на страницах, где ручка рисуется списком. */
static int mod_assigned(int id){
 if(id>=P_XT&&id<=P_CMX){for(int t=0;t<NTRK;t++)for(int l=0;l<NLFO;l++){int di=W.tr[t].p[P_L0D+l*9],tt=worm_dest_param(di);int16_t ex[2]={-1,-1};if(tt>=0)worm_dest_ext(di,ex);if(tt==id||ex[0]==id||ex[1]==id)return 1;}return 0;}
 for(int l=0;l<NLFO;l++){int di=W.p[P_L0D+l*9],t=worm_dest_param(di);int16_t ex[2]={-1,-1};if(t>=0)worm_dest_ext(di,ex);if(t==id||ex[0]==id||ex[1]==id)return 1;}
 return worm_dest_param(W.p[P_E4M])==id&&W.p[P_E4P]!=0;}
static void modmark(int i,int id){if(mod_assigned(id))gdisc((float)(kcx(i)+27),KCY-KR-6.f,2.2f,15);}   /* маркер назначения у списочной ручки (selk): точка справа вверху, p-lock — квадратик слева */
/* Суммарная модуляция параметра id выбранной дорожки: LFO1..LFO4 + E4 (свободный ADSR) × DEPTH, -1..1.
 * Та же, что применяется в synth/mp(): LFO ±1 проходит весь диапазон параметра. FX-параметры модулирует fxp — сумма по всем дорожкам. */
static float mod_of(int id){float m=0;
 if(id>=P_XT&&id<=P_CMX)return worm_mod_span(id,worm_fx_mod(id));
 for(int l=0;l<NLFO;l++){int di=W.p[P_L0D+l*9],t=worm_dest_param(di);int16_t ex[2]={-1,-1};if(t>=0)worm_dest_ext(di,ex);if(t==id||ex[0]==id||ex[1]==id)m+=worm_lfo_value(l);}
 if(worm_dest_param(W.p[P_E4M])==id)m+=worm_synth_env4()*(W.p[P_E4P]/127.f);
 return worm_mod_span(id,m);}   /* та же кривая, что в синте: стрелка ручки показывает реальную модуляцию */
/* Значение параметра с живой модуляцией (LFO + E4), в единицах параметра, обрезано по диапазону: для превью, которое должно двигаться вместе с ручкой */
static float mval(int id){const pinfo_t *pi=&worm_pinfo[id];float nv=(float)val(id)+mod_of(id)*(float)(pi->mx-pi->mn);if(nv<(float)pi->mn)nv=(float)pi->mn;if(nv>(float)pi->mx)nv=(float)pi->mx;return nv;}
/* ENV-меню: 2 amp-огибающие (OSC1 = E0, OSC2 = E3). Огибающие фильтров (E1/E2) — на страницах FLT. */
static int envk(void){return U.env==1?3:U.env==2?4:0;}   /* 0=E0 (amp OSC1), 1=E3 (amp OSC2), 2=E4 (свободный, маппинг) */
static int osc_nt(void);
static void widgets(int *w){if(U.scr==S_OSC&&U.tab>=osc_nt())U.tab=0;if(W.mid&&U.scr==S_NOTE&&U.tab>=2)U.tab=0;int t=U.tab;for(int i=0;i<4;i++)w[i]=-1;
 if(W.mid){int l=U.lfo&(NMLANE-1);   /* MIDI-дорожка: свои страницы (остальные — общие секвенсорные) */
  switch(U.scr){
  case S_NOTE:if(t){w[0]=P_MQZ;w[1]=P_MCD;w[2]=P_MMT;return;}break;
  case S_MID:if(t){w[0]=P_MVL;w[1]=P_MPN;w[2]=P_MMT;}else{w[0]=P_MCH;w[1]=P_MPG;w[2]=P_MBM;w[3]=P_MBL;}return;
  case S_MCC:for(int i=0;i<4;i++)w[i]=P_MLANE(i,t?0:1);return;   /* 0: живые значения (BASE) четырёх CC, 1: их CC-номера */
  case S_LFO:if(U.hb&(1<<8)){w[0]=P_MLANE(l,4);w[1]=P_MLANE(l,5);w[2]=P_MLANE(l,6);}else for(int i=0;i<4;i++)w[i]=P_MLANE(l,i);return;
  case S_ARP:for(int i=0;i<4;i++)w[i]=P_MAM+i;return;
  default:break;}}
 switch(U.scr){case S_NOTE:if(t==2){w[0]=P_GSC;w[1]=P_GRT;w[2]=P_RS0;w[3]=P_GTR;}   /* 3-я вкладка (бывшая страница SCALE): CHORD заменён на QUANT записи */
 else if(t){w[0]=P_NFT;w[1]=P_NLT;w[2]=P_NPT;w[3]=P_NPO;}else{w[0]=P_NR;w[1]=P_NV;w[2]=P_NL;w[3]=P_NPR;if(U.tc){w[0]=P_RTR;w[1]=P_RTL;w[2]=P_RTV;w[3]=P_NCD;}}break;   /* EDIT в REC: RETRIG / R.LEN / R.VEL / COND */
 case S_OSC:if(worm_drum_algo(W.p[P_OA])){for(int i=0;i<4;i++){int k=t*4+i;w[i]=k<DR_N?worm_drum_slot[k]:-1;}}   /* FM-DRUM / MD: 3 страницы (MODEL K1-K3 / K4-K7 / K8 HPF TUNE) */
  else if(W.p[P_OA]==ALGO_FM){for(int i=0;i<4;i++){int k=t*4+i;w[i]=k<FM_N?worm_fm_slot[k]:-1;}}   /* FM: 7 страниц по 4 параметра (FM_*) */
  else if(t&1){int o=t>=2?P_OD2:P_OD;w[0]=o;w[1]=o+1;w[2]=t>=2?P_OPI2:P_OPI;w[3]=o+2;}   /* FM: K4 на обеих страницах = MIX OSC1<->OSC2 (кроссфейд вместо двух громкостей) */else{int o=t>=2?P_OW2:P_OW;w[0]=o;w[1]=o+1;w[2]=o+2;w[3]=o+3;if(W.p[P_OA]==ALGO_VA&&val(o)!=4)w[1]=-1;}break;   /* VA: PW только у PLS (4); у SIN/TRI/SAW/SQR/NOI ручки нет. WT: FRAME / BEND всегда. FM: INDEX */
 case S_AMP:if(t==2){w[0]=P_TRN;}else if(t){w[0]=P_SDL;w[1]=P_SRV;w[2]=P_SCH;}else{w[0]=P_ADW;w[1]=(U.hb&(1<<8))?P_ADR:P_ADS;w[2]=P_APAN;w[3]=P_AVOL;}break;
 case S_FLT:if(t<2){int b=t?P_F2C:P_F1C;for(int i=0;i<4;i++)w[i]=b+i;if(U.hb&(1<<8))w[3]=t?P_F2W:P_F1W;}
  else{int k=t-1;   /* страницы 3/4: ENV фильтра 1/2 (ADSR); с HOME — DRIVE/PAN/VOL огибающей */
   if(U.hb&(1<<8)){w[0]=P_E0X+k*3;w[2]=P_E0N+k*3;w[3]=P_E0V+k*3;}else for(int i=0;i<4;i++)w[i]=P_E0A+k*4+i;}break;
 case S_LFO:if(U.hb&(1<<8)){int o=P_L0D+U.lfo*9;
   if(val(P_L0W+U.lfo*9)==7){w[0]=o+4;w[1]=o+6;w[2]=o+7;w[3]=o+8;}   /* TIDES: MODE, SLOPE, SMOOTH, SHIFT */
   else{w[0]=o+4;w[1]=o+5;w[2]=o+1;w[3]=-1;}                       /* MODE, SYNC (вкл/выкл), SPEED */
  }else for(int i=0;i<4;i++)w[i]=P_L0D+U.lfo*9+i;break;
 case S_ENV:if(envk()==4){if(U.hb&(1<<8)){w[0]=P_E4M;w[1]=P_E4P;w[2]=-1;w[3]=-1;}else for(int i=0;i<4;i++)w[i]=P_E4A+i;}   /* E4: DEST/DEPTH через HOME, иначе ADSR */
  else if(t){int k=envk();w[0]=P_E0X+k*3;w[2]=P_E0N+k*3;w[3]=P_E0V+k*3;}else for(int i=0;i<4;i++)w[i]=P_E0A+envk()*4+i;break;
 case S_FX:if(t==0){w[0]=P_XT;w[1]=P_XFB;w[2]=P_XFL;w[3]=P_XMX;}else if(t==1){for(int i=0;i<4;i++)w[i]=P_RSZ+i;}else if(t==2){for(int i=0;i<4;i++)w[i]=P_CRT+i;}break;
 case S_SPG:w[0]=P_GPG;w[1]=P_GVP;w[2]=P_GLN;w[3]=P_GDR;break;case S_GRID:w[0]=P_GST;w[1]=P_NR;w[2]=P_NV;w[3]=P_NL;break;case S_PLAY:w[0]=P_GDR;w[1]=P_GLN;w[2]=P_GSX;w[3]=P_GSW;break;
 case S_MT:break;case S_SCL:for(int i=0;i<4;i++)w[i]=P_GSC+i;break;case S_MET:for(int i=0;i<4;i++)w[i]=P_GCK+i;break;case S_VOX:break;case S_ARP:if(t){w[0]=P_AQZ;w[1]=P_AMO;}else for(int i=0;i<4;i++)w[i]=P_ARM+i;break;case S_EUCL:for(int i=0;i<4;i++)w[i]=P_EUH+i;break;   /* GRID SIZE = полиметер: своя длина и скорость каждой дорожки (уже per-track в W.tr[]) */
  case S_GRIDSZ:w[0]=P_GLN;w[1]=P_GSX;w[2]=P_GPG;w[3]=P_GSW;break;}}
static int osc_nt(void){return worm_drum_algo(W.p[P_OA])?3:W.p[P_OA]==ALGO_FM?7:W.p[P_OA]>=2?2:4;}   /* страницы OSC: FM — 7, WT/AT.. — 2, VA — 4 */
/* модуляция для кольца ручки: доля 0..1 текущего (модулированного) значения и вид источника (1 = свободная ENV) */
static int mod_kind(int id){return worm_dest_param(W.p[P_E4M])==id&&W.p[P_E4P]?1:0;}
static void lockmark(int i,int id){step_t *s=sel();int d;if(s&&id>P_NPO&&(id<P_GSC||id>=NP)&&worm_step_lock_get(s,id,&d)){int cx=kcx(i);grect(cx-27,KCY-KR-6,5,5,15);}}   /* p-lock шага */
static void knob_id(int i,int id,const char *lb,const char *b,float mn,float mx,float v,float lm){const float mm=mx-mn>0.f?mx-mn:1.f;float nv=v+lm;if(nv<mn)nv=mn;if(nv>mx)nv=mx;
 gknob(i,(v-mn)/mm,lb,b,mod_assigned(id),(nv-mn)/mm,mod_kind(id));}
static void wdraw_fm(int i,int id,int k){char b[16];int v=val(id),mn,mx;worm_fm_range(k,&mn,&mx);worm_fm_fmt(k,v,b);const char *lb=worm_fm_label(k);
 if(k==FM_ALGO||k==FM_RC||k==FM_RA||k==FM_RB||k==FM_PHRT||k==FM_ATRG||k==FM_ARST||k==FM_BTRG||k==FM_BRST){selk(i,lb,b);modmark(i,id);}
 else{const pinfo_t *pi=&worm_pinfo[id];knob_id(i,id,lb,b,(float)mn,(float)mx,(float)v,mod_of(id)*(float)(pi->mx-pi->mn));}
 lockmark(i,id);}
static void wdraw_dr(int i,int id,int k){char b[16];const int al=W.p[P_OA],m=val(P_OW),v=val(id);const char *lb=worm_drum_label(al,k,m);
 if(!*lb){knob_none(i);return;}
 worm_drum_fmt(al,k,m,v,b);
 if(k==0){selk(i,lb,b);modmark(i,id);}else{const pinfo_t *pi=&worm_pinfo[id];knob_id(i,id,lb,b,0.f,127.f,(float)v,mod_of(id)*(float)(pi->mx-pi->mn));}
 lockmark(i,id);}
static float knob_frac(int id,float v){   /* доля дуги ручки: DELAY TIME считается внутри текущего режима (sync 0..4 / free 5..127) — иначе в sync дуга еле движется */
 if(id==P_XT){ float f = v<(float)WORM_DLY_SYNC_N ? v/(float)(WORM_DLY_SYNC_N-1) : (v-(float)WORM_DLY_FREE0)/117.f; return f<0.f?0.f:f>1.f?1.f:f; }
 const pinfo_t *pi=&worm_pinfo[id]; float mm=(float)(pi->mx-pi->mn); if(mm<=0) return 0.f; float f=(v-(float)pi->mn)/mm; return f<0.f?0.f:f>1.f?1.f:f;}
static void wdraw(int i,int id){{int k;if(id>=0&&id<NP&&U.scr==S_OSC&&worm_drum_algo(W.p[P_OA])&&(k=worm_drum_of(id))>=0){wdraw_dr(i,id,k);return;}}{int k;if(id>=0&&id<NP&&U.scr==S_OSC&&W.p[P_OA]==ALGO_FM&&(k=worm_fm_of(id))>=0){wdraw_fm(i,id,k);return;}}char b[16];
 if(id<0){knob_none(i);return;}
 const pinfo_t *pi=&worm_pinfo[id];const char *lb=pi->name;int v=val(id);
 if(id==P_OW||id==P_OW2){static const char*N[9]={"WAVE","ALGO","TABLE","PATCH","PROG","SLEW","SHAPE","SHAPE","SHAPE"};lb=N[W.p[P_OA]];}if(id==P_OP||id==P_OP2){static const char*N[9]={"PW","INDEX","POS","RATE","A","DRIFT","SPREAD","DUTY","BOING"};lb=N[W.p[P_OA]];
  if(W.p[P_OA]!=ALGO_FM){int wk=worm_wave_kind(val(id==P_OP?P_OW:P_OW2));lb=wk==WK_MAIN?"FRAME":wk==WK_CYCLE?"BEND":"PW";}}   /* таблица: FRAME (MAIN, 64 кадра) / BEND (один цикл); формы: PW */
 if(W.p[P_OA]==4&&id==P_OS)lb="B";if(W.p[P_OA]==4&&id==P_OD)lb="C";   /* GS: PW/SUB/DETUNE = параметры a/b/c программы */
 if(W.p[P_OA]==ALGO_FM&&id==P_OL2)lb="MIX";                                /* FM: кроссфейд OSC1 <-> OSC2 */
 if(id==P_NCD)lb="COND";if(U.scr==S_GRIDSZ&&id==P_GLN)lb="GRID";if(U.scr==S_GRIDSZ&&id==P_GPG)lb="PAGES";if(id==P_RTR)lb="RETRIG";if(id==P_RTL)lb="R.LEN";if(id==P_RTV)lb="R.VEL";
 char lbm[10];int mlane=-1,mk=0;   /* линия CC MIDI-дорожки: l, параметр k */
 if(id>=P_M0C&&id<P_M0C+NMLANE*7){mlane=(id-P_M0C)/7;mk=(id-P_M0C)%7;}
 if(mlane>=0&&U.scr==S_MCC&&mk==1){int cc=val(P_MLANE(mlane,0));if(cc<0)lb="OFF";else{sprintf(lbm,"CC%d",cc);lb=lbm;}}   /* живая ручка CC: подпись = номер CC */
 /* DEST: значение = индекс в worm_dest_list */
 int is_dest=(id==P_E4M)||(id>=P_L0D&&id<P_L0D+NLFO*9&&(id-P_L0D)%9==0);
 /* TIDES: при WAVE=TDS переименовать SPEED->FREQ, DEPTH->SHAPE (SLOPE/SMOOTH/SHIFT — свои параметры) */
 if(U.scr==S_LFO&&val(P_L0W+U.lfo*9)==7){int o=P_L0D+U.lfo*9;
  if(id==o+1)lb="FREQ";}
 if(id==P_GST)lb="STEP";
 int is_lspd=(id>=P_L0D&&id<P_L0D+NLFO*9&&(id-P_L0D)%9==1);
 if(is_dest){strcpy(b,worm_dest_short(v,W.p[P_OA]));selk(i,lb,b);modmark(i,id);}
 else if(mlane>=0&&mk==3&&val(id+2)){int di=(v+9)/19;if(di<0)di=0;if(di>6)di=6;strcpy(b,L_LDIV[di]);selk(i,lb,b);modmark(i,id);}   /* SYNC вкл: SPEED = 1/16..4/1 */
 else if(is_lspd&&val(id+4)){int di=(v+9)/19;if(di<0)di=0;if(di>6)di=6;strcpy(b,L_LDIV[di]);selk(i,lb,b);modmark(i,id);}   /* SYNC вкл: SPEED = 1/16..4/1 */
 else if(pi->fmt==F_LIST||id==P_OW||id==P_OW2){if(id==P_OW||id==P_OW2){static const char*L[9][6]={{"SIN","TRI","SAW","SQR","PLS","NOI"},
    {"1","2","3","4","-","-"},{"SIN","TRI","SAW","SQR","PLS","NOI"},
    {"P01","P02","P03","P04","P05","P06"},{"G01","G02","G03","G04","G05","G06"},
    {"SL1","SL2","SL3","SL4","SL5","SL6"},
    {"SAW","TRI","SQR","-","-","-"},{"SQR","PULS","TRI","SAW","-","-"},{"SQR","TRI","SINE","-","-","-"}};
    int al=W.p[P_OA];if(al<0)al=0;if(al>8)al=8;
    if(al!=ALGO_FM)worm_str5(b,worm_wave_label(v));else strcpy(b,L[al][v<0?0:v>5?5:v]);}else worm_fmt(id,v,b);   /* через worm_fmt: кламп по длине списка (v может прийти из p-lock/файла) */
  selk(i,lb,b);modmark(i,id);}
 else{float mm=(float)(pi->mx-pi->mn);float lfomod=mod_of(id);
  if(mlane>=0&&mk==1){int lv=worm_mlane_value(W.mpat,mlane);if(lv>=0&&lv!=v)lfomod=(lv-v)/mm;}   /* BASE: стрелка на живом значении CC (с LFO) */
  float nv=v;if(lfomod!=0.f){nv=v+lfomod*mm;if(nv<pi->mn)nv=pi->mn;if(nv>pi->mx)nv=pi->mx;}   /* LFO ±1 проходит весь диапазон параметра */
  if(W.p[P_OA]==ALGO_FM&&id==P_OL2){int r=(v*100+63)/127;sprintf(b,"%d:%d",100-r,r);}else if((id==P_OP||id==P_OP2)&&W.p[P_OA]!=ALGO_FM&&worm_wave_kind(val(id==P_OP?P_OW:P_OW2))==WK_MAIN)sprintf(b,"%d/64",(v*63+63)/127+1);   /* MAIN: номер кадра */
  else if((id==P_OP||id==P_OP2)&&W.p[P_OA]!=ALGO_FM&&worm_wave_kind(val(id==P_OP?P_OW:P_OW2))==WK_CYCLE)sprintf(b,"%d%%",(v*100+63)/127);   /* USER/LIB: BEND в % */
  else worm_fmt(id,v,b);   /* MIX: доли OSC1:OSC2 в % */
  gknob(i,knob_frac(id,(float)v),lb,b,mod_assigned(id)||lfomod!=0.f,knob_frac(id,nv),mod_kind(id));   /* lfomod: живой BASE лейна (mlane) */
 }
 lockmark(i,id);}
/* кривая превью в рамке графики: толщина 2, сглаженная; lvl — яркость (вторая кривая — серым) */
static void plot2(float(*f)(float,void*),void *u,float w,int lvl){float xs[113],ys[113];for(int i=0;i<=112;i++){float t=i/112.f,y=f(t,u);if(y>1.f)y=1.f;if(y<-1.f)y=-1.f;xs[i]=PX0+1.f+t*(PW-3);ys[i]=PMID-y*44.f;}tpoly(xs,ys,113,w,lvl);}
static void plot(float(*f)(float,void*),void *u){plot2(f,u,2.f,15);}
/* ---- превью WAVETABLE (то же, что считает gen_va): MAIN — кадр POS из 64 с морфингом, USER/LIB — цикл с BEND ---- */
static float tab_at(const int16_t *tb,float ph){float x=ph*256.f;int k=(int)x;float fr=x-(float)k;
 float a=(float)tb[k&255]*(1.f/32768.f),b=(float)tb[(k+1)&255]*(1.f/32768.f);return a+(b-a)*fr;}
static float bend_ph(float ph,float pos){float k=pos*.9f;float q=ph-k*sinf(6.2831853f*ph)*.15915494f;return q-floorf(q);}
static float wave_at(int w,float pos,float ph){
 if(worm_wave_kind(w)==WK_MAIN){float fp=pos*(float)(WT_FRAMES-1);int f0=(int)fp;float mf=fp-(float)f0;int f1=f0<WT_FRAMES-1?f0+1:f0;
  const int16_t (*T)[WT_N]=worm_wt_main[w-WAVE_MAIN0];float a=tab_at(T[f0],ph),b=tab_at(T[f1],ph);return a+(b-a)*mf;}
 const int16_t *tb=worm_wave_cycle(w);return tb?tab_at(tb,bend_ph(ph,pos)):0.f;}
static float f_osc(float t,void *u){(void)u;int al=W.p[P_OA],o2=U.tab>=2,w=val(o2?P_OW2:P_OW);float pp=mval(o2?P_OP2:P_OP)/127.f,ph=t*2;ph-=floorf(ph);
 if(w>=WAVE_MAIN0&&al!=1)return wave_at(w,pp,ph);   /* превью реальной таблицы: MAIN = кадр по POS, USER/LIB = с BEND */
 if(al==1){static const float R[4]={1,2,3,.5f};return sinf(6.2832f*ph+pp*8.f*sinf(6.2832f*ph*R[w&3]));}
 if(al==0){if(w==5){unsigned h=(unsigned)(t*224.f+.5f)*2654435761u;h^=h>>15;h*=2246822519u;h^=h>>13;return (float)(int)h*(1.f/2147483648.f)*.9f;}   /* NOI: шум (раньше рисовался как пульс) */
  if(w==0)return sinf(6.2832f*ph);if(w==1)return 1.f-4.f*fabsf(ph-.5f);if(w==2)return 2.f*ph-1.f;if(w==3)return ph<.5f?1.f:-1.f;return ph<.05f+.45f*pp?1.f:-1.f;}
 if(al==5){float s=(float)(w+1)*0.25f,x=t*2.f;x-=floorf(x);return x<0.5f?(1.f-s*x*2.f):(-1.f+s*(x-0.5f)*2.f);}   /* ELMYRA: slew-трапеция (превью) */
 float s=0;for(int n=1;n<=16;n++)s+=sinf(6.2832f*n*ph)/n;return s*.6f;}
static float f_lfo(float t,void *u){(void)u;int w=val(P_L0W+U.lfo*9);float p=t*3;p-=floorf(p);
 switch(w){case 0:return 1.f-4.f*fabsf(p-.5f);case 1:return sinf(6.2832f*p);case 2:return p<.5f?1.f:-1.f;
 case 3:return 2.f*p-1.f;case 4:{int k=(int)(p*8.f);float h=sinf(k*12.9898f*6.2832f)*43758.5453f;h-=floorf(h);return h*2.f-1.f;}
 case 5:return expf(-p*6.f)*2.f-1.f;case 6:return p;
 default:{int o=P_L0D+U.lfo*9;float s=val(o+6)/127.f;if(s<.01f)s=.01f;if(s>.99f)s=.99f;float x=p<s?p/s:(1.f-p)/(1.f-s),sn=.5f-.5f*cosf(3.14159265f*x);x+=(sn-x)*(val(o+7)/127.f);
  float y=x*2.f-1.f+(val(o+8)-64)/64.f;return y>1.f?1.f:y<-1.f?-1.f:y;}}}   /* TDS: SLOPE/SMOOTH/SHIFT */
/* АЧХ фильтра (лог-ось 20 Гц..20 кГц — как у CUTOFF). Типы: 0 OFF, 1 LP, 2 HP, 3 BP (пик 1, как у SVF синта).
 * Учтён D/WET: звук = dry*(1-w) + фильтр*w (комплексная сумма с фазой фильтра). Ось Y: ±36 дБ. */
static float f_flt(float t,void *u){(void)u;int b=U.tab?P_F2C:P_F1C;float c=20.f*powf(1000.f,val(b)/127.f),q=.5f+val(b+1)/127.f*18.f,w=val(U.tab?P_F2W:P_F1W)/127.f;int ty=val(b+2);
 float f=20.f*powf(1000.f,t);
#if WORM_COMB
 if(ty==4){float g=val(b+1)/127.f*.97f,th=6.2831853f*f/c,den=1.f-2.f*g*cosf(th)+g*g+1e-9f;float hr=(1.f-w)+w*(1.f-g*cosf(th))/den,hi=w*g*sinf(th)/den;float db=20.f*log10f(sqrtf(hr*hr+hi*hi)+1e-4f),v=db/36.f;return v>1.f?1.f:v<-1.f?-1.f:v;}   /* COMB: |1/(1-g·e^-jωD)|, D из CUTOFF */
#endif
 if(ty<1||ty>3)return 0.f;                                   /* OFF: ровная линия 0 дБ */
 float r=f/c,r2=r*r,a=1.f-r2,bb=r/q,m2=a*a+bb*bb+1e-9f,hr,hi;   /* знаменатель 1-r²+j·r/Q */
 if(ty==1){hr=a/m2;hi=-bb/m2;}else if(ty==2){hr=-r2*a/m2;hi=r2*bb/m2;}else{hr=bb*bb/m2;hi=a*bb/m2;}
 hr=(1.f-w)+w*hr;hi=w*hi;
 float db=20.f*log10f(sqrtf(hr*hr+hi*hi)+1e-4f),v=db/36.f;
 return v>1.f?1.f:v<-1.f?-1.f:v;}
static float f_chr(float t,void *u){return sinf(t*18.8f+(*(int*)u?1.5f:0))*(*(int*)u?.8f:1.f);}
/* клавиатура 2 октавы (как в примерах): fn(m) -> 0 нет, 1 точка (нота лада), 2 заливка (тоника / выбранная нота); под каждым C серая подпись */
static void kbd2(int x,int y,int w,int h,int (*fn)(int)){static const int wp[7]={0,2,4,5,7,9,11};
 for(int i=0;i<14;i++){int m=(i/7)*12+wp[i%7],k=fn(m),xx=x+i*w;if(k==2)grect(xx,y,w,h,15);gbox(xx,y,w+1,h,15);if(k==1)gdisc(xx+w*.5f+.5f,y+h-5.f,1.6f,15);if(!wp[i%7])ft(xx+w/2+1,y+h+11,"C",FT11,1,GG);}
 static const int bi[5]={0,1,3,4,5},bn[5]={1,3,6,8,10};
 for(int o=0;o<2;o++)for(int q=0;q<5;q++){int m=o*12+bn[q],k=fn(m),bw=w*6/10,bh=h*6/10,xx=x+(o*7+bi[q]+1)*w-bw/2+1;grect(xx,y,bw,bh,k==2?15:0);gbox(xx,y,bw,bh,15);if(k==1)gdisc(xx+bw*.5f,y+bh-5.f,1.6f,15);}}
static int kb_root(int m){return m==(val(P_NR)%24)?2:0;}
static int kb_scale(int m){int r=W.p[P_GRT],sc=W.p[P_GSC],iv=((m-r)%12+12)%12;if(!iv)return 2;for(int k=0;k<worm_scale_n[sc];k++)if(worm_scale_iv[sc][k]==iv)return 1;return 0;}
/* сетка банков / паттернов: ячейка 53x44, выбранная — белая; паттерн с данными — значок-столбики, пустой — пунктир */
static void grid16(int mode){char b[8];int n=mode?NPAT:NBANK;const unsigned used=mode?worm_store_bank_used():0;static const uint8_t BH[8]={3,8,5,12,7,10,4,9};
 for(int i=0;i<n;i++){int x=8+(i%4)*57,y=24+(i/4)*48,s=mode?i==W.slot:i==W.bank,c=s?0:15;
  if(s)grect(x,y,53,44,15);else gbox(x,y,53,44,15);
  if(mode){sprintf(b,"%c%02d",'A'+W.bank,i+1);ft(x+5,y+14,b,FT11B,0,c);
   if((used>>i)&1u||i==W.slot){for(int j=0;j<8;j++)grect(x+6+j*5,y+34-BH[j],3,BH[j],c);}else dash_h(x+5,x+47,y+37,2,s?0:GG);
   if(mode&&i==pend_pat)gbox(x+2,y+2,49,40,c);}   /* следующий (ждёт конца такта) */
  else{sprintf(b,"%c",'A'+i);ft(x+26,y+33,b,FT20B,1,c);}}}
/* Схема алгоритма FM (Appendix A.3). Раскладка задана вручную: {столбец, строка снизу} для C, A, B1, B2.
 * Стрелка = фазовая модуляция; выход несущей помечен X / Y; пунктир = громкость выхода не зависит от огибающей оператора, сплошная = зависит.
 * Петля у оператора с FDBK. */
static const int8_t FMPOS[8][4][2]={
 {{0,0},{0,1},{1,1},{1,2}},{{0,0},{0,1},{1,0},{1,1}},{{0,0},{1,1},{2,0},{1,0}},{{0,0},{0,1},{0,2},{0,3}},
 {{0,0},{0,1},{0,2},{1,2}},{{0,0},{0,1},{1,0},{1,1}},{{0,0},{0,1},{2,0},{2,1}},{{0,0},{0,1},{2,0},{1,0}}};
enum{FBW=28,FBH=16,FCP=40};
static void fm_arrow(int x,int y,int dx,int dy){line(x-dx*3+dy*3,y-dy*3+dx*3,x,y,0);line(x-dx*3-dy*3,y-dy*3-dx*3,x,y,0);}   /* голова стрелки, направление (dx,dy) */
static void fm_dot(int x0,int y0,int x1,int y1){if(x0==x1)for(int y=y0;y<=y1;y+=3)rect(x0,y,1,2,1);else for(int x=x0;x<=x1;x+=3)rect(x,y0,2,1,1);}
static void fmpanel(void){const int al=val(worm_fm_slot[FM_ALGO])&7;const fmalg_t *A=&worm_fm_algo[al];
 static const char *const N[4]={"C","A","B1","B2"};int bx[4],by[4],x0=999,x1=-999,y0=999,y1=-999,occ[4][4],mr=0;memset(occ,0,sizeof occ);
 for(int op=0;op<4;op++)if(FMPOS[al][op][1]>mr)mr=FMPOS[al][op][1];
 const int frp=mr?((83-FBH)/mr>34?34:(83-FBH)/mr):0;   /* шаг строк: 3 ряда шире, 4 ряда теснее */
 for(int op=0;op<4;op++){bx[op]=FMPOS[al][op][0]*FCP;by[op]=(mr-FMPOS[al][op][1])*frp;occ[FMPOS[al][op][0]][FMPOS[al][op][1]]=1;
  if(bx[op]<x0)x0=bx[op];if(bx[op]+FBW+22>x1)x1=bx[op]+FBW+22;if(by[op]-5<y0)y0=by[op]-5;}
 y1=mr*frp+FBH+20;
 const int ox=120-(x0+x1)/2,oy=76-(y0+y1)/2,base=mr*frp+FBH+oy;   /* по центру панели (3..237 x 27..135); base — низ линий выхода */
 for(int op=0;op<4;op++){bx[op]+=ox;by[op]+=oy;rect(bx[op],by[op],FBW,FBH,0);text(bx[op]+FBW/2,by[op]+5,N[op],1,1,0);}
 for(int op=0;op<4;op++)for(int t=0;t<4;t++)if(A->mod[t]>>op&1){   /* модуляция op -> t */
  const int sx=bx[op]+FBW/2,sy=by[op]+FBH,tx=bx[t]+FBW/2,ty=by[t],dr=FMPOS[al][op][1]-FMPOS[al][t][1],dc=FMPOS[al][op][0]-FMPOS[al][t][0];
  if(dc==0){line(sx,sy,sx,ty,0);fm_arrow(sx,ty,0,1);}
  else if(dr==1&&(dc==1||dc==-1)){line(sx,sy,tx,ty,0);fm_arrow(tx,ty,0,1);}
  else{int ex=dc>0?bx[op]:bx[op]+FBW,yy=by[op]+FBH/2;line(ex,yy,tx,yy,0);line(tx,yy,tx,ty,0);fm_arrow(tx,ty,0,1);}}
 for(int op=0;op<4;op++){const unsigned b=1u<<op;const int gx=(A->xd|A->xs)&b?1:(A->yd|A->ys)&b?2:0,dot=(A->xd|A->yd)&b;if(!gx)continue;
  const char *lt=gx==1?"X":"Y";int free_below=1;for(int r=FMPOS[al][op][1]-1;r>=0;r--)if(occ[FMPOS[al][op][0]][r])free_below=0;
  const int cx=bx[op]+FBW/2;
  if(free_below){if(dot)fm_dot(cx,by[op]+FBH,cx,base+4);else line(cx,by[op]+FBH,cx,base+4,0);fm_arrow(cx,base+4,0,1);text(cx,base+12,lt,1,1,0);}
  else{int yy=by[op]+FBH/2,xe=bx[op]+FBW+10;if(dot)fm_dot(bx[op]+FBW,yy,xe,yy);else line(bx[op]+FBW,yy,xe,yy,0);fm_arrow(xe,yy,1,0);text(xe+8,yy-3,lt,1,1,0);}}
 {const int op=A->fb;int x=bx[op]+FBW,y=by[op];line(x,y+4,x+5,y+4,0);line(x+5,y+4,x+5,y-5,0);line(x+5,y-5,x-7,y-5,0);line(x-7,y-5,x-7,y,0);}   /* петля FDBK */
}
static void fmt_mt(char *o,int pct){int ms=worm_mt_ms10(pct,W.bpm),a=ms<0?-ms:ms;char c[16];
 if(a>=1000)sprintf(c,"%s%d MS",ms<0?"-":"+",(a+5)/10);else sprintf(c,"%s%d.%d MS",ms<0?"-":"+",a/10,a%10);strcpy(o,pct?c:"0 MS");}
/* микротайминг как у Elektron: сдвиг в долях шага, сокращённая дробь ("+1/4", "-3/20", "0"); 100% = целый шаг */
static void fmt_frac(char *o,int pct){int a=pct<0?-pct:pct,x=a,y=100;if(!pct){strcpy(o,"0");return;}
 while(y){int t=x%y;x=y;y=t;}   /* НОД */
 if(a==100)sprintf(o,"%c1 STEP",pct<0?'-':'+');else sprintf(o,"%c%d/%d",pct<0?'-':'+',a/x,100/x);}
/* RETRIG (NOTE TRIG + EDIT в REC): удары серии — столбики, высота = velocity удара (наклон R.VEL), ширина = гейт */
static void rtpanel(void){char b[40];step_t q;memset(&q,0,sizeof q);
 q.rtr=(uint8_t)val(P_RTR);q.rtl=(uint8_t)val(P_RTL);q.len=(uint8_t)val(P_NL);int vel=val(P_NV),rv=val(P_RTV);
 uint32_t ss=worm_step_len(),it=ss;int n=worm_retrig_hits(&q,ss,&it);
 static const uint8_t RL[6]={0,1,2,4,8,16};
 uint32_t L=q.rtl?RL[q.rtl>5?5:q.rtl]*ss:worm_len_samples(q.len,ss);if(!q.rtr){n=1;it=ss;}if(L<it)L=it;if(!L)L=1;
 int ve=vel+rv*2;if(ve<1)ve=1;if(ve>127)ve=127;
 const int X0=8,W0=224,YB=112,HM=48;   /* поле: x 8..232, дно y=112, высота столбика до 48 px */
 /* шапка: режим и число ударов / длина серии */
 if(!q.rtr)text(X0,29,"RETRIG OFF",2,0,0);else{sprintf(b,"RETRIG %s",worm_pinfo[P_RTR].list[q.rtr]);text(X0,29,b,2,0,0);}
 sprintf(b,"%d HIT%s",n,n==1?"":"S");text(X0,49,b,1,0,0);
 sprintf(b,"LEN %s",q.rtl?worm_pinfo[P_RTL].list[q.rtl]:"NOTE");text(X0+W0,49,b,1,2,0);
 /* поле: дно, граница конца серии, метки шагов (каждая метка — один шаг секвенсора) */
 line(X0,YB+1,X0+W0,YB+1,0);line(X0+W0,YB-HM,X0+W0,YB,1);
 for(uint32_t t=0;t<=L;t+=ss){int x=X0+(int)((uint64_t)t*W0/L);line(x,YB+2,x,YB+5,0);if(!ss)break;}
 /* удары: шаг между столбиками >= 3.5 px (n<=64), ширина ~55% шага — столбики не слипаются; высота = velocity удара (наклон R.VEL) */
 for(int k=0;k<n;k++){int x=X0+(int)((uint64_t)k*it*W0/L),x2=X0+(int)((uint64_t)(k+1)*it*W0/L),w=(x2-x)*55/100;if(w<2)w=2;if(x+w>X0+W0)w=X0+W0-x;if(w<1)continue;
  int v=n>1?vel+(ve-vel)*k/(n-1):vel;if(v<1)v=1;int h=v*HM/127;if(h<2)h=2;rect(x,YB-h,w,h,1);}
 /* низ: одна строка — VEL слева, COND справа (не пересекаются, рамка экрана не режет) */
 sprintf(b,"VEL %d>%d",vel,n>1?ve:vel);text(X0,124,b,1,0,0);
 sprintf(b,"COND %s",worm_pinfo[P_NCD].list[val(P_NCD)]);text(X0+W0,124,b,1,2,0);}
/* MIDI-дорожка: экран CC-LFO — форма волны линии (2 цикла) с глубиной и живое значение CC */
static float f_mlfo(float t,void *u){(void)u;int l=U.lfo&(NMLANE-1);float p=t*2+val(P_MLANE(l,6))/127.f;return worm_mlane_wave(val(P_MLANE(l,4)),p)*val(P_MLANE(l,2))/127.f;}
static void mlfo_panel(void){char b[32];int l=U.lfo&(NMLANE-1),cc=val(P_MLANE(l,0));pbox();pmid();plot(f_mlfo,0);
 if(cc<0){ft(14,38,"CC OFF",FT11B,0,15);return;}
 sprintf(b,"CC%d  BASE %d",cc,val(P_MLANE(l,1)));ft(14,38,b,FT11B,0,15);
 {int lv=worm_mlane_value(W.mpat,l);if(lv>=0){sprintf(b,"OUT %d",lv);ft(14,121,b,FT11,0,15);grect(70,115,lv*156/127,6,15);}}}
static void mid_panel(void){char b[40],c[16];
 if(!U.tab){int ch=val(P_MCH);
  for(int i=0;i<16;i++){int x=6+(i%8)*28,y=29+(i/8)*28,a=i+1==ch;rect(x,y,26,24,a);sprintf(b,"%d",i+1);text(x+13,y+8,b,1,1,a);}
  worm_fmt(P_MPG,val(P_MPG),c);sprintf(b,"PROGRAM %s",c);text(8,90,b,1,0,0);
  {char m[8],l[8];worm_fmt(P_MBM,val(P_MBM),m);worm_fmt(P_MBL,val(P_MBL),l);sprintf(b,"BANK MSB %s  LSB %s",m,l);text(8,104,b,1,0,0);}
  sprintf(b,"M%d > USB MIDI OUT  %s",W.mpat+1,worm_mtrk_active(W.mpat)?"NOTE ON":"");text(8,120,b,1,0,0);}
 else{static const int I[2]={P_MVL,P_MPN};static const char*N[2]={"VOL CC7","PAN CC10"};
  for(int i=0;i<2;i++){int y=44+i*34,v=val(I[i]);text(10,y,N[i],1,0,0);rect(10,y+12,200,12,0);if(v>=0)rect(10,y+12,v*200/127,12,1);worm_fmt(I[i],v,c);text(216,y+14,c,1,0,0);}
  sprintf(b,"MUTE %s",val(P_MMT)?"ON":"OFF");text(10,114,b,1,0,0);}}
static void mcc_panel(void){char b[16];
 for(int i=0;i<NMLANE;i++){int x=10+i*56,cc=val(P_MLANE(i,0)),lv=worm_mlane_value(W.mpat,i);
  rect(x,34,34,84,0);if(lv>=0)rect(x,34+84-lv*84/127,34,lv*84/127,1);
  if(cc<0)strcpy(b,"OFF");else sprintf(b,"CC%d",cc);text(x+17,124,b,1,1,0);
  if(lv>=0){sprintf(b,"%d",lv);text(x+17,28,b,1,1,0);}}}
/* NOTE TRIG + удержание HOME: обзор микротайминга всех 16 шагов текущей страницы секвенсора */
static int mt_view(void){return U.rec&&U.scr==S_NOTE&&U.mt_home&&(U.hb&(1u<<8));}   /* только если HOME нажат УЖЕ в NOTE TRIG (не при переходе HOME+OP1 из другого меню) */
static void mt_overview(int v0){char b[40];
 text(8,30,"OFFSET, % OF STEP",1,0,0);
 rect(6,80,228,1,1);   /* ноль: ровно в сетку; вверх — позже, вниз — раньше */
 text(0,66,"+",1,0,0);text(0,86,"-",1,0,0);
 for(int j=0;j<16;j++){step_t *s=&PT()->s[v0+j];int x=8+j*14,m=s->mt,a=m<0?-m:m,h=a*28/MT_MAX;if(m&&!h)h=1;   /* столбик: 100% = 28 px */
  if(m)rect(x+2,m>0?80-h:81,8,h,s->on);else rect(x+2,80,8,1,1);   /* выключенный шаг — контур */
  if(m){sprintf(b,"%d",a);text(x+6,m>0?80-h-9:81+h+1,b,1,1,0);}
  b[0]="123456789ABCDEFG"[j];b[1]=0;if(s->on)rect(x+1,122,10,10,1);text(x+6,124,b,1,1,s->on);}}   /* номер шага в странице; включённый — инверсия */   /* значение у столбика; номера шагов — штатная строка клавиш ниже */
/* OSC-панель WAVETABLE: MAIN — «водопад» из кадров (текущий кадр ярко, задние тускнее, передние закрывают задние);
 * USER/LIB — цикл с BEND (исходная форма пунктиром). Формы SIN..NOI — как раньше (plot). */
static void osc_panel(void){
 const int o2=U.tab>=2,w=val(o2?P_OW2:P_OW),wk=worm_wave_kind(w);char b[24];
 if(wk==WK_SHAPE){static const char *const SN[6]={"SIN","TRI","SAW","SQR","PLS","NOI"};pbox();pmid();plot(f_osc,0);if(W.p[P_OA]==ALGO_VA)ft(14,38,SN[w<0?0:w>5?5:w],FT11B,0,15);return;}
 const float pos=mval(o2?P_OP2:P_OP)/127.f;   /* с LFO/ENV: кадр/изгиб двигаются вместе с ручкой */
 if(wk==WK_MAIN){
  const int X0=12,WD=140,SH=60,YB=122,AM=12,NG=13;const float fp=pos*(float)(WT_FRAMES-1);
  const int16_t (*T)[WT_N]=worm_wt_main[w-WAVE_MAIN0];
  /* фоновые кадры 63,60,..,0 (14 штук) от дальнего к ближнему: кривая ближнего закрывает дальние под собой; потом текущий кадр поверх */
  for(int pass=0;pass<2;pass++){
   const int n=pass?1:NG+1;
   for(int i=0;i<n;i++){
    const float f=pass?fp:(i==0?63.f:(float)((NG-i)*5));
    const int f0=(int)f,f1=f0<WT_FRAMES-1?f0+1:f0;const float mf=f-(float)f0;
    const int xo=X0+(int)(f*SH/63.f*.9f),yb=YB-(int)(f*SH/63.f+.5f);int py=0;
    for(int x=0;x<=WD;x++){
     const float xx=(float)x/(float)WD*255.f;const int k=(int)xx;const float fr=xx-(float)k;
     const float a=(float)T[f0][k]*(1.f-fr)+(float)T[f0][(k+1)&255]*fr,c=(float)T[f1][k]*(1.f-fr)+(float)T[f1][(k+1)&255]*fr;
     const float y=(a+(c-a)*mf)*(1.f/32768.f);const int yy=yb-(int)(y*AM+(y>0.f?.5f:-.5f));
     const int fill=pass?4:6;   /* закрыть то, что за этой кривой (текущий кадр чистит себе дорожку чуть уже) */
     for(int j=1;j<=fill;j++){const int yy2=yy+j;if(yy2>yb+1)break;if((unsigned)(xo+x)<LCD_W&&(unsigned)yy2<LCD_H)F[yy2*LCD_W+xo+x]=0;}
     if(x){if(pass){gline(xo+x-1,py,xo+x,yy,15);gline(xo+x-1,py-1,xo+x,yy-1,11);}
      else gline(xo+x-1,py,xo+x,yy,3+(int)((1.f-f/63.f)*6.f));}
     py=yy;}}}
  { const int yb=YB-(int)(fp*SH/63.f+.5f),xo=X0+(int)(fp*SH/63.f*.9f);   /* метка текущего кадра: стрелка слева от базовой линии */
    line(xo-9,yb,xo-3,yb,0);px(xo-4,yb-1,1);px(xo-4,yb+1,1);px(xo-5,yb-2,1);px(xo-5,yb+2,1);}
  sprintf(b,"%s",worm_wave_label(w));ft(8,36,b,FT11B,0,15);
  sprintf(b,"FRAME %d/%d",(int)(fp+.5f)+1,WT_FRAMES);ft(232,36,b,FT11,2,15);
  return;}
 /* USER / LIB: один цикл, BEND */
 const int AMP=40;int py=0,pb=0;
 pbox();pmid();
 for(int i=0;i<=224;i++){float ph=i/224.f*2.f;ph-=floorf(ph);if(i==224)ph=.999f;
  const float *cyc=worm_wave_cycle(w);float y0=cyc?tab_at(cyc,ph):0.f,y1=wave_at(w,pos,ph);int a0=PMID-(int)(y0*AMP),a1=PMID-(int)(y1*AMP);   /* WAVE из пресета/лока может быть > WAVE_MAX: cycle=NULL */
  if(pos>.004f&&i&&(i&7)<4)gline(PX0+i-1,pb,PX0+i,a0,5);if(i){tline(PX0+i-1.f,(float)py,(float)PX0+i,(float)a1,2.f,15);}py=a1;pb=a0;}   /* исходная форма — пунктиром */
 sprintf(b,"%s",worm_wave_label(w));ft(14,38,b,FT11B,0,15);
 sprintf(b,"BEND %d%%",(int)(pos*100.f+.5f));ft(226,38,b,FT11,2,15);
}
static void drpanel(void){const int al=W.p[P_OA],m=val(P_OW);char b[24];   /* экран FM-DRUM / MD: движок, модель, кривая спада */
 pbox();ft(14,38,al==ALGO_FD?"FM-DRUM":"MD DRUMS",FT11B,0,15);ft(226,40,worm_drum_mname(al,m),FT14B,2,15);
 {float T=worm_drum_decay(al,W.p);int ms=(int)(T*1000.f+.5f);float xs[113],ys[113];const float yb=PY0+PH-8.f;
  for(int i=0;i<=112;i++){float t=i/112.f;xs[i]=PX0+1.f+t*(PW-3);ys[i]=yb-expf(-6.9078f*(t*1.5f)/T)*70.f;}
  for(int i=0;i<112;i+=2)tline(xs[i],ys[i]+3.f,xs[i],yb,1.f,4);   /* штриховка под кривой */
  tpoly(xs,ys,113,2.f,15);
  if(ms>=1000)sprintf(b,"DECAY %d.%dS",ms/1000,ms/100%10);else sprintf(b,"DECAY %dMS",ms);ft(14,52,b,FT11,0,GG);}}
/* огибающая ADSR со штриховкой и ручками-квадратами (как в примерах) */
static void adsr_draw(int a,int d,int s,int r){const float top=PY0+8.f,bot=PY0+PH-6.f,x0=PX0;
 const float x1=x0+10.f+a*.42f,x2=x1+d*.48f,yy=bot-(bot-top)*s/127.f,x3=x2+36.f,x4=x3+r*.48f;
 pbox();
 for(int xx=(int)x0+8;xx<(int)x4;xx+=4){float yc=xx<=x1?bot-(bot-top)*(xx-x0-6.f)/(x1-x0-6.f>1.f?x1-x0-6.f:1.f):xx<=x2?top+(yy-top)*(xx-x1)/(x2-x1>1.f?x2-x1:1.f):xx<=x3?yy:yy+(bot-yy)*(xx-x3)/(x4-x3>1.f?x4-x3:1.f);
  if(yc<bot)grect(xx,(int)(yc+1.f),1,(int)(bot-yc),GG);}
 const float xs[5]={x0+6.f,x1,x2,x3,x4},ys[5]={bot,top,yy,yy,bot};tpoly(xs,ys,5,2.f,15);
 for(int k=1;k<4;k++){grect((int)xs[k]-3,(int)ys[k]-3,7,7,15);dash_v((int)xs[k],(int)ys[k]+5,PY0+PH-2,2,15);}}
/* VU экрана AMP: уровень в дБ (-54..+3) -> доля высоты 0..1; логарифм даёт «музыкальную» шкалу */
static float vu_hf(float a){if(!(a>0.f))return 0.f;float db=8.6858896f*logf(a);if(db<-54.f)db=-54.f;if(db>3.f)db=3.f;return (db+54.f)*(1.f/57.f);}
/* AMP: передаточная кривая перегруза (с D/WET) слева, выход L/R (VOL + PAN) справа */
static void amp_panel(void){char b[24],c[12];const int ds=val(P_ADS);const float g=1.f+val(P_ADR)/127.f*(ds==1?3:ds==2?10:30),w=val(P_ADW)/127.f;
 const int bx=PX0,by=PY0,bw=118,bh=PH;gbox(bx,by,bw,bh,15);dash_h(bx+1,bx+bw-2,by+bh/2,3,GG);dash_v(bx+bw/2,by+1,by+bh-2,3,GG);
 tline(bx+2.f,by+bh-3.f,bx+bw-3.f,by+2.f,1.f,GG);   /* без обработки: прямая */
 {float xs[57],ys[57];for(int i=0;i<=56;i++){float x=i/28.f-1.f,y=ds?tanhf(x*g):x;y=x*(1.f-w)+y*w;xs[i]=bx+2.f+(i/56.f)*(bw-5);ys[i]=by+bh/2.f-y*(bh/2.f-4.f);}tpoly(xs,ys,57,2.f,15);}
 worm_fmt(P_ADS,ds,c);sprintf(b,"DIST %s",c);ft(bx+5,by+13,b,FT11B,0,15);
 worm_fmt(P_ADW,val(P_ADW),c);sprintf(b,"D/W %s",c);ft(bx+5,by+bh-5,b,FT11,0,GG);
 /* выход: живой VU после amp (VOL/PAN, включая модуляцию), L/R; планка пика держится и плавно опускается */
 const int ox=bx+bw+8,ow=PX0+PW-ox,top=by+22,hh=bh-38,ih=hh-4,iy=top+2;gbox(ox,by,ow,bh,15);ft(ox+ow/2,by+13,"OUTPUT",FT11B,1,15);
 const int vt=(W.pat>=0&&W.pat<NTRK)?W.pat:0;
 for(int k=0;k<2;k++){const int x=ox+20+k*38;gbox(x,top,22,hh,GG);grect(x+2,iy,18,ih,2);
  float hf=vu_hf(worm_synth_vu(vt,k))*ih;int h=(int)hf;if(h>ih)h=ih;
  for(int j=0;j<h;j++)grect(x+2,iy+ih-1-j,18,1,15);
  if(h<ih){const float fr=hf-h;if(fr>.03f){const int a=(int)(fr*15.f+.5f);for(int i=0;i<18;i++)bpx(x+2+i,iy+ih-1-h,a,15);}}   /* дробная кромка: ход без ступенек */
  float pf=vu_hf(worm_synth_vu_hold(vt,k))*ih;int p=(int)pf;if(p>ih)p=ih;
  if(p>h+1){grect(x+2,iy+ih-p,18,p-h,6);grect(x+2,iy+ih-p,18,1,15);}   /* след и яркая планка удержанного пика */
  ft(x+11,by+bh-4,k?"R":"L",FT11,1,15);}
 for(int q=0;q<=4;q++)grect(ox+48,top+q*(hh-1)/4,6,1,GG);}
/* AMP SEND: схема прохождения сигнала дорожки в три посыла, толщина линии = уровень */
static void send_panel(void){char b[12];static const int I[3]={P_SDL,P_SRV,P_SCH};static const char *N[3]={"DLY","REV","CHO"};static const int ys[3]={26,56,86};
 grect(8,58,44,26,15);if(W.mid)sprintf(b,"M%d",W.mpat+1);else sprintf(b,"T%d",U.chan+1);ft(30,75,b,FT12B,1,0);
 for(int i=0;i<3;i++){int y=ys[i],bv=val(I[i]),l=bv+(int)(mod_of(I[i])*127.f+.5f);if(l<0)l=0;if(l>127)l=127;const float lw=1.f+l/127.f*5.f;
  tline(52.f,71.f,90.f,71.f,lw,15);tline(90.f,71.f,90.f,y+12.f,lw,15);tline(90.f,y+12.f,146.f,y+12.f,lw,15);
  for(int k=0;k<6;k++)grect(146+k,y+12-(5-k),1,2*(5-k)+1,15);   /* стрелка */
  gbox(152,y,80,24,15);ft(158,y+11,N[i],FT11B,0,15);gbox(158,y+15,52,5,GG);if(l)grect(158,y+15,l*52/127,5,15);if(l!=bv)grect(158+bv*52/127,y+14,1,7,GG);
  sprintf(b,"%d",bv);ft(228,y+19,b,FT11B,2,15);}
 ft(70,102,"SEND",FT11,1,GG);}
/* TRANSIENT: удар до (серая заливка) и после шейпера (белая линия); модель та же, что в синте (быстрая/медленная огибающие) */
static void trn_panel(void){char b[24];const float tr=val(P_TRN)/127.f,yb=PY0+PH-8.f,sc=28.f;pbox();grect(PX0+1,(int)yb+1,PW-2,1,GG);
 float tf=0.f,ts=0.f,gs=1.f,xs[113],ys[113];const float up=1.6f*tr,dn=.4f*tr;
 for(int i=0;i<=112;i++){float yv=0.f;for(int q=0;q<8;q++){float t=(i*8+q)*.0003f,e=(1.f-expf(-t/.0015f))*expf(-t/.06f);   /* 1 подшаг = 16 сэмплов */
   tf+=(e-tf)*.215f;ts+=(e-ts)*.0119f;float d=(tf-ts)/(ts+2e-4f);if(d>1.f)d=1.f;if(d<-1.f)d=-1.f;gs+=((d>0.f?1.f+up*d:1.f+dn*d)-gs)*.52f;yv=e*(tr>0.f?gs:1.f);
   if(q==7){int h=(int)(e*sc+.5f);if(h>0)grect(PX0+1+i*2,(int)yb-h+1,2,h,5);}}
  xs[i]=PX0+1.f+i*2.f;ys[i]=yb-yv*sc;if(ys[i]<PY0+2.f)ys[i]=PY0+2.f;}
 tpoly(xs,ys,113,2.f,15);
 if(tr<=0.f){ft(14,40,"OFF",FT14B,0,15);ft(14,54,"SHAPER BYPASSED",FT11,0,GG);}
 else{sprintf(b,"ATTACK +%d%%",(int)(160.f*tr+.5f));ft(14,40,b,FT11B,0,15);sprintf(b,"SUSTAIN -%d%%",(int)(40.f*tr+.5f));ft(14,54,b,FT11,0,GG);}
 grect(170,33,10,6,5);ft(184,40,"IN",FT11,0,GG);grect(170,49,10,2,15);ft(184,54,"OUT",FT11,0,15);
 ft(226,yb-4,"DRY ONLY",FT11,2,GG);}
/* MICROTIMING: шкала сдвига, крупная дробь шага, мс; ниже — лента времени: серая засечка = сетка, белый столбик = где реально звучит шаг */
static void mt_panel(int v0){char b[24],c[24];int mi=U.mt_i<0?0:U.mt_i,m=PT()->s[mi].mt;
 pbox();grect(PX0,PY0,PW,13,15);ft(120,PY0+10,"MICRO TIMING",FT11B,1,0);
 for(int t=-100;t<=100;t+=5){int x=120+t,L=t%100==0?16:t%50==0?13:t%10==0?9:4;grect(x,58-L,1,L,15);}
 grect(20,58,201,1,15);ft(20,72,"-1",FT11,1,15);ft(120,72,"0",FT11,1,15);ft(220,72,"+1",FT11,1,15);
 for(int k=0;k<5;k++)grect(120+m-4+k,61+k,9-2*k,1,15);   /* маркер */
 fmt_frac(b,m);ft(120,98,b,FT20B,1,15);
 fmt_mt(c,m);sprintf(b,"STEP %d",mi+1);ft(16,122,b,FT11B,0,15);sprintf(b,"%s @ %d BPM",c,(int)(W.bpm+.5f));ft(224,122,b,FT11,2,15);
 /* лента: 16 шагов страницы */
 const int y0=140,yb=196;ft(8,y0+6,"TIMELINE",FT11,0,GG);grect(8,yb,224,1,GG);
 for(int q=0;q<16;q++){step_t *t2=&PT()->s[v0+q];const int gx=8+q*14+7;grect(gx,yb-4,1,9,q%4?GG:15);
  if(t2->on){int sx=gx+t2->mt*14/100,h=8+t2->vel*30/127;grect(sx-1,yb-h,3,h,15);}
  if(v0+q==mi){grect(gx-6,yb+7,13,2,15);}
  if(!(q&3)){sprintf(b,"%d",v0+q+1);ft(gx,yb+20,b,FT11,1,GG);}}
 foot_l="OCT- EARLIER";foot_r="LATER OCT+";}
/* TRACKS: 6 звуковых + 4 MIDI дорожки — движок, мини-секвенция страницы с бегунком, уровень, MUTE/активность */
static void vox_panel(void){char b[16];
 for(int r=0;r<NTRK+NMTRK;r++){const int mid=r>=NTRK,i=mid?r-NTRK:r,y=22+r*20,s=mid?(W.mid&&i==W.mpat):(!W.mid&&i==U.chan),c=s?0:15;
  if(s)grect(4,y,232,18,15);else gbox(4,y,232,18,4);
  sprintf(b,"%c%d",mid?'M':'T',i+1);ft(9,y+13,b,FT11B,0,c);
  const pattern_t *pt=mid?&W.mpats[i]:&W.pats[i];int ph=-1,pg=0;
  if(mid){sprintf(b,"CH%d",(i==W.mpat&&W.mid?W.p[P_MCH]:W.mt[i].p[worm_mpos(P_MCH)]));ft(29,y+13,b,FT11,0,c);}
  else{int al=W.tr[i].p[P_OA];strcpy(b,(al>=0&&al<8)?L_ALGO[al]:"?");ft(29,y+13,b,FT11,0,c);if(W.run&&W.trk_step[i]>=0){ph=W.trk_step[i];pg=ph/16;}}
  for(int k=0;k<16;k++){int st=pg*16+k,x=58+k*6;if(st>=NSTEP)break;if(st==ph)grect(x,y+4,5,10,c);else if(pt->s[st].on)grect(x,y+6,5,6,s?0:11);else grect(x+2,y+8,1,2,s?3:GG);}
  if(!mid){int lv=W.p[P_C0L+i];gbox(160,y+6,40,6,s?0:GG);grect(160,y+6,lv*40/127,6,c);}
  int mu=mid?worm_mtrk_muted(i):worm_trk_muted(i),on=mid?worm_mtrk_active(i)>0:worm_synth_active_trk(i)>0;
  if(mu){gbox(206,y+3,26,12,c);ft(219,y+12,"M",FT11B,1,c);}else if(on)gdisc(219.f,y+9.f,3.5f,c);else gring(219.f,y+9.f,3.f,1.f,s?0:GG);}}
/* ARP: 8 шагов — высота столбика = нота аккорда в порядке режима; текущий шаг — белый */
static void arp_bars(void){const int md=W.p[P_ARM],oc=W.p[P_ARO]<1?1:W.p[P_ARO],nn=4*oc,cur=W.run&&W.cur>=0?W.cur%8:-1;
 for(int k=0;k<8;k++){int ix;if(md==1)ix=k%nn;else if(md==2)ix=nn-1-k%nn;else if(md==3){int per=2*nn-2>0?2*nn-2:1,q=k%per;ix=q<nn?q:per-q;}else{unsigned h=(unsigned)k*2654435761u;ix=(int)((h>>13)%(unsigned)nn);}
  int h=16+ix*56/(nn>1?nn-1:1),x=14+k*27;if(!md){gbox(x,110-24,22,24,GG);continue;}if(k==cur)grect(x,110-h,22,h,15);else gbox(x,110-h,22,h,15);}}
/* EUCLID: шаги по кругу, удары — крупные точки, многоугольник по ударам */
static void eucl_panel(void){char b[16];const int hits=W.p[P_EUH],off=W.p[P_EUO],lim=W.p[P_EUL]<1?1:W.p[P_EUL],mute=W.p[P_EUM];const float cx=120.f,cy=74.f,r=44.f;
 gring(cx,cy,r,1.f,GG);float px0=0,py0=0,fx=0,fy=0;int first=1;const int cs=W.run&&W.cur>=0?W.cur%lim:-1;
 for(int i=0;i<lim;i++){float a=-1.5708f+i*6.2832f/lim,x=cx+r*cosf(a),y=cy+r*sinf(a);if(worm_euclid_gate(hits,off,lim,mute,i)||(mute&&worm_euclid_gate(hits,off,lim,0,i))){if(!first)tline(px0,py0,x,y,1.f,15);else{fx=x;fy=y;first=0;}px0=x;py0=y;}}
 if(!first&&hits>1)tline(px0,py0,fx,fy,1.f,15);
 for(int i=0;i<lim;i++){float a=-1.5708f+i*6.2832f/lim,x=cx+r*cosf(a),y=cy+r*sinf(a);int g=worm_euclid_gate(hits,off,lim,0,i);
  if(g){gdisc(x,y,5.f,mute?GG:15);}else{gdisc(x,y,3.5f,0);gring(x,y,3.f,1.f,15);}if(i==cs)gring(x,y,8.f,1.f,15);}
 sprintf(b,"%d/%d",hits,lim);ft((int)cx,(int)cy+5,b,FT14B,1,15);if(mute)ft((int)cx,(int)cy+19,"MUTED",FT11,1,GG);}
/* GRID SIZE: полиметр — у каждой дорожки своя длина (ячейки в общем масштабе), триггеры, бегунок; справа длина и скорость */
static void gridsz_panel(void){char b[16];int mx=16;for(int q=0;q<NTRK;q++){int g=W.tr[q].len;if(g>mx)mx=g;}
 const int X0=26,XW=150;
 for(int t=0;t<NTRK;t++){const int y=24+t*17,cur=!W.mid&&t==U.chan;int gl=W.tr[t].len;if(gl<1)gl=1;if(gl>NSTEP)gl=NSTEP;
  if(cur)grect(4,y,18,14,15);sprintf(b,"T%d",t+1);ft(13,y+11,b,FT11B,1,cur?0:15);
  const float cw=(float)XW/mx;const int ph=W.run?W.trk_step[t]:-1;
  for(int k=0;k<gl;k++){int x=X0+(int)(k*cw),w=(int)((k+1)*cw)-(int)(k*cw)-(cw>=3.f?1:0);if(w<1)w=1;
   if(k==ph)grect(x,y,w,14,15);else if(W.pats[t].s[k].on)grect(x,y+3,w,8,cur?13:9);else grect(x,y+12,w,2,cur?GG:4);}
  if(cw<3.f)for(int k=16;k<gl;k+=16)grect(X0+(int)(k*cw),y,1,14,GG);
  sprintf(b,"%d",gl);ft(205,y+11,b,FT11B,2,15);ft(232,y+11,L_SPD[(W.tr[t].spd<0||W.tr[t].spd>2)?1:W.tr[t].spd],FT11,2,GG);}
 if(pend_pat>=0){sprintf(b,"NEXT %c%02d",'A'+W.bank,pend_pat+1);ft(120,132,b,FT11,1,GG);}}
/* строки списка (настройки): выбранная — белая полоса, отметка применённого справа */
static void rows(const char *const *L,int n,int y0,int cur,int on,const char *onl){for(int i=0;i<n;i++){int y=y0+i*16,a=i==cur,c=a?0:15;if(a)grect(8,y,224,15,15);ft(14,y+11,L[i],FT11,0,c);if(i==on)ft(228,y+11,onl,FT11B,2,c);}}
static void gl_(int y,const char *s){ft(8,y,s,FT11,0,GG);}
static float f_port(float t,void *u);
static void panel(void){char b[40];step_t *st;int v0=vp()*16;
 if(mt_view()){mt_overview(v0);return;}
 switch(U.scr){
 case S_NOTE:if(W.mid&&U.tab){pbox();sprintf(b,"QUANT %s",worm_pinfo[P_MQZ].list[val(P_MQZ)]);ft(14,44,b,FT11B,0,15);sprintf(b,"CHORD %s",worm_pinfo[P_MCD].list[val(P_MCD)]);ft(14,62,b,FT11,0,15);
   sprintf(b,"MUTE %s",worm_pinfo[P_MMT].list[val(P_MMT)]);ft(14,80,b,FT11,0,15);}
  else if(U.tab==2){sprintf(b,"SCALE %s  ROOT %s",L_SCALE[W.p[P_GSC]],L_NOTE[W.p[P_GRT]]);ft(8,36,b,FT11B,0,15);
   sprintf(b,"REC QUANT %s",worm_pinfo[P_RS0].list[val(P_RS0)]);ft(8,50,b,FT11,0,GG);kbd2(14,60,15,50,kb_scale);}
  else if(U.tab){pbox();plot(f_port,0);ft(14,38,"PORTAMENTO",FT11B,0,15);}
  else if(U.tc)rtpanel();
  else{worm_fmt(P_NR,val(P_NR),b);ft(8,66,b,FT36B,0,15);
   step_t *h=hold_step();if(h)sprintf(b,"STEP %02d",U.sel+1);else strcpy(b,"NEW STEPS");ft(10,88,b,FT11,0,GG);
   kbd2(104,30,9,56,kb_root);dash_h(8,232,108,2,GG);}break;
 case S_OSC:if(worm_drum_algo(W.p[P_OA]))drpanel();else if(W.p[P_OA]==ALGO_FM)fmpanel();else osc_panel();break;
 case S_LFO:if(W.mid)mlfo_panel();else{pbox();pmid();plot(f_lfo,0);}break;
 case S_MID:mid_panel();break;case S_MCC:mcc_panel();break;
 case S_FLT:if(U.tab<2){pbox();pmid();{int id=U.tab?P_F2C:P_F1C,c=val(id),l=c+(int)(mod_of(id)*127.f+.5f);if(l<0)l=0;if(l>127)l=127;dash_v(PX0+1+c*(PW-3)/127,PY0+1,PY0+PH-2,3,GG);if(l!=c)grect(PX0+1+l*(PW-3)/127,PY0+1,1,PH-2,11);}plot(f_flt,0);}
  else{int bs=P_E0A+(U.tab-1)*4;adsr_draw(val(bs),val(bs+1),val(bs+2),val(bs+3));}break;
 case S_AMP:if(U.tab==2)trn_panel();else if(U.tab)send_panel();else amp_panel();break;
 case S_ENV:{int e=envk(),bs=P_E0A+e*4;adsr_draw(val(bs),val(bs+1),val(bs+2),val(bs+3));
  if(e==4&&worm_synth_active_trk(W.pat)>0){int yl=PY0+PH-6-(int)((PH-14)*worm_synth_env4());dash_h(PX0-2,PX0+PW+1,yl,3,GG);grect(3,yl-2,4,5,15);}   /* E4: живой уровень огибающей */
  break;}
 case S_FX:if(U.tab==0){float f=val(P_XFB)/127.f*.95f,h=90;for(int i=0;i<8;i++){if(h>=1.f)grect(20+i*26,124-(int)h,12,(int)h,15);h*=f;}}
  else if(U.tab==1){int dc=val(P_RDC);for(int i=0;i<60;i++){float k=powf(1.f-i/60.f,1.f+(100-dc)/60.f)*88.f*(.5f+.5f*fabsf(sinf(i*7.3f)));if(k>=1.f)grect(8+(int)(i*3.7f),124-(int)k,2,(int)k,15);}}
  else{int z=0,o=1;pbox();plot2(f_chr,&o,1.f,GG);plot2(f_chr,&z,2.f,15);}break;
 case S_SPG:{int pg=W.p[P_GPG];for(int i=0;i<8;i++){int x=6+i*28,a=i==vp();if(a)grect(x,21,26,12,15);else gbox(x,21,26,12,i<pg?15:4);sprintf(b,"%d",i+1);ft(x+13,31,b,FT11,1,a?0:i<pg?15:4);if(W.run&&W.cur>=0&&W.cur/16==i)grect(x,34,26,2,15);   /* черта под играющей страницей */}
  for(int j=0;j<16;j++){int x=6+(j%8)*28,y=38+(j/8)*30,k=v0+j;step_t *s=&PT()->s[k];int c=s->on?0:15;if(s->on)grect(x,y,26,26,15);else gbox(x,y,26,26,15);sprintf(b,"%02d",j+1);ft(x+13,y+12,b,FT11,1,c);
   if(k==U.sel)grect(x+11,y+17,4,4,c);if(s->nl)grect(x+20,y+20,4,4,c);if(W.run&&W.cur==k)grect(x+2,y+23,22,2,c);}
  if((st=sel())){sprintf(b,"STEP %02d  ",U.sel+1);worm_fmt(P_NR,st->note,b+strlen(b));ft(8,112,b,FT11B,0,15);sprintf(b,"COND %s  P.GLUE %s",L_COND[st->cond],st->nl?"ON":"OFF");ft(8,126,b,FT11,0,GG);}
  else ft(8,112,"HOLD A STEP: P-LOCK",FT11,0,GG);break;}
 case S_GRID:dash_h(7,233,90,2,GG);for(int j=0;j<16;j++){step_t *s=&PT()->s[v0+j];int x=8+j*14;if(v0+j==U.sel)grect(x-1,26,14,2,15);if(W.run&&W.cur==v0+j)grect(x-1,29,14,2,15);   /* бегунок шага: белая полоса 2px (серая 1px на ЖК не читалась) */
   if(s->on){int n=s->note<36?36:s->note>84?84:s->note,vv=s->vel*3/10;grect(x,85-(n-36)*11/10,12,4,15);grect(x+3,128-vv,6,vv,15);}else grect(x+5,89,2,2,GG);}break;
 case S_PLAY:{int len=W.p[P_GLN],n=len<16?len:16;sprintf(b,"%s  LEN %d",L_DIR[W.p[P_GDR]],len);ft(10,40,b,FT12B,0,15);
  int cur=W.run&&W.cur>=0?W.cur%16:-1;for(int i=0;i<16;i++){int x=10+i*13;if(i>=n){grect(x+4,61,3,1,4);continue;}if(i==cur)grect(x,56,11,11,15);else gbox(x,56,11,11,15);}
  {char c2[8];worm_fmt(P_GSW,W.p[P_GSW],c2);sprintf(b,"SPEED %s   SWING %s",L_SPD[(W.p[P_GSX]<0||W.p[P_GSX]>2)?1:W.p[P_GSX]],c2);ft(10,90,b,FT11,0,GG);}break;}
 case S_MT:mt_panel(v0);break;
 case S_SCL:sprintf(b,"SCALE %s  ROOT %s",L_SCALE[W.p[P_GSC]],L_NOTE[W.p[P_GRT]]);ft(8,40,b,FT12B,0,15);kbd2(14,54,15,60,kb_scale);break;
 case S_SET:foot_l="SELECT KNOB";foot_r="OCT+ APPLY";
  if(U.tab==2){static const char *L[2]={"MUTED WHEN USB","ALWAYS ON"};ft(8,36,"FM-1 SPEAKER/PHONES",FT11,0,15);gl_(48,"(SELECT KNOB)");
   int cf=U.confirm==9,cur=cf?U.pending_usb:W.usb_local;rows(L,2,58,cur,W.usb_local,"ON");
   if(cf)foot_l="OCT- CANCEL";else{gl_(108,"MUTED: OFF WHILE A");gl_(120,"COMPUTER IS CONNECTED");gl_(132,"USB AUDIO UNAFFECTED");}}
  else if(!U.tab){static const char *O[4]={"MASTER   24BIT 48K","TRK 1-3  16BIT 44K","TRK 4-6  16BIT 44K","FX       16BIT 44K"};gl_(36,"OUTPUT (SELECT KNOB)");int cf=U.confirm==3,cur=cf?U.pending_usb:W.usb_out;
   rows(O,4,44,cur,W.usb_out,"ON");if(cf)foot_l="OCT- CANCEL";else{gl_(122,"USB AUDIO: ONE MODE");gl_(134,"AT A TIME");}}
  else if(U.tab==3){static const char *M[2]={"MASS STORAGE","AUDIO + MIDI"};gl_(36,"USB MODE (SELECT KNOB)");
   int cf=U.confirm==5,cur=cf?U.pending_usb:W.usb_mode;rows(M,2,48,cur,W.usb_mode,"ON");
   if(cf)foot_l="OCT- CANCEL";else if(W.usb_mode==0){ft(8,104,"DISK: NO AUDIO / MIDI",FT11,0,15);gl_(116,"EJECT, THEN SELECT AUDIO");}
   else{ft(8,104,"AUDIO + USB MIDI",FT11,0,15);gl_(116,"ONE USB MODE AT A TIME");}}
  else if(U.tab==5){static const char *D[2]={"ON","OFF"};gl_(36,"PAGE DUP (SELECT KNOB)");
   int cf=U.confirm==8,cur=cf?U.pending_usb:W.pg_nodup;rows(D,2,48,cur,W.pg_nodup,"SET");
   if(cf)foot_l="OCT- CANCEL";else{gl_(104,"ON:  COPY SEQUENCE TO");gl_(116,"     NEW PAGES");gl_(128,"OFF: NEW PAGES EMPTY");}}
  else if(U.tab==4){static const char *C[4]={"DG1","DG2","MD","MM"};gl_(36,"COLOR SCHEME (SELECT KNOB)");
   int cf=U.confirm==7,cur=W.theme,saved=cf?col_old:W.theme;rows(C,4,44,cur,saved,"ON");
   if(cf)foot_l="OCT- CANCEL";else gl_(122,"PREVIEW NOW, OCT+ KEEPS");}
  else if(U.tab==6){static const char *I[2]={"SELECTED TRACK","BY CHANNEL"};gl_(36,"MIDI IN (SELECT)");
   int cf=U.confirm==10,cur=cf?U.pending_usb:W.midi_in_ch;rows(I,2,48,cur,W.midi_in_ch,"ON");
   if(cf)foot_l="OCT- CANCEL";else gl_(104,W.midi_in_ch?"T1-6 = CH1-6  M1-4 OUT":"PLAYS SOUND TRACK");}
  else if(U.tab==7){gl_(36,"MIDI IN ROUTE (K4 = CH)");
   for(int t=0;t<6;t++){int y=54+t*16,v=U.confirm==11?route_pend[t]:worm_midi_in_map[t],sel=U.confirm==11&&t==route_row;
    if(sel)grect(6,y-9,228,13,15);
    sprintf(b,"T%d",t+1);ft(12,y,b,FT11B,0,sel?0:15);
    sprintf(b,v?"CH %d":"OFF",v);ft(228,y,b,FT11B,2,sel?0:15);}
   if(U.confirm==11)foot_l="OCT- CANCEL";else{gl_(150,"WHITE KEY = TRACK");foot_l="K4 = CHANNEL";}}
  else if(U.tab==8){static const char *G[2]={"ENGLISH","RUSSIAN"};gl_(36,"LANGUAGE (SELECT KNOB)");
    int cf=U.confirm==12,cur=cf?U.pending_usb:worm_lang_ru;rows(G,2,48,cur,worm_lang_ru,"ON");
    if(cf)foot_l="OCT- CANCEL";else{gl_(104,"DEFAULT: ENGLISH");}}
  else if(U.tab==9){static const char *Y[2]={"OFF","ON"};gl_(36,"MIDI SYNC (SELECT KNOB)");
    int cf=U.confirm==13,cur=cf?U.pending_usb:W.sync;rows(Y,2,54,cur,W.sync,"ON");
    if(cf)foot_l="OCT- CANCEL";
    else if(!W.sync)gl_(104,"USB CLOCK + START/STOP");
    else if(worm_sync_state()==2)gl_(104,"FOLLOWING USB CLOCK");
    else gl_(104,"SENDING USB CLOCK");}
  else{static const char *H[2]={"COMPUTER (DEVICE)","EXTERNAL (HOST)"};gl_(36,"USB MIDI MODE (SELECT KNOB)");
   int cf=U.confirm==4,cur=cf?U.pending_usb:W.usb_host;rows(H,2,44,cur,W.usb_host,"ON");
   if(cf)foot_l="OCT- CANCEL";
   else if(W.usb_host){const char *st2=worm_usbh==2?"CONNECTED":worm_usbh==1?"LOOKING FOR DEVICE":"STARTING";ft(8,94,st2,FT11B,0,15);{static const char *M[7]={"-","HOST ON","DEV GONE","MIDI FOUND","NOT MIDI DEV","LOW-SPEED DEV","LOST"};sprintf(b,"LAST: %s",M[worm_usbh_msg%7]);gl_(106,b);sprintf(b,"S%d LEN%d CLS%d",(int)(worm_usbh_dbg&255u),(int)((worm_usbh_dbg>>8)&0xFFFFu),(int)(worm_usbh_dbg>>24));gl_(118,b);sprintf(b,"RX P%u E%u N%u L%u D%02X T%u",worm_usbh_rx&0xFFFFu,worm_usbh_rx>>16,worm_in_n,worm_usbh_line&1u,(worm_usbh_line>>8)&255u,(worm_usbh_line>>16)&255u);gl_(130,b);sprintf(b,"TX M%u C%02X K%u S%u D%u R%u",worm_usbh_txd&255u,(worm_usbh_txd>>8)&255u,worm_usbh_txd>>16,worm_out_n,worm_out_drop,worm_out_room);gl_(142,b);}}
   else{ft(8,94,"ABLETON / PC / MAC",FT11,0,15);gl_(106,"+ USB AUDIO");}
   if(!cf)foot_r="OCT+ PANIC";}break;
 case S_MET:{static const char *const L[6]={"CPU","XRUN","MAX","UND","MISS","LIM"};int q[6]={worm_cpu_pct,worm_xruns,worm_max_us,worm_uac_und,worm_uac_miss,worm_lim_db};
   for(int i=0;i<6;i++){int v=q[i];if(v<0)v=0;if(v>99999)v=99999;int x=8+(i%3)*76,y=34+(i/3)*13;ft(x,y,L[i],FT11,0,GG);sprintf(b,"%d%s",v,i==0?"%":i==2?"us":i==5?"dB":"");ft(x+70,y,b,FT11B,2,(i==2&&v>4000)||(i==4&&v)?15:11);}
   {static const char *const L2[3]={"OVR","LATE","STALL"};   /* USB-кольцо: переполнение / поздний блок / хост перестал читать; > 0 = потеря кадров (один ряд: ниже крупный BPM) */
    for(int i=0;i<3;i++){int v=worm_uac_x[i];if(v<0)v=0;if(v>99999)v=99999;int x=8+i*76,y=60;ft(x,y,L2[i],FT11,0,GG);sprintf(b,"%d",v);ft(x+70,y,b,FT11B,2,v?15:11);}}
   sprintf(b,"%d.%d",(int)W.bpm,(int)(W.bpm*10)%10);ft(120,104,b,FT44B,1,15);
   {int bi=worm_beat_idx();for(int i=0;i<4;i++){int x=96+i*13;if(W.run&&bi==i)grect(x,114,9,9,15);else gbox(x,114,9,9,GG);}}
   ft(120,136,"BPM",FT12B,1,GG);}break;
 case S_VOX:vox_panel();break;
 case S_ARP:if(W.mid){sprintf(b,"M%d  MODE %s  OCT %d",W.mpat+1,L_ARP[W.p[P_MAM]],W.p[P_MAO]);ft(8,40,b,FT11B,0,15);gl_(58,"HOLD CHORD: ARP > MIDI");sprintf(b,"CHAN %d",W.p[P_MCH]);ft(8,76,b,FT11,0,15);}
  else if(U.tab){sprintf(b,"ARP > MIDI: %s",L_AMO[W.p[P_AMO]]);ft(8,40,b,FT11B,0,15);gl_(58,"ARP NOTES ALSO GO TO");gl_(70,"THE MIDI TRACK (CHAN)");}
  else{arp_bars();sprintf(b,"MODE %s  OCT %d",L_ARP[W.p[P_ARM]],W.p[P_ARO]);ft(8,128,b,FT11,0,GG);}break;
 case S_EUCL:eucl_panel();break;
 case S_GRIDSZ:gridsz_panel();break;}}
static float f_port(float t,void *u){(void)u;return -.6f+1.2f*(1.f-expf(-t*(8.f-val(P_NPT)/20.f)));}
/* Всплывающее уведомление: SAVED / PRESET SAVED / BANK FULL / COPIED ... */
static const char *msg_title(void){switch(U.msg_k){case MK_PAT:return "PATTERN SAVED";case MK_BANK:return "BANK SAVED";case MK_PRS:return "PRESET SAVED";case MK_FULL:return "BANK FULL";case MK_ERR:return "SAVE ERROR";case MK_COPY:return "COPIED";case MK_PASTE:return "PASTED";case MK_CLR:return "CLEARED";case MK_NOPE:return "NOTHING TO PASTE";case MK_WAIT:return "SAVE AT STOP";default:return "DONE";}}
static void msg_sub(char *d){switch(U.msg_k){case MK_PAT:sprintf(d,"PATTERN %c%02d",'A'+U.msg_n/NPAT,U.msg_n%NPAT+1);break;case MK_BANK:sprintf(d,"BANK %c",'A'+U.msg_n);break;
  case MK_PRS:sprintf(d,"PRESET A%02d",U.msg_n+1);break;case MK_FULL:strcpy(d,"NO SPACE IN BANK");break;case MK_ERR:strcpy(d,"FLASH WRITE FAILED");break;case MK_WAIT:strcpy(d,"FLASH WAITS FOR STOP");break;
  case MK_COPY:case MK_PASTE:case MK_CLR:case MK_NOPE:{int k=U.msg_n/1000,n=U.msg_n%1000;if(k==0){if(n<NTRK)sprintf(d,"CHANNEL T%d",n+1);else sprintf(d,"CHANNEL M%d",n-NTRK+1);}else if(k==1)sprintf(d,"PATTERN %c%02d",'A'+W.bank,n+1);else sprintf(d,"STEP %d",n+1);break;}
  default:strcpy(d,"COMPLETE");}}
static void msg_box(int *x,int *y,int *w,int *h){char sub[24];msg_sub(sub);int ww=fw(msg_title(),FT12B)+20,sw=fw(sub,FT11)+20;if(sw>ww)ww=sw;if(ww>230)ww=230;*w=ww;*h=40;*x=(LCD_W-ww)/2;*y=92;}
static void msg_draw(void){
  if(U.msg<=0)return;
  char sub[24];msg_sub(sub);int x,y,w,h;msg_box(&x,&y,&w,&h);
  grect(x,y,w,h,0);gbox(x,y,w,h,15);grect(x,y,w,17,15);ft(120,y+13,msg_title(),FT12B,1,0);ft(120,y+32,sub,FT11,1,15);
}

/* ---- LIVE: экраны ---- */
static const char *LMN[NLM]={"SEL","ALG","K1","K2","K3","K4"};
static void lm_cellval(const lm_set_t *S,int i,float *nm,char *v){int val,mn,mx;*nm=0;v[0]=0;
 if(worm_lm_get(S->id[i],S->trk[i],&val,&mn,&mx)){*nm=mx>mn?(float)(val-mn)/(float)(mx-mn):0;worm_lm_fmt(S->id[i],val,v);}else strcpy(v,"-");}
static int lm_chain_bars(void){static const uint8_t cb[9]={0,0,0,0,1,2,4,8,16};int c=worm_lm_chain;if(c==0)return 0;if(c<=3)return worm_lm_pass_bars()*(c==1?1:c==2?2:4);return cb[c];}
/* LIVE: 6 макро-ячеек (подпись-ручка инверсией, параметр, полоса, значение, дорожка), ниже паттерн, доли, удержанные эффекты */
static void lnk_draw(void){static const char *LN[4]={"AMP ENV","FLT ENV","FLT","ALL ENV"};
 /* линки — прямо на ручках K1-K4: дуга полная = ON, пустая = OFF */
 for(int i=0;i<4;i++){int on=(W.tr[W.pat].lnk>>i)&1;gknob(i,on?1.f:0.f,LN[i],on?"ON":"OFF",0,on?1.f:0.f,0);} }
static void live_draw(void){char b[40],v[24];const lm_set_t *S=worm_lm_active();
 for(int i=0;i<NLM;i++){int cx=6+(i%3)*77,cy=22+(i/3)*58;float nm;lm_cellval(S,i,&nm,v);
  gbox(cx,cy,74,54,15);grect(cx,cy,28,13,15);ft(cx+14,cy+10,LMN[i],FT11B,1,0);
  if((S->id[i]>=0&&S->id[i]<NPALL&&S->trk[i]>=0&&worm_param_is_track(S->id[i]))||S->trk[i]>=NTRK){worm_lm_trk_name(S->trk[i],b);ft(cx+70,cy+10,b,FT11,2,GG);}
  {char t[12];int k=0;const char *nmn=worm_lm_name(S->id[i]);while(nmn[k]&&k<9){t[k]=nmn[k];k++;}t[k]=0;ft(cx+5,cy+26,t,FT11,0,15);}
  gbox(cx+5,cy+32,64,6,GG);{int w=(int)(nm*64.f);if(w>0)grect(cx+5,cy+32,w,6,15);}
  ft(cx+37,cy+50,v,FT11B,1,15);}
 sprintf(b,"%c%02d",'A'+W.bank,W.slot+1);ft(8,160,b,FT20B,0,15);
 if(lm_pend>=0){sprintf(b,"> %c%02d",'A'+W.bank,lm_pend+1);ft(56,160,b,FT12B,0,GG);}
 {int bi=worm_beat_idx();for(int q=0;q<4;q++){int x=128+q*27;if(W.run&&q==bi)grect(x,142,22,22,15);else gbox(x,142,22,22,15);}}
 {unsigned h=worm_lfx_held();int x=8;for(int f=0;f<LFX_N;f++)if(h&(1u<<f)){const char *n=worm_lfx_name(f);int w=fw(n,FT11)+8;if(x+w>232)break;grect(x,176,w,15,15);ft(x+4,187,n,FT11B,0,0);x+=w+4;}
  if(x==8)ft(8,187,"HOLD KEYS: LIVE FX",FT11,0,GG);}
 if(lm_chan)ft(120,210,"HOME: KEYS = MUTE T1-6 / M",FT11,1,15);}
static void lmac_draw(void){char b[24],v[24];const lm_set_t *S=worm_lm_active();
 for(int i=0;i<NLM;i++){int y=24+i*19,sl=i==lm_sel,c=sl?0:15;float nm;lm_cellval(S,i,&nm,v);
  if(sl)grect(4,y,232,17,15);else gbox(4,y,232,17,4);ft(10,y+12,LMN[i],FT11B,0,c);
  {char t[16];int k=0;const char *n=worm_lm_name(S->id[i]);while(n[k]&&k<14){t[k]=n[k];k++;}t[k]=0;ft(42,y+12,t,FT11,0,c);}
  if((S->id[i]>=0&&S->id[i]<NPALL&&worm_param_is_track(S->id[i]))||S->trk[i]>=NTRK||(S->id[i]>=P_MVL&&S->id[i]<NPALL)){worm_lm_trk_name(S->trk[i],b);ft(158,y+12,b,FT11,0,c);}
  ft(230,y+12,v,FT11B,2,c);}
 gl_(150,"TURN ENC: PICK PARAM");gl_(162,"KEYS 1-6: SELECT SLOT");gl_(174,"OCT-/+: TARGET TRACK");gl_(186,"PRESET: BANK / PATTERN");gl_(198,"KEY 16: CLEAR SLOT");
 foot_l="EDIT: DONE";foot_r="SAVE: STORE";}
static void lseq_draw(void){const char *L[3]={"SWITCH TIME","CHAIN","ORDER"},*V[3];V[0]=worm_lm_sw_names[worm_lm_sw];V[1]=worm_lm_chain_names[worm_lm_chain];V[2]=worm_lm_order_names[worm_lm_order];
 for(int i=0;i<3;i++){int y=26+i*32;ft(8,y+10,L[i],FT11,0,GG);grect(8,y+14,224,15,15);ft(120,y+25,V[i],FT11B,1,0);}
 gl_(136,"SELECT/K1: SWITCH TIME");gl_(148,"ALGO/K2: CHAIN");gl_(160,"K3: ORDER");
 gl_(180,"MANUAL PATTERN CHANGE WAITS");gl_(192,"FOR THE SWITCH TIME; CHAIN");gl_(204,"STEPS TO THE NEXT PATTERN");foot_l="SEQ: BACK";foot_r="";}
/* SAVE: что сохраняется — номер крупно, сколько дорожек / шагов, занятость банка; NO / YES */
static void save_draw(void){char b[32];int trk=0,stp=0;
 for(int t=0;t<NTRK;t++){int n=0;for(int k=0;k<NSTEP;k++)n+=W.pats[t].s[k].on;if(n)trk++;stp+=n;}
 for(int t=0;t<NMTRK;t++){int n=0;for(int k=0;k<NSTEP;k++)n+=W.mpats[t].s[k].on;if(n)trk++;stp+=n;}
 unsigned u=worm_store_bank_used();int nu=0;for(int i=0;i<NPAT;i++)nu+=(u>>i)&1u;
 ft(120,44,U.sav_bank?"SAVE BANK":"SAVE PATTERN",FT14B,1,15);
 if(U.sav_bank)sprintf(b,"%c",'A'+W.bank);else sprintf(b,"%c%02d",'A'+W.bank,W.slot+1);ft(120,96,b,FT44B,1,15);
 if(U.sav_bank){sprintf(b,"%d OF %d PATTERNS USED",nu,NPAT);ft(120,116,b,FT11,1,GG);}
 else{sprintf(b,"%d TRACKS  %d STEPS",trk,stp);ft(120,116,b,FT11,1,GG);sprintf(b,"%s",((u>>W.slot)&1u)?"OVERWRITES SLOT":"EMPTY SLOT");ft(120,130,b,FT11,1,GG);}
 for(int k=0;k<2;k++){int x=k?132:28,a=k==U.sav_yes;if(a)grect(x,150,80,30,15);else gbox(x,150,80,30,15);ft(x+40,170,k?"YES":"NO",FT14B,1,a?0:15);}
 sprintf(b,"MEM %d/%d",nu,NPAT);ft(120,202,b,FT11,1,GG);
 foot_l="OCT- NO";foot_r="OCT+ YES";}
static void chrome_hdr(const char *t,const char *r){grect(0,0,240,18,15);ft(6,13,t,FT12B,0,0);int rx=234;
 if(r&&*r){ft(rx,13,r,FT11,2,0);rx-=fw(r,FT11)+8;}
 {int bx=rx-22;if(bx>fw(t,FT12B)+12){gbox(bx,5,18,9,0);grect(bx+18,7,2,5,0);   /* батарея: корпус + носик (тёмные на светлой полосе) */
  if(worm_battery==4)ft(bx+9,12,"U",FT11B,1,0);else if(worm_battery>=0){for(int q=0;q<worm_battery;q++)grect(bx+2+q*5,7,4,5,0);}else ft(bx+9,12,"?",FT11B,1,0);
  if(worm_charging&&((worm_ui_now/400u)&1u))grect(bx+2,7,14,5,0);}}}
enum{PSX=106,PSY=226,PSW=7,PSS=9};   /* полоса страниц в подвале: между текстом BPM и подписью трека */
static void chrome_foot(void){char b[24];grect(0,224,240,16,15);
 if(foot_l){ft(6,236,foot_l,FT11,0,0);if(foot_r)ft(234,236,foot_r,FT11,2,0);return;}
 {int bb=(int)(W.bpm*10.f+.5f);sprintf(b,"%c%02d  %d.%d BPM",'A'+W.bank,W.slot+1,bb/10,bb%10);ft(6,236,b,FT11,0,0);}
 /* страницы секвенсора дорожки: точка — есть данные, полный квадрат — играет сейчас, черта — редактируемая */
 {const pattern_t *pt=PT();int len=W.p[P_GLN],np=W.p[P_GPG];if(len<1)len=1;if(len>NSTEP)len=NSTEP;if(np<1)np=1;if(np>8)np=8;int cur=(W.run&&W.cur>=0)?W.cur/16:-1,edit=vp();   /* текущая страница — полная статичная заливка; мигающий бегунок убран везде (вводил в заблуждение) */
  for(int p=0;p<np;p++){int x=PSX+p*PSS,used=0;for(int j=0;j<16&&p*16+j<len;j++){const step_t*s=&pt->s[p*16+j];if(s->on||s->nl||s->mt){used=1;break;}}
   gbox(x,PSY,PSW,PSW,0);if(p==cur)grect(x,PSY,PSW,PSW,0);else if(used)grect(x+2,PSY+2,PSW-4,PSW-4,0);if(p==edit)grect(x,PSY+9,PSW,1,0);}}
 {const int n=W.mid?NMTRK:NTRK,sel_=W.mid?W.mpat:U.chan;float x=234.f-3.f-(n-1)*7.f;sprintf(b,"%c%d",W.mid?'M':'T',sel_+1);ft((int)x-6,236,b,FT11,2,0);
  for(int i=0;i<n;i++,x+=7.f){if(i==sel_)gdisc(x,231.5f,2.8f,0);else gring(x,231.5f,2.4f,1.f,0);}}}
static void screen(void){char b[64];
  if(W.mid&&U.scr==S_NOTE&&U.tab>=2)U.tab=0;   /* MIDI-дорожка NOTE TRIG: только 2 вкладки */
 foot_l=foot_r=0;
 static const char *T[]={"NOTE TRIG","OSC","AMP","FLT","LFO","ENV","FX","PATTERN BANK","PATTERN","SEQ PAGE","GRID EDIT","SEQ PLAYBACK","MICROTIMING","SCALE","BPM / CLICK","TRACKS","PRESETS","ALGORITHM","SAVE","ARPEGGIO","EUCLID","LIVE","SETTINGS","MIDI","CC","GRID SIZE","MACROS","LIVE SEQ"};
 int nt=0,act=U.tab;switch(U.scr){case S_NOTE:nt=W.mid?2:3;break;case S_MID:case S_MCC:nt=2;break;case S_ARP:nt=W.mid?0:2;break;case S_ENV:nt=3;act=U.env;break;case S_AMP:nt=3;break;case S_FLT:nt=4;break;case S_OSC:nt=osc_nt();break;case S_LFO:nt=NLFO;act=U.lfo;break;case S_FX:nt=3;break;case S_SET:nt=10;break;}
 const char *base=T[U.scr];static const char *EN[]={"OSC1 ENV","OSC2 ENV","FREE ENV"},*FN[]={"FX DELAY","FX REVERB","FX CHORUS"},*FT[]={"FLT1","FLT2","FLT1 ENV","FLT2 ENV"},*AT[]={"AMP","AMP SEND","TRANSIENT"};
 if(U.scr==S_ENV)base=EN[U.env%3];else if(U.scr==S_FX)base=FN[U.tab%3];else if(U.scr==S_FLT)base=FT[U.tab&3];else if(U.scr==S_AMP)base=AT[U.tab%3];
 else if(U.scr==S_OSC){if(W.p[P_OA]==ALGO_FM){static const char *const PN[7]={"FM ALGO","FM HARM","FM OFFS","FM ENV A","FM ENV B","FM TRG A","FM TRG B"};base=PN[U.tab%7];}
  else if(worm_drum_algo(W.p[P_OA]))base=W.p[P_OA]==ALGO_FD?"FM-DRUM":"MD DRUM";
  else{sprintf(b,"%s %s",U.tab>=2?"OSC2":"OSC1",W.p[P_OA]==ALGO_WT?"WAVETABLE":L_ALGO[W.p[P_OA]]);base=b;}}
 if(W.mid){if(U.scr==S_MID)base=U.tab?"MIDI MIXER":"MIDI OUT";else if(U.scr==S_MCC)base=U.tab?"CC NUMBERS":"CC VALUES";}
 char t[40],r[24];strcpy(t,base);r[0]=0;if(nt>1)sprintf(r,"%d/%d",act+1,nt);
 if(U.scr==S_LFO)sprintf(t,W.mid?"CC LFO%d":"LFO%d",U.lfo+1);
 if(U.scr==S_FX)sprintf(r,"F%d",U.tab+1);
 if(U.scr==S_LNK)strcpy(t,"ENV LINKS");
 if(U.scr==S_SET){static const char *SN[10]={"AUDIO","MIDI","SPEAKER","USB","COLOR","SEQ","MIDI IN","IN ROUTE","LANG","SYNC"};strcpy(t,"SETTINGS");sprintf(r,"%s %d/10",SN[U.tab%10],U.tab+1);}
 if(U.scr==S_SPG||U.scr==S_GRID)sprintf(r,"%d/%d",vp()+1,W.p[P_GPG]);
 if(U.scr==S_PTN){sprintf(t,"PATTERN %c%02d",'A'+W.bank,W.slot+1);}if(U.scr==S_BANK)sprintf(r,"%c",'A'+W.bank);
 if(U.scr==S_NOTE&&U.tc&&!U.tab){strcpy(t,"RETRIG");strcpy(r,"EDIT");}
 if(U.scr==S_PRE&&U.pre_step)strcpy(t,"STEP PRESET");if(mt_view()){strcpy(t,"MICROTIMING");sprintf(r,"%d/%d",vp()+1,W.p[P_GPG]);}
 chrome_hdr(t,r);
 if(U.scr==S_BANK){grid16(0);foot_l="OCT+ LOAD";{static char m[16];unsigned u=worm_store_bank_used();int nu=0;for(int i=0;i<NPAT;i++)nu+=(u>>i)&1u;sprintf(m,"MEM %d/%d",nu,NPAT);foot_r=m;}}
 else if(U.scr==S_PTN){grid16(1);foot_l="COPY  PASTE  CLEAR";{static char m[12];sprintf(m,"SLOT %d",W.slot+1);foot_r=m;}}
 else if(U.scr==S_PRE){int a=U.pshow-5;if(a<0)a=0;if(a>NPRESET-11)a=NPRESET-11;for(int i=0;i<11;i++){int k=a+i,y=22+i*17,s=k==U.pshow;if(s)grect(3,y,234,16,15);sprintf(b,"A%02d %s",k+1,worm_preset_name(k));ft(8,y+12,b,FT11,0,s?0:15);}}
 else if(U.scr==S_ALG){const int NALG=NALGO_ON,vis=NALGO_ON<7?NALGO_ON:7;int cur=(U.confirm?U.pending_oa:W.p[P_OA]),sel=0;   /* только живые движки */
  for(int k=0;k<NALG;k++)if(worm_algo_list[k]==cur)sel=k;
  int top=sel-vis/2;if(top>NALG-vis)top=NALG-vis;if(top<0)top=0;
  for(int i=0;i<vis;i++){int k=top+i,y=26+i*28,s=k==sel,c=s?0:15;if(s)grect(3,y,222,24,15);else gbox(3,y,222,24,15);sprintf(b,"%d",k+1);ft(12,y+19,b,FT20B,0,c);ft(52,y+16,worm_algo_names[worm_algo_list[k]],FT11,0,c);}
  if(NALG>vis){int trH=vis*28-4,thumbH=trH*vis/NALG,ty=26+(trH-thumbH)*top/(NALG-vis);gbox(229,26,6,trH,GG);grect(229,ty,6,thumbH,15);}   /* полоса прокрутки */
  foot_l="OCT- CANCEL";foot_r="OCT+ APPLY";}
 else if(U.scr==S_LIVE)live_draw();else if(U.scr==S_LMAC)lmac_draw();else if(U.scr==S_LSEQ)lseq_draw();else if(U.scr==S_LNK)lnk_draw();
 else if(U.scr==S_SAV)save_draw();
 else panel();
 int w[4];widgets(w);if(!mt_view()&&U.scr!=S_LIVE&&U.scr!=S_LMAC&&U.scr!=S_LSEQ&&U.scr!=S_LNK&&U.scr!=S_VOX&&(U.scr<S_BANK||(U.scr>=S_SPG&&U.scr!=S_PRE&&U.scr!=S_ALG&&U.scr!=S_SAV&&U.scr!=S_SET&&U.scr!=S_MT)))for(int i=0;i<4;i++)wdraw(i,w[i]);
 chrome_foot();
 /* DEST выпадающий список: полноэкранное меню поверх всего */
 if(U.dest_show){
  memset(F,0,240*240);dest_order_init();
  { char t2[24];if(U.dest_lfo>=0)sprintf(t2,"LFO%d DEST",U.dest_lfo+1);else strcpy(t2,"ENV4 DEST");chrome_hdr(t2,"");
  uint8_t ri[DEST_VMAX*2];uint8_t rg[DEST_VMAX*2];int nr=0,sr=0,sv=dest_a2v(U.dest_sel),last=-1;
  for(int i=0;i<dest_vn;i++){if(dest_gr[i]&&dest_gr[i]!=last){ri[nr]=255;rg[nr++]=dest_gr[i];}last=dest_gr[i];if(i==sv)sr=nr;ri[nr]=(uint8_t)i;rg[nr++]=dest_gr[i];}
  const int vis=11;int lo=sr-vis/2;if(lo>nr-vis)lo=nr-vis;if(lo<0)lo=0;
  dash_v(76,24,239,2,GG);
  ft(6,40,worm_dest_grp(dest_gr[sv]),FT11B,0,15);ft(6,54,"DEST",FT11,0,GG);
  for(int i=0;i<vis&&lo+i<nr;i++){int rr=lo+i,y=24+i*19;
   if(ri[rr]==255){ft(82,y+12,worm_dest_grp(rg[rr]),FT11,0,GG);grect(82,y+15,144,1,GG);continue;}
   int s_=ri[rr]==sv;if(s_)grect(80,y+1,150,16,15);ft(86,y+13,worm_dest_item(dest_vo[ri[rr]],W.p[P_OA]),FT11,0,s_?0:15);}
  { int bh=214*vis/(nr>vis?nr:vis),by=24+(nr>vis?(214-bh)*lo/(nr-vis):0);grect(236,24,1,214,GG);grect(234,by,5,bh,15);}
  }
 }
 /* LFO MAP: баннер + занятые LFO */
 if(U.map){sprintf(b,"LFO MAP  LFO%d",U.map_lfo+1);grect(0,0,240,60,0);chrome_hdr(b,"");
  sprintf(b,"USED:");for(int l=0;l<NLFO;l++){int tt=worm_dest_param(W.p[P_L0D+l*9]);if(tt>0){int n=(int)strlen(b);sprintf(b+n," %d",l+1);}}
  grect(0,18,240,80,0);ft(6,32,b,FT11B,0,15);gl_(46,"KEYS: PICK LFO");gl_(58,"KNOB: BIND PARAM");
  if(U.map_di>0){sprintf(b,"LFO%d > %s",U.map_lfo+1,worm_dest_name(U.map_di,W.p[P_OA]));ft(6,78,b,FT11B,0,15);}
  else if(U.map_di<0)ft(6,78,"CANNOT MAP THIS",FT11B,0,15);}
 msg_draw();if(U.msg>0)U.msg--;
}
void worm_ui_render(uint8_t *fb){F=fb;memset(fb,0,LCD_W*LCD_H);screen();}

#define KEY_MONO 20   /* C#5 (нота 73): подпись MONO на корпусе */
#define KEY_POLY 22   /* D#5 (нота 75): подпись POLY на корпусе */
static int krole(int i);   /* forward: объявлена ниже */
static void to(int s);     /* forward: объявлена ниже (нужна в worm_ui_lights) */
#define PRE_MS 2000u    /* окно выбора пресета: показать 2 с и вернуться на прошлое меню */
#define PICK_MS 10000u   /* выбор паттерна/банка: возврат на последнее меню через 10 с без действий */
static void open_pick(int s);   /* открыть выбор паттерна/банка (возврат на прошлое меню через 10 с бездействия) */

/* Подсветка LED: какие кнопки/клавиши светить. Шаги 1-16 = белые клавиши F3..G5.
 * Возвращает маски в битах plat.h (кнопки 0..13, клавиши 0..26). */
static void mt_rep_tick(void);
static int scale_ok(int n);   /* fwd: определение у krole */
void worm_ui_lights(uint32_t *btns, uint32_t *keys, uint32_t *dim_btns, uint32_t *dim_keys, uint32_t *breath_btns, uint32_t *breath_keys)
{
    uint32_t b = 0, k = 0, db = 0, dk = 0, bb = 0, bk = 0;
    U.frame++;                                         /* счётчик кадров (мигание ДА) */
    /* hold_op: кнопка/OP-клавиша удерживается > ~0.5 с -> подсветить страницы */
    if (U.hold_op_t >= 0) { if (++U.hold_op_t > 30) U.hold_op = 1; }
    /* Trig Condition (REC+EDIT): авто-возврат на OP1 через ~10 c бездействия */
    if (U.tc && (worm_ui_now - U.tc_t0) > 10000u) { U.tc = 0; U.tab = 0; }
    /* DEST выпадающий список: авто-подтверждение через ~1 c после последнего кручения */
    if (U.dest_show && (worm_ui_now - U.dest_t0) > 1000u) {
        int did = U.dest_lfo >= 0 ? P_L0D + U.dest_lfo * 9 : P_E4M;   /* LFO DEST или E4 свободного ADSR */
        W.p[did] = (int16_t)U.dest_sel;
        W.tr[W.pat].p[did] = (int16_t)U.dest_sel;
        U.dest_show = 0; worm_full_redraw = 1;
    }
    /* LFO MAP: удержание кнопки LFO ~0.5 c -> режим маппинга ПРЯМО В ТЕКУЩЕМ МЕНЮ (экран не переключается):
     * белые клавиши 1-8 выбирают LFO, ручка привязывает его к своему параметру. Короткое нажатие — меню LFO. */
    if (U.lfo_hold_t && U.scr != S_LFO && !W.mid && (worm_ui_now + 1u - U.lfo_hold_t) > 500u) { U.map = 1; U.map_lfo = U.lfo; U.map_di = 0; U.lfo_hold_t = 0; worm_full_redraw = 1; }
    /* EDIT: короткое нажатие -> паттерны (S_PTN); удержание 2 c -> банки (S_BANK); выбор — белые клавиши секвенсора, как страницы */
    mt_rep_tick();
    if (U.edit_hold_t && (worm_ui_now + 1u - U.edit_hold_t) > 2000u) { U.edit_hold_t = 0; U.edit_long = 1; open_pick(S_BANK); }   /* удержание EDIT 2 с -> банки паттернов */
    /* SAVE: удержание 2 с в любом режиме — сохранить звук текущей дорожки в выбранный пресет; только pop-up, без диалога */
    if (U.save_t0 && !(U.hb&(1u<<8)) && (worm_ui_now + 1u - U.save_t0) > 2000u) {   /* HOME+SAVE 2 с — режим обновления (app.c), пресет не пишем */
        U.save_t0=0;U.save_long=1;U.confirm=0;
        if(U.scr==S_SAV)to(U.prev);
        if(W.run){sv_pend|=4;sv_pre=(int8_t)U.pre;worm_trk_sync();memcpy(sv_pre_p,W.tr[W.pat].p,sizeof sv_pre_p);say(MK_WAIT,0,80);}else say_save(MK_PRS,U.pre,120,worm_preset_save_cur(U.pre));worm_full_redraw=1;
    }
    {int8_t pr=worm_pat_take_result();   /* результат смены паттерна/банка из аудио-потока */
     if(pr<0&&pend_pat>=0){say(MK_FULL,0,80);pend_pat=-1;}
     else if(pr>0&&pend_pat>=0&&W.slot==pend_pat)pend_pat=-1;
     if(pr==-2&&bank_q>=0){bank_pend=bank_q;bank_q=-1;say(MK_WAIT,0,80);}   /* банк стал грязным к границе — как раньше, после STOP */
     if(!W.run)bank_q=-1;}
    if ((U.scr == S_FLT || U.scr == S_ENV) && drum_trk()) { to(S_NOTE); worm_full_redraw = 1; }   /* ударные: FILTER и ENV закрыты */   /* дорожка стала ударной (паттерн, пресет, смена дорожки): FILTER закрыт */
    if (ui_rec_t0 && !ui_rec_live && !lm_on && (worm_ui_now + 1u - ui_rec_t0) > REC_HOLD_MS) {   /* REC удержан: защёлкнуть запись на лету */
        ui_rec_live = 1; ui_rec_arm = 1; ui_rec_auto = !U.rec; U.live = 1; if (!U.rec) { U.rec = 1; worm_cursor_run(1); }
        if (!W.run) { U.sel = -1; worm_play(); } worm_full_redraw = 1; }
    if (!W.run && (sv_pend || bank_pend >= 0 || worm_lm_dirty)) flash_pending();   /* отложенные SAVE / пресет / смена банка / LIVE-настройки */
    if (proj_pend && !W.run) { proj_pend = 0; worm_store_proj_save(); }   /* отложенная запись настроек GLO (COLOR / PAGE DUP) */
    if (lm_on) { lm_tick(); if (worm_lm_dirty && !W.run) worm_store_lm_save(); }
    if (U.scr == S_MT && U.hold < 0 && U.hold_k < 0) { U.scr = U.mt_prev; U.tab = U.mt_tab; worm_full_redraw = 1; }   /* MICROTIMING: окно живёт, пока зажат триггер */
    if (U.scr == S_PRE && (worm_ui_now - U.pre_t0) > PRE_MS) { U.scr = U.pre_prev; U.tab = U.pre_tab; U.pre_step = 0; worm_full_redraw = 1; }   /* 2 с после последнего кручения -> назад на последнее меню (вкладку сохраняем) */
    if ((U.scr == S_PTN || U.scr == S_BANK) && (worm_ui_now - U.pick_t0) > PICK_MS) { to(U.pick_prev); worm_full_redraw = 1; }   /* 10 с без выбора -> назад на последнее меню */
    /* кнопки в plat-битах (B_*): B_PLAY=10, B_REC=11, B_OCTDN=12, B_OCTUP=13 */
    if (ui_rec_live) { if ((worm_ui_now / 250u) & 1u) b |= 1u << 11; }   /* идёт запись на лету: REC мигает */
    else if (U.rec) b |= 1u << 11;                     /* REC активен */
    if (W.run) b |= 1u << 10;                          /* PLAY */
    if (U.confirm) {
        /* диалог ДА/НЕТ: OCT+ (ДА) дышит, OCT- (НЕТ) просто горит */
        b |= 1u << 12;                                 /* OCT- = НЕТ: подсвечен */
        bb |= 1u << 13;                                /* OCT+ = ДА: дышит */
    } else {
        if (U.oct < 0) bb |= 1u << 12;                  /* OCT- дышит: октава ниже 0 */
        if (U.oct > 0) bb |= 1u << 13;                  /* OCT+ дышит: октава выше 0 */
    }
    /* кнопки меню: FX SEL ENV LFO EDIT GLO SAVE ARP SEQ REC — тускло всегда,
     * ярко только активная (в её меню). HOME — максимальная подсветка (всегда ярко). */
    b |= 1u << 6;                                      /* HOME (SHIFT) всегда ярко */
    if (!ui_rec_live) db |= 1u << 11;                  /* REC тускло (ярко — выше; при записи мигает) */
    {
        static const uint8_t menu_btn[9] = {0,1,2,3,4,5,7,8,9};  /* B_FX..B_SEQ без HOME(6) */
        int active = -1;   /* id кнопки (plat.h): FX0 SEL1 ENV2 LFO3 EDIT4 GLO5 SAVE7 ARP8 SEQ9 */
        switch(U.scr){case S_FX:active=0;break;case S_VOX:active=1;break;case S_ENV:active=2;break;case S_LFO:active=3;break;
                      case S_BANK:case S_PTN:active=4;break;case S_SAV:active=7;break;case S_ARP:active=8;break;case S_SET:active=5;break;case S_SPG:active=9;break;case S_EUCL:active=9;break;case S_GRIDSZ:active=9;break;}
        for (int i = 0; i < 9; i++) {
            if (menu_btn[i] == active) b |= 1u << menu_btn[i];   /* активное меню горит ярко (раньше сравнивался индекс: ARP светил SEQ) */
            else db |= 1u << menu_btn[i];              /* остальные тускло */
        }
    }
    /* чёрные клавиши OP1-OP4 = меню: подсветить открытое меню (индекс в krole). FX/LFO открываются кнопками. */
    if (U.map) {                                       /* LFO MAP: белые клавиши 1-8 = LFO, выбранный дышит */
        for (int i = 0; i < 27; i++) { int m = krole(i);
            if (m >= 0 && m < NLFO) { if (m == U.map_lfo) bk |= 1u << i; else dk |= 1u << i; } }
    } else if ((U.hb & (1u << 3)) || U.scr == S_VOX) {   /* выбор дорожки: белые клавиши 1-6 = T1-T6, 13-16 = M4..M1 */
        for (int i = 0; i < 27; i++) { int m = krole(i);
            if (m >= 0 && m < NTRK) { const int mu = worm_trk_muted(m); if (mu) dk |= 1u << i; else if (!W.mid && m == U.chan) bk |= 1u << i; else k |= 1u << i; }
            if (m >= 12 && m <= 15) { const int q = 15 - m, mu = worm_mtrk_muted(q); if (mu) dk |= 1u << i; else if (W.mid && q == W.mpat) bk |= 1u << i; else k |= 1u << i; } }
    } else
    {
        static const int op_map[4] = {1,3,5,8};   /* F#3,G#3,A#3,C#4 = OP1..OP4 */
        if (U.scr == S_BANK) {                       /* банки: белые клавиши 0..7; активный дышит, остальные тускло (как страницы) */
            for (int i = 0; i < 27; i++) { int m = krole(i);
                if (m >= 0 && m < NBANK) { if (m == W.bank) bk |= 1u << i; else dk |= 1u << i; } }
        } else if (U.scr == S_PTN) {                 /* паттерны: белые клавиши 0..15; паттерн текущей дорожки дышит */
            for (int i = 0; i < 27; i++) { int m = krole(i);
                if (m >= 0 && m < NPAT) { if (m == W.slot) bk |= 1u << i; else if (m == pend_pat) k |= 1u << i; else dk |= 1u << i; } }
        } else {
        int cur = -1;
        switch(U.scr){case S_NOTE:cur=0;break;case S_OSC:cur=1;break;case S_AMP:cur=2;break;
                      case S_FLT:cur=3;break;}
        if (!U.hold_op) {
            if ((U.hb & (1u << 8)) && U.scr != S_FX && U.scr != S_SET) {   /* HOME: шаги = карта мьютов T1-6 / M4..M1, OP1-4 = страницы (в FX и GLO по HOME ничего не светится — там HOME локальный) */
                for (int j = 0; j < 4; j++) if (j != 3 || !drum_trk()) k |= 1u << op_map[j];   /* ударные: OP4 не горит */
                for (int i = 0; i < 27; i++) { int m = krole(i);
                    if (m >= 0 && m < NTRK) { if (worm_trk_muted(m)) dk |= 1u << i; else k |= 1u << i; }
                    if (m >= 12 && m <= 15) { const int q = 15 - m; if (worm_mtrk_muted(q)) dk |= 1u << i; else k |= 1u << i; } }
            } else if (U.rec && cur >= 0) {                /* REC: только открытое меню */
                k |= 1u << op_map[cur];
            }
        }
        /* при удержании OP: страницы на белых клавишах — активная «дышит», неактивные тускло */
        if (U.hold_op) {
            int ntab = (U.scr == S_LFO) ? NLFO : (U.scr == S_OSC) ? osc_nt() : (U.scr == S_FLT) ? 4 : (U.scr == S_SET) ? 10 : (U.scr == S_AMP || U.scr == S_FX || U.scr == S_ENV) ? 3 : (U.scr == S_NOTE && !W.mid) ? 3 : 2;
            int act = U.scr == S_LFO ? U.lfo : U.scr == S_ENV ? U.env : U.tab;
            if (U.scr == S_ARP) ntab = W.mid ? 1 : 2;
            if (U.scr == S_SPG) { ntab = W.p[P_GPG]; act = vp(); }   /* SEQ удержан: страницы секвенсора, активная дышит */
            for (int i = 0; i < 27; i++) {
                int m = krole(i);
                if (m < 0 || m >= ntab) continue;
                if (m == act) bk |= 1u << i;           /* активная дышит */
                else dk |= 1u << i;                    /* неактивные тускло */
            }
        } else if (U.rec) {
            /* STEP SEQUENCER: белые клавиши = шаги + бегунок */
            int v0 = vp() * 16;
            for (int i = 0; i < 27; i++) {
                int m = krole(i);
                if (m < 0 || m >= 16) continue;
                if (PT()->s[v0 + m].on) k |= 1u << i;
                if (W.run && W.cur == v0 + m) k |= 1u << i;
            }
            if (W.p[P_GPG] > 1 && !U.live) {         /* MONO / POLY = страница назад / вперёд: горит, пока есть куда листать */
                if (vp() > 0) k |= 1u << KEY_MONO; else dk |= 1u << KEY_MONO;
                if (vp() < W.p[P_GPG] - 1) k |= 1u << KEY_POLY; else dk |= 1u << KEY_POLY;
            }
        } else {
            /* synth-режим: клавиши гаммы подсвечены ярко по фактическим позициям нот, вне гаммы — тёмные (и не играют, см. worm_ui_key) */
            if (W.p[P_GSC] > 0 && !W.mid && U.scr != S_LNK && U.scr != S_SET && !((U.hb & (1u << 8)) && U.scr == S_FX)) for (int i = 0; i < 27; i++) if (scale_ok(53 + i + 12 * U.oct)) k |= 1u << i;   /* в GLO гамму не показываем; в FX при зажатом HOME — тоже (HOME там локальный) */
            /* зажатые клавиши (играющие ноты) — дышат (пульсируют), а не произвольная клавиша от ручки */
            for (int i = 0; i < 27; i++) if (U.lv[i] >= 0) bk |= 1u << i;
        }
        }
    }
    if (lm_on) {   /* LIVE: подсветка */
        k = dk = bk = 0; b &= ~((1u << 11)); db &= ~((1u << 0) | (1u << 2) | (1u << 3) | (1u << 8) | (1u << 11));
        if (U.scr == S_LMAC) { b |= 1u << 4; db &= ~(1u << 4); } else if (U.scr == S_LSEQ) { b |= 1u << 9; db &= ~(1u << 9); }
        for (int i = 0; i < 27; i++) { int m = krole(i), fx = lm_fxkey(i);
            if (fx >= 0) { if (worm_lfx_held() & (1u << fx)) k |= 1u << i; else dk |= 1u << i; continue; }
            if (m < 0 || m > 15) continue;
            if (U.scr == S_LMAC) { if (m < NLM) { if (m == lm_sel) bk |= 1u << i; else dk |= 1u << i; } continue; }
            if (lm_chan) {   /* клавиши мьютов: вспышка на каждом реальном триггере секвенсора; заглушённый трек мигает тускло */
                if (m < NTRK || m >= 12) { int ti = m < NTRK ? m : NTRK + (15 - m), mu = m < NTRK ? worm_trk_muted(m) : worm_mtrk_muted(15 - m);
                    uint32_t at = worm_trig_at(ti);
                    if (at && (uint32_t)(worm_ui_now - at) < LM_TRIG_MS) { if (mu) dk |= 1u << i; else k |= 1u << i; }
                }
                continue;
            }
            { if (m == W.slot) bk |= 1u << i; else if (m == lm_pend) k |= 1u << i; } }   /* записанные паттерны не подсвечиваем: клавиша горит только по текущему/ожидающему */
    }
    if (!lm_on) {   /* COPY (OP6) / PASTE (PIT) / CLEAR (GLO2): ярко — когда объект удержан (PASTE ярко, только если есть что вставить), тускло — где доступны */
        const uint32_t m3 = (1u << KEY_OP6) | (1u << KEY_PIT) | (1u << KEY_GLO2);
        const int ctx = (U.scr == S_VOX && ui_chold >= 0) ? 1 : (U.scr == S_PTN && ui_phold >= 0) ? 2
                      : (U.rec && !U.live && U.hold >= 0 && U.hold_t0 && (worm_ui_now + 1u - U.hold_t0) > CLIP_HINT_MS) ? 3 : 0;   /* короткий тап по шагу не мигает подсказками */
        if (ctx) { const int what = ctx == 1 ? (ui_chold < NTRK ? 0 : 1) : ctx == 2 ? 2 : 3;
            k &= ~m3; dk &= ~m3; bk &= ~m3; k |= (1u << KEY_OP6) | (1u << KEY_GLO2);
            if (worm_clip_has(what)) k |= 1u << KEY_PIT; else dk |= 1u << KEY_PIT; }
        else if (U.scr == S_PTN || (U.rec && !U.live)) { k &= ~m3; bk &= ~m3; dk |= m3; }
    }
    if (!lm_on && drum_trk()) { b &= ~(1u << 2); db &= ~(1u << 2); bb &= ~(1u << 2); }   /* ударные: ENV (id 2) не горит; EDIT (id 4) остаётся доступен */
    *btns = b; *keys = k; *dim_btns = db; *dim_keys = dk; *breath_btns = bb; *breath_keys = bk;
}
void worm_ui_init(void){ui_chold=ui_chold_i=ui_phold=-1;ui_pact=ui_rec_live=ui_rec_auto=ui_rec_arm=0;ui_rec_t0=0;lm_on=0;lm_chan=0;lm_pend=-1;worm_lm_defaults(&worm_lm_bank);worm_lm_own=0;memset(&U,0,sizeof U);U.sel=-1;U.hold=-1;U.hold_k=-1;U.sav_yes=1;U.scr=S_NOTE;U.hold_op_t=-1;memset(U.lv,-1,sizeof U.lv);for(int k=0;k<4;k++)enc_rate_reset(k);}
/* --- ускорение K1..K4 на «точечных» параметрах --------------------------
 * Математика скорости из старых сборок (klast/krate): деления/сек, быстрый
 * разгон и плавный спад. Применяем только к спискам из enc_discrete(), чтобы
 * непрерывные параметры и SELECT/ALGO/PRESET крутились как раньше. Пауза,
 * смена направления или параметра — первый клик снова ровно 1 шаг. */
typedef struct { uint32_t t; int16_t id; int8_t dir; int16_t rate; uint8_t on; } enc_rate_t;
static enc_rate_t er[5];   /* K1..K4 + SELECT (громкость / BPM) */
static void enc_rate_reset(int k){memset(&er[k],0,sizeof er[k]);}

/* Разгон энкодера по скорости кручения — для ВСЕХ параметров K1..K4 (и SELECT: громкость, BPM).
 *  - медленно (до ~12 кликов/с) и первый клик после паузы/смены направления: ровно 1 шаг;
 *  - дальше множитель растёт плавно, по квадрату скорости: 24 кл/с ~x4, 36 ~x9, 60 ~x25, 100 ~x69;
 *  - потолок множителя зависит от числа значений параметра (rg): много значений (0..127, 0..255) —
 *    быстрое кручение пролетает диапазон за долю секунды; мало значений (до 16: списки, WAVE VA, OCT) — разгона нет. */
static int enc_rate(int k,int id,int d,int rg)
{
    enc_rate_t *e=&er[k];uint32_t now=worm_ui_now,dt;
    int dir=d>0?1:-1,mag=d>0?d:-d,inst,mul,cap,steps;
    if(mag<1)mag=1;
    if(!e->on||e->id!=id||e->dir!=dir||(uint32_t)(now-e->t)>150u){     /* пауза/смена: первый клик = ровно 1 шаг */
        enc_rate_reset(k);e->on=1;e->id=(int16_t)id;e->dir=(int8_t)dir;e->t=now;
        return dir;
    }
    dt=now-e->t;e->t=now;
    if(dt<1u)dt=1u;if(dt>300u)dt=300u;
    inst=(int)((uint32_t)mag*1000u/dt);if(inst>2000)inst=2000;           /* делений/сек */
    if(e->rate<=0||inst>e->rate)e->rate=(int16_t)inst;                  /* быстрый разгон */
    else e->rate=(int16_t)((e->rate*3+inst)>>2);                        /* плавный спад */
    mul=(int)((int32_t)e->rate*e->rate/144);if(mul<1)mul=1;             /* ~x1 до 12 кл/с, затем квадратично */
    cap=rg<=16?1:rg/10;if(cap<1)cap=1;if(cap>64)cap=64;                  /* мало значений — без разгона; много — до ~1/10 диапазона за клик */
    if(mul>cap)mul=cap;
    steps=mag*mul;if(steps>64)steps=64;
    return dir*steps;
}
static void confirm_cancel(void){if(U.confirm==7){W.theme=(int8_t)col_old;worm_full_redraw=1;}U.confirm=0;}   /* отменить любой неподтверждённый выбор (COLOR: вернуть схему) */
static int confirm_scr(int c){return c==1?S_ALG:(c==2||c==6)?S_SAV:S_SET;}   /* экран, которому принадлежит подтверждение */
static void proj_save_later(void){if(W.run)proj_pend=1;else{proj_pend=0;worm_store_proj_save();}}
static void to(int s){if(U.scr!=s){confirm_cancel();U.scr=s;U.tab=0;U.mt_home=0;}}   /* уход с экрана отменяет его неподтверждённый выбор (GLO, SAVE, ALGO) */
static void open_pick(int s){if(U.scr!=S_PTN&&U.scr!=S_BANK)U.pick_prev=U.scr;to(s);U.pick_t0=worm_ui_now;U.hold_op=0;U.hold_op_t=-1;worm_full_redraw=1;}
static void pick_touch(void){U.pick_t0=worm_ui_now;}   /* любое действие в выборе продлевает 10 с */
static int ntabs(void){switch(U.scr){case S_SPG:return W.p[P_GPG];case S_NOTE:return W.mid?2:3;   /* 3-я вкладка NOTE TRIG = SCALE / ROOT / QUANT / TRANSP */case S_ENV:return 3;case S_AMP:return 3;case S_FX:return 3;case S_FLT:return 4;case S_OSC:return osc_nt();case S_LFO:return NLFO;case S_SET:return 10;case S_MID:case S_MCC:return 2;case S_ARP:return W.mid?1:2;}return 0;}
static void knob(int j,int d){int w[4];widgets(w);int id=w[j];if(id<0)return;const pinfo_t *pi=&worm_pinfo[id];int st=(id==P_GLN||id==P_GST||id==P_GMT||pi->fmt==F_LIST)?1:((pi->mx-pi->mn)/64>1?(pi->mx-pi->mn)/64:1);
 if(id>=P_L0D&&id<P_L0D+NLFO*9&&(id-P_L0D)%9==1&&val(id+4))st=19;
 if(id>=NP){if(pi->fmt==F_OFFN||pi->fmt==F_PGM||pi->mx-pi->mn<=64)st=1;if(id>=P_M0C&&id<P_M0C+NMLANE*7&&(id-P_M0C)%7==3&&val(id+2))st=19;}   /* MIDI: номера/каналы по 1, SYNC-деления по одному */   /* SYNC вкл: один клик = одно деление */
 /* LFO MAP: покрутить ручку — привязать выбранный LFO к параметру этой ручки */
 if(U.map){enc_rate_reset(j);int di=worm_dest_index(id);if(di>0){W.p[P_L0D+U.map_lfo*9]=(int16_t)di;W.tr[W.pat].p[P_L0D+U.map_lfo*9]=(int16_t)di;U.map_di=di;}else U.map_di=-1;worm_full_redraw=1;return;}   /* карта остаётся, пока LFO удержан */
 /* точечные параметры K1..K4: ускорение по скорости кручения (медленно = 1 клик = 1 значение) */
 {int rg=(pi->mx-pi->mn)/st;   /* число значений с учётом шага клика */
  if(id>=P_L0D&&id<P_L0D+NLFO*9&&(id-P_L0D)%9==0)rg=worm_dest_n;
  if(id==P_XT&&val(id)<WORM_DLY_SYNC_N)rg=WORM_DLY_SYNC_N-1;   /* DELAY TIME sync-режим: всего 9 делений — без разгона, клик = деление */
  d=enc_rate(j,id,d,rg);if(!d)return;}
 /* DEST: кручение -> выпадающий список, авто-подтверждение через 1 с (LFO DEST или E4 свободного ADSR) */
 if(id==P_E4M||(id>=P_L0D&&id<P_L0D+NLFO*9&&(id-P_L0D)%9==0)){int li=(id==P_E4M)?-1:(id-P_L0D)/9;
  int base=dest_a2v(U.dest_show?U.dest_sel:val(id));   /* накапливать от выбранного, в порядке показа */
  int sd=d>0?1:-1,nv=base+d;while(nv>0&&nv<dest_vn&&worm_dest_param(dest_v2a(nv))==-2)nv+=sd;   /* пропустить заголовки */
  if(nv<0)nv=0;if(nv>=dest_vn)nv=dest_vn-1;
  if(worm_dest_param(dest_v2a(nv))==-2)nv=0;  /* не дать остановиться на заголовке */
  U.dest_lfo=li;U.dest_sel=dest_v2a(nv);U.dest_show=1;U.dest_t0=worm_ui_now;return;}
 {int nv=val(id)+d*st;
   if(id==P_XT){int cv=val(id);   /* DELAY TIME: ручка не пересекает границу режимов (sync 0..4 / free 5..127) — режим меняет только HOME (xt_toggle) */
    if(cv<WORM_DLY_SYNC_N){if(nv<0)nv=0;if(nv>WORM_DLY_SYNC_N-1)nv=WORM_DLY_SYNC_N-1;}else{if(nv<WORM_DLY_FREE0)nv=WORM_DLY_FREE0;if(nv>127)nv=127;}}
   setv(id,nv);}}
void worm_ui_enc(int id,int d){if(U.tc)U.tc_t0=worm_ui_now;   /* кручение ручек тоже продлевает окно TRIG (раньше гасло через 10 с посреди настройки) */
 if(lm_on&&lm_enc(id,d))return;
 if(U.scr==S_LNK&&!W.mid){   /* LINK: ручка как обычная — по часовой ON до упора, против OFF до упора (на упоре крутится вхолостую, без дёрганий) */
  if(id>=2&&id<=5){const uint8_t bit=(uint8_t)(1u<<(id-2)),old=W.tr[W.pat].lnk;
   if(d>0)W.tr[W.pat].lnk|=bit;else if(d<0)W.tr[W.pat].lnk&=(uint8_t)~bit;
   if(W.tr[W.pat].lnk!=old)worm_full_redraw=1;}
  return;}
 if(id==5&&U.scr==S_SET&&U.tab==7){if(U.confirm!=11){memcpy(route_pend,worm_midi_in_map,NTRK);U.confirm=11;}route_pend[route_row]=route_next(route_row,d);worm_full_redraw=1;return;}   /* IN ROUTE: канал строки меняет K4, не SELECT */
 if(id>=2&&id<=5){knob(id-2,d);return;}
 if(id==0&&U.map){ /* SELECT в режиме LFO MAP: выбрать LFO (1..NLFO) */
  U.map_lfo+=d;if(U.map_lfo<0)U.map_lfo=0;if(U.map_lfo>NLFO-1)U.map_lfo=NLFO-1;U.lfo=U.map_lfo;return;}
 if(id==1&&W.mid){to(S_MID);setv(P_MCH,W.p[P_MCH]+d);return;}   /* MIDI-дорожка: ALGO = CHAN */
 if(id==6&&W.mid){to(S_MID);setv(P_MPG,W.p[P_MPG]+d);return;}   /* MIDI-дорожка: PRESET = PROG (Program Change) */
 if(id==1){ /* ALGO: меню списка + подтверждение (OCT+ применить / OCT- отмена) */
  if(U.scr!=S_ALG&&U.scr!=S_SAV)U.prev=U.scr;int cur=(U.confirm==1?U.pending_oa:W.p[P_OA]),ix=0;for(int k=0;k<NALGO_ON;k++)if(worm_algo_list[k]==cur)ix=k;
  ix+=d;if(ix<0)ix=0;if(ix>NALGO_ON-1)ix=NALGO_ON-1;int na=worm_algo_list[ix];   /* шаг по списку живых движков */
  to(S_ALG);U.pending_oa=na;U.confirm=1;return;}
 if(id==6){ /* PRESET: с зажатым триггером — пресет на шаг (p-lock P_PSTEP), без триггера — звук дорожки.
             * Работает и в STEP SEQUENCER (REC), и в обычном режиме: белая клавиша = шаг текущей страницы. */
   int q=U.pre,oldp;step_t *s=sel();
   if(!s&&!U.rec&&U.hold_k>=0&&U.hold_k<16)s=&PT()->s[vp()*16+U.hold_k];
   if(s&&worm_step_lock_get(s,P_PSTEP,&oldp))q=oldp;
   q+=d;if(q<0)q=0;if(q>=NPRESET)q=NPRESET-1;
   if(U.scr!=S_PRE){U.pre_prev=U.scr;U.pre_tab=U.tab;}   /* куда вернуться через 2 с */
   if(s){   /* p-lock: пишем ТОЛЬКО в шаг; звук дорожки (W.p, U.pre) не трогаем */
    worm_step_init(s);s->on=1;
    if(worm_step_lock_get(s,P_PSTEP,&oldp)||s->nl<MAXLK)worm_step_lock_set(s,P_PSTEP,q);
    else{s->lk[MAXLK-1].id=P_PSTEP;s->lk[MAXLK-1].v=(int8_t)q;}   /* 7 слотов заняты: пресет вытесняет последний lock */
    U.lk=1;U.pre_step=1;}
   else{U.pre=q;U.pre_step=0;worm_preset_load(W.p,q);worm_trk_sync();}
   U.pshow=q;U.pre_t0=worm_ui_now;if(U.scr!=S_PRE){U.scr=S_PRE;U.tab=0;}worm_full_redraw=1;return;}
 if(U.scr==S_SAV)U.sav_yes^=1;else if(U.scr==S_SET){if(U.tab==2){int m=d>0?1:0;U.pending_usb=m;U.confirm=(m==W.usb_local)?0:9;}   /* SPEAKER: SELECT выбирает, OCT+ применяет */else if(U.tab==3){int m=(U.confirm==5?U.pending_usb:W.usb_mode)+(d>0?1:-1);if(m<0)m=0;if(m>1)m=1;U.pending_usb=m;U.confirm=(m==W.usb_mode)?0:5;}   /* USB-режим: SELECT выбирает, OCT+ применяет */else if(U.tab==5){int m=(U.confirm==8?U.pending_usb:W.pg_nodup)+(d>0?1:-1);if(m<0)m=0;if(m>1)m=1;U.pending_usb=m;U.confirm=(m==W.pg_nodup)?0:8;}   /* PAGE DUP: SELECT выбирает, OCT+ применяет */else if(U.tab==4){if(U.confirm!=7)col_old=W.theme;int c=W.theme+d;if(c<0)c=0;if(c>3)c=3;W.theme=(int8_t)c;U.pending_col=c;U.confirm=(c==col_old)?0:7;worm_full_redraw=1;}   /* COLOR: SELECT выбирает схему, OCT+ применяет */else if(U.tab==6){int m=(U.confirm==10?U.pending_usb:W.midi_in_ch)+(d>0?1:-1);if(m<0)m=0;if(m>1)m=1;U.pending_usb=m;U.confirm=(m==W.midi_in_ch)?0:10;}   /* MIDI IN: выбранный трек / по каналу, применяется по OCT+ */else if(U.tab==8){int m=(U.confirm==12?U.pending_usb:worm_lang_ru)+(d>0?1:-1);if(m<0)m=0;if(m>1)m=1;U.pending_usb=m;U.confirm=(m==worm_lang_ru)?0:12;}   /* LANGUAGE: SELECT выбирает, OCT+ применяет */else if(U.tab==7){}   /* IN ROUTE: канал — ручка K4 (см. выше в worm_ui_enc), SELECT здесь не действует */else if(U.tab==9){int m=(U.confirm==13?U.pending_usb:W.sync)+(d>0?1:-1);if(m<0)m=0;if(m>1)m=1;U.pending_usb=m;U.confirm=(m==W.sync)?0:13;}   /* MIDI SYNC: OFF/ON, применяется по OCT+ */else if(U.tab){int h=(U.confirm==4?U.pending_usb:W.usb_host)+(d>0?1:-1);if(h<0)h=0;if(h>1)h=1;U.pending_usb=h;U.confirm=(h==W.usb_host)?0:4;}   /* режим USB MIDI: выбор ручкой, применяется по OCT+ */else{int o=(U.confirm==3?U.pending_usb:W.usb_out)+d;if(o<0)o=0;if(o>3)o=3;U.pending_usb=o;U.confirm=(o==W.usb_out)?0:3;}}   /* USB-выход: выбор ручкой, применяется только по OCT+ (OCT- / возврат на текущий = отмена) */else if(U.scr==S_BANK){set_bank_safe((W.bank+d+NBANK)&(NBANK-1));pick_touch();}   /* как кнопки: во время игры с грязным банком — до STOP */else if(U.scr==S_PTN){int base=pend_pat>=0?pend_pat:W.slot;pat_request((base+d+NPAT)%NPAT);pick_touch();}
 else if(U.scr==S_MET){d=enc_rate(4,-1,d,520);W.bpm+=d*.5f;if(W.bpm<40)W.bpm=40;if(W.bpm>300)W.bpm=300;}else if(W.mid){int c=W.p[P_MVL];d=enc_rate(4,-2,d,64);setv(P_MVL,(c<0?100:c)+d*2);}else{d=enc_rate(4,-2,d,64);setv(P_C0L+U.chan,W.p[P_C0L+U.chan]+d*2);}}   /* MIDI-дорожка: SELECT = VOL (CC7) */
static void put(step_t *s,int n){s->on=1;worm_step_init(s);s->note=n;s->vel=100;}   /* наигранная нота: velocity реального нажатия, не наследует VEL из NOTE TRIG */

/* OP1-OP4 -> меню (страница синтеза). OP5/OP6 и PIT/GLO/MONO/POLY больше не открывают меню:
 * страницы переключаются удержанием OP + белая клавиша.
 * OP3 (AMP): вкладки — удержание OP3 + белая клавиша (повторный клик ничего не листает). */
static void op_menu(int j){if(j==3&&drum_trk())return;static const int S[4]={S_NOTE,S_OSC,S_AMP,S_FLT},M[4]={S_NOTE,S_MID,S_MCC,S_EUCL};   /* MIDI-дорожка: OP1 NOTE, OP2 MIDI, OP3 CC, OP4 EUCLID */
 if(W.mid&&j<4){to(M[j]);return;}
 if(j<4){to(S[j]);return;}}   /* вкладки OSC/AMP/FLT — только удержание кнопки + белая клавиша; повторный клик ничего не листает */

/* --- модель секвенсора (по спецификации) ---
 * 1 голос = 1 секвенция. 2 режима:
 *   STEP SEQUENCER — REC включён: бегунок бегает, белые клавиши ставят/снимают триггеры
 *                    (всегда ставится текущая нота из меню OP1). Чёрные = OP1-OP6 (меню).
 *                    Отдельного экрана нет.
 *   Live Record    — REC + PLAY/STOP: запись налету.
 *   обычный режим  — REC выключен: клавиатура = ноты.
 */
static void seq_enter(void){U.rec=1;U.live=0;U.sel=-1;U.tc=0;to(S_NOTE);
 if(W.run)W.cur_run=1;            /* проигрывание идёт: просто включить бегунок, не сбрасывать позицию */
 else worm_cursor_run(1);}        /* STEP SEQUENCER: бегунок бегает, звука нет */
static void seq_exit(void){U.rec=0;U.live=0;U.tc=0;U.sel=-1;U.hold=-1;U.lk=0;ui_rec_live=0;ui_rec_auto=0;ui_rec_arm=0;ui_rec_t0=0;worm_cursor_run(0);}  /* выходим из REC, но PLAY/STOP (W.run) не трогаем */
static void seq_toggle(void){if(U.rec)seq_exit();else seq_enter();}
/* остановить запись на лету: вернуться в STEP SEQ, если пришли из него, иначе выйти из REC (игра продолжается) */
static void rec_live_stop(void){
    const int was=ui_rec_live,auto_=ui_rec_auto;
    ui_rec_live=0;ui_rec_arm=0;ui_rec_t0=0;
    if(U.live){U.live=0;rel_live();}
    if(auto_){ui_rec_auto=0;seq_exit();}
    if(was)worm_full_redraw=1;
}

/* индекс зажатого триггера в STEP SEQUENCER (U.hold); -1 если не зажат или REC выключен */
static int trig_idx(void){if(U.live&&W.run&&W.cur>=0)return -1;
 if(U.rec&&U.hold>=0&&U.sel>=0)return U.sel;
 return -1;}   /* микротайминг только в REC; вне REC OCT+/- меняют октаву как обычно */
/* микротайминг зажатого шага: сдвиг на d процентов шага (-100..100). Автоповтор при удержании OCT+/OCT-: сначала пауза, затем частота растёт, в конце шаг по 5%. */
#define MT_REP_DELAY 300u
static int mt_rep_dir,mt_rep_n;static uint32_t mt_rep_t;
static void mt_nudge(int d,int n){int ix=trig_idx();if(ix<0)return;step_t *s=&PT()->s[ix];int m=s->mt+d*n;if(m<-MT_MAX)m=-MT_MAX;if(m>MT_MAX)m=MT_MAX;
 worm_step_init(s);s->mt=(int8_t)m;U.lk=1;U.mt_i=ix;
 if(U.scr!=S_MT){U.mt_prev=U.scr;U.mt_tab=U.tab;U.scr=S_MT;U.tab=0;}
 worm_full_redraw=1;}
static void mt_rep_tick(void){if(!mt_rep_dir)return;
 if(!(U.hb&(1u<<(mt_rep_dir>0?1:0)))||trig_idx()<0){mt_rep_dir=0;return;}   /* кнопку или шаг отпустили */
 if((int32_t)(worm_ui_now-mt_rep_t)<0)return;
 mt_nudge(mt_rep_dir,mt_rep_n>=30?5:mt_rep_n>=14?2:1);mt_rep_n++;
 mt_rep_t=worm_ui_now+(mt_rep_n<4?80u:mt_rep_n<10?40u:20u);}   /* 80 -> 40 -> 20 мс; после 14 повторов шаг по 2%, после 30 — по 5% */
/* ---- LIVE режим: логика ---- */
static unsigned lm_rng=12345u;
static int lm_next(void){unsigned u=worm_store_bank_used();int o=worm_lm_order;
 if(o==2){int c=0,l[NPAT];for(int i=0;i<NPAT;i++)if(i!=W.slot&&(u&(1u<<i)))l[c++]=i;if(!c)return -1;lm_rng=lm_rng*1664525u+1013904223u;return l[(lm_rng>>16)%(unsigned)c];}
 for(int k=1;k<NPAT;k++){int m=(W.slot+k)&(NPAT-1);if(o==1||(u&(1u<<m)))return m;}return -1;}
static void lm_apply(int m){pat_do(m);lm_pend=-1;lm_age=0;}
static void lm_request(int m){if(m<0||m>=NPAT)return;if(m==W.slot){lm_pend=-1;return;}
 if(!W.run){lm_apply(m);return;}lm_pend=(int8_t)m;lm_pcnt=worm_lm_sw?1<<(worm_lm_sw-1):0;worm_store_prefetch(m);}
static void lm_tick(void){uint32_t b=worm_bar_count();int bi=worm_beat_idx();
 if(!W.run){lm_bar=b;lm_beat=-1;lm_age=0;if(lm_pend>=0)lm_apply(lm_pend);return;}
 int onbeat=bi>=0&&bi!=lm_beat,onbar=b!=lm_bar;lm_beat=bi;lm_bar=b;
 if(lm_pend>=0){if(worm_lm_sw==0){if(onbeat)lm_apply(lm_pend);}else if(onbar&&--lm_pcnt<=0)lm_apply(lm_pend);return;}
 if(onbar){int cb=lm_chain_bars();if(cb<=0){lm_age=0;return;}lm_age++;
  if(lm_age>=cb){int m=lm_next();if(m>=0)lm_apply(m);else lm_age=0;}else if(lm_age==cb-1){int m=lm_next();if(m>=0)worm_store_prefetch(m);}}}
static void lm_save_now(void){if(!worm_lm_dirty)return;if(!W.run)worm_store_lm_save();}   /* во время игры — позже (lights) */
static void lm_toggle(void){
 ui_rec_t0=0;U.edit_hold_t=0;U.lfo_hold_t=0;U.hold_op=0;U.hold_op_t=-1;   /* вход/выход LIVE: hold-таймеры (REC/EDIT/LFO/whites) не переживают границу — иначе после выхода сработают сами */
 if(!lm_on){if(U.scr==S_SET){U.scr=U.set_prev;U.tab=U.set_tab;}
  lm_pscr=U.scr;lm_ptab=U.tab;if(U.rec)seq_exit();U.live=0;U.hold=-1;U.hold_k=-1;U.sel=-1;U.map=0;U.tc=0;U.confirm=0;U.dest_show=0;rel_live();
  lm_on=1;lm_sel=0;lm_chan=0;lm_pend=-1;lm_age=0;lm_bar=worm_bar_count();lm_beat=-1;
  pat_do(0);   /* LIVE всегда открывается с A01 текущего банка сразу, даже во время игры: последний паттерн проекта не должен оставаться активным */
  worm_lfx_arm(1);to(S_LIVE);}
 else{lm_save_now();lm_on=0;lm_chan=0;lm_pend=-1;worm_lfx_arm(0);worm_lfx_reset();U.scr=lm_pscr;U.tab=lm_ptab;worm_full_redraw=1;}
 worm_full_redraw=1;}
static void lm_btn(int b){   /* EDIT / SEQ в LIVE; остальные кнопки меню (FX, ENV, LFO, ARP, REC) не работают */
 if(b==6){if(U.scr==S_LMAC){lm_save_now();to(S_LIVE);}else to(S_LMAC);}
 else if(b==11){if(U.scr==S_LSEQ){lm_save_now();to(S_LIVE);}else to(S_LSEQ);worm_lm_dirty=1;}
 worm_full_redraw=1;}
static int lm_scope(int own){if(own&&!worm_lm_own){worm_lm_pat=worm_lm_bank;worm_lm_own=1;}else if(!own&&worm_lm_own)worm_lm_own=0;return 1;}
static int lm_enc(int id,int d){
 if(U.scr==S_LIVE){if(id<NLM){worm_lm_turn(id,d);return 1;}if(id==6){int base=lm_pend>=0?lm_pend:W.slot;lm_request((base+(d>0?1:-1)+NPAT)&(NPAT-1));return 1;}return 0;}
 if(U.scr==S_LMAC){lm_set_t *S=worm_lm_active();
  if(id<NLM){lm_sel=id;int n=worm_lm_ntargets(),ix=worm_lm_find(S->id[id]);d=worm_lm_accel(id,d);if(ix<0)ix=d>0?-1:n;ix+=d;if(ix<0)ix=0;if(ix>=n)ix=n-1;
   S->id[id]=(int16_t)worm_lm_target(ix);if(S->id[id]<NPALL&&S->id[id]>=0&&worm_param_is_track(S->id[id]))S->trk[id]=(int8_t)(W.mid?NTRK+W.mpat:W.pat);else if(S->id[id]>=P_MVL&&S->id[id]<NPALL)S->trk[id]=(int8_t)(W.mid?NTRK+W.mpat:NTRK);else S->trk[id]=-1;
   if(!worm_lm_own)worm_lm_dirty=1;return 1;}
  if(id==6){lm_scope(d>0);worm_lm_dirty=1;return 1;}return 1;}
 if(U.scr==S_LSEQ){
  if(id==0||id==2){int v=worm_lm_sw+(d>0?1:-1);if(v<0)v=0;if(v>4)v=4;worm_lm_sw=(int8_t)v;}
  else if(id==1||id==3){int v=worm_lm_chain+(d>0?1:-1);if(v<0)v=0;if(v>8)v=8;worm_lm_chain=(int8_t)v;lm_age=0;}
  else if(id==4){int v=worm_lm_order+(d>0?1:-1);if(v<0)v=0;if(v>2)v=2;worm_lm_order=(int8_t)v;}
  worm_lm_dirty=1;return 1;}
 return 0;}
static int lm_fxkey(int i){switch(53+i){case 54:return LFX_R16;case 56:return LFX_R32;case 58:return LFX_R8;case 61:return LFX_REV;case 63:return LFX_TAPE;case 66:return LFX_FRZ;case 68:return LFX_LPF;case 70:return LFX_HPF;case 73:return LFX_CRU;case 75:return LFX_DUCK;}return -1;}
static void lm_key(int i,int dn){int m=krole(i),fx=lm_fxkey(i);
 if(fx>=0){worm_lfx_key(fx,dn);return;}
 if(!dn||m<0||m>15)return;
 if(U.scr==S_LMAC){lm_set_t *S=worm_lm_active();if(m<NLM)lm_sel=m;else if(m==15){S->id[lm_sel]=-1;S->trk[lm_sel]=-1;if(!worm_lm_own)worm_lm_dirty=1;}return;}
 if(lm_chan){if(m<NTRK)worm_trk_mute(m,!worm_trk_muted(m));else if(m>=12)worm_mtrk_mute(15-m,!worm_mtrk_muted(15-m));return;}
 if(U.scr==S_LIVE||U.scr==S_LSEQ)lm_request(m);}
static int xt_free_mem = -1;   /* последнее свободное значение DELAY TIME (RAM; в паттерне хранится одно значение XT) */
/* HOME в FX (DELAY): переключение TIME между делениями от темпа (0..9) и свободным временем (>=10) без скачка звука */
static void xt_toggle(void){
 const int xt = val(P_XT);
 if (xt < WORM_DLY_SYNC_N) {
  int nv = xt_free_mem;
  if (nv < WORM_DLY_FREE0) { float tm = 60.f / W.bpm * worm_dly_sync[xt < 0 ? 0 : xt]; while (tm > .5f) tm *= .5f;
   nv = WORM_DLY_FREE0 + (int)(117.f * logf(tm * 100.f) / 3.912f + .5f); if (nv < WORM_DLY_FREE0) nv = WORM_DLY_FREE0; if (nv > 127) nv = 127; }
  xt_free_mem = nv; wt(P_XT, nv);
 } else {
  const float tf = worm_delay_free(xt); xt_free_mem = xt;
  int best = 0; float bd = 1e30f;
  for (int i = 0; i < WORM_DLY_SYNC_N; i++) { float td = 60.f / W.bpm * worm_dly_sync[i]; while (td > .5f) td *= .5f;
   const float dd = fabsf(logf(td / tf)); if (dd < bd) { bd = dd; best = i; } }
  wt(P_XT, best);
 }
}
void worm_ui_button(int b,int dn){
 if(b==8){U.mt_home=dn&&U.rec&&U.scr==S_NOTE;if(U.scr==S_NOTE)worm_full_redraw=1;}   /* HOME в NOTE TRIG: вход/выход из обзора микротайминга */
 if(b>=0&&b<16){if(dn)U.hb|=1u<<b;else U.hb&=~(1u<<b);}
 if(!dn&&(b==0||b==1))mt_rep_dir=0;  /* held-биты (12=PLAY, 13=REC) */
 if(dn&&((b==7&&(U.hb&(1u<<8)))||(b==8&&(U.hb&(1u<<7))))){lm_toggle();return;}   /* HOME+GLO: вход/выход LIVE */
 if(lm_on){   /* LIVE: EDIT = редактор макросов, SEQ = время переключения; FX/ENV/LFO/ARP/REC не работают; OCT = банк (в редакторе — дорожка цели) */
  if(b==6||b==11){if(dn)lm_btn(b);return;}
  if(b==2||b==4||b==5||b==10){return;}
  if(b==13){U.hb&=~(1u<<13);return;}
  if(b==8){if(dn){lm_chan=!lm_chan;worm_full_redraw=1;}return;}   /* HOME: защёлка каналов/мьютов; повторное нажатие — обратно */
  if((b==0||b==1)&&dn&&!U.confirm){if(U.scr==S_LMAC){lm_set_t *S=worm_lm_active();int t=S->trk[lm_sel]+(b?1:-1);if(t<-1)t=NTRK+NMTRK-1;if(t>=NTRK+NMTRK)t=-1;S->trk[lm_sel]=(int8_t)t;if(!worm_lm_own)worm_lm_dirty=1;}
   else if(U.scr==S_LIVE){set_bank_safe((W.bank+(b?1:-1)+NBANK)&(NBANK-1));lm_pend=-1;lm_age=0;}return;}}
 if(dn&&b==8&&U.scr==S_FX&&U.tab==0){xt_toggle();worm_full_redraw=1;}   /* HOME в FX (стр. DELAY): sync <-> free время дилея */
 if(dn&&U.tc)U.tc_t0=worm_ui_now;                       /* нажатие продлевает Trig Condition */
 /* кнопки меню со страницами (FX/ENV/LFO): удержание -> hold_op (показать страницы на белых клавишах) */
 if(b==7&&!dn&&glo_back){glo_back=0;if(!U.hold_op&&U.scr==S_SET){confirm_cancel();U.scr=U.set_prev;U.tab=U.set_tab;worm_full_redraw=1;}}   /* GLO: короткое повторное нажатие (при отпускании) - назад на прежнее меню; удержание остаётся для страниц */
 if(b==2||b==4||b==5||b==7||b==10||b==11){ if(!dn){U.hold_op=0;U.hold_op_t=-1;} }
 /* LFO: короткое нажатие — меню LFO (при отпускании); удержание ~0.5 c — LFO MAP в текущем меню (меню НЕ открывается) */
 if(b==4&&!W.mid&&!drum_trk()){   /* ENV: двойной короткий тап — экран LINK (решение по отпусканию: длинный hold для страниц ENV не страдает) */
  if(dn)env_press_t=worm_ui_now;
  else if(worm_ui_now-env_press_t<250u){ if(U.scr==S_ENV&&worm_ui_now-env_dbl_t<400u){env_dbl_t=0;to(S_LNK);U.hold_op_t=0;return;} env_dbl_t=worm_ui_now; } }
 if(b==5){ if(dn){U.lfo_hold_t=worm_ui_now+1u;if(U.scr==S_LFO)U.hold_op_t=0;}   /* в меню LFO удержание показывает 1..8 на белых клавишах (как у других меню) */
  else{int tap=U.lfo_hold_t!=0&&!U.map;U.lfo_hold_t=0;if(U.map){U.map=0;worm_full_redraw=1;}else if(tap){if(U.scr!=S_LFO)to(S_LFO);}}   /* короткое нажатие открывает меню LFO; сам LFO 1..8 — удержание LFO + белая клавиша, повторный клик ничего не листает */
  return; }
 if(b==6&&!dn){int t=U.edit_hold_t;U.edit_hold_t=0;if(t&&!U.edit_used&&!U.edit_long)open_pick(S_PTN);U.edit_long=0;return;}   /* короткое нажатие EDIT (< 2 с) -> выбор паттерна */
 if(b==3&&!dn){U.sel_k=0;return;}   /* SEL больше не нужно держать: VOICES остаётся открытым до следующего нажатия */
 if(!dn&&b==13){const int t=ui_rec_t0!=0;ui_rec_t0=0;
  if(ui_rec_live){if(ui_rec_arm)ui_rec_arm=0;else if(t)rec_live_stop();}   /* удержание только что защёлкнулось — запись продолжается после отпускания; повторное нажатие — стоп */
  else if(t&&!lm_on)seq_toggle();                                          /* короткое нажатие: STEP SEQUENCER вход/выход */
  return;}
 if(b==9&&!dn){int lng=U.save_long;U.save_t0=0;U.save_long=0;   /* отпускание SAVE: короткое нажатие -> диалог (раньше эта ветка стояла ПОСЛЕ return для отпускания и не выполнялась никогда) */
  if(!lng){if(U.scr!=S_SAV&&U.scr!=S_ALG)U.prev=U.scr;U.sav_bank=U.save_bank;to(S_SAV);U.confirm=U.save_bank?6:2;}
  return;}
 if(!dn)return;  /* ниже — только нажатие */
 switch(b){
  case 12: /* PLAY/STOP — работает одинаково в любом режиме; HOME+PLAY — меню BPM */
   if(U.hb&(1u<<8)){if(lm_on&&U.scr==S_MET)to(S_LIVE);else to(S_MET);break;}
   if(W.run){rec_live_stop();worm_stop();}          /* STOP: выйти из Live Record (иначе белые клавиши продолжают писать ноты) */
   else{U.sel=-1;worm_play();}           /* PLAY запускает воспроизведение */
   break;
  case 13: /* REC: короткое нажатие — STEP SEQUENCER (по отпусканию); удержание > 0.4 с — запись на лету, остаётся после отпускания */
   if(ui_rec_live){ui_rec_t0=worm_ui_now+1u;ui_rec_arm=0;}   /* повторное нажатие во время записи: стоп по отпусканию */
   else{ui_rec_t0=worm_ui_now+1u;ui_rec_live=0;ui_rec_arm=0;}
   break;
  case 11: /* SEQ — настройка секвенсора; SEQ при зажатом HOME — EUCLID */
   if(U.hb&(1u<<8))to(S_EUCL);else to(S_SPG);
   U.hold_op_t=0;break;
  case 2: /* FX — настройка эффектов (удержание: страницы) */
   if(W.mid)break;   /* у MIDI-дорожки нет звука */
   to(S_FX);U.hold_op_t=0;break;
  case 4: /* ENV — Envelope; страницы OSC1 / OSC2 / FREE — удержание ENV + белая клавиша (ENV фильтров — на страницах FLT); двойной клик — экран LINK */
   if(W.mid||drum_trk())break;   /* FM-DRUM / MD: ENV голоса нет (огибающая — в движке), кнопка неактивна */
   if(U.scr!=S_ENV){to(S_ENV);U.env=0;}   /* страницы ENV (OSC1 / OSC2 / FREE) — удержание ENV + белая клавиша; повторный клик ничего не листает */
   U.hold_op_t=0;break;
  case 6: /* EDIT — в REC: Trig Condition; вне REC: банки паттернов (короткое нажатие). Удержание ~0.5 c -> паттерны (S_PTN). EDIT+GLO: очистить automation трека; EDIT+OCT-: очистить automation меню */
   U.edit_hold_t=worm_ui_now+1u;U.edit_used=0;U.edit_long=0;   /* начало удержания EDIT: отпустили раньше 2 с -> паттерны, 2 с -> банки */
   if(U.hb&(1u<<7)){worm_aut_clear_trk(W.pat);say(MK_DONE,0,80);U.edit_used=1;U.edit_hold_t=0;break;}   /* EDIT+GLO: удалить вращение всех ручек трека */
   if(U.hb&(1u<<0)){int w[4];widgets(w);for(int i=0;i<4;i++)if(w[i]>0)worm_aut_clear_param(W.pat,w[i]);say(MK_DONE,0,80);U.edit_used=1;U.edit_hold_t=0;break;}   /* EDIT+OCT-: удалить вращение ручек текущего меню */
   if(U.rec){if(U.tc&&U.scr==S_NOTE&&U.tab==0){U.tc=0;}else{U.tc=1;U.tc_t0=worm_ui_now;to(S_NOTE);U.tab=0;}worm_full_redraw=1;U.edit_used=1;U.edit_hold_t=0;break;}   /* EDIT: окно TRIG (RETRIG + COND) вкл/выкл */
   break;   /* паттерны/банки откроются при отпускании (короткое) или через 2 с удержания */
  case 7: /* GLO — глобальные настройки: AUDIO (Output) / MIDI (пусто); страницы — как у других меню (удержание) */
   if(U.hb&(1u<<6))break;   /* EDIT+GLO — очистка automation, не меню */
   glo_back=(U.scr==S_SET);if(U.scr!=S_SET){U.set_prev=U.scr;U.set_tab=U.tab;}to(S_SET);U.hold_op_t=0;break;
  case 10: /* ARP — настройка арпеджио (удержание: страницы; звуковой ARP: стр. 2 = ARP>MIDI) */
   to(S_ARP);U.hold_op_t=0;break;
  case 3: /* SEL: нажатие открывает VOICES (каналы), повторное — назад; в VOICES белые клавиши выбирают канал, HOME+клавиша — MUTE */
   if(U.scr==S_VOX){to(U.sel_prev);}else{U.sel_prev=U.scr;U.sel_k=0;to(S_VOX);}break;
  case 8: /* HOME: в секвенсоре — переключить EUCLID (SEQ -> HOME) */
   if(U.scr==S_SPG)to(S_EUCL);else if(U.scr==S_EUCL)to(S_GRIDSZ);else if(U.scr==S_GRIDSZ)to(S_SPG);
   break;
  case 9: /* SAVE: короткое — паттерн; HOME+SAVE вне REC — банк; удержание 2 с — пресет (pop-up в worm_ui_lights) */
   if(dn){U.save_t0=worm_ui_now+1u;U.save_long=0;U.save_bank=(!U.rec&&(U.hb&(1u<<7)))?1:0;}   /* GLO+SAVE: банк (HOME+SAVE оставлен режиму обновления) */
   break;
  case 0: case 1:                       /* OCT- (НЕТ) / OCT+ (ДА) */
   if(U.confirm&&U.scr!=confirm_scr(U.confirm)){confirm_cancel();break;}   /* подтверждение чужого экрана (ушли без to()) — только отмена */
   if(U.confirm){ /* активный диалог подтверждения: ДА=OCT+, НЕТ=OCT- */
    if(b==0&&U.confirm==7){W.theme=(int8_t)col_old;worm_full_redraw=1;}   /* COLOR: отмена — вернуть прежнюю схему */
    if(b==1){ /* OCT+ = ДА/применить */
     if(U.confirm==1){setv(P_OA,U.pending_oa);to(S_OSC);}  /* применить алгоритм */
     else if(U.confirm==6){if(W.run){sv_pend|=2;say(MK_WAIT,0,80);}else say_save(MK_BANK,W.bank,80,worm_store_bank_save(W.bank));}   /* HOME+SAVE: только банк */
     else if(U.confirm==7){W.theme=(int8_t)U.pending_col;proj_save_later();worm_full_redraw=1;}   /* COLOR: применить схему и запомнить в проекте */
      else if(U.confirm==8){W.pg_nodup=(int8_t)U.pending_usb;proj_save_later();}   /* PAGE DUP: применить и запомнить в проекте */
     else if(U.confirm==9){W.usb_local=(int8_t)U.pending_usb;}   /* SPEAKER: MUTED WHEN USB / ALWAYS ON */
     else if(U.confirm==10){W.midi_in_ch=(int8_t)U.pending_usb;for(int t=0;t<NTRK;t++)worm_synth_off_trk(t);proj_save_later();}   /* MIDI IN: выбранный трек / по каналу; отпустить ноты, зависшие в старом режиме */
     else if(U.confirm==11){memcpy(worm_midi_in_map,route_pend,NTRK);for(int t=0;t<NTRK;t++)worm_synth_off_trk(t);proj_save_later();}
      else if(U.confirm==12){worm_lang_ru=(uint8_t)U.pending_usb;proj_save_later();worm_full_redraw=1;}   /* LANGUAGE: EN/RU, по умолчанию EN */   /* IN ROUTE: применить роутинг; отпустить ноты, зависшие под старым */
     else if(U.confirm==13){W.sync=(int8_t)U.pending_usb;worm_sync_apply();proj_save_later();}   /* MIDI SYNC: OFF/ON, запомнить в проекте */
     else if(U.confirm==5){W.usb_mode=(int8_t)U.pending_usb;}   /* USB: MASS STORAGE / AUDIO+MIDI (переключение в app.c) */
     else if(U.confirm==4){W.usb_host=(int8_t)U.pending_usb;}   /* USB MIDI: COMPUTER / EXTERNAL (хост) */
     else if(U.confirm==3){W.usb_out=(int8_t)U.pending_usb;}   /* переключить USB-аудио выход (MASTER / TRK 1-3 / TRK 4-6 / FX) */
     else if(W.run){sv_pend|=1;say(MK_WAIT,0,80);}else {int rc=worm_store_bank_save(W.bank);worm_store_proj_save();say_save(MK_PAT,W.bank*NPAT+W.slot,80,rc);}   /* сохранить паттерн + настройки треков/BPM */
    }
    if(U.scr==S_SET){U.scr=U.set_prev;U.tab=U.set_tab;worm_full_redraw=1;}   /* GLO: OCT+ применить / OCT- отмена -> сразу назад на последнее меню */
    if(U.scr==S_SAV||U.scr==S_ALG)to(b==1&&U.confirm==1?S_OSC:U.prev);   /* закрыть диалог */
    U.confirm=0;
   } else if(b==1&&U.scr==S_SET&&U.tab==1){worm_midi_panic();say(MK_DONE,0,80);}
   else if(trig_idx()>=0){ /* зажат триггер: OCT+/- двигает шаг по времени (microtiming); удержание кнопки — автоповтор с разгоном */
    mt_nudge(b?1:-1,1);mt_rep_dir=b?1:-1;mt_rep_n=0;mt_rep_t=worm_ui_now+MT_REP_DELAY;}   /* GLO > MIDI: OCT+ = PANIC (All Notes Off на каналах MIDI-дорожек) */
   else {
    U.oct+=(b?1:-1);if(U.oct<-2)U.oct=-2;if(U.oct>2)U.oct=2;
   }
   break;
  default: break;                       /* остальные кнопки: пока не назначены */
 }
}
/* Клавиши: белые F3..G5 = шаги 0..15; чёрные F#3/G#3/A#3/C#4 = OP1..OP4 (16..19).
 * Прочие чёрные (D#4/F#4/G#4/A#4/C#5/D#5) = -1: вне REC — обычные ноты, в REC — неактивны. */
/* нота в выбранной гамме (GSC/GRT)? SCALE=0 (хроматика) — все активны. Для synth-режима: подсветка LED + неактивные клавиши */
static int scale_ok(int n){int sc=W.p[P_GSC];if(sc<=0)return 1;if(sc>7)sc=7;const int r=((n-W.p[P_GRT])%12+12)%12;
 for(int k=0;k<worm_scale_n[sc];k++)if(worm_scale_iv[sc][k]==r)return 1;return 0;}
static int krole(int i){int pc=(53+i)%12;static const uint8_t blk[5]={1,3,6,8,10};int b=-1;for(int k=0;k<5;k++)if(pc==blk[k])b=k;
 if(b<0){int w=0;for(int k=0;k<i;k++){int q=(53+k)%12;int bl=0;for(int t=0;t<5;t++)if(q==blk[t])bl=1;if(!bl)w++;}return w;}
 switch(53+i){case 54:return 16;case 56:return 17;case 58:return 18;case 61:return 19;}return -1;}
/* отпустить все удерживаемые живые ноты ДО смены дорожки (иначе нота «зависнет»: сменится получатель, в который уйдёт отпускание) */
static void rel_live(void){for(int i=0;i<27;i++)if(U.lv[i]>=0){worm_live_off(U.lv[i]);U.lv[i]=-1;}}
/* после смены дорожки: страница, на которую вернёмся по отпусканию SEL, должна существовать у нового типа дорожки */
static void fix_prev(void){int s=U.sel_prev;if(W.mid){if(s==S_OSC||s==S_AMP||s==S_FLT||s==S_ENV||s==S_FX)U.sel_prev=S_NOTE;}else if(s==S_MID||s==S_MCC||((s==S_FLT||s==S_ENV)&&drum_trk()))U.sel_prev=S_NOTE;}
/* OP6 / PIT / GLO2 при удержанном объекте: канал (VOICES), паттерн (выбор паттерна), шаг (STEP SEQ). 1 = обработано */
static int clip_key(int i){const int op=i==KEY_OP6?0:i==KEY_PIT?1:2;
 if(U.scr==S_VOX&&ui_chold>=0){const int ch=ui_chold,n=ch;
  if(op==0){worm_clip_ch_copy(ch);say(MK_COPY,n,60);}
  else if(op==1){if(worm_clip_ch_paste(ch)<0)say(MK_NOPE,n,60);else say(MK_PASTE,n,60);}
  else{worm_clip_ch_clear(ch);say(MK_CLR,n,60);}
  worm_full_redraw=1;return 1;}
 if(U.scr==S_PTN&&ui_phold>=0){const int m=ui_phold;ui_pact=1;pick_touch();
  if(op==0){if(worm_clip_pat_copy(m)<0)say(MK_ERR,0,60);else say(MK_COPY,1000+m,60);}
  else if(op==1){if(!worm_clip_has(2))say(MK_NOPE,1000+m,60);else if(worm_clip_pat_paste(m)<0)say(MK_FULL,0,80);else say(MK_PASTE,1000+m,60);}
  else{if(worm_clip_pat_clear(m)<0)say(MK_FULL,0,80);else say(MK_CLR,1000+m,60);}
  worm_full_redraw=1;return 1;}
 if(U.rec&&!U.live&&U.hold>=0){step_t *s=sel();if(!s)return 1;const int n=2000+U.sel;U.lk=1;   /* U.lk: отпускание шага не переключит триггер */
  if(op==0){worm_clip_step_copy(s);say(MK_COPY,n,60);}
  else if(op==1){if(worm_clip_step_paste(s)<0)say(MK_NOPE,n,60);else say(MK_PASTE,n,60);}
  else{worm_clip_step_clear(s);say(MK_CLR,n,60);}
  worm_full_redraw=1;return 1;}
 return 0;}
void worm_ui_key(int i,int dn){int n=53+i+12*U.oct;int m=krole(i);
 if(dn&&U.tc)U.tc_t0=worm_ui_now;                       /* любое нажатие продлевает Trig Condition */
 if(dn&&U.map){ /* LFO MAP: белые клавиши 1-8 выбирают LFO для привязки */
  if(m>=0&&m<NLFO){U.map_lfo=m;U.lfo=m;U.map_di=0;}
  return;}
 if(!dn&&i==ui_chold_i){ui_chold=-1;ui_chold_i=-1;}   /* отпустили удержанный канал */
 if(!dn&&U.scr==S_PTN&&ui_phold>=0&&m==ui_phold){int q=ui_phold;ui_phold=-1;if(!ui_pact){pat_request(q);U.hold=-1;U.lk=0;to(U.pick_prev);worm_full_redraw=1;}else pick_touch();return;}   /* паттерн: переключение по отпусканию, если не было COPY/PASTE/CLEAR */
 if(dn&&(i==KEY_OP6||i==KEY_PIT||i==KEY_GLO2)&&clip_key(i))return;
 if(dn&&!lm_on&&!U.confirm&&!U.hold_op&&(U.hb&(1u<<8))&&m>=0&&(m<NTRK||(m>=12&&m<=15))&&U.scr!=S_BANK&&U.scr!=S_PTN){
  if(m<NTRK)worm_trk_mute(m,!worm_trk_muted(m));else worm_mtrk_mute(15-m,!worm_mtrk_muted(15-m));return;}   /* HOME+шаг: MUTE дорожки (1-6 = T1-T6, 13-16 = M4..M1) */
 if(dn&&((U.hb&(1u<<3))||(U.scr==S_VOX&&!lm_on))){ /* VOICES (SEL): белые клавиши выбирают дорожку: у каждой СВОЯ секвенция (W.pats[дорожка]) и свой голос */
  if(m>=0&&m<NTRK){rel_live();worm_select_track(m);U.chan=m;U.sel=-1;U.hold=-1;U.lk=0;U.sel_k=1;fix_prev();ui_chold=m;ui_chold_i=i;U.tc=0;if(U.scr==S_NOTE)U.tab=0;}   /* смена канала: RETRIG-подменю не переезжает на другой канал — возврат на NOTE TRIG по умолчанию */
  else if(m>=12&&m<=15){rel_live();worm_select_mtrack(15-m);U.sel=-1;U.hold=-1;U.lk=0;U.sel_k=1;fix_prev();ui_chold=NTRK+15-m;ui_chold_i=i;U.tc=0;if(U.scr==S_NOTE)U.tab=0;}   /* M1..M4 = клавиши шагов 16/15/14/13 */
  return;}
 if(lm_on){lm_key(i,dn);return;}   /* LIVE: белые = паттерны (HOME: мьюты), чёрные = эффекты */
 if(dn&&U.scr==S_SET&&U.tab==7&&m>=0&&m<6){route_row=m;if(U.confirm!=11){memcpy(route_pend,worm_midi_in_map,NTRK);U.confirm=11;}worm_full_redraw=1;return;}   /* IN ROUTE: белая клавиша = строка трека */
 if(!dn){if(U.lv[i]>=0){worm_live_off(U.lv[i]);U.lv[i]=-1;}
  if(m>=16&&m<=19){U.hold_op=0;U.hold_op_t=-1;}        /* отпустили OP1-OP4 */
  /* отпустили шаг: если не было parameter lock — toggle триггер */
  if(U.hold==m&&m>=0&&m<16){if(!U.lk){step_t *s=sel();if(s)worm_step_toggle(s);}U.hold=-1;U.lk=0;U.hold_t0=0;}
  if(U.hold_k==m&&m>=0&&m<16){U.hold_k=-1;U.lk=0;}   /* обычный режим: сброс зажатого триггера после p-lock пресета */
  return;}
 if(m>=16&&m<=19){
  if(U.rec||(U.hb&(1u<<8))){U.hold_op_t=0;op_menu(m-16);return;}  /* OP1-4: меню в REC или при HOME */
  /* иначе — обычная чёрная нота (режим синтезатора) */
  if(!U.rec&&(W.mid||scale_ok(n))){U.lv[i]=n;worm_live_on(n,100);}   /* synth-режим: клавиши вне гаммы неактивны (MIDI-дорожка — без ограничений) */
  return;}
 if(U.rec&&!U.live&&(i==KEY_MONO||i==KEY_POLY)){ /* STEP SEQUENCER (не Live Record: там чёрные клавиши не листают страницы): MONO = страница шагов назад, POLY = вперёд — «на горячую», в том числе при зажатом шаге */
  if(dn){int pg=W.p[P_GPG],v=vp()+1+(i==KEY_POLY?1:-1);if(v<1)v=1;if(v>pg)v=pg;
   if(v!=vp()+1){setv(P_GVP,v);if(U.hold>=0)U.lk=1;worm_full_redraw=1;}}   /* U.lk: отпускание зажатого шага после смены страницы не переключает триггер */
  return;}
 if(m<0){ /* чёрная нота (не OP): вне REC — обычная нота, в REC — неактивна */
  if(!U.rec&&(W.mid||scale_ok(n))){U.lv[i]=n;worm_live_on(n,100);}   /* synth-режим: клавиши вне гаммы неактивны (MIDI-дорожка — без ограничений) */
  return;}
 if(U.scr==S_BANK||U.scr==S_PTN){ /* белые клавиши: банки (0..7) / паттерны (0..15) — моментальное переключение */
  if(U.scr==S_BANK&&m>=0&&m<NBANK){set_bank_safe(m);to(U.pick_prev);worm_full_redraw=1;return;}   /* банк: сразу, и назад в меню */
  if(U.scr==S_PTN&&m>=0&&m<NPAT){ui_phold=m;ui_pact=0;pick_touch();return;}   /* паттерн: удержание + OP6/PIT/GLO2 = COPY/PASTE/CLEAR; отпускание без них — выбор (в очередь до границы такта) */
  pick_touch();return;}
 if(U.hold_op){ /* удержание OP: белая клавиша переключает страницу (как раньше PIT/GLO/MONO/POLY) */
  if(m<ntabs()){if(U.scr==S_SPG)W.p[P_GVP]=m+1;   /* SEQ+клавиша: страница секвенсора */
   else if(U.scr==S_ENV)U.env=m;else{U.tab=m;confirm_cancel();if(U.scr==S_LFO)U.lfo=m;}}
  return;}
 if(U.rec){ /* STEP SEQUENCER / Live Record */
  if(U.live){ /* Live Record: белая клавиша = нота, пишется в текущий шаг (по бегущему курсору) */
   int st=W.cur>=0?W.cur:0;step_t *s=&PT()->s[st];
   put(s,n);                       /* записать наигранную ноту в текущий шаг */
   /* QUANT (NOTE TRIG 3): OFF — сохраняем как играли (реальный mTime), ON — ставим ноту на ближайшую границу шага.
    * CHORD в банке остаётся, но ручки на экране больше нет. */
   s->mt=(int8_t)(W.mid?worm_rec_mt_midi(W.mpat,W.p[P_RS0]!=0):worm_rec_mt(W.pat,W.p[P_RS0]!=0));
   U.lv[i]=n;worm_live_on(n,100);  /* и услышать её */
   return;
  }
  /* STEP SEQUENCER: белая клавиша = выбор шага (для trigger/parameter lock) */
  U.hold=m;U.lk=0;U.sel=vp()*16+m;U.hold_t0=worm_ui_now+1u;
  return;
 }
 /* обычный режим: белая клавиша = нота (не трогаем U.sel — иначе knob-ы прыгают на шаг) */
 U.hold_k=m;if(W.mid||scale_ok(n)){U.lv[i]=n;worm_live_on(n,100);}}
