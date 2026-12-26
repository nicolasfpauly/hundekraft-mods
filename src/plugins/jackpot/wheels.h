/* Jackpot 0.1 — shared by the device and host tests. GPL-3.0-or-later, see NOTICE. */
#include <stdint.h>
enum {TAPE,LOOP,CLIP,BPM,BEAT,BAR,KEY,VEL,ATT,DEC,SUS,REL,TX,TY,CLOCK,IDLE,INPUT,
      SUB,BASS,MID,AIR,PEAK,T1,T2,T3,T4,MIX,CC,NS};
static const char *const sources[NS]={"TAPE POS","LOOP POS","CLIP POS","BPM","BEAT","BAR","KEY MAP","KEY VEL",
 "ATTACK","DECAY","SUSTAIN","RELEASE","TILT X","TILT Y","CLOCK","IDLE","INPUT","SUB","BASS","MID","AIR","PEAK",
 "TRK 1","TRK 2","TRK 3","TRK 4","TAPE MIX","MIDI CC"};
enum {INST,ENV,FX,VOL,PITCH,STRIP,SEQ,OUT,LOCATE,TEMPO,ND};
static const char *const dests[ND]={"SYNTH","ENV","FX","VOLUME","PITCH","STRIP","SEQ","MIDI CC","TAPE POS","BPM"};
static const char *const envnames[]={"ATTACK","DECAY","SUSTAIN","RELEASE"};
static const char *const knobs[]={"BLUE","GREEN","WHITE","RED"};
static const char *const stripnames[]={"HPF","LPF","FREQ","GAIN","Q","DRIVE","LEVEL"};
#define MARK 0xDA
#define SIGNATURE ((int16_t)0xDA01)
#define END_SAMPLE 0xf23fa0
static int limit(int v,int lo,int hi){return v<lo?lo:v>hi?hi:v;}
static int wrap(int v,int n){v%=n;return v<0?v+n:v;}
static int match(const int16_t*w){return w && w[7]==SIGNATURE;}
static int valid(const int16_t*w){
 return match(w)&&(unsigned)w[0]<NS&&(unsigned)w[1]<ND&&(unsigned)w[2]<120&&
        (unsigned)w[3]<=20&&(unsigned)w[4]<120;
}
static int input_ok;
static unsigned rng=0x7265656c;
static unsigned roll(unsigned n){
 rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
 return rng%n;
}
static int nparams(int d,int pos){
 if(d==STRIP)return 7;
 if(d==SEQ){int i=0;while(i<4&&op1_seq_mod_label(pos,i))i++;return i?i:1;}
 return d==OUT?120:d<=FX?4:1;
}
static int available(int d,int pos){
 if(d==PITCH)return !pos&&!op1_input_current();
 if(d==STRIP)return op1_bus_insert_on();
 if(d==SEQ)return op1_seq_mod_label(pos,0)!=0;
 return 1;
}
static int nextdest(int d,int pos,int dir){
 do{d=wrap(d+dir,ND);}while(!available(d,pos));return d;
}
static int pick(int previous,int n){
 return n<2?0:wrap(previous+1+roll(n-1),n);
}
static void draw_lots(int16_t*w,int pos,int mask){
 if(mask&1){
  int old=w[0];
  do{w[0]=pick(old,NS);}while(w[0]==INPUT&&!input_ok);
 }
 if(mask&2){
  int list[ND],n=0;
  /* Persistent tape commands and external MIDI require an explicit turn. */
  for(int i=0;i<OUT;i++)if(i!=w[1]&&available(i,pos)&&(i!=FX||FX_ENABLED(pos)))list[n++]=i;
  w[1]=list[roll(n)];
 }
 int count=nparams(w[1],pos);
 w[2]=wrap(w[2],count);
 if(mask&4)w[2]=pick(w[2],count);
 if(mask&8){int old=w[3];do{w[3]=roll(21);}while(w[3]==10||w[3]==old);}
}
static int phase(int32_t x,int32_t lo,int32_t hi){
 if(hi<=lo||x<=lo)return 0;
 if(x>=hi)return 32767;
 return (int)(((int64_t)(x-lo)*32767)/(hi-lo));
}
static int depth(int input,int amount){
 return limit((input*(amount-10))/10,-32767,32767);
}
/* Displacement left to travel in logical pixels, audio blocks at 44100/64. */
static int travel(int col,int elapsed,int all){
 int stop=all?416+col*300:280;
 if(elapsed>=stop+76)return 0;
 if(elapsed>=stop)return -(4*(stop+76-elapsed)+38)/76;
 int t=stop-elapsed;
 if(t<115)return (t*t*30)/(115*115)-4;
 return 26+(t-115)*30/60;
}
