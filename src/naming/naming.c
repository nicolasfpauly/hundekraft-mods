/* Sound naming: hold a sound key to save, keep holding and a letter grid opens; press the same sound key again to
 * save under the typed name, as Maiko Pruett's #249 does. A clean re-implementation from the behaviour in
 * docs/maiko-rebuild.md (no #249 code or bytes). Also the preset tools (our own design, OP1-Emulator
 * docs/trigger-guard-preset-tools-plan-2026-11-09.md section 2; core side kennel/kn_preset_tools.c):
 *   - overwrite: hold SYNTH (or DRUM) and a sound key through the save clock: the save screen says OVERWRITING and
 *     the slot's sound replaces the user preset it was loaded from (its name stays). A factory or unsaved sound
 *     gets the normal grid (a new preset).
 *   - the grid starts with the slot's preset name (factory names too); confirming a taken name gives R246's _1.
 *   - in the sound preset browser (Shift + a sound key), a user preset selected: the white push renames it (the
 *     grid, with its name); Shift + white held through the save clock (DELETING) deletes it, letting go cancels.
 *     Factory presets: a toast. Stock R246 uses none of the four encoder pushes in the browser (mode 8's key
 *     handler 0x01A16F8C passes 0x3B..0x3E on, and the global handler ignores them).
 *   - RENAME IN PLACE (settings DISPLAY white, "naming.style" 1; GRID, 0, is the default): the same white push edits
 *     the name in the browser instead of opening the grid. Blue turns move the cursor, green turns change the
 *     character under it (a..z, 0..9, '-', '_', space), a red turn left deletes the one before it, red push confirms
 *     (op1_preset_rename), white push again or any other key cancels. While it runs the four turns are ours (claim
 *     "key:browser:turn"; R246's list does not move; op1_edit_owns_turns: one click a detent whatever ENCODER STEP,
 *     and the FX / LFO / SEQ preset lists' own turn routes give way) and the selected row shows the edit (nm_ip_draw).
 *
 * When R246's hold-to-save is about to save (OP1_EV_SAVE_HOLD, kennel/kn_save.c) naming holds the save back
 * (op1_snapshot_defer) and opens the core's text entry: the wide grid below, up to 12 characters (#249's limit).
 * The same sound key pressed again finishes it and R246 saves that sound under the name (op1_snapshot_save; R246
 * adds _1, _2 when the name is taken). A mode key or an empty name saves under R246's own date stamp. Releases are
 * not presses, so the release of the key that opened the grid does nothing.
 * Copyright (C) 2026 Hundekraft. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE and NOTICE). */
#pragma GCC optimize("no-tree-loop-distribute-patterns")          /* a plugin file imports no memcpy / memset */
#include "../op1_synth.h"
#include "../op1_feature.h"
#include "../screens/stroke_font.h"

#include "../op1_link.h"
#include "../plugins/gestures/gesture_api.h"
static const gesture_api_v2 *profile(void) {
    const gesture_api_v2 *g = op1_link_get(GESTURE_LINK,2,sizeof *g);
    return g && g->version==2 && g->click && g->turn && g->apply ? g : 0;
}
#define NAMING_MAX 12
#define MODE_BROWSER 8                         /* R246's list picker (the preset browser) */
#define KEY_WHITE 0x3D                         /* encoder pushes 0x3B..0x3E: blue, green, white, red */
#define KEY_RED 0x3E
#define DETENT 1024                            /* one encoder detent in op1_input.delta */
#define KEY_SHIFT 0x26
#define DELETE_PASSES 400                      /* as the stock clock: 400 main loop passes, drawn from 320 */
/* key codes of sound keys 1..8: 1..3 are 0x2D..0x2F, 4..8 are 0x10..0x14 (op1emu gui/ui.json, docs/firmware/input.md;
 * seq is 0x15 right after sound key 8). Found in the emulator: a table in key order missed the confirm. */
static const uint8_t sound_key[8] = {0x2D, 0x2E, 0x2F, 0x10, 0x11, 0x12, 0x13, 0x14};

static volatile int nm_kind = -1, nm_slot;     /* the held-back save; -1: none */
static volatile int nm_renaming;               /* the grid is a rename (nm_ref) */
static op1_preset_ref nm_ref;                  /* the browser entry being renamed or deleted */
static volatile unsigned delete_bit;
static volatile int nm_del = -1;               /* delete clock: passes left, -1 none */
static const char *volatile nm_word;           /* the popup's word while a queued delete / overwrite runs (nm_overlay) */
static volatile uint8_t nm_white_down;         /* our white press: its release is ours too */

static void nm_done(const char *text, int ok)  /* main loop */
{
    if (nm_renaming) {
        nm_renaming = 0;
        if (ok && text[0]) op1_preset_rename(&nm_ref, text);   /* toasts "renamed" or why not */
        return;
    }
    int kind = nm_kind;
    nm_kind = -1;
    if (kind < 0) return;
    if (op1_snapshot_save(kind, nm_slot, ok ? text : "")) op1_toast("sound not saved");
}

static int nm_entry_key(int code, int pressed, int shift)   /* KeyHandler, before the entry's own handling */
{
    (void)shift;
    if (!pressed || nm_renaming || nm_kind < 0 || code != sound_key[nm_slot]) return 0;   /* releases and other keys: the entry's */
    op1_text_entry_close(1);                    /* the same sound key again: save under the name */
    return 1;
}

/* the wide knob-coded grid : 13 per row, a..z, then digits, '-', '_' and space. R246 takes all three: factory
 * presets use space and '-' ("low end", "k-pulse"), its own snapshot names '_' (%i%02i%02i_%02i%02i, _%d). */
static const char nm_charset[] = "abcdefghijklm" "nopqrstuvwxyz" "0123456789-_ ";
static char nm_initial[NAMING_MAX + 1];
static op1_text_entry_t nm_entry = { "NAME", nm_initial, nm_charset, NAMING_MAX, 13, nm_done, nm_entry_key };

/* the grid's start text: a preset name in the grid's characters (capitals lowered), cut to 12; "" otherwise */
static void nm_prefill(const char *name)
{
    int n = 0;
    nm_initial[0] = 0;
    for (; name && name[n] && n < NAMING_MAX; n++) {
        char c = name[n];
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == ' ')) { nm_initial[0] = 0; return; }
        nm_initial[n] = c;
    }
    while (n && nm_initial[n - 1] == ' ') n--;
    nm_initial[n] = 0;
}

/* ---- RENAME IN PLACE: the name edited over the browser's preset column ---- */
static const char ip_set[] = "abcdefghijklmnopqrstuvwxyz0123456789-_ ";   /* the grid's characters, in turn order */
#define IP_N ((int)sizeof ip_set - 1)
static volatile int ip_on;                     /* editing */
static char ip_buf[NAMING_MAX + 2];
static volatile int ip_len, ip_cur;            /* characters; the cursor under one of them, or just after the last */
static char ip_old[NAMING_MAX + 2];            /* the name when it started: confirming it unchanged renames nothing */
static int32_t ip_acc[4];                      /* per knob: delta not yet a whole detent */
static volatile uint8_t ip_red_down;           /* our red press: its release is ours too */
static volatile int ip_find;                   /* the row is still to be found */
static int32_t ip_yc = 15 << 10;               /* the row's middle, Q10 units */
static int ip_by0 = -1, ip_by1 = -1;           /* the bar's first and last pixel rows (panel pixels), -1 not found */
static int32_t ip_rcx, ip_rcy;                 /* R246's own name on the bar: its ink's centre, px Q10 (ip_ink) */
static int ip_cal;                             /* calibration passes left: our name moved onto R246's (nm_ip_draw) */
/* R246's own text of the row (the browser screen 0x01DE4FF8: the preset column's six text objects at +0x28, built by
 * 0x01A15F8C from the list while the flag 0x018B6300 is set, then drawn by the screen; an object's y in units at +0x5C,
 * its text's first and end char at +0x74 / +0x78). The edit sets the selected row's object to the edited name, so R246
 * draws it at its own size, place and spacing on every panel; the flag puts the list's names back at the end. */
#define IP_PB_SCREEN 0x01DE4FF8u
#define IP_PB_DIRTY  (*(volatile uint8_t *)0x018B6300)
#define CUR_MODE_IP  (*(volatile int *)0xFF907D58)
static int ip_was, ip_shift_ok; static int32_t ip_mh;   /* (below) */
static void *ip_obj;                            /* that object (0: not found, our own text is drawn) */
static uint32_t ip_sync;                        /* + 1 at every set of it (the frame after shows it) */
static int32_t ip_mx, ip_my;                   /* that move, device px Q10 (the text matrix's translation) */

static int nm_auto(void) { return 1; }   /* NAME ON SAVE: 0 GRID (default, unknown), 1 AUTO */
static volatile int nm_auto_wait;               /* AUTO: the held-back save waits for the next main loop pass (the core takes the defer after the event) */
static int nm_style(void) { return 1; }   /* 0 GRID (default, unknown), 1 IN PLACE */

static void ip_stop(void)
{
    if (!ip_on) return;
    ip_on = 0;
#ifndef OP1_HOST
    if (ip_obj) { ip_obj = 0; IP_PB_DIRTY = 1; }   /* R246 sets the column's names from the list again */
#endif
    op1_edit_owns_turns(0);                    /* the list's own turns again */
    op1_screen_redraw();                       /* R246's own column again */
}
static int ip_index(char c) { for (int i = 0; i < IP_N; i++) if (ip_set[i] == c) return i; return 0; }
static void ip_start(const op1_preset_ref *r)
{
    nm_prefill(r->name);
    int n = 0;
    for (; nm_initial[n]; n++) ip_buf[n] = ip_old[n] = nm_initial[n];
    ip_buf[n] = ip_old[n] = 0;
    ip_len = n; ip_cur = n ? n - 1 : 0;
    for (int i = 0; i < 4; i++) ip_acc[i] = 0;
    ip_red_down = 0;
    ip_find = 1; ip_yc = 15 << 10; ip_by0 = ip_by1 = -1; ip_cal = 0; ip_obj = 0;
    ip_was = 0; ip_shift_ok = 0; ip_mh = -1;
    ip_on = 1;
    op1_edit_owns_turns(1);                    /* unscaled turns, and the FX / LFO / SEQ lists' routes give way */
    op1_screen_redraw();
}
static void ip_confirm(void)
{
    char t[NAMING_MAX + 2];
    int n = ip_len;
    while (n && ip_buf[n - 1] == ' ') n--;     /* trailing spaces are not part of a name (as the grid) */
    for (int i = 0; i < n; i++) t[i] = ip_buf[i];
    t[n] = 0;
    int same = 1;
    for (int i = 0; i <= n; i++) if (t[i] != ip_old[i]) { same = 0; break; }   /* (t and ip_old end with 0 at n) */
    ip_stop();
    if (n && !same) op1_preset_rename(&nm_ref, t);   /* toasts "renamed" or why not */
}
static void profile_edit(const gesture_api_v2 *g, enum gesture_action a, int steps) {
    if (a == G_CONFIRM) { ip_confirm(); return; }
    if (a == G_CANCEL) { ip_stop(); return; }
    int cursor=ip_cur;
    if (g->apply(a,steps,ip_buf,NAMING_MAX+1,&cursor,ip_set)) {
        int n=0;
        while (n<NAMING_MAX && ip_buf[n]) ++n;
        ip_len=n; ip_cur=cursor;
        op1_screen_redraw();
    }
}
static int ip_knob(const op1_input *in)        /* a turn while editing: always ours */
{
    if (in->code > 3) return 1;
    ip_acc[in->code] += in->delta;
    int k = 0;
    while (ip_acc[in->code] >= DETENT) { ip_acc[in->code] -= DETENT; k++; }
    while (ip_acc[in->code] <= -DETENT) { ip_acc[in->code] += DETENT; k--; }
    if (!k) return 1;
    const gesture_api_v2 *g=profile();
    if (g && g->turn(in->code)!=G_NATIVE_TURN) { profile_edit(g,g->turn(in->code),k); return 1; }
    int c = ip_cur, n = ip_len;
    if (in->code == 0) {                       /* blue: the cursor, 0 .. one past the last character (room for one more) */
        c += k;
        int hi = n < NAMING_MAX ? n : NAMING_MAX - 1;
        ip_cur = c < 0 ? 0 : c > hi ? hi : c;
    } else if (in->code == 1) {                /* green: the character under the cursor; past the end it starts a new one */
        int idx = c < n ? ip_index(ip_buf[c]) : -1;
        idx += k;
        if (idx > IP_N - 1) idx = IP_N - 1;
        if (idx < (c < n ? 0 : -1)) idx = c < n ? 0 : -1;
        if (c < n) ip_buf[c] = ip_set[idx];
        else if (idx >= 0 && n < NAMING_MAX) { ip_buf[n] = ip_set[idx]; ip_buf[n + 1] = 0; ip_len = n + 1; }
    } else if (in->code == 3) {                /* red: left deletes the character before the cursor, right does nothing */
        for (; k < 0 && c > 0; k++, c--) {
            for (int i = c; i <= n; i++) ip_buf[i - 1] = ip_buf[i];
            n--;
        }
        ip_len = n; ip_cur = c;
    }
    return 1;
}
/* the edit bar, on the selected row: R246 draws that row on its cursor bar (presetbrowser.svg: presetcursor #00475B,
 * x 184.9..300.05, 18.67 units high; names in #00ED95 from x 190.7). Where the bar sits in the list depends on how the
 * list was scrolled, so the first drawn frame of an edit finds it in the frame itself: the column of pixels at x 187
 * (left of the name), the run of the cursor's colour. Nothing found (or the host build): the top row, y 15. The list
 * does not move while the edit runs (its turns are ours), so the row is found once. Only that row is covered; the rest
 * of the list stays. The cursor is a reversed tile over its character (ip_swap); without the bar, a white underline. */
#define IP_TEAL565 0x022B                      /* #00475B in RGB565 */
#define IP_GREEN565 0x0772                     /* #00ED95 in RGB565: the names' green */
/* The name's ink in a box of the raster (pixel (x, y) at fb[(rows - 1 - x) * 256 + y]): its centre, px Q10, weighted
 * by how far each pixel's green is above the bar's teal (antialiased edges count in part). 0 when there is none. */
static int ip_ink(const uint16_t *fb, int rows, int px0, int px1, int y0, int y1, int32_t *cx, int32_t *cy)
{
    int64_t sw = 0, sx = 0, sy = 0;
    if (y0 < 0) y0 = 0;
    for (int px = px0 < 0 ? 0 : px0; px <= px1 && px < rows; px++) {
        const uint16_t *col = fb + (rows - 1 - px) * 256;
        for (int y = y0; y <= y1 && y < 256; y++) {
            const int w = ((col[y] >> 5) & 63) - ((IP_TEAL565 >> 5) & 63);
            if (w <= 0 || (col[y] >> 11) >= 12) continue;
            sw += w; sx += (int64_t)w * px; sy += (int64_t)w * y;
        }
    }
    if (!sw) return 0;
    *cx = (int32_t)((sx << 10) / sw); *cy = (int32_t)((sy << 10) / sw);
    return 1;
}
/* The cursor: a reversed tile. In the box, teal and green change places, with every shade between mirrored, so the
 * letter under the cursor turns dark on a light block (an empty place: a plain light block). Clamped to the
 * green per channel, so past the bar's end (a name of twelve Ws and Ms) the block on black is the same green. */
static void ip_swap(uint16_t *fb, int rows, int px0, int px1, int y0, int y1)
{
    const int lr = (IP_TEAL565 >> 11) + (IP_GREEN565 >> 11), lg = ((IP_TEAL565 >> 5) & 63) + ((IP_GREEN565 >> 5) & 63),
              lb = (IP_TEAL565 & 31) + (IP_GREEN565 & 31);
    if (y0 < 0) y0 = 0;
    for (int px = px0 < 0 ? 0 : px0; px <= px1 && px < rows; px++) {
        uint16_t *col = fb + (rows - 1 - px) * 256;
        for (int y = y0; y <= y1 && y < 256; y++) {
            const uint16_t v = col[y];
            int r = lr - (v >> 11), g = lg - ((v >> 5) & 63), b = lb - (v & 31);
            r = r < 0 ? 0 : r > IP_GREEN565 >> 11 ? IP_GREEN565 >> 11 : r; g = g < 0 ? 0 : g > ((IP_GREEN565 >> 5) & 63) ? (IP_GREEN565 >> 5) & 63 : g;
            b = b < 0 ? 0 : b > (IP_GREEN565 & 31) ? IP_GREEN565 & 31 : b;
            col[y] = (uint16_t)(r << 11 | g << 5 | b);
        }
    }
}
#ifndef OP1_HOST
static int ip_p0(void) { return (int)(((185 * op1_dev_scale()) + op1_dev_xoff()) >> 10); }   /* the bar's name columns */
static int ip_p1(void) { return (int)(((299 * op1_dev_scale()) + op1_dev_xoff()) >> 10); }
#endif
static void ip_find_row(void)
{
#ifndef OP1_HOST
    const uint32_t *rr = (const uint32_t *)op1_raster();
    if (!op1_raster_live(rr)) return;          /* a record frame: scratch, try the next */
    const int rows = op1_panel_rows(rr);
    const int32_t s = op1_dev_scale();
    const int px = (int)(((187 * s) + op1_dev_xoff()) >> 10);
    if (px < 0 || px >= rows) { ip_find = 0; return; }
    const uint16_t *col = (const uint16_t *)(uintptr_t)rr[0] + (rows - 1 - px) * 256;
    int y0 = -1, y1 = -1;
    for (int y = 0; y < rows / 2; y++)
        if (col[y] == IP_TEAL565) { if (y0 < 0) y0 = y; y1 = y; }
        else if (y0 >= 0) break;
    if (y0 >= 0 && y1 - y0 >= 8) {
        ip_yc = (int32_t)(((int64_t)(y0 + y1 + 1) << 19) / s); ip_by0 = y0; ip_by1 = y1;   /* (y0 + y1 + 1) / 2 px -> Q10 units */
        /* R246's name as it stands, before ours covers it: where its ink is. Only while the edit still shows that same
         * name (the prefill can lower capitals or drop odd characters) can ours be moved onto it. */
        int same = 1;
        for (int i = 0; same && i <= ip_len; i++) same = ip_buf[i] == nm_ref.name[i];
        if (same && ip_len && ip_ink((const uint16_t *)(uintptr_t)rr[0], rows, ip_p0(), ip_p1(), y0, y1, &ip_rcx, &ip_rcy)) {
            ip_cal = 3; ip_mx = ip_my = 0;
        }
        if (CUR_MODE_IP == 8) {                  /* R246's text of the bar's row: its y is the bar's middle less 10 */
            int32_t best = OP1_Q10(6);
            int named = 0;                       /* on the 400 px panel the row above can be the nearer one: the
                                                  * object that holds the selected name (a '_' may show as a space) goes
                                                  * before the nearest one */
            for (int i = 0; i < 6; i++) {
                const int32_t *t = *(int32_t *const *)(uintptr_t)(IP_PB_SCREEN + 0x28 + 4 * i);
                if (!t) continue;
                int32_t d = (t[0x5C / 4] << 10) + OP1_Q10(10) - ip_yc;
                if (d < 0) d = -d;
                const char *c = (const char *)(uintptr_t)t[0x74 / 4], *e = (const char *)(uintptr_t)t[0x78 / 4];
                int n = 0, is = c != 0;
                for (; is && c + n < e; n++) {
                    const char x = c[n] >= 'A' && c[n] <= 'Z' ? (char)(c[n] + 32) : c[n], y = nm_ref.name[n];
                    is = y && (x == y || (x == ' ' && y == '_') || (x == (y | 32) && y >= 'A' && y <= 'Z'));
                }
                is = is && n && !nm_ref.name[n];
                if (is > named) { named = 1; best = d; ip_obj = (void *)t; }
                else if (is == named && d < best) { best = d; ip_obj = (void *)t; }
            }
            if (ip_obj) ip_cal = 0;              /* (R246 draws the name: nothing to move onto it) */
        }
    }
#endif
    ip_find = 0;
}
/* The name is drawn with R246's own text (the stock font, as the list draws it), so it looks the same as the row it
 * replaces. IP_TSIZE / IP_TDY: the list's size and the text's y against the bar's middle, measured on panel b
 * (run/display-rename-2026-12-13 in the full project). */
#ifndef IP_TSIZE
#define IP_TSIZE 13
#endif
#ifndef IP_TDY
#define IP_TDY (-5)
#endif
#define IP_X0 OP1_Q10(189.8)
static uint32_t ip_tx[OP1_TEXT_SIZE / 4], ip_tm[OP1_TEXT_SIZE / 4];
static int32_t ip_ty = 0x7FFFFFFF, ip_tsz;      /* where ip_tx was made */
static int32_t ip_mh = -1;                      /* the state hash of what is measured */
static const int32_t ip_id9[9] = { 1024, 0, 0, 0, 1024, 0, 0, 0, 1024 };
/* Where the cursor's tile goes: R246's text layout and the ink it drew, no estimates.
 * R246's text object keeps every character's x after set_text (vector +0x84 .. +0x88: int32, whole device px, kerning,
 * spaces and the display's factor in), and draws each glyph at that whole px. So the pens of a second object with the same
 * x and size, set to the name plus one more letter, give every character's cell, the space's and the empty place after
 * the last too, up to one shift for the row: the ink's first column less the first glyph's pen. The ink itself (columns
 * of green in the bar) then gives each glyph's exact first and last column; where two glyphs touch, or overlap (a kerned
 * "VA"), the pen of the second divides them. */
static char ip_sh[NAMING_MAX + 2];              /* the name and cursor this frame draws (the key thread edits ip_buf) */
static int ip_sn, ip_sc;
static int16_t ip_pen[NAMING_MAX + 2];          /* each character's x and the place after the last, px */
static int ip_pn;                               /* characters the pens are for; -1 none */
static int ip_shift, ip_shift_ok;               /* pen -> column, from the last frame scanned */
static int16_t ip_gx[NAMING_MAX + 1][2];        /* each glyph's (not a space's) first and last pixel column */
static int ip_gn = -1;                          /* glyphs in ip_gx; -1 not scanned */
#ifdef OP1_HOST
int host_text_pens(const void *t, int16_t *pen, int n);   /* n pens of the text; 0 if it has none */
#endif
static void ip_pens(void)
{
    char t[NAMING_MAX + 3];
    for (int i = 0; i < ip_sn; i++) t[i] = ip_sh[i];
    t[ip_sn] = 'n'; t[ip_sn + 1] = 0;           /* the place after the last: where the next letter would go */
    ip_pn = -1;
#ifdef OP1_HOST
    op1_text_set(ip_tm, t);
    if (host_text_pens(ip_tm, ip_pen, ip_sn + 1)) ip_pn = ip_sn;
#else
    const uint32_t *o = ip_obj ? (const uint32_t *)ip_obj : ip_tx;
    ip_tm[0x58 / 4] = o[0x58 / 4]; ip_tm[0x60 / 4] = o[0x60 / 4]; ip_tm[0x68 / 4] = o[0x68 / 4];   /* its x, alignment, size */
    op1_text_set(ip_tm, "");                    /* (laid out again though the text is the same) */
    op1_text_set(ip_tm, t);
    const int32_t *v = (const int32_t *)(uintptr_t)ip_tm[0x84 / 4], *e = (const int32_t *)(uintptr_t)ip_tm[0x88 / 4];
    if (!v || e - v < ip_sn + 1) return;
    for (int i = 0; i <= ip_sn; i++) ip_pen[i] = (int16_t)v[i];
    ip_pn = ip_sn;
#endif
}
/* the ink's runs of columns (n of them) and the pens -> ip_gx, ip_gn, ip_shift */
static void ip_cells(int16_t (*run)[2], int n)
{
    int at[NAMING_MAX + 1], k = 0;
    ip_gn = -1;
    for (int i = 0; i < ip_sn; i++) if (ip_sh[i] != ' ') at[k++] = i;
    if (ip_pn != ip_sn) return;
    if (!k) { ip_gn = 0; return; }
    if (n <= 0) return;
    ip_shift = run[0][0] - ip_pen[at[0]]; ip_shift_ok = 1;
    int lo = run[0][0], j = 0;
    for (int g = 0; g < k; g++) {
        /* where the next glyph starts: a run's first column within 2 px of its pen (a glyph's own side bearing), else its pen */
        int hi = 0x7FFF;
        if (g + 1 < k) {
            const int p = ip_pen[at[g + 1]] + ip_shift;
            int best = 3;
            hi = p;
            for (int r = 0; r < n; r++) {
                const int d = run[r][0] > p ? run[r][0] - p : p - run[r][0];
                if (d < best && run[r][0] > lo) { best = d; hi = run[r][0]; }
            }
            if (hi <= lo) hi = lo + 1;
        }
        int a = -1, b = -1;
        while (j < n && run[j][1] < lo) j++;
        for (int r = j; r < n && run[r][0] < hi; r++) {
            if (a < 0) a = run[r][0] > lo ? run[r][0] : lo;
            b = run[r][1] < hi ? run[r][1] : hi - 1;
        }
        if (a < 0) {                             /* no ink of it in the bar (a name longer than the bar): its cell */
            a = lo; b = ip_pen[at[g] + 1] + ip_shift - 2;
            if (b < a) b = a;
        }
        ip_gx[g][0] = (int16_t)a; ip_gx[g][1] = (int16_t)b;
        lo = hi;
    }
    ip_gn = k;
}
static void ip_scan(void)
{
#ifndef OP1_HOST
    const uint32_t *rr = (const uint32_t *)op1_raster();
    if (ip_by1 < 0 || !op1_raster_live(rr)) return;
    const int rows = op1_panel_rows(rr);
    const int32_t sc = op1_dev_scale();
    const int p0 = (int)(((185 * sc) + op1_dev_xoff()) >> 10), p1 = (int)(((299 * sc) + op1_dev_xoff()) >> 10);
    const int y0 = ip_by1 - (int)((OP1_Q10(17) * (int64_t)sc) >> 20), y1 = ip_by1;
    const uint16_t *fb = (const uint16_t *)(uintptr_t)rr[0];
    int16_t run[2 * NAMING_MAX + 2][2];
    int n = 0, in = 0;
    for (int px = p0; px <= p1 && px < rows; px++) {
        const uint16_t *col = fb + (rows - 1 - px) * 256;
        int ink = 0;
        for (int y = y0 < 0 ? 0 : y0; y <= y1 && !ink; y++) {
            const uint16_t v = col[y];
            ink = ((v >> 5) & 63) > 28 && (v >> 11) < 12;   /* green, antialiased edges included */
        }
        if (ink && !in) { if (n == 2 * NAMING_MAX + 2) break; run[n][0] = (int16_t)px; in = 1; n++; }
        if (ink) run[n - 1][1] = (int16_t)px;
        if (!ink) in = 0;
    }
    ip_cells(run, n);
#endif
}
static int32_t ip_px2x(int px)                  /* a pixel column's left edge, Q10 units */
{
    return (int32_t)(((((int64_t)px) << 10) - op1_dev_xoff()) * 1024 / op1_dev_scale());
}
static int32_t ip_px2y(int py) { return (int32_t)((((int64_t)py) << 20) / op1_dev_scale()); }
static int ip_cursor_px(int *a, int *b)         /* the cursor's pixel columns; 0 if this frame can't say */
{
    if (ip_gn < 0 || ip_pn != ip_sn) return 0;
    int k = 0, wsum = 0;
    for (int i = 0; i < ip_gn; i++) wsum += ip_gx[i][1] - ip_gx[i][0] + 1;
    for (int i = 0; i < ip_sc; i++) if (ip_sh[i] != ' ') k++;
    if (ip_sc < ip_sn && ip_sh[ip_sc] != ' ') { *a = ip_gx[k][0]; *b = ip_gx[k][1]; return 1; }
    if (!ip_shift_ok) {                          /* no ink since the edit began: the pens' own columns */
        ip_shift = op1_dev_xoff() >> 10;
        ip_shift_ok = 1;
    }
    *a = ip_pen[ip_sc] + ip_shift;               /* a space, or the place after the last: from its pen */
    *b = ip_sc < ip_sn ? ip_pen[ip_sc + 1] + ip_shift - 2 : *a + (ip_gn ? wsum / ip_gn : 9) - 1;
    if (*b < *a + 2) *b = *a + 2;
    if (k < ip_gn && *b > ip_gx[k][0] - 2) *b = ip_gx[k][0] - 2 < *a ? *a : ip_gx[k][0] - 2;   /* never onto the glyph after it */
    return 1;
}
/* The tile's columns: the cursor's glyph and one bar column each side, but never the bar column next to another
 * glyph's ink. R246 leaves a single column after a narrow glyph ("CWO 1B" on panel b: the 1 at 271..272, the B from
 * 274), and a tile over that column joined the 1 to the tile, as if the tile covered it. */
static void ip_tile(int pa, int pb, int *t0, int *t1)
{
    *t0 = pa - 1; *t1 = pb + 1;
    for (int i = 0; i < ip_gn; i++) {
        if (ip_gx[i][1] < pa && *t0 < ip_gx[i][1] + 2) *t0 = ip_gx[i][1] + 2 < pa ? ip_gx[i][1] + 2 : pa;
        if (ip_gx[i][0] > pb && *t1 > ip_gx[i][0] - 2) *t1 = ip_gx[i][0] - 2 > pb ? ip_gx[i][0] - 2 : pb;
    }
}
#ifndef OP1_HOST
/* Our name onto R246's: while the edit still shows the name R246 drew (ip_find_row took its ink's centre), ours is
 * drawn, its ink's centre measured the same way, and the difference moves it (the text matrix's translation, device
 * px Q10), up to three passes, until they agree within an eighth of a pixel. So the letters stay where they were when
 * the edit started, on every panel and unit. 1 = moved: draw again. */
static int ip_calibrate(void)
{
    const uint32_t *rr = (const uint32_t *)op1_raster();
    if (!op1_raster_live(rr) || ip_by1 < 0) return 0;
    int32_t cx, cy;
    ip_cal--;
    if (!ip_ink((const uint16_t *)(uintptr_t)rr[0], op1_panel_rows(rr), ip_p0(), ip_p1(), ip_by0, ip_by1, &cx, &cy)) { ip_cal = 0; return 0; }
    const int32_t dx = ip_rcx - cx, dy = ip_rcy - cy;
    if ((dx < 128 && dx > -128 && dy < 128 && dy > -128) || dx > 8 << 10 || dx < -(8 << 10) || dy > 8 << 10 || dy < -(8 << 10)) {
        ip_cal = 0; return 0;                    /* there, or too far to be the same name: leave it */
    }
    ip_mx += dx; ip_my += dy;
    return 1;
}
/* The cover: the bar's own teal over the name, written into the frame (columns of the bar's full width only, rows
 * ip_by0..ip_by1), so its antialiased edge columns stay R246's (a drawn cover from x 185 laid more teal on the left
 * edge's part pixel, emulator panel b x 217). */
static void ip_cover(uint16_t *fb, int rows)
{
    int px = ip_p0() - 4, in = 0;
    for (const int p1 = ip_p1(); px <= p1 && px < rows; px++) {   /* (299 units: a unit inside the bar's right end) */
        if (px < 0) continue;
        uint16_t *col = fb + (rows - 1 - px) * 256;
        if (!in) in = col[ip_by0] == IP_TEAL565 && col[ip_by1] == IP_TEAL565 && px + 1 < rows   /* the left edge passed: */
                      && col[-256 + ip_by0] == IP_TEAL565;                                     /* this and the next full */
        if (in) for (int y = ip_by0; y <= ip_by1; y++) col[y] = IP_TEAL565;
    }
}
#endif
static void ip_cover_now(void *r, int32_t yc, const uint8_t *teal)
{
#ifndef OP1_HOST
    const uint32_t *rr = (const uint32_t *)op1_raster();
    if (ip_by1 >= 0 && op1_raster_live(rr)) { ip_cover((uint16_t *)(uintptr_t)rr[0], op1_panel_rows(rr)); return; }
#endif
    sf_line(r, OP1_Q10(185), yc, OP1_Q10(299.3), yc, OP1_Q10(18.6), teal);   /* the bar not found: R246's bar and name covered */
}
static void nm_ip_draw(void *r)
{
    static const uint8_t teal[4] = { 0x00, 0x47, 0x5B, 0xFF }, green[4] = { 0x00, 0xED, 0x95, 0xFF },
                         white[4] = { 0xFF, 0xFF, 0xFF, 0xFF };
    if (ip_find) ip_find_row();
    for (int i = 0; i <= NAMING_MAX; i++) ip_sh[i] = ip_buf[i];
    { int k = 0; while (k < NAMING_MAX && ip_sh[k]) k++; ip_sh[k] = 0; ip_sn = k; ip_sc = ip_cur < k ? ip_cur : k; }
    const int n = ip_sn, c = ip_sc;
    uint32_t h = (uint32_t)(n * 31 + c) + (uint32_t)ip_yc + (uint32_t)ip_mx * 7u + (uint32_t)ip_my * 13u + ip_sync * 101u;
    for (int i = 0; i < n; i++) h = h * 33 + (uint8_t)ip_sh[i];
    op1_screen_hash(0, h + 0x1D00 + (uint32_t)(ip_gn >= 0) * 0x80000000u);
#ifdef IP_SWEEP                                  /* TEST ONLY: the size from the cursor, drawn a row below R246's */
    const int32_t sz = 14 + 2 * c, yc = ip_yc + OP1_Q10(23);
#else
    const int32_t sz = IP_TSIZE, yc = ip_yc;
    if (!ip_obj) ip_cover_now(r, yc, teal);      /* R246's old name covered (R246's own text: it draws the name) */
#endif
    const int32_t ty = (yc >> 10) + IP_TDY;
    if (ty != ip_ty || sz != ip_tsz) {           /* made once per row (the row does not move during an edit) */
        if (ip_ty == 0x7FFFFFFF) op1_text_ctor(ip_tm, IP_X0, 0, sz, green);
        op1_text_ctor(ip_tx, IP_X0, ty, sz, green);
        ip_ty = ty; ip_tsz = sz; ip_mh = -1;
    }
    if ((int32_t)h != ip_mh) {
        op1_text_set(ip_tx, ip_sh);
        ip_pens();
        ip_mh = (int32_t)h; ip_gn = -1;
    }
    int32_t m[9];
    for (int i = 0; i < 9; i++) m[i] = ip_id9[i];
    m[6] = ip_mx; m[7] = ip_my;
    int lag = 0;
#ifndef OP1_HOST
    if (ip_obj) {                                /* R246's object shows the edited name (set when it differs; it is drawn
                                                  * from the next frame on, so this frame's ink is not scanned) */
        const char *b = *(const char *const *)((const uint8_t *)ip_obj + 0x74), *e = *(const char *const *)((const uint8_t *)ip_obj + 0x78);
        int nt = n;
        while (nt && ip_sh[nt - 1] == ' ') nt--;          /* R246's object is kept without trailing spaces (they have no ink; a
                                                            * set with them never compared equal, so the ink was never scanned
                                                            * and the cursor tile stayed where it was) */
        int same = b && e - b == nt;
        for (int i = 0; same && i < nt; i++) same = b[i] == ip_sh[i];
        if (!same) {
            char t[NAMING_MAX + 2];
            for (int i = 0; i < nt; i++) t[i] = ip_sh[i];
            t[nt] = 0;
            op1_text_set(ip_obj, t);
            ip_sync++; ip_gn = -1; lag = 1;
        }
    } else
#endif
    op1_text_draw(ip_tx, r, m);
#ifndef OP1_HOST
    while (!ip_obj && ip_cal > 0 && ip_calibrate()) {       /* moved: cover and draw again, at the new place */
        ip_cover_now(r, yc, teal);
        m[6] = ip_mx; m[7] = ip_my;
        op1_text_draw(ip_tx, r, m);
        ip_gn = -1;
    }
#endif
    if (ip_gn < 0 && !lag) ip_scan();
    int pa = 0, pb = 0;
    const int got = !lag && ip_cursor_px(&pa, &pb);
#ifndef OP1_HOST
    if (ip_by1 >= 0) {                           /* the cursor: a reversed tile over its letter, the bar's height */
        const uint32_t *rr = (const uint32_t *)op1_raster();
        if (!op1_raster_live(rr)) return;        /* a record frame: nothing of it is shown */
        static int16_t was[2];                       /* the tile's columns in the last frame drawn (ip_was: there are some) */
        int t0 = was[0], t1 = was[1];
        if (got) { ip_tile(pa, pb, &t0, &t1); was[0] = (int16_t)t0; was[1] = (int16_t)t1; ip_was = 1; }
        else if (!ip_was) return;                /* the frame still shows the name before the edit: the tile stays on it */
        ip_swap((uint16_t *)(uintptr_t)rr[0], op1_panel_rows(rr), t0, t1, ip_by0, ip_by1);
        return;
    }
#endif
    (void)white;                                 /* the bar not found (or the host build): a white underline */
    if (got) {
        const int32_t uy = ip_px2y(ip_by1 + 1);  /* rows ip_by1 and ip_by1 + 1 */
        sf_line(r, ip_px2x(pa), uy, ip_px2x(pb + 1), uy, ip_px2y(2), white);
    } else
        sf_line(r, IP_X0, yc + OP1_Q10(8.1), IP_X0 + OP1_Q10(8), yc + OP1_Q10(8.1), OP1_Q10(1.3), white);
}

static void ref_copy(op1_preset_ref *d, const op1_preset_ref *s)   /* not "*d = *s": GCC makes that a memcpy call */
{
    const volatile uint8_t *a = (const volatile uint8_t *)s;
    uint8_t *b = (uint8_t *)d;
    for (unsigned i = 0; i < sizeof *d; i++) b[i] = a[i];
}

static void nm_del_stop(int hide)
{
    if (nm_del < 0) return;
    nm_del = -1;
    if (hide) op1_save_clock_show(nm_ref.kind, -1, -1);
    nm_word = 0;                                /* after the popup went: no frame of SAVING */
}

/* HK only accepts a snapshot after its save event. Do not bypass its
 * free-space or bank checks. Verify the new source before editing it. */
#include "../plugins/gestures/save_hold.h"
#include "../op1_keyfilter.h"
enum { NS_IDLE, NS_DOWN, NS_READY, NS_WAIT, NS_SAVED, NS_BROWSER };
static struct {
    volatile int phase, key, released, elapsed, abort;
    int kind, slot, gate, age, visible, old_valid;
    op1_preset_ref old, saved;
} ns;
static int ns_equal(const char *a,const char *b){
    for(int i=0;i<OP1_PRESET_TEXT;i++){
        if(a[i]!=b[i])return 0;
        if(!a[i])return 1;
    }
    return 0;
}
static void ns_input(const op1_input *e){
    if(e->type!=OP1_IN_KEY)return;
    if(ns.phase==NS_BROWSER){
        if(e->pressed&&e->code!=ns.key&&e->code!=KEY_SHIFT)ns.abort=1;
        return;
    }
    if(!e->pressed){
        if(e->code==ns.key)ns.released=1;
        return;
    }
    if(ns.phase){ns.abort=1;return;}
    if(e->shift || e->mode<0 || e->mode>1 || op1_text_entry_open() ||
       op1_mode_key_held(e->mode))return;
    for(int i=0;i<8;i++)if(e->code==sound_key[i]){
        ns.slot=i;ns.kind=e->mode;ns.key=e->code;
        ns.elapsed=ns.abort=ns.released=ns.visible=ns.age=ns.gate=0;
        ns.phase=NS_DOWN;return;
    }
}
static void ns_stop(void){
    if(ns.visible){op1_save_clock_show(ns.kind,ns.slot,-1);op1_save_clock_word(0);}
    ns.visible=0;ns.phase=NS_IDLE;
}
static int ns_up, ns_shift_up;
static void ns_tick(void){
    if(ns_up){if(op1_key_push(ns_up,0))ns_up=0;return;}
    if(ns_shift_up){if(op1_key_push(KEY_SHIFT,0))ns_shift_up=0;return;}
    if(!ns.phase)return;
    if(ns.abort&&ns.phase!=NS_READY){ns_stop();return;}
    op1_preset_ref cur;
    if(ns.phase==NS_BROWSER){
        if(op1_preset_pick(&cur)==1 && cur.kind==ns.kind &&
           ns_equal(cur.folder,ns.saved.folder)&&ns_equal(cur.name,ns.saved.name)){
            ns_stop();
            if(!ip_on&&!op1_text_entry_open()){ref_copy(&nm_ref,&cur);ip_start(&nm_ref);}
        }else if(++ns.age>120){ns_stop();op1_toast("saved - rename later");}
        return;
    }
    int ms=op1_key_held_ms(ns.key);
    if(ms>ns.elapsed)ns.elapsed=ms;
    if(ns.phase==NS_DOWN){
        if(ns.released || (!ms&&ns.elapsed)){
            int cancel=save_cancel(ns.elapsed,SAVE_DELAY());
            ns_stop();
            if(cancel)op1_toast("CANCELLED");
            else if(ns.elapsed>=SAVE_DELAY())op1_toast("not saved");
            return;
        }
        if(ms>=SAVE_SHOW_MS){
            ns.visible=1;op1_save_clock_word(0);
            op1_save_clock_show(ns.kind,ns.slot,save_progress(ms,SAVE_DELAY()));
        }
        if(ns.gate && ms>=SAVE_DELAY())ns.phase=NS_READY;
        return;
    }
    if(ns.phase==NS_READY){
        ns.old_valid=op1_preset_source(ns.kind,ns.slot,&ns.old)==1;
        nm_prefill(ns.old_valid?ns.old.name:0);
        if(op1_snapshot_save(ns.kind,ns.slot,nm_initial)){
            ns_stop();op1_toast("not saved");return;
        }
        ns.phase=NS_WAIT;ns.age=0;return;
    }
    if(ns.phase==NS_WAIT){
        if(op1_preset_source(ns.kind,ns.slot,&cur)!=1 || !cur.name[0] ||
           (ns.old_valid && ns_equal(ns.old.name,cur.name)&&ns_equal(ns.old.folder,cur.folder))){
            if(++ns.age>400){ns_stop();op1_toast("check save");}
            return;
        }
        ref_copy(&ns.saved,&cur);
        op1_save_clock_word("SAVED");op1_save_clock_show(ns.kind,ns.slot,0);
        op1_save_clock_show(ns.kind,ns.slot,-2);ns.visible=0;ns.phase=NS_SAVED;
    }
    if(ns.phase!=NS_SAVED)return;
    if(ns.elapsed<SAVE_DELAY()+SAVE_RENAME_MS){
        if(!ms||ns.released)ns_stop();
        return;
    }
    if(op1_text_entry_open()||op1_preset_source(ns.kind,ns.slot,&cur)!=1 ||
       !ns_equal(cur.name,ns.saved.name)){ns_stop();return;}
    ref_copy(&ns.saved,&cur); /* snapshot may have moved into its engine folder */
    ns.phase=NS_BROWSER;ns.age=0;
    if(!op1_key_push(KEY_SHIFT,1)){ns_stop();return;}
    ns_shift_up=1;
    if(!op1_key_push(ns.key,1)){ns_stop();return;}
    ns_up=ns.key;
    if(op1_key_push(ns_up,0)){
        ns_up=0;if(op1_key_push(KEY_SHIFT,0))ns_shift_up=0;
    }
}

#include "preview.h"

static void nm_event(int id, int32_t arg)       /* main loop */
{
    pv_event(id,arg);
    if(id==OP1_EV_DISK || (id==OP1_EV_MODE && arg!=ns.kind && !(ns.phase==NS_BROWSER&&arg==MODE_BROWSER)))ns.abort=1;
    if (id == OP1_EV_SERVICE) {
        ns_tick();                 /* the delete clock; the in-place edit ends when the browser is left */
        if (nm_auto_wait) {                     /* NAME ON SAVE = AUTO: save under the grid's start name, no grid */
            nm_auto_wait = 0;
            nm_done(nm_initial, 1);
            return;
        }
        if (ip_on) { op1_preset_ref cur; if (op1_preset_pick(&cur) < 0) ip_stop(); }
        { int k, sl; if (nm_word && nm_del < 0 && !op1_save_clock(&k, &sl)) nm_word = 0; }   /* the queued work is done: the popup keeps its word itself */
        if (nm_del < 0) return;
        op1_preset_ref cur;
        int picked=op1_preset_pick(&cur);
        int changed=picked<=0 || cur.kind!=nm_ref.kind || cur.user!=nm_ref.user;
        for (int i=0; !changed && i<OP1_PRESET_TEXT; i++) {
            if (cur.name[i]!=nm_ref.name[i]) changed=1;
            if (!cur.name[i]) break;
        }
        for (int i=0; !changed && i<OP1_PRESET_TEXT; i++) {
            if (cur.folder[i]!=nm_ref.folder[i]) changed=1;
            if (!cur.folder[i]) break;
        }
        if (changed) { nm_del_stop(1); return; }   /* the browser was left */
        int left = --nm_del;
        nm_word = "DELETING";                   /* before the popup shows, and on through the delete (nm_del is -1 then) */
        if (left >= 0) { if (left <= 320) { op1_save_clock_word(nm_word); op1_save_clock_show(nm_ref.kind, -1, left); } return; }
        nm_del = -1;
        if (op1_preset_delete(&nm_ref)) op1_save_clock_show(nm_ref.kind, -1, -3);   /* the core ticks, or toasts why not */
        return;
    }
    if (id != OP1_EV_SAVE_HOLD || op1_text_entry_open() || nm_auto_wait) return;
    int kind = arg >> 8 & 0xff, slot = arg & 0xff;
    if (kind > 1 || slot > 7) return;
    if (op1_mode_key_held(kind) && op1_preset_overwrite(kind, slot) == 0) {   /* SYNTH / DRUM held: overwrite */
        nm_word = "OVERWRITING";                /* kept when the mode key goes up before the save has run */
        op1_snapshot_defer();
        return;
    }
    op1_preset_ref src;
    if(ns.phase==NS_DOWN && ns.kind==kind && ns.slot==slot){
        op1_snapshot_defer();
        if(ns.abort||ns.released){ns_stop();return;}
        ns.gate=1;
        if(op1_key_held_ms(ns.key)>=SAVE_DELAY())ns.phase=NS_READY;
        return;
    }
    nm_prefill(op1_preset_source(kind, slot, &src) >= 0 ? src.name : 0);
    nm_entry.title = "NAME";
    nm_kind = kind; nm_slot = slot;
    if (nm_auto()) {                            /* NAME ON SAVE = AUTO: the prefilled name (R246 adds _1, _2 when taken), no grid */
        op1_snapshot_defer();
        nm_auto_wait = 1;
        return;
    }
    if (op1_text_entry(&nm_entry)) { nm_kind = -1; return; }   /* no grid: stock saves under its stamp */
    op1_snapshot_defer();
}

static uint8_t green_down, profile_down;
static int nm_input(const op1_input *in)       /* KeyHandler: the preset browser's white push */
{
    pv_input(in);
    ns_input(in);
    unsigned knob = (unsigned)in->code - 0x3B;
    unsigned bit = in->type == OP1_IN_KEY && knob < 4 ? 1u << knob : 0;
    if (delete_bit && (in->mode!=MODE_BROWSER || in->type==OP1_IN_KNOB ||
            (in->type==OP1_IN_KEY && (bit!=delete_bit || !in->pressed)))) {
        nm_del_stop(1);
        delete_bit=0;
    }
    if (bit && (profile_down & bit)) {
        if (!in->pressed) profile_down &= ~bit;
        return 1;
    }
    const gesture_api_v2 *g = bit && in->pressed && in->mode == MODE_BROWSER ? profile() : 0;
    if (g && ip_on) {
        profile_down |= bit;
        profile_edit(g,g->click(1,knob,in->shift),0);
        return 1;
    }
    if (in->type == OP1_IN_KEY && in->code == 0x3C && !in->pressed && green_down) { green_down = 0; return 1; }
    if (ip_on) {
        if (in->mode != MODE_BROWSER) ip_stop();                   /* left the browser: nothing renamed */
        else if (in->type == OP1_IN_KNOB) return ip_knob(in);      /* R246's list stays where it is */
        else if (in->pressed) {
            if (in->code == 0x3C) { green_down = 1; ip_confirm(); return 1; }
            if (in->code == KEY_RED) { ip_red_down = 1; ip_stop(); return 1; }
            if (in->code == KEY_WHITE) { ip_buf[0] = 0; ip_len = ip_cur = 0; nm_white_down = 1; return 1; }
            if (in->code != 0x3B && in->code != 0x3C && in->code != KEY_SHIFT) ip_stop();   /* any other key: cancel, then it acts */
        }
    }
    if (in->type == OP1_IN_KEY && !in->pressed && in->code == KEY_RED && ip_red_down) { ip_red_down = 0; return 1; }   /* our confirm's release */
    if (in->type != OP1_IN_KEY) return 0;
    if (!in->pressed) {
        if (in->code == KEY_SHIFT) { nm_del_stop(1); return 0; }   /* Shift goes on to R246 */
        if (in->code != KEY_WHITE || !nm_white_down) return 0;
        nm_white_down = 0;
        nm_del_stop(1);                         /* let go before the clock ran out: nothing deleted */
        return 1;
    }
    if (in->mode != MODE_BROWSER || op1_text_entry_open()) return 0;
    enum gesture_action action=g ? g->click(0,knob,in->shift) : G_NONE;
    if (g && action==G_NONE) return 0;
    if (action==G_RENAME || (!g && in->code == 0x3C && !in->shift)) {
        op1_preset_ref ref;
        int picked = op1_preset_pick(&ref);
        if (picked < 0) return 0;
        if (g) profile_down |= bit; else green_down = 1;
        if (!picked) { op1_toast("factory preset"); return 1; }
        ref_copy(&nm_ref, &ref);
        ip_start(&nm_ref);
        return 1;
    }
    if (g ? (action!=G_DELETE && action!=G_GRID) : in->code != KEY_WHITE) return 0;
    op1_preset_ref r;
    int user = op1_preset_pick(&r);
    if (user < 0) return 0;                     /* another list (engines, FX, LFO, sequencers): not ours */
    if (!user) { if(g) profile_down |= bit; else nm_white_down = 1; op1_toast("factory preset"); return 1; }
    ref_copy(&nm_ref, &r);
    if (action==G_DELETE) {
        profile_down |= bit; delete_bit=bit; nm_del=DELETE_PASSES; return 1;
    }
    if (in->shift) { nm_white_down = 1; nm_del = DELETE_PASSES; return 1; }
    if (!g && nm_style()) { nm_white_down = 1; ip_start(&nm_ref); return 1; }   /* IN PLACE: the release is ours */
    /* rename: the release goes to the text entry (it passes it on to R246), so it is not marked as ours */
    nm_prefill(r.name);
    nm_entry.title = "RENAME";
    nm_renaming = 1;
    if (op1_text_entry(&nm_entry)) nm_renaming = 0;
    return 1;
}

/* the word of R246's save popup (kennel/kn_saveword.h draws it in SAVING's place): nm_word while a delete counts or a queued
 * delete / overwrite runs, OVERWRITING while SYNTH / DRUM is held over a save that would overwrite, else none */
static void nm_overlay(void *r, int32_t screen)
{
    (void)screen;
    if (ip_on) nm_ip_draw(r);
    int kind, slot;
    if (!op1_save_clock(&kind, &slot)) return;
    const char *word = 0;
    op1_preset_ref src;
    if (nm_word) word = nm_word;
    else if (op1_mode_key_held(kind) && op1_preset_source(kind, slot, &src) == 1) word = "OVERWRITING";
    if(word)op1_save_clock_word(word);                  /* the core draws it over SAVING, after the popup (it stays through the done tick) */
}

/* one feature holds the hold-to-save back; the browser's white push and Shift + white are ours */
static const char *const nm_claims[] = { "snapshot.save", "key:browser:white", "key:browser:shift+white", "key:browser:red",
                                         "key:browser:turn", 0 };
const op1_feature_t FEATURE_browser = {
    .api = OP1_FEATURE_API, .priority = 600, .name = "browser", .note_in = &pv_notes, .event = nm_event, .input = nm_input,
    .overlay = nm_overlay, .claims = nm_claims,
};
