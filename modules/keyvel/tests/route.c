#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define HOST_VEL
static int bank=1,fx=1,mode=1,ds=4;
static int16_t words[3][8][8],range[]={0,32767,0,0};
#define KV_BANK bank
#define KV_DRUM_SLOT 4
#define VDSLOT ds
#define VMODE mode
#define VSLOT 2
#define VT(s,g) 1
#define VW(s,g) words[g][s]
#define VR(t,g,k) range
#define VFX(s,g) fx
#define op1_current_slot() 2
volatile uint8_t kn_kbarea_shown;
typedef struct {int type,code,pressed,shift,delta;} op1_input;
enum { OP1_IN_KEY, OP1_IN_KNOB };
static void vp_turn(int k,int d){}
static void vp_push(int n){}
static void op1_screen_redraw(void){}
static int shift,ms,pushed,plain,full;
#define VSHIFT shift
static int op1_key_held_ms(int key){return ms;}
static int op1_key_push(int key,int down){if(full)return 0;pushed++;return 1;}
static void plain_mode(int c){plain++;bank=mode=c-2;}
static void op1_toast(const char *s);
#include "plugins/keyvel/route.h"
int main(void){
 heldv=1;assert(!applyv(1,127));
 for(int i=0;i<4;i++){
  assert(applyv(5+i,127)&&words[2][4][i]==32767&&!words[1][2][i]);
  restorev();assert(!words[2][4][i]);
 }
 fx=0;assert(!applyv(5,127));fx=1;ds=3;assert(!applyv(5,127));ds=4;
 assert(applyv(6,64));words[2][4][1]=12;restorev();assert(words[2][4][1]==12);
 bank=mode=0;assert(applyv(5,127)&&words[1][2][0]==32767);restorev();
 assert(applyv(1,127)&&words[0][2][0]==32767);restorev();
 puts("PASS synth and drum target isolation, FX off, slot transitions and restoration");
}

static void op1_toast(const char *s){}
