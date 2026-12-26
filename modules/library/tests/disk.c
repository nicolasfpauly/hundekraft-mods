/* Real beta 27 FAT implementation, simulated flash files, no device access. */
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
int op1_out_post_set2(void (*fn)(int16_t *,int16_t *));
#include "pair/library/library.c"

static uint8_t image[8192][512];
static int disk_read(void*c,uint32_t l,uint32_t n,uint8_t*out){
    assert(l+n<=8192);memcpy(out,image[l],512*n);return 0;
}
static int disk_write(void*c,uint32_t l,uint32_t n,const uint8_t*in){
    assert(l+n<=8192);memcpy(image[l],in,512*n);return 0;
}
const kn_fat_dev_t kn_img_dev={disk_read,disk_write,0};
static void format(void){
    memset(image,0,sizeof image);
    uint8_t *b=image[0];b[0]=0xeb;b[12]=2;b[13]=1;b[14]=1;b[16]=1;
    b[18]=2;b[20]=32;b[21]=0xf8;b[22]=32;b[510]=85;b[511]=170;
    memset(image[1],255,4);image[1][0]=0xf8;
}
static struct {char path[100];uint8_t data[50000];int n,pos,open;} files[15];
static int lookup(const char*p){
    for(int i=1;i<15;i++)if(!strcmp(files[i].path,p))return i;
    return 0;
}
static int writes,fail_write;
int op1_file_open(const char*p,int flags){
    int f=lookup(p);
    if(!f&&flags&OP1_FILE_CREATE){
        for(f=1;f<15&&files[f].path[0];f++);
        assert(f<15);strcpy(files[f].path,p);files[f].n=0;
    }
    if(!f)return -1;
    assert(!files[f].open);files[f].open=1;files[f].pos=0;return f;
}
int op1_file_close(int f){assert(files[f].open);files[f].open=0;return 0;}
int32_t op1_file_seek(int f,int32_t off,int w){return files[f].pos=(w==2?files[f].n:0)+off;}
int op1_file_read(int f,void*d,int n){
    assert(files[f].open);
    if(n>files[f].n-files[f].pos)return -1;
    memcpy(d,files[f].data+files[f].pos,n);files[f].pos+=n;return n;
}
int op1_file_write(int f,const void*d,int n){
    if(fail_write)return -1;
    assert(files[f].open&&files[f].pos+n<=50000);
    memcpy(files[f].data+files[f].pos,d,n);writes++;
    files[f].pos+=n;files[f].n=files[f].pos;return n;
}
int op1_file_unlink(const char*p){int f=lookup(p);assert(f&&!files[f].open);files[f].path[0]=0;return 0;}
int op1_file_mkdir(const char*p){return 0;}
static unsigned room=100000000;
uint32_t op1_flash_free(void){return room;}
static int scan;
static int mock_open_dir(const char*p){assert(!strcmp(p,RECORD_DIR));scan=1;return 1;}
static void mock_close_dir(void){}
static const char* mock_next(int*t,int*z){
    while(scan<15){
        int i=scan++;
        if(!strncmp(files[i].path,RECORD_DIR "/",sizeof RECORD_DIR)){
            *t=1;*z=files[i].n;return files[i].path+sizeof RECORD_DIR;
        }
    }
    return 0;
}
static char labels[2][65][16];
static char *label(const char*k){return labels[k[0]=='l'][atoi(k+5)];}
int op1_setting_get_str(const char*f,const char*k,char*out,int n){
    snprintf(out,n,"%s",label(k));return strlen(label(k));
}
void op1_setting_set_str(const char*f,const char*k,const char*v){strcpy(label(k),v);}
int32_t op1_setting_get(const char*f,const char*k,int32_t d){return d;}
void op1_setting_set(const char*f,const char*k,int32_t v){}
static void add(const char *path,const void *data,int n){
    int f=op1_file_open(path,OP1_FILE_CREATE);assert(op1_file_write(f,data,n)==n);op1_file_close(f);
}
static void put(const char *path,const void *data,int n){
    assert(!kn_fat_create(&iv,path,&inf));assert(kn_fat_write(&iv,&inf,data,n)==n);
    assert(!kn_fat_close(&iv,&inf));assert(!kn_fat_flush(&iv));
}
static void get(const char *path,void *data,int n){
    assert(!kn_fat_open(&iv,path,&inf));assert(inf.size==n);
    assert(kn_fat_read(&iv,&inf,data,n)==n);assert(!kn_fat_close(&iv,&inf));
}
int main(void){
    format();library_disk(0);assert(!disk_warning);
    for(int k=0;k<3;k++){kn_fat_dir_t d;assert(!kn_fat_opendir(&iv,dx_root[k],&d));}
    static uint8_t pcm[6000],wav[6044],loop[sizeof lh+32000+4],copy[sizeof loop];
    for(int i=0;i<6000;i++)pcm[i]=(uint8_t)(i*71);
    add(LIB_DIR "/1.raw",pcm,6000);strcpy(labels[0][1],"My Clip");
    add(RECORD_DIR "/Live.raw",pcm,6000);
    lh.magic=0x31504f4c;lh.len=4000;lh.bpm=1200;strcpy(lh.label,"original");
    for(int i=0;i<4;i++){lh.counts[i]=1;lh.rows[i].stop=4000;}
    memcpy(loop,&lh,sizeof lh);
    for(int i=0;i<32000;i++)loop[sizeof lh+i]=(uint8_t)(37*i);
    uint32_t crc=~snap_sum(~0u,loop,sizeof loop-4);
    memcpy(loop+sizeof loop-4,&crc,4);
    add(LP_ROOT "/1.loop",loop,sizeof loop);strcpy(labels[1][1],"My Loop");
    library_disk(0);assert(!disk_warning);
    get("/library/clips/My Clip.wav",wav,sizeof wav);assert(!memcmp(wav,"RIFF",4)&&!memcmp(wav+44,pcm,6000));
    get("/library/recordings/Live.wav",wav,sizeof wav);assert(!memcmp(wav+44,pcm,6000));
    get("/library/loops/My Loop.loop",copy,sizeof copy);assert(!memcmp(loop,copy,sizeof loop));
    memset(files,0,sizeof files);memset(labels,0,sizeof labels);
    library_disk(1);assert(!disk_warning);
    assert(!strcmp(labels[0][1],"My Clip")&&!strcmp(labels[1][1],"My Loop"));
    assert(!memcmp(files[lookup(LIB_DIR "/1.raw")].data,pcm,6000));
    assert(!memcmp(files[lookup(RECORD_DIR "/Live.raw")].data,pcm,6000));
    assert(!memcmp(files[lookup(LP_ROOT "/1.loop")].data,loop,sizeof loop));
    int prev=writes;library_disk(1);assert(prev==writes&&!disk_warning);
    assert(!kn_fat_delete(&iv,"/library/clips/My Clip.wav"));
    wav[44]^=1;put("/library/clips/my clip.wav",wav,sizeof wav);
    put("/library/recordings/._Live.wav",wav,sizeof wav);
    library_disk(1);assert(prev==writes&&files[lookup(LIB_DIR "/1.raw")].data[0]==pcm[0]);
    loop[5000]^=1;put("/library/loops/corrupt.loop",loop,sizeof loop);
    library_disk(1);assert(disk_warning&&!lookup(LP_ROOT "/2.loop"));
    format();disk_warning=0;library_disk(1);assert(!disk_warning&&lookup(LP_ROOT "/1.loop"));
    library_disk(0);assert(!disk_warning);
    put("/library/clips/second.wav",wav,sizeof wav);
    room=100;library_disk(1);assert(disk_warning&&!lookup(LIB_DIR "/2.raw"));
    room=100000000;fail_write=1;disk_warning=0;library_disk(1);assert(disk_warning&&!lookup(LIB_DIR "/2.raw"));
    disk_warning=fail_write=0;library_disk(1);assert(!disk_warning&&lookup(LIB_DIR "/2.raw"));
    for(int i=1;i<15;i++)assert(!files[i].open);
    /* Fill every remaining FAT16 cluster except two. The partial export
       must disappear and the existing flash copy must survive. */
    format();disk_warning=0;
    assert(!kn_fat_mount(&iv,&kn_img_dev)&&dx_dir("/library")&&dx_dir(dx_root[0]));
    assert(dx_dir(dx_root[1])&&dx_dir(dx_root[2])&&!kn_fat_flush(&iv));
    memset(image[1]+16,255,32*512-16);
    library_disk(0);assert(disk_warning&&lookup(LIB_DIR "/1.raw"));
    kn_fat_ent_t e;
    assert(kn_fat_stat(&iv,"/library/clips/My Clip.wav",&e)==KN_FAT_E_NOTFOUND);
    assert(!memcmp(files[lookup(LIB_DIR "/1.raw")].data,pcm,sizeof pcm));
    /* Also exercise the HK FAT32 root layout. */
    format();image[0][18]=image[0][22]=0;image[0][36]=64;image[0][44]=2;
    memset(image[1],255,12);disk_warning=0;
    library_disk(0);assert(!disk_warning);
    get("/library/loops/My Loop.loop",copy,sizeof copy);
    assert(!memcmp(copy,files[lookup(LP_ROOT "/1.loop")].data,sizeof copy));
    prev=writes;library_disk(1);assert(writes==prev&&!disk_warning);
    puts("PASS DISK FAT16/FAT32 folders, WAV and four-lane loop round trip, repeat, conflict, CRC, missing folders, low space, full FAT and failed writes");
}
