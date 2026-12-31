/* Include once per KNL. Publish from service, consume in the overlay.
 * A single 32-bit word holds a 24-bit time stamp (CYCLES / 256), a
 * four-bit type a three-bit icon and an active bit. Expire in service even off screen. */
#ifndef NFP_NOTIFICATION_STATUS
#define NFP_NOTIFICATION_STATUS
#include "../plugins/gestures/save_hold.h"
#define NFP_NOTIFY_DRAW
#include "notifications.h"
#ifndef NFP_NOW
#define NFP_NOW() op1_cycles()
#endif
static volatile uint32_t nf_pending;
/* Countdown is driven by the hold, not by elapsed time since a write finished.
 * One atomic word, refreshed by service. No HK toast or shared clock state. */
static volatile unsigned nf_counter;
static unsigned nf_context=NI_LIBRARY;
static inline void nf_select(unsigned kind){nf_context=kind<NI_LIBRARY?kind:NI_LIBRARY;}
static inline void nf_meter(unsigned row,unsigned step){
 unsigned v=((row+1)<<8)|(nf_context<<16)|(step>63?63:step);
 if(v!=nf_counter){nf_pending=0;nf_counter=v;op1_screen_redraw();}
}
static inline void nf_clear(void){
 if(nf_counter){nf_counter=0;op1_screen_redraw();}
}
static inline void nf_count(unsigned ms){
 if(ms<SAVE_SHOW_MS || ms>=SAVE_RENAME_AT_MS){nf_clear();return;}
 unsigned stage=ms>=SAVE_AT_MS;
 unsigned start=stage?SAVE_AT_MS:SAVE_SHOW_MS;
 unsigned end=stage?SAVE_RENAME_AT_MS:SAVE_AT_MS;
 nf_meter(stage?NF_RENAMING:NF_SAVING,(ms-start)*64/(end-start));
}
static void nf_post(unsigned row){
    nf_counter=0;nf_pending=0x80000000u|(nf_context<<28)|(row<<24)|(NFP_NOW()>>8);
    op1_screen_redraw();
}
static inline unsigned nf_age(uint32_t value){
    return (uint32_t)(NFP_NOW()-(value<<8))/400000u;
}
static void nf_expire(void){
    uint32_t state=nf_pending;
    if(state && nf_age(state)>=600){nf_pending=0;op1_screen_redraw();}
}
static void nf_overlay(void *r){
    uint32_t state=nf_pending;
    unsigned counter=nf_counter;
    if(counter && r){
        nf_draw_kind(r,((counter>>8)&255)-1,(counter&63)*25,counter>>16);
        op1_screen_hash(0,0x4e500000u^counter);return;
    }
    if(!state || !r)return;
    unsigned t=nf_age(state),row=(state>>24)&15;
    if(t>=600)return;
    unsigned context=(state>>28)&7;
    if(row==NF_FULL||row==NF_CANCELLED){
        nf_draw_kind(r,row,0,context);op1_screen_hash(0,0x4e620000u|(context<<12)|row);
    }else nf_success_kind(r,row,t,context);
}
#endif
