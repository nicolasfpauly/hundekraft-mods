/* Stock HK 3.4 beta 26+ DISK callback. The FAT image is temporary.
 * Never infer a deletion from a missing name. No tape writes. */
enum { DX_CLIP, DX_REC, DX_LOOP };
static const char *const dx_root[]={
    "/library/clips", "/library/recordings", "/library/loops"
};
static volatile int disk_warning,disk_active,disk_booted;
static char dx_names[LIB_MAX][LIB_NAME+1];
static uint8_t dx_used[LIB_MAX];
static int dx_equal(const char *a,const char *b){
    while(*a&&*b){
        int x=*a++,y=*b++;
        if(x>='A'&&x<='Z')x+=32;
        if(y>='A'&&y<='Z')y+=32;
        if(x!=y)return 0;
    }
    return !*a&&!*b;
}
static void dx_slot(int kind,int id,char *path,char *key){
    if(kind==DX_LOOP){lp_path(path,id);lp_key(key,id);}
    else {lib_path(path,id);lib_key(key,id);}
}
static void dx_path(char *p,const char *dir,const char *name,const char *ext){
    lib_cat(lib_cat(lib_cat(lib_cat(p,dir),"/"),name),ext);
}
static int dx_dir(const char *path){
    int r=kn_fat_mkdir(&iv,path);
    return r==0||r==KN_FAT_E_EXISTS;
}
static int dx_wav(int n){
    static uint8_t h[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,
        1,0,1,0,68,172,0,0,136,88,1,0,2,0,16,0,'d','a','t','a'};
    for(int i=0;i<4;i++){h[4+i]=(n+36)>>(8*i);h[40+i]=n>>(8*i);}
    return kn_fat_write(&iv,&inf,h,44)==44;
}
static int dx_send(int fd,const char *path,int loop){
    int n=op1_file_seek(fd,0,2);
    if(n<4||(!loop&&(n>2*LIB_CB_MAX||(n&1)))||op1_file_seek(fd,0,0)!=0)return 0;
    if(op1_flash_free()<(4u<<20)+(unsigned)n)return 0;
    /* Do not erase a file left on the volume, including a Mac-side addition. */
    if(kn_fat_create(&iv,path,&inf))return 0;
    int ok=loop||dx_wav(n);
    while(ok&&n){
        int m=n>(int)sizeof ib?(int)sizeof ib:n;
        ok=lp_read(fd,ib,m)&&kn_fat_write(&iv,&inf,ib,m)==m;
        n-=m;
    }
    if(kn_fat_close(&iv,&inf)||!ok){kn_fat_delete(&iv,path);return 0;}
    return 1;
}
/* Inventory once per bank. A missing label must never make a used slot free. */
static void dx_bank(int kind,int send){
    char path[64],key[16],dst[64];
    for(int i=0;i<LIB_MAX;i++){
        dx_slot(kind,i+1,path,key);
        char *name=dx_names[i];name[0]=0;
        int len=op1_setting_get_str(LIB_FEATURE,key,name,LIB_NAME+1);
        int fd=op1_file_open(path,OP1_FILE_READ);
        dx_used[i]=fd>=0||len>0;
        if(fd<0)continue;
        if(kind==DX_LOOP){
            if(!lp_header(fd)){disk_warning=2;op1_file_close(fd);continue;}
            if(len<=0){lib_cat(name,lh.label);len=blen(name);}
        }
        if(send){
            dx_path(dst,dx_root[kind],name,kind==DX_LOOP?".loop":".wav");
            if(len<=0||len>LIB_NAME||eligible(name)!=len||!dx_send(fd,dst,kind==DX_LOOP))
                disk_warning=2;
        }
        op1_file_close(fd);
    }
}
static int dx_recordings(const char *find){
    void *d=BOPEN(RECORD_DIR);
    if(!d)return 0;
    int found=0;
    for(int i=0;i<4096;i++){
        int type,size;
        const char *s=BNEXT(d,&type,&size);
        if(!s)break;
        int n=eligible(s);
        if(type!=1||!raw_ext(s,n))continue;
        if(find){if(dx_equal(s,find)){found=1;break;}continue;}
        char path[96],dst[96];
        dx_path(path,RECORD_DIR,s,"");
        dx_path(dst,dx_root[DX_REC],s,"");
        lib_cat(dst+blen(dst)-4,".wav");
        int fd=op1_file_open(path,OP1_FILE_READ);
        if(fd<0||!dx_send(fd,dst,0))disk_warning=2;
        if(fd>=0)op1_file_close(fd);
    }
    BCLOSE(d);
    return found;
}
/* The original four lanes and the map stay together. Validate before publishing. */
static int dx_receive_loop(const char *path){
    if(inf.size<sizeof lh+4||inf.size>sizeof lh+8u*LP_END+4||
       op1_flash_free()<inf.size+(16u<<20)||
       kn_fat_read(&iv,&inf,&lh,sizeof lh)!=(int)sizeof lh||
       !lp_valid_header(inf.size)||!eligible(lh.label))return 0;
    int fd=op1_file_open(path,OP1_FILE_WRITE|OP1_FILE_CREATE);
    if(fd<0)return 0;
    if(op1_file_seek(fd,0,2)!=0){op1_file_close(fd);return 0;}
    int ok=op1_file_write(fd,&lh,sizeof lh)==(int)sizeof lh;
    uint32_t crc=snap_sum(~0u,&lh,sizeof lh),end;
    unsigned left=lh.len*8u;
    while(ok&&left){
        unsigned m=left>sizeof ib?sizeof ib:left;
        ok=take(m)&&op1_file_write(fd,ib,m)==(int)m;
        if(ok)crc=snap_sum(crc,ib,m);
        left-=m;
    }
    ok=ok&&kn_fat_read(&iv,&inf,&end,4)==4&&end==~crc&&op1_file_write(fd,&end,4)==4;
    if(op1_file_close(fd)<0||!ok){op1_file_unlink(path);return 0;}
    return 1;
}
static int dx_receive(int kind,const char *file){
    int n=eligible(file);
    if(!n)return 0;
    int stem=kind==DX_LOOP?(n>5&&dx_equal(file+n-5,".loop")?n-5:0):suffix_audio(file,n);
    if(!stem)return 1;
    if((kind!=DX_REC&&stem>LIB_NAME)||file[0]==' '||file[stem-1]==' ')return 0;
    char path[96],src[96],name[48],key[16];
    for(int j=0;j<stem;j++)name[j]=file[j];
    name[stem]=0;
    int slot=-1;
    if(kind==DX_REC){
        char raw[48];lib_cat(lib_cat(raw,name),".raw");
        dx_path(path,RECORD_DIR,raw,"");
        /* Most entries are unmodified exports. Avoid scanning all takes for each one. */
        int fd=op1_file_open(path,OP1_FILE_READ);
        if(fd>=0){op1_file_close(fd);return 1;}
        if(dx_recordings(raw))return 1;
    }else{
        for(int i=0;i<LIB_MAX;i++){
            if(dx_equal(dx_names[i],name))return 1;
            if(slot<0&&!dx_used[i])slot=i;
        }
        if(slot<0)return 0;
        dx_slot(kind,slot+1,path,key);
    }
    dx_path(src,dx_root[kind],file,"");
    if(kn_fat_open(&iv,src,&inf))return 0;
    int ok=kind==DX_LOOP?dx_receive_loop(path):decode(path);
    kn_fat_close(&iv,&inf);
    if(ok&&slot>=0){
        char verify[LIB_NAME+1];
        op1_setting_set_str(LIB_FEATURE,key,name);
        if(op1_setting_get_str(LIB_FEATURE,key,verify,sizeof verify)!=stem||!dx_equal(verify,name)){
            op1_file_unlink(path);op1_setting_set_str(LIB_FEATURE,key,"");return 0;
        }
        lib_cat(dx_names[slot],name);dx_used[slot]=1;
        if(kind==DX_CLIP)mark_added(slot+1);
    }
    return ok;
}
static void dx_import(int kind){
    static kn_fat_ent_t ent;
    kn_fat_dir_t dir;
    int r=kn_fat_opendir(&iv,dx_root[kind],&dir);
    if(r==KN_FAT_E_NOTFOUND)return;
    if(r){disk_warning=2;return;}
    op1_file_mkdir(kind==DX_REC?RECORD_DIR:kind==DX_CLIP?LIB_DIR:LP_ROOT);
    if(kind!=DX_REC)dx_bank(kind,0);
    for(int i=0;i<4096;i++){
        r=kn_fat_readdir(&iv,&dir,&ent);
        if(!r)return;
        if(r<0)break;
        if(ent.name[0]=='.'||(ent.attr&0x1e))continue;
        if(!dx_receive(kind,ent.name))disk_warning=2;
    }
    disk_warning=2;
}
static void library_disk(int in){
    if(kn_fat_mount(&iv,&kn_img_dev)){disk_warning=2;return;}
    if(!in){
        if(!dx_dir("/library")||!dx_dir(dx_root[DX_CLIP])||
           !dx_dir(dx_root[DX_LOOP])||!dx_dir(dx_root[DX_REC]))disk_warning=2;
    }
    if(lib.job||lp.state||rec.state||lib.dropping)disk_warning=2;
    else if(in){
        dx_import(DX_CLIP);dx_import(DX_REC);dx_import(DX_LOOP);
    }else{
        dx_bank(DX_CLIP,1);dx_recordings(0);dx_bank(DX_LOOP,1);
    }
    if(kn_fat_flush(&iv))disk_warning=2;
}
