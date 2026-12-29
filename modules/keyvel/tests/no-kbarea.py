from pathlib import Path
import tempfile,subprocess
root=Path(__file__).resolve().parents[1]
code=(root/'tests/route.c').read_text().split('int main(')[0]+'''
int main(){
 for(int c=2;c<=3;c++)for(int t=6;t<=9;t++)for(int early=0;early<=1;early++){
  mode=bank=c-2;
  op1_input e={OP1_IN_KEY,c,1,1,0};
  inputv(&e);
  if(early)show_velocity(pending);
  e.pressed=0;inputv(&e);
  assert(velocity_page==c-1&&!kn_kbarea_shown);
  op1_input k={OP1_IN_KEY,t,1,0,0};
  assert(!inputv(&k)&&!velocity_page&&!kn_kbarea_shown);
  e.shift=0;e.pressed=1;inputv(&e);e.pressed=0;inputv(&e);
  assert(!velocity_page);
 }
 puts("PASS disabled kbarea: synth, drum, T1-T4, normal keys");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 out=Path(tmp)/'test'
 subprocess.run(['cc','-I'+str(root/'src'),'-x','c','-','-o',out],input=code,text=True,check=True)
 subprocess.run([out],check=True)
