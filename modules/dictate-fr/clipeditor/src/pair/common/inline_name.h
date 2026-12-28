/* Clip Editor names are edited over the waveform. The input thread only
 * updates the working copy. SERVICE validates and commits the selection. */
#include "../../op1_link.h"
#include "../../plugins/gestures/gestures.h"
/* Resolve once per edit. Keep standalone behaviour when Gestures is absent. */
static const gesture_api_v2 *ce_profile;
static void ce_bind_profile(void){
    const gesture_api_v2 *g=op1_link_get(GESTURE_LINK,2,sizeof *g);
    ce_profile=g && g->version==2 && g->size>=sizeof *g && g->click && g->turn && g->apply ? g : 0;
}
static struct {
    volatile int active, result;
    const char *label;
    void (*done)(const char *,int);
    int delta[4],cursor;
    char name[LIB_NAME+1];
} ce_name;
static int lib_name_open(const char *label,const char *initial,void (*done)(const char *,int)){
    if(ce_name.active)return 0;
    dc_close();ce_bind_profile();
    int n=0;
    while(n<LIB_NAME&&initial[n]){ce_name.name[n]=initial[n];n++;}
    ce_name.name[n]=0;ce_name.cursor=n?n-1:0;
    for(int i=0;i<4;i++)ce_name.delta[i]=0;
    ce_name.label=label;ce_name.done=done;ce_name.result=0;
    ce_name.active=1;op1_edit_owns_turns(1);op1_screen_redraw();return 1;
}
static void ce_finish(int ok){
    if(!ce_name.active)return;
    ce_name.active=0;op1_edit_owns_turns(0);
    ce_name.done(ce_name.name,ok);op1_screen_redraw();
}
static int ce_input(const op1_input *in){
    if(!ce_name.active)return 0;
    int steps=0;
    enum gesture_action a;
    if(in->type==OP1_IN_KNOB){
        unsigned i=in->code;
        if(i>=4||ce_name.result)return 1;
        int d=ce_name.delta[i]+in->delta;
        steps=d/1024;ce_name.delta[i]=d%1024;
        if(!steps)return 1;
        a=ce_profile?ce_profile->turn(i):g_turn[i];
    }else{
        unsigned i=(unsigned)in->code-0x3b;
        if(i>=4){
            if(in->code==KEY_SHIFT)return 0;
            if(in->pressed)ce_name.result=-1;
            return 0;
        }
        if(!in->pressed||ce_name.result)return 1;
        a=ce_profile?ce_profile->click(1,i,in->shift):gesture_click(1,i,in->shift);
    }
    if(a==G_CONFIRM)ce_name.result=1;
    else if(a==G_CANCEL)ce_name.result=-1;
    else if((ce_profile?ce_profile->apply:gesture_apply)(a,steps,ce_name.name,sizeof ce_name.name,&ce_name.cursor,lib_chars))
        op1_screen_redraw();
    return 1;
}
