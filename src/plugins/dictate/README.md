# Dictate 0.1.1 FR • OP‑1 original • Hundekraft 3.4 beta 27 standard

Experimental build. Host tests only. Back up your sounds and files before hardware tests. Use [Dictate](../../../dist/dictate.knl?raw=true) with [Library](../../../dist/dictate-fr/library.knl?raw=true) and [Clip Editor](../../../dist/dictate-fr/clipeditor.knl?raw=true). No firmware patch or computer is needed at runtime. No installer or automatic transfer is included. Keep your current KNLs for rollback. The new Library and Clip Editor also run without Dictate.

## Rename
Stop Tape. Before opening an editor, select the built-in microphone with Shift + Mic and enable the input. Use headphones to avoid feedback. The plugin reads the selected input only. It does not switch input or turn it on. The dry input is muted in the monitor during valid capture, not before or after.

- Library 0.5.7 • Select a clip, loop or recording and press Shift + green. Files, Sampler and Drum sources remain read-only. To name a copy of one of these, use Clip Editor where supported.
- Clip Editor 0.3.9 • Shift + green opens Save As with Dictate installed. Drop still replaces the source. A long Lift from Tape keeps the automatic name.
- Hold MIC, wait for “speak”, say one short word and release MIC. Allow the result to appear before the next press. Each take is limited to about 1.67 seconds. The first accepted word replaces the working name. Subsequent words append with spaces up to 14 characters. Uncertain matches may be rejected or incorrect.
- Blue moves the cursor, green edits a character, green press advances. Shift + green confirms, orange cancels. Use Gestures 0.4.0 if installed. Older profiles may override these controls.

## Settings → Dictate → Learn
Use Shift + Help to open Settings. Select DICTATE with blue. Turn white to a new LEARN value. For each of three takes, hold MIC, say the same word, then release. Wait for learn 1/3, learn 2/3 and learned. Push white for OFF. Leaving the topic disarms Learn. If a previously selected word is shown when you return, turn away and back to arm it. OFF exits training and preserves trained words.

Each word has three synthetic French templates. Personal training replaces the templates for that label. You can use a French pronunciation or another sound for a label. The written labels are fixed. Templates are stored in alternating files under /yaffs2/user/dictate/ with a checksum. Raw speech is not written to storage. Local isolated word matching only.

boucle · clip · prise · batterie · basse · guitare · piano · voix · synthe · pluie · rue · bruit · intro · couplet · refrain · pont · un · deux · trois · quatre

Say “synthé”. Names use ASCII. Learn files use the fr prefix to keep English templates separate. If Library 0.5.7 and Clip Editor 0.3.9 are already installed, only dictate.knl needs replacing. French host test results include one rejection of clip out of 80 synthetic samples. No human speech or device validation.

## Credits

[Library and Clip Editor integrations](../../../modules/dictate-fr) · [Host tests](../../../tests/dictate) · Synthetic French templates generated with eSpeak NG via espeakng-loader 0.2.4. [Licence](../../../LICENSE) · [Notice](../../../NOTICE).
