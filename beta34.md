# HK 3.4 beta 34 compatibility notes

Test branch for the original OP-1. Keep a backup and test on an empty tape. No device has been flashed or tested. Built with the [official beta 34 SDK](https://github.com/hundekraft/op1-workshop/tree/20ff93e3048fd29c46144b5ad61033dda607d909/beta/source) and Blackfin GCC 7.3.0. The Workshop uses GCC 13.3.0.

- [countin.knl 0.1.3](dist/countin.knl?raw=true) moves Threshold to Tape slot 10, leaving 8 and 9 to Mixer Keys and Track Keys. KEY uses the native physical and MIDI start logic. COUNT IN shows a red dot and a white beat number, reconstructed from the guide.
- [trigguard.knl 2.1.0](dist/trigguard.knl?raw=true) adds independent Knob Guard and Knob MS to Keys, using HK's knobs and kms IDs. Start at 15 ms. When enabled, these take priority over custom encoder selections. T3 and Scissors retain their own button filter.
- [scale.knl 3.1.0](dist/scale.knl?raw=true) moves Root, Type and Mode to Notes slots 6–8, leaving 4 and 5 free for factory Knob Guard. This replacement is optional.

Use the user plugin directory and keep the factory copies in place. Only one provider per name should be active.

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
- countin.knl: 11 imports
- cue.knl: 16 imports
- expression.knl: 8 imports
- fxpresets.knl: 41 imports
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

## Verification and limits

- Countin tests link the beta 34 kn_armkey.c with mock hardware. Physical and MIDI starts, pending lockout, 4/8/16 clicks, digit progression and drawing bounds, STOP and seven sound thresholds passed.
- Trigguard host tests passed for 58 switches, encoder chatter, MAP/TEST transitions and three screen sizes. The shared panel arrays save 576 bytes before the additional knob settings.
- Cue host tests passed including punch overlays. Retest punch boundaries with Punch Grid enabled on hardware.
- Transfer, Speak and Spell rebuilt byte-for-byte like the guide downloads. Speak and Spell host tests covered voice, panel, page and text controls. A synthetic Transfer round trip using the SDK USB and clip code restored four tracks, 512 clips, 32 markers, loop and tempo. The legacy WAV fixture and physical TP-7 were unavailable.
- Check on-device menu placement, the visible counter, audio timing, encoder releases, simultaneous plugin loading and RAM before promotion. No hardware stability claim.
