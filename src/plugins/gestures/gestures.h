#ifndef NFP_GESTURES_H
#define NFP_GESTURES_H

/* NFP rename profile. Only the gestures provider should compile this file.
 * Send one press per physical click, never repeat on hold or on release.
 * Turns are signed whole detents, negative for anticlockwise.
 * The browser owns selection, filename limits, extensions and disk writes. */
#include "gesture_api.h"

enum gesture_preset { PROFILE_STOCK, PROFILE_HK, PROFILE_NFP };
/* The two white-button layouts share the HK delete gesture. */
static inline enum gesture_action preset_click(int preset,int editing,unsigned knob,int shift) {
    if (editing) {
        if (knob == G_RED) return G_CONFIRM;
        if (knob == G_WHITE) return G_CANCEL;
        return G_NONE;
    }
    if (knob != G_WHITE) return G_NONE;
    if (shift) return G_DELETE;
    return preset == PROFILE_STOCK ? G_GRID : G_RENAME;
}

/* Customise NFP here. Columns follow the physical encoder order.
 * Outside rename, only offer G_RENAME on a selected editable item.
 * G_NONE leaves browser navigation and folder entry to the caller. */
static const enum gesture_action g_open[2][4] = {
    /* plain */ { G_NONE, G_RENAME, G_NONE, G_DELETE },
    /* shift */ { G_NONE, G_RENAME, G_NONE, G_NONE }
};
static const enum gesture_action g_press[2][4] = {
    /*                 blue    green       white        red */
    /* plain */      { G_NONE, G_NEXT,     G_BACKSPACE, G_CANCEL },
    /* shift */      { G_NONE, G_CONFIRM,  G_CLEAR,     G_NONE }
};
static const enum gesture_action g_turn[4] = {
    G_MOVE, G_CHARACTER, G_NONE, G_TRIM_END
};
#define G_TRIM_DIRECTION (-1) /* -1 left, +1 right */

static inline enum gesture_action gesture_click(int editing, unsigned knob, int shift)
{
    if (knob >= 4) return G_NONE;
    if (!editing) return g_open[!!shift][knob];
    return g_press[!!shift][knob];
}

/* Edit the working copy only. cap includes the NUL, never the extension.
 * Supply a non-empty ASCII alphabet in the order allowed by the browser.
 * The caller handles G_CONFIRM and G_CANCEL, with no preceding G_NEXT. */
static inline int gesture_apply(enum gesture_action action, int steps,
        char *s, int cap, int *cursor, const char *alphabet)
{
    if (!s || !cursor || cap < 2) return 0;
    int n = 0;
    while (n < cap && s[n]) ++n;
    if (n == cap) return 0;
    int c = *cursor;
    if (c < 0 || (n ? c >= n : c != 0)) return 0;
    switch (action) {
    case G_RENAME:
        c = n ? n - 1 : 0;
        break;
    case G_NEXT:
    case G_MOVE:
        if (action == G_NEXT) steps = 1;
        while (steps < 0 && c > 0) { --c; ++steps; }
        while (steps > 0 && n) {
            if (c + 1 < n) ++c;
            else if (n < cap - 1) {
                s[n] = s[c]; c = n++; s[n] = 0;
            } else break;
            --steps;
        }
        break;
    case G_CHARACTER: {
        if (!steps || !alphabet || !*alphabet) return 0;
        int i = 0;
        while (alphabet[i] && alphabet[i] != s[c]) ++i;
        if (!alphabet[i]) {
            i = 0;
            if (steps > 0) --steps;
        }
        while (steps > 0 && alphabet[i+1]) { ++i; --steps; }
        while (steps < 0 && i) { --i; ++steps; }
        if (!n) s[1] = 0;
        s[c] = alphabet[i];
        break;
    }
    case G_TRIM_END:
        if ((steps > 0 ? 1 : steps < 0 ? -1 : 0) != G_TRIM_DIRECTION) return 0;
        while (n && steps) { s[--n] = 0; steps -= G_TRIM_DIRECTION; }
        if (c >= n) c = n ? n - 1 : 0;
        break;
    case G_BACKSPACE:
        if (!c) return 0;
        for (int i = c; i <= n; ++i) s[i-1] = s[i];
        --c;
        break;
    case G_CLEAR:
        s[0] = 0; c = 0;
        break;
    default: return 0;
    }
    *cursor = c;
    return 1;
}
#endif
