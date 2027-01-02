# cue.knl 0.1.6

[Download cue.knl](../../dist/cue.knl?raw=true) · [Guide](https://nicolasfpauly.github.io/Qennel/knl/#cue)

Experimental feature for the original OP-1, Hundekraft 3.4 beta 32 standard. Numbered badges confirmed on the original OP-1. Host tests also cover three panel sizes. Back up your tape before testing. Install dist/cue.knl through Qennel with HK Markers enabled and Scenes disabled. Use the normal Tape screen. Use Library 0.6.5 to free the Tape hold.

Cue uses no HK popups, including on failure. Check the number on the timeline before relying on a cue.

Hold Tape throughout each gesture. Numbers refer to the eight sound keys.

* Hold 1–8 for 600 ms to number a marker at the position where you pressed the key. A marker within 50 ms is reused. Reassigning a number leaves the previous marker in place.
* Tap to jump. A jump can suspend an existing loop.
* Double-tap the same key within 350 ms to jump and loop to the next numbered marker in time. The last cue has no following section.
* Click orange near a cue (within three screen pixels) to unlink the number without deleting the marker.
* Hold Tape alone for one second for an overview from the first clip start to the last clip end across all four tracks. Gaps stay in proportion. Cues and the playhead outside this range are hidden in the overview. An empty tape shows all six minutes. Release to restore the normal view. A sound key or knob turn cancels the overview. Clip colouring is disabled.

The last numbered marker at or before the playhead is white. Other badges use 45% brightness. Before the first cue all are dimmed. The current cue wins collisions at normal zoom. In the overview, crowded numbers spread out in time order and ticks mark the exact positions.

Cue numbers are stored per tape by marker position. If the marker is deleted or moved, its number is cleared. Each badge uses the original 12 × 12 Figma mask on the 320 × 160 panel. The plugin does not write audio. Cue actions and overview are blocked during count-in, sound wait and recording. Tape + REC arms HK Punch. Numbers remain visible while Punch is armed or recording, with Cue shortcuts locked.

## Build and test

Set KENNEL to the beta 32 ext/kennel directory, TC to the Blackfin toolchain root and PYTHON to a suitable Python interpreter. Run sh build.sh. To run the host tests, use cc -O1 -fsanitize=address,undefined tests/test.c -o /tmp/cue-test && /tmp/cue-test.

GPL-3.0-or-later with the OP-1 firmware permission. See LICENSE and NOTICE.
