/* Keyboard experiments for HK beta 24. GPL-3.0-or-later */
#include "../../op1_synth.h"
#include "../../op1_feature.h"
#define CUI_AAB_W 1
#define CUI_AAB_H 1
#include "../../kbarea/kb_ui.h"
static kb_text tx[8];
static void line4(void *r,int i,const char *a,const char *b,int dim){
 const uint8_t *c=dim?kb_grey:kb_lane[i];
 kb_tset(&tx[i],20,a,c); kb_tset(&tx[4+i],18,b,c);
 kb_tdraw(r,&tx[i],31<<10,(17+31*i)<<10);
 kb_tdraw(r,&tx[i+4],205<<10,(19+31*i)<<10);
}
static const char *digits3(char *s,int x){
 int i=0;
 if(x>=100)s[i++]='0'+x/100;
 if(x>=10)s[i++]='0'+x/10%10;
 s[i++]='0'+x%10;s[i]=0;return s;
}
