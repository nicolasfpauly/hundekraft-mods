#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "op1_synth.h"
#include "op1_feature_tape.h"
#define OP1_HOST 1
#define op1_shift_held() 0
static unsigned reads, lines, labels;
static int tape, held;
static uint32_t sample;
int op1_tape_current(void) { return tape; }
int op1_key_held_ms(int key) { assert(key==0x2c); return held; }
uint32_t op1_flash_free(void) { reads++; return sample; }
#define sf_line(...) (++lines)
#define sf_text(r,x,y,s,t,w,c) do { assert((x)+(int)strlen(t)*6*(s)<=320*1024); assert((y)+6*(s)<=160*1024); labels++; } while(0)
#include "offrecord.c"
static void press(int shift) {
    op1_input k = {.type=OP1_IN_KEY,.pressed=1,.code=ALBUM,.shift=shift};
    assert(!observe(&k)); held=601;
    event(OP1_EV_KEY_HOLD,ALBUM);
}
int main(void) {
    char s[16];
    mb(s,2*SIDE_BYTES,0); assert(!strcmp(s,"127.01 MB"));
    mb(s,UINT32_MAX,'-'); assert(!strcmp(s,"-4294.97 MB"));
    mb(s,0,0); assert(!strcmp(s,"0.00 MB"));
    press(1); assert(!reads && !visible);
    tape=1; press(0); assert(!reads && !visible);
    tape=0; sample=0; press(0); assert(visible && reads==1 && initial==0);
    event(OP1_EV_KEY_HOLD,ALBUM); assert(reads==1);
    draw(NULL,0); assert(labels==9 && lines==200);
    held=0; draw(NULL,0); assert(labels==9);
    sample=UINT32_MAX; press(0); draw(NULL,0);
    assert(current==sample && initial==0 && reads==2);
    event(OP1_EV_DISK,1); assert(!visible);
    press(0); event(OP1_EV_TAPE_SWITCH,1); assert(!visible);
    op1_input k={.type=OP1_IN_KEY,.code=ALBUM};
    press(0); assert(!observe(&k) && !visible);
    puts("offrecord host checks passed");
}
