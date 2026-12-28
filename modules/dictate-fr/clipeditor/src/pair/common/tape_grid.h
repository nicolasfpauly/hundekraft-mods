/* GPL-3.0-or-later with the OP-1 firmware permission.
 * Standard OG R246, HK 3.4 beta 27. Read only. Shift+Stop at 01a57800
 * increments a word modulo four. Both the ruler and Shift+arrows use
 * divisors 1,2,4,8. The fifth division belongs to Clip Editor only.
 * Match the forward grid walk at 01a571c0: single-precision divide,
 * repeated float additions from zero, then truncate to a sample.
 * Use the same R246 soft-float operations on device, including rounding. */
#ifdef OP1_HOST
static unsigned ce_division;
static float ce_tempo=120.0f;
static float ce_div(float a,float b){return a/b;}
static float ce_add(float a,float b){return a+b;}
static int ce_sample(float a){return (int)a;}
#else
#define ce_division (*(volatile const uint32_t*)0x018c17cc)
#define ce_tempo (*(volatile const float*)0x018c1878)
#define ce_div ((float(*)(float,float))0x01aa54c8)
#define ce_add ((float(*)(float,float))0x01aa53ca)
#define ce_sample ((int(*)(float))0x01aa4dbc)
#endif
static int ce_native_grid(void){
 unsigned v=ce_division;
 return v<4?(int)v:0;
}
typedef struct { float step,sum; int index; } ce_ruler;
static ce_ruler ce_begin(void){
 ce_ruler c={0};
 if(tape_src>=0){
  union {float f;uint32_t u;} bpm={ce_tempo};
  // Scaling a normal float by a power of two changes only the exponent.
  if(bpm.u>=0x41f00000u&&bpm.u<=0x43960000u){
   bpm.u+=(uint32_t)lt.grid<<23;
   c.step=ce_div(10584000.0f,bpm.f);
  }
 }
 return c;
}
static int ce_tick(ce_ruler *c,int i){
 if(!c->step)return lt_mark(i);
 while(c->index<i){c->sum=ce_add(c->sum,c->step);++c->index;}
 return ce_sample(c->sum);
}
static int ce_snap(int s){
 ce_ruler c=ce_begin();
 if(!c.step)return lt_mark(lt_index(s));
 int prev=0;
 for(int i=1;;i++){
  int next=ce_tick(&c,i);
  if(next>=s)return next-s<=s-prev?next:prev;
  prev=next;
 }
}
