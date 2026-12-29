# Radio hardware, antennas, and calibration

Hardware setup writes station or radio state. Start with the intended radio connected and off the air. Open **File > Settings... > Hardware** for radio hardware pages and **File > Settings... > PA** for supported PA pages. A remote desktop edits the Core's radio when the Core exposes that control. These pages are capability, board, radio-version, permission, and on-air gated; use the control's disabled reason and readback as the authority for the connected radio. A visible Setup category does not mean every sub-control applies to every HPSDR model.

For receive-only operation of the front end, see [Tune and receive](03-receive.md). For drive, keying, and SWR protection, see [Set up and transmit](05-transmit.md). PureSignal and diversity procedures are in [PureSignal and diversity](18-puresignal-diversity.md), and external amplifiers and tuners are in [Amplifiers and tuners](19-amplifiers-tuners.md).

## Identify the connected radio and its limits

Open **File > Settings... > Hardware > Hardware Config > Radio Info**. Read the model, board, protocol, firmware, MAC/IP, ADC count, and **Max RX** fields before choosing a hardware procedure. Those values describe the connected radio/Core, not the local desktop. Use **Max RX** as the radio's reported receiver ceiling, then account for receivers already active and any shared Core clients. NereusSDR assigns DDC streams automatically; this page does not expose manual DDC routing.

The **Sample rate (RX1)** selection offers rates supported by this board. Selecting a new value requests a rate change; it does not prove that the wire stream has switched. If the active radio rate differs, the page shows a pending/active banner and says **Reconnect to apply new sample rate**. Reconnect, then return to Radio Info and confirm the pending banner clears and the active rate matches. The per-slice context menu described in [Slices](04-slices.md) may instead change a DDC stream's rate; on Protocol 1 the same choice is radio-wide. Do not confuse that stream-rate action with a change that the Radio Info page says needs reconnecting.

If a remote Core omits a field or says the connected Core does not offer it, stop at that gate. Do not infer a capability from the radio's family name or use a hidden/disabled action. A missing or unexpected model can also make the wrong filter bank appear; verify the identity here before adjusting antenna or calibration values.

[![Native landscape iPhone Radio page with Core identity, radio status and hardware navigation](images/iphone-radio-landscape-original.png)](images/iphone-radio-landscape-original.png)

*Radio in landscape keeps station identity and radio status beside the navigation. The ANAN-G2 identity and telemetry in this native SwiftUI simulator screen are test data. Check your own connected radio before using the hardware-specific controls below.*

## Choose antennas and ALEX routing

### Set the receive and transmit antenna for a band

The quick path is the **RX** applet's antenna controls or a slice flag's **Antenna** context submenu. The **Hardware Config > Antenna / ALEX > Antenna Control** page exposes the per-band table and readbacks. **Radio > Antenna Setup…** opens the same hardware setup area. Select the band row, then choose its **TX Antenna**, **RX1 Antenna**, and, when a second ADC/receiver is supported, **RX2 Antenna**. The table can also expose receive-only antenna selection and relay/bypass controls according to the board. The three receive-only columns (RX1, RX2 and XVTR, or the labels your radio uses, such as EXT2, EXT1 and XVTR) are checkboxes: the first two exclude each other, XVTR can be ticked with either, and unticking every box returns the band to no receive-only antenna. The current row and active indicators are the readback; the saved band table is shared radio hardware state, not a private pan display preference. The table is the only per-band antenna memory: a slice takes its antennas from the row for its band, and a pick on a slice, in a desktop window, a remote window or on the phone, writes that band's row. When you close a slice, the radio goes back to the receive antenna shown on the first slice that is left. It stays where it is while another open slice is listening on that antenna.

Use the TX antenna for receive option when one physical path should serve both TX and RX. If the TX antenna is also selected for RX, the displayed receive route should agree with the selected TX route. **Block TX on RX-only antennas** prevents transmitting when an RX-only input is selected where that board supports the rule. Do not rely on the old **Transmit > Power** page for that setting; the active control lives under **Antenna Control**. Switch bands and inspect the new row rather than assuming a selection carries across all bands.

When an antenna field is disabled, the likely constraints are the connected board's relay count, lack of ALEX relays, second ADC availability, TX ownership/settings permission, or the radio being on air. Read its reason. If the radio's displayed antenna does not match the intended physical feedline, unkey, correct the row, and confirm its readback before proceeding. Antenna conflict policy is explicitly unbuilt; do not expect a global conflict-resolution checkbox.

On iPhone/iPad, open **Radio > More > Antenna Setup**. This opens the connected Core's described **Hardware > Antenna / ALEX** page; it is omitted when the radio does not have antenna control and is grayed with a reason when the Core cannot provide the page. First compare the table's band row and column labels with the actual station wiring. The Core supplies the rows and available ports; a filled circle marks the currently selected port. Tap one port cell in the intended band row to request that path for the radio. Receive-only cells are checkboxes with the desktop's rules; with an older Core, tapping one sends only that box. Receive, receive-only and transmit column groups appear only when the Core describes them. A blocked transmit port or an on-air radio disables that cell. Wait for the selected circle to move before assuming the shared radio route changed. A Core refusal appears under the table; correct its stated condition, check the band and physical feedline again, and only then retry. These selections change the radio's shared per-band routing for all devices, not a phone-local antenna preference. For what TX, RX1/RX2, receive-only, and RX-from-TX mean, follow the procedures above before changing a live station.

### Review Alex-1 and Alex-2 filter banks

The **Alex-1 Filters** and **Alex-2 Filters** subtabs configure hardware filter selection behavior by frequency range. Their band rows show start/end edges and, where offered, a bypass checkbox. The active LED/readout indicates which high-pass and low-pass the radio selected for the current receive frequency. Adjust an edge only to match known filter-board crossover points; neighboring ranges must remain ordered and non-overlapping. The edge editor maintains that boundary as values are changed. Per-row bypass selects the bypass path for that range. Alex-2 also has a master **ByPass/55 MHz BPF** control; its HPF and LPF selection indicators update from the current frequency. On the Anvelina Pro 3, whose filter board passes no signal in bypass, a row's bypass and the Alex-2 master bypass select the five HF band filters together (160 m to 10 m) in place of the bypass.

These subtabs are only shown for compatible ALEX hardware. Alex-1 may present the high-pass controls as the board's BPF1 preselector rows on supported Orion/Saturn/Hermes C10 boards. Alex-2 is hidden unless the board reports that capability. Some receive high-pass controls have separate hardware-version gates; low-pass controls may have another gate. A disabled row is not evidence that a manual value was accepted. After an edit, confirm that the row remains enabled and the active filter indicator changes at the expected frequency. If you do not know the board's filter edges, keep the existing settings and use the automatic band selection. **Reset filter defaults** on either subtab puts that tab's filter edges back to their defaults; bypass and routing settings are kept. Like the rows, it is unavailable while transmitting.

## Set ADC attenuation and preamp

Select the slice, then use **RX > ATT/S-ATT** and the preamp control for the ADC feeding that slice. Attenuation and preamp apply to the physical ADC/front end, so another slice on the same ADC shares their effect. Dual-ADC radios can expose separate RX1 and RX2 attenuation/preamp state; the applet indicates when a selected slice uses the other ADC. Choose the available board-specific preamp mode from the menu and verify its selected label. On the ANAN-7000DLE, ANAN-8000DLE and Anvelina PRO III, the **RX1 preamp** checkbox is grayed out: the radio has no switchable RX1 preamp, and the box switched RX2's input instead. Use the step attenuator for RX1. Use the step attenuator only when its control is enabled, and check the overload badges while adjusting.

The purpose is to keep the ADC in a usable range for current band conditions. If the overload indicator lights or the receive trace/audio distorts, reduce front-end gain by selecting a lower-gain preamp or adding attenuation; then check the signal and overload state again. If a weaker signal becomes too small, reverse the adjustment cautiously. The supported range and increments depend on board. ADC controls are radio-level front-end changes, and a remote Core may hold them during transmit or another shared change. A grayed second-ADC control on a single-ADC board is not a missing local preference.

## Configure OC outputs by band

Open **Hardware Config > OC Outputs** (**Hermes Lite Control** on a Hermes Lite 2) and select **HF**, **SWL**, or **User Dig Out**. The **HF** matrix maps supported open-collector pins to RX and TX bands/states; use its row and column labels to assign the external relay or band-decoder action, then check the live pin strip for the resulting state. **SWL** provides its own supported input/band mapping. **User Dig Out** exposes the radio's supported user-digital-output bits where a Penny lane is present. These are Core/radio output settings; external wiring and the attached relay logic still determine the physical result.

Only assign outputs after identifying the pin and the external device's active polarity. Change one mapping at a time, observe the pin strip and connected hardware, and restore the prior mapping if the output is inverted or the relay does not follow the expected RX/TX state. While you transmit, the transmit pins, the amp pin boxes, the DX output choice and the reset buttons are grayed out. **Reset OC defaults** clears both the **HF** and **SWL** tabs and the amp pins, and puts the pin actions back to their defaults. **Reset SWL OC pins** clears only the **SWL** tab and its amp pins. Some TX pin actions also require transmit-settings permission. The **VHF** subtab is hidden because transverter support is unbuilt. OC hot switching and the container's xPA button are not built; no VHF or band-stack procedure should be inferred from the HF matrix. To switch an external amplifier, use [AMP](#switch-an-amplifier-with-amp).

The receive pins, on both tabs, follow the radio's first receiver (on a Hermes Lite 2, the highest one in use), so a remote window that tunes another receiver does not switch them. On transmit the pins follow the band you transmit on.

### Turn every output pin off

**Penny Ext Control enabled** on the **HF** tab is ticked to start with. Untick it and output pins 1 to 7 are off, on receive and transmit, and so are DX OUT 7 to 10 while they follow the band. DX outputs you switch by hand are left alone. Your ticks are kept, and the pins come back at once when you tick the box again. **Before 2026.12.3 this box did nothing. If you unticked it at some time, your pins go off after the update, and so does anything wired to them.** It cannot be changed while on the air. On a Hermes Lite 2 with the **N2ADR** filter on, the box is grayed out and has no effect, because those pins choose the transmit filters. In a remote window it changes the Core's radio, and an older Core grays it out. This has not been tried on a radio.

### Check the SWL tab before you use wired equipment

Ticks on the **SWL** tab switch on the shortwave bands, 120 m to 11 m (1.8 to 28.0 MHz), on receive and transmit. A frequency inside a ham band or on WWV uses that band's row instead. Before 2026.12.3 the SWL ticks did nothing. **If an amplifier or a filter is wired to these pins, check the ticks on the SWL tab before you use it.** On a Hermes Lite 2 with the **N2ADR** filter on, pin 7, the board's broadcast filter, now comes on for shortwave reception. The shortwave pins have not been tried on a radio.

### Let the Anvelina's DX outputs follow the band

On an Anvelina PRO III, the **Anvelina DX Outputs** group on **OC Outputs** has DX OUT 7 to 10. Choose how they work:

- **Switch by hand**, the choice you start with: each output stays on or off until you change it.
- **Follow the band**: the four outputs get their own columns beside pins 1 to 7 on the **HF** and **SWL** tabs, with receive and transmit ticks for each band, the same transmit actions and live lamps. Your own output names show.

Changing the choice loses nothing: your hand switches and your ticks are both kept. Nothing is ticked at first, so all four outputs stay off until you tick a band. The radio holds them off while it is stopped. The choice cannot be changed while on the air. While a [PA gain calibration](#calibrate-pa-gain-into-a-dummy-load) runs, neither the choice nor the hand switches can be changed. An output you switched on by hand that has an **Amp pins** tick is off at the radio until the calibration is over, and then comes back on. In a remote window, an older Core grays it out and says to update the Core. Following the band has not been tried on a radio.

### Switch an amplifier with AMP

If an output pin keys your amplifier, the **AMP** button beside **TUNE** on the transmit panel can switch that pin in and out.

1. Tick the pin under **Amp pins, HF bands** on the **HF** tab, or **Amp pins, SWL bands** on the **SWL** tab, in the **Receive** row, the **Transmit** row or both. With DX outputs set to **Follow the band**, DX OUT 7 to 10 can be ticked too.
2. Tick the pin's bands in the tables above as well. A pin ticked under **Amp pins** switches only while **AMP** is on and its band is ticked.
3. Press **AMP**. It turns amber while on. Right-click it to open the tab with the pins.

Pins you do not tick under **Amp pins** work as before. **AMP** starts off, NereusSDR keeps your last choice for each radio, and only you change it: TUNE, two-tone, a band change and loading a profile do not. It is locked while transmitting, and it goes off when you untick the last amp pin. While a [PA gain calibration](#calibrate-pa-gain-into-a-dummy-load) runs, the amp pins stay off and **AMP** is grayed out. It goes back to how you had it once the calibration is over and the radio has stopped transmitting. Until then the **Amp pins** boxes, the reset buttons and the DX output choice and hand switches are grayed out too, in every window. It never keys the radio or changes power. It works on amplifiers keyed from an open-collector pin, not from the PTT output jack or the network.

**AMP** is always on the transmit panel. With no amp pin ticked, it is grayed out and its tooltip says so. Before you connect it says **Connect to a radio to switch the amplifier pins.**, and on a radio with no output pins it says **This radio has no output pins for an amplifier.** In a remote window it needs transmit permission and an updated Core. If another device, or the radio's own PTT, holds transmit, a press is refused with a message naming the holder; press **Take transmit** first. The iPhone and iPad app has an **AMP** button too, but you tick the pins on a computer. **AMP** has not been tried on a radio or with an amplifier.

### Send band data to a USB adapter

On the desktop, open **File > Settings... > Hardware > Hardware Config > OC Outputs > HF** and scroll to **USB BCD output**. On Hermes Lite 2, including the receive-only model, use **Hermes Lite Control > HF** instead. The page appears for radios with open-collector outputs, including Hermes, Hermes II, Angelia, Orion, Orion MkII, G2, G2 MkII, G2E and Andromeda, and for the Hermes Lite 2 family. Atlas and unidentified boards lack this page.

The adapter must support FTDI synchronous bit-bang output on D0 through D7 and have a unique serial number. This setting is off by default. **Selecting an adapter can immediately drive its pins.** Leave amplifiers, relays and other station equipment disconnected from the adapter during the first test. Use an isolated indicator or a compatible logic analyzer to verify the lines. Physical adapter operation still needs field verification.

[![Hardware Config, OC Outputs, HF with USB BCD output disabled and Receiver 1 as the band source](images/desktop-usb-bcd-original.png)](images/desktop-usb-bcd-original.png)

*Find USB BCD output below the band tables. Receiver 1 is the band source in this example. A local desktop has no location selector. This simulated setup uses no physical adapter.*

### Choose the adapter location

A directly connected desktop shows one set of controls for its own adapter. In a paired remote window, the location menu lets you edit two independent outputs.

- **This computer** uses an adapter at the desktop. NereusSDR remembers the selection separately for each paired Core. The desktop needs the Core's current transmit state.
- **Core** uses an adapter plugged into the station computer. This requires a paired connection to a Core that supports USB BCD. The Core can keep driving its adapter after the remote window closes.

Changing the location menu leaves the other output as it was. Both can be active. Check each location before reconnecting equipment.

### Prepare the adapter host

Close other programs using that adapter.

- **Windows** needs the system FTDI D2XX driver. If the status says **FTDI driver unavailable**, install the driver for that adapter on the selected host.
- **macOS** uses libftdi and libusb. A serial driver may already own the interface even if the adapter appears in the list. If it cannot open, check for other users and confirm direct USB access with the adapter supplier. Run NereusSDR as your normal user.
- **Linux** uses libftdi and libusb. The desktop account or Core service needs read/write access to that adapter's node under `/dev/bus/usb`, including when listing serial numbers. Membership in `dialout` alone does not grant USB access. The [SBC installation guide](https://nereussdr.com/guides/install-core-sbc.html) shows how to grant access to one USB device.

### Check the USB band code while receiving

1. With the station off the air and only the test indicator attached, choose the intended location. Check **Enable BCD** and click **Refresh**. Wait for the Core to reply before editing another field.
2. Choose **Receiver 1**, **Transmit slice** or a listed slice such as **Slice B** as the band source. **Transmit slice** follows the slice selected for transmission even while receiving. Selecting this source does not key the radio.
3. Choose the exact **FTDI serial number**. Avoid adapters with duplicate serials. A serial marked **(saved)** identifies an earlier selection and may be disconnected.
4. Compare the **Output** code with the adapter pins. For example, a receiver on 40 m should show `0x03`, and one on 20 m should show `0x05`. The status reports the code sent to the driver. The radio's OC pin strip shows a separate output.
5. Uncheck **Enable BCD** at the tested location. This clears the saved serial number. Confirm the lines clear before ending the test. Repeat for the other location if used.

The byte follows the [Thetis band table](https://github.com/ramdor/Thetis/blob/v2.10.3.15/Project%20Files/Source/Console/CAT/UsbBCDCable.cs#L381-L461). In particular, 6 m uses the binary value ten.

| Band | Output | Band | Output |
|---|---|---|---|
| 160 m | `0x01` | 17 m | `0x06` |
| 80 m | `0x02` | 15 m | `0x07` |
| 40 m | `0x03` | 12 m | `0x08` |
| 30 m | `0x04` | 10 m | `0x09` |
| 20 m | `0x05` | 6 m | `0x0a` |

All other bands, including 60 m, use `0x00`.

**If the output stops**, check the status at the selected location. **Waiting for radio and selected slice** means the host needs its radio connection and the selected slice. Choose an existing slice if needed. **Output held during transmit** means changes wait until the station returns to receive. For **No adapters found** or an open failure, verify access at the selected host, reconnect the adapter and click **Refresh**. A saved, enabled selection can resume automatically when its adapter returns. If another user changed the Core settings, wait for the current selection to appear and review it before retrying.

NereusSDR requests `0x00` on opening and on normal close, including when the host loses the radio or the selected slice. Losing USB power or unplugging a cable can prevent that write. Always verify the actual lines separately.

## Configure Hermes Lite 2 options and I/O

On a Hermes Lite 2 with its supported I/O board, open **Hardware Config > HL2 Options**. In **Hermes Lite Options**, set **TX buffer latency** and **PTT hang** only to suit a known system timing requirement. The controls are in milliseconds and write the Core's HL2 values. **Enable CL2** and **CL2 frequency** set the clock output; commit the frequency field by pressing Enter or leaving the field. **External 10 MHz reference** enables the CL1 reference input. Check the external reference and cabling before enabling it. **Reset on Ethernet disconnect** controls the configured radio reset behavior when that link drops. **Disable power supply sync** affects the radio power-supply clock synchronization; “PS” here means power supply, not PureSignal. **Band Volts (PWM out 0 to 3.3 V)** configures the band-voltage output. **Swap audio channels** is disabled with a reason because NereusSDR does not send the radio's own audio over Protocol 1, so this option has no active audio stream to swap.

The same page's **I2C Control** section addresses bus **1 (HL2 daughterboard)**. To inspect a documented register, check **Enable I2C R/W tool**, enter its documented 7-bit **Address** and **Reg/Ctrl** byte, then press **Read**. The response boxes show four returned bytes in order from **Reg/Ctrl** through **Reg/Ctrl + 3**; use the status text if the request fails. The default address is `0x1D` for HL2 general registers; the page tooltip identifies `0x41` as the hardware-version register. Do not probe addresses or registers without a board-specific register map.

Writing needs two independent checks: **Enable I2C R/W tool** and **Write enable**. Only after verifying the device's documented address, register, and intended **Write data** byte should you press **Write**. The action is unavailable on air and can be withheld by a remote Core. Read the same register back afterward and compare the response. A write error appears in the I2C status line; stop and resolve it rather than repeating the write. Bus **0** is hidden/unavailable; NereusSDR supports bus 1 only.

In **I/O Board Pin States**, **Input pins (Rx/i1..i5)** is a read-only six-bit strip. **Output pins (o0..o7)** is the last-read output register. With the radio off air, enable **Pin Control (click to toggle output)**, then click one known wired output LED. The bit changes only when the Core's output-register readback arrives. Confirm the LED and physical relay/device state, then disable Pin Control when finished. I2C writes and Pin Control are gated while the radio is on air or the Core does not offer the I/O operation. These controls address the attached HL2 board; external wiring still determines what each output operates.

**Hardware Config > HL2 I/O** is a status and control page for the Hermes Lite 2 family. Its top status identifies whether the mi0bot custom I/O board at `0x41` was detected. **Probe board** queues three identification reads (hardware version, firmware major, firmware minor); confirm **Active** and a fresh **Last probe** time. **Reset I/O board** resets this page's detected flag, displayed register state, state-machine marker, and I2C log. It does not reset the physical radio or daughterboard. Use **Enable N2ADR Filter board** only when that board is installed; it applies the N2ADR receive filter preset to the OC matrix, and its status table shows decoded `REG_OP_MODE`, `REG_ANTENNA`, `REG_RF_INPUTS`, and tuner state. With a remote Core that has not granted the whole transmit preset, this checkbox changes receive filter assignments only; the tooltip says so. Turning the box off clears the output pin assignments, including any you added while it was on. While it is off, the pins you set yourself are kept when you connect and when you open Setup. The OC status strip reports current band, output byte, RX/TX state, and pin LEDs. The read-only register table refreshes every 40 ms, the state-machine strip highlights the current update step, and the I2C transaction log records queued activity. Use these readbacks to diagnose board communication; the page is not an arbitrary register editor.

The page's **Bandwidth monitor** shows **EP6 ingress (RX I/Q)** and **EP2 egress (audio + C&C)** rates, **LAN PHY throttle**, and **Dropped frames**. These are live transport diagnostics. If the status reports throttling or dropped frames, check the radio's Ethernet path and current stream load before changing an unrelated I/O setting. **Probe board** and **Reset I/O board** are local UI actions; neither resolves a failed Ethernet path. The page auto-hides on other radio families. Timing controls are in **HL2 Options** and remain subject to the gates described there.

## Run the supported receive level calibration

Use level calibration only with a known signal source connected and its frequency and level measured. Open **Hardware Config > Calibration > Level Cal**. Enter the source **Frequency** and its known **Level (dBm)**. The **Rx1 6m LNA** value is the receive calibration adjustment for the six-meter LNA; **Rx2 6m LNA** is disabled because this build uses one shared receive calibration. Confirm the calibration source and settings, then press **Start** and accept the confirmation. Follow the progress bar and status text until completion. The Core performs the routine; do not disconnect or change the source while it is running. If the status reports a refusal or failure, read it, correct the stated radio/readiness condition, and retry only when the source is stable.

Use **Reset** only when you intend to return receive level calibration and display offsets to that radio's defaults. Confirm the reset prompt, then check the status and resulting meter/display behavior. **Cancel** stops a running calibration. The **Freq Cal** group may show a frequency and accuracy note, but its **Start** control is explicitly unbuilt and hidden. Do not treat **HPSDR Freq Cal Diagnostic** values as an automatic frequency calibration sequence.

The HPSDR diagnostic includes **Correction factor**, **Using external 10 MHz ref**, and a separate **10 MHz factor** with their own **Reset** controls. These fields affect frequency correction; use only a correction factor established for this radio/reference. The 10 MHz field becomes available when the external-reference option is selected. **TX Display Cal > Offset** adjusts the TX display calibration in dB, not RF output power. **Volts/Amps Calibration** contains hardware-specific **Sensitivity**, **Offset**, **Default**, and **Log Volts/Amps to VALog.txt** controls. These affect PA voltage/current calculation or logging; restore **Default** only when you intend to return board defaults. Do not use these diagnostic values as a substitute for RF power measurement.

### Calibrate DIY voltage and current sensors

Open **Settings → Hardware Config → Calibration**. Enable **DIY voltage and current calibration** for Anvelina or a Red Pitaya override with external sensors. Red Pitaya uses E2 pin 15 (AI2) for voltage and E2 pin 16 (AI3) for current. With a Hermes through ANAN‑200D model override, the panel shows J16 pin 12 for voltage and J16 pin 11 for current.

The DIY section appears after selecting Hermes through ANAN-200D, Red Pitaya or Anvelina in **Edit Radio**. With **Auto-detect**, the DIY section is hidden. The ANAN Multi Meter offers the voltage and current scales for these manual model selections. The status bar shows reported PA voltage and current under **PA**. The numbers are smoothed so they do not jump with every reading; protection, calibration and logs use the readings as they come. On a G2E with an inactive PA voltage input, **PSU** shows the separate supply voltage by itself. The default ANAN Multi Meter voltage needle follows that same supply reading. Its dial and readout show **PSU** until PA voltage returns. The meter clears the old peak when it changes sensors. Custom voltage bindings keep their own source.

## Configure PA drive interpretation and read telemetry

Open **File > Settings... > PA > PA Gain** when a supported internal PA profile is available. The profile selector identifies the active profile. **New** creates an empty profile seeded from the connected radio's factory gain row; **Copy** duplicates the selected profile under a new name; **Copy Bands…** copies the rows of the bands you tick from another profile into the active one; **Delete** removes the selected profile but is disabled for the last remaining profile; **Reset Defaults** asks for confirmation and reseeds the active profile from factory values, clearing its drive-step adjustments and max-power columns. A warning appears when the active table differs from factory defaults. These profile lifecycle controls are disabled while the radio is transmitting. An older **Auto-Calibrate** box is gone from this page. While ticked, it saved any forward power reading into the table. If you ever ticked it, check your table; **Reset Defaults** brings back the factory values.

In **PA Gain by Band (dB)**, each band row has **Gain (dB)**, nine drive-step adjustment columns from **10%** through **90%**, **Max W**, and **Use Max**. **Gain (dB)** is the base PA compensation for that band. The nine adjustment values fine-tune each drive step; changing them affects the selected profile immediately. **Max W** and **Use Max** are grayed out because they do not limit power; the [RF Power and Tune limits](05-transmit.md#limit-the-power-on-each-band) do. Values already saved there stay in the profile. The changes write to the active profile as you commit each value. Confirm the active profile name, band row, and edited value before leaving the page. When on air, only the transmitting band's permitted values may remain editable, and remote edits may require this window to hold TX. Radios without an internal PA profile show an unavailable notice; the table is not calibration for an external Ganymede amplifier.

### Calibrate PA gain into a dummy load

**PA Gain Calibration**, under the table, sets **Gain (dB)** and the drive-step values for the bands you tick. **It has been run only against a simulated radio, not yet on a real one.** It keys TUNE by itself. It is grayed out, with the reason, on the Hermes Lite 2, the ANAN-G2E and any radio without a PA power reading. A remote window needs permission to transmit and an updated Core. The iPhone and iPad apps do not start a calibration.

Before you start:

- Connect a 50 ohm dummy load rated for the radio's full power. Put an external amplifier in standby or take it out of line. The calibration keeps the output pins ticked under **Amp pins** off by itself, but it cannot switch off an amplifier keyed from the PTT output jack or the network: put that one in standby by hand. This has not been tried with an amplifier. Take an automatic antenna tuner out of line too, or, with an HF-Auto, turn off **Follow my transmit frequency**.
- The run trusts the radio's own power reading. Check that reading against a wattmeter you trust, and set [Watt Meter Correction by Band](#correct-the-watt-meter-band-by-band) first if it needs it.
- Unlock the transmit slice.

1. Tick the bands and press **Start**. 6 m starts unticked. NereusSDR asks whether the dummy load is connected, says the most the radio will transmit on the ticked bands, and names the antenna port the ticked bands transmit on.
2. Each band runs from low to high power in two parts. The first **Go**, for the drive steps, keys TUNE from 10 W up to the last step below the band's top power. The second **Go**, for the last step, keys that top power: the radio's rated power, 100 W at most. A radio rated for 200 W, such as the ANAN-8000DLE, is therefore calibrated up to 100 W only. **Max W** does not change how far a calibration goes. Each step is keyed again, with a corrected drive, until it reads right.
3. **Skip band** leaves a band out. **Stop**, or Esc in any NereusSDR window on the computer that started the run, unkeys at once. Leaving the **PA Gain** page also stops a run you started. Pressing MOX, TUNE, 2-Tone, PTT or a key ends the run too, and that press transmits nothing.
4. A run that finishes keeps the new profile active without asking. If you stop a run, or it stops by itself, after at least one band has been written, choose **Keep calibration profile** or **Revert to previous profile**. With no band written, NereusSDR removes the new profile and keeps yours. The window at the radio can answer for a run that another device started.

The results go into a new profile named **AutoCal** with the date, never into the profile you started from. Once a band has been written, the new profile stays in the list, whether you keep it or revert. A band's values are written only after its last step, or when full drive cannot reach the next step (**Headroom reached**). A band you skip or stop keeps the values it had. **Outside tolerance** means that at least one step did not reach its power within the allowed readings, so check that band. In a region whose 60 m channel the calibration cannot use, 60 m is refused; skip it.

The run stops by itself on high SWR, an open antenna, no forward power, a reading that does not settle, more power than the step allows, or forward power that disappears while TUNE is keyed. If the power disappears, find the cause before you start again: the supply, the radio, or the network link (the transmit signal travels over it). From a remote window, the Core also stops, unkeys and returns to your previous profile when that window closes, loses its connection or drops out while the radio is keyed, loses permission to transmit, or another device takes transmit. The log file lists every reading and the reason for a stop.

The run lifts the Tune [power limit](05-transmit.md#limit-the-power-on-each-band) on the transmit band while it works and leaves your stored limits as they are. If NereusSDR or its computer stops in the middle of a run, check the active PA profile and the Tune power before you transmit again.

### Correct the watt meter band by band

**File > Settings... > PA > Watt Meter** has **Watt Meter Correction by Band**, which multiplies the forward and reflected watts shown on each band, 160 to 6 m, by a number from 0.50 to 2.00. Below 1.00 lowers the reading. SWR, the power you transmit and the SWR protection's limits do not change. To set a band, put 1.00 in its box, transmit into a dummy load, divide your wattmeter's watts by the watts NereusSDR shows, and enter the result. An Anvelina PRO III starts with 0.91 on 160 m, 0.92 on 80 m and 0.96 on 40 m, measured by Yuri (EU2AV); every other radio and band starts with 1.00. If you had changed the calibration points before this setting existed, every band stays at 1.00 until you change it. **Reset to defaults** puts back the numbers the radio starts with. The Core applies the correction, so every window, the iPhone app, CAT and TCI show the same watts. The boxes are grayed out on a Core that does not have this setting.

On the same page, for a compatible board, **PA Forward Power Calibration** presents up to ten labeled power points for that board; each numeric field is the calibrated forward-power value in watts associated with its adjacent point label. The connected board determines which points and ranges appear. These values are saved to the radio's calibration profile as each field is committed; there is no separate Apply button. Compare forward-power telemetry against a calibrated external meter at the matching labeled points, then adjust only the corresponding point value and compare again. Keep a record of original values so you can restore them if the indicated power becomes less accurate. Do not run a high-power test to reach a label unless the antenna/load and station are rated for it. If the calibration group is hidden or unavailable, that board has no offered PA forward calibration path.

The same page's **Show PA Values page** checkbox controls whether **PA Values** appears in Setup navigation. **Reset PA Values** clears that page's peak/min trackers; it does not reset Watt Meter calibration. The **PA Values** page reports live and peak/min forward/reflected power, SWR, PA current/temperature, supply voltage, and available raw ADC/voltage telemetry. After a reset, the current value remains and new extrema accumulate as readings arrive. Missing rows reflect unavailable telemetry for that hardware. Use this page to read operating telemetry, not to infer output accuracy without a known reference.

Open **PA > PA Values** only when the connected hardware publishes these readings. It can display live and recorded maximum/minimum voltage, current, and power values. Use its reset action to clear the recorded extrema before a new observation period; confirm they return to current values as telemetry arrives. The page and telemetry are hardware-specific. A blank, disabled, or missing PA Values page means the Core did not provide that measurement path, not that the radio is fault-free.

## Set a hardware receive-filter policy

Right-click the intended desktop VFO flag and choose **Filter policy...**.
The dialog identifies **Chain [number] - Filter Policy**. This changes that
hardware receive chain's BPF routing; it is not the slice's audio passband.
Check which receiver paths share the chain before applying a change.

Read **Current state > Effective** and **Reason**, then choose **BPF mode**:

| Choice | Routing policy |
| --- | --- |
| Auto - Filter when single-band, bypass when multi-band | Allows the controller to use a band filter for a single-band chain and bypass for a multi-band requirement. |
| Auto - Filter every band in use | Shown in place of the row above on the Anvelina Pro 3, whose filter board passes no signal in bypass. Slices on different bands sharing the chain get all of their band filters at once, and the chain stays filtered. |
| Force filter (TX-bound band) | Requests filtering for the transmit-bound band. Check the effective result for the chain's current receivers. |
| Force bypass - Always wideband | Requests wideband bypass; it can expose the ADC to signals normally excluded by a BPF. On the Anvelina Pro 3, whose filter board passes no signal in bypass, it selects the five HF band filters together (160 m to 10 m) in place of the bypass, so the HF bands are heard; 6 m and anything below 1.5 MHz are not passed. Extended view, the Alex tab's HPF Bypass switch, a filter row's own bypass and the Alex-2 master bypass do the same on that radio. |

On the Anvelina Pro 3 in Auto, a 6 m slice that shares a chain with other
bands keeps its **6m BPF/LNA**. The other band filters stay in beside it, so
every HF slice on the chain still hears, but its meter and panadapter read
about 10 to 20 dB lower while the 6m BPF/LNA is in (measured 8 to 21 dB on
80, 40 and 20 m). The **12/10m BPF** is left out while the 6m BPF/LNA is in,
because the board is unstable with both selected, so a 10 m or 12 m slice
sharing with a 6 m slice has no filter and may hear little or nothing. The
chain indicator says so after its bands, for example **40m + 6m (6m LNA in:
HF reads low)** or **10m + 6m (6m LNA in: 10m filter out)**. Its tooltip and
this dialog's **Shared input** line name the slices. Slices on the other
receive chain are not affected. With **Disable 6m LNA on RX** on, the 6m
BPF/LNA is out, the 12/10m BPF stays in, and it is the 6 m slice that hears
nothing while it shares the chain.

Choose **Apply** to submit the choice, or **Cancel** to leave it unchanged.
In a remote window, Apply sends the policy to the Core; a send refusal stays
in the dialog with its reason. Older/unavailable Core state can leave the mode
section absent or disabled and offer **Close**. Close does not apply a policy.
After an accepted request, reopen the dialog and check the current radio's
mode, **Effective: Filtered / BYPASS / BYPASS (wideband)** and **Reason**. The
requested mode and effective routing can differ because of current chain
requirements. Do not judge success from a closed dialog alone.

If the wideband result produces overload or worse reception, restore the
previous policy and inspect the effective reason and active receivers. The
broadcast-reject HPF checkbox is unbuilt/hidden in this build; the policy
dialog does not offer a working broadcast-reject control.

## Worked example: verify an antenna and receive front end before TX

With the radio connected and unkeyed, read its model, board, ADC count, and maximum RX in Radio Info. Open Antenna Control and select the current band row. Confirm TX antenna and RX1/RX2 assignments against the station cabling, then verify any RX-only block policy. Select the receiving slice and check which ADC it uses. Adjust attenuation/preamp while watching the ADC overload indicator and receive signal. If the radio has ALEX, verify the current-frequency HPF/LPF indicators before changing filter ranges. Only after the hardware readbacks agree should you open the TX applet and begin the mic/drive procedure in [Set up and transmit](05-transmit.md).

If a control is unavailable, do not work around it by editing unrelated values. Confirm the connected board and whether the radio is on air, then read the specific gate reason. Hardware availability can change with Core version, remote catalog support, board firmware, and transmit ownership. Preserve existing calibration and relay settings when the physical source, reference meter, or attached wiring cannot be verified.
