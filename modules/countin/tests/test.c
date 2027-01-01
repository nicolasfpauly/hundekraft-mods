#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "op1_synth.h"
static unsigned lines,red;
static void line_test(const op1_pt *a,const op1_pt *b,int w,const uint8_t *rgba){
    assert(w>0 && w<=18*1024);
    assert(a->x>=111*1024 && b->x<=209*1024);
    assert(a->y>=39*1024 && b->y<=91*1024);
    assert(b->x>=111*1024 && a->x<=209*1024);
    assert(b->y>=39*1024 && a->y<=91*1024);
    if(rgba[0]>rgba[1])red++;
    lines++;
}
#undef op1_raster_line
#define op1_raster_line(r,a,b,w,c) line_test(a,b,w,c)
#include "tape/countin.c"
_Alignas(8) uint8_t host_metro[0x40];
int32_t host_tape_state,host_tape_run,host_tape_speed,host_tape_pos;
int16_t host_out_l[64],host_out_r[64];
int host_input_mode;
uint8_t ci_beats=4,ci_click,ci_sound,ci_thr;
volatile uint8_t pu_mode;
static int armkey=2,threshold=2,starts,mics;
int op1_tape_view_open(void){return 0;}
int32_t op1_setting_value(const char*f,const char*k){
 if(strcmp(f,"countin"))return 0;
 return !strcmp(k,"armkey")?armkey:threshold;
}
void op1_toast(const char*s){(void)s;}
void op1_countin_register(const op1_countin_t*p){assert(p);}
void host_set_mode(void){}
void host_dispatch_key(int k,int down){
 if(k==0x2b&&down){mics++;host_input_mode=host_input_mode?0:2;}
 if(k==0x21){if(down&&TAPE_STATE==0)TAPE_STATE=3;else if(!down&&TAPE_STATE==3)TAPE_STATE=0;}
 if(k==0x22&&down){starts++;TAPE_STATE=4;}
}
static int key(int code,int down,int shift){
 op1_input in={.type=OP1_IN_KEY,.code=code,.pressed=down,.shift=shift,.mode=2};
 return ci_input(&in)||ci_key(code,down,1);
}
static void wrap(void){M_PHASE=M_LEN;}
static void beat(void){M_PHASE=0;since_wrap=2000;ci_metro(wrap);ci_tick();}
static void sound(void){
 assert(key(0x2b,1,0));assert(key(0x21,1,0));assert(key(0x2b,0,0));assert(key(0x21,0,0));
}
/* Link the SDK's own kn_armkey.c so we exercise its MIDI and physical note paths. */
uint32_t kn_armrec(int);
void kn_armkey_down(int,int);
void kn_armkey_midi(const volatile uint8_t *);
int host_midi_ch=3;
static int opened,notes,plays,resets,last_rt;
void host_mode(int m){opened=m;}
void host_play(void){plays++;TAPE_STATE=4;}
void host_note_key(int k,int sh){(void)k;(void)sh;notes++;}
void host_beats_reset(void){resets++;}
void host_midi_spp(int32_t p){(void)p;}
void host_midi_rt(int s){last_rt=s;}
int op1_countin_pending(void){return ci_pending();}
static void test_arming(void){
    uint8_t msg[4]={9,0x93,60,90};
    for(armkey=0;armkey<=2;armkey++){
        opened=0;
        assert((kn_armrec(2)!=0)==(armkey==1)&&opened==2);
        TAPE_STATE=6;
        kn_armkey_down(4,0);
        assert(notes==armkey+1&&TAPE_STATE==(armkey==1?4:6));
    }
    assert(plays==1&&resets==1&&last_rt==0xfa);
    armkey=1;TAPE_STATE=6;
    msg[1]=0x92;kn_armkey_midi(msg);
    msg[1]=0x93;msg[3]=0;kn_armkey_midi(msg);
    assert(TAPE_STATE==6&&plays==1);
    msg[3]=90;kn_armkey_midi(msg);kn_armkey_midi(msg);
    assert(TAPE_STATE==4&&plays==2);
    TAPE_STATE=0;ci_obs_ok=1;sound();assert(ci_wait);
    kn_armkey_down(5,0);kn_armkey_midi(msg);
    assert(plays==2&&TAPE_STATE==6&&ci_wait);
    ci_cancel();ci_obs_ok=0;TAPE_STATE=0;
}
int main(void){
 M_LEN=0x15888000;test_arming();
 for(armkey=0;armkey<2;armkey++){TAPE_STATE=6;assert(!key(0x22,1,0)&&!ci_pending());}
 armkey=2;TAPE_STATE=0;assert(!key(0x22,1,0));
 for(ci_beats=4;ci_beats<=16;ci_beats*=2){
   int before=starts;TAPE_STATE=6;
   assert(key(0x22,1,0)&&key(0x22,0,0)&&ci_on);
   armkey=1;kn_armkey_down(5,0);assert(plays==2&&TAPE_STATE==6);armkey=2;
   for(int i=0;i<ci_beats;i++){
       beat();assert(starts==before&&ci_pending());
       assert(count_digit()==1+i%4);
       lines=red=0;ci_draw();assert(lines>=16&&red==1);
   }
   beat();assert(starts==before+1&&!ci_pending()&&TAPE_STATE==4);
   lines=0;ci_draw();assert(!lines);
 }
 ci_beats=4;TAPE_STATE=6;assert(key(0x22,1,0));key(0x22,0,0);key(0x23,1,0);assert(!ci_pending());
 TAPE_STATE=0;assert(!key(0x2b,1,1));assert(key(0x2b,1,0)&&key(0x2b,0,0)&&mics==1);
 sound();assert(!ci_pending()&&TAPE_STATE==0);
 ci_obs_ok=1;
 for(threshold=0;threshold<7;threshold++){
   int before=starts;TAPE_STATE=0;host_input_mode=threshold%2?0:2;
   sound();assert(ci_wait&&TAPE_STATE==6&&host_input_mode==0&&!ci_on);
   int16_t block[64]={0};ci_snd_obs(block,0,0,44100);
   block[0]=ci_thr_lin[threshold]-1;block[1]=-block[0];ci_snd_obs(block,0,0,44100);ci_tick();assert(ci_wait&&starts==before);
   block[0]++;block[1]--;ci_snd_obs(block,0,0,44100);ci_tick();ci_tick();assert(starts==before+1&&!ci_pending());
 }
 TAPE_STATE=0;sound();key(0x23,1,0);assert(!ci_pending());
 TAPE_STATE=3;ci_sound=1;ci_thr=4;ci_key(0x21,1,1);assert(ci_key(1,1,1)&&ci_wait&&trigger_index==4);ci_cancel();
 puts("PASS SDK arm from other screens / physical KEY / MIDI / pending lockout / PLAY bypass, armed PLAY 4/8/16, next beat, STOP, MIC tap, Shift+MIC, busy observer, seven thresholds, native SOUND");
}
