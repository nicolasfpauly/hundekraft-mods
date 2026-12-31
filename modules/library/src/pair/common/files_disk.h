/* Iterative walk. Only import new PCM files. Reconciliation owns edits. */
static void dx_files(int in){
    static char src[120],dst[120],path[120],fat[120];
    static void *handles[24];
    static kn_fat_dir_t dirs[24];
    static kn_fat_ent_t e;
    int level=0;
    lib_cat(src,DX_FILES);lib_cat(dst,dx_root[DX_FILE]);
    if(in){
        int r=kn_fat_opendir(&iv,dst,dirs);
        if(r){if(r!=KN_FAT_E_NOTFOUND)dx_error("files folder",dst);return;}
        op1_file_mkdir(src);
    }else{
        handles[0]=BOPEN(src);if(!handles[0])return;
    }
    while(level>=0){
        int type=0,size=0;
        const char *s=0;
        if(in){
            int r=kn_fat_readdir(&iv,dirs+level,&e);
            if(r<0)dx_error("files scan",dst);
            if(r>0){
                if(e.attr&0x0e)continue;
                s=e.name;type=e.attr&16?3:1;
            }
        }else s=BNEXT(handles[level],&type,&size);
        if(!s){
            if(!in)BCLOSE(handles[level]);
            if(--level>=0){dx_leaf(src)[-1]=0;dx_leaf(dst)[-1]=0;}
            continue;
        }
        if(s[0]=='.')continue;
        int n=eligible(s);
        if(!n||blen(src)+1+n>=120){dx_error("files name",s);continue;}
        dx_path(path,src,s,"");dx_path(fat,dst,s,"");
        if(type==3){
            if(level==23){dx_error("files depth",fat);continue;}
            if(in){
                if(kn_fat_opendir(&iv,fat,dirs+level+1)){dx_error("files folder",fat);continue;}
                op1_file_mkdir(path);
            }else{
                if(!dx_dir(fat)||!guard_dir(fat,1)||!(handles[level+1]=BOPEN(path))){
                    disk_warning=2;continue;
                }
            }
            level++;lib_cat(src,path);lib_cat(dst,fat);
        }else if(type==1&&in){
            int stem=suffix_audio(s,n);
            if(!stem)continue;
            if(s[0]==' '||s[stem-1]==' '){dx_error("files name",fat);continue;}
            lib_cat(dx_leaf(path)+stem,".raw");
            int fd=op1_file_open(path,OP1_FILE_READ);
            if(fd>=0){op1_file_close(fd);continue;}
            if(kn_fat_open(&iv,fat,&inf)){dx_error("files open",fat);continue;}
            if(!decode(path))dx_error("files import",fat);
            if(kn_fat_close(&iv,&inf))dx_error("files close",fat);
        }else if(type==1&&raw_ext(s,n)){
            lib_cat(dx_leaf(fat)+n-4,".wav");
            int fd=op1_file_open(path,OP1_FILE_READ);
            if(fd<0||!dx_send(fd,fat,0)||!dx_record(DX_FILE,0,path,fat))disk_warning=2;
            if(fd>=0)op1_file_close(fd);
        }
    }
}
static void dx_recovered(void){
    void *d=BOPEN(DX_BIN);
    if(!d)return;
    int type,size;
    const char *s;
    while((s=BNEXT(d,&type,&size))){
        int n=blen(s);
        if(type!=1||n<5||n>76||*s=='.')continue;
        char src[120],dst[120];
        dx_path(src,DX_BIN,s,"");dx_path(dst,"/library/recovered",s,"");
        int fd=op1_file_open(src,OP1_FILE_READ);
        if(fd<0||!dx_dir("/library/recovered")||!dx_send(fd,dst,dx_equal(s+n-5,".loop")))disk_warning=2;
        if(fd>=0)op1_file_close(fd);
    }
    BCLOSE(d);
}
