# Operate from an iPhone

The native app is available through the
[public TestFlight preview](https://testflight.apple.com/join/61K3p3xn), with installation
separate from the desktop/Core release. These procedures describe the reviewed
native app and retain their documented source and capture baselines.
Use the connected Core's capability/refusal messages; see [build and verification
scope](verification.md) before treating these instructions as release acceptance.

This chapter assumes the iPhone is connected to the intended Core and the band is live. The phone shows the Core's panadapter and offers receive, tuning, and voice-transmit controls. The controls are arranged for touch, but each change still has an owner: many settings belong to the selected slice at the Core, while navigation, display presentation, and audio routing belong to this phone.

The tab bar is ordered **Panadapter**, **Modes**, **Tools**, **Radio**, **Setup**. With [Driving Mode](#use-the-driving-page) on, **Driving** stands second, after **Panadapter**. Use **Panadapter** for the live band and toolbar; **Driving** for a few large controls and PTT on the road; **Modes** for the selected slice's receive/transmit page; **Tools** for the Core's offered tool list and phone pages such as connection performance; **Radio** for Core/link status, radio telemetry, accessories, and radio menu pages; and **Setup** for ownership-marked settings. Each tab has its own navigation stack. A tool or setup page may have a back control that returns to its parent list.

## Know the band screen and its panels

In portrait, the band occupies the screen below the toolbar. The toolbar contains the **RX panel** button at left, **Sound**, active-slice selection, **Pan 1**, **Display**, the link chip, and the **TX panel** button at right. RX and TX panels slide over the band from opposite sides; opening one closes the other. Sheets such as **Pan 1** and **Display** also overlay the band and close when tapped again. In landscape the controls sit across the wide screen around the Core name and link; use the visible labels when their position shifts.

On iPad, the tabs show icon and name. RX/TX applets have a dedicated region rather than sliding drawer buttons. In portrait, the band spans the upper area and the **S-meter**, **RX**, and **TX** applets sit in columns below. In landscape, the band occupies the left side and those applets share a column on the right; the toolbar's corner control collapses or restores that column. The Panadapter toolbar still provides **Sound**, slice selection, **Pan 1**, **Display**, and link state. Select the visible **RX** or **TX** applet for those controls; PTT stays with the transmit controls. If an iPad is in a narrow multitasking window, it uses the phone layout. Turning the iPad changes layout, not receiver ownership or tuning scope.

Tap the link chip for connection and performance details under **Tools**. It is useful when the display freezes or response feels delayed: distinguish a lost connection from a live connection with a slow path before changing radio settings.

| Control | Opens or changes | Scope and readback |
|---|---|---|
| RX panel | Quick AF Gain, AGC, filter, noise and squelch for the active slice | Slice settings from the Core; the panel title shows the active slice letter |
| Sound speaker | Local audio route/mute controls | This phone; speaker icon indicates mute and its panel stays over the band |
| Slice button | Chooses the next active slice | Changes which slice the RX panel and Modes controls edit |
| Pan 1 | Band picker, add slice/notch, extended view | Core-described band and slice operations; unavailable items explain why |
| Display | Spectrum, waterfall, display extras and CTUN | Many presentation controls are this phone's Pan 1 state; Sizing, FFT size and Hz/bin change Core display settings for all devices, and Sizing (Auto, Hz/bin, or Fixed) decides which of the other two can be changed (in Auto, neither) |
| TX panel | Quick transmit controls and status | Transmit belongs to the Core/radio; the panel reports refusals and active transmitter |
| PTT | Check the label. **PTT Tap** toggles this phone's request. **PTT Hold** on the [Roundtable sheet](#read-roundtable-reports-without-retuning) releases the request when you lift your finger. | Look for red **TX** and a timer while keyed, or a reason if the Core refuses the request |

## Use the Driving page

**Driving** is one page of large controls and PTT for the road. It is off until you turn it on: open **Setup > General > Navigation** and switch on **Driving Mode**, the first row. The **Driving** tab then appears second, after **Panadapter**. See [turning on Driving Mode](20-phone-preferences.md#turn-on-driving-mode).

Keep your attention on the road, and set up what you can before you drive.

### The road page

| Part | What it shows and does |
|---|---|
| Top row | The slice button (slice letter and an arrow), the mode button (mode and an arrow), the link dot, the lock and **Settings** |
| Frequency | The slice's frequency, as large as fits. Tap it to open the tuning wheel. |
| Meter | A signal bar from S1 to 60 over S9 with a peak mark, and the reading. Choose its units at **Setup > Display > Multimeter**, **Display units**; S-units are shown whole here, with no decimal. |
| Band view | About 50 kHz of spectrum over its waterfall. Your frequency stays on the center line, in the slice's color, with the passband shaded. |
| Six buttons | Tune down, band, tune up; volume down, mute, volume up |
| **PTT** | The rest of the page. It reads **PTT** and **Tap · slice A**, naming the slice in view. |

With the phone sideways, PTT fills the right edge, the meter sits beside the frequency and the six buttons make one row. On an iPad the same page is larger. The road page never scrolls.

While this phone transmits, whether by **PTT**, VOX, CW or a voice message, the meter shows transmit power and SWR, PTT turns red with **TX** and the clock, and the **TX** pill with **Stop** takes the place of the link dot, lock and **Settings**. **Stop** and a tap on **PTT** both end the transmission. Tuning, the band view, band, mode and slice are grayed. Volume and mute still work.

### Tune

Every way of tuning on this page lands on a whole step. From 7.236.400 with a 1 kHz step, up goes to 7.237.000 and down goes to 7.236.000. The **Touch** settings for the Panadapter do not apply here.

- **Arrows:** one step for each press. Hold one to repeat.
- **Drag the band view:** the band moves with your finger, so dragging left tunes up.
- **Tap the band view:** tunes to the step nearest your finger. With no band picture a tap does nothing.
- **Tuning wheel:** tap the frequency. The wheel takes the place of the six buttons, and the frequency digits roll as you turn it. Rolling left tunes up, unless **Reverse dial direction** is on. A flick coasts on for a short way. **Step** opens the list of tuning steps.

The wheel closes when you tap **Done** or the frequency again, after 4 seconds without a touch, when you lock the page, or when this phone transmits. It does not close on that timer while VoiceOver is running.

The wheel and a drag give a light tick on each step and a firmer bump on each tenth step. A tap that tunes, and the lock going on or off, give one bump. The arrows give none. The [dial haptic switches](20-phone-preferences.md#choose-a-tuning-dial-and-touch-behavior) apply.

Nothing you do on this page changes the Panadapter's zoom, except opening a band that was saved with a zoom of its own: the Panadapter then shows that zoom, as it does when you change band there. If the band view says that the picture is paused to save data, or that there is no picture from the Core, a tap on it does nothing. You can still drag it to tune, and the rest of the page still works.

### Band, mode, volume and slices

- **Band** opens one large button for each band the Core offers, with the current one lit. Another band opens that band. The lit one only closes the page.
- **The mode button** opens **Mode**, with one large button for each mode the Core offers and the current one lit. Another mode changes the slice in view and closes the page. The lit one only closes the page. Changing mode does not move transmit. The button is grayed on a slice you only listen to. An asterisk marks an experimental mode. On an older Core, NORA2, PACE and MONDRIAN are grayed with a note to update the Core.
- **Volume** moves the slice's AF gain by 5 a press and repeats while held. On a slice you only listen to, it moves your own listening level.
- **Mute** silences this phone only. The button turns amber and reads **Muted, Tap to hear**. Volume up also unmutes; volume down does not.
- **The slice button** opens **Switch slice**, with a large tile for each slice this phone controls, showing its letter, frequency, band and mode. Tap one to bring it into view. Switching slices does not move transmit.
- **+ New slice** adds a slice, puts it in view and opens the band page so you can choose its band. At the radio's slice limit it is grayed, with the reason.

### Use PTT

The whole **PTT** area is the button. Tap once to transmit and again to stop. A swipe across it does nothing.

PTT transmits on the slice in view. If transmit is on another slice, the app moves it first, and it stays there afterward.

| When you tap | What happens |
|---|---|
| This phone is transmitting | It stops. This always works, locked or not. If VOX or CW keyed the radio, the tap stops that transmission, and VOX stays on. |
| The Core's voice keyer is sending your message, or waits to repeat it | The tap stops the message and takes the radio off the air. Nothing new transmits. |
| You only listen to the slice in view, or there is no slice | Nothing transmits, and the page says why |
| Another device has transmit | The app asks whether to take it, or says why it cannot. Taking it does not transmit; your next tap does. |
| This phone has transmit, or nobody has | It takes transmit if needed, moves it to the slice in view, and transmits |

VOX still keys the slice that has **TX**, which may not be the slice in view.

The first **PTT** on a slice after you open the app checks with the Core first, and so does a tap after transmit may have moved. **PTT** reads **Moving to slice B** meanwhile. From your tap to on the air there is a limit of 2 seconds, the microphone included. If it runs out, nothing transmits and the page says why, such as **Transmit did not move to slice B. Tap PTT to try again.** A second tap, another slice in view, leaving the **Driving** tab or the app, opening the band, mode, slice or step page, a lost link, or another device taking transmit also cancels it. If the Core refuses, the page shows the Core's words.

### Lock the page

Tap the padlock to lock. Tuning, the wheel, the band view, band, mode, slice, **Settings** and the tab bar are grayed. **PTT**, **Stop**, volume and mute still work. To unlock, hold **Hold to unlock** for 0.8 seconds; it fills while you hold it. With VoiceOver, one action unlocks.

The lock stays on while the screen sleeps, while you use another app and through a lost link. It is off when the app starts. It is not the slice's own lock.

### Driving settings

**Settings** holds what you change less often. Each row has a large **−** and **+**; hold one to repeat. You can also drag along a level's bar: the value moves by as far as you drag, and a tap on the bar changes nothing. **Noise**, **RX width** and **RF Power** are the largest.

| Row | What it changes |
|---|---|
| **Noise** | **NB**, **ANF** and **SNB** switch directly; **NR** opens a large list of noise reductions |
| **RX width** | The next narrower or wider filter preset for the mode |
| **RF Power** | A twentieth of the range, up to the band's power limit |
| **Step** | The slice's tuning step, through the Core's list |
| **AGC-T** | The AGC threshold by 5; **AUTO** lets the Core set it |
| **Mic gain** | The Core's mic gain by 1 dB |
| **Tune Power** | A twentieth of the range, up to the band's power limit |
| **TX width** | The TX filter's high edge by 100 Hz; **= RX** copies the receive filter |
| **VOX** | The **VOX** button switches it; − and + change the level by 2 dB |
| **Anti-VOX** | The **Anti-VOX** button switches it; − and + change the gain by 2 dB |

A grayed row's reason is written below the last row. **Done** returns to the road page, and **PTT** stays at the bottom, or at the right when the phone or iPad is on its side. A larger phone held upright shows all ten rows; a smaller screen scrolls. These are the same settings as on **Modes** and the **TX panel**.

## Tune and select a slice

Start on **Panadapter** with the desired band visible. Each owned slice has a colored flag with its frequency and information; folded tags identify flags crowded together. A foreign slice is a read-only label until this phone is granted control.

1. Tap the intended slice flag or folded tag. The toolbar's slice control and the RX panel title identify the active slice. If the slice is foreign, use its offered **Take control** action and follow [the shared receiver procedure](08-shared-core.md).
2. Drag the flag or its passband horizontally to tune that slice. The frequency follows the finger and lands on the slice's tune step. A drag on empty band pans the displayed spectrum and waterfall without changing slice frequency. A drag that reaches outside the receiver's current window can ask the Core to move the window; read and accept or cancel that request based on impact to other listeners.
3. Tap the frequency on a flag to open **Frequency for slice**. Enter digits, choose **MHz** or **kHz**, and tap **Tune to**. The Core's refusal appears under the entry and the pad stays open; correct the value or cancel. A configured pop-up knob changes what a frequency tap opens, so use the dial interaction instead when enabled.
4. Tap the step readout on the flag to open the tune-step menu and choose a step. Each slice keeps its own step on each band. A tuning dial's own step button opens the same kind of step choice.
5. For a coarse view change, pinch if **Pinch to zoom the band** is enabled or use the **−** and **+** controls at the lower right of the waterfall. Minus widens the view; plus closes in. The controls are deliberately placed away from the lower-left PTT area. The band keeps the zoom you set by hand across launches. A zoom made while transmitting sets only the transmit view.

To choose what a flag's level shows, open the flag's **...** menu, tap **S-meter**, and pick **Peak**, **Average** or **Max Bin**. Peak is the default, as on the desktop; any other choice puts an **AV** or **MAX** tag beside the level. The choice is this device's S-meter **RX Mode**, so every flag follows it, and on an iPad the S-meter applet changes with it. It never changes a desktop window. **Max Bin** is disabled, with its reason, while this device is not drawing the slice's pan or the passband is outside the shown span.

Tap/drag behavior is configurable under **Setup > General > Navigation > Touch**. **Drag a flag to tune** changes the flag/passband drag behavior; a drag on empty band pans the view. **Tap to tune on the band** tunes the active slice at a tapped frequency. **Double-tap action** selects **Tune**, **Center**, or **None**. **Snap tap-to-tune to step** rounds a tap to the nearest slice step when tap-to-tune or double-tap Tune is enabled. These settings apply to this phone.

### Read a digital voice slice's flag

While a slice is in **RADE**, **NORA2**, **PACE** or **MONDRIAN**, a row under
the flag's level shows, from left to right:

- the callsign of the last station received, or the mode's name until there is
  one: **RADE**, **NORA V2**, **PACE V1** or **MONDRIAN**;
- a dot, filled while the slice is locked to a station and yellow when the
  signal is weak;
- the signal to noise in dB, and how far off frequency the station is in Hz.

**---** means that nothing is being received. The row reads **off** when the
mode could not start, with the reason under it. In the three newer modes, a line
can also say that the mode cannot send your callsign, for example "NORA V2 cannot
send your callsign." Your voice still goes out.

### Switch to the digital voice mode you hear

On a slice in USB, LSB or a digital voice mode, the Core names the digital
voice mode it hears when it is not the one the slice is in: RADE V1, RADE V2,
NORA V1, NORA V2, PACE V1 or MONDRIAN. A line under the slice's flag says, for
example, **NORA V2 heard**. Nothing switches by itself.

1. Tap **Switch** to put the slice in that mode on the same dial and sideband.
2. Check the mode on the flag and listen.

After the signal ends, the line turns gray and counts, for example **NORA V2
12 s ago**, for 30 seconds. You can still tap **Switch**. Tuning, changing the
mode or transmitting clears the line at once.

When the mode cannot be chosen, **Switch** is gray and the line says why.
NereusSDR does not have NORA V1 yet. NORA V2, PACE V1 and MONDRIAN are on USB
only, so they cannot be chosen from LSB. A slice another device controls keeps
its mode until you take control.

The line sits under the flag. On a short screen held sideways it moves to the
side, to stay clear of PTT. A flag folded to its one-line tag has no line: tap
the tag to open the flag.

**Show Digital Voice Modes Heard**, under the modes on the **Modes** page, turns
this on or off. It is the Core's setting, so it counts for every device on that
Core. On an older Core it is grayed and says "Update the Core to use this."

## Read Roundtable reports without retuning

Open **Tools > Roundtable** to check the station's connection. Before
starting the service, review [what Roundtable shares](16-spots-reporters.md#start-roundtable).
The first choice between **Go live** and **Stay hidden** applies to the
station.

1. On **Panadapter**, tap the [**Roundtable** line in the active slice flag](images/iphone-roundtable-initial-original.png).
   The line shows the current talker when known. The sheet lists stations
   on your frequency. The tune button stays hidden here.
2. On iPhone, tap a triangle along the bottom of the frequency scale to
   inspect another frequency. If several are close together, choose one
   from **Roundtable frequencies**. Check **Viewing, not tuned** and
   the offset from your slice. Your receiver stays where it was. You can
   read the messages, but posting requires a slice tuned to that frequency.
3. Tap **Back to my slice** to return to your reports. Choose **Tune slice A
   here** only if you want to move receiver A. The button names the active
   slice.

[![Slice A stays on 7.236.400 while the Roundtable sheet shows a station 11.4 kHz lower and offers Back to my slice or Tune slice A here](images/iphone-roundtable-viewed-original.png)](images/iphone-roundtable-viewed-original.png)

*The report is for 7.225 MHz. The flag above it still shows 7.2364 MHz. This iPhone simulator uses sample stations and an empty waterfall.*

On a frequency marked **Digital voice**, each station's mode follows its
callsign: **RADE V1**, **RADE V2**, **NORA V2**, **PACE V1** or
**MONDRIAN**. **FreeDV** means the station has not said which one it is in.
On the band, the talker's mode is under the callsign.

Where Roundtable says **Unknown** and your radio decoded the caller, you see
that callsign and mode, only on your own station's screens. The gold mark
stays, because that station is not signed in to Roundtable.

When the talker is in a mode your slice does not hear, the button at the
bottom reads, for example, **Switch slice A to NORA V2**. Tap it to change
your slice's mode, and its frequency if the talker is on another one. It does
not key the radio. The button is there on your own frequency too, and goes
away once your slice hears the talker's mode. While it is grayed, the line
under it says why, such as **Slice A is locked** or **Update the Core to use
NORA V2.**

Drag the handle at the top of the sheet to set its height. This device
remembers where you left it. Tap the handle to switch between that height
and the full sheet. As the sheet rises, [**LIVE** and **SAVE** move up
together](images/iphone-roundtable-own-original.png) while there is room.
If the waterfall gets too short, [both buttons disappear](images/iphone-roundtable-raised-original.png).
Lower the sheet to see the buttons and any hidden flags or markers again.
Tap **×** to close the sheet.

Check the **PTT** label before touching it. **PTT Hold** beside the message
box is a press-and-hold control. Closing the sheet returns to the regular
band controls.

On iPhone, close the sheet and leave room on the waterfall for reports. With
Roundtable live and your station visible, **HEARD BY** lists the stations
reporting your transmission and their readings. **Waiting for reports**
means no fresh reports have arrived. A plus count shows how many more
reports there are than the screen can fit.

After you release PTT, **LAST TX** holds those readings for five seconds.
The countdown shows how long they will stay on screen. Tuning, zooming,
switching slices or keying again clears the previous readings. If nobody
reported your transmission, there is no **LAST TX** panel.

On iPad, tap **Roundtable** on the slice flag to bring its applet into
view in the applet column. With the column hidden, a service that supports frequency
reports opens a [panel over the band](images/ipad-roundtable-panel-original.png).
An older service can show the phone sheet instead. The linked example uses
the same sample stations in the iPad simulator.

## Use the dial or thumbwheel

Open **Setup > General > Navigation**. Under **Tuning dial**, choose one of the listed choices:

| Choice | Touch behavior |
|---|---|
| **Off** | Tune by dragging or tapping the band |
| **Knob on the waterfall** | An on-screen dial stays by the waterfall, opposite the PTT side |
| **Pop-up knob** | Tapping a flag frequency raises a larger knob |
| **Thumbwheel** | A flat wheel runs along the bottom of the waterfall |

The step is selected on the dial itself. Each slice retains its own step for each band. When a dial is enabled, the flag-frequency tap opens that dial rather than the frequency number pad. Turn or drag the dial according to its gesture, watch the flag frequency, and listen for the tuned signal before continuing. **Haptic tick on each detent** and **Firmer bump on each whole kHz** provide touch feedback; **Reverse dial direction** reverses rotation. These haptic/direction options are disabled while the dial is Off, unless [Driving Mode](20-phone-preferences.md#turn-on-driving-mode) is on.

## Change receive settings in Modes

Tap **Modes** in the tab bar. It is a single vertically scrolling page, arranged as slice selector, **Mode**, **Filter**, **Front end**, **AGC**, **Noise**, **Audio**, **RIT / XIT**, **DIG / RTTY**, and **Transmit**. Confirm the slice letter and frequency near the top before editing. Changing the active slice changes the settings being shown. Each setting is read from and written to that slice at the Core; a bottom notice reports a refusal.

| Section/control | What it does | How to confirm |
|---|---|---|
| **Mode** | Selects among modes the Core lists for this slice. **RADE2-U**, **RADE2-L**, **NORA2**, **PACE** and **MONDRIAN** have an asterisk, and a note says they are experimental. RADE2 appears when the Core offers it (the default on updated Cores). NORA2, PACE and MONDRIAN are always listed; an older Core shows them grayed with "Update the Core to use NORA V2." (or the mode's name). See [Use NORA V2, PACE V1 and MONDRIAN](15-rade-freedv.md#use-nora-v2-pace-v1-and-mondrian). **Show Digital Voice Modes Heard** names the mode heard on the flag ([details](#switch-to-the-digital-voice-mode-you-hear)) | Selected mode button is lit; filter presets below update for that mode |
| **Filter** presets and **Low/High** | Chooses a Core-listed filter or opens a number pad for an edge | Preset is lit; read both edges after the Core accepts the change |
| **Front end** ATT / S-ATT / A-ATT | Chooses preamp/attenuator behavior; radio-provided preamp, step-attenuation range and antenna choices vary by Core/radio | Read selected button, dB value and antenna; unavailable hardware/features are omitted or explained |
| **AGC** and **AGC-T** | Chooses the Core's AGC mode and threshold; **AUTO** enables automatic threshold control when offered | Lit AGC/AUTO and threshold readout; AUTO may show its selected threshold information |
| **Noise** | Toggles listed noise controls (for example NB, NR variants, ANF, SNB), NNR state and APF where offered | Lit state, warnings/reasons, NNR processing warnings with explicit model/off choices, and any older Core limit; a grayed control names the missing capability |
| **RXL** | The **RXL** button beside **APF** turns the receive leveler on; **RXL (receive leveler)** chooses **Off**, **Auto** or **Custom**, shows **Gain now**, and holds the Custom levels ([details](13-receiver-dsp.md#even-out-station-loudness-with-rxl)) | Lit RXL and the flag's lift figure; an older Core shows RXL grayed with its reason |
| **Audio** | AF Gain, left/right **Pan**, **MUTE**, **BIN** binaural, **SQL** and squelch level; **SPEAKERS/PHONES** select the Core output route | Confirm lit switch, slider readback and audible change; Core speakers/headphones are distinct from this phone's route |
| **RIT / XIT** | Enables receive/transmit incremental offset independently; arrows change by the slice step, value opens numeric entry, **0** clears it | Lit amber RIT/XIT and signed offset; after clearing, value returns to zero |
| **DIG / RTTY** | Provides DIG offset and RTTY mark/shift only where active mode/Core allows them | Read displayed hertz values; inactive controls show an explanation |

Do not assume every Core exposes every control. The phone renders the Core's described page and lists; unsupported or newer-Core settings remain disabled with a reason. The list and ranges may depend on the connected radio. If the Core refuses a write, the bottom notice gives its response; read the value again before continuing rather than assuming the optimistic slider position was kept.

The **RX panel** is a quick subset of the active slice settings: AF Gain, AGC buttons, filter presets and edges, noise controls, NNR status and squelch. It slides in from the left on iPhone. Use **Modes** when you need the complete page, including front-end choices, offsets and the transmit section.

**FX**, on the RX panel and the **Modes** tab, chooses and controls the audio
plugins on the computer running your Core. Tap **FX** to turn it on and off;
with no plugin chosen it opens the list. Tap the line with the plugin's name
under it to open its controls, choose another plugin or **Rescan**. Plugins are
installed on the Core's computer, not on the phone, and a plugin's own window
opens only there. When FX cannot be used, the button is grayed and a line says
why, such as **This Core cannot run plugins for this app. Updating the Core may
help.**

## Pan the view, adjust display, or add a slice

Tap **Pan 1** in the band toolbar. The sheet names Pan 1 and the active slice, and shows a Core-provided band grid. Selecting a band opens it where the slice last was on that band, including its frequency, mode and filter. **Add a slice here** asks the Core for another slice at this pan; it can be disabled when no receiver can be assigned. **Add a notch** adds a notch associated with the selected slice when offered. **Extended view** requests the radio's full visible width around the band; it is available only when the Core describes the control. Read the note under any disabled item for the Core's reason.

Tap **Display** to open the current pan's sheet. The sheet identifies its pan and says that its waterfall/spectrum adjustments are on this phone. Available controls include palette, the waterfall level choice (**Clarity**, **Auto**, **Floor**, **Manual** or **Scale**), **Color gain**, **Black level**, spectrum **Fill**, **Line**, **Spectrum height**, **Top**, and **Range**. Use them to make the trace and waterfall legible on this screen; read the scale and trace after each adjustment. When the Core offers them, **Sizing**, **FFT size** and **Hz/bin** are station-wide Core settings (**Sizing** is **Auto**, **Hz/bin** or **Fixed**, and a control that is not in charge is gray; in **Auto** both are), and the live bin-width readout shows the current result. A change to those settings affects every connected device and can require confirmation. If the Core cannot provide them, the controls are disabled with an explanation. Tap **More display options in Setup** at the bottom for the full grouped page; there the plan choice is Core-wide while plan size and rendering controls are local. See [chapter 20](20-phone-preferences.md) for details.

The sheet also exposes Core-dependent display extras on the band, classic **Peak hold**, **DUP** during transmit when the receiver can stay on the band, and **CTUN**. CTUN shifts the displayed/tuned relationship as indicated by the note beside it; verify the slice flag and receive pitch before using it. **LIVE** returns the display from look-back to current data. Items such as active peaks, noise floor, Clarity or 3D view appear only when the Core/app capability gates allow them. Disabled controls carry a reason; do not infer availability from another Core or from desktop-only pages.

## Route receive audio on the phone

Tap **Sound** from the band toolbar to open its popover without leaving the band. Use it for the local playback route and mute. To make a persistent phone-specific choice, open **Setup > Audio > On this phone**:

1. Under **Play the band through**, select the current route: iPhone/iPad speaker, earpiece when present, or a connected external route such as headphones. Confirm the selection marker and listen to a known signal.
2. Under **Microphone**, choose **iPhone microphone** or **AirPods microphone**. The iPhone microphone keeps AirPods audio playback at full quality; choosing the AirPods microphone makes iOS use phone-call quality in both directions.
3. Under **While you transmit**, **Mute the band while you talk** controls local band playback during transmit. The transmit monitor (MON) plays through headphones only so the speaker cannot feed back into the microphone.
4. If headphones are removed during listening, playback pauses and the band shows an audio notice. When ready to play aloud, tap that notice to resume on the phone speaker. Once playback is running, reconnect/select headphones in **Sound** and verify their route and audible output. Reconnecting a device or selecting its route alone leaves the paused playback waiting for the notice action.

The **Sound** panel also carries two shared speakers, each with a slider and a mute switch. **Radio speaker** (**Mute radio speaker**) is the radio's own speaker output. **Core speaker** (**Mute Core speaker**) is the speaker at the Core computer, with a cyan slider. Both belong to the Core, not to this phone: a change reaches every window and device, and **Mute this phone** does not touch them. The **Core speaker** section appears only while the Core is playing on a sound card; with no card, or while the Core waits for a pick, it is left out and **Play the band through** follows **Radio speaker** directly. If the card you chose at the Core is missing and the Core plays on its default meanwhile, the section stays, and an amber note says **<card> is not connected at the Core. Playing on the Core's default, <default card>, until it comes back.** (or **is in use by another program at the Core**); with no other card it is left out. An older Core grays the section with **This Core can't set its speaker from here. Update the Core.**, and with no Core connection it reads **Connect to the Core to change these.** Choose the card itself on the desktop, in [Play the Core speaker](08-shared-core.md#play-the-core-speaker).

[![iPhone Sound panel with Mute this phone, Radio speaker, Core speaker and Play the band through](images/iphone-sound-core-speaker.png)](images/iphone-sound-core-speaker.png)

*Sound panel in a native simulator rendering with scripted Core state: Radio speaker at 40, Core speaker at 60 and an AirPods route selected. The values are not recommended settings and no audio played.*

The route and microphone are this phone's settings. The **Modes > Audio > SPEAKERS/PHONES** buttons instead select playback on the Core's own outputs. Check which control you are changing before troubleshooting silence.

[![iPhone Sound popover with the mute control, Speaker and Earpiece](images/iphone-sound-original.png)](images/iphone-sound-original.png)

*Sound changes this phone’s listening route. Here Earpiece is selected and mute is off; the microphone stays on the phone. This is a capture of the running app in the simulator, without live Core audio. The gray PTT does not establish transmit readiness.*

## Prepare and transmit voice from the phone

This procedure is for voice operation when the Core and radio support it and this phone has microphone access. Check the transmit holder before changing transmitter settings. Receiving through a slice, controlling its tuning, and holding transmit are three separate states.

| Starting state | Available next action |
| --- | --- |
| This phone already holds transmit | Choose the intended owned slice's **TX** badge, wait for the Core to accept the choice, then prepare the microphone and processing. |
| Nobody holds transmit, and this phone has an original owned slice | A permitted on-screen PTT request can acquire transmit and key. Verify the Core's indicated transmit frequency/slice and complete microphone, band, power and station checks first. This is a real transmission, not a silent ownership test. |
| Another device holds transmit | PTT does not take it from that device. Press **Take transmit** in the TX panel (it sits under the holder's line); the sheet names the holder and says whether it is on the air. Choose **Take transmit**, or **Unkey and take over** when the holder is on the air, or **Cancel**. Taking never keys the radio. |
| This phone has only a slice taken from another device, and does not hold transmit | When the Core's refusal offers it, the notice carries a **Take transmit** button that opens the same sheet. Taking transmit does not key; press PTT when you want to transmit. |

**Taking transmit:** the TX panel's **Take transmit** button appears while another device holds transmit, or when the Core's reason this phone cannot transmit offers it. It is grayed, with the Core's reason beneath it, when the take is not available: an older Core, a Core that is not shared between devices, a receive-only station, a Core that has not said who holds transmit, or no connection. The sheet's **Take transmit** or **Unkey and take over** asks the Core to move transmit to this phone; if the other device was on the air, the Core unkeys it first, which can take a few seconds, and a refusal shows in the sheet in the Core's words with a **Close** button. If something changed after the sheet opened, the Core asks its own question in the same sheet. When you start the take from a slice's TX button, transmit also moves onto that slice; which slice transmits is changing, so confirm the transmit slice and frequency the Core shows before you key. Taking transmit never keys: PTT keys only when you press it. See [the shared handoff procedure](08-shared-core.md#coordinate-a-second-device-handoff).

1. In **Modes > Transmit**, inspect the **TX filter** low/high edges. **Match RX** copies the current receive filter to the transmit filter. The edge values are editable when the Core says the radio is off air and the setting is allowed.
2. Choose the microphone under **Setup > Audio > On this phone**. Speak and watch the pre-key mic level indication beside **Mic Gain**. Adjust **Mic Gain** only while observing that level; when keyed, the meter shows the Core's transmit reading. If the Core reports the mic muted or this phone lacks microphone permission, resolve that state before keying.
3. Select the voice processing needed for the session: **PROC** and its level, **LEV** leveler, **EQ**, **CFC**, and **DEXP**. These controls change the Core's transmit chain, not the phone's receive DSP. Tune one at a time and use the transmit monitor/meter and on-air reports to judge the result. **MON** is a monitor status/control shown as unavailable when the Core does not send it to the phone; its gray state is not a local audio-volume fault. CFC bars also depend on telemetry offered by the Core.
4. Leave **VOX** off for manual PTT operation. VOX is a separate keying mode: it arms transmit from microphone audio, requires this phone's transmit permission and an available mic path, and has **VOX level** and **VOX delay** controls. Set and test it only when that behavior is intended. **DEXP** is downward expansion, not a keying control.
5. In **Modes > Transmit**, review the mic and processing state. Open the **TX panel** from the toolbar for the quick transmit controls and status. The phone's prominent **PTT** is a toggle: tap once to request transmit and tap again to unkey. It is not press-and-hold.
6. If this phone already holds transmit, tap the intended owned slice's **TX** badge and wait for its accepted indication. If nobody holds transmit, verify the intended original owned slice and the Core's TX indication before the first key. Do not use a refused badge choice as proof that the transmitter moved. If the Core asks for a choice you cannot make in the starting state above, stop at that limitation.
7. Tap **PTT** once. Confirm the button turns red and displays **TX** plus an elapsed timer. Watch the transmit panel and any offered power/SWR or mic indication. When a Power Genius XL or RF2K-S is in OPERATE, the meter shows the amplifier's output and the panel adds a **DRIVE** figure for the radio's own power; a meter reads `--` when there is no reading. Keep the radio's own indication in view when operating at the station. Tap PTT again and confirm it returns to receive before leaving the screen.

While this device transmits, every tab but the radio screen, which has PTT
itself, shows a red **TX** mark in its title bar with a clock and **Stop**.
Sheets that cover PTT show it too, such as FX, Diversity, the monitor
settings, the recorder's **Go to a time** and the logbook's **Edit** and
**Spot**, and so do the Core's own questions. **Stop** ends this device's key,
its voice message or its typed CW. It does not show for VOX: turn **VOX** off
to end that. **New contact** and the **Roundtable** sheet have a PTT of their
own, so the mark shows there only for a voice message or typed CW. **Stop** goes away
while a repeating voice message waits for its next turn, and the message then
sends again unless you stop it where you started it or tap **PTT** on the radio
screen or the Driving page. A menu, or a delete or rename question, does not hold a
**Stop**: close it, then use PTT or **Stop**. The system's own share sheet,
file picker and color picker cannot show the mark.

The **TX panel** has **RF Power** and **Tune Pwr** sliders, in the radio's own units. They are grayed, with the reason under them, when the Core will not let this phone change them. If the connected Core describes **Setup > Transmit > Power**, that page has more: read its control labels, units, range, help and ownership tag, change only a control the Core offers, and confirm the Core's resulting readback. A shared-change sheet means other devices or slices will be affected.

### Limit the power on each band

The **Limit** row under the two sliders is for the band you transmit on. Its **RF** and **Tune** buttons offer **Off**, **At the slider's place** and a list of numbers; a red mark on the slider shows the limit, and the number stops there. **Setup > Transmit > Power** lists both limits for every band, where you can pick or type one. A limit only lowers power, and every band starts with none. The limits belong to the Core, so they apply to every window and device, and changing them, or the tune power, needs permission to transmit. An older Core grays them out and says to update it. See [how limits work](05-transmit.md#limit-the-power-on-each-band).

While a PA gain calibration runs at the Core, the Tune limits are grayed out and
say why. The RF Power limits still look usable, but the Core refuses a change
and says which device has the transmitter. The same happens whenever another
device has it.

### Switch your amplifier with AMP

**AMP** sits beside **TUNE** on the TX panel. It lets the output pins ticked for an amplifier switch, or not, and turns amber while on. It keys nothing and is locked while the radio is on the air. You tick the pins in NereusSDR on a computer, under **Setup > Hardware Config > OC Outputs** (**Hermes Lite Control** on a Hermes Lite 2); the phone has no page for them. Until a pin is ticked, or on an older Core, **AMP** is grayed out and says why. It is also grayed out for the whole of a PA gain calibration, which keeps the amplifier's pins off. See [AMP on the desktop](17-hardware-antennas-calibration.md#switch-an-amplifier-with-amp).

### Pulsed tune

The **Tune** group in **Setup > Transmit > Power** has the Core's **Pulsed tune** setting, with its pulses per second, on time and ramp, and says whether the pulse fits. While TUNE sends pulses, the button reads **PULSING...**. If the pulse does not fit, or its on time is too short for your radio to read the SWR, the line says so as the desktop's does, and TUNE sends a steady carrier. SWR protection and the other rules are the same as on the desktop: see [Pulsed tune](05-transmit.md#pulsed-tune).

Power limits, **AMP** and pulsed tune need the app's next TestFlight build. None has been tried on a radio or on a real phone.

The phone's voice source is selected under **Setup > Audio > On this phone > Microphone**. A Core may also describe source/monitor controls in Setup or its offered Tools pages; use those only when they are present and read their scope and gates. In this build the Modes **MON** indicator is not a freely switchable monitor route. The Core's transmit monitor is played on this phone when the Core sends it, through headphones only. Do not treat the source as a choice among desktop **PC**, **Radio**, or **Composite** inputs unless this Core explicitly describes that choice on the phone.

If PTT is refused, read the reason displayed over the band or in the TX panel. Another device may hold transmit, the Core may lack permission or mic access, or the Core may not be ready. Resolve the named condition, then explicitly key again. When a link is lost, the Core unkeys; the phone never automatically rekeys after reconnect. The on-screen PTT and the TX panel's **TUNE**, **MOX** and **2-Tone** buttons key from this phone in the covered app. The headset, Bluetooth, Action button and locked-phone choices in Setup are disabled. See [phone preferences](20-phone-preferences.md) for time-outs and audio interruptions.

The TX panel and Modes page can show only controls described and enabled by the Core. Do not infer that desktop TX pages, accessories or radio-specific controls are available on the phone. See [desktop transmit](05-transmit.md) for local desktop workflows and [chapter 09](09-tools.md) for mobile tools where they are listed.

## Save battery, manage data, and leave a session

Phone-only session controls are at **Setup > General > Battery and sessions**. They apply while this phone runs the app.

| Setting | Effect | Check |
|---|---|---|
| **Sound only** under **Locked or in another app** | Asks the Core to stop sending band display data while this app is away | Return to the app and confirm the live band resumes; iOS/network background behavior still applies |
| **Keep the screen on** | Choose **Never**, **While charging**, or **Always** while the band is showing | Check the selected row; this does not prevent iOS from ending a network session |
| **Sleep timer** | **Off**, **30 minutes**, **1 hour**, or **2 hours**; disconnects at the displayed time | The page shows the scheduled disconnect time when active |
| **In Low Power Mode, drop to Saver** | Reduces the band to 5 frames per second and half detail in Low Power Mode | Confirm the phone is in that state and inspect the display cadence |
| **Slow the band when the phone is hot** | Reduces display work until the phone cools | A slower waterfall with a connected link can indicate thermal/power management rather than link loss |

Phone-only network policy and counters are at **Setup > CAT & Network > Data use**. The page shows **This session** total and **This month on cellular**. Select a policy independently under **On Wi-Fi** and **On cellular**; the rows describe what data mode asks for and show an estimated cost. Cellular **Full** means the same as Wi-Fi. **Warn me past 5 GB a month on cellular** places a notice on the band when the threshold is passed. The page states that the estimates vary and transmitting adds about 24 MB for each hour of talking at High audio, 13 MB at Save data, or 720 MB at Lossless, so use the displayed counters for this phone's actual usage rather than treating estimates as a quota.

Use **Tools > Connection and performance** when a link appears slow or a reconnect is in progress. It shows connection attempts and performance readings; choose a displayed time range or reset session statistics to focus the current session. The toolbar link chip opens this page directly. In **Radio**, the Core/link card provides **Disconnect** and **Remove Core**; **Radio** section (the radio at a glance) refreshes while the tab is visible and shows telemetry as unavailable when the Core does not provide a current value. The **Accessories** list always includes a **Rotor** row (see [Turn the antenna with the Rotor page](#turn-the-antenna-with-the-rotor-page)); the rest of **Accessories** and the **More** list follow the Core's menu: open only listed items and follow their page's controls. **Manage Radios** is the phone surface for choosing/scanning radios only when this Core offers that capability; its choices can affect the Core's station, so read any confirmation before proceeding. **Protocol Info** reports the radio/protocol details. An item not offered by the current Core is not implied by another Core's menu.

To end normally, unkey first and verify the PTT state is receive. Open **Radio > Disconnect**. The saved Core remains available on the welcome/Cores screen. If audio or display is absent after returning, check the link chip, the Sound route, and the sleep/background notices before changing radio settings.

## Log contacts

With a Core that has the station logbook, tap **LOG** on the radio screen, or
open **Tools > Logbook**. The phone keeps its own copy of the log and works
with no signal. See [the logbook on iPhone and iPad](22-logbook.md#iphone-and-ipad).
The logbook is new in 2026.12.3.
Before you delete a contact, the question says when it is deleted from Wavelog
too.

## Turn the antenna with the Rotor page

The Rotor page turns the antenna rotor the Core controls. It needs a 2026.10.1 Core; an older Core grays it with "This Core does not control a rotor. Updating the Core may help." Open it from **Radio > Accessories > Rotor** or from **Tools > Rotor**. The **Accessories** list always shows a **Rotor** row.

1. Read the heading and the status at the top. With no rotor set up on the Core, every control stays grayed and the page says "No rotor is set up on this Core." Set one up first (see below).
2. Drag on the dial to pick a heading. The drag only selects; nothing moves yet. Tap **Turn to N°** (the selected heading, three digits, such as **Turn to 030°**) to send the turn.
3. Tap **Short path** or **Long path** to choose which way around the rotor turns; presets and the **Turn to N°** button follow it.
4. Tap a preset to turn to it at once, and tap **STOP** to halt the rotor at once.
5. Press and hold the counterclockwise or clockwise arrow to nudge the rotor. On an azimuth and elevation rotor, **Down** and **Up** nudge the elevation. The rotor turns only while you hold the button. The hold ends when you lift your finger, leave the page or leave the app.

To set the rotor up from the phone, open **Setup > CAT & Network > Rotor**. Choose the **Controller**, then, for a serial controller, the **Serial port** and **Baud**. Set **Turns in**, **End stop**, **Travel** and **Heading offset** to match the rotor, and use **Save and connect** to apply them (or **Disconnect** to let go of the rotor). Under **Presets**, **Add** a name and heading and tap **Save presets**. The same setup is on the desktop; see [rotor control in chapter 19](19-amplifiers-tuners.md#control-a-rotor).

A spot's details sheet (from the band or **Tools > Spot Hub**) shows a **Bearing** row and a **Turn beam** button that names the bearing, such as "Turn beam 330°". One tap sends the rotor there. The button is grayed, with the Core's reason, when there is no rotor or no bearing for that spot. On the **Tools** page, under **Rotor setting** (**This phone**), **Turn the beam when I tune to a spot** is off by default: with it off, only **Turn beam** moves the rotor. See [chapter 20](20-phone-preferences.md#turn-the-beam-when-you-tune-to-a-spot).

## Open the tool for the task

Tap **Tools**, read the page's scope tag and availability reason, then open
the named tool. Use its back navigation to return to the tool list. The Core
supplies the offered tools; compatible hardware can omit PureSignal or
Diversity entirely. A newer-Core reason differs from a tool this app does not
know, and Connection and performance remains useful for the phone's own link.

| Tool | Procedure and scope |
| --- | --- |
| **Roundtable** | [Read reports on this and other frequencies](#read-roundtable-reports-without-retuning). The station shares the service connection. |
| **Spot Hub** | [Spot sources, filters, lists and display](16-spots-reporters.md). Core feeds and local phone presentation can share a page marked Both. |
| **Spot Hub > HamDV** | [Report to the HamDV map](#report-to-the-hamdv-map-from-the-phone). Core connection; every device shows and changes the same one. |
| **FreeDV Reporter** | [Reporter station list and RADE operation](15-rade-freedv.md). Core station service. |
| **TX Equalizer** | [Voice processing and profiles](14-voice-profiles.md). Core transmitter; changing it is not personal receive tone adjustment. |
| **PureSignal** | [Feedback status and supported controls](18-puresignal-diversity.md). Calibration remains at the Core. |
| **Diversity** | [Two-receiver phasing](18-puresignal-diversity.md). Compatible Core/radio resources required. |
| **CAT Control** | The Core's CAT channels for logging and digital-mode apps. Pages: each channel, **CAT Options**, **CAT PTT** and **Test and log**; the channel settings follow [CAT in chapter 9](09-tools.md#control-nereussdr-from-cat-programs). Core service; needs a 2026.10.1 Core. |
| **TCI Server**, **VAX Audio** | [Digital application routing](09-tools.md). Operate services/devices on the Core computer. |
| **Connection and performance** | [Read paths and audio delivery](11-troubleshooting.md). Phone and available Core measurements. |
| **Support Bundle** | [Collect and share evidence](11-troubleshooting.md). Lists phone/Core files before sharing. |
| **Recordings**, **Voice Keyer** | [Recordings and the voice keyer](21-recordings.md): the Core's recordings and the eight voice messages. **VOICE** beside PTT sends a message; **Record** and **Play** sit beside the slice flag. Needs a Core with recordings. |
| **Rotor** | [Turn the antenna](#turn-the-antenna-with-the-rotor-page): heading, presets and nudges. Core accessory; needs a 2026.10.1 Core. |

For more detailed receiver parameters after the Modes quick controls, use
[receiver DSP setup](13-receiver-dsp.md). For Core hardware or accessory pages,
use **Radio** and the offered Setup tree, then the
[hardware](17-hardware-antennas-calibration.md) or
[accessory](19-amplifiers-tuners.md) procedure. A control's presence in a desktop
chapter does not ensure that the phone or connected Core offers it.

[![Native iPhone Tools list with Core-provided tools and connection performance entry](images/iphone-tools-original.png)](images/iphone-tools-original.png)

*Tools is the starting list for the task pages above. Availability and ownership labels matter as much as the tool name. This native SwiftUI simulator screen uses simulated Core capabilities and status.*

## Report to the HamDV map from the phone

[HamDV](16-spots-reporters.md#report-to-the-hamdv-map) is a public map of stations using NORA V2, PACE V1 and MONDRIAN. The Core reports to it, not the phone, so it keeps reporting while the phone is away, and any device shows and changes the same settings.

1. Open **Tools > Spot Hub > HamDV**.
2. Check your callsign and grid square. Tap them to set them in Spot Hub's **Settings**. Without both, **Start** is grayed and the page says why.
3. Type a **Message** if you want one, up to 100 characters, and tap **Save**. Save an empty message to clear it. What you type stays until you save it, even if another device changes the message.
4. Tap **Start**. The page says **Connected** while a slice is in one of the three modes, and "Waiting for a slice in NORA V2, PACE V1 or MONDRIAN" while none is. If the connection fails, it gives the reason and when the Core tries again.
5. Tap **Stop** to take your station off the map.

**Show me as receive only** is off at first. On, the map lists your station as receive only and never shows it transmitting. You can still transmit. On a Core from before this choice it alone is grayed.

**Auto-Start** is off at first. On, it starts reporting whenever the Core starts. **Sent to the map** lists the last 20 things the Core sent, newest first, in UTC. **Open the map** opens the map in your browser. On an older Core the page says "Update the Core to use HamDV."

## Worked session: receive then make a short voice call

Start with a paired phone, a live Core, headphones connected, and an original owned slice on the intended band. For the voice portion, this phone must already hold transmit or the transmitter must be unheld. This example does not transfer transmit from another device. Confirm the physical station's antenna/load, power and operating permission before any key.

1. On **Panadapter**, select the slice and tune it by the flag or the frequency pad. Use the **Pan 1** sheet to change band if necessary. Confirm the frequency and mode on the flag.
2. Open **Modes**. Choose the mode and a filter preset. Set AGC and AGC-T for the signal; use **AUTO** only if offered and desired. Adjust **AF Gain** and, if needed, toggle noise reduction. Confirm audio through the selected headphone route.
3. Set RIT only if the station requires a receive offset. Read its signed offset and lit state. Clear it with **0** before a call if you do not intend to retain it.
4. Open **Setup > Audio > On this phone**, confirm the microphone choice, then return to **Modes > Transmit**. Check TX filter, pre-key mic level and the existing processing state. If this phone holds transmit, choose its intended slice's **TX** badge and verify the accepted readback. If TX is unheld, check the original owned slice and current Core TX indication; a badge selection cannot silently acquire ownership. If the target is ambiguous, stay in receive.
5. Tap PTT, confirm red **TX** and running timer, speak briefly, then tap PTT again. Verify the receive state and that the receive signal returns. If PTT is refused, act on the refusal instead of repeatedly tapping.
6. When finished, unkey, confirm receive, then **Radio > Disconnect** if leaving the station.

If receive audio is absent at step 2, use **Sound** and check this phone's route before changing the Core's SPEAKERS/PHONES outputs. If the microphone is unavailable at step 4, resolve permission or the displayed audio-path reason. If another device holds transmit at step 5, the phone remains a receiver; repeated taps do not perform a takeover. After a successful over, verify the timer stops and receive audio returns. The phone can still hold transmit while unkeyed.

For coordinating that transmit slice or receiver with another operator, follow [Share a Core with other devices](08-shared-core.md#coordinate-a-second-device-handoff).

[![iPad Panadapter with the S-meter, RX and TX controls in the right applet column](images/ipad-applet-column-original.png)](images/ipad-applet-column-original.png)

*iPad applet column: band at left, meter and scrolling receiver/transmitter controls at right. This full-app simulator capture illustrates the layout only. The test Core provides no usable readings, so controls are dim and the trace is empty; it is not the live two-slice state required by the following session.*

## Worked session: two slices on an iPad

Start connected in receive with two slices already available to this iPad. Use **Pan 1** for an offered add-slice action if you need another receiver, and read any resource or ownership refusal. A wider screen does not increase the radio's receiver capacity.

1. Turn the iPad to landscape in a full-width window. The band is on the left, with the S-meter, RX and TX applets in a right-hand column. Show that column with the toolbar corner control if it is hidden. In a narrow split-view window, expect the phone arrangement instead.
2. Select the first owned flag or slice tag. Check the active letter in the toolbar and RX applet before choosing its mode, filter or AF Gain. Verify its frequency and listen to it through this iPad's **Sound** route.
3. Select the second flag and repeat the check. RX controls now follow that slice. Keep its frequency and mode distinct enough to recognize which signal you are hearing. An active RX selection does not move the TX badge or grant transmit.
4. Scroll the right applet column to reach controls below the meter. Tap the S-meter's title menu, or press and hold its face, and choose an available **RX Mode**. Check the needle/readout for the active slice; a disabled reading means the Core cannot supply it.
5. Turn the iPad upright. The band spans the upper area; meter, RX and TX columns sit below it. Scroll RX independently to reach its lower controls without losing the meter or scrolling TX. Confirm both slice frequencies and the active letter survived the layout change.
6. Return to the slice you intend to monitor. Leave PTT in receive. If finished, use **Radio > Disconnect**; if another operator will take a receiver, use the [receive handoff](08-shared-core.md#coordinate-a-second-device-handoff).

The meter's **Peak Hold** and **Meter Face** options, detailed layout conditions and unavailable-reading behavior are in [the iPad reference](12-reference.md#use-ipad-screen-arrangements-and-the-meter). Changing orientation or a meter face affects presentation; changing an owned slice's mode or filter affects that receiver at the Core.
