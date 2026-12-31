/* Read-only context on the same Tape track. Keep only the two nearest
 * ranges and their peak envelopes, separate from the editable selection. */
enum { EDGE_N=96 };
typedef struct {int a,b,bin,done,ready; uint8_t pk[EDGE_N];} ce_edge;
static ce_edge edges[2];
static unsigned edge_seq,edge_turn;
static void edge_init(int a,int b,int count){
 for(int i=0;i<2;i++)edges[i].a=edges[i].b=edges[i].ready=edges[i].done=0;
 for(int i=0;i<count&&i<512;i++){
  int l=stage[i].start,h=stage[i].stop;
  if(l<0||h<=l||h>0xf28000)continue;
  int side=l>=b;
  if(!side&&h>a)continue;
  ce_edge *e=&edges[side];
  if(e->b>e->a&&(side?l-a>=e->a:h-a<=e->b))continue;
  e->a=l-a;e->b=h-a;
 }
 for(int i=0;i<2;i++){
  ce_edge *e=&edges[i];
  int len=e->b-e->a;
  e->bin=(len+EDGE_N-1)/EDGE_N;
 }
 previous_end=edges[0].b;context_left=edges[0].a;context_right=edges[1].b;
 next_start=edges[1].a;
 edge_seq+=2;
}
// One bounded read per idle service pass. Prioritise the near edges.
static void edge_service(void){
 if(tape_src<0||!te.buf||te.job||te.play||te.scrub||lt.wind||lib.job||lib.cmd||
    edit_failed||lib_save_pending||edit_return||op1_tape_current()!=ce_bank)return;
 for(int i=0;i<2;i++){
  int side=(edge_turn+i)&1;
  ce_edge *e=&edges[side];
  int n=clampi(e->b-e->a-e->done,0,4096);
  n=clampi(n,0,EDGE_N*e->bin-e->done);
  if(!n||!e->bin)continue;
  int at=tape_base+(side?e->a+e->done:e->b-e->done-n);
  if(op1_tape_read(tape_src,at,n,te.buf)!=n){e->bin=0;e->done=0;}
  else{
   int bin=e->bin;
   for(int j=0;j<n;){
    int index=(e->done+j)/bin;
    int end=clampi((index+1)*bin-e->done,0,n),peak=(e->done+j)%bin?e->pk[index]:0;
    while(j<end){
     int v=lt_distance(te.buf[side?j:n-1-j])>>8;
     if(v>peak)peak=v;
     j++;
    }
    // Keep a raw peak only for the unfinished bin. Completed heights
    // are immutable until another clip opens, including during zoom.
    int pos=e->done+j;
    e->pk[index]=(pos==(index+1)*bin||pos==e->b-e->a)?
      clampi(peak*136/(peak+94),0,76):peak;
   }
   e->done+=n;
  }
  edge_turn++;
  // Publish batches of complete bins, never a changing partial peak.
  int count=e->bin?(e->done+(e->done==e->b-e->a?e->bin-1:0))/e->bin:0;
  if(!e->bin||e->done==e->b-e->a||count>=e->ready+12){
   e->ready=count;
   edge_seq++;op1_screen_redraw();
  }
  return;
 }
}
