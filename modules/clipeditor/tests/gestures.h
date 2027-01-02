static void gesture_tests(void){
 head=150;
 assert(!k(0x0a,1,1)&&!lift_pending);k(0x0a,0,1);
 assert(k(0x0a,1,0));host_cycles+=180000000u-1;step();assert(!edit_phase);
 assert(k(0x0a,0,0)&&host_lift_events==2);
 assert(k(0x0a,1,0));host_cycles+=400000000u;run();
 assert(!saved&&!tape_writes&&!lib.job);assert(k(0x0a,0,0)&&host_lift_events==4);
 head=150;assert(k(0x0a,1,0));head=153;
 host_cycles+=180000000u-1;assert(k(KEY_SCISSORS,1,0));k(KEY_SCISSORS,0,0);
 host_cycles+=180000000u;run();assert(edit_phase==2&&te.head==53&&ce_mark_count==2);
 k(0x0a,0,0);assert(!lib.cmd&&host_lift_events==4&&!saved);
 puts("PASS tap, Shift bypass, no standalone save and Lift+Scissors priority");
 for(int v=16384;v<=131072;v*=2){
  lt.rawrate=v+1024;lt_speed(-1);assert(lt.rate==v);
  lt_speed(2);assert(lt.rate>v);
 }
 lt_reset();lt.magnetic=0;
 lt_turn(2,8,0);assert(lt_length()>20000);
 lt_turn(2,-16,0);assert(lt_length()<20000);
 int old_next=next_start;next_start=0;
 for(int i=0;i<5;i++)for(int dir=-1;dir<=1;dir+=2){
  int v=(int[]){16384,32768,65536,98304,131072}[i];
  if(v==16384&&dir<0)continue;
  lt_reset();lt.stretch=1;lt.rate=lt.rawrate=v+dir*2048;
  assert(lt_turn_once(2,dir*8,0));
  assert(lt.rate==v&&lt.rawrate==v&&lt.flash);
  if(v>16384){lt_turn(2,dir*2,0);assert((v-lt.rate)*dir>0);}
 }
 lt_reset();lt.rate=lt.rawrate=100352;lt_turn(2,8,0);assert(lt.rate!=98304);
 next_start=old_next;
 puts("PASS clockwise lengthens, five stretch ratios, fast crossing and release");
 lt_reset();assert(next_length()==30000);
 lt.rawrate=44032;lt_speed(-1);assert(lt_length()==30000);
 lt_reset();lt_speed(-55);assert(lt_length()==30000);
 lt_speed(-1);assert(lt_length()>30000);
 lt_speed(12);assert(lt_length()==30000);
 lt_speed(1);assert(lt_length()<30000);
 lt_reset();lt.magnetic=0;lt_speed(-55);assert(lt_length()>30000);
 lt_reset();te.s0=1000;te.s1=15600;lt.rate=lt.rawrate=32768;
 lt_trim(1,-96,0);assert(te.s1==15500&&lt_length()==29000);
 assert(tape_base+lt_out()==rows[1].start&&!tape_writes);
 lt_trim(1,1000,0);assert(lt_out()>30000);
 lt_trim(1,-4000,0);assert(lt_out()==30000);
 lt_trim(1,-300,0);assert(lt_out()<30000);
 lt_reset();puts("PASS 0.25/0.5/1/2 detents, next clip via speed and OUT after trimming IN");
 green(0);assert(!lib.cmd&&!lib.job&&edit_phase==2&&!tape_writes);
 k(0x0b,1,1);k(0x0b,0,1);assert(!lib.cmd);
 int count=toasts;
 k(0x23,1,1);k(0x23,0,1);assert(toasts==count&&lt.grid==1);
 k(0x3b,1,0);knob_open(0,-3072,0);k(0x3b,0,0);
 assert(lt.zoom==-3&&coast.pending==1);
 host_cycles+=24000000;lt_coast_tick();assert(lt.zoom==-4&&info_alpha==0);
 int last=lt_span();for(int i=-5;i>=-12;i--){lt.zoom=i;assert(lt_span()>last);last=lt_span();}
 assert(lt_span()==90625);
 lt_reset();
 int16_t l[64],r[64];te.head=100;
 lt_arrow(1,1,0);for(int i=0;i<64;i++)lt_shuttle(l,r);
 int at=te.head;assert(at>100&&at<3000);
 lt_arrow(1,0,0);for(int i=0;i<80;i++)lt_shuttle(l,r);
 assert(te.head>at&&lt.tail&&te.scrub>0);
 for(int i=0;i<500;i++)lt_shuttle(l,r);
 assert(!te.scrub&&!lt.tail);
 lt_reset();
 int n=te.non;te.non=0;
 int step=edit_step();
 lt.zoom=6;assert(lt_distance(2*edit_step()-step)<=1);lt.zoom=0;
 for(int lane=0;lane<4;lane++){
  lt_reset();shift_held=1;
  int sign=lane>=2?-1:1;
  knob_open(lane,sign*4096,1);
  assert(coast.pending==2);host_cycles+=24000000;lt_coast_tick();
  assert((lane==0?te.s0:lane==1?lt.fi:lane==2?lt.fo:20000-te.s1)==5*step);
  knob_open(lane,-sign*1024,1);assert(!coast.pending);
  shift_held=0;
 }
 lt_reset();
 knob_open(0,5120,1);assert(te.s0==step*5);
 knob_open(3,-16384,1);assert(te.s1==20000-16*step);
 knob_open(1,1024,0);assert(te.s0==step*5+1024&&te.s1==21024-16*step);
 knob_open(1,1024,1);knob_open(2,-1024,1);assert(lt.fi==step&&lt.fo==step);
 knob_open(3,1024,0);assert(te.gain_db2==1);
 k(0x23,1,0);k(0x24,1,0);k(0x24,0,0);assert(te.head==te.s0);
 k(0x25,1,0);k(0x25,0,0);k(0x23,0,0);assert(te.head==te.s1-1);
 k(0x24,1,1);k(0x24,0,1);assert(te.head==10000);
 lt.grid=4;
 assert(ce_jump(-1)==5412&&ce_jump(1)==10925);
 lt.rate=131072;te.s0=0;te.head=0;
 assert(ce_jump(1)==10824);
 lt.rate=65536;lt.grid=0;te.s0=2304;te.s1=19744;te.head=10000;
 te.non=1;int old=te.on[0],origin=te.on_base;te.on_base=15000%TE_PK;te.on[0]=15000/TE_PK;
 k(0x25,1,1);k(0x25,0,1);assert(te.head==15000);
 lt_trim(1,-4300,0);assert(te.s1==15444);lt_trim(1,-400,0);assert(te.s1==15000);
 te.on[0]=old;te.on_base=origin;te.non=n;
 k(0x3d,1,1);k(0x3d,0,1);assert(!te.s0&&te.s1==20000&&!lt.fi&&!lt.fo&&!te.gain_db2);
 edit_back();run();
 lift_head=150;head=30200;tape_start();assert(!edit_phase);
 transport=OP1_TAPE_RECORDING;head=150;tape_start();assert(!edit_phase);transport=OP1_TAPE_STOPPED;
 puts("PASS isolated Drop, inert Green, drift in same clip, reject moved clip and recording, arrow coast, quiet subdivision, zoom & Shift coast, scaled steps");
 puts("PASS trims, selection, gain, fades, Stop arrows, markers, transients, reset");
}
