# Clip Editor · legacy NFP build

[Current version](https://github.com/nicolasfpauly/clipeditor.knl) · Earlier version below

OP-1 original · Hundekraft 3.4 beta 25 · 0.1.6

Open a clip under the tape head with **Lift + scissors**. With a compatible [Library](https://github.com/nicolasfpauly/library.knl) installed, you can also press the scissors on a file. Press PLAY to listen and STOP to stop.

<img src="https://raw.githubusercontent.com/nicolasfpauly/clipeditor.knl/778db7dd1736162f5665904629671fc87183058c/images/edit.png" alt="Clip Editor with a blue playhead and blue and orange trim handles" width="640">

## Shape the selection

Turn green to slide the selection, white to change speed and orange to adjust level. Hold Shift to work on the edges. The two inner encoders set the fades.

| With Shift | Control |
| --- | --- |
| Blue | Start |
| Green | Fade in |
| White | Fade out |
| Orange | End |

Press **Shift + green** to save a clip. The scissors return you to the browser when you started in Library. Tape + scissors still opens the original TapeEdit tools.

Both previews use the same example clip in the host renderer.

## Install

**Standard Hundekraft 3.4 beta 25** · [Download clipeditor.knl](../../dist/clipeditor.knl)

Edit directly from Tape. Library is optional.

Back up your existing plugin and disable the original TapeEdit module if active, since it shares the shortcuts. Apply the file in [Qennel](https://github.com/nicolasfpauly/Qennel), restart and check the plugin loaded. Stop Tape over a clip and press **Lift + scissors**.

Host tested only. Hardware testing pending.

## Credits

Nicolas Franck Pauly. Based on Hundekraft and pcppcp’s op1r work. Independent project for the Teenage Engineering OP-1. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

Imported from [clipeditor at 778db7d](https://github.com/nicolasfpauly/clipeditor.knl/tree/778db7dd1736162f5665904629671fc87183058c).
