/* Flash-only export receipts. Host filenames never specify an unlink target.
 * A generation is armed only after a complete export, consumed before import. */
#define DX_FILES "/yaffs2/user/library"
#define DX_BIN "/yaffs2/user/libtrash"
#define DX_LOG "/yaffs2/user/libsync-v1"
typedef struct {
    uint32_t gen,kind,id,bytes,crc,cluster;
    char path[120],fat[120];
    uint32_t check;
} DxRow;
static DxRow dx;
static int journal=-1;
static uint32_t generation,serial,rows;
static char guard[148];
#ifndef OP1_HOST
extern void kn_log_line(const char *,const char *);
#endif
static const char *dx_reason;
static const char *dx_notice;
static void dx_error(const char *reason,const char *file){
    if(!dx_notice)dx_notice=reason;
    disk_warning=2;
#ifndef OP1_HOST
    kn_log_line("library",reason);
    if(file)kn_log_line("library file",file);
#endif
}
static int guard_dir(const char *dir,int write){
    lib_u(lib_cat(lib_cat(guard,dir),"/.lib"),generation);
    kn_fat_ent_t e;
    if(!write){
        int r=kn_fat_stat(&iv,guard,&e);
        if(r&&r!=KN_FAT_E_NOTFOUND)dx_error("folder read",dir);
        return !r&&!(e.attr&16)&&!e.size;
    }
    if(kn_fat_create(&iv,guard,&inf))return 0;
    return !kn_fat_close(&iv,&inf);
}
static int flash_crc(int fd,uint32_t size,uint32_t *crc,int copy){
    if(op1_file_seek(fd,0,2)!=(int)size||op1_file_seek(fd,0,0))return 0;
    *crc=~0u;
    while(size){
        int m=size>sizeof ib?sizeof ib:size;
        if(!lp_read(fd,ib,m)||(copy>=0&&op1_file_write(copy,ib,m)!=m))return 0;
        *crc=snap_sum(*crc,ib,m);size-=m;
    }
    return 1;
}
static int dx_copy(int src,const char *dst){
    dx_reason="disk space";
    if(op1_flash_free()<dx.bytes+(16u<<20))return 0;
    dx_reason="name conflict";
    int fd=op1_file_open(dst,OP1_FILE_READ);
    if(fd>=0){op1_file_close(fd);return 0;}
    dx_reason="copy open";
    fd=op1_file_open(dst,OP1_FILE_WRITE|OP1_FILE_CREATE);
    if(fd<0)return 0;
    uint32_t sum;
    if(op1_file_seek(fd,0,2)!=0){op1_file_close(fd);return 0;}
    dx_reason="copy write";
    int ok=flash_crc(src,dx.bytes,&sum,fd)&&sum==dx.crc;
    if(op1_file_close(fd)||!ok){op1_file_unlink(dst);return 0;}
    dx_reason="copy verify";
    fd=op1_file_open(dst,OP1_FILE_READ);
    if(fd<0)return 0;
    ok=flash_crc(fd,dx.bytes,&sum,-1)&&sum==dx.crc;
    if(op1_file_close(fd)||!ok){op1_file_unlink(dst);return 0;}
    return 1;
}
static int dx_same(const char *a,const char *b){
    while(*a&&*a==*b){a++;b++;}return *a==*b;
}
static char *dx_leaf(char *s){
    char *p=s;while(*s)if(*s++=='/')p=s;return p;
}
static int dx_archive(int fd){
    char dst[96];
    op1_file_mkdir(DX_BIN);
    char *p=lib_u(lib_cat(dst,DX_BIN "/"),generation);
    p=lib_u(lib_cat(p,"-"),++serial);
    lib_cat(lib_cat(p,"-"),dx_leaf(dx.fat));
    return dx_copy(fd,dst);
}
static int dx_move(int fd,const char *fresh){
    char key[16],path[120],old[48],name[48],check[48];
    int bank=dx.kind==DX_CLIP||dx.kind==DX_LOOP;
    int ext=dx.kind==DX_LOOP?5:4;
    lib_cat(old,dx_leaf(dx.fat));old[blen(old)-ext]=0;
    dx_reason="label changed";
    if(bank){
        dx_slot(dx.kind,dx.id,path,key);
        if(!dx_same(path,dx.path)||op1_setting_get_str(LIB_FEATURE,key,check,sizeof check)<=0||
           !dx_same(check,old))return 0;
    }
    if(fresh){
        dx_reason="rename conflict";
        int n=eligible(fresh)-ext;
        if(n<=0||!dx_equal(fresh+n,dx.kind==DX_LOOP?".loop":".wav")||
           fresh[0]==' '||fresh[n-1]==' '||(bank&&n>LIB_NAME))return 0;
        lib_cat(name,fresh);name[n]=0;
        if(bank){
            for(int i=1;i<=LIB_MAX;i++){
                char other[16];
                if(i==dx.id)continue;
                dx_slot(dx.kind,i,path,other);
                if(op1_setting_get_str(LIB_FEATURE,other,check,sizeof check)>0&&dx_equal(check,name))return 0;
            }
            op1_setting_set_str(LIB_FEATURE,key,name);
            if(op1_setting_get_str(LIB_FEATURE,key,check,sizeof check)==n&&dx_same(check,name))return 1;
            op1_setting_set_str(LIB_FEATURE,key,old);return 0;
        }
        lib_cat(path,dx.path);
        char *p=dx_leaf(path);
        if((p-path)+n+4>=120)return 0;
        lib_cat(lib_cat(p,name),".raw");
        if(!dx_copy(fd,path))return 0;
    }else if(!dx_archive(fd))return 0;
    dx_reason="remove failed";
    if(op1_file_close(fd))return -1;
    if(op1_file_unlink(dx.path))return -1;
    if(bank){
        op1_setting_set_str(LIB_FEATURE,key,"");
        if(op1_setting_get_str(LIB_FEATURE,key,check,sizeof check)>0){
            dx_reason="label reset";return -1;
        }
    }
    return 2;
}
static int dx_apply(int *logfd){
    dx_reason="disk read";
    static char dir[120],fat[120];
    static kn_fat_ent_t e;
    lib_cat(dir,dx.fat);dx_leaf(dir)[-1]=0;
    if(!guard_dir(dir,0))return 1; /* missing or replaced folder */
    int r=kn_fat_stat(&iv,dx.fat,&e);
    if(!r&&dx_same(e.name,dx_leaf(dx.fat)))return 1;
    if(r&&r!=KN_FAT_E_NOTFOUND)return 0;
    kn_fat_dir_t d;
    if(kn_fat_opendir(&iv,dir,&d))return 0;
    char *fresh=0;
    while((r=kn_fat_readdir(&iv,&d,&e))>0){
        if(e.clus!=dx.cluster)continue;
        if((e.attr&0x1e)||!eligible(e.name)||blen(dir)+1+blen(e.name)>=120)return 0;
        dx_path(fat,dir,e.name,"");
        if(kn_fat_open(&iv,fat,&inf))return 0;
        int loop=dx.kind==DX_LOOP;
        int ok=inf.size==dx.bytes+(loop?0:44)&&(loop||take(44));
        uint32_t sum=~0u,left=dx.bytes;
        while(ok&&left){
            unsigned m=left>sizeof ib?sizeof ib:left;
            ok=take(m);if(ok)sum=snap_sum(sum,ib,m);left-=m;
        }
        if(kn_fat_close(&iv,&inf)||!ok||sum!=dx.crc)return 0;
        fresh=e.name;break;
    }
    if(r<0)return 0;
    /* Leave both file handles available for the checked transfer. */
    int closed=op1_file_close(*logfd);
    *logfd=-1;
    dx_reason="source open";
    if(closed)return 0;
    int fd=op1_file_open(dx.path,OP1_FILE_READ);
    if(fd<0)return 0;
    uint32_t sum;
    dx_reason="source changed";
    int result=0;
    if(flash_crc(fd,dx.bytes,&sum,-1)&&sum==dx.crc)result=dx_move(fd,fresh);
    if(result==0||result==1)op1_file_close(fd);
    return result>0;
}
static int dx_record(int kind,int id,const char *src,const char *fat){
    kn_fat_ent_t e;
    if(journal<0||kn_fat_stat(&iv,fat,&e)||!e.clus)return 0;
    dx.gen=generation;dx.kind=kind;dx.id=id;dx.cluster=e.clus;
    lib_cat(dx.path,src);lib_cat(dx.fat,fat);
    dx.check=snap_sum(~0u,&dx,sizeof dx-4);
    if(op1_file_write(journal,&dx,sizeof dx)!=sizeof dx)return 0;
    rows++;return 1;
}
/* Validate the complete journal before allowing even the first change. */
static int dx_read_row(int fd){
    return lp_read(fd,&dx,sizeof dx)&&dx.gen==generation&&
           dx.check==snap_sum(~0u,&dx,sizeof dx-4);
}
static void dx_reconcile(void){
    int fd=op1_file_open(DX_LOG,OP1_FILE_READ);
    if(fd<0){dx_error("index open",0);return;}
    int n=op1_file_seek(fd,0,2);
    if(n<0||n%sizeof dx||n/sizeof dx!=op1_setting_get(LIB_FEATURE,"diskrows",-1))
        dx_error("index size",0);
    serial=0;
    /* A bad index disables the whole batch. An individual conflict does not
       prevent an independent, verified change later in the same session. */
    for(int pass=0;pass<2&&!disk_warning;pass++){
        if(op1_file_seek(fd,0,0)){dx_error("index seek",0);break;}
        for(int off=0;off<n;off+=sizeof dx){
            if(fd<0){
                fd=op1_file_open(DX_LOG,OP1_FILE_READ);
                if(fd<0||op1_file_seek(fd,off,0)!=off){dx_error("index reopen",0);break;}
            }
            if(!dx_read_row(fd)){dx_error("index check",0);break;}
            if(pass&&!dx_apply(&fd)){
                dx_error(dx_reason,dx.fat);
                if(iv.err)break;
            }
        }
    }
    if(fd>=0)op1_file_close(fd);
}
