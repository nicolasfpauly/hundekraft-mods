#include <math.h>
/* Host-only integration harness. Device services are mocks, not hardware. */
#define OP1_HOST
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
int op1_out_post_set2(void (*fn)(int16_t *,int16_t *));
#include "pair/clipeditor/clipeditor.c"
int32_t op1_tape_bpm10(void){return 1200;}
static int noheap,transport,selected_track=2,active_files,copies,mask;
static int tape_id=1,saved,names,tape_writes;
static int32_t head;
static int16_t saved_audio[70000],clipboard[128];
static void (*name_done)(const char*,int);
static int clock_count=-1,owns,positive,done_tick;
void op1_edit_owns_turns(int on){owns=on;}
static const char *clock_word;
void op1_save_clock_show(int kind,int slot,int count){clock_count=count;if(count>0)positive++;if(count==-2)done_tick++;}
void op1_save_clock_word(const char*word){clock_word=word;}
static void (*preview)(int16_t *,int16_t *);
int op1_out_post_set2(void (*fn)(int16_t *,int16_t *)){assert(!preview);preview=fn;return 0;}
int op1_tape_transport(void){return transport;}
int op1_tape_stefan(void){return 0;}
int op1_tape_track(void){return selected_track;}
int32_t op1_tape_pos_get(void){return head;}
int op1_tape_current(void){return tape_id;}
void *op1_heap_alloc(unsigned n){return noheap?0:malloc(n);}
void op1_heap_free(void *p){free(p);}
int op1_file_mkdir(const char*p){return 0;}
uint32_t op1_flash_free(void){return 16000000;}
int op1_sampler_preset_room(void){return 0;}
int op1_sampler_preset_add(const char*n,int32_t s){return -1;}
int op1_text_entry(const op1_text_entry_t *te){names++;name_done=te->done;return 0;}
void op1_text_entry_close(int ok){if(name_done){void(*cb)(const char*,int)=name_done;name_done=0;cb("",ok);}}
int op1_clipboard_info(int *ch,int32_t *n){if(!copies)return 0;*ch=mask;*n=128;return 1;}
int op1_clipboard_write(int ch,int32_t n){assert(n>0&&n<=128);copies++;mask=ch;return 0;}
int16_t *op1_clipboard_slot(int ch){assert(ch==selected_track);return clipboard;}
static void step(void){for(int i=0;i<5;i++)event(OP1_EV_SERVICE,0);}
static int k(int code,int pressed,int shift){op1_input e={.type=OP1_IN_KEY,.code=code,.pressed=pressed,.shift=shift,.mode=2};return input(&e);}
static int test_profile;
int32_t op1_setting_value(const char*f,const char*k){
 return 0;
}
int32_t op1_setting_get(const char*f,const char*k,int32_t d){return !strcmp(f,"browser")&&!strcmp(k,"clipgest")?test_profile:d;}
void op1_setting_set(const char*f,const char*k,int32_t v){}
int op1_setting_get_str(const char*f,const char*k,char*out,int n){return 0;}
void op1_setting_set_str(const char*f,const char*k,const char*v){saved++;}
static int toasts;
void op1_toast(const char*s){toasts++;printf("%s\n",s);}
void op1_toast_kind(int k,const char*s){}
static int32_t globals[32]={10100,25000};
static int num_marks=2,mark_error,mark_writes;
int op1_tape_markers_get(int32_t *a,int n){
 if(mark_error==1)return -1;
 assert(n>=num_marks);memcpy(a,globals,num_marks*4);return num_marks;
}
int op1_tape_markers_set(const int32_t *a,int n){
 if(mark_error==2)return -1;
 assert(n>=0&&n<=32);for(int i=1;i<n;i++)assert(a[i]>a[i-1]);
 memcpy(globals,a,n*4);num_marks=n;mark_writes++;return 0;
}
int op1_tape_flush(void){return 0;}
static int16_t audio[80000],orig[80000];
static int before_n,after_n,badset,failwrite,rawfail;
static op1_tape_clip rows[2]={{100,20100},{30100,40100}};
int op1_tape_clips_get(int t,op1_tape_clip *o,int n){assert(t==2&&n>=2);memcpy(o,rows,sizeof rows);return 2;}
int op1_tape_clips_set(int t,const op1_tape_clip *o,int n){assert(t==2&&n==2);if(badset){badset=0;return -1;}memcpy(rows,o,sizeof rows);return 0;}
int op1_tape_tool_edit(int t,int32_t a,int32_t b,int before){
 assert(t==2&&a>=0&&b<=30100);if(before)before_n++;else after_n++;
 event(OP1_EV_TAPE_EDIT,OP1_TAPE_TOOL|(t<<8)|(before<<16));return 0;
}
void op1_tape_notes_stale(int m){assert(m==4);}
int op1_tape_read(int t,int32_t a,int32_t n,int16_t *d){assert(t==2);memcpy(d,audio+a,n*2);return n;}
int op1_tape_restore(int t,int32_t a,int32_t n,const int16_t*d){
 assert(t==2&&a>=0&&a+n<=30100);memcpy(audio+a,d,2*n);tape_writes++;
 if(failwrite&&!--failwrite)return -1;return n;}
#include <fcntl.h>
#include <unistd.h>
static const char *local(const char*p){return strrchr(p,'/')?strrchr(p,'/')+1:p;}
static int srcfd=-1;
int op1_file_open(const char*p,int flags){
 int fd=open(local(p),flags?O_CREAT|O_WRONLY|O_TRUNC:O_RDONLY,0600);
 if(flags&&!strcmp(local(p),"2.raw"))srcfd=fd;
 if(fd>=0)active_files++;return fd;
}
int op1_file_read(int f,void*d,int n){return read(f,d,n>733?733:n);}
int op1_file_write(int f,const void*d,int n){if(rawfail&&f==srcfd){rawfail=0;return -1;}return write(f,d,n);}
int32_t op1_file_seek(int f,int32_t off,int w){return lseek(f,off,w);}
int op1_file_close(int f){if(srcfd==f)srcfd=-1;active_files--;return close(f);}
int op1_file_unlink(const char*p){return unlink(local(p));}
static void run(void){for(int i=0;i<150;i++)step();}
static void green(int sh){assert(k(0x3c,1,sh));k(0x3c,0,sh);run();}
static void drop(void){assert(k(0x0b,1,0)&&!lib.cmd);assert(k(0x0b,0,0));run();}
static void start(void){head=150;assert(api.open_tape(1,2,150));run();assert(edit_phase==2&&!te_busy());}
#include "views.h"
#include "fixed.h"
#include "gestures.h"
#include "fake.h"
int main(void){voice=&fake;assert(!k(0x2b,1,0));assert(!k(0x2b,0,0));voice=0;setbuf(stdout,NULL);
 for(int i=100;i<20100;i++)audio[i]=i;
 audio[30100]=42;memcpy(orig,audio,sizeof orig);
 start();assert(edges[1].a==30000&&edges[1].done==10000&&!edges[0].bin);edit_back();run();
 lift_head=head=30200;tape_start();run();assert(edges[0].b==-10000&&edges[0].done==20000&&!edges[1].bin);
 assert(edges[0].pk[0]>edges[0].pk[90]&&!tape_writes);edit_back();run();
 puts("PASS adjacent Tape clips, preserved gap, read-only peak order");
 start();assert(!tape_controls&&!lt.metro);
 k(0x3e,1,0);k(0x3e,0,0);assert(lt.metro&&!mark_writes);
 edit_back();run();test_profile=1;start();assert(tape_controls);
 int full=lt_length();
 knob_open(0,2048,1);
 assert(lt_in()>0&&lt_length()==full&&!te.s0&&te.s1==full);
 int in=lt_in();
 knob_open(1,-1024,0);
 assert(lt_in()==in&&te.s1<full&&!te.s0);
 int out=lt_out();
 int source=te.s0;
 k(0x3c,1,0);knob_open(1,1024,0);k(0x3c,0,0);
 assert(te.s0>source&&lt_in()==in&&lt_out()==out);
 k(0x3c,1,1);knob_open(1,1024,1);k(0x3c,0,1);
 assert(!lib.cmd&&!lib_save_pending);
 assert(lt_in()>in&&lt_out()==out&&te.s0>0);
 knob_open(1,1024,1);assert(lt.fi>0);
 int duration=lt_length(),fixed_in=lt_in(),fixed_out=lt_out();
 k(0x3d,1,0);knob_open(2,7168,0);k(0x3d,0,0);
 assert(!lt.stretch&&lt.semis==7&&lt_length()==duration);
 k(0x3e,1,0);knob_open(3,1024,0);k(0x3e,0,0);assert(lt.pin==2&&!mark_command);
 int neutral=fade_shape(8192);
 knob_open(3,16384,1);assert(lt.curve==16&&fade_shape(8192)>neutral);
 knob_open(3,-32768,1);assert(lt.curve==-16&&fade_shape(8192)<neutral);
 assert(lt_in()==fixed_in&&lt_out()==fixed_out&&!tape_writes);
 for(int c=-16;c<=16;c++){
  lt.curve=c;int last=0;
  for(int t=0;t<=16384;t+=64){int y=fade_shape(t);assert(y>=last&&y<=32768);last=y;}
  assert(last==32768);
 }
 lt_reset();assert(tape_controls&&!lt.curve&&!lt.semis);
 // Use the same ramp for the RAM preview and the offline render.
 for(int mode=0;mode<2;mode++)for(int rev=0;rev<2;rev++)for(int sem=-12;sem<=12;sem+=6){
  lt_reset();lt.stretch=mode;lt.reverse=rev;lt.semis=sem;
  te.s0=3000;te.s1=11000;lt.fi=1500;lt.fo=1200;lt.curve=sem;
  lt.rate=lt.rawrate=81920;
  int16_t offline[2048],left[64],right[64];
  assert(lt_length()==6400&&lt_render(offline,0,2048));
  lt_start();
  for(int j=0;j<2048;j+=64){
   lt_block(left,right);assert(!memcmp(left,offline+j,128)&&!memcmp(left,right,128));
  }
  te_stop_key();
 }
 lt_reset();te.s0=3000;te.s1=11000;lt.semis=12;
 int16_t test_pitch[128];assert(lt_render(test_pitch,0,128));
 assert(test_pitch[0]==3100&&test_pitch[64]!=3164&&lt_length()==8000);
 lt_reset();
 puts("PASS preview and render match across 20 pitch, stretch, reverse and curve combinations");
 puts("PASS slip, independent transposition, fade curvature, alternate IN and pan without marker");
 assert(k(1,1,0)&&k(1,0,0)&&lt.metro);
 te.head=5000;k(0x3e,1,0);k(0x3e,0,0);assert(!mark_writes);step();
 assert(num_marks==3&&globals[0]==5100&&globals[1]==10100&&lt.metro);
 k(0x3e,1,0);k(0x3e,0,0);step();assert(mark_writes==1);
 k(0x3e,1,1);k(0x3e,0,1);step();assert(num_marks==2&&globals[0]==10100);
 for(mark_error=1;mark_error<3;mark_error++){
  request_marker(0);step();assert(ce_mark_count==2&&mark_writes==2);
 }
 mark_error=0;
 int16_t sl[64],sr[64];lt_blue(1024);lt_shuttle(sl,sr);
 assert(te.head>5000&&te.head<5016);
 for(int i=0;i<600;i++)lt_shuttle(sl,sr);
 assert(!te.scrub&&te.head>5700&&te.head<6100);
 request_marker(0);edit_back();run();assert(mark_writes==2&&!tape_writes);
 test_profile=0;
 puts("PASS Shift blue placement, green OUT, held green IN, Shift green fade and reset");
 puts("PASS A/B switching, tempo key, global markers, duplicate, read/write failure, cancel and smooth scrub");
 gesture_tests();ce_division=3;start();check_tape();check_views();check_fixed();te.s1=100;drop();assert(!tape_writes);
 te.s1=20000;lt.rate=32768;drop();assert(!tape_writes);
 lt.rate=52428;audio[20200]=42;drop();assert(!tape_writes);audio[20200]=0;
 lt.rate=65536;te.s1=10000;badset=1;drop();assert(!memcmp(audio,orig,sizeof orig)&&rows[0].stop==20100);
 failwrite=2;drop();assert(!memcmp(audio,orig,sizeof orig));
 lt.reverse=1;
 assert(k(0x0b,1,0)&&!lib.cmd);
 assert(k(0x0b,0,0)&&lib.cmd==LC_REPLACE&&!edit_return);
 step();assert(ce_meter>0&&ce_meter<101);ce_popup_draw(NULL);
 run();
 assert(ce_meter==101);ce_popup_draw(NULL);host_cycles+=250000000u;step();assert(!ce_meter);
 assert(!edit_phase&&rows[0].stop==10100&&rows[1].start==30100&&audio[30100]==42);
 for(int i=100;i<10100;i++)assert(audio[i]==10199-i);
 for(int i=10100;i<20100;i++)assert(!audio[i]);
 assert(before_n==after_n&&before_n==3);
 start();lt.rate=32768;drop();assert(rows[0].stop==20100&&audio[30100]==42);
 start();
 int prewrites=tape_writes,precopies=copies,presaves=saved;
 te.s0=3000;te.s1=11000;lt.stretch=1;lt.reverse=1;lt.semis=6;
 lt.fi=1500;lt.fo=1200;lt.curve=6;lt.level=16384;lt.rate=lt.rawrate=81920;
 static int16_t expected[6400];
 for(int i=0;i<6400;i+=2048)assert(lt_render(expected+i,i,i<6144?2048:256));
 voice=&fake;host_cycles=0xff000000u;
 assert(k(10,1,0));host_cycles+=799999999u;step();assert(k(10,0,0));step();
 assert(!lib.cmd&&!lib.job&&saved==presaves&&copies==precopies&&((nf_pending>>24)&15)==NF_CANCELLED);
 host_cycles=0xff000000u;
 assert(k(10,1,0));host_cycles+=799999999u;step();assert(!lib.cmd&&!lib.job&&saved==presaves);
 host_cycles++;run();assert(saved==presaves+1&&!ce_name.active&&copies==precopies);
 assert(k(10,0,0));run();assert(saved==presaves+1&&edit_phase==2&&prewrites==tape_writes);
 assert(ce_verify("1.raw",6400,ce_hash(0,expected,6400)));assert(!op1_file_unlink("1.raw"));
 assert(k(10,1,0));host_cycles+=800000000u;assert(k(10,0,0));run();
 assert(saved==presaves+2&&ce_verify("1.raw",6400,ce_hash(0,expected,6400)));assert(!op1_file_unlink("1.raw"));
 lt_reset();te.s0=0;te.s1=100;assert(k(10,1,0));host_cycles+=1000000;assert(k(10,0,0)&&lib.cmd==LC_LIFT);
 run();assert(copies==precopies+1&&saved==presaves+2);voice=0;
 edit_back();run();puts("PASS Lift tap, held edit, rendered audio, no tape write, rollover, release boundary");
 start();lt.level=16384;lt.fi=lt.fo=250;
 int previous=tape_writes;
 voice=&fake;green(1);assert(ce_name.active);speak();assert(!strcmp(ce_name.name,"loop"));k(0x3e,1,0);k(0x3e,0,0);step();assert(!ce_name.active&&!lib_save_pending);green(1);speak();assert(ce_name.active);puts("PASS Clip Editor voice cancel and preview");
 green(1);assert(!ce_name.active);assert(saved&&edit_phase&&previous==tape_writes);voice=0;
 int copy=op1_file_open("1.raw",0);assert(copy>=0&&ce_read(copy,orig,20000));
 assert(!orig[0]&&!orig[19999]&&orig[1000]==audio[1100]/2);
 op1_file_close(copy);edit_back();run();
 memcpy(orig,audio,sizeof orig);
 start();assert(k(0x0b,1,0)&&k(0x0b,0,0));step();assert(lib.job==LJ_REPLACE);
 event(OP1_EV_DISK,1);run();assert(!active_files&&!edit_phase&&previous==tape_writes);
 int fd=op1_file_open("2.raw",1);assert(write(fd,orig,40000)==40000);op1_file_close(fd);
 assert(open_file(LIB_DIR "/2.raw",20000));run();te.s0=100;te.s1=10100;
 assert(k(10,1,0));host_cycles+=800000000u;run();assert(k(10,0,0));
 assert(edit_phase==2&&ce_verify("2.raw",20000,ce_hash(0,orig,20000)));
 assert(ce_verify("3.raw",10000,ce_hash(0,orig+100,10000)));assert(!op1_file_unlink("3.raw"));
 puts("PASS file edit saved separately, source intact");
 k(0x0b,1,0);k(KEY_SCISSORS,1,0);k(KEY_SCISSORS,0,0);k(0x0b,0,0);
 assert(!lib.cmd&&!edit_return&&edit_phase==2);
 rawfail=1;drop();assert(edit_phase&&ce_verify("2.raw",20000,ce_hash(0,orig,20000)));
 drop();assert(!edit_phase);fd=op1_file_open("2.raw",0);assert(op1_file_seek(fd,0,2)==20000&&op1_file_seek(fd,0,0)==0);assert(ce_read(fd,audio,10000)&&!memcmp(audio,orig+100,20000));op1_file_close(fd);
 assert(open_file(LIB_DIR "/2.raw",10000));run();lt.reverse=1;
 green(1);assert(!ce_name.active);
 assert(ce_verify("2.raw",10000,ce_hash(0,orig+100,10000)));
 edit_back();run();
 start();te.s0=1000;te.s1=15600;lt.rate=lt.rawrate=32768;
 lt_trim(1,-96,0);assert(lt_out()==30000);drop();
 assert(rows[0].start==1100);
 assert(!edit_phase&&rows[0].stop==rows[1].start&&rows[1].start==30100);
 assert(!memcmp(audio+30100,orig+30100,10000*sizeof(int16_t)));
 puts("PASS Drop ends at next clip, all following samples unchanged");
 // Simulate free Tape on both sides. Move to the next clip then back.
 memset(audio,0,sizeof audio);rows[0].start=5000;rows[0].stop=25000;
 for(int i=5000;i<25000;i++)audio[i]=i;
 audio[30100]=42;memcpy(orig,audio,sizeof audio);
 lift_head=head=5100;tape_start();run();assert(edit_phase==2);
 k(0x3c,1,0);knob_open(1,65536,0);k(0x3c,0,0);
 assert(lt_in()==5100&&lt_length()==20000&&lt_out()==next_start);
 badset=1;drop();assert(edit_phase&&rows[0].start==5000&&rows[0].stop==25000);
 assert(!memcmp(audio,orig,sizeof orig));
 failwrite=2;drop();assert(edit_phase&&!memcmp(audio,orig,sizeof orig));
 drop();assert(!edit_phase&&rows[0].start==10100&&rows[0].stop==30100);
 for(int i=5000;i<10100;i++)assert(!audio[i]);
 assert(!memcmp(audio+10100,orig+5000,40000)&&audio[30100]==42);
 lift_head=head=10200;tape_start();run();assert(edit_phase==2);
 lt.magnetic=0;lt_move(-65536);lt_move(-65536);
 assert(lt_in()==-10100&&lt_length()==20000);
 audio[50]=17;int writes=tape_writes;drop();
 assert(edit_phase&&tape_writes==writes&&audio[50]==17);audio[50]=0;
 drop();assert(!edit_phase&&rows[0].start==0&&rows[0].stop==20000);
 assert(!memcmp(audio,orig+5000,40000)&&audio[30100]==42);
 for(int i=20000;i<30100;i++)assert(!audio[i]);
 assert(before_n==after_n);
 puts("PASS move both ways, exact adjacency, occupied margin, rollback and undo bounds");
 assert(!active_files&&!ce_writable("/yaffs2/user/audio/preset_drum/1.raw"));
 puts("PASS: clip bounds, neighbours, reverse, shorten, extend, Undo hooks, rollback, Save As, Library");
}
