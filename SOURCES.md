# OP-1 original · source index for Hundekraft

If you’re working on HK 3.5, these are the source files behind the [NFP guide](https://nicolasfpauly.github.io/Qennel/knl/). Ports and contributions are welcome under the terms in each repository. The SDK versions below are baselines for comparison. Compatibility with 3.5 has not been tested.

## Tape and editing

| Module | Source | What to check when porting |
| --- | --- | --- |
| Cue 0.1.5 | [Source, badges and tests](modules/cue/) | 3.4 β32. Check Tape shortcuts, marker persistence and redraw on short display buffers. |
| Count-in 0.1.0 | [Source and tests](modules/countin/) | 3.4 β32. Check the factory override, first recording beat and live input threshold. |
| Clip Editor 0.3.16 | [Editor and save logic](https://github.com/nicolasfpauly/clipeditor.knl/tree/main/src/pair/clipeditor) | 3.4 β27. Check Lift timing, clip boundaries and replacement on a scratch tape. Use the standard build. |
| Library 0.5.6 | [Browser and loops](https://github.com/nicolasfpauly/library.knl/tree/main/src/pair/library) · [Storage](https://github.com/nicolasfpauly/library.knl/tree/main/src/pair/common) | 3.4 β27. Check disk registration, FAT access and four-track loop metadata. |
| Transfer 2.0.0 | [Plugin](https://github.com/nicolasfpauly/transfer.knl/tree/main/src/plugins/transfer) · [USB changes](https://github.com/nicolasfpauly/transfer.knl/tree/main/firmware) | 3.4 β27 **requires the USB bridge**. Review the firmware changes separately. Third-party voice samples have separate credits in the README. |

## Sound and keys

| Module | Source | Baseline and checks |
| --- | --- | --- |
| PLOC 0.7.0 RC1 | [Standalone engine](https://github.com/nicolasfpauly/ploc.knl/tree/main/source/plugins/ploc) | 3.3. Use the standalone manifest. See [provenance](https://github.com/nicolasfpauly/ploc.knl/blob/main/source/PROVENANCE.md). |
| Shanti 0.8.0 β2 | [Synth and drawing](https://github.com/nicolasfpauly/tanpura-shanti.knl/tree/codex/initial-backup/native-shanti-0.8.0-beta2/shanti) | 3.3.2. Check voice load and display timing. The published build used GCC 7.3.0. See the Kolam Maker credits. |
| Qatsi 0.4.1 β | [Sequencer](https://github.com/nicolasfpauly/qatsi.knl/blob/main/qatsi.c) · [Tests](https://github.com/nicolasfpauly/qatsi.knl/blob/main/test.c) | 3.3.2. Check note pairing, strum timing and velocity. |
| Jackpot 0.1.3 | [Modulation and UI](https://github.com/nicolasfpauly/jackpot.knl/tree/main/src/plugins/jackpot) | 3.4 β27. Check LFO slot availability and modulation between notes. |
| KeyVel v17 | [Velocity](https://github.com/nicolasfpauly/keyvel.knl/tree/main/src/plugins/keyvel) | 3.4 β30. Per-slot velocity resets on preset changes. Short Shift + Synth or Drum presses preserve sound edits. Tested in simulation. |
| Expression v6 | [Keyboard and drum choke groups](https://github.com/nicolasfpauly/expression.knl/tree/main/src/plugins/expression) | 3.4 β25. Check per-pad choke, group persistence and fade. |

## System and UX

These paths are relative to this repository. Start with the manifest in each plugin folder.

| Module | Entry points | Integration notes |
| --- | --- | --- |
| Capture 0.2.0 | [Capture](src/plugins/capture) | 3.4 β25. Check frame deltas and retry handling with Qennel. |
| Dictate FR 0.1.1 | [Recogniser](src/plugins/dictate) · [Clients](modules/dictate-fr) | Experimental β27 set with Library 0.5.7 and Clip Editor 0.3.9. Keep these clients separate from the standard set. |
| Browser 0.6.6 | [Manifest](src/plugins/browser) · [Naming](src/naming/naming.c) | Test synth and library audition independently. |
| FX Presets 0.4.2 | [Manifest](src/plugins/fxpresets) · [Save logic](src/kennel/kn_fxpre.c) | Exercise FX, LFO and sequencer save, rename and cancel. |
| Gestures 0.4.0 | [Shared profile](src/plugins/gestures) | Check both linked and standalone controls. Test with Browser, FX Presets, Library and Clip Editor. |
| Scale v3 | [Scale](src/plugins/scale) | The guide’s layout depends on the modified Notes menu. |
| Trigguard 2.0.1 | [Switch filter and display](src/plugins/trigguard) | Test repeated presses, short dropouts, release and held modifiers. |
| Notifications 0.1.1 | [Shared header](src/shared/notifications.h) · [Demo](src/plugins/notifications) | Prefer the native save clock where supported. The custom graphics are a reconstruction. |

## Checks before a port

Use a clean checkout with the matching external SDK. For the 3.4 β27 set, point `KENNEL` at the SDK’s `ext/kennel` directory and `TC` at the Blackfin toolchain root containing `bin/bfin-elf-gcc`. The reference compiler for this set is GCC 13.3.0.

```sh
for plugin in gestures browser fxpresets library clipeditor trigguard jackpot notifications dictate-fr
do
    sh build.sh "$plugin" || exit 1
done
sh tests/run.sh
python3 tests/stock.py
sh modules/library/tests/run.sh
sh modules/clipeditor/tests/run.sh
sh tests/jackpot.sh
```

[Checksums](SHA256SUMS) identify the shipped files. After changing SDKs, compare imports and settings, then test on hardware with backups. A matching build alone cannot establish hardware compatibility. Transfer is the only project here with a dedicated firmware patch. Devices is outside the guide set.

## Credits and terms

Read [LICENSE](LICENSE) and [NOTICE](NOTICE) alongside each project’s own credits. Keep author attribution and the OP-1 firmware permission with the corresponding source. Check third-party assets separately, especially fonts, recordings and stock artwork. The firmware and SDK are separate from this index.
