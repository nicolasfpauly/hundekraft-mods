/* One live frame, served in bounded, retryable blocks. No flash or audio access. */
#ifndef CAPTURE_TEST
#include "op1_plugin.h"
#include "op1_feature.h"
#endif
#define MAGIC 16383
#define START 16382
#define FIN 16381
#define KEY 16380
// Legacy START still returns a 0x153 header. Only an explicit FAST
// opts in to windowed transfer. No unsolicited background MIDI traffic.
#define FAST 16379
#define NEXT 16378
#define WINDOW 8
static uint16_t frame[400*200], cache[64], history[WINDOW][12];
/* Compare before overwriting. Only the equality bit is needed by the wire
 * encoder. Pack continuously across the 188-pixel rows on the 376 panel. */
static uint8_t same[400*200/8];
static unsigned fast,delta;
static inline unsigned unchanged(unsigned i){return same[i>>3] & (1u<<(i&7));}
static volatile unsigned burst;
#define block (history[seq & 7])
static volatile int armed,ready,request;
static unsigned width,offset,seq;
static int key;
static void receive(const uint8_t *m,int len){
    if(len!=3||m[0]!=0xae)return;
    int v=(m[1]<<7)|m[2];
    if(v==KEY){key=1;return;}
    if(key && v==START){request=0;ready=0;burst=fast=delta=0;armed=1;}
    else if(key && ready && v==FAST && !seq && !offset){fast=1;}
    else if(key && ready && v==NEXT && fast && offset==width*width/2){
        ready=request=0;burst=0;delta=1;armed=1;}
    else if(key && v==FIN){armed=ready=request=0;burst=fast=delta=0;}
    else if(key && ready && v<14000)request=v+1;
    key=0;
}
static void overlay(void *r,int32_t screen){
    (void)screen;
    if(!armed||!r||!op1_raster_live(r))return;
    unsigned w=op1_panel_rows(r);
    const uint16_t *pix=*(const uint16_t**)r;
    if(!pix||(w!=320&&w!=376&&w!=400)||w>((uint32_t*)r)[3]||((uint32_t*)r)[2]!=512)return;
    if(width!=w)delta=0;
    unsigned j=0,bits=0;
    for(unsigned x=w;x>0;x--){
        const uint16_t *p=pix+(x-1)*256;
        if(!delta){
            for(unsigned y=0;y<w/2;y++)frame[j++]=p[y];
        }else for(unsigned y=0;y<w/2;y++,j++){
            if(frame[j]==p[y])bits|=1u<<(j&7);
            frame[j]=p[y];
            if((j&7)==7){same[j>>3]=(uint8_t)bits;bits=0;}
        }
    }
    width=w;offset=seq=0;
    for(unsigned i=0;i<64;i++)cache[i]=0;
    block[0]=w;block[1]=fast?0x154:0x153;block[2]=WINDOW;block[3]=delta;
    for(int i=4;i<12;i++)block[i]=0;
    __asm__ volatile("" ::: "memory");
    if(armed){armed=0;ready=1;}
}
static void sendword(unsigned v){
    uint8_t msg[]={0xaf,(uint8_t)(v>>7),(uint8_t)(v&127)};
    op1_midi_send(msg,3);
}
// One service tick produces at most one block. Retries replay an immutable
// block from the last window without advancing the colour cache.
static void event(int id,int32_t arg){
    (void)arg;
    if(id!=OP1_EV_SERVICE||!ready)return;
    unsigned n;
    if(request){
        n=request-1;request=0;
        if(n==seq+1)burst=fast?WINDOW:1;
        else if(n>seq||seq-n>=WINDOW)return;
    }else if(burst)n=seq+1;
    else return;
    if(n==seq+1){
        unsigned end=width*width/2;
        if(offset>=end||n>=14000){burst=0;return;}
        seq=n;burst--;
        unsigned i=0;
        while(i<12&&offset<end){
            unsigned p=frame[offset];
            if(fast){
                unsigned start=offset;
                if(delta&&unchanged(offset)){
                    offset++;
                    while(offset<end&&offset-start<2048&&unchanged(offset))offset++;
                    block[i++]=offset-start;
                    continue;
                }
                unsigned slot=(p^(p>>6)^(p>>12))&63;
                if(cache[slot]!=p){
                    if(i==11)break;
                    block[i++]=10241+(p>>8);block[i++]=p&255;
                    cache[slot]=p;offset++;
                }else{
                    offset++;
                    while(offset<end&&offset-start<128&&frame[offset]==p)offset++;
                    block[i++]=2048+(slot<<7)+offset-start;
                }
                continue;
            }
            if(!p){
                unsigned start=offset++;
                while(offset<end&&offset-start<1024&&!frame[offset])offset++;
                block[i++]=offset-start;
            }else{
                if(i==11)break;
                block[i++]=8192+(p>>8);block[i++]=p&255;offset++;
            }
        }
        while(i<12)block[i++]=0;
        if(offset==end)burst=0;
    }
    sendword(MAGIC);sendword(n);
    unsigned c=n+31;
    for(int i=0;i<12;i++){unsigned t=history[n&7][i];sendword(t);c=(c*33+t)&16383;}
    sendword(c%16383);
}
#ifndef CAPTURE_TEST
const op1_feature_t FEATURE_capture={.api=OP1_FEATURE_API,.priority=65000,.name="capture",.overlay=overlay,.event=event,.midi_raw=receive};
#endif
