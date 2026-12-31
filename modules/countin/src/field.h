/* nfp, modifications for HK 3.4 beta 32. GPL-3.0-or-later with OP-1 permission. */
#include "../op1_feature_midi.h"
#ifdef OP1_HOST
extern int host_input_mode;
#define INPUT_MODE host_input_mode
#define CI_DISPATCH host_dispatch_key
#else
#define INPUT_MODE (*(volatile int32_t *)0xFF8010B0)
#define CI_DISPATCH ((void (*)(int,int))0x019B6C74)
#endif

// Only defer plain MIC in stopped Tape. An unused press is replayed on release.
static uint8_t mic_down, rec_taken, play_taken;
static int mic_context(void){
    return !CI_STEFAN() && !pu_mode && !op1_tape_view_open();
}
static void mic_tap(void){
    CI_DISPATCH(0x2b,1);
    CI_DISPATCH(0x2b,0);
}
static int field_mic(const op1_input *in){
    if(in->type!=OP1_IN_KEY)return 0;
    if(in->code==0x21 && rec_taken){
        if(!in->pressed)rec_taken=0;
        return 1;
    }
    if(in->code==0x2b){
        if(mic_down){
            if(!in->pressed){
                int replay=mic_down==1;
                mic_down=0;
                if(replay && in->mode==2 && !in->shift && TAPE_STATE==0 && mic_context())mic_tap();
            }
            return 1;
        }
        if(in->pressed && !in->shift && in->mode==2 && TAPE_STATE==0 && !ci_pending() && mic_context()){
            mic_down=1;return 1;
        }
    }
    if(mic_down!=1 || !in->pressed)return 0;
    mic_down=2;
    if(in->code!=0x21)return 0;
    rec_taken=1;
    if(in->shift || in->mode!=2 || TAPE_STATE!=0 || ci_pending() || !mic_context())return 1;
    if(!ci_obs_ok){op1_toast("input busy");return 1;}
    if(INPUT_MODE==2)mic_tap();
    if(INPUT_MODE!=0){op1_toast("check input");return 1;}
    // Let stock REC check the tape and arm it before latching for sound.
    CI_DISPATCH(0x21,1);
    int ok=ci_arm_sound(op1_setting_value("countin","threshold"));
    CI_DISPATCH(0x21,0);
    if(!ok)op1_toast("not armed");
    return 1;
}
static int field_play(int code,int pressed){
    if(code!=0x22)return 0;
    if(!pressed){int taken=play_taken;play_taken=0;return taken;}
    if(play_taken)return 1;
    if(TAPE_STATE!=6 || CI_STEFAN() || pu_mode)return 0;
    if(ci_pending()){play_taken=1;return 1;}
    if(op1_setting_value("countin","armkey")!=2)return 0;
    play_taken=1;ci_ext=0;ci_begin();return 1;
}
