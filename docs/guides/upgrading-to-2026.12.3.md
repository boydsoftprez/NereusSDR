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
bandwidth and gain, watt meter correction, PA gain calibration, power limits,
the HF-Auto buttons, **AMP** and DX outputs that follow the band.

## Transmit faults in 2026.12.2

2026.12.2 has these faults. All are fixed here.

- **Antenna.** With slices on different bands, the radio could transmit on
  another band's antenna.
- **Power.** After a band change while transmitting, the next transmission used
  the old band's power and PA gain until you tuned again.
- **Display.** After a band change while transmitting, the panadapter could go
  back to the old band when you let go.
- **Band edge.** Tuning past a band edge while transmitting kept you on the air.
  So did XIT, a wider transmit filter or a mode change. The transmission now
  ends first.
- **Closing the transmit slice** while transmitting could move the radio to the
  next slice's frequency before the transmitter was off.
- **A refused tune** still switched the antenna.
- **Above 61.44 MHz.** With extended transmit on, a Protocol 1 radio could key
  there. No radio transmits there now.

**Check your Antenna Control table once** if your bands use different transmit
antennas. An antenna that an earlier version saved for the wrong band is still
there: it cannot be told apart from one you chose.

You may now see **The radio is still being set for this band. Try again.** if
you press to talk in the moment between one transmission ending and receive,
after a band change or after closing the transmit slice. A held PTT is tried
again by itself.

These fixes have not been tried on a radio. Use a dummy load the first time.

## If you used a test build with transverters

This release has no transverters. A slice you leave on a transverter opens here
as an ordinary slice at its IF, and can transmit there. Disconnect the
transverter first. Before you install, move every slice off every transverter
in the test build. If you have already installed, check each slice's frequency
and antenna before you transmit.

## Check the SWL tab if equipment is wired to the output pins

Ticks on the **SWL** tab of **Setup > Hardware Config > OC Outputs** (**Hermes
Lite Control** on a Hermes Lite 2) now switch on the shortwave bands, 120 m to 11 m. They did nothing before. **If an
amplifier or a filter is wired to these pins, check the ticks on the SWL tab
before you use it.** On a Hermes Lite 2 with the **N2ADR** filter on, the
board's broadcast filter (pin 7) now comes on for shortwave reception. See
[the SWL tab](../manual/17-hardware-antennas-calibration.md#check-the-swl-tab-before-you-use-wired-equipment).
While you transmit, the transmit pins, the amp pin boxes, the DX output
choice and the reset buttons are now grayed out.

**Check "Penny Ext Control enabled" on the same page too.** It did nothing
before. If it is unticked, all the output pins go off after this update, on
receive and transmit, and so does anything wired to them. Tick it to have them
back. See
[turn every output pin off](../manual/17-hardware-antennas-calibration.md#turn-every-output-pin-off).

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

In CWL and CWU, the filter passband pane and Filter Display now draw the
passband where the signal you hear is.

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
It transmits by itself, so read that section before you press **Start**. It
never goes above 100 W, so a radio rated for 200 W is calibrated up to 100 W
only. It keeps the output pins you ticked for an amplifier off while it runs.
An amplifier keyed from the PTT output jack or the network it cannot switch
off, so put that one in standby yourself. Take an automatic tuner out of line
first, or turn off HF-Auto's **Follow my transmit frequency**.

## Check a foot switch on a serial port

If you use **Input PTT** on a serial port, NereusSDR now turns that port's
RTS and DTR lines on, so a switch wired to them works. **If anything else is
wired to those lines, check it before you start.** Other CAT ports are left
alone. With no slice chosen for that CAT channel, the switch keys the
transmit slice. See
[CAT programs](../manual/09-tools.md#control-nereussdr-from-cat-programs).

## If you use the logbook

- Update the Core as well. The iPhone and iPad logbook needs it.
- On a Linux Core, make the storage key before you save a sign-in. The
  [README](../../README.md#shared-logbook-and-wavelog-on-a-paired-core) has the
  commands. Keep the key when you upgrade.
- **Color spots by DXCC history** now starts on once your log has contacts. A
  choice you saved is kept.
- A WSJT-X address of 127.0.0.1 now listens on this computer only. If WSJT-X
  runs on another computer, choose **Another computer** on the **WSJT-X** page.
- If you had a log from an earlier test build, an older version cannot open it
  once it is upgraded. A dated copy is saved first. See the
  [logbook guide](../manual/22-logbook.md#before-you-upgrade).

## What changes by itself

- A RADE2 filter still at the old 1700 Hz becomes 1000 Hz, once.
- New recording levels start at -3 dB for what you hear and for your voice.
- **FX** is off and empty until you choose a plugin.

## New controls on the desktop

All of these start off.

- **FX**, beside the noise reduction buttons, runs an audio plugin on a slice's
  receive audio. See
  [audio plugins](../manual/13-receiver-dsp.md#run-an-audio-plugin-on-receive-fx).
- **Power limits.** Right-click the **RF Power** or **Tune Pwr** slider to cap
  the power on each band. See
  [power limits](../manual/05-transmit.md#limit-the-power-on-each-band).
  TUNE and 2-Tone on **Use Fixed Drive** ignore them.
  From a remote window or phone, changing a limit or the tune power needs
  permission to transmit.
- **Audio stage lights**, in the transmit panel's **⋯** menu, show each
  transmit audio stage while you talk.
- **Keep this width** holds a panel docked at the top or bottom at its width.
- **Wheel over a digit tunes that digit**, in **Setup > General > Options**.
- **HF-Auto buttons.** **Tools > HF-Auto…** can now work the tuner once you
  turn on **Allow control**. See
  [working the tuner](../manual/09-tools.md#work-the-tuner-from-nereussdr).
- **AMP**, beside **TUNE**, lets the output pins you tick for an amplifier
  switch. It is grayed out, and changes nothing, until you tick one under
  **Amp pins**. It also shows grayed before you connect and on a radio with no
  output pins. See
  [AMP](../manual/17-hardware-antennas-calibration.md#switch-an-amplifier-with-amp).
- **Anvelina PRO III: DX OUT 7 to 10 can follow the band.** They start as
  **Switch by hand**, as before. See
  [DX outputs](../manual/17-hardware-antennas-calibration.md#let-the-anvelinas-dx-outputs-follow-the-band).
- **TX Audio Check now plays your processed audio** through the monitor, even
  with **MON** off, so use headphones. It never keys the radio. Transmit is
  blocked while it runs, so what you are listening to cannot go on the air. If
  you still hold the microphone button when you turn it off, the radio then
  keys. It plays the same audio as **MON**. See
  [the check](../manual/09-tools.md#read-the-eq-spectrum-and-check-the-microphone-off-the-air).
- **The CFC window can show your live transmit spectrum** behind both curves.
- **Pulsed tune**, in **Setup > Transmit > Power**, makes **TUNE** send short
  pulses instead of a steady carrier. TUNE stays steady when the
  pulse does not fit or is too short to measure. With SWR protection on, it
  also goes steady by itself when your radio's power readings cannot be
  trusted. **SWR protection starts off**: **Enable Protection SWR >**
  lights the warning, and the power drops only with **Reduce Pwr if protected**
  ticked too. See [pulsed tune](../manual/05-transmit.md#pulsed-tune).

## After a slow spell on your computer

- The window no longer stays frozen after the computer was slow while the TCI
  server was on.
- After a lost link, for example after the computer slept or a cable came
  loose, a window finds its Protocol 2 radio again and reconnects by itself.
  It comes back on receive with **VOX** off. **Cancel retry** in
  **Connections** ends the wait. See
  [recover a lost connection](../manual/01-desktop-connect.md#recover-a-lost-connection).
- On Windows, when the computer was very short of processor time, letting go of
  transmit, or **Stop All TX**, could take seconds to reach the radio. Both now
  go out ahead of received data.
- If NereusSDR or the Core stalls for more than a quarter of a second, or the
  whole program or computer stops or sleeps, a press that is already over no
  longer keys: the radio's own PTT, a foot switch,
  controller buttons, the space bar and transmit hot keys. VOX does not key on
  sound from during the stall. If the whole program or computer stops for 1
  second or more while you transmit, that transmission is over: let go and
  press again, and turn VOX back on. The waterfall
  jumps over the missed time instead of replaying it.

## On the iPhone and iPad

These arrive with the app's next TestFlight build and need an updated Core.

- **ANF settings**: an **ANF** button beside the noise reduction settings on
  the **Modes** tab, and **Setup > DSP > NR/ANF**.
- **The CW peak filter's type, bandwidth and gain**, on the **Modes** tab
  below **APF tune**.
- **Watt Meter Correction by Band**, in **Setup > PA > Watt Meter**.
- **FreeDV Reporter spots** on or off on the band, in
  **Tools > Spot Hub > FreeDV**.
- **Power limits**: a **Limit** row under **RF Power** and **Tune Pwr** on the
  TX panel, and both limits for every band in **Setup > Transmit > Power**.
- **FX**, on the RX panel and the **Modes** tab, for the audio plugins on your
  Core's computer.
- **The logbook**: **LOG** on the radio screen and **Tools > Logbook**.
- **Recording levels** in **Setup > Recording settings**.
- **AMP** beside **TUNE** on the TX panel. The phone has no output pin page, so
  tick the pins in NereusSDR on a computer.
- **Pulsed tune** in **Setup > Transmit > Power**, in the Tune group. The
  **TUNE** button reads **PULSING...** while it sends pulses.

See [operating from an iPhone](../manual/07-iphone-operate.md#limit-the-power-on-each-band).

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
- Closing a slice could leave the radio on that slice's receive antenna. It
  now goes back to the antenna shown on the first slice that is left, and stays
  where it is while another open slice is listening on that antenna.
- A remote window could show an old value after a change made in that same
  window, such as **RF Power** and **Tune Power** after you tuned to another
  band. It now shows what the Core uses. This needs the Core updated.
- Closing a slice on another band could leave a remote window's display on that
  band, with no signals. It now goes to the slice that is left.
- A spot from WSJT-X now has its mode, so clicking an FT8 spot on 40 meters
  sets DIGU. FT4 and other decodes are no longer reported to PSK Reporter as
  FT8.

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
  are Yuri's (EU2AV).
- **Power limits** have not been tried on a radio.
- **Pulsed tune** has not been keyed into a dummy load or an antenna. One rare
  gap is known: with the tune power set to 5 W or less, on a radio that really
  sends more and reads its power very seldom, TUNE can keep pulsing where a
  steady carrier would have tripped SWR protection.
- **AMP, the DX outputs that follow the band and the shortwave output pins**
  have not been tried on a radio or with an amplifier.
- **The output pins and receive filters holding steady** while a band change
  or a new slice starts another receiver was tried only against a simulated
  Protocol 2 radio. Protocol 1 has had software tests only.
- **TX Audio Check** has not been tried on a real radio or by ear. **The CFC
  spectrum** has not been tried on a radio.
- **The frozen window fix** has not been tried on a radio or with a real TCI
  program, and we could not reproduce the freeze itself. **The rule for old
  presses** (PTT, foot switch, controllers, hot keys and VOX) has not been
  tried on a radio.
- **The HF-Auto buttons** have not been tried on a real tuner. Watch the
  tuner's own front panel.
- **WaveNode over USB** has not been tried on a real meter, and its watts have
  not been checked.
- **The serial port foot switch** has been tried only on a test port, not with
  a real serial port or switch.
- **Waiting for a radio that is starting up**, and asking a typed-in radio
  what it is, have been tried only against a simulated radio, and not against
  a Protocol 2 one.
- **Reconnecting by itself after a lost link** has been tried only against a
  simulated radio, and not with a computer that sleeps or a pulled cable. The
  same goes for **transmit ending after a stop of 1 second or more**.
- **The fix for a slow unkey on Windows** has not been tried on a radio.
- **The new controls and the slider fix on the iPhone and iPad** have not been
  tried on a real phone or radio.
- **Moving the window between monitors** was tried with a program doing the
  move. Nobody has dragged it there by hand.
- **The drive fix** for the Core has not been tried in the app with a drive
  that does not answer.
- **The transmit fixes** above, and what a remote window shows when the Core
  stops a key, have not been tried on a radio.
- **The receive antenna after closing a slice**, and a remote window's display
  after it, have not been tried on a radio.
- **FX audio plugins.** A plugin has run on a Windows Core and on a Linux Core
  (arm64) with a real radio, on an earlier build. The finished code has not.
  The iPhone and iPad FX controls have not been used with a real Core and
  plugin, or on a real phone or iPad.
- **The logbook** was checked with invented contacts. LoTW, QRZ, eQSL, POTA,
  SOTAwatch, a DX cluster, WSJT-X and a real radio have not been tried.
- **Fewer speaker dropouts** has been tried against simulated and recorded
  network traffic. Nobody has listened to it on a station yet.
- **The recording levels, MON from before PureSignal and the narrower RADE V2
  filter** have not been tried on a radio or by ear.
- **Steadier PA volts and amps**, **the transmit meters after a reconnect** and
  **sending the start again to a Protocol 1 radio** have been tried only without
  a real radio.
- **macOS and Linux:** most of the new screens and the last fixes had been
  tried only on Windows.

If transmit audio or power is not what you expect, see
[troubleshooting](../manual/11-troubleshooting.md#transmit-audio-or-power-is-not-what-you-expect).
