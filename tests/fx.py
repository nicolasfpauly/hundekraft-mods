from pathlib import Path as P
s=P('src/kennel/kn_fxpre.c').read_text()
c=r'''
enum { NF_FULL=10, NF_SAVED=1, NF_CANCELLED=2, NF_DELETING=4, NF_RENAMED=9 };
static int context;static void nf_select(int k){context=k;}
static int test_note,counter;static void nf_count(int ms){counter=ms;test_note=0;}static void nf_clear(void){counter=0;}
static void nf_post(int row){test_note=row;}
#define OP1_HOST
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <sqlite3.h>
#include "kn_fxpre.c"
static sqlite3 *db;
void kn_log_line(const char*a,const char*b){}
int kn_pt_query(const char*q,row_cb cb,void*arg){return sqlite3_exec(db,q,cb,arg,0);}
int kn_pk_type_here(int k,const char*t){return 1;}
int kn_sp_live_type(int side){return side?3:1;}
int kn_sp_encode(int side,char*out,int n){return snprintf(out,n,"%c1;0",side?'F':'E');}
static int mode,screen,side,shift,ms,key,clockval,renaming,entry,closed,ntap,liveok=1;
static uint32_t fake_cycles;
#define op1_cycles() fake_cycles
static const char *msg;
void op1_toast(const char*t){msg=t;}
#define CUR_MODE mode_v
static int mode_v;
#define CUR_SCREEN screen
#define BANK_DRUM() side
#define SHIFT_DOWN() shift
#define MODE_SEQ 7
#define OP1_TOAST_DONE 1
volatile uint8_t kn_kbarea_shown,kn_seq_hold_ate;
typedef int fxpos_t,lfopos_t;
typedef struct {const char*title,*initial,*charset;int max,cols;void(*done)(const char*,int);int(*key)(int,int,int);} op1_text_entry_t;
int op1_text_entry(const op1_text_entry_t*t){entry++;return 0;}
int op1_text_entry_open(void){return 0;}
void op1_text_entry_close(int x){closed=x;}
void op1_save_clock_show(int k,int slot,int v){clockval=v;}
void op1_save_clock_word(const char*w){renaming=w&&!strcmp(w,"RENAME");}
int op1_key_held_ms(int c){return c==key?ms:0;}
int op1_fx_screen_pos(void){return side;}
void pos_get(int p,int*f){*f=p;}
void lfo_get(int p,int*l){*l=p;}
const char*pos_name(int*f){return liveok?"delay":0;}
const char*lfo_name(int*l){return "value";}
const char*seq_name(int p){return p?"finger":"endless";}
void remember(int k,int p,const char*n,const char*t){}
void op1_toast_kind(int k,const char*name){}
int kn_tapeview_holds_seq(void){return 0;}
#include "plugins/gestures/gestures.h"
static enum gesture_action testclick(int editing,unsigned knob,int sh){
 return gesture_click(editing,knob,sh);
}
static const gesture_api_v2 hooks={sizeof hooks,2,testclick,0,0};
static const void *op1_link_get(const char *s,int v,int bytes);
#define EXPECTED 60
static int queued,dirty,dispatches,wrong,entryindex=17,opens;
int kn_kq_push(int c,int p){if(c==63)queued=1;else if(c==EXPECTED&&p)queued=2;else ntap++;return 1;}
#define REFRESH_KEY 63
#define REFRESH_STATE 168
#define NFP_TEST
#define NF_DIRTY dirty
#define NF_DISPATCH dispatch
typedef struct {uint8_t kind,user;char folder[40],name[40],next_folder[40],next_name[40];} op1_preset_ref;
static void dispatch(int c,int v){dispatches++;if(c!=38 && v){assert(shift);mode_v=8;}if(c==38)shift=v;}
int op1_preset_pick(op1_preset_ref*);
void kn_fxp_staged(void){}
static struct{int open,k,pos;char type[33],val[80];}sv;
static char last_name[4][3][33],last_type[4][3][33],sv_initial[13];
int op1_setting_value(const char*f,const char*k){return 1;}
static const char sv_charset[]="abc";
void sv_fill(int k,int p,const char*t,int*f,int*l){sv.k=k;sv.pos=p;strcpy(sv.type,t);strcpy(sv.val,"1,2,3,4,5,6,7,8");}
'''
c+=s[s.index('static void save_feedback('):s.index('static void sv_fill(')]
c+=s[s.index('typedef struct {',s.index('static void sv_fill(')):s.index('/* ---- hold to save')]
c+=s[s.index('static uint8_t hd_code'):s.index('/* ---- rename / delete (kn_preset_tools')]
c+=r'''
static int visible,firstrow,manual;
static void direct(int k,int sh,int held){assert(k==KN_FXP_KIND+hn.k);if(held)opens++;else manual++;}
static const browser_fx_api api={sizeof api,1,direct};
static const void *op1_link_get(const char*s,int v,int bytes){assert(!strcmp(s,"browser.fxedit"));return &api;}
int op1_preset_pick(op1_preset_ref*r){
 if(!visible)return -1;
 int row=firstrow+(entryindex<visible?entryindex:visible-1);
 int id=kn_pk_id(hn.k,row)+wrong;
 r->kind=hn.k+KN_FXP_KIND;r->user=1;strcpy(r->folder,hn.type);
 strcpy(r->name,kn_pk_name(hn.k,row));memcpy(r->next_folder,&id,4);return 1;
}
void pump(void){
 nf_service();int q=queued;queued=0;
 if(q==1){nf_staged();if((!dirty||!visible)&&mode_v==8){
   visible=nf_rows(hn.k,hn.type,strlen(hn.type),&firstrow);
   if(!dirty&&entryindex>=visible)entryindex=visible?visible-1:0;
 }}else if(q==2){assert(0 && "no synthetic green");}
}
void down(int code,int m,int scr){mode_v=m;screen=scr;key=code;ms=1;kn_hold_key(key,1);hold_service();}
void step(int v){ms=v;hold_service();}
void up(void){kn_hold_key(key,0);key=ms=0;hold_service();hk.pass=0;}
int rows(void){return sqlite3_total_changes(db);}
void run(int code,int m,int scr,int k){
 int before=rows(),en=entry;
 down(code,m,scr);step(1000);assert(counter==1000&&!renaming);
 step(1999);assert(rows()==before);
 step(2000);assert(counter==2000&&!test_note&&rows()==before+1&&!renaming&&hn.k==k&&hn.id>=0);
 step(2999);assert(entry==en&&!nf_phase);step(3000);step(4000);assert(entry==en&&rows()==before+1);
 int beforeopen=opens;entryindex=17;visible=0;dirty=1;pump();pump();assert(opens==beforeopen&&mode_v==8);
 dirty=0;for(int j=0;j<10;j++)pump();
 assert(opens==beforeopen+1&&entryindex==0&&entry==en&&nf_phase==0);
 int clicks=manual;
 assert(kn_fxp_save(k,0,hn.type,strlen(hn.type))&&manual==clicks+1&&rows()==before+1);
 assert(kn_pk_rename(k,hn.id,"test")==0);assert(kn_pk_lookup(k,hn.type,"test")==hn.id);up();mode_v=0;pump();
 printf("PASS %s %d\n",hn.type,k);
}
static void test_groups(void){
 ck=0;nrows=ntypes=0;
 int first=-1;
 assert(!kn_pk_type(0,0)&&!kn_pk_find_type(0,"missing",7,&first)&&first==0);
 for(int t=0;t<KN_FXP_TYPES;t++){
  char name[12];snprintf(name,sizeof name,"group%d",t);
  for(int j=0;j<8;j++)add_row(name,"patch",1+t*8+j);
 }
 assert(nrows==512);
 for(int t=0;t<KN_FXP_TYPES;t++){
  char name[12];snprintf(name,sizeof name,"group%d",t);
  assert(kn_pk_find_type(0,name,strlen(name),&first)==8&&first==8*t);
  for(int j=0;j<8;j++)assert(!strcmp(kn_pk_type(0,first+j),name));
 }
 assert(!kn_pk_type(1,0)&&!kn_pk_type(0,512));
 assert(!kn_pk_find_type(0,"missing",7,&first)&&first==512);
 ck=want=-1;nrows=ntypes=0;
 puts("PASS 64 type boundaries and 512 preset lookups");
}
int main(void){
 test_groups();
 assert(!sqlite3_open(":memory:",&db));kn_fac_host_off=1;
 for(int i=0;i<4;i++)assert(!kn_pk_load(i));
 run(8,0,8,0);run(9,0,24,1);run(21,7,0,2);side=1;run(21,1,0,3);side=0;
 int n=rows();
 down(8,0,8);step(399);assert(!counter);step(400);assert(counter==400);step(1000);up();assert(test_note==NF_CANCELLED);
 down(8,0,8);kn_hold_key(-1,1);step(2200);up();
 down(9,0,24);screen=0;step(1200);screen=24;step(2500);up();
 shift=1;down(8,0,8);shift=0;step(2100);up();
 kn_kbarea_shown=1;down(8,0,8);step(2100);up();kn_kbarea_shown=0;
 liveok=0;down(8,0,8);step(2100);up();liveok=1;
 assert(n==rows());
 down(8,0,0);step(80);screen=8;step(160);step(2050);up();assert(n+1==rows());
 down(8,0,8);step(2020);up();assert(test_note==NF_SAVED&&!renaming);assert(n+2==rows());assert(kn_pk_lookup(0,"delay","test")>=0);
 puts("PASS cancel, no overwrite, transition, repeat");
 int was=opens;down(8,0,8);step(2000);step(3000);wrong=1;for(int j=0;j<10;j++)pump();assert(was==opens&&!nf_phase);up();wrong=0;mode_v=0;pump();
 down(8,0,8);step(2000);step(3000);for(int j=0;j<10;j++)pump();assert(opens==was+1&&visible>=3&&entryindex==0&&kn_pk_id(0,firstrow)==hn.id);up();
 puts("PASS selection, previous cursor, wrong-ID guard, no popup");
 mode_v=0;pump();was=opens;fake_cycles=0xffffff00u;
 down(9,0,24);step(2000);fake_cycles+=3001u*400000u;up();
 for(int j=0;j<10;j++)pump();assert(opens==was+1);
 mode_v=0;pump();puts("PASS release between service ticks");
 shift=1;for(int i=0;i<3;i++){
 mode_v=i==2?7:0;screen=i==0?8:24;
 int old=rows();assert(kn_fxp_page_key(60,1));assert(kn_fxp_page_key(60,0));assert(rows()==old+1&&clockval==-1&&!renaming);}
 puts("PASS SHIFT+green FX/LFO/SEQ AUTO");sqlite3_close(db);
}
'''
print(c)
