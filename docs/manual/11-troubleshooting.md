# Troubleshoot operation

Start with the indicator or message that changed. Check whether the problem is on this device, the shared Core, or the radio link before changing settings. For shared receiver and transmit access, use the ownership steps in [chapter 8](08-shared-core.md); another device's slice can be visible while remaining read-only.

## The Linux AppImage stops before the splash screen

Launch the AppImage from a terminal to see the error. If it reports a missing
`libOpenGL.so.0` on Debian or Ubuntu, run `sudo apt install libopengl0` and
start the AppImage again. This library belongs on the computer running the
desktop. A headless Core does not need it.

## The desktop cannot connect to the radio

1. Open **Radio > Connections…** (or **Manage Radios…** in a radio-panel window) and follow the [connection flow for this window](01-desktop-connect.md). In **Connections**, scan for and select the radio, then click its **Connect** button. A dedicated remote window using **Manage Radios…** can open **This Core** instead; inspect that Core's radio and link state.
2. If the radio is absent from discovery, confirm its power and this computer's network, then scan again. Use **Add Radio…** in the Connections picker, or **Add Manually…** in the local radio panel, for a known radio address.
3. For a Core session, inspect **File > Settings... > Cores > Your Cores > Overview** for this window's current control and audio/display paths, then **Audio with the Core** for format/health and **Retry audio** when enabled. Open **Tools > Network Diagnostics...** to inspect the network state. Check cabling, interface selection, and the route between the computer/Core and radio. Retry from the connection dialog and confirm the connection indicator changes.

**Radio > Connect** reconnects the last selected target when available. Use **Connections…** when choosing or changing a picker target. For a saved Core address, inspect **File > Settings... > Cores > Your Cores > Addresses**; retaining a verified address does not switch the current connection.

Do not infer that a radio is connected merely because the application opened. The spectrum and radio status indicators should update after connection.

**The radio at ... did not answer, so its model is not known.** You added it by address with the model on **Auto-detect**, and it has not answered yet. Check that it is on and that the address is right, then connect again, or edit the entry and choose its model. **Waiting for radio** in the title bar means auto-connect is still looking for a radio that is starting up; press **Stop waiting** to end it. After a lost link it means NereusSDR is looking for the radio again; **Cancel retry** in **Connections** ends that.

**The radio did not answer. Check that it is on and that no other program is
using it.** You pressed **Connect** and nothing came back. A Protocol 1 radio is
sent its start message up to five times before you see this.

## The desktop could not take ownership of this Core profile

If you see **No Core answered** with a local `nereusd-control` path at launch, check for another copy of NereusSDR on this computer. The desktop checks local profile ownership even when your radio uses a remote Core. The remote station may still be connected in the first window.

- To keep using the first window, choose **Quit** in the new copy.
- To switch builds, wait until the station is idle. Quit the first copy normally, let it finish saving and choose **Retry** in the new copy.
- If you run a separate local Core, check which account, configuration and profile it uses. Leave its files in place. If the error persists, save the message and the build versions for a support report.

## NereusSDR says the profile is in use on another computer

A profile folder that came from another computer, after a crash there or from a backup, can still be marked as in use on that computer.

- If the folder is on a disk in or plugged into this computer, NereusSDR takes the profile over without asking and notes it in the log. If the other computer can still reach this folder through a network share or a sync service, quit NereusSDR there. Two computers using one profile can overwrite each other's settings.
- If the folder is on a network drive, or on a kind of disk NereusSDR does not recognize, the window names the other computer and offers **Take Over** or **Quit**. **Quit** is the default. If NereusSDR is running on the other computer, quit it there first. Choose **Take Over** only when it is not running there.
- A Core does not ask. It stops, and its log names the other computer and the profile's lock file. Stop NereusSDR on the other computer, or, if it is not running there, move that file aside and start the Core again.
- If NereusSDR could not remove the mark, or could not read which computer set it, the message names the file. Quit NereusSDR wherever it is running, then try again. If it is not running anywhere, move that file aside and start NereusSDR again.

## An external meter is blank or the adapter is missing

- For [HF-Auto](09-tools.md#try-the-hf-auto-meter-on-the-desktop), run **Demo** to check the display. A demo does not check the serial cable. Stop playback and select the tuner input. For a local tuner, close any other application holding its port. For a Core tuner, confirm the station owner configured the port and your connection is paired. A missing power or SWR value can mean the report was too old or ambiguous.
- For a [WaveNode on USB](09-tools.md#read-a-wavenode-over-usb), read the status line in **Tools > WaveNode…**: it names a missing driver or permission, or another program holding the meter. For a meter data source on [WaveNode](09-tools.md#compare-radio-and-wavenode-readings), match the provider and sensor number. On a local Core, check **Tools > Meter Data Sources (MMIO)… > Values received**. For a remote provider, check the source on the Core's computer. A missing or stale reading is different from zero watts.
- For [USB band output](17-hardware-antennas-calibration.md#send-band-data-to-a-usb-adapter), check the board, adapter location, USB permissions and driver on the computer where the adapter is plugged in. **This computer** and **Core** keep separate selections. Leave external equipment disconnected while checking the output.

## The iPhone cannot reach its Core

Read the **Core isn't answering** sheet and its tried-path results. If it says local-network access is denied, open iOS **Settings > Privacy & Security > Local Network**, allow NereusSDR, then tap **Try again**. Otherwise check that the Core computer is awake, its NereusSDR Core switch is on, and the home internet or intended remote route is available. Reconnect on the same Wi-Fi first when at the station. If the app says the Core or app needs updating, follow the named side of the version message; the sheet says which one must be updated.

An older Core may connect while leaving individual Tools entries marked as needing a newer Core. That is a feature/version limitation, not a failed radio link.

## There is no receive audio

On desktop, confirm the selected slice is receiving, unmuted, and has **AF** above zero. Check the computer's output device in **File > Settings... > Audio > Outputs** (the card names a device that is **not connected** or **in use by another program**) and the operating system's output volume. If the spectrum moves but audio is silent, inspect the selected audio route before changing DSP controls. For digital software, check the VAX channel meter and mute state in the VAX applet; a silent VAX path can coexist with normal speaker audio.

On iPhone/iPad, check the phone's output route and volume, then open **Tools > Connection and performance**. The audio charts distinguish Core source frames, received packets, phone decoding, and playback underflows. Incoming traffic alone does not prove audio reached the speaker. A rising underflow count points to phone playback or link timing; capture the time and selected route before retrying.

## PTT is refused or a TCI or CAT program will not transmit

Check the selected TX slice and the transmit permission/ownership indication. When another device holds transmit, this device cannot key until a supported takeover succeeds. Desktop offers its transmit takeover workflow; on the phone, use **Take transmit** in the TX panel or in the refusal notice and confirm in the sheet. An unheld transmitter has a separate first-human-key path, described with its RF prerequisites in [phone transmit preparation](07-iphone-operate.md#prepare-and-transmit-voice-from-the-phone). Do not repeatedly tap PTT to clear an ownership refusal. A TCI client also needs the owning window's **TXcontrol**. Confirm the server is running at **File > Settings... > CAT & Network > TCI Server** and that the client appears in its client list. A CAT program, a Hamlib rigctld client or a hardware line set up on **CAT PTT** is a key source like any other: it is subject to the same transmit ownership and the same refusals, and a working CAT connection or a moving frequency does not mean it may key. Check the channel's status on **File > Settings... > CAT & Network > Serial Ports** or **TCP/IP CAT**, then the transmit indication. Do not troubleshoot this as an audio problem until ownership and server state are confirmed.

[![iPhone TX panel explicitly reporting the Core microphone muted and unavailable transmit readings](images/iphone-mic-muted-original.png)](images/iphone-mic-muted-original.png)

*Read the reason beside the control: this example says the Core microphone is muted and that transmit readings are absent. Empty stage bars are unavailable data, not measured zero levels. The native simulator screen uses scripted Core state; the indicated values are not a voice setup recipe.*

**The radio is still being set for this band. Try again.** You pressed between
the end of one transmission and receive, after a band change or after closing
the transmit slice. Press again; a held PTT is tried again by itself.

**You took this slice from another device. Choose it for transmit first with
its TX button.** On the phone, tap **Transmit on slice A** in the notice (it
names the slice you are looking at). It takes transmit if this phone does not have it, asking
first if another device does, and chooses the slice. It does not transmit:
press PTT when you are ready. The notice closes when the Core accepts, and says
why if it does not.

**PTT reads Checking on the phone.** The phone asked the radio to stop and has
no answer yet, often because the cellular link stalled. The notice says
**Checking that the radio stopped. PTT comes back by itself.** You do not need
to close the app. A tap while it reads **Checking** sends the stop again and
never transmits. If the link has stalled, the app gives up on it after about 10
seconds and reconnects. While the Core confirms that you are still on the air,
the app lets you finish transmitting first, then reconnects. If PTT is red with **TX** and a running clock instead,
the Core says this phone is still on the air: tap it to stop.

**PTT reads No link on the phone.** The link went while you were transmitting.
The Core stops the radio by itself, and PTT is ready again once the phone has
reconnected.

## Transmit audio or power is not what you expect

- **A digital program makes less power.** Check the **TX** slider on the **VAX** applet. It sets the level of the audio you transmit from VAX.
- **Your voice reaches the air late, or quiet words are cut.** **DEXP** is on. It delays your audio and lowers anything below its threshold. See [Voice processing](14-voice-profiles.md#use-proc-leveler-and-alc).
- **A digital program's signal is weak or broken in USB.** DEXP also gates program audio sent in a voice mode. Use DIGU or DIGL, or turn DEXP off.
- **The watt meter reads lower than you remember on an Anvelina PRO III.** It now corrects 160, 80 and 40 m. See [Watt Meter Correction by Band](17-hardware-antennas-calibration.md#correct-the-watt-meter-band-by-band).

## A control is grayed or a change does not stick

Read its reason before reconnecting or repeating the request. Common cases
need different remedies:

| Reason or symptom | Check and next action |
| --- | --- |
| You only listen to this slice. | Take control if appropriate, or use the personal volume/mute controls. |
| Another device holds transmit. | Arrange a handoff and explicitly select the TX slice after obtaining control. |
| Station is transmitting or tuning. | End the over and wait for receive before a shared hardware/configuration change. |
| Requires a newer Core. | Check the Core build. Updating only the phone cannot supply a missing Core command. |
| Radio lacks the hardware. | Check radio identity and capability; a different layout cannot supply another ADC or antenna port. |
| Neural processor/model unavailable or limited. | Inspect [DSP setup](13-receiver-dsp.md), the installed assets and the Core's resource reason. Compare a supported method or Off. |
| Requested display quality reduced. | Read the Sharing/data-mode chip and power/heat settings. See [phone session care](20-phone-preferences.md). |
| A setting returns to its former value. | Read pending/refused state and final Core readback; check ownership and any shared-change confirmation. |

A visible disabled placeholder can represent an unimplemented feature. The
[availability reference](12-reference.md) distinguishes those from temporarily
held operating controls. Avoid using another application's instructions to
activate an unimplemented NereusSDR page.

## Tuning appears to act on the wrong place

Check the active slice letter, not only the applet you most recently opened.
Select the intended flag or RX letter tab and compare its frequency, mode and
filter. A foreign slice can remain visible while its controls are read-only.
After a TX handoff, selecting a receive slice does not necessarily select TX.

For an unexpected offset, inspect both enable states and stored RIT/XIT values.
Use **0** to clear an offset you no longer need. For a VFO outside the visible
band, inspect CTUN and the pan's center/span; a panned view can move without
retuning. Check whether the waterfall is in history and use LIVE before
interpreting a stopped trace. Use explicit units for numeric frequency entry.

If adding a slice or moving a shared receiver window is refused, read the
resource/impact notice. Reduce an unnecessary slice or choose an available
window rather than retrying the same allocation indefinitely. The automatic
receiver allocation is described in [slices and panadapters](04-slices.md).

## A sound device is not connected or is in use

NereusSDR never moves your microphone or a VAX channel to another device on its own, and never changes your speaker choice. It tells you instead. Read the amber note on the card in **File > Settings... > Audio**.

| What you see | What it means and what to do |
| --- | --- |
| **<name> is not connected. Playing on the system default, <default name>, until it comes back.** on the speakers card (**This computer**) or Headphones | The chosen device is unplugged or switched off. Sound plays on the system default meanwhile and returns to the chosen device by itself when it reappears. Plug it in, or choose another device. |
| **<name> is in use by another program. Playing on the system default, <default name>, until it comes back.** | Another program holds the device. Close that program, or on Windows consider **Windows audio, shared** rather than exclusive. |
| **<name> is not connected. The mic stays silent until it comes back; NereusSDR never switches to another mic on its own.** and an amber **PC mic not connected** badge in the TX applet | Reconnect the microphone, or pick a different one under **Audio > Microphone**. Voice transmit stays refused with **Microphone is not ready. Check Audio settings and retry.** until the mic is ready. |
| **PC mic in use by another program** | Close the other program that has the mic open. Capture resumes by itself. |
| **<name> is not connected. VAX N stays silent until it comes back; NereusSDR never sends it anywhere else.** | A VAX channel's cable or device is missing. Reconnect or reinstall it, or pick another cable on **Audio > Digital modes**. |
| **<card> is not connected at the Core.** on the Core speaker card | The Core's sound card is missing. The Core plays on its own default meanwhile. See [Play the Core speaker](08-shared-core.md#play-the-core-speaker). |
| A Bluetooth headset sounds thin, for listening too, after you pick it as the mic | Bluetooth headsets switch to phone-call quality while they are the mic. Listen on the headset and talk on a wired or built-in mic, or listen on another device for the best sound. |
| The sound lags the signal | **Audio > Outputs**, **Device details**, **Delay**. Read **Now N ms from the radio to <device>**. **Automatic** lets NereusSDR choose. An older driver adds delay; choose the system's own driver if the device offers one. |
| A device you plugged in is missing from the list | The system's own drivers update within about a second. For an older driver press **Rescan devices**. |
| In a window connected to a Core, the speaker is unplugged or fails and there is no other device to play on | The window shows the speaker problem and stays connected; the panadapter keeps running. Audio returns by itself when the device comes back, or press **Retry audio** or choose another device under **Audio > Outputs**. |

## Audio is distorted, noisy or breaks up

Separate radio overload, receive processing, microphone overload and packet
timing. They can sound similar but require different controls.

| Observation | First comparison |
| --- | --- |
| ADC overload with distorted reception. | Inspect antenna, preamp and ADC attenuation. AF changes loudness after the affected input. |
| NR introduces watery or delayed audio. | Compare the selected method with Off while holding mode/filter/AF steady; then adjust its parameters. |
| Wanted signal disappears between syllables. | Compare SQL Off, then AGC behavior and filter width. |
| Microphone level clips or processing stays heavily active. | Recheck the actual TX input and gain, then processing one stage at a time. See [voice profiles](14-voice-profiles.md). |
| Clean spectrum but intermittent playback. | Inspect underruns, packet gaps and audio-route interruptions at the time of the break. |
| Headphones removed or a call interrupted the phone. | Follow its audio notice; check Sound before a Core reconnect. |
| Speakers work but a decoder hears nothing. | Inspect the selected VAX/TCI channel, stream enable/mute and client route. See [digital audio](09-tools.md). |

Record the observation before changing several controls. A useful comparison
changes one cause, repeats the same listening conditions and restores the
setting if it did not help.

**FX says Bypassed, Skipped or not installed.** **Bypassed** means the plugin
was too slow or sent unusable audio; turn FX off and on to try again.
**Skipped** means NereusSDR stopped while the plugin was starting; choose it
again. A plugin that is not installed is missing on the computer running the
Core.

## Interpret desktop network diagnostics

Open **Tools > Network Diagnostics...** while the symptom is occurring. In a
local radio window it reports the radio connection; a remote window has the
Core-link diagnostics for that window. Check the heading/identity so a healthy
computer-to-Core connection is not mistaken for proof of a healthy Core-to-radio
connection. The desktop also provides **File > Settings... > Diagnostics > Radio Status**
and **Connection Quality** for the available station readings.

The local radio dialog groups its readings as follows:

| Group/readings | What they establish |
| --- | --- |
| **Connection**: Status, Uptime, Radio, Protocol, IP, MAC. | Which radio/session is being observed, whether it is connected, and its identity. |
| **Latency (RTT)** and **Max RTT**. | Current and observed maximum round-trip delay. A maximum alone does not describe when a break happened. |
| **Jitter**, **Packet loss**, **UDP seen**. | Packet timing/loss observations when measured. |
| TX/RX rates and Sample rate. | Traffic and the connected receive configuration. Traffic can be present even with silent or misrouted audio. |
| **Audio**: Backend, Packet gap and Underruns. | **Backend** names the sound system chosen in the Audio settings (Core Audio, Windows audio, ASIO, PipeWire, PulseAudio, ALSA direct or older drivers). The other readings show observed audio shortages. **Packet gap** is the longest datagram interval in the recent sampling window. The Buffer row has no production reading in the covered local dialog. |
| **Radio Telemetry**: PA voltage and ADC overload. | Reported radio conditions where the hardware supplies them. Not reported is different from zero. |

**Not measured**, a dash, or a graph gap is missing evidence, not a healthy
zero. Read changes across the problem interval instead of choosing a universal
RTT or loss threshold. Use **Reset session stats** to start a comparison only
after saving the current evidence. Resetting counters does not repair a link.
The unbuilt 60-second Connection Quality history should not be assumed to exist.

## Interpret phone connection and performance charts

Open **Tools > Connection and performance**. Select the section and history
range, then compare the time of the symptom with the selected paths, latest
connection attempt/failure and available charts. **Focus**, **Compare** and
**Show all** change which chart series are shown. Gaps indicate unavailable
readings, stale samples or connection changes; older sessions are historical.

Follow an audio break through the sequence: Core source frames, packets
received by the phone, decode, and playback. If source frames stop, investigate
the station side. If delivery stops while the source continues, investigate
the connection path. If decode/playback falls behind despite received data,
record the phone state and route. This is a way to localize the symptom, not a
claim that every missing reading uniquely identifies its cause.

Where enabled, **Reset session stats** resets the phone diagnostics-session
underruns and observed maximum radio RTT only. It does not erase every chart,
every Core counter or the cellular-use counter. Save the incident readings
before starting a fresh comparison.

## Validate settings before repair or reset

On desktop open **File > Settings... > Diagnostics > Settings Validation** and choose
**Re-validate**. Read each issue's severity, summary and detail. With no issues,
the list states that every setting is within this radio's range. A remote
Core can refuse validation/repair/forget for unavailable support, lack of
pairing or the station's current state; use the displayed reason.

**Repair Invalid Settings** asks for confirmation. It brings the supported
invalid values back into range and removes settings for hardware the radio
does not have. It is distinct from **Forget This Radio**, which removes that
radio's saved settings. Before either operation, export the relevant settings,
record the reported issues and arrange an off-air interval. After repair,
re-validate and check the affected hardware values. Do not use Forget as a
routine response to one silent slice.

On phone, use the offered settings-hygiene controls on the Core's Radio/setup
page and read their confirmation, affected scope and result. Their presence
and allowed actions depend on the Core. A refused repair does not mean the
phone should erase its saved Core pairing.

## Back up configuration and understand restore scope

Open desktop **File > Settings... > Diagnostics > Export / Import**. The page explains
what the available operation includes.

| Operation | Scope and result |
| --- | --- |
| **Export All Settings…**, local window. | Export this window's settings as XML to the selected file. |
| **Export All Settings…**, remote window. | With a supporting, connected Core, collect this window and paired Core into a combined backup. Wait for completion and the saved path. |
| **Export Connected Radio…** | Save only the connected radio's hardware, antenna, filter and amplifier settings, from the local store or the Core as appropriate. |
| **Import All Settings…**, local window. | Select a local XML file, confirm replacing current settings, then restart after a successful import. |
| Import of combined window/Core backup. | Not available in the covered remote window. Export support does not imply a working combined restore. |

1. Export to a named location and inspect **Export Complete** or **Export
   Failed**. A selected filename alone is not a saved backup.
2. Before local import, retain the current export and check that the chosen
   file is the intended local XML configuration.
3. Read **Replace Settings** and confirm only when ready to replace that
   configuration and restart. Cancel preserves the current setup.
4. After **Import Complete**, restart NereusSDR, reconnect as needed and inspect
   the relevant values. On Import Failed, retain the file and error for support.

A remote export can stop if the Core connection or availability changes; retry
after restoring it. Container-layout files use their own editor and layout import/export commands.
They are not interchangeable with full configuration or per-radio exports.
To save or load one TX profile as a file, use **Export…** and **Import…** on
**Audio > TX Profile**, or **Open TX Profile…** on this page; see
[Export or import one TX profile](14-voice-profiles.md#export-or-import-one-tx-profile).
The File menu profile Import/Export entries open the Diagnostics configuration
workflow. The Core identity-key backup in
[device management](08-shared-core.md) is another separate operation.

## Inspect logs and reproduce an incident

Desktop **File > Settings... > Diagnostics > Logs** provides **Refresh** and **Clear**.
A remote window distinguishes **The Core's Recent Log** from **This Computer's
Recent Log**. Clear here empties the view and keeps the log files. This is
different from **Clear Log** in the Support dialog, which clears the local log.
Preserve incident evidence before using that command.

Phone **Setup > Diagnostics > Logs** displays the Core's log, newest lines at
the bottom. **Reload** reads it again; **Clear** empties this phone's view
without deleting the Core log. Its category switches, **Turn all on** and
**Turn all off** change the Core's logging for every device. The phone's own
log is included in Support Bundle rather than shown on this page.

For a repeatable issue, note the time, enable the relevant offered diagnostic
category, repeat the shortest procedure that causes the symptom, then collect
the bundle. Category changes are station changes, so coordinate them if another
operator is diagnosing the same Core. Restore the desired logging selection
after gathering evidence.

## Collect support information

On desktop choose **Tools > Support Bundle...** and use the displayed diagnostics. On iPhone/iPad open **Tools > Support Bundle**, tap **Collect**, inspect which phone/Core files are included, then tap **Share** to choose where to send them. The app does not send the bundle automatically. Include the time, device, Core connection state, and the steps that reproduce the issue. Avoid sharing logs or addresses outside the support channel you intend.

The desktop **Support & Diagnostics** dialog offers category switches,
**Refresh**, **Clear Log**, **Open Log Folder**, and **Create Support Bundle**.
A [station logbook](22-logbook.md) adds `logbook.json` to the bundle. It holds
counts and kinds of problems, not your contacts or sign-ins.
In a remote window, the Core's category/log readings are distinct from the
computer's log. Create the bundle and wait for the result and saved path;
use **Open Folder** to locate it. If the Core's collection fails or times out,
include that result and inspect what the local bundle actually contains.

On phone, **What goes in** identifies the phone log and whether the Core bundle
is available, with a reason when it is excluded. After collection, **Ready to
share** lists the files and any Core note. Inspect that list before Share;
**Collect again** makes a fresh collection. The Core logging and recent-log
controls below use the same Core log as Setup. Collection and sharing are
separate actions.

Include the app/Core build and radio identity, expected versus actual result,
frequency/mode and affected slice, ownership, audio route, network path, and
the smallest reproducible steps. State whether it began after a mode, route,
device, profile, rate or shared-ownership change. On Linux, **Help > Diagnose
audio backend** provides the platform's additional audio-backend diagnostic
path where offered. **Help > About** supplies desktop build information.
