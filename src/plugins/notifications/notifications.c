/* HK 3.4 beta 32. Visual test only. No filesystem, save clock or tape calls. */
#ifndef NF_TEST
#include "op1_synth.h"
#endif
#define NFP_NOTIFY_DRAW
#include "../../shared/notifications.h"
static const int32_t unit[9]={1024,0,0,0,1024,0,0,0,1024};
static uint32_t title[OP1_TEXT_SIZE/4],help[OP1_TEXT_SIZE/4];
static int ready;
static const char *const labels[]={"01  saving","02  saved","03  cancelled","04  replace","05  deleting","06  overwriting","07  review","08  writing","09  renaming","10  renamed","11  full"};
static const unsigned contexts[NF_COUNT]={NI_FX,NI_LFO,NI_DRUM,NI_LIBRARY,NI_LIBRARY,NI_SYNTH,NI_LIBRARY,NI_LIBRARY,NI_SEQ,NI_SEQ,NI_FX};
static volatile unsigned command;
static unsigned last,row,ms,carry,automatic,reference,paused;
static int label=-1,footer=-1;
static void push(int k){command=k<0?1:k==0?2:k==1?3:k==2?4:5;}
static void turn(int k,int delta){if(k==0&&delta)command=delta>0?6:7;}
static void init(void *scr){
    (void)scr;
}
static void prepare_labels(void){
    if(ready)return;
    ready=1;
    op1_text_ctor_a(title,160*1024,16,12,nf_ink,1);
    op1_text_ctor_a(help,160*1024,132,10,nf_ink,1);
    label=footer=-1;
}
static void update(void *scr,int dt){
    prepare_labels();
    unsigned now=op1_cycles(),elapsed=now-last;last=now;
    unsigned c=command;command=0;
    if(c==1){row=0;automatic=1;reference=paused=ms=carry=0;}
    if(c==2){automatic=paused=reference=ms=carry=0;}
    if(c==3){automatic=!automatic;paused=reference=ms=carry=0;}
    if(c==4)reference=!reference;
    if(c==5)paused=!paused;
    if(c==6||c==7){
        row=(row+(c==6?1:NF_COUNT-1))%NF_COUNT;
        automatic=paused=reference=ms=carry=0;
    }
    if(!c&&!reference&&!paused){
        if(elapsed>100000000u)elapsed=100000000u;
        carry+=elapsed;ms+=carry/400000u;carry%=400000u;
        if(ms>=2500){ms-=2500;if(automatic)row=(row+1)%NF_COUNT;}
    }
    int top=reference?NF_COUNT:(int)row;
    int status=reference?3:paused?2:automatic?1:0;
    if(label!=top){label=top;op1_text_set(title,reference?"r246  saving":labels[row]);}
    if(footer!=status){footer=status;op1_text_set(help,reference?"reference   /   white to return":paused?"paused   /   orange to resume":automatic?"auto   /   blue to select":"manual   /   green for auto");}
    unsigned phase=reference?0:ms>=2200?300:row==NF_CANCELLED||row==NF_FULL?1:(row==NF_SAVED||row==NF_RENAMED)?(ms>=192?100:ms/8):ms<1600?ms/25:ms>=1792?100:64+(ms-1600)/8;
    op1_screen_hash(scr,0x4e000000u|(top<<16)|(status<<12)|phase);
    op1_screen_draw(scr,dt);
    void *r=op1_raster();if(!r)return;
    if(reference)nf_art(r,1);else nf_draw_kind(r,row,ms,contexts[row]);
    op1_text_draw(title,r,unit);op1_text_draw(help,r,unit);
}
#ifndef NF_TEST
static const op1_screen_t screen={init,update};
static const op1_page_t page={0,"usbout.svg",&screen,push,turn};
static const char *const claims[]={"view:notifications",0};
const op1_feature_t FEATURE_notifications={.api=OP1_FEATURE_API,.priority=1300,.name="notifications",.view=&page,.claims=claims};
#endif
