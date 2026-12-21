# Digital audio and external applications

This chapter covers the audio paths and network controls used by digital-mode programs. VAX exposes virtual audio channels. TCI provides a WebSocket control and audio interface for compatible clients. These controls do not decode digital modes inside NereusSDR. A VAX meter or connected TCI client confirms only the part of the path it measures.

Desktop VAX channels and TCI audio preferences belong to **This computer**, even when the desktop window is connected to a remote Core. The desktop TCI server control can coordinate the Core server, which retains its own on/off state. iPhone/iPad **Tools > VAX Audio** and **Tools > TCI Server** pages operate the Core computer directly. A missing or gray phone tool can mean the Core build or radio does not offer it.

For desktop audio and meter checks, start with [Audio Chain](#trace-audio-levels-on-the-desktop),
[receive EQ](#compare-receive-eq-on-one-slice), [TX Audio Check](#read-the-eq-spectrum-and-check-the-microphone-off-the-air),
[temporary trims](#use-temporary-transmit-audio-trims), [WaveNode](#compare-radio-and-wavenode-readings)
or [HF-Auto](#try-the-hf-auto-meter-on-the-desktop).

## Log a contact

Open **Containers > Applets > QSO Log**. The TX line follows your transmit slice. The RX line shows the active receive slice separately. Connect to the radio, enter a callsign and check the reports. You can also enter the station's grid, name and a comment.

**Log QSO** saves the current UTC time, TX frequency, band, mode and your entries to the local SQLite logbook. USB and LSB are stored as SSB with a submode. CWU and CWL are stored as CW. The applet asks before adding a possible duplicate. An identical record is kept once. After a save, the reports stay ready for the next contact. **Clear** resets the station fields without saving. **Logbook** opens the searchable list. Live radio reporting and local contact logging work independently. Contacts are saved locally. To send new ones to Wavelog as well, enable QSO uploads below.

## Browse the Core logbook

Open **Tools > Logbook** on the desktop. The Core keeps the shared SQLite database in `station-logbook.sqlite` beside its settings. A desktop hosting the station uses this database directly. Each paired desktop keeps a separate SQLite copy for each Core under `logbook-replicas` in its local application data directory. All paired desktops on that Core can read and add contacts.

The desktop saves locally first. If the connection drops, you can still search, export and import from the open logbook. Pending contacts are sent when the same Core reconnects. **Log QSO** requires valid radio information. Wait for **Synced with Core** before relying on another computer's copy. If the Core database is replaced, synchronization pauses to protect the existing copy.

**Moving an earlier logbook** — Older builds keep `logbook.sqlite` on each desktop. Export it as ADIF from the older build and import it on the intended Core. Nereus leaves the original database untouched. Only contact records transfer through ADIF. Finish pending Wavelog uploads in the older build first.

1. Choose **Import ADIF…** and open an `.adi` or `.adif` file. The original file stays in place. The status line reports imported contacts and identical records skipped.
2. Type any part of a callsign to filter the list. Clear the search to see all contacts. **Previous** and **Next** move through the results, newest first. Times are UTC.
3. Choose **Export ADIF…** to save the entire log, including contacts outside the search results. Choose a new filename to keep an earlier export.

Two records for the same call within two minutes are possible duplicates when the band and mode agree or are missing. The logbook keeps both if the records differ, including when one carries a new confirmation. Importing contacts does not upload them to Wavelog.

## Check worked history

Type a callsign in **QSO Log** to see how many times you have worked that exact call and the latest contact's UTC date, time, band and mode. Case and surrounding spaces are ignored. A portable suffix such as `/P` counts separately. The history includes imported contacts and refreshes after a local save or ADIF import. On a paired desktop, history also refreshes when the local copy receives other operators' contacts from the Core.

To highlight DXCC opportunities, enable **Color spots by DXCC history** on the **Display** tab of **Spot Hub**. This setting starts off. Red marks an entity you have never worked, orange a new band for that entity and gold a new mode group on that band. Calls already worked at the entity, band and mode group level keep their usual colors. A new callsign can belong to a familiar entity. **Override Colors** takes priority on the panadapter.

## Upload new contacts to Wavelog

On the Core computer, open **File > Settings... > CAT & Network > Wavelog** in the hosting desktop. For a headless Core, configure and remember the key using the same settings and operating system account before starting the daemon. Enter the server URL and a **v1 (Legacy) Read/Write API key**. The same connection works for live radio updates and QSO uploads. Either can be enabled on its own.

1. Click **Load stations**. Wavelog v1 uses the key in the station lookup URL. Use HTTPS and keep server access logs private.
2. Choose the **Station profile** that should receive contacts. This is a Wavelog station location, separate from the NereusSDR profile and radio name.
3. Enable **Automatically upload new contacts from QSO Log**. To resume automatically after restarting, also enable **Remember API key on this computer**.

Only the Core queues uploads. Each new QSO and its pending upload are saved together in the Core database if uploads are enabled when the Core receives the contact. An offline client's contact uses the Core's destination at synchronization time. A desktop sync confirmation means the Core has the record. Wavelog delivery is separate. Existing contacts and ADIF imports are excluded from automatic uploads.

If Wavelog is unavailable, Nereus retries automatically. **Retry now** also retries rejected contacts. If Wavelog rejects one record, later contacts can still go through. Check write permission and the station if the entire queue pauses. Turn uploads off to pause delivery or change stations. Pending contacts stay with their original server and station. Select that same station and enable uploads again to resume them.

## Send radio settings to Wavelog

On the desktop, connect to a radio and choose the TX slice. Open **File > Settings... > CAT & Network > Wavelog**.

1. Enter your Wavelog **Server URL**, including any installation subdirectory. Use HTTPS. A server on the same computer can also use HTTP on localhost.
2. Enter a **v1 (Legacy) Read/Write API key** and a **Radio name** that identifies this operating position in Wavelog.
3. Optionally check **Remember API key on this computer**. Nereus uses Windows Credential Manager, macOS Keychain or the Linux desktop Secret Service through `secret-tool`. If the credential store is unavailable, you can still use the key for this session.
4. Click **Send test update**. This sends the current frequencies and modes once. Check **Last radio update** for acceptance and the UTC time.
5. Check **Send live radio updates to Wavelog**. You can close Settings. Select the matching radio in Wavelog.

The TX slice supplies the primary frequency and mode. The active receive slice in this window supplies the separate RX values. Tuning another receiver leaves the TX frequency alone. Updates pause when there is no connected radio or TX slice. This feature never keys the radio or creates a contact.

With a remembered key, live updates resume at startup if you left them enabled. Clear **Remember API key on this computer** to delete the saved key and keep using it for the current session. Turn off live updates before editing the connection details. Changing the server address clears the previous key.

If Wavelog rejects the key, check its write permission. If you see an unexpected response, check that the address goes directly to Wavelog without a redirect. You can also enter the complete URL ending in `/api/radio`.

## Route receive audio through VAX

### Desktop setup

Start with a connected radio and an active slice tuned to the signal you want to decode. Open **File > Settings... > Audio > Digital modes**. Its **VAX** part has a card for each of **VAX 1** to **VAX 4** with **On**, **Device**, **Format**, **Used by:**, **Activity:**, **Rename…** and **Copy name**. On Mac and Linux NereusSDR makes the devices itself and **Device** names them. On Windows **Device** is a picker: choose a virtual cable per channel, as described in [Choose cables for digital modes](01-desktop-connect.md#choose-cables-for-digital-modes). For the channel you intend to use:

1. Turn **On** on. The channel becomes available as an audio input to consumer applications. To route a receiver, select its VFO and use the VFO's **VAX** tab/channel selector to assign the desired VAX channel. The VAX applet's slice-letter tag confirms which receiver is assigned. Use distinct channels if you need separate receiver feeds.
2. Use **Rename…** to give the channel a recognizable name if your operating system or decoder lists several similar NereusSDR devices. Use **Copy name** when you need the exact device name to paste into another program (on Linux it copies the PipeWire node name). This name does not change the slice being routed.
3. Read **Format** and **Used by:** as status, not selection controls. The operating system exposes the VAX source when the channel is on; choose the matching NereusSDR VAX source in the external digital program.
4. Show the **VAX** applet from the desktop applet/container controls (**Tools > VAX Audio...** opens **File > Settings... > Audio > Digital modes**, not the applet). The VAX row is labeled by channel number and assigned slice letter. The applet also lists channel device and contributing slices, with RX level, meter and mute; its transmit row, labeled **TX:**, shows the transmit slice and TX level/meter. RX mute suppresses only that VAX channel for apps, not the speaker. TX gain controls the VAX transmit level and may be disabled when transmit settings are not permitted. Its level control changes the level delivered to that virtual output; **Mute** suppresses only that VAX tap and does not mute the normal speaker output. Unmute and confirm activity on the row while a signal is present.

The desktop page configures VAX sources on this computer, including when the receiver stream arrives from a remote Core. On Windows the cable you pick is the operating-system device; on Mac and Linux NereusSDR makes it. If a channel is enabled but the program receives silence, verify in order: the channel is routed to the intended slice, that slice is producing audio, the row is not muted or turned down, the program selected the same VAX endpoint, and the operating system still has the virtual device. Re-select the device, or press **Rescan** on Windows, after changing audio drivers. An exposed channel with no consumer means the application has not opened it. A live level does not certify a decode.

On Linux, if speech sounds an octave too low, run `pactl list short sources` while the channel is on. The matching `nereussdr-vax-1` through `nereussdr-vax-4` row should show `float32le 2ch 48000Hz`. If it shows `s16le`, close the old desktop and reopen the channel with the updated build. Leave the system audio defaults alone. If the log says `load outcome is unresolved`, keep the log for a support report. The app preserves the old channel until it can verify ownership.

### Phone and iPad

Tap **Tools > VAX Audio**. This is a Core tool: the Core computer must have a supported virtual audio backend and an available VAX device. Each **VAX 1 to 4** card shows the device name, contributing slice or slices, **Level** slider, **Meter**, and **Mute** switch. While a signal is present, use the meter to check the channel, adjust **Level** to change that VAX feed for apps, and switch **Mute** on/off to silence/restore only that channel for apps. The main speaker remains unaffected. The **VAX microphone** card on the phone shows the transmit slice, **Level**, and meter. Its level adjusts the VAX TX microphone gain; it is disabled when this phone cannot transmit, and the reason/refusal appears below. The page shows the Core's latest refusal after a rejected change. If channel or meter status reports that the Core/build does not provide it, follow that reason; older Core versions may omit the channel or level stream. The phone does not create a virtual device on the phone itself. A remote receive-audio path may have lower quality than local audio; use a local Core-side application for decoding when network audio degrades the signal.

[![Desktop Digital modes page with VAX channel cards, format fields and consumer status](images/desktop-modes-audio.png)](images/desktop-modes-audio.png)

*VAX receive channels before routing, rendered for the native audio build on a Mac: the cards are off and no program is using them. Check On, format and Used by independently. The separate TX endpoint is described below.*

## Send transmit audio from a digital application

Begin with a running desktop audio engine and a supported virtual audio backend. Enabling numbered VAX channels is for receive feeds; the TX input is separate. On macOS, choose **NereusSDR TX** as the digital program's audio output. With the Linux PulseAudio/pactl backend, choose the **NereusSDR TX** sink. With native PipeWire, route the program's audio output to the **NereusSDR TX input** stream in the system's audio graph; do not choose a numbered RX source as the TX destination. NereusSDR reads that incoming stream as transmit audio. Select **VAX TX (virtual device)** under **Source** in desktop **File > Settings... > Audio > Microphone**. Confirm the selected source and TX audio indication before transmitting, and use the ordinary transmit ownership, band, interlock and power checks in [chapter 5](05-transmit.md). This path works on macOS and Linux. The headless **nereusd** service publishes neither RX nor TX VAX devices; a running desktop audio engine is required for this virtual-device workflow. On Windows the receive channels use the cable you pick for each of **VAX 1** to **VAX 4**. Windows has no separate VAX transmit device, so **VAX TX (virtual device)** is grayed there, with this route in its tooltip, and so is the **VAX** toggle on the **Phone/CW** applet; a VAX source chosen earlier opens as **PC Mic**. To transmit a program's audio, set the program's audio output to a virtual cable, then open **File > Settings... > Audio > Microphone**, choose **PC Mic**, and pick the other end of that cable (its recording side) as the **Device** in the **PC microphone** card.

Do a receive-only check first. Confirm receive audio reaches the decoder and that the decoder's own status changes. For transmit, use a permitted, coordinated test at a safe power and frequency. Confirm TX ownership and the intended VAX source before keying. If the RF transmitter does not key, investigate the displayed TX refusal; changing VAX routing cannot grant TX ownership or clear a radio protection. Do not assume the program's transmit button keys the radio unless it is explicitly configured to use a supported control path.

## Configure TCI audio

On the desktop, open **File > Settings... > Audio > Digital modes**, in its TCI part. This controls the TCI audio bridge on this computer. Set **Slice A rate** to a rate supported by the connected client. The offered rates are 24, 48, 96 and 192 kHz (default 48 kHz). This page does not expose Slice B, C or D rate controls; C and D are explicitly unavailable over TCI.

Under **Audio stream**, choose the **Format:** and **Channels:** the client can decode, and the **Block size:**. The block size is also set on **File > Settings... > CAT & Network > TCI Server**; its default is 2048 samples. The formats are Int16, Int24, Int32 and Float32; channel count is mono or stereo. A mismatched client format can produce silence or invalid audio. Use the client's documented supported format, then reconnect the client and check its stream status. **TX channel** selects Left, Right or Both for transmitted audio. **TX buffering** controls the bridge's transmit audio buffer: a smaller value reduces delay but leaves less tolerance for uneven client delivery. If TX audio breaks up, increase buffering gradually and confirm the result at the receiver.

TCI streams are independent of the main speaker mute. The TCI applet provides Slice A and TX gain controls; use those stream-level controls to diagnose a TCI-only level. TCI audio setup is local to this desktop, including when it operates a remote Core.

## Start and monitor a TCI server

On desktop, open **File > Settings... > CAT & Network > TCI Server** or **Tools > TCI Server...**. If the TCI tool is unavailable, confirm the build includes WebSocket support. In Setup:

1. Turn on **Enable TCI Server**. Choose **Listen on** and **Port**. The listen address determines which network interface can accept connections. Use an interface reachable by the client and avoid exposing a server to a network you do not trust.
2. Review **Send initial state on connect** and the server options. The page also has **Compatibility** and **VFO Quirks** groups (for example **CW becomes CWU above 10 MHz** and the RX2 VFO choices), an **IQ Stream** group (**Always stream IQ**, **Swap I/Q channels**) and a **Sensors** group. Leave compatibility and emulation options off unless the client requires that protocol behavior.
3. Read the displayed **Status**. Open the TCI log if a client cannot connect; use the logged connection or refusal detail to correct the listen address, port, firewall or client target.
4. Configure the external client with the displayed host and port. Return to the TCI status/app applet and verify the client appears in **Clients**. A successful WebSocket connection does not mean that the client owns transmit control. In a remote window, a TCI program that keys with its own audio sends that audio, or silence, and never the microphone. Review the server options by their displayed labels: ExpertSDR3 protocol emulation, SunSDR2 PRO device emulation, CWL/CWU presented as CW, and sending initial state to new clients. On the phone, these options apply to apps connecting from that point onward and may be unavailable while on air.

To fill a connected logger's callsign field, click a spot label on the
desktop panadapter or select a spot from a cluster. **Tools > TCI Server...**
shows `clicked_on_spot` with the call and frequency in hertz, followed by
`rx_clicked_on_spot` with the receiver and channel. This works with automatic
mode switching off. A logger on the Core also receives clicks on spots shared
by that Core when you control the receiver and both ends support this feature.
Spots received only on the desktop stay local.

TCI refuses a connection that comes from a web page, so a page open in your browser cannot key the radio. Native TCI programs connect as usual. If a TCI program stops answering while it holds the key, NereusSDR releases the key after about 3 seconds, as if the program had disconnected.

Before a TCI program requests transmit, confirm that the desktop window
hosting its server holds the station’s **TXcontrol**, using the ordinary
station transmit-holder indication. The external app does not become a
station device or acquire unheld station transmit merely by connecting.
An accepted TCI key can then acquire the separate app TX-audio lock. The
client’s TX/audio indication is evidence after an accepted request, not a
pre-key station-ownership control. If keying is refused, inspect the owning
window’s station permission first, then the app/server reason. The TCI applet
has status and RX/TX audio gain controls; those gains affect TCI streams,
not the main speaker route.

On iPhone/iPad, open **Tools > TCI Server** to inspect or operate the Core computer's server, port, options and connected clients. This is a Core control. A Core may not include or enable the server even when the desktop has its own TCI server. The phone page shows the Core server switch, port, station address when available, error/status, four options, and connected app rows with name, address, subscriptions, last command and TX badge. Use **Disconnect** only after confirming the app; the page asks first. If a control is unavailable, follow its capability/readiness or on-air reason.

[![Desktop TCI Server settings separating this-window and Core server controls](images/desktop-tci-server-workspace-original.png)](images/desktop-tci-server-workspace-original.png)

*TCI Server has two groups. **This window's server** is local to the desktop: here it listens on this computer only (127.0.0.1), port 50001, and its status reads Stopped. A note under it says the Core also serves TCI at port 50001 for apps on the Core's computer. **The Core's TCI server** group shows where the Core listens and its options. A chosen port is not a connected-client readback. This is a capture of the workspace-look window; no server was started for the figure, and the groups below these two are not shown.*

## Set DIG and RTTY offsets

Select the slice you intend to configure and choose **DIGU** or **DIGL** from its mode controls. The slice's **DIG Offset** control shifts the digital audio passband offset in hertz. Adjust it in small increments while watching or listening to the decoder, then verify the displayed value and decoder response. This offset only positions the receive/transmit audio passband; it is not a decoder, CAT connection, or automatic frequency correction.

When **DIGL** is selected, the RTTY controls expose **Mark** and **Shift**. Use the adjacent decrease/increase arrows or change the displayed value. Mark is the mark tone frequency; Shift is the separation between mark and space. The controls accept Mark from 1000 to 3500 Hz and Shift from 50 to 1000 Hz. The shown initial values are 2295 Hz and 170 Hz. Confirm the external RTTY program is configured for compatible tones and that the selected audio route is the one in use. NereusSDR provides these offset controls, not an integrated RTTY decoder. CAT control is a separate feature, described in [Control NereusSDR from CAT programs](#control-nereussdr-from-cat-programs). For the mobile modes page, see [chapter 7](07-iphone-operate.md).

## Choose the computer and route

For the worked route below, use macOS or the Linux PulseAudio/pactl backend, and run the desktop NereusSDR window and the external digital program on the same computer. VAX carries the selected receiver to that computer’s audio system, and the separate **NereusSDR TX** output device/sink carries the program’s transmit audio back into NereusSDR. With native PipeWire, the TX destination is an input stream that needs a system audio-graph link; follow [the backend-specific TX directions](#send-transmit-audio-from-a-digital-application) rather than looking for a PulseAudio sink. A VAX RX channel is not the TX input. The program must support selecting an operating-system audio device; this chapter does not assume or specify its own rig-control or automatic-keying settings. If the program also controls the radio, see [Control NereusSDR from CAT programs](#control-nereussdr-from-cat-programs).

With a remote desktop session, the VAX devices belong to the computer running that desktop window. Eligible Core receiver audio can feed the remote window's VAX output, so an external program on that same computer can consume it. With **VAX TX** as the transmit source, the remote window sends the Core what programs on this computer write to its VAX TX device. The external program and any audio endpoint must be on the same computer as that VAX device. After a dropout, the remote window's VAX output keeps a larger reserve, up to a quarter second, so later short pauses in the network link are not heard. After 10 minutes with no dropout it shrinks again the next time the Core's audio goes quiet. The larger reserve moves a digital program's DT by up to about 0.12 s. The phone's **Tools > VAX Audio** and **Tools > TCI Server** pages address the Core; they do not create an audio device on the phone. A headless **nereusd** process does not publish the VAX endpoints described here.

Use VAX when the external program needs audio endpoints and NereusSDR will
key the radio manually. Choose TCI only when the program supports the TCI
protocol and needs subscribed receiver audio or TCI control. In that route,
receive audio travels from the server’s subscribed slice to the client; a
client supporting TCI transmit can return audio and request keying.

For a desktop-hosted TCI server, first verify that the owning window/device
holds station transmit control. Set the server’s sample rate and format to
values the external program supports, then use the server/client list and
**TCI Clients** to check connection and receiver subscription. The separate
app TX/audio indication appears after an accepted request. Connection,
subscription and station ownership do not prove decoding or RF output. A
Core-hosted server uses the Core’s transmit authority; the phone’s TCI page
controls that service rather than granting the external program its own
station ownership. Follow the displayed refusal when authority is unavailable.
See [Configure TCI audio](#configure-tci-audio), [Start and monitor a TCI
server](#start-and-monitor-a-tci-server), and [Inspect the desktop TCI client
chain](#inspect-the-desktop-tci-client-chain) for their actual controls.

## Worked route: receive through VAX, key from NereusSDR

This procedure uses macOS or Linux PulseAudio/pactl, one desktop slice, one external audio-input consumer, and NereusSDR’s own transmit controls. Native PipeWire uses the separate graph-link alternative described [above](#send-transmit-audio-from-a-digital-application). It does not configure a digital program's undocumented controls. Do the receive check before preparing transmit:

1. Connect the radio, select a slice you control, tune the signal, and set the appropriate digital mode and passband. Set **DIG Offset** only when the signal or decoder requires an audio passband shift; it is not frequency correction. For phone-only step sizes and controls, use the mobile directions under [Set DIG and RTTY offsets](#set-dig-and-rtty-offsets).
2. On the desktop open **File > Settings... > Audio > Digital modes**, switch **On** for one channel, and assign that channel in the selected slice's VFO **VAX** tab. The **VAX** applet should tag the channel with that slice letter. If another VAX app already uses the channel, choose a free channel or knowingly share the summed feed.
3. In the **VAX** applet, confirm the assigned row is not muted and its level meter responds to the selected signal. The applet meter measures the NereusSDR tap. It does not show whether the operating system or decoder received the samples.
4. In the external program, select that same **NereusSDR VAX N** device as its audio input. Confirm its own input meter responds, then confirm its receive/decode status changes for the signal. A moving NereusSDR meter with a quiet program meter points to the device selection or audio-system link. If the program meter moves but no decoder result appears, recheck the signal, mode, passband and offset before changing the NereusSDR route. A decoder result is the last check in this receive chain; a VAX meter alone is not evidence of a decode.
5. To prepare a controlled transmit test, stop the receiver-only activity in the program and set its audio output to **NereusSDR TX**. In NereusSDR open **File > Settings... > Audio > Microphone** and select **VAX TX (virtual device)**. Check that the VAX applet's **TX** row identifies the intended transmit slice and that its meter responds when the program supplies audio. The VAX bus accepts a separate transmit stream; numbered RX VAX channels are not the TX destination. The device/sink selection in this example is for macOS and Linux PulseAudio/pactl; native PipeWire instead needs its TX input stream linked in the system audio graph. Windows has no separate VAX transmit device, so **VAX TX (virtual device)** is grayed there; a VAX source chosen earlier opens as **PC Mic**. To transmit a program's audio, set the program's audio output to a virtual cable, then open **File > Settings... > Audio > Microphone**, choose **PC Mic**, and pick the other end of that cable (its recording side) as the **Device** in the **PC microphone** card. Headless **nereusd** does not publish a TX device.
6. Before keying, check the normal transmit ownership, selected slice, band, interlocks and power state in [chapter 5](05-transmit.md). Use NereusSDR's own **MOX** control for this manual-key route; do not rely on an external program's keying button or CAT command; a program that keys through CAT is covered in [Control NereusSDR from CAT programs](#control-nereussdr-from-cat-programs). Key only for a coordinated test at a safe frequency and power, with the expected transmit audio. A refusal or an unkeyed transmitter is a station transmit-state issue; changing the VAX endpoint cannot grant ownership or clear protection.
7. Stop the program's transmit audio, turn **MOX** off, and confirm the transmit indication clears. In **File > Settings... > Audio > Microphone**, select the microphone source that was active before the digital test. Restore the prior microphone profile if it changed. Verify the source and profile readbacks before returning to voice operation; see [chapter 14](14-voice-profiles.md) for the profile controls. The VAX TX meter and the radio's TX state do not establish that a remote station decoded the signal.

If the selected Core or build refuses a VAX action, follow its displayed capability/readiness reason. If the route cannot produce a working TX endpoint on the host operating system, keep the session receive-only or use a separately documented, supported TCI client path. Do not translate a VAX setup into guessed external-program fields.

## What these controls do not provide

VAX and TCI route audio and client control. They do not add a built-in WSJT-X/RTTY decoder, IQ-over-VAX, TX monitor-to-VAX, or an automatic VAX mute during another slice's transmit. Use only the controls actually shown by the installed build. If an advertised advanced group is absent, it is not enabled by changing a parent checkbox.

## Control NereusSDR from CAT programs

CAT lets a logger, contest program or other rig-control program read and set the frequency, mode and other radio state, and key the radio, over a serial port, a network connection or a Hamlib rigctld connection. It carries commands, not audio: use VAX or TCI above for the audio path. A CAT program follows the same transmit rules as every other key source, so it can be refused for the same reasons.

Open **File > Settings... > CAT & Network** and use these pages, or choose **Tools > CAT Control...** to jump to the TCP/IP CAT page:

1. **Serial Ports** and **TCP/IP CAT** each show four channels, **CAT 1** to **CAT 4**. **Serial Ports** has **Enable serial CAT**; **TCP/IP CAT** has **Enable TCP CAT**, **Enable PTY** (a virtual serial port, macOS and Linux only) and **Enable Hamlib rigctld**, each network option with its own **Listen on:** and **Port:**. For a serial channel choose the **Device:**, **Baud:**, **Parity:**, **Bits:** and **Stops:**. A virtual serial port exists only while its channel is on.
2. Bind each channel to slices with **VFO A:** and **VFO B:**. A channel controls the slices assigned to it, whichever slice is selected on screen. If a bound slice is closed, the channel says so; pick another slice.
3. A network listener that is open to your network shows a warning: any device that can reach the port can tune and key the radio, and there is no password. Listen on the local address unless the program runs on another computer you trust.
4. **CAT Options** holds compatibility and automatic-information choices (**Report identity:**, **Send TCP welcome banner**, **Allow Kenwood AI command**, **Enable automatic frequency information**, **Report DIGL / DIGU as LSB / USB**, **Apply power limits to CAT power queries**, **Always recenter VFOs** and the RTTY frequency reporting offsets). Its **CAT Tester** sends one command on a channel and shows the reply; commands that transmit are refused there. **Show CAT Log…** opens the log.
5. **CAT PTT** lets a hardware push-to-talk line key the radio. Tick **Enable input PTT**, choose the **Input source:** (**None**, **CAT1** to **CAT4**, or **Physical** with a **Separate physical device:**); tick the box that begins **Legacy RTS wiring** (it samples the CTS input) or the one that begins **Legacy DTR wiring** (it samples the DSR input) to match your cable, and set the serial fields for a separate device. Opening the page or restoring settings never keys the radio, and NereusSDR never drives the RTS or DTR pins.
6. The **CAT** applet shows a light for each channel (hover for its state). On the pages, a network channel's status line shows whether it is listening, its address and its clients; a serial channel's shows its port state.

In a window signed in to a Core, the CAT channels above are the Core's. To control the window itself from a program on this computer, such as WSJT-X, open **File > Settings... > CAT & Network > rigctld**, tick **Enable rigctld**, and point the program's Hamlib NET rigctl at the **Listen on:** address and **Port:** (127.0.0.1 and 4532 unless you change them). The program controls the slice this window transmits on; when the window does not control that one, its active slice; failing that, the lowest-numbered slice it controls. It keys as this window. While it keys, what it plays into NereusSDR TX goes on the air, never this computer's microphone. While it is on the air, changes to the slice's frequency, mode, filter, band, TX antenna and XIT are refused, as the Core freezes them while transmitting. A slice the window only listens to is never tuned. VFO B is refused, so set the program's split operation to None or Fake It. **Status:** shows whether it is listening and how many programs are connected.

Test with a non-transmitting command first, such as a frequency change, and watch the slice follow. Then check that the program's keying button is refused or accepted as you expect: if the station does not hold transmit, the CAT key request is refused with the usual reason shown in the window, and changing CAT settings cannot grant ownership.

## Cable inventory and audio reset

Open **File > Settings... > Audio > Digital modes** on the desktop. At the foot of the VAX list, **Detected virtual cables** lists cable device names and whether each is an input or output. Press **Rescan** after installing or enabling a virtual cable. The page updates the inventory and opens first-run guidance when it detects newly added cables. This is inventory and guidance; pick the Windows cable for each channel in that channel's **Device** on the same page. On macOS and Linux, the supported VAX endpoints are created by their native backend.

**File > Settings... > Audio > Advanced** keeps the logs, the feature flags and the reset. Its **Reset** group contains **Reset all audio to defaults…**. The confirmation lists the device choices for the speakers, headphones, transmit input and VAX channels 1 to 4, the audio processing rate and block size, and the feature flags. **Cancel** leaves settings alone. **Reset all audio** clears those local audio preferences and makes first-run setup appear on the next launch. Per-slice VAX assignments are retained. In a remote desktop window, this resets the desktop computer's audio devices and leaves Core DSP settings alone. Revisit the audio pages and choose the needed local playback, microphone and VAX endpoints afterward.

The page's **DSP** sample-rate/block-size group and advanced IQ/TX-monitor/mute flags are gated as unbuilt in this baseline and hidden. They are not operator controls here.

## Inspect the desktop TCI client chain

The **TCI Clients** applet is in the default meter/container panel when WebSocket support is built. Show it from **Containers > Applets** if hidden. Its top line reports the local desktop TCI server bind address and port or **Server not running**. The local client list shows each app's peer address, reported name, connection duration, subscribed IQ/audio slice numbers, sensor subscriptions, active TX audio badge, last command and age, and dropped-frame count when nonzero. **Auto-refresh** updates once per second while the applet is visible; turn it off to freeze periodic refresh, or show the applet for an immediate refresh. Client connect/disconnect events also refresh the list.

For a local desktop client, its **Disconnect** button closes that client's WebSocket immediately. For an app attached to a remote Core, inspect the separate **The Core's TCI server** rows. They report app name/address, TX badge, subscriptions and last command. Their **Disconnect** requests removal from the Core and is disabled while that Core is on air; the tooltip directs you to try again when transmission stops. An empty client list means no apps are connected to that server. A server unavailable reason means the Core lacks that TCI capability. A listed connection and subscriptions do not confirm successful audio reception or permission to transmit.

## Trace audio levels on the desktop

Select a slice and open **Tools > Audio Chain…**. The RX heading identifies
the slice you had selected when you opened the window. To compare two
receivers, select the other slice and open a second window.

On a desktop hosting a shared station, **Audio Chain…** and **RX Equalizer…**
use the receiver selected in your window, even when a phone holds transmit
on another slice. If you lose control of your slice, its readings clear
and the EQ editor becomes read-only. Regaining control lets you edit again.

The rows show peaks in dBFS. Follow the signal from **Demodulated** through
**EQ**, **AGC** and **After NR** to **Output**. If **EQ · after NR** appears,
the EQ reading comes after noise reduction even though its row stays near
the top.

For **TX**, trace the signal from **Microphone** through **EQ**, **Leveler**,
**CFC** and **Compressor** to **ALC**. The **Leveler** row appears below
**Compressor**, even though the leveler processes the signal before CFC
and the compressor. The inspector only measures. It leaves the receive
gain, EQ curve and microphone profile alone.

| What you see | What to check |
|---|---|
| **OVER** | The peak reached or exceeded 0 dBFS. Follow the signal order above to find the first stage that went over. If that stage has a bypass, compare with it off before changing the next stage. |
| **Bypassed** | The stage is off or the mode bypasses it. |
| **Idle** on TX | Normal while receiving. Use the local audio check below to inspect a microphone off the air. |
| **Slice control required** | Select a slice you control. A listener can hear a slice without being able to inspect or edit it. |
| **Waiting**, **Unavailable** or **No fresh data** | Confirm the receiver is running and check the connection. A missing reading tells you nothing about the level. |

For a remote desktop, pair with a compatible Core. The Core supplies the
measurements. RX needs control of that slice. TX readings need the device
that holds transmit control. If the rows stay blank, check the versions on
both computers and the control indicators first.

## Compare receive EQ on one slice

Receive EQ starts off. For a listening comparison, choose a steady voice
signal, keep the speaker volume modest and make one small change at a time.

1. Choose **Tools > RX Equalizer…**. Check the slice number and **Shared
   default** or **Override** in the title. A change to the shared default
   affects every slice on the Core that follows it.
2. Select **Edit slice override** to work on this receiver alone. The first
   override starts with the shared curve. If you have used an override
   before, check the existing curve when the editor reopens.
3. Choose **Graphic · Legacy** for ten frequency bands or **Parametric** to
   adjust the frequency, gain and width of individual points. Select
   **Enable RX EQ** and make the change. **Undo** and **Redo** belong to this
   editor. Your transmit EQ and microphone profiles keep their own settings.
4. Toggle **Bypass this slice** to hear the same signal without EQ.
   Clear bypass to hear the EQ again. To move the EQ from before AGC to
   after both AGC and noise reduction, select **After AGC and NR**.
5. Clear **Edit slice override** to follow the shared default again.
   The slice's bypass switch still applies.

A newly added slice follows the same shared default or gets an independent
copy of the source slice's override. It also inherits the bypass choice.
Receive EQ operates in LSB, USB, DSB, AM, SAM, FM, CWL and CWU. A switch to a
digital mode bypasses it without erasing the curve.

## Read the EQ spectrum and check the microphone off the air

In **Tools > RX Equalizer…** or **Tools > TX Equalizer...**, choose
**Parametric** and turn on **Spectrum**. The trace starts off. Check its
label for the measurement point, **RX after NR** or **TX after ALC /
modulation**. The trace shows the signal at that point. The editable curve
shows the gain you asked the equalizer to apply.

- **Live** means readings are arriving. **Waiting** means none has arrived
  yet. **Held** means the displayed trace is old.
- **Peak hold** keeps the highest level at each frequency. Choose a decay
  in dB/s or use zero to retain the peaks until you clear the hold.
- **Floor** sets the bottom of the display. The floor beside **live** is
  measured from the quieter part of the current spectrum. Moving the display
  floor leaves audio gain unchanged.

[![Parametric receive equalizer with a flat ten-band curve, Spectrum on and the status RX after NR · waiting](images/desktop-rx-eq-spectrum-original.png)](images/desktop-rx-eq-spectrum-original.png)

*The cyan line joins the ten EQ points. Check the status beside Floor. In this disconnected example the spectrum is still waiting for samples.*

On a desktop connected directly to the radio, return to receive, leave
**TUNE** off and turn off **VOX**. In the TX parametric editor, select
**TX Audio Check**. Speak normally and look for a **live** trace. You can
open **Audio Chain…** alongside it. The check runs the transmit audio
processing and blocks transmission while active. Clear **TX Audio Check**
when finished. Closing the editor also stops the check.

If another device takes transmit control, the hosting desktop ends the
check, clears the microphone readings and releases the transmit block.
The handoff leaves the station in receive. To run another check, wait
until the other device releases transmit control and select the check again.

This check needs an available transmit audio path on the local computer.
It tests audio up to the indicated processing point. It cannot establish
RF output, antenna match or on-air audio quality. See
[Set TX equalization](14-voice-profiles.md#set-tx-equalization) for profile
and curve editing.

## Use temporary transmit audio trims

Open **Tools > TX Audio Guards…** while receiving. **Microphone drive**,
**TX EQ**, **CFC** and **Compressor** are independent switches on the Core.
All four start off. Enabling a guard leaves the corresponding processor's
on/off setting alone.

A guard reduces its stage in small steps after repeated high peaks. A
negative dB value shows the temporary reduction. When there is enough
headroom again, the reduction eases back toward zero. The saved gains
stay unchanged. Guards apply to voice modes during transmit or a local
**TX Audio Check**. They stay out of tuning and two-tone tests.

Trims clear at the end of a transmission or audio check. **Reset temporary
trims** clears the current reductions and leaves the switches as you set
them. Persistent high peaks can bring the reductions back. In **Audio
Chain…**, check the leveler before CFC and the compressor when tracing
a high peak.

On a paired remote desktop, change the switches while receiving with
transmit control and fresh Core readings. **No fresh data** leaves the
controls unavailable. A reset also needs current transmit control. If
**Reset unconfirmed** appears, check the holder and wait for a fresh
reading before deciding whether to retry. Resetting trims neither takes
control nor keys the radio.

While another device holds transmit control, the hosting desktop cannot
change the guard switches or reset that operator's trims.

[![TX Audio Guards with four unchecked switches, all temporary trims at 0.0 dB and the Reset temporary trims button](images/desktop-audio-guards-original.png)](images/desktop-audio-guards-original.png)

*All four guards are off here. A trim of 0.0 dB means that stage has no temporary reduction.*

## Compare radio and WaveNode readings

**RF Power** sets relative drive. Output in watts varies with the signal,
especially on sideband. Hover over **Power** or **SWR** in the TX applet
to check the source. When an operating Power Genius or RF-Kit amplifier supplies the
main reading, **DRIVE** shows the radio's measured output. The gauges
clear on return to receive.

**Sample received** tells you when the desktop last received the reading,
even if the value stayed steady. **Sample age unknown** appears when the
desktop cannot tell how recently the source measured it. This includes
a reading mirrored from a paired Core. **Last power change** only tells
you when the number changed. A steady value alone cannot confirm that
the feed is still live.

**Tools > WaveNode…** reads a compatible external meter data source (MMIO).
A provider must supply the measurements. Connecting a USB meter alone
does not create a feed. An empty selector and [No fresh measurements](images/desktop-wavenode-waiting-original.png)
mean you should check the provider before interpreting the meter.

### Add a local meter data source

On a desktop using its built-in Core, open **Tools > Meter Data Sources
(MMIO)…**. The following example uses a program on the same computer
that publishes sensor readings as JSON. You can check the display with
simulated readings while the radio stays in receive.

1. Click **+ Add**. This immediately creates a source named **New data
   source** and starts a receive-only UDP listener on the loopback address
   `127.0.0.1`, port `9000`. Pick a different unused port if needed.
2. Give the source a recognizable **Name**. Set **Connection type** to
   **UDP listener**, **Format** to **JSON** and **Direction** to
   **In (receive)**. Keep **Host** at `127.0.0.1` for this test. Match the
   **Port** to the destination your provider uses.
3. Click **Apply changes** to restart the source. Select it again and check
   **Values received**. For example, the provider could send this simulated
   sensor 1 report once a second, one JSON object per UDP datagram.

```json
{"fwdpwr1":25.0,"refpwr1":1.0,"swr1":1.5}
```

Expect 25 W forward, 1 W reflected and SWR 1.50. The names must match
exactly. A nested object produces different names. If the list is empty,
check that the sender and listener agree on the address, port and format.
To verify the feed, vary the simulated values and check the live panel
below. Stop the sender after the test. Select the test source and click
**Remove** if you do not want it to start again.

For an existing provider, match its actual connection type and format.
The editor also offers **TCP listener**, **TCP client** and **Serial**.
For a serial feed, match **Serial device** and **Baud rate**. Serial input
requires a build with Qt Serial Port. Keep meter inputs on **In (receive)**.

### Use a provider on a headless Core

The Core owner can set `NEREUS_WAVENODE_MMIO=1` in the `nereusd` service
environment. This starts **all** MMIO sources already configured in that
Core profile. Review the saved connections and directions first. Restart
the service only while the station is idle. To stop loading those sources,
remove the variable and restart at the next idle interval.

A paired desktop can read the station's WaveNode data. The remote window
cannot create endpoints on the Core. Setting the variable alone leaves
the list empty if the Core has no configured providers.

### Show the readings on a panel or meter

1. Open **Tools > WaveNode…**. Choose the provider and a sensor from
   **Sensor 1** through **Sensor 4**. Look for **MMIO · live** and compare the
   forward and reflected watts with the provider. On the crossed-needle
   face, multiply both scales by the factor at the bottom. At **×10**,
   a forward reading of 5 means 50 W. The factor changes automatically
   to fit both needles. The numbers below the face already show watts.
   Select **Round** for a single scale. Both needles start at zero on
   the left. The longer teal needle shows forward power and the shorter
   orange needle shows reflected power.
2. Keep the panel visible and hover over **Power** or **SWR** in the TX
   applet. The WaveNode report appears alongside the main source. The main
   gauge keeps its radio or amplifier reading.
3. For a permanent panel, choose **Containers > New Container...** or
   **Containers > Edit Container**, select **WaveNode** under **Available**,
   click **Add →**, then **Apply**. Check the live panel after applying.
4. To reuse a reading, right-click the provider in the live WaveNode panel
   and select **Copy MMIO source UUID**. Use this full identifier for a
   remote source. In the container editor select a meter with **Advanced
   bindings** and paste the ID into **MMIO source UUID**.
   For sensor 1, enter **fwdpwr1**, **refpwr1** or **swr1** in **MMIO
   variable**. Change the final digit for another sensor. Apply and check
   the source and units. See [container setup](10-customize.md#create-and-configure-a-source-associated-container)
   for layout and display options.

The panel needs both power readings to draw the needles. The word **unavailable** for SWR
means no valid ratio is available. Measurements expire after two seconds
and can disappear sooner if the remote link stops updating. Check the
provider, sensor and variable names if **No fresh measurements** persists.
A missing value is different from a measured zero.

For a bench check, compare a known feed with the panel and a bound meter.
Pause that test feed and verify that the readings clear, then resume it.
For a discrepancy, record the desktop and Core builds, provider, sensor,
units and simultaneous values. A simulated feed checks the display and
data path. A physical sensor still needs a comparison with a reference
meter before you rely on its accuracy.

## Try the HF-Auto meter on the desktop

Open **Tools > HF-Auto…**. This read-only meter displays Palstar HF-Auto status reports. It never sends commands, selects an antenna or changes radio power. Hardware accuracy still needs verification against the tuner's front panel.

To keep the meter on screen, open **Containers > Edit Container** or **Containers > New Container...**. Select **HF-Auto** under **Available**, click **Add →**, then **Apply**. The editor preview stays inactive. The live meter follows the input selected under **Tools > HF-Auto…** in that window, independently of the container's slice.

### Run the demo without hardware

Click **Demo**. Check for **Demo · synthetic data**, 14.180 MHz, ANT 1, 42 W and SWR 1.26. A deliberately damaged report increments the bad checksum count. Both bars clear at about three seconds. At 4.5 seconds the display recovers with 7.050 MHz, ANT 2, 90 W and SWR 1.60. Bypass clears both readings. The last report shows 0 W with no SWR, then playback ends. No serial port opens.

[![Read-only HF-Auto demo showing a synthetic report 71 ms old with 14.180 MHz, antenna 1, 42 W and SWR 1.26](images/desktop-hf-auto-demo-original.png)](images/desktop-hf-auto-demo-original.png)

*Check the source above the frequency. This is the first simulated report. The report age shows when the meter last received data. A tuner can hold an earlier peak and SWR.*

### Compare a local tuner and save a sample

1. Connect the tuner to a dedicated serial port on this computer. Close other applications using that port. Click **Refresh**, select **This computer** with the correct port name, then click **Start**. This choice works even when the radio is on a remote Core.
2. Check the source and report age. Compare the mode, frequency and antenna with the front panel at the same instant. The age tells you when the report arrived. The tuner can retain its last peak power and SWR after RF stops. After two seconds without a valid report the meter clears. It omits power above 255 W and SWR at zero power. On some firmware even lower readings can be blank when flags make the value uncertain. A blank means unavailable.
3. Click **Capture…** and choose a private location for the `.hfa` file. The recording includes every incoming byte from that port, including damaged data. Review it before sharing. **Finish capture** saves the file. Recording also ends when you close the dialog, reach ten minutes or reach 1 MiB. An empty recording produces no file.
4. Click **Stop** to release the input. Closing the dialog alone leaves the input available to containers. Click **Replay…** and open your file. Check for **Replay · recorded data** and compare the sequence with your observations. If the port disconnects, reconnect it, click **Refresh** and start again.

For a useful test report, include the platform, application build, tuner firmware, timestamps and matching display readings. You can check this workflow with the station idle. No transmission or tuning is needed.

### Read a tuner attached to the Core

The Core owner can enable sharing by setting `NEREUS_HF_AUTO_PORT` in the `nereusd` service environment to the Core's Qt serial port name, for example `ttyUSB0` on Linux without the `/dev/` prefix. The service account needs access to that port. Restart the service only when the station is idle. Remove the variable and restart to disable sharing.

On a paired desktop select **Core · HF-Auto** and click **Start**. **Core · unavailable** can mean the Core lacks support, the session isn't paired or the Core could not open the configured port. Check pairing and the Core log. Only local inputs support **Capture…**. A desktop cannot change the Core's port, and the Core never shares recordings or demo data.

For RADE receive and FreeDV Reporter, see [chapter 15](15-rade-freedv.md). For Spot Hub sources, see [chapter 16](16-spots-reporters.md). For receiver noise reduction and filter setup, see [chapter 13](13-receiver-dsp.md).
