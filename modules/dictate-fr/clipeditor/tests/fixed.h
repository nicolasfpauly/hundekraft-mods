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
  for(int i=0;i<4;i++){
   lt.zoom=i==3?-6:0;info_alpha=i==0?0:i==3?6:15;lt.stretch=i==2;
   lt.rate=lt.rawrate=65536;
   edges[0].a=-44000;edges[0].b=-600;edges[1].a=89000;edges[1].b=132000;
   for(int j=0;j<2;j++){
    edges[j].bin=460;edges[j].done=43000;
    for(int a=0;a<96;a++)edges[j].pk[a]=100*exp(-((a+3*j)%23)/9.0);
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
   if(out&&!panel)for(int y=0;y<160;y++)for(int u=0;u<320;u++){
    unsigned v=pixel_at(u,y);
    fputc((v>>11)*255/31,out);fputc(((v>>5)&63)*255/63,out);fputc((v&31)*255/31,out);
   }
  }
  edges[0].a=edges[0].b=edges[1].a=edges[1].b=0;
  lt_reset();lt.grid=2;lt.zoom=-6;tape_base=88200;
  lt_draw(NULL);
  assert(pixel_at(64,141)==cl_565(c_grey)&&pixel_at(256,141)==cl_565(c_grey));
  tape_base=0;
  lt_reset();lt.stretch=1;te.head=75000;lt_draw(NULL);
  int centre=lt.view_mid;
  for(int i=0;i<80;i++){lt_speed(-1);lt_draw(NULL);assert(lt.view_mid==centre);}
  for(int stretch=0;stretch<=1;stretch++){
   lt_reset();lt.grid=2;lt.stretch=stretch;lt.rate=lt.rawrate=131072;lt_draw(NULL);
   assert(pixel_at(stretch?96:160,141)==cl_565(c_white));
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
    if(!lt.stretch)assert(lt.frame_span==w);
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
