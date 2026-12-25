"""Exercise the actual Library dispatch and native popup calls without an SDK."""
from pathlib import Path
import subprocess, tempfile
root=Path(__file__).resolve().parents[1]
common=root/'modules/library/src/pair/common'
m=(common/'manage.h').read_text()
s=(common/'storage.h').read_text()
f=(root/'src/kennel/kn_fxpre.c').read_text()
def part(src,start,end):
    i=src.index(start)
    return src[i:src.index(end,i)]
c=r'''
#include <assert.h>
#include <string.h>
#include "plugins/gestures/gestures.h"
static int preset,cmd,del,eligible=1,closing,clockval,kind,redraw,word,err;
static enum gesture_action click(int editing,unsigned knob,int sh){
 return preset==PROFILE_NFP?gesture_click(editing,knob,sh):preset_click(preset,editing,knob,sh);
}
static enum gesture_action turn(unsigned n){return g_turn[n];}
static gesture_api_v2 api={sizeof api,2,click,turn,gesture_apply};
static const void *op1_link_get(const char*k,int v,unsigned n){
 assert(!strcmp(k,GESTURE_LINK)&&v==2&&n==sizeof api);return preset<0?0:&api;
}
enum {SRC_TAPES=4,SRC_LOOPS=5,LIB_NAME=14,LC_REN=1,LC_REN_COMMIT,LC_CLOSE,LC_REEL_INFO,LP_GRID,LP_RENAME};
static struct {int page,job,cmd,dropping;} lib;
static int lib_source,blue_cursor,navigating,edit_request,lib_ren_cursor;
static char lib_edit_name[15]="abc",lib_chars[]="abc";
static void op1_screen_redraw(void){redraw++;}
static void lib_open_req(int x){cmd=x;}
static void op1_edit_owns_turns(int x){}
static void rename_cancel(void){closing++;}
static int item_pick(void){return eligible;}
static void delete_press(int code){del=code;}
static void op1_save_clock_show(int k,int slot,int v){kind=k;clockval=v;}
static void op1_save_clock_word(const char *w){word=!!w;}
static int kn_fxp_reason(int r){return r;}
static void op1_toast(int v){err=v;}
static void op1_text_entry_close(int v){closing+=v;}
'''
c+=part(m,'static const gesture_api_v2 *lib_profile','static void rename_start')
c+=part(s,'static int lib_grid_key','static int lib_name_open')
c+=part(s,'static int lib_input(', '    if(lib_source==SRC_LOOPS){\n        if(code>=6')+'return 0;}\n'
c+=part(f,'static void save_feedback','static void sv_done')
c+=r'''
int main(void){
 for(preset=0;preset<=2;preset++){
  cmd=del=0;lib.page=0;
  int n=preset==PROFILE_NFP;
  assert(lib_input(n?60:61,1,0)&&cmd==LC_REN);
  assert(lib_input(n?62:61,1,!n)&&del==(n?62:61));
  lib.page=LP_RENAME;
  if(n){lib_ren_cursor=2;lib_input(60,1,0);assert(!strcmp(lib_edit_name,"abcc"));}
  lib_input(n?60:62,1,n);assert(cmd==LC_REN_COMMIT);
 }
 preset=PROFILE_NFP;lib.page=cmd=0;
 assert(!lib_input(60,1,1)&&!cmd);
 lib_source=blue_cursor=SRC_TAPES;
 assert(!lib_input(60,1,0)&&!cmd);
 assert(lib_input(62,1,1)&&cmd==LC_REN);
 eligible=cmd=0;assert(lib_input(62,1,1)&&!cmd);
 preset=-1;assert(!lib_profile());
 assert(!lib_grid_key(60,0,0)&&!lib_grid_key(60,1,1)&&lib_grid_key(60,1,0));
 word=1;save_feedback(1,0);assert(!word&&kind==1&&clockval==-2&&!err);
 save_feedback(0,7);assert(kind==0&&clockval==-3&&err==7);
}
'''
with tempfile.TemporaryDirectory() as t:
    out=Path(t)/'test'
    subprocess.run(['cc','-std=c99','-Wall','-Werror','-I',str(root/'src'),'-x','c','-','-o',str(out)],input=c,text=True,check=True)
    subprocess.run([out],check=True)
print('PASS profile dispatch, reserved actions, grid and save feedback')
