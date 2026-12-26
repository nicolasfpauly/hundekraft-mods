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
#include "pair/common/inline_name.h"
static void done(const char *s,int ok){
    if(ok){assert(!strcmp(s,"abbd"));saved++;}else cancel++;
}
int main(void){
    assert(lib_name_open("save clip","abb",done)&&owns);
    op1_input in={OP1_IN_KEY,60,1,0,0};
    assert(ce_input(&in));
    in.type=OP1_IN_KNOB;in.code=1;in.delta=2048;assert(ce_input(&in));
    in.type=OP1_IN_KEY;in.code=60;in.shift=1;assert(ce_input(&in));
    assert(ce_name.result==1&&!saved);ce_finish(1);assert(!owns&&saved==1);
    assert(lib_name_open("sampler preset","tape 1",done));
    in.code=62;assert(ce_input(&in)&&ce_name.result==-1);
    ce_finish(0);assert(!owns&&cancel==1&&saved==1);
}
