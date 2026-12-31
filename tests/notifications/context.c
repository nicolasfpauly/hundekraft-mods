#include <stdint.h>
#include <assert.h>
#include <stdio.h>
#define OP1_FEATURE_H
typedef struct {int x,y;} op1_pt;
static uint32_t now;
static int rings;
static int green,red,strokes,wordEnd,badgeStart,badgeEnd,clockStart;
#define NFP_NOW() now
int op1_save_clock(int*a,int*b){assert(0);}
void op1_save_clock_show(int a,int b,int c){assert(0);}
void op1_save_clock_word(const char*a){assert(0);}
void op1_screen_redraw(void){}
void op1_screen_hash(int a,uint32_t b){}
int op1_dev_scale(void){return 1024;}
void op1_raster_line(void*r,op1_pt*a,op1_pt*b,int width,const uint8_t*c){
 assert(a->x>0&&a->x<320*1024&&b->x>0&&b->x<320*1024);
 assert(a->y>0&&a->y<160*1024&&b->y>0&&b->y<160*1024);
 if(c[0]==105 && width==1536*28/15)rings++;

 int lo=a->x<b->x?a->x:b->x,hi=a->x>b->x?a->x:b->x;
 if(c[0]==215){assert(a->y>=73094&&b->y>=73094);if(hi>wordEnd)wordEnd=hi;}
 else if(c[0]==105){if(lo<badgeStart)badgeStart=lo;if(hi>badgeEnd)badgeEnd=hi;}
 else if(c[0]==255||(c[1]==237&&c[2]==145)){if(lo<clockStart)clockStart=lo;}
 green+=(c[1]==237&&c[2]==145);red+=c[0]==255;strokes++;
}
#include "../../src/shared/notification_status.h"
static void draw(void){green=red=strokes=0;nf_overlay(&now);}
int main(void){
 for(unsigned ms=0;ms<=3000;ms++){
  nf_count(ms);draw();
  if(ms<400||ms==3000)assert(!strokes);
  else {assert(red&&!green);assert((((nf_counter>>8)&255))==1+(ms<2000?NF_SAVING:NF_RENAMING));}
 }
 unsigned rows[]={NF_CANCELLED,NF_SAVED,NF_RENAMED};
 for(int i=0;i<3;i++){
  now=0xffff0000;nf_post(rows[i]);now+=192*400000;draw();assert(strokes>20&&!red&&!!green==(i!=0));
  now+=408*400000;nf_expire();draw();assert(!strokes&&!nf_pending);
 }
 for(unsigned k=0;k<=NI_LIBRARY;k++){
    nf_select(k);nf_meter(NF_DELETING,64);draw();
    assert(red&&!green&&(nf_counter>>16)==k);
    nf_post(NF_DELETING);nf_select((k+1)%7);now+=192*400000;draw();
    assert(!red&&green&&((nf_pending>>28)&7)==k);
    for(unsigned row=0;row<NF_COUNT;row++)nf_draw_kind(&now,row,200,k);
 }
 for(int k=NI_FX;k<=NI_SEQD;k++){
   for(int row=0;row<NF_FULL;row++){
     rings=wordEnd=badgeEnd=0;badgeStart=clockStart=320*1024;
     nf_draw_kind(&now,row,195,k);
     assert(rings==(k>=NI_SEQ?64:0));
     assert(wordEnd && wordEnd<badgeStart && badgeStart<badgeEnd && badgeEnd<clockStart);
     assert((clockStart<320*1024)==(row!=NF_CANCELLED));
   }
 }
 puts("PASS word, stock glyph, countdown/tick on all FX, LFO, SEQ rows");
 puts("PASS 3001 hold positions, cancellation, both ticks, expiry and cycle wrap");
}
