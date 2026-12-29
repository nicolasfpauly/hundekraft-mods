# KeyVel

Shape velocity on Synth and Drum.

v17 · HK 3.4 beta 30 · OP-1 original

[Download keyvel.knl](../../dist/keyvel.knl?raw=true) · [Guide](https://nicolasfpauly.github.io/Qennel/knl/#keyvel)

<img src="https://github.com/nicolasfpauly/keyvel.knl/raw/main/images/soft.png" alt="Soft velocity curve" width="640">

## Controls

Press **Shift + Synth** or **Shift + Drum**. Each slot remembers its settings. Both screens work with the HK Keyboard Area disabled.

Switch between the eight synth and eight drum slots to recall their individual settings. Loading another preset resets just that slot to off, 0–127, amplitude. Returning to the previous preset does not restore its old velocity. Editing a sound, saving a snapshot or renaming it in Browser should keep the current settings.

KeyVel compares the source reported by HK while running. Two sounds with indistinguishable sources (including two unnamed engines) may look identical. Save and rename detection is inferred from HK events. Slot behaviour has been tested in simulation and awaits hardware confirmation.

| Encoder | Action |
| --- | --- |
| Blue | Off, Soft or Hard |
| Green | Minimum |
| White | Maximum |
| Orange | Click for amplitude, engine or FX. Turn to choose a parameter. |

Drum offers amplitude and FX. T1–T4 opens the corresponding instrument page. [Drum screen](https://github.com/nicolasfpauly/keyvel.knl/raw/main/images/drum.png)

## Install

Replace the previous KeyVel plugin in Qennel and restart. Expression is optional.

## Credits

Nicolas Franck Pauly · Hundekraft · [Licence](../../LICENSE) · [Notice](../../NOTICE)
