/* Compact 5x7 capitals. Design coordinates are 320 x 160, scaled at the panel edges. */
static const uint8_t glyph[][5]={
 {62,65,65,65,62},{0,66,127,64,0},{98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},
 {39,69,69,69,57},{62,73,73,73,48},{1,113,9,5,3},{54,73,73,73,54},{6,73,73,73,62},
 {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},{127,73,73,73,65},
 {127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},{0,65,127,65,0},{32,64,65,63,1},
 {127,8,20,34,65},{127,64,64,64,64},{127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},
 {127,9,9,9,6},{62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
 {63,64,64,64,63},{31,32,64,32,31},{63,64,56,64,63},{99,20,8,20,99},{3,4,120,4,3},
 {97,81,73,69,67},{20,127,20,127,20},{8,8,8,8,8},{8,8,42,28,8},{8,8,62,8,8}
};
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
static void label(int x,int y,const char*s,int size,int colour){
    for(;*s;s++,x+=6*size){
        int c=*s,g=c>='0'&&c<='9'?c-'0':c>='A'&&c<='Z'?10+c-'A':c=='#'?36:c=='-'?37:c=='>'?38:c=='+'?39:-1;
        if(g<0)continue;
        for(int i=0;i<5;i++)for(int j=0;j<7;j++)if(glyph[g][i]&(1<<j))
            box(x+i*size,y+j*size,size,size,colour);
    }
}
static void number(int x,int y,int v,int col){
    char buf[7];int i=6;buf[i]=0;
    do{buf[--i]='0'+v%10;v/=10;}while(v&&i);
    label(x-6*(6-i),y,buf+i,1,col);
}
static void shape(int x,int y,int w,int h,int b,int col){
    box(x+2,y,w-4,b,col);box(x+2,y+h-b,w-4,b,col);
    box(x,y+2,b,h-4,col);box(x+w-b,y+2,b,h-4,col);
    for(int i=0;i<2;i++)for(int j=0;j<2;j++)box(x+(i?w-3:1),y+(j?h-3:1),2,2,col);
}
static void button(int i,int x,int y,int w,int h){
    int c=codes[i],on=selected(c);
    shape(x,y,w,h,on?2:1,on?GREEN:GREY);
    if(i==cursor){
        shape(x,y,w,h,2,WHITE);
        box(x+w/2-2,y+h/2-2,4,4,BLUE_C);
    }else if(on)box(x+w/2-1,y+h/2-1,2,2,GREEN);
}
static void draw_map(void){
    int c=codes[cursor];
    label(8,4,"CUSTOM",2,BLUE_C);
    label(102,4,names[cursor],2,WHITE);
    label(274,4,selected(c)?"ON":"OFF",2,selected(c)?GREEN:WHITE);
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
    if(!enabled||scope!=CUSTOM)label(68,32,enabled?"INACTIVE":"GUARD OFF",1,AMBER);
    else label(68,32,"ACTIVE",1,GREEN);
    label(8,132,"BLUE MOVE",1,BLUE_C);label(100,132,"GREEN SET",1,GREEN);
    label(8,146,"WHITE > TEST",1,WHITE);label(224,146,"ORANGE EXIT",1,AMBER);
}
static void draw_test(void){
    unsigned count=total;
    label(8,5,"RAW KEYS",2,WHITE);
    label(219,10,"EVENTS",1,GREY);number(311,10,(int)(count%100000),BLUE_C);
    label(8,28,"KEY",1,GREY);label(122,28,"EDGE",1,GREY);label(222,28,"INTERVAL",1,GREY);
    if(!count)label(8,51,"PRESS ANY KEY",2,BLUE_C);
    for(unsigned i=0;i<4&&i<count;i++){
        unsigned r=(count-i-1)%4;
        int y=44+21*i,ms=history[r].ms,p=history[r].press;
        label(8,y,names[index_for(history[r].code)],2,i?GREY:WHITE);
        label(122,y,p?"DOWN":"UP",2,p?GREEN:AMBER);
        if(ms<0)label(262,y+4,"-",1,WHITE);
        else{
            label(199,y+4,p?"GAP":"HELD",1,GREY);
            number(282,y+4,ms,WHITE);label(282,y+4,ms>=10000?"+MS":" MS",1,WHITE);
        }
    }
    label(8,132,"RAW INPUT ONLY",1,BLUE_C);
    label(8,146,"WHITE - MAP",1,WHITE);label(224,146,"ORANGE EXIT",1,AMBER);
}
static void tg_draw(void *r,int32_t screen){
    (void)screen;
    int p=page;if(!p)return;
    int rows=op1_panel_rows(r);
    op1_screen_hash(0,revision*97u+cursor*13u+p+total*211u+enabled*2000u+scope*4000u);
    if(!op1_raster_live(r))return;
    if(scale_x[320]!=rows)for(int i=0;i<=320;i++)scale_x[i]=(i*rows+160)/320;
    fb=*(uint16_t**)r;
    box(0,0,320,160,INK);
    if(p==MAP)draw_map();else draw_test();
}
