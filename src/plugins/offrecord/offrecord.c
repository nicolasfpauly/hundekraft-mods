/* Offrecord 0.1.0 | Nicolas Franck Pauly | GPL-3.0-or-later
 * with the OP-1 firmware permission (see Hundekraft SDK).
 * Only sample the YAFFS free counter, once per unshifted Album hold. */
#include "op1_synth.h"
#include "op1_feature_tape.h"
#ifndef OP1_HOST
#define SF_SHARED
#include "screens/stroke_font.h"
#endif

enum { ALBUM = 0x2c, SIDE_BYTES = 112 + 0xf23fa0 * 4 };
static volatile int armed, visible;
static volatile uint32_t initial, current;
static int have_initial;

static int observe(const op1_input *in)
{
    if (in->type == OP1_IN_KEY && (in->pressed || in->code == ALBUM)) {
        visible = 0;
        armed = in->pressed && in->code == ALBUM && !in->shift && in->mode != 11;
    }
    return 0; /* pass every event on to HK */
}

static void event(int id, int32_t arg)
{
    if (id == OP1_EV_DISK || id == OP1_EV_TAPE_SWITCH) {
        armed = visible = 0;
        return;
    }
    if (id != OP1_EV_KEY_HOLD || arg != ALBUM || !armed) return;
    armed = 0;
    if (op1_shift_held() || op1_tape_current() != 0 || !op1_key_held_ms(ALBUM)) return;
    uint32_t sample = op1_flash_free();
    if (!have_initial) { initial = sample; have_initial = 1; }
    current = sample;
    visible = 1;
}

/* Decimal MB to two places. Avoid overflow even at UINT32_MAX. */
static void mb(char *p, uint32_t bytes, char sign)
{
    if (sign) *p++ = sign;
    uint32_t units = bytes / 10000u + (bytes % 10000u >= 5000u);
    uint32_t whole = units / 100;
    char tmp[5];
    int n = 0;
    do { tmp[n++] = '0' + whole % 10; whole /= 10; } while (whole);
    while (n) *p++ = tmp[--n];
    *p++ = '.'; *p++ = '0' + units / 10 % 10; *p++ = '0' + units % 10;
    *p++ = ' '; *p++ = 'M'; *p++ = 'B'; *p = 0;
}

static const uint8_t black[] = {0,0,0,255}, white[] = {255,255,255,255},
    blue[] = {105,158,255,255}, grey[] = {174,174,196,255};
static void label(void *r, int x, int y, int size, const char *s, const uint8_t *c)
{
    sf_text(r, OP1_Q10(x), OP1_Q10(y), size, s, size > 2000 ? 2304 : 1280, c);
}
static void draw(void *r, int32_t screen)
{
    (void)screen;
    if (!visible || !op1_key_held_ms(ALBUM) || op1_shift_held()) return;
    uint32_t a = initial, b = current;
    char s[16];
    for (int y = 4; y < 160; y += 8)
        for (int x = 0; x < 320; x += 32)
            sf_line(r, OP1_Q10(x), OP1_Q10(y), OP1_Q10(x+32), OP1_Q10(y), OP1_Q10(12), black);
    label(r, 12, 10, 1536, "OFFRECORD", blue);
    label(r, 213, 11, 1200, "READ ONLY", grey);
    label(r, 12, 35, 1280, "FREE FLASH", grey);
    mb(s, b, 0);
    label(r, 12, 53, 3584, s, white);
    label(r, 12, 93, 1280, "SINCE FIRST HOLD", grey);
    mb(s, b >= a ? b-a : a-b, b < a ? '-' : b > a ? '+' : 0);
    label(r, 181, 92, 1536, s, white);
    label(r, 12, 119, 1280, "ALBUM A+B LOGICAL", grey);
    mb(s, 2u * SIDE_BYTES, 0);
    label(r, 181, 118, 1536, s, white);
    label(r, 12, 143, 1024, "RECLAIMABLE SPACE UNKNOWN", blue);
}
const op1_feature_t FEATURE_offrecord = {
    .api = OP1_FEATURE_API, .priority = 1000, .name = "offrecord",
    .input = observe, .event = event, .overlay = draw
};
