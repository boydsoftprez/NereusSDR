# Upgrading to NereusSDR 2026.12.3

Use this checklist when moving from 2026.12.2. If you are coming from an
older release, first review the [2026.12.2 upgrade guide](upgrading-to-2026.12.2.md)
and the ones it links to.

## Update while the radio is idle

1. Close the console normally. Back up your settings and microphone
   profiles, including the settings on a separate Core.
2. Update the desktop and Core together. Reconnect and check both versions.
   The iPhone and iPad app updates separately through TestFlight.
3. Run through the transmit checks below before your first contact.

A window connected to a Core that has not been updated grays out the new
settings it cannot use there, such as ANF tuning, the CW peak filter's type,
bandwidth and gain, watt meter correction, PA gain calibration, power limits
and the HF-Auto buttons.

## Check your VAX transmit level

The **TX** slider on the **VAX** applet now sets the level of the audio you
transmit from VAX. It did nothing before. **If yours was saved below 100%,
you will see less drive after this update.** Raise the slider to get it back.
Look at it before your first digital transmission.

## Listen to your noise gate

**DEXP** now lowers the background noise you transmit between words. Before,
it only moved its meter. If it was left on, what you send changes with this
update, and your voice goes out about 62 ms later at the standard **Look
Ahead** setting. The end of a short final word may not be sent if you unkey
at once. DIGU, DIGL, DRM and RADE are not gated. **Audio from a digital
program sent in USB or LSB is gated too.** For FT8 and other digital
programs, use DIGU or DIGL, or turn DEXP off. Turn it off to transmit as
before. See
[voice processing](../manual/14-voice-profiles.md#use-proc-leveler-and-alc).

## Expect a different CW peak filter

With **APF** on, the filter now starts as **Gaussian** at **150 Hz**. It is
about as wide as before, but signals more than 100 Hz from the center drop
much more. To hear more of the signals around you, choose **Double Pole** as
the **Type**, in **Setup > DSP > CW** or in the VFO flag's DSP tab. See
[APF for CW reception](../manual/13-receiver-dsp.md#apf-for-cw-reception).

In CWL and CWU, the filter passband pane and Filter Display are now drawn
around your dial frequency, as the panadapter is.

## Expect lower watts on an Anvelina's low bands

The Anvelina PRO III reads high on the low bands. NereusSDR now multiplies
the watts it shows by 0.91 on 160 m, 0.92 on 80 m and 0.96 on 40 m. The power
you transmit and SWR do not change. If you had changed the calibration points
on the **Watt Meter** page yourself, every band stays at 1.00. See
[watt meter correction](../manual/17-hardware-antennas-calibration.md#correct-the-watt-meter-band-by-band).

## Check your PA gain table

The **Auto-Calibrate** box on **Setup > PA > PA Gain** is gone. While it was
ticked, it saved any forward power reading into the table. If you ever ticked
it, check your table. **Reset Defaults** brings back the factory values.
**Max W** and **Use Max** on the same page are now grayed out. They never
limited power, and your saved values are kept.

The page can now
[calibrate PA gain into a dummy load](../manual/17-hardware-antennas-calibration.md#calibrate-pa-gain-into-a-dummy-load).
It transmits by itself, so read that section before you press **Start**.

## Check a foot switch on a serial port

If you use **Input PTT** on a serial port, NereusSDR now turns that port's
RTS and DTR lines on, so a switch wired to them works. **If anything else is
wired to those lines, check it before you start.** Other CAT ports are left
alone. With no slice chosen for that CAT channel, the switch keys the
transmit slice. See
[CAT programs](../manual/09-tools.md#control-nereussdr-from-cat-programs).

## New controls on the desktop

All of these start off.

- **Power limits.** Right-click the **RF Power** or **Tune Pwr** slider to cap
  the power on each band. See
  [power limits](../manual/05-transmit.md#limit-the-power-on-each-band).
- **Audio stage lights**, in the transmit panel's **⋯** menu, show each
  transmit audio stage while you talk.
- **Keep this width** holds a panel docked at the top or bottom at its width.
- **Wheel over a digit tunes that digit**, in **Setup > General > Options**.
- **HF-Auto buttons.** **Tools > HF-Auto…** can now work the tuner once you
  turn on **Allow control**. See
  [working the tuner](../manual/09-tools.md#work-the-tuner-from-nereussdr).

## Read a WaveNode over USB

**Tools > WaveNode…** can now read a WaveNode meter plugged in by USB. It has
not been tried on a real meter and the watts have not been checked, so
compare them with a power you know. See
[WaveNode over USB](../manual/09-tools.md#read-a-wavenode-over-usb).

## Receive and noise reduction

- **NNR** now has four choices: Voice Standard, Voice Premium, CW Standard
  and CW Premium. Your earlier choice carries over, in CW too. From then on
  each receiver remembers one choice for CW and one for the other modes. See
  [choosing a model](../manual/13-receiver-dsp.md#choose-voice-or-cw-noise-reduction).
- On a Raspberry Pi 4 Core, **CW Premium** has very little headroom. In our
  tests with one receiver we saw occasional dropouts. If an amber warning
  appears, choose **Use Standard** or turn NNR off.
- **ANF** has its own settings for each receiver. They start where ANF has
  always run, so it sounds the same until you change one.
- With Extended View on, when **B** switches to a narrower band the old
  display width no longer briefly bypasses the Alex filter.

## Connecting and hardware

- Radio lists show the model you chose, or the one the radio reports. A radio
  you added by address and the same radio found on the network are now one
  row.
- A radio added by address with **Model** on auto-detect is asked what it is
  before the first connection. If an old entry still shows Hermes Lite and it
  is not one, edit it and choose the right model.
- If your radio is still starting up when NereusSDR opens, auto-connect now
  keeps trying for 60 seconds. **Stop waiting** ends it.
- On the ANAN-7000DLE, ANAN-8000DLE and Anvelina PRO III, the **RX1 preamp**
  checkbox is grayed out. It switched RX2's input. Use the step attenuator for
  RX1.
- A Hermes Lite 2 with the **N2ADR** filter off now keeps the output pins you
  set yourself.

## Containers

The text item that shows a reading is now called **Text readout**. Use
**Text** or **Text box** for words of your own, and **Edit text** to change
them.

## Not yet tried on real hardware

These passed their software tests, but at the time of writing nobody had
tried them on the equipment they are meant for. Treat the first use as a
test.

- **PA gain calibration** has run only against a simulated radio. No real
  radio has been keyed by it. Use a dummy load, watch your own wattmeter and
  be ready to press **Stop**.
- **The VAX TX slider and the noise gate** have not been tried on a radio or
  by ear. The gate has also not been tried with a remote microphone, VAX or a
  recording.
- **ANF settings and the CW peak filter** have not been tried on a radio or
  by ear.
- **The new key, controller, deck and CAT actions** have not been tried with
  a radio, controller, deck or CAT program.
- **Watt meter correction** has not been tried on a radio by us. The values
  are Yurij's (EU2AV).
- **The HF-Auto buttons** have not been tried on a real tuner. Watch the
  tuner's own front panel.
- **The serial port foot switch** has been tried only on a test port, not with
  a real serial port or switch.
- **Power limits** have not been tried on a radio.
- **Waiting for a radio that is starting up**, and asking a typed-in radio
  what it is, have been tried only against a simulated radio, and not against
  a Protocol 2 one.
- **macOS and Linux:** the new screens had been tried only on Windows.

If transmit audio or power is not what you expect, see
[troubleshooting](../manual/11-troubleshooting.md#transmit-audio-or-power-is-not-what-you-expect).
