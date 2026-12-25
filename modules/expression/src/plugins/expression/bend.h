/* Experimental synth arrow bend, HK 3.4 beta 25.
   Voice target layout from Hundekraft kennel/kn_tune.c, TN_TARGET[6].
   Alter live voice targets only, never the tuning table or the preset.
   GPL-3.0-or-later */
#ifndef TARGETS
#define TARGETS ((volatile int32_t *)0xFF8012D4)
#endif
static volatile int span=12;
static volatile unsigned char held_arrow[2];
static int32_t original[6],written[6];
static unsigned owned;
static int keys[6];
static int step;
static const int32_t ratio[193]={
#include "ratio.inc"
};
static void bend_tick(const op1_beat_t *beat){
 (void)beat;
 int direction=(held_arrow[1]==2)-(held_arrow[0]==2);
 int goal=MODE==0?direction*span*4:0;
 if(!goal&&!step&&!owned)return;
 if(MODE!=0)step=0;
 else if(step<goal)step++;
 else if(step>goal)step--;
 for(int v=0;v<6;v++){
  unsigned bit=1u<<v;
  int32_t now=TARGETS[v];
  int key=op1_tune_key(v);
  if((owned&bit)&&(now!=written[v] || (key>=0 && key!=keys[v])))owned&=~bit; /* voice reallocated or retuned */
  if(!step||(!(owned&bit)&&key<0)){
   if((owned&bit)&&now==written[v])TARGETS[v]=original[v];
   owned&=~bit;
   continue;
  }
  if(now<=0)continue;
  if(!(owned&bit)){original[v]=now;keys[v]=key;}
  int64_t val=((int64_t)original[v]*ratio[96+step]+(1<<26))>>27;
  int32_t next=val>2147483647?2147483647:val<1?1:(int32_t)val;
  if(TARGETS[v]!=now){owned&=~bit;continue;}
  written[v]=next; TARGETS[v]=next;owned|=bit;
 }
}
