#define OP1_HOST
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "op1_synth.h"
#include "op1_feature_tape.h"
static int16_t words[8]={0,1,3,12,1,0,0,-9727},stage[8],audio[64],xyz[3],env[4],bounds[3]={0,32767,1};
static int32_t pitch_data[128];
static int enabled=1,recording,tempo=1200,head=200000,seq=4,strip=1;
#define FX_ENABLED(pos) enabled
static int view_pos,midi_class=1;
#define MIDI_CLASS(pos) midi_class
#define VIEW_POS() view_pos
#define LFO_WORDS(pos) words
#define CUR_SLOT(pos) 0
#define LFO_ON(pos) enabled
#define ENV_ROW(k) bounds
#define ENV_WORDS() env
#define ACCEL_XYZ xyz
#define PITCH_BUF pitch_data
#define MIX_BUS audio
#define STAGE stage
#define DRUM_FX_TYPE() 0
#define SYNTH_FX_TYPE() 0
#define FX_KNOB_MOD(m,r,v) (*(v)=*(m))
#define KNOB_RANGE_DRUM(k,m,e,w) (stage[k]=*(m))
#define KNOB_RANGE_SYNTH(k,m,e,w) (stage[k]=*(m))
#define ENV_MOD(k,m,w) (stage[k]=*(m))
#include "../src/plugins/jackpot/jackpot.c"
int op1_input_current(void){return 0;}
int op1_bus_insert_on(void){return strip;}
const char *op1_seq_mod_label(int mode,int k){return k<seq?"GT":0;}
int op1_tape_transport(void){return recording?OP1_TAPE_RECORDING:0;}
int32_t op1_tape_bpm10(void){return tempo;}
int op1_tape_bpm10_set(int32_t b){tempo=b;return 0;}
int32_t op1_tape_pos_get(void){return head;}
int op1_tape_pos_set(int32_t p){head=p;return 0;}
int op1_tape_loop_get(int*on,int32_t*a,int32_t*b){*a=100000;*b=300000;return 1;}
int op1_tape_track(void){return 0;}
int op1_tape_clips_get(int t,op1_tape_clip*c,int max){c[0]=(op1_tape_clip){0,400000};return 1;}
uint32_t op1_idle_ms(void){return 3000;}
void op1_listen(int on){}
int op1_listen_read(uint32_t*seen,op1_listen_blk*out,int max){*out=(op1_listen_blk){{111,222,333,444,555,666},1234,0};return 1;}
int op1_sc_source(int s,int16_t*out){for(int i=0;i<64;i++)out[i]=1000*s;return 1;}
static int bus_result,seq_result,packets,last_cc;
void op1_bus_mod_set(int src,int pos,const int16_t*m){bus_result=m[6];}
void op1_seq_mod_set(int src,int pos,const int16_t*m){seq_result=m[3];}
void op1_page1_set(int pos,int k,int16_t v){}
int op1_midi_send(const uint8_t*m,int n){assert(n==3&&m[0]==176&&m[1]==74&&m[2]<=127);last_cc=m[2];packets++;return 0;}
static uint16_t pixels[400*256];
static void frame(int width,int shift,int mask,int age,const char*file){
 fb=pixels;scrw=width;memset(fb,0,sizeof pixels);
 paint(0,words,shift,mask,age);
 if(!file)return;
 FILE*f=fopen(file,"wb");assert(f);fprintf(f,"P6\n%d %d\n255\n",width,width/2);
 for(int y=0;y<width/2;y++)for(int x=0;x<width;x++){
  int v=fb[(width-1-x)*256+y];fputc(v>>11<<3,f);fputc((v>>5&63)<<2,f);fputc((v&31)<<3,f);
 }fclose(f);
}
static void fixed_reels(void){
 static uint16_t before[400*256];
 for(int d=INST;d<=FX;d++){
  words[1]=d;
  for(int i=0;i<3;i++){
   int width=(int[]){320,376,400}[i];
   frame(width,0,0,0,NULL);memcpy(before,pixels,sizeof pixels);
   frame(width,1,0,0,NULL);
   for(int x=0;x<width;x++)if(x<px(180)||x>=px(242)){
    int off=(width-1-x)*256;
    assert(!memcmp(before+off,pixels+off,256*sizeof(uint16_t)));
   }
  }
 }
 words[1]=ENV;
}
int main(int argc,char**argv){
 fixed_reels();
 host_clock_tm[3]=12;
 assert(valid(words)&&NS==28);
 frame(320,0,0,0,"play.ppm");frame(320,1,0,0,"shift.ppm");
 if(argc>1){
  char name[48];
  for(int i=0;i<100;i++){
   if(i==14){words[0]=LOOP;words[1]=FX;words[2]=1;words[3]=15;}
   snprintf(name,sizeof name,"reel%03d.ppm",i);
   frame(320,i>80,i>=14?15:0,i>=14?(i-14)*44100/(64*25):0,name);
  }
 }
 for(int i=0;i<=20;i++)assert(depth(30000,i)==(i-10)*3000);
 for(int i=0;i<4;i++){assert(travel(i,416+300*i,1)<0);assert(travel(i,488+300*i,1)==3);assert(travel(i,608+300*i,1)==0);}
 for(int i=0;i<10000;i++){
  seq=i%5;strip=i%2;int p=(i/2)%2;
  turn(words,p,i%4,0,2);assert(valid(words)&&words[1]<OUT&&words[3]!=10);
  assert(available(words[1],p)&&words[2]<nparams(words[1],p));
  if(i<160)frame((int[]){320,376,400}[i%3],i&1,15,i*10,0);
 }
 strip=1;seq=4;
 for(int i=0;i<NS;i++)assert(strlen(sources[i])<=4);
 for(int i=0;i<ND;i++)assert(strlen(dests[i])<=4);
 for(int i=0;i<7;i++)assert(strlen(stripnames[i])<=4);
 for(int i=0;i<4;i++)assert(strlen(knobs[i])<=4&&strlen(envnames[i])<=4);
 /* No note input, voice rendering or FX pass. */
 words[0]=LOOP;words[1]=STRIP;words[2]=6;words[3]=20;
 for(int i=0;i<100;i++){tick(NULL);service();}
 assert(bus_result>16000&&bus_result<17000);
 head=250000;for(int i=0;i<100;i++){tick(NULL);service();}
 assert(bus_result>24000);head=200000;
 words[0]=TX;xyz[0]=4000;words[1]=SEQ;words[2]=3;
 for(int i=0;i<100;i++)tick(NULL);
 assert(seq_result==8000);
 words[1]=OUT;words[2]=74;
 for(int i=0;i<80;i++){tick(NULL);service();}
 assert(packets==1);enabled=0;tick(NULL);service();assert(active==-1);
 enabled=1;packets=0;
 for(int i=0;i<100;i++){tick(NULL);service();}
 assert(packets>=1&&packets<=5&&last_cc==79);packets=0;
 midi_class=0;for(int i=0;i<100;i++){tick(NULL);service();}
 assert(active==-1&&packets==0);
 midi_class=1;words[1]=INST;words[2]=0;
 for(int i=0;i<100;i++)tick(NULL);
 assert(apply(0,words,0)&&stage[0]==8000);
 xyz[0]=-1000;
 for(int i=0;i<100;i++)tick(NULL);
 assert(apply(0,words,0)&&stage[0]==-2000);
 op1_note n={.note=64,.velocity=100};down(&n,0);
 raw((const uint8_t[]){176,1,90},3);input_ok=1;xyz[0]=444;xyz[1]=-555;
 for(int i=0;i<4;i++)env[i]=5000;
 op1_beat_t beat={.len=300000000,.next=120000000};
 words[1]=ENV;words[2]=3;words[3]=20;words[4]=1;
 for(int i=0;i<NS;i++){
  words[0]=i;
  for(int j=0;j<160;j++){
   audio[0]=2000;observer(audio,0,0,44100);tick(&beat);apply(0,words,2);service();
  }

  assert(value>0&&value<=32767);
  assert(apply(0,words,1)&&stage[3]==value);
 }
 assert(value==90*258);
 words[1]=STRIP;words[2]=6;tick(&beat);apply(0,words,2);assert(bus_result==value);
 words[1]=SEQ;words[2]=3;tick(&beat);apply(0,words,2);assert(seq_result==value);
 words[1]=OUT;words[2]=74;for(int i=0;i<80;i++){tick(&beat);apply(0,words,2);service();}assert(packets==1);
 words[1]=TEMPO;recording=1;turn(words,0,3,1024,1);assert(tempo==1200);
 recording=0;turn(words,0,3,1024,1);assert(tempo>1200);
 words[1]=LOCATE;recording=1;turn(words,0,3,1024,1);assert(head==200000);
 recording=0;turn(words,0,3,1024,1);assert(head>200000);
 words[2]=0;words[1]=PITCH;pitch_data[1]=16000;apply(0,words,0);assert(pitch_data[1]>16000);
 words[1]=VOL;audio[63]=1000;apply(0,words,2);assert(audio[63]>1000);
 words[1]=INST;assert(apply(0,words,0));view_pos=1;tick(&beat);apply(0,words,5);assert(apply(0,words,3));
 words[1]=ENV;assert(apply(0,words,4));
 words[1]=FX;assert(apply(0,words,5));enabled=0;assert(!apply(0,words,5));
 for(int i=0;i<100;i++){draw_lots(words,1,15);assert(words[1]!=FX&&words[1]!=PITCH);}
 enabled=1;press(0,0);assert(valid(words));puts("Jackpot host checks passed");
}
