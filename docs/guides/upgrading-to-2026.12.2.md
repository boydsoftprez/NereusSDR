# Upgrading to NereusSDR 2026.12.2

Use this checklist when moving from 2026.12.1. If you are coming from an
older release, first review the [2026.12.1 upgrade guide](upgrading-to-2026.12.1.md),
especially the check for receive volume and AGC-T.

## Update the station while it is idle

1. Close the console normally. Back up your settings and microphone
   profiles, including the settings on a separate Core.
2. Update the desktop and Core together. Reconnect and check both versions.
   The iPhone and iPad app updates separately through TestFlight.
3. Select a familiar band and check the active slice, speaker level and
   noise controls. The VFO flag now shows your saved **ANF** setting even
   when the slice finishes loading after the flag appears.

## Check FreeDV before replying

On desktop, tune to the other station's dial frequency. Choose
**Mode > RADE Auto** and set **Receive** and **Sideband** to **Auto** in
the **RADE** panel. An updated Core with V2 enabled can listen for V1
and V2 on both sidebands at that dial. If you know the station's mode,
choose it directly. Use USB for new contacts on any band. Saved LSB
choices still work under **Mode > RADE on LSB**.

**A receive lock leaves your transmit mode unchanged.** Entering Auto
from another RADE mode keeps its transmit choice. From an ordinary voice
mode it starts with V2 USB. Check **Transmit** before replying. While
locked, choose **Match TX** to copy the detected version and sideband.
This leaves the radio in receive.

Noise reduction, SNB and ANF pause on the RADE slice. Their saved settings
resume when you leave RADE. To check the signal in SSB, choose **Analog**,
then **Return** to restore the digital dial, mode and filter. See
[FreeDV operation](../manual/15-rade-freedv.md) for Reporter tuning,
microphone setup and end-of-over callsigns.

## Check a new voice keyer recording

On desktop, open **Voice keyer**. **Record level** starts at **0 dB**,
which keeps the original level. It applies only to new microphone clips
for M1 through M8. Existing messages, imported files, contact recordings
and live microphone gain stay unchanged.

Set the level before recording. Right-click an empty slot and choose
**Record into this message**. Speak normally and press **Stop**. If the
meter reaches the end, lower the level and record again. To check the
result, right-click the slot and choose **Listen on your speaker**.
**A normal click on a recorded message sends it on the air.** See the
[voice keyer guide](recordings-and-spectrum-recorder.md#record-a-message).

## Catch up on Roundtable

On desktop, open an inspector and choose **Messages**. The chat opens in
its own window. Leave a message fully visible for two seconds to mark it
read. **Clear** hides this room's history on this computer. Reading or
clearing a mention also acknowledges it on your station's other devices.
See [reading and clearing messages](../manual/16-spots-reporters.md#read-and-clear-roundtable-messages).

On an updated iPhone, tap a triangle on the frequency scale to inspect
activity without retuning. Close the sheet to see **HEARD BY** on the
waterfall when stations report your transmission. **LAST TX** keeps
those readings for five seconds after release. Tuning, zooming, changing
slices or keying again clears them sooner. See
[Roundtable on iPhone](../manual/07-iphone-operate.md#read-roundtable-reports-without-retuning).

## Make room in a dock

For a docked vertical stack, open **Containers > Edit Container** and
check **Fit to dock**. To switch between sets of controls while keeping
meters visible, choose **Group applets into tabs**. Give related applets
the same **Tab group** name and choose **Apply**. See
[desktop layout](../manual/10-customize.md#fit-a-dock-and-group-applets).
