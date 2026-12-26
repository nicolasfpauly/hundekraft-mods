# Clip Editor

OP-1 original · Hundekraft 3.4 beta 27 · 0.1.8

Open a clip under the tape head with **Lift + scissors**. With a compatible [Library](https://github.com/nicolasfpauly/library) installed, you can also press the scissors on a file. Press PLAY to listen and STOP to stop.

<br>

<img src="https://raw.githubusercontent.com/nicolasfpauly/clipeditor/778db7dd1736162f5665904629671fc87183058c/images/edit.png" alt="Clip Editor with a blue playhead and blue and orange trim handles" width="640">

<br>

## Shape the selection

Turn green to slide the selection, white to change speed and orange to adjust level. Hold Shift to work on the edges. The two inner encoders set the fades.

<br>

<img src="https://raw.githubusercontent.com/nicolasfpauly/clipeditor/778db7dd1736162f5665904629671fc87183058c/images/shift.png" alt="Shift view with fade curves drawn over the waveform" width="640">

<br>

| With Shift | Control |
| --- | --- |
| Blue | Start |
| Green | Fade in |
| White | Fade out |
| Orange | End |

Press **Shift + green** to save a clip. Edit the name on the waveform with blue and green, press **green** to advance and **Shift + green** to confirm or orange to cancel. Sampler naming uses the same controls. Clip Editor reads the live Gestures profile when opening the editor and falls back to the bundled layout when unavailable. The scissors return you to the browser when you started in Library. Tape + scissors still opens the original TapeEdit tools.

Both previews use the same example clip in the host renderer.

## Install one build

**Standard Hundekraft 3.4 beta 27** · [Download clipeditor.knl](../../dist/clipeditor.knl)

Use this build for standalone editing from Tape. It needs no NFP firmware, FX Presets or Library. The browser is optional and connects through the HK plugin link API when a compatible Library is present. Check the firmware requirements of Library separately.

**NFP 4.9.0 only** · [Download the NFP build](../../dist/nfp/clipeditor.knl)

The published NFP variant remains at 0.1.6 and may still use the grid. It retains the NFP bank busy check and registers the editor with the NFP disk coordinator when Library is absent. Use it on NFP to keep those safeguards.

Both files have the same plugin ID. Install only the one matching your firmware. Back up your existing plugin and disable the original TapeEdit module if active, since it shares the shortcuts. Apply the file in [Qennel](https://github.com/nicolasfpauly/Qennel), restart and check the plugin loaded. Stop Tape over a clip and press **Lift + scissors**.

These experimental builds have been checked against the SDK export tables and tested in a host simulator. Hardware testing is pending.

## Build

Point KENNEL at the matching firmware source tree and TC at the Blackfin toolchain. The standard SDK used here is Hundekraft 3.4 beta 27. The build uses a temporary SDK copy and checks the plugin imports before installing the output.

```sh
export KENNEL=/path/to/standard/ext/kennel
export TC=/path/to/blackfin-toolchain
export PYTHON=python3.14
./build.sh
grep '  dist/clipeditor.knl$' SHA256SUMS | shasum -a 256 -c -
```

For the optional variant, use the NFP 4.9.0 SDK and run `./build.sh nfp`. The standard SDK alone cannot build this variant. Run `shasum -a 256 -c SHA256SUMS` to verify both distributed files.

## Credits

Nicolas Franck Pauly · NFP. Based on Hundekraft and pcppcp’s op1r work. Independent project for the Teenage Engineering OP-1. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

Imported from [clipeditor at 778db7d](https://github.com/nicolasfpauly/clipeditor/tree/778db7dd1736162f5665904629671fc87183058c).
