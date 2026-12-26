/* HK 3.4 beta 27, velocity overlay. Keep the original keyvel identity and calibration. */
#include "../expression/ui.h"
typedef struct {int lo,hi,curve,target;} vcfg;
static vcfg vs[16];
#ifndef KV_BANK
#define KV_BANK (*(volatile int *)0x01DE4C40)
#define KV_DRUM_SLOT (*(volatile int *)0xFF8016D8)
#endif
static int vindex(void){
 return KV_BANK==1 ? 8+(KV_DRUM_SLOT&7) : (op1_current_slot() & 7);
}
static void vkey(char *k,int i){
 if(i>=8)k[3]='d';
 k[4]+=i&7;
}
static int acc4[4];
static int clipv(int n,int l,int h){return n<l?l:n>h?h:n;}
static void loadv(void){
 for(int i=0;i<16;i++){
  char k[]="vel30"; vkey(k,i);
  int v=op1_setting_get("keyvel",k,-1);
  vcfg c={v&127,(v>>7)&127,(v>>14)&3,(v>>16)&15};
  if(v<0||c.lo>c.hi||c.curve>2||c.target>8)c=(vcfg){0,127,0,0};
  if(i>=8&&c.target<5)c.target=0;
  vs[i]=c;
 }
}
static void savev(int i){
 char k[]="vel30"; vkey(k,i);vcfg v=vs[i];
 op1_setting_set_later("keyvel",k,v.lo|(v.hi<<7)|(v.curve<<14)|(v.target<<16));
 op1_screen_redraw();
}
static void vp_push(int n){
 if(n==-1){for(int j=0;j<4;j++)acc4[j]=0;return;}
 if(n!=3)return;
 int i=vindex(),t=vs[i].target;
 if(i>=8){
  vs[i].target=t?0:5;
  savev(i);return;
 }
 vs[i].target=t==0?1:t<=4?t+4:0;
 savev(i);
}
static void vp_turn(int k,int d){
 if((unsigned)k>3)return;
 int i=vindex();vcfg *v=&vs[i];
 acc4[k]+=d;int st=acc4[k]/1024;acc4[k]%=1024;if(!st)return;
 if(k==1)v->lo=clipv(v->lo+st,0,v->hi);
 if(k==2)v->hi=clipv(v->hi+st,v->lo,127);
 if(k==0)v->curve=clipv(v->curve+st,0,2);
 if(k==3&&i>=8){
  int idx=clipv((v->target?v->target-4:0)+st,0,4);
  v->target=idx?idx+4:0;savev(i);return;
 }
 if(k==3)v->target=clipv(v->target+st,0,8);
 savev(i);
}
static int mapped(int v,vcfg cfg){
 int floor=cfg.lo<1?1:cfg.lo;
 if(floor>=127)return 127;
 return clipv(floor+((v-floor)*(cfg.hi-floor)+(127-floor)/2)/(127-floor),1,127);
}
static void vp_draw(void *scr,int dt){
 (void)scr;(void)dt;
 void *r=op1_raster();if(!r)return;
 static const char *const curves[]={"OFF","SOFT","HARD"};
 vcfg v=vs[vindex()];char s[5];int off=!v.curve;
 line4(r,0,"CURVE",curves[v.curve],0);
 line4(r,1,"MINIMUM",digits3(s,v.lo),off);
 line4(r,2,"MAXIMUM",digits3(s,v.hi),off);
 if(!v.target){line4(r,3,"TARGET","AMP",off);return;}
 line4(r,3,"TARGET","",off);
 // OP-1 wave and fx. A filled disc indicates the target encoder.
 static const int8_t wave[]={0,1,1,3,3,3,4,1,4,-3,5,-5,7,-5,8,-3,8,3,9,5,11,5,12,3,12,-3,13,-5,15,-5,16,-3,16,3,17,5,19,5,20,3,20,-1,21,-3,23,-3,24,-1};
 static const int8_t fx[]={3,6,3,-4,3,-4,5,-6,5,-6,9,-6,0,-1,7,-1,10,-3,18,6,10,6,18,-3};
 const int8_t *pts=v.target<=4?wave:fx;
 const uint8_t *ink=off?kb_grey:kb_blue;
 int n=v.target<=4?sizeof(wave):sizeof(fx),k=(v.target-1)&3;
 for(int j=0;j+3<n;j+=v.target<=4?2:4){
   op1_pt a={(206+pts[j])*1024,(120+pts[j+1])*1024},b={(206+pts[j+2])*1024,(120+pts[j+3])*1024};
   op1_raster_line(r,&a,&b,1550,ink);
 }
 aa_ring(r,242<<10,120<<10,0x480,0,off?kb_lane_d[k]:kb_lane[k],kb_black);
}
