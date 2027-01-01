# HK 3.4 beta 34 compatibility notes

Source review only. The binaries in dist are unchanged.

## Checks

Compared the [beta 32](https://github.com/hundekraft/op1-workshop/tree/f57cb0732a42d4a199794682761c7afb2926bcdd/beta) and [beta 34](https://github.com/hundekraft/op1-workshop/tree/20ff93e3048fd29c46144b5ad61033dda607d909/beta) core name pools against the downloads linked by the [KNL guide](https://nicolasfpauly.github.io/Qennel/knl/).

All 150 distinct imports across 20 plugins matched both pools. This checks names only. It does not check ABI signatures, hardcoded addresses, provider order, settings migration, available RAM or hardware behaviour. Repeat from this repository with a local Workshop checkout:

```sh
python3 tests/check_knl_imports.py ../op1-workshop/beta/base/OP1_vdk.ldr.insert.bin dist/*.knl
```

The repository subset and the public guide downloads differ. The guide set was:

- browser.knl: 25 imports
- capture.knl: 1 import
- carlton.knl: 2 imports
- clipeditor.knl: 42 imports
- countin.knl: 11 import
- cue.knl: 16 imports
- expression.knl: 8 imports
- fxpresets.knl: 41 import
- gestures.knl: 1 import
- jackpot.knl: 24 imports
- keyvel.knl: 14 imports
- library.knl: 56 imports
- ploc.knl: 4 imports
- qatsi.knl: 4 imports
- scale.knl: 4 imports
- shanti.knl: 2 imports
- speak.knl: 6 imports
- spell.knl: 8 imports
- transfer.knl: 29 imports
- trigguard.knl: 8 imports

## Before release

- Countin. The factory Countin CRC is unchanged between beta 32 and 34. Core gained kn_armrec and kn_armrec_stub. With our replacement, check PLAY, KEY (physical and MIDI from a sequencer), COUNT IN and Mic + Rec separately. Ensure a note cannot start a take during a countdown. Verify the third armkey choice survives restart.
- Cue. Retest marker punch with Punch Grid enabled on a scratch tape. The upstream fix landed in beta 33. Check cue numbers while armed and the exact stop marker.
- Scale. The factory keyboard gained coloured outlines in beta 33. Our settings-only layout is still a separate choice.
- Trigguard. Factory now includes encoder push filtering. Do not assume those settings remain with our replacement. Check the custom map on T3 and Scissors and check encoder pushes. MAP and TEST now share timestamps, saving 576 bytes of static arrays. Host input tests passed with SDK stubs and rendering disabled. Run tests/guard.sh against the SDK and check the target build before shipping.
- Transfer. All 29 imports match. Use an expendable tape for an OP-1 to TP-7 round trip and compare markers, loop limits and tracks.
- Library, Clip Editor, Browser, FX Presets and Gestures. Test save at 2 s and rename at 3 s, including with USB encoder mapping enabled.
- Speak and Spell. Retest Hold across engine changes and preset browsing. The MIDI sequencer and sampler fixes do not establish that unrelated crashes are resolved.
