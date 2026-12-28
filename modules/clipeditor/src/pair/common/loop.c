/* GPL-3.0-or-later with the OP-1 firmware permission. See LICENSE and NOTICE. */
/* Loop Tools. Positions are mono source frames, rate Q16. File access
 * only in the service thread. The metronome is never printed to disk. */
enum { BRAKE_FRAMES=11025 };
static volatile int braking;
static int next_start;
static struct {
 int rate,rawrate,level,fi,fo,reverse,loop,stretch,metro,beat,clock,phase;
 int duration,rest,error;
 volatile int view_mid,view_lock,frame_mid,frame_span,frame_focus;
 int pin,pin_mid,pin_focus,pin_zoom;
 int green_down,pan_delta;
 int slide_pos,slide_last,slide_length;
 int focus,raw[2],snap,cache[2],recent;
 volatile int wind,blue,tail,held;
 int acc,zoom,positioned,resume,grid,bpm10;
 unsigned flash;
 volatile int magnetic;
} lt;
// Only a quick gesture coasts. Preserve precision for isolated detents.
// All times are unsigned 400 MHz cycle differences, including wraparound.
static struct { int lane,dir,burst,pending,part; uint32_t last; } coast;
static void lt_coast_cancel(void){
 coast.pending=coast.burst=coast.part=0;coast.lane=-1;
}
static void lt_release(void){
 lt.green_down=lt.pan_delta=0;
 lt_coast_cancel();lt.tail=lt.held=0;
 lt.wind=lt.blue=lt.acc=lt.positioned=lt.resume=0;
 braking=0;te.scrub=0;
}
static unsigned wave_session;
static int ce_stop,ce_mark_count;
static volatile unsigned info_at,info_alpha;
static void info_tick(void){
 if(!info_alpha)return;
 // 400 MHz core: hold for 450 ms, fade over the next 400 ms.
 unsigned age=CYCLES()-info_at;
 unsigned alpha=age<180000000u?15:age>=340000000u?0:15-(age-180000000u)/10666667u;
 if(alpha!=info_alpha){info_alpha=alpha;op1_screen_redraw();}
}
static int32_t ce_marks[32];
static void lt_reset(void){
 lt.pin=lt.frame_span=0;
 ++wave_session;lt.view_lock=0;lt.view_mid=-2147483647;
 lt_release();lt.grid=lt.zoom=0;lt.slide_length=0;
 braking=0;te_stop_key();
 te.last=0;te.s0=0;te.s1=te.a1;te.head=te.hfrac=0;te.gain_db2=0;
 lt.duration=lt.rest=lt.error=0;lt.rate=lt.rawrate=65536;lt.level=32768;lt.loop=1;
 lt.raw[0]=0;lt.raw[1]=te.a1;lt.beat=22050;lt.bpm10=1200;
 lt.fi=lt.fo=lt.clock=lt.reverse=lt.stretch=lt.metro=lt.phase=lt.focus=0;
 info_alpha=0;ce_stop=0;if(tape_src<0)ce_mark_count=0;
 lt.magnetic=1;lt.flash=0;lt.cache[0]=lt.cache[1]=-1;
}
static int lt_length(void){
 if(lt.duration)return lt.duration;
 return (int)((((int64_t)(te.s1-te.s0)<<16)+lt.rate/2)/lt.rate);
}
// Selection IN stays on the unscaled Tape axis. OUT follows the rendered duration.
static int lt_time(int sample){
 int n=te.s1-te.s0;
 if(n<=0)return sample;
 int64_t d=(int64_t)(sample-te.s0)*lt_length();
 return te.s0+(int)((d+(d<0?-n/2:n/2))/n);
}
static int lt_distance(int x){return x<0?-x:x;}
static void lt_pulse(int s){lt.snap=s;lt.flash=CYCLES()|1;}
static void lt_bounds(void){
 lt.duration=lt.rest=lt.error=0;
 int len=te.s1-te.s0;
 lt.fi=clampi(lt.fi,0,len);lt.fo=clampi(lt.fo,0,len-lt.fi);
 if(te.play==1&&(te.head<te.s0||te.head>=te.s1))te.head=lt.reverse?te.s1-1:te.s0;
}
// Source positions follow Tape from zero. Rendered durations start at zero.
// Round each mark once, including fractional frames at 1/16.
static int lt_origin(void){return tape_src>=0?tape_base:0;}
static int lt_index(int frames){
 return (int)(((int64_t)frames*(lt.bpm10<<lt.grid)+52920000)/105840000);
}
static int lt_mark(int index){
 int den=lt.bpm10<<lt.grid;
 return (int)(((int64_t)index*105840000+den/2)/den);
}
#include "tape_grid.h"

static int lt_nearest(int pos){
 int base=lt_origin();
 return ce_snap(base+pos)-base;
}
// Project the Tape timeline back onto the unchanged source waveform.
static int lt_source(int t){
 int n=lt_length();
 if(n<1)return te.s0;
 int64_t d=(int64_t)(t-te.s0)*(te.s1-te.s0);
 return te.s0+(int)((d+(d<0?-n/2:n/2))/n);
}
static int ce_jump(int dir){
 int best=dir<0?0:te.a1-1,base=lt_origin();
 if(!lt_length())return best;
 // Walk the native ruler once. Only the two surrounding ticks need
 // conversion to source samples, even near the end of a long tape.
 ce_ruler r=ce_begin();
 int before=-1,after=0,at=base+lt_time(te.head);
 for(int j=0;;j++){
  int t=ce_tick(&r,j);
  if(t<at-4){before=t;continue;}
  int pos=lt_source(t-base);
  if(pos<te.head)before=t;
  if(pos>te.head){after=t;break;}
 }
 for(int i=-1;i<te.non+ce_mark_count;i++){
  int pos;
  if(i<0){
   if(dir<0&&before<0)continue;
   pos=lt_source((dir<0?before:after)-base);
  }else if(i<te.non)pos=te.on[i];
  else pos=lt_source(ce_marks[i-te.non]-base);
  if((pos-te.head)*dir>0&&(best-pos)*dir>0)best=pos;
 }
 return best;
}
// Six detents per octave. At unity leave 32 pixels on either side.
static int lt_span(void){
 static const int factor[]={65536,58386,52016,46341,41285,36781};
 int z=lt.zoom+12;
 int64_t n=(int64_t)te.a1*290*factor[z%6]*4;
 int span=(int)(n>>(24+z/6));
 return span<290?290:span;
}
// Both playback algorithms share one Tape scale. Include exact snapped duration.
static int wave_span(int span){
 int n=te.s1-te.s0,len=lt_length();
 if(n<=0||len<=0)return span;
 int64_t width=((int64_t)span*n+len/2)/len;
 return width<1?1:width>0x7fffffff?0x7fffffff:(int)width;
}
// Manual pan in source coordinates. Never move the transport or selection.
static void lt_pan(int delta){
 int width=wave_span(lt_span());
 if(width>=te.a1||!delta)return;
 int focus=lt.focus==1?te.s0:lt.focus==2?te.s1:te.head;
 int mid=lt.pin==2?lt.pin_mid:lt.frame_span==width?lt.frame_mid:focus;
 int lo=width/2,hi=te.a1-(width-lo);
 int64_t step=(int64_t)clampi(delta,-65536,65536)*width+lt.pan_delta;
 lt.pan_delta=(int)(step%32768);
 int pos=clampi(clampi(mid,lo,hi)+(int)(step/32768),lo,hi);
 if(pos==lo||pos==hi)lt.pan_delta=0;
 lt.view_lock=0;lt.pin_mid=pos;lt.pin_zoom=lt.zoom;lt.pin_focus=focus;lt.pin=2;
 op1_screen_redraw();
}
static void toggle_stretch(void){
 int base=lt_span(),width=wave_span(base);
 lt.pin=lt.frame_span==width;
 lt.pin_mid=lt.frame_mid;lt.pin_focus=lt.frame_focus;lt.pin_zoom=lt.zoom;

 lt.stretch^=1;info_alpha=0;
}
static int next_length(void){
 return tape_src>=0&&next_start>=te.a1?next_start:0;
}
static int edit_step(void){
 int step_span=lt_span();
 if(lt.stretch)step_span=(int)(((int64_t)step_span*lt.rate+32768)>>16);
 return clampi((step_span+128)/256,1,2048);
}
static void lt_trim(int end,int d,int exact){
 lt.pin=0;lt.slide_length=0;lt.view_lock=0;
 int min=te.a1<64?1:64;
 int lo=end?te.s0+min:0,hi=end?te.a1:te.s1-min;
 if(lt.focus!=end+1)lt.raw[end]=end?te.s1:te.s0;
 int s=lt.raw[end]=clampi(exact?te.head:lt.raw[end]+d,lo,hi);
 int join=0,caught=0,closest=s,best=clampi((edit_step()*3+3)/4,1,768);
 if(lt.magnetic&&!exact&&s!=lo&&s!=hi){
  int q;
  if(end){
   int time=te.s0+(int)((((int64_t)(s-te.s0)<<16)+lt.rate/2)/lt.rate);
   int mark=lt_nearest(time);
   q=te.s0+(int)(((int64_t)(mark-te.s0)*lt.rate+32768)>>16);
  }else q=lt_nearest(s);
  if(end&&next_length()){
   int candidate=te.s0+(int)(((int64_t)next_start*lt.rate+32768)>>16);
   int dist=lt_distance(candidate-s);
   if(candidate>=lo&&candidate<=hi&&dist<best&&
      (int64_t)(candidate-te.s0)*4>=next_start&&candidate-te.s0<=next_start*4){
    best=dist;closest=candidate;caught=join=1;
   }
  }
  for(int i=-1;i<te.non+ce_mark_count;i++){
   if(i>=0&&i<te.non)q=te.on[i];
   if(i>=te.non){
    q=ce_marks[i-te.non]-lt_origin();
    if(end)q=te.s0+(int)(((int64_t)(q-te.s0)*lt.rate+32768)>>16);
   }
   if(q<lo||q>hi||lt_distance(q-s)>=best)continue;
   best=lt_distance(q-s);
   join=0;caught=1;closest=q;

  }
 }
 if(!exact&&closest!=(end?te.s1:te.s0)){
  if(caught||((s==lo||s==hi)&&lt_nearest(end?lt_time(s):s)==(end?lt_time(s):s)))lt_pulse(closest);
  else lt.flash=0;
 }
 if(end)te.s1=closest;else te.s0=closest;
 lt.focus=exact?0:end+1;lt_bounds();
 if(join){
  int64_t frames=(int64_t)(te.s1-te.s0)<<16;
  lt.duration=next_start;lt.rate=(int)(frames/lt.duration);
  lt.rawrate=lt.rate;lt.rest=(int)(frames-(int64_t)lt.rate*lt.duration);
 }
}
static void lt_speed(int d){
 if(d){lt.pin=0;info_at=CYCLES();info_alpha=15;}
 // Keep the viewport in Tape time while the white encoder is moving.
 lt.view_lock=1;
 int x=lt.rawrate=clampi(lt.rawrate+d*512,16384,262144);
 int len=te.s1-te.s0;
 int64_t frames=(int64_t)len<<16;
 int grid=lt_mark(lt_index((int)(frames/x)));
 int best=750,rate=x,duration=0;
 if(lt.magnetic){
  // Compare in Q16 speed space. Retain the free encoder position to
  // let the next deliberate detent escape. Prefer a gapless join on ties.
  int targets[]={next_length(),grid};
  for(int i=0;i<2;i++){
   int n=targets[i];
   if(n<2||frames<(int64_t)n*16384||frames>(int64_t)n*262144)continue;
   int target=(int)(frames/n),dist=lt_distance(target-x);
   if(dist<best){best=dist;rate=target;duration=n;}
  }
  for(int v=16384;v<=131072;v*=2){
   int dist=lt_distance(v-x);
   // Keep a sample-exact ruler or neighbour match when a ratio
   // would differ only by rounding a fractional frame.
   if(duration&&lt_distance((int)((frames+v/2)/v)-duration)<=1)continue;
   if(dist<best){best=dist;rate=v;duration=0;}
  }
 }
 if(rate!=lt.rate&&best<750)lt_pulse(te.s1);
 lt.duration=duration;lt.rest=lt.error=0;
 if(duration)lt.rest=(int)(frames-(int64_t)rate*duration);
 lt.rate=rate;
}
// Slide both endpoints as a rigid pair. Retain the unsnapped encoder
// position so another detent can carry the pair past a magnetic target.
static void lt_slide(int delta){
 lt.view_lock=0;
 int len=te.s1-te.s0,limit=te.a1-len;
 if(!limit||!delta)return;
 if(lt.slide_length!=len||lt.slide_last!=te.s0)lt.slide_pos=te.s0;
 int raw=lt.slide_pos=clampi(lt.slide_pos+delta,0,limit);

 int best=clampi(lt.rate>>6,260,1800),start=raw,snap=-1;
 for(int edge=0;lt.magnetic&&edge<=1&&raw>0&&raw<limit;edge++){
  int offset=edge?lt_length():0,anchor=raw+offset;
  int target=lt_nearest(anchor),candidate=target-offset;
  for(int i=-1;i<te.non+ce_mark_count;i++){
   if(i>=0)candidate=i<te.non?te.on[i]-edge*len:ce_marks[i-te.non]-lt_origin()-offset;
   int distance=lt_distance(candidate-raw);
  if(candidate<0||candidate>limit||distance>=best)continue;
  best=distance;start=candidate;snap=candidate+(edge?len:0);
  }
 }
 int move=start-te.s0;
 te.s0=start;te.s1=start+len;
 te.head=clampi(te.head+move,0,te.a1-1);
 lt.raw[0]=start;lt.raw[1]=te.s1;lt.focus=0;
 lt.slide_last=start;lt.slide_length=len;
 if(move&&snap>=0)lt_pulse(snap);
}
static void lt_turn(int k,int d,int sh){
 d=clampi(d,-64,64);
 int step=clampi(lt.rate>>8,64,1024),len=te.s1-te.s0;
 if(sh){
  step=edit_step();
  if(k==0||k==3)lt_trim(k==3,d*step,0);
  else if(k==1)lt.fi=clampi(lt.fi+d*step,0,len-lt.fo);
  else lt.fo=clampi(lt.fo-d*step,0,len-lt.fi);
 }else if(k==1){
  lt_slide(d*step*4);
 }else if(k==2)lt_speed(d);
 else if(k==3){
  te.gain_db2=clampi(te.gain_db2+d,-48,12);
  lt.level=gain_q16(te.gain_db2)/2;
 }
}
static int lt_turn_once(int k,int d,int sh){
 if(k==8){
  lt.pin=0;
  int old=lt.zoom;
  int dir=d<0?-1:1;
  for(int i=0;i<lt_distance(d)&&i<96;i++){
   if(dir>0&&lt_span()<=290)break;
   lt.zoom=clampi(lt.zoom+dir,-12,84);
  }
  op1_screen_redraw();
  return old==lt.zoom;
 }
 unsigned before=lt.flash;
 int a=te.s0,b=te.s1,rate=lt.rate;
 lt_turn(k,d,sh);
 if(lt.flash&&lt.flash!=before)return 1;
 // Never push through a magnet under inertia alone.
 if(sh&&(k==0||k==3))return (k==0?te.s0==a:te.s1==b)||lt.raw[k==3]!=(k==0?te.s0:te.s1);
 if(!sh&&k==1)return a==te.s0||lt.slide_pos!=te.s0;
 if(!sh&&k==2)return rate==lt.rate||lt.rawrate!=lt.rate;
 return 0;
}
static void lt_encoder(int k,int delta,int sh){
 if(!delta)return;
 int dir=delta>0?1:-1,lane=k+4*!!sh;
 uint32_t now=CYCLES();
 if(coast.lane!=lane||coast.dir!=dir||now-coast.last>26000000u){
  lt_coast_cancel();coast.lane=lane;coast.dir=dir;
 }
 coast.last=now;coast.part+=delta;
 int steps=coast.part/1024;coast.part-=steps*1024;
 if(!steps)return;
 if(k==2&&!sh)op1_screen_redraw();
 int caught=lt_turn_once(k,steps,sh);
 coast.burst=caught?0:clampi(coast.burst+lt_distance(steps),0,10);
 if(sh||k==8){
  coast.pending=coast.burst<3?0:clampi(coast.burst-2,1,k==8?3:5);
  op1_screen_redraw();return;
 }
 coast.pending=coast.burst<3?0:clampi(coast.burst/2,1,(!sh&&k==3)?2:4);
}
static void lt_coast_tick(void){
 if(!coast.pending)return;
 uint32_t now=CYCLES(),dt=now-coast.last;
 if(dt>80000000u){lt_coast_cancel();return;}
 if(dt<(uint32_t)(22000000-3000000*coast.pending))return;
 int k=coast.lane==8?8:coast.lane&3,sh=coast.lane>=4&&coast.lane<8;
 coast.pending--;coast.burst=0;coast.last=now;
 if(lt_turn_once(k,coast.dir,sh))lt_coast_cancel();
 if(sh&&!shift_held&&!coast.pending)lt.focus=0;
 op1_screen_redraw();
}
/* Ease-in/out using a Q14 smoothstep. */
static int lt_env(int s){
 int x=s-te.s0,n=lt.fi;
 if(x>=n){x=te.s1-1-s;n=lt.fo;}
 if(s<te.s0||s>=te.s1)return 0;
 if(!n||x>=n)return 32768;
 if(x<=0)return 0;
 int q=(int)(((int64_t)x<<14)/n);
 return ((q*q>>14)*(49152-2*q))>>13;
}
static int lt_read(int s,int disk){
 s=clampi(s,te.s0,te.s1-1);
 if(!disk)return rd(s);
 int size=TE_STEP/2,base=s&~(size-1),slot=lt.recent;
 if(lt.cache[slot]!=base){
  slot^=1;
  if(lt.cache[slot]!=base){
   if(!te_io_read(EDIT_TRACK,base,te.ubuf+slot*size,size))return 0;
   lt.cache[slot]=base;
  }
  lt.recent=slot;
 }
 return te.ubuf[slot*size+s-base];
}
static int lt_interp(int s,int frac,int disk){
 int a=lt_read(s,disk);
 if(!frac)return a;
 return a+(((lt_read(s+1,disk)-a)*(frac>>1))>>15);
}
static int lt_sample(int s,int frac,int phase,int disk){
 int v;
 if(lt.stretch&&lt.rate!=65536){
  // Two overlapping 1024-frame grains, complementary triangular windows.
  int a=phase&511,delta=(65536-lt.rate)*(lt.reverse?-1:1);
  int u=frac+(a-512)*delta,w=frac+a*delta;
  int p=lt_interp(s+(u>>16),u&65535,disk);
  int q=lt_interp(s+(w>>16),w&65535,disk);
  v=(p*a+q*(512-a))>>9;
 }else v=lt_interp(s,frac,disk);
 v=(v*lt_env(clampi(s,te.s0,te.s1-1)))>>15;
 return (v*lt.level)>>15;
}
static int lt_render(int16_t *out,int start,int n){
 if(start==0)lt.cache[0]=lt.cache[1]=-1;
 for(int i=0;i<n;i++){
  int j=start+i;
  int64_t pos=(int64_t)j*lt.rate;
  if(lt.duration)pos+=(int64_t)j*lt.rest/lt.duration;
  if(lt.reverse)pos=((int64_t)(te.s1-te.s0-1)<<16)-pos;
  int v=lt_sample(te.s0+(int)(pos>>16),pos&65535,j,1);
  if(edit_failed)return 0;
  out[i]=clampi(v,-32768,32767);
 }
 return 1;
}
static void lt_blue(int delta){
 if(delta)lt.view_lock=0;
 if(lt.blue){lt_encoder(8,delta,0);return;}
 if(te_busy()||!delta)return;
 braking=0;lt.focus=0;lt.wind=lt.tail=lt.resume=0;lt.positioned=1;
 if(te.play==1)te.play=2;
 int v=te.scrub;
 if((v>0&&delta<0)||(v<0&&delta>0))v=0;
 int scale=lt.zoom>0?clampi(lt.zoom/6,0,6):0;
 te.scrub=clampi(v+(delta*32)/(1<<scale),-524288,524288);
}
// Ramp to 2x in ~230 ms. Zooming in reduces the shuttle speed.
static int lt_shuttle_speed(int held){
 return (4096+clampi(held,0,160)*792)>>clampi(lt.zoom/6,0,4);
}
static void lt_arrow(int dir,int down,int shift){
 lt.view_lock=0;
 if(!down){
  if(lt.wind==dir){
   // Short taps stay accurate, a held shuttle glides further.
   int v=dir*lt_shuttle_speed(lt.held);
   lt.tail=1;te.scrub=v;lt.wind=0;
  }
  return;
 }
 if(!lt.wind&&!lt.tail)lt.resume=te.play==1;
 lt.tail=lt.held=0;
 te.play=2;te.scrub=0;te.hfrac=0;lt.focus=0;lt.positioned=1;braking=0;
 if(shift)te.head=ce_jump(dir);
 lt.wind=shift?0:dir;
 if(shift&&lt.resume&&te.head>=te.s0&&te.head<te.s1){te.play=1;lt.positioned=0;}
}
static void lt_shuttle(int16_t*l,int16_t*r){
 int dir=lt.wind,vel=te.scrub;
 if(dir&&lt.held<160)lt.held++;
 int speed=dir?dir*lt_shuttle_speed(lt.held):vel;
 int gain=dir?20000:lt.tail?clampi(lt_distance(vel)*2,0,20000):clampi(lt_distance(vel)*16,0,32767);
 for(int i=0;i<64;i++){
  int a=rd(te.head),b=rd(te.head+1);
  int v=a+(((b-a)*(int)(te.hfrac>>1))>>15);
  l[i]=r[i]=speed?(v*gain)>>15:0;
  int f=(int)te.hfrac+speed,next=te.head+(f>>16);
  if(next<0||next>=te.a1){
   te.head=clampi(next,0,te.a1-1);te.hfrac=0;speed=0;
  }else{te.head=next;te.hfrac=f&65535;}
 }
 // 64-frame blocks at 44.1 kHz. Stop at the edges without a DC tail.
 if(!dir&&te.scrub==vel){
  int next=lt.tail?speed*63/64:speed*31/32;
  te.scrub=lt_distance(next)<(lt.tail?96:128)?0:next;
  if(lt.tail&&!te.scrub){
   lt.tail=0;te.hfrac=0;
   if(lt.resume&&te.head>=te.s0&&te.head<te.s1){te.play=1;lt.positioned=0;}
   lt.resume=0;
  }
 }
}
static void lt_start(void){
 lt.view_lock=0;
 braking=0;te.scrub=0;lt.wind=lt.tail=lt.resume=0;
 if(!lt.positioned||te.head<te.s0||te.head>=te.s1)te.head=lt.reverse?te.s1-1:te.s0;
 lt.positioned=0;
 te.hfrac=lt.clock=lt.phase=lt.error=0;te.play=1;
}
static void lt_stop(void){
 lt.wind=lt.tail=lt.resume=lt.positioned=0;
 if(te.play==1&&!braking)braking=BRAKE_FRAMES;
 else {braking=0;te_stop_key();}
}
static void lt_block(int16_t *l,int16_t *r){
 for(int i=0;i<64;i++){
  int v=0;
  if(te.play==1){
   int n=te.s1-te.s0;
   if(te.head>=te.s1||te.head<te.s0){
    if(!lt.loop&&!braking){te_stop_key();for(;i<64;i++)l[i]=r[i]=0;return;}
    if(!lt.loop){if(--braking==0)te_stop_key();l[i]=r[i]=0;continue;}
    else te.head=te.s0+((te.head-te.s0)%n+n)%n;
    lt.phase=0;
   }
   int sub=lt.reverse?-(int)te.hfrac:(int)te.hfrac;
   int left=braking;
   int pos=te.head+(sub>>16);
   if(left){
    // The brake always changes pitch. Crossfade out of granular mode.
    int dry=lt_interp(pos,sub&65535,0);
    dry=((dry*lt_env(te.head))>>15)*lt.level>>15;
    if(lt.stretch&&left>BRAKE_FRAMES-256){
     int wet=lt_sample(pos,sub&65535,lt.phase,0);
     dry+=((wet-dry)*(left-BRAKE_FRAMES+256))>>8;
    }
    v=dry;
   }else v=lt_sample(pos,sub&65535,lt.phase,0);
   lt.phase=(lt.phase+1)&511;
   // Q15 approximation of remaining time, 32768/11025.
   int gain=(left*48696)>>14;
   int speed=left?((lt.rate>>2)*gain>>13):lt.rate;
   int p=(int)te.hfrac+speed;
   if(!left&&lt.duration){
    lt.error+=lt.rest;
    if(lt.error>=lt.duration){lt.error-=lt.duration;p++;}
   }
   te.hfrac=p&65535;te.head+=lt.reverse?-(p>>16):p>>16;
   int t=lt.clock;
   if(lt.metro&&!left){
    while(t>=lt.beat)t-=lt.beat;
    if(t<720)v+=((t/(lt.clock<lt.beat?13:20))&1?1:-1)*(720-t)*9;
   }
   if(++lt.clock>=4*lt.beat)lt.clock=0;
   if(left){
    v=(clampi(v,-32768,32767)*gain)>>15;
    if(braking==left){braking=left-1;if(left==1){v=0;te_stop_key();}}
   }
  }
  l[i]=r[i]=clampi(v,-32768,32767);
 }
}
