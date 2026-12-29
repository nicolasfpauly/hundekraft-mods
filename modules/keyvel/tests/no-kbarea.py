from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[1]
code=(root/'tests/route.c').read_text().split('int main(')[0]+'''
static void op1_toast(const char *s){}
int main(){
 for(int c=2;c<=3;c++)for(int t=6;t<=9;t++)for(int early=0;early<=1;early++){
  mode=bank=c-2;
  op1_input e={OP1_IN_KEY,c,1,1,0};
  assert(inputv(&e));
  if(early)show_velocity(pending);
  e.pressed=0;assert(inputv(&e));
  assert(velocity_page==c-1&&!kn_kbarea_shown);
  op1_input k={OP1_IN_KEY,t,1,0,0};
  assert(!inputv(&k)&&!velocity_page&&!kn_kbarea_shown);
  e.shift=0;e.pressed=1;inputv(&e);e.pressed=0;inputv(&e);
  assert(!velocity_page);
 }
 for(int c=2;c<=3;c++)for(int scenario=0;scenario<8;scenario++){
  bank=mode=scenario==6?3-c:c-2;
  op1_input e={OP1_IN_KEY,c,1,1,0};
  shift=1;full=0;pushed=plain=0;ms=1;
  assert(inputv(&e));show_velocity(pending);
  assert(velocity_page==c-1&&plain==(scenario==6));
  ms=1999;service_reload();assert(!pushed);
  if(scenario==1)shift=0;
  if(scenario==2){op1_input t={OP1_IN_KEY,8,1,1,0};assert(!inputv(&t));}
  if(scenario==7){op1_input shift_up={OP1_IN_KEY,0x26,0,1,0};assert(!inputv(&shift_up));}
  if(scenario==3)full=1;
  if(scenario==5){e.pressed=0;assert(inputv(&e));}
  ms=2000;service_reload();service_reload();
  if(scenario==0||scenario==6){
   assert(pushed==1&&!inputv(&e)&&!velocity_page);
   e.pressed=0;assert(!inputv(&e));
  }else if(scenario==4){
   assert(pushed==1);e.pressed=0;assert(inputv(&e));
   e.pressed=1;assert(inputv(&e));
  }else{
   assert(!pushed);
   if(scenario!=5){e.pressed=0;assert(inputv(&e));}
  }
  assert(!reload_arm&&!reload_queued&&!swallowed);
  close_velocity(0);
 }
 puts("PASS disabled kbarea: synth, drum, T1-T4, normal keys");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 out=Path(tmp)/'test'
 subprocess.run(['cc','-I'+str(root/'src'),'-x','c','-','-o',out],input=code,text=True,check=True)
 subprocess.run([out],check=True)
