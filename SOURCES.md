# OP-1 original · source index for Hundekraft

If you’re working on HK 3.5, these are the source files behind the [NFP guide](https://nicolasfpauly.github.io/Qennel/knl/). Ports and contributions are welcome under the terms in each repository. The SDK versions below are baselines for comparison. Compatibility with 3.5 has not been tested.

## Tape and editing

| Module | Source | What to check when porting |
| --- | --- | --- |
| Cue 0.1.6 | [Source, badges and tests](modules/cue/) | 3.4 β35. Check Tape shortcuts, marker persistence and redraw on short display buffers. |
| Count-in 0.1.3 | [Source and tests](modules/countin/) | 3.4 β35. Check the factory override, first recording beat and live input threshold. |
| Clip Editor 0.3.31 | [Editor and save logic](modules/clipeditor/src/pair/clipeditor) | 3.4 β35. Check Lift timing, clip boundaries and replacement on a scratch tape. Use the standard build. |
| Library 0.7.4 | [Browser and loops](modules/library/src/pair/library) · [Storage](modules/library/src/pair/common) | 3.4 β35. Check [Finder sync](modules/library/#finder-sync), export receipts and four-track loop metadata. |
| Transfer 3.0.1 | [Plugin](https://github.com/nicolasfpauly/transfer.knl/tree/main/src/plugins/transfer) | 3.4 β35. Enable markers. Check eight-channel USB audio and clip recovery on a blank tape. |

## Sound and keys

| Module | Source | Baseline and checks |
| --- | --- | --- |
| PLOC 0.7.0-hk35 | [Standalone engine](https://github.com/nicolasfpauly/ploc.knl/tree/main/source/plugins/ploc) | 3.4 β35. Use the [standalone build script](https://github.com/nicolasfpauly/ploc.knl/blob/main/source/tools/build-beta35.py). See [provenance](https://github.com/nicolasfpauly/ploc.knl/blob/main/source/PROVENANCE.md). |
| Shanti 0.8.0 β3 | [Synth and drawing](https://github.com/nicolasfpauly/tanpura-shanti.knl/tree/main/native-shanti-0.8.0-beta3/shanti) | 3.4 β35. Check voice load and display timing. The published build used GCC 7.3.0. See the Kolam Maker credits. |
| Qatsi 0.4.2 | [Sequencer](https://github.com/nicolasfpauly/qatsi.knl/blob/main/qatsi.c) · [Tests](https://github.com/nicolasfpauly/qatsi.knl/blob/main/test.c) | 3.4 β35. Check note pairing, strum timing and velocity. |
| Carlton 0.1.7 | [Synth](https://github.com/nicolasfpauly/carlton.knl/tree/main/carlton) | 3.4 β35. Check preset recall. |
| Speak and Spell 0.13.5 | [Synth](https://github.com/nicolasfpauly/speak.knl-and-spell.knl/tree/main/speak) · [LFO](https://github.com/nicolasfpauly/speak.knl-and-spell.knl/tree/main/spell) | 3.4 β35. Check word selection and engine switching. |
| Jackpot 0.1.3 | [Modulation and UI](https://github.com/nicolasfpauly/jackpot.knl/tree/main/src/plugins/jackpot) | 3.4 β35. Check LFO slot availability and modulation between notes. |
| KeyVel v17 | [Velocity](https://github.com/nicolasfpauly/keyvel.knl/tree/main/src/plugins/keyvel) | 3.4 β35. Per-slot velocity resets on preset changes. Short Shift + Synth or Drum presses preserve sound edits. Tested in simulation. |
| Expression v7 | [Keyboard and drum choke groups](https://github.com/nicolasfpauly/expression.knl/tree/main/src/plugins/expression) | 3.4 β35. Check per-pad choke, group persistence and fade. |

## System and UX

These paths are relative to this repository. Start with the manifest in each plugin folder.

| Module | Entry points | Integration notes |
| --- | --- | --- |
| Capture 0.2.1 | [Capture](src/plugins/capture) | 3.4 β35. Check frame deltas and retry handling with Qennel. |
| Dictate FR 0.1.1 | [Recogniser](src/plugins/dictate) | Experimental. Test with the Library and Clip Editor builds above. |
| Browser 0.6.11 | [Manifest](src/plugins/browser) · [Naming](src/naming/naming.c) | Test synth and library audition independently. |
| FX Presets 0.4.8 | [Manifest](src/plugins/fxpresets) · [Save logic](src/kennel/kn_fxpre.c) | Exercise FX, LFO and sequencer save, rename and cancel. |
| Gestures 0.4.0 | [Shared profile](src/plugins/gestures) | Check both linked and standalone controls. Test with Browser, FX Presets, Library and Clip Editor. |
| Scale 3.1.0 | [Scale](src/plugins/scale) | The guide’s layout depends on the modified Notes menu. |
| Trigguard 2.1.0 | [Switch filter and display](src/plugins/trigguard) | Test repeated presses, short dropouts, release and held modifiers. |
| Notifications 0.2.1 | [Shared header](src/shared/notifications.h) · [Demo](src/plugins/notifications) | Contextual popup renderer and read-only demo for HK 3.4 beta 35. |

## Checks before a port

Use a clean checkout with the matching external SDK. For the 3.4 β35 set, point `KENNEL` at the SDK’s `ext/kennel` directory and `TC` at the Blackfin toolchain root containing `bin/bfin-elf-gcc`. The reference compiler for this set is GCC 7.3.0.

```sh
for plugin in gestures browser fxpresets library clipeditor trigguard jackpot notifications dictate
do
    sh build.sh "$plugin" || exit 1
done
sh tests/run.sh
python3 tests/stock.py
sh modules/library/tests/run.sh
sh modules/clipeditor/tests/run.sh
sh tests/jackpot.sh
```

[Checksums](SHA256SUMS) identify the shipped files. After changing SDKs, compare imports and settings, then test on hardware with backups. A matching build alone cannot establish hardware compatibility. Transfer 3.0.1 uses standard HK without a firmware patch. Devices is outside the guide set.

## Credits and terms

Read [LICENSE](LICENSE) and [NOTICE](NOTICE) alongside each project’s own credits. Keep author attribution and the OP-1 firmware permission with the corresponding source. Check third-party assets separately, especially fonts, recordings and stock artwork. The firmware and SDK are separate from this index.
