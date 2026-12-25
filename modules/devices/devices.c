/* Devices 0.1: HK 3.4 beta 25 USB HOST settings reader, no driver hooks. */
#ifndef DEVICES_TEST
#include "op1_feature.h"
#include "op1_synth.h"
#include "kennel/kn_setpage.h"
#define SF_SHARED
#include "screens/stroke_font.h"
#endif
#define MAX 8
#define POLL 172u
static char names[MAX][16], observed[16], pending[16];
static uint8_t mute, count, stable;
static volatile int current=-1, selected, disk, action;
static int topic=-1, row=-1;
static uint32_t last;
static int same(const char *a,const char *b){while(*a&&*a==*b){++a;++b;}return *a==*b;}
static int starts(const char *a,const char *b){while(*b&&*a==*b){++a;++b;}return !*b;}
static int contains(const char *a,const char *b){for(;*a;++a)if(starts(a,b))return 1;return 0;}
static void copy(char *d,const char *s){int i=0;for(;i<15&&s[i];i++)d[i]=s[i];for(;i<16;i++)d[i]=0;}
static void encode(char *dst,const char *src){const char *hex="0123456789ABCDEF";int j=0;for(;*src;src++){unsigned c=(uint8_t)*src;dst[j++]=hex[c>>4];dst[j++]=hex[c&15];}dst[j]=0;}
static int hexval(char c){return c>='0'&&c<='9'?c-'0':c>='A'&&c<='F'?c-'A'+10:-1;}
static int decode(char *dst,const char *src){int j=0;while(*src&&j<15){int a=hexval(*src++);if(!*src)return 0;int b=hexval(*src++);if(a<0||b<0||!(a|b))return 0;dst[j++]=(char)(a*16+b);}dst[j]=0;return j>0&&!*src;}
static void key(char *k,int i){k[0]='d';k[1]=(char)('0'+i);k[2]=0;}
static const char *family(const char *n){
 if(contains(n,"OP-1 FIELD")||contains(n,"OP-XY")||contains(n,"TX-6")||contains(n,"TP-7")||contains(n,"CM-15"))return "FIELD SERIES";
 if(starts(n,"EP-")||contains(n,"EP-133")||contains(n,"EP-1320")||contains(n,"EP-35"))return "EP SERIES";
 if(contains(n,"OP-1")||contains(n,"OP-Z"))return "OP SERIES";
 return "USB DEVICE";
}
/* The status is a display string, optionally followed by two spaces and host battery.
 * Negative states and storage free-space strings are not identities. */
static int parse(const char *s,char *out){
 int i=0;while(i<15&&s[i]&&!(s[i]==' '&&s[i+1]==' ')){out[i]=s[i];i++;}
 while(i>0&&out[i-1]==' ')i--;
 out[i]=0;
 static const char *const bad[]={"OFF","WAITING","COMPUTER","CONNECTING","NO 5 V","NO DEVICE","NOT MIDI","FAILED","5 V DROPPED","LOW BATTERY","READY","MOUNTING","NOT FAT32","DRIVE ERROR","DRIVE","?"};
 if(!i||contains(out," FREE"))return 0;
 for(unsigned j=0;j<sizeof(bad)/sizeof(bad[0]);j++)if(same(out,bad[j]))return 0;
 return 1;
}
static int locate(void){
 for(int t=0;t<kn_st_count();t++)if(same(kn_st_title(t),"USB HOST")){
  for(int i=0;i<kn_st_rows(t);i++){kn_sp_view v;if(kn_st_row(t,i,&v)&&v.label&&same(v.label,"STATUS")){topic=t;row=i;return 1;}}
 }return 0;
}
static void poll(void){
 char dev[16]={0};kn_sp_view v;
 if((topic<0&&!locate())||!kn_st_row(topic,row,&v)||!v.label||!same(v.label,"STATUS")){topic=-1;row=-1;return;}
 if(!parse(v.value,dev))dev[0]=0;
 if(!same(dev,pending)){copy(pending,dev);stable=1;return;}
 if(stable<2){stable++;return;}
 if(same(dev,observed))return;
 copy(observed,dev);current=-1;
 if(!dev[0])return;
 int j;for(j=0;j<count;j++)if(same(dev,names[j]))break;
 if(j==count && count<MAX){char k[3],val[31];key(k,j);copy(names[j],dev);encode(val,dev);op1_setting_set_str("devices",k,val);count++;}
 if(j<count){current=j;selected=j;}
 if(j>=MAX || !(mute&(1u<<j)))op1_toast_kind2(OP1_TOAST_INFO,family(dev),dev);
}
static void event(int id,int32_t arg){
 if(id==OP1_EV_BOOT_DONE){
  mute=(uint8_t)op1_setting_get("devices","mute",0);
  for(int j=0;j<MAX;j++){char k[3],val[31];key(k,j);if(op1_setting_get_str("devices",k,val,31)<=0||!decode(names[j],val))break;count++;}
 }else if(id==OP1_EV_DISK){disk=arg!=0;}
 else if(id==OP1_EV_SERVICE&&!disk){
  int a=action;if(a){action=0;int i=a&15;if(i<count){
   if(a&16){mute^=1u<<i;op1_setting_set("devices","mute",mute);}
   if((a&32)&&i==current){int val=op1_setting_value("usbhost","local");op1_setting_set("usbhost","local",!val);}
   if((a&64)&&i!=current){
    for(int j=i;j<count-1;j++){char k[3],val[31];copy(names[j],names[j+1]);key(k,j);encode(val,names[j]);op1_setting_set_str("devices",k,val);}
    count--;names[count][0]=0;char k[3];key(k,count);op1_setting_set_str("devices",k,"");
    unsigned lower=(1u<<i)-1;mute=(uint8_t)((mute&lower)|((mute>>1)&~lower));op1_setting_set("devices","mute",mute);
    if(current>i)current--;
    if(selected>=count)selected=count?count-1:0;
   }
  }}
  op1_audio_load_t t;op1_audio_load(&t);if(t.blocks-last>=POLL){last=t.blocks;poll();}
 }
}
#ifndef DEVICES_TEST
static const uint8_t white[]={240,240,240,255},grey[]={115,123,130,255},blue[]={66,174,255,255},green[]={85,235,177,255},dark[]={50,61,69,255};
static void txt(void*r,int x,int y,int s,const char*t,const uint8_t*c){sf_text(r,OP1_Q10(x),OP1_Q10(y),s,t,0x580,c);}
static void line(void*r,int x,int y,int x2,int y2,const uint8_t*c){sf_line(r,OP1_Q10(x),OP1_Q10(y),OP1_Q10(x2),OP1_Q10(y2),0x500,c);}
static void update(void*scr,int dt){
 op1_screen_draw(scr,dt);void*r=op1_raster();
 int n=count,sel=selected,cur=current;
 if(sel<0||sel>=n)sel=0;
 txt(r,10,8,1700,"DEVICES",white);
 txt(r,212,11,1024,observed[0]?"USB CONNECTED":"NO DEVICE",observed[0]?green:grey);
 line(r,10,25,310,25,dark);line(r,158,34,158,130,dark);
 if(!n){txt(r,10,44,1300,"CONNECT USB",grey);txt(r,10,60,1024,"HOST MODE ON",grey);}
 else{
  int start=sel>3?sel-3:0;
  for(int k=start;k<n&&k<start+5;k++){
   int y=36+(k-start)*19;const uint8_t*c=k==sel?blue:white;
   if(k==sel){line(r,10,y-2,10,y+10,blue);line(r,12,y-2,12,y+10,blue);}
   txt(r,18,y,1300,names[k],c);
   if(k==cur)txt(r,143,y+1,1024,"+",green);
  }
  const char*name=names[sel];
  txt(r,168,38,1350,family(name),white);
  txt(r,168,56,1100,name,sel==cur?green:grey);
  txt(r,168,76,1024,sel==cur?"CONNECTED":"REMEMBERED",sel==cur?green:grey);
  txt(r,168,99,1024,"POPUP",grey);txt(r,245,99,1024,(mute&(1u<<sel))?"OFF":"ON",blue);
  txt(r,168,115,1024,"OP-1 SOUND",grey);txt(r,259,115,1024,sel==cur?(op1_setting_value("usbhost","local")?"ON":"OFF"):"--",sel==cur?green:grey);
 }
 if(observed[0]&&cur<0){txt(r,10,126,1024,"MEMORY FULL",grey);}
 line(r,10,138,310,138,dark);
 txt(r,10,146,1024,"LIST",blue);txt(r,82,146,1024,"POPUP",green);txt(r,158,146,1024,"SOUND",white);txt(r,232,146,1024,"FORGET",grey);
}
static void turn(int knob,int delta){if(knob||!count||!delta)return;int v=selected+(delta>0?1:-1);if(v<0)v=0;if(v>=count)v=count-1;selected=v;}
static void push(int knob){if(knob==1&&count)action=16|selected;if(knob==2&&current==selected&&current>=0)action=32|selected;if(knob==3&&count&&selected!=current)action=64|selected;}
static void init(void *scr){(void)scr;}
static const op1_screen_t screen={init,update};
static const op1_page_t page={0,"usbout.svg",&screen,push,turn};
static const char *const claims[]={"view:devices",0};
const op1_feature_t FEATURE_devices={.api=OP1_FEATURE_API,.priority=1150,.name="devices",.event=event,.view=&page,.claims=claims};
#endif
