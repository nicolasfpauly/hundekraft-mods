# Expression

OP-1 original · Hundekraft 3.4 beta 25 (standard) · v6

## Drum choke groups

On a classic sampled kit, open **T2** and hold **Shift**. Release Shift to return to the regular page.

<img src="https://raw.githubusercontent.com/nicolasfpauly/expression/f285638e6629e8a8a3ac6d6ae5f382f9ed8c4fe9/images/drum.png" alt="A 24-pad keyboard with F3 selected. Free pads have grey outlines. Filled pads belong to one of four choke groups." width="640">

| Encoder | Turn | Press |
| --- | --- | --- |
| Blue | Move the selection through the 24 pads without playing them | Unassign this pad or restore its last group for this session. A new pad starts in blue. |
| Green | Choose OFF, blue, green, white or orange | Bypass or resume the selected group. Bypassed pads dim. |

Playing a pad also selects it. The outer rectangle only indicates selection. An empty grey outline means no assignment. White and orange encoders are reserved while the overlay is open.

Try assigning open and closed hi-hats to the same colour. Either hit fades the other pad over approximately 50 ms. Repeated hits of the same pad do not choke one another. When several pads in one group trigger in the same audio block, the highest voice index wins.

Assignments and group bypass are stored per drum slot. Changing kits in that slot keeps the settings. No conversion, Drum+ or Sampler+ required. DBox and synthesised drums are excluded. Mode stays on the original drum page. Version 6 ignores the old mono and time settings without erasing them.

**Upgrading** · If you use Keyvel v8, upgrade to [Keyvel v10](https://github.com/nicolasfpauly/keyvel) to avoid running two choke handlers. Existing group assignments are reused. Expression also works on its own.

The drum screenshot comes from the same RGB565 drawing routine as the plugin with example assignments. Gestures and audio timing still need verification on hardware.

## Synth expression

Hold **Shift on T2** to choose what the arrow keys do. On a compatible synth, set Arrows to Pitch for bends without holding Shift. Shift + arrows then changes octave.

<br>

<img src="https://raw.githubusercontent.com/nicolasfpauly/expression/f285638e6629e8a8a3ac6d6ae5f382f9ed8c4fe9/images/pitch.png" alt="Polyphonic mode with arrows set to pitch and a twelve-semitone range" width="640">

<br>

## Keep your octave keys

Turn white back to Octave for the usual arrow behaviour. Hold Shift while playing to bend instead. The arrow assignment also works after leaving the T2 screen.

<br>

<img src="https://raw.githubusercontent.com/nicolasfpauly/expression/f285638e6629e8a8a3ac6d6ae5f382f9ed8c4fe9/images/octave.png" alt="Mono play mode with portamento and the arrows set to octave" width="640">

<br>

While holding Shift on T2, turn orange to set the bend range from 1 to 24 semitones. Press the white encoder with Shift held to reset the range to 12.

Synth previews use example settings and OG UI Rounded V5 on a 320 × 160 grid.

## Install

[expression.knl](../../dist/expression.knl)

For synth controls use the standard T2 envelope page. Custom T2 pages may handle these controls themselves.

These are experimental builds for the original OP-1. Keep a copy of your previous plugin before replacing it. In [Qennel](https://github.com/nicolasfpauly/Qennel), apply the selected file or files, restart and check that each one is loaded.

Built with the standard Hundekraft 3.4 beta 25 SDK (release `8aeda7d67585af3d`). No NFP firmware required. Host checks passed for loading, relocation and validation against the standard core. Audio and gestures still need testing on an OP-1. Other betas are unverified.

## Build

Use the matching SDK and Blackfin toolchain. The source in `src/` is an overlay. The script works on a temporary copy and writes the binaries to `dist/`.

```sh
export KENNEL=/path/to/ext/kennel
export TC=/path/to/blackfin-toolchain
export PYTHON=python3.14
./build.sh
shasum -a 256 -c SHA256SUMS
```

## Host test

`cc -Isrc tests/choke.c -o /tmp/expression-test && /tmp/expression-test`

Recreate the drum preview with ImageMagick and a C compiler. Optional preview arguments are panel width (320, 376 or 400), zero-based pad index and bypass mask (bits 1–4).

```sh
cc -Isrc tests/preview.c -o /tmp/expression-preview
/tmp/expression-preview 320 0 | magick ppm:- -strip images/drum.png
```

## Credits

Nicolas Franck Pauly · NFP. Based on Hundekraft and pcppcp’s op1r work. Independent project for the Teenage Engineering OP-1. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

Imported from [expression at f285638](https://github.com/nicolasfpauly/expression/tree/f285638e6629e8a8a3ac6d6ae5f382f9ed8c4fe9).
