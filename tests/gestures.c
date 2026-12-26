#include "../src/plugins/gestures/gestures.h"
#include <assert.h>
#include <string.h>
int main(void) {
    char s[6]="ABCD";
    int c=0;
#define APPLY(a,k) gesture_apply(a,k,s,sizeof s,&c,"ABCDE")
    assert(gesture_click(0,G_GREEN,1)==G_RENAME);
    assert(gesture_click(0,G_GREEN,0)==G_NONE);
    assert(gesture_click(0,G_WHITE,1)==G_DUPLICATE);
    assert(APPLY(gesture_click(0,G_GREEN,1),0) && c==3);
    assert(APPLY(gesture_click(1,G_GREEN,0),0) && !strcmp(s,"ABCDD") && c==4);
    assert(APPLY(g_turn[G_GREEN],1) && !strcmp(s,"ABCDE"));
    assert(APPLY(G_NEXT,0) && c==4 && !strcmp(s,"ABCDE"));
    assert(gesture_click(1,G_GREEN,1)==G_CONFIRM);
    assert(!APPLY(G_CONFIRM,0) && !strcmp(s,"ABCDE"));
    assert(APPLY(g_turn[G_BLUE],-3) && c==1);
    assert(!APPLY(g_turn[G_RED],1));
    assert(APPLY(g_turn[G_RED],-2) && !strcmp(s,"ABC") && c==1);
    assert(APPLY(G_NEXT,0) && c==2 && !strcmp(s,"ABC"));
    assert(APPLY(G_BACKSPACE,0) && !strcmp(s,"AC") && c==1);
    assert(APPLY(G_MOVE,2) && !strcmp(s,"ACCC") && c==3);
    assert(APPLY(G_TRIM_END,-99) && !*s && c==0);
    assert(APPLY(G_NEXT,0) && !*s && c==0);
    assert(APPLY(G_CHARACTER,1) && !strcmp(s,"A"));
    assert(APPLY(gesture_click(1,G_WHITE,1),0) && !*s);
    assert(gesture_click(1,G_RED,0)==G_CANCEL);
    assert(gesture_click(0,4,0)==G_NONE);
    return 0;
}
