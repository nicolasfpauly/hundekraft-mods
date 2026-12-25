#include "op1_feature.h"
#include "op1_link.h"
#include "gestures.h"

static int active_profile(void) {
    int p = op1_setting_value("gestures","profile");
    return p >= PROFILE_STOCK && p <= PROFILE_NFP ? p : PROFILE_HK;
}
static enum gesture_action mapped_click(int editing,unsigned knob,int shift) {
    int p=active_profile();
    return p==PROFILE_NFP ? gesture_click(editing,knob,shift) : preset_click(p,editing,knob,shift);
}
static enum gesture_action turn(unsigned knob) {
    if (active_profile()!=PROFILE_NFP) return G_NATIVE_TURN;
    return knob < 4 ? g_turn[knob] : G_NONE;
}
static const gesture_api_v2 api = { sizeof api, 2, mapped_click, turn, gesture_apply };
static void register_profile(int id, int32_t arg) {
    (void)arg;
    if (id == OP1_EV_REGISTER)
        op1_link_publish(GESTURE_LINK, 2, &api, sizeof api);
}
static const char *const claims[] = {0};
const op1_feature_t FEATURE_gestures = {
    .api=OP1_FEATURE_API, .name="gestures", .priority=599,
    .event=register_profile, .claims=claims
};
