/* Trigger Guard 2. KeyHandler owns the filter and the raw key history.
 * Table settings and custom bit masks are saved from the main loop.
 * Based on Hundekraft trigger guard, GPL-3.0-or-later with OP-1 firmware permission.
 * Copyright (C) 2026 Hundekraft. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE and NOTICE). */
#pragma GCC optimize("no-tree-loop-distribute-patterns")          /* the firmware has no memcpy / memset */
#include "../../op1_feature.h"
#include "../../op1_keyfilter.h"

#define CYC_MS     400000u                                       /* core cycles per ms (400 MHz) */
#define TG_MS_DEFAULT 50
#define TG_MS_MIN  10
#define TG_MS_MAX  300
#define TG_TOKEN_CODE 0x3F                                       /* the main loop's wake event: 0x3F | 0xA6 << 8 */
#define TG_TOKEN   0xA6                                          /* (kennel's MIDI param key is 0xA5) */

#ifdef OP1_HOST
uint64_t tg_host_cycles;                                         /* harness/keyguard_test.c sets the clock */
static uint64_t now(void) { return tg_host_cycles; }
#else
static uint64_t now(void)
{
    uint32_t lo, hi, hi2;
    do {                                                         /* CYCLES2 changes when CYCLES wraps */
        __asm__ volatile("%0 = CYCLES2;" : "=d"(hi));
        __asm__ volatile("%0 = CYCLES;" : "=d"(lo));
        __asm__ volatile("%0 = CYCLES2;" : "=d"(hi2));
    } while (hi != hi2);
    return (uint64_t)hi << 32 | lo;
}
#endif

/* code -> note key index + 1 (0: not a note key), from key_is_note_key */
static const uint8_t note_idx[0x40] = {
    [0x0D] = 1, [0x0E] = 2, [0x0F] = 3,
    [0x16] = 4, [0x17] = 5, [0x18] = 6, [0x19] = 7, [0x1A] = 8, [0x1B] = 9, [0x1C] = 10, [0x1D] = 11, [0x1E] = 12,
    [0x1F] = 13, [0x20] = 14,
    [0x27] = 15, [0x28] = 16, [0x29] = 17, [0x2A] = 18,
    [0x30] = 19, [0x31] = 20, [0x32] = 21, [0x33] = 22, [0x34] = 23, [0x35] = 24 };
#include "../../op1_feature_tape.h"
enum { NOTES, ALL_KEYS, CUSTOM };
enum { CLOSED, MAP, TEST };
enum { SHIFT=38, BLUE=59, NKEYS=58 };
/* Physical scan codes in panel order. The final 24 entries run F3 to E5. */
static const uint8_t codes[NKEYS]={
    0,1,59,60,61,62,43,44,
    2,3,4,5,6,7,8,9,45,46,47,16,17,18,19,20,21,
    10,11,12,33,34,35,36,37,38,
    39,13,40,14,41,15,42,28,32,29,22,30,31,23,48,24,49,25,50,51,26,52,27,53
};
static int physical(int c){return (unsigned)c<54 || (unsigned)(c-BLUE)<4;}
static volatile uint8_t enabled,bridge,shared,scope;
static volatile unsigned note_ms,button_ms,knob_ms;
static volatile uint8_t knob_guard;
static int guarded_knob(int c){return knob_guard && (unsigned)(c-BLUE)<4;}
static int hold_up(int c){return bridge || guarded_knob(c);}
static volatile uint32_t mask[2],revision;
static uint32_t stored;
static int selected(int c){return (mask[c>>5]>>(c&31))&1u;}
static int protect(int c){
    if(guarded_knob(c))return 1;
    return enabled && (scope==CUSTOM ? selected(c) : scope==ALL_KEYS || note_idx[c]);
}
static uint32_t span(int c){return (guarded_knob(c)?knob_ms:note_idx[c]?note_ms:button_ms)*CYC_MS;}
typedef struct {uint64_t due,up; uint8_t down,swallow,held,has_up,raw,owned;} key_state;
static key_state keys[64];
static uint64_t any_up;
static int any_valid;
static volatile int pending,token,recheck;
static volatile uint32_t earliest;
volatile uint32_t tg_dropped;
static volatile int page, cursor=14;
static int turns[4];
/* MAP and TEST never run together. panel() invalidates every timestamp on entry. */
static uint64_t panel_time[64];
static uint8_t seen[64];
typedef struct {int code,press,ms;} raw_event;
static volatile raw_event history[4];
static volatile unsigned total;
static int index_for(int c){for(int i=0;i<NKEYS;i++)if(codes[i]==c)return i;return 0;}
static void schedule(void){
    uint64_t first=0;
    for(int c=0;c<64;c++)if(keys[c].held && (!first||keys[c].due<first))first=keys[c].due;
    earliest=(uint32_t)first;pending=first!=0;
}
/* Before a different physical press, finish released buttons (not notes).
   A recent Shift or T key must not modify the next key by accident. */
static void flush(uint64_t t,int next,op1_key_deliver send){
    if(!pending)return;
    int changed=0;
    for(;;){
        int n=-1;
        for(int c=0;c<64;c++)if(keys[c].held &&
            (keys[c].due<=t || !hold_up(c) || !protect(c) ||
             (next>=0&&next!=c&&!note_idx[c]&&!guarded_knob(c))) &&
            (n<0||keys[c].due<keys[n].due))n=c;
        if(n<0)break;
        keys[n].held=keys[n].down=0;
        send(n,0);changed=1;
    }
    if(changed)schedule();
}
static void change(int c,int set){
    if(guarded_knob(c))return; /* Preserve the saved custom choice while Knob Guard owns the switch. */
    uint32_t b=1u<<(c&31),old=mask[c>>5],v=set?old|b:old&~b;
    if(old!=v){mask[c>>5]=v;revision++;}
}
static void panel(int p){
    for(int i=0;i<4;i++)turns[i]=0;
    for(int i=0;i<64;i++)seen[i]=0;
    total=0;page=p;op1_screen_redraw();
}
static int panel_key(int c,int press,uint64_t t){
    key_state *k=keys+c;
    int was=k->raw;k->raw=press;
    if(page==MAP&&!press){seen[c]=1;panel_time[c]=t;}
    if(k->owned==2){if(!press)k->owned=0;return 1;}
    if(!page && k->owned){if(!press)k->owned=0;return 1;}
    if(!page)return 0;
    /* Shift and other pre-existing downs still need their original releases. */
    if(!k->owned && (was||!press) && k->down)return 0;
    k->owned=press;
    cursor=index_for(c);
    if(page==MAP){
        if(press&&!was&&(!seen[c]||t-panel_time[c]>=120*CYC_MS)){
            seen[c]=1;panel_time[c]=t;change(c,!selected(c));
        }
    }else{
        unsigned pos=total%4;
        history[pos].code=c;history[pos].press=press;
        uint64_t dt=t-panel_time[c];
        history[pos].ms=!seen[c]?-1:dt>=10000ULL*CYC_MS?10000:(int)((uint32_t)dt/CYC_MS);
        panel_time[c]=t;seen[c]=1;total++;
    }
    op1_screen_redraw();return 1;
}
static int tg_input(const op1_input *in){
    /* Shift + blue is free on HK's settings page (clock mode). */
    if(!page && in->mode==0x0c && in->type==OP1_IN_KEY && in->code==BLUE &&
       in->pressed && in->shift && keys[SHIFT].raw && keys[BLUE].raw &&
       op1_tape_transport()==OP1_TAPE_STOPPED){
        keys[BLUE].down=0;keys[BLUE].owned=2;
        panel(MAP);
        return 1;
    }
    if(!page||in->type!=OP1_IN_KNOB||in->code>3)return 0;
    int i=in->code,d=in->delta;
    if((turns[i]<0&&d>0)||(turns[i]>0&&d<0))turns[i]=0;
    turns[i]+=d;
    int steps=turns[i]/1024;
    if(!steps)return 1;
    turns[i]-=steps*1024;
    if(i==3)panel(CLOSED);
    else if(i==2)panel(steps>0?TEST:MAP);
    else if(i==0)cursor=(cursor+steps+NKEYS)%NKEYS;
    else if(page==MAP)change(codes[cursor],steps>0);
    op1_screen_redraw();return 1;
}
static void tg_key(int c,int press,int marked,op1_key_deliver send){
    uint64_t t=now();
    if(c==TG_TOKEN_CODE&&press==TG_TOKEN){token=0;recheck=0;flush(t,-1,send);return;}
    int real=!marked&&physical(c)&&(press==0||press==1);
    flush(t,real&&press?c:-1,send);
    token=0;
    if(!real){send(c,press);return;}
    key_state *k=keys+c;
    if(panel_key(c,press,t))return;
    if(k->swallow){if(!press)k->swallow=0;tg_dropped++;return;}
    if(!protect(c)){k->down=press;k->has_up=0;send(c,press);return;}
    if(press){
        if(k->held){k->held=0;schedule();tg_dropped+=2;return;}
        if(k->down){tg_dropped++;return;}
        if((!hold_up(c)&&k->has_up&&t-k->up<span(c)) ||
           (note_idx[c]&&shared&&any_valid&&t-any_up<span(c))){
            k->swallow=1;tg_dropped++;return;
        }
        k->down=1;send(c,1);return;
    }
    if(k->held||!k->down){tg_dropped++;return;}
    k->up=t;k->has_up=1;
    if(note_idx[c]){any_up=t;any_valid=1;}
    if(hold_up(c)){k->held=1;k->due=t+span(c);schedule();return;}
    k->down=0;send(c,0);
}
static void read_settings(void){
    int ms=op1_setting_value("trigguard","ms"),b=op1_setting_value("trigguard","buttons");
    int s=op1_setting_value("trigguard","scope");
    note_ms=ms<10?10:ms>300?300:ms;
    button_ms=b<5?5:b>100?100:b;
    int ms_knob=op1_setting_value("trigguard","kms");
    knob_ms=ms_knob<1?1:ms_knob>60?60:ms_knob;
    knob_guard=op1_setting_value("trigguard","knobs")!=0;
    shared=op1_setting_value("trigguard","windows")==1;
    bridge=op1_setting_value("trigguard","release")!=0;
    enabled=op1_setting_value("trigguard","on")!=0;
    scope=(unsigned)s<=CUSTOM?s:NOTES;
    if(pending)recheck=1;
}
static const char *const ids[]={"guard.lo","guard.hi"};
static void tg_event(int id,int32_t arg){
    (void)arg;
    if(id==OP1_EV_BOOT_DONE){
        uint32_t def[2]={0,0};
        for(int i=0;i<64;i++)if(note_idx[i]||i==8||i==12)def[i>>5]|=1u<<(i&31);
        for(int i=0;i<2;i++)mask[i]=op1_setting_get("trigguard",ids[i],(int32_t)def[i]);
        read_settings();op1_key_filter.fn=tg_key;
    }else if(id==OP1_EV_SETTING)read_settings();
    else if(id==OP1_EV_DISK||(id==OP1_EV_MODE&&arg!=0x0c)|| (id==OP1_EV_TRANSPORT&&op1_tape_transport()!=OP1_TAPE_STOPPED)){
        if(page)panel(CLOSED);
    }else if(id==OP1_EV_SERVICE){
        if(pending&&!token&&(recheck||(int32_t)((uint32_t)now()-earliest)>=0)){
            token=1;if(!op1_key_push(TG_TOKEN_CODE,TG_TOKEN))token=0;
        }
        if(revision!=stored){
            uint32_t v=revision;
            for(int i=0;i<2;i++)op1_setting_set_later("trigguard",ids[i],(int32_t)mask[i]);
            stored=v;
        }
    }
}
#include "panel.h"
const op1_feature_t FEATURE_trigguard={.api=OP1_FEATURE_API,.priority=1000,.name="trigguard",
    .event=tg_event,.input=tg_input,.overlay=tg_draw};
