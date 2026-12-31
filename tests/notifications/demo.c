#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define NF_TEST
#define OP1_FEATURE_H
#define OP1_TEXT_SIZE 164
typedef struct { int x,y; } op1_pt;
int op1_save_clock(int*,int*);void op1_save_clock_word(const char*);void op1_save_clock_show(int,int,int);
static int sc,n,active[4],nodes;
static unsigned ticks;
#define op1_dev_scale() sc
#define op1_cycles() ticks
#define op1_find_node(s,id) _Static_assert(0,"no lookup")
#define op1_text_ctor_a(...) ((void)0)
#define op1_text_set(...) ((void)0)
#define op1_text_draw(...) ((void)0)
#define op1_screen_hash(...) ((void)0)
#define op1_screen_draw(...) ((void)0)
#define op1_raster() active
#define op1_node_set_visible(g,v) (*(int*)(g)=(v))
static void op1_raster_line(void*r,op1_pt*a,op1_pt*b,int w,const uint8_t *c){
 assert(a->x>0&&b->x>0&&a->x<320*1024&&b->x<320*1024);
 assert(a->y>0&&b->y>0&&a->y<160*1024&&b->y<160*1024);
 assert(w==sc*34||w==(sc+sc/2)*28/15||w==sc*3/2||w==(sc+sc/2)*3/4);n++;
}
#include "../../src/plugins/notifications/notifications.c"
static void step(unsigned delta){ticks+=delta*400000u;n=0;update(active,0);}
int main(void){
 init(active);ticks=0xf0000000;
 for(int j=0;j<3;j++){
 sc=j==0?1024:j==1?1203:1280;push(-1);step(0);
 for(int t=0;t<2500*NF_COUNT;t+=5){
 unsigned k=t/2500;assert(row==k&&ms==t%2500);
 assert(!nodes);
 assert((n>0)==(ms<2200));step(5);}
 assert(!row);turn(0,-1);step(0);assert(row==NF_COUNT-1&&!automatic);
 push(2);step(0);assert(reference&&n>100);push(2);step(0);
 turn(0,1);step(0);step(100);push(3);step(0);step(90);assert(ms==100);
 push(0);step(0);assert(!paused&&!ms);push(1);step(0);assert(automatic);
 }puts("OK: 16500 frames, 3 scales, rollover, controls");
}
