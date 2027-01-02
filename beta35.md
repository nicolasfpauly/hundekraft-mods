# HK 3.4 beta 35 · RAM review

The reference column uses the same beta 35 SDK and compiler before these optimisations. Each plugin is counted once, including optional and experimental builds. Totals are for comparison only. These modules are not an installation bundle.

The loader budget includes the image, BSS, alignment and import stubs. File size and live CPU load are separate measurements. All 26 files passed SDK parsing, import lookup and relocation at two test addresses. No hardware, live audio or USB timing checks on the OP-1 yet.

| Plugin | Reference bytes | Review bytes | Saved bytes |
|---|---:|---:|---:|
| [shanti.knl](https://github.com/nicolasfpauly/tanpura-shanti.knl/blob/review/hk34-beta35/shanti.knl) | 586,810 | 302,702 | 284,108 |
| [capture.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/capture.knl) | 322,742 | 172,458 | 150,284 |
| [transfer.knl](https://github.com/nicolasfpauly/transfer.knl/blob/review/hk34-beta35/dist/transfer.knl) | 351,742 | 289,190 | 62,552 |
| [qatsi.knl](https://github.com/nicolasfpauly/qatsi.knl/blob/review/hk34-beta35/qatsi.knl) | 316,746 | 260,602 | 56,144 |
| [speak.knl](https://github.com/nicolasfpauly/speak.knl-and-spell.knl/blob/review/hk34-beta35/dist/speak.knl) | 450,430 | 425,430 | 25,000 |
| [library.knl](https://github.com/nicolasfpauly/library.knl/blob/review/hk34-beta35/dist/library.knl) | 178,942 | 171,214 | 7,728 |
| [clipeditor.knl](https://github.com/nicolasfpauly/clipeditor.knl/blob/review/hk34-beta35/dist/clipeditor.knl) | 113,914 | 107,874 | 6,040 |
| [browser.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/browser.knl) | 25,962 | 20,982 | 4,980 |
| [keyvel.knl](https://github.com/nicolasfpauly/keyvel.knl/blob/review/hk34-beta35/dist/keyvel.knl) | 21,002 | 19,094 | 1,908 |
| [fxpresets.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/fxpresets.knl) | 70,646 | 69,158 | 1,488 |
| [devices.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/devices.knl) | 5,686 | 4,302 | 1,384 |
| [trigguard.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/trigguard.knl) | 18,318 | 17,038 | 1,280 |
| [bpm.knl](https://github.com/nicolasfpauly/bpm.knl/blob/review/hk34-beta35/dist/bpm.knl) | 8,054 | 6,826 | 1,228 |
| [countin.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/countin.knl) | 12,934 | 11,822 | 1,112 |
| [expression.knl](https://github.com/nicolasfpauly/expression.knl/blob/review/hk34-beta35/dist/expression.knl) | 12,114 | 11,074 | 1,040 |
| [notifications.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/notifications.knl) | 10,710 | 9,878 | 832 |
| [scale.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/scale.knl) | 2,082 | 1,874 | 208 |
| [gestures.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/gestures.knl) | 946 | 878 | 68 |
| [carlton.knl](https://github.com/nicolasfpauly/carlton.knl/blob/review/hk34-beta35/dist/carlton.knl) | 9,810 | 9,810 | 0 |
| [jackpot.knl](https://github.com/nicolasfpauly/jackpot.knl/blob/review/hk34-beta35/dist/jackpot.knl) | 37,466 | 37,466 | 0 |
| [ploc.knl](https://github.com/nicolasfpauly/ploc.knl/blob/review/hk34-beta35/plugins/ploc.knl) | 25,926 | 25,926 | 0 |
| [plocctrl.knl](https://github.com/nicolasfpauly/ploc.knl/blob/review/hk34-beta35/plugins/plocctrl.knl) | 1,118 | 1,118 | 0 |
| [spell.knl](https://github.com/nicolasfpauly/speak.knl-and-spell.knl/blob/review/hk34-beta35/dist/spell.knl) | 30,726 | 30,726 | 0 |
| [cue.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/cue.knl) | 16,410 | 16,410 | 0 |
| [offrecord.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/offrecord.knl) | 1,482 | 1,482 | 0 |
| [dictate.knl](https://github.com/nicolasfpauly/hundekraft-mods/blob/review/hk34-beta35/dist/dictate.knl) | 84,758 | 84,758 | 0 |
| **Total** | 2,717,476 | 2,110,092 | 607,384 |

## Tape and preset follow-up

- Library 0.7.4 uses an exact RGB565 palette for the ear and skips transparent margins around the track digits.
- Clip Editor 0.3.31 packs waveform coverage and transport coordinates. Both tape modules store the original scan position and 16-bit peak indices at the native 256-sample resolution.
- FXPresets 0.4.8 indexes the first row of each preset type. The 512 user presets, 64 types and factory presets retain their existing limits.
- Host checks include 768 byte-identical raster comparisons of the affected drawing routines across three panel sizes, 512 preset lookups, Tape rollback, rename, loop masks and DISK round trips. Native device timing remains untested.

## Changes

- Shanti shares transient drawing storage and indexes pixels by column. Host comparison against beta 2 covered 5,934 frames and two six-voice renders. Native text and SVG layers need hardware verification.
- Capture compares each pixel before overwriting it and packs matches into one bit per pixel. Burst, retry and delta tests cover all three panel widths.
- Transfer stores the two announcements in lossless 64-sample blocks. All 139,295 samples matched the original. Test streaming on an empty tape before use.
- Qatsi reuses repeated raster spans across 999 sprites. All spans compared exactly.
- Speak interns repeated decision tests in the pronunciation tree. Acoustic tables are unchanged.
- Selected feature builds use size optimisation. Cue and Qatsi retain the default flags to avoid unavailable runtime imports. The table retains the legacy Ploc pair for comparison. For installation use [standalone Ploc 0.7.0-hk35](https://github.com/nicolasfpauly/ploc.knl/blob/review/hk34-beta35/plugins/hundekraft-3.4/ploc.knl) alone. It uses 26,602 bytes including all controls, 442 bytes less than the pair.

The separate Clip Editor repository now includes the 0.3.31 sources from this repository. Cue uses the 0.1.6 fitted range. Count-in, Trigguard and Scale include the beta 34 review changes. The archived Dictate-FR pair is excluded.
