# RADE and FreeDV Reporter

NereusSDR has five digital voice modes: RADE V1 and V2, and three by N4IP, [NORA V2, PACE V1 and MONDRIAN](#use-nora-v2-pace-v1-and-mondrian). One panel, **Digital Voice**, serves them all on the desktop. It was called **RADE** before.

RADE receive and transmit controls use a RADE-U or RADE-L slice. The experimental RADE2-U and RADE2-L modes use the same controls and appear by default on updated Cores (see [Use the experimental RADE2 modes](#use-the-experimental-rade2-modes)). FreeDV Reporter is a separate station-presence and messaging tool. It lists stations and can tune to a selected frequency, but it is not a FreeDV voice decoder. FreeDV voice operation is not exposed as a separate mode in the mode menu. For VAX or TCI routing to an external digital application, see [chapter 9](09-tools.md).

RADE processing runs at the Core. Its availability depends on the Core build, installed codec/model assets, receiver resources and current modem readiness. A phone can show Core RADE status and offer Core controls; the phone does not run the codec locally. If RADE-U or RADE-L is missing or disabled, read the capability/readiness reason. Remote devices show RADE2-U and RADE2-L when the connected Core advertises them.

## Receive with RADE

On desktop, choose **Mode > RADE V1 (USB)** or **Mode > RADE V2 (USB)**.
The compact VFO shows **RADE-U** or **RADE2-U**. Use USB for new contacts
on any band, including 40, 80 and 160 meters.
[FreeDV recommends USB on all bands](https://github.com/freedv/freedv-gui/blob/810f8ae569a7c1824177490bd0cc9be0d4869319/USER_MANUAL.md#L314).
For a V1 station on LSB, choose **Mode > RADE on LSB > RADE V1 (LSB)**
(**RADE-L**) at the other station’s dial frequency. For V2 on LSB, use
**RADE V2 (LSB)** (**RADE2-L**). Match both the version and the sideband.
These manual choices keep receive and transmit together.
Your saved modes stay unchanged. When automatic mode selection is on, a
FreeDV spot without a sideband uses USB. A spot marked RADEV2 selects
RADE2. The spot's dial frequency stays as reported.

### Listen with RADE Auto on desktop

Choose **Mode > RADE Auto** at the station’s dial frequency. Open the
**Digital Voice** panel and set **Receive** and **Sideband** to **Auto** to listen
for V1 or V2 on either side of that dial. To narrow the search, fix one
choice. For example, **V1** with **Auto** checks both sidebands for V1.
You can also change the receive sideband from **Mode > RADE sideband**.
Auto needs an updated Core with V2 enabled. It does not scan other dials.

**Searching** means the decoder is waiting for enough evidence to play
speech. It can miss the first second or more, short calls or weak signals.
If you know the mode, choose it directly in **Mode** to leave Auto.
Changing the dial starts a fresh search. Auto is a listening choice for
the current session and leaves saved modes intact.

Check **Transmit** before replying. Entering Auto keeps your current
RADE transmit mode. From a different mode it starts with **RADE V2 USB**.
If the panel says **TX differs**, choose **Match TX** while the signal
is locked or select **Transmit** yourself. Neither action keys the radio
or changes the dial. Reporter keeps the station’s selected transmit
sideband and skips FreeDV reception reports for the opposite sideband.

### Matching the dial and sideband

The FreeDV calling frequency on 40 meters is **7.174 MHz USB**. The signal
center is about 7.1755 MHz. Older lists, and FreeDV versions before 3.0.0,
give it as 7.177 MHz, which was an LSB dial reading. FreeDV 3.0.0 moved its
preset frequencies below 10 MHz down by 3 kHz, except on 60 meters, so that
USB covers the same part of the band. A station on 7.177 MHz USB is somewhere
else, centered near 7.1785 MHz. Match both the station's dial and its
sideband. A sync indication alone can be misleading.

### Listen in analog and return

While receiving, choose **Analog** on the **Digital Voice** panel or **Mode > Monitor RADE in analog**. This switches the slice to SSB using its normal voice filter. The radio stays in receive until you choose to transmit. If this is your transmit slice, check its mode before pressing PTT.

| Starting dial and mode | Analog check | Return |
| --- | --- | --- |
| 7.174 MHz RADE2-U | 7.177 MHz LSB | 7.174 MHz RADE2-U |
| 7.177 MHz RADE-L | 7.177 MHz LSB | 7.177 MHz RADE-L |
| 14.236 MHz RADE-U | 14.236 MHz USB | 14.236 MHz RADE-U |

Use **Return** in the notification or **Mode > Return to …** to restore the digital dial, version, sideband and filter. Each slice has its own return point in this window. Tuning manually, choosing another mode or losing control clears it. Finish the check before closing the window.

The [FreeDV operating convention](https://freedv.org/operating-convention-for-radev2/) uses the dial frequency. Below 10 MHz except on 60 meters, checking a USB contact in analog LSB adds 3 kHz to listen to the same part of the band. Leave that offset out when entering a digital calling frequency. Explicit LSB contacts stay on LSB.

### Receive processing

In all four RADE modes the Core temporarily bypasses noise reduction
(including NNR), the spectral noise blanker (SNB) and automatic notch
(ANF) on that slice. These filters would otherwise process the modem
tones before voice decoding. The NR badge shows **NR OFF** while a saved
noise reducer is bypassed. In the VFO flag’s **DSP** tab, **× NNR** clears
the saved NNR choice without leaving RADE. You can also use **DSP > NR > Off**.
If you leave the choice saved, it resumes when you leave RADE. Other slices
and the shared NB1 and NB2 blankers keep their settings.

### See which digital voice mode is on the air

On a slice in USB, LSB or a digital voice mode, the Core names the digital
voice mode it hears: RADE V1, RADE V2, NORA V1, NORA V2, PACE V1 or MONDRIAN.
Nothing switches by itself.

- **On the flag,** the name lights up in purple on the top line, to the left of
  **TX**, when it is not the mode the slice is in. Click it to switch the slice
  to that mode on the same dial and sideband. Where the top line is full, it
  shows a short name, for example **RADE1**, or nothing.
- **On the Digital Voice panel,** the **Heard** row shows the name in every
  mode, USB and LSB included, with a **Switch** button. It reads `--` when
  nothing is heard.

After the signal ends, the name stays in gray for 30 seconds, and the panel
counts how long ago it was heard. Tuning, changing the mode or transmitting
clears it at once. You can still switch while it is gray.

A name you cannot choose is gray, and its tip says why. NereusSDR does not have
NORA V1. NORA V2, PACE V1 and MONDRIAN are on USB only, so they cannot be
chosen from LSB. In RADE Auto, neither RADE version is named.

**Mode > Show Digital Voice Modes Heard** turns this on or off. It is the Core's
setting, so it counts for every window on that Core. While it is off, **Heard**
reads `Off`. On a Core without this, the menu entry and the row are grayed and
say to update it.

On iPhone and iPad, the name is on a line under the flag:
[Switch to the digital voice mode you hear](07-iphone-operate.md#switch-to-the-digital-voice-mode-you-hear).

### Check for the other RADE version on an older Core

A Core that names the mode it hears shows the other RADE version in **Heard**
instead. On an older one, if your decoder cannot lock in manual mode, the Core
checks short samples of the
selected sideband for the other RADE version. The **Digital Voice**
panel can offer **Try RADE V1** or **Try RADE V2** with an estimated SNR.
Choose **Dismiss** to keep listening as you are. Choosing **Try** changes
the slice’s mode for reception and any later transmission. It keeps the dial
and sideband and does not key the radio. A suggestion can miss a short
transmission and cannot tell you whether the other operator is using LSB.
Check the sideband with the operator if speech sounds distorted.

RADE receive, modem synchronization and FreeDV Reporter service status are separate. A Reporter connection supplies station presence/messaging; it does not make a RADE slice synchronize or decode. You do not need the Reporter service connected to receive RADE audio.

For a receive session:

1. Before entering RADE, select the intended slice in ordinary **USB** or **LSB** and verify its receive route with a known audible signal. Choose the station’s RADE version and sideband or use [RADE Auto](#listen-with-rade-auto-on-desktop) on desktop. Tune to the reported dial frequency. Silence while the RADE decoder warms up or has no decoded speech is expected; it is not by itself an audio-route fault.
2. Show the desktop **Digital Voice** panel from the applet/container controls, or inspect the RADE row for that slice on iPhone/iPad. Keep the selected slice active while reading its status.
3. Watch **Sync** and **SNR** together. Gray means not synchronized; yellow means synchronized below 5 dB SNR or a missing numeric estimate; green means synchronized at 5 dB SNR or higher. SNR by itself is not a lock indication. If Sync stays gray, recheck the sideband, tuning, passband and visible signal, then read any Core/build readiness reason. Do not require audible decoded speech before synchronization.
4. When synchronization holds, listen for decoded RADE speech. Read **Offset** as the modem's signed frequency-offset estimate, not as a command to retune the VFO. If you need to tune the signal, use the receiver's frequency control and watch whether Sync improves.
5. Read **Last RX** only as a successfully decoded RADE text item. RADE carries the callsign only: no grid square and no text messages. In V2 it comes with the voice, about 6 seconds into the transmission, or up to 20 seconds for a callsign longer than eight characters or a weak signal. In V1 it comes once, at the end of the transmission. A new callsign in **Last RX** confirms that text decode, not that the FreeDV Reporter service connected or that the received voice was intelligible. RADE Auto shows the callsign in both versions.

The **Digital Voice** panel also has a **Profile** selector for transmit setup and **Reset vocoder**. The profile changes the shared active microphone profile and may be unavailable while transmit settings are refused. Reset affects the active slice's transmit vocoder; it does not retune, repair a missing codec/model, or reset the receive filter. Use either only for its named purpose.

## Prepare and transmit RADE

Use the built-in RADE mode and its normal NereusSDR transmit path; an external FreeDV Reporter connection does not key the radio. Prepare one short call in this order:

1. Select your transmit slice. Choose **RADE-U** or **RADE-L** for V1,
   **RADE2-U** or **RADE2-L** for V2. In Auto, verify **Transmit** in the
   **Digital Voice** panel. A receive lock alone leaves your transmit choice unchanged.
   Check for a readiness warning before continuing.
2. Before going on air, open **Setup > Audio > Microphone** and select the microphone source that will supply speech: **PC Mic**, **Radio Mic** when the radio supports it, or **VAX TX (virtual device)** on a supported host. Confirm that the selected source and its available input indication match the source you intend to speak into. See [chapter 5](05-transmit.md) for source-specific checks and [chapter 9](09-tools.md) for the VAX TX route.
3. In the **Digital Voice** panel's **Profile** selector, select the intended microphone profile while transmit settings are permitted. This uses the shared Mic Profile Manager, not a separate RADE profile store. The profile's mic gain, TX EQ and leveler shape your voice before it is encoded; nothing in the profile changes the encoded signal, so any profile that makes your voice clear is safe to use. The built-in **RADE** profile has the EQ off and a gentle leveler. The encoded signal goes out at one fixed level: set your power with **RF Power**, not with mic gain. See [Shape your voice in the digital voice modes](14-voice-profiles.md#shape-your-voice-in-the-digital-voice-modes).
4. Confirm transmit ownership, selected slice, band, interlocks and power in [chapter 5](05-transmit.md). For this manual-key route, use NereusSDR's **MOX** control to key; do not depend on a Reporter connection or an undocumented external keying command. Speak a short call into the selected source and monitor the normal transmit state.
5. Turn **MOX** off when you finish speaking. The Core can briefly hold
   transmit while it sends the last speech samples and the end marker.
   Wait for the TX indication to clear before changing modes. Listen for
   the reply. A callsign in **Last RX** identifies the sender but
   cannot confirm that the other station heard you.
6. If you changed the shared profile or TX source for the session, restore the previous active profile and source after the transmission, then verify their readbacks. If the Core refuses the profile or key request, follow the displayed refusal and do not repeat the request blindly.

The mode's receive **Sync**, signed **Offset**, decoded speech and **Last RX** answer different questions. Reporter **Connected** status only reports the separate station-presence service. For that service and its station list, continue with [Open FreeDV Reporter](#open-freedv-reporter).

## Use NORA V2, PACE V1 and MONDRIAN

These three modes by N4IP are experimental. They use USB on every band, and
each hears only its own signal, so choose the mode the other station uses.

| Mode | Made for | Flag shows |
| --- | --- | --- |
| **NORA V2** | Weak signals, in a narrow signal | **NORA2** |
| **PACE V1** | The weakest signals; your voice arrives a little later | **PACE** |
| **MONDRIAN** | The best sound, on good signals, in a wide signal | **MONDRIAN** |

1. Choose the mode from the **Mode** menu, the flag's mode list or the RX
   panel's list. Tune to the station's dial frequency. The slice is silent
   until it locks to a station.
2. Read the row under the flag's meter. It starts with the mode's name and
   shows the station's callsign once it has been received, then the lock dot,
   the signal in dB and the offset in Hz. The callsign stays after the station
   stops, and goes when the next signal starts.
3. Open the **Digital Voice** panel for the same readings with a name beside
   each. **Last RX** shows the callsign, and the station's grid square when it
   sends one. In PACE V1 the grid square can come after the callsign.

[![Mode list with RADE, NORA V2, PACE V1 and MONDRIAN](images/desktop-digital-voice-modes-original.png)](images/desktop-digital-voice-modes-original.png)

*The flag's mode list, with the digital voice modes together at the end.*

[![Digital Voice panel receiving a station in PACE V1](images/desktop-digital-voice-panel-original.png)](images/desktop-digital-voice-panel-original.png)

*The Digital Voice panel while a station is heard in PACE V1. The callsign is
made up.*

On the iPhone and iPad, choose the modes from the **Modes** page or the flag's
mode button. The row under the flag's level shows the same readings; see
[Read a digital voice slice's flag](07-iphone-operate.md#read-a-digital-voice-slices-flag).

**Receive** and **Sideband** are grayed because each of these modes has one
version and one sideband. **Transmit** lists every digital voice mode;
choosing one there changes the slice to it. An older Core grays the new ones,
and their tip says to update it.

**Analog** switches the slice to USB on the same frequency, so you can hear
what else is there. Choose **Mode > Return to …** to go back. There is no
frequency shift in these modes.

Noise reduction, SNB and ANF are held off in these modes as they are in RADE,
and come back when you leave the mode.

**When you transmit,** the callsign and grid square saved in **Spot Hub >
Settings** go out with your voice. If the panel says "NORA V2 cannot send your
callsign." (or the mode's name), the mode has no room for a callsign of that
form. Your voice still goes out, so give your callsign by voice. PACE V1 can
send longer ones, up to eight characters.

When you let go, the radio stays keyed until your last word and the end of the
transmission are out: at most two seconds in PACE V1 and one second in the
others. RADE's advice on [profiles and power](#prepare-and-transmit-rade)
holds here too.

**When stations follow each other quickly,** the callsign can lag. NORA V2 can
show the last station's callsign for a moment when another station comes up
within 1.5 seconds. MONDRIAN may show no callsign when stations follow each
other within a second.

**After a restart,** every slice in one of these modes starts decoding again.
In RADE, only the slice you chose last does.

If the panel shows a reason in place of **RX follows TX**, the mode did not
start, for example because its model file is missing or damaged. **MONDRIAN
Lite** under **Receive** means that the Core is using the small MONDRIAN
model. Either its computer is not fast enough for the full one, or the full
model's file is missing. You can still talk to every MONDRIAN station.

## Watch the RADE audio in a container

Two container meters draw the audio the digital voice modes work with, so you can see whether speech is arriving at the encoder and whether the decoder is producing speech. They only watch audio that is already running. They do not start the microphone, key the radio or change any setting.

* **Microphone waveform** shows what is going into RADE transmit. Its **Microphone stage** choice picks **Conditioned encoder input** (the signal the encoder is given, labeled "Conditioned encoder input · 16 kHz") or **Raw microphone** (before any processing, labeled "Raw microphone · 48 kHz").
* **Decoded speech waveform** shows the speech the decoder produces on receive, labeled "Decoded speech · 24 kHz".

To show one:

1. Choose **Containers > Edit Container**, or create a container with **Containers > New Container...**. Set the container's **Slice** to a slice that is in RADE, NORA V2, PACE V1 or MONDRIAN. A meter on any other mode reads "Select a digital voice slice for this waveform".
2. In **Available**, select **Microphone waveform** or **Decoded speech waveform** and press **Add →**. You can add both, and more than one of each.
3. Select the meter under **Contents**. In **Appearance and waveform**, set **Title** and **Show Title**, **Time span** (**5 seconds**, **1 second** or **100 milliseconds**), **Face Height** (180 or more) and **Trace Color**. For the microphone meter, set **Microphone stage**. The vertical scale is fixed at -1.0 to +1.0, so a trace that touches the edges is at full scale.
4. Press **Apply** and watch the trace while you speak or while a digital voice signal is decoding.

What each meter needs to draw a trace, and what its message means:

* The microphone meter draws only when the container's slice is the transmit slice. On any other slice it reads "Microphone belongs to the current TX-bound slice".
* Choose **Raw microphone** to check the level before you key. If **Conditioned encoder input** says “Conditioned input has not started”, switch to **Raw microphone** for setup. Once the RADE path has run, the conditioned trace can also show microphone activity between transmissions. Check the TX indicator to see whether the radio is keyed.
* "Waiting for existing microphone stream" means the microphone path is not running yet. "Waiting for actual remote microphone PCM" means the microphone is on a remote device that has not sent audio. "TCI input waveform is unavailable in this phase" means the transmit source is a TCI program, which this meter does not show.
* The decoded speech meter reads "Waiting for actual decoded speech" until the decoder has produced speech, and "Decoder gated while this slice transmits" while the slice is transmitting.
* A trace is marked " · clipped" when samples went past full scale, and " · observation gaps" when some audio was missed on the way to the meter. Gaps do not mean the audio itself was damaged.
* When there is no other reason to give, an empty meter reads "Waiting for observed PCM".
* "Radio source disconnected", "Receive source unavailable" and "Foreign radio session" mean the meter has no radio, no receiver for its slice, or is bound to a different radio session than the one now connected.

On a remote desktop the waveforms come from the Core. They need a 2026.10.1 Core; an older Core shows "This Core does not support exact waveform observation." While the Core starts the feed, a remote meter reads "Waiting for the Core waveform source." or "Waiting for observed Core PCM". The phone app has no waveform meter in this version.

Both RADE versions use FreeDV’s updated speech encoder and decoder.
RADE2 now tracks small differences between the transmitting and receiving
sample clocks to help it recognize the end of a transmission. This works
automatically on the Core. When operating remotely, update the Core as
well as the desktop app to use the new decoder.

## Use the experimental RADE2 modes

The [upstream modem](https://github.com/freedv/rade_c/tree/aae32b90a8f24188bd64f94b04a4e13e54cc7383) considers V1 and V2 stable waveforms. NereusSDR’s RADE2-U and RADE2-L controls remain experimental. An updated desktop running its own Core and an updated headless Core both offer RADE2 by default. Match the version and sideband used by the other station. Choosing RADE2 does not change your saved RADE-U or RADE-L presets.

If RADE2 is missing on a remote desktop, iPhone or iPad, check the Core version first. An older Core may need an update. A station administrator can turn RADE2 off by setting `NEREUS_ENABLE_RADE_V2=0` where the Core starts and restarting it. Remove the override or set it to `1` and restart to restore both modes. Other nonnumeric values leave them off.

* **RADE2-U** and **RADE2-L** appear in the **Mode** menu, in the RX applet's mode list and in the VFO flag's mode list. Their tooltips identify both modes as experimental and explain which sideband to choose. On the iPhone and iPad app they appear in the **Modes** page with an asterisk, and a note says "* RADE2, NORA2, PACE and MONDRIAN are experimental."
* They use a narrower passband than RADE-U and RADE-L, on receive and transmit: 1000 Hz wide instead of 1700 Hz (RADE2-U is 1000 to 2000 Hz, RADE2-L is -2000 to -1000 Hz). This keeps strong nearby signals out of the decoder. A saved RADE2 filter still at the old 1700 Hz changes to the new width once after the update; any other width you set stays. Sync, SNR and Offset read as they do in RADE-U and RADE-L.
* With **RADE Auto** off and a slice on V2, the suggestion to try RADE V1 listens through the narrower filter and can miss a weak V1 station.
* **Your callsign goes out in both versions while FreeDV Reporter is started,** as in FreeDV: in V2 over and over with your voice, in V1 once at the end. It is the one in Spot Hub's **Settings**. With FreeDV Reporter stopped, none is sent. The other station needs about 6 seconds of a V2 transmission to receive it, or up to 20 if it is longer than eight characters, such as VE3/KG4VCF.
* **The station you hear is named while it talks in V2.** Its callsign shows on the flag, in **Last RX**, on iPhone and iPad and in Roundtable. As in V1, it stays for 20 seconds after the station stops, or until the next one starts after 2 seconds or more.

If a slice comes back in RADE2-U or RADE2-L while the Core has them off, for example from a saved setting, the slice shows the reason "Experimental RADE V2 is disabled. Start the Core with NEREUS_ENABLE_RADE_V2=1 to enable it." and does not start.

## Open FreeDV Reporter

On desktop, open **Spot Hub** and select its **FreeDV** tab. FreeDV Reporter connects to `qso.freedv.org`; **Tools > FreeDV Reporter...** opens the station-list window, it does not start the reporter. Open Spot Hub **Settings** first and save a callsign and four- or six-character Maidenhead grid. Return to **FreeDV**, review **Auto-Start: ON/OFF**, then press **Start** and wait for **Connected**. The tab shows the reporter status and console. In a remote desktop session these Start/Stop controls operate the Core service. Do not enable or describe **Report decodes to PSK Reporter**: that option is hidden/unbuilt in this version.

On iPhone/iPad, **Tools > FreeDV Reporter** is a Core-hosted station list. Its stopped banner points to **Spot Hub > FreeDV** for connection; if the Core lacks reporter capability the page gives a reason. To start/stop from the phone, open **Spot Hub > FreeDV** and use **Connect/Disconnect**. **Auto-start** and **Hide my station from the dashboard** are Core settings; **Distances in miles** and **Frequencies in kHz** are this-phone display preferences. The Core must have a valid saved identity to connect.

The table can show Callsign, Locator, Distance, Heading, Version, Frequency, TX Mode, Status, User Message, Last TX Date, Last RX Callsign, Last RX Mode, SNR and Last Update. New rows, updates and removals come from the live reporter service. Use the column headers to sort; numeric columns such as frequency, distance and SNR sort numerically. Sorting and filters affect the view only.

[![Desktop Spot Hub FreeDV source page with Auto-start off and service stopped](images/desktop-freedv-source-workspace-original.png)](images/desktop-freedv-source-workspace-original.png)

*FreeDV source before connecting: Auto-start is off and the service is Stopped. Start/Stop manages the reporter service, independently of RADE modem synchronization. The workspace-look capture, from the offscreen preview window, has no saved reporting identity and no live reporter data.*

## Filter the station list

On desktop, use **Band** at the bottom for All or a listed amateur band, then **Track Frequency** to choose Band, Exact freq or off as offered by this build. On phone, choose **All** or a band across the top and use the two **Follow the radio** segments, **Band** and **Frequency**. Tap the selected segment again to turn following off. If the Core cannot identify each station's band, Band follow is disabled with a reason. Frequency follow matches the active slice frequency exactly in whole hertz; it is not a tolerance window. These follow choices are phone-local preferences.

Use the **Show** menu to show or hide individual table columns. To filter a particular column, right-click its header or use **Filter > [column]**. Choose a comparison operator, enter a value in the column's displayed units, and inspect the reduced result list. Operators include greater/equal, greater, equal, not equal, less and less/equal. Reopen that column's filter menu and choose **Clear filter** to remove its condition. Several column filters can be active together. Use **Idle longer than** to hide stations older than 30 minutes, 1 hour or 2 hours, or choose **Never**. A hidden row is filtered from the list; it is not evidence that the station disconnected.

On desktop, hover over the frequency to check the reported sideband.
Double-click a station while receiving in RADE or RADE2.
Nereus follows the station's dial, reported sideband and declared transmit
version (RADEV1 or RADEV2), even on the same dial. The confirmation shows
which version was reported or kept. An unknown version or a receive-only
station keeps your version. A missing sideband defaults to USB. If the Core
cannot select V2, a move to V2 leaves the dial alone. In other modes
only the dial changes. Following a station from RADE Auto switches the
slice to manual reception on the chosen mode. Select **Mode > RADE Auto**
to resume searching. Check your transmit slice before pressing PTT.

The Core reports the sideband of the listed receiver with its dial, including after reconnecting. With multiple RADE receivers, the first one in creation order supplies the station listing. Outgoing QSY requests share that sideband. Check it before inviting someone. A lock can appear as RADEV1 or RADEV2 with SNR and an empty callsign. In V2 the callsign follows while the station talks, and in V1 at the end of its transmission. A V2 station is also reported to PSK Reporter when that is started, once for each transmission.

An incoming QSY request on desktop shows the caller, dial and sideband. The invitation carries no version, so it keeps the RADE version on the selected slice. Choose **Change frequency** to follow it or **Cancel** to keep listening. The request expires after a minute. There is no automatic retune. An updated Core is needed for remote invitations. Reconnecting does not replay them.

Select a row, enter **Frequency (MHz)** and press **Send QSY** to send a request to that station; the local radio also tunes to the entered frequency. On phone, tap a station row to tune the active slice to its reported frequency; tap its **(i)** button for the details sheet, where the displayed metrics and tune/copy/lookup actions are available. Choose **Ask to QSY** to select your slice's current frequency, the station's reported frequency, or **Type one** in MHz, then press **Send QSY**. The Core passes the request to the other station's software and tunes your radio too. It cannot make the other operator move. Check the radio's displayed frequency afterward. Sending a request does not force the other operator to move or establish a contact. Use **Open Website** to open the reporter website and **OK** to close the window.

## Send or save a status message

On desktop, use **Msg** and **Status message**, then **Send**, **Save** or **Clear**. On phone, tap the status bar below the station list to open the message editor. Choose one of the saved messages or type text, then use **Send**, **Save** or **Clear**. Send publishes the text; Save stores a nonempty message in the recent list; Clear publishes an empty status. These are operator actions. Messages are operator actions; they are not sent automatically merely because a station appears in the table.

Check the service status after sending. If the message does not appear in station data, verify the reporter connection and wait for an update. Saving locally does not prove the server accepted or displayed it. Reporter status, station messaging and QSY are separate from RADE audio/text decoding.

## If the list or RADE status is empty

For an empty Reporter list, verify that the FreeDV Reporter tool/service is available and connected, then check the current band/exact-frequency and column filters, hidden columns, and idle timeout. Clear filters and choose **All** to restore the broadest view. For RADE, verify the slice is actually in RADE-U or RADE-L (or RADE2-U or RADE2-L when offered by the Core), the correct sideband is selected, and the Core reports the necessary codec/model readiness. The phone receive row is shown for the RADE modes: it reads the callsign or “RADE”, lock dot, SNR and signed offset when the Core sends sync status; an older Core shows a specific missing-status reason. On desktop, Profile and Reset vocoder are transmit-permission gated; the phone is a read-only receive row and does not expose those transmit controls. The FreeDV Reporter list is not a substitute for RADE Sync or Last RX, and Spot Hub's FreeDV source is a distinct view described in [chapter 16](16-spots-reporters.md).
