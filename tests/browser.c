/* Input-only test. The host SDK has no native font renderer. */
#define OP1_TEXT_SIZE 0xA4
#define op1_text_ctor(...) ((void)0)
#define op1_text_set(...) ((void)0)
#define op1_text_draw(...) ((void)0)
#include <assert.h>
#include <string.h>
#include "plugins/naming/naming_feature.c"
#include "plugins/gestures/gestures.c"
static const void *link_table;
static int saved, factory, grids, deleted, changed, preset;
int op1_link_publish(const char *key,uint16_t v,const void *t,uint32_t s){
    assert(!strcmp(key,GESTURE_LINK)&&v==2&&s==sizeof api);link_table=t;return 0;
}
const void *op1_link_get(const char *key,uint16_t v,uint32_t s){
    assert(!strcmp(key,GESTURE_LINK)&&v==2&&s==sizeof api);return link_table;
}
int op1_preset_pick(op1_preset_ref *p){memset(p,0,sizeof *p);strcpy(p->name,changed?"ALT":"BAS");return !factory;}
int op1_preset_rename(const op1_preset_ref *p,const char *s){assert(!strcmp(s,"bass"));++saved;return 0;}
int op1_text_entry_open(void){return 0;}
int op1_text_entry(const op1_text_entry_t*t){++grids;return 0;}
void op1_edit_owns_turns(int on){}
void op1_toast(const char *s){}
int32_t op1_setting_value(const char *k,const char *i){return !strcmp(k,"gestures")?preset:1;}
void op1_save_clock_show(int k,int s,int c){}
static void green(int sh){
    op1_input in={.type=OP1_IN_KEY,.code=0x3c,.mode=MODE_BROWSER,.pressed=1,.shift=sh};
    assert(nm_input(&in));in.pressed=0;assert(nm_input(&in));
}
int op1_preset_delete(const op1_preset_ref *r){++deleted;return 0;}
void op1_snapshot_defer(void){}
int op1_snapshot_save(int a,int b,const char *c){return 0;}
int op1_preset_source(int a,int b,op1_preset_ref *c){return -1;}
int op1_preset_overwrite(int a,int b){return -1;}
int op1_save_clock(int*a,int*b){return 0;}
void op1_save_clock_word(const char*w){}
int op1_mode_key_held(int a){return 0;}
static void press(int code,int down,int shift){
    op1_input in={.type=OP1_IN_KEY,.code=code,.mode=MODE_BROWSER,.pressed=down,.shift=shift};
    assert(nm_input(&in));
}
static void tick(int n){while(n--)nm_event(OP1_EV_SERVICE,0);}
int main(void){
    register_profile(OP1_EV_REGISTER,0);
    preset=PROFILE_STOCK;
    press(KEY_WHITE,1,0);assert(grids==1&&!ip_on);nm_done("",0);
    preset=PROFILE_HK;
    press(KEY_WHITE,1,0);press(KEY_WHITE,0,0);assert(ip_on);
    press(KEY_RED,1,0);press(KEY_RED,0,0);assert(!ip_on&&!deleted);
    press(KEY_WHITE,1,1);tick(100);press(KEY_WHITE,0,1);tick(500);assert(!deleted);
    press(KEY_WHITE,1,1);tick(500);press(KEY_WHITE,0,1);assert(deleted==1);
    preset=PROFILE_NFP;
    press(KEY_RED,1,0);tick(100);press(KEY_RED,0,0);tick(500);assert(deleted==1);
    press(KEY_RED,1,0);changed=1;tick(500);press(KEY_RED,0,0);assert(deleted==1);changed=0;
    press(KEY_RED,1,0);tick(500);press(KEY_RED,0,0);assert(deleted==2);
    for(int sh=0;sh<=1;sh++){
        green(sh);assert(ip_on&&ip_cur==2);
        green(0);assert(ip_on&&!strcmp(ip_buf,"bass"));
        op1_input turn={.type=OP1_IN_KNOB,.code=3,.delta=-DETENT,.mode=MODE_BROWSER};
        assert(nm_input(&turn)&&!strcmp(ip_buf,"bas"));
        green(0);green(1);assert(!ip_on && saved==sh+1);
    }
    factory=1;green(1);assert(!ip_on&&saved==2);
    factory=0;link_table=0;green(0);green(0);assert(!ip_on&&saved==2);
}
