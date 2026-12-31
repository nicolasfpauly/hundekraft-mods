/* GPL-3.0-or-later with the OP-1 firmware permission. HK 3.4 beta 32.
 * Main loop only. One zeroed context per gesture. This API never saves data.
 * Use only for a clock driven by the caller. Leave native holds alone. */
#ifndef NFP_NOTIFICATIONS_H
#define NFP_NOTIFICATIONS_H
#ifndef OP1_FEATURE_H
#include "op1_feature.h"
#endif

typedef struct { int active, kind, slot, remaining; } nfp_notification;

static inline int nfp_notify_owns(nfp_notification *n) {
    int k,s;
    if (!n || !n->active) return 0;
    if (!op1_save_clock(&k,&s) || k!=n->kind || s!=n->slot) {
        n->active=0;
        return 0;
    }
    return 1;
}

/* Explicit slot 0..7. Skip if another countdown is running. */
static inline int nfp_notify_begin(nfp_notification *n,int kind,int slot) {
    int k,s;
    if (!n || n->active || (unsigned)kind>1 || (unsigned)slot>7 ||
        op1_save_clock(&k,&s)) return 0;
    n->kind=kind; n->slot=slot; n->remaining=320; n->active=1;
    op1_save_clock_word(0);
    op1_save_clock_show(kind,slot,320);
    return 1;
}

/* Feed the native counter, never milliseconds or negative commands.
 * Leave it at zero while a real write is pending. */
static inline int nfp_notify_saving(nfp_notification *n,int remaining) {
    if (remaining<0 || !nfp_notify_owns(n) || remaining>n->remaining) return 0;
    n->remaining=remaining;
    op1_save_clock_word(0);
    op1_save_clock_show(n->kind,n->slot,remaining);
    return 1;
}

static inline int nfp_notify_finish(nfp_notification *n,int success) {
    if (!nfp_notify_owns(n)) return 0;
    op1_save_clock_word(0);
    op1_save_clock_show(n->kind,n->slot,success ? -2 : -1);
    n->active=0;
    return 1;
}
/* Call only after confirmed success. A cancellation simply dismisses. */
static inline int nfp_notify_saved(nfp_notification *n) { return nfp_notify_finish(n,1); }
static inline int nfp_notify_cancelled(nfp_notification *n) { return nfp_notify_finish(n,0); }

/* Optional independent preview layer. Gfx only, on a clean dark background.
 * 0..7 = Figma rows 1..8. FULL and the A/B reference use offline outlines. */
#ifdef NFP_NOTIFY_DRAW
#include "notification_paths.h"
enum { NF_SAVING,NF_SAVED,NF_CANCELLED,NF_REPLACE,NF_DELETING,
       NF_OVERWRITING,NF_REVIEW,NF_WRITING,NF_RENAMING,NF_RENAMED,NF_FULL,NF_COUNT };
static const uint8_t nf_ink[]={215,215,255,255},nf_red[]={255,57,90,255},
                     nf_green[]={0,237,145,255},nf_black[]={0,0,0,255};
static inline void nf_line(void *r,int x,int y,int u,int v,int width,const uint8_t *colour){
    op1_pt a={x,y},b={u,v};
    op1_raster_line(r,&a,&b,width,colour);
}
#include "notification_reference.h"
static inline void nf_art(void *r,int ref){
    static const uint8_t blue[]={96,136,255,255};
    const int16_t (*paths)[5]=ref?nf_ref:nf_full;
    unsigned count=ref?sizeof nf_ref/sizeof nf_ref[0]:sizeof nf_full/sizeof nf_full[0];
    int scale=op1_dev_scale();
    nf_line(r,ref?70755:135252,84008,ref?279674:212605,84008,34*scale,nf_black);
    for(unsigned j=0;j<count;j++){
        const int16_t *v=paths[j];
        nf_line(r,v[0]*16,v[1]*16,v[2]*16,v[3]*16,scale+scale/2,
                v[4]==0?nf_ink:v[4]==1?blue:nf_red);
    }
}
#include "notification_icons.h"
/* 64 clock positions. Reveal tick in two strokes. */
static inline void nf_draw_kind(void *r,unsigned row,unsigned ms,unsigned context){
    if(!r || row>=NF_COUNT || ms>=2200 || context>NI_LIBRARY) return;
    int scale=op1_dev_scale(),lw=scale+scale/2;
    int done=row==NF_SAVED || row==NF_RENAMED || (row!=NF_CANCELLED && ms>=1600);
    int indicator=row!=NF_CANCELLED && row!=NF_FULL;
    /* Keep the word and glyph fixed when the clock changes to a tick. */
    int w=row==NF_FULL?50100:nf_words[row][0]*16;
    int badge=nf_symbols[context][2]*16, gap=12*1024;
    int span=w+gap+badge+(indicator?gap+20318:0);
    int x=160*1024-span/2,y=73094;
    nf_line(r,x-16016,84008,x+span+16016,84008,34*scale,nf_black);
    nf_badge(r,context,x+w+gap+badge/2,84008,lw);
    if(row==NF_FULL){
        for(unsigned j=0;j<sizeof nf_full/sizeof nf_full[0];j++){
            const int16_t *v=nf_full[j];
            nf_line(r,x+(v[0]-9197)*16,v[1]*16,x+(v[2]-9197)*16,v[3]*16,lw,nf_red);
        }
        return;
    }
    for(unsigned i=0;i<nf_words[row][2];i++){
        const uint16_t *run=nf_runs[nf_words[row][1]+i];
        const uint8_t *g=nf_font[run[1]];
        int origin=x+run[0]*16;
        for(unsigned j=0;j<g[1];j++){
            const int16_t *s=nf_lines[g[0]+j];
            int dx=s[2]-s[0],dy=s[3]-s[1];
            int ex=dy?0:dx>0?768:-768,ey=dx?0:dy>0?768:-768;
            nf_line(r,origin+s[0]*16-ex,y+s[1]*16-ey,origin+s[2]*16+ex,y+s[3]*16+ey,lw,nf_ink);
        }
    }
    if(!indicator)return;
    int a=x+w+gap+badge+gap+(done?3064:0);
    if(done){
        unsigned t=(row==NF_SAVED||row==NF_RENAMED)?ms:ms-1600;
        if(t>0){int p=t>64?64:(int)t;
            nf_line(r,a,85395,a+5230*p/64,85395+9368*p/64,lw,nf_green);}
        if(t>64){
            nf_line(r,a+5230,94763,a+6723,94763,lw,nf_green);
            int p=t>=192?128:(int)t-64;
            nf_line(r,a+6723,94763,a+6723+7466*p/128,94763-19242*p/128,lw,nf_green);
        }
    }else{
        int cx=a+10159,cy=83703;
        for(int j=0;j<64;j+=2){
            const int16_t *p=nf_ring[j],*q=nf_ring[(j+2)&63];
            nf_line(r,cx+p[0]*10159/1024,cy+p[1]*10159/1024,
                cx+q[0]*10159/1024,cy+q[1]*10159/1024,lw,nf_red);
        }
        const int16_t *p=nf_ring[(ms/25)&63];
        nf_line(r,cx,cy,cx+p[0]*6971/1000,cy+p[1]*6971/1000,lw,nf_red);
    }
}
static inline void nfp_notify_draw(void *r,unsigned row,unsigned ms){
    nf_draw_kind(r,row,ms,NI_LIBRARY);
}
/* Real work drives the hand. Even 100% remains pending until explicit
 * success. The caller owns the final tick lifetime and error handling. */
static inline void nfp_notify_progress(void *r,unsigned row,unsigned percent){
    if(row>=NF_COUNT || row==NF_SAVED || row==NF_CANCELLED || row==NF_FULL)return;
    unsigned t=percent>=100?1599:percent*16;
    nfp_notify_draw(r,row,t);
    op1_screen_hash(0,0x4e500000u|(row<<8)|(t/25));
}
static inline void nf_success_kind(void *r,unsigned row,unsigned elapsed_ms,unsigned context){
    if(row>=NF_FULL || row==NF_CANCELLED)return;
    unsigned t=elapsed_ms>=192?192:elapsed_ms;
    nf_draw_kind(r,row,((row==NF_SAVED||row==NF_RENAMED)?0:1600)+t,context);
    op1_screen_hash(0,0x4e510000u|(context<<12)|(row<<8)|t);
}
static inline void nfp_notify_success(void *r,unsigned row,unsigned elapsed_ms){
    nf_success_kind(r,row,elapsed_ms,NI_LIBRARY);
}
#endif
#endif
