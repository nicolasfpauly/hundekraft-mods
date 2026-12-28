/* DISK PCM reader. GPL-3.0-or-later with the OP-1 firmware permission.
 * A single callback owns the FAT volume and the conversion buffers. */
#include "../../op1_disk.h"
static kn_fat_t iv;
static kn_fat_file_t inf;
static uint8_t ib[3072];
static int16_t ob[1024];

static uint32_t num(const uint8_t *p,int n,int le){
 uint32_t v=0;
 for(int i=0;i<n;i++)v=v*256+p[le?n-1-i:i];
 return v;
}
static int tag4(const uint8_t*p,const char*s){
 for(int i=0;i<4;i++)if(p[i]!=s[i])return 0;
 return 1;
}
static int take(unsigned n){return kn_fat_read(&iv,&inf,ib,n)==(int)n;}
static int skip_bytes(uint32_t n){
 while(n){unsigned m=n>sizeof ib?sizeof ib:n;if(!take(m))return 0;n-=m;}
 return 1;
}
static int decode(const char *destination){
 if(inf.size<12||inf.size>(72u<<20)||!take(12))return 0;
 int wav=tag4(ib,"RIFF")&&tag4(ib+8,"WAVE"),aifc=tag4(ib+8,"AIFC");
 if(!wav&&!(tag4(ib,"FORM")&&(aifc||tag4(ib+8,"AIFF"))))return 0;
 uint32_t limit=num(ib+4,4,wav);
 if(limit<4||limit>inf.size-8)return 0;
 limit+=8;
 int channels=0,bits=0,le=wav;
 uint32_t hz=0,frames=0,bytes=0;
 for(int i=0;i<128&&inf.pos<=limit-8;i++){
  if(!take(8))return 0;
  uint32_t size=num(ib+4,4,wav),used=0;
  if(size>limit-inf.pos)return 0;
  if(wav&&tag4(ib,"fmt ")){
   if(size<16||!take(16)||num(ib,2,1)!=1)return 0;
   channels=num(ib+2,2,1);hz=num(ib+4,4,1);bits=num(ib+14,2,1);
   if(num(ib+12,2,1)!=channels*(unsigned)(bits/8))return 0;
   used=16;
  }else if(!wav&&tag4(ib,"COMM")){
   used=aifc?22:18;
   if(size<used||!take(used))return 0;
   channels=num(ib,2,0);frames=num(ib+2,4,0);bits=num(ib+6,2,0);
   int exp=(int)num(ib+8,2,0)-16383;
   if(exp<12||exp>17||!(ib[10]&128))return 0;
   hz=num(ib+10,4,0)>>(31-exp);
   le=aifc&&tag4(ib+18,"sowt");
   if(aifc&&!le&&!tag4(ib+18,"NONE")&&!tag4(ib+18,"twos"))return 0;
  }else if(wav&&tag4(ib,"data")){bytes=size;break;}
  else if(!wav&&tag4(ib,"SSND")){
   if(size<8||!take(8))return 0;
   uint32_t off=num(ib,4,0);
   if(off>size-8||!skip_bytes(off))return 0;
   bytes=size-8-off;break;
  }
  if(!skip_bytes(size-used+(size&1)))return 0;
 }
 if((channels!=1&&channels!=2)||(bits!=16&&bits!=24&&bits!=32)||hz<8000||hz>96000)return 0;
 int width=bits/8,stride=channels*width;
 if(wav){if(bytes%stride)return 0;frames=bytes/stride;}
 if(frames<2||frames>90*hz||frames>bytes/stride)return 0;
 uint32_t total=(uint32_t)((uint64_t)frames*44100/hz);
 if(total<2||op1_flash_free()<(16u<<20)+total*2)return 0;
 int fd=op1_file_open(destination,OP1_FILE_WRITE|OP1_FILE_CREATE);
 if(fd<0)return 0;
 if(op1_file_seek(fd,0,2)!=0){op1_file_close(fd);return 0;}
 int prev=0,phase=0,k=0,ok=1;
 uint32_t done=0;
 // Interpolate between consecutive mono frames, carrying phase across blocks.
 for(uint32_t j=0;j<=frames&&ok;j++){
  int v=prev;
  if(j<frames){
   unsigned cap=sizeof ib/stride,at=j%cap;
   if(!at&&!take((frames-j<cap?frames-j:cap)*stride)){ok=0;break;}
   const uint8_t *p=ib+at*stride+(le?width-2:0);
   v=(int16_t)num(p,2,le);
   if(channels==2)v=(v+(int16_t)num(p+width,2,le))/2;
  }
  if(j){
   while(phase<44100&&done<total){
    ob[k++]=prev+(((v-prev)*(phase>>1))/22050);
    phase+=hz;done++;
    if(k==1024||done==total){
     if(op1_file_write(fd,ob,2*k)!=2*k){ok=0;break;}
     k=0;
    }
   }
   phase-=44100;
  }
  prev=v;
 }
 if(op1_file_close(fd)<0||!ok||done!=total){op1_file_unlink(destination);return 0;}
 return 1;
}
static int suffix_audio(const char*s,int n){
 if(n<5)return 0;
 const char *ext=s+n-4;
 if(*ext!='.'&&n>5&&(s[n-1]|32)=='f')ext--;
 return *ext=='.'&&(((ext[1]|32)=='a'&&(ext[2]|32)=='i'&&(ext[3]|32)=='f')||
   (ext==s+n-4&&(ext[1]|32)=='w'&&(ext[2]|32)=='a'&&(ext[3]|32)=='v'))?(int)(ext-s):0;
}
