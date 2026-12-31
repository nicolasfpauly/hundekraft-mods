/* Main-loop requests. path is copied. Read-only token lookup also works on the display thread. */
#include "../../op1_link.h"
typedef struct {
 uint32_t size,version;
 unsigned (*request)(const char*,int,int,int,int);
 int (*result)(unsigned);
} TempoAPI;
enum { BPM_BACKGROUND, BPM_OPEN, BPM_NEW };
#ifndef BPM_PROVIDER
static const TempoAPI *beat_remote;
static void beat_bind(void){
 beat_remote=op1_link_get("bpm.analysis",1,sizeof(TempoAPI));
 if(beat_remote&&(!beat_remote->request||!beat_remote->result))beat_remote=0;
}
#endif
