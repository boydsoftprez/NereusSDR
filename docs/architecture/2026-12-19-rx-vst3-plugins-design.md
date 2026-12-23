# VST3 plugins on the receive chain

Status: approved 2026-12-19 ("Approve, write plan"). Plan: [2026-12-19-rx-vst3-plugins-plan.md](2026-12-19-rx-vst3-plugins-plan.md).
Phase 1 built 2026-12-19 on `feature/rx-plugins`; the plan's status says what is checked and what is not.
Where the plan's "Corrections to the spec" table differs from this document, the table is right; the
lines it names are amended here.

Read at main `d1095bace`, Longpath `f1d5df643` (the plugin code below is also in the
pinned `bb9f675c`), VST 3 public SDK `586dc5e` (vst3_public_sdk, 2026-08-11).

**This touches the core RX path** (I/Q → WDSP → audio): a plugin runs inside
`RxChannel::processIq`, after WDSP. CLAUDE.md asks for that to be flagged; it is flagged here and
must be flagged again in every PR that lands it.

## 1. Goal

An operator can put a VST3 effect on a receiver's audio: a noise reducer, an EQ, a voice
enhancer, anything that takes stereo audio and gives stereo audio back. The plugin runs in the
Core, so what the operator hears from the speaker, VAX and TCI is the processed audio. On a
desktop that runs its own Core, the plugin's own window opens. A remote or phone client sees the
plugin's parameters as plain controls.

Nothing changes for an operator who never chooses a plugin: no scan at startup, no extra CPU, no
new warning.

## 2. What you decided

| Decision | Ruling |
|---|---|
| Where plugins run | In the Core, beside DFNR and MNR (2026-12-19, "I think the core is probably fine"). |
| Where the plugin file lives | On the Core machine. The Core loads it; a client never does. |
| Starting point | Longpath's plugin work, studied first (2026-12-19). See section 5 for what it gives us. |
| Where the slot appears | Next to the NR controls (2026-12-19). Section 4.8 says how. |
| A plugin that is too slow | Bypassed, and the slice says so (2026-12-19). V6 and 4.8 say how. |
| Per slice or per receiver | Per slice (2026-12-19), for diversity and multi-RX setups too. |
| The VST name | Plain words only (2026-12-19). Section 4.9 says what that covers. |

## 3. Veto list

These are the calls I settled in this document without asking. Say the word and any of them changes.

| # | Call | Why |
|---|---|---|
| V1 | **Format: VST3, using Steinberg's own SDK 3.8 or later, vendored in `third_party/vst3sdk/`** with only `pluginterfaces`, `base` and `public.sdk` (no VSTGUI). No JUCE. CLAP can come later behind the same interface. | The SDK is MIT since 3.8 (October 2025), which sits fine inside GPLv3. JUCE is AGPL or paid. VST3 is what you asked for and what Windows plugins ship as. |
| V2 | **The insert point is after DFNR and MNR, before the TCI tap** (`RxChannel.cpp:3250-3280`, before `audioFrameReady` at 3297). | The plugin hears the audio the operator would hear, and its output reaches the speaker, VAX, TCI and recording alike. |
| V3 | **One plugin slot per slice in the first version,** off and empty by default. A chain of several slots comes later. | Proves the host first. One slot covers "try my plugin". |
| V4 | **Stereo in and out.** A plugin that offers only mono gets L+R mixed down and its output written to both sides, as DFNR does. | WDSP's output here is 48 kHz stereo float (`RxChannel.cpp:3292-3296`). |
| V5 | **The plugin runs on the DSP thread, in the Core's process,** in the first version. A separate plugin process comes in phase 3. | A separate process costs at least one block of delay and a shared-memory ring. The precedent exists (`CaptureHelper`), but the host should work first. |
| V6 | **A plugin that is too slow gets bypassed.** Each call is timed with the slow NR log NereusSDR already has (`WdspNoteNrCall`, a new stage). If its mean time per call over a window of 94 calls (125 ms) passes 333 us, a quarter of a block, the slot is bypassed and the slice says so (your ruling, 2026-12-19). Amended while building: a per-call limit would have bypassed Clear, which averages 124.5 us but spends up to a whole block on about one call in six (measurements in `RxPluginSlot.h`). Amended 2026-12-22: each window's mean leaves out its longest call, and the slot is bypassed only after three slow windows in a row (375 ms). Calls are timed by the clock, so moments the system gave the thread elsewhere counted against the plugin; on a busy Windows Core one such call bypassed Clear every few minutes. Each bypass is logged with its figures. Amended 2026-12-23: a plugin running alone may use half a block (666 us), because Clear averages 334-450 us on some Windows PCs and nothing else needed the time; with two or more running, each has a quarter as before (`RxPluginController::shareBudget`). | Every receiver runs one after another on the one `DspThread`, 64 samples (1.33 ms) at a time (`RadioModel.cpp:24628`). One slow plugin would stall every receiver, not only its own. |
| V7 | **Output that is not a number never reaches the speaker.** NaN or Inf from the plugin: that block is passed through unprocessed, the plugin is reset, and the count is logged. | Longpath's rule 3. A plugin is the only code in the chain we have not read. |
| V8 | **Latency is shown, not compensated.** | Receive audio has nothing to line up with. TCI and VAX users get the same delay, and seeing the number is enough. |
| V9 | **Scanning happens only when the plugin chooser opens,** never at startup. It searches the SDK's standard folders plus one extra folder of the operator's choosing (your `~/VST Plugins`). | Longpath's rule 1. Loading unknown code at every start is a crash risk for operators who never use plugins. |
| V10 | **Scanning runs in a short-lived helper process** (`nereus-plugin-scan`, built and bundled like `nereus-audio-capture`), results cached in `AppSettings`. Plugins whose bundle has `moduleinfo.json` are read without loading their code. | A plugin that crashes while loading then breaks the scan, not the Core. |
| V11 | **The plugin's own window opens as a separate native window,** never embedded in a Qt widget. Plain controls built from the plugin's parameter list are always there too. | Longpath's call, for the reason they give: embedding foreign views in Qt is where such projects fail. The plain controls are also what remote clients get. |
| V12 | **A missing plugin is not an error.** A saved slot whose plugin is not installed on this Core stays empty and the audio passes untouched, with no startup warning. | Longpath's rule 2. Settings move between machines; plugins do not. |
| V13 | **Longpath's interface is ported, adapted to stereo.** Their German comments stay word for word, as the porting rule requires, with an English line under each. | The interface is small and sound (section 5). The comment rule leaves no room to translate in place. |
| V14 | **The button is labelled FX** and sits in the empty cell of the flag's DSP grid, row 2, column 3, after ANF, SNB and RXL. | The only free cell beside the NR buttons. "FX" avoids the VST trademark question (8.3) and stays right if CLAP or AU come later. |
| V15 | **FX is not in the NR group.** Choosing NR2 does not turn FX off, and FX does not turn NR off. | The plugin runs after NR (V2), so the two add up. The NR buttons are one-of-many; FX is on its own, like ANF and SNB. |
| V16 | **Left-click turns FX on and off; right-click opens its quick controls,** as DFNR's button does. With no plugin chosen yet, left-click opens the chooser instead. | The same gesture as every NR button, so nothing new to learn. |
| V17 | **The extra plugin folder is set on Setup's NR/ANF page** (`NrAnfSetupPage`), with a Rescan button. | Setup is where folders and paths live; the flag stays for quick use. |

## 4. How it works

### 4.1 Parts

| Part | Where | What it does |
|---|---|---|
| `AudioPlugin` | `src/core/plugins/AudioPlugin.h` | The format-free interface (ported from Longpath, see 5). |
| `Vst3Plugin` | `src/core/plugins/Vst3Plugin.{h,cpp}` | One loaded VST3: module, component, controller, process data, parameter queue. |
| `PluginHost` | `src/core/plugins/PluginHost.{h,cpp}` | Scan (through the helper), the cached list, load by identifier. |
| `RxPluginSlot` | `src/core/plugins/RxPluginSlot.{h,cpp}` | The slot inside `RxChannel`: publish, bypass, the NaN guard, timing, retire. |
| `IPluginEditorHost` | `src/core/plugins/` | Interface the GUI implements to open a native window (Rule R1: core includes no GUI header; as `ISpectrumSink` did). |
| `PluginEditorWindow` | `src/gui/plugins/` | The native top-level window holding the plugin's `IPlugView`. |
| FX button and quick controls | `src/gui/widgets/VfoWidget.cpp` | The FX cell in the flag's DSP grid and its right-click panel (4.8). |
| Plain controls | `src/gui/plugins/` | Controls built from the parameter list, shown in the FX panel. |

### 4.2 Threads

| Thread | Does |
|---|---|
| Main | Scan results, load and unload, the VST3 controller (`IEditController`), the plugin window. VST3 wants the controller and its view on the UI thread. |
| DspThread | `IAudioProcessor::process` once per 64-sample block, per slice with a plugin. No locks, no allocation. |
| Scan helper (process) | Loads each module once to read its factory, writes the list, exits. |

Parameter changes from our controls or the plugin's window travel to the processor in the
`IParameterChanges` queue of the next block, as the SDK intends. Nothing crosses threads except
through that queue and atomics.

### 4.3 Load, swap and unload

The same pattern as DFNR (`RxChannel.h:1621-1639`): the plugin is built and fully set up
(`setupProcessing`, `setActive`, `setProcessing`) on the main thread, then published with an atomic
pointer (release), and only then is the slot's "on" flag set. The DSP thread reads the flag, then the
pointer (acquire).

DFNR is freed only with its channel. A plugin can be swapped at any time, so the slot adds one step:
to retire a plugin, the main thread clears the flag and the pointer, then waits for the DSP thread's
block counter to move on before it deletes the plugin. The audio thread never waits.

### 4.4 Block size

`setupProcessing` is told 48 kHz and a maximum block of 1024 samples. Each call passes exactly
`postCount` samples, today always 64. The headroom means a later change to WDSP's output size does
not require reloading plugins.

### 4.5 Settings

Per slice, beside the DFNR keys in `SliceModel` (`SliceModel.cpp:3977-3978`), PascalCase, booleans
as `"True"`/`"False"`:

| Key | Holds |
|---|---|
| `RxPluginId` | `vst3:<class id>`. Survives renames and updates. |
| `RxPluginOn` | `"True"` or `"False"`. |
| `RxPluginState/Slice<N>/<RxPluginId>` | Base64 of the component state and controller state, at most 4 MB before encoding. Not a `Slice<N>/` key: those are sent to every device, and only the Core reads this. |

Restoring sets the state blob. If the plugin gives no state, each parameter is set instead (Longpath
does the same).

### 4.6 Remote clients (phase 2, built 2026-12-21 for the desktop's remote window)

The Core sends the slot, the plugin's name and its controls, and which plugins it has installed, so a
remote client chooses only from what that Core can load. The plugin's own window is not offered
remotely: it would open on the Core's screen, or nowhere on `nereusd`.

As built: one read-only object, `rxPlugins` (`RxPluginsFacade`), and five commands
(`rxPlugins.choose`, `clear`, `setOn`, `setParameter`, `scan`), behind the capability
`rxPluginsVersion` 1. It is an object with commands, not slice properties mirrored both ways as
first written here: every change then passes the Core's checks (whose slice, a plugin it found, a
control it showed), and a control's words come with its value. The link document (sections 6.3, 7.1
and 9) is the contract. The phone uses it too (2026-12-22): FX sits with the noise buttons on the RX
panel, the Modes tab and the flag, and opens a sheet with the controls and the Core's plugins.

Two things follow from a plugin starting on the Core's main thread (Clear: up to 27 s on Windows):

- The Core says `loading` 250 ms before the load, and the window then does not count missed answers
  for up to 90 s. Without that a relayed session is given up in 4 to 6 s.
- No load starts while the radio transmits: the load would hold the thread that ends the
  transmission. A choice from a remote window is refused then; any other load waits.
- No key starts a transmission while a plugin starts, or for half a second after: pressed meanwhile, it
  would reach the radio when the load ended (2026-12-22). The Core refuses it in the check every key
  passes, CW included, and a remote window does not send it. Releases and stops always go.

**A plugin that crashes the app while it starts** (2026-12-22, `PluginLoadGuard`). A small file beside the
settings names each plugin while it starts and for 5 s after. One left over at the next run means the app
ended in between: that plugin is skipped and FX says so, until it is chosen again.

### 4.7 Where plugins are found

The SDK's own search lists, read in `vst3_public_sdk` `586dc5e`:

| OS | Folders |
|---|---|
| macOS | `~/Library/Audio/Plug-Ins/VST3`, `/Library/Audio/Plug-Ins/VST3`, the app bundle's `Contents/VST3` (`module_mac.mm:225-262`) |
| Windows | the user and system `Common Files\VST3`, and `VST3` next to the program (`module_win32.cpp:555-610`) |
| Linux | `~/.vst3`, `/usr/lib64/vst3`, `/usr/lib/vst3`, `/usr/local/lib64/vst3`, `/usr/local/lib/vst3`, the app folder (`module_linux.cpp:265-270`) |

Plus one folder of the operator's choosing (V9).

A plugin must be built for the Core's OS and CPU. `/Users/funsutton/VST Plugins/Clear.vst3` is a
Windows x64 DLL in the older single-file form, so it can only be tested on a Windows Core. Whether
the SDK's host accepts that older form is checked during phase 1 on Windows.

### 4.8 On screen: next to the NR controls

The slice flag's DSP grid (`VfoWidget.cpp:2215-2363`) today is:

```
Row 0:  NB  | NR1  | NR2 | NR3
Row 1:  NR4 | DFNR | MNR | NNR
Row 2:  ANF | SNB  | RXL | FX     <- new, the one empty cell
```

**FX button.** Checkable, same style as its neighbours (`vfoDspToggleStyle`).

| State | Looks | Left-click | Right-click |
|---|---|---|---|
| No plugin chosen | Unchecked | Opens the chooser | Opens the FX panel |
| Plugin chosen, off | Unchecked; tooltip names the plugin | Turns it on | Opens the FX panel |
| Plugin on | Checked | Turns it off | Opens the FX panel |
| Bypassed for overruns (V6) or NaN (V7) | Checked, with the warning colour; tooltip says why | Turns it off (and clears the bypass on the next on) | Opens the FX panel |
| Plugin saved but not installed on this Core (V12) | Unchecked; tooltip says "not installed on this Core" | Opens the chooser | Opens the FX panel |

**FX panel** (right-click), the same kind of popup DFNR's quick controls use:

* The plugin's name and maker, and a **Change** button that opens the chooser.
* Its plain controls, one per parameter (V11).
* Its latency in milliseconds (V8).
* **Open window** when the plugin has its own view and the Core runs in this desktop app. On a
  remote client this button is not shown.

**Chooser.** A list of the plugins the Core found, by name and maker, with a search box. The scan
(V9, V10) runs when the chooser first opens; a Rescan button is also on Setup's NR/ANF page (V17).

Other places the NR controls appear (`RxDashboard`, the new-slice defaults page) do not get FX in
phase 1.

### 4.9 Names and notices

Your ruling: plain words only. Steinberg's usage guidelines make the VST name and logo optional under
the SDK's MIT licence, but once "VST" is used, product material needs the ® symbol at first use, the
sentence "VST is a registered trademark of Steinberg Media Technologies GmbH." in credits and
documentation, and the VST Compatible logo beside the word, in the about box and on every web page
about the feature
([usage guidelines](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/Usage+guidelines.html),
read 2026-12-19). We avoid all of that by not using the name.

| Where | Says |
|---|---|
| The flag button | **FX** |
| Its panel, the chooser, Setup's NR/ANF page, tooltips, status text | "plugin", "plugins", "plugin folder" |
| Help text for the folder | "plugins in the standard plugin folders, or this folder" |
| CHANGELOG, README, release notes, website | The same plain words. No "VST", no logo. |
| Code, file names, this design doc, the plan, commit messages | `Vst3Plugin`, `third_party/vst3sdk/` and the like are fine: developer material, not product material. |
| Settings values | `vst3:<class id>` in `RxPluginId` is a stored identifier, never shown. |

The MIT notice is a separate duty, and it stays: Steinberg's copyright line and the MIT text ship in
`third_party/vst3sdk/` and in our attribution docs, and the about box lists the SDK among the other
third-party libraries, by its licence and copyright holder without the VST name or logo.

## 5. What Longpath gives us

Longpath (OE5SOS, GPL-3) hosts **Audio Units on the Mac only**, through Apple's AudioToolbox, in two
insert slots of its **transmit** mic chain, in mono. It has no VST3 code, and its scan returns an
empty list on Windows and Linux.

| Piece | Longpath file | Use |
|---|---|---|
| The `AudioPlugin` interface: descriptor, parameter, `prepare`, `processMono`, `reset`, parameters, save and restore state, optional editor, latency | `src/core/strip/AudioPlugin.h` | **Port**, with `processStereo` added. Header byte for byte, Modification history, a row in `LONGPATH-PROVENANCE.md`. |
| Its three rules: empty by default, missing is not an error, NaN means reset | the same file's header | **Take** (V7, V9, V12). |
| A separate native window, plus plain controls always present | `AuPluginEditor.mm`, CHANGELOG "Plugins bekommen ihr eigenes Fenster" | **Take the decision** (V11); the code is AU and Cocoa only. |
| The AU backend | `src/core/strip/AudioPluginAu.cpp` | **Later, optional** (phase 4), as a second backend on the Mac. |
| `PluginPlacement` (which plugin belongs where, with descriptions) | `src/core/strip/PluginPlacement.cpp` | Not for now. It is tuned to transmit chain slots. |
| Transmit chain slots | `StripChain` | Out of scope. This design covers receive only. |

## 6. Phases

1. **Local host.** Vendor the SDK. Port the interface. Build `Vst3Plugin`, the scan helper, the slot
   in `RxChannel`, the plain controls and the native window on Mac and Windows. Settings saved.
   Linux window (X11 embedding) last in this phase.
2. **Remote.** The parameter list, values and the Core's installed plugins over the station link;
   plain controls on remote clients and the phone.
3. **Isolation.** Plugins run in a helper process with a shared-memory ring, so a crashing plugin
   cannot take the Core down. Costs at least one block of delay.
4. **More.** Several slots per slice, Longpath's AU backend on the Mac, CLAP.

## 7. Tests

* A fake `AudioPlugin` for the slot: publish and retire under a running DSP loop, NaN guard, overrun
  bypass, missing plugin, settings round trip.
* A real VST3 in CI: the SDK's own `adelay` sample (no VSTGUI; `again` needs it), built in the test tree, loaded on all three OSes.
  It also serves as the Mac test plugin, since `Clear.vst3` is Windows only.
* Scan helper: a folder with a plugin that crashes on load. The scan reports it and the Core lives.
* Following the test rule, only these tests run while working.

## 8. Open questions for you

1. ~~**Where does the slot appear?**~~ Answered 2026-12-19: next to the NR controls (V14-V17, 4.8).
2. ~~**Overrun bypass (V6):**~~ Answered 2026-12-19: bypass and say so.
3. ~~**Licensing text:**~~ Answered 2026-12-19: plain words only (4.9).
4. ~~**Per slice or per receiver:**~~ Answered 2026-12-19: per slice.

## Sources

* VST 3 SDK licence: [VST 3 License](https://steinbergmedia.github.io/vst3_dev_portal/pages/VST+3+Licensing/VST3+License),
  [VST 3.8.0 release notes](https://steinbergmedia.github.io/vst3_dev_portal/pages/Versions/Version+3.8.0.html).
* SDK code: [steinbergmedia/vst3_public_sdk](https://github.com/steinbergmedia/vst3_public_sdk) at `586dc5e`
  (`source/vst/hosting/`, `source/vst/moduleinfo/`, `samples/vst/adelay/`).
* Longpath: [oe5sos/Longpath](https://github.com/oe5sos/Longpath) at `f1d5df643`.
