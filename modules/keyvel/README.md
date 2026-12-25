# Keyvel

OP-1 original · Hundekraft 3.4 beta 25 (standard) · v10

## One velocity layout for Synth and Drum

Tap **Shift + Synth** or **Shift + Drum**. The velocity page opens on release. Both pages use the same four controls, the same calibration and fixed sensitivity **8**. Each slot remembers its own choices.

| Encoder | Synth | Drum |
| --- | --- | --- |
| Blue · Curve | OFF / SOFT / HARD | OFF / SOFT / HARD |
| Green · Minimum | Lower limit | Lower limit |
| White · Maximum | Upper limit | Upper limit |
| Orange · Target | AMP / engine / FX | AMP / FX |

**Curve** is the only touch response control. OFF passes through the incoming velocity. SOFT lifts medium hits and HARD keeps them quieter. With limits of 1–127, a half-strength input gives 80 on SOFT and 48 on HARD. The fixed sensitivity sets how much force reaches full scale.

<br>

<img src="https://raw.githubusercontent.com/nicolasfpauly/keyvel/51a3d325b1c2a0dd05ebfa9b777e3a8e1d76ea2d/images/soft.png" alt="Soft velocity curve with a range from 12 to 112 routed to amplitude" width="640">

<br>

## Send velocity to a parameter

Press orange to move between amplitude, synth and effect. Turn orange to choose a destination. The blue icon identifies the engine and the dot matches the encoder that controls the selected parameter.

<br>

<img src="https://raw.githubusercontent.com/nicolasfpauly/keyvel/51a3d325b1c2a0dd05ebfa9b777e3a8e1d76ea2d/images/hard.png" alt="Hard velocity curve targeting the green parameter on an effect" width="640">

<br>

Try an active effect with a clearly audible parameter. Play softly and then harder. The temporary parameter change is released when you let go of the last held key. Some engines and linked parameters cannot be targeted.

## Drum velocity

Tap **Shift + Drum** and release. Blue chooses OFF, SOFT or HARD. Green and white set the minimum and maximum. Turn orange to select **AMP** or one of the four active drum FX parameters. Press orange to switch between AMP and the first FX target. FX modulation lasts until the last held key is released. It leaves amplitude at the incoming velocity.

<img src="https://raw.githubusercontent.com/nicolasfpauly/keyvel/51a3d325b1c2a0dd05ebfa9b777e3a8e1d76ea2d/images/drum.png" alt="Drum velocity set to Soft, minimum 12, maximum 112 and target AMP" width="640">

**Upgrading from v8** · Choke has moved to [Expression v6](https://github.com/nicolasfpauly/expression). Replace Keyvel first, then install Expression and restart. Existing v8 groups are read from their original settings. Do not run Keyvel v8 with Expression v6 because both would handle choke.

Host previews use example settings and OG UI Rounded V5 on a 320 × 160 grid.

## Install

[keyvel.knl](../../dist/keyvel.knl)

Replace any existing keyvel.knl with v10. Keep Scale installed. In Synth, T1–T4 return to the standard Keyboard Area tabs. Keyvel no longer claims the Scale tab. Expression is optional.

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

## Host tests

```sh
cc -Isrc tests/route.c -o /tmp/keyvel-route && /tmp/keyvel-route
cc -Isrc -I"$KENNEL/synth_sdk/plugins/keyvel" tests/velocity.c -o /tmp/keyvel-velocity && /tmp/keyvel-velocity
python3 tests/standard.py
```

## Credits

Nicolas Franck Pauly · NFP. Based on Hundekraft and pcppcp’s op1r work. Independent project for the Teenage Engineering OP-1. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

Imported from [keyvel at 51a3d32](https://github.com/nicolasfpauly/keyvel/tree/51a3d325b1c2a0dd05ebfa9b777e3a8e1d76ea2d).
