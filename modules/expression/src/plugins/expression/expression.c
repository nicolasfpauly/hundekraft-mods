/* Standard HK 3.4 beta 25. Stock T2 check follows HK latch, pass-through
   play/porta scaling follows Sampler+. GPL-3.0-or-later */
#include "ui.h"
extern volatile uint8_t kn_kbarea_shown;
#define SH (*(volatile uint8_t *)0x01DD7F78)
#define MODE (*(volatile int *)0xFF907D58)
static int standard(void){
 const uint32_t *o=((const uint32_t *const *)0x01DF4E54)[0x16];
 return o && o[3]==0x0190EA14u;
}
static volatile int flip;
static int rem;
#include "bend.h"
#include "drum.h"
static int fine,white;
static void change_span(int n){
 span=n<1?1:n>24?24:n;
 op1_setting_set_later("expression","range",span);
 op1_screen_redraw();
}
static void boot(int id,int32_t arg){
 (void)arg;
 if(id==OP1_EV_BOOT_DONE){
  kc_load();
  kc_ready=op1_drum_bus_hook(kc_bus)==0;
  int n=op1_setting_get("expression","range",12);
  span=n>=1&&n<=24?n:12;
 }
 if(id==OP1_EV_NOTES_RESET||id==OP1_EV_MODE){
  for(int i=0;i<2;i++)if(held_arrow[i]==2)held_arrow[i]=3;
  previous=-1;fine=rem=0;
 }
 if(id==OP1_EV_BOOT_DONE) flip=op1_setting_get("expression","arrows",0)==1;
}
static int input_ex(const op1_input *e){
 if(drum_input(e))return 1;
 int c=e->code;
 if(e->type==OP1_IN_KEY && (c==0x24 || c==0x25)){
   volatile unsigned char *a=&held_arrow[c-0x24];
   if(e->pressed && !*a){
     if(e->mode!=0||kn_kbarea_shown||
       !((unsigned)e->screen<=22||(e->screen>=24&&e->screen<=30)||e->screen==40))return 0;
     if(!flip&&!e->shift)return 0; /* ordinary octave, leave to HK */
     *a=(flip!=!!e->shift)?2:1;
   }
   if(!*a)return 0;
   if(*a!=1){if(!e->pressed)*a=0;return 1;}
   /* Match release to the role at press time even when Shift changed.
      Same synchronous stock key dispatcher used by kbarea.c */
   uint8_t old=SH; SH=0;
   ((void (*)(int,int))0x019B6C74)(c,e->pressed);
   SH=old;
   if(!e->pressed)*a=0;
   return 1;
 }
 if(e->type==OP1_IN_KEY&&c==0x3D&&!e->pressed&&white){white=0;return 1;}
 if(e->mode||e->screen!=40||!e->shift||kn_kbarea_shown||!standard())return 0;
 if(e->type==OP1_IN_KEY&&c==0x3D&&e->pressed){
   white=1;fine=0;change_span(12);return 1;
 }
 if(e->type==OP1_IN_KNOB&&c==3){
   if((fine>0&&e->delta<0)||(fine<0&&e->delta>0))fine=0;
   fine+=e->delta;
   int move=fine/1024;fine%=1024;
   if(move)change_span(span+move);
   return 1;
 }
 if(e->type==OP1_IN_KNOB && c==2){
   rem+=e->delta;
   if(rem>=1024||rem<=-1024){
     flip=rem>0;rem%=1024;
     op1_setting_set_later("expression","arrows",flip);
     op1_screen_redraw();
   }
   return 1;
 }
 return 0;
}
static void draw_ex(void *r,int32_t screen){
 if(r&&drum_page(MODE,screen,SH)){drum_draw(r);return;}
 if(!r||screen!=40||!SH||MODE||kn_kbarea_shown||!standard())return;
 const volatile int16_t *w=op1_t2_words(OP1_SCREEN_SLOT);
 static const char *const pm[]={"POLY","MONO","LEGATO","UNISON"};
 int m=((w[4]-2048)*3+4092)/8184, p=w[5]/128;
 char s[5];kb_cover(r);
 line4(r,0,"PLAYMODE",pm[m<0?0:m>3?3:m],0);
 line4(r,1,"PORTAMENTO",p<=0?"OFF":p>=128?"MAX":digits3(s,p),0);
 line4(r,2,"ARROWS",flip?"PITCH":"OCTAVE",0);
 line4(r,3,"PITCH RANGE",digits3(s,span),0);
}
const op1_feature_t FEATURE_expression={.api=OP1_FEATURE_API,.name="expression",.priority=2000,.tick=bend_tick,.event=boot,.input=input_ex,.overlay=draw_ex};
