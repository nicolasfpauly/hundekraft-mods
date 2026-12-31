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
enum { NF_FULL=10, NF_SAVED=1, NF_CANCELLED=2 };
static int test_note;
static void nf_post(int row){test_note=row;}
#include <assert.h>
#include <string.h>
#include "plugins/gestures/gestures.h"
static int voice,preset,cmd,del,eligible=1,closing,clockval,kind,redraw,word,err;
static enum gesture_action click(int editing,unsigned knob,int sh){
 return gesture_click(editing,knob,sh);
}
static enum gesture_action turn(unsigned n){return g_turn[n];}
static gesture_api_v2 api={sizeof api,2,click,turn,gesture_apply};
static const void *op1_link_get(const char*k,int v,unsigned n){
 assert(!strcmp(k,GESTURE_LINK)&&v==2&&n==sizeof api);return preset<0?0:&api;
}
enum {SRC_TAPES=4,SRC_LOOPS=5,LIB_NAME=14,LC_REN=1,LC_REN_COMMIT,LC_CLOSE,LC_REEL_INFO,LC_DUP,LP_RENAME};
static struct {int page,job,cmd,dropping,sel,n;struct {int len;} e[1];} lib;
static int lib_source,blue_cursor,navigating,edit_request,lib_ren_cursor;
static char lib_edit_name[15]="abc",lib_chars[]="abc";
static void op1_screen_redraw(void){redraw++;}
static void lib_pv_stop(void){}
static void lib_open_req(int x){cmd=x;}
static void op1_edit_owns_turns(int x){}
static void rename_cancel(void){closing++;}
static int item_pick(void){return eligible;}
static void delete_press(int code){del=code;}
static void op1_save_clock_show(int k,int slot,int v){kind=k;clockval=v;}
#define OP1_TOAST_DONE 1
static void op1_save_clock_word(const char *w){word=!!w;}
static int kn_fxp_reason(int r){return r;}
static void op1_toast(int v){err=v;}
'''
c+=part(m,'static enum gesture_action fallback_turn','static void rename_start')
c+=part(s,'static int lib_input(', '    if(lib_source==SRC_LOOPS){\n        if(code>=6')+'return 0;}\n'
c+=part(f,'static void save_feedback','static void sv_fill')
c+=r'''
int main(void){
 {
  cmd=del=0;lib.page=0;
  int n=1;
  assert(lib_input(n?60:61,1,1)&&cmd==LC_REN);
  assert(lib_input(n?62:61,1,!n)&&del==(n?62:61));
  lib.page=LP_RENAME;
  if(n){lib_ren_cursor=2;lib_input(60,1,0);assert(!strcmp(lib_edit_name,"abcc"));}
  lib_input(n?60:62,1,n);assert(cmd==LC_REN_COMMIT);
 }
 preset=1;lib.page=cmd=0;
 assert(!lib_input(60,1,0)&&!cmd);
 lib.n=1;lib.e[0].len=4;
 assert(lib_input(61,1,1)&&cmd==LC_DUP);cmd=0;
 assert(lib_input(60,1,1)&&cmd==LC_REN);cmd=0;
 eligible=0;assert(lib_input(60,1,1)&&!cmd);eligible=1;
 lib_source=blue_cursor=SRC_TAPES;
 assert(!lib_input(60,1,0)&&!cmd);
 assert(lib_input(62,1,1)&&cmd==LC_REN);
 eligible=cmd=0;assert(lib_input(62,1,1)&&!cmd);
 preset=-1;assert(!lib_profile());
 word=1;save_feedback(1,0);assert(test_note==NF_SAVED&&!word&&kind==1&&clockval==-1&&!err);
 save_feedback(0,7);assert(kind==0&&clockval==-1&&err==7&&test_note==NF_FULL);
}
'''
with tempfile.TemporaryDirectory() as t:
    out=Path(t)/'test'
    subprocess.run(['cc','-std=c99','-Wall','-Werror','-I',str(root/'src'),'-x','c','-','-o',str(out)],input=c,text=True,check=True)
    subprocess.run([out],check=True)
print('PASS profile dispatch, reserved actions, inline edit and save feedback')
