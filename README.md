# Hundekraft Mods

OP-1 original · Hundekraft 3.4 beta 25 · NFP 4.9.0 · FX Presets 0.2.0 · test build

Four small changes to the way you save sounds, name presets and play the keyboard.

## Save and rename

Open an active effect and hold **T3**. At two seconds the OP-1 saves a new preset. Release to keep its name. Keep holding for another second to open the preset browser with the last character ready to edit.

| Hold | Saves |
| --- | --- |
| T3 | Current effect |
| T4 | Current LFO |
| SEQ | Endless or Finger pattern |

FX Presets checks the bank, type, name and row ID before handing the new preset to Naming. If the selection cannot be verified, the saved preset stays intact. Find it in the browser and press green to rename it manually.

The three-second handoff has passed host simulations with a temporary SQLite database. It still needs a hardware test. The separate **Shift + green** save shortcut follows the display setting for naming on save.

## Naming

In the browser, press **green** on a user preset. Turn blue to move the cursor and green to change the character. Press green to confirm or orange to cancel. White clears the edit buffer. Turning orange to the left removes the character before the cursor.

## Scale

Choose a root and a scale in **Settings → Notes**. Mapping determines what happens when you play outside the scale. Try Snap for a first pass, then Mute to leave space for notes outside the scale.

<br>

<img src="images/notes.png" alt="Settings with D minor selected and mapping set to Mute" width="640">

<br>

This design capture shows the intended Notes layout. The firmware controls the grouping and order of settings.

## Trigger Guard

If a worn key plays twice, start with Per Note and increase the time window only until the double triggers disappear. All also filters rapid presses on neighbouring keys. Hold Release helps with intermittent key releases.

The Trigger Guard binary is unchanged from the HK beta 25 reference. Naming and Scale match the NFP 4.9.0 build.

## Install

[fxpresets.knl](dist/fxpresets.knl) · [naming.knl](dist/naming.knl) · [scale.knl](dist/scale.knl) · [trigguard.knl](dist/trigguard.knl)

For the inline rename test on NFP 4.9.0, update **fxpresets.knl only** if NFP Naming is already loaded. Stock Naming does not provide the same green-button behaviour. The other files are individual modules, so install only what you need.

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
