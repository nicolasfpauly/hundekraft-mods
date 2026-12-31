# Notifications 0.2.1

An isolated visual test for the original OP-1 running Hundekraft 3.4 beta 32. It registers a clock view. No presets, clips or loops are written. The words describe simulated actions.

Press **Shift + Help**, then tap **T4** until “01 saving” appears. T4 cycles through the installed clock views. Press **Shift + Help** again to leave.

| Control | Action |
| --- | --- |
| Turn blue | Select one of eleven previews and repeat it |
| Press blue | Replay the current preview in manual mode |
| Press green | Toggle automatic cycling and manual repeat |
| Press white | Toggle the static R246 SAVING artwork and return to the preview |
| Press orange | Pause or resume the preview |

The automatic sequence runs through SAVING, SAVED, CANCELLED, REPLACE, DELETING, OVERWRITING, REVIEW, WRITING, RENAMING, RENAMED and FULL. Each preview lasts approximately 2.5 seconds at 400 MHz, including a short gap. A full pass takes about 27.5 seconds.

The reference and FULL use outlines sampled offline from R246 save.svg. The other previews use the SDK line renderer with fractional coordinates. Clock rotation, the animated check and timing are proposals. CANCELLED and FULL appear and disappear without a clock. The reference is a stationary reconstruction, so use a real hold to compare timing. The view never calls the preset save command.

[Design comparison](https://www.figma.com/design/C395F4wK3J76pdQQOB5NVt/Hundekraft-design-workshop?node-id=772-5353)

## Contextual notifications

![Saving FX, saved LFO, renaming a sequence and deleting a Library item](../../../images/notifications.gif)

The GIF staggers the four examples and holds the ticks longer for readability. Straight strokes end at the original joins. The four SEQ dots use circular strokes with overlapping centres.

The four examples use the same paths as the OP-1 builds. The R246 opfont.svg glyphs X, L and Q supply the blue FX frame, LFO lettering and four sequencer dots. Synth and Drum come from save.svg. Library uses the ear. The words and symbols stay still as the hand changes to a tick.

## Integration for HK

Keep the [shared headers](../../shared) together. Include op1_synth.h and op1_feature.h first, then notification_status.h once per plugin. The optional demo is independent of these calls.

```c
// Main loop, once per service pass
nf_expire();
// During a hold, select the context before updating the clock
nf_select(NI_FX);
nf_count(held_ms);
// On release or a change of screen
nf_clear();
// Only after the corresponding write succeeds
nf_select(NI_FX);
nf_post(NF_SAVED);
// In the graphics overlay, on each fresh frame
nf_overlay(raster);
```

Use NI_SYNTH, NI_DRUM, NI_FX, NI_LFO, NI_SEQ, NI_SEQD or NI_LIBRARY. The active state retains its icon even if the next operation changes context.

- From 400 ms to 2 s, show SAVING. Release during the countdown cancels the hold. Post NF_CANCELLED after cancellation.
- Save once at 2 s. If the key stays down, show RENAMING until 3 s. Clear the clock and open the saved row in the browser. Post NF_RENAMED only after the name is committed.
- For deletion call nf_meter(NF_DELETING, step) with steps from 0 to 63. Clear on release. Post NF_DELETING after successful deletion to animate the tick.
- The tick draws over 192 ms. Completion feedback expires at 600 ms. The demo deliberately holds each example longer for inspection.

These calls only draw feedback. The caller owns persistence, input and errors. The beta 32 core still posts its own message after a native Synth or Drum rename. No firmware modification is required for the overlay.

## Which message belongs where?

Use the centre band for actions on sounds and recordings, such as saving a preset, deleting a sound or replacing a clip. Show progress while the action runs. Only show a tick once the write succeeds. Keep Hundekraft system messages at the bottom of the screen. A plugin that fails to load at startup should use the existing HK toast.

## Native save popup on R246

On standard Hundekraft 3.4 beta 32, include `op1_feature.h`. For a native sound-key hold, let R246 own the whole animation. For a new gesture with a real sound slot, call these functions from the main loop. The code below controls the display only.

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

For REPLACE, use the shared [renderer](../../shared/notifications.h) on the graphics thread. Define `NFP_NOTIFY_DRAW` before including the header and keep the path, icon and reference headers alongside it. Draw over a freshly rendered frame. Call `nfp_notify_progress(raster, NF_REPLACE, percent)` while working and `nfp_notify_success(raster, NF_REPLACE, elapsed_ms)` on success for about 600 ms. At 100% the hand waits for confirmation. The tick takes 192 ms. Stop drawing to dismiss. Never start the native clock at the same time.

The custom words use the R246 proportions with an approximate 14-unit gap. R246 has no separate SAVED or CANCELLED lettering in this popup. The demo draws these variants independently. Avoid optional SVG lookups at boot. A missing group can assert before a null check runs.
