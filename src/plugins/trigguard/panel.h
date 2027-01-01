/* Stock R246 text over the 320 x 160 map. Each slot has fixed geometry and colour. */
#include "../../op1_synth.h"
static const char *const names[NKEYS]={
 "HELP","TEMPO","BLUE","GREEN","WHITE","ORANGE","MIC","COM",
 "SYNTH","DRUM","TAPE","MIXER","T1","T2","T3","T4","1","2","3","4","5","6","7","8","SEQ",
 "LIFT","DROP","SCISSORS","REC","PLAY","STOP","LEFT","RIGHT","SHIFT",
 "F3","F#3","G3","G#3","A3","A#3","B3","C4","C#4","D4","D#4","E4",
 "F4","F#4","G4","G#4","A4","A#4","B4","C5","C#5","D5","D#5","E5"
};
enum {INK=0,WHITE=0xffff,GREY=0x8412,BLUE_C=0x449f,GREEN=0x6f76,AMBER=0xfd66};
static int scale_x[321];
static uint16_t *fb;
static void box(int x,int y,int w,int h,unsigned col){
    if(x<0||x+w>320||y<0||y+h>160)return;
    int a=scale_x[y],b=scale_x[y+h];
    for(int j=scale_x[x];j<scale_x[x+w];j++){
        uint16_t *p=fb+((scale_x[320]-1-j)<<8);
        for(int k=a;k<b;k++)p[k]=(uint16_t)col;
    }
}
static const uint8_t white[]={255,255,255,255}, grey[]={153,149,171,255},
    blue[]={77,158,255,255}, green[]={91,242,182,255}, orange[]={255,179,36,255};
static void *renderer;
#ifndef OP1_HOST
static uint32_t objects[35][OP1_TEXT_SIZE/4];
static char shown[35][20];
#else
static void host_label(int,int,int,int,int,const uint8_t*,const char*);
#endif
static void label(int id,int x,int y,int size,int right,const uint8_t *colour,const char *s){
    char text[20];int i=0;
    while(s[i] && i<19){
        char c=s[i];text[i++]=c>='A'&&c<='Z'?c+32:c;
    }
    text[i]=0;
#ifdef OP1_HOST
    host_label(id,x,y,size,right,colour,text);
#else
    static const int32_t identity[9]={1024,0,0,0,1024,0,0,0,1024};
    if(!shown[id][0])op1_text_ctor_a(objects[id],OP1_Q10(x),y,size,colour,right?2:0);
    i=0;while(text[i] && shown[id][i]==text[i])i++;
    if(text[i]!=shown[id][i]){
        op1_text_set(objects[id],text);
        do{shown[id][i]=text[i];}while(text[i++]);
    }
    op1_text_draw(objects[id],renderer,identity);
#endif
}
static void number(int id,int x,int y,int v,const uint8_t *col){
    char buf[7];int i=6;buf[i]=0;
    do{buf[--i]='0'+v%10;v/=10;}while(v&&i);
    label(id,x,y,12,1,col,buf+i);
}
static void shape(int x,int y,int w,int h,int b,int col){
    box(x+2,y,w-4,b,col);box(x+2,y+h-b,w-4,b,col);
    box(x,y+2,b,h-4,col);box(x+w-b,y+2,b,h-4,col);
    for(int i=0;i<2;i++)for(int j=0;j<2;j++)box(x+(i?w-3:1),y+(j?h-3:1),2,2,col);
}
static void button(int i,int x,int y,int w,int h){
    int c=codes[i],on=guarded_knob(c)||selected(c);
    shape(x,y,w,h,on?2:1,on?GREEN:GREY);
    if(i==cursor){
        shape(x,y,w,h,2,WHITE);
        box(x+w/2-2,y+h/2-2,4,4,BLUE_C);
    }else if(on)box(x+w/2-1,y+h/2-1,2,2,GREEN);
}
static void draw_map(void){
    int c=codes[cursor];
    label(0,8,3,15,0,blue,"custom");
    label(1,102,3,15,0,white,names[cursor]);
    if(guarded_knob(c))label(2,311,3,15,1,green,"knob");
    else if(selected(c))label(2,311,3,15,1,green,"on");
    else label(3,311,3,15,1,white,"off");
    button(0,43,23,14,12);button(1,43,38,14,12);
    for(int i=0;i<4;i++)button(i+2,153+i*36,29,17,17);
    button(6,295,23,14,12);button(7,295,38,14,12);
    for(int i=0;i<17;i++)button(8+i,8+18*i,54,15,15);
    for(int i=0;i<9;i++)button(25+i,8+i%3*18,74+i/3*17,15,14);
    int n=0;
    for(int i=0;i<24;i++){
        int black=(0x52a52au>>i)&1;
        if(black)button(34+i,54+n*18,74,14,16);
        else button(34+i,62+18*n++,94,15,28);
    }
    if(!enabled||scope!=CUSTOM)label(4,68,29,10,0,orange,enabled?"inactive":"guard off");
    else label(5,68,29,10,0,green,"active");
    label(6,8,128,11,0,blue,"blue move");
    label(7,104,128,11,0,green,"green set");
    label(8,8,144,11,0,white,"white test");
}
static void draw_test(void){
    unsigned count=total;
    label(9,8,3,15,0,white,"raw keys");
    label(10,207,6,11,0,grey,"events");number(11,311,5,count%100000,blue);
    label(12,8,25,11,0,grey,"key");
    label(13,117,25,11,0,grey,"edge");
    label(14,311,25,11,1,grey,"interval");
    if(!count)label(15,8,48,14,0,blue,"press any key");
    for(unsigned i=0;i<4&&i<count;i++){
        unsigned r=(count-i-1)%4;
        int id=16+4*i,y=42+21*i,ms=history[r].ms,p=history[r].press;
        label(id,8,y,14,0,i?grey:white,names[index_for(history[r].code)]);
        if(p)label(id+1,117,y,14,0,green,"down");
        else label(id+2,117,y,14,0,orange,"up");
        char interval[19];int j=18;interval[j]=0;
        if(ms<0)interval[--j]='-';
        else{
            interval[--j]='s';interval[--j]='m';interval[--j]=' ';
            if(ms>=10000)interval[--j]='+';
            do{interval[--j]='0'+ms%10;ms/=10;}while(ms);
            const char *prefix=p?"gap ":"held ";
            for(int k=p?4:5;k;k--)interval[--j]=prefix[k-1];
        }
        label(id+3,311,y+2,12,1,white,interval+j);
    }
    label(32,8,128,11,0,blue,"raw input only");
    label(33,8,144,11,0,white,"white map");
}
static void tg_draw(void *r,int32_t screen){
    (void)screen;
    int p=page;if(!p)return;
    int rows=op1_panel_rows(r);
    op1_screen_hash(0,revision*97u+cursor*13u+p+total*211u+enabled*2000u+scope*4000u+knob_guard*18000u);
    if(!op1_raster_live(r))return;
    if(scale_x[320]!=rows)for(int i=0;i<=320;i++)scale_x[i]=(i*rows+160)/320;
    fb=*(uint16_t**)r;
    box(0,0,320,160,INK);
    renderer=r;
    if(p==MAP)draw_map();else draw_test();
    label(34,311,144,11,1,orange,"orange exit");
}
