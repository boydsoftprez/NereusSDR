# Upgrading to NereusSDR 2026.12.1

Use this checklist when moving a station from 2026.12.0. Coming from an
earlier version? Read the [previous upgrade guide](upgrading-to-2026.12.0.md)
first, especially the disk requirements for the Digital Spectrum Recorder.

## Update the station while it is idle

1. Close the console normally to save your changes. Back up your settings
   and microphone profiles, including the settings on a separate Core.
2. Update the Core and desktop together. Reconnect to your usual Core and
   check both versions. An older Core can leave controls unavailable or
   readings blank. The iPhone and iPad app updates separately.
3. Start on a familiar signal with the speaker level low. Check the active
   slice, mute, audio output and **AGC-T** before raising the volume.
   A receiver with no chosen threshold keeps its configured gain and the
   slider reflects it. This can sound louder on a fresh profile. A saved
   threshold, including −20, still counts. Return to a band you use often
   and check that its setting comes back.

## Decide how the next slice opens

Open **File > Settings... > General > New Slice**. These choices belong to
the Core and affect new slices in every window on it. Existing slices keep
their settings.

- Leave **Band** alone to open on the current frequency. Picking a band uses
  its usual frequency and mode unless you choose a mode. A change of mode
  selects its usual filter. The slice keeps its receiver's sample rate.
- Leave noise reduction settings inherited to follow the source slice. Use
  **Restore inherited value** to undo one override or **Reset to default
  settings** for the whole page.
- Click **+RX** to check your choices. Lock, mute, RIT and XIT
  start off by default. Check their individual selections if a new slice
  inherits an offset or opens muted.

Press **B** to fit the band. Each panadapter remembers this choice by band.
The tuning limit follows the slice you select on that pan. Press **B** again
to release the limit. A directly connected desktop can change the receiver's
sample rate to fit the band. A remote window leaves the Core's rate alone.

**View > Use highest sample rate on manual zoom out** starts off. Clear
**View > Snap click-tune to step** to tune between steps. For a nearby
carrier, add **0 Beat** from the **VFOs** group in **Other buttons**. It uses
four readings from the Core to find the strongest nearby signal.

## Check diversity on a two-antenna station

If you use diversity, update the Core as well as the desktop. On a steady
signal received by both antennas, enable **DSP > Diversity…** on Slice A.
Adjust phase and watch the signal on the pan and in the new waterfall
rows. The **Max Bin** meter now follows the same combined signal. An
independent receiver should keep its own view. Return phase and gain to
your usual settings after checking. See [diversity on Slice A](../manual/18-puresignal-diversity.md#enable-diversity-on-slice-a).

## Try a layout without moving your saved panels

1. Choose **Containers > Manage Workspace Profiles… > New > Blank Canvas**.
   This workspace starts without a built-in panadapter.
2. Open **Containers > New Container...**, select **Panadapter** under
   **Available**, click **Add →**, then **Apply**. Try adding a meter or
   **PureSignal Bench** beside it. New panels look for open space. Shorten
   a panel and scroll to reach the last control.
3. Right-click a container and choose **Copy to Workspace** to reuse it.
   **Containers > Tidy Canvas** fits visible free panels where possible.
   Docked panels and separate windows stay put. Turn on **Scale Canvas to
   Window** if you want the layout to follow window size.
4. Add **Filter passband** and choose the receiver. In **Contents**,
   select **Show WDSP filter shape**. The green curve shows the calculated
   receive filter before notch edits. The other trace shows signals.
   **Display span (Hz)** changes how much of the band you see. Double-click
   the plot to edit the receiver’s actual filter.


## Check audio without changing your microphone profile

- **Tools > Audio Chain…** shows peak levels through the receive and transmit
  stages. The display makes no automatic adjustments to receive gain or EQ.
  On a shared station, the RX display and EQ editor follow the receiver
  selected in your window. Losing control clears the RX readings and
  leaves the editor read-only.
- **Tools > RX Equalizer…** starts off. Choose graphic or parametric EQ.
  **Edit slice override** keeps changes local to that slice. **Bypass this
  slice** lets you compare. Turn on **Spectrum** for a live trace in the
  parametric editor. On a directly connected desktop, **TX Audio Check** in
  the TX editor displays the microphone spectrum while receiving. It requires
  VOX off and blocks transmit while active. If another device takes
  transmit control, the check ends, its readings clear and the block lifts.
- **Tools > TX Audio Guards…** offers separate switches for microphone drive,
  TX EQ, CFC and compressor. Each starts off. The trims are temporary. On a
  remote station, **Reset temporary trims** requires current transmit control
  and fresh Core readings. The host cannot change the guards or reset
  trims while another device holds transmit control.
- **RF Power** is a relative drive setting. Read measured power on a meter.
  Hover over **Power** or **SWR** to see the source. If sample age is
  unknown, a steady number alone cannot confirm the feed is live.
  In **Tools > WaveNode…**, select a compatible station MMIO source and
  sensor. Check the status for missing or stale readings. The multiplier
  on the crossed-needle face applies to both scales. The numbers below
  the face already show watts.

If a TCI program requests transmit from a window without transmit control,
a notice explains the refusal. **Take transmit** uses the normal consent
process. Taking control later does not replay that request.

## Connect optional equipment

On a directly connected desktop, open **File > Settings... > Keys and
controllers > Knobs > Andromeda / G2-V2**. Choose **USB Andromeda** or
**G2-V2 TCP** to match your panel. Check the connection while receiving.

For **USB BCD output**, follow the [adapter setup](../manual/17-hardware-antennas-calibration.md#send-band-data-to-a-usb-adapter).
Windows uses the FTDI D2XX driver. macOS and Linux need direct USB access.
The [SBC guide](install-core-sbc.md) covers Linux permissions. Physical
adapter operation still needs field verification.

**Selecting an adapter can drive its pins immediately.** Disconnect amplifiers,
relays and other station equipment first. On a paired desktop, **This computer**
and **Core** control independent outputs. The Core can keep driving its adapter
after the desktop closes. Choose the location, check **Enable BCD**, click
**Refresh** and select the band source before choosing the serial number.

**Tools > HF-Auto…** shows read-only status from a local tuner or a paired Core. Try **Demo** without
hardware. **Capture…** records a local serial stream for **Replay…**. Keep
captures private. Readings still need comparison against the tuner's display.
The [HF-Auto walkthrough](../manual/09-tools.md#try-the-hf-auto-meter-on-the-desktop)
covers paired Core input, missing readings and how to report a comparison.

## Check Roundtable on iPhone or iPad

On iPhone, drag the Roundtable sheet up. **LIVE** and **SAVE** move up
together in the waterfall. When both no longer fit, they disappear so
you can still read the frequency scale. Lower the sheet to bring them
back. Close and reopen it to check the saved height.

On iPhone and iPad, the tune row disappears on your current frequency.
Watch the time labels scroll with the live waterfall.
