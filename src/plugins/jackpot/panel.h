#include "font.h"
static const int colors[]={0x58adff,0x53e397,0xf2f2f2,0xff604c};
static int scrw;
static uint16_t *fb;
static int px(int v){return (v*scrw+160)/320;}
static int rgb(int c,int a){
 int r=((c>>16)&255)*a>>8,g=((c>>8)&255)*a>>8,b=(c&255)*a>>8;
 return (r>>3<<11)|(g>>2<<5)|(b>>3);
}
static void plot(int x,int y,int color,int alpha){
 if((unsigned)x>=(unsigned)scrw||(unsigned)y>=(unsigned)(scrw/2))return;
 uint16_t*p=fb+(scrw-1-x)*256+y;
 int a=(alpha+8)>>4,b=16-a;
 *p=((((color&0xf81f)*a+(*p&0xf81f)*b)>>4)&0xf81f)|
    ((((color&0x7e0)*a+(*p&0x7e0)*b)>>4)&0x7e0);
}
static int glyph_id(int c){return (unsigned)c<91&&glyph[c].width?c:32;}
static void text_at(const char*s,int x,int y,int c){
 int len=0;int n=0;
 for(;n<4&&s[n];n++){
  int w=glyph[glyph_id(s[n])].width;
  if(len+w>78)break;
  len+=w;
 }
 int left=x-len/2+1,top=px(y)-11;
 for(;n>0;s++,n--){
  int id=glyph_id(*s),xx=px(left);
  for(int j=0;j<22;j++)for(int i=0;i<20;i++){
   int a=(glyph[id].alpha[j][i/2]>>((i&1)*4))&15;if(a)plot(xx+i,top+j,c,a*17);
  }
  left+=glyph[id].width;
 }
}
static void band(void){
 int r=px(15),cx=px(19),cy=px(80),c=rgb(0x232327,256);
 for(int i=px(4);i<scrw-px(4);i++){
  int dx=i<cx?cx-i:i>=scrw-cx?i-(scrw-cx-1):0;
  for(int j=-r;j<r;j++)if(dx*dx+j*j<=r*r)plot(i,cy+j,c,255);
 }
}
static void ring(int x,int y,int c){
 int r=px(9);
 for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){
  int d=i*i+j*j;
  int a=limit((r*r+4-d)*32,0,255),b=limit((d-(r-2)*(r-2)+4)*32,0,255);
  if(a&&b)plot(px(x)+i,px(y)+j,c,a<b?a:b);
 }
}
static const char*number(char*b,int v,int sign){
 char*t=b;if(v<0){*t++='-';v=-v;}else if(sign&&v)*t++='+';
 if(v>=100)*t++='1';
 if(v>=10)*t++='0'+v/10%10;
 *t++='0'+v%10;*t=0;return b;
}
/* Keep the centre clear, then attenuate towards black at the edges. */
static int brightness(int dist){
 int t=limit(dist-10,0,77);
 return (77-t)*(77-t)*256/5929;
}
static void paint(int pos,const int16_t*w,int shift,int mask,int age){
 int d=w[1],count=nparams(d,pos);
 /* Fixed reel centres for icons, Shift labels and all destinations. */
 static const int x[]={72,146,211,274};
 band();
 for(int i=0;i<4;i++){
  int offset=(mask&(1<<i))?travel(i,age,mask==15):0;
  int steps=offset/30,sub=offset%30;
  for(int j=-3;j<=3;j++){
   int y=80+((j*30-sub+120)*1084+500)/1000-130,dist=y>80?y-80:80-y;
   if(dist>=91)continue;
   int v=w[i]+j+steps;const char*s=0;char buf[8];int ink=i,dot=0;
   if(i==0){
    int k=wrap(v,NS);s=sources[k];if(k==CC&&shift&&j==0)s=number(buf,w[4],0);
   }else if(i==1){
    int k=w[1],off=j+steps;
    while(off){int dir=off>0?1:-1;k=nextdest(k,pos,dir);off-=dir;}
    s=k==INST&&pos?"DRUM":dests[k];
   }else if(i==2){
    if(count==1&&offset>0&&j!=0){ring(x[i],y,rgb(colors[wrap(v,4)],brightness(dist)));continue;}
    if(count==1&&j!=0)continue;
    int k=wrap(v,count);ink=k&3;
    if(d<=FX){dot=!shift;s=d==ENV?envnames[k]:knobs[k];}
    else if(d==STRIP)s=stripnames[k];
    else if(d==SEQ){s=op1_seq_mod_label(pos,k);if(!s)s="OFF";}
    else if(d==OUT){s=number(buf,k,0);ink=2;}
    else {s=d==PITCH?"SEMI":d==VOL?"GAIN":"SET";ink=2;}
   }else{
    if(!offset&&(v<0||v>20))continue;
    s=number(buf,(wrap(v,21)-10)*10,1);
   }
   int light=brightness(dist);
   int c=rgb(colors[ink],light);
   if(dot)ring(x[i],y,c);else text_at(s,x[i],y,c);
  }
 }
}
