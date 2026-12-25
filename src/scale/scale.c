/* Scale mode: locks the keyboard to a key and scale, as Maiko Pruett's #249 scale utility does. A clean
 * re-implementation from the behaviour documented in hundekraft's OP1-Emulator repo (docs/maiko249-audit.md, the
 * manual's Scale mode section, emulator screenshots); no #249 code or bytes.
 *
 * Rule: each white key plays the scale note with its letter (C lydian: the F key plays F#; D major: the C key plays
 * C#), the key spelled from the root (Db, Eb, F#, Ab, Bb for black roots), so the seven white keys of an octave
 * play the seven degrees. A black key plays if it is in the scale, else it is silent. OFF passes every note.
 *
 * A stage of the core's note pipeline (op1_feature.h, priority 100: before chord), so it also shapes MIDI in and the
 * sequencers, which reach VoiceCtl through the same calls. Shift + key sequencer shortcuts read the key before
 * VoiceCtl, so they should stay untouched (#249 snapped the key index itself, workshop issue #1).
 * Types 10..12 (pentatonic major / minor, blues) and the note modes (scale.mode) are after op1r 44's scale mode (sc_core.c,
 * Copyright (C) 2026 Hundekraft; ideas only, no code copied). Modes: 0 LETTER (the rule above; the default, and what
 * saved settings meant before modes), 1 SNAP (a key outside the scale plays the scale note below it), 2 WHITE (the
 * white keys play the scale's degrees in order, C = the root, black keys silent), 3 MUTE (keys in the scale as they
 * are, the rest silent). A scale of five or six notes has no letter rule: LETTER acts as MUTE there.
 * Settings: the core's settings service (scale.root, scale.type, scale.mode), read at boot. Controls: the input filter (#249:
 * synth T2 with Shift held, white = key, orange = scale); the key is published to the music context (op1_music).
 * Behaviour spec: docs/maiko-rebuild.md.
 * Copyright (C) 2026 Hundekraft. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE and NOTICE). */
#include "../op1_synth.h"
#include "../op1_feature.h"
#include "scale.h"

#ifdef OP1_HOST
extern void (*host_vc_note_on)(const op1_note *), (*host_vc_note_off)(const op1_note *);
#define SC_NOTE_ON(next, n)   host_vc_note_on(n)
#define SC_NOTE_OFF(next, n)  host_vc_note_off(n)
#define SC_IRQ_OFF()          0u
#define SC_IRQ_ON(m)          ((void)(m))
#else
#define SC_NOTE_ON(next, n)   op1_note_on(next, n)
#define SC_NOTE_OFF(next, n)  op1_note_off(next, n)
static inline uint32_t sc_irq_off(void) { uint32_t m; __asm__ volatile ("cli %0;" : "=d"(m) : : "memory"); return m; }
static inline void sc_irq_on(uint32_t m) { __asm__ volatile ("sti %0;" : : "d"(m) : "memory"); }
#define SC_IRQ_OFF()          sc_irq_off()
#define SC_IRQ_ON(m)          sc_irq_on(m)
#endif

/* semitones of the seven degrees above the root; index = scale_type - 1 */
static const uint8_t degrees[SCALE_HEPTA - 1][7] = {
    { 0, 2, 4, 5, 7, 9, 11 },   /* major */
    { 0, 2, 3, 5, 7, 8, 10 },   /* minor */
    { 0, 2, 3, 5, 7, 9, 10 },   /* dorian */
    { 0, 1, 3, 5, 7, 8, 10 },   /* phrygian */
    { 0, 2, 4, 6, 7, 9, 11 },   /* lydian */
    { 0, 2, 4, 5, 7, 9, 10 },   /* mixolydian */
    { 0, 1, 3, 5, 6, 8, 10 },   /* locrian */
    { 0, 2, 3, 5, 7, 8, 11 },   /* harmonic minor */
    { 0, 2, 3, 5, 7, 9, 11 },   /* melodic minor */
};
static const uint16_t extra_mask[SCALE_TYPES - SCALE_HEPTA] = {   /* bit n = semitone n above the root */
    0x295,                      /* pentatonic major: 0 2 4 7 9 */
    0x4A9,                      /* pentatonic minor: 0 3 5 7 10 */
    0x4E9,                      /* blues: 0 3 5 6 7 10 */
};
static const int8_t white_letter[12] = { 0, -1, 1, -1, 2, 3, -1, 4, -1, 5, -1, 6 };   /* C..B = 0..6, black -1 */
static const uint8_t root_letter[12] = { 0, 1, 1, 2, 2, 3, 3, 4, 5, 5, 6, 6 };       /* C Db D Eb E F F# G Ab A Bb B */

static volatile uint8_t sc_root, sc_type, sc_mode;  /* 0..11; 0 = OFF, 1..9 = degrees[], 10..12 = extra_mask[]; SCALE_MODES */
static uint8_t held[128];                       /* per input note: emitted note + 1, 0 = none (silent or not held) */
static uint8_t count[128];                      /* inputs holding each output note (F and F# keys -> F# in D major) */

static uint16_t type_mask(int type)         /* bit n = semitone n above the root; 0xFFF for OFF */
{
    if (type <= 0 || type >= SCALE_TYPES) return 0xFFF;
    if (type >= SCALE_HEPTA) return extra_mask[type - SCALE_HEPTA];
    uint16_t m = 0;
    for (int d = 0; d < 7; d++) m |= (uint16_t)(1u << degrees[type - 1][d]);
    return m;
}

int scale_map_mode(int n, int root, int type, int mode)
{
    if (n < 0 || n > 127 || type <= 0 || type >= SCALE_TYPES) return n;
    uint16_t m = type_mask(type);
    int pc = n % 12, rel = (pc - root + 12) % 12;
    if (mode == SCALE_SNAP) {                       /* the scale note at or below */
        int d = 0;
        while (!(m >> ((rel - d + 12) % 12) & 1)) d++;
        return n - d >= 0 ? n - d : -1;
    }
    if (mode == SCALE_WHITE) {                      /* white keys = the degrees in order, C of the octave from 60 = the root */
        if (white_letter[pc] < 0) return -1;
        int deg[12], cnt = 0;
        for (int i = 0; i < 12; i++) if (m >> i & 1) deg[cnt++] = i;
        int d = n / 12 * 7 + white_letter[pc] - 35;
        int q = d >= 0 ? d / cnt : -((-d + cnt - 1) / cnt);     /* floor */
        int out = 60 + root + q * 12 + deg[d - q * cnt];
        return out >= 0 && out <= 127 ? out : -1;
    }
    if (mode == SCALE_MUTE || type >= SCALE_HEPTA)  /* no letter rule for five or six notes */
        return m >> rel & 1 ? n : -1;
    const uint8_t *iv = degrees[type - 1];
    if (white_letter[pc] < 0) {
        for (int d = 0; d < 7; d++)
            if (iv[d] == rel) return n;
        return -1;
    }
    int target = (root + iv[(white_letter[pc] - root_letter[root] + 7) % 7]) % 12;
    int out = n + (target - pc + 18) % 12 - 6;  /* nearest note with that pitch class */
    return out < 0 || out > 127 ? -1 : out;
}

int scale_map(int n, int root, int type) { return scale_map_mode(n, root, type, SCALE_LETTER); }

void scale_set(int root, int type)
{
    sc_root = (uint8_t)(((root % 12) + 12) % 12);
    sc_type = (uint8_t)(type > 0 && type < SCALE_TYPES ? type : 0);
}
int scale_root(void) { return sc_root; }
int scale_type(void) { return sc_type; }
void scale_set_mode(int mode) { sc_mode = (uint8_t)(mode > 0 && mode < SCALE_MODES ? mode : 0); }
int scale_mode(void) { return sc_mode; }

#define SC_SILENT 0xFF                          /* held[]: a key this stage silenced (outputs are 1..128) */
/* The key thread and the audio interrupt (stock sequencer ticks, sequencer features) both run this stage: held[] and
 * count[] change with interrupts off, else a count can be lost and a note never released (op1r 45's audit fix).
 * The next stage is called with interrupts on again. */
static void sc_note_on(const op1_note *n, int next)
{
    (void)next;
    int k = n->note, out = -1, play = 0;
    if (k < 0 || k > 127) { SC_NOTE_ON(next, n); return; }                 /* out of range: as is */
    uint32_t im = SC_IRQ_OFF();
    if (held[k] == SC_SILENT) play = 0;                                     /* silenced and held: stays silent */
    else if (held[k]) { out = k; play = 2; }                                /* already held: as is */
    else {
        out = scale_map_mode(k, sc_root, sc_type, sc_mode);
        if (out < 0) held[k] = SC_SILENT;                                   /* silent: its note off is dropped too */
        else { held[k] = (uint8_t)(out + 1); play = !count[out]++; }
    }
    SC_IRQ_ON(im);
    if (play == 2) { SC_NOTE_ON(next, n); return; }
    if (!play) return;
    op1_note copy = *n;
    copy.note = out;
    SC_NOTE_ON(next, &copy);
}

static void sc_note_off(const op1_note *n, int next)
{
    (void)next;
    int k = n->note, out = -1, pass = 0, end = 0;
    /* not ours: as is. A silenced key's off is dropped: passed on, it would end a note another key or a later
     * stage (chord) sounds at that pitch. */
    if (k < 0 || k > 127) { SC_NOTE_OFF(next, n); return; }
    uint32_t im = SC_IRQ_OFF();
    if (!held[k]) pass = 1;
    else if (held[k] == SC_SILENT) held[k] = 0;
    else { out = held[k] - 1; held[k] = 0; end = !--count[out]; }
    SC_IRQ_ON(im);
    if (pass) { SC_NOTE_OFF(next, n); return; }
    if (!end) return;
    op1_note copy = *n;
    copy.note = out;
    SC_NOTE_OFF(next, &copy);
}


/* NFP beta24: global Settings/Notes, no keyboard tab. */
static void sc_event(int id,int32_t arg){
 (void)arg;
 if(id==OP1_EV_NOTES_RESET){for(int i=0;i<128;i++){held[i]=0;count[i]=0;}}
 if(id==OP1_EV_BOOT_DONE||id==OP1_EV_SETTING||id==OP1_EV_SCENE){
  if(id==OP1_EV_SCENE&&!arg)return;
  int r=op1_setting_value("scale","root"),t=op1_setting_value("scale","type"),m=op1_setting_value("scale","mode");
  uint32_t irq=SC_IRQ_OFF();
  scale_set(r,t);scale_set_mode(m);
  SC_IRQ_ON(irq);
  op1_music_publish("scale",sc_type!=0,sc_root,sc_type?type_mask(sc_type):0);
 }
}
const op1_feature_t FEATURE_scale={.api=OP1_FEATURE_API,.priority=100,.name="scale",.note_on=sc_note_on,.note_off=sc_note_off,.event=sc_event};
