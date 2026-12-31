static uint16_t pixel_at(int x,int y){
 return cl_host_frame[(cl_rows-1-panel_pos(x))*256+panel_pos(y)];
}
static void check_fixed(void){
 int size=te.a1,base=tape_base,old_n=te.npk,done=te.pk_done;
 int16_t *hi=te.pk,*lo=te.pk_lo;
 static int16_t peaks[346],lows[346];
 for(int i=0;i<346;i++){
  int j=i%43;
  peaks[i]=(int16_t)((i/43%2?15000:30000)*exp(-j/8.0)+120);
  lows[i]=-peaks[i];
 }
 te.a1=88200;tape_base=0;te.npk=346;te.pk=peaks;te.pk_lo=lows;te.pk_done=88200;
 const char *capture=getenv("CLIP_RENDER");
 FILE *out=capture?fopen(capture,"wb"):NULL;
 if(out)fprintf(out,"P6\n320 640\n255\n");
 for(int panel=0;panel<3;panel++){
  cl_host_rows=(int[]){320,376,400}[panel];cl_host_cols=cl_host_rows/2;
  assert(cl_init(NULL));lt_reset();lt.grid=2;
   // Reference frames from 0.3.14, before palette packing.
   static const uint32_t expected[3][6]={
    {824259665u, 649995479u, 1826015933u, 2543623131u, 1106781965u, 663492587u},
    {704648469u, 3339021743u, 2623617918u, 4206368416u, 1001794973u, 2145276343u},
    {4284445352u, 2273726146u, 1498492189u, 2853537879u, 256491231u, 1878388229u},
   };
   for(int mode=0;mode<6;mode++){
    memset(cl_host_frame,0,sizeof cl_host_frame);
    lt.loop=mode&1;lt.metro=mode>=2;lt.clock=mode>=4?lt.beat:0;
    lt_transport();
    uint32_t h=2166136261u;
    for(int x=0;x<cl_rows;x++)for(int y=0;y<cl_cols;y++)
     h=(h^cl_host_frame[x*256+y])*16777619u;
    assert(h==expected[panel][mode]);
   }
   lt.loop=1;lt.metro=lt.clock=0;
  for(int i=0;i<4;i++){
   lt.zoom=i==3?-6:0;info_alpha=i==0?0:i==3?6:15;lt.stretch=i==2;
   lt.rate=lt.rawrate=65536;
   edges[0].a=-44000;edges[0].b=-600;edges[1].a=89000;edges[1].b=132000;
   for(int j=0;j<2;j++){
    edges[j].ready=94;edges[j].bin=460;edges[j].done=43000;
    for(int a=0;a<96;a++)edges[j].pk[a]=65*exp(-((a+3*j)%23)/9.0);
   }
   if(i==3){te.s1=88000;lt_trim(1,200,0);assert(lt.flash&&te.s1==88200);}
   lt_draw(NULL);
   int x=lt_x(lt_source(22050),lt.stretch?lt_source(44100):44100,wave_span(lt_span()));
   assert((x==(int[]){96,96,96,128}[i]));
   assert(pixel_at(x,141)==cl_565(c_white));
   if(i==0){
    assert(lt_x(te.s1,44100,lt_span())==288&&lt_x(0,44100,lt_span())==32);
    assert(pixel_at(288,141)==cl_565(c_white));
   }
   if(i==2)assert(pixel_at(224,141)==cl_565(c_white));
   if(i==3){
    assert(pixel_at(224,132)==cl_565(c_white));
    assert(pixel_at(256,141)==cl_565(c_grey));
   }
   if(out&&!panel&&i==0&&getenv("CLIP_SHIFT")){
    te.s0=8500;te.s1=78600;lt.fi=16000;lt.fo=19200;shift_held=1;
    lt_draw(NULL);shift_held=0;lt.fi=lt.fo=0;te.s0=0;te.s1=te.a1;
   }
   if(out&&!panel&&i==0&&getenv("CLIP_REFERENCE")){
    if(getenv("CLIP_SHORT"))lt.zoom=-4;
    lt.rate=lt.rawrate=getenv("CLIP_SHORT")?98304:49152;te.s0=6500;te.s1=77200;te.head=30000;
    shift_held=1;lt_draw(NULL);shift_held=0;
    te.s0=te.head=0;te.s1=te.a1;lt.rate=lt.rawrate=65536;
   }
   if(out&&!panel&&getenv("CLIP_CONTEXT")){
    int saved_base=tape_base,saved_start=next_start;
    next_start=edges[1].a=104000;edges[1].b=147000;
    tape_base=88200;lt.zoom=-3;lt.pin=2;lt.pin_zoom=lt.zoom;
    lt.pin_focus=lt.focus==2?te.s1:te.head;
    lt.pan_mid=i==0?-10000:84000;
    if(i>=2){lt_speed(-30);assert(lt_length()==104000);}
    if(i==3)lt_speed(-24);
    if(i!=2)lt.flash=0;info_alpha=0;
    lt_draw(NULL);
    next_start=saved_start;edges[1].a=89000;edges[1].b=132000;
    lt.view_lock=lt.rest=lt.pin=lt.duration=0;lt.rate=lt.rawrate=65536;tape_base=saved_base;
   }
   if(out&&!panel)for(int y=0;y<160;y++)for(int u=0;u<320;u++){
    unsigned v=pixel_at(u,y);
    fputc((v>>11)*255/31,out);fputc(((v>>5)&63)*255/63,out);fputc((v&31)*255/31,out);
   }
  }
  int old_left=context_left,old_right=context_right;
  context_left=-44000;context_right=132000;tape_base=88200;
  lt_reset();te.head=44100;lt_draw(NULL);
  lt_pan(-65536);lt_draw(NULL);assert(lt.view_mid==-44000);
  lt_pan(65536);lt_draw(NULL);assert(lt.view_mid==132000);
  lt_turn_once(8,70,0);lt_draw(NULL);assert(lt.view_mid==132000);
  knob_open(2,-2048,0);lt_draw(NULL);assert(lt.view_mid==132000);
  assert(te.head==44100&&!te.s0&&te.s1==88200);
  lt_reset();lt.rate=lt.rawrate=49152;lt.zoom=-3;
  te.head=44100;lt_draw(NULL);lt_pan(1024);lt_draw(NULL);
  int seam=lt_x(89000,lt.view_mid,lt_span());
  assert(pixel_at(seam+10,42)==pixel_at(seam+8,42)&&!pixel_at(seam+10,46));
  assert(pixel_at(seam+10,130)==pixel_at(seam+8,130)&&!pixel_at(seam+10,126));
  assert(pixel_at(seam+2,44)&&pixel_at(seam+2,128));
  int cut=lt_x(lt_out(),lt.view_mid,lt_span());
  assert(pixel_at(cut+5,42)&&!pixel_at(cut+5,46));
  int centre_before=lt.view_mid,end_before=lt_out();
  lt.magnetic=0;lt_trim(0,4096,0);lt_draw(NULL);
  assert(lt_out()==end_before&&lt.view_mid==centre_before&&lt_in()>0);
  assert(pixel_at(seam+10,42)==pixel_at(cut+5,42));
  int in=lt_in(),duration=lt_length();
  k(0x3c,1,0);knob_open(1,-2048,0);k(0x3c,0,0);lt_draw(NULL);
  assert(lt_in()<in&&lt_length()==duration&&te.s0==4096&&te.s1==88200);
  int prev=previous_end,next=next_start;
  previous_end=-600;next_start=89000;
  lt_reset();lt.zoom=-3;te.head=44100;lt_draw(NULL);
  lt_move(-2048);lt_draw(NULL);assert(lt_in()==previous_end&&lt.flash);
  int contact=lt_x(previous_end,lt.view_mid,lt_span());
  assert(pixel_at(contact,80)==cl_565(c_white));
  assert(pixel_at(contact+2,44)&&pixel_at(contact+2,128));
  lt_trim(0,2500,0);lt_trim(0,-3000,0);lt_draw(NULL);
  assert(lt_in()==previous_end&&lt.flash&&lt.snap==te.s0);
  lt_reset();lt.zoom=-3;te.head=44100;lt_draw(NULL);
  lt_turn(2,5,0);lt_draw(NULL);assert(lt_out()==next_start);
  contact=lt_x(next_start,lt.view_mid,lt_span());
  assert(pixel_at(contact,80)==cl_565(c_white));
  host_cycles+=100000001u;lt_draw(NULL);
  assert(!lt.flash&&pixel_at(contact,80)!=cl_565(c_white));
  previous_end=prev;next_start=next;
  context_left=old_left;context_right=old_right;tape_base=0;
  edges[0].a=edges[0].b=edges[1].a=edges[1].b=0;
  for(int ref=160;ref<=260;ref+=100){
   cl_rect(NULL,0,0,320,160,cl_black);
   reference_box(32,ref,32,200);
   for(int x=32;x<=200&&x<ref-7;x++)
    assert(!pixel_at(x,42)&&!pixel_at(x,130));
   int right=panel_pos(ref),top=panel_pos(42),bottom=panel_pos(130);
   int r=panel_pos(7);
   assert(cl_host_frame[(cl_rows-1-right)*256+top+r]);
   for(int dx=0;dx<=r;dx++)for(int dy=0;dy<=r;dy++){
    int col=(cl_rows-1-right+dx)*256;
    assert(cl_host_frame[col+top+dy]==cl_host_frame[col+bottom-dy]);
    if(dx==r-2||dy==r-2)assert(!cl_host_frame[col+top+dy]);
   }
   assert(cl_host_frame[(cl_rows-1-right+2)*256+top+2]);
   if(ref>200)assert(pixel_at(207,42)&&pixel_at(207,130));
  }
  for(int mode=0;mode<=1;mode++){
   lt_reset();lt.stretch=mode;te.head=44100;
   lt_draw(NULL);
   for(int rate=32768;rate<=131072;rate*=2){
    lt.rate=lt.rawrate=rate;te.s0=11025;te.s1=77175;
    lt_draw(NULL);
    assert(lt.view_mid==44100);
    assert(lt_x(0,lt.view_mid,lt_span())==32&&lt_x(te.a1,lt.view_mid,lt_span())==288);
    for(int side=0;side<2;side++){
     int x=panel_pos(side?288:32),y=panel_pos(42)+panel_pos(7);
     assert(cl_host_frame[(cl_rows-1-x)*256+y]);
    }
    assert(lt_x(te.s0+lt_length(),lt.view_mid,lt_span())==(rate==32768?448:rate==65536?256:160));
   }
  }
  lt_reset();te.head=44100;lt.zoom=12;lt_draw(NULL);
  int before_pan=lt.frame_mid;
  assert(k(0x3d,1,0));assert(lt.white_down);
  knob_open(2,2048,0);lt_draw(NULL);
  assert(lt.frame_mid>before_pan);
  int parked=lt.frame_mid;
  assert(k(0x3d,0,0));lt_draw(NULL);
  assert(!lt.stretch&&!lt.white_down&&lt.frame_mid==parked);
  assert(te.head==44100&&te.s0==0&&te.s1==88200&&!lt.fi&&!lt.fo);
  k(0x3d,1,0);knob_open(2,-2048,0);k(0x3d,0,0);lt_draw(NULL);
  assert(lt_distance(lt.frame_mid-before_pan)<=1);
  lt_reset();lt.grid=2;lt.zoom=-6;tape_base=88200;
  lt_draw(NULL);
  assert(pixel_at(64,141)==cl_565(c_grey)&&pixel_at(256,141)==cl_565(c_grey));
  tape_base=0;
  lt_reset();lt.stretch=1;te.head=75000;lt_draw(NULL);
  int centre=lt.view_mid;
  for(int i=0;i<80;i++){lt_speed(-1);lt_draw(NULL);assert(lt.view_mid==centre);}
  for(int stretch=0;stretch<=1;stretch++){
   lt_reset();lt.grid=2;lt.stretch=stretch;lt.rate=lt.rawrate=131072;lt_draw(NULL);
   assert(pixel_at(96,141)==cl_565(c_white));
   if(stretch)assert(pixel_at(224,141)==cl_565(c_grey));
  }
  for(int z=-8;z<=30;z+=2){
   lt_reset();lt.zoom=z;te.head=62000;
   lt.rate=lt.rawrate=43691;lt_draw(NULL);
   for(int j=0;j<8;j++){
    int m=lt.frame_mid,w=lt.frame_span;
    k(0x3d,1,0);k(0x3d,0,0);lt_draw(NULL);
    assert(lt.frame_mid==m&&lt.frame_span==w&&lt.zoom==z);
    lt_speed(4);lt_draw(NULL);
    assert(lt.frame_span==wave_span(lt_span()));
   }
  }
  puts("PASS 160 mode changes with fixed waveform width, centre and zoom");
  lt_reset();te.s0=4000;te.s1=78000;te.head=40000;
  lt_draw(NULL);int fixed=lt_span();
  for(int i=0;i<96;i++){
   lt_speed(-1);lt_draw(NULL);assert(lt_span()==fixed&&lt_time(4000)==4000);
  }
  lt.view_lock=0;
  for(int i=-12;i<=60;i++){
   lt.zoom=i;lt.focus=(i+12)%3;shift_held=i&1;for(int m=0;m<2;m++){lt.stretch=m;lt_draw(NULL);}
  }
  shift_held=0;
  lt_reset();lt.grid=2;lt.magnetic=1;lt.rawrate=lt.rate=32768;
  te.s1=44000;lt_trim(1,70,0);
  assert(te.s1==44100&&lt_time(te.s1)==88200);
 }
 if(out)fclose(out);
 te.a1=size;tape_base=base;te.pk=hi;te.pk_lo=lo;te.npk=old_n;te.pk_done=done;lt_reset();
 puts("PASS Pitch and Stretch, OUT tick and outside grid, x1 guide, 96 detents, scaled grid snap, zoom and panel sizes");
}
