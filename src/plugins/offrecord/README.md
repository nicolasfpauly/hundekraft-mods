# Offrecord 0.1.0

Read-only storage diagnostic for the original OP-1 with standard Hundekraft 3.4 beta 27.

[Download offrecord.knl](../../../dist/offrecord.knl)

On Tape 1, stop playback and hold Album for 600 ms. Release to return to the normal display. All keys retain their stock actions, including Shift + COM and recording.

- **Free flash** measures device-wide free space at each hold.
- **Since first hold** compares that reading with the first one since startup. Any activity on the device can change it.
- **Album A+B logical** is the nominal size of both sides (127,008,224 bytes). Physical allocation and recoverable space remain unknown.

No file access, tape switching, album removal or firmware patch. Tested with simulated inputs. Hardware verification pending.
