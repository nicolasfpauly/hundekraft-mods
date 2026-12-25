/*
 * Presets for FX, LFOs and sequencers (arch/fx-presets.md; design: OP1-Emulator docs/presets-everywhere-design-2026-12-11.md,
 * phases 1, 3 and 4). Built as the feature file plugins/fxpresets (fxpresets.knl, cold tier), not into the core: it
 * registers kn_fxp_impl (kn_fxpre.h kn_fxp_ops_t) at OP1_EV_REGISTER and runs kn_fxp_service at OP1_EV_SERVICE; the
 * core's lists, key routes and SysEx lane call it only through kn_fxp_ops. "They all work the same" : one store,
 * one cache layout and one list behaviour for the four kinds (kn_fxpre.h KN_PK_*).
 *
 * Store (op1.db), one row a preset; the type is a name, never a number (preset identity), so a preset follows its plugin:
 *   fx_user  (id, type, name, words TEXT "a,..,h")                     FX type: R246's name or a plugin's order name
 *   lfo_user (id, type, name, words TEXT "a,..,h" or "a,..,h;r0,..,r63") LFO type: R246's name or a feature type's;
 *            a record type (tilt, twist, flux, matrix: words 0..1 hold a record id) keeps its 64-value record after ';'
 *   seq_user (id, side 0 synth / 1 drum, type, name, data TEXT)        a kennel/kn_seqpre.c row (endless E1;, finger F1;)
 * A row that doesn't read back (bad name, type or words) is skipped, never loaded; a table that can't be read is empty
 * and nothing is saved. Caps: KN_FXP_PER_TYPE a type (and side), KN_FXP_MAX a kind (sequencers: both sides together).
 * kn_seqpre.c makes seq_user and moves the old seqpresets rows (3.3's SEQ + MIXER slots) into it as "<type> saved n".
 * Cache: the rows of one kind in RAM (ids, types, names cut to 13; the feature's .bss), sorted by type, then name,
 * read on the main loop: the kind a list asks for, again after each change. The lists (KeyHandler, screens/fxgroups.c)
 * build their green rows from it; kn_fxp_gen tells an open list to rebuild. Values are read when a preset loads.
 * Copyright (C) 2026 Hundekraft. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE and NOTICE).
 */
#pragma GCC optimize("Os", "no-tree-loop-distribute-patterns")   /* cold UI / saver code; no memcpy / memset */
#include <stdint.h>
#include "kn_fxpre.h"
#include "kn_fxfactory.h"                                    /* factory presets (kennel/kn_fxfactory.py) */

typedef int (*row_cb)(void *, int, char **, char **);
int kn_pt_query(const char *q, row_cb cb, void *arg);           /* kn_preset_tools.c: op1.db under db2's lock (host: the test) */
void op1_toast(const char *text);

/* ---------------- pure ---------------- */
static int slen(const char *s) { int n = 0; while (s && s[n]) n++; return n; }
static int sneq(const char *a, int n, const char *b) { for (int i = 0; i < n; i++) if (a[i] != b[i] || !b[i]) return 0; return !b[n]; }
static int scmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (uint8_t)*a - (uint8_t)*b; }
static void scpy(char *d, const char *s, int max) { int i = 0; for (; s && s[i] && i < max; i++) d[i] = s[i]; d[i] = 0; }
static int name_c(char c) { return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == ' ' || c == '_' || c == '-'; }
int kn_fxp_name_ok(const char *s, int max)
{
    int n = slen(s);
    if (n < 1 || n > max || s[0] == ' ' || s[n - 1] == ' ') return 0;
    for (int i = 0; i < n; i++) if (!name_c(s[i])) return 0;
    return 1;
}

void kn_fxp_words(int plugin, const int16_t *rg, const int16_t *p, int16_t *w)
{
    static const int16_t def[8][2] = { { 64, 14528 }, { 0, 24576 }, { 0, 22528 }, { 8192, 32767 }, { 0, 0 },
                                       { 0, 32767 }, { 0, 32767 }, { 0, 32767 } };   /* dispatcher.c fx_rng_default */
    for (int k = 0; k < (plugin ? 8 : 4); k++) {
        if (k == 4) continue;                                    /* the selector: the core's, from the type */
        int lo = rg[k * 3], hi = rg[k * 3 + 1], v = p[k];
        if (plugin && hi <= lo) { lo = def[k][0]; hi = def[k][1]; }
        if (hi < lo) continue;                                   /* (a stock row not filled: the word stays) */
        if (k > 4 && v < 0 && lo <= 0) v &= 0x7FFF;              /* kn_fx_word_safe: a packed field keeps its bits */
        w[k] = (int16_t)(v < lo ? lo : v > hi ? hi : v);
    }
}
void kn_lfp_words(int feature, const int16_t *rg, const int16_t *p, int16_t *w)
{
    for (int k = 0; k < 8; k++) {
        if (feature) { w[k] = p[k]; continue; }                  /* packed fields and the marker: as saved */
        const int lo = rg[k * 3], hi = rg[k * 3 + 1], v = p[k];
        if (hi < lo) continue;                                   /* a row not filled: the live word stays */
        w[k] = (int16_t)(v < lo ? lo : v > hi ? hi : v);         /* R246's patch check asserts outside the row */
    }
}
#define HOLD_MS      2000
#define HOLD_CLOCK   1000                                         /* the clock is drawn over the last second, 320 .. 0 */
#define HOLD_NAME    1000                                         /* held on this long after the save: the letter grid, to rename it */
/* Hold-to-save (arch/fx-presets.md): which kind a held key saves, 0 FX / 1 LFO / 2 sequencer (KN_PK_*), -1 none. code T3
 * 0x08 / T4 0x09 / SEQ 0x15; pre the mode before the press (synth 0 or drum 1 only), mode and screen now: T3 on an FX
 * page (screens 8..15), T4 on an LFO page (0x18..0x1E), both in the mode they were pressed in; SEQ in the sequencer
 * screen (7) or still in the pre mode (a held-back SEQ: kn_midi.c's SEQ + TAPE view sends it at its release). */
int kn_hold_target(int code, int pre, int mode, int screen)
{
    if (code == 0x15 && pre == 7 && mode == 7) return KN_PK_SEQS;
    if (pre != 0 && pre != 1) return -1;
    if (code == 0x08) return mode == pre && screen >= 8 && screen <= 15 ? KN_PK_FX : -1;
    if (code == 0x09) return mode == pre && screen >= 0x18 && screen <= 0x1E ? KN_PK_LFO : -1;
    if (code == 0x15) return mode == 7 || mode == pre ? KN_PK_SEQS : -1;
    return -1;
}
/* what a hold does at ms: done 0 nothing yet, 1 saved at saved_ms, 2 over (failed, or the grid was opened) */
int kn_hold_step(int ms, int done, int saved_ms)
{
    if (done == 1) return ms - saved_ms >= HOLD_NAME ? KN_HOLD_NAME : KN_HOLD_NONE;
    if (done || ms < HOLD_MS - HOLD_CLOCK) return KN_HOLD_NONE;
    return ms >= HOLD_MS ? KN_HOLD_SAVE : KN_HOLD_CLOCK;
}
int kn_hk_key(kn_hk_t *s, int code, int pressed, int take, int (*replay)(int code))
{
    if (s->pass == code) { if (!pressed) s->pass = 0; return 0; }   /* our own tap, sent on to everyone */
    if (pressed) {
        s->code = 0; s->taken = 0; s->clocked = 0; s->ate = 0;
        if (!take) return 0;
        s->code = (uint8_t)code; s->taken = take == 1;
        return s->taken;
    }
    if (code != s->code) return 0;
    const int taken = s->taken;
    s->code = 0; s->taken = 0;
    s->ate = s->clocked ? (uint8_t)code : 0;
    if (!taken) return 0;
    if (!s->clocked) { s->pass = (uint8_t)code; if (!replay(code)) s->pass = 0; }   /* a tap: R246 gets press and release */
    return 1;                                                     /* held to the clock: R246 gets nothing */
}
int kn_lfp_rec_marker(int m) { return m == 0xB3 || m == 0xC7 || m == 0xAA || m == 0xAB; }   /* matrix, flux, tilt, twist */

static char *put_i(char *o, int v)
{
    char t[8]; int n = 0;
    uint32_t u = v < 0 ? (uint32_t)-v : (uint32_t)v;
    if (v < 0) *o++ = '-';
    do { t[n++] = (char)('0' + u % 10); u /= 10; } while (u);
    while (n) *o++ = t[--n];
    return o;
}
static char *ints_text(const int16_t *w, int n, char *o) { for (int k = 0; k < n; k++) { if (k) *o++ = ','; o = put_i(o, w[k]); } *o = 0; return o; }
int kn_fxp_words_text(const int16_t *w, char *out) { return (int)(ints_text(w, 8, out) - out); }
static const char *get_i(const char *t, int32_t *v)              /* an int (bounded); 0 if none */
{
    int neg = *t == '-', d = 0; int32_t x = 0;
    if (neg) t++;
    while (*t >= '0' && *t <= '9') { if (++d > 6) return 0; x = x * 10 + (*t++ - '0'); }
    if (!d) return 0;
    *v = neg ? -x : x;
    return t;
}
static const char *ints_parse(const char *t, int16_t *w, int n)  /* n ints "a,b,.."; the end, 0 bad */
{
    for (int k = 0; k < n; k++) {
        int32_t v;
        while (*t == ' ') t++;
        if (!(t = get_i(t, &v)) || v < -32768 || v > 32767) return 0;
        w[k] = (int16_t)v;
        while (*t == ' ') t++;
        if (k < n - 1 && *t++ != ',') return 0;
    }
    return t;
}
int kn_fxp_words_parse(const char *t, int16_t *w) { t = ints_parse(t, w, 8); return !t || *t; }
int kn_lfp_val_parse(const char *t, int16_t *w, int16_t *rec, int *nrec)
{
    *nrec = 0;
    if (!(t = ints_parse(t, w, 8))) return 1;
    if (!*t) return 0;
    if (*t++ != ';' || !(t = ints_parse(t, rec, KN_PK_REC)) || *t) return 1;
    *nrec = KN_PK_REC;
    return 0;
}
int kn_sp_pat_ok(const char *type, const char *p, int n)
{
    const char c = !scmp(type, "endless") ? 'E' : !scmp(type, "finger") ? 'F' : 0;
    if (!c || n < 4 || n > KN_PK_PAT || p[0] != c || p[1] != '1' || p[2] != ';') return 0;
    for (int i = 0; i < n; i++) {
        const char x = p[i];
        if (!((x >= '0' && x <= '9') || (x >= 'A' && x <= 'F') || x == 'x' || x == ':' || x == '.' || x == ',' || x == '/' ||
              x == ';' || x == '-')) return 0;
    }
    return 1;
}

/* a tiny reader for one flat JSON object: the value after "key": in t[0..n) */
static int ws(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }
static int jkey(const char *t, int n, const char *key)            /* index after the key's ':', -1 */
{
    int kl = slen(key), depth = 0;
    for (int i = 0; i < n; i++) {
        char c = t[i];
        if (c == '{' || c == '[') depth++;
        else if (c == '}' || c == ']') depth--;
        else if (c == '"') {
            int j = i + 1;
            while (j < n && t[j] != '"') { if (t[j] == '\\') j++; j++; }
            if (j >= n) return -1;
            if (depth == 1 && j - i - 1 == kl && sneq(t + i + 1, kl, key)) {
                int k = j + 1;
                while (k < n && ws(t[k])) k++;
                if (k < n && t[k] == ':') { k++; while (k < n && ws(t[k])) k++; return k; }
            }
            i = j;
        }
    }
    return -1;
}
static int jraw(const char *t, int n, const char *key, const char **s)   /* a plain string (no escapes): its length, -1 */
{
    int i = jkey(t, n, key), m = 0;
    if (i < 0 || t[i] != '"') return -1;
    *s = t + ++i;
    for (; i < n && t[i] != '"'; i++, m++) if (t[i] == '\\') return -1;
    return i < n ? m : -1;
}
static int jstr(const char *t, int n, const char *key, char *out, int max)   /* 0 ok: a plain string <= max */
{
    const char *s; const int m = jraw(t, n, key, &s);
    if (m < 0 || m > max) return 1;
    for (int i = 0; i < m; i++) out[i] = s[i];
    out[m] = 0;
    return 0;
}
static int jints(const char *t, int n, const char *key, int16_t *w, int cnt)   /* 0 ok: exactly cnt ints in range */
{
    int i = jkey(t, n, key);
    if (i < 0 || t[i] != '[') return 1;
    i++;
    for (int k = 0; k < cnt; k++) {
        while (i < n && ws(t[i])) i++;
        int32_t v; char num[8]; int m = 0;
        while (i < n && m < 7 && (t[i] == '-' || (t[i] >= '0' && t[i] <= '9'))) num[m++] = t[i++];
        num[m] = 0;
        const char *e = get_i(num, &v);
        if (!e || *e || v < -32768 || v > 32767) return 1;
        w[k] = (int16_t)v;
        while (i < n && ws(t[i])) i++;
        if (i >= n || t[i] != (k < cnt - 1 ? ',' : ']')) return 1;
        i++;
    }
    return 0;
}
static const char *const kind_name[KN_PK_N] = { "fx", "lfo", "seq-synth", "seq-drum" };
int kn_pk_json(int k, const char *t, int n, char *type, int16_t *w, int16_t *rec, int *nrec, const char **pat, int *npat)
{
    int a = 0, b = n;
    while (a < b && ws(t[a])) a++;
    while (b > a && (ws(t[b - 1]) || !t[b - 1])) b--;
    if (b - a < 2 || t[a] != '{' || t[b - 1] != '}') return 1;
    t += a; n = b - a;
    char kind[12];
    if (jstr(t, n, "kind", kind, 11)) return 1;
    if (k < 0 || k >= KN_PK_N || scmp(kind, kind_name[k])) return 2;
    if (jstr(t, n, "type", type, KN_FXP_TYPE) || !kn_fxp_name_ok(type, KN_FXP_TYPE)) return 3;
    if (k >= KN_PK_SEQS) {
        const int m = jraw(t, n, "pattern", pat);
        if (m < 0 || !kn_sp_pat_ok(type, *pat, m)) return 5;
        *npat = m;
        return 0;
    }
    if (jints(t, n, "words", w, 8)) return 4;
    if (nrec) *nrec = 0;
    if (k == KN_PK_LFO && jkey(t, n, "rec") >= 0) {
        if (jints(t, n, "rec", rec, KN_PK_REC)) return 4;
        *nrec = KN_PK_REC;
    }
    return 0;
}
int kn_fxp_json(const char *t, int n, char *type, int16_t *w) { return kn_pk_json(KN_PK_FX, t, n, type, w, 0, 0, 0, 0); }

/* ---------------- the cache ----------------
 * One kind at a time (the feature's .bss, cold tier: about 11 KB for 512 rows): ids, a type index per row, the names
 * cut to KN_PK_NAMEC (the screen shows 13), the type names once. It holds the kind a list asked for last (find_type
 * records it; the main loop loads it, bumps kn_fxp_gen and the list rebuilds) or the kind changed last. Asked for
 * another kind, every accessor answers "none". Values (words, records, patterns), full names and the caps stay in
 * op1.db: loads, name checks and counts are SQL on the main loop. */
#define KN_PK_NAMEC 13
#define KN_PK_ROWS  (KN_FXP_MAX + KN_FAC_N)                     /* op1.db's rows and the factory presets */
static int32_t c_id[KN_PK_ROWS];
static uint8_t c_type[KN_PK_ROWS];
static char c_name[KN_PK_ROWS][KN_PK_NAMEC + 1];
static char c_types[KN_FXP_TYPES][KN_FXP_TYPE + 1];
static int nrows, ntypes;
static volatile int8_t ck = -1, want = -1;                        /* the kind cached (-1 none, or loading); the list's */
volatile uint32_t kn_fxp_gen;
static uint8_t table_state[3];                                    /* fx, lfo, seq: 0 not read, 1 ok, 2 broken */
static int tb(int k) { return k < KN_PK_SEQS ? k : 2; }
static int ok_k(int k, int i) { return k >= 0 && k == ck && i >= 0 && i < nrows; }
int kn_pk_n(int k) { return k >= 0 && k == ck ? nrows : 0; }
int32_t kn_pk_id(int k, int i) { return ok_k(k, i) ? c_id[i] : -1; }
const char *kn_pk_name(int k, int i) { return ok_k(k, i) ? c_name[i] : 0; }
const char *kn_pk_type(int k, int i) { return ok_k(k, i) && c_type[i] < ntypes ? c_types[c_type[i]] : 0; }
int kn_pk_find_type(int k, const char *type, int len, int *first)
{
    *first = 0;
    if (k < 0 || k >= KN_PK_N) return 0;
    want = (int8_t)k;                                             /* the list's kind: kept loaded (kn_fxp_service) */
    if (k != ck) return 0;
    int t = 0;
    while (t < ntypes && !sneq(type, len, c_types[t])) t++;
    int i = 0;
    while (i < nrows && c_type[i] != t) i++;
    *first = i;
    int e = i;
    while (e < nrows && c_type[e] == t) e++;
    return t < ntypes ? e - i : 0;
}
int kn_pk_find_id(int k, int32_t id) { for (int i = 0; i < kn_pk_n(k); i++) if (c_id[i] == id) return i; return -1; }
int kn_pk_cached(void) { return ck; }

/* one buffer for every statement and value (main loop and boot only): statements are built in the head
 * (sql[0..SQL_HEAD)); a row's value (a pattern up to KN_PK_PAT), a disk file being imported and a loaded value sit at
 * VALP. A statement that carries a value is its head moved to end at VALP, the value, and a short tail (run_val). */
#define SQL_HEAD 512
static char sql[SQL_HEAD + KN_PK_PAT + 256];
#define VALP     (sql + SQL_HEAD)
#define VAL_MAX  ((int)sizeof sql - SQL_HEAD - 64)               /* a value's length at most (tail room) */
static char *cat(char *o, const char *s) { while (*s && o < sql + SQL_HEAD - 2) *o++ = *s++; *o = 0; return o; }
static char *cat_q(char *o, const char *s)                       /* SQL text, ' doubled (names can't hold one) */
{
    *o++ = '\'';
    for (; *s && o < sql + SQL_HEAD - 4; s++) { if (*s == '\'') *o++ = '\''; *o++ = *s; }
    *o++ = '\''; *o = 0;
    return o;
}
static char *cat_n(char *o, int32_t v) { o = put_i(o, v); *o = 0; return o; }
static void mv(char *d, const char *s, int n)                     /* memmove (no libc) */
{
    if (d < s) for (int i = 0; i < n; i++) d[i] = s[i];
    else for (int i = n - 1; i >= 0; i--) d[i] = s[i];
}
static int run_val(char *head_end, const char *tail)             /* head sql[0..head_end) + VALP's text + tail */
{
    const int hn = (int)(head_end - sql);
    char *s = VALP - hn, *o = VALP + slen(VALP);
    mv(s, sql, hn);
    while (*tail && o < sql + sizeof sql - 1) *o++ = *tail++;
    *o = 0;
    return *tail ? -1 : kn_pt_query(s, 0, 0);
}
static const char *const tbl[3] = { "fx_user", "lfo_user", "seq_user" };
static const char *const vcol[3] = { "words", "words", "data" };
static char *cat_where(char *o, int k)                            /* " FROM <table> WHERE <the kind's rows>" */
{
    o = cat(cat(cat(o, " FROM "), tbl[tb(k)]), " WHERE ");
    return k >= KN_PK_SEQS ? cat_n(cat(o, "side="), k - KN_PK_SEQS) : cat(o, "1");
}

static int16_t ld_rec[KN_PK_REC];
static void add_row(const char *type, const char *name, int32_t id)
{
    const int r = nrows;
    if (r >= KN_PK_ROWS) return;
    if (!ntypes || scmp(c_types[ntypes - 1], type)) {             /* a new type (rows come grouped by type) */
        if (ntypes >= KN_FXP_TYPES) return;
        scpy(c_types[ntypes++], type, KN_FXP_TYPE);
    }
    c_type[r] = (uint8_t)(ntypes - 1);
    c_id[r] = id;
    scpy(c_name[r], name, KN_PK_NAMEC);
    nrows++;
}
/* factory presets (kn_fxfactory.h, sorted like the SELECT): merged in by type, after a type's own presets; only types on
 * this OP-1. Read-only: not in op1.db, so no cap, name check, export or SysEx list sees them */
static int fac_i, nfac;
#ifdef OP1_HOST
int kn_fac_host_off;                                              /* fxpre_test: the older checks run without them */
#endif
static void fac_until(int k, const char *type)                    /* those before type (0: the rest of the kind) */
{
#ifdef OP1_HOST
    if (kn_fac_host_off) return;
#endif
    for (; fac_i < KN_FAC_N && kn_fac[fac_i].k <= k; fac_i++) {
        const kn_fac_t *f = &kn_fac[fac_i];
        if (f->k < k) continue;
        if (type && scmp(f->type, type) >= 0) return;
        if (kn_pk_type_here(k, f->type)) { add_row(f->type, f->name, KN_PK_FAC_ID + fac_i); nfac++; }
    }
}
static int is_fac(int32_t id) { return id >= KN_PK_FAC_ID && id < KN_PK_FAC_ID + KN_FAC_N; }
static int load_cb(void *arg, int n, char **v, char **c)
{
    (void)c;
    if (nrows - nfac >= KN_FXP_MAX || n < 4 || !v[0] || !v[1] || !v[2] || !v[3]) return 0;
    int32_t id;
    const char *e = get_i(v[0], &id);
    if (!e || *e || id <= 0 || id >= KN_PK_FAC_ID) return 0;
    if (!kn_fxp_name_ok(v[1], KN_FXP_TYPE) || !kn_fxp_name_ok(v[2], KN_FXP_NAME)) return 0;
    int16_t w[8]; int nrec = 0;
    const int k = (int)(intptr_t)arg;
    if (k == KN_PK_FX ? kn_fxp_words_parse(v[3], w) : k == KN_PK_LFO ? kn_lfp_val_parse(v[3], w, ld_rec, &nrec) : 0)
        return 0;                                                 /* (a row that doesn't read back is never listed) */
    if (!ntypes || scmp(c_types[ntypes - 1], v[1])) fac_until(k, v[1]);   /* a new type: the factory rows before it */
    add_row(v[1], v[2], id);
    return 0;
}
static const char *const create[3] = {
    "CREATE TABLE IF NOT EXISTS fx_user (id INTEGER PRIMARY KEY, type TEXT NOT NULL, name TEXT NOT NULL, words TEXT NOT NULL)",
    "CREATE TABLE IF NOT EXISTS lfo_user (id INTEGER PRIMARY KEY, type TEXT NOT NULL, name TEXT NOT NULL, words TEXT NOT NULL)",
    "CREATE TABLE IF NOT EXISTS seq_user (id INTEGER PRIMARY KEY, side INTEGER NOT NULL, type TEXT NOT NULL, "
    "name TEXT NOT NULL, data TEXT NOT NULL)" };
static int tbl_ok(int k)                                          /* the kind's table is there: 1 */
{
    const int t = tb(k);
    if (table_state[t] != 1) table_state[t] = kn_pt_query(create[t], 0, 0) ? 2 : 1;
    return table_state[t] == 1;
}
int kn_pk_load(int k)
{
    if (k < 0 || k >= KN_PK_N) return 1;
    ck = -1;                                                      /* KeyHandler: nothing while it fills */
    nrows = ntypes = fac_i = nfac = 0;
    int r = 1;
    if (tbl_ok(k)) {
        /* (a sequencer row's value isn't read: '' instead of its pattern) */
        char *o = cat(cat(sql, "SELECT id,type,name,"), k >= KN_PK_SEQS ? "''" : "words");
        cat(cat_where(o, k), " ORDER BY type,name,id LIMIT 1024");
        r = kn_pt_query(sql, load_cb, (void *)(intptr_t)k) != 0;
        if (r) nrows = ntypes = fac_i = nfac = 0;                 /* unreadable: the factory rows only */
    }
    fac_until(k, 0);
    ck = (int8_t)k;
    kn_fxp_gen++;
    return r;
}
static int int_cb(void *arg, int n, char **v, char **c)
{
    (void)c;
    int32_t x;
    const char *e = n > 0 && v[0] ? get_i(v[0], &x) : 0;
    if (e && !*e && *(int32_t *)arg < 0) *(int32_t *)arg = x;
    return 0;
}
int32_t kn_pk_lookup(int k, const char *type, const char *name)  /* main loop: the row id, -1 none, -2 error */
{
    int32_t id = -1;
    if (!tbl_ok(k)) return -2;
    char *o = cat_q(cat(cat_where(cat(sql, "SELECT id"), k), " AND type="), type);
    cat(cat_q(cat(o, " AND name="), name), " ORDER BY id");
    return kn_pt_query(sql, int_cb, &id) ? -2 : id;
}
static int count_rows(int k, const char *type)                    /* rows of a type (0: of the kind; sequencers: both sides) */
{
    int32_t n = -1;
    char *o = cat(cat(cat(sql, "SELECT count(*) FROM "), tbl[tb(k)]), " WHERE ");
    if (!type) cat(o, "1");
    else cat_q(cat(k >= KN_PK_SEQS ? cat(cat_n(cat(o, "side="), k - KN_PK_SEQS), " AND ") : o, "type="), type);
    return kn_pt_query(sql, int_cb, &n) || n < 0 ? 0x7FFF : n;    /* unreadable: full (nothing saved) */
}
/* The name a hold-to-save gives: "<type> <n>" (the list shows it upper case), n = 1 + the highest number any preset of
 * that type (this kind and side, factory presets too) has as "<type> <n>"; 1 when none has. 0 ok, -1 the table is
 * unreadable or n would not fit. Main loop. A deleted preset's number is reused only when it was the highest. */
static int num_after(const char *type, const char *name)           /* "<type> <digits>": the number, else -1 */
{
    const int n = slen(type);
    if (!sneq(name, n, type) || name[n] != ' ' || name[n + 1] < '0' || name[n + 1] > '9') return -1;
    int32_t v = 0;
    for (const char *c = name + n + 1; *c; c++) { if (*c < '0' || *c > '9' || v > 9999) return -1; v = v * 10 + (*c - '0'); }
    return v;
}
int kn_pk_next_name(int k, const char *type, char *out)
{
    if (k < 0 || k >= KN_PK_N || !kn_fxp_name_ok(type, KN_FXP_TYPE) || !tbl_ok(k)) return -1;
    int32_t hi = -1;
    char *q = cat_n(cat(sql, "SELECT max(CAST(substr(name,"), slen(type) + 2);
    q = cat(q, ") AS INTEGER)) FROM ");
    q = cat(q, tbl[tb(k)]);
    q = cat(q, " WHERE ");
    if (k >= KN_PK_SEQS) q = cat(cat_n(cat(q, "side="), k - KN_PK_SEQS), " AND ");
    q = cat_q(cat(q, "type="), type);
    q = cat(q, " AND name GLOB ");
    char pat[KN_FXP_TYPE + 8];
    scpy(pat, type, KN_FXP_TYPE);
    scpy(pat + slen(pat), " [0-9]*", 7);
    q = cat_q(q, pat);
    if (kn_pt_query(sql, int_cb, &hi)) return -1;
    int32_t top = hi < 0 ? 0 : hi;
#ifdef OP1_HOST
    if (!kn_fac_host_off)
#endif
    for (int i = 0; i < KN_FAC_N; i++) {
        const kn_fac_t *f = &kn_fac[i];
        if (f->k == k && !scmp(f->type, type)) { const int v = num_after(type, f->name); if (v > top) top = v; }
    }
    if (top >= 9999) return -1;
    char *w = out;
    for (const char *c = type; *c; c++) *w++ = *c;
    *w++ = ' ';
    *put_i(w, top + 1) = 0;
    return 0;
}
/* NAME ON SAVE = AUTO: the name the grid would have offered (initial: the preset loaded last, or "") and, when that is
 * taken, with _1, _2 ... as the sound save does; no initial name: the next "<type> <n>". 0 ok (out holds KN_FXP_NAME + 1) */
int kn_pk_auto_name(int k, const char *type, const char *initial, char *out)
{
    if (!initial || !initial[0]) return kn_pk_next_name(k, type, out);
    const int n = slen(initial);
    for (int i = 0; i < 100; i++) {
        char suf[4] = { 0 };
        if (i) { suf[0] = '_'; char *e = put_i(suf + 1, i); *e = 0; }
        const int room = KN_FXP_NAME - slen(suf);
        scpy(out, initial, n < room ? n : room);
        scpy(out + slen(out), suf, 3);
        if (!kn_fxp_name_ok(out, KN_FXP_NAME)) return -1;
        const int32_t old = kn_pk_lookup(k, type, out);
        if (old == -2) return -1;
        if (old < 0) return 0;
    }
    return -1;
}
static int pk_add_n(int k, const char *type, const char *name, const char *val, int vlen, int replace)
{
    if (k < 0 || k >= KN_PK_N || !kn_fxp_name_ok(type, KN_FXP_TYPE)) return KN_FXP_E_TYPE;
    if (!kn_fxp_name_ok(name, KN_FXP_NAME)) return KN_FXP_E_NAME;
    if (vlen <= 0 || vlen > VAL_MAX) return KN_FXP_E_DB;
    for (int i = 0; i < vlen; i++) if (val[i] == '\'' || !val[i]) return KN_FXP_E_DB;   /* (values never hold one) */
    if (val != VALP) mv(VALP, val, vlen);                         /* first: val may sit in the head (a file's text) */
    VALP[vlen] = 0;
    if (!tbl_ok(k)) return KN_FXP_E_DB;
    const int32_t old = kn_pk_lookup(k, type, name);
    if (old == -2) return KN_FXP_E_DB;
    char *o;
    if (old >= 0) {
        if (!replace) return KN_FXP_E_TAKEN;
        o = cat(cat(cat(cat(cat(sql, "UPDATE "), tbl[tb(k)]), " SET "), vcol[tb(k)]), "='");
        char tail[24] = "' WHERE id=";
        *put_i(tail + 11, old) = 0;
        if (run_val(o, tail)) return KN_FXP_E_DB;
        o = cat_q(cat(cat_where(cat(sql, "DELETE"), k), " AND type="), type);   /* a replace keeps one row */
        o = cat_q(cat(o, " AND name="), name);
        cat_n(cat(o, " AND id<>"), old);
        kn_pt_query(sql, 0, 0);
    } else {
        if (count_rows(k, type) >= KN_FXP_PER_TYPE) return KN_FXP_E_TYPE_FULL;
        if (count_rows(k, 0) >= KN_FXP_MAX) return KN_FXP_E_FULL;
        o = cat(cat(cat(sql, "INSERT INTO "), tbl[tb(k)]), k >= KN_PK_SEQS ? " (side,type,name,data) VALUES (" : " (type,name,words) VALUES (");
        if (k >= KN_PK_SEQS) o = cat(cat_n(o, k - KN_PK_SEQS), ",");
        o = cat_q(o, type);
        o = cat(cat_q(cat(o, ","), name), ",'");
        if (run_val(o, "')")) return KN_FXP_E_DB;
    }
    kn_pk_load(k);
    return KN_FXP_OK;
}
int kn_pk_add(int k, const char *type, const char *name, const char *val, int replace)
{
    return pk_add_n(k, type, name, val, slen(val), replace);
}
int kn_fxp_add(const char *type, const char *name, const int16_t *w, int replace)
{
    char wt[72];
    kn_fxp_words_text(w, wt);
    return kn_pk_add(KN_PK_FX, type, name, wt, replace);
}
int kn_pk_rename(int k, int32_t id, const char *to)
{
    if (is_fac(id)) return KN_FXP_E_FACTORY;
    if (ck != k) kn_pk_load(k);
    const int i = kn_pk_find_id(k, id);
    if (i < 0) return KN_FXP_E_ABSENT;
    if (!kn_fxp_name_ok(to, KN_FXP_NAME)) return KN_FXP_E_NAME;
    char type[KN_FXP_TYPE + 1];
    scpy(type, kn_pk_type(k, i), KN_FXP_TYPE);
    const int32_t other = kn_pk_lookup(k, type, to);
    if (other == id) return KN_FXP_OK;
    if (other != -1) return other == -2 ? KN_FXP_E_DB : KN_FXP_E_TAKEN;
    cat_n(cat(cat_q(cat(cat(cat(sql, "UPDATE "), tbl[tb(k)]), " SET name="), to), " WHERE id="), id);
    if (kn_pt_query(sql, 0, 0)) return KN_FXP_E_DB;
    kn_pk_load(k);
    return KN_FXP_OK;
}
int kn_pk_delete(int k, int32_t id)
{
    if (is_fac(id)) return KN_FXP_E_FACTORY;
    if (ck != k) kn_pk_load(k);
    if (kn_pk_find_id(k, id) < 0) return KN_FXP_E_ABSENT;
    cat_n(cat(cat(cat(sql, "DELETE FROM "), tbl[tb(k)]), " WHERE id="), id);
    if (kn_pt_query(sql, 0, 0)) return KN_FXP_E_DB;
    kn_pk_load(k);
    return KN_FXP_OK;
}
int kn_pk_remove(int k, const char *type, const char *name)
{
    if (k < 0 || k >= KN_PK_N) return KN_FXP_E_TYPE;
    if (!tbl_ok(k)) return KN_FXP_E_DB;
    const int32_t id = kn_pk_lookup(k, type, name);
    if (id < 0) return id == -2 ? KN_FXP_E_DB : KN_FXP_E_ABSENT;
    char *o = cat_q(cat(cat_where(cat(sql, "DELETE"), k), " AND type="), type);
    cat_q(cat(o, " AND name="), name);
    if (kn_pt_query(sql, 0, 0)) return KN_FXP_E_DB;
    kn_pk_load(k);
    return KN_FXP_OK;
}
typedef struct { char *out; int max, len; } val_t;
static int val_cb(void *arg, int n, char **v, char **c)
{
    (void)c;
    val_t *x = (val_t *)arg;
    if (x->len >= 0 || n < 1 || !v[0]) return 0;
    const int m = slen(v[0]);
    if (m >= x->max) return 0;
    scpy(x->out, v[0], m);
    x->len = m;
    return 0;
}
static char *sel_val(int k, int32_t id)                           /* "SELECT <value> FROM <table> WHERE id=<id>" */
{
    return cat_n(cat(cat(cat(cat(cat(sql, "SELECT "), vcol[tb(k)]), " FROM "), tbl[tb(k)]), " WHERE id="), id);
}
int kn_pk_val(int k, int32_t id, char *out, int max)              /* out may be VALP (the statement stays in the head) */
{
    val_t x = { out, max, -1 };
    if (is_fac(id)) {                                             /* a factory preset: its text */
        const char *s = kn_fac[id - KN_PK_FAC_ID].val;
        const int m = slen(s);
        if (kn_fac[id - KN_PK_FAC_ID].k != k || m >= max) return -1;
        mv(out, s, m + 1);
        return m;
    }
    sel_val(k, id);
    return kn_pt_query(sql, val_cb, &x) ? -1 : x.len;
}
const char *kn_fxp_reason(int r)
{
    static const char *const t[] = { "saved", "name not allowed", "name taken", "64 presets: full", "512 presets: full",
                                     "not saved", "preset gone", "unknown type", "factory preset" };
    return r >= 0 && r <= KN_FXP_E_FACTORY ? t[r] : "not saved";
}

/* an import (SysEx, disk mode): the JSON's kind and type must be the path's and on this OP-1; a replace keeps one row.
 * json may be VALP (a disk file): it is read before VALP is written. */
int kn_pk_import(int k, const char *folder, const char *name, const char *json, int n)
{
    if (!json) { const int e = kn_pk_remove(k, folder, name); return !e ? KN_FXP_I_REMOVED : e == KN_FXP_E_ABSENT ? KN_FXP_I_ABSENT : KN_FXP_I_NOT_DELETED; }
    char type[KN_FXP_TYPE + 1]; int16_t w[8], rec[KN_PK_REC]; int nrec = 0, npat = 0; const char *pat = 0;
    if (kn_pk_json(k, json, n, type, w, rec, &nrec, &pat, &npat) || scmp(type, folder)) return KN_FXP_I_BAD_TEXT;
    if (!kn_pk_type_here(k, type)) return KN_FXP_I_TYPE;
    if (k >= KN_PK_SEQS) { mv(VALP, pat, npat); VALP[npat] = 0; }
    else { char *o = ints_text(w, 8, VALP); if (nrec) { *o++ = ';'; ints_text(rec, nrec, o); } }
    const int had = kn_pk_lookup(k, type, name) >= 0, e = kn_pk_add(k, type, name, VALP, 1);
    return !e ? (had ? KN_FXP_I_REPLACED : KN_FXP_I_ADDED) : e == KN_FXP_E_TYPE_FULL || e == KN_FXP_E_FULL ? KN_FXP_I_FULL
         : e == KN_FXP_E_NAME ? KN_FXP_I_NAME : KN_FXP_I_WRITE;
}
#include "kn_pkdisk.c"                                         /* disk mode (kennel/kn_pkdisk.c) */
static int kn_fxp_disk(int in, const kn_fat_dev_t *dev) { return in ? kn_pkdisk_in(dev) : kn_pkdisk_out(dev); }

#ifdef OP1_HOST
static int h_find_type(int k, const char *t, int l, int *f) { return kn_pk_find_type(k, t, l, f); }
const kn_fxp_ops_t kn_fxp_impl = { h_find_type, kn_pk_id, kn_pk_name, kn_pk_type, kn_pk_find_id, 0, 0, 0, 0, 0,
                                   kn_pk_import, 0, 0, kn_fxp_disk, 0 };
#else
/* ================= the OP-1 side ================= */
#include "../op1_synth.h"
#include "../op1_feature.h"
#include "../op1_link.h"
#include "../plugins/gestures/gesture_api.h"
#include "../op1_feature_lfo.h"
#include "../op1_feature_lforec.h"
#include "kn_fx_names.h"

extern const char *op1_fx_order_names[];
extern const int op1_fx_count;
extern const op1_lfo_type *kn_lfo_types[];                        /* kennel/kn_lfo.c: the registered LFO types */
extern int kn_lfo_n;
const op1_lfo_type *kn_lfo_owner(const int16_t *w);
int kn_mx_fx_plugin(int n);                                       /* dispatcher.c: n if that plugin FX is loaded */
int kn_kq_push(int code, int down);                               /* kn_midi.c: the KeyHandler queue */
#define REFRESH_KEY   0x3F
#define REFRESH_STATE 0xA8                                        /* kn_mx 0xA5, trigger guard 0xA6, preset tools 0xA7, scenes 0xA9 */
#define SHIFT_DOWN()  (*(volatile uint8_t *)0x01DD7F78)
#define BANK_DRUM()   (*(volatile int *)0x01DE4C40 == 1)
#define CUR_MODE      (*(volatile int *)0xFF907D58)
#define CUR_SCREEN    (*(volatile int *)0x018B65C8)
#define FX_RANGE(t)   ((const int16_t *)(0x01DE5C50 + (t) * 0x30))
#define LFO_RANGE(t)  ((const int16_t *)(0x01DE5740 + (t) * 0x30))
#define SET_FX        ((void (*)(void *, const int16_t *))0x019FF664)
#define SET_LFO       ((void (*)(void *, const int16_t *))0x019FF734)
#define BG_DIRTY      ((void (*)(void *))0x0193EF3C)
#define MASTER_SAVE   ((void *)0x01AAD610)                         /* the master controller 0x01AAD608's saveable (+8) */
#define PATCH(pos, s) ((void *)(((pos) ? 0x01DDD9A8 : 0x01DDD7E8) + (s) * 0x38))
#define SLOT(pos)     (*(volatile int *)((pos) ? 0xFF8016D8 : 0xFF8016D4) & 7)
#define MODE_SEQ      7

/* ---- FX positions (0 synth, 1 drum, 2 master): live words, type and patch ---- */
typedef struct { int16_t *w; int type; void *patch; } fxpos_t;
static void pos_get(int pos, fxpos_t *p)
{
    if (pos == 2) { p->w = (int16_t *)0xFF8016C4; p->type = *(volatile int *)0xFF801090; p->patch = 0; return; }
    const int s = SLOT(pos);
    p->w = (int16_t *)((pos ? 0xFF8015C4 : 0xFF801444) + s * 16);
    p->type = ((volatile int *)(pos ? 0xFF801754 : 0xFF801734))[s];
    p->patch = PATCH(pos, s);
}
static int pos_plugin(const fxpos_t *p) { return p->type == 5 ? kn_mx_fx_plugin(p->w[4] - OP1_ENGINE_MAGIC) : 0; }
static const char *pos_name(const fxpos_t *p)                     /* the FX's saved name, 0 unknown */
{
    if (p->type < 0 || p->type > 7) return 0;
    const int e = pos_plugin(p);
    if (e) { const char *n = op1_fx_order_names[e - 1]; return n && n[0] ? n : 0; }
    return kn_stock_fx_names[p->type];
}

/* ---- LFO positions (0 synth slot, 1 drum kit): type 0..6 (4 = midi, which kennel's feature types run as) ---- */
static const char *const lfo_stock[] = { "tremolo", "value", "random", "element", "midi", "bend", "crank", 0 };
typedef struct { int16_t *w; int type, slot; void *patch; const op1_lfo_type *own; } lfopos_t;
static void lfo_get(int pos, lfopos_t *p)
{
    p->slot = SLOT(pos);
    p->w = (int16_t *)((pos ? 0xFF801644 : 0xFF8014C4) + p->slot * 16);
    p->type = ((volatile int *)(pos ? 0xFF8013A4 : 0xFF801384))[p->slot];
    p->patch = PATCH(pos, p->slot);
    p->own = p->type == 4 ? kn_lfo_owner(p->w) : 0;
}
static const char *lfo_name(const lfopos_t *p)
{
    if (p->own) return p->own->name && p->own->name[0] ? p->own->name : 0;
    return p->type >= 0 && p->type <= 6 ? lfo_stock[p->type] : 0;
}
static const char *const seq_names[] = { "pattern", "endless", "tombola", "finger", "sketch", "arpeggio" };
static const char *seq_name(int side) { const int t = kn_sp_live_type(side); return t > 0 && t < 6 ? seq_names[t] : 0; }

int kn_pk_type_here(int k, const char *type)                       /* the type is on this OP-1 */
{
    if (k == KN_PK_FX) {
        for (int i = 0; kn_stock_fx_names[i]; i++) if (!scmp(kn_stock_fx_names[i], type)) return 1;
        for (int n = 1; n < op1_fx_count; n++)
            if (op1_fx_order_names[n - 1] && !scmp(op1_fx_order_names[n - 1], type)) return kn_mx_fx_plugin(n) != 0;
        return 0;
    }
    if (k == KN_PK_LFO) {
        for (int i = 0; lfo_stock[i]; i++) if (!scmp(lfo_stock[i], type)) return 1;
        for (int i = 0; i < kn_lfo_n; i++) if (kn_lfo_types[i] && kn_lfo_types[i]->name && !scmp(kn_lfo_types[i]->name, type)) return 1;
        return 0;
    }
    return !scmp(type, "endless") || !scmp(type, "finger");          /* the sequencers with a row codec */
}

/* ---- load: KeyHandler (fxgroups.c) asks, the main loop reads the row, KeyHandler applies it ----
 * The list's turn records the request (the newest wins: a fast turn skips rows); the main loop reads the row's value
 * (kn_pk_val), parses it and posts the refresh event; on it (fxp_key -> kn_fxp_staged) the words are applied if the
 * position still has that type. A sequencer row goes from the main loop to kn_seqpre.c's staged load. */
static char last_name[KN_PK_N][3][KN_PK_NAMEC + 1], last_type[KN_PK_N][3][KN_FXP_TYPE + 1];   /* the last loaded / saved */
static void remember(int k, int pos, const char *name, const char *type) { scpy(last_name[k][pos], name, KN_PK_NAMEC); scpy(last_type[k][pos], type, KN_FXP_TYPE); }
typedef struct { uint8_t k, pos, slot, pad; int32_t id; char type[KN_FXP_TYPE + 1]; } ldreq_t;
static ldreq_t lq;                                                /* KeyHandler writes it, then bumps lq_seq */
static volatile uint32_t lq_seq, lq_done;
static struct { ldreq_t r; int nrec; int16_t w[8], rec[KN_PK_REC]; } ld;   /* the main loop's read of request ld_seq */
static volatile uint32_t ld_seq, ld_applied;
int kn_fxp_apply(int k, int pos, int32_t id, const char *row_type, int row_len)   /* 0 queued */
{
    const int i = kn_pk_find_id(k, id);
    const char *type = kn_pk_type(k, i);
    if (!type || !sneq(row_type, row_len, type)) { op1_toast_kind(OP1_TOAST_FAULT, "preset gone"); return -1; }
    const char *live; int slot = 0;
    if (k == KN_PK_FX) { fxpos_t p; pos_get(pos, &p); live = pos_name(&p); }
    else if (k == KN_PK_LFO) { lfopos_t p; lfo_get(pos, &p); live = lfo_name(&p); slot = p.slot; }
    else live = seq_name(k - KN_PK_SEQS);
    if (!live || scmp(live, type)) {                              /* (type changed elsewhere) */
        op1_toast(k == KN_PK_FX ? "pick the fx first" : k == KN_PK_LFO ? "pick the lfo first" : "pick the sequencer first");
        return -1;
    }
    lq.k = (uint8_t)k; lq.pos = (uint8_t)(k >= KN_PK_SEQS ? k - KN_PK_SEQS : pos); lq.slot = (uint8_t)slot; lq.id = id;
    scpy(lq.type, type, KN_FXP_TYPE);
    __asm__ volatile("" ::: "memory");
    lq_seq++;
    remember(k, pos, kn_pk_name(k, i), type);
    return 0;
}
static void ld_read(void)                                         /* main loop: the newest request */
{
    const uint32_t s = lq_seq;
    if (s == lq_done) return;
    ldreq_t r;
    __asm__ volatile("" ::: "memory");
    mv((char *)&r, (const char *)&lq, (int)sizeof r);              /* (no struct copy: that is a memcpy call) */
    __asm__ volatile("" ::: "memory");
    if (lq_seq != s) return;                                      /* a newer one came in while copying: next pass */
    lq_done = s;
    if (r.k >= KN_PK_SEQS) {                                      /* a pattern: kn_seqpre.c stages it (at the next bar) */
        const int n = kn_pk_val(r.k, r.id, VALP, VAL_MAX);
        if (n <= 0) op1_toast_kind(OP1_TOAST_FAULT, "preset gone");
        else if (kn_sp_stage(r.pos, VALP, n)) op1_toast("not loaded");
        return;
    }
    const int n = kn_pk_val(r.k, r.id, VALP, VAL_MAX);
    int bad = n <= 0;
    if (!bad) bad = r.k == KN_PK_FX ? kn_fxp_words_parse(VALP, ld.w) : kn_lfp_val_parse(VALP, ld.w, ld.rec, &ld.nrec);
    if (r.k == KN_PK_FX) ld.nrec = 0;
    if (bad) { op1_toast_kind(OP1_TOAST_FAULT, "preset gone"); return; }
    mv((char *)&ld.r, (const char *)&r, (int)sizeof r);
    __asm__ volatile("" ::: "memory");
    ld_seq = s;                                                   /* last: KeyHandler applies only a complete read */
    if (!kn_kq_push(REFRESH_KEY, REFRESH_STATE)) lq_done = s - 1;   /* (queue full: read and posted again) */
}
void kn_fxp_staged(void)                                          /* KeyHandler, the refresh event: a read row */
{
    const uint32_t s = ld_seq;
    if (!s || s == ld_applied || s != lq_seq) return;             /* nothing new, or a newer request is being read */
    ld_applied = s;
    if (ld.r.k == KN_PK_FX) {
        fxpos_t p;
        pos_get(ld.r.pos, &p);
        const char *live = pos_name(&p);
        if (!live || scmp(live, ld.r.type)) return;
        const int plugin = pos_plugin(&p) != 0;
        kn_fxp_words(plugin, FX_RANGE(plugin ? 5 : p.type), ld.w, p.w);
        if (ld.r.pos == 2) BG_DIRTY(MASTER_SAVE);                 /* the master: saved from the live words */
        else SET_FX(p.patch, p.w);                                /* saved with the sound */
        return;
    }
    lfopos_t p;
    lfo_get(ld.r.pos, &p);
    const char *live = lfo_name(&p);
    if (p.slot != ld.r.slot || !live || scmp(live, ld.r.type)) return;   /* still that slot's type */
    if (p.own) {
        if (p.own->match && !p.own->match(ld.w)) { op1_toast("preset broken"); return; }
        if (kn_lfp_rec_marker(p.own->marker) && ld.nrec) {        /* the record: stored into the slot, a new id */
            const uint32_t nid = op1_lfo_rec_store(ld.r.pos, p.slot, p.own->marker, ld.rec, KN_PK_REC);
            if (!nid) { op1_toast("not loaded"); return; }
            for (int j = 0; j < 8; j++) p.w[j] = ld.w[j];
            p.w[0] = (int16_t)(nid & 0xFFFF); p.w[1] = (int16_t)(nid >> 16);
            SET_LFO(p.patch, p.w);
            return;
        }
    }
    kn_lfp_words(p.own != 0, LFO_RANGE(p.type), ld.w, p.w);
    SET_LFO(p.patch, p.w);                                        /* saved with the sound */
}

/* ---- save: the text entry ---- */
static struct { volatile uint8_t open; uint8_t k, pos; char type[KN_FXP_TYPE + 1]; char val[8 * 7 + KN_PK_REC * 7 + 4]; } sv;
static char sv_initial[13];
static const char sv_charset[] = "abcdefghijklm" "nopqrstuvwxyz" "0123456789-_ ";   /* naming's grid */
static void save_feedback(int kind,int status)
{
    op1_save_clock_word(0);
    op1_save_clock_show(kind,-1,0);
    op1_save_clock_show(kind,-1,status ? -3 : -2);
    if(status)op1_toast(kn_fxp_reason(status));
}
static void sv_done(const char *text, int ok)                     /* main loop */
{
    if (ok && text[0]) {
        const char *val = sv.val;
        if (sv.k >= KN_PK_SEQS) {                                 /* the pattern, as it is now */
            const int n = kn_sp_encode(sv.k - KN_PK_SEQS, VALP, KN_PK_PAT);
            val = n > 0 ? VALP : 0;
        }
        if(val)save_feedback(BANK_DRUM()?1:0,kn_pk_add(sv.k,sv.type,text,val,0));
        else op1_toast("not ready");
    }
    sv.open = 0;
}
/* Preserve stock grid controls and accept a fresh green push, like NFP Naming. */
static int nfp_confirm(int code,int pressed,int shift) {
    if (code!=0x3C || !pressed || shift) return 0;
    op1_text_entry_close(1); return 1;
}
static const op1_text_entry_t sv_entry = { "SAVE PRESET", sv_initial, sv_charset, 12, 13, sv_done, nfp_confirm };
static void sv_fill(int k, int pos, const char *live, const fxpos_t *f, const lfopos_t *l)   /* sv: the live row's value */
{
    sv.k = (uint8_t)k; sv.pos = (uint8_t)pos;
    scpy(sv.type, live, KN_FXP_TYPE);
    sv.val[0] = 0;
    if (k == KN_PK_FX) ints_text(f->w, 8, sv.val);
    else if (k == KN_PK_LFO) {
        int16_t w[8];
        for (int j = 0; j < 8; j++) w[j] = l->w[j];
        const int16_t *rec = 0;
        if (l->own && kn_lfp_rec_marker(l->own->marker)) {        /* a record type: its record, never a bare id */
            const uint32_t id = (uint32_t)(uint16_t)w[0] | (uint32_t)(uint16_t)w[1] << 16;
            rec = id ? op1_lfo_rec(pos, l->slot, l->own->marker, id) : 0;
            if (!rec) w[0] = w[1] = 0;                            /* no record: the type's defaults */
        }
        char *o = ints_text(w, 8, sv.val);
        if (rec) { *o++ = ';'; ints_text(rec, KN_PK_REC, o); }
    }
}
int kn_fxp_save(int k, int pos, const char *row_type, int row_len)   /* KeyHandler: row_type 0 = the live type */
{
    const char *live = 0;
    fxpos_t f; lfopos_t l;
    if (sv.open || op1_text_entry_open()) {op1_toast("name entry busy");return 1;}
    if (k == KN_PK_FX) { pos_get(pos, &f); live = pos_name(&f); }
    else if (k == KN_PK_LFO) { lfo_get(pos, &l); live = lfo_name(&l); }
    else live = seq_name(k - KN_PK_SEQS);
    if (!live) { op1_toast(k >= KN_PK_SEQS ? "not yet" : "nothing to save"); return 1; }
    if (row_type && !sneq(row_type, row_len, live)) { op1_toast(k == KN_PK_FX ? "pick the fx first" : k == KN_PK_LFO ? "pick the lfo first" : "pick the sequencer first"); return 1; }
    if (k == ck) {                                                /* full: said before the name (kn_pk_add counts again) */
        int f;
        const int n = kn_pk_find_type(k, live, slen(live), &f);   /* (factory presets don't count) */
        int own = n;
        for (int i = f; i < f + n; i++) own -= is_fac(c_id[i]);
        if (own >= KN_FXP_PER_TYPE) { op1_toast(kn_fxp_reason(KN_FXP_E_TYPE_FULL)); return 1; }
        if (k < KN_PK_SEQS && nrows - nfac >= KN_FXP_MAX) { op1_toast(kn_fxp_reason(KN_FXP_E_FULL)); return 1; }
    }
    sv_fill(k, pos, live, &f, &l);
    sv_initial[0] = 0;
    if (!scmp(last_type[k][pos], live)) scpy(sv_initial, last_name[k][pos], 12);   /* the preset loaded last, as naming's */
    if (op1_setting_value("naming", "save") == 1) {                /* NAME ON SAVE = AUTO: no grid, the name it would have offered */
        char name[KN_FXP_NAME + 1];
        int r = kn_pk_auto_name(k, live, sv_initial, name) ? KN_FXP_E_DB : KN_FXP_OK;
        if (!r) {
            const char *val = sv.val;
            if (k >= KN_PK_SEQS) { const int n = kn_sp_encode(k - KN_PK_SEQS, VALP, KN_PK_PAT); val = n > 0 ? VALP : 0; }
            r = val ? kn_pk_add(k, live, name, val, 0) : KN_FXP_E_DB;
        }
        save_feedback(BANK_DRUM()?1:0,r);
        return 1;
    }
    sv.open = 1;
    if (op1_text_entry(&sv_entry)) {sv.open = 0;op1_toast("name entry busy");}
    return 1;
}
/* Shift + green push on an FX, LFO or sequencer page (dispatcher.c, at the end of the key path: a page that takes the
 * push itself, an FX's op1_fx_key / shift field, a feature LFO's page or a kennel sequencer, keeps it): 1 = taken */
int kn_fxp_page_key(int code, int pressed)
{
    static uint8_t down;
    if (code != 0x3C) return 0;
    if (!pressed) { if (down) { down = 0; return 1; } return 0; }
    if (!SHIFT_DOWN() || CUR_MODE == 8) return 0;
    const int scr = CUR_SCREEN;
    int r;
    if (CUR_MODE == MODE_SEQ) {                                   /* the sequencer page of the bank shown */
        if (kn_sp_live_type(BANK_DRUM()) < 0) return 0;           /* (no codec, a kennel type: its own keys) */
        down = 1; r = kn_fxp_save(KN_PK_SEQS + BANK_DRUM(), 0, 0, 0);
    } else if (scr >= 8 && scr <= 15) { down = 1; r = kn_fxp_save(KN_PK_FX, op1_fx_screen_pos(), 0, 0); }   /* FX pages */
    else if (scr >= 0x18 && scr <= 0x1E) { down = 1; r = kn_fxp_save(KN_PK_LFO, BANK_DRUM(), 0, 0); }       /* LFO pages */
    else return 0;
    return r;
}

/* ---- hold to save (3.4 beta 11): hold T3 (the FX), T4 (the LFO) or SEQ for two seconds (3.4 beta 16; five before) on a
 * synth / drum screen and the live FX / LFO / sequencer preset is saved as "<type> <n>" (kn_pk_next_name), no naming;
 * R246's save clock counts the last second like the sound keys' hold-to-save. Main loop, every pass: the key is the one
 * held last (op1_key_held_ms: 0 once another key goes down, or it is released), Shift up, the screen the kind's
 * (kn_hold_target), the Keyboard area not open; any of them failing ends the hold. A save happens once per hold: the key
 * must come up first. The press is taken (kn_hold_key, 3.4 beta 16: before, R246 toggled the FX / LFO or opened SEQ at
 * the press): let go before the clock shows, it goes to R246 as a tap; held until the clock shows, R246 gets nothing.
 * Held on for another second after the save (nfpafk's idea, 3.4): the letter grid opens on the new name. OK renames the preset,
 * leaving the grid keeps the name it was saved under. The key's release then goes the way of any held one (kn_hk_key). ---- */
extern volatile uint8_t kn_kbarea_shown;                          /* the Keyboard area is open (kn_exports.c: weak zero here, its feature's strong one) */
static uint8_t hd_code, hd_pre, hd_done, hd_clock, hd_kind;
static volatile uint8_t hd_turned;                                /* an encoder turned while T3 / T4 is held: no save, no tap (KeyHandler) */
static int hd_saved_ms;                                           /* the hold's length when its save was done */
static kn_hk_t hk;                                                /* the held key's press (kn_hold_key) */
/* NFP: key thread publishes one snapshot per physical press. The service may
 * see the target screen several polls after the press. Never save on a
 * different mode, in the browser, or on a turn used as a modifier. */
static volatile uint32_t press_tag;
static uint32_t seen_tag;
static int hd_target_seen;
static void hd_hide(void) { if (hd_clock) { op1_save_clock_show(hd_kind, -1, -1); op1_save_clock_word(0); } hd_clock = 0; }
static struct { uint8_t k, pos; int32_t id; char name[KN_FXP_NAME + 1], type[KN_FXP_TYPE + 1]; } hn;   /* the preset a hold saved */
/* NFP 0.2 - native browser handoff. Only KeyHandler opens the type list.
 * Never send a rename to an unverified row. Do not reload or apply a sound.
 * The first refresh resets a remembered green cursor to row zero. */
enum { NF_IDLE, NF_OPEN, NF_FIRST, NF_FULL, NF_CHECK, NF_GREEN, NF_SENT };
static volatile uint8_t nf_phase, nf_inflight, nf_release, nf_button;
static int nf_rename_button(void) {
    const gesture_api_v2 *g=op1_link_get(GESTURE_LINK,2,sizeof *g);
    if (!g || g->version!=2 || !g->click) return 0x3C;
    for (unsigned i=0; i<4; ++i) {
        int a=g->click(0,i,0);
        if (a==G_RENAME || a==G_GRID) return 0x3B+i;
    }
    return 0;
}
static int nf_age, nf_sorted=-1, nf_origin, nf_screen, nf_side;
static uint32_t nf_tag;
static int nf_mine(void) {
    op1_preset_ref ref;
    if(CUR_MODE!=8 || SHIFT_DOWN() || op1_text_entry_open() ||
       op1_preset_pick(&ref)!=1 || ref.kind!=KN_FXP_KIND+hn.k || !ref.user) return 0;
    int32_t id;
    __builtin_memcpy(&id,ref.next_folder,4);
    return id==hn.id && !scmp(ref.folder,hn.type) && !scmp(ref.name,hn.name);
}
static void nf_stop(void) {
    nf_phase=NF_IDLE; nf_inflight=0;
    kn_fxp_gen++;
}
static int nf_rows(int k,const char*t,int len,int *first) {
    int n=kn_pk_find_type(k,t,len,first);
    if(n && (nf_phase==NF_FIRST || nf_phase==NF_FULL) && k==hn.k && sneq(t,len,hn.type) &&
       kn_pk_id(k,*first)==hn.id) return 1;
    return n;
}
static void hold_name(void) {
    int first;
    if(nf_phase || hn.id<0 || op1_text_entry_open() || SHIFT_DOWN())return;
    if(ck!=hn.k && kn_pk_load(hn.k)) {op1_toast("preset unavailable");return;}
    int n=kn_pk_find_type(hn.k,hn.type,slen(hn.type),&first);
    int i=kn_pk_find_id(hn.k,hn.id);
    if(i<first || i>=first+n || scmp(c_name[i],hn.name)){
        op1_toast("check preset");return;
    }
    /* Move within this type's display cache only. SQL order is untouched. */
    ck=-1;
    while(i>first){
        c_id[i]=c_id[i-1];scpy(c_name[i],c_name[i-1],KN_PK_NAMEC);--i;
    }
    c_id[first]=hn.id;scpy(c_name[first],hn.name,KN_PK_NAMEC);
    ck=hn.k;nf_sorted=hn.k;
    nf_origin=CUR_MODE;nf_screen=CUR_SCREEN;nf_side=BANK_DRUM();nf_tag=press_tag;
    nf_age=0;nf_inflight=0;nf_phase=NF_OPEN;
}
#ifndef NFP_TEST
#define NF_DISPATCH ((void (*)(int,int))0x019B6C74)
#define NF_DIRTY (*(volatile uint8_t *)0x018B6300)
#endif
static void nf_refresh(void) {
    if(!nf_inflight)return;
    if(nf_phase==NF_OPEN){
        if(CUR_MODE!=nf_origin || CUR_SCREEN!=nf_screen || BANK_DRUM()!=nf_side ||
           SHIFT_DOWN() || kn_kbarea_shown || nf_tag!=press_tag ||
           op1_text_entry_open()){nf_stop();return;}
        int key=hn.k==KN_PK_FX?8:hn.k==KN_PK_LFO?9:0x15;
        nf_phase=NF_FIRST;
        NF_DISPATCH(0x26,1);NF_DISPATCH(key,1);NF_DISPATCH(key,0);NF_DISPATCH(0x26,0);
    } else if(CUR_MODE!=8 || SHIFT_DOWN()){nf_stop();return;}
    else if(!NF_DIRTY){
        if(nf_phase==NF_FIRST){
            if(!nf_mine()){nf_stop();return;}
            /* fxp_key rebuilds after staged(). Keep the one-row view for this pass. */
            nf_phase=NF_FULL;
        } else if(nf_phase==NF_CHECK){
            if(!nf_mine()){nf_stop();return;}
            nf_phase=NF_GREEN;
        }
    }
    nf_inflight=0;
}
static void nf_service(void){
    if(nf_release){ if(kn_kq_push(nf_release,0))nf_release=0; return; }
    if(!nf_phase){
        if(nf_sorted>=0 && CUR_MODE!=8){
            int k=nf_sorted;nf_sorted=-1;if(ck==k)kn_pk_load(k);
        }
        return;
    }
    if(++nf_age>600){nf_stop();op1_toast("saved - rename later");return;}
    if(nf_inflight)return;
    if(nf_phase==NF_GREEN){
        if(CUR_MODE!=8 || SHIFT_DOWN()){nf_stop();return;}
        nf_button=nf_rename_button();
        if(!nf_button){nf_stop();return;}
        nf_phase=NF_SENT;
        if(kn_kq_push(nf_button,1))nf_release=nf_button;else nf_phase=NF_GREEN;
        return;
    }
    if(nf_phase==NF_SENT)return;
    if(nf_phase==NF_FULL)nf_phase=NF_CHECK;
    nf_inflight=1;
    if(!kn_kq_push(REFRESH_KEY,REFRESH_STATE))nf_inflight=0;
}
static void nf_staged(void){kn_fxp_staged();nf_refresh();}
static int hold_save(int k, int pos)                              /* 1 saved (hn: the new preset) */
{
    fxpos_t f; lfopos_t l;
    const char *live = 0;
    if (k == KN_PK_FX) { pos_get(pos, &f); live = pos_name(&f); }
    else if (k == KN_PK_LFO) { lfo_get(pos, &l); live = lfo_name(&l); }
    else live = seq_name(k - KN_PK_SEQS);
    if (!live || sv.open || op1_text_entry_open()) { op1_toast(live?"name entry busy":"nothing to save"); op1_save_clock_show(hd_kind, -1, -3); return 0; }
    char name[KN_FXP_NAME + 1], msg[KN_FXP_NAME + 36];
    int r = kn_pk_next_name(k, live, name) ? KN_FXP_E_DB : KN_FXP_OK;
    if (!r) {
        sv_fill(k, pos, live, &f, &l);
        const char *val = sv.val;
        if (k >= KN_PK_SEQS) { const int n = kn_sp_encode(k - KN_PK_SEQS, VALP, KN_PK_PAT); val = n > 0 ? VALP : 0; }
        r = val ? kn_pk_add(k, live, name, val, 0) : KN_FXP_E_DB;
    }
    if (r) { op1_toast(kn_fxp_reason(r)); op1_save_clock_show(hd_kind, -1, -3); return 0; }
    remember(k, k >= KN_PK_SEQS ? 0 : pos, name, live);
    hn.k = (uint8_t)k; hn.pos = (uint8_t)(k >= KN_PK_SEQS ? 0 : pos);
    scpy(hn.name, name, KN_FXP_NAME); scpy(hn.type, live, KN_FXP_TYPE);
    hn.id = kn_pk_lookup(k, live, name);
    { char *o = msg; for (const char *c = "saved "; *c; c++) *o++ = *c; for (const char *c = name; *c; c++) *o++ = *c; *o = 0; }
    const int can = hn.id >= 0;
    if (!can) op1_toast_kind(OP1_TOAST_DONE, msg);
    return can;
}
static void hd_rename(int elapsed)
{
    op1_save_clock_word("RENAME");
    op1_save_clock_show(hd_kind, -1, (HOLD_NAME - elapsed) * 320 / HOLD_NAME);
    hd_clock = 1;
}
static void hold_service(void)
{
    static const uint8_t keys[3] = { 0x08, 0x09, 0x15 };
    const int mode = CUR_MODE;
    const uint32_t tag=press_tag;
    int code = 0, ms = 0;
    for (int i = 0; i < 3 && !code; i++) { ms = op1_key_held_ms(keys[i]); if (ms > 0) code = keys[i]; }
    if (!code || (tag & 255u)!=(unsigned)code) {
        if(!code && hd_code && hd_done==1 && tag==seen_tag){
            hd_done=2;hd_clock=0;save_feedback(hd_kind,0);
        }else hd_hide();
        hd_code=0;return;
    }
    if (tag!=seen_tag) {
        hd_hide(); seen_tag=tag; hd_code=(uint8_t)code;
        hd_pre=(uint8_t)(tag>>8); hd_target_seen=0; hd_done=0;
    }
    if (SHIFT_DOWN() || kn_kbarea_shown || hd_pre==255) { hd_hide(); hd_done=2; return; }
    if (hd_turned && code != 0x15) { hd_hide(); hd_code = (uint8_t)code; hd_done = 2; return; }   /* the hold is a turn's shift key */

    const int k = kn_hold_target(code, hd_pre, mode, CUR_SCREEN);
    if (k<0 && !hd_target_seen && mode==hd_pre && ms<500) return;
    if (k>=0) hd_target_seen=1;
    if (k >= 0 && hd_done == 1 && ms >= hd_saved_ms && ms - hd_saved_ms < HOLD_NAME) {
        hd_rename(ms - hd_saved_ms);
        return;
    }
    if (k < 0 || hd_done) {
        hd_hide();
        if (k < 0) hd_done = 2;                                   /* the screen changed: this hold is over */
        else if (kn_hold_step(ms, hd_done, hd_saved_ms) == KN_HOLD_NAME) { hd_done = 2; hold_name(); }
        return;
    }
    int pos = 0;
    const char *live = 0;
    fxpos_t f; lfopos_t l;
    if (k == KN_PK_FX) { pos = op1_fx_screen_pos(); pos_get(pos, &f); live = pos_name(&f); }
    else if (k == KN_PK_LFO) { pos = BANK_DRUM(); lfo_get(pos, &l); live = lfo_name(&l); }
    else { pos = BANK_DRUM(); live = seq_name(pos); }
    if (!live) {
        hd_hide();
        if(ms>=HOLD_MS && (k<KN_PK_SEQS || kn_sp_live_type(BANK_DRUM())>=0)) {
            hd_done=2; op1_toast("nothing to save");
        }
        return;
    }                             /* nothing to save: no clock either */
    hd_kind = (uint8_t)(BANK_DRUM() ? 1 : 0);
    const int step = kn_hold_step(ms, 0, 0);
    if (step != KN_HOLD_NONE && hk.code == code) hk.clocked = 1;  /* R246 won't get this key */
    if (step == KN_HOLD_SAVE) {
        if (tag!=press_tag || op1_key_held_ms(code)<HOLD_MS || SHIFT_DOWN() ||
            kn_kbarea_shown || (hd_turned && code!=0x15) ||
            kn_hold_target(code,hd_pre,CUR_MODE,CUR_SCREEN)!=k) {hd_hide();hd_done=2;return;}
        hd_hide();
        hd_done = hold_save(k >= KN_PK_SEQS ? KN_PK_SEQS + pos : k, k >= KN_PK_SEQS ? 0 : pos) ? 1 : 2;
        const int now = op1_key_held_ms(code);                    /* Keep the original press as time reference. */
        hd_saved_ms = HOLD_MS;
        if (hd_done == 1 && now >= HOLD_MS && tag==press_tag) hd_rename(0);
        else if(hd_done==1) {hd_done=2;save_feedback(hd_kind,0);}
        return;
    }
    if (step == KN_HOLD_CLOCK) {
        op1_save_clock_word(0);
        op1_save_clock_show(hd_kind, -1, (HOLD_MS - ms) * 320 / HOLD_CLOCK);
        hd_clock = 1;
    }
}

static int hk_replay(int code) { return kn_kq_push(code, 1) && kn_kq_push(code, 0); }
/* key_event_body, after kn_core_key and before the SEQ + TAPE view: 1 = taken. A T3 / T4 / SEQ press that can arm a hold
 * (its screen, Shift up, the area closed, something live to save) */
int kn_hold_key(int code, int pressed)
{
    if (code==nf_button && pressed && nf_phase==NF_SENT) {
        int match=!SHIFT_DOWN() && nf_button==nf_rename_button() && nf_mine();nf_stop();
        return !match; /* verified: allow NFP Naming's profile press */
    }
    if(nf_phase && (code<0 || pressed))nf_stop();
    if (code < 0) {                                               /* a turn (dispatcher.c): T3 / T4 is held for it */
        if (hk.code == 0x08 || hk.code == 0x09) { hk.clocked = 1; hd_turned = 1; }
        return 0;
    }
    if (code != 0x08 && code != 0x09 && code != 0x15) return 0;
    if (pressed) {
        const int pre=CUR_MODE;
        int allowed=hk.pass!=code && !SHIFT_DOWN() && !kn_kbarea_shown &&
                    (pre==0 || pre==1 || (code==0x15 && pre==MODE_SEQ));
        hd_turned=0;
        press_tag=((press_tag+65536u)&0xffff0000u) | ((unsigned)(allowed?pre:255)<<8) | (unsigned)code;
    }
    int take = 0;
    if (pressed && hk.pass != code && !SHIFT_DOWN() && !kn_kbarea_shown) {
        const int mode = CUR_MODE, k = kn_hold_target(code, mode, mode, CUR_SCREEN);
        fxpos_t f; lfopos_t l;
        const char *live = 0;
        if (k == KN_PK_FX) { pos_get(op1_fx_screen_pos(), &f); live = pos_name(&f); }
        else if (k == KN_PK_LFO) { lfo_get(BANK_DRUM(), &l); live = lfo_name(&l); }
        else if (k >= 0) live = seq_name(BANK_DRUM());
        extern int kn_tapeview_holds_seq(void);                   /* kn_midi.c: it sends SEQ at the release itself */
        if (live) take = code == 0x15 && kn_tapeview_holds_seq() ? 2 : 1;
    }
    const int r = kn_hk_key(&hk, code, pressed, take, hk_replay);
    extern volatile uint8_t kn_seq_hold_ate;                      /* kn_midi.c: the view's SEQ release sends nothing */
    if (!pressed && code == 0x15 && hk.ate == 0x15) { hk.ate = 0; kn_seq_hold_ate = 1; }
    return r;
}

/* ---- rename / delete (kn_preset_tools.c, kind KN_FXP_KIND + k): queued, main loop ---- */
static struct { volatile uint8_t op; uint8_t k; int32_t id; char to[KN_FXP_NAME + 1]; } rq;
int kn_fxp_req(int k, int op, int32_t id, const char *to)        /* op 1 rename, 2 delete; 0 queued */
{
    if (rq.op || k < 0 || k >= KN_PK_N) return -1;
    if (op == 1 && !kn_fxp_name_ok(to, KN_FXP_NAME)) { op1_toast("name not allowed"); return -1; }
    rq.k = (uint8_t)k; rq.id = id; scpy(rq.to, to, KN_FXP_NAME);
    rq.op = (uint8_t)op;
    return 0;
}
static uint32_t gen_posted;
static volatile uint8_t changed_k, loaded;
void kn_fxp_unposted(void) { gen_posted = kn_fxp_gen - 1; }
void kn_fxp_changed(int k) { if (k >= 0 && k < KN_PK_N) changed_k |= (uint8_t)(1u << k); }
void kn_fxp_service(void)                                         /* main loop, every pass (OP1_EV_SERVICE) */
{
    if (!loaded) { loaded = 1; tbl_ok(KN_PK_LFO); tbl_ok(KN_PK_SEQS); kn_pk_load(want >= 0 ? want : KN_PK_FX); }
    if (changed_k) {                                              /* (a kind not cached: read when a list asks) */
        const uint8_t c = changed_k; changed_k = 0;
        if (ck >= 0 && (c >> ck & 1)) kn_pk_load(ck);
    }
    const int op = rq.op;
    if (op) {
        const int r = op == 1 ? kn_pk_rename(rq.k, rq.id, rq.to) : kn_pk_delete(rq.k, rq.id);
        if (op == 2) op1_save_clock_show(0, -1, r ? -3 : -2);
        if (r || op == 1) op1_toast(r ? kn_fxp_reason(r) : "renamed");   /* a delete's popup said DELETING and ticked: no toast, as sounds */
        rq.op = 0;
    }
    ld_read();
    hold_service();
    nf_service();
    const int w = want;
    if (w >= 0 && w != ck) kn_pk_load(w);                         /* the list's kind (it rebuilds on kn_fxp_gen) */
    /* an open list rebuilds its green rows (KeyHandler). Marked posted before the push: the push wakes KeyHandler,
     * which may run the rebuild at once and, the screen still reading the tree just after the list opened, ask again
     * (kn_fxp_unposted); marking after the push overwrote that and the list stayed empty (emulator, 2026-12-11) */
    const uint32_t g = kn_fxp_gen;
    if (gen_posted != g && CUR_MODE == 8) {
        const uint32_t was = gen_posted;
        gen_posted = g;
        if (!kn_kq_push(REFRESH_KEY, REFRESH_STATE)) gen_posted = was;
    } else if (CUR_MODE != 8) gen_posted = g;
}
const kn_fxp_ops_t kn_fxp_impl = { nf_rows, kn_pk_id, kn_pk_name, kn_pk_type, kn_pk_find_id, kn_fxp_apply,
                                   kn_fxp_save, kn_fxp_page_key, kn_fxp_req, kn_fxp_unposted, kn_pk_import,
                                   nf_staged, kn_fxp_changed, kn_fxp_disk, kn_hold_key };
#endif
