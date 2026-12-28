# Notifications 0.1.1

An isolated visual test for the original OP-1 running Hundekraft 3.4 beta 27. It registers a clock view. No presets, clips or loops are written. The words describe simulated actions.

Press **Shift + Help**, then tap **T4** until “01 saving” appears. T4 cycles through the installed clock views. Press **Shift + Help** again to leave.

| Control | Action |
| --- | --- |
| Turn blue | Select one of nine previews and repeat it |
| Press blue | Replay the current preview in manual mode |
| Press green | Toggle automatic cycling and manual repeat |
| Press white | Toggle the static R246 SAVING artwork and return to the preview |
| Press orange | Pause or resume the preview |

The automatic sequence runs through SAVING, SAVED, CANCELLED, REPLACE, DELETING, OVERWRITING, REVIEW, WRITING and FULL. Each preview lasts approximately 2.5 seconds at 400 MHz, including a short gap. A full pass takes about 22.5 seconds.

The reference and FULL use outlines sampled offline from R246 save.svg. The other previews use the SDK line renderer with fractional coordinates. Clock rotation, the animated check and timing are proposals. CANCELLED and FULL appear and disappear without a clock. The reference is a stationary reconstruction, so use a real hold to compare timing. The view never calls the preset save command.

[Design comparison](https://www.figma.com/design/C395F4wK3J76pdQQOB5NVt/Hundekraft-design-workshop?node-id=703-5354)

## Which message belongs where?

Use the centre band for actions on sounds and recordings, such as saving a preset, deleting a sound or replacing a clip. Show progress while the action runs. Only show a tick once the write succeeds. Keep Hundekraft system messages at the bottom of the screen. A plugin that fails to load at startup should use the existing HK toast.

## Native save popup on R246

On standard Hundekraft 3.4 beta 27, include `op1_feature.h`. For a native sound-key hold, let R246 own the whole animation. For a new gesture with a real sound slot, call these functions from the main loop. The code below controls the display only.

```c
#include "op1_feature.h"

// Call repeatedly during your own hold. 0 = synth, 1 = drum.
// Keep the same zero-based slot throughout the gesture.
void show_progress(int kind, int slot, unsigned remaining) {
    if ((unsigned)kind > 1 || (unsigned)slot > 7 || remaining > 320) return;
    op1_save_clock_word(0);
    op1_save_clock_show(kind, slot, (int)remaining);
}
```

Count down from 320 to 0. These are display units, not milliseconds. Keep zero while a write is pending. Finish your own active clock once, using the same kind and slot.

| Result | Call | R246 behaviour |
| --- | --- | --- |
| Write confirmed | `op1_save_clock_show(kind, slot, -2)` | SAVING with a tick |
| Released early | `op1_save_clock_show(kind, slot, -1)` | Dismiss |
| Storage full | `op1_save_clock_show(kind, slot, -3)` | FULL |

For another error, hide the band and report the cause with `op1_toast`. The clock is global. Before starting, check `op1_save_clock(&kind, &slot)` with separate local variables and skip a busy clock. Serialize requests. The SDK cannot distinguish two owners of the same slot. The shared header provides `nfp_notify_begin`, `nfp_notify_saving`, `nfp_notify_saved` and `nfp_notify_cancelled` for this lifecycle.

## Custom actions

For REPLACE, use the shared [renderer](../../shared/notifications.h) on the graphics thread. Define `NFP_NOTIFY_DRAW` before including the header and keep its two data headers alongside it. Draw over a freshly rendered frame. Call `nfp_notify_progress(raster, NF_REPLACE, percent)` while working and `nfp_notify_success(raster, NF_REPLACE, elapsed_ms)` on success for about 600 ms. At 100% the hand waits for confirmation. The tick takes 192 ms. Stop drawing to dismiss. Never start the native clock at the same time.

The custom words use the R246 proportions with an approximate 14-unit gap. R246 has no separate SAVED or CANCELLED lettering in this popup. The demo draws these variants independently. Avoid optional SVG lookups at boot. A missing group can assert before a null check runs.
