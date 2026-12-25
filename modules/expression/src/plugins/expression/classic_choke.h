/* standard HK, R246 DrumSampler only. GPL-3.0-or-later.
   Observe actual rendered hits, including sequenced ones. No patch writes.
   See kn_drum_declick.h (gate fade), sampedit.c and dp_voice.c (layout). */
#ifndef KC_TEST
#include "../../op1_bus.h"
#define KV_DRUM_SLOT (*(volatile int *)0xFF8016D8)
#define KC_VEL(i) (((volatile int16_t *)0xFF8012EC)[i])
#define KC_ACTIVE(i) (((volatile uint8_t *)0xFF801070)[i])
#define KC_SLOT (*(volatile int *)0x01AAAC10)
#define KC_OBJ(s) (((volatile uint32_t *)0x01CC10CC)[s])
#define KC_V(i) ((volatile uint32_t *)(0xFFB00000u+20u*(i)))
#define KC_PAD(i) (((volatile int32_t *)0xFF801334)[i])
#endif
static volatile uint8_t kc_groups[8][24];
static int kc_ready;
static volatile uint8_t bypass_mask[8];
static uint8_t remembered[8][24];
static void kc_key(char *k,int s,int row){k[2]+=s;k[3]+=row;}
static void kc_load(void){
 for(int s=0;s<8;s++){
  char key[]="gb0";key[2]+=s;
  bypass_mask[s]=op1_setting_get("expression",key,0)&30;
 }
 /* Keep v8 group keys so upgrading and rolling back preserve assignments. */
 for(int s=0;s<8;s++)for(int row=0;row<3;row++){
  char k[]="cg00";kc_key(k,s,row);
  uint32_t word=op1_setting_get("keyvel",k,0);
  for(int i=0;i<8;i++){
   unsigned g=(word>>(i*3))&7;
   kc_groups[s][8*row+i]=g<=4?g:0;
  }
 }
}
static int kc_group(int s,int p,int value){
 if(!kc_ready||(unsigned)s>=8||(unsigned)p>=24||s!=KC_SLOT||
    KC_V(0)[0]!=0x0190FAC4u||!KC_OBJ(s))return -1;
 if(value>=0&&value<=4&&kc_groups[s][p]!=value){
  if(kc_groups[s][p])remembered[s][p]=kc_groups[s][p];
  kc_groups[s][p]=value;
  int row=p/8,word=0;
  char k[]="cg00";kc_key(k,s,row);
  for(int i=0;i<8;i++)word|=kc_groups[s][8*row+i]<<(i*3);
  op1_setting_set_later("keyvel",k,word);
 }
 return kc_groups[s][p];
}
/* Per-voice ramps on the sampler velocity word. The stock gain is
   quadratic. A fresh hit always cancels the previous occupant's ramp. */
typedef struct {uint32_t block,obj;int pad,slot,left,step,level;} fade_state;
static fade_state fades[12];
static void kc_bus(int16_t *buf,int n){
 (void)buf;(void)n;
 int s=KC_SLOT;
 if(!kc_ready||(unsigned)s>=8||s!=(KV_DRUM_SLOT&7))return;
 uint32_t obj=KC_OBJ(s);
 if(!obj)return;
 int last[5]={-1,-1,-1,-1,-1};
 unsigned muted=bypass_mask[s];
 for(int i=0;i<12;i++){
  volatile uint32_t *v=KC_V(i);
  if(v[0]!=0x0190FAC4u||v[1]!=obj||v[4]!=1||!v[3]||!KC_ACTIVE(i))continue;
  unsigned p=KC_PAD(i);
  if(p>=24)continue;

  unsigned g=kc_groups[s][p];
  if(g&&!(muted&(1u<<g)))last[g]=p;
 }

 for(int i=11;i>=0;i--){
  volatile uint32_t *v=KC_V(i);
  fade_state *f=&fades[i];
  unsigned p=KC_PAD(i);
  if(!KC_ACTIVE(i)||v[0]!=0x0190FAC4u||v[1]!=obj||!v[4]||!v[3]||p>=24){
   f->left=0;continue;
  }
  if(v[4]==1||v[4]!=f->block+1||f->obj!=obj||f->slot!=s||f->pad!=(int)p)f->left=0;
  f->block=v[4];f->slot=s;f->obj=obj;f->pad=p;
  int g=kc_groups[s][p];
  int stop=(g&&last[g]>=0&&last[g]!=(int)p);
  if(stop&&!f->left){
   /* 64 frames @ 44100 Hz, including the final native gate block. */
   const int blocks=(50*441+320)/640; /* fixed 50 ms */

   f->level=KC_VEL(i);f->step=(f->level+blocks-1)/blocks;f->left=blocks;
  }
  if(f->left){
   f->level-=f->step;
   KC_VEL(i)=f->level>0?f->level:0;
   if(--f->left<=1){v[3]=0;f->left=0;}
  }
 }
}
