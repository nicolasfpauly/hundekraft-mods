/* Stock HK 3.4. Observe the native picker. Only the main loop plays notes. */
#include "../op1_feature_tape.h"
#ifndef OP1_HOST
#define PV_NOW() op1_cycles()
#define PV_SLOT() op1_current_slot()
#endif
#define PV_MS(x) ((x)*400000u)
static op1_note audition = {60,96,0,{0},0};
static volatile unsigned pv_epoch, pv_pending, pv_at, pv_held[4];
static volatile int pv_sounding, pv_own, pv_armed;
static unsigned pv_since, pv_retry;
static op1_preset_ref pv_before, pv_target;
static int pv_turn;

static int pv_same(const op1_preset_ref *a,const op1_preset_ref *b){
    return !a->kind && !b->kind && a->user==b->user &&
        ns_equal(a->name,b->name) && ns_equal(a->folder,b->folder);
}
static void pv_cancel(void){pv_pending=0; ++pv_epoch;}
static void pv_down(const op1_note *n,int param){
    (void)param;
    if(pv_own || (unsigned)n->note>=128)return;
    pv_held[n->note>>5]|=1u<<(n->note&31);
    if(n->note==60)pv_sounding=0; /* release now belongs to the player */
    pv_cancel();
}
static void pv_up(const op1_note *n){
    if(!pv_own && (unsigned)n->note<128)pv_held[n->note>>5]&=~(1u<<(n->note&31));
}
static const op1_note_input pv_notes={pv_down,pv_up};
static void pv_stop(void){
    if(!pv_sounding)return;
    pv_sounding=0;
    pv_own=1;op1_key_up(&audition);pv_own=0;
}
static void pv_input(const op1_input *in){
    pv_turn=0;
    if(in->type==OP1_IN_KEY&&!in->pressed)return;
    if(in->mode==MODE_BROWSER && in->type==OP1_IN_KNOB && in->code==1 &&
       in->delta && !ip_on && nm_del<0 && ns.phase==NS_IDLE &&
       op1_setting_value("browser","preview")==1 && !op1_text_entry_open() &&
       op1_preset_pick(&pv_before)>=0 && !pv_before.kind){
        pv_turn=1;
    }else if(pv_pending||pv_sounding)pv_cancel();
}
static void pv_after(const op1_input *in){
    if(!pv_turn || in->type!=OP1_IN_KNOB || in->code!=1)return;
    pv_turn=0;
    op1_preset_ref r;
    if(in->mode!=MODE_BROWSER || op1_preset_pick(&r)<0 || r.kind){pv_cancel();return;}
    if(pv_same(&r,&pv_before))return;
    pv_cancel();
    ref_copy(&pv_target,&r);
    pv_at=PV_NOW();pv_pending=1;
}
static unsigned pv_play_epoch;
static void pv_service(void){
    if(!pv_sounding&&!pv_pending)return;
    unsigned now=PV_NOW(), epoch=pv_epoch;
    if(ip_on||nm_del>=0||ns.phase!=NS_IDLE||op1_text_entry_open()||pv_armed||
       op1_tape_transport()==OP1_TAPE_RECORDING||op1_setting_value("browser","preview")!=1||
       (pv_held[0]|pv_held[1]|pv_held[2]|pv_held[3])){
        pv_cancel();pv_stop();return;
    }
    if(pv_sounding&&(epoch!=pv_play_epoch||now-pv_since>=PV_MS(450)))pv_stop();
    if(!pv_pending)return;
    unsigned age=now-pv_at;
    if(age<PV_MS(120))return;
    if(age>PV_MS(1000)){pv_pending=0;return;}
    if(pv_retry==epoch && now-pv_since<PV_MS(20))return;
    pv_retry=epoch;pv_since=now;
    op1_preset_ref selected,loaded;
    if(op1_preset_pick(&selected)<0||!pv_same(&selected,&pv_target))return;
    if(op1_preset_source(0,PV_SLOT(),&loaded)!=selected.user ||
       !ns_equal(selected.name,loaded.name) ||
       ((selected.user||loaded.folder[0])&&!ns_equal(selected.folder,loaded.folder)))return;
    if(epoch!=pv_epoch||!pv_pending)return;
    pv_pending=0;pv_play_epoch=epoch;pv_sounding=1;
    pv_own=1;op1_key_down(&audition,0);pv_own=0;
}
static void pv_event(int id,int arg){
    if(id==OP1_EV_REGISTER)op1_input_after(pv_after);
    if(id==OP1_EV_NOTES_RESET){
        pv_sounding=0;
        for(int i=0;i<4;i++)pv_held[i]=0;
    }
    if(id==OP1_EV_TRANSPORT)pv_armed=arg==6;
    if(id==OP1_EV_DISK||id==OP1_EV_SAVE_HOLD||id==OP1_EV_SLOT||
       (id==OP1_EV_MODE&&arg!=MODE_BROWSER)||id==OP1_EV_TRANSPORT||id==OP1_EV_SETTING){
        pv_cancel();pv_stop();
    }
    if(id==OP1_EV_SERVICE)pv_service();
}
