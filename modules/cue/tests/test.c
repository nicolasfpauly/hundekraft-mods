#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define CUE_TEST
#define op1_screen_redraw() ((void)0)
enum {OP1_IN_KEY=1,OP1_IN_KNOB,OP1_EV_MODE,OP1_EV_TAPE_EDIT,OP1_EV_TAPE_DRAINED,OP1_EV_TAPE_SWITCH,OP1_EV_SERVICE,OP1_EV_DISK};
enum {OP1_TAPE_RECORDING=2};
typedef struct {int type,code,pressed,shift,delta,mode,screen;} op1_input;
typedef struct {int start,stop;} op1_tape_clip;
static int pu_mode,pos,num,db[4][8],tapeNo,rows=320,tr,la,lb,m[32];
static uint32_t simclock,ras[4]={1,160,512,320};
static uint16_t frame[400*256];

#define op1_tape_stefan() 0
#define op1_tape_view_open() 0
#define op1_tape_zoom_q10() 40960
#define op1_tape_track() 0
#define op1_tape_current() tapeNo
static int counting;
#define op1_countin_pending() counting
#define op1_cycles() simclock
#define op1_tape_transport() tr
#define op1_tape_pos_get() pos
#define op1_raster() ras
static int live=1;
static uint32_t signature;
#define op1_raster_live(r) live
#define op1_screen_hash(s,v) (signature=(v))
#define op1_panel_rows(r) rows
static int op1_tape_pos_set(int at){pos=at;return 0;}
static int op1_tape_loop_set(int on,int a,int b){la=a;lb=b;return !on;}

static int op1_setting_get(const char *f,const char*k,int d){return db[k[1]-49][k[3]-49];}
static void op1_setting_set(const char*f,const char*k,int v){db[k[1]-49][k[3]-49]=v;}
static int op1_tape_markers_get(int *a,int count){if(num>=0)memcpy(a,m,num*4);return num;}
static int op1_tape_markers_set(int *a,int count){assert(count<=32);for(int i=1;i<count;i++)assert(a[i]>a[i-1]);num=count;memcpy(m,a,count*4);return 0;}
static op1_tape_clip takes[4]={{0,360*44100}};
static int op1_tape_clips_get(int t,op1_tape_clip *c,int max){if(!takes[t].stop)return 0;assert(max>0);*c=takes[t];return 1;}
#include "../src/cue.c"
static int key(int k,int d){op1_input in={1,k,d,0,0,2,0};return input(&in);}
static void tap(int k,int dt){assert(key(k,1));simclock+=400000u*dt;service();assert(key(k,0));service();}
int main(void){
 memset(db,-1,sizeof db);event(OP1_EV_SERVICE,0);
 assert(!key(4,1));
 for(int i=0;i<8;i++){pos=i*44100;tap(keys[i],650);assert(cue[i]==pos);}
 for(rows=320;rows<=400;rows+=rows==320?56:24){
  ras[1]=rows/2;ras[3]=rows;
  for(int i=0;i<8;i++){
   pos=cue[i];memset(frame,0,sizeof frame);draw();
   int size=12*rows/320;
   for(int u=0;u<size;u++)for(int v=0;v<size;v++){
    unsigned l=badges[i][(v*12/size)*12+u*12/size];
    assert(frame[(rows-1-167*rows/320-u)*256+115*rows/320+v]==((l>>3)*2049+(l>>2)*32));
   }
  }
 }
 rows=ras[3]=320;ras[1]=160;
 // Tape + REC belongs to HK Punch. Numbers stay visible, edits and jumps stay locked.
 assert(!key(0x21,1));assert(!key(0x21,0));
 for(pu_mode=1;pu_mode<=2;pu_mode++){
  tr=pu_mode==2?OP1_TAPE_RECORDING:0;
  pos=44100;service();memset(frame,0,sizeof frame);draw();
  assert(frame[(319-167)*256+115]==65535);
  assert(frame[(319-207)*256+115]==0x738e);
  tap(keys[2],60);tap(keys[4],700);tap(0x3e,50);
  assert(pos==44100&&cue[1]==44100&&cue[4]==4*44100&&num==8);
 }
 pu_mode=tr=0;
 counting=1;pos=123;tap(keys[2],40);tap(keys[1],650);tap(0x3e,30);assert(pos==123&&cue[1]==44100&&cue[0]==0);counting=0;
 assert(num==8);pos=123;tap(keys[2],60);assert(pos==88200);tap(keys[2],80);assert(la==88200&&lb==132300);
 tap(keys[7],40);tap(keys[7],50);assert(la==88200&&lb==132300);
 pos=1;tap(keys[3],600);assert(num==8&&cue[3]==0&&cue[0]==-1);
 tap(0x3e,20);assert(cue[3]==-1&&num==8);
 tr=2;pos=999;tap(keys[2],700);assert(pos==999&&num==8);tr=0;
 for(int i=8;i<32;i++)m[i]=i*44100;
 num=32;pos=33*44100;tap(keys[0],900);assert(cue[0]==-1&&num==32);
 pos=0;op1_input o={2,3,0,0,1024,2,0};assert(!input(&o));service();
 assert(active_at(0)==-1&&active_at(44100)==1&&active_at(88199)==1&&active_at(88200)==2);
 assert(!key(4,0));assert(!key(4,1));simclock+=MS(999);service();assert(!overview);
 simclock+=MS(1);service();assert(overview&&lanes[0][0]&&column(END-1)==319);
 assert(column(END)==319&&column(0)==0);
 pos=44100;draw();assert(frame[(319-0)*256+113]==65535&&frame[(319-14)*256+113]<0x8000);
 assert(!key(4,0)&&!overview);assert(!key(4,1));tap(keys[1],80);simclock+=MS(1200);service();assert(!overview);
 draw();assert(frame[(319-167)*256+115]==65535);pos=0;
 for(rows=320;rows<=400;rows+=rows==320?56:24){
  ras[1]=rows/2;ras[3]=rows;memset(frame,0,sizeof frame);
  draw();int count=0;for(int k=0;k<400*256;k++)count+=frame[k]!=0;assert(count>80);
 }
 rows=ras[3]=320;ras[1]=146;pos=44100;memset(frame,0,sizeof frame);
 draw();assert(frame[(319-167)*256+115]==65535);
 live=0;memset(frame,0,sizeof frame);draw();uint32_t old=signature;
 pos=88200;draw();assert(old!=signature&&!frame[(319-167)*256+115]);
 live=1;pos=44100;overview=1;draw();assert(frame[(319-0)*256+113]==65535);
 for(int x=0;x<320;x++)for(int y=146;y<256;y++)assert(!frame[x*256+y]);
 overview=0;ras[1]=160;
 assert(!key(4,0));assert(!input(&o));assert(!key(keys[0],1));
 tapeNo=1;event(OP1_EV_TAPE_SWITCH,256);assert(cue[2]<0);tapeNo=0;event(OP1_EV_TAPE_SWITCH,1);assert(cue[2]==88200);
 m[2]=88500;service();assert(cue[2]<0);
 op1_input shifted={1,4,1,1,0,2,0};assert(!input(&shifted)&&!tape);
 assert(!key(4,1));num=-1;tap(keys[1],650);assert(cue[1]==44100);
 num=32;tap(keys[1],30);simclock+=400000u*400;service();assert(prev==-1);
 takes[0]=(op1_tape_clip){70*44100,90*44100};
 takes[3]=(op1_tape_clip){10*44100,30*44100};
 assert(snapshot()&&view_start==10*44100&&view_stop==90*44100);
 assert(!inside(0)&&!inside(END)&&column(50*44100)==160);
 assert(lanes[3][0]&&lanes[3][79]&&!lanes[3][80]);
 assert(!lanes[0][239]&&lanes[0][240]&&lanes[0][319]);
 overview=1;pos=0;memset(frame,0,sizeof frame);draw();
 assert(!frame[319*256+113]&&frame[319*256+130]!=65535);
 memset(takes,0,sizeof takes);
 assert(snapshot()&&view_start==0&&view_stop==END&&!lanes[0][319]);
 assert(column(END-1)==319&&column(END/2)==160);
 takes[2]=(op1_tape_clip){123,124};
 assert(snapshot()&&lanes[2][0]&&lanes[2][319]);
 puts("OK: fitted range, gaps, empty tape, single sample, cropped cues, 8 keys, hold, jump, section, duplicate, unlink, recording, full map, overview, dim badges, Punch arm and record, three panels, short raster, redraw hash, tape switch, native delete");
}
