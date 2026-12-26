/* R246 bindings adapted from plugins/hvnsg8s/hl_lfo.c and kennel/kn_mx.c.
 * Copyright (C) 2026 the Heaven's Gates authors and Hundekraft.
 * GPL-3.0-or-later with the OP-1 firmware permission. See LICENSE and NOTICE. */
#define FX_ENABLED(pos) (((int (*)(int))((pos)?0x0196725C:0x0196727C))(CUR_SLOT(pos)))
#define KNOB_RANGE_SYNTH ((void (*)(int, int16_t *, int, void *))0x01A1DFEC)
#define KNOB_RANGE_DRUM  ((void (*)(int, int16_t *, int, void *))0x01A1E57C)
#define FX_KNOB_MOD      ((void (*)(int16_t *, const int16_t *, int16_t *))0x01A1DE68)   /* (&mod, range, &param) */
#define ENV_MOD          ((void (*)(int, int16_t *, void *))0x019F69B0)
#define FX_RANGE(type, k) ((const int16_t *)(0x01DE5C50 + (type) * 0x30 + (k) * 6))
#define DRUM_ENV_RANGE(k) ((const int16_t *)(0x01DE56C8 + (k) * 6))
#define ENV_ROW(k)       ((const int16_t *)(0x01DE5710 + (k) * 6))                /* {min, max, scale} (randomiser's rn_fw.c) */
#define STAGE            ((int16_t *)0xFF801724)                  /* the pass's stage words (engine, envelope or FX) */
#define SYNTH_SLOT()     (*(volatile int *)0xFF8016D4 & 7)
#define DRUM_SLOT()      (*(volatile int *)0xFF8016D8 & 7)
#define SYNTH_ENGINE()   (((const int *)0xFF8016E4)[SYNTH_SLOT()])
#define DRUM_ENGINE()    (((const int *)0xFF801704)[DRUM_SLOT()])
#define SYNTH_FX_TYPE()  (((const int *)0xFF801734)[SYNTH_SLOT()])
#define DRUM_FX_TYPE()   (((const int *)0xFF801754)[DRUM_SLOT()])
#define LFO_WORDS(pos)   ((const int16_t *)(((pos) ? 0xFF801644 : 0xFF8014C4) + ((pos) ? DRUM_SLOT() : SYNTH_SLOT()) * 16))
#define LFO_ON(pos)      (((volatile uint8_t *)((pos) ? 0x01AAAC38 : 0x01AAAC28))[(pos) ? (*(volatile int *)0x01AAAC10 & 7) \
                                                                                        : SYNTH_SLOT()])
#define PITCH_BUF        ((int32_t *)0xFF801950)                  /* the voice's phase steps, 128 (88.2 kHz) */
#define MIX_BUS          ((int16_t *)0xFF800BB4)                  /* the instrument bus, 64 samples (passes 2 / 5) */
#define DB_FACTORY()     (((void *(*)(void))0x0196DD38)())         /* content/op1_factory.db */
#define ENV_WORDS()      ((const volatile int16_t *)(0x01B60EF0 + SYNTH_SLOT() * 16))
#define VIEW_POS()       (*(volatile int *)0x01DE4C40 == 1)        /* the mode on screen: 0 synth, 1 drum (as the page) */
#define CUR_SLOT(pos)    ((pos) ? DRUM_SLOT() : SYNTH_SLOT())
#define ACCEL_XYZ ((const volatile int16_t*)0xFF801054)
/* SDK dispatcher.c, lfo_is_midi. Ignore residual data after type changes. */
#define MIDI_CLASS(pos) (((const volatile int *)((pos)?0xFF8013A4:0xFF801384))[CUR_SLOT(pos)]==OP1_LFO_CLASS_MIDI)
