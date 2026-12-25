#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include "plugins/expression/keyboard.h"
static uint16_t pixels[400*256];
int main(int argc,char **argv){
 int w=argc>1?atoi(argv[1]):320;
 int pad=argc>2?atoi(argv[2]):0;
 assert((w==320||w==376||w==400)&&pad>=0&&pad<24);
 kg_panel raster={pixels,w/2,512,w};
 const uint8_t groups[24]={1,0,1,2,0,0,0,2,0,3,2,0,0,3,0,0,4,0,0,4,0,0,0,0};
 draw_keys(&raster,w,pad,groups,argc>3?atoi(argv[3]):0);
 printf("P6\n%d %d\n255\n",w,w/2);
 for(int y=0;y<w/2;y++)for(int x=0;x<w;x++){
  unsigned c=pixels[(w-1-x)*256+y];
  putchar((c>>11)*255/31);putchar(((c>>5)&63)*255/63);putchar((c&31)*255/31);
 }
}
