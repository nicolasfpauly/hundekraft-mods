"""Exercise Keyvel with the stock 3.4 beta 27 Keyboard Area input functions."""
from pathlib import Path
import os,subprocess,tempfile
sdk=Path(os.environ['KENNEL'])/'synth_sdk'
root=Path(__file__).resolve().parents[1]
ka=(sdk/'plugins/kbarea/kbarea.c').read_text()
pre=(root/'tests/route.c').read_text().split('int main(')[0]
pre=pre.replace('volatile uint8_t kn_kbarea_shown;','')
code=pre+'''
typedef struct {void (*push)(int);void (*turn)(int,int);} op1_page_t;
#define KA_MODE mode
#define KA_SYNTH_MODE 0
#define KA_PLAIN_SYNTH() (mode=bank=0)
#define KA_PLAIN_DRUM() (mode=bank=1)
void op1_setting_set_later(const char*f,const char*k,int v){}
void op1_toast(const char *s){}
void ka_misc_turn(int k,int d){}
void ka_misc_push(int k){}
''' +ka[ka.index('volatile uint8_t kn_kbarea_shown;'):ka.index('/* ---- T4 MISC')]+ka[ka.index('static int ka_mode_key'):ka.index('/* ---- drawing:')]+'''
static void event(int c,int down,int shift){
 op1_input e={OP1_IN_KEY,c,down,shift,0};
 if(!inputv(&e))ka_input_all(&e);
}
void tap(int c,int sh){event(c,1,sh);event(c,0,sh);}
int main(){
 native_area=1;
 for(int t=1;t<=4;t++)for(int c=2;c<=3;c++)for(int j=6;j<=9;j++)
 for(int sh=0;sh<2;sh++)for(int stage=0;stage<3;stage++){
  ka_tab=t;event(c,1,1);
  if(stage)show_velocity(pending);
  if(stage==2)event(c,0,0);
  if(stage){
   assert(velocity_page==c-1&&!kn_kbarea_shown);
   op1_input knob={OP1_IN_KNOB,3,0,0,1024};assert(inputv(&knob));
  }
  op1_input k={OP1_IN_KEY,j,1,sh,0};
  assert(!inputv(&k)&&!ka_input_all(&k));
  assert(!velocity_page&&!kn_kbarea_shown&&!pending&&!suspended);
  if(stage!=2)event(c,0,0);
  k.pressed=0;assert(!inputv(&k)&&!ka_input_all(&k));
  show_velocity(pending);
  assert(!velocity_page&&!kn_kbarea_shown&&ka_tab==t&&mode==c-2);
 }
 for(int c=2;c<=3;c++){
  tap(c,1);assert(velocity_page==c-1);
  tap(c,1);assert(!velocity_page&&!kn_kbarea_shown);
  event(c,1,1);show_velocity(pending);assert(velocity_page==c-1&&!kn_kbarea_shown);if(c==2)ka_rl=1;else ka_drl=1;
  event(c,1,1);event(c,0,1);
  assert(!kn_kbarea_shown&&!velocity_page);
 }
 puts("PASS 192 native T-key handoffs, synth/drum, Shift, early exit, release, toggle and preset reload");
}
'''
with tempfile.TemporaryDirectory() as tmp:
 out=Path(tmp)/'keys'
 subprocess.run(['cc','-I'+str(root/'src'),'-x','c','-','-o',out],input=code,text=True,check=True)
 subprocess.run([out],check=True)
