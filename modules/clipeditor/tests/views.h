static void blue_click(void){
 assert(k(0x3b,1,0));assert(k(0x3b,0,0));
}
static void check_views(void){
 char out[20];
 assert(lt.magnetic&&info_alpha==0);
 assert(k(0x3b,1,0));knob_open(0,1024,0);assert(k(0x3b,0,0));
 assert(lt.zoom==1&&lt.magnetic&&info_alpha==0);
 k(0x3b,1,0);knob_open(0,100,0);k(0x3b,0,0);assert(lt.magnetic&&info_alpha==0);
 k(0x3b,1,1);k(0x3b,0,1);assert(lt.magnetic&&info_alpha==0);
 lt_measure_text(out,44100,1200,1);assert(!strcmp(out,"1/2 bar"));
 lt_measure_text(out,88200,1200,1);assert(!strcmp(out,"1 bar"));
 lt_measure_text(out,176400,1200,1);assert(!strcmp(out,"2 bars"));
 lt_measure_text(out,352800,1200,1);assert(!strcmp(out,"4 bars"));
 lt_measure_text(out,88200,1200,0);assert(!strcmp(out,"2.00s"));
 lt_measure_text(out,105840,1000,1);assert(!strcmp(out,"1 bar"));
 lt_measure_text(out,176400,600,1);assert(!strcmp(out,"1 bar"));
 int end=te.s1;te.s1=88200;
 blue_click();assert(!info_alpha);
 knob_open(2,-1024,1);assert(!info_alpha);lt.fo=0;
 host_cycles=0xffffff00u;
 knob_open(2,1024,0);assert(info_alpha==15);info_text(out);assert(!strcmp(out,"2.00s"));
 host_cycles+=260000000u;info_tick();assert(info_alpha==8);
 host_cycles+=80000000u;info_tick();assert(!info_alpha);
 k(0x3d,1,0);k(0x3d,0,0);assert(!info_alpha&&lt.stretch);
 knob_open(2,-1024,0);info_text(out);assert(!strcmp(out,"x1.00")&&info_alpha==15);
 k(0x3d,1,0);k(0x3d,0,0);assert(!info_alpha&&!lt.stretch);
 for(int panel=0;panel<3;panel++){
  cl_host_rows=(int[]){320,376,400}[panel];cl_host_cols=cl_host_rows/2;
  assert(cl_init(NULL));
  for(int v=0;v<4;v++){
   info_alpha=(v&1)*15;lt.stretch=v>>1;shift_held=v&1;
   memset(cl_host_frame,0,sizeof cl_host_frame);lt_readout(NULL);
   int pixels=0;
   for(int x=0;x<cl_rows;x++)for(int y=0;y<256;y++){
    if(!cl_host_frame[(cl_rows-1-x)*256+y])continue;
    assert(x>panel_pos(140)&&x<panel_pos(315)&&y>=panel_pos(47)&&y<panel_pos(85));
    pixels++;
   }
   assert((pixels>0)==(v!=0));shift_held=0;
  }
 }
 lt.magnetic=1;te.s1=88000;lt.rawrate=65536;lt_speed(-1);
 assert(lt_length()==88200&&lt.rest>0);
 int oldbase=tape_base,oldsrc=tape_src,oldsize=te.a1;
 tape_src=2;tape_base=10371;te.a1=220000;lt_reset();lt.magnetic=1;
 for(int g=0;g<5;g++){
  assert(lt.grid==g);
  int step=(88200+(1<<g)/2)>>g;
  assert(lt_mark(1)==step);
  int in=88200-tape_base,outpos=in+88200/(1<<g);
  lt.duration=lt.rest=lt.offset=0;te.s0=in-edit_step()-44;te.s1=outpos+edit_step()+44;lt.focus=0;
  lt_turn(0,1,1);assert(te.s0==in);
  lt_turn(3,-1,1);assert(te.s1==outpos);
  assert(lt_nearest(te.s1)==te.s1);
  lt.rawrate=65536;lt_speed(1);assert(lt.duration==step);
  assert(k(0x23,1,1));assert(k(0x23,0,1));
  assert(lt.grid==(g+1)%5&&lt.duration==step);
 }
 assert(lt.grid==0);
 te.s0=0;te.s1=44100;lt.rawrate=65536;lt_speed(1);assert(!lt.duration);
 lt.grid=4;assert(lt_mark(1600)==8820000);
 lt_measure_text(out,5512,1200,1);assert(!strcmp(out,"1/16 bar"));
 lt_measure_text(out,11025,1200,1);assert(!strcmp(out,"1/8 bar"));
 lt.bpm10=1234;
 assert(lt_mark(1600)==(int)((10584000000LL+617)/1234));
 tape_src=-1;assert(lt_nearest(0)==0);
 lt.bpm10=1200;te.s0=5000;te.s1=15000;lt.slide_length=0;lt_slide(500);
 assert(te.s0==5513&&te.s1==15513);
 tape_src=oldsrc;tape_base=oldbase;te.a1=oldsize;
 lt.magnetic=0;te.s1=end;lt_reset();
 puts("PASS Shift+Stop, all divisions, offset Tape IN/OUT, Library slide, tempo drift, white duration");
 puts("PASS readout bounds 320/376/400, non-integer snap");
 puts("PASS blue zoom, white-only duration and multiplier, fade across timer wrap");
}

static void check_tape(void){
 assert(lt.grid==3&&ce_division==3);
 k(0x23,1,1);k(0x23,0,1);assert(lt.grid==4&&ce_division==3);
 int old=tape_base;
 float tempos[]={40.0f,89.7f,120.0f,123.4f,137.25f,220.0f};
 int checked=0;
 for(int t=0;t<6;t++)for(int g=0;g<4;g++){
  ce_division=g;lt.grid=ce_native_grid();assert(lt.grid==g);
  ce_tempo=tempos[t];
  volatile float step=10584000.0f/(tempos[t]*(1<<g)),at=0;
  ce_ruler c=ce_begin();
  for(int j=0;at<0xf28000;j++,at+=step){
   int mark=(int)at;
   assert(ce_tick(&c,j)==mark);
   if(mark>100){
    tape_base=mark-97;
    assert(lt_nearest(96)==97&&lt_nearest(98)==97);
   }
   checked++;
  }
 }
 ce_division=99;assert(ce_native_grid()==0);
 ce_division=0;ce_tempo=120;tape_base=old;lt_reset();
 printf("PASS %d native grid positions, four Tape subdivisions, offset snap and local override\n",checked);
}
