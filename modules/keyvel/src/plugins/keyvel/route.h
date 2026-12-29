/* HK beta 30 standard firmware. Temporary first-page locks based on seq/plk.c and
   kennel/kn_midi.c (Hundekraft, xoza, tencur). GPL-3.0-or-later. */
extern volatile uint8_t kn_kbarea_shown;
#ifndef HOST_VEL
#define VSLOT (*(volatile int *)0xFF8016D4 & 7)
#define VMODE (*(volatile int *)0xFF907D58)
#define VT(s,g) (((volatile int *)((g)==2?0xFF801754:(g)?0xFF801734:0xFF8016E4))[s])
#define VW(s,g) ((volatile int16_t *)(((g)==2?0xFF8015C4:(g)?0xFF801444:0xFF8013C4)+16*(s)))
#define VR(t,g,k) ((const int16_t *)((g)?0x01DE5C50+(t)*48+(k)*6:0x01DE5890+(t)*64+(k)*8))
#define VFX(s,g) (((int (*)(int))((g)==2?0x0196725C:0x0196727C))(s))
#define VDSLOT (*(volatile int *)0x01AAAC10)
#endif
static struct {int live,s,g,k,t,owner,base,last;} lockv;
static uint32_t heldv;
static void restorev(void){
 if(!lockv.live)return;
 lockv.live=0;
 int s=lockv.s,g=lockv.g,k=lockv.k;
 volatile int16_t *w=VW(s,g);
 if(VT(s,g)==lockv.t&&w[4]==lockv.owner&&w[k]==lockv.last)w[k]=lockv.base;
}
static const char *whyv;
static int applyv(int dest,int value){
 restorev();
 int drum=KV_BANK==1;
 whyv="play keys";
 if(!heldv||VMODE!=drum||dest<(drum?5:1)||dest>8)return 0;
 int s=drum?(KV_DRUM_SLOT&7):VSLOT,g=drum?2:dest>4,k=(dest-1)&3,t=VT(s,g);
 whyv="slot changing";
 if(s!=(drum?VDSLOT:(op1_current_slot()&7)))return 0;
 whyv="enable fx";
 if(g&&!VFX(s,g))return 0;
 whyv="unknown engine";
 if(t<0||t>(g?15:31))return 0;
 volatile int16_t *w=VW(s,g);
 int lo=0,hi=32767;
 // Iter hosts HK synths (including Bloodmoon). Their first four words are Q15.
 if(g||t!=14||w[4]<=0x5300||w[4]>0x533f){
  const int16_t *r=VR(t,g,k);
  whyv="linked parameter";
  if(!g&&r[3]!=0&&r[3]!=1)return 0;
  lo=r[0];hi=r[1];
 }
 whyv="parameter range";
 if(hi<=lo||w[k]<lo||w[k]>hi)return 0;
 lockv.s=s;lockv.g=g;lockv.k=k;lockv.t=t;lockv.owner=w[4];
 lockv.base=w[k];lockv.last=lo+(hi-lo)*value/127;
 lockv.live=1;w[k]=lockv.last;return 1;
}
/* The standard Keyboard Area owns T1 (Scale), T2, T3 and T4.
   Let it handle the mode press and the queued 2 s reload. Before the first overlay pass,
   suspend its current tab until a mode key returns control. */
static volatile int velocity_page; /* 0 closed, 1 synth, 2 drum */
static volatile int suspended, pending;
static unsigned vp_held;
static void close_velocity(int resume){
 if(!velocity_page)return;
 velocity_page=0;
 if(resume&&suspended&&!kn_kbarea_shown)kn_kbarea_shown=suspended;
 suspended=0;
 vp_push(-2);
 op1_screen_redraw();
}
/* Keyvel (15) runs before the native Keyboard Area (20). Keep the
   pending key until release for the two-second preset reload. */
static void show_velocity(int c){
 if((c!=2&&c!=3)||velocity_page)return;
  /* Synth must also open when the optional HK Keyboard Area is disabled. */
  if(pending==c&&VMODE==c-2&&KV_BANK==c-2&&
     (c==2||kn_kbarea_shown==0)){
   suspended=kn_kbarea_shown;
   kn_kbarea_shown=0;
   vp_push(-1);
   velocity_page=c-1;

  }
}
/* With Keyboard Area off, R246 treats an unfiltered Shift+Synth/Drum
   press as reload immediately. Mirror HK kbarea.c's plain mode switch
   and two-second hold, but leave the native handler in charge if loaded. */
static int native_area;
static volatile int reload_arm, reload_queued;
static unsigned swallowed;
#ifndef HOST_VEL
#include "../../op1_keyfilter.h"
extern int kn_feature_count(void);
extern const op1_feature_t *kn_feature_at(int i);
#define VSHIFT (*(volatile uint8_t *)0x01DD7F78)
static void find_area(void){
 native_area=0;
 for(int i=0;i<kn_feature_count();i++){
  const op1_feature_t *f=kn_feature_at(i);
  if(!f||!f->name||!f->input)continue;
  const char *p=f->name,*q="kbarea";
  while(*p && *p==*q){p++;q++;}
  if(!*p&&!*q){native_area=1;break;}
 }
}
static void plain_mode(int c){
 uint8_t old=VSHIFT;
 VSHIFT=0;
 ((void (*)(int,int))0x019B6C74)(c,1);
 VSHIFT=old;
}
#endif
static void service_reload(void){
 int c=reload_arm;
 if(!c || reload_queued)return;
 if(!VSHIFT){reload_arm=0;return;}
 if(op1_key_held_ms(c)<2000)return;
 if(reload_arm!=c)return;
 reload_queued=c;
 if(!op1_key_push(c,1)){reload_queued=0;reload_arm=0;}
}
static int inputv(const op1_input *in){
 int c=in->code,key=in->type==OP1_IN_KEY;
 if(!native_area && key){
  if((c==2||c==3)&&in->pressed&&reload_queued==c){
   reload_queued=0;
   int deliberate=reload_arm==c&&in->shift&&(swallowed&(1u<<c));
   reload_arm=0;
   if(!deliberate)return 1; /* released before the queued event */
   swallowed&=~(1u<<c);
   pending=0;close_velocity(0);restorev();
   op1_toast("preset reloaded");
   return 0;
  }
  if(!in->shift||c==0x26||(in->pressed&&c!=reload_arm))reload_arm=0;
  if((c==2||c==3)&&in->pressed&&(swallowed&(1u<<c)))return 1;
 }
 /* Close without resuming the suspended Keyboard Area. Forward the
    original T key to the instrument, including its normal Shift behaviour. */
 if(key&&in->pressed&&c>=6&&c<=9&&(velocity_page||pending==2||pending==3)){
  int opening=pending;
  pending=0;
  if(opening==2)kn_kbarea_shown=0;
  close_velocity(0);
  restorev();
  return 0;
 }
 if(key&&in->pressed&&(c<=5||c==21||c==43||c==44)){
  int was_open=velocity_page||kn_kbarea_shown;
  close_velocity(1);
  if(c==2||c==3)pending=(in->shift&&!was_open&&!pending)?c:-1;
  else pending=0;
 }
 if(!native_area&&key&&(c==2||c==3)&&in->pressed&&in->shift){
  restorev();
  swallowed|=1u<<c;
  if(VMODE!=c-2||KV_BANK!=c-2)plain_mode(c);
  if(VMODE==c-2&&KV_BANK==c-2)reload_arm=c;
  return 1;
 }
 if(key&&(c==2||c==3)&&!in->pressed){
  show_velocity(c);
  if(velocity_page)op1_screen_redraw();
  pending=0;
  if(reload_arm==c)reload_arm=0;
  if(swallowed&(1u<<c)){swallowed&=~(1u<<c);return 1;}
 }
 if(key&&c>=59&&c<=62){
  unsigned bit=1u<<(c-59);
  if(!in->pressed&&(vp_held&bit)){vp_held&=~bit;return 1;}
  if(velocity_page&&in->pressed){restorev();vp_held|=bit;vp_push(c-59);return 1;}
 }
 if(velocity_page&&in->type==OP1_IN_KNOB&&(unsigned)c<4){
  restorev();vp_turn(c,in->delta);return 1;
 }
 if(in->type==OP1_IN_KEY&&((c>=13&&c<=15)||(c>=22&&c<=32)||(c>=39&&c<=42)||(c>=48&&c<=53))){
  uint32_t bit=1u<<(c>=48?c-30:c>=39?c-25:c>=22?c-19:c-13);
  if(in->pressed)heldv|=bit;else heldv&=~bit;
  if(!heldv)restorev();
  return 0;
 }
 if(in->type==OP1_IN_KNOB||in->pressed)restorev();
 return 0;
}
