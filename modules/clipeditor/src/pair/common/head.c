/* GPL-3.0-or-later with the OP-1 firmware permission. See LICENSE and NOTICE. */
/* Logical 320x160. cl_rect handles the physical panel and clipping. */
static const uint8_t rail[]={53,76,86,255},ghost[]={38,81,89,255};
// QATSI's 16 coverage levels, blended over the actual RGB565 underlay.
static int panel_pos(int x){return (x*cl_rows+160)/320;}
static void ink_at(int x,int y,const uint8_t*c,int a){
 if((unsigned)x>=(unsigned)cl_rows||(unsigned)y>=(unsigned)cl_cols||a<=0)return;
 uint16_t *d=cl_fb+(cl_rows-1-x)*256+y;
 int fg=cl_565(c),bg=*d;
 if(a>=15){*d=fg;return;}
 int b=16-a;
 *d=((((fg&0xf81f)*a+(bg&0xf81f)*b)>>4)&0xf81f)|
    ((((fg&0x7e0)*a+(bg&0x7e0)*b)>>4)&0x7e0);
}
static void stroke(void*r,int x,int y,int u,int v,const uint8_t*c){
 (void)r;
 x=panel_pos(x);u=panel_pos(u);y=panel_pos(y);v=panel_pos(v);
 int dx=u-x,dy=v-y,ax=lt_distance(dx),ay=lt_distance(dy);
 int flat=ax>=ay,n=flat?ax:ay;
 if(!n){ink_at(x,y,c,15);return;}
 int f=(flat?y:x)*256,inc=(flat?dy:dx)*256/n;
 for(int i=0;i<=n;i++,f+=inc){
  int a=flat?x+(dx<0?-i:i):y+(dy<0?-i:i);
  int b=f>>8,t=(f&255)>>4;
  for(int k=-1;k<=2;k++)ink_at(flat?a:b+k,flat?b+k:a,c,20-lt_distance(k*16-t));
 }
}
// Heights are in sixteenths of a native pixel. Only read resident audio.
// Outside the cache interpolate neighbouring peak centres for narrow bins.
static int wave_peak(int k){
 if(te_retiring||te_building||te.npk<1||!te.pk)return 0;
 k=clampi(k,0,te.npk-1);
 return te.pk[k];
}
static int wave_y(int lo,int hi,int *exact){
 if(hi<=lo||lo<0||hi>te.a1||te_retiring||te_building)return 0;
 int peak=0,pos=lo;
 if(te.rb&&te.job==TE_J_NONE&&hi-lo<=320){
  while(pos<hi){
   int base=pos&~(TE_STEP-1);
   const int16_t *data=rb_find(base);
   if(!data)break;
   int end=hi<base+TE_STEP?hi:base+TE_STEP;
   for(;pos<end;pos++){
    int v=data[pos-base];
    if(v>peak)peak=v;
   }
  }
 }
 *exact=pos==hi;
 if(pos!=hi){
  peak=0;
  if(te.npk>0&&hi-lo<TE_PK){
   int q=clampi((lo+hi)/2-TE_PK/2,0,te.a1-1),k=q/TE_PK,t=q%TE_PK;
   peak=(wave_peak(k)*(TE_PK-t)+wave_peak(k+1)*t)/TE_PK;
  }else for(int k=lo/TE_PK;k<te.npk&&k*TE_PK<hi;k++){
   int v=wave_peak(k);if(v>peak)peak=v;
  }
 }
 int centre=(lo+hi)/2;
 int gain=centre>=te.s0&&centre<te.s1?(lt_env(centre)*lt.level)>>15:32768;
 peak=(peak*gain)>>15;
 int height=clampi((peak*(79*16)+16384)>>15,0,79*16);
 int y=126*16-height;
 return (y*cl_rows+160)/320;
}
// Cache source-space heights, never playback position or ring-buffer slots.
static struct {
 unsigned session;
 int span,rows,len,a,b,fi,fo,level,job;
 int tag[512];
 uint16_t height[512];
} wc;
static void wave_prepare(int span){
 int shaped=lt.fi||lt.fo||lt.level!=32768;
 int a=shaped?te.s0:0,b=shaped?te.s1:0;
 if(wc.session==wave_session&&wc.span==span&&wc.rows==cl_rows&&wc.len==te.a1&&
    wc.a==a&&wc.b==b&&wc.fi==lt.fi&&wc.fo==lt.fo&&wc.level==lt.level&&wc.job==(int)te.job)return;
 wc.session=wave_session;wc.span=span;wc.rows=cl_rows;wc.len=te.a1;
 wc.a=a;wc.b=b;wc.fi=lt.fi;wc.fo=lt.fo;wc.level=lt.level;wc.job=te.job;
 for(int i=0;i<512;i++)wc.tag[i]=-1;
}
static int wave_cached(int key,int lo,int hi){
 int i=key&511;
 if(wc.tag[i]==key)return wc.height[i];
 int exact=0;
 int y=wave_y(lo,hi,&exact);
 // Retry narrow bins when the PCM page arrives. Keep resolved heights on scroll.
 if(!te_retiring&&!te_building&&te.job==TE_J_NONE&&
   hi<=te.pk_done&&(exact||hi-lo>320)){
  wc.height[i]=y;wc.tag[i]=key;
 }
 return y;
}
// A strip of sixteen physical columns is sufficient for a rounded 3px step.
// Max coverage at joins avoids bright beads where straight lines meet arcs.
static uint8_t snake_ink[16][64];
static void snake_dot(int x,int y){
 for(int u=(x-21)>>4;u<=(x+21)>>4;u++){
  int dx=u*16-x;
  for(int v=(y-21)>>4;v<=(y+21)>>4;v++){
   int dy=v*16-y,i=v-32;
   if((unsigned)i>=128)continue;
   // Linear radial coverage keeps half-pixel stems as thin as centred ones.
   int ax=lt_distance(dx),ay=lt_distance(dy);
   int a=19-((ax>ay?ax:ay)+(((ax<ay?ax:ay)*3+4)>>3));
   // Two four-bit coverage values per byte. Preserve the maximum at joins.
   uint8_t *v=&snake_ink[u&15][i>>1];
   int shift=(i&1)*4;
   if(a>((*v>>shift)&15))*v=(*v&~(15<<shift))|((a>15?15:a)<<shift);
  }
 }
}
static void snake_line(int x,int y,int u,int v){
 int dx=u-x,dy=v-y;
 int n=(lt_distance(dx)+lt_distance(dy)+7)>>3;
 int sx=dx<0?-8:dx?8:0,sy=dy<0?-8:dy?8:0;
 for(int i=0;i<n;i++)snake_dot(x+i*sx,y+i*sy);
 snake_dot(u,v);
}
static void snake_flush(int x,int a,int b){
 uint8_t *col=snake_ink[x&15];
 for(int i=0;i<64;i++)if(col[i]){
  unsigned v=col[i];col[i]=0;
  if(v&15)ink_at(x,2*i+32,x>=a&&x<=b?c_blue:ghost,v&15);
  if(v>>4)ink_at(x,2*i+33,x>=a&&x<=b?c_blue:ghost,v>>4);
 }
}
// Round the two corners of a single step. At 3 px spacing the
// neighbours meet in a semicircle only when both changes are tall.
static void wave_step(int x,int y,int v,int r){
 static const int16_t unit[]={0,50,98,142,181,213,237,251,256};
 int dir=v>y?1:-1;
 snake_line(x,y+dir*r,x,v-dir*r);
 for(int i=0;i<=8;i++){
  int dx=r-((r*unit[i]+128)>>8);
  int dy=dir*(r-((r*unit[8-i]+128)>>8));
  snake_dot(x-dx,y+dy);
  snake_dot(x+dx,v-dy);
 }
}
static void wave_draw(int first,int last,int mid,int span,int a,int b){
 if(te_retiring||te_building||te.a1<=0)return;
 wave_prepare(span);
 if(span<1||last<=first)return;
 // Keep every 3 px interval anchored to clip zero. Round only the translation.
 int shift=(int)(((int64_t)mid*290*cl_rows+(int64_t)span*160)/((int64_t)span*320))-cl_rows/2;
 int k0=shift>0?(int)(((int64_t)shift*320/cl_rows)/6)*2:0;
 if(k0>=2)k0-=2;
 int x0=(int)(((int64_t)k0*3*cl_rows+160)/320)-shift,x1=panel_pos(last),flush=x0-2;
 int start=panel_pos(clampi(a,0,320)),end=panel_pos(clampi(b,0,320));
 int old=0,from=0;
 for(int k=k0;;k++){
  int x=k*3;
  int at=(int)(((int64_t)x*cl_rows+10)/20)-shift*16;
  int lo=(int)((int64_t)x*span/290);
  if(lo>=te.a1){
   if(k>k0&&from<x1*16)snake_line(from,old,x1*16,old);
   break;
  }
  int hi=clampi((int)((int64_t)(x+3)*span/290),lo+1,te.a1);
  int y=wave_cached(k,lo,hi);
  if(k==k0){old=y;from=at;continue;}
  int r=lt_distance(old-y)/2;
  int limit=(3*cl_rows+20)/40;
  if(r>limit)r=limit;
  if(r>at-from)r=at-from;
  if(from<at-r)snake_line(from,old,at-r,old);
  if(old!=y)wave_step(at,old,y,r);
  from=at+r;old=y;
  while(flush<(at>>4)-2)snake_flush(flush++,start,end);
  if(at>(x1+5)*16)break;
 }
 while(flush<=x1+12)snake_flush(flush++,start,end);
}
static int lt_x(int pos,int mid,int span){return 160+(int)(((int64_t)(pos-mid)*290)/span);}
#include "assets/transport.h"
static void lt_transport(void){
 const uint8_t *const *set=cl_rows==320?panels320:cl_rows==376?panels376:panels400;
 const uint16_t *palette=cl_rows==320?palette320:cl_rows==376?palette376:palette400;
 for(int i=0;i<3;i++){
  if((i==1&&!lt.loop)||(i==2&&!lt.metro))continue;
  const uint8_t *p=set[i==2?2+((lt.clock/lt.beat)&1):i];
  // Vertical run: 5-bit count, 5-bit column delta and 6-bit row.
  // Delta 31 precedes an absolute little-endian column.
  int x=0;
  while(*p){
   int count=p[0]&31,dx=(p[0]>>5)|((p[1]>>6)<<3),y=p[1]&63;
   p+=2;
   if(dx==31){x=p[0]+(p[1]<<8);p+=2;}else x+=dx;
   if(x<cl_rows&&y+count<=cl_cols){
    uint16_t *dst=cl_fb+(cl_rows-1-x)*256+y;
    for(int k=0;k<count;k++)dst[k]=palette[p[k]];
   }
   p+=count;
  }
 }
}
// Positions refer to the upper-right corner of the waveform bed.
static void lt_measure_text(char *out,int samples,int bpm10,int bars){
 int unit=bars?105840000:44100;
 int64_t scaled=(int64_t)samples*(bars?bpm10:1);
 if(unit<=0){out[0]=0;return;}
 if(bars&&samples>0){
  int parts=(int)((scaled+unit/32)/(unit/16));
  int64_t delta=scaled-(int64_t)parts*(unit/16);
  if(parts&&delta>=-bpm10&&delta<=bpm10){
   if(parts==1){lib_cat(out,"1/16 bar");return;}
   if(parts==2){lib_cat(out,"1/8 bar");return;}
   if(parts==4){lib_cat(out,"1/4 bar");return;}
   if(parts==8){lib_cat(out,"1/2 bar");return;}
   if(parts==12){lib_cat(out,"3/4 bar");return;}
   if(parts%16==0){
    char *p=put_u(out,parts/16,1);
    lib_cat(p,parts==16?" bar":" bars");return;
   }
  }
 }
 int v=(int)((scaled*100+unit/2)/unit);
  char *p=put_u(out,v/100,1);*p++='.';p=put_u(p,v%100,2);
 lib_cat(p,bars?" bars":"s");
}
#include "stretch.h"
static void lt_badge(void){
 int x0=panel_pos(240),y0=panel_pos(48),w=panel_pos(299)-x0,h=panel_pos(64)-y0;
 const uint8_t *px=badge_px;
 for(int y=0;y<h;y++){
  int row=((2*y+1)*8/h)*59;
  for(int x=0;x<w;x++){
   int v=px[row+(2*x+1)*59/(2*w)];
   if(v)cl_fb[(cl_rows-1-x0-x)*256+y0+y]=badge_rgb[v];
  }
 }
}
#include "readout.h"
static void info_text(char *text){
 if(lt.info_kind){put_u(text,lt_distance(lt.info_kind==2?lt.semis:lt.curve),1);return;}
 if(!lt.stretch)lt_measure_text(text,lt_length(),lt.bpm10,0);
 else{
  int v=(lt.rate*100+32768)>>16;
  char *p=text;*p++='x';p=put_u(p,v/100,1);*p++='.';put_u(p,v%100,2);
 }
}
static void lt_readout(void *r){
 (void)r;
 if(lt.stretch)lt_badge();
 int alpha=info_alpha;
 if(!alpha)return;
 char text[20],label[20];info_text(text);put_s(label,text);
 int x=lt.stretch?219:276,n=0;
 while(label[n])x-=digits[digit_index(label[n++])].advance;
 if(lt.info_kind){
  int value=lt.info_kind==2?lt.semis:lt.curve;
  int cx=panel_pos(x-6),cy=panel_pos(55);
  for(int d=-3;d<=3;d++){
   if(value)ink_at(cx+d,cy,c_white,alpha);
   if(value>0&&d)ink_at(cx,cy+d,c_white,alpha);
  }
  if(lt.info_kind==2){
   for(int j=0;j<9;j++)ink_at(cx-8,cy+3-j,c_white,alpha);
   for(int j=0;j<4;j++)for(int k=0;k<3;k++)ink_at(cx-11+j,cy+2+k,c_white,alpha);
  }else for(int j=0;j<=10;j++)ink_at(cx-18+j,cy+5-(fade_shape(j*16384/10)*10>>15),c_white,alpha);
 }
 for(int i=0;i<n;i++){
  const cl_glyph *g=&digits[digit_index(label[i])];
  int small=label[i]=='S'||label[i]=='X';
  for(int v=small?3:0;v<g->h;v++)for(int u=0;u<g->w;u++){
   int row=small?(v-3)*g->h/(g->h-3):v;
   int a=(coverage_digits[g->offset+row*g->w+u]*alpha+127)/255;
   if(!a)continue;
   for(int xx=panel_pos(x+u);xx<panel_pos(x+u+1);xx++)
    for(int yy=panel_pos(50+v);yy<panel_pos(51+v);yy++)ink_at(xx,yy,c_white,a);
  }
  x+=g->advance;
 }
}
// Soft 2px tape-grey outline. Evaluate only the outer strips and corners.
static void clip_bed(int left,int right,int from){
 static const uint8_t tape[]={101,101,121,255};
 int l=panel_pos(left),r=panel_pos(right),top=panel_pos(42),bottom=panel_pos(130);
 int rad=panel_pos(7),edge=panel_pos(2);
 if(r-l<2*rad)rad=(r-l)/2;

 for(int x=clampi(l-edge,panel_pos(clampi(from,0,320)),cl_rows);x<=r+edge&&x<cl_rows;x++){
  int dx=x-l<r-x?x-l:r-x;
  int pad=dx<rad?rad:0;

  int alpha=dx==0?11:lt_distance(dx)==1?5:0;
  if(alpha&&pad)for(int y=top+pad;y<=bottom-pad;y++)ink_at(x,y,tape,alpha);
  for(int d=-edge;d<(pad?pad:edge);d++){
   int coverage=d==0?11:lt_distance(d)==1?5:0;
   if(pad){
    int i=rad-dx,j=rad-d,dist=i*i+j*j-rad*rad;

    coverage=clampi(12-(lt_distance(dist)*7)/(2*rad),0,11);
   }
   ink_at(x,top+d,tape,coverage);ink_at(x,bottom-d,tape,coverage);
  }
 }
}
// Q4 centre, both axes antialiased. No rounding to a whole timeline pixel.
static void scrub_ring(int sample){
 int cx=panel_pos(15)*16+(int)((int64_t)sample*panel_pos(290)*16/te.a1);
 int cy=panel_pos(151)*16,r=panel_pos(4)*16;
 for(int i=(cx-r-24)>>4;i<=(cx+r+24)>>4;i++)for(int j=(cy-r-24)>>4;j<=(cy+r+24)>>4;j++){
    int x=i*16-cx,y=j*16-cy,d=x*x+y*y;
    int q=21-lt_distance(d-r*r)/(2*r);
    if(d<1024)q=clampi(28-d/42,0,15);
    ink_at(i,j,c_blue,q);
 }
}
// The trim strokes use nearest-pixel projection, unlike filled rectangles.
static void grid_tick(int x,int top,int width,const uint8_t *ink){
 int start=panel_pos(x),bottom=panel_pos(144);
 for(int u=0;u<width;u++)
  for(int v=panel_pos(top);v<bottom;v++)ink_at(start+u,v,ink,15);
}
// Original duration on the Tape ruler. Clip the dashes, not the corners.
static void reference_end(int edge,int radius,int dir,int alpha,int stop){
 if(edge < -radius||edge>320+radius)return;
 int top=panel_pos(42),bottom=panel_pos(130),rad=panel_pos(radius);
 int end=panel_pos(edge);
 for(int y=top+rad;y<=bottom-rad;y++){
  int d=y-top-rad;
  if(bottom-rad-y<d)d=bottom-rad-y;
  if(end<stop&&(d+1)%6>=3)ink_at(end,y,c_white,alpha);
 }
 if(rad)for(int dx=-1;dx<=rad;dx++)for(int dy=-1;dy<=rad;dy++){
  int x=rad-dx,y=rad-dy;
  int a=alpha-lt_distance(x*x+y*y-rad*rad)*alpha/(2*rad);
  if(a<=0)continue;
  if(rad>=6&&((x>=2&&x<=3)||(y>=2&&y<=3)))continue;
  if(end+dir*dx>=stop)continue;
  ink_at(end+dir*dx,top+dy,c_white,a);
  ink_at(end+dir*dx,bottom-dy,c_white,a);
 }

}
static void dotted_box(int left,int right,int a,int b,int alpha,int stop){
 if(right<=left||right<0||left>319||(a==left&&b==right))return;
 int radius=clampi((right-left)/2,0,7);
 int top=panel_pos(42),bottom=panel_pos(130);
 for(int x=clampi(left+radius,0,320);x<right-radius&&x<stop&&x<320;x++){
  if(x>=a&&x<=b)continue;
  int along=x<a?x-left-radius+1:right-radius-x;
  if((along-1)%6<3)continue;
  for(int u=panel_pos(x);u<panel_pos(x+1);u++){
   ink_at(u,top,c_white,alpha);ink_at(u,bottom,c_white,alpha);
  }
 }
 if(left!=a)reference_end(left,radius,1,alpha,panel_pos(stop));
 if(right!=b)reference_end(right,radius,-1,alpha,panel_pos(stop));
}
static void reference_box(int left,int right,int a,int b){
 dotted_box(left,right,a,b,7,320);
}
// Geometry stays in Tape time. Cache levels independently of the camera.
// One fixed-point increment per bin, no per-pixel source conversions.
static void edge_draw(void *r,int window,int out){
 if(tape_src<0)return;
 for(int side=0;side<2;side++){
  const ce_edge *e=&edges[side];
  if(e->b<=e->a)continue;
  int l=lt_x(e->a,lt.view_mid,window);
  int w=(int)(((int64_t)(e->b-e->a)*290+window/2)/window),h=l+w;
  if(l>=320||h<0||w<1)continue;
  // Clip both passes at OUT without inventing a rounded end there.
  int split=side&&out>l?clampi(out,0,320):0;
  // The foreground hides the shared straight runs. Keep the actual
  // neighbour corners, vertical edge and the area under OUT's curve.
  if(split){
   int rad=clampi(w/2,0,7);
   if(out-7>=l+rad&&rad)dotted_box(l,h,l+rad,clampi(out-7,l+rad,h-1),7,split);
   else dotted_box(l,h,h+1,h+1,7,split);
  }
  if(!split||out<h)clip_bed(clampi(l,-20,319),clampi(h,0,340),split);
  if(!e->bin||w<5)continue;
  int count=e->ready;
  int64_t step=((int64_t)e->bin*290<<16)/window;
  int last=0,prev=0,have=0;
  for(int k=0;k<count;k++){
   int d=clampi((int)((step*k+step/2+32768)>>16),2,w-2);
   int x=side?l+d:h-d,y=125-e->pk[k];
   if(have&&lt_distance(x-last)<2)continue;
   if(have){
    int x0=side?last:x,x1=side?x:last,y0=side?prev:y,y1=side?y:prev;
    if(x1>=0&&x0<320){
     int u=clampi(x0,0,319),v=clampi(x1,0,319);
     if(x0<0||x1>319){
      int dy=y1-y0;
      y1=y0+(int)((int64_t)(v-x0)*dy/(x1-x0));
      y0+=(int)((int64_t)(u-x0)*dy/(x1-x0));
     }
     stroke(r,u,y0,v,y1,ghost);
    }
   }
   last=x;prev=y;have=1;
   if(side?x>=320:x<0)break;
  }
 }
}
// Follow the contour of the contacting end, including both quarter arcs.
static void join_light(int edge,int dir,int width,int flash){
 if(edge < -8||edge>327||width<2)return;
 int x=panel_pos(edge),top=panel_pos(42),bottom=panel_pos(130);
 int rad=panel_pos(clampi(width/2,1,7)),light=flash*4-1;
 for(int y=top+rad;y<=bottom-rad;y++)
  for(int dx=-1;dx<=1;dx++)ink_at(x+dx,y,c_white,dx?light/3:light);
 for(int dx=-1;dx<=rad;dx++)for(int dy=-1;dy<rad;dy++){
  int a=rad-dx,b=rad-dy;
  int alpha=light-lt_distance(a*a+b*b-rad*rad)*light/(2*rad);
  if(alpha>0){
   ink_at(x+dir*dx,top+dy,c_white,alpha);
   ink_at(x+dir*dx,bottom-dy,c_white,alpha);
  }
 }
}
static void lt_draw(void*r){
 if(!lt.rate||!lt.beat||!te.a1||!lt_length())return;
 int focus=lt.focus==1?te.s0:lt.focus==2?te.s1:te.head;
 int window=lt_span(),span=wave_span(window);
 if(window<1)window=1;
 int mid=window>=te.a1?te.a1/2:clampi(focus,window/2,te.a1-window/2);
 // In both modes, keep the ruler anchored and move the audio relative to it.
 // Pan only as needed to follow the head or the handle being edited.
 if(lt_length()){
  int at=lt_time(focus),margin=(int)(((int64_t)window*128+289)/290);
  if(window<te.a1)mid=clampi(at,window/2,te.a1-window/2);
  mid=clampi(mid,at-margin,at+margin);
  if(lt.view_lock&&!te.play&&lt.view_mid!=-2147483647){
   int locked=lt_source(lt.view_mid);
   if(lt.view_lock==2){
    mid=lt.view_mid;
    if(lt.focus)mid=clampi(mid,at-margin,at+margin);
   }else if(locked+span/2>0&&locked-span/2<te.a1)mid=lt.view_mid;
  }
  lt.view_mid=mid;
  mid=lt_source(mid);
 }
 if(lt.pin&&lt.pin_zoom==lt.zoom&&(lt.pin_focus==focus||(lt.pin==2&&(lt.orange_down||lt.white_down)))){
  if(lt.pin==2&&tape_src>=0){lt.view_mid=lt.pan_mid;mid=lt_source(lt.pan_mid);}
  else{mid=lt.pin_mid;lt.view_mid=lt_time(mid);}
 }
 else lt.pin=0;
 lt.frame_mid=mid;lt.frame_span=span;lt.frame_focus=focus;
 int cursor=lt_x(te.head,mid,span);
 int left=lt_x(0,mid,span),right=lt_x(te.a1,mid,span);
 int in0=te.s0,out0=te.s1;
 // Round the original duration once, so scrolling cannot change its width.
 int origin=lt_x(0,lt.view_mid,window);
 int original_end=origin+(int)(((int64_t)te.a1*290+window/2)/window);
 int a=lt_x(lt_in(),lt.view_mid,window),b=lt_x(lt_out(),lt.view_mid,window);
 if(lt_out()==te.a1)b=original_end;
 uint32_t age=(CYCLES()|1)-lt.flash;
 int flash=lt.flash&&age<100000000u?4-(int)(age/25000000u):0;
 if(!flash)lt.flash=0;
 uint32_t h=0x18c00000u;

 ce_ruler ruler=ce_begin();
 union {float f;int i;} key={ruler.step};
 int values[]={lt.info_kind,lt.curve,lt.semis,origin,original_end,a,b,lt.snap,info_alpha,edge_seq,ce_mark_count,key.i,lt.magnetic,lt.duration,lt.grid,lt.bpm10,lt_origin(),te.rb_at[0],te.rb_at[1],te.rb_at[2],te.rb_at[3],span,te.job,lt.blue,mid,te.head,te.s0,te.s1,lt.fi,lt.fo,lt.level,lt.rate,lt.stretch,lt.metro,lt.loop,lt.reverse,lt.beat,lt.clock/2048,flash,shift_held,te.pk_done,lt.focus};
 for(unsigned i=0;i<sizeof values/sizeof *values;i++)h=h*33+values[i];
 op1_screen_hash(0,h);
 cl_rect(r,0,0,320,160,cl_black);
 lt_transport();
 if(lt.reverse){stroke(r,25,2,20,6,c_white);stroke(r,20,6,25,10,c_white);}
 edge_draw(r,window,b);
 if(a<320&&b>=0)clip_bed(clampi(a,-20,319),clampi(b,0,340),0);

 wave_draw(clampi(left,0,319),clampi(right,0,319),mid,span,a,b);
 for(int i=0;i<2;i++){
  int x=i?b:a,side=i?-1:1;
  const uint8_t*c=i?c_red:c_blue;
  if(x>=0&&x<320){stroke(r,x,47,x,126,c);stroke(r,x,47,x+side*7,47,c);}
  int fade=i?lt.fo:lt.fi;
  if(shift_held&&fade>0){
   int f=lt_x(i?out0-fade:in0+fade,mid,span);
   if(lt_distance(f-x)<2)continue;
   c=i?c_white:c_green;
   if(f!=x&&(f>=0||x>=0)&&(f<320||x<320)){
    int lo=clampi(x<f?x:f,0,319),hi=clampi(x>f?x:f,0,319);
    int prev=0;
    for(int u=lo;u<=hi;u++){
     int t=(int)(((int64_t)(u-x)*256)/(f-x));
     int y=126-((79*fade_shape(t*64))>>15);
     if(u>lo)stroke(r,u-1,prev,u,y,c);
     prev=y;
    }
   }
   if(f>=0&&f<320&&f!=x){
    for(int y=58;y<126;y+=5)cl_rect(r,f,y,1,2,ghost);

   }
  }
 }

 stroke(r,160,33,160,41,c_blue);
 if(cursor>=0&&cursor<320)stroke(r,cursor,42,cursor,134,c_blue);
 

 if(shift_held)for(int i=0;i<te.non;i++){
  if(te_onset(i)<mid-span||te_onset(i)>mid+span)continue;
  cl_rect(r,lt_x(te_onset(i),mid,span),127,2,2,c_grey);
 }
 // Thin subdivisions only when they fall on the same pixels.
 int base=lt_origin(),bar=1<<lt.grid,stride=1;
 int t0=lt_time(mid-(int)((int64_t)span*56/100)),t1=lt_time(mid+(int)((int64_t)span*56/100));
 int first=lt_index(clampi(base+t0,0,tape_src>=0?0xf28000:0x3fffffff));
 while((int64_t)lt_mark(stride)*290<lt_time(span)-lt_time(0))stride*=2;
 first=first>4?first-4:0;
 first-=first%stride;
 // The graphics thread alone owns this checkpoint. Replay the native
 // additions only when scrolling beyond it or changing tempo/division.
 static ce_ruler checkpoint;
 if(ruler.step&&checkpoint.step==ruler.step&&checkpoint.index<=first)ruler=checkpoint;
 if(ruler.step){ce_tick(&ruler,first);checkpoint=ruler;}
 if(tape_src<0&&t0<0)first=-(lt_index(-t0)/stride+1)*stride;
 for(int j=first;;j+=stride){
  int t=(j<0?-lt_mark(-j):ce_tick(&ruler,j))-base;
  if(t>t1||(tape_src>=0&&t>0xf28000-base))break;
  int pos=lt_source(t);
  int x=lt_x(pos,mid,span);
  if(x>=320)break;
  if(x>=0)grid_tick(x,j%bar?138:134,j%bar?1:2,pos>=te.s0&&pos<=te.s1?c_white:c_grey);
 }
 reference_box(origin,original_end,a,b);
 for(int i=0;i<ce_mark_count;i++){
  int x=lt_x(lt_source(ce_marks[i]-base),mid,span);
  if(x<15||x>305)continue;
  for(int v=panel_pos(42);v<panel_pos(130);v++)ink_at(panel_pos(x),v,c_white,4);
  stroke(r,x-3,35,x,40,c_green);stroke(r,x,40,x+3,35,c_green);
 }
 // Preserve the tick itself. Brackets contract towards the snapped line.
 if(flash){
  int t=lt_time(lt.snap),x=lt_x(lt.snap,mid,span);
  if(tape_src>=0){
   if(context_left<0&&lt.snap==te.s0&&lt_in()==previous_end)join_light(a,1,b-a,flash);
   if(next_length()&&lt.snap==te.s1&&lt_out()==next_start)join_light(b,-1,b-a,flash);
  }
  int tick=lt_nearest(t);
  if((lt_distance(tick-t)<=2||(tape_src>=0&&t==lt_floor())||(next_length()&&lt.snap==te.s1&&lt_out()==next_start))&&x>=0&&x<320){
   int d=flash+2;
   grid_tick(x-1,131,3,c_white);
   for(int side=-1;side<=1;side+=2){
    int u=x+side*d;
    stroke(r,u+side*2,134,u,137,c_green);
    stroke(r,u,137,u+side*2,140,c_green);
   }
  }
 }

 cl_rect(r,15,150,290,2,rail);
 int start=(int)((int64_t)te.s0*290/te.a1),stop=(int)((int64_t)te.s1*290/te.a1);
 cl_rect(r,15+start,150,stop-start,2,c_green);
 scrub_ring(te.head);
 lt_readout(r);
 if(te.job==TE_J_SCAN){
  cl_rect(r,15,156,290,2,rail);
  cl_rect(r,15,156,(int)((int64_t)te.pk_done*290/te.a1),2,c_white);
 }else if(lt.zoom||lt.blue){
  int l=(int)((int64_t)clampi(mid-span/2,0,te.a1)*290/te.a1);
  int h=(int)((int64_t)clampi(mid+span/2,0,te.a1)*290/te.a1);
  cl_rect(r,15+l,157,h>l?h-l:1,1,c_white);
 }
 if(lt.focus)cl_rect(r,15+(int)((int64_t)(lt.focus==1?te.s0:te.s1)*290/te.a1),147,2,9,c_white);
}
