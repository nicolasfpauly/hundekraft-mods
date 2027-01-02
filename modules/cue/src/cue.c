// cue.knl • nfp • GPL-3.0-or-later with the OP-1 firmware permission
#ifndef CUE_TEST
#include "../../op1_synth.h"
#include "../../op1_feature_tape.h"
#include "../../op1_feature_midi.h"
#endif
#include "badges.h"
#define END 0xf23fa0
#define MS(x) (400000u*(x))
enum {RECALL=1,SAVE,LOOP,CLEAR};
static const unsigned char keys[]={0x2d,0x2e,0x2f,0x10,0x11,0x12,0x13,0x14};
static const char *const claims[]={"key:tape:tape+s1","key:tape:tape+s2","key:tape:tape+s3","key:tape:tape+s4","key:tape:tape+s5","key:tape:tape+s6","key:tape:tape+s7","key:tape:tape+s8",0};
static volatile int overview,armed;
static uint32_t since;
static volatile uint32_t lane_revision;
static unsigned char lanes[4][320];
static int32_t cue[8],marks[32];
static int deck=-1,n,stale=1;
static volatile int tape,down=-1,held,swallow[64],pending;
static int slot,at,prev=-1;
static uint32_t start,last,checked;
static op1_tape_clip clips[512];
static int dist(int a,int b){return a>b?a-b:b-a;}
static int blocked(void){return op1_countin_pending()||op1_tape_transport()==OP1_TAPE_RECORDING||op1_tape_stefan()||op1_tape_view_open()||pu_mode;}
static void queue(int action,int i,int position){
 if(pending)return;
 slot=i;at=position;pending=action;
}
static int pressedAt;
static void release(int i,uint32_t now){
 if(i!=down||i<0)return;
 down=-1;
 if(held)return;
 if(now-start>=MS(600)){queue(SAVE,i,pressedAt);prev=-1;return;}
 int twice=prev==i&&now-last<MS(350);
 queue(twice?LOOP:RECALL,i,0);
 prev=twice?-1:i;last=now;
}
static int input(const op1_input *in){
 int c=in->code;
 if((in->type==OP1_IN_KNOB&&in->delta)||(in->type==OP1_IN_KEY&&in->pressed&&c!=4))armed=overview=0;
 if(c>=64)return 0;
 uint32_t now=op1_cycles();
 if(in->type==OP1_IN_KEY){
   if(!in->pressed&&swallow[c]){
    swallow[c]=0;
    int i=down; if(i>=0&&keys[i]==c)release(i,now);
    return 1;
   }
   if(c==4){
    if(!in->pressed){overview=armed=tape=0;release(down,now);}
    else {tape=in->mode==2&&!in->shift&&!op1_tape_view_open()&&!op1_tape_stefan();since=now;armed=tape;overview=0;}
    return 0;
   }
   if(c==0x26&&in->pressed){tape=0;down=-1;return 0;}
 }
 if(!tape||in->mode!=2||in->shift)return 0;
 if(in->type!=OP1_IN_KEY||!in->pressed)return 0;
 if(c==0x3e){swallow[c]=1;if(!blocked())queue(CLEAR,0,op1_tape_pos_get());return 1;}
 for(int i=0;i<8;i++)if(c==keys[i]){
   swallow[c]=1;
   if(down<0&&!blocked()){start=now;pressedAt=op1_tape_pos_get();held=0;down=i;}
   return 1;
 }
 return 0;
}
// Number assignments reference native marker positions, never sorted indices.
static void assign(int i,int pos){
 char key[]={'t','1'+deck,'c','1'+i,0};
 cue[i]=pos;op1_setting_set("cue",key,pos);
}
static void load(int id,int fresh){
 deck=-1;
 for(int i=0;i<8;i++){
  char key[]={'t','1'+id,'c','1'+i,0};
  cue[i]=op1_setting_get("cue",key,-1);
  if(fresh&&cue[i]!=-1){cue[i]=-1;op1_setting_set("cue",key,-1);}
 }
 overview=armed=0;
 deck=id;checked=op1_cycles()-MS(100);stale=1;prev=-1;
}
static int refresh(void){
 n=op1_tape_markers_get(marks,32);
 if(n<0||n>32)return 0;
 for(int i=0;i<8;i++)if(cue[i]>=0){
   int k=0;while(k<n&&marks[k]!=cue[i])k++;
   if(k==n)assign(i,-1);
 }
 return 1;
}
static void save(int i,int pos){
 if(pos<0||pos>END)return;
 int best=-1,d=2205;
 for(int k=0;k<n;k++)if(dist(marks[k],pos)<d){best=k;d=dist(marks[k],pos);}
 if(best>=0)pos=marks[best];
 else{
  if(n==32){return;}
  int k=n;while(k&&marks[k-1]>pos){marks[k]=marks[k-1];k--;}
  marks[k]=pos;
  if(op1_tape_markers_set(marks,n+1)){return;}
  n++;
 }
 for(int j=0;j<8;j++)if(j!=i&&cue[j]==pos)assign(j,-1);
 assign(i,pos);op1_screen_redraw();
}
static void action(int how,int i,int pos){
 if(how==SAVE){save(i,pos);return;}
 if(how==CLEAR){
  int best=-1,d=3*1024*44100/op1_tape_zoom_q10()+1;
  for(int j=0;j<8;j++)if(cue[j]>=0&&dist(cue[j],pos)<d){best=j;d=dist(cue[j],pos);}
  if(best>=0){assign(best,-1);op1_screen_redraw();}
  return;
 }
 int a=cue[i];
 if(a<0){return;}
 if(how==RECALL){(void)op1_tape_pos_set(a);return;}
 int b=END+1;
 for(int j=0;j<8;j++)if(cue[j]>a&&cue[j]<b)b=cue[j];
 if(b>END){return;}
 (void)op1_tape_loop_set(1,a,b);
}
static int active_at(int head){
 int best=-1;
 for(int i=0;i<8;i++)if(cue[i]>=0&&cue[i]<=head&&(best<0||cue[i]>cue[best]))best=i;
 return best;
}
// Cache a timeline per track, keeping tape operations out of draw().
static int view_start,view_stop=END;
static int inside(int pos){return pos>=view_start&&pos<=view_stop;}
static int column(int pos){
 if(pos<=view_start)return 0;
 if(pos>=view_stop)return 319;
 // Half-width multiplication keeps a six-minute span within uint32_t.
 unsigned span=view_stop-view_start,p=(unsigned)(pos-view_start)*160u;
 return (p/span)*2+((p%span)*2>=span);
}
static int snapshot(void){
 // The four tracks share a 512-clip pool.
 int off[5]={0},first=END,last=0;
 for(int t=0;t<4;t++){
  int room=512-off[t],m=op1_tape_clips_get(t,clips+off[t],room);
  if(m<0||m>room)return 0;
  off[t+1]=off[t]+m;
  for(int j=off[t];j<off[t+1];j++){
   int a=clips[j].start,b=clips[j].stop;
   if(a<0||b>END||b<=a)continue;
   if(a<first)first=a;
   if(b>last)last=b;
  }
 }
 view_start=last>first?first:0;
 view_stop=last>first?last:END;
 for(int t=0;t<4;t++){
  for(int x=0;x<320;x++)lanes[t][x]=0;
  for(int j=off[t];j<off[t+1];j++){
   int a=clips[j].start,b=clips[j].stop;
   if(a<0||b>END||b<=a)continue;
   int end=320-column(view_start+(view_stop-b));
   for(int x=column(a);x<end;x++)lanes[t][x]=1;
  }
 }
 return 1;
}
static void service(void){
 int id=op1_tape_current();
 if(id<0||id>3)return;
 if(deck!=id){armed=overview=pending=tape=0;down=-1;load(id,0);}
 if(blocked()){if(overview)op1_screen_redraw();armed=overview=pending=0;down=prev=-1;return;}
 uint32_t now=op1_cycles();
 if(prev>=0&&now-last>=MS(350))prev=-1;
 int active=down;
 if(active>=0&&!held&&now-start>=MS(600)){held=1;prev=-1;queue(SAVE,active,pressedAt);}
 int how=pending;
 if(armed&&tape&&now-since>=MS(1000)&&(!overview||stale)){
   overview=0;
   if(snapshot()){lane_revision++;stale=0;overview=armed&&tape;}
   else {armed=0;}
 }
 static int shown;
 if(shown!=overview){shown=overview;op1_screen_redraw();}
 if(!how&&now-checked<MS(100))return;
 checked=now;
 if(refresh()){if(how)action(how,slot,at);}

 if(how)pending=0;
}
static void event(int id,int32_t arg){
 if(id==OP1_EV_SERVICE)service();
 if(id==OP1_EV_TAPE_EDIT||id==OP1_EV_TAPE_DRAINED)stale=1;
 if(id==OP1_EV_MODE||id==OP1_EV_TAPE_SWITCH||id==OP1_EV_DISK){armed=overview=pending=tape=0;down=prev=-1;}
 if(id==OP1_EV_TAPE_SWITCH&&!(arg&65536))load((arg>>8)&3,(arg>>17)&1);
}
static int px(int pos,int head,int scale){
 return 160+(int)(((((int64_t)(pos-head)*scale)>>16)+645)>>10);
}
static void draw(void){
 // Punch locks gestures via blocked(), but its markers still need their numbers.
 if(deck<0||op1_tape_stefan()||op1_tape_view_open())return;
 const uint32_t *r=op1_raster();
 if(!r||!r[0]||r[2]!=512)return;
 int w=op1_panel_rows(r);
 if((w!=320&&w!=376&&w!=400)||r[3]<(unsigned)w||r[1]<(unsigned)(w*127/320))return;
 int head=op1_tape_pos_get(),k=(int)(((int64_t)op1_tape_zoom_q10()<<16)/44100);
 int active=active_at(head),wide=overview&&!pu_mode;
 // Direct pixels must contribute to HK frame detection, including record-only frames.
 uint32_t sig=0x43554500u+(unsigned)(active+1);
 if(wide)sig^=0x80000000u+lane_revision*321u+(inside(head)?column(head):320);
 for(int i=0;i<8;i++){
    int pos=cue[i];
    int x=(pos<0||(wide&&!inside(pos)))?-1:wide?column(pos):px(pos,head,k);
    sig=sig*16777619u^(unsigned)(x<0||x>319?320:x);
 }
 op1_screen_hash(0,sig);
 if(!op1_raster_live(r))return;
#ifdef CUE_TEST
 uint16_t *fb=frame;
#else
 uint16_t *fb=(uint16_t *)(uintptr_t)r[0];
#endif
 int used[8],count=0;
 if(wide){
   int bottom=157*w/320;
   if(r[1]<(unsigned)bottom)bottom=(int)r[1];
   int compact=bottom<152*w/320;
   int cursor=inside(head)?column(head):-1;
   for(int x=0;x<w;x++){
     int col=x*320/w;
     uint16_t *line=fb+(w-1-x)*256;
     for(int y=111*w/320;y<bottom;y++){
       int row=y*320/w,dy=row-(compact?128:130),stride=compact?4:5;
       int ink=0;
       if(dy>=0&&dy<4*stride&&dy%stride<2)ink=lanes[dy/stride][col]?0xf9ab:0x2104;
       if(row>=152&&row<=155&&col%53==0)ink=0x8410;
       if(col==cursor&&row>=127&&row<=151)ink=0xffff;
       line[y]=ink;
     }
   }
 }
 // Active cue gets first choice of label space at normal zoom.
 int order[8],num=0;
 for(int i=0;i<8;i++)if(cue[i]>=0&&(!wide||inside(cue[i]))){
    int j=num++;
    while(j&&(wide?cue[order[j-1]]>cue[i]:i==active)){order[j]=order[j-1];j--;}
    order[j]=i;
 }
 for(int z=0;z<num;z++){
  int i=order[z],pos=cue[i],x=wide?column(pos):px(pos,head,k);
  if(!wide&&(x<3||x>317))continue;
  int left=x<=301?x+7:x-18,ok=1;
  if(wide){
    int min=count?used[count-1]+14:0,max=308-14*(num-z-1);
    left=x-6;if(left<min)left=min;if(left>max)left=max;
    int u=x*w/320;
    for(int y=126*w/320;y<130*w/320&&(unsigned)y<r[1];y++)fb[(w-1-u)*256+y]=i==active?0xffff:0x738e;
  }else for(int j=0;j<count;j++)if(dist(left,used[j])<13)ok=0;
  if(!ok)continue;
  used[count++]=left;
  int x0=left*w/320,y0=(wide?113:115)*w/320,size=12*w/320;
  for(int u=0;u<size;u++)for(int v=0;v<size;v++){
   int l=badges[i][(v*12/size)*12+u*12/size];
   if(i!=active)l=(l*45+50)/100;
   fb[(w-1-x0-u)*256+y0+v]=(uint16_t)(((l>>3)<<11)|((l>>2)<<5)|(l>>3));
  }
 }
}
#ifndef CUE_TEST
static const struct op1_tape_hooks hooks={.draw=draw};
const op1_feature_t FEATURE_cue={.api=OP1_FEATURE_API,.priority=610,.name="cue",.input=input,.tape=&hooks,.event=event,.claims=claims};
#endif
