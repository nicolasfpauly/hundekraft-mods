/* standard HK DrumSampler. GPL-3.0-or-later. */
#include "classic_choke.h"
#ifndef KC_TEST
#define LAST_DRUM (*(volatile int *)0xFF801044)
extern uint32_t op1_drum_synth_patch_busy(void);
#endif
static int drum_page(int mode,int screen,int shift){
 int s=KC_SLOT;
 return mode==1&&screen==0x17&&shift&&!kn_kbarea_shown&&
  (unsigned)s<8&&s==(KV_DRUM_SLOT&7)&&!op1_drum_synth_patch_busy()&&
  KC_OBJ(s)&&KC_V(0)[0]==0x0190FAC4u;
}
static int residue[2],previous=-1;
static int drum_input(const op1_input *e){
 static unsigned held;
 int push=e->type==OP1_IN_KEY,k=e->code-(push?0x3b:0);
 if((!push&&e->type!=OP1_IN_KNOB)||(unsigned)k>=4)return 0;
 if(push&&!e->pressed){
  int mine=(held>>k)&1;held&=~(1u<<k);return mine;
 }
 if(!drum_page(e->mode,e->screen,e->shift))return 0;
 if(push)held|=1u<<k;
 /* Don't pass hidden edits through to the stock page. */
 if(k>=2)return 1;
 int s=KC_SLOT,p=LAST_DRUM;
 if((unsigned)s>=8)return 1;
 if((unsigned)p>=24)p=0;
 if(previous!=s*24+p){previous=s*24+p;residue[0]=residue[1]=0;}
 int g=kc_groups[s][p];
 if(push){
  residue[k]=0;
  if(!k)kc_group(s,p,g?0:remembered[s][p]?remembered[s][p]:1);
  else if(g){
   bypass_mask[s]^=1u<<g;
   char key[]="gb0";key[2]+=s;
   op1_setting_set_later("expression",key,bypass_mask[s]);
  }
 }else{
  int a=residue[k],d=e->delta;
  if((a<0&&d>0)||(a>0&&d<0))a=0;
  a+=d;residue[k]=a%1024;int move=a/1024;
  if(!move)return 1;
  if(!k){
   p=(p+move+48)%24;
   op1_drum_select_key(p);previous=s*24+p;residue[1]=0;
  }else{
   int next=g+move;
   kc_group(s,p,next<0?0:next>4?4:next);
  }
 }
 op1_screen_redraw();return 1;
}
#include "keyboard.h"
static void drum_draw(void *r){
 int s=KC_SLOT,p=LAST_DRUM;
 if((unsigned)s>=8)return;
 if((unsigned)p>=24)p=0;
 kb_cover(r);
 draw_keys(r,op1_panel_rows(r),p,kc_groups[s],bypass_mask[s]);
}
