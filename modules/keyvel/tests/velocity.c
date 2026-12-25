#include <assert.h>
#include <stdio.h>
#include "plugins/keyvel/keyvel_core.h"
int main(void){
 kv_settings soft={8,0,1},hard={8,2,1};
 for(int i=1;i<=16;i++){
  soft.sens=hard.sens=i;
  int fs=kv_fs[i-1];
  assert(kv_map(0,0,&soft)==1&&kv_map(fs,0,&hard)==127);
  assert(kv_map(fs/2,0,&soft)>kv_map(fs/2,0,&hard));
  for(int x=0;x<fs;x+=4){
   assert(kv_map(x,0,&soft)<=kv_map(x+4,0,&soft));
   assert(kv_map(x,0,&hard)<=kv_map(x+4,0,&hard));
  }
 }
 soft.sens=hard.sens=8;
 printf("Half strength, 1..127: soft %d, hard %d\n",kv_map(3072,0,&soft),kv_map(3072,0,&hard));
 soft.sens=10;assert(kv_map(3072,0,&soft)==127);
}
