# Hundekraft Mods

## Beta 35 review

Original OP-1 · HK 3.4 beta 35 · Blackfin GCC 7.3.0. Local SDK checks only. Hardware testing pending.

[All 26 builds and RAM measurements](beta35.md)



Plugins and shortcuts for the original OP-1.

HK 3.4 · experimental

[Guide](https://nicolasfpauly.github.io/Qennel/knl/) · [Source index for HK developers](SOURCES.md) · [Qennel](https://github.com/nicolasfpauly/Qennel)

<img src="images/notes.png" alt="Scale settings" width="640">

## Controls

### Tape · HK 3.4

[Beta 34 test builds and checks](beta34.md). These three replacements have not been tested on hardware.

| Plugin | Controls | Setup |
| --- | --- | --- |
| [Cue 0.1.6](dist/cue.knl?raw=true) · [Guide](https://nicolasfpauly.github.io/Qennel/knl/#cue) | Hold Tape and a sound key to assign a number. Tap the key to jump or double-tap to loop the section. Hold Tape alone for the overview. | [Markers on, Scenes off](modules/cue/) |
| [Count-in 0.1.3](dist/countin.knl?raw=true) · [Guide](https://nicolasfpauly.github.io/Qennel/knl/#countin) | Set Armed Rec to COUNT IN. Press Shift + REC, release, then Play. Mic + REC waits for sound. | [Keep the factory copy in place](modules/countin/) |

### Save and rename

Use these four notification updates together on standard HK 3.4 beta 32. Gestures is optional. The source, tests and downloads for this set are on the default branch.

| Plugin | Version | Shortcut |
| --- | --- | --- |
| [Browser](dist/browser.knl?raw=true) | 0.6.11 | Hold a sound key for 2 s to save or 3 s to rename |
| [FX Presets](dist/fxpresets.knl?raw=true) | 0.4.7 | Hold T3, T4 or Seq on the relevant page |
| [Gestures](dist/gestures.knl?raw=true) | 0.4.0 | Shift + green to edit or confirm, orange to cancel |
| [Library](dist/library.knl?raw=true) | 0.7.3 | Shift + Tape to browse, hold Lift to save a clip or Shift + Lift to save a loop · [Finder sync](modules/library/#finder-sync) |
| [Clip Editor](dist/clipeditor.knl?raw=true) | 0.3.30 | Hold Lift to save the edited clip to Library |

### Dictate FR

[dictate.knl 0.1.1](dist/dictate.knl?raw=true) · [library.knl 0.5.7](dist/dictate-fr/library.knl?raw=true) · [clipeditor.knl 0.3.9](dist/dictate-fr/clipeditor.knl?raw=true)

Use these three experimental builds together on stock HK 3.4 beta 27. In rename mode, hold **MIC** for one French word and release to recognise it. Personalise the 20 words in **Settings → Dictate → Learn**. [Controls, vocabulary and test results](src/plugins/dictate/README.md).

### Scale

[Scale 3.1.0](dist/scale.knl?raw=true) · Settings → Notes. Choose a root, scale and mapping. Optional settings-only layout. Leave the factory Scale installed if you prefer the keyboard display.

### Trigger Guard

[Trigger Guard 2.1.0](dist/trigguard.knl?raw=true) · HK 3.4 beta 35. Knob Guard covers all four pushes independently at 15 ms by default. Switch it off to use custom button timings for the encoders. Choose Custom in Settings → Keys → Protected Keys. Stop Tape and press Shift + blue in Settings to edit the map. Orange exits.

### Capture

[Capture 0.2.1](dist/capture.knl?raw=true) · HK 3.4 beta 35. Open Capture in Qennel for stills, live preview and GIFs.

### Notifications

![Four OP-1 notifications with the FX, LFO, sequencer and Library symbols](images/notifications.gif)

The word comes first, followed by the context symbol and a countdown or tick. The shared renderer runs on standard HK 3.4 beta 32.

[Integration and controls](src/plugins/notifications/README.md) · [Renderer](src/shared/notifications.h) · [Visual demo 0.2.1](dist/notifications.knl?raw=true)

Open Shift + Help and press T4 until the demo appears. The demo never writes a sound or a clip.

### Other plugins

[KeyVel](https://github.com/nicolasfpauly/keyvel.knl) · [Expression](https://github.com/nicolasfpauly/expression.knl) · [Clip Editor](https://github.com/nicolasfpauly/clipeditor.knl) · [Jackpot](https://github.com/nicolasfpauly/jackpot.knl) · [Devices](modules/devices)

## Install

Back up your sounds and Tape. Remove Naming before installing Browser. Disable legacy TapeEdit if it claims Shift + Tape. Review the queue in Qennel and restart once.

## Credits

Nicolas Franck Pauly · Hundekraft · pcppcp (op1r) · [Licence](LICENSE) · [Notice](NOTICE)
