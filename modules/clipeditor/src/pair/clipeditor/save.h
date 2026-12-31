/* In-place edit, main loop only. Render to a separate file before touching the
 * source, including for reverse and time changes. Files are mono PCM16. */
#define CE_NEW "/yaffs2/user/ce-render.tmp"
#define CE_OLD "/yaffs2/user/ce-original.bak"
#define CE_WRITE (OP1_FILE_WRITE|OP1_FILE_CREATE|OP1_FILE_TRUNC)
static char ce_path[120];
static int ce_bank,ce_first,ce_dest,ce_span,ce_row,ce_count,ce_pos,ce_fd=-1,ce_own_edit;
static volatile int ce_meter;
static uint32_t ce_done_at;
static volatile int ce_drop;
static int ce_new_owned,ce_old_owned;
static uint32_t ce_sum,ce_old_sum;

static int ce_prefix(const char *s,const char *prefix){
    while(*prefix)if(*s++!=*prefix++)return 0;
    return 1;
}
static int raw_ext(const char*s,int n){
    return n>4&&s[n-4]=='.'&&(s[n-3]|32)=='r'&&(s[n-2]|32)=='a'&&(s[n-1]|32)=='w';
}
static int ce_writable(const char *path){
    int n=blen(path);
    return n<120 && raw_ext(path,n) &&
        (ce_prefix(path,LIB_DIR "/")||ce_prefix(path,"/yaffs2/user/library/")||
         ce_prefix(path,"/yaffs2/user/recording/"));
}
static int ce_close(int *f){
    int fd=*f;*f=-1;return fd<0||op1_file_close(fd)>=0;
}
static void ce_discard(void){
    ce_meter=0;ce_drop=0;
    ce_close(&ce_fd);
    if(ce_new_owned)op1_file_unlink(CE_NEW);
    if(ce_old_owned)op1_file_unlink(CE_OLD);
    ce_new_owned=ce_old_owned=0;
    if(lib.job==LJ_REPLACE)lib.job=LJ_NONE;
    if(lib.cmd==LC_REPLACE)lib.cmd=LC_NONE;
}
static int ce_read(int fd,int16_t *buf,int samples){
    int left=samples*2;
    while(left){
        int n=op1_file_read(fd,(uint8_t *)buf+samples*2-left,left);
        if(n<=0||n>left)return 0;
        left-=n;
    }
    return 1;
}
static uint32_t ce_hash(uint32_t h,const int16_t *s,int n){
    for(int i=0;i<n;i++)h=(h^(uint16_t)s[i])*16777619u;
    return h;
}
static int ce_block(int n){return n>TE_STEP?TE_STEP:n;}
static int ce_verify(const char *path,int len,uint32_t expected){
    int fd=op1_file_open(path,OP1_FILE_READ);
    if(fd<0)return 0;
    uint32_t h=0;
    int ok=op1_file_seek(fd,0,2)==len*2&&op1_file_seek(fd,0,0)==0;
    while(ok&&len){
        int n=ce_block(len);ok=ce_read(fd,te.buf,n);
        if(ok)h=ce_hash(h,te.buf,n);
        len-=n;
    }
    return ce_close(&fd)&&ok&&h==expected;
}
static int ce_idle(void){
    return edit_phase==2&&te.t==EDIT_TRACK&&!edit_failed&&!edit_return&&!te_busy()&&
        !op1_tape_transport()&&!op1_tape_stefan()&&ce_bank==op1_tape_current();
}
static const char *ce_bounds(void){
    if(tape_src<0)return ce_writable(ce_path)?0:"shift green: copy";
    if(lib.len<0xdc8)return "clip too short";
    if(ce_first<0||ce_span>0xf23fa0-ce_first)return "tape end";
    ce_count=op1_tape_clips_get(tape_src,stage,512);ce_row=-1;
    if(ce_count<1||ce_count>512)return "clip changed";
    for(int i=0;i<ce_count;i++){
        if(stage[i].start==tape_base&&stage[i].stop==tape_base+edit_len&&ce_row<0)ce_row=i;
        else if(stage[i].stop>ce_first&&stage[i].start<ce_first+ce_span)return "clip overlap";
    }
    return ce_row<0?"clip changed":0;
}
static const char *ce_start(void){
    if(!ce_idle()||lib.job||!te.buf)return "editor busy";
    lib.len=lt_length();
    if(lib.len<2||lib.len>LIB_CB_MAX||edit_len>LIB_CB_MAX)return "max 90 s";
    // Snapshot the union for one undo operation, including both margins.
    ce_dest=tape_src>=0?tape_base+lt_in():0;
    ce_first=ce_dest<tape_base?ce_dest:tape_base;
    int end=ce_dest+lib.len;
    if(end<tape_base+edit_len)end=tape_base+edit_len;
    ce_span=tape_src>=0?end-ce_first:edit_len;
    const char *err=ce_bounds();if(err)return err;
    if(op1_flash_free()<(uint32_t)(ce_span*2+lib.len*2)+0x100000u)return "no room";
    int old=op1_file_open(CE_OLD,OP1_FILE_READ);
    if(old>=0){ce_close(&old);return "backup exists";}
    ce_fd=op1_file_open(CE_NEW,CE_WRITE);
    if(ce_fd<0)return "cannot render";
    ce_new_owned=1;ce_pos=0;ce_sum=ce_old_sum=0;lib.job=LJ_REPLACE;
    ce_meter=1;op1_screen_redraw();return 0;
}
/* The area outside the original must be free of both clip rows and audio. */
static const char *ce_backup(void){
    if(tape_src>=0&&op1_tape_flush()<0)return "tape busy";
    ce_fd=op1_file_open(CE_OLD,CE_WRITE);
    if(ce_fd<0)return "backup failed";
    ce_old_owned=1;ce_pos=0;return 0;
}
static const char *ce_backup_block(void){
    int length=tape_src>=0?ce_span:edit_len;
    int n=ce_block(length-ce_pos);
    if(tape_src>=0){
        if(op1_tape_read(tape_src,ce_first+ce_pos,n,te.buf)!=n)return "read failed";
        for(int i=0;i<n;i++){
            int at=ce_first+ce_pos+i;
            if((at<tape_base||at>=tape_base+edit_len)&&te.buf[i])return "audio present";
        }
    }else if(!te_io_read(EDIT_TRACK,ce_pos,te.buf,n))return "read failed";
    if(op1_file_write(ce_fd,te.buf,n*2)!=n*2)return "backup failed";
    ce_old_sum=ce_hash(ce_old_sum,te.buf,n);ce_pos+=n;
    return 0;
}
static int ce_copy_file(const char *src,int len,uint32_t sum){
    int in=op1_file_open(src,OP1_FILE_READ);
    if(in<0)return 0;
    int out=op1_file_open(ce_path,CE_WRITE),ok=out>=0;
    for(int pos=0;ok&&pos<len;){
        int n=ce_block(len-pos);
        ok=ce_read(in,te.buf,n)&&op1_file_write(out,te.buf,n*2)==n*2;
        pos+=n;
    }
    int closed=ce_close(&out);ce_close(&in);
    return ok&&closed&&ce_verify(ce_path,len,sum);
}
static int ce_apply_tape(const char *src,int len,int offset){
    int in=op1_file_open(src,OP1_FILE_READ);
    if(in<0)return 0;
    int ok=1;
    for(int pos=0;pos<ce_span&&ok;){
        int n=ce_block(ce_span-pos);
        int first=clampi(offset-pos,0,n),last=clampi(offset+len-pos,first,n);
        for(int i=0;i<first;i++)te.buf[i]=0;
        if(last>first&&!ce_read(in,te.buf+first,last-first)){ok=0;break;}
        for(int i=last;i<n;i++)te.buf[i]=0;
        ok=op1_tape_restore(tape_src,ce_first+pos,n,te.buf)==n;
        pos+=n;
    }
    ce_close(&in);return ok;
}
static const char *ce_commit(void){
    if(!ce_verify(CE_OLD,tape_src>=0?ce_span:edit_len,ce_old_sum)||
       !ce_verify(CE_NEW,lib.len,ce_sum))return "verify failed";
    if(!ce_idle())return "save cancelled";
    const char *err=ce_bounds();if(err)return err;
    int ok=0,recovered=1;
    if(tape_src>=0){
        int end=ce_first+ce_span;
        ce_own_edit=1;
        if(op1_tape_tool_edit(tape_src,ce_first,end,1)<0){ce_own_edit=0;return "tape busy";}
        ok=ce_apply_tape(CE_NEW,lib.len,ce_dest-ce_first);
        if(ok&&(ce_dest!=tape_base||lib.len!=edit_len)){
            stage[ce_row].start=ce_dest;
            stage[ce_row].stop=ce_dest+lib.len;
            ok=op1_tape_clips_set(tape_src,stage,ce_count)==0;
            if(!ok){
                stage[ce_row].start=tape_base;
                stage[ce_row].stop=tape_base+edit_len;
                /* R246 can reject a row after clearing its pool. Restore only
                 * if the old boundaries are no longer present. */
                op1_tape_clip *check=(op1_tape_clip *)te.ubuf;
                int changed=op1_tape_clips_get(tape_src,check,512)!=ce_count;
                for(int i=0;!changed&&i<ce_count;i++)
                    changed=stage[i].start!=check[i].start||stage[i].stop!=check[i].stop;
                if(changed)recovered=op1_tape_clips_set(tape_src,stage,ce_count)==0;
            }
        }
        if(!ok)recovered=ce_apply_tape(CE_OLD,ce_span,0)&&recovered;
        op1_tape_tool_edit(tape_src,ce_first,end,0);ce_own_edit=0;
        if(ok)op1_tape_notes_stale(1<<tape_src);
    }else{
        if(!ce_verify(ce_path,edit_len,ce_old_sum))return "clip changed";
        if(!ce_close(&edit_fd)){edit_failed=1;return "close failed";}
        ok=ce_copy_file(CE_NEW,lib.len,ce_sum);
        if(!ok){
            recovered=ce_copy_file(CE_OLD,edit_len,ce_old_sum);
            if(recovered)edit_fd=op1_file_open(ce_path,OP1_FILE_READ);
            if(edit_fd<0)edit_failed=1;
        }
    }
    if(!recovered){ce_old_owned=0;edit_failed=1;return "keep ce-original.bak";}
    return ok?0:"not saved";
}
static void ce_replace_step(void){
    const char *err=0;
    if(!ce_idle())err="save cancelled";
    else if(!ce_old_owned){
        int n=lib.len-ce_pos;if(n>2048)n=2048;
        if(!lt_render(te.buf,ce_pos,n)||op1_file_write(ce_fd,te.buf,n*2)!=n*2)err="render failed";
        else{
            ce_sum=ce_hash(ce_sum,te.buf,n);ce_pos+=n;
            ce_meter=1+ce_pos*59/lib.len;
            if(ce_pos<lib.len)return;
            if(!ce_close(&ce_fd))err="render failed";
            else err=ce_backup();
            if(!err)return;
        }
    }else{
        err=ce_backup_block();
        if(!err)ce_meter=60+ce_pos*39/(tape_src>=0?ce_span:edit_len);
        if(!err&&ce_pos<(tape_src>=0?ce_span:edit_len))return;
        if(!err&&!ce_close(&ce_fd))err="backup failed";
        if(!err)err=ce_commit();
    }
    ce_discard();
    if(!err||edit_failed)edit_back();
    if(err)op1_toast(err);else {ce_done_at=CYCLES();ce_meter=101;}op1_screen_redraw();
}
