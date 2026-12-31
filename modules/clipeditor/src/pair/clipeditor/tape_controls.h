/* Input captures the displayed Tape position. Only the main loop calls
 * the global marker provider. Never write a stale editor snapshot. */
static volatile int mark_command;
static int mark_target,mark_radius;
static void request_marker(int remove){
 if(tape_src<0){op1_toast("tape only");return;}
 if(mark_command||te_busy()||edit_failed||edit_return)return;
 int pos=tape_base+lt_time(te.head);
 if(pos<0||pos>0xf2bfa0){op1_toast("outside tape");return;}
 mark_target=pos;
 mark_radius=clampi((int)((int64_t)lt_span()*3/290),1,0xf2bfa0);
 mark_command=remove?2:1;
}
static void service_marker(void){
 int cmd=mark_command,at=mark_target,radius=mark_radius;
 mark_command=0;
 if(!cmd||tape_src<0||!ce_idle()||lib.cmd||lib.job||lib_save_pending)return;
 int32_t marks[32];
 int n=op1_tape_markers_get(marks,32);
 if(n<0||n>32){op1_toast("markers unavailable");return;}
 int best=-1,dist=0x7fffffff,idx=0;
 for(int i=0;i<n;i++){
  int d=lt_distance(marks[i]-at);
  if(d<dist){best=i;dist=d;}
  if(marks[i]<at)idx++;
 }
 if(cmd==2){
  if(best<0||dist>radius){op1_toast("no marker");return;}
  for(int i=best;i<n-1;i++)marks[i]=marks[i+1];
  n--;
 }else{
  if(dist<2205){op1_toast("marker nearby");return;}
  if(n==32){op1_toast("markers full");return;}
  for(int i=n;i>idx;i--)marks[i]=marks[i-1];
  marks[idx]=at;n++;
 }
 int ok=op1_tape_markers_set(marks,n)==0;
 if(!ok){
  // HK may have updated its live marker list before a DB save error.
  op1_toast("marker not saved");
  n=op1_tape_markers_get(marks,32);
  if(n<0||n>32)return;
 }
 for(int i=0;i<n;i++)ce_marks[i]=marks[i];
 ce_mark_count=n;
 if(ok)op1_toast(cmd==2?"marker removed":"marker added");
 op1_screen_redraw();
}
