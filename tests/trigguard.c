#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "plugins/trigguard/trigguard.c"
op1_key_filter_t op1_key_filter;
static int knobs=1,kms=15;
static int on=1,rel=1,which=2,all=0,transport,queued,full,writes;
static int32_t db[2];
int32_t op1_setting_get(const char *f,const char *k,int32_t d){return writes?db[!strcmp(k,ids[1])]:d;}
void op1_setting_set_later(const char *f,const char *k,int32_t v){db[!strcmp(k,ids[1])]=v;writes++;}
int32_t op1_setting_value(const char *f,const char *k){
    assert(!strcmp(f,"trigguard"));
    if(!strcmp(k,"knobs"))return knobs;
    if(!strcmp(k,"kms"))return kms;
    if(!strcmp(k,"on"))return on;
    if(!strcmp(k,"scope"))return which;
    if(!strcmp(k,"release"))return rel;
    if(!strcmp(k,"windows"))return all;
    if(!strcmp(k,"buttons"))return 30;
    assert(!strcmp(k,"ms"));return 50;
}
int op1_tape_transport(void){return transport;}
int op1_key_push(int c,int d){assert(c==TG_TOKEN_CODE&&d==TG_TOKEN);return queued=!full;}
static int presses[64],ups[64],sent,shift;
static void receive(int c,int v){
    op1_input e={.type=OP1_IN_KEY,.code=c,.pressed=v,.mode=12,.shift=shift};
    if(c==SHIFT)shift=v;
    if(tg_input(&e))return;
    if(v)presses[c]++;else ups[c]++;
    sent++;
}
static void key(int c,int p){op1_key_filter.fn(c,p,0,receive);}
static void tap(int c){key(c,1);key(c,0);}
static void advance(int ms){
    tg_host_cycles+=(uint64_t)ms*CYC_MS;
    tg_event(OP1_EV_SERVICE,0);
    if(queued){queued=0;tg_key(63,TG_TOKEN,1,receive);}
}
static void turn(int i,int d){
    op1_input e={.type=OP1_IN_KNOB,.code=i,.delta=d*1024,.mode=12};
    assert(tg_input(&e));
}
static void enter(void){
    key(SHIFT,1);tap(BLUE);key(SHIFT,0);advance(110);
    assert(page==MAP&&!shift);
}
static FILE *labels;
static void host_label(int id,int x,int y,int size,int right,const uint8_t *rgb,const char *s){
    assert(id>=0&&id<35&&*s&&strlen(s)<20&&y+size<=160);
    fprintf(labels,"%d %d %d %d #%02x%02x%02x %s\n",x,y,size,right,rgb[0],rgb[1],rgb[2],s);
}
static uint16_t pixels[400*256];
static void screen(int w,const char *stem){
    host_screen_scale=w==320?1024:w==376?1203:1280;
    struct {uint16_t *buf;uint32_t stride,rows;} r={pixels,512,400};
    memset(pixels,0x33,sizeof pixels);
    char logname[40];snprintf(logname,sizeof logname,"%s-%d.labels",stem,w);
    labels=fopen(logname,"w");assert(labels);tg_draw(&r,0);fclose(labels);
    assert(scale_x[320]==w);
    char path[40];snprintf(path,sizeof path,"%s-%d.ppm",stem,w);
    FILE *out=fopen(path,"wb");assert(out);fprintf(out,"P6\n%d %d\n255\n",w,w/2);
    for(int y=0;y<w/2;y++)for(int x=0;x<w;x++){
        unsigned p=pixels[256*(w-1-x)+y];
        assert(p!=0x3333);
        fputc((p>>11)*255/31,out);fputc(((p>>5)&63)*255/63,out);fputc((p&31)*255/31,out);
    }
    for(int x=0;x<400;x++)for(int y=x<w?w/2:0;y<256;y++)assert(pixels[256*x+y]==0x3333);
    fclose(out);
}
int main(void){
    tg_event(OP1_EV_BOOT_DONE,0);
    for(int i=0;i<NKEYS;i++){
        int c=codes[i];assert(index_for(c)==i&&physical(c));
        assert(protect(c)==(note_idx[c]!=0||c==8||c==12||c>=BLUE));
    }
    /* Factory knob timing is independent of note guard, scope and release. */
    on=rel=0;read_settings();
    for(int c=BLUE;c<BLUE+4;c++){
        tap(c);advance(1);tap(c);advance(14);
        assert(presses[c]==1&&ups[c]==0);
        advance(1);assert(ups[c]==1);
    }
    kms=99;read_settings();assert(knob_ms==60);
    kms=0;read_settings();assert(knob_ms==1);
    kms=15;read_settings();tap(BLUE);knobs=0;read_settings();advance(0);
    assert(!pending&&ups[BLUE]==2);tap(BLUE);assert(ups[BLUE]==3);
    on=rel=1;which=ALL_KEYS;read_settings();assert(span(BLUE)==30*CYC_MS);
    knobs=1;which=CUSTOM;read_settings();assert(span(BLUE)==15*CYC_MS);
    change(BLUE,1);assert(!selected(BLUE));
    knobs=0;read_settings();change(BLUE,1);assert(selected(BLUE));
    knobs=1;read_settings();change(BLUE,0);assert(selected(BLUE));
    knobs=0;read_settings();change(BLUE,0);knobs=1;read_settings();
    tg_host_cycles=0xffffff00;
    for(int c=8;c<=12;c+=4){
        key(c,1);advance(60);key(c,0);advance(12);key(c,1);advance(4000);
        assert(presses[c]==1&&ups[c]==0);
        key(c,0);advance(29);assert(!ups[c]);full=1;advance(1);assert(!ups[c]);full=0;
        advance(1);assert(ups[c]==1);tap(c);advance(33);assert(presses[c]==2&&ups[c]==2);
    }
    tap(7);tap(7);assert(presses[7]==2&&ups[7]==2);
    tap(39);advance(40);tap(39);advance(50);assert(presses[39]==1&&ups[39]==1);
    int n=sent;tg_key(8,1,1,receive);tg_key(8,0,1,receive);tap(56);assert(sent==n+4);
    which=NOTES;read_settings();tap(8);tap(8);assert(presses[8]==5&&ups[8]==5);
    which=ALL_KEYS;read_settings();
    key(SHIFT,1);key(SHIFT,0);assert(shift);key(8,1);assert(!shift);key(8,0);advance(30);
    for(int i=0;i<NKEYS;i++){
        int c=codes[i],p=presses[c],u=ups[c];tap(c);advance(4);tap(c);advance(60);
        assert(presses[c]==p+1&&ups[c]==u+1);
    }
    rel=0;read_settings();n=sent;tap(8);advance(5);tap(8);tap(9);assert(sent==n+4);
    all=1;read_settings();advance(100);n=sent;tap(39);tap(40);tap(12);assert(sent==n+4);
    rel=1;all=0;which=CUSTOM;read_settings();advance(100);
    tap(12);on=0;read_settings();advance(0);assert(!pending);on=1;read_settings();
    transport=1;key(SHIFT,1);tap(BLUE);key(SHIFT,0);assert(!page);transport=0;advance(16);
    enter();assert(selected(8)&&selected(12));
    screen(320,"map");screen(376,"map");screen(400,"map");
    n=sent;tap(8);advance(9);tap(8);assert(!selected(8));
    advance(150);key(8,1);advance(500);key(8,0);advance(5);tap(8);assert(selected(8));
    turn(1,-1);assert(!selected(8));turn(1,1);assert(selected(8));turn(0,1);turn(1,1);assert(selected(9));
    advance(10);assert(writes);mask[0]=0;tg_event(OP1_EV_BOOT_DONE,0);assert(selected(8)&&selected(9));
    /* A MAP timestamp cannot suppress or time the first TEST event, or vice versa. */
    tap(12);assert(!selected(12));
    turn(2,1);assert(page==TEST);
    tap(12);assert(history[0].ms==-1);
    turn(2,-1);assert(page==MAP);
    tap(12);assert(selected(12));
    turn(2,1);assert(page==TEST);
    key(12,1);advance(83);key(12,0);advance(7);key(12,1);advance(412);key(12,0);
    assert(total==4&&history[0].ms==-1&&history[1].ms==83&&history[2].ms==7&&history[3].ms==412);
    screen(320,"test");screen(376,"test");screen(400,"test");
    for(int i=0;i<NKEYS;i++)tap(codes[i]);
    assert(total==4+NKEYS*2&&sent==n);
    key(12,1);turn(3,1);key(12,0);assert(!page&&sent==n);
    enter();tg_event(OP1_EV_DISK,1);assert(!page);
    puts("PASS independent knob guard, 58 keys, bounce, gaps, shift, clock wrap, busy queue, settings, raw panel, 3 screen sizes");
}
