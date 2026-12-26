# Hundekraft Mods

OP-1 original · standard Hundekraft 3.4 · experimental

## Jackpot 0.1.2

[Download jackpot.knl](dist/jackpot.knl) · [Controls, supported routes and build instructions](src/plugins/jackpot/README.md)

A four-reel modulation LFO for standard Hundekraft 3.4 beta 27. Select JACKPOT with Shift + T4. Push an encoder to roll one reel, or hold Shift and push one to roll all four.

![Jackpot host preview at 320 × 160](images/jackpot.gif)

## Save and rename

Browser 0.6.0 replaces Naming 0.5.0. Remove naming.knl before installing browser.knl in Qennel. Both claim the same save and browser actions. Keep Gestures for the shared editing layout. Back up the previous plugins first and restart once. No firmware patch or profile selection is required.

| File | Version | Role |
| --- | --- | --- |
| [gestures.knl](dist/gestures.knl) | 0.3.0 | One encoder layout |
| [browser.knl](dist/browser.knl) | 0.6.0 | Synth preview, sound saves and preset editing |
| [fxpresets.knl](dist/fxpresets.knl) | 0.4.0 | FX, LFO, Endless and Finger presets |
| [library.knl](dist/library.knl) | 0.5.0 | Clips, loops and recordings with [USB DISK exchange](modules/library#usb-disk-exchange-in-050) |

**Settings → Browser → Synth Preview** defaults to NO. Select YES to audition the synth preset after turning green. Browser waits 120 ms after selection and checks the active slot for a matching sound for up to one second from the turn. It plays C4 for 450 ms with MIDI send disabled. A new selection, playing a key or leaving the browser cancels the preview. This uses the current synth voice and its processing. Drums keep their usual behaviour.

Hold a sound key (1–8) in synth or drum mode, T3 on an effect, T4 on an LFO or SEQ on Endless or Finger. With Tape stopped, hold Tape over a clip or Shift + Lift with IN and OUT set for a loop.

| Time held | Behaviour |
| --- | --- |
| Under 300 ms | Normal tap. A short Shift + Lift can cut audio. |
| 300–999 ms | Save countdown. Release silently cancels. |
| 1,000–1,999 ms | Release shows CANCELLED. |
| 2,000 ms | Request a new save. The tick follows success. |
| 3,000 ms | Open the saved entry for editing once ready. |

**Rename** with green. Turn blue to move and green to change a letter. Press green to advance, white to backspace, Shift + white to clear, Shift + green to confirm, or orange to cancel editing. Cancelling the edit leaves the saved item intact. Hold orange on an editable row to delete. Shift + green on a clip or recording outside edit mode still duplicates it.

**Hardware testing pending.** The stock sound-key path also requires HK's native save event after its free-space and bank checks. If it arrives late, keep holding until confirmation. The sound browser must select the verified folder and name before editing begins. If selection fails, rename the saved sound manually. Do not hold the synth or drum mode key with a sound key unless you intend to overwrite the source. Large audio writes can take longer than three seconds.

Browser and Library were built with the standard beta 27 SDK. Gestures and FX Presets retain their beta 25 builds. Test on disposable material first. Run `python3 tests/stock.py` with KENNEL set to check plugin format, exports and relocation.

## Standalone modules

Original OP-1 · standard Hundekraft 3.4. Pick individual files. No firmware patch required for these five builds.

| Module | Version | Download |
| --- | --- | --- |
| [Keyvel](modules/keyvel) | v14 · HK 3.4 beta 27 | [keyvel.knl](dist/keyvel.knl) |
| [Expression](modules/expression) | v6 | [expression.knl](dist/expression.knl) |
| [Library](modules/library) | 0.5.0 | [library.knl](dist/library.knl) |
| [Clip Editor](modules/clipeditor) | 0.1.6 | [clipeditor.knl](dist/clipeditor.knl) |
| [Devices](modules/devices) | 0.1.0 experimental | [devices.knl](dist/devices.knl) |

For NFP 4.9.0 only, use the [alternate Clip Editor](dist/nfp/clipeditor.knl). Install only one variant. The independent [Transfer project](https://github.com/nicolasfpauly/transfer.knl) still requires its firmware patch. Synths stay in their own repositories.

Run `sh build.sh keyvel`, `expression`, `library`, `clipeditor`, `clipeditor-nfp` or `devices` with the SDK and toolchain below. Each module uses an isolated SDK copy to prevent its private headers from overriding another build. Verify published files with `shasum -a 256 -c SHA256SUMS` before rebuilding.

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

Use the four downloads above for shared controls. [Scale](dist/scale.knl) and [Trigger Guard](dist/trigguard.knl) are optional. Disable legacy TapeEdit before using Library if both claim Shift + Tape.

## Build

Use the matching SDK and Blackfin toolchain. The source in `src/` is an overlay. The script works on a temporary copy and writes the binaries to `dist/`.

```sh
export KENNEL=/path/to/ext/kennel
export TC=/path/to/blackfin-toolchain
export PYTHON=python3.14
for plugin in gestures browser fxpresets library; do sh build.sh "$plugin"; done
python3 tests/stock.py
shasum -a 256 -c SHA256SUMS
sh tests/run.sh  # macOS host tests
```

## Credits

Nicolas Franck Pauly · NFP. Based on Hundekraft and pcppcp’s op1r work. Independent project for the Teenage Engineering OP-1. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
