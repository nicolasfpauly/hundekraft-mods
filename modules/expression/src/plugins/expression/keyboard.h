/* Figma 598:5883. Coordinates in quarter units, scaled once to Q6
   panel pixels. Inside strokes: 2 logical px for groups, 1.25 for free pads and cursor. */
typedef struct {uint16_t *pixels;uint32_t columns,stride,rows;} kg_panel;
static const uint8_t kg_ink[5][3]={{89,88,106},{77,158,255},{0,237,149},{236,236,236},{255,78,63}};
static int kg_abs(int a){return a<0?-a:a;}
static int kg_scale(int q,int w){return (q*w+10)/20;}
static int kg_edge(int x,int y,int radius){
 if(x<=0||y<=0){
  int a=radius+32-(x>y?x:y);
  return a<=0?0:a>=64?64:a;
 }
 int d=x*x+y*y,lo=radius-32,hi=radius+32;
 if(d<=lo*lo)return 64;
 if(d>=hi*hi)return 0;
 return (hi*hi-d)/(2*radius);
}
static void kg_rect(kg_panel *r,int width,int x,int y,int w,int h,int rad,int ink,int dim){
 int x0=kg_scale(x,width),y0=kg_scale(y,width);
 int x1=kg_scale(x+w,width),y1=kg_scale(y+h,width);
 int radius=kg_scale(rad,width),inner=radius-kg_scale(ink?8:5,width);
 const uint8_t *c=kg_ink[ink];
 for(int i=x0>>6;i<(x1+63)>>6;i++){
  int dx=(kg_abs(i*128+64-x0-x1)-(x1-x0))/2+radius;
  uint16_t *col=r->pixels+(width-1-i)*256;
  for(int j=y0>>6;j<(y1+63)>>6;j++){
   int dy=(kg_abs(j*128+64-y0-y1)-(y1-y0))/2+radius;
   int a=kg_edge(dx,dy,radius);
   a-=kg_edge(dx,dy,inner);
   if(a<=0)continue;
   if(dim)a=(a*3)>>3;
   col[j]=((c[0]*a>>9)<<11)|((c[1]*a>>8)<<5)|(c[2]*a>>9);
  }
 }
}
static void draw_keys(void *r,int width,int pad,const volatile uint8_t *groups,unsigned muted){
 kg_panel *b=(kg_panel*)r;
 if(!b||!b->pixels||b->stride!=512||(width!=320&&width!=376&&width!=400)||
    b->rows<(unsigned)width||b->columns<(unsigned)width/2)return;
 /* Each accidental sits halfway between its neighbouring natural keys. */
 static const int8_t offset[12]={0,1,2,3,4,5,6,8,9,10,11,12};
 for(int i=0;i<24;i++){
  int col=offset[i%12]+14*(i/12),black=col&1;
  int x=49+43*col,y=black?196:292,h=black?64:176;
  unsigned g=groups[i];if(g>4)g=0;
  kg_rect(b,width,x,y,64,h,32,g,muted&(1u<<g));
  if(i==pad)kg_rect(b,width,x-14,y-16,92,h+32,12,0,0);
 }
}
