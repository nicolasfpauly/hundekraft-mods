/* Slot-local velocity. HK 3.4 beta 30 updates op1_preset_source on
 * load, engine selection, save and rename. Never key the settings by
 * filename. Keep only a transient identity for each slot in RAM. */
#ifndef KV_SOURCE_TEST
/* Same final stock name buffers as kn_preset_tools.c SAVED_NAME. */
#define KV_SAVED(k) ((const char *)((k)?0x01AAD178:0x01AACE78))
#endif
static uint32_t source_id[16];
static unsigned source_ready, source_next;
static uint32_t source_poll;
static int last_active=-1;
static int source_save=-1;
static uint32_t source_saved_at, previous_stamp;
static volatile uint32_t rename_old, rename_folder;
static volatile unsigned rename_passes;

static uint32_t source_text(uint32_t h,const char *s,int limit){
 for(int j=0;j<limit&&s[j];j++)h=(h^(unsigned char)s[j])*16777619u;
 return h;
}
static uint32_t source_key(const op1_preset_ref *r){
 uint32_t h=2166136261u ^ (r->kind*2u+r->user);
 if(r->user)h=source_text(h,r->folder,OP1_PRESET_TEXT);
 h=source_text(h*16777619u,r->name,OP1_PRESET_TEXT);
 return h?h:1;
}
static void source_saving(int arg){
 int k=arg>>8,s=arg&255;
 if((unsigned)k>1||s>7)return;
 previous_stamp=source_text(1,KV_SAVED(k),k?OP1_PRESET_TEXT:16);
 source_save=k*8+s;
 source_saved_at=CYCLES_NOW();
}
/* Browser confirms a rename on an encoder click. The HK request runs
 * before feature service; every slot referring to that row follows it. */
static void source_click(const op1_input *in){
 if(in->type==OP1_IN_KEY&&!in->pressed)return;
 rename_passes=0;
 if(in->mode!=8||in->type!=OP1_IN_KEY||in->code<59||in->code>62)return;
 op1_preset_ref r;
 if(op1_preset_pick(&r)==1){
  rename_old=source_key(&r);
  rename_folder=source_text(1,r.folder,OP1_PRESET_TEXT);
  rename_passes=2;
 }
}
static int source_saved(int i,const op1_preset_ref *r){
 if(i!=source_save||!r->user)return 0;
 const char *n=KV_SAVED(i>>3);
 int limit=i>=8?OP1_PRESET_TEXT:16;
 if(source_text(1,n,limit)==previous_stamp)return 0;
 int j=0;
 while(j<limit&&n[j]&&n[j]==r->name[j])j++;
 if(!j||j==limit||n[j])return 0;
 /* HK moves snapshot to the engine folder and may append _N. */
 if(!r->name[j])return 1;
 if(r->name[j++]!='_'||j==OP1_PRESET_TEXT||!r->name[j])return 0;
 while(j<OP1_PRESET_TEXT&&r->name[j]){
  if(r->name[j]<'0'||r->name[j]>'9')return 0;
  j++;
 }
 return j<OP1_PRESET_TEXT;
}
static void source_check(int i){
 unsigned bit=1u<<i;
 vcfg *v=&vs[i];
 if(!v->curve&&!v->target&&!v->lo&&v->hi==127){
  source_ready&=~bit;
  return;
 }
 op1_preset_ref r;
 int known=op1_preset_source(i>>3,i&7,&r)>=0;
 uint32_t now=known?source_key(&r):0,old=source_id[i];
 source_id[i]=now;
 if(!(source_ready&bit)){source_ready|=bit;return;}
 if(now==old)return;
 if(known&&source_saved(i,&r)){
  if(source_text(1,r.folder,OP1_PRESET_TEXT)!=source_text(1,"snapshot",9))source_save=-1;
  return;
 }
 if(known&&r.user&&rename_passes&&old==rename_old&&
    rename_folder==source_text(1,r.folder,OP1_PRESET_TEXT))return;
 if(source_save==i)source_save=-1;
 /* The old modulation lock must not write into the new sound. */
 if(lockv.live&&lockv.s==(i&7)&&(lockv.g==2)==(i>=8))lockv.live=0;
 *v=(vcfg){0,127,0,0};
 source_ready&=~bit;
 savev(i);
}
static void source_service(void){
 if(source_save>=0&&CYCLES_NOW()-source_saved_at>3200000000u)source_save=-1;
 int active=vindex();
 /* HK may scan the preset table for a slot without a recorded source.
  * Bound routine polls to once per 10 ms at 400 MHz. */
 uint32_t tick=CYCLES_NOW();
 if(!rename_passes&&active==last_active&&tick-source_poll<4000000u)return;
 last_active=active;
 source_poll=tick;
 source_check(active);
 if(rename_passes){
  for(int i=0;i<16;i++)if(i!=active&&source_id[i]==rename_old)source_check(i);
  if(rename_passes)rename_passes--;
 }else{
  int other=source_next++&15;
  if(other!=active)source_check(other);
 }
}
