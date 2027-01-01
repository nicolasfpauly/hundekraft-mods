/* Count-in before recording + metronome accent (docs/25).
 * REC held + metronome: the arm is latched (tape state 6, as Shift+REC), the stock metronome counts N beats (4/8/16,
 * settings page), then PLAY is pressed from the main loop: recording runs until STOP. STOP or REC + metronome again
 * cancels. Beats come from the stock metronome's own beat clock, so count-in and metronome clicks never double;
 * the first beat of each 4/4 bar is accented (higher click), also for the normal metronome. With the clock following
 * the tape, a tape start sets its phase on the tape's beat grid (beats from 0:00) instead of R246's reset to 0 at the
 * play position (grid_phase, 2026-12-02); a count-in's own take keeps the stock re-sync.
 * Click sound (ci_click, settings page red, 2026-11-07): 0 TONE = the stock square click; 1 TICK, 2 WOOD = an
 * unpitched noise tick or a woodblock knock from tape/click_tables.h, mixed into the output at the stock click's
 * sample, at the metronome level (+6 dB over the stock click's peak), accented on beat 1. The stock render still runs (phase, beat clock, sync out) with
 * its level at 0 for the block.
 * Start on sound (COUNT-IN = SOUND -48 .. SOUND -12, 2026-11-30): REC held + metronome arms as above (state 6) but
 * nothing clicks; an input observer (op1_input.h, OP1_INPUT_READ) compares each block's input peak with the threshold
 * and the first block over it asks for PLAY at once (the same ci_play_req -> ci_tick path, no beat quantize). STOP or
 * REC + metronome again cancels; while it waits the tape screen shows a pulsing red ring between the reels. */
#include "../op1_synth.h"
#include "../op1_feature_tape.h"
#include "../op1_input.h"
#include "../op1_shortcut.h"

/* stock metronome state (metronome.cpp, docs/25) */
#ifdef OP1_HOST
extern uint8_t host_metro[0x40];
extern int32_t host_tape_state, host_tape_run, host_tape_speed;
void host_dispatch_key(int code, int pressed);
void host_set_mode(void);
#define SET_MODE()      host_set_mode()
extern int16_t host_out_l[64], host_out_r[64];
#define OUT_L           host_out_l
#define OUT_R           host_out_r
__attribute__((weak)) int32_t host_frame_counter; __attribute__((weak)) int16_t host_rec_target; __attribute__((weak)) int host_stefan;
#define FRAME_COUNTER   host_frame_counter
#define REC_TARGET      host_rec_target
#define CI_STEFAN()     host_stefan
#ifndef CI_HOST_OBSERVER
__attribute__((weak)) int op1_input_observe_at(op1_input_observer_fn fn, int prio) { (void)fn; (void)prio; return -1; }   /* tests without kn_input.c */
#endif
#define MB              host_metro
#define TAPE_STATE      host_tape_state
#define TAPE_RUN        host_tape_run
#define TAPE_SPEED      host_tape_speed
extern int32_t host_tape_pos;
#define TAPE_POS        host_tape_pos
__attribute__((weak)) uint8_t host_tape_fwd = 1;                /* tape_direction_forward (tests that reverse set it) */
#define TAPE_FWD        (host_tape_fwd != 0)
#else
#define MB              ((volatile uint8_t *)0x01AADABC)
#define TAPE_STATE      (*(volatile int32_t *)0x018C17D4)
#define TAPE_RUN        (*(volatile int32_t *)0xFF802960)      /* 1 / 2: tape (re)started: the render resets the phase */
#define TAPE_SPEED      (*(volatile int32_t *)0xFF802970)      /* phase step while M_TAPE: (speed >> 21) * 0x4000 */
#define TAPE_POS        (*(volatile int32_t *)0xFF802974)      /* tape position, 1/64 samples (docs/22) */
#define TAPE_FWD        (*(volatile uint8_t *)0x018C17D0 != 0) /* tape_direction_forward: set_mode's speed sign */
#define SET_MODE()      (((void (*)(void))0x01A581F4)())        /* TapeController::set_mode */
#define OUT_L           ((int16_t *)0xFF800D34)                 /* out_l16_buf: tape + live, the metronome adds to it */
#define OUT_R           ((int16_t *)0xFF800DB4)
#define FRAME_COUNTER   (*(volatile int32_t *)0xFF8016E0)      /* audio blocks (core_block_process step 16) */
#define REC_TARGET      (*(volatile int16_t *)0xFF8029E0)      /* record gain target: 0x7FFF while recording, else 0 (tape.md) */
#define CI_STEFAN()     op1_tape_stefan()
#endif
#include "click_tables.h"
extern uint8_t ci_click;                                        /* core data (kennel/kn_tape.c): 0 TONE, 1 TICK, 2 WOOD */
#define M_ENV     (*(volatile uint16_t *)(MB + 0x00))          /* click envelope, decays per sample */
#define M_START   (*(volatile uint16_t *)(MB + 0x02))          /* envelope start value */
#define M_LEVEL   (*(volatile int16_t  *)(MB + 0x04))          /* the render's lowpass coefficient, 0xA3 + 0x28F x volume (R246 0x019DE670); 0 = no click here */
#define M_ON      (*(volatile int16_t  *)(MB + 0x08))          /* the metronome level (0..32768: the orange knob x 0x1FF,
                                                                * metronome_set_level 0x019DE670): clicks on beat wraps only
                                                                * if != 0; the tempo screen draws it (0x019DE6F0, Q15) */
#define M_HALF    (*(volatile int32_t  *)(MB + 0x0C))          /* square half period (samples): pitch */
#define M_TAPE    (*(volatile uint8_t  *)(MB + 0x14))          /* phase follows the tape speed (0x01AADAD0) */
#define M_RESET   (*(volatile uint8_t  *)(MB + 0x16))          /* phase was reset on tape start (0x01AADAD2) */
#define M_LEN     (*(volatile int32_t  *)(MB + 0x1C))          /* beat length in phase units */
#define M_PHASE   (*(volatile int32_t  *)(MB + 0x20))          /* beat phase, counts down, wraps by the length */

#define CI_LEVEL_MIN  0x3000                 /* count-in level when the metronome level is 0 */
#define ACC_BLOCKS    12                     /* accent pitch held this many blocks (~17 ms, the click's decay) */

static volatile uint8_t ci_on, ci_play_req;  /* counting (audio), PLAY wanted (main loop) */
static volatile uint8_t ci_ext;             /* MIDI-only recording: do not arm audio tape */
static volatile uint8_t ci_wait;            /* armed for sound: the input observer starts the take */
static volatile uint8_t ci_keep_reset;      /* the count's PLAY: its tape start keeps the stock re-sync (beat 1 = the
                                             * take's start), not the tape grid; set when the count ends, taken by
                                             * the restart, dropped if no PLAY was pressed */
static uint8_t ci_obs_ok;                   /* the observer is in the chain (registered at OP1_EV_BOOT_DONE) */
                                            /* ci_sound, ci_thr: core data (kennel/kn_tape.c, op1_feature_tape.h) */
static volatile int ci_left;
static volatile uint8_t ci_total;
static int32_t bar_beat;                     /* beat in the bar, 0 = accent */
static int32_t acc_left, acc_half;
static int32_t since_wrap = 0x7FFFFFFF;      /* blocks since the last beat */
static int32_t bar_anchor;                   /* tape position (samples) of a beat 1: always 0:00 (owner 2026-11-21: bars
                                              * from 0:00, as quantized punch and QUANT sync; a count-in no longer moves it) */

/* accent from the tape position while the beats follow the tape: the stock phase moves with the tape, so a beat
 * is a tape position; beat length in samples = len / 0x4000 (0x4000 phase units per sample at 1x) */
static int tape_accent(void)
{
    int32_t beat = M_LEN / 0x4000;                                /* (once per beat, not per sample) */
    if (beat <= 0) return 0;
    int32_t d = (TAPE_POS >> 6) - bar_anchor + beat / 2;
    int32_t idx = d >= 0 ? d / beat : -((-d + beat - 1) / beat);
    return (idx & 3) == 0;
}           /* accent: blocks left, the stock half period to restore */
static uint8_t on_forced, saved_level_set;              /* on_forced: the count turned a level of 0 to 1 */
static int16_t saved_level;

/* the TICK / WOOD click under way: table, length, position, gain (the stock click's start level, M_START) */
static const int16_t *ck_tab;
static int32_t ck_len, ck_pos, ck_gain;
static void click_start(int accent, int32_t level)
{
    if (ci_click == 1) { ck_tab = accent ? ck_tick_acc : ck_tick; ck_len = accent ? (int32_t)(sizeof ck_tick_acc / 2) : (int32_t)(sizeof ck_tick / 2); }
    else { ck_tab = accent ? ck_wood_acc : ck_wood; ck_len = accent ? (int32_t)(sizeof ck_wood_acc / 2) : (int32_t)(sizeof ck_wood / 2); }
    ck_gain = level; ck_pos = 0;                                /* the stock click's own amplitude, 0x2000 + volume / 2 */
}
static void click_mix(int from)                                 /* adds the click under way from sample `from` */
{
    if (!ck_tab) return;
    for (int i = from; i < 64 && ck_pos < ck_len; i++, ck_pos++) {
        /* tables peak at 0.99; start 0x5FE0 (volume max) gives 0.394 of full scale = twice the stock click's peak (0.2078,
         * native capture 2026-11-14: -17.5 dBFS after the master at volume max, 3 dB lower at half volume, as 0x5FE0 : 0x3FF0).
         * TICK and WOOD are +6 dB over the stock TONE click (2026-12-04, testers: too quiet at max volume) */
        int32_t v = (((int32_t)ck_tab[ck_pos] * ck_gain) >> 13) * 17 >> 7;
        v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
        int32_t l = OUT_L[i] + v, r = OUT_R[i] + v;
        OUT_L[i] = (int16_t)(l > 32767 ? 32767 : l < -32768 ? -32768 : l);
        OUT_R[i] = (int16_t)(r > 32767 ? 32767 : r < -32768 ? -32768 : r);
    }
    if (ck_pos >= ck_len) ck_tab = 0;
}


/* The count's changes back. Until 2026-11-24 the level was kept in a byte and written back whole: after any count-in
 * (REC + metronome, QUANT, the MIDI sequencer) the level word was its low byte (0x3FE0 -> 0xE0), so the tempo screen
 * showed the metronome level at 0 until orange was turned (users on 3.3.1, seen after a tape switch); the clicks kept
 * their loudness (the render takes it from 0x01AADABE). Now only a level the count raised from 0 goes back to 0. */
static void restore_metro(void)
{
    if (on_forced) { if (M_ON == 1) M_ON = 0; on_forced = 0; }
    if (saved_level_set) { M_LEVEL = saved_level; saved_level_set = 0; }
}

/* The phase on the tape's beat grid (beats at multiples of the beat length from 0:00, as the accent, quantized punch
 * and QUANT sync count them) at a tape start. R246's render (0x019DE5F8): run (0xFF802960) 1 or 2 with M_RESET clear
 * sets the phase to 0 and M_RESET to 1 (any other run clears M_RESET), so the first click came at once and every
 * later one a whole beat after the PLAY press, off the grid when the tape started between beats (a tester on 3.4).
 * Returns the phase to the next beat in the direction of travel, from TAPE_POS (the tape node has already moved
 * it this block: + step). Within GRID_SLACK samples past a beat (a PLAY from 0:00 has moved a little before this
 * block; punch.c's standing-start window) that beat clicks now: step - past (< step: the render wraps this block,
 * and its wrap adds the length, so the next click is on the grid again). Once per tape start: one division, no
 * 64-bit arithmetic (rem = pos mod len in phase units, 0x4000 a sample). */
#define GRID_SLACK 1024
static int32_t grid_phase(int32_t step)
{
    int32_t len = M_LEN, bt = len >> 14, f = len & 0x3FFF;
    int32_t p = TAPE_POS >> 6;
    if (bt <= 0 || p < 0) return 0;
    int32_t q = p / bt;
    int32_t rem = (p - q * bt) * 0x4000 - q * f;                  /* r < bt: < len; q * f < 2^25 (q < 1400) */
    while (rem < 0) rem += len;
    while (rem >= len) rem -= len;
    int32_t past = TAPE_FWD ? rem : (rem ? len - rem : 0);        /* since the beat just passed */
    return (past <= GRID_SLACK * 0x4000 ? 0 : len) - past + step;
}

/* L1 audio callback, around the stock metronome::render (0x019DE548): tape hook `metro` (kennel/kn_tape.c) */
void ci_metro(void (*render)(void))
{
    /* will this block wrap (as the render computes it)? then set the accent pitch before the click starts */
    int restart = (TAPE_RUN == 1 || TAPE_RUN == 2) && !M_RESET;  /* the render resets the phase to 0 first */
    int32_t step = M_TAPE ? (TAPE_SPEED >> 21) * 0x4000 : 0x100000;   /* the render's own phase step */
    if (restart) {
        int keep = ci_keep_reset; ci_keep_reset = 0;
        if (M_TAPE && !ci_on && !keep && M_LEN > 0) {             /* beats on the tape grid: no stock reset */
            M_RESET = 1;
            M_PHASE = grid_phase(step);
            restart = 0;
        }                                                         /* (a count's take, an untied clock: stock) */
    }
    if (ci_on && step < 0x100000)                                 /* tape-synced phase stands still while stopped: */
        M_PHASE -= 0x100000 - step;                               /* count in at the tempo (the untied step) */
    int32_t before = M_PHASE;
    int will = (restart ? 0 : before) - step < 0;
    if (restart) bar_beat = 0;
    int tape_bar = M_TAPE && !ci_on;                              /* beats follow the tape: bar from its position */
    int acc_now = tape_bar ? (will && tape_accent()) : (will && bar_beat == 0);
    if (acc_now && (M_ON || ci_on) && !acc_left) {
        acc_half = M_HALF; M_HALF = acc_half > 1 ? acc_half / 2 : 1; acc_left = ACC_BLOCKS + 1;
    }
    /* the count's start beat: silent, the tape start's re-sync click (moments later, where recording really
     * starts) is beat 1 instead (hardware: a double click); the accent pitch is held until that click */
    int mute = will && ci_on && ci_left <= 0;
    int32_t on = M_ON;
    if (mute) { M_ON = 0; if (acc_left) acc_left = (M_LEN >> 21) + ACC_BLOCKS; }
    int16_t level = M_LEVEL;
    int own = ci_click == 1 || ci_click == 2;                     /* our click: the stock one silent this block */
    if (own) M_LEVEL = 0;
    render();
    if (own) M_LEVEL = level;
    if (mute) M_ON = on;
    if (own) {
        click_mix(0);                                             /* the tail of a click that started earlier */
        if (will && (on || ci_on) && !mute && level > 0) {
            int32_t per = step >> 6, at = restart ? 0 : (per > 0 ? (before + per - 1) / per : 0);   /* the wrap's sample */
            if (at < 0) at = 0;
            if (at > 63) at = 63;
            click_start(acc_left > 0, M_START);
            click_mix(at);
        }
    } else ck_tab = 0;
    int wrapped = restart || M_PHASE > before;                    /* counts down; a wrap jumps up by the length */
    if (acc_left && !--acc_left) M_HALF = acc_half;               /* accent click over: stock pitch again */
    if (since_wrap < 0x7FFFFFFF) since_wrap++;
    if (!wrapped) return;
    /* a beat less than half a beat after the previous one is the stock re-sync on tape start (the phase is reset
     * to 0): the same beat again, so the bar does not advance (hardware: else the bar after the count had 3 beats) */
    int resync = since_wrap < (M_LEN >> 21);                      /* len / 0x100000 blocks per beat, / 2 */
    since_wrap = 0;
    if (resync) {
        if (acc_left > ACC_BLOCKS) acc_left = ACC_BLOCKS;          /* the held start accent: this click, then stock */
        return;
    }
    bar_beat = restart ? 1 : (bar_beat + 1) & 3;                  /* (counted bar: count-in, untied metronome) */
    if (ci_on) {
        if (ci_left <= 0) {                                       /* the beat after the count: start recording */
            ci_keep_reset = 1; ci_on = 0; ci_play_req = 1;
        } else if (--ci_left == 0) restore_metro();               /* last count click: the start beat is stock */
    }
}

/* key thread: REC held + metronome pressed, tape armed by the held REC (state 3) */
static void ci_begin(void);
int ci_start(void)
{
    if (ci_on || ci_play_req || TAPE_STATE != 3) return 0;
    ci_ext = 0;
    TAPE_STATE = 6;                                               /* latched arm (Shift+REC): REC can be released */
    ci_begin();
    return 1;
}
static int ci_start_ext(void)
{
    if (ci_on || ci_play_req || TAPE_STATE != 0) return 0;
    ci_ext = 1; ci_begin(); return 1;
}
static void ci_begin(void)
{
    on_forced = M_ON == 0;
    if (M_LEVEL == 0) { saved_level = M_LEVEL; saved_level_set = 1; M_LEVEL = CI_LEVEL_MIN; }
    bar_beat = 0;
    since_wrap = 0x7FFFFFFF;
    ci_total = ci_beats;
    ci_left = ci_total;
    if (on_forced) M_ON = 1;                                      /* clicks on the stock beat clock (a level that is
                                                                   * on stays as it is: the tempo screen shows it) */
    M_PHASE = 0;                                                  /* first click on the next block */
    ci_on = 1;
}
int ci_counting(void) { return ci_on || ci_wait; }
static int ci_pending(void) { return ci_on || ci_play_req || ci_wait; }
void ci_cancel(void)
{
    ci_wait = 0; ci_keep_reset = 0;
    if (!ci_on && !ci_play_req) return;
    if (ci_on && ci_left > 0) restore_metro();
    ci_on = 0; ci_play_req = 0; ci_ext = 0;
}

/* ---- start on sound ---- */
/* peak thresholds, -48 .. -12 dBFS in 6 dB steps: round(32768 x 10^(dB / 20)) */
static volatile uint8_t trigger_index;
static const int16_t ci_thr_lin[7] = { 130, 260, 519, 1036, 2068, 4125, 8231 };
int32_t ci_snd_trig = -1, ci_snd_lat = -1;  /* diagnostics: the trigger's block (frame counter) and blocks from it
                                             * to R246's record gain target going up (-1: not yet) */
static int32_t ci_trig_left;                /* blocks left to watch for the record start */
static int32_t ci_dc; static uint8_t ci_dc_new;   /* the input's DC level while waiting (audio thread) */
/* audio thread, every block (OP1_INPUT_READ: the block as the monitor and the tape get it, after any rewrite) */
static int ci_snd_obs(const int16_t *in, int source, int jack, uint32_t rate)
{
    (void)source; (void)jack; (void)rate;
    if (ci_trig_left > 0) {                                       /* latency: up to the record gain's target */
        if (REC_TARGET) { ci_snd_lat = FRAME_COUNTER - ci_snd_trig; ci_trig_left = 0; }
        else --ci_trig_left;
    }
    if (!ci_wait || !in) return 0;                                /* no input this block: keep waiting */
    int32_t hi = in[0], lo = in[0], sum = 0;
    for (int i = 0; i < 64; i++) { int32_t v = in[i]; sum += v; if (v > hi) hi = v; if (v < lo) lo = v; }
    /* the peak against the input's DC level (the block means, followed over ~8 blocks; the first block sets it):
     * an ADC offset neither triggers nor eats into the threshold */
    if (ci_dc_new) { ci_dc = sum >> 6; ci_dc_new = 0; }
    else ci_dc += ((sum >> 6) - ci_dc) >> 3;
    int32_t pk = hi - ci_dc > ci_dc - lo ? hi - ci_dc : ci_dc - lo;
    if (pk < ci_thr_lin[trigger_index]) return 0;
    ci_wait = 0; ci_play_req = 1;                                 /* ci_tick presses PLAY if still armed */
    ci_snd_trig = FRAME_COUNTER; ci_snd_lat = -1; ci_trig_left = 2048;
    return 0;
}
/* key thread: REC held + metronome with COUNT-IN = SOUND, tape armed by the held REC (state 3) */
static int ci_arm_sound(int threshold)
{
    if (ci_on || ci_play_req || ci_wait || TAPE_STATE != 3) return 0;
    if (!ci_obs_ok) { op1_toast("count-in: input busy"); return 0; }
    TAPE_STATE = 6;                                               /* latched arm, as the count-in */
    trigger_index=(unsigned)threshold<7?threshold:2;
    ci_dc_new = 1;
    ci_wait = 1;
    return 1;
}
/* tape screen (tape hook `draw`): while waiting, a red dot and a ring growing out of it, between the reels (inside
 * punch's [o] brackets, which sit at x 140..180, y 42..69); one pulse per 512 blocks (0.74 s) */
static const uint8_t ci_red[4] = { 0xFF, 0x3A, 0x5D, 0xFF };
static const int16_t ci_cos12[12] = { 1024, 887, 512, 0, -512, -887, -1024, -887, -512, 0, 512, 887 };   /* Q10, 30 degree steps */
static void ci_ring(void *r, int32_t rad, int32_t w)
{
    const int32_t cx = 163686, cy = 56882;                        /* 159.85, 55.55 (punch's centre) */
    for (int k = 0; k < 12; k++) {
        int k2 = (k + 1) % 12;
        op1_pt a = { cx + ((rad * ci_cos12[k]) >> 10), cy + ((rad * ci_cos12[(k + 9) % 12]) >> 10) };
        op1_pt b = { cx + ((rad * ci_cos12[k2]) >> 10), cy + ((rad * ci_cos12[(k2 + 9) % 12]) >> 10) };
        op1_raster_line(r, &a, &b, w, ci_red);
    }
}
/* Q4 points sampled from the OP-1 glyphs in the guide. Draw only during an audio count. */
static const int16_t digits[][2]={
    {2928,840},{2928,1240},
    {3028,1240},{2828,1240},{3008,1000},{3016,987},{3023,972},{3027,957},{3028,940},{3020,901},{2999,869},{2967,848},{2928,840},{2889,848},{2857,869},{2836,901},{2828,940},
    {2828,840},{3028,840},{3028,860},{2928,1040},{2967,1048},{2999,1069},{3020,1101},{3028,1140},{3020,1179},{2999,1211},{2967,1232},{2928,1240},{2889,1232},{2857,1211},{2836,1179},{2828,1140},
    {3048,1120},{2808,1120},{2808,1100},{2968,840},{2988,840},{2988,1240},
};
static const uint8_t offset[]={0,2,17,33,39};
static int count_digit(void){
    int left=ci_left;
    return left>=ci_total ? 1 : 1+((ci_total-left-1)&3);
}
static void draw_count(void *r,int beat){
    static const uint8_t white[]={255,255,255,255},black[]={0,0,0,255};
    /* Short parallel strokes give rounded corners without a bitmap. */
    static const int16_t edges[][4]={
        {118,43,202,43},{118,87,202,87},{115,46,115,84},{205,46,205,84},
        {115,46,118,43},{202,43,205,46},{115,84,118,87},{202,87,205,84},
        {160,43,160,87}
    };
    for(int y=45;y<=85;y+=10){
        op1_pt a={117<<10,y<<10},b={203<<10,y<<10};
        op1_raster_line(r,&a,&b,12<<10,black);
    }
    for(int i=0;i<9;i++){
        const int16_t *e=edges[i];
        op1_pt a={e[0]<<10,e[1]<<10},b={e[2]<<10,e[3]<<10};
        op1_raster_line(r,&a,&b,1640,white);
    }
    op1_pt a={137<<10,65<<10},b={(137<<10)+16,65<<10};
    op1_raster_line(r,&a,&b,18<<10,ci_red);
    for(int i=offset[beat-1]+1;i<offset[beat];i++){
        op1_pt p={digits[i-1][0]<<6,digits[i-1][1]<<6},q={digits[i][0]<<6,digits[i][1]<<6};
        op1_raster_line(r,&p,&q,1843,white);
    }
}

static void ci_draw(void)
{
    if(ci_on && !ci_ext && !CI_STEFAN()){
        draw_count(op1_raster(),count_digit());
        return;
    }
    if (!ci_wait || CI_STEFAN()) return;
    void *r = op1_raster();
    ci_ring(r, OP1_Q10(1), 0x800);                                /* the dot */
    ci_ring(r, OP1_Q10(3) + (FRAME_COUNTER & 511) * 16, 0x600);   /* 3 .. 11 px */
}

/* main loop, after the stock tape_c::service(0) (tape hook `service`): presses PLAY once the count is over */
void ci_tick(void)
{
    if (ci_wait && TAPE_STATE != 6) ci_wait = 0;                  /* disarmed or started by the stock keys */
    if (ci_play_req) {
        int ext = ci_ext; ci_ext = 0;
        if (ext ? TAPE_STATE == 0 : TAPE_STATE == 6) {                                    /* still armed (not cancelled by the stock keys) */
#ifdef OP1_HOST
            host_dispatch_key(0x22, 1); host_dispatch_key(0x22, 0);
#else
            ((void (*)(int, int))0x019B6C74)(0x22, 1);            /* KeyHandler::dispatch_key: as a user PLAY */
            ((void (*)(int, int))0x019B6C74)(0x22, 0);
#endif
        } else ci_keep_reset = 0;                                 /* no PLAY: no count's tape start to keep */
        ci_play_req = 0; /* clear after PLAY: pending never gaps */
    }
}

#include "field.h"

/* key thread (tape hook `key`): REC held + metronome (or the keys chosen, op1_shortcut.h) from stop starts the count; the combo again or STOP cancels */
static uint8_t rec_held, metro_swallow;      /* metro_swallow: the key taken + 1, until its release */
int ci_key(int code, int pressed, int tape_screen)
{
    (void)tape_screen;
    if(field_play(code,pressed))return 1;
    if (code == 0x21) rec_held = (uint8_t)pressed;
    if (!pressed && metro_swallow == code + 1) { metro_swallow = 0; return 1; }
    if (pressed) {
        if (op1_shortcut_hit(op1_shortcut("countin", OP1_SC_COUNTIN), code, rec_held ? OP1_SC_REC : 0)) {
            if (ci_counting()) {                                  /* again: cancel, disarm as a REC release would */
                ci_cancel();
                TAPE_STATE = 0;
                SET_MODE();
                metro_swallow = (uint8_t)(code + 1); return 1;
            }
            if (ci_sound ? ci_arm_sound(ci_thr) : ci_start()) { metro_swallow = (uint8_t)(code + 1); return 1; }
        }
    }
    if (code == 0x23 && pressed) ci_cancel();                     /* STOP: the stock code disarms */
    return 0;
}

/* the tempo screen's orange push: the metronome off, and back at the knob's level. R246 has only the turn (its handler
 * 0x01A5EF8C: the knob object x 0x1FF -> metronome_set_level) and does nothing with the pushes there. Muted is R246's own
 * level 0 with the knob above 0, so the screen draws it, a turn brings the click back, and nothing is stored: after a
 * start the knob's level is on. A count-in still clicks, as with the knob at 0. */
#ifdef OP1_HOST
__attribute__((weak)) int32_t host_metro_knob;
static void SET_LEVEL(int32_t v) { M_ON = (int16_t)v; M_LEVEL = (int16_t)(0xA3 + (0x28F * v >> 15)); }
#define METRO_KNOB      host_metro_knob
#else
#define SET_LEVEL       ((void (*)(int32_t))0x019DE670)         /* metronome_set_level, 0..32768 */
#define METRO_KNOB      (*(volatile int32_t *)(0x01B60D90 + 0x78))   /* tempometronomelevel, 0..64 (scale 1) */
#endif
#define KEY_ORANGE      0x3E
#define TEMPO_MODE      4
static uint8_t mute_down;                    /* our press: its release is ours too */
static int ci_input(const op1_input *in)
{
    if(field_mic(in))return 1;
    if (in->type != OP1_IN_KEY || in->code != KEY_ORANGE) return 0;
    if (!in->pressed) { const int mine = mute_down; mute_down = 0; return mine; }
    const int32_t k = METRO_KNOB;
    if (in->mode != TEMPO_MODE || in->shift || ci_on || k <= 0 || k > 64) return 0;
    SET_LEVEL(M_ON ? 0 : k * 0x1FF);
    mute_down = 1;
    return 1;
}

static const op1_countin_t ci_provider = { ci_start_ext, ci_pending, ci_cancel };
static void ci_event(int id, int32_t arg)
{
    (void)arg;
    if(id==OP1_EV_DISK || id==OP1_EV_TAPE_SWITCH || id==OP1_EV_MODE){
        if(mic_down)mic_down=2;
        if(id!=OP1_EV_MODE)ci_cancel();
    }
    if (id == OP1_EV_REGISTER) op1_countin_register(&ci_provider);
    if (id == OP1_EV_BOOT_DONE && !ci_obs_ok) {                   /* main thread; a full chain: SOUND toasts, never arms */
        if (op1_input_observe_at(ci_snd_obs, OP1_INPUT_READ) == 0) ci_obs_ok = 1;
    }
}

static const struct op1_tape_hooks ci_hooks = { .metro = ci_metro, .service = ci_tick, .key = ci_key, .draw = ci_draw };
static const char *const ci_claims[] = { "tape.metro", "shortcut:countin", "key:tempo:red-push", "key:tape:mic+rec", 0 };
const op1_feature_t FEATURE_countin = { .api = OP1_FEATURE_API, .priority = 420, .name = "countin", .tape = &ci_hooks, .event = ci_event, .input = ci_input, .claims = ci_claims };
