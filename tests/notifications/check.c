#ifdef OP1_HOST
#define OP1_FEATURE_H
int op1_save_clock(int *,int *);
void op1_save_clock_word(const char *);
void op1_save_clock_show(int,int,int);
#endif
#include "../../src/shared/notifications.h"
#ifdef OP1_HOST
#include <assert.h>
#include <stdio.h>
static int visible,kind,slot,count,calls,clear;
int op1_save_clock(int *k,int *s){*k=kind; *s=slot; return visible;}
void op1_save_clock_word(const char *w){assert(!w);clear=1;}
void op1_save_clock_show(int k,int s,int c){
    assert(clear && c>=-2 && c<=320);clear=0;
    printf("%d ",c);
    kind=k; slot=s; count=c; visible=c>=0; calls++;
}
int main(void){
    nfp_notification a={0},b={0};
    assert(!nfp_notify_saved(&a) && !nfp_notify_begin(&a,0,-1));
    assert(!nfp_notify_begin(&a,2,0) && !nfp_notify_begin(&a,0,8));
    assert(nfp_notify_begin(&a,0,1) && count==320);
    assert(!nfp_notify_begin(&b,1,2) && calls==1);
    assert(nfp_notify_saving(&a,160) && count==160);
    assert(!nfp_notify_saving(&a,161) && !nfp_notify_saving(&a,-2) && calls==2);
    assert(nfp_notify_saving(&a,0) && nfp_notify_saved(&a) && count==-2);
    assert(!nfp_notify_cancelled(&a) && calls==4);
    assert(nfp_notify_begin(&b,1,7) && nfp_notify_cancelled(&b) && count==-1);
    assert(nfp_notify_begin(&a,0,0)); slot=1;
    assert(!nfp_notify_saved(&a) && !a.active && calls==7);
    visible=0; assert(nfp_notify_begin(&a,1,0)); visible=0;
    assert(!nfp_notify_cancelled(&a) && calls==8);
}
#else
int probe(nfp_notification *a,int k,int s,int c,int done){
    if (!a->active) return nfp_notify_begin(a,k,s);
    if (!done) return nfp_notify_saving(a,c);
    return done>0 ? nfp_notify_saved(a) : nfp_notify_cancelled(a);
}
#endif
