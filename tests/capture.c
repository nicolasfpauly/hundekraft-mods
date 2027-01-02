#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define CAPTURE_TEST
#define OP1_EV_SERVICE 1
static unsigned panel, live, used, words[15];
static uint16_t fb[400][256];
#define op1_raster_live(r) live
#define op1_panel_rows(r) panel
static void op1_midi_send(uint8_t *m,int len){
    assert(len==3 && m[0]==175 && used<15);
    words[used++]=m[1]*128u+m[2];
}
#include "../src/plugins/capture/capture.c"
static void tick(void){used=0; event(1,0);}
static void cmd(unsigned v){
    uint8_t a[]={174,127,124}, b[]={174,v>>7,v&127};
    receive(a,3);receive(b,3);tick();
}
static void check(unsigned n){
    assert(used==15 && words[0]==MAGIC && words[1]==n);
    unsigned sum=n+31;
    for(int i=2;i<14;i++)sum=(33*sum+words[i])&16383;
    assert(sum%16383==words[14]);
}
static void test(unsigned w){
    panel=w;
    struct {void *ptr; uint32_t stride,rows;} r={fb,512,w};
    assert(sizeof(void*)==8);
    memset(fb,0,sizeof fb);
    live=0;cmd(START);overlay(&r,0);assert(!ready);
    live=1;overlay(&r,0);cmd(0);check(0);
    assert(words[2]==w && words[3]==339 && words[4]==8);
    cmd(1);check(1);assert(words[2]==1024);
    tick();assert(!used);cmd(FIN);
    memset(fb,255,sizeof fb);
    cmd(START);overlay(&r,0);cmd(0);check(0);cmd(FAST);
    cmd(1);check(1);assert(words[2]==10496 && words[3]==255);
    unsigned first[15];memcpy(first,words,sizeof words);
    for(unsigned n=2;n<=8;n++){tick();check(n);}
    tick();assert(!used);
    unsigned saved=offset;
    cmd(1);check(1);assert(offset==saved && !memcmp(first,words,sizeof words));
    while(offset<w*w/2){unsigned n=seq+1;if(burst)tick();else cmd(n);check(n);}
    cmd(NEXT);overlay(&r,0);cmd(0);check(0);
    assert(words[3]==340 && words[5]==1);
    cmd(1);check(1);assert(words[2]==2048);
    while(offset<w*w/2){unsigned n=seq+1;if(burst)tick();else cmd(n);check(n);}
    for(unsigned i=0;i<w*w/2;i++)if((i*17u%31)<9)
        fb[w-1-i/(w/2)][i%(w/2)]=0;
    cmd(NEXT);overlay(&r,0);cmd(0);check(0);
    for(unsigned i=0;i<w*w/2;i++){
        assert(!!unchanged(i)==(i*17u%31>=9));
        assert(frame[i]==(unchanged(i)?65535:0));
    }
    cmd(FIN);tick();assert(!used && !ready && !armed);
}
int main(void){test(320);test(376);test(400);puts("Capture legacy, burst, retry, delta and stop OK");}
