#include <assert.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#define KC_TEST
static int slot,pads[12],db[2][8][8],vel[12];
static uint32_t voices[12][5];
#define KC_SLOT slot
#define KV_DRUM_SLOT slot
#define KC_OBJ(s) (100u+(s))
#define KC_V(i) voices[i]
#define KC_PAD(i) pads[i]
static int op1_setting_get(char *f,char *k,int d){return db[k[1]=='b'][k[2]-48][k[1]=='b'?0:k[3]-48];}
static void op1_setting_set_later(char *f,char *k,int d){db[k[1]=='b'][k[2]-48][k[1]=='b'?0:k[3]-48]=d;}
#define KC_ACTIVE(i) 1
#define KC_VEL(i) vel[i]
typedef struct {int type,code,pressed,mode,screen,shift,delta;} op1_input;
enum {OP1_IN_KEY,OP1_IN_KNOB};
int last,kn_kbarea_shown;
#define LAST_DRUM last
int op1_drum_synth_patch_busy(void){return 0;}
void op1_drum_select_key(int p){last=p;}
void op1_screen_redraw(void){}
int op1_panel_rows(void*r){return 320;}
void kb_cover(void*r){}
#include "plugins/expression/drum.h"
static void turn(int k,int delta){
 op1_input e={OP1_IN_KNOB,k,0,1,23,1,delta};
 assert(drum_input(&e));
}
static void press(int k){
 op1_input e={OP1_IN_KEY,k+0x3b,1,1,23,1,0};
 assert(drum_input(&e));e.pressed=e.shift=0;assert(drum_input(&e));
}

static void voice(int i,int p,int blocks){
 vel[i]=32000;pads[i]=p;voices[i][0]=0x0190FAC4;voices[i][1]=KC_OBJ(slot);voices[i][3]=2;voices[i][4]=blocks;
}
int main(void){
 kc_ready=1;
 for(slot=0;slot<8;slot++){
  voice(0,0,2);
  for(int p=0;p<24;p++)assert(kc_group(slot,p,(slot+p)%5)==(slot+p)%5);
 }
 memset((void*)kc_groups,0,sizeof kc_groups);kc_load();
 for(slot=0;slot<8;slot++){
  voice(0,0,2);
  for(int p=0;p<24;p++)assert(kc_group(slot,p,-1)==(slot+p)%5);
 }
 slot=3;
 for(int a=0;a<5;a++)for(int b=0;b<5;b++){
  voice(0,0,7);voice(1,1,1);voice(2,1,9);voice(3,0,12);voices[3][1]++;
  voice(4,0,9);voices[4][0]=0;voice(5,25,1);voice(6,0,1);voices[6][3]=0;
  kc_group(slot,0,a);kc_group(slot,1,b);
  kc_bus(0,64);
  int stop=a&&a==b;
  assert((vel[0]<32000)==stop);
  for(int i=1;i<=5;i++)assert(vel[i]==32000);
  for(int b=1;b<33;b++){
   int old=vel[0];voices[0][4]++;voices[1][4]++;kc_bus(0,64);
   assert(vel[0]<=old);
  }
  assert((voices[0][3]==0)==stop);
 }
 memset(voices,0,sizeof voices);
 voice(0,0,1);voice(1,1,1);kc_bus(0,64);assert(vel[0]<32000&&vel[1]==32000);
 voice(0,2,1);voices[1][4]++;kc_bus(0,64);assert(vel[0]==32000);
 for(int i=1;i<=24;i++){turn(0,1024);assert(last==i%24);}
 turn(0,-1024);assert(last==23);turn(0,1024);
 turn(1,-8192);assert(!kc_groups[slot][0]);
 for(int i=1;i<=4;i++){turn(1,1024);assert(kc_groups[slot][0]==i);}
 press(0);assert(!kc_groups[slot][0]);press(0);assert(kc_groups[slot][0]==4);
 press(1);assert(bypass_mask[slot]==16);kc_load();assert(bypass_mask[slot]==16);
 voice(0,0,3);voice(1,1,1);kc_bus(0,64);assert(vel[0]==32000);
 press(1);kc_bus(0,64);assert(vel[0]<32000);
 assert(!drum_page(0,23,1)&&!drum_page(1,23,0)&&!drum_page(1,16,1));
 puts("PASS slot persistence, group combinations, fade, steals, cursor, per-pad toggle and bypass");
}
