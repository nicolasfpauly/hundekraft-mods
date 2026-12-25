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
static int saved, factory;
int op1_link_publish(const char *key,uint16_t v,const void *t,uint32_t s){
    assert(!strcmp(key,GESTURE_LINK)&&v==1&&s==sizeof api);link_table=t;return 0;
}
const void *op1_link_get(const char *key,uint16_t v,uint32_t s){
    assert(!strcmp(key,GESTURE_LINK)&&v==1&&s==sizeof api);return link_table;
}
int op1_preset_pick(op1_preset_ref *p){memset(p,0,sizeof *p);strcpy(p->name,"BAS");return !factory;}
int op1_preset_rename(const op1_preset_ref *p,const char *s){assert(!strcmp(s,"bass"));++saved;return 0;}
int op1_text_entry_open(void){return 0;}
int op1_text_entry(const op1_text_entry_t*t){assert(0);return -1;}
void op1_edit_owns_turns(int on){}
void op1_toast(const char *s){}
int32_t op1_setting_value(const char *k,const char *i){return 1;}
void op1_save_clock_show(int k,int s,int c){}
static void green(int sh){
    op1_input in={.type=OP1_IN_KEY,.code=0x3c,.mode=MODE_BROWSER,.pressed=1,.shift=sh};
    assert(nm_input(&in));in.pressed=0;assert(nm_input(&in));
}
int main(void){
    register_profile(OP1_EV_REGISTER,0);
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
