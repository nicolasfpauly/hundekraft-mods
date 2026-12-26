# Library

OP-1 original · Hundekraft 3.4 beta 27 · standard · 0.5.6 · experimental

Browse clips, recordings and samples without leaving Tape. Press **Shift + Tape** with the transport stopped. Turn blue to choose a source, then turn green to browse the files.

<br>

<img src="https://raw.githubusercontent.com/nicolasfpauly/library/4804f53cbf8624bc7e00cdf709b951a11e987a0f/images/preview.png" alt="Library showing six clips with durations and Bass LP selected" width="640">

<br>

## Loops

<img src="../../images/library-loop-solo.png" alt="Library loop preview with T2 bright and tracks 1, 3 and 4 dimmed" width="640">

*Design preview · Hold T2 to hear track 2 alone. Release it to restore the track selection for Lift.*

1. Stop Tape and set IN and OUT. Hold **Shift + Lift** for two seconds to save. Hold for three seconds to edit the saved loop after writing. Wait for the tick. A tap under 300 ms invokes the original Shift + Lift operation on release, which can cut audio from Tape.
2. Open **Shift + Tape**, turn blue one step to **Loop** and turn green to browse. **Play** restarts the preview and **Stop** silences it. The four lanes repeat together.
3. Tap **T1–T4** to toggle tracks. Hold a key for 300 ms during playback to solo that track until release. The selected loop shows four square track keys. Muted tracks use the same dimmed squares as the other tracks during solo. Only the held track stays bright during solo. Release to see the Lift selection again. Duration or size for the selected loop appears below the list. Press **Lift** to arm the selection and return to Tape.
4. Locate an empty destination and press **Drop** with Tape stopped. The selected lanes return to their original track numbers. **Stop** on Tape cancels a pending selection. A successful Drop consumes it.

Loops uses its own file-backed selection because the stock clipboard accepts a single track or all four. The normal clipboard is separate. A subsequent native Drop can paste its previous contents. With Gestures 0.4.0, press **Shift + green** to rename, **green** to advance and **Shift + green** to confirm or **orange** to cancel. Hold orange for two seconds to delete it.

The internal folder `/yaffs2/user/loops` holds up to 64 numbered `.loop` files, subject to free space. Each stores four 44.1 kHz mono 16-bit lanes, silence, relative clip boundaries, BPM and a CRC. Files use about 353 kB per second plus a header. The preview plays at the original speed. Drop leaves the destination tempo and loop points unchanged. No time stretching.

A capture is refused if a boundary would create a clip shorter than the firmware minimum. Drop checks the checksum, clip capacity, end of tape and destination audio before writing. A selected lane with no clips is skipped. Existing clips and nonzero audio block a paste on the target lanes. Recovery after an I/O error is best effort. Keep a backup and test on a spare tape before using this on a project.

## From a sound to an edit

Press green to enter a folder. Outside editing, press Shift + white to duplicate a clip or recording. Press the scissors to open the selected file in [Clip Editor](https://github.com/nicolasfpauly/clipeditor). Press the scissors again to return to your selection.

Press blue to cycle names only → duration → file size → names only. This never changes playback.

With Browser 0.6.6, **Settings → Browser → Library Audition** controls automatic playback independently of Synth Audition. The default is YES. NO makes scrolling silent. Play and Stop still work. Browser 0.6.3 and 0.6.4 use their shared Audition choice. Without Browser, Library keeps automatic playback.

<br>

<img src="https://raw.githubusercontent.com/nicolasfpauly/library/4804f53cbf8624bc7e00cdf709b951a11e987a0f/images/size.png" alt="The same clip list showing file sizes" width="640">

<br>

## Record directly

Select **Recording → + New**. Choose the source with Shift + Mic. Use Mic to switch the input on or off, then press REC and STOP. With Clip Editor installed, the new take opens for editing.

To copy an existing clip from Tape, stop the head over the clip and hold Tape for two seconds. Hold for three seconds to edit the new entry.

The screenshots above show the earlier 0.2.0 layout with example files with OG UI Rounded V5 on a 320 × 160 grid.

## USB DISK exchange in 0.5.0

On standard HK 3.4 beta 27, enter COM → DISK and wait for the OP-1 volume to appear. Library uses one official plugin disk slot. It does not require the NFP patch or an external USB drive.

| Folder | Export | Import |
| --- | --- | --- |
| `/library/clips` | Mono 44.1 kHz 16-bit WAV | WAV or AIFF, up to 90 seconds |
| `/library/loops` | Native four-track `.loop` with clip boundaries, tempo and checksum | Native Library `.loop` files only |
| `/library/recordings` | Mono 44.1 kHz 16-bit WAV | WAV or AIFF, up to 90 seconds |

Put files directly in these folders. Use simple ASCII names with letters, digits, spaces, underscores and hyphens. Keep stems to 14 characters for clips and loops or 43 for recordings. USB imports accept integer PCM mono or stereo, 16/24/32 bit, 8–96 kHz. Library converts it to mono 44.1 kHz. Clips and loops have 64 slots each.

Eject the volume before leaving DISK. HK reads new files on exit or at the next boot. An existing name, ignoring case, is skipped. Renaming an export on the Mac can add a copy. Removing an export does not delete the internal original. To replace audio, import a new name and check it before deleting the old version on the instrument.

The disk is temporary and shares space with the tape. Keep originals on the computer. Allow time for large loops before the volume appears. If Library reports `library incomplete`, check space, names and file formats, then verify the files on the OP-1 before retrying. `disk slots full` means no HK callback slot was available. Boot-time errors may not be visible until the UI starts.

Tested with the SDK FAT implementation on simulated volumes and flash storage. Physical OP-1 testing is pending.

## Changes in 0.4.2

Clip and loop names always use the selected row, including without Gestures. Holding for three seconds requests inline editing once the write completes.

## Changes in 0.4.1

With audition enabled, green waits 60 ms for scrolling to settle before starting file playback. Play still works immediately. Turning against a list boundary leaves a playing or paused preview alone. The display checks six visible rows for changes. The numbered indicators below the source list are gone. T1–T4 still select tracks.

## Install

[library.knl](../../dist/library.knl)

Install library.knl and gestures.knl 0.4.0 with Qennel and restart. Keep a backup. Disable legacy TapeEdit if it owns Shift + Tape. Keep your normal FX Presets setup. Library needs neither FX Presets nor NFP. Scissors requires a compatible Clip Editor using clipeditor.ui v1. Existing private clips, settings and recordings use the same paths.

The standalone build passed host simulations with mocked device services and a beta 27 import and relocation check. Hardware verification is outstanding.

## Build

Use the matching SDK and Blackfin toolchain. The source in `src/` is an overlay. The script works on a temporary copy and writes library.knl to `dist/`.

```sh
export KENNEL=/path/to/ext/kennel
export TC=/path/to/blackfin-toolchain
export PYTHON=python3.14
./build.sh
shasum -a 256 -c SHA256SUMS
sh tests/run.sh
```

## Credits

Nicolas Franck Pauly · NFP. Based on Hundekraft and pcppcp’s op1r work. Independent project for the Teenage Engineering OP-1. See [LICENSE](LICENSE) and [NOTICE](NOTICE).

Imported from [library at 4804f53](https://github.com/nicolasfpauly/library/tree/4804f53cbf8624bc7e00cdf709b951a11e987a0f).
