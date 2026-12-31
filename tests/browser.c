/* Input-only test. The host SDK has no native font renderer. */
#define OP1_TEXT_SIZE 0xA4
#define op1_text_ctor(...) ((void)0)
#define op1_text_set(...) ((void)0)
#define op1_text_draw(...) ((void)0)
#include <assert.h>
#include <string.h>
static unsigned test_now;
#define PV_NOW() test_now
#define PV_SLOT() 0
#include "plugins/browser/browser_feature.c"
#include "plugins/gestures/gestures.c"
static int enabled,ons,offs,loaded_alt,recording;
static void (*after)(const op1_input *);
int op1_input_after(void (*fn)(const op1_input *)){after=fn;return 0;}
int op1_tape_transport(void){return recording?OP1_TAPE_RECORDING:OP1_TAPE_STOPPED;}
void op1_key_down(const op1_note *n,int param){
    assert(n->note==60&&!n->send_midi&&n->velocity==96);ons++;pv_down(n,param);
}
void op1_key_up(const op1_note *n){assert(n->note==60);offs++;pv_up(n);}
static const void *link_table;
static int ms,slotSaved,delayed,source,bank,keys;
int op1_key_held_ms(int code){return ms;}
int op1_key_push(int code,int down){keys++;return 1;}
static int saved, factory, grids, deleted, changed, preset;
int op1_link_publish(const char *key,uint16_t v,const void *t,uint32_t s){
    if(!strcmp(key,"browser.result")){assert(v==1&&s==sizeof result_api);return 0;}
    if(!strcmp(key,"browser.fxedit")){assert(v==1&&s==sizeof browser_fx&&t==&browser_fx);return 0;}
    if(!strcmp(key,"browser.audition")){
        const uint32_t *hdr=t;
        assert(v==2&&s==8&&hdr[0]==8&&hdr[1]==2);
        return 0;
    }
    assert(!strcmp(key,GESTURE_LINK)&&v==2&&s==sizeof api);link_table=t;return 0;
}
const void *op1_link_get(const char *key,uint16_t v,uint32_t s){
    assert(!strcmp(key,GESTURE_LINK)&&v==2&&s==sizeof api);return link_table;
}
int op1_preset_pick(op1_preset_ref *p){memset(p,0,sizeof *p);p->kind=bank;p->user=!factory;strcpy(p->folder,"engine");strcpy(p->name,changed?"ALT":"BAS");return !factory;}
int op1_preset_rename(const op1_preset_ref *p,const char *s){assert(!strcmp(s,"bass"));++saved;return 0;}
int op1_text_entry_open(void){return 0;}
int op1_text_entry(const op1_text_entry_t*t){++grids;return 0;}
void op1_edit_owns_turns(int on){}
void op1_toast(const char *s){}
int32_t op1_setting_value(const char *k,const char *i){if(!strcmp(k,"browser")){assert(!strcmp(i,"preview"));return enabled;}return !strcmp(k,"gestures")?preset:1;}
void op1_save_clock_show(int k,int s,int c){}
static void green(int sh){
    op1_input in={.type=OP1_IN_KEY,.code=0x3c,.mode=MODE_BROWSER,.pressed=1,.shift=sh};
    assert(nm_input(&in));in.pressed=0;assert(nm_input(&in));
}
int op1_preset_delete(const op1_preset_ref *r){++deleted;return 0;}
void op1_snapshot_defer(void){delayed++;}
int op1_snapshot_save(int a,int b,const char *c){slotSaved++;source=1;return 0;}
int op1_preset_source(int a,int b,op1_preset_ref *c){memset(c,0,sizeof *c);c->kind=a;strcpy(c->name,loaded_alt?"ALT":"BAS");strcpy(c->folder,"engine");return factory?0:source?1:-1;}
int op1_preset_overwrite(int a,int b){return -1;}
int op1_save_clock(int*a,int*b){return 0;}
void op1_save_clock_word(const char*w){}
int op1_mode_key_held(int a){return 0;}
static void press(int code,int down,int shift){
    op1_input in={.type=OP1_IN_KEY,.code=code,.mode=MODE_BROWSER,.pressed=down,.shift=shift};
    assert(nm_input(&in));
}
static void tick(int n){while(n--)nm_event(OP1_EV_SERVICE,0);}
static void scroll(int row){
    op1_input turn={.type=OP1_IN_KNOB,.code=1,.delta=1024,.mode=MODE_BROWSER};
    assert(!nm_input(&turn));changed=row;after(&turn);
}
static void advance(unsigned ms){test_now+=PV_MS(ms);tick(1);}
int main(void){
    register_profile(OP1_EV_REGISTER,0);
    bank=2;factory=1;browser_fx.edit(2,1,0);assert(!ip_on);
    factory=0;browser_fx.edit(3,1,0);assert(!ip_on);
    browser_fx.edit(2,0,1);assert(ip_on);
    browser_fx.edit(2,0,0);assert(ip_on);
    ip_stop();browser_fx.edit(2,0,0);assert(!ip_on);
    browser_fx.edit(2,1,0);assert(ip_on);
    browser_fx.edit(2,1,0);assert(!ip_on);
    for(bank=0;bank<2;bank++){
        op1_input key={.type=OP1_IN_KEY,.code=0x2d,.mode=bank,.pressed=1};
        source=0;ms=1;nm_input(&key);ms=1100;tick(1);
        nm_event(OP1_EV_SAVE_HOLD,bank<<8);
        assert(delayed==bank+1);ms=1999;tick(2);assert(slotSaved==bank);
        ms=2000;tick(4);assert(slotSaved==bank+1&&!ip_on);assert(((nf_counter>>8)&255)==NF_RENAMING+1);
        ms=2999;tick(1);assert(!ip_on);
        ms=3000;tick(3);assert(keys==4*(bank+1)&&ip_on);
        press(KEY_RED,1,0);press(KEY_RED,0,0);assert(!ip_on);
        key.pressed=0;nm_input(&key);ms=0;
    }
    bank=0;
    op1_input k={.type=OP1_IN_KEY,.code=0x2d,.mode=0,.pressed=1};
    ms=1000;nm_input(&k);tick(1);nm_event(OP1_EV_SAVE_HOLD,0);
    k.pressed=0;ms=0;nm_input(&k);tick(4);
    assert(ns.phase==NS_IDLE&&slotSaved==2);
    assert(((nf_pending>>24)&15)==NF_CANCELLED);
    result_api.done();assert(((nf_pending>>24)&15)==NF_RENAMED);
    press(KEY_RED,1,0);tick(100);press(KEY_RED,0,0);tick(500);assert(deleted==0);
    press(KEY_RED,1,0);changed=1;tick(500);press(KEY_RED,0,0);assert(deleted==0);changed=0;
    press(KEY_RED,1,0);tick(500);press(KEY_RED,0,0);assert(deleted==1);
    for(bank=2;bank<=5;bank++){
        press(KEY_RED,1,0);tick(120);
        assert((nf_counter>>16)==bank && ((nf_counter>>8)&255)==NF_DELETING+1);
        press(KEY_RED,0,0);tick(500);assert(!nf_counter&&deleted==1);
    }
    bank=0;
    op1_input plain={.type=OP1_IN_KEY,.code=0x3c,.mode=MODE_BROWSER,.pressed=1};
    assert(!nm_input(&plain)&&!ip_on);
    plain.pressed=0;assert(!nm_input(&plain)&&!ip_on);
    for(int sh=0;sh<=1;sh++){
        green(1);assert(ip_on&&ip_cur==2);
        green(0);assert(ip_on&&!strcmp(ip_buf,"bass"));
        op1_input turn={.type=OP1_IN_KNOB,.code=3,.delta=-DETENT,.mode=MODE_BROWSER};
        assert(nm_input(&turn)&&!strcmp(ip_buf,"bas"));
        green(0);green(1);assert(!ip_on && saved==sh+1);
    }
    factory=1;green(1);assert(!ip_on&&saved==2);
    factory=0;link_table=0;green(0);green(0);assert(!ip_on&&saved==2);

    /* Save completion can come after the 3 s request and release. */
    k.pressed=1;ms=10;source=0;nm_input(&k);nm_event(OP1_EV_SAVE_HOLD,0);
    ms=2000;tick(1);source=0;ms=3050;tick(1);assert(!ip_on);
    k.pressed=0;ms=0;nm_input(&k);source=1;tick(4);assert(ip_on&&!grids);
    press(KEY_RED,1,0);press(KEY_RED,0,0);assert(!ip_on);
    nm_event(OP1_EV_REGISTER,0);source=1;changed=0;loaded_alt=1;
    scroll(1);advance(150);assert(!ons&&!pv_pending);
    enabled=1;test_now=0xffff0000u;scroll(0);advance(50);scroll(1);advance(119);assert(!ons);
    advance(1);assert(ons==1);scroll(1);advance(449);assert(!offs);
    advance(1);assert(offs==1);
    scroll(0);advance(130);assert(ons==1);loaded_alt=0;advance(20);assert(ons==2);
    scroll(1);advance(1);assert(offs==2);advance(1001);assert(ons==2&&!pv_pending);
    bank=1;scroll(0);advance(150);assert(!pv_pending&&ons==2);
    bank=0;factory=1;loaded_alt=1;scroll(1);advance(120);assert(ons==3);
    nm_event(OP1_EV_MODE,0);assert(offs==3);
    recording=1;scroll(0);advance(200);assert(!pv_pending&&ons==3);
    recording=0;scroll(1);pv_down(&audition,0);advance(200);pv_up(&audition);assert(ons==3);
    scroll(0);nm_event(OP1_EV_DISK,1);advance(120);assert(!pv_pending);
}
