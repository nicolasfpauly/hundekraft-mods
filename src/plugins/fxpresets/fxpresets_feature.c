/* FX presets as a feature plugin (kind 3, cold): the store, load rule, save, rename / delete and the SysEx import live
 * in kennel/kn_fxpre.c; this folder makes them a file. The core's FX list (screens/fxgroups.c), key routes and SysEx
 * lane (kennel/kn_presets.c) reach them through kn_fxp_ops, registered here (arch/fx-presets.md).
 * Copyright (C) 2026 Hundekraft. GPL-3.0-or-later with the OP-1 firmware permission (see LICENSE and NOTICE). */
#include "../../kennel/kn_fxpre.c"

static void fxp_event(int id, int32_t arg)
{
    (void)arg;
    static int active;
    if (id == OP1_EV_REGISTER) active = kn_fxp_register(&kn_fxp_impl)==0;
    else if(id==OP1_EV_BOOT_DONE && !active) op1_toast("fxpresets conflict");
    else if(!active) return;
    else if (id == OP1_EV_SERVICE) {nf_expire();kn_fxp_service();}
    else if (id == OP1_EV_DISK && arg == 0 && kn_pkdisk_in(&kn_img_dev)) {   /* disk mode ended: the disk's presets in */
        const int *s = kn_pkdisk_stats;
        if (s[1] || s[2] || s[3]) {
            char m[48], *o = m, *e = m + sizeof m;
            o = dk_cat(o, e, "presets:");
            if (s[1]) { o = dk_cat(put_i(dk_cat(o, e, " "), s[1]), e, " in"); }
            if (s[2]) { o = dk_cat(put_i(dk_cat(o, e, s[1] ? ", " : " "), s[2]), e, " gone"); }
            if (s[3]) { o = dk_cat(put_i(dk_cat(o, e, s[1] || s[2] ? ", " : " "), s[3]), e, " refused"); }
            op1_toast(m);
        }
    }
}
static void fxp_overlay(void *r,int32_t screen){(void)screen;nf_overlay(r);}
static const char *const fxp_claims[] = { "fx.presets", 0 };
const op1_feature_t FEATURE_fxpresets = {
    .api = OP1_FEATURE_API, .priority = 610, .name = "fxpresets", .event = fxp_event, .overlay = fxp_overlay, .claims = fxp_claims,
};
