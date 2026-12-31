/* Real beta 32 FAT implementation, simulated flash files, no device access. */
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
int op1_out_post_set2(void (*fn)(int16_t *,int16_t *));
#include "pair/library/library.c"

static uint8_t image[8192][512];
static int fail_reads;
static int disk_read(void*c,uint32_t l,uint32_t n,uint8_t*out){
    if(fail_reads){fail_reads--;return 1;}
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
static struct {char path[120];uint8_t data[50000];int n,pos,open;} files[96];
static int lookup(const char*p){
    for(int i=1;i<96;i++)if(!strcmp(files[i].path,p))return i;
    return 0;
}
void op1_toast(const char *s){(void)s;}
static int writes,fail_write,limit_handles,fail_unlink;
int op1_file_open(const char*p,int flags){
    if(limit_handles){
        int opened=0;
        for(int i=1;i<96;i++)opened+=files[i].open;
        if(opened>=limit_handles)return -1;
    }
    int f=lookup(p);
    if(!f&&flags&OP1_FILE_CREATE){
        for(f=1;f<96&&files[f].path[0];f++);
        assert(f<96);strcpy(files[f].path,p);files[f].n=0;
    }
    if(!f)return -1;
    if(flags&OP1_FILE_TRUNC)files[f].n=0;assert(!files[f].open);files[f].open=1;files[f].pos=0;return f;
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
int op1_file_unlink(const char*p){if(fail_unlink)return -1;int f=lookup(p);assert(f&&!files[f].open);files[f].path[0]=0;return 0;}
int op1_file_mkdir(const char*p){return 0;}
static unsigned room=100000000;
uint32_t op1_flash_free(void){return room;}
static int scan[24],depth;
static char dirs_mock[24][120];
static int mock_open_dir(const char*p){
    strcpy(dirs_mock[depth],p);scan[depth++]=1;return depth;
}
static void mock_close_dir(void){assert(depth>0);depth--;}
static const char* mock_next(int*t,int*z){
    const char *dir=dirs_mock[depth-1];
    int n=strlen(dir);
    while(scan[depth-1]<96){
        int i=scan[depth-1]++;
        if(!strncmp(files[i].path,dir,n)&&files[i].path[n]=='/'){
            char *s=files[i].path+n+1;
            if(strchr(s,'/')){
                if(!strcmp(dir,DX_FILES)){scan[depth-1]=96;*t=3;return "PO35";}
                continue;
            }
            *t=1;*z=files[i].n;return s;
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
static int gen,ready,expected_rows;
int32_t op1_setting_get(const char*f,const char*k,int32_t d){
    return !strcmp(k,"diskgen")?gen:!strcmp(k,"diskready72")?ready:!strcmp(k,"diskrows")?expected_rows:d;
}
void op1_setting_set(const char*f,const char*k,int32_t v){
    if(!strcmp(k,"diskgen"))gen=v;
    if(!strcmp(k,"diskready72"))ready=v;
    if(!strcmp(k,"diskrows"))expected_rows=v;
}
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
/* Emulate Finder changing a FAT16 directory entry without moving audio. */
static void rename_entry(const char *from,const char *to){
    kn_fat_ent_t a,b;
    assert(!kn_fat_stat(&iv,from,&a));
    assert(!kn_fat_create(&iv,to,&inf)&&!kn_fat_close(&iv,&inf));
    assert(!kn_fat_stat(&iv,to,&b)&&!kn_fat_flush(&iv));
    uint8_t *src=image[a.lba]+a.off,*dst=image[b.lba]+b.off;
    memcpy(dst+26,src+26,6);src[0]=0xe5;
    assert(!kn_fat_mount(&iv,&kn_img_dev));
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
    ready=0;memset(files,0,sizeof files);memset(labels,0,sizeof labels);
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
    for(int i=1;i<96;i++)assert(!files[i].open);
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
    add(DX_FILES "/PO35/Kick.raw",pcm,sizeof pcm);
    format();library_disk(0);assert(!disk_warning&&ready);
    get("/library/files/PO35/Kick.wav",wav,sizeof wav);assert(!memcmp(wav+44,pcm,sizeof pcm));
    library_disk(0);assert(!disk_warning&&ready);
    assert(!kn_fat_delete(&iv,"/library/clips/My Clip.wav"));assert(!kn_fat_flush(&iv));
    library_disk(1);assert(!disk_warning&&!lookup(LIB_DIR "/1.raw")&&!ready);
    library_disk(1);assert(!disk_warning&&!lookup(LIB_DIR "/1.raw"));
    format();library_disk(0);assert(!disk_warning);
    assert(kn_fat_stat(&iv,"/library/recovered",&e)==KN_FAT_E_NOTFOUND&&!legacy_scan(0));
    assert(!kn_fat_delete(&iv,"/library/files/PO35/Kick.wav"));assert(!kn_fat_flush(&iv));
    fail_unlink=1;library_disk(1);assert(disk_warning&&lookup(DX_FILES "/PO35/Kick.raw"));
    fail_unlink=disk_warning=0;
    format();library_disk(0);assert(!disk_warning);
    assert(!kn_fat_delete(&iv,"/library/files/PO35/Kick.wav"));
    char guardname[100];snprintf(guardname,sizeof guardname,"/library/files/PO35/.lib%d",gen);
    assert(!kn_fat_delete(&iv,guardname));assert(!kn_fat_delete(&iv,"/library/files/PO35"));
    assert(!kn_fat_flush(&iv));library_disk(1);assert(!disk_warning&&lookup(DX_FILES "/PO35/Kick.raw"));
    format();library_disk(0);assert(!disk_warning);
    put("/library/files/PO35/Snare.wav",wav,sizeof wav);
    library_disk(1);assert(!disk_warning&&lookup(DX_FILES "/PO35/Snare.raw"));
    assert(!memcmp(files[lookup(DX_FILES "/PO35/Snare.raw")].data,pcm,sizeof pcm));
    for(int i=1;i<96;i++)assert(!files[i].open);
    assert(!depth);
    format();library_disk(0);assert(!disk_warning&&ready);
    rename_entry("/library/files/PO35/Kick.wav","/library/files/PO35/Bass.wav");
    rename_entry("/library/clips/second.wav","/library/clips/Third.wav");
    rename_entry("/library/loops/My Loop.loop","/library/loops/Beat.loop");
    rename_entry("/library/recordings/Live.wav","/library/recordings/Take.wav");
    library_disk(1);assert(!disk_warning&&!ready);
    assert(!strcmp(labels[0][2],"Third")&&!strcmp(labels[1][1],"Beat"));
    assert(!lookup(DX_FILES "/PO35/Kick.raw")&&lookup(DX_FILES "/PO35/Bass.raw"));
    assert(!lookup(RECORD_DIR "/Live.raw")&&lookup(RECORD_DIR "/Take.raw"));
    assert(!memcmp(files[lookup(DX_FILES "/PO35/Bass.raw")].data,pcm,sizeof pcm));
    format();library_disk(0);assert(!disk_warning&&ready);
    assert(!kn_fat_delete(&iv,"/library/files/PO35/Bass.wav")&&!kn_fat_flush(&iv));
    files[lookup(DX_FILES "/PO35/Bass.raw")].data[5]^=1;
    library_disk(1);assert(disk_warning&&lookup(DX_FILES "/PO35/Bass.raw"));
    disk_warning=0;format();library_disk(0);assert(ready&&!disk_warning);
    assert(!kn_fat_delete(&iv,"/library/clips/Third.wav")&&!kn_fat_flush(&iv));
    int j=lookup(DX_LOG);assert(j&&files[j].n>sizeof dx);
    files[j].data[files[j].n-1]^=1;
    library_disk(1);assert(disk_warning&&!ready&&lookup(LIB_DIR "/2.raw"));
    disk_warning=0;format();library_disk(0);assert(ready&&!disk_warning);
    assert(!kn_fat_delete(&iv,"/library/files/PO35/Snare.wav")&&!kn_fat_flush(&iv));
    library_disk(1);assert(!disk_warning&&!lookup(DX_FILES "/PO35/Snare.raw"));
    format();library_disk(0);assert(!disk_warning);
    assert(kn_fat_stat(&iv,"/library/recovered",&e)==KN_FAT_E_NOTFOUND&&!legacy_scan(0));
    add(DX_BIN "/2-1-old clip.wav",pcm,sizeof pcm);
    add(DX_BIN "/5-2-old.loop",loop,sizeof loop);
    add(DX_BIN "/unrelated.wav",pcm,sizeof pcm);
    lib.on=1;lib.page=LP_LIST;
    purge_offer();assert(purge_state==P_ASK&&purge_count==2);
    op1_input press={.type=OP1_IN_KEY,.code=6,.pressed=1,.shift=1};
    assert(purge_input(&press)&&purge_state==P_ASK);
    press.pressed=0;purge_input(&press);
    purge_drawn=1;press.pressed=1;press.shift=0;
    assert(purge_input(&press)&&purge_state==P_ASK);
    press.pressed=0;purge_input(&press);
    press.pressed=1;press.code=7;purge_input(&press);purge_step();
    assert(!purge_state&&legacy_scan(0)==2);
    press.pressed=0;purge_input(&press);
    purge_seen=0;purge_offer();purge_drawn=1;
    press.code=6;press.pressed=1;press.shift=1;
    assert(purge_input(&press)&&purge_state==P_ERASE);
    purge_step();purge_step();
    assert(!purge_state&&!legacy_scan(0)&&lookup(DX_BIN "/unrelated.wav"));
    assert(lookup(DX_FILES "/PO35/Bass.raw"));
    purge_seen=0;purge_offer();assert(!purge_state);
    lib.on=0;
    puts("PASS permanent delete, no archive, explicit prompt, cancel and targeted purge");
    /* Workbench geometry. Same basenames at root and inside PO35. */
    for(int fault=0;fault<2;fault++){
        format();memset(files,0,sizeof files);memset(labels,0,sizeof labels);
        disk_warning=ready=0;limit_handles=2;
        char tmp[120];
        for(int i=1;i<=7;i++){
            lib_path(tmp,i);add(tmp,pcm,sizeof pcm);
            snprintf(labels[0][i],16,"clip %d",i);
        }
        for(int i=0;i<10;i++){
            snprintf(tmp,sizeof tmp,DX_FILES "/%d sample_01.raw",786+i);
            add(tmp,pcm,sizeof pcm);
        }
        for(int i=0;i<31;i++){
            snprintf(tmp,sizeof tmp,DX_FILES "/PO35/%d sample_01.raw",786+i);
            add(tmp,pcm,sizeof pcm);
        }
        library_disk(0);assert(!disk_warning&&ready&&expected_rows==48);
        assert(!kn_fat_delete(&iv,"/library/clips/clip 1.wav"));
        assert(!kn_fat_delete(&iv,"/library/clips/clip 2.wav"));
        assert(!kn_fat_delete(&iv,"/library/files/788 sample_01.wav"));
        assert(!kn_fat_delete(&iv,"/library/files/794 sample_01.wav"));
        assert(!kn_fat_flush(&iv));
        if(fault)files[lookup(LIB_DIR "/1.raw")].data[3]^=1;
        library_disk(1);
        assert(!!disk_warning==fault&&!!lookup(LIB_DIR "/1.raw")==fault);
        if(fault)assert(dx_notice&&!strcmp(dx_notice,"source changed"));
        assert(!lookup(LIB_DIR "/2.raw")&&!lookup(DX_FILES "/788 sample_01.raw"));
        assert(!lookup(DX_FILES "/794 sample_01.raw")&&lookup(DX_FILES "/790 sample_01.raw"));
        for(int i=0;i<31;i++){
            snprintf(tmp,sizeof tmp,DX_FILES "/PO35/%d sample_01.raw",786+i);
            assert(lookup(tmp)&&!memcmp(files[lookup(tmp)].data,pcm,sizeof pcm));
        }
        for(int i=1;i<96;i++)assert(!files[i].open);
    }
    for(int fault=0;fault<4;fault++){
        format();disk_warning=ready=0;memset(files,0,sizeof files);memset(labels,0,sizeof labels);
        add(DX_FILES "/sample.raw",pcm,sizeof pcm);
        library_disk(0);assert(!disk_warning&&ready);
        assert(!kn_fat_delete(&iv,"/library/files/sample.wav")&&!kn_fat_flush(&iv));
        if(fault==0)fail_reads=2;
        if(fault==1||fault==3)fail_reads=3;
        if(fault==2)image[0][510]=0;
        library_disk(1);
        if(fault){
            assert(disk_warning&&ready==gen&&lookup(DX_FILES "/sample.raw"));
            assert(!strcmp(dx_notice,fault==2?"disk format":"disk read"));
            image[0][510]=85;
            if(fault==3){
                fail_reads=3;library_disk(0);
                assert(!ready&&disk_warning);
                disk_warning=0;library_disk(1);
                assert(lookup(DX_FILES "/sample.raw"));continue;
            }
            library_disk(1); /* HK calls again before the old warning is shown */
        }
        assert(!disk_warning&&!ready&&!lookup(DX_FILES "/sample.raw"));
        add(DX_FILES "/sample.raw",pcm,sizeof pcm);
        library_disk(1);assert(lookup(DX_FILES "/sample.raw"));
    }
    puts("PASS transient IO, failed mount then retry, invalid FAT, stale session and replay");
    puts("PASS 48 WAVs, mixed deletes with two handles, first conflict isolated, 31 nested files unchanged");
    puts("PASS corrupt final receipt blocks all deletes, nested sample removal");
    puts("PASS rename all banks and nested samples, changed flash protected");
    puts("PASS Files nested import, repeated export, failed unlink, missing folder, repeated sync");
    puts("PASS DISK FAT16/FAT32 folders, WAV and four-lane loop round trip, repeat, conflict, CRC, missing folders, low space, full FAT and failed writes");
}
