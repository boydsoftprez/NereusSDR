# Set up and transmit

Transmit controls change shared radio state. Before keying, confirm the transmitting slice, microphone route, antenna, intended drive, and current TX holder. A control can be visible but disabled because the radio is receive-only, the Core has no transmit permission, a TX inhibit or interlock is active, another device owns TX, the mode is not supported for TX, or the Core is applying a station change. Read the control's tooltip or status reason and resolve that condition before trying again. This build does not provide CW transmit for CWL/CWU, FM transmit, or DRM transmit; SPEC cannot transmit. For profile editing and detailed speech processing, see [Voice processing and profiles](14-voice-profiles.md); for antenna and PA calibration, see [Radio hardware and calibration](17-hardware-antennas-calibration.md).

## Route and test microphone audio

### Test the microphone and interpret the evidence

Begin with a connected, transmit-capable radio and the intended slice selected. Open **File > Settings... > Audio > Microphone**. **Source** offers **PC Mic**, **Radio Mic**, and **VAX TX (virtual device)**. The local desktop chooses the radio's source; a remote desktop chooses its authenticated session's input and waits for the Core's accepted readback. Choose **PC Mic** for a microphone captured by this computer, **Radio Mic** for a radio's supported hardware input, or **VAX TX** when an external digital program supplies audio through the virtual device. VAX TX works on macOS and Linux; on Windows it is grayed and a program's audio goes through **PC Mic** ([chapter 9](09-tools.md#send-transmit-audio-from-a-digital-application)). Radio Mic controls vary by radio family, and unavailable rows remain gated with their displayed reason.

For PC Mic, open **File > Settings... > Audio > Microphone**. In the **PC microphone** card, choose the **Driver** and the **Device** it lists; both are always showing. Under **Device details**, use **Buffer size** to adjust capture buffering only when the current route reports dropouts or unacceptable delay; its label shows samples and approximate milliseconds at the card's chosen **Sample rate**. **Delay** is a choice of **Automatic**, **2**, **3**, **5**, **10**, **20** or **40 ms**, next to the readout **Now N ms from <device> to the radio** once the mic is capturing. A smaller buffer reduces latency but may be less tolerant of a busy computer or driver. **Mic is on:** chooses **Left**, **Right** or **Both** channels of a stereo mic. Press **Test Mic**; the button reads **Stop Test** while it runs, and its VU indicator shows the live level. If the stream failed, confirm the selected device and the operating system's microphone permission, then press **Retry microphone** and test again. **Retry microphone** is grayed while a missing or busy mic is coming back on its own (the tooltip says **The mic resumes by itself when it comes back.**); it is live only for other failures. Adjust **Mic Gain** only when the meter shows a level mismatch; its range depends on the connected board. These controls test local capture without putting RF on the air. The microphone group and selected source have separate Core permission gates.

With PC Mic selected the TX applet's source badge reads **PC mic**; with Radio Mic it reads **Radio mic** and with VAX TX it reads **VAX**. If the chosen microphone is missing or another program holds it, the badge turns amber and reads **PC mic not connected** or **PC mic in use by another program**; its tooltip names the device and says that transmit audio is silent until it comes back. NereusSDR never switches to another mic by itself, and capture resumes on its own when the device returns. Keying does not change: while the PC mic is not ready a voice-mode MOX request from the PC microphone is refused with **Microphone is not ready. Check Audio settings and retry.**, and losing the mic during a transmission releases MOX. This refusal applies only to keying with the PC microphone: **TUNE**, two-tone and a TCI program that sends its own transmit audio do not read the PC microphone and key normally. A Bluetooth headset used as the mic switches to phone-call quality for listening too; the card says so when you pick one, and recommends a wired or built-in mic for the best sound.

When **Radio Mic** is selected, use only the group shown for the connected board. **Radio Mic (Hermes / Atlas)** offers **Mic In** or **Line In**, **+20 dB Mic Boost**, and **Line In Gain**. The ANAN-G2E also uses this group; microphone audio on a G2E has not been confirmed yet. **Radio Mic (Orion-MkII)** offers **Mic Tip-Ring (Tip is Mic)**, **Mic Bias**, **Mic PTT Disabled**, and **+20 dB Mic Boost**. **Radio Mic (Saturn G2)** offers **3.5 mm Jack** or **XLR** plus its **Mic Tip-Ring (Tip is Mic)**, **Mic PTT Disabled**, **Mic Bias**, and **+20 dB Mic Boost** controls. Set these to match the microphone wiring and electrical requirements; Mic Bias or boost can be inappropriate for a particular microphone. Verify the selected source and test on an authorized, low-drive transmission. A control disabled with a reason is not configurable on this Core or radio. On a Hermes Lite 2 the **Radio Mic** choice carries the note **Needs the Hermes Lite 2 audio add-on board. A stock Hermes Lite 2 sends no mic audio.** Selecting the row does not detect or supply the add-on. Verify the actual compatible audio hardware before using that input.

In a supported remote desktop session, **Radio Mic** selects the physical
microphone at the Core's radio. Wait for the source-selection status to settle;
the page explicitly reports that no computer microphone stream is used. Its
VOX route is unavailable from this remote window, and program-audio keying
requires **PC/VAX** input instead. Older Cores can refuse the radio-mic
selection. **PC Mic** uses this computer's capture; **VAX TX** uses its digital
application input. Changing that local device does not change the radio jack.

The **Phone / CW** applet is a quick radio-side control surface. Its source picker is a drop-down offering **MIC**, **BAL**, **LINE** and **PC**. Select a source there only after confirming what is physically connected to that input. The **ACC** source and the applet's own **MON** row are not shown in this build; the **MON** control in the TX applet is the implemented transmit-audio monitor. The applet's **VAX** toggle makes VAX the transmit audio source; on Windows it is grayed with the same reason the Microphone page gives. The Phone/CW page is not a CW keyer or FM transmit panel.

Use the evidence in order, and keep the transmitter unkeyed for the local
check:

1. In **File > Settings... > Audio > Microphone**, choose the actual source. For
   **PC Mic**, choose its **Driver** and **Device**, press **Test Mic**, and
   speak at the intended distance. Read its VU and the **Mic Gain** value. This
   observes local capture; it does not test the radio's selected input, TX
   processing, modulation, or RF path. Press **Stop Test** when done.
2. If capture is missing or unstable, use the capture status and **Retry
   microphone**; for a PC route also check the **PC microphone** card's
   **Device** and operating-system permission, and read the amber badge in the TX applet. Do
   not infer a bad RF path from this local test.
3. For **Radio Mic**, check the source and board-specific wiring controls in
   **Microphone**; Test Mic is the PC capture check. Confirm the correct
   connector/input and its displayed gain/state before a keyed check.
4. For transmitted audio evidence, use a controlled authorized transmission
   and the TX applet's **MON** or an independent receiving station. Check the
   available TX mic/ALC and RF power/SWR readbacks separately. MON is the
   transmitted audio monitor in this desktop window; it does not prove how a
   remote receiver decodes or sounds. See [Listen to the transmit audio
   monitor](#listen-to-the-transmit-audio-monitor).

Two settings change what you send after the microphone or program. The **TX** slider on the **VAX** applet sets the level of VAX transmit audio; if a digital program makes less power than you expect, check it first. **DEXP**, the noise gate, lowers background noise between words in the voice modes and sends your voice about 62 ms later at its standard setting. See [Voice processing and profiles](14-voice-profiles.md#use-proc-leveler-and-alc).

## Select profile, transmit slice, and TX owner

Select the intended mic/TX profile in the TX applet's profile selector. Its profile controls are described in [Voice processing and profiles](14-voice-profiles.md). Profile editing is reached from **File > Profiles > TX Profiles...**, **File > Profiles > Mic Profiles...**, or **File > Settings... > Audio > TX Profile**. Both File profile entries open the same profile editor. **File > Profiles > Import...** and **File > Profiles > Export...** instead open Diagnostics configuration backup/restore (**File > Settings... > Diagnostics > Export / Import**); one TX profile is exported and imported with **Export...** and **Import...** in the profile editor. A profile is also separate from radio-authoritative power, antenna state and transmit ownership.

In the TX applet, select the letter for the slice that should transmit, or right-click its VFO flag and choose **Make this the TX slice**. The flag action is permission-gated and unavailable for a receiver you only listen to. Confirm the resulting TX selection, frequency and mode on the VFO flag. The TX slice determines the transmit frequency/mode; the active RX slice is not automatically the TX slice. If another connected device holds TX, the applet identifies the holder and displays **Take transmit**. Press it to request the handoff, wait for the owner/readback to change, then reselect the intended TX slice. Do not repeatedly press MOX or TUNE while the Core reports another holder.

The phone's TX panel has a **Take transmit** button for when another device holds transmit; it opens a sheet with **Take transmit** or **Unkey and take over**, and never keys by itself. When the phone already holds TX, its TX badge selects the desired slice. A first human PTT on an eligible original owned slice can acquire an unheld transmitter after all ordinary RF/microphone checks. A taken-only slice or another device's holder can refuse that request; use the starting states in [phone transmit preparation](07-iphone-operate.md#prepare-and-transmit-voice-from-the-phone) and take transmit first if the phone does not hold it. The physical headset, Bluetooth, Action-button, and locked-screen PTT button choices in the phone setup are disabled shell controls. They do not make those physical buttons supported transmit routes. The phone's on-screen PTT path and its timeout are covered in the mobile chapters.

### Recheck a handoff and radio-side PTT

**Take transmit** can ask for confirmation naming the current device and the
impact, including unkeying an on-air holder. Read that question and coordinate
before confirming; wait for the accepted holder and TX slice. A changed holder
or a holder that keyed after the first question can require another confirmation.
The Core rechecks this session's transmit permission when applying the answer.
Unkeying does not release ownership, and a refused take does not grant it.

Wait for the radio to settle fully in receive before another key or TX-slice
move. The TX-to-RX tail or a frozen TX flag can produce an on-air refusal even
when MOX has just cleared. On a hosting desktop, a radio footswitch/mic PTT
keeps a flag on its own chosen slice (including a split TX slice) or an unowned
slice. If the flag belongs to another device, an admitted radio-side PTT can
move it to the hosting desktop's active slice. With a headless Core, radio-side
PTT uses the flag's slice. Check the actual flag, holder and station wiring
before relying on a physical PTT; a shared receiver view does not determine
that target.

If NereusSDR or the Core stalls for more than a quarter of a second, or the
whole program or computer stops or sleeps, a press that is already over when it
catches up does not key.
If you are still holding it, it keys a moment after that. Letting go always
unkeys at once. This covers the radio's own PTT, a foot switch on a serial port, MIDI and USB controller buttons and
pedals, deck keys, a front panel, the space bar and the transmit hot keys. A
key that switches MOX, TUNE, two-tone or VOX on and off can turn it off after a
stall, but not on: press it again. A CW or voice message key pressed during the
stall sends nothing. Any of these presses still ends a running PA gain
calibration. VOX does not key on sound from during the stall. A click on a
button in the window that transmits follows the same rule: after a stall it can
turn transmit off, but not on. A press on a remote device that the Core reads
late waits until the Core has caught up, and keys only if you have not let go
or switched it off by then. A CAT or TCI command can still act late, and so can
CW sent from a remote device, and text typed while CWX keyboard sending is on.
This rule has not been tried on a radio.

If the whole program or the computer stops or sleeps for 1 second or more while
you transmit, that transmission is over, whatever keyed it. The radio stays on
receive when the program goes on. Let go and press again to transmit, and turn
**VOX** back on if you use it. A shorter stop does not end it. This has been
tried only against a simulated radio.

## Set drive and read the meters

The TX applet's **RF Power** slider sets transmit drive. **Tune Pwr** stores the transmit band's tune drive. TUNE and 2-Tone each have a selectable drive source; check that source before keying. Their numerical labels are relative drive values unless a supported PA profile is configured with **MAX watts @ 100%**. Do not read either slider as watts by default. Hardware-specific scales differ; Hermes Lite 2 uses fewer drive steps and displays its own dB values. The **Power** page can expose radio/PA limits and controls according to hardware and permissions. Use the station's verified output meter, not the slider number, to establish RF power. If the watts NereusSDR shows disagree with that meter on some bands, set [Watt Meter Correction by Band](17-hardware-antennas-calibration.md#correct-the-watt-meter-band-by-band).

Before a first transmission, move RF and Tune drive to a conservative setting appropriate to the radio, amplifier, and load. Watch forward power and SWR meters during a brief authorized test. A meter with no reading can mean no transmit, a radio/PA without that telemetry, an unavailable feedback path, or an incorrect output route; it is not proof of zero RF. Keep the Tune setting conservative because TUNE produces a continuous single-tone carrier while active, unless [Pulsed tune](#pulsed-tune) is on.

For a PA-scaled watts workflow, use **File > Settings... > PA > PA Gain** only when a supported PA profile is offered. Follow that page's bands and gain controls, or [calibrate them into a dummy load](17-hardware-antennas-calibration.md#calibrate-pa-gain-into-a-dummy-load). **Max W** and **Use Max** there are grayed out and do not limit power; to cap power, set a [limit on each band](#limit-the-power-on-each-band). The profile's maximum-watts setting is what permits a drive control to be interpreted on that scale; it is not a power measurement by itself. The [hardware chapter](17-hardware-antennas-calibration.md) covers **Watt Meter**, **PA Values**, and calibration controls. If no supported profile is active, keep describing RF Power and Tune Pwr as drive and use an independent station meter for actual watts.

### Limit the power on each band

You can set the most **RF Power** and **Tune Pwr** send on each band.
Every band starts with no limit, and a limit can only lower power.

1. Tune the transmit slice to the band.
2. Right-click the **RF Power** or **Tune Pwr** slider and open
   **Limit on 20m** (the menu names your transmit band).
3. Choose **Off**, **At the slider's place** or a value from the list. On a
   Hermes Lite 2 the values are in dB, as its sliders are.

A red mark on the slider shows the limit. You can drag the slider past it,
but the power sent stops at the mark, and the number shows what is sent. A
new limit on the transmit band takes effect at once, on the air too.

**File > Settings... > Transmit > Power** lists both limits for every band
under **Power Limits**. In a remote window these are the Core's limits,
and changing them, or the tune power, needs permission to transmit. A Core
that has not been updated grays them out with the reason. There is no
limit for a frequency outside the listed bands.

Which limit applies to TUNE and 2-Tone follows their drive source. **Use
Drive Slider** takes the RF Power limit, **Use Tune Slider** takes the Tune
limit, and **Use Fixed Drive** takes neither, so TUNE and 2-Tone on fixed
drive ignore the limits. During a PA gain calibration
the Tune limits cannot be set, and **Tune Pwr** shows the highest power the
run goes to on that band, not the power of each step.

## Choose the TUNE drive source and transmit attenuation

Open **File > Settings... > Transmit > Power** while receiving. In **Tune**,
choose the **Drive Source** intentionally:

| Choice | Value used for TUNE |
| --- | --- |
| Use Drive Slider | The current RF Power drive. |
| Use Tune Slider | The saved Tune Pwr for the transmit band. |
| Use Fixed Drive | Fixed Tune Power on this page, using the radio's displayed scale. |

Only this page chooses the source. Moving the TX applet's **RF Power** or
**Tune Pwr** slider changes that slider's value, never the source, in a local
window, a remote window or the phone. During TUNE the slider the source does
not use is grayed, with a tooltip saying where the source is chosen; during the
two-tone test the same applies to the two-tone source. Both sliders keep a
value per band, so recheck the Tune group's radio button and value before a
test, especially after a band change. A remote
window uses the Core's permitted tune settings and readbacks; a refused edit
must be resolved before assuming the new drive is in effect. The separate
**TX TUN Meter** selector is not a working meter-routing control in this build.
Use the implemented meter readouts rather than relying on that selection.

The **Power** group also has **Max Power (W):**, which writes the same transmit
drive setting as RF Power. Its caption does not establish measured watts.
**ATT on TX** enables transmit-time receive/feedback attenuation, and
**ATT on TX (dB):** supplies its value. The allowed minimum is radio-specific;
the page obtains the connected radio's range. **Force ATT on Tx to 31 when
PS-A is off** applies the offered forced-attenuation policy. These are shared
radio settings, not microphone gain or a reduction in PA output drive.

Record the present attenuation and policy before editing, then set only values
established for the connected receiver/feedback path. Confirm the readback and
PureSignal feedback indication during the controlled test. With automatic
feedback attenuation active, a changing attenuation readback can be the
controller's adjustment. If feedback worsens, unkey and inspect the path and
policy; raising RF drive is not the remedy for a receiver attenuation problem.

### Pulsed tune

In **File > Settings... > Transmit > Power**, tick **Pulsed tune** in the
**Tune** group, and **TUNE** sends short pulses instead of a steady carrier. It
starts off. The power in each pulse is your tune power, under the Tune limit
for the band, but the average is much lower, so an amplifier or a tuner stays
cooler while you adjust it.

Set **Pulses per second** (1 to 50, starts at 10), **On time** (1 to 99 %,
starts at 25) and **Ramp** (1 to 100 ms, starts at 9). The line below says
whether the pulse fits. If it does not fit, or the on time is too short for
your radio to read the SWR, TUNE sends a steady carrier and the line says why.
A change takes effect the next time you press **TUNE**.

While TUNE sends pulses, the button reads **PULSING...**. The watts and SWR
shown are those of the pulse; a wattmeter that shows average power reads much
lower. PA Gain Calibration always uses a steady carrier. In a remote window the
setting belongs to the Core, and an older Core grays it out and says to update
it.

**SWR protection starts off.** On the same page, **Enable Protection SWR >**
lights the warning, and the power drops only with **Reduce Pwr if protected**
ticked too. It acts on the pulses as it does on a steady carrier, though it may
take a few pulses. If **Ignore when Tune Pwr <** is ticked, it does not act
below that power.

**TUNE can go steady by itself** so that SWR protection still sees a bad
antenna. It does this only when protection is on and could act, and your
radio's power readings are too slow or too smooth to show the pulses, or stop
arriving. The button then reads **TUNING...**, and the next press of **TUNE**
tries pulses again. With protection off, or at a power too low for it to act
on, TUNE keeps pulsing.

TUNE sends pulses when you start it, from the button or with a key,
controller or CAT command. When a Tuner Genius XL starts
a tune cycle, or a tuner or amplifier asks NereusSDR to tune the way it asks a
FlexRadio, it gets a steady carrier and the button reads **TUNING...**. If a
Tuner Genius XL starts to tune while your own TUNE is pulsing, that TUNE stays
steady until it ends. An HF-Auto does not start TUNE: it tunes on your carrier
and sees the pulses. If it cannot find a match on them, turn **Pulsed tune**
off before you start it.

Pulsed tune has not been keyed into a dummy load or an antenna. One rare gap
is known: with the tune power set to 5 W or less, on a radio that really sends
more and reads its power very seldom, TUNE can keep pulsing where a steady
carrier would have tripped SWR protection.

## Configure and run a two-tone test

**2-Tone** starts a transmitted test signal. Configure it while receiving in
**File > Settings... > Test > Two-Tone IMD**. This page edits shared transmitter
settings; in a remote window a Core/version/permission refusal can prevent an
edit. These controls do not themselves start the generator. Two-tone settings are one setting for the radio: saving, loading or switching a TX profile does not store or change them.

| Control | Meaning and interaction |
| --- | --- |
| Freq #1, Freq #2 | Tone frequencies in Hz, each −20,000 to +20,000. Choose frequencies appropriate to the intended mode and measurement bandwidth. |
| Defaults | Sets only the two frequencies to 700 and 1900 Hz. Other test settings remain as shown. |
| Stealth | Sets only the frequencies to 70 and 190 Hz. It does not make a transmission silent or exempt it from normal keying gates. |
| Level | Generated audio level, −96 to 0 dB. This is separate from RF drive. |
| Drive Power Source | Drive Slider uses RF Power; Tune Slider uses the transmit band's tune value; Fixed uses Drive Power (Fixed mode). This choice is separate from the TUNE source above. |
| Drive Power (Fixed mode) | Fixed two-tone drive percentage, 0 to 100, used only with Fixed selected. |
| Pulsed two-tone | Chooses the pulsed test instead of continuous generation. It is still a keyed RF test. |
| Invert for LS Modes | Negates both tone frequencies for lower-sideband modes, reversing their signed audio-frequency direction. |
| Freq #2 delay | Delay before the second tone is enabled, 0 to 1000 ms. |

1. Confirm the correct TX slice, supported mode, TX holder and established
   antenna/load/PA measurement path. Finish any TUNE operation and check receive
   state. Set the test's audio level and selected drive source conservatively
   for that station; a quiet microphone meter does not indicate a quiet test.
2. Reopen the page if needed and confirm both tone frequencies, level, source
   and drive value. Defaults and Stealth leave drive and mode flags intact.
3. Press the TX applet's **2-Tone** button, the PureSignal applet's **2-Tone**
   button, or the Bench's **Two-tone** toggle. The controller starts the generator and requests MOX. Observe the
   active button and actual transmit/protection indications. If keying is
   refused, read the reason and verify that the generator returned to off.
4. Read the intended spectrum/IMD, power/SWR and feedback measurements during
   a brief test; for IMD on the display, have **Show 2Tone measurements** and
   **View > Display duplex (DUP)** on before step 3, see [Read two-tone measurements on the
   display](18-puresignal-diversity.md#read-two-tone-measurements-on-the-display).
   For a correction, follow [Single Cal](18-puresignal-diversity.md#calibrate-and-apply-a-correction).
5. Press the active test button again to stop. Confirm the generator and MOX are
   off and receive returns. Fixed mode restores the previous ordinary drive on
   stop; verify that value before returning to speech operation. Recheck the
   station state after a timeout or fault instead of assuming a test restarted.

## Listen to the transmit audio monitor

In the desktop **TX** applet, choose **SPEAKERS** or **PHONES**, set **Mon
Vol:** to a comfortable level, then enable **MON** for a controlled transmit
check. This selector and volume route the monitor to this computer's output;
they do not change RF drive. MON is off when NereusSDR starts. Check that the
radio is actually keyed before judging silence, and check the selected output
and its local volume if MON is silent. With **PHONES** selected, no open
headphone device means no audible monitor. Turn MON off after the check to
avoid unexpected audio or feedback.

To hear your processed audio without transmitting, use
[TX Audio Check](09-tools.md#read-the-eq-spectrum-and-check-the-microphone-off-the-air)
in the TX equalizer. It never keys the radio, and transmit is blocked while it
runs.

Keep the evidence distinct: **Test Mic** is local capture before transmit;
the TX applet **MON** is a local listen to audio during transmit; TX mic/ALC
meters show only the values that the connected radio/Core supplies; and an
independent receiving station is needed to verify the received signal. None
of the first three alone establishes over-the-air audio quality.

With PureSignal on, MON plays your audio from before the correction that is
added for your amplifier, so it sounds as you meant it. In AM and FM you hear
your audio itself. This changes only what you hear and record, not what is
transmitted.

## Make a brief voice transmission

1. Confirm the correct Core/radio and TX slice. Confirm the selected mic source and, for PC Mic, a successful **Test Mic** indication.
2. Confirm the intended antenna and radio/PA path in the hardware setup, then inspect the protection and inhibit indicators. For a shared station, confirm this device holds TX.
3. Set RF drive conservatively and enable the TX applet's monitor only if needed. Confirm the radio is in a voice mode and its TX filter is appropriate. For receive-to-transmit passband matching, use the one-time **Match RX**/shift-click action described in [Voice processing and profiles](14-voice-profiles.md); it copies the current RX filter to TX and does not maintain continuous follow.
4. Press **MOX**. The button turns red while manual transmit is requested. Speak briefly and observe the mic/ALC, forward-power, and SWR indications that your radio provides.
5. Press **MOX** again to unkey. Confirm the red state clears and receive audio returns. If the red state or transmit holder remains, do not close the window as a substitute for unkeying; inspect the active PTT state and Core indication.

In the RADE modes, **Mic Gain**, **TX EQ** and the leveler shape your voice before it is encoded, and the **MIC**, **EQ** and **Leveler** meters show your voice. The encoded signal goes out at one fixed level: mic gain does not change your power, and **RF Power** is the only control that does. **ALC** and the power meter show the encoded signal. See [Shape your voice in the digital voice modes](14-voice-profiles.md#shape-your-voice-in-the-digital-voice-modes).

**NORA V2**, **PACE V1** and **MONDRIAN** treat your voice and your power the same way. A few more things to know about transmitting in them:

- **Wait for the mode to start.** Choosing one of these modes loads its model, which takes a moment. If you key before it is ready, the Core refuses with "NORA V2 is still starting." (or the name of the mode you chose) and does not transmit. Key again. If the model file is missing or damaged, the Core says so instead.
- **The radio stays keyed for a moment after you let go**, so that your last word, your callsign and the mark that ends the transmission all go out. It unkeys as soon as they have: always within two seconds in PACE V1 and within one second in the other modes. Stop still ends the transmission at once.
- **Your callsign and grid square go out with your voice.** They are the ones in Spot Hub's **Settings**, and they are sent whether or not you report to any website. With no callsign saved, none is sent.
- **Some callsigns do not fit.** None of the three modes can send a prefix such as W4/KG4VCF, and NORA V2 and MONDRIAN cannot send a suffix such as KG4VCF/P. Your voice is then sent without a callsign, so say it on the air.

For a single-tone check, press **TUNE** instead of MOX. The button changes to **TUNING...** while the carrier is active; press it again to stop. TUNE is not a voice test and should be used only into an appropriate antenna/load system with station precautions. The TX applet's **2-Tone** control is a separate keyed measurement path, configured as described below. PureSignal uses that test path in [PureSignal and diversity](18-puresignal-diversity.md). **VOICE**, beside TUNE and MOX, sends a recorded voice message; see [the voice keyer](21-recordings.md#the-voice-keyer). Keying while a recording plays sends that recording instead of your mic; see [Send a recording on the air](21-recordings.md#send-a-recording-on-the-air).

## Configure the transmit protection readback

Open **File > Settings... > Transmit > Power**. SWR protection has two switches, and both start off. **Enable Protection SWR >** turns on the high SWR warning; **SWR Limit** sets its threshold. On its own it lights the warning and leaves the power where it is, unless you move a power control while still keyed. **Reduce Pwr if protected** makes the power drop when protection trips, so tick both if you want the radio protected. **Ignore when Tune Pwr <** and **Tune Pwr (W)** specify whether SWR protection is ignored below the selected Tune power. That option disables SWR protection during low-power Tune; use it only when that is the intended station policy. Protection releases when you unkey, so the next key starts at full drive. With **Enable Protection SWR >** ticked, an open antenna during a transmission other than TUNE drops the key (not on the ANAN-8000DLE) and shows **High SWR condition detected. Please check your antenna connection.** A microphone PTT or VOX key still held at that moment stays off until you release it; a CAT or TCI program, or a fresh key from another source, keys normally. Find and fix the antenna fault before keying again. These controls apply immediately and affect the Core's protection behavior, including from a remote desktop when the Core offers the setting.

In the same **Power** page, **External TX Inhibit** contains **Update with TX Inhibit state** and **Reversed logic**. Enable monitoring when the connected radio's external inhibit input is wired and intended to control the TX gate. Reverse logic only when the hardware's asserted/deasserted levels require it. Confirm the resulting inhibit state in the TX readiness indication before keying. Do not mask an inhibit by changing logic as a troubleshooting guess.

Open **File > Settings... > General > Options > Time Out Timers** to review station key timeouts. **MOX** sets a maximum duration for MOX and other radio/computer keys. **Ping** stops MOX if the configured host cannot be pinged for the selected interval; choose a host that this station can reliably reach, since a blocked ICMP path can unkey a healthy RF link. The **Def** button restores the displayed default ping host. **Phone and iPad** sets the separate timeout for mobile transmissions. These timeout values are Core/station settings, apply immediately, and are evaluated from key-down. Choose limits that suit the station, then verify the enabled state and seconds readback. A timeout ending TX is a protective unkey; inspect the corresponding timer and network condition before keying again.

The **General > Options** page also includes **Prevent TX'ing on a different band to the RX band**. When enabled, it can block a TX slice whose band differs from the receive band; confirm both slice bands before changing that station-wide policy. **Receive Only** is a broader station mode that disables TX controls. Turning off a safeguard merely to clear a refusal can permit an unintended transmission, so first identify why the current selection violates the policy.

If a TX inhibit, high SWR condition, PA fault, band protection, receive-only setting, or shared transmit lock prevents keying, read the status message beside the blocked control. Check the physical antenna/load and accessory interlock first, correct the identified station condition, and then confirm the blocker clears. A red/disabled button is not a request to bypass a protection. Some protection and radio settings are unavailable while transmitting or while another Core operation is in progress; unkey and wait for the stated operation to finish.

## Set receive-only mode, region and link-loss behavior

Open **File > Settings... > General > Options** while the station is receiving.
These choices affect the Core/radio, including requests from a remote window.

- **Receive Only** disables transmit functionality. To re-enable TX, clear it
  and read **Warning: Enable Transmit?**. **No** keeps receive-only mode;
  **Yes** requests transmit capability again. A receive-only hardware kit keeps
  the box checked and locked with its reason. Recheck the box and TX readiness;
  clearing a software choice cannot add a physical transmitter.
- **Region** selects the region policy used by the transmit gate. Choose the
  station's actual location from the list, then check the selected readback
  and any transmit refusal. It does not rename a radio or change the phone's
  display-only band-plan size. On-air or unsupported Core state disables the
  choice and explains why; return to receive or update the Core as indicated.
  A region selection is not a substitute for knowing the station's permitted
  frequencies and modes.
- **Network Watchdog** controls how long NereusSDR waits for incoming radio
  data before treating the radio as lost: On is three seconds; Off keeps
  waiting. On Hermes Lite 2 and newer-network-link radios, the radio's own
  safety timer remains enabled either way. This checkbox is different from
  the Ping transmit timeout. Inspect link diagnostics before changing it;
  disabling it can conceal a stalled receive-data path. An older Core can
  refuse the change and restore the previous check state with an update reason.

**Extended**, on the same Options page, changes the Core's shared extended
transmit policy. In this build it bypasses the software frequency/passband
restrictions and the affected region-specific mode-policy branch. Supported
TX-mode and different-band checks remain in place, along with ownership and
station interlocks. It grants no operating permission and changes no displayed
band-plan presentation.

Set it only for an intentional station policy while off air. The hosting
desktop can hold the edit while another device owns TX; a remote window needs
the Core's supported transmit-setting version and transmit permission. A
disabled checkbox gives that reason. After an edit, check the Core's returned
check state and any refusal; a reverted check means the policy did not change.
Restore the previous state when ending the intended extended-policy session.
An old saved per-computer Extended value is not the active Core policy.

No radio transmits above 61.44 MHz, with **Extended** on or off: a key there is
refused with **This radio does not transmit above 61.44 MHz.**

If you tune past a band edge while transmitting, or XIT, a wider transmit
filter or a mode change takes you past it, the transmission ends before the
change reaches the radio and you see the same reason as for a key pressed
there. With **Extended** on you can pass the edges it lets you key past. Tuning
straight into another allowed band keeps you on the air, and that band's power
is set when you let go. A remote window shows the reason too, and its **MOX**,
**TUNE** or **2-Tone** button goes dark. That needs the Core and the window
updated.

After any request, use the accepted check/selection and readiness state as the
result. A reverted value or displayed refusal means the requested policy has
not become operative. After a link-loss event, wait until the radio is
connected again and recheck before trying to key.

## TX applet control map

[![TX applet in receive showing power controls, TUNE, MOX, monitoring, processing, profile and transmit filter](images/desktop-tx.jpg)](images/desktop-tx.jpg)

Figure 4. The TX applet while receiving: **RF Power** (1), **Tune Pwr** (2), **TUNE** (3), **MOX** (4), monitor output and volume (5), processing (6), profile selector (7), and **TX BW** (8). Neither MOX nor TUNE is keyed in this capture. The displayed values are not recommended starting levels.

**AMP**, beside **TUNE**, lets the pins you ticked for an amplifier switch. It keys nothing. It is not in the capture above; see
[Switch an amplifier with AMP](17-hardware-antennas-calibration.md#switch-an-amplifier-with-amp).

While [Pulsed tune](#pulsed-tune) sends pulses, **TUNE** reads **PULSING...**.

**Show audio stage lights**, in the applet's **⋯** menu, adds a row of five
lights under **LEV**, **EQ** and **CFC**: LEV, EQ, CFC, COMP and ALC. It is
off by default, and each window keeps its own setting. While you transmit,
each bar shows that stage's level from -50 to 0 dBFS. A dimmed name over a
dashed outline means the stage is off. A full red bar with **!** after the
name means 0 dBFS or more: too loud. Point at a light to read it in words, or
click the row to open [Audio Chain](09-tools.md#trace-audio-levels-on-the-desktop).
The lights only show; they change no audio or drive. They work in a remote
window. A Core too old to send the levels grays the choice out with the
reason. A **TX Chain** block you add to a container on its own has no lights.
