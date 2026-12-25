# Devices 0.1.0 — experimental Hundekraft plugin
Target: OP-1 original, Hundekraft 3.4 beta 25.
Install devices.knl via Qennel or HK workshop, restart the OP-1. Enable USB HOST in Settings, use an OTG adapter, then connect a USB-MIDI device. Shift+Help, then T4 to cycle clock views until DEVICES appears. Blue turn browses remembered names; green push toggles notifications for the selected device; white push toggles the global OP-1 SOUND setting for the connected device; red push forgets a disconnected device (it can be remembered again when reconnected).
A native HK info toast announces a stable new USB HOST name and a best-effort family classification. The connection notification is nonmodal. Names (maximum 8, each 15 characters) and popup preferences persist. The USB HOST status is a display string rather than a device descriptor API: names may be truncated or shared by distinct devices; USB IDs are only visible if the firmware uses them as fallback. Storage states and USB error states are ignored. No custom popup art, no hub, no Bluetooth, no MTP support, no remote device settings or MIDI routing implied. OP-1 SOUND is a global HK setting, not a per-device profile; the plugin never changes it automatically.
Uses the exported beta-25 settings row accessor, not a USB-controller hook. No flash or full firmware build is required for installation. Not verified on hardware; install as a beta and remove if unexpected behaviour occurs. Source code packaged separately from the standalone KNL.
## Build and test
Use the matching HK beta 25 source SDK:
`python3 ext/kennel/tools/kennel/pack.py /path/to/devices -o devices.knl`
A compatible Blackfin GCC and binutils must be on PATH. This build used Blackfin GCC 7.3.0 with the beta-25 packer. 
`gcc -std=c99 -Wall -Wextra -Werror test.c -o test && ./test`
The host tests mock the SDK; they do not simulate the USB stack or verify the display. The plugin imports were checked against the beta-25 export table.
