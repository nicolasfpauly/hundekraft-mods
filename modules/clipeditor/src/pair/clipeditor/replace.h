/* Drop owns progress and completion. The renderer never edits Tape. */
#define NFP_NOTIFY_DRAW
#include "../../shared/notifications.h"
static void ce_popup_draw(void *r){
    int state=ce_meter;
    if(!r || state<=0 || state>101)return;
    if(state==101){
        unsigned elapsed=(uint32_t)(CYCLES()-ce_done_at)/400000u;
        nfp_notify_success(r,NF_REPLACE,elapsed);
    }else nfp_notify_progress(r,NF_REPLACE,(unsigned)state);
}
