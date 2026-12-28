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
const kn_fat_dev_t kn_img_dev={0};
int32_t op1_tape_bpm10(void){return 1200;}
static int longclip,failread,noheap;
static int transport, selected_track=2, active_files, pos, copies, mask, close_calls, last, removed;
static int tape_id=1, use_clip, name_auto, saved, file3, writing, filefail, names, tape_reads, tape_writes;
static int32_t head, read_start, read_len;
static int16_t saved_audio[70000];
static char name2[15]="beat",name3[15];
static void (*name_done)(const char*,int);
static int special;static int16_t external[128];static int16_t clip[128], clipboard[128],work_audio[128];
static int fpos[5],flen[5],fopen_mock[5],clock_count=-1;
static int owns,style=1,positive,done_tick;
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
static int mock_open_dir(const char*p){return 0;}
static const char *mock_next(int*t,int*z){return 0;}
static void mock_close_dir(void){}
int32_t op1_setting_value(const char*f,const char*k){return 0;}
int32_t op1_setting_get(const char*f,const char*k,int32_t d){return d;}
void op1_setting_set(const char*f,const char*k,int32_t v){}
int op1_setting_get_str(const char*f,const char*k,char*out,int n){return 0;}
void op1_setting_set_str(const char*f,const char*k,const char*v){saved++;}
static int toasts;
void op1_toast(const char*s){toasts++;printf("%s\n",s);}
void op1_toast_kind(int k,const char*s){}
int op1_tape_markers_get(int32_t *a,int n){assert(n>=2);a[0]=10100;a[1]=25000;return 2;}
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
static void start(void){lift_head=head=150;lift_track=2;lift_bank=1;tape_start();run();assert(edit_phase==2&&!te_busy());}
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
 k(0x0b,1,0);k(KEY_SCISSORS,1,0);k(KEY_SCISSORS,0,0);k(0x0b,0,0);
 assert(!lib.cmd&&!edit_return&&edit_phase==2);
 rawfail=1;drop();assert(edit_phase&&ce_verify("2.raw",20000,ce_hash(0,orig,20000)));
 drop();assert(!edit_phase);fd=op1_file_open("2.raw",0);assert(op1_file_seek(fd,0,2)==20000&&op1_file_seek(fd,0,0)==0);assert(ce_read(fd,audio,10000)&&!memcmp(audio,orig+100,20000));op1_file_close(fd);
 assert(open_file(LIB_DIR "/2.raw",10000));run();lt.reverse=1;
 green(1);assert(!ce_name.active);
 assert(ce_verify("2.raw",10000,ce_hash(0,orig+100,10000)));
 edit_back();run();
 start();te.s0=1000;te.s1=16100;lt.rate=lt.rawrate=32768;
 lt_trim(1,-96,0);assert(lt_length()==30000);drop();
 assert(!edit_phase&&rows[0].stop==rows[1].start&&rows[1].start==30100);
 assert(!memcmp(audio+30100,orig+30100,10000*sizeof(int16_t)));
 puts("PASS Drop ends at next clip, all following samples unchanged");
 assert(!active_files&&!ce_writable("/yaffs2/user/audio/preset_drum/1.raw"));
 puts("PASS: clip bounds, neighbours, reverse, shorten, extend, Undo hooks, rollback, Save As, Library");
}
