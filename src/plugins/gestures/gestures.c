#include "op1_feature.h"
#include "op1_link.h"
#include "gestures.h"

static enum gesture_action turn(unsigned knob) {
    return knob < 4 ? g_turn[knob] : G_NONE;
}
static const gesture_api_v1 api = { sizeof api, 1, gesture_click, turn, gesture_apply };
static void register_profile(int id, int32_t arg) {
    (void)arg;
    if (id == OP1_EV_REGISTER)
        op1_link_publish(GESTURE_LINK, 1, &api, sizeof api);
}
static const char *const claims[] = {0};
const op1_feature_t FEATURE_gestures = {
    .api=OP1_FEATURE_API, .name="gestures", .priority=599,
    .event=register_profile, .claims=claims
};
