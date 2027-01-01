# Countin 0.1.3 for OP-1 original, Hundekraft 3.4 beta 34

[Download countin.knl](../../dist/countin.knl?raw=true) · [Guide](https://nicolasfpauly.github.io/Qennel/knl/#countin)

Experimental user replacement of the HK countin feature, based on Hundekraft's GPL sources. Install plugins/countin.knl via Qennel, leaving content/countin.knl in place. Only one provider should load. Removing the user replacement restores the factory feature after restart. No firmware patch. Test on an empty tape with the normal tape machine, punch off.

## Armed recording
In Settings → Tape → Armed Rec choose COUNT IN. This is the default for a new setting. HK may keep an existing PLAY or KEY choice. Set Tape → Count-In to 4, 8 or 16 beats. With tape stopped press Shift + REC, release both, then press Play. Recording starts on the beat after the clicks. Stop cancels. PLAY keeps immediate Play and KEY lets Shift + REC arm from other screens. Play a physical note or send a MIDI note on the selected channel to start. COUNT IN shows beats 1 to 4 between the reels, repeating each bar. Threshold now follows Mixer Keys and Track Keys. The stored setting keeps its original name.

## Start on sound
Choose an input with Shift + Mic. On the normal Tape screen, stopped, hold Mic first, press REC, then release both. The plugin turns the selected live input on if off. Check input if the indicator does not appear. Ear resampling is excluded. Mic alone toggles the input on release here. While waiting, the HK ring pulses. Recording starts when the input peak reaches Settings → Tape → Threshold (−48 through −12 dBFS, default −36). Stop cancels. No pre-roll. The selected input stays enabled.

HK's built-in Count-In menu still includes SOUND. These entries control the original REC + metronome shortcut. Choose a numeric beat count for the Field gesture. SOUND does not store the beat count across restarts. Mic + REC uses its own threshold independently.

## Build
Set KENNEL to the beta 34 ext/kennel directory, TC to the Blackfin toolchain and PYTHON to Python 3. Run sh build.sh. Run sh tests/run.sh with a host compiler. The host tests use mock dispatch, clock, transport and input. Physical button timing and audio routing require hardware confirmation.
