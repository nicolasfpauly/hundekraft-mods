/* R246 save-band geometry. The beta 27 word cover lacks P, A and C.
 * Independent polylines in half-pixels. A negative pair lifts the pen. */
static void ce_popup_draw(void *r){
 static const int8_t letters[][42]={
  {0,41,0,0,10,0,15,1,19,5,20,10,19,15,15,19,10,21,0,21,-1,-1,9,21,21,41,-2},
  {17,0,0,0,0,41,17,41,-1,-1,0,21,14,21,-2},
  {0,41,0,0,10,0,15,1,19,5,20,10,19,15,15,19,10,21,0,21,-2},
  {0,0,0,41,17,41,-2},
  {0,41,10,0,12,0,22,41,-1,-1,4,27,18,27,-2},
  {20,10,19,5,15,1,10,0,5,1,1,5,0,10,0,31,1,36,5,40,10,41,15,40,19,36,20,31,-2}
 };
 static const uint8_t seq[]={0,1,2,3,4,5,1},ink[]={215,215,255,255};
 static const int8_t circle[]={0,-10,4,-9,7,-7,9,-4,10,0,9,4,7,7,4,9,0,10,-4,9,-7,7,-9,4,-10,0,-9,-4,-7,-7,-4,-9,0,-10};
 int state=ce_meter;
 if(!state||!cl_init(r))return;
 cl_rect(r,64,63,192,34,cl_black);
 int x=82;
 for(int i=0;i<7;i++){
  const int8_t *p=letters[seq[i]];
  int prev=-1,y=0;
  for(;*p!=-2;p+=2){
   if(*p>=0&&prev>=0)stroke(r,x+prev/2,70+y/2,x+p[0]/2,70+p[1]/2,ink);
   prev=p[0];y=p[1];
  }
  x+=seq[i]==1||seq[i]==3?13:15;
 }
 if(state==101){
  stroke(r,215,80,222,89,c_green);stroke(r,222,89,238,70,c_green);
 }else{
  for(int i=0;i<32;i+=2)stroke(r,226+circle[i],80+circle[i+1],226+circle[i+2],80+circle[i+3],c_red);
  int k=(state*16/100)*2;
  stroke(r,226,80,226+circle[k],80+circle[k+1],ink);
 }
 op1_screen_hash(0,0x43450000u+state);
}
