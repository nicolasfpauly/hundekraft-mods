/* NFP / OP-1 OG · GPL-3.0-or-later with OP-1 firmware permission.
   Derived from pcppcp (op1r) and Hundekraft TapeEdit. */
#include "../common/base.h"

static int ensure_audio(void){
 if(!hooked)hooked=library?library->ensure_audio():!op1_out_post_set2(out_post);
 return hooked;
}

static int local_busy(void){
 return te.t>=0||edit_phase||direct_edit||lift_pending||lift_chord||req||lib.job||lib.cmd||lib_save_pending||lib.dropping||te_retiring;
}
static void edit_back(void);
#include "save.h"
#include "../common/neighbours.h"
#include "tape_controls.h"
// Lift in the editor owns the rendered selection. Tape Lift belongs to Library.
enum { CE_LIFT_MS=SAVE_AT_MS, CE_WAIT=1, CE_CONSUME=2 };
static volatile int edit_lift;
static uint32_t edit_lift_at;
static volatile int render_hold,render_long,render_id,render_cancel;
static unsigned render_elapsed(void){return (uint32_t)(CYCLES()-edit_lift_at)/400000u;}
static void render_reset(void){render_hold=render_long=render_id=render_cancel=0;}
static void edit_cleanup(void)
{
    render_reset();edit_lift=0;mark_command=0;ce_discard();
    lt_release();
    if(te.t==EDIT_TRACK)te_close();
    if(edit_fd>=0){op1_file_close(edit_fd);edit_fd=-1;}
    if(lib.job==LJ_LIFT){if(lift_stage)te_free(lift_stage);lift_stage=0;lib.job=LJ_NONE;lib.slot=0;}
    tape_src=-1;edit_phase=0;edit_failed=0;edit_request=0;edit_return=0;staging=0;
}
static void edit_back(void)
{
    if(tape_src>=0){edit_cleanup();op1_screen_redraw();return;}
    edit_cleanup();if(library)library->back();op1_screen_redraw();
}
static int open_file(const char*path,int samples){
 if(!path||local_busy()||op1_tape_transport()!=OP1_TAPE_STOPPED||op1_tape_stefan()){op1_toast("editor busy");return 0;}
 if(!ensure_audio()){op1_toast("preview unavailable");return 0;}
 if(blen(path)>=120)return 0;
 lib_cat(ce_path,path);ce_bank=op1_tape_current();
 edit_len=samples;
    if(edit_len<2||edit_len>LIB_CB_MAX){op1_toast("invalid length");return 0;}
    edit_fd=op1_file_open(path,OP1_FILE_READ);
    if(edit_fd<0){op1_toast("file unavailable");return 0;}
    if(op1_file_seek(edit_fd,0,2)!=edit_len*2){
        op1_file_close(edit_fd);edit_fd=-1;op1_toast("clip size changed");return 0;
    }
    edit_failed=0;edit_n=1;edit_rows[0]=(te_span){0,edit_len};
    int e=te_open(EDIT_TRACK,0);
    if(e){edit_cleanup();op1_toast(e==1?"empty clip":"no memory");return 0;}

 clip_profile();lt_reset();edit_phase=2;op1_screen_redraw();return 1;
}
static int open_tape(int bank,int track,int head){
 if(local_busy())return 0;
 lift_bank=bank;lift_track=track;lift_head=head;direct_edit=1;return 1;
}
static const EditorAPI api={sizeof api,1,local_busy,open_file,out_post,open_tape};
static void tape_start(void){
    int32_t a,b;
    if(op1_tape_transport()!=OP1_TAPE_STOPPED){op1_toast("stop tape first");return;}
    if(op1_tape_stefan()){op1_toast("not in stefan");return;}
    if(te.t>=0||edit_phase||lib.job||lib.dropping||lib_save_pending){op1_toast("editor busy");return;}
    if(op1_tape_current()!=lift_bank||op1_tape_track()!=lift_track){op1_toast("track changed");return;}
    if(!lib_clip_at(lift_track,lift_head,&a,&b)||b-a<2){op1_toast("no clip here");return;}
    int current=op1_tape_pos_get();
    if(current<a||current>=b){op1_toast("clip changed");return;}
    lift_head=current;
    edge_init(a,b,ce_row_count);
    if(!hooked)hooked=ensure_audio();
    if(!hooked){op1_toast("preview unavailable");return;}
    ce_bank=lift_bank;tape_src=lift_track;tape_base=a;edit_len=b-a;
    edit_failed=0;edit_n=1;edit_rows[0]=(te_span){0,edit_len};
    if(te_open(EDIT_TRACK,0)){edit_cleanup();op1_toast("no memory");return;}
    clip_profile();lt_reset();lt.grid=ce_native_grid();ce_mark_count=clampi(op1_tape_markers_get(ce_marks,32),0,32);te.head=lift_head-a;lt.positioned=1;edit_phase=2;op1_screen_redraw();
}
static uint8_t tape_held;
static void edit_service(void)
{
    if(direct_edit){direct_edit=0;tape_start();}

    if(edit_return){edit_back();return;}
    if(edit_phase&&edit_failed&&!lib.job&&!lib_save_pending){
        edit_back();op1_toast("clip read failed");
    }
}
/* ---- key side (KeyHandler) ---- */
static volatile uint8_t pend;                           /* main loop: a tool: 1 trim, 2 cut, 0x10 + job */
static uint8_t taken[0x40];
static volatile uint32_t stale_at;                      /* tape + left / right (undo) was pressed: look again */
static int32_t acc[4];
static int32_t col(void) { int32_t c = te.vlen / 300; return c < 1 ? 1 : c; }
static void follow(int32_t s)                           /* keep s in view */
{
    if (s < te.v0) te.v0 = s; else if (s >= te.v0 + te.vlen) te.v0 = s - te.vlen + 1;
    if (te.v0 < te.a0) te.v0 = te.a0;
    if (te.v0 + te.vlen > te.a1) te.v0 = te.a1 - te.vlen;
}
static void fit_markers(void)
{
    int width=te.s1-te.s0, full=te.a1-te.a0;
    if(width<1||full<1)return;
    int minimum=full<300?full:300;
    if(te.manual_max && width>minimum){
        follow(te.last?te.s1-1:te.s0);
        return;
    }
    te.vlen=width<minimum?minimum:width;
    int pos=te.s0-(te.vlen-width)/2;
    te.v0=pos<te.a0?te.a0:pos>te.a1-te.vlen?te.a1-te.vlen:pos;
}
static int is_ours(int c) { return (c >= 0x06 && c <= 0x0C) || (c >= 0x21 && c <= 0x25) || (c >= 0x3B && c <= 0x3E); }
static void key_open(int code, int sh)
{
    switch (code) {
    case 0x22: case 0x3E: te_play_key(); break;                  /* PLAY / red push */
    case 0x23: te_stop_key(); break;
    case 0x24: case 0x25: {                                      /* < / >: the head (Shift: the last marker) to a detected peak */
        const int dir = code == 0x25 ? 1 : -1;
        if (!sh) { const int32_t p = te_next_peak(te.head, dir); if (p >= 0) { te.head = p; te.play_from = p; follow(p); } }
        else {
            if (te.s1 <= te.s0) { te.s0 = te.a0; te.s1 = te.a1; }
            const int32_t cur = te.last ? te.s1 : te.s0, p = te_next_peak(cur, dir);
            if (p >= 0) { te_marker(te.last, p - cur); fit_markers(); }
        }
        break;
    }
    case 0x3B: /* Blue press cycles pages, markers and zoom remain untouched. */
        te.mode=(te.mode==TE_M_EDIT?TE_M_GAIN:te.mode==TE_M_GAIN?TE_M_FADE:te.mode==TE_M_FADE?TE_M_DUP:TE_M_EDIT);
        if(!te.dup_n)te.dup_n=1;op1_screen_redraw();break;
    case 0x06: case 0x07: case 0x08: case 0x09: {
        if(!sh)break;
        const int k=code-0x06;
        if(te.mode==TE_M_EDIT){if(k==0)pend=1;else if(k==1)pend=2;else if(k==2)pend=0x10+TE_J_ZERO;else pend=0x10+TE_J_REV;}
        else if(te.mode==TE_M_GAIN){if(k==0)pend=0x10+TE_J_GAIN;else if(k==1)pend=0x10+TE_J_NORM;else if(k==2)te.inv^=1;else pend=0x10+TE_J_DC;}
        else if(te.mode==TE_M_FADE){if(k==0)pend=0x10+TE_J_FADE;else if(k==1)te.fd_shape=(te.fd_shape+1)%3;else if(k==2)te.fd_curve=(te.fd_curve+1)%3;else te.fd_pct=100;}
        else if(te.mode==TE_M_DUP){if(k==0)pend=0x10+TE_J_DUP;else if(k==1)te.dup_n=1;else if(k==3&&!(te.t==EDIT_TRACK&&edit_failed))lib_open_req(LC_SAVE);}
        break;
    }
    case 0x21: if(te.t!=EDIT_TRACK)lib_open_req(LC_PRESET);break;
    case 0x0A: if(te.t!=EDIT_TRACK)lib_open_req(LC_LIFT);else op1_toast("save copy first");break;
    case 0x0B: if(te.t!=EDIT_TRACK){if(!sh)lib_open_req(LC_DROP);else{te.mode=TE_M_DUP;if(!te.dup_n)te.dup_n=1;}}break;
    default: break;                                              /* scissors, the other pushes: swallowed */
    }
}
static int knob_open(int knob, int delta, int sh)
{
    if(te.t==EDIT_TRACK){
        if(lib.job||lib.cmd||lib_save_pending||edit_return)return 1;
        if(knob==2&&lt.white_down){
            if(delta){lt.white_down=2;if(tape_controls)shape_turn(2,delta);else lt_pan(delta);}
            return 1;
        }
        if(tape_controls){
            // Route physical controls through the existing trim lanes so
            // both profiles share snapping, inertia, fades and bounds.
            if(knob==0&&sh&&tape_src>=0){lt_coast_cancel();lt_move(delta);return 1;}
            if(knob==1&&lt.green_down){
                if(lt.green_down>=2){if(delta){lt.green_down=3;lt_encoder(0,delta,1);}}
                else slip_turn(delta);
                return 1;
            }
            if(knob==1&&!sh){lt_encoder(3,delta,1);return 1;}
            if(knob==3&&lt.orange_down){
                if(delta){lt.orange_down=2;lt_pan(delta);}
                return 1;
            }
            if(knob==3&&sh){lt_coast_cancel();shape_turn(3,delta);return 1;}
        }else if(knob==1&&lt.green_down){lt_move(delta);return 1;}
        if(lt.pin==2&&delta&&(tape_src<0||sh||!(knob==2||(knob==0&&lt.blue))))lt.pin=0;
        if(!sh&&knob==0){if(!lt.blue)lt_coast_cancel();lt_blue(delta);return 1;}
        lt_encoder(knob,delta,sh);return 1;
    }
    if (knob == 3 && te.t!=EDIT_TRACK && !sh && te.mode != TE_M_GAIN && te.mode != TE_M_DUP) { te_scrub_turn(delta); return 1; }   /* scrub: the raw turn */
    if ((acc[knob] > 0 && delta < 0) || (acc[knob] < 0 && delta > 0)) acc[knob] = 0;
    acc[knob] += delta;
    const int st = acc[knob] / 1024;                             /* a step per hardware click */
    acc[knob] -= st * 1024;
    if (!st) return 1;

    const int32_t fine = col() / 8 > 0 ? col() / 8 : 1;
    switch (knob) {
    case 0:
        if (te.mode == TE_M_FADE && sh) { int p = te.fd_pct + st * 5; te.fd_pct = (uint8_t)(p < 5 ? 5 : p > 100 ? 100 : p); break; }
        te_marker(0, st * (sh ? fine : col())); fit_markers(); break;
    case 1: te_marker(1, st * (sh ? fine : col())); fit_markers(); break;
    case 2:
        if (sh && te.s1 > te.s0) {                               /* move the selection, length kept */
            int32_t d = st * col();
            if (te.s0 + d < te.a0) d = te.a0 - te.s0;
            if (te.s1 + d > te.a1) d = te.a1 - te.s1;
            te.s0 += d; te.s1 += d; fit_markers();
        } else te_zoom(st);
        break;
    case 3:
        if (te.mode == TE_M_GAIN) { int g = te.gain_db2 + st; te.gain_db2 = (int16_t)(g < -48 ? -48 : g > 48 ? 48 : g); }
        else if (te.mode == TE_M_DUP) { int c = te.dup_n + st; te.dup_n = (uint8_t)(c < 1 ? 1 : c > TE_DUP_FILL ? TE_DUP_FILL : c); }
        else { te.v0 += st * (te.vlen / 10 > 0 ? te.vlen / 10 : 1); follow(te.v0); if (te.v0 + te.vlen > te.a1) te.v0 = te.a1 - te.vlen; if (te.v0 < te.a0) te.v0 = te.a0; }
        break;
    }
    return 1;
}


static void lib_service(void){
 if(lib.job==LJ_REPLACE){ce_replace_step();return;}
 if(lib.cmd==LC_REPLACE){
    const char *error=ce_start();lib.cmd=LC_NONE;
    if(error)op1_toast(error);
    return;
 }
 int c=lib.cmd;lib.cmd=0;
    if (lib.dropping && CYCLES() - lib.drop_t0 > 3200000000u) { lib.dropping=0;op1_toast("drop unconfirmed"); }   /* (8 s: the queue never answered) */
    if (c == LC_LIFT) lib_lift_start(); else if (c == LC_DROP) lib_drop_start();
    if (c == LC_LIST || c == LC_LAST) {
        lib_refresh();
        const int last = (int)op1_setting_get(LIB_FEATURE, "cliplib.last", 0);
        int hit = -1; for (int i = 0; i < lib.n; i++) if (lib.e[i].idx == last) hit = i;
        if (c == LC_LAST && hit >= 0) { lib_load_start(hit); }

        else op1_toast("no saved clip");
    } else if (c == LC_SAVE) lib_save_prompt();
    else if (c == LC_RENDER) {
        if(edit_phase==2&&te.t==EDIT_TRACK&&!edit_return)lib_save_prompt_range(0,1);
    }
    else if (c == LC_PRESET) lib_preset_prompt();
    if (!lib.job) return;
    int limit=lib_save_direct?2048:(lib.job==LJ_SAVE||lib.job==LJ_LIFT)&&te.t==EDIT_TRACK?2048:TE_STEP;
    const int32_t n = lib.len - lib.pos < limit ? lib.len - lib.pos : limit;
    char p[64];
    if (lib.job == LJ_SAVE) {
        int ok = lib_save_valid();
        if(ok&&lib_save_direct&&!direct_pcm){
            direct_pcm=te_alloc(2048*sizeof(int16_t));
            if(!direct_pcm)ok=0;
        }
        if (ok && lib.pos == 0 && lib.fd < 0) {
            op1_file_mkdir(LIB_DIR); lib_path(p, lib.idx);
            lib.fd = op1_file_open(p, OP1_FILE_WRITE | OP1_FILE_CREATE | OP1_FILE_TRUNC);
            if (lib.fd < 0) ok = 0;
        }
        if (ok && n > 0) {
            int16_t *buf = lib_save_direct?direct_pcm:te.buf;
            ok = buf && (lib_save_track==EDIT_TRACK ? lt_render(buf,lib.pos,n)
                : te_io_read(lib_save_track,lib.sa+lib.pos,buf,n));
            ok=ok&&op1_file_write(lib.fd,buf,(int)n*2)==(int)n*2;
            if (ok) lib.pos += n;
        }
        if (!ok || lib.pos >= lib.len) {
            if (lib.fd >= 0) { if (op1_file_close(lib.fd) < 0) ok = 0; lib.fd = -1; }
            if (!ok) { lib_path(p, lib.idx); op1_file_unlink(p); }
            else { char key[16]; lib_key(key, lib.idx); op1_setting_set_str(LIB_FEATURE, key, lib_nm);
                   op1_setting_set(LIB_FEATURE, "cliplib.last", lib.idx); mark_added(lib.idx);lib_refresh(); }
            lib.job = LJ_NONE; lib_save_reset();
            if(ok){
                if(render_hold||render_long)render_id=lib.idx;
                else nf_post(NF_SAVED);
            }else {render_reset();nf_post(NF_CANCELLED);}
        }
        return;
    }
    if (lib.job == LJ_LIFT) {                            /* the selection into the clipboard, 32 KB a pass (the tape is not touched) */
        if (lib.pos == 0 && !lib.slot) {
            if (op1_clipboard_write(1 << lib.ch, lib.len) < 0 || !(lib.slot = op1_clipboard_slot(lib.ch))) { lib.job = LJ_NONE; op1_toast("clipboard busy, try again"); return; }
        }
        int ok = 1;
        if (n > 0) {
            ok = te.t==EDIT_TRACK?lt_render(lib.slot+lib.pos,lib.pos,n):
                te_io_read(lib.ch, lib.sa + lib.pos, lib.slot + lib.pos, (int)n);
            if (ok && te.t >= 0 && te.t!=EDIT_TRACK && ncl > 1) for (int i = 0; i < n; i++) if (!te_covered(lib.sa + lib.pos + i)) lib.slot[lib.pos + i] = 0;   /* cut gaps silent */
            lib.pos += n;
        }
        if (!ok || n <= 0) {
            if(lift_stage){
                int16_t *dst=0;
                if(ok&&!edit_failed&&op1_clipboard_write(1<<lib.ch,lib.len)>=0)dst=op1_clipboard_slot(lib.ch);
                ok=dst!=0;
                if(ok)for(int i=0;i<lib.len;i++)dst[i]=lift_stage[i];
                te_free(lift_stage);lift_stage=0;
            }
            lib.job = LJ_NONE; lib.slot = 0; op1_toast(ok ? "lifted" : "not lifted"); }
        return;
    }
    if (lib.job == LJ_PRESET) {                          /* the selection into the sampler's folder, cut gaps silent, then the row */
        char pp[96]; lib_preset_path(pp, lib_nm);
        if (te.t < 0) {
            if (lib.fd >= 0) { op1_file_close(lib.fd); lib.fd = -1; }
            op1_file_unlink(pp); lib.job = LJ_NONE; return;
        }
        if (lib.pos == 0 && lib.fd < 0) {
            op1_file_mkdir("/yaffs2/user/audio"); op1_file_mkdir("/yaffs2/user/audio/preset_synth"); op1_file_mkdir(LIB_PRESET_DIR);
            lib.fd = op1_file_open(pp, OP1_FILE_WRITE | OP1_FILE_CREATE | OP1_FILE_TRUNC);
            if (lib.fd < 0) { lib.job = LJ_NONE; op1_toast("no room"); return; }
        }
        int ok = 1;
        if (n > 0) {
            ok = te_io_read(te.t, lib.sa + lib.pos, te.buf, (int)n);
            for (int i = 0; i < n; i++) if (!te_covered(lib.sa + lib.pos + i)) te.buf[i] = 0;
            ok = ok && op1_file_write(lib.fd, te.buf, (int)n * 2) == (int)n * 2;
            lib.pos += n;
        }
        if (!ok || n <= 0) {
            op1_file_close(lib.fd); lib.fd = -1; lib.job = LJ_NONE;
            const int e = ok ? op1_sampler_preset_add(lib_nm, lib.len) : -1;
            if (e) op1_file_unlink(pp);                  /* (no row: no file) */
            op1_toast(!e ? "saved" : e == 2 ? "no room (sampler)" : e == 5 ? "name taken" : e > 0 ? "not saved" : "no room");
        }
        return;
    }
    /* load: the file into the clipboard (a one-track lift's content). The content is claimed on the first pass and filled
     * 32 KB a pass; the editor swallows lift / drop meanwhile. */
    if (lib.pos == 0 && lib.fd < 0) {
        lib.fd = read_entry(lib.idx);
        if (lib.fd < 0) { lib.job = LJ_NONE; op1_toast("not loaded"); return; }
        if (op1_clipboard_write(1 << lib.ch, lib.len) < 0 || !(lib.slot = op1_clipboard_slot(lib.ch))) {
            op1_file_close(lib.fd); lib.fd = -1; lib.job = LJ_NONE; op1_toast("clipboard busy, try again"); return;
        }
    }
    int ok = 1;
    if (n > 0) { ok = op1_file_read(lib.fd, lib.slot + lib.pos, (int)n * 2) == (int)n * 2; lib.pos += n; }
    if (!ok || n <= 0) {
        op1_file_close(lib.fd); lib.fd = -1; lib.job = LJ_NONE;
        if (ok && lib.idx<=64) { op1_setting_set(LIB_FEATURE, "cliplib.last", lib.idx); }
        op1_toast(ok ? "lifted" : "not loaded");
    }

}
static void ce_save_press(int copy){
 if(lib.job||lib.cmd||lib_save_pending||edit_return)return;
 if(te_busy()||edit_failed){op1_toast("editor busy");return;}
 lt_release();te_stop_key();lib_open_req(copy?LC_SAVE:LC_REPLACE);
}
static void finish_edit_lift(int releasing){
 if(edit_lift!=CE_WAIT)return;
 int held=(uint32_t)(CYCLES()-edit_lift_at)>=CE_LIFT_MS*400000u;
 if(!held&&!releasing)return;
 edit_lift=CE_CONSUME;
 if(!held && render_elapsed()>=SAVE_SHOW_MS){render_cancel=1;return;}
 if(edit_phase!=2||te.t!=EDIT_TRACK||ce_name.active||ce_drop||edit_return||
    lib.job||lib.cmd||lib_save_pending||te_busy()||edit_failed)return;
 lt_release();te_stop_key();lib_open_req(held?LC_RENDER:LC_LIFT);
}
static int input(const op1_input *in)
{
 if(edit_lift){
    if(in->type==OP1_IN_KEY&&in->code==10){
       if(!in->pressed){
          finish_edit_lift(1);
          if(render_hold&&render_elapsed()>=SAVE_RENAME_AT_MS)render_long=1;
          render_hold=0;edit_lift=0;
       }
       return 1;
    }
    if((in->type==OP1_IN_KEY&&in->pressed)||(in->type==OP1_IN_KNOB&&in->delta)){
       render_hold=render_long=0;edit_lift=CE_CONSUME;
       if(in->type==OP1_IN_KEY&&in->code==11){ce_drop=2;return 1;}
    }
 }
 if(in->type==OP1_IN_KNOB&&(lib.cmd==LC_RENDER||lib.job==LJ_SAVE))return 1;


 if(in->type==OP1_IN_KEY&&in->code==KEY_SHIFT)shift_held=in->pressed;
 if(in->type==OP1_IN_KEY&&in->code==KEY_TAPE&&!in->pressed)tape_held=0;
 if(in->type==OP1_IN_KEY&&!in->pressed){
    if(in->code==0x0B&&ce_drop){
        int replace=ce_drop==1&&!in->shift&&!shift_held&&edit_phase==2;
        ce_drop=0;
        if(replace)ce_save_press(0);
        return 1;
    }
    if(in->code==KEY_SCISSORS&&taken[KEY_SCISSORS]){taken[KEY_SCISSORS]=0;return 1;}
 }
 if(lib.job==LJ_REPLACE||lib.cmd==LC_REPLACE)return in->type==OP1_IN_KNOB||(in->type==OP1_IN_KEY&&in->code!=KEY_SHIFT);
 if(in->type==OP1_IN_KEY&&in->code==0x0A&&!in->pressed&&lift_chord){
    lift_chord=0;return 1;
 }
 if(in->type==OP1_IN_KEY&&in->pressed&&in->code==KEY_SCISSORS&&lift_chord){
    taken[KEY_SCISSORS]=1;return 1;
 }
 if(in->type==OP1_IN_KNOB&&lift_pending&&in->delta){lift_pending=0;lift_chord=1;}
 if(in->type==OP1_IN_KEY&&in->code==0x0A&&in->pressed&&(lib_save_direct)){
    lift_chord=1;return 1;
 }
 if(in->type==OP1_IN_KEY&&!in->pressed&&in->code==0x3C&&lt.green_down){
    int save=lt.green_down==2;lt.green_down=lt.move_delta=0;
    if(save&&edit_phase==2)ce_save_press(1);
    return 1;
 }
 if(in->type==OP1_IN_KEY&&!in->pressed&&in->code==0x3E&&lt.orange_down){
    int tap=lt.orange_down==1;lt.orange_down=lt.pan_delta=0;
    if(tap&&edit_phase==2&&!lib.job&&!lib.cmd&&!edit_return)request_marker(0);
    return 1;
 }
 if(in->type==OP1_IN_KEY&&in->code==0x3D&&!in->pressed&&lt.white_down){
    int tap=lt.white_down==1;lt.white_down=lt.pan_delta=0;
    if(tap&&te.t==EDIT_TRACK&&!lib.job&&!lib.cmd&&!edit_return){toggle_stretch();op1_screen_redraw();}
    return 1;
 }
 if(ce_name.active&&!ce_name.result&&dc_input(in))return 1;
 if(ce_input(in))return 1;
 if(library&&library->busy()){
    if(in->type==OP1_IN_KEY&&!in->pressed&&in->code<64&&taken[in->code]){taken[in->code]=0;return 1;}
    return 0;
 }
 const int open=te.t>=0;
 if(in->type==OP1_IN_KNOB)return open&&in->code<4&&!tape_held?knob_open(in->code,in->delta,shift_held||in->shift):0;
    if (in->code >= 0x40) return 0;
    const int code = in->code, sh = in->shift || shift_held;
    // Defer the native tap. Consume the release after a hold or cancellation.
    if(code==0x0A&&in->pressed&&(lift_pending||lift_chord))return 1;
    if(lift_pending&&in->pressed&&code!=0x0A){
        lift_pending=0;lift_chord=1;
        if(code==KEY_SCISSORS){
            taken[code]=1;
            if(!sh&&in->mode==2&&!tape_held&&!req&&!open&&!lib.cmd&&!lib.job)direct_edit=1;
            return 1;
        }
    }
    if(code==0x0A&&!in->pressed&&lift_pending){
        lift_pending=lift_chord=0;
        if(!open&&in->mode==2&&!sh&&!tape_held&&
           op1_tape_transport()==OP1_TAPE_STOPPED&&op1_tape_current()==lift_bank&&
           op1_tape_track()==lift_track&&op1_tape_pos_get()==lift_head){
           KEY_DISPATCH(0x0A,1);KEY_DISPATCH(0x0A,0);
        }
        return 1;
    }
    if(code==KEY_SCISSORS&&!in->pressed&&taken[code]){taken[code]=0;return 1;}
    if(code==0x0A&&in->pressed&&!open&&!sh&&!tape_held&&in->mode==2&&
       !lib.job&&!lib_save_pending&&!lib.dropping&&!req&&!op1_tape_stefan()&&op1_tape_transport()==OP1_TAPE_STOPPED){
        lift_head=op1_tape_pos_get();lift_track=op1_tape_track();lift_bank=op1_tape_current();
        lift_pending=1;return 1;
    }
    if(edit_phase==2){
        // Only an isolated Drop release commits. Swallow the former chord.
        if(code==0x0B){
            if(in->pressed&&!ce_drop)ce_drop=sh||lib.job||lib.cmd||edit_return||lib_save_pending||te_busy()?2:1;
            return 1;
        }
        if(ce_drop&&in->pressed){
            ce_drop=2;
            if(code==KEY_SCISSORS){
            taken[code]=1;
            if(!sh&&in->mode==2&&!tape_held&&!req&&!open&&!lib.cmd&&!lib.job)direct_edit=1;
            return 1;
        }
        }
        if(tape_controls&&code==0x01){
            if(in->pressed&&!lib.job&&!lib.cmd&&!edit_return){
                lt.metro^=1;op1_screen_redraw();
            }
            return 1;
        }
        if(code==0x0A){
            if(in->pressed&&!lib.job&&!lib.cmd&&!edit_return&&!lib_save_pending&&!te_busy()&&!edit_failed){
                if(ce_drop){ce_drop=2;return 1;}
                render_reset();edit_lift_at=CYCLES();render_hold=1;edit_lift=CE_WAIT;
            }
            return 1;
        }
        if(code==0x23)ce_stop=in->pressed&&!sh;
        if((lib.job==LJ_SAVE||lib.cmd==LC_SAVE||lib.cmd==LC_RENDER)&&code!=KEY_SHIFT){
            if(!in->pressed&&code==0x3B)lt.blue=lt.acc=0;
            return 1;
        }
        if(code==0x23&&sh){
            if(in->pressed){
                lt_coast_cancel();
                lt.grid=(lt.grid+1)%5;
                lt.raw[0]=te.s0;lt.raw[1]=te.s1;lt.slide_length=0;lt.rawrate=lt.rate;
                op1_screen_redraw();
            }
            return 1;
        }
        if(in->pressed)lt_coast_cancel();
        if(code==KEY_TAPE||code==KEY_SCISSORS){
            if(in->pressed&&!lib.job&&!lib_save_pending){taken[code]=1;edit_return=1;}
            return 1;
        }
        if(code==KEY_SHIFT){shift_held=in->pressed;if(!shift_held){lt.focus=0;lt.turn_acc[3]=lt.move_delta=0;}return 0;}
        if(code==0x3B){
            if(in->pressed){
                if(!lt.blue){
                    lt.blue=1;lt.acc=0;te.scrub=0;lt.tail=lt.resume=0;
                }
            }else{
                lt.blue=lt.acc=0;
            }
            op1_screen_redraw();
            return 1;
        }
        if(code==0x24||code==0x25){
            if(ce_stop&&in->pressed&&!lib.job&&!lib_save_pending&&!te_busy()){
                lt_release();braking=0;te_stop_key();lt.focus=0;
                te.head=code==0x24?te.s0:te.s1-1;te.hfrac=0;lt.positioned=1;
                op1_screen_redraw();return 1;
            }
            if(!in->pressed||(!lib.job&&!lib_save_pending&&!te_busy()))lt_arrow(code==0x24?-1:1,in->pressed,sh);
            return 1;
        }
        if(is_ours(code)||(code>=0x2D&&code<=0x2F)||code==0x11){
            if(!in->pressed||lib.job||lib.cmd||lib_save_pending||edit_return)return 1;
            switch(code){
            case 0x22: if((!te_busy()||te.job==TE_J_SCAN)&&!edit_failed)lt_start();break;
            case 0x23: lt_stop();break;
            case 0x2F: lt.loop^=1;break;
            case 0x2D: lt_trim(0,0,1);break;
            case 0x2E: lt_trim(1,0,1);break;
            case 0x11: lt.reverse^=1;te.last=lt.reverse?2:0;break;
            case 0x3E:
                if(tape_controls){if(sh)request_marker(1);else{lt.orange_down=1;lt.pan_delta=0;}}
                else if(!sh)lt.metro^=1;
                break;
            case 0x3D: if(sh)lt_reset();else {lt.turn_acc[2]=0;lt.white_down=1;lt.pan_delta=0;}op1_screen_redraw();break;
            case 0x3C: if(sh&&!tape_controls)ce_save_press(1);else {lt.turn_acc[1]=0;lt.green_down=sh?2:1;lt.move_delta=0;}break;
            }
            return 1;
        }
    }

 if(in->pressed&&open&&((code==KEY_TAPE&&sh)||code==0x2F)){
    taken[code]=1;
    if(!library)op1_toast("no library");
    else if(te_busy()||lib.job||lib.cmd||pend||lib.dropping||lib_save_pending)op1_toast("busy");
    else {te_stop_key();req=4;}
    return 1;
 }
 if(code==KEY_TAPE){
    if(!in->pressed&&taken[code]){taken[code]=0;return 1;}
    tape_held=in->pressed&&!sh;return 0;
 }
 if(code==KEY_SHIFT)return 0;
 if(!open&&!in->pressed&&taken[code]){taken[code]=0;return 1;}
    if (code == KEY_SCISSORS && tape_held) {                     /* TAPE + scissors: open / close */
        if (!in->pressed) { if (taken[code]) { taken[code] = 0; return 1; } return 0; }
        if (!open && op1_tape_transport() == OP1_TAPE_RECORDING) { op1_toast("recording"); taken[code] = 1; return 1; }
        if (!open && op1_tape_stefan()) { op1_toast("not in stefan"); taken[code] = 1; return 1; }
        req = open ? 2 : 1; taken[code] = 1;
        return 1;
    }
    if (!open) return 0;
    if (code >= 0x2D && code <= 0x2F) {                          /* S1 / S2 / S3 (also with TAPE held): the clip library */
        if (!in->pressed) { if (taken[code]) { taken[code] = 0; return 1; } return 0; }
        taken[code] = 1;
        if (te.job != TE_J_NONE) { op1_toast("working"); return 1; }
        return lib_s_key(code);
    }
    if (in->pressed && code >= 0x02 && code <= 0x05) { if(edit_phase&&lib.job)return 1;req = 2; return 0; }   /* a mode key: close, act as usual */
    if (tape_held && te.t!=EDIT_TRACK) {                                             /* TAPE + left / right is tape undo: not ours, look again after it */
        if (in->pressed && (code == 0x24 || code == 0x25)) stale_at = CYCLES() | 1;
        return 0;
    }
    
    if (!is_ours(code)) return 0;
    if (!in->pressed) return 1;
    if ((te.job != TE_J_NONE || lib.job || lib.dropping) && code != 0x22 && code != 0x23) return 1;   /* working: transport only */
    te.msg = 0;
    key_open(code, sh);
    return 1;
}

/* ---- main loop ---- */
static void service(void)
{
    nf_expire();
    if(render_hold&&render_elapsed()>=SAVE_RENAME_AT_MS)render_long=1;
    if(render_hold&&!render_long)nf_count(render_elapsed());else nf_clear();
    if(render_cancel){render_cancel=0;nf_post(NF_CANCELLED);}
    te_collect();
    dc_service(ce_name.active&&!ce_name.result,ce_name.name,&ce_name.cursor);
    if(ce_name.active&&ce_name.result)ce_finish(ce_name.result==1);
    if(te_retiring)return;

 if(req==4){req=0;te_close();if(library)library->browse();return;}
    finish_edit_lift(0);
    int rendering=lib.cmd==LC_RENDER;
    lib_service();
    if(rendering&&!render_id&&lib.job!=LJ_SAVE){render_reset();nf_clear();}
    if(render_id && (render_long||!render_hold)){
        int id=render_id,want=render_long;
        render_reset();
        const RenameLink *api=op1_link_get("library.rename",1,sizeof *api);
        if(want&&library&&api&&api->version==1&&api->size==sizeof *api&&api->open&&api->open(id)){edit_cleanup();op1_screen_redraw();return;}
        nf_post(NF_SAVED);
    }
    if(ce_meter==101&&(uint32_t)(CYCLES()-ce_done_at)>240000000u){ce_meter=0;op1_screen_redraw();}
    edit_service();
    if(edit_phase==2){info_tick();if(mark_command)service_marker();}
    
    if(edit_phase==2){
        if(!lib.job&&!lib.cmd&&!lib_save_pending&&!edit_return&&!te_busy()&&!edit_failed)lt_coast_tick();
        else lt_coast_cancel();
        int bpm=op1_tape_bpm10();
        if(bpm>=300&&bpm<=3000){lt.bpm10=bpm;lt.beat=(26460000+bpm/2)/bpm;}
    }
    if (req == 1) {
        req = 0;
        if (te.t < 0) {
            if (op1_tape_transport() != OP1_TAPE_STOPPED) { KEY_DISPATCH(0x23, 1); KEY_DISPATCH(0x23, 0); }   /* the tape stops (STOP) */
            const int t = op1_tape_track(), e = te_open(t, op1_tape_pos_get());
            if (e) op1_toast(e == 1 ? "no clip here" : "no memory");
            else if (!hooked) hooked = ensure_audio();
        }
    }
    if (req == 2) { req = 0; if(edit_phase)edit_cleanup();else if (te.t >= 0) te_close(); }
    if (te.t < 0 || lib.dropping) return;                      /* (a drop in R246's queue: the file is not ours yet) */
    if (op1_tape_transport() != OP1_TAPE_STOPPED) return;      /* the file is busy while the tape runs */
    if (stale_at && CYCLES() - stale_at > 600000000u) { stale_at = 0; te_rescan(); }
    if (pend && edit_phase==2 && edit_failed){pend=0;op1_toast("edit read/write failed");}
    if (pend && !te_busy()) {
        const int p = pend; pend = 0;te_stop_key();
        if (p == 1) te_trim(); else if (p == 2) te_cut(); else {if(te_tool(p-0x10)&&p==0x10+TE_J_FADE)te.mode=TE_M_EDIT;}
    }
    /* Prime the audition independently of the peak scan. */
    if(edit_phase==2&&te.job==TE_J_SCAN&&!edit_failed)rb_fill();
    for (int k = 0; k < 4 && te_service(); k++) {}
    if(edit_phase==2)edge_service();               /* a few steps per pass (64 KB) */
}
static void event(int id, int32_t arg)
{

 if(ce_own_edit&&id==OP1_EV_TAPE_EDIT&&OP1_TAPE_EDIT_OP(arg)==OP1_TAPE_TOOL)return;
 if(id==OP1_EV_REGISTER){published=op1_link_publish("clipeditor.ui",1,&api,sizeof api)==0;return;}
 if(id==OP1_EV_BOOT_DONE){dc_bind();
   bind_pair();
 }
 if(id==OP1_EV_SERVICE)service();
    if(id==OP1_EV_MODE||id==OP1_EV_DISK||id==OP1_EV_TAPE_SWITCH||id==OP1_EV_TAPE_EDIT||
       (id==OP1_EV_TRANSPORT&&op1_tape_transport()!=OP1_TAPE_STOPPED)){
        render_reset();if(edit_lift)edit_lift=CE_CONSUME;
        if(lib.cmd==LC_RENDER)lib.cmd=0;
        if(ce_name.active)ce_name.result=-1;
        if(lift_pending)lift_chord=1;
        lift_pending=direct_edit=0;
        lib_save_abort_direct();
        if(tape_src>=0&&(id==OP1_EV_TAPE_EDIT||id==OP1_EV_TRANSPORT)){edit_failed=1;te_stop_key();}
    }
    if (id == OP1_EV_TAPE_EDIT) lib_edit(OP1_TAPE_EDIT_OP(arg) == OP1_TAPE_DROP, OP1_TAPE_EDIT_BEFORE(arg));
    if (id == OP1_EV_TAPE_DRAINED) lib_drained();

 if((id==OP1_EV_MODE&&arg!=2)||id==OP1_EV_TAPE_SWITCH||id==OP1_EV_DISK){req=0;pend=0;tape_held=0;}
    if(edit_phase&&((id==OP1_EV_MODE&&arg!=2)||id==OP1_EV_TAPE_SWITCH||id==OP1_EV_DISK)){
        if(lib.job==LJ_SAVE){if(lib.fd>=0){char p[64];op1_file_close(lib.fd);lib.fd=-1;lib_path(p,lib.idx);op1_file_unlink(p);}lib.job=LJ_NONE;lib_save_reset();}
        if(lib_save_pending){lib_save_reset();}
        edit_cleanup();
    }
    if (id == OP1_EV_MODE && te.t >= 0 && te.t!=EDIT_TRACK) { te_close(); }
    if (id == OP1_EV_TAPE_SWITCH || id == OP1_EV_DISK) { if (te.t >= 0) { te_close(); } }
    (void)arg;
}

/* ---- audio: the clip replaces the output while it plays / scrubs ---- */
static void mix_frame(int16_t *l, int16_t *r) {  if(te.t==EDIT_TRACK){if(lt.wind||te.scrub)lt_shuttle(l,r);else if(te.play==1)lt_block(l,r);return;} if (te.t >= 0 && (te.play == 1 || te.scrub)) te_block(l, r); }

#include "../common/graphics.h"
#include "../common/head.c"
static void draw_frame(void *r, int32_t screen)
{
    if(te.t<0)return;
    static const char *shown; static uint32_t t0;                  /* a message stays 1 s (from its first frame) */
    if (te.msg != shown) { shown = te.msg; t0 = CYCLES(); }
    else if (te.msg && CYCLES() - t0 > 400000000u) te.msg = shown = 0;
    if(!cl_init(r))return;
    if(te.a1<=te.a0||!te.pk||!te.pk_lo||te.npk<=0||te.vlen<1)return;
    if(te.t==EDIT_TRACK){lt_draw(r);return;}
    cl_rect(r,0,0,320,160,cl_black);
    char s[40], *p;
    int32_t a,b;te_sel_range(&a,&b);
    const int sel=te.s1>te.s0;
    const int32_t start=te.t==EDIT_TRACK?0:te.a0;
    // Timecodes at opposing edges, in the firmware's native text service.
    put_time(s,a-start);cl_native(r,0,10,5,13,0,s,c_white,cl_black,110);
    put_time(s,b-start);cl_native(r,1,310,5,13,1,s,c_white,cl_black,110);
    const char *pg=te.mode==TE_M_EDIT?"edit":te.mode==TE_M_GAIN?"level":te.mode==TE_M_FADE?"fade":"repeat";
    if(shift_held||te.mode!=TE_M_EDIT)cl_native(r,2,137,5,13,0,pg,c_blue,cl_black,66);
    else {
        // Whole clip overview, independent of zoom. Highlight the selected range.
        int peak0=4096;
        static int16_t mini[128];
        for(int k=0;k<128;k++){
            int lo=k*te.npk/128,hi=((k+1)*te.npk+127)/128,v=0;
            for(int j=lo;j<hi&&j*TE_PK<te.pk_done;j++)if(te.pk[j]>v)v=te.pk[j];
            mini[k]=v;if(v>peak0)peak0=v;
        }
        int last=0;
        for(int k=0;k<128;k++){
            int y=19-(mini[k?k-1:0]+2*mini[k]+mini[k<127?k+1:127])*13/(4*peak0);
            int t=te.a0+(int64_t)(te.a1-te.a0)*k/128;
            if(!k)last=y;
            cl_rect(r,96+k,y<last?y:last,1,1+(y<last?last-y:y-last),t>=a&&t<b?cl_green:cl_dimblue);
            last=y;
        }
    }
    uint32_t h=0xED040000u;h=h*33+te.v0;h=h*33+te.vlen;h=h*33+a;h=h*33+b;h=h*33+te.head;h=h*33+te.pk_done;
    h=h*33+te.mode;h=h*33+shift_held;h=h*33+te.job;h=h*33+te.fd_pct;h=h*33+te.fd_shape;h=h*33+te.fd_curve;h=h*33+te.gain_db2;h=h*33+te.inv;h=h*33+te.dup_n;
    // HK sampler overview: maximum positive sample per bucket. Use a short symmetric smoothing window.
    static uint16_t amp[COLS+4];
    static uint16_t edge[COLS+1];
    int base=shift_held?85:(te.mode==TE_M_EDIT&&!te.msg&&!te.job?139:110), span=base-34;
    int left=xq(a)>>10,right=xq(b)>>10;
    int peak=4096;
    for(int c=0;c<COLS;c++){
        int32_t s0=te.v0+(int32_t)((int64_t)te.vlen*c/COLS),s1=te.v0+(int32_t)((int64_t)te.vlen*(c+1)/COLS);
        int v=0;
        if(te_covered(s0)&&s0>=te.a0&&s0-te.a0<te.pk_done){
            int i0=(s0-te.a0)/TE_PK,i1=(s1-te.a0+TE_PK-1)/TE_PK;
            if(i1<=i0)i1=i0+1;
            for(int i=i0;i<i1&&i<te.npk&&i*TE_PK<te.pk_done;i++){
                if(te.pk[i]>v)v=te.pk[i];
            }
            if(te.mode==TE_M_FADE&&s0>=a&&s0<b)v=(int32_t)((int64_t)v*te_fade_gain(s0,a,b,te.fd_shape,te.fd_curve,te.fd_pct)>>15);
        }
        amp[c+2]=v;if(v>peak)peak=v;h=h*33u+v;
    }
    cl_rect(r,X0,base,COLS,1,cl_dimblue);
    // Peak holds with rounded transitions. Avoid reducing detail at deep zoom.
    int step=te.vlen>COLS*TE_PK/2?5:1;
    int previous=0;
    for(int c=0;c<COLS;c+=step){
        int v=0;
        for(int k=0;k<step;k++)if(amp[c+2+k]>v)v=amp[c+2+k];
        int y=(base*16-(v*span*16+peak/2)/peak)*cl_rows/320;
        if(!c)previous=y;
        for(int k=0;k<step;k++){
            int f=step==1?256:k==0?0:k==1?12:k==2?244:256;
            edge[c+k]=(previous*(256-f)+y*f+128)>>8;
        }
        previous=y;
    }
    edge[COLS]=edge[COLS-1];
    int prev=edge[0];
    for(int px=cl_xedge[X0];px<cl_xedge[X1];px++){
        int u=(px-cl_xedge[X0])*COLS*256/(cl_xedge[X1]-cl_xedge[X0]);
        int c=u>>8, f=u&255;
        int y=(edge[c]*(256-f)+edge[c+1]*f+128)>>8;
        int top=prev<y?prev:y,bot=prev>y?prev:y;
        int x=X0+c;
        const uint8_t *ink=x>=left&&x<right&&y<base*cl_rows/20?cl_green:cl_dimblue;
        for(int py=(top-22)>>4;py<=(bot+22)>>4;py++){
            int d=py*16;
            int dist=d<top?top-d:d>bot?d-bot:0;
            contour_pixel(px,py,ink,22-dist);
        }
        prev=y;
    }
    int cursor=xq(te.head)>>10;
    if(cursor>X0&&cursor<X1&&cursor!=left&&cursor!=right)cl_rect(r,cursor,26,1,base-25,c_red);
    for(int i=0;i<2;i++){
        int x=i?right:left;
        if(x<X0||x>X1)continue;
        for(int y=26;y<base;y+=5)cl_rect(r,x,y,1,3,cl_dimblue);
        contour_ring(cl_xedge[x],(edge[x-X0]+8)>>4,i?c_white:cl_blue);
    }
    if(te.mode==TE_M_DUP&&sel){
        int x0=xq(te.s1)>>10,x1=xq(te_dup_end())>>10;if(x0<10)x0=10;if(x1>310)x1=310;
        if(x1>x0)cl_rect(r,x0,base+3,x1-x0,2,c_lilac);
    }
    // Context functions only while Shift is held; otherwise uncluttered parameter readout.
    static const char *const edit_labels[4]={"trim","cut","zero","reverse"};
    static const char *const gain_labels[4]={"apply","norm","invert","dc"};
    static const char *const fade_labels[4]={"apply","shape","curve","reset"};
    static const char *const dup_labels[4]={"apply","reset","","save"};
    const char *const *labels=te.mode==TE_M_EDIT?edit_labels:te.mode==TE_M_GAIN?gain_labels:te.mode==TE_M_FADE?fade_labels:dup_labels;
    static const uint8_t*const colors[4]={c_blue,c_green,c_white,c_red};
    if(shift_held){
        for(int k=0;k<4;k++){cl_rect(r,8+78*k,114,70,2,colors[k]);put_s(s,labels[k]);cl_text(r,8+78*k,121,s,0,0,70,colors[k],cl_black);}
    }
    {
        if(te.mode==TE_M_GAIN&&!te.msg&&!te.job){int g=te.gain_db2;p=s;if(g<0){*p++='-';g=-g;}else *p++='+';p=put_u(p,g/2,1);*p++='.';p=put_u(p,(g&1)*5,1);lib_cat(p,te.inv?" dB inv":" dB");cl_native(r,shift_held?8:3,310,shift_held?94:121,12,1,s,c_red,cl_black,100);}
        else if(te.mode==TE_M_FADE&&!te.msg&&!te.job){static const char*const shp[]={"in","out","both"};static const char*const crv[]={"linear","power","log"};p=lib_cat(s,shp[te.fd_shape%3]);*p++=' ';p=put_u(p,te.fd_pct,1);p=lib_cat(p,"% ");lib_cat(p,crv[te.fd_curve%3]);cl_native(r,shift_held?9:4,10,shift_held?94:121,12,0,s,c_blue,cl_black,150);}
        else if(te.mode==TE_M_DUP&&!te.msg&&!te.job){if(te.dup_n>=TE_DUP_FILL)lib_cat(s,"fill");else{p=lib_cat(s,"x");put_u(p,te.dup_n,1);}cl_native(r,shift_held?10:5,310,shift_held?94:121,12,1,s,c_red,cl_black,100);}
    }
    if(te.job!=TE_J_NONE){cl_native(r,shift_held?11:6,10,shift_held?94:121,10,0,te.job==TE_J_SCAN?"reading":"working",c_grey,cl_black,90);}
    else if(te.msg){cl_native(r,shift_held?12:7,10,shift_held?94:121,10,0,te.msg,c_grey,cl_black,100);for(int k=0;te.msg[k]&&k<19;k++)h=h*33+te.msg[k];}
    op1_screen_hash(0,h);

}

#include "replace.h"
static void overlay(void *r,int32_t screen){
    te_drawing=1;TE_FENCE();
    if(!te_retiring&&!te_building){
        draw_frame(r,screen);
        if(ce_meter)ce_popup_draw(r);
        if(ce_name.active&&te.t>=0&&cl_init(r)){
            uint32_t h=0x43454e00u+ce_name.cursor;
            cl_rect(r,0,130,320,30,cl_black);
            cl_native(r,13,10,136,13,0,ce_name.label,cl_blue,cl_black,120);
            for(int i=0;i<LIB_NAME&&ce_name.name[i];i++){
                char glyph[2]={ce_name.name[i],0};
                cl_native(r,14+i,148+11*i,136,13,0,glyph,c_white,cl_black,11);
                h=h*33+(uint8_t)glyph[0];
            }
            cl_rect(r,148+11*ce_name.cursor,152,9,2,cl_green);
            op1_screen_hash(0,h);
        }
    }
    nf_overlay(r);TE_FENCE();te_drawing=0;
}
static void out_post(int16_t *l,int16_t *r){
    te_mixing=1;TE_FENCE();
    if(!te_retiring&&!te_building)mix_frame(l,r);
    TE_FENCE();te_mixing=0;
}

static const char *const claims[] = {"key:tape:tape+scissors", "key:tape:lift+scissors",0};
const op1_feature_t FEATURE_clipeditor={.api=OP1_FEATURE_API,.priority=604,.name="clipeditor",.event=event,.input=input,.overlay=overlay,.claims=claims};
