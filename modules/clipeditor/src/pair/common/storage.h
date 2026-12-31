/* TAPEEDIT clip library: clips saved as /yaffs2/user/cliplib/<n>.raw (16-bit mono, n 1..LIB_MAX), their names in the
 * settings "tapeedit.clip.<n>". Browsing is handled by the optional Library plugin.
 * Copyright (C) 2026 pcppcp (op1r-src); kennel side Copyright (C) 2026 Hundekraft. GPL-3.0-or-later with the OP-1
 * firmware permission (see LICENSE and NOTICE).
 * Threads: the key thread only sets `cmd` and the shown state; every
 * file, setting and clipboard call runs on the main loop (lib_service). */
#define LIB_MAX 64
#define LIB_NAME 14
#define DC_ID 2
#include "dict_client.h"
#define LIB_CB_MAX 3969000                   /* the clipboard's 90 s */
#define LIB_DIR "/yaffs2/user/cliplib"
#define LIB_FEATURE "tapeedit"
enum { LC_NONE, LC_LIST, LC_SAVE, LC_LAST, LC_PRESET, LC_LIFT, LC_DROP, LC_REPLACE, LC_RENDER };
enum { LJ_NONE, LJ_SAVE, LJ_LOAD, LJ_PRESET, LJ_LIFT, LJ_REPLACE };
#define LIB_PRESET_DIR "/yaffs2/user/audio/preset_synth/sampler"   /* the folder the sampler entry lists */
#define LIB_SAMPLE_MAX 264592                /* the sampler buffer (6 s) */

typedef struct {
    volatile uint8_t n, cmd, job;
    struct { uint8_t idx; char name[LIB_NAME + 1]; int32_t len; } e[LIB_MAX];
    int fd, idx, ch; int32_t pos, len, sa, sb; int16_t *slot;
    volatile uint8_t dropping;               /* a drop queued in R246's clipboard: 1 until its after report, 2 until the tape is drained */
    uint8_t dtrack, nkeep; int32_t dpos, dlen; uint32_t drop_t0; te_span keep[2];   /* the drop; the clip parts the drop would take off the tape */
} lib_t;
static lib_t lib;
static uint8_t lib_save_direct, lib_save_pending;
static int lib_save_track, lib_save_tape;
static int32_t lib_save_head;
static char lib_suggest[LIB_NAME + 1];

static char lib_nm[LIB_NAME + 1];            /* the name being typed */

static char *lib_cat(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *lib_u(char *p, uint32_t v) { char d[12]; int n = 0; do { d[n++] = (char)('0' + v % 10); v /= 10; } while (v); while (n) *p++ = d[--n]; *p = 0; return p; }
static void lib_path(char *p, int idx) { p = lib_cat(p, LIB_DIR "/"); p = lib_u(p, (uint32_t)idx); lib_cat(p, ".raw"); }
static void lib_key(char *k, int idx) { lib_u(lib_cat(k, "clip."), (uint32_t)idx); }
static int32_t lib_size(int idx)                         /* samples in the file, -1: none */
{
    char p[64]; lib_path(p, idx);
    const int fd = op1_file_open(p, OP1_FILE_READ);
    if (fd < 0) return -1;
    const int32_t n = op1_file_seek(fd, 0, 2); op1_file_close(fd);
    return n < 0 ? -1 : n / 2;
}
static void lib_refresh(void)
{
    int n = 0;
    for (int i = 1; i <= LIB_MAX; i++) {
        char k[16], nm[LIB_NAME + 2]; lib_key(k, i);
        if (op1_setting_get_str(LIB_FEATURE, k, nm, (int)sizeof nm) <= 0) continue;
        const int32_t len = lib_size(i);
        if (len < 0) continue;
        lib.e[n].idx = (uint8_t)i; lib.e[n].len = len;
        int c = 0; for (; nm[c] && c < LIB_NAME; c++) lib.e[n].name[c] = nm[c];
        lib.e[n].name[c] = 0; n++;
    }
    // Descending insertion order, including reuse of free slots.
    int32_t rank[LIB_MAX];
    for(int i=0;i<n;i++){
        char key[16];lib_u(lib_cat(key,"added."),lib.e[i].idx);
        int32_t a=op1_setting_get(LIB_FEATURE,key,0);
        int j=i;
        while(j&&rank[j-1]<a){
            for(unsigned b=0;b<sizeof lib.e[0];b++){
                uint8_t*x=(uint8_t*)&lib.e[j],*y=(uint8_t*)&lib.e[j-1];
                uint8_t v=x[b];x[b]=y[b];y[b]=v;
            }
            rank[j]=rank[j-1];j--;
        }
        rank[j]=a;
    }
    lib.n = (uint8_t)n;
}
static void mark_added(int id){
    char key[16];lib_u(lib_cat(key,"added."),id);
    int32_t seq=op1_setting_get(LIB_FEATURE,"addseq",0);
    if(seq<0||seq>=2147483646)seq=0;
    op1_setting_set(LIB_FEATURE,"addseq",seq+1);
    op1_setting_set(LIB_FEATURE,key,seq+1);
}
static int blen(const char *s){int i=0;while(s[i])i++;return i;}
static int read_entry(int id){
    if(id<1||id>LIB_MAX)return -1;
    char path[64];lib_path(path,id);
    return op1_file_open(path,OP1_FILE_READ);
}
static int lib_taken(const char *name, int except)
{
    for (int i = 0; i < lib.n; i++) {
        if (lib.e[i].idx == except) continue;
        const char *a = lib.e[i].name, *b = name; while (*a && *a == *b) a++, b++;
        if (!*a && !*b) return 1;
    }
    return 0;
}
static int lib_trim(char *s)                             /* trailing blanks off; the length */
{
    int k = 0; while (s[k]) k++;
    while (k > 0 && (s[k - 1] == ' ' || s[k - 1] == '.')) s[--k] = 0;
    return k;
}

/* ---- save ---- */
static int ce_row_count;
static int lib_clip_at(int track, int32_t head, int32_t *a, int32_t *b)
{
    if (track < 0 || track > 3) return 0;
    int n = op1_tape_clips_get(track, stage, 512);
    if (n > 512) n = 512;
    ce_row_count=n;
    for (int i = 0; i < n; ++i) if (stage[i].start <= head && head < stage[i].stop) {
        *a = stage[i].start; *b = stage[i].stop; return *b > *a;
    }
    return 0;
}
static int lib_save_valid(void)
{
    if (op1_tape_transport() != OP1_TAPE_STOPPED || op1_tape_stefan() || op1_tape_current() != lib_save_tape) return 0;
    if (!lib_save_direct) return te.t >= 0 && te.t == lib_save_track && (te.t!=EDIT_TRACK||!edit_failed);
    int32_t a, b;
    return lib_clip_at(lib_save_track, lib_save_head, &a, &b) && a == lib.sa && b == lib.sb;
}
static int16_t *direct_pcm;
static void lib_save_reset(void) {
    if(direct_pcm){te_free(direct_pcm);direct_pcm=0;}
    lib_save_direct = 0; lib_save_pending = 0; }
static void lib_save_abort_direct(void)
{
    if (!lib_save_direct) return;
    if (lib_save_pending) { lib_save_reset();  return; }
    if (lib.job == LJ_SAVE) {
        if (lib.fd >= 0) { char p[64]; op1_file_close(lib.fd); lib.fd = -1; lib_path(p,lib.idx); op1_file_unlink(p); }
        lib.job = LJ_NONE; lib_save_reset(); nf_post(NF_CANCELLED);
    }
}

static void lib_save_done(const char *text, int ok)
{
    if (!lib_save_pending) return;
    lib_save_pending = 0;
    if (!ok || !lib_save_valid()) { if(!ok)nf_post(NF_CANCELLED);if (ok) op1_toast("clip changed"); lib_save_reset(); return; }
    int k = 0; for (; text[k] && k < LIB_NAME; k++) lib_nm[k] = text[k];
    lib_nm[k] = 0;
    if (!lib_trim(lib_nm)) { op1_toast("name?"); lib_save_reset(); return; }
    lib_refresh();
    if (lib_taken(lib_nm, -1)) { op1_toast("name taken"); lib_save_reset(); return; }
    char key[16]; int idx = 0;                           /* a free number: no name and no file */
    for (int i = 1; i <= LIB_MAX && !idx; i++) {
        char nm[4]; lib_key(key, i);
        if (op1_setting_get_str(LIB_FEATURE, key, nm, (int)sizeof nm) <= 0 && lib_size(i) < 0) idx = i;
    }
    if (!idx) { op1_toast("library full"); lib_save_reset(); return; }
    int frames=lib_save_track==EDIT_TRACK?lt_length():lib.sb-lib.sa;
    if(frames<2||frames>LIB_CB_MAX){op1_toast("length error");lib_save_reset();return;}
    if (op1_flash_free() < (uint32_t)frames * 2 + 0x40000u) { op1_toast("no room"); lib_save_reset(); return; }
    /* Commit the clip name only after the complete raw file is closed. */
    lib.idx = idx; lib.pos = 0; lib.len = frames; lib.fd = -1; lib.job = LJ_SAVE;
}
static const char lib_chars[] = "abcdefghijklmnopqrstuvwxyz0123456789-_ ";
#include "inline_name.h"
static void lib_save_prompt_range(int direct,int auto_name)
{
    if (lib.job || lib_save_pending || lib.dropping || te_busy() || (te.t==EDIT_TRACK&&edit_failed) ||
        op1_tape_transport() != OP1_TAPE_STOPPED || op1_tape_stefan()) {
        op1_toast("stop tape first"); return;
    }
    int32_t a, b;
    int track = direct ? op1_tape_track() : te.t;
    if (direct) {
        lib_save_head = op1_tape_pos_get();
        if (!lib_clip_at(track, lib_save_head, &a, &b)) { op1_toast("no clip here"); return; }
    } else {
        if (te.t < 0) return;
        te_sel_range(&a, &b);
        if (te.s1 <= te.s0) { a = te.a0; b = te.a1; }
    }
    if (b <= a) return;
    if (b - a > LIB_CB_MAX) { op1_toast("max 90 s"); return; }
    lib_refresh();
    if (lib.n >= LIB_MAX) { op1_toast("library full"); return; }
    if (op1_flash_free() < (uint32_t)(b - a) * 2 + 0x40000u) { op1_toast("no room"); return; }
    lib.sa = a; lib.sb = b; lib_save_track = track; lib_save_tape = op1_tape_current();
    lib_save_direct = (uint8_t)direct; lib_save_pending = 1;
    int32_t tm[6];op1_clock_tm(tm);
    for(int i=0;i<4;i++){
        int part=tm[i]%100;
        lib_suggest[i*2]='0'+part/10;lib_suggest[i*2+1]='0'+part%10;
    }
    lib_suggest[8]=0;
    for(int n=2;n<=LIB_MAX+1&&lib_taken(lib_suggest,-1);n++){
        lib_suggest[8]='-';lib_u(lib_suggest+9,n);
    }
    if(auto_name||direct||(track==EDIT_TRACK&&!voice)){lib_save_done(lib_suggest,1);return;}
    if(!lib_name_open("save clip",lib_suggest,lib_save_done))lib_save_reset();
}
static void lib_save_prompt(void) { if(te.t==EDIT_TRACK)te_stop_key();lib_save_prompt_range(0,0); }

/* ---- save the selection as a sampler preset (REC): name, then <sampler dir>/<name>.raw and the synth_user row ---- */
static void lib_preset_path(char *p, const char *name) { p = lib_cat(p, LIB_PRESET_DIR "/"); p = lib_cat(p, name); lib_cat(p, ".raw"); }
static int lib_preset_file(const char *name)
{
    char p[96]; lib_preset_path(p, name);
    const int fd = op1_file_open(p, OP1_FILE_READ);
    if (fd < 0) return 0;
    op1_file_close(fd); return 1;
}
static void lib_preset_done(const char *text, int ok)
{
    if (!ok || te.t < 0) return;
    int k = 0; for (; text[k] && k < LIB_NAME; k++) lib_nm[k] = text[k];
    lib_nm[k] = 0;
    if (!lib_trim(lib_nm) || lib_nm[0] == ' ') { op1_toast("name?"); return; }
    if (te_busy() || lib.job) { op1_toast("busy"); return; }
    if (lib_preset_file(lib_nm)) { op1_toast("name taken"); return; }
    if (!op1_sampler_preset_room()) { op1_toast("no room (sampler)"); return; }   /* kn_preset_cap(1) */
    lib.pos = 0; lib.len = lib.sb - lib.sa; lib.fd = -1; lib.job = LJ_PRESET;
}
static void lib_preset_prompt(void)
{
    if (te.t < 0 || te_busy()) { op1_toast("busy"); return; }
    int32_t a, b; te_sel_range(&a, &b);
    if (b <= a) return;
    if (b - a > LIB_SAMPLE_MAX) { op1_toast("max 6 s"); return; }
    if (!op1_sampler_preset_room()) { op1_toast("no room (sampler)"); return; }
    if (op1_flash_free() < (uint32_t)(b - a) * 2 + 0x40000u) { op1_toast("no room"); return; }
    lib.sa = a; lib.sb = b;
    char nm[LIB_NAME + 1];                               /* a free default name: tape 1, tape 2 ... */
    for (int i = 1; i < 100; i++) { lib_u(lib_cat(nm, "tape "), (uint32_t)i); if (!lib_preset_file(nm)) break; }
    lib_name_open("sampler preset", nm, lib_preset_done);
}

static void lib_load_start(int e)
{
    if (e < 0 || e >= lib.n) return;
    if (lib.job) { op1_toast("busy"); return; }
    if (lib.e[e].len > LIB_CB_MAX) { op1_toast("max 90 s"); return; }
    if (lib.e[e].len <= 0) { op1_toast("empty"); return; }
    lib.idx = lib.e[e].idx; lib.pos = 0; lib.len = lib.e[e].len; lib.fd = -1; lib.slot = 0;
    lib.ch = te.t >= 0 ? te.t : op1_tape_track();
    if (lib.ch < 0 || lib.ch > 3) { op1_toast("no track"); return; }
    lib.job = LJ_LOAD;
}

static void lib_open_req(int cmd) { lib.cmd = (uint8_t)cmd; }
static int lib_s_key(int code)                           /* S1 / S2 / S3 with the editor open: 1 */
{
    if (lib.job) return 1;
    lib_open_req(code == 0x2D ? LC_LAST : code == 0x2E ? LC_SAVE : LC_LIST);
    return 1;
}

/* ---- lift / drop inside the editor (owner 2026-12-17; op1r's te_fw.c lift / drop, kennel's services underneath) ----
 * Lift: the selection (or the clip as opened) into R246's clipboard through op1_clipboard_write, filled from the tape file over
 * the next passes like a library load; the tape is not touched (op1r's lift was made non-destructive by writing the audio
 * back; here nothing is taken, so there is no undo step either). Drop: R246's own drop (queued, as the tape screen's key
 * does: the kennel hooks report it as OP1_TAPE_DROP, so tape undo keeps it and TAPE + left takes it back, with the stereo
 * link's rules for a pair clipboard; this clipboard is one track, so it lands on this track), at the blue marker (selection)
 * or the head. R246's drop removes the clips it lands on whole: the parts outside the dropped range are put back inside the
 * drop's after report (one undo step). When the tape is drained the window is looked at again, or the editor reopens on the
 * dropped clip when the drop reaches past the window. Only one track: it works on the track the editor was opened on. */
#ifndef OP1_HOST
#define LIB_CLIP_DROP(t, h) ((void (*)(int, int32_t, int))0x0191BEA8)((t), (h), 0)   /* audio_clipboard drop(track, pos, 0) */
#else
int32_t host_lib_drop[3];
#define LIB_CLIP_DROP(t, h) (host_lib_drop[0] = (t), host_lib_drop[1] = (h), host_lib_drop[2]++)
#endif
#define LIB_MINCLIP 0xDC8                    /* R246's shortest clip */
static int16_t *lift_stage;
static void lib_lift_start(void)
{
    if(te.t==EDIT_TRACK){
        int len=lt_length(),ch=op1_tape_track();
        if(te_busy()||lib.job||lib.dropping||edit_failed||ch<0||ch>3){op1_toast("busy");return;}
        if(len<1||len>LIB_CB_MAX){op1_toast("max 90 s");return;}
        lift_stage=te_alloc(len*2);
        if(!lift_stage){op1_toast("no memory");return;}
        lib.len=len;lib.ch=ch;lib.pos=0;lib.fd=-1;lib.slot=lift_stage;lib.job=LJ_LIFT;return;
    }
    if (te.t < 0 || te.t==EDIT_TRACK || te_busy() || lib.job || lib.dropping) { op1_toast("busy"); return; }
    int32_t a, b; te_sel_range(&a, &b);
    if (b <= a) return;
    if (b - a >= 0x3C8FE8) { op1_toast("max 90 s"); return; }   /* (the clipboard's 90 s) */
    lib.sa = a; lib.len = b - a; lib.pos = 0; lib.fd = -1; lib.slot = 0; lib.ch = te.t; lib.job = LJ_LIFT;
}
static void lib_drop_done(void)                          /* the tape is drained (or the queue never answered) */
{
    lib.dropping = 0;
    if (te.t < 0) { op1_toast("dropped"); return; }
    op1_toast("dropped");
    if (lib.dpos >= te.a0 && lib.dpos + lib.dlen <= te.a1) te_rescan();
    else { const int t = te.t; te_close(); if (te_open(t, lib.dpos)) op1_toast("editor closed"); }
}
static void lib_drop_start(void)
{
    int mask = 0; int32_t len = 0;
    if (te.t < 0 || te_busy() || lib.job || lib.dropping || op1_tape_transport()!=OP1_TAPE_STOPPED || op1_tape_stefan()) { op1_toast("busy"); return; }
    int track=te.t; if(track<0||track>3)return;
    if (op1_clipboard_info(&mask, &len) != 1 || len <= 0) { op1_toast("nothing to drop"); return; }
    if (mask & (mask - 1)) { op1_toast("all tracks: use the tape"); return; }
    const int32_t pos = te.s1 > te.s0 ? te.s0 : te.head;
    if (pos < 0 || pos + len > TE_MAXLEN) { op1_toast("no room"); return; }
    lib.nkeep = 0;
    int n = op1_tape_clips_get(track, stage, 512);
    if(n<0){op1_toast("tape busy");return;}if(n>512)n=512;
    for (int i = 0; i < n && lib.nkeep<2; i++) {                        /* only the clips across the two ends keep a part */
        const int32_t a = stage[i].start, b = stage[i].stop;
        if (a < pos && b > pos && pos - a >= LIB_MINCLIP) { lib.keep[lib.nkeep].a = a; lib.keep[lib.nkeep].b = pos; lib.nkeep++; }
        if (lib.nkeep<2 && a < pos + len && b > pos + len && b - pos - len >= LIB_MINCLIP) { lib.keep[lib.nkeep].a = pos + len; lib.keep[lib.nkeep].b = b; lib.nkeep++; }
        
    }
    lib.dtrack = (uint8_t)track; lib.dpos = pos; lib.dlen = len; lib.drop_t0 = CYCLES() | 1; lib.dropping = 1;
    LIB_CLIP_DROP(track, pos);
}
static void lib_edit(int drop, int before)               /* OP1_EV_TAPE_EDIT, main loop: the drop's after report */
{
    if (!drop || before || lib.dropping != 1) return;
    lib.dropping = 2;
    int n = op1_tape_clips_get(lib.dtrack, stage, 512), add = 0;
    if (n < 0) return;
    for (int k = 0; k < lib.nkeep; k++) {
        const te_span p = lib.keep[k]; int hit = 0;
        for (int i = 0; i < n; i++) if (stage[i].start < p.b && stage[i].stop > p.a) hit = 1;
        if (!hit && n < 512) { stage[n].start = p.a; stage[n].stop = p.b; n++; add = 1; }
    }
    if (!add) return;
    for (int i = 1; i < n; i++) for (int k = i; k > 0 && stage[k].start < stage[k - 1].start; k--) { op1_tape_clip x = stage[k]; stage[k] = stage[k - 1]; stage[k - 1] = x; }
    if (op1_tape_clips_set(lib.dtrack, stage, n) < 0) op1_toast("clips not kept");
    else op1_tape_notes_stale(1 << lib.dtrack);
}
static void lib_drained(void) { if (lib.dropping == 2) lib_drop_done(); }

/* ---- main loop ---- */
