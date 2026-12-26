# Jackpot 0.1.2

An experimental LFO for the original OP-1 running standard Hundekraft 3.4 beta 27. The module uses the MIDI LFO class, registers a JACKPOT row and stores its routing in the eight LFO words of the sound. It needs a free feature LFO slot. The core supports eight such types including bundled and bridged ones.

[Download the KNL](../../../dist/jackpot.knl) · [Animated host preview](../../../images/jackpot.gif)

| Play | Hold Shift |
| --- | --- |
| ![Play](../../../images/jackpot.png) | ![Shift](../../../images/jackpot-shift.png) |

## Changes in 0.1.2

The four reels use the original OP-1 glyphs at 90% of the previous height. Labels use up to four characters, including TLTX, TLTY, DCAY, SYNT, PTCH and STRP. The parameter and depth reels make room for longer values while Shift is held.

The selected bank now samples modulation on HK’s 64-sample clock. STRP, SEQ and outgoing CC can follow a moving source without a key press. KEY and VELO still need a note. Instrument, pitch, envelope and effect changes are applied when the corresponding audio pass runs. A silent instrument stays silent. Tape locate and BPM changes remain manual.

## Playing

Select JACKPOT from Shift + T4 in Synth or Drum. Turn blue for the source, green for the destination, white for its parameter and red for depth. The middle row is active. Turn red from −100 to +100 in steps of 10. Zero disables modulation. Negative depth reverses the offset.

- Push one encoder to draw a different value where a choice exists. Shift + push draws the whole route. Random draws exclude zero depth, external MIDI output, tape locate and tempo changes. A full roll skips disabled FX. A source still needs a signal, such as playing audio on the chosen track.
- A draw changes the sound immediately. The four reels then settle from left to right in about two seconds. Turning an encoder cancels the visual roll.
- Hold Shift to read ADSR stage names or the corresponding encoder colours for engine and FX controls. These two groups have no universal parameter names.
- For MIDI CC input, Shift + blue selects CC 0–119, initially 1. USB input uses all channels. For MIDI CC output, white chooses CC 0–119 on channel 1. Output is centred on 64 and limited to about 30 messages per second. No output is sent at zero depth.

## Sources

| Group | Values |
| --- | --- |
| Tape | TAPE POS, LOOP POS within an enabled loop, CLIP POS on the selected track |
| Timing | BPM over 40–220, BEAT, BAR (four counted beats, reset on transport changes) |
| Notes | KEY MAP and KEY VEL of the latest incoming note. Internal keys need a velocity provider such as KeyVel for dynamic velocity |
| Controls | ATTACK, DECAY, SUSTAIN and RELEASE read the current synth T2 settings. Engines with custom T2 pages can assign other meanings to those words |
| Machine | TILT X and TILT Y, CLOCK over the day, IDLE up to ten seconds |
| Audio | INPUT from the selected mic, line, radio or USB source when a read observer is available. SUB, BASS, MID, AIR and PEAK from the master listener before the master effect |
| Tracks | TRK 1 to TRK 4 and TAPE MIX use pre-fader sidechain data |
| External | MIDI CC |

## Destinations

SYNTH or DRUM follows the instrument mode. ENV and FX operate on that instrument. PITCH reaches up to one octave either side on pitched synth voices. VOLUME adjusts instrument bus gain from silence to twice unity, with saturation. STRIP offers HPF, LPF, FREQ, GAIN, Q, DRIVE and LEVEL when an insert is present. SEQ offers labels from the active compatible sequencer. A saved optional target is inactive if the provider is missing.

**Manual tape commands** are separate from continuous modulation. Select TAPE POS or BPM with green, set depth, then hold Shift and turn red one detent to apply one relative change. Each detent applies the current signed modulation, irrespective of turn direction. The maximum step is four seconds or 20 BPM. Locate suspends the loop. Tempo changes are saved with the tape. Recording blocks both commands. Avoid turning repeatedly unless multiple changes are intended.

Battery, master FX, a second LFO, tape speed, track faders and pan are excluded. No firmware or Strip modification is included.

## Build and checks

Use the stock source archive for beta 27, Kennel commit 57f5b3dd28d0346c791a0c3fd9d8888552cab9b8. Set KENNEL to its absolute ext/kennel path, TC to the Blackfin toolchain root and PYTHON to Python 3.14. Run from the repository root.

    sh build.sh jackpot
    sh tests/jackpot.sh
    sh tests/jackpot.sh preview

The last command uses ImageMagick to regenerate the two PNGs and the scripted GIF. The sanitised host checks use simulated firmware calls and the actual wheel, rendering, controller and modulation code. They cover 10,000 draws, 28 inputs, mode restrictions, depth, transport guards, MIDI throttling, parameter routing and three panel layouts. Hardware loading, audio timing, coexistence with other consumers of HK's shared master listener, and preset save/reload still need an OP-1 test. Back up sounds before testing.

Firmware bindings follow the SDK examples Heaven's Gates, Quad, Pinboard and the core mixer. See LICENSE and NOTICE at the repository root. The bitmap atlas uses the stock OP-1 R246 opfont.svg outlines.
