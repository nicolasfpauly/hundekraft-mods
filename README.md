# Hundekraft Mods

OP-1 original · Hundekraft 3.4 beta 25 · NFP 4.9.0 · FX Presets 0.3.0 · test build

## Development branch · shared controls

Source changes only. The downloads below are unchanged and do **not** include these changes. Build Library 0.3.1, Naming 0.4.1 and FX Presets 0.3.1 with the matching SDK. Use Gestures 0.2.0 for shared profiles. No hardware validation yet.

- Library reads the same optional gesture provider as Naming. The table below applies to editable clips, recordings and loops. With no provider, Library retains its own controls and Naming display settings.
- Shift + green still duplicates clips and recordings. Green on tapes still opens snapshot or restore. Use Shift + orange to rename a tape snapshot and Shift + blue for reel info with profiles enabled.
- Grid entry also accepts green. FX, LFO and sequence saves use the native completion tick like Library. Release after two seconds for the tick or keep holding for another second to rename. Naming leaves another plugin's popup label alone.
- From the repository root run `python3 tests/feedback.py` for the standalone smoke test. Run `sh tests/run.sh` and `sh modules/library/tests/run.sh` with the matching SDK. Rebuild with `sh build.sh library`, `sh build.sh naming`, and `sh build.sh fxpresets`. Keep the shipped checksums separate from test builds.

## Standalone modules

Original OP-1 · standard Hundekraft 3.4 beta 25. Pick individual files. No firmware patch required for these five builds.

| Module | Version | Download |
| --- | --- | --- |
| [Keyvel](modules/keyvel) | v10 | [keyvel.knl](dist/keyvel.knl) |
| [Expression](modules/expression) | v6 | [expression.knl](dist/expression.knl) |
| [Library](modules/library) | 0.3.0 | [library.knl](dist/library.knl) |
| [Clip Editor](modules/clipeditor) | 0.1.6 | [clipeditor.knl](dist/clipeditor.knl) |
| [Devices](modules/devices) | 0.1.0 experimental | [devices.knl](dist/devices.knl) |

For NFP 4.9.0 only, use the [alternate Clip Editor](dist/nfp/clipeditor.knl). Install only one variant. The independent [Transfer project](https://github.com/nicolasfpauly/transfer) still requires its firmware patch. Synths stay in their own repositories.

Run `sh build.sh keyvel`, `expression`, `library`, `clipeditor`, `clipeditor-nfp` or `devices` with the SDK and toolchain below. Each module uses an isolated SDK copy to prevent its private headers from overriding another build. Verify published files with `shasum -a 256 -c SHA256SUMS` before rebuilding.

## Save and rename

Open an active effect and hold **T3**. At two seconds the OP-1 saves a new preset. Release to keep its name. Keep holding for another second to open the preset browser and start renaming with the selected profile.

| Hold | Saves |
| --- | --- |
| T3 | Current effect |
| T4 | Current LFO |
| SEQ | Endless or Finger pattern |

FX Presets checks the bank, type, name and row ID before handing the new preset to Naming. If the selection cannot be verified, the saved preset stays intact. Find it in the browser and use the rename control for your active profile.

The three-second handoff has passed host simulations with a temporary SQLite database. It still needs a hardware test. The separate **Shift + green** save shortcut follows the display setting for naming on save.

## Settings → Keys → Gestures

Install the three matching builds together, then restart once. Pick a profile in Settings → Keys. The default is **HK**. Changes apply to the next browser interaction. If the requested Keys slot is taken, check the separate Gestures settings page.

| User presets | STOCK | HK | NFP |
| --- | --- | --- | --- |
| Start rename | White | White | Green or Shift + green |
| Editor | HK character grid | In place | In place |
| Confirm | Grid controls | Orange | Shift + green |
| Cancel | Grid controls | White | Orange |
| Delete from browser | Hold Shift + white | Hold Shift + white | Hold orange |

STOCK is a grid-style profile built on HK. These settings apply to preset browsers handled by Naming. See the development notes for Library shortcuts.

### NFP

Turn blue to move the cursor and green to change a letter. Press green to advance, duplicating the last character at the end of a name up to 12 characters. Try BAS → green → BASS → Shift + green.

Turn orange left to trim the end, even when the cursor is elsewhere. Press white to backspace or Shift + white to clear.

### Customise

Edit [gestures.h](src/plugins/gestures/gestures.h) and run `./build.sh gestures` with the environment below. The other modules read the profile through the version 2 plugin link. Disable Gestures and restart to restore the previous NFP Naming shortcuts.

## Scale

Choose a root and a scale in **Settings → Notes**. Mapping determines what happens when you play outside the scale. Try Snap for a first pass, then Mute to leave space for notes outside the scale.

<br>

<img src="images/notes.png" alt="Settings with D minor selected and mapping set to Mute" width="640">

<br>

This design capture shows the intended Notes layout. The firmware controls the grouping and order of settings.

## Trigger Guard

If a worn key plays twice, start with Per Note and increase the time window only until the double triggers disappear. All also filters rapid presses on neighbouring keys. Hold Release helps with intermittent key releases.

The Trigger Guard binary is unchanged from the HK beta 25 reference. Scale matches the NFP 4.9.0 build.

## Capture 0.2.0 · experimental

[Download capture.knl](https://github.com/nicolasfpauly/hundekraft-mods/raw/main/dist/capture.knl) · [Source](src/plugins/capture) · [Host test](tests/capture.c)

Capture is a standalone screen plugin for the **original OP-1 running standard Hundekraft 3.4 beta 25**. It does not require the NFP gesture or preset modifications. The plugin sends RGB565 screen data over USB MIDI on request. Qennel handles PNG and GIF encoding on the Mac.

**Hardware status:** Qennel verified installation on an OP-1. The live test returned no signal. Streaming and GIF capture from the instrument remain unverified. The public Qennel 2.2.10 release lacks the live controls. They are in the experimental 2.3.0 build.

1. Back up any previous version and install only [capture.knl](dist/capture.knl) for this test. Confirm on the instrument and restart.
2. Connect over USB in normal mode and check that Capture is loaded. Open a synth screen.
3. In Qennel 2.3.0, open **capture** and try **live**. Once frames arrive, use **record gif**, **stop recording** and **save gif**.

To build Capture alone, use the stock beta 25 SDK and the environment variables below, then run `./build.sh capture`. To test the protocol without the SDK, run `cc tests/capture.c -o /tmp/test-capture && /tmp/test-capture` on a 64-bit host.

## Install

[fxpresets.knl](dist/fxpresets.knl) · [naming.knl](dist/naming.knl) · [scale.knl](dist/scale.knl) · [trigguard.knl](dist/trigguard.knl)

For the three profiles, install [gestures.knl 0.2.0](dist/gestures.knl), Naming 0.4.0 and FX Presets 0.3.0. Scale and Trigger Guard are optional and unchanged. Start with a disposable user preset. Release the delete control early to cancel.

These are experimental builds for the original OP-1. Keep a copy of your previous plugin before replacing it. In [Qennel](https://github.com/nicolasfpauly/Qennel), apply the selected file or files, restart and check that each one is loaded. Compatibility of the NFP preset and gesture builds with unmodified Hundekraft is unverified.

## Build

Use the matching SDK and Blackfin toolchain. The source in `src/` is an overlay. The script works on a temporary copy and writes the binaries to `dist/`.

```sh
export KENNEL=/path/to/ext/kennel
export TC=/path/to/blackfin-toolchain
export PYTHON=python3.14
./build.sh
shasum -a 256 -c SHA256SUMS
sh tests/run.sh  # macOS host tests
```

## Credits

Nicolas Franck Pauly · NFP. Based on Hundekraft and pcppcp’s op1r work. Independent project for the Teenage Engineering OP-1. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
