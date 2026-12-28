#include <assert.h>
#include <stdint.h>
#include <string.h>
#define LIB_NAME 14
#define KEY_SHIFT 0x26
enum { OP1_IN_KEY=1, OP1_IN_KNOB };
typedef struct { int type,code,pressed,shift,delta; } op1_input;
static int owns,saved,cancel;
static const char lib_chars[]="abcdefghijklmnopqrstuvwxyz0123456789-_ ";
static void op1_edit_owns_turns(int v){owns=v;}
static void op1_screen_redraw(void){}
static void dc_close(void){} /* No active Dictate session in the rename harness. */
#include "pair/common/inline_name.h"
static int linked,clicks,turns,applies;
static enum gesture_action test_click(int e,unsigned k,int sh){clicks++;return gesture_click(e,k,sh);}
static enum gesture_action test_turn(unsigned k){turns++;return g_turn[k];}
static int test_apply(enum gesture_action a,int d,char*s,int cap,int*c,const char*abc){applies++;return gesture_apply(a,d,s,cap,c,abc);}
static const gesture_api_v2 api={sizeof api,2,test_click,test_turn,test_apply};
const void *op1_link_get(const char *name,uint16_t version,uint32_t size){
 assert(!strcmp(name,GESTURE_LINK)&&version==2&&size==sizeof api);return linked?&api:0;
}
static void done(const char *s,int ok){
    if(ok){assert(!strcmp(s,"abbd"));saved++;}else cancel++;
}
int main(void){
    for(linked=0;linked<=1;linked++){
    saved=cancel=0;
    assert(lib_name_open("save clip","abb",done)&&owns);
    op1_input in={OP1_IN_KEY,60,1,0,0};
    assert(ce_input(&in));
    in.type=OP1_IN_KNOB;in.code=1;in.delta=2048;assert(ce_input(&in));
    in.type=OP1_IN_KEY;in.code=60;in.shift=1;assert(ce_input(&in));
    assert(ce_name.result==1&&!saved);ce_finish(1);assert(!owns&&saved==1);
    assert(lib_name_open("sampler preset","tape 1",done));
    in.code=62;assert(ce_input(&in)&&ce_name.result==-1);
    ce_finish(0);assert(!owns&&cancel==1&&saved==1);
    assert(clicks==3*linked&&turns==linked&&applies==2*linked);
    }
    return 0;
}
