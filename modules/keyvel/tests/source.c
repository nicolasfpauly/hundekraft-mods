#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#define KV_SOURCE_TEST
#define OP1_PRESET_TEXT 40
#define OP1_IN_KEY 1
#define KV_SAVED(k) saved[k]
typedef struct {int kind,user;char folder[40],name[40];} op1_preset_ref;
typedef struct {int type,pressed,mode,code;} op1_input;
typedef struct {int lo,hi,curve,target;} vcfg;
static vcfg vs[16];
static struct {int live,s,g;} lockv;
static int slot,writes[16];
static uint32_t ticks;
static op1_preset_ref refs[16];
static const char *saved[2]={"",""};
static uint32_t CYCLES_NOW(void){return ticks;}
static int vindex(void){return slot;}
static void savev(int i){writes[i]++;}
static int op1_preset_source(int k,int s,op1_preset_ref *r){
 *r=refs[8*k+s];return r->name[0]?r->user:-1;
}
static int op1_preset_pick(op1_preset_ref *r){*r=refs[slot];return r->user;}
#include "plugins/keyvel/source.h"
static void step(int i){slot=i;ticks+=8000000;source_service();}
static void enable(int i){vs[i]=(vcfg){12,95,2,5};step(i);}
static void off(int i){
 assert(!vs[i].lo&&vs[i].hi==127&&!vs[i].curve&&!vs[i].target);
}
int main(void){
 for(int i=0;i<16;i++){
  refs[i]=(op1_preset_ref){i/8,1,"engine","a"};
  enable(i);
 }
 for(int i=15;i>=0;i--){step(i);assert(vs[i].curve==2&&!writes[i]);}
 for(int i=0;i<16;i++){
  lockv.live=1;lockv.s=i%8;lockv.g=i>=8?2:1;
  refs[i].name[0]='b';step(i);off(i);assert(!lockv.live);
  refs[i].name[0]='a';step(i);off(i);assert(writes[i]==1);
  enable(i);
 }
 refs[9].folder[0]='X';
 for(int i=0;i<16;i++)step(1);
 off(9);assert(vs[1].curve==2);
 refs[9].name[0]=0;enable(9);refs[9].name[0]='a';step(9);off(9);
 refs[1].user=0;step(1);off(1);
 enable(1);refs[1].name[0]=0;step(1);off(1);
 source_saving(0x102);saved[1]="take";
 refs[10]=(op1_preset_ref){1,1,"snapshot","take"};step(10);
 refs[10]=(op1_preset_ref){1,1,"engine","take_1"};step(10);
 assert(vs[10].curve==2);
 refs[10].name[5]='2';step(10);off(10);
 step(0);op1_input click={1,1,8,61};
 source_click(&click);refs[0].name[0]=refs[2].name[0]='z';step(0);
 assert(vs[0].curve==2&&vs[2].curve==2);
 source_click(&click);step(0);step(0);refs[0].name[0]='x';step(0);off(0);
 source_saving(0x104);refs[12]=(op1_preset_ref){1,1,"engine","take"};step(12);off(12);
 source_saving(0x103);saved[1]="later";ticks+=3300000000u;
 refs[11]=(op1_preset_ref){1,1,"engine","later"};step(11);off(11);
 puts("PASS 16 slot identities, independent resets, engine, save, rename and expiry");
}
