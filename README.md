# Hundekraft Mods

Plugins and shortcuts for the original OP-1.

HK 3.4 · experimental

[Guide](https://nicolasfpauly.github.io/Qennel/knl/) · [Qennel](https://github.com/nicolasfpauly/Qennel)

<img src="images/notes.png" alt="Scale settings" width="640">

## Controls

### Save and rename

Use these beta 27 versions together. This set comes from [inline-rename-beta27](https://github.com/nicolasfpauly/hundekraft-mods/tree/inline-rename-beta27). The local dist folder contains earlier versions.

| Plugin | Version | Shortcut |
| --- | --- | --- |
| [Browser](https://github.com/nicolasfpauly/hundekraft-mods/raw/f8b23564c784e08769c8dadc712d1ea5e0621144/dist/browser.knl) | 0.6.6 | Hold a sound key for 2 s to save or 3 s to rename |
| [FX Presets](https://github.com/nicolasfpauly/hundekraft-mods/raw/f8b23564c784e08769c8dadc712d1ea5e0621144/dist/fxpresets.knl) | 0.4.2 | Hold T3, T4 or Seq on the relevant page |
| [Gestures](https://github.com/nicolasfpauly/hundekraft-mods/raw/f8b23564c784e08769c8dadc712d1ea5e0621144/dist/gestures.knl) | 0.4.0 | Shift + green to edit or confirm, orange to cancel |
| [Library](https://github.com/nicolasfpauly/hundekraft-mods/raw/f8b23564c784e08769c8dadc712d1ea5e0621144/dist/library.knl) | 0.5.6 | Shift + Tape to browse, hold Shift + Lift to save a loop |

### Dictate FR

[dictate.knl 0.1.1](dist/dictate.knl?raw=true) · [library.knl 0.5.7](dist/dictate-fr/library.knl?raw=true) · [clipeditor.knl 0.3.9](dist/dictate-fr/clipeditor.knl?raw=true)

Use these three experimental builds together on stock HK 3.4 beta 27. In rename mode, hold **MIC** for one French word and release to recognise it. Personalise the 20 words in **Settings → Dictate → Learn**. [Controls, vocabulary and test results](src/plugins/dictate/README.md).

### Scale

[Scale v3](dist/scale.knl) · Settings → Notes. Choose a root, scale and mapping. The guide shows the modified Notes menu.

### Trigger Guard

[Trigger Guard 2.0.1](https://github.com/nicolasfpauly/hundekraft-mods/raw/f8b23564c784e08769c8dadc712d1ea5e0621144/dist/trigguard.knl) · HK 3.4 beta 27. Choose Custom in Settings → Keys → Protected Keys. Stop Tape and press Shift + blue in Settings to edit the map. Orange exits.

### Capture

[Capture 0.2.0](dist/capture.knl) · HK 3.4 beta 25. Open Capture in Qennel for stills, live preview and GIFs.

### Notifications

Use the centre popup for saves, sound edits and clip replacement. HK system messages such as plugin load failures stay at the bottom of the screen.

[Notifications 0.1.1](dist/notifications.knl?raw=true) · [Controls and native popup API](src/plugins/notifications/README.md) · [Shared header](src/shared/notifications.h) · [Animated guide](https://nicolasfpauly.github.io/Qennel/knl/#notifications)

Open Shift + Help, then press T4 until the demo appears. The demo is optional. It never writes a sound or a clip.

### Other plugins

[KeyVel](https://github.com/nicolasfpauly/keyvel.knl) · [Expression](https://github.com/nicolasfpauly/expression.knl) · [Clip Editor](https://github.com/nicolasfpauly/clipeditor.knl) · [Jackpot](https://github.com/nicolasfpauly/jackpot.knl) · [Devices](modules/devices)

## Install

Back up your sounds and Tape. Remove Naming before installing Browser. Disable legacy TapeEdit if it claims Shift + Tape. Review the queue in Qennel and restart once.

## Credits

Nicolas Franck Pauly · Hundekraft · pcppcp (op1r) · [Licence](LICENSE) · [Notice](NOTICE)
