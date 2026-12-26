/* Jackpot · GPL-3.0-or-later with OP-1 firmware permission (LICENSE, NOTICE).
 * HK 3.4 beta 27 / R246. Firmware bindings from HK's Heaven's Gates
 * by the Heaven's Gates authors (2026), Quad and Pinboard. */
#pragma GCC optimize("Os","no-tree-loop-distribute-patterns")
#include "op1_synth.h"
#include "op1_feature_lfo.h"
#include "op1_feature_tape.h"
#include "op1_feature_screen.h"
#include "op1_feature_seq.h"
#include "op1_bus.h"
#include "op1_input.h"
#include "kennel/kn_core_rows.h"
#ifndef OP1_HOST
#include "bindings.h"
#endif
#include "wheels.h"
#include "panel.h"

static volatile uint32_t blocks,spin_at;
static volatile int spin_mask,spin_pos,spin_slot;
static int16_t* live(int pos){return (int16_t*)LFO_WORDS(pos);}
static void start_spin(int pos,int mask){
 spin_mask=0;spin_pos=pos;spin_slot=CUR_SLOT(pos);
 spin_at=blocks;spin_mask=mask;op1_screen_redraw();
}
static void press(int pos,int knob){
 int16_t*w=live(pos);
 if(!valid(w)||(unsigned)knob>3)return;
 if(knob==2&&nparams(w[1],pos)==1)return;
 draw_lots(w,pos,1<<knob);start_spin(pos,1<<knob);
}
static int acc[4];
static volatile int value;
static void turn(int16_t*w,int pos,int k,int delta,int shift){
 if(!valid(w)||(unsigned)k>3)return;
 if(shift==2&&!delta){
  draw_lots(w,pos,15);start_spin(pos,15);return;
 }
 if((acc[k]<0)!=(delta<0))acc[k]=0;
 acc[k]+=delta;
 int st=limit(acc[k]/1024,-32,32);acc[k]%=1024;
 if(!st)return;
 spin_mask=0;
 /* Manual confirmation only. Never run a transport setter at audio rate. */
 if(shift&&k==3&&w[1]>=LOCATE){
  if(op1_tape_transport()==OP1_TAPE_RECORDING||!LFO_ON(pos)||w[3]==10)return;
  int mod=depth(value,w[3]);
  if(w[1]==LOCATE){
   int dst=op1_tape_pos_get()+((int64_t)mod*44100*4>>15);
   op1_tape_pos_set(limit(dst,0,END_SAMPLE-1));
  }else{
   int bpm=op1_tape_bpm10();
   if(bpm>=400)op1_tape_bpm10_set(limit(bpm+((mod*200)>>15),400,2200));
  }
 }else if(k==0&&shift&&w[0]==CC)w[4]=wrap(w[4]+st,120);
 else if(k==0)w[0]=wrap(w[0]+st,NS);
 else if(k==1){
  while(st){int dir=st<0?-1:1;w[1]=nextdest(w[1],pos,dir);st-=dir;}
  w[2]=wrap(w[2],nparams(w[1],pos));
 }else if(k==2)w[2]=wrap(w[2]+st,nparams(w[1],pos));
 else w[3]=limit(w[3]+st,0,20);
 op1_screen_redraw();
}
#ifndef OP1_HOST
static void init(void*scr){(void)scr;spin_mask=0;rng^=blocks;if(!rng)rng=1;}
static void screen(void*scr,int dt){
 int pos=VIEW_POS();int16_t*w=live(pos);
 if(!valid(w))return;
 uint32_t age=blocks-spin_at;
 int mask=spin_mask;
 if(age>1510||spin_pos!=pos||spin_slot!=CUR_SLOT(pos))mask=0;
 int shift=op1_shift_held()&&mask==0;
 uint32_t sig=shift+2*pos+(mask?age*31+mask*4096:0);
 for(int i=0;i<5;i++)sig=sig*131u+w[i];
 sig=sig*41+nparams(SEQ,pos)*2+!!op1_bus_insert_on();
 op1_screen_hash(scr,sig);
 op1_screen_draw(scr,dt);
 void*r=op1_raster();if(!r||!op1_raster_live(r))return;
 scrw=op1_panel_rows(r);fb=*(uint16_t**)r;
 if(fb&&(scrw==320||scrw==376||scrw==400))paint(pos,w,shift,mask,mask?(int)age:0);
}
static const op1_screen_t panel={init,screen};
#endif

static volatile int note,velocity,midi[120],input_level;
static volatile int active=-1,source=-1,slow,beat_phase,beat_count;
static volatile uint32_t last_sample;

static void down(const op1_note*n,int param){
 (void)param;note=limit(n->note,0,127)*258;velocity=limit(n->velocity,0,127)*258;
}
static const op1_note_input notes={.down=down};
static void raw(const uint8_t*m,int len){
 if(len==3&&(m[0]&240)==176&&m[1]<120)midi[m[1]]=(m[2]&127)*258;
}
static int peak64(const int16_t*x){
 int hi=0;if(x)for(int i=0;i<64;i++){int a=x[i];if(a<0)a=-a;if(a>hi)hi=a;}
 return limit(hi,0,32767);
}
static int observer(const int16_t*in,int src,int jack,uint32_t rate){
 (void)src;(void)jack;(void)rate;
 if(source==INPUT)input_level=peak64(in);
 return 0;
}
static void advance(void);
static void beat_update(const op1_beat_t*b){
 static int prev;

 if(!b||b->len<1||b->next<0||b->next>b->len)return;
 int div=b->len>>15;
 int p=div?limit((b->len-b->next)/div,0,32767):0;
 if(p+16384<prev)beat_count=(beat_count+1)&3;
 prev=p;beat_phase=p;
}
static void tick(const op1_beat_t*b){
 blocks++;
 beat_update(b);
 advance();
}
static op1_tape_clip clips[512];
static int nclips,track=-1;
static volatile int refresh=1;
static int clip_pos(int x){
 int t=op1_tape_track();
 if(refresh||track!=t){
  refresh=0;track=t;nclips=op1_tape_clips_get(t,clips,512);
 }
 for(int i=0;i<nclips&&i<512&&clips[i].start<=x;i++)
  if(x<clips[i].stop)return phase(x,clips[i].start,clips[i].stop);
 return 0;
}
static int slow_read(int s){
 int x=op1_tape_pos_get();int32_t a=0,b=0;
 switch(s){
 case TAPE:return phase(x,0,END_SAMPLE);
 case LOOP:return op1_tape_loop_get(0,&a,&b)?phase(x,a,b):0;
 case CLIP:return clip_pos(x);
 case BPM:return phase(op1_tape_bpm10(),400,2200);
 case CLOCK:{static int32_t time[6];static uint32_t last;
  if(!last||blocks-last>680){op1_clock_tm(time);last=blocks;}
  return phase(time[3]*3600+time[4]*60+time[5],0,86400);}
 case IDLE:return phase((int)(op1_idle_ms()%0x80000000u),0,10000);
 default:return 0;
 }
}
static void service(void){
 static uint32_t last,seen,out_at;
 static int previous=-1,cc_prev=-1,cc_val=-1,listening;
 if(blocks-last<6)return;
 last=blocks;
 int s=source,p=active;
 if(p<0||blocks-last_sample>5){s=-1;source=-1;cc_prev=-1;}
 if(listening&&(s<SUB||s>PEAK)){op1_listen(0);listening=0;}
 if(s<0){previous=-1;slow=0;return;}
 if(s!=previous){slow=0;previous=s;refresh=1;}
 if(s>=SUB&&s<=PEAK){
  static const int bands[]={0,1,3,5};op1_listen_blk blk[4];
  op1_listen(1);listening=1;
  int n=op1_listen_read(&seen,blk,4),v=0;
  for(int i=0;i<n;i++){
   int a=s==PEAK?blk[i].peak:blk[i].band[bands[s-SUB]]*6;
   if(a>v)v=a;
  }
  slow=limit(v,0,32767);
 }else if(s<=BPM||s==CLOCK||s==IDLE)slow=slow_read(s);
 int16_t*w=live(p);
 if(p==VIEW_POS()&&MIDI_CLASS(p)&&valid(w)&&w[1]==OUT&&w[3]!=10&&LFO_ON(p)){
  int v=limit(64+(depth(value,w[3])>>9),0,127);
  if((cc_prev!=w[2]||cc_val!=v)&&blocks-out_at>=23){
   uint8_t msg[3]={0xb0,(uint8_t)w[2],(uint8_t)v};
   if(!op1_midi_send(msg,3)){cc_prev=w[2];cc_val=v;out_at=blocks;}
  }
 }else cc_prev=-1;
}
static int sample(int s,int cc){
 switch(s){
 case BEAT:return beat_phase;
 case BAR:return beat_count*8192+(beat_phase>>2);
 case KEY:return note;
 case VEL:return velocity;
 case ATT:case DEC:case SUS:case REL:{
  int k=s-ATT;const int16_t*r=ENV_ROW(k);
  return phase(ENV_WORDS()[k],r[0],r[1]);}
 case TX:case TY:{const volatile int16_t*a=ACCEL_XYZ;
  return limit(s==TX?2*a[0]:-2*a[1],-32767,32767);}
 case CC:return midi[cc];
 case INPUT:return input_ok?input_level:0;
 case T1:case T2:case T3:case T4:case MIX:{
  int16_t buf[64];return op1_sc_source(OP1_SC_T1+s-T1,buf)?peak64(buf):0;}
 default:return slow;
 }
}
/* Sample once on the block clock, even when no voice is rendering. */
static void read_block(const int16_t*w,int pos){
 int s=w[0];
 if(active!=pos||source!=s||blocks-last_sample>5){slow=0;value=0;}
 active=pos;source=s;last_sample=blocks;
 int raw_value=sample(s,w[4]),diff=raw_value-value;
 int smooth=s>=INPUT&&s<=MIX?(diff>0?2:6):s==VEL||s==KEY?0:3;
 int step=diff/(1<<smooth);value+=step?step:diff;
}
static void advance(void){
 int pos=VIEW_POS();
 const int16_t*w=live(pos);
 if(!MIDI_CLASS(pos)||!valid(w)||!LFO_ON(pos)){
  active=-1;source=-1;value=0;return;
 }
 read_block(w,pos);
 int k=w[2];int16_t m=depth(value,w[3]);
 if(w[1]==STRIP&&k<7){
  int16_t bus[7]={0};bus[k]=m;op1_bus_mod_set(OP1_BUS_SRC_SOUND,pos,bus);
 }else if(w[1]==SEQ&&k<4){
  int16_t seq[4]={0};seq[k]=m;op1_seq_mod_set(OP1_SEQ_SRC_SOUND,pos,seq);
 }
}
static void pitch(int m){
 /* Piecewise linear interpolation between semitones. Ratio in Q14. */
 static const int ratio[]={8192,8679,9195,9742,10321,10935,11585,12274,13004,13777,14596,15464,16384,
 17358,18390,19484,20643,21870,23170,24548,26008,27554,29193,30929,32768};
 int u=(m+32768)*12,i=u>>15,f=u&32767;
 int q=ratio[i]+(((ratio[i+1]-ratio[i])*f)>>15);
 int32_t prev=0,result=0;
 for(int j=0;j<128;j++){
  int32_t step=PITCH_BUF[j];
  if(step!=prev){prev=step;int64_t y=((int64_t)step*q)>>14;
   result=y>2147483647?2147483647:y< -2147483647?-2147483647:(int32_t)y;}
  PITCH_BUF[j]=result;
 }
}
static void gain(int pos,int m){
 static int last[2]={32768,32768};static uint32_t at[2];
 int from=blocks-at[pos]>1?32768:last[pos],to=32768+m;
 for(int i=0;i<64;i++){
  int g=from+(((to-from)*(i+1))>>6);
  MIX_BUS[i]=limit((MIX_BUS[i]*g)>>15,-32768,32767);
 }
 last[pos]=to;at[pos]=blocks;
}
static int apply(void*self,const int16_t*w,int pass){
 (void)self;int pos=pass>=3;
 if(!valid(w)||!LFO_ON(pos))return 0;
 int fx=pass==2||pass==5;
 if(active!=pos||source!=w[0]||blocks-last_sample>2)return 0;
 int d=w[1],k=w[2];int16_t m=depth(value,w[3]);
 if(!m){if(fx&&d==VOL)gain(pos,0);return 0;}
 if(fx){
  if(d==VOL)gain(pos,m);
  else if(d==FX&&k<4){
   int type=pos?DRUM_FX_TYPE():SYNTH_FX_TYPE();
   if((unsigned)type>=32)return 0;
   FX_KNOB_MOD(&m,FX_RANGE(type,k),STAGE+k);
   op1_page1_set(pos,k,STAGE[k]);return 1;
  }
  return 0;
 }
 if(k>=4)return 0;
 if(pass==0&&d==PITCH){pitch(m);return 1;}
 if(d==INST&&pass==0)KNOB_RANGE_SYNTH(k,&m,SYNTH_ENGINE(),STAGE);
 else if(d==INST&&pass==3)KNOB_RANGE_DRUM(k,&m,DRUM_ENGINE(),STAGE);
 else if(d==ENV&&pass==1)ENV_MOD(k,&m,STAGE);
 else if(d==ENV&&pass==4)FX_KNOB_MOD(&m,DRUM_ENV_RANGE(k),STAGE+k);
 else return 0;
 return 1;
}

#ifndef OP1_HOST
static void event(int id,int32_t arg){
 (void)arg;
 if(id==OP1_EV_REGISTER){
  void*db=DB_FACTORY();
  const char*row="[0,1,3,12,1,0,0,-9727]";
  kn_cr_ensure(db,"lfo_types","jackpot",row,0,op1_db_write,op1_db_has);
  if(!op1_db_has(db,"SELECT type FROM " KN_CR_MARKS " WHERE tbl='lfo_types' AND type='jackpot'"))
   kn_cr_mark(db,"lfo_types","jackpot",op1_db_write,op1_db_has);
  input_ok=op1_input_observe_at(observer,OP1_INPUT_READ)==0;
 }else if(id==OP1_EV_SERVICE)service();
 else if(id==OP1_EV_TAPE_EDIT||id==OP1_EV_TAPE_DRAINED||id==OP1_EV_TAPE_SWITCH)refresh=1;
 else if(id==OP1_EV_TRANSPORT)beat_count=0;
}
static const op1_lfo_type jackpot={
 .name="jackpot",.stock_class=OP1_LFO_CLASS_MIDI,.marker=MARK,.match=match,
 .apply_synth=apply,.apply_drum=apply,.apply_fx=apply,
 .svg="usbout.svg",.screen=&panel,.turn=turn,.press=press
};
static const char*const claims[]={"lfo:jackpot",0};
const op1_feature_t FEATURE_jackpot={
 .api=OP1_FEATURE_API,.priority=500,.name="jackpot",.tick=tick,.lfo=&jackpot,.event=event,
 .note_in=&notes,.midi_raw=raw,.claims=claims
};
#endif
