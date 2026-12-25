# Hundekraft Mods

OP-1 original · Hundekraft 3.4 beta 25 · NFP 4.9.0 · FX Presets 0.2.0 · test build

Optional changes to the way you save sounds, name presets and play the keyboard.

## Save and rename

Open an active effect and hold **T3**. At two seconds the OP-1 saves a new preset. Release to keep its name. Keep holding for another second to open the preset browser with the last character ready to edit.

| Hold | Saves |
| --- | --- |
| T3 | Current effect |
| T4 | Current LFO |
| SEQ | Endless or Finger pattern |

FX Presets checks the bank, type, name and row ID before handing the new preset to Naming. If the selection cannot be verified, the saved preset stays intact. Find it in the browser and press green to rename it manually.

The three-second handoff has passed host simulations with a temporary SQLite database. It still needs a hardware test. The separate **Shift + green** save shortcut follows the display setting for naming on save.

## Rename gestures · optional

Install [gestures.knl](dist/gestures.knl) 0.1.0 and [naming.knl](dist/naming.knl) 0.3.0 together. Restart once and check that both are loaded. Try a copy of a user preset first. This profile covers the inline preset browser handled by Naming. Clip and recording browsers still use their own controls.

| In the preset browser | Action |
| --- | --- |
| Green or Shift + green | Start on the last character of a user preset |
| Turn blue while editing | Move the cursor |
| Turn green | Change the character |
| Press green | Advance one character |
| Shift + green while editing | Confirm |
| Turn orange left | Remove one character from the end per step |
| Press white / Shift + white | Backspace / clear |
| Press orange | Cancel |

Moving past the end duplicates the last character, up to 12 characters. Try BAS → green → BASS → Shift + green. Turning orange left trims the end even when the cursor is elsewhere.

To customise the mapping, edit [gestures.h](src/plugins/gestures/gestures.h) and rebuild only the provider with `./build.sh gestures` using the environment below. Naming looks up `gestures.rename` at runtime. Disable Gestures and restart to restore the previous behaviour, including plain green to confirm. The browser input tests run on the host, with hardware testing pending.

## Scale

Choose a root and a scale in **Settings → Notes**. Mapping determines what happens when you play outside the scale. Try Snap for a first pass, then Mute to leave space for notes outside the scale.

<br>

<img src="images/notes.png" alt="Settings with D minor selected and mapping set to Mute" width="640">

<br>

This design capture shows the intended Notes layout. The firmware controls the grouping and order of settings.

## Trigger Guard

If a worn key plays twice, start with Per Note and increase the time window only until the double triggers disappear. All also filters rapid presses on neighbouring keys. Hold Release helps with intermittent key releases.

The Trigger Guard binary is unchanged from the HK beta 25 reference. Scale matches the NFP 4.9.0 build.

## Install

[fxpresets.knl](dist/fxpresets.knl) · [naming.knl](dist/naming.knl) · [scale.knl](dist/scale.knl) · [trigguard.knl](dist/trigguard.knl)

FX Presets 0.2.0 is unchanged. It handles the timed save shortcut separately. Stock Naming does not provide the same green-button behaviour. The other files are individual modules, so install only what you need.

These are experimental builds for the original OP-1. Keep a copy of your previous plugin before replacing it. In [Qennel](https://github.com/nicolasfpauly/Qennel), apply the selected file or files, restart and check that each one is loaded. Compatibility with unmodified Hundekraft is unverified.

## Build

Use the matching SDK and Blackfin toolchain. The source in `src/` is an overlay. The script works on a temporary copy and writes the binaries to `dist/`.

```sh
export KENNEL=/path/to/ext/kennel
export TC=/path/to/blackfin-toolchain
export PYTHON=python3.14
./build.sh
shasum -a 256 -c SHA256SUMS
```

## Credits

Nicolas Franck Pauly · NFP. Based on Hundekraft and pcppcp’s op1r work. Independent project for the Teenage Engineering OP-1. See [LICENSE](LICENSE) and [NOTICE](NOTICE).
