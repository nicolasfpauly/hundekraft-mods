#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#define DEVICES_TEST
#define OP1_EV_BOOT_DONE 1
#define OP1_EV_DISK 2
#define OP1_EV_SERVICE 3
#define OP1_TOAST_INFO 1
typedef struct{const char*label;char value[24];}kn_sp_view;
typedef struct{uint32_t blocks;}op1_audio_load_t;
static char saved[8][31], status[24]="WAITING  90%";
static int toasts, mutes, local=1, writes;
static uint32_t blocks;
static int kn_st_count(void){return 2;}
static const char*kn_st_title(int t){return t==0?"USB HOST":"MIDI";}
static int kn_st_rows(int t){(void)t;return 2;}
static int kn_st_row(int t,int i,kn_sp_view*v){(void)t;v->label=i?"STATUS":"HOST MODE";strcpy(v->value,i?status:"ON");return 1;}
static int32_t op1_setting_get(const char*f,const char*k,int32_t def){(void)f;(void)def;return !strcmp(k,"mute")?mutes:0;}
static int32_t op1_setting_value(const char*f,const char*k){(void)f;(void)k;return local;}
static void op1_setting_set(const char*f,const char*k,int32_t v){(void)f;if(!strcmp(k,"mute"))mutes=v;else if(!strcmp(k,"local"))local=v;writes++;}
static int op1_setting_get_str(const char*f,const char*k,char*out,int n){(void)f;snprintf(out,n,"%s",saved[k[1]-'0']);return strlen(out);}
static void op1_setting_set_str(const char*f,const char*k,const char*v){(void)f;strcpy(saved[k[1]-'0'],v);writes++;}
static void op1_audio_load(op1_audio_load_t*t){t->blocks=blocks;}
static void op1_toast_kind2(int k,const char*f,const char*n){assert(k==1&&*f&&*n);toasts++;}
#include "devices.c"
static void step(void){blocks+=172;event(OP1_EV_SERVICE,0);}
static void connect(const char*s){strcpy(status,s);step();step();step();}
int main(void){
 char name[16], enc[31], dec[16];
 assert(parse("OP-XY  89%",name)&&!strcmp(name,"OP-XY"));
 assert(!parse("WAITING  89%",name));assert(!parse("NOT MIDI",name));assert(!parse("1.9 GB FREE",name));assert(!parse("MOUNTING",name));assert(!parse("DRIVE ERROR",name));
 assert(parse("1234:ABCD",name));assert(!strcmp(family("OP-XY"),"FIELD SERIES"));assert(!strcmp(family("EP-133"),"EP SERIES"));assert(!strcmp(family("OP-Z"),"OP SERIES"));assert(!strcmp(family("MVAVE SMK37"),"USB DEVICE"));
 encode(enc,"A/B+%");assert(decode(dec,enc)&&!strcmp(dec,"A/B+%"));
 event(OP1_EV_BOOT_DONE,0);
 connect("OP-XY  89%");assert(current==0&&count==1&&toasts==1&&writes==1);
 step();assert(toasts==1);
 action=16;step();assert(mute==1&&mutes==1);
 action=32;step();assert(local==0);
 connect("WAITING  88%");assert(current==-1&&count==1);
 connect("OP-XY  89%");assert(current==0&&toasts==1&&count==1);
 event(OP1_EV_DISK,1);strcpy(status,"TX-6");step();step();assert(count==1);
 event(OP1_EV_DISK,0);connect("TX-6");assert(current==1&&count==2&&toasts==2);
 memset(names,0,sizeof names);count=0;event(OP1_EV_BOOT_DONE,0);assert(count==2&&!strcmp(names[0],"OP-XY")&&!strcmp(names[1],"TX-6"));
 action=64;step();assert(count==1&&current==0&&!strcmp(names[0],"TX-6")&&mute==0);
 puts("PASS: status parsing, family classification, persistence, debounce, disconnect/reconnect, popup mute, sound setting, disk exclusion");
}
