# Spots and reporters

Spot Hub joins cluster spots, digital decodes and reporter activity into the panadapter and a shared spot list. A callsign/grid identity is used by the services that sign in or publish reception reports. Spot source connections and the stored spot list belong to the Core; the way labels look on a particular band display is local to that computer or phone.

On desktop, open **Tools > Spot Hub** or press **Ctrl+Shift+S**. The modeless window has **Settings**, one tab for each source, **Spot List**, and **Display**. On iPhone or iPad, open **Tools > Spot Hub**. Its page links to the Core's Spot List, Core source pages, Core identity, and a phone-local Display page. A phone can control a supported Core source while away from the Core computer; **WSJT-X** and **SpotCollector** are different because their UDP listeners run on each computer.

## Set the identity before connecting

On desktop select **Settings**. Enter **Callsign** and **Grid Square**, then select **Save & Propagate**. Callsigns and grids are trimmed and uppercased. The callsign must contain 3 to 12 characters; the Maidenhead grid must be 4 or 6 characters. A grid of another length is rejected, and the red status text explains the rejection. The optional **FreeDV Status Message** is limited to 200 characters and appears with your FreeDV Reporter station. Select **Save & Propagate** again after any edit. The summary below the button shows the saved identity and time, and **Saved** flashes briefly.

The button stores the identity in the Core's settings, updates the open Cluster, RBN and PSK Reporter fields, and updates connected reporter clients without requiring a reconnect. The identity is station-wide. Before changing it on a shared Core, coordinate with other operators because sources they are using will also publish or sign in with the new values.

On the phone, **Tools > Spot Hub > Settings** edits the Core's **Callsign** and **Grid square**. The phone sends each value when it is committed; the current value is read from Core settings. The page says when the Core is disconnected or refuses a write. Source pages can override the callsign for that source, and PSK Reporter also has its own grid field. Those overrides do not replace the shared identity.

Use a licensed station callsign and the operating position's actual Maidenhead locator. A callsign alone is not enough for PSK Reporter. FreeDV Reporter also needs the locator for distance and heading calculations. For its live station list, status message, and operator-directed QSY requests, see [Chapter 15](15-rade-freedv.md).

[![Desktop Spot Hub Settings page with station identity fields and Save and Propagate](images/desktop-spot-hub-workspace-original.png)](images/desktop-spot-hub-workspace-original.png)

*Spot Hub identity is configured before starting a feed. Callsign and grid are blank in this workspace-look capture from the offscreen preview window; Save and Propagate has not been used. Do not treat an open Settings window as a connected source.*

## Connect the source that supplies the spot

Each source owns its own connection state. A green **Connected** or **Listening** status means the client/listener has started; it does not guarantee that incoming spots match the current band or list filters. The desktop's **Auto-Connect** and **Auto-Start** switches persist and apply on later Core starts. They do not start a source immediately. Use the adjacent **Connect** or **Start** button for the current session. To stop, use **Disconnect** or **Stop**. Read the status label and the source console after each action. On the phone, source pages show a state dot, Core status text, **Connect** or **Disconnect**, editable Core settings, and a rolling console where that source has one.

| Spot Hub tab | What to configure and start | What a good readback looks like |
|---|---|---|
| **Cluster** | **Server** defaults to `dxc.nc7j.com`; **Port** defaults to `7300`; **Callsign** defaults from the saved identity. Enter the cluster hostname/port supplied by its operator and the callsign you want to log in with. Select **Connect**. Use **Disconnect** to end the session. | **Connected**, the cluster's welcome/feed lines in **Cluster Console**, and new rows labelled **Cluster** in Spot List. A missing server or callsign leaves the client disconnected and reports that both are required. |
| **RBN** | **Server** defaults to `telnet.reversebeacon.net`; **Port** defaults to `7000`; **Callsign** comes from the saved identity. Select **Connect**. **Rate Limit** appears in the old UI/settings, but it is explicitly unbuilt in this release and has no effect. | **Connected**, RBN text in **RBN Console**, and new **RBN** rows. The cluster command field and **Send** are available only after connection. Do not type a command unless you know the server's own command syntax. |
| **WSJT-X** | Set **Address** and **Port**, then select **Start**. Defaults are multicast address `224.0.0.1` and UDP port `2237`; `0.0.0.0` is also shown as an any-address example. In WSJT-X, set the outgoing UDP destination to the matching computer/address and port. To stop the local listener, select **Stop**. | Status reads **Listening on address:port**. When WSJT-X sends decodes, they appear in **WSJT-X Decodes** and as **WSJT-X** rows, with the mode WSJT-X names, such as FT8 or FT4. **CQ**, **CQ POTA**, and **Calling Me** checkboxes classify/filter input but are unbuilt in this release and must not be used as available controls. The source's color swatches and **Spot Life** slider are implemented. |
| **SpotCollector** | Set **UDP Port** (default `9999`), then select **Start**. Configure DXLab SpotCollector to send its UDP broadcasts to this computer and port. Select **Stop** to close the listener. | **Listening on port 9999** (or your selected port), raw `DX de ...` lines in **SpotCollector Spots**, and new rows. Rows normally show source **SpotCollector**; SpotCollector lines marked with an RBN skimmer suffix/prefix can be labelled **RBN**. |
| **POTA** | **Server** is `api.pota.app` and is read-only. Set **Poll Interval** from 15 to 300 seconds; default is 30 seconds. Select **Start** to poll or **Stop** to stop. The **Auto-Start** switch restores polling when the Core starts. | Status reads **Polling api.pota.app**. New activations appear in **POTA Activations** and as **POTA** rows. If the status says polling but the list does not change, first check the **POT** source pill and the Display source visibility setting. |
| **FreeDV** | The Core connects to `qso.freedv.org` over WebSocket. First save callsign and grid in **Settings**, then select **Start**. **Auto-Start** restores the connection on a later Core start. | Status changes to **Connected** and the console receives service events. FreeDV reception reports and stations are also shown in **Tools > FreeDV Reporter**; see [Chapter 15](15-rade-freedv.md). The Spot Hub feed is not a FreeDV modem or decoder. |
| **PSK Reporter** | Enter **Callsign** and **Grid**, then select **Start**. Defaults are the saved PSK identity, falling back to the shared identity. The client sends IPFIX reports to `report.pskreporter.info:4739` over UDP. **Auto-Start** restores the five-minute reporting timer on a later Core start. Select **Stop** to disarm the timer. | Status reads **Auto-send every 5 minutes**; **PSK Reporter Activity** records send activity. Eligible receiver-decode records supplied to the Core may be queued while reporting is active. A WSJT-X decode is sent with the mode WSJT-X names, and none is sent before it has named one. The public PSK Reporter service does not send a live spots feed back to the client; this tab reports outgoing activity, not received spots. |

On the phone, the Core can connect **Cluster**, **RBN**, **POTA**, and **PSK Reporter**. These source pages use the same saved endpoints and identity values. Cluster and RBN have a **Command** field and **Send** button; a command is sent to that service and echoed into the Core console. POTA exposes **Poll every** in seconds. PSK Reporter exposes callsign/grid and the auto-start setting. The **WSJT-X** and **SpotCollector** rows explain that those listeners do not run from the Core for this app; use the computer that owns their UDP listener. FreeDV has its own implemented Core reporter page. Open **Spot Hub > FreeDV** and choose **Connect**. Check the header for the connected state and the console for the service response. **Disconnect** stops that Core reporter connection. Under **At the Core**, **Hide my station from the dashboard** changes the station's reporter visibility and **Auto-start** controls starting when the Core starts. Under **On this phone**, **Distances in miles** and **Frequencies in kHz** change only this handset's displayed units. Read a disabled reason or refusal beside the request; a phone-local unit change cannot repair a refused Core connection. The separate **Tools > FreeDV Reporter** is the station-list/QSY view described in [chapter 15](15-rade-freedv.md).

### Troubleshoot a source that will not start or has no rows

1. Check **Settings** first. If the callsign/grid are missing, save them there and reopen or refresh the source page. PSK Reporter requires both.
2. Check the source's own status. **Disconnected**, **Stopped**, **Error**, and **Listening** refer to different states. An error includes the client or socket's explanation.
3. For Cluster or RBN, confirm the host, port and callsign with the service operator. A successful TCP connection should show **Connected** and server text in the console. A connection error means no incoming spot has been proven.
4. For WSJT-X, verify the external application's destination address and port match Spot Hub, that it sends on the same network interface, and that the listener is showing **Listening**. For SpotCollector, verify that the PC is broadcasting to the configured port. These are local UDP receive paths; a phone cannot substitute for the desktop listener.
5. For POTA or FreeDV, check the polling/connection status and inspect the console for errors. A running service with no new rows can simply have no recent activity.
6. Open **Spot List** and enable the expected source pill and band. Open **Display** and check the source's **Show spots from source** setting. These are separate filters; a source can be active while its rows are hidden.

## Read, filter and tune from Spot List

The desktop **Spot List** merges all seven sources. Columns are **Time** (UTC, `HH:mm`), **Freq (kHz)**, **DX Call**, **Bearing**, **Comment**, **Spotter**, **Band**, **Mode**, and **Source**. **DX Call** identifies the station/activity being spotted; **Spotter** identifies who reported it. **Freq** and **Band** locate the activity, and **Time** is the UTC spot time. Rows represent source observations, not confirmed contacts. New arrivals appear at the top. Click a column header to sort; frequency sorts numerically. The stored table is bounded to its most recent 500 entries. Spot ages and display-overlay expiry are controlled separately under **Display**.

Use the **Bands** pills for 160m, 80m, 60m, 40m, 30m, 20m, 17m, 15m, 12m, 10m, 6m and 2m. A lit pill includes that band; a dim pill excludes it. Use the **Sources** pills **DX**, **RBN**, **JT**, **COL**, **POT**, **FDR** and **PSK** the same way. The band and source choices persist on this desktop. A source checkbox in **Display** is the broader visibility gate; disabling a source there hides its spots from both the panadapter and the Spot List, even if its list pill remains lit.

On the phone, **Spot List** is the Core's list, shared with desktop and other phones. Tap **This band** to show the active slice's band, or **All bands** to remove that band restriction. The seven source pills use the same labels as desktop. A dimmed source pill includes no rows because the Core does not provide them to this app. Each row shows callsign, frequency, mode, source, UTC time, spotter and comment. Tap a row to tune the active slice. If the slice is locked or there is no slice to tune, the page reports the reason and disables tuning. The phone requests up to 500 recent Core records and shows “No spots match these pills and this band” when filters exclude all available rows.

On desktop, double-click a row to tune the active slice to its frequency. Hovering a row highlights the corresponding label on the panadapter when one is present. A click is not a tune gesture on the desktop table. Tuning still depends on an editable active slice; if the frequency is outside the current receiver window, the radio may retune or the view may move according to the receiver layout. For the phone's separate **Auto mode** action when tuning a spot, see [Control the panadapter spot labels](16-spots-reporters.md#control-the-panadapter-spot-labels).

The **Bearing** column shows the short-path bearing from your station to the spot, in whole degrees, such as 330°. It comes from the callsign's entry in cty.dat and the grid square saved in your station settings. With no saved grid square, or a call that cannot be placed, the cell is empty. Hover a cell to see both the short-path and the long-path bearing. Right-click a row for **Tune to [callsign]**, **Turn beam to [callsign]**, **Copy Callsign** and **Lookup on QRZ**. **Turn beam to** is grayed, with its reason as a tooltip, when no rotor is set up or the spot has no bearing; see [rotor control](19-amplifiers-tuners.md#control-a-rotor).

By default, tuning to a spot does not move the rotor. To have it turn the beam as well, turn on **File > Settings... > General > Options > Turn the beam when I tune to a spot**. It is off by default and is kept per computer. The beam turns only when a tune actually happened; **Turn beam to** on a spot always turns it.

The desktop **Clear** button at the bottom of Spot List clears that table's rows. **Display > Clear All Spots** clears the Core's shared spot map and the table, so the panadapter overlay and every connected phone lose those spots too. It does not disconnect the sources. The source can repopulate the list as soon as another event arrives. Use the broader button only when you intend a station-wide clear.

[![Native landscape iPhone Spot Hub screen showing source pages and no spots](images/iphone-spot-hub-landscape-original.png)](images/iphone-spot-hub-landscape-original.png)

*Spot Hub in landscape keeps the source routes and list together. This native SwiftUI simulator screen has simulated Core state and no spots; it demonstrates navigation, not a working feed.*

## Control the panadapter spot labels

Desktop **Display** combines the overlay controls with a statistics panel. **Spots: Enabled/Disabled** shows or hides overlay labels; **Memories** concerns radio memory channels and is an explicitly unbuilt feature here. **Auto mode** requests a slice mode change when clicking a spot whose mode resolves; it does not retune the spot frequency itself. **Levels** controls how many label rows may stack vertically (1 to 10); **Position** moves the first label row as a percentage of panadapter height (0 to 100); **Font Size** changes label text size (8 to 32). **Spot Lifetime** controls overlay expiry and ranges from 10 seconds to 24 hours in stepped values. It does not change how long the Cluster/RBN/POTA clients stay connected.

For color, **Override Colors** replaces source/DXCC spot colors with the selected **Spot Color**. With it off, an available DXCC color or the source's spot color is retained. **Override Background** controls the label background; **Auto** selects a background automatically, while the swatch chooses a fixed background when Auto is off. **Background Opacity** runs from 0 to 100. Under **Show spots from source**, check or clear DX Cluster, RBN, WSJT-X, SpotCollector, POTA, FreeDV and PSK Reporter. This is the panadapter-and-list source gate, not a connection switch.

To take FreeDV Reporter spots off the panadapter but keep them in the list, clear **Show FreeDV Reporter spots on the panadapter** on Spot Hub's **FreeDV** tab. The box is on to start. The spots stay in the Spot List and in FreeDV Reporter. A call that another source spotted more recently still shows under that source.

The statistics show table totals, unique callsigns, active sources, cty.dat entries, ADIF QSOs, DXCC entities and new DXCC/band counts in the current feed. They describe loaded/local data and current feed state; they do not verify a contact or award. Source/display changes save as you make them.

On iPhone/iPad, **Display** has an **On the band** group tagged **This phone** and a **Show on the band** row of source pills. **Spots** turns labels on/off. **Auto mode** asks the Core to set the active slice's mode to the mode resolved for a tapped spot; it is unavailable when the Core does not provide a resolved mode. **Levels** ranges from 1 to 10; **Position** from 0 to 100%; **Font size** from 8 to 32; and **Opacity** from 0 to 100%. **Override colors**, **Spot color**, **Override background**, and **Background color** change this phone's presentation. The phone never places labels behind a flag. Its source pills hide those source labels on this phone's band, but do not stop the Core's feed or remove rows from the shared Spot List. A separate **At the Core** section controls shared **Lifetime** and **Clear all spots**. Lifetime starts at 30 minutes and offers 10 to 55 seconds in 5-second steps, 5 to 55 minutes in 5-minute steps, and 1 to 24 hours in 1-hour steps. **Clear all spots** opens a confirmation and clears every device's Core spot set.

When several labels overlap at one frequency on desktop, a `+N` badge represents collapsed labels. Click a label to tune and notify the source UI of that spot; click the badge to choose from its hidden spots. Hovering a label shows callsign, frequency, source, spotter and age. Right-click a label for its wired actions: **Tune to [callsign]** tunes the active slice, **Turn beam to [callsign]** (with its bearing) turns the rotor (see [rotor control](19-amplifiers-tuners.md#control-a-rotor)), **Copy Callsign** copies the call, **Lookup on QRZ** opens the callsign lookup page, and **Remove Spot** removes that spot from the overlay. Right-clicking the panadapter away from a label opens the panadapter context menu instead. On the phone, tap a label to open its details, which show a **Bearing** row, then select **Tune**, **Turn beam** or **Close**. **Turn beam** is grayed, with the Core's reason, when there is no rotor or no bearing. A `+N` badge opens a sheet of the hidden labels; tap one to tune. The phone's separate **Show on the band** source pills control local visibility.

## Source-specific actions and scope

| Action | Desktop | iPhone/iPad | Scope and result |
|---|---|---|---|
| Connect, disconnect, or start/stop an input | Source tab button | Source page **Connect/Disconnect** for supported Core sources | Starts/stops the Core client, polling task or listener. It does not tune a slice or guarantee new spot traffic. |
| Edit source callsign / address / port / poll period | Source tab fields; saves when connecting or starting | Core source page field; writes to station settings | The source uses the next submitted value. For remote phone writes, read the returned status or refusal before assuming it changed. |
| Send cluster/RBN command | Type in **Command** and press Return or select **Send** while connected | Type in **Command** and select **Send** while the source accepts commands | Sent to the connected service. There is no command-history feature; server syntax and effects are not defined by Spot Hub. |
| Filter source/band in Spot List | **Bands** and **Sources** pills | **This band/All bands** and source pills | Desktop table filters are local to that UI. Phone list filters apply to that phone's view of the Core list. |
| Show/hide a source everywhere | **Display > Show spots from source** checkboxes | Source visibility is provided by the list/display model; a source row's connection button is not a visibility switch | Desktop checkbox gates both panadapter overlay and Spot List. Phone **Display** is local; source running state remains at Core. |
| Tune to a spot | Double-click a table row; click a panadapter label; or use its right-click **Tune to ...** | Tap a Spot List row or a spot-label **Tune** action | Retunes the active slice. A locked slice or missing slice blocks the phone action with a reason. |
| Remove/clear spots | Right-click one overlay label and **Remove Spot**; **Clear** empties just the table; **Display > Clear All Spots** clears the shared set | **Show on the band** source pills or **Spots** hide local labels; **Clear all** is station-wide | Phone visibility controls do not remove spots from the Core list. Shared clear affects every connected device and does not stop the feed. |

For FreeDV station status, filtering, messages and QSY, use [Chapter 15](15-rade-freedv.md). A reporter's incoming station list is distinct from the spot marker overlay described here.

## Report to the HamDV map

HamDV is a public map of stations using NORA V2, PACE V1 and MONDRIAN, at `hamdv.rfcake.com`. The Core can report your station there. It is off until you start it, and your RADE slices are never sent to it. Stations you hear in these three modes are not sent to FreeDV Reporter or PSK Reporter.

The map is public. It shows your callsign, grid, frequency, message and who you hear, while a slice is in NORA V2, PACE V1 or MONDRIAN. The callsign and grid square are the ones in Spot Hub's **Settings**; without them it does not start.

Once started, the Core connects while a radio is connected and a slice is in one of the three modes, and disconnects when that ends. With several such slices it reports one: the one you are transmitting on, or else the one you last tuned, changed the mode of or transmitted on, from any device. If that slice closes or leaves these modes, the one used before it takes over. Until you use one after the Core starts, it is the first one made. It sends:

* Your frequency, about seven seconds after you stop tuning, or at once when you transmit or change bands.
* Your mode, and when you start and stop transmitting. With **Show me as receive only** on, the map is never told that you transmit.
* A station you hear, once a second while its signal lasts, with its callsign when the receiver has read it. Nothing is sent while you transmit or for two seconds after.
* Your status message, up to 100 characters.

If the connection is lost, the Core tries again after 5 seconds, then waits longer each time, up to a minute.

### Use the HamDV tab

On the desktop, open **Tools > Spot Hub** and select **HamDV**, after **FreeDV**. The tab shows the Core's connection, so a change made in one window shows in the others.

1. Check **Identity** at the top. If it says **No identity set.**, enter your callsign and grid square on the **Settings** tab.
2. Select **Start**. With no callsign or grid square it says **Enter your callsign and grid square in Spot Hub first.** and does not start.
3. Read the state beside the button. **Waiting for a slice in NORA V2, PACE V1 or MONDRIAN** means HamDV is on and connects when a slice is in one of those modes. **Connected** means your station is on the map. If the connection fails, the reason shows here.
4. Select **Stop** to end it.

**Auto-Start** starts HamDV each time the Core starts. It is off to begin with and does not start HamDV now. To set your status message, type it in **Message** and select **Save** or press Return; save an empty box to clear it. **Sent to the map** lists the last 20 things sent, newest first, with their UTC times. **Open the map** opens `https://hamdv.rfcake.com/` in your browser.

**Show me as receive only** lists your station on the map as receive only and never shows it transmitting. It is off to begin with. You can still transmit; only the map is told otherwise. Your frequency, mode, message and the stations you hear are still sent. If you change it while connected, the Core disconnects from the map and connects again with the new choice.

If the controls are grayed and the tab says **Update the Core to use HamDV.**, the Core you are connected to is older than this feature. If only **Show me as receive only** is grayed with that reason in its tooltip, the Core has HamDV but is older than this choice.

On iPhone/iPad, use **Tools > Spot Hub > HamDV**. The page shows and changes the same Core connection; [chapter 7](07-iphone-operate.md#report-to-the-hamdv-map-from-the-phone) describes it.

## Look up a callsign on QRZ

The **QRZ** panel shows a station's record from QRZ.com. Show it with **Containers > Applets > QRZ**. It is on the desktop only.

### Sign in to QRZ

Enter your **QRZ username** and **Password** and press **Sign in**. The full record needs a QRZ XML Logbook Data subscription; without one the panel says **A QRZ XML subscription is required for the full record.** and shows what QRZ sends. **Remember password** saves the password, and **Stay logged in** saves QRZ's session so the next start needs no password. Both start off. Both are saved unencrypted in NereusSDR's settings file on this computer, as the note under each says, and unchecking one removes what it saved. This sign-in belongs to this window. The [station logbook](22-logbook.md#qrz) can instead sign the Core in to QRZ for every device. **Sign out** ends it.

Without an account, type a call in the **Callsign** box under the sign-in form and press **Open on QRZ.com** to open its page in your browser.

### Look up a station

Signed in, the panel reads **Signed in as** and your call. Type a call in **Callsign** and press **Lookup** or Return. The record shows the name and address, **Grid**, license **Class**, a previous call (**Was**), email, web page, QSL manager (**QSL via**), **eQSL**, **Paper QSL** and **LoTW**, and the photo from QRZ. Click the email address to open your mail program. **Open on QRZ.com** opens the full page in your browser, and **Clear** empties the panel. With no photo, the photo area says why, such as **No photo on file at QRZ.** Problems show in red, such as **Callsign not found.** or **QRZ ended the session. Sign in again.**

While the **QSO Log** applet is showing, the callsign is typed there. The QRZ panel then has no **Callsign** box, **Lookup** or **Clear** of its own: it is that station's card, in larger type. Signing in and **Sign out** stay within reach. Close the QSO Log and the panel is as described above.

You can also look up a call where you see it. Right-click a spot label on the panadapter or a row in Spot List and choose **Lookup on QRZ**, or right-click a station in **Tools > FreeDV Reporter** and choose **Look up on QRZ.com**. Signed in, the panel opens and fills in. Not signed in, the call's QRZ page opens in your browser.

### Aim the beam from a lookup

When the record has a location and your grid square is saved in Spot Hub **Settings**, the panel shows the heading and distance from your station, such as **Beam 47° (long path 227°), 7,420 km (4,610 mi)**. **Turn beam** sends the rotor to the short-path heading. It is grayed, with the reason in its tooltip, when there is no rotor, no grid square (**Set your grid square in Setup to aim the beam.**) or no location (**QRZ has no location for this callsign.**). To set up a rotor, see [Control a rotor](19-amplifiers-tuners.md#control-a-rotor).

## Read live Roundtable reports

Roundtable is a public list of who is on each frequency and how each station hears the talker. This section covers starting it on the desktop and reading its live reports on the panadapter.

### Start Roundtable

Open **Tools > Spot Hub**, select the **Roundtable** tab and select **Start**. The Core holds this connection. The first time, **Roundtable is public** lists what your station will share. Choose **Go live**, or **Stay hidden** to keep reading while your station and your readings are not sent. Other stations can still hear you when you talk, and may name you. The status line reads **Connected as** and your callsign once it is up. **Hide my station from Roundtable** changes that choice later, and **Auto-Start** starts the connection with the Core. On iPhone or iPad, use **Tools > Roundtable**, which has its own **Start** and **Stop**.

The **Roundtable controls** panel, directly under the Roundtable panel, does the same without opening Spot Hub. **Start** turns into **Stop** while Roundtable runs, and the first time it shows **Roundtable is public** as Spot Hub does. **Hide your status** is the same choice as **Hide my station from Roundtable**. Both are grayed, with the reason in their tooltip, when this window's Core cannot run Roundtable. If Roundtable does not start, such as with no callsign saved, the reason shows in amber under the line. Show or hide the panel with **Containers > Applets > Roundtable controls**.

### Read the line on your frequency

While Roundtable is on, each pan has a thin Roundtable strip between the frequency scale and the waterfall. The spectrum keeps its full height; the waterfall gives up the room. When the waterfall is too short to keep some of itself under the strip, the strip is left out; the Roundtable line on the slice's flag still opens the details. Each frequency with stations has a tag in the strip at its spot. Tags that would overlap fold into one `+N` tag. Click it to list its frequencies in a box over the waterfall, and click a row to look at that frequency.

On the frequency your slice is tuned to, in its current mode, a line stands in the strip beside the slice's dial whenever someone is talking or has just talked. A quiet frequency shows only its tag. The line starts with who it is about and how long the turn has run (or how long ago it ended), then one place for each station on the frequency, side by side in callsign order with you last: callsign, signal and age, with a small meter under each. A station with no report of this turn yet keeps its place, dimmed, with a dash. Reports coming and going, a new talker and a turn ending change the words in place; the line and the details move only when a station joins or leaves, or when you tune, zoom or resize. If the line cannot fit every station, it ends with a count of the rest, such as **+2 more ›**.

| The line or its details show | What it means |
| --- | --- |
| A callsign, with **Heard by** | That station is on the air. The rows are its reports. |
| A callsign, with **Last heard 6s ago** | The turn has ended. The reports stay, with their ages. |
| **You · on the air**, with **Hearing you** | You are transmitting. The rows are how others hear you. |
| **Double**, the keyed callsigns and a clock, with **Combined RF** | Two or more stations are keyed together in the same Roundtable room. Each reading measures the signals together, not any one station, so there is no distance or bearing, and the keyed stations are left out of the list. Three or more read **Double · 3**. |
| **Last double**, with **Combined RF** | The overlap has ended. |
| **Double ended 3s ago** | Shown for 8 seconds on the remaining talker's line. Its readings start fresh after the overlap. |
| **Unknown** | A signal is on the air that nobody has been identified on. Roundtable does not guess who it is. |
| A callsign and mode beside the amber **Unknown** mark | Your own radio decoded that station in NORA V2, PACE V1, MONDRIAN, RADE V1 or RADE V2, but it is not on Roundtable. The details say **Decoded by your radio · not on Roundtable**. Only your station's screens show the name; it is not sent to Roundtable. |
| A dimmed callsign with a dash | That station is on the frequency but has no report of this turn. It is not a reading of zero. |
| **No readings** or **Waiting for readings**, in the details | Nobody is listed on the frequency yet. |

Two stations keyed a few kilohertz apart in different rooms are not a double.

In the digital voice modes your station also shares which one you are in: RADE V1, RADE V2, NORA V2, PACE V1 or MONDRIAN. All of them on one frequency and sideband share one group. In RADE Auto it shares the mode you would transmit in.

Each station's mode is written in purple after its callsign: on your line, in the details, on the slice's flag and on the Roundtable website. The details list the others under **On frequency** by mode, in the order NORA V2, PACE V1, MONDRIAN, RADE V2, RADE V1, FreeDV. **FreeDV** means the station did not say which mode it is in. When the details are short of room, the lists run together on up to three lines. Drag the bottom edge down to see everyone.

A reading older than 20 seconds turns gray and its age turns amber. Read each report alongside its age rather than assuming it is current. While Roundtable is connecting, the tags are hidden. While it is reconnecting or offline, the line and tags freeze in gray and the details read **Last known**, so nothing claims to be live. The line adds **Reconnecting** in amber, or **Offline since** and the time in UTC, and the slice's flag says **Reconnecting** or **Offline**. While you are hidden, everything is dimmed and the line says **You are hidden**.

To change the units, open the **Roundtable** tab in Spot Hub and set **Signal format:** to **dBm**, **S-units** or **Both**, or right-click a tag and choose **Signal: dBm · Change**. The choice applies to this computer only.

### Look at a frequency without tuning

Click any tag, your own line in the strip, or the Roundtable line on any slice's flag. A box opens over the waterfall, just under the strip and lined up with your line, showing that frequency. When the waterfall is too short for it, the box opens upward over the spectrum instead. Your radio does not move. When it is not your frequency, the box says **Viewing** and how far away it is, with **‹ Back to my slice**. It lists who is **On frequency**, with **keyed** and each station's offset, then the readings with distance and bearing. A **Your pan** row first shows the strongest signal your own panadapter sees in that sideband while someone is on the air there. It shows a dash while nobody is on the air, while you transmit, or when the frequency is off your pan.

Drag the top row to move the box. In a regular workspace the box stays inside the panadapter and remembers its position between sessions. In a [Blank Canvas workspace](10-customize.md#build-a-workspace-on-a-blank-canvas), drag the box into open space beside the panadapter to clear the waterfall. It stays inside the canvas and moves or hides with the panadapter's container. The canvas remembers the box's position relative to the panadapter. Double-click the top row to put it back under the strip.

Drag the striped grip in the bottom corner to resize the text, rows and buttons together. When the box opens to the left of the dial with its right edge fixed, look for the grip on the left. Double-click the grip to return to 100%.

Drag the bottom or top edge to change only the height, so more stations show without scrolling. The short bar marks the bottom edge. When the box already reaches the bottom of the panadapter, drag its top edge up instead. The box then stays where you left it until you double-click the top row. In a Blank Canvas workspace the box can grow past the panadapter. Double-click either edge to fit the height to the stations again.

Each workspace on this computer remembers your height and your preferred size from 75% to 200%. A small panadapter can temporarily show the box smaller. Scroll inside the box to see more stations. Your preferred size returns when there is room again. Copying or exporting a workspace includes both. Other desktops connected to the same Core keep their own sizes.

**Tune slice A here** moves your slice there and closes the box. It is grayed while you transmit, when no radio is connected, and when the slice is already there. **Messages** opens a [separate chat window](#read-and-clear-roundtable-messages) for that frequency. The **⋯** button offers the same choices plus **Read reports**. Click the same thing again, select **×**, or press Escape to close the box. Clicking another tag switches the box to it. Clicking or dragging the band still tunes as usual and leaves the box open. You can look at a frequency while you are transmitting.

When the talker is in a digital voice mode your slice does not hear, the same button reads, for example, **Switch slice A to NORA V2**. It changes your slice to the talker's mode, and tunes it when it is on another frequency. The box stays open. It never starts or stops a transmission. The button is grayed while you transmit or the slice is locked, and when the Core is too old for that mode. Point at it to see why. When the talker's mode is not known, the button stays **Tune slice A here**.

Right-click a tag for **Open inspector**, **Tune slice A here**, **Messages** and **Signal**.

A desktop signed in to a Core over the network shows the same reports.

In a [fitted dock](10-customize.md#fit-a-dock-and-group-applets), the
Roundtable panel keeps the current speaker and **On your radio** reading
in view as you scroll. **LAST TURN** labels readings from a finished turn.
In the inspector, **keyed** identifies the stations talking now. A station
can stay on the frequency after it stops transmitting.

### Read and clear Roundtable messages

Click **Messages** in the inspector. Check the frequency in the window
title. You can read without moving your receiver. To post, tune a slice
to that frequency, type a message and choose **Send**. If sending is
unavailable, check the reason beside the message box.

**Messages** lights up for new arrivals even when the window is open.
Choose **A message names you** to jump to a mention. Leave a new message
fully in view for two seconds to mark it read. Reading the newest message
leaves older messages you skipped unread. This computer remembers your
place in each room when you restart.

Choose **Clear** beside the message box to hide the current room’s history
on this computer. Everyone else can still see those messages. Later
arrivals stay visible. Reading or clearing a mention also acknowledges it
on the station’s other devices.

In the chat window, use **Ctrl** with **+**, **−** or the mouse wheel to
change text size. **Ctrl+0** restores the usual size. Use **Command** on
Mac. This computer remembers the window position, size and zoom. Click
**Messages** again for the same frequency to close the window or bring
back a minimized one.
