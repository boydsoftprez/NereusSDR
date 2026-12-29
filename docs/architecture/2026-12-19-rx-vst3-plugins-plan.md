# Receive plugins (VST3) Implementation Plan

**Status:** phase 1 built 2026-12-19 on `feature/rx-plugins`, Tasks 0 to 12. All plugin
tests pass on macOS (Apple Silicon). A9 checked by hand on macOS with Clear: it loads,
prepares at 48 kHz and its own 824 x 548 window opens and closes. Not yet checked: the
Windows and Linux files (CI compiles them), A9 on Windows with `Clear.vst3`, and a live
radio run with a plugin on a slice.

**Goal:** An operator can put one VST3 effect on each slice's receive audio, choose it from the FX button
next to the NR controls, adjust it with plain controls or the plugin's own window, and have it saved with
the slice. Nothing changes for an operator who never chooses a plugin.

**Architecture:** A format-free `AudioPlugin` interface (ported from Longpath) with one backend,
`Vst3Plugin`, built on Steinberg's MIT VST 3 SDK. An `RxPluginSlot` inside each `RxChannel` runs the plugin
on the DSP thread after DFNR and MNR, publishing and retiring it without locks, passing audio through dry on
NaN, and bypassing a plugin that overruns. Scanning runs in a helper executable, `nereus-plugin-scan`. The
GUI adds the FX button, its panel, a chooser, a Setup sub-tab and a native window for the plugin's own view.

**Tech Stack:** C++20, Qt6, VST 3 SDK 3.8.x (MIT: `base`, `pluginterfaces`, `public.sdk`; no VSTGUI),
Cocoa (`.mm`) on macOS, Win32 on Windows, X11 on Linux, QTest offscreen.

**Spec:** [2026-12-19-rx-vst3-plugins-design.md](2026-12-19-rx-vst3-plugins-design.md), approved 2026-12-19.
Every decision is settled there; this is how phase 1 gets built. Phases 2 to 4 get their own plans.

**This touches the core RX path** (I/Q → WDSP → audio). Task 5 changes `RxChannel::processIq`. Every PR
from this plan says so in its description.

## Global Constraints

- Work in a worktree off `origin/main` (or off this plan's branch), never in the main checkout. Push only
  the task's commits to the `fork` remote. Check `git log origin/main..HEAD` before every push.
- Commit messages end with the `Co-Authored-By` line the session's attribution reminder gives.
- User-visible text is plain English. **Plain words only**: "FX", "plugin", "plugins", "plugin folder".
  The word "VST" and the VST logo appear in no UI string, tooltip, CHANGELOG entry, README or release note
  (spec 4.9). Code names, file names and developer docs may say VST3.
- Controls are disabled with a reason, never hidden (as DFNR and MNR are, `VfoWidget.cpp:2317`).
- Settings go through `AppSettings`, never `QSettings`. PascalCase keys, booleans `"True"` and `"False"`.
- Rule R1: nothing under `src/core/` or `src/models/` includes a GUI header. The plugin's window is reached
  through `IPluginEditorHost`, implemented in `src/gui/`.
- The SDK hosting code and `Vst3Plugin` link into `NereusCore` (the desktop's Core and `nereusd` both load
  plugins). Editor windows link only into `NereusSDRLib`. The scan helper links `NereusCore` only, like
  `nereus-audio-capture` (`CMakeLists.txt:2866-2874`).
- The DSP thread never locks, allocates, logs or calls a VST3 controller method. Anything it learns (NaN,
  overrun) leaves it through atomics and is read on the main thread.
- C++: no `goto`, no raw `new` or `delete` (unique_ptr or Qt parent; SDK `IPtr`/`FUnknownPtr` for COM-style
  objects), no `#define` constants, braces on all control flow, `auto` only when the type is obvious.
  `PascalCase` classes, `camelCase` methods, `kPascalCase` constants, `m_camelCase` members. Errors via
  `qCWarning(lcPlugins)` (new category), no exceptions (SDK calls return `tresult`; check every one).
  Platform guards `Q_OS_WIN`, `Q_OS_MAC`, `Q_OS_LINUX`. Do not remove code you did not add.
- Ported code: read `docs/attribution/HOW-TO-PORT.md` first. Longpath files carry their own banner:
  copy it byte for byte, add "Modification history (NereusSDR)", add a row to
  `docs/attribution/LONGPATH-PROVENANCE.md`, cite `// From Longpath <path>:<line> [@bb9f675c]`.
  Inline `//` comments in ported logic are copied verbatim, including German ones; an English line may
  follow each, never replace it.
- Vendored code: the same commit adds its notice file to `packaging/third-party-licenses/`, its row to that
  folder's `README.md`, a `docs/attribution/VST3SDK-PROVENANCE.md`, and
  `python3 scripts/check-third-party-licenses.py` passes.
- Tests: read `docs/development/fast-test-loop.md` once. Build and run only the tests named in the task:
  `cmake --build build --target tst_x && ctest --test-dir build -R '^tst_x$' --output-on-failure`.
  Register with `nereus_add_test(tst_x ...)` in `tests/CMakeLists.txt`. Tests with timing use an injected
  clock or drive the logic directly, never wall-clock thresholds, unless labelled `REALTIME`.
- Before committing: `python3 scripts/verify-thetis-headers.py`,
  `python3 scripts/verify-inline-tag-preservation.py`, and `python3 scripts/check-new-ports.py` when a task
  ports.
- Windows and Linux code can't be built on this Mac. Keep logic in platform-free files the Mac tests
  cover; guard the rest, and say in the task report which lines no compiler has seen. CI checks them.
- Facts (SDK signatures, paths, enum values) come from the vendored SDK with a file:line cite, never from
  memory. A fact with no source stops the task.

## Corrections to the spec, found while planning

These replace what the spec says; the spec is amended in the same commit as this plan.

| Spec | What the code or SDK says | What this plan does |
|---|---|---|
| 7: the test plugin is the SDK's `again` sample | `samples/vst/again/CMakeLists.txt:9-11` returns early without VSTGUI, which we do not vendor. `samples/vst/adelay` has no VSTGUI. | The fixture is **`adelay`**, built in the test tree. Its delay parameter makes processing checkable sample by sample. |
| V6: a new NR stage in `WdspNoteNrCall` | The stage bits live twice: `src/core/wdsp_api.h:520-537` and `third_party/wdsp/src/dsplock.h:278`, guarded to stay equal. | Task 2 adds `WDSP_NR_STAGE_FX` to both, with a comment that this is NereusSDR's own stage. It was 0x4000 until main took that bit for a fourth NNR model (2026-12-22); it is 0x0800 now. |
| V10: "`nereusd --scan-plugins` or a small helper" | `nereus-audio-capture` is the precedent: its own executable, linked to `NereusCore`, copied into the app bundle's `Helpers/` (`CMakeLists.txt:2825`). | A helper, **`nereus-plugin-scan`**, built and bundled the same way. `nereusd` starts it too. |
| 4.3: plugin reset on NaN | VST3 `setActive` is not for the audio thread. The interface's `reset()` cannot be called there. | On NaN the DSP thread passes the block dry and raises a flag; the main thread resets the plugin (`setProcessing(false)`, `setActive(false/true)`, `setProcessing(true)`) and clears the bypass. |
| V6: bypass after a run of slow calls in a row | Measured while building Task 4: Clear averages 124.5 us per 64-sample block with spikes to 0.8-1.5 ms about one call in six. A per-call limit would bypass it for spikes it pays back at once. | The limit is on the mean over 94 calls (125 ms): 333 us, a quarter of a block. Spikes are forgiven; sustained load is not. Design V6 amended. Since 2026-12-23 a plugin running alone has 666 us. |
| 7: compare two WDSP channels sample for sample for A1 | Two channels started together may begin a few samples apart; a first run showed it. | A1 checks that a published plugin that is off is never called and the channel plays; that an idle slot leaves samples untouched, bit for bit, is tst_rx_plugin_slot's. |
| 4.5: the saved state is the plugin's own | A change made while no audio runs (FX off) reaches only the plugin's controller; the processor's state lacks it. | The saved state also carries each automatable parameter's value from the controller; restoring applies them. |
| 4.8: FX in a remote window | Remote control of plugins is phase 2 (spec 4.6). `RadioModel::m_role` tells a remote window apart (`RadioModel.cpp:13772`). | In phase 1 a remote window shows FX disabled, reason "Plugins can be chosen only on the computer running the Core." |

## Acceptance cases

| # | Case | Checked by |
|---|---|---|
| A1 | No plugin chosen: no scan at startup, no helper started, `processIq` output bit-identical to today. | Task 5 test |
| A2 | A slice with a plugin on: the plugin's output is what reaches `audioFrameReady`. | Task 5 test |
| A3 | A plugin's NaN or Inf never reaches `audioFrameReady`; that block is dry; the plugin is reset; FX shows the warning. | Tasks 4, 8 tests |
| A4 | A plugin over budget for the run of blocks is bypassed; FX shows the warning; turning FX off and on clears it. | Tasks 4, 8 tests |
| A5 | Swapping or removing a plugin while audio runs never frees it under the DSP thread. | Task 4 test (TSan in CI) |
| A6 | Plugin, on/off and state survive a restart; a missing plugin leaves the slot empty with no warning at startup. | Task 7 test |
| A7 | A plugin that crashes while loading breaks the scan entry, not the app. | Task 6 test |
| A8 | `adelay` loads, processes stereo at 48 kHz in 64-sample blocks, and its parameter change is heard in the next block. | Task 3 test |
| A9 | The plugin's own window opens and closes on macOS and Windows with a real plugin. | Task 10, by hand |
| A10 | No UI string, tooltip or release note says "VST". | Task 12 grep |

## Tasks

### Task 0: Vendor the VST 3 SDK

**Files:** `third_party/vst3sdk/` (new), `packaging/third-party-licenses/vst3sdk.txt`,
`packaging/third-party-licenses/README.md`, `docs/attribution/VST3SDK-PROVENANCE.md`, `CMakeLists.txt`.

1. Take the newest 3.8.x tag of `steinbergmedia/vst3sdk` and the commits its submodules `base`,
   `pluginterfaces` and `public.sdk` point at. Record all four SHAs in the provenance doc. No VSTGUI, no
   `doc`, no `vst3_doc` artwork (we use no logo).
2. Keep only what hosting needs: `pluginterfaces/`, `base/source`, `base/thread`, `public.sdk/source/common`,
   `public.sdk/source/vst/hosting`, `public.sdk/source/vst/moduleinfo`, `public.sdk/source/vst/utility`,
   `public.sdk/source/vst/vstpresetfile.*`, the SDK `LICENSE.txt`, and `samples/vst/adelay` for tests.
   List every kept path in the provenance doc.
3. CMake: an object library `vst3_hosting` (the SDK's hosting `.cpp` files, `module_mac.mm` on Apple,
   `module_win32.cpp` on Windows, `module_linux.cpp` on Linux), linked PRIVATE into `NereusCore`. Option
   `NEREUS_ENABLE_PLUGINS` (ON), which defines `HAVE_PLUGIN_HOST`. Check whether the SDK's own CMake can
   be used for this without dragging in VSTGUI; if not, list the sources by hand.
4. `check-third-party-licenses.py` passes.

**Test:** `cmake --build build --target NereusCore` on the Mac. Push and let CI build Windows and Linux.

### Task 1: Port the `AudioPlugin` interface from Longpath

**Files:** `src/core/plugins/AudioPlugin.h` (new), `docs/attribution/LONGPATH-PROVENANCE.md`.

1. Read Longpath `src/core/strip/AudioPlugin.h` at the pin `bb9f675c`.
2. Copy its banner byte for byte, then the Modification history (NereusSDR) block (2026-12-19, author,
   AI tooling).
3. Namespace `NereusSDR`. Keep every comment verbatim (German), each with an English line beneath.
4. Add `processStereo(float* left, float* right, int frames) noexcept`, `prefersMono() const`, and an
   identifier prefix rule (`vst3:<class id>`). Keep `processMono`.
5. `PluginHost` namespace functions stay declared here as in Longpath; their bodies come in Task 6.

**Test:** compiles; `check-new-ports.py` and the header check pass.

### Task 2: An NR stage bit for FX

**Files:** `src/core/wdsp_api.h`, `third_party/wdsp/src/dsplock.h`.

Add `WDSP_NR_STAGE_FX` (0x0800 since 2026-12-22, was 0x4000) beside `WDSP_NR_STAGE_MNR` in both, with the comment
"NereusSDR, after fexchange2: the receive plugin slot". Note in `dsplock.h` why ours differs from upstream.
Check whatever prints slow NR calls names the new bit.

**Test:** `tst_rx_channel_dfnr_lazy` still passes (it exercises the stage log).

### Task 3: `Vst3Plugin`, the VST3 backend

**Files:** `src/core/plugins/Vst3Plugin.{h,cpp}` (new), `src/core/plugins/PluginParamQueue.h` (new),
`tests/tst_vst3_plugin.cpp`, `tests/fixtures/` (adelay build rule).

1. Load with `VST3::Hosting::Module::create` (`public.sdk/source/vst/hosting/module.h`), create the
   component and controller from the factory, connect them (`connectionproxy.h`), with our
   `HostApplication` (`hostclasses.h`). Cite each SDK call by file:line.
2. `prepare(48000, 1024)`: `setBusArrangements` stereo in and out; if refused, mono in and out
   (`prefersMono()`); otherwise `prepare` fails and the slot stays empty (rule 2). `setupProcessing`
   (realtime, 32-bit float, max 1024), `setActive(true)`, `setProcessing(true)`.
3. `processStereo`: one preallocated `ProcessData` (`processdata.h`), `ParameterChanges` filled from a
   lock-free single-producer queue of edits from the main thread (`PluginParamQueue`), output parameter
   changes pushed to a second queue back to the main thread. No allocation per call.
4. Our `IComponentHandler`: `performEdit` from the plugin's window feeds the same queue.
5. `parameters()` from `IEditController::getParameterInfo`; values normalized 0 to 1 with the plugin's
   own display strings for the plain controls.
6. `saveState`/`restoreState`: component state then controller state, each length-prefixed, via the SDK's
   `MemoryStream`; restoring also calls `setComponentState` on the controller.
7. `latencyFrames()` from `getLatencySamples`.

**Test:** `tst_vst3_plugin` loads `adelay` built in the test tree: stereo prepare succeeds; a click
delayed by the parameter's time comes out at the right sample; a parameter change lands in the next block;
state round trip restores the parameter; a bad path returns null without a crash.

### Task 4: `RxPluginSlot`

**Files:** `src/core/plugins/RxPluginSlot.{h,cpp}` (new), `tests/tst_rx_plugin_slot.cpp`,
`tests/fakes/FakeAudioPlugin.h` (new).

Platform-free. One per `RxChannel`.

1. **Publish:** main thread hands over a prepared `std::unique_ptr<AudioPlugin>`; stored, pointer published
   (release), then `on` set. DSP reads `on`, then the pointer (acquire), as DFNR does
   (`RxChannel.h:1621-1639`).
2. **Retire:** main thread clears `on` and the pointer, notes the block counter, and frees the plugin only
   once the DSP thread's counter has moved past it (checked from a main-thread timer, never a wait on the
   DSP thread). A retired plugin's window is closed first.
3. **Process:** copy the block (preallocated), run the plugin, scan the output for non-finite values; if
   any, write the copy back (dry), set `needsReset`, count it.
4. **Timing:** elapsed time per call goes to `WdspNoteNrCall` with `WDSP_NR_STAGE_FX` and to the slot's
   overrun counter. Budget and run length are constants named in this file, set from measurements
   (step 6), each with a comment saying how it was measured.
5. **Bypass:** when the mean over a window of calls passes the budget (see the corrections table), `bypassed` is set with reason Overrun; NaN sets reason NotANumber.
   Bypassed means dry, and the plugin is not called. Turning the slot off clears it.
6. **Measure first:** before fixing the budget, time `adelay` and two real plugins on this Mac in a
   throwaway harness; record the numbers in the task report and in the constants' comments.

**Test:** `tst_rx_plugin_slot` with `FakeAudioPlugin` (scriptable: pass, gain, emit NaN, sleep by an
injected clock): A3, A4, publish then retire 10,000 times while a thread runs the process loop (A5; CI runs
it under TSan), mono fallback writes both sides.

### Task 5: Insert the slot into `RxChannel` (core RX path)

**Files:** `src/core/RxChannel.{h,cpp}`, `tests/tst_rx_channel_plugin_insert.cpp`.

1. Member `RxPluginSlot m_pluginSlot;` and a public accessor for `RadioModel` on the main thread.
2. In `processIq`, after the `HAVE_MNR` block (`RxChannel.cpp:3268-3280`) and before the TCI tap comment
   (`RxChannel.cpp:3282`), under `#ifdef HAVE_PLUGIN_HOST`: `m_pluginSlot.process(outI, outQ, postCount)`.
   Comment the place in the same style as the DFNR and MNR blocks.
3. Signals queued to the main thread when the slot bypasses or needs a reset, raised from atomics polled
   on the main thread (the DSP thread emits nothing new).

**Test:** `tst_rx_channel_plugin_insert`, built like `tst_rx_channel_dfnr_lazy`: A1 (no plugin, output
identical to a channel without the slot), A2 (a gain-of-0.5 fake halves what `audioFrameReady` carries).

### Task 6: Scan helper and `PluginHost`

**Files:** `src/plugin_scan_main.cpp` (new), `src/core/plugins/PluginScan.{h,cpp}` (new),
`src/core/plugins/PluginHost.cpp` (new), `CMakeLists.txt`, `tests/tst_plugin_scan.cpp`,
`tests/fixtures/crash_on_load/` (a module whose `GetPluginFactory` aborts).

1. `nereus-plugin-scan [--extra <folder>]`: paths from `VST3::Hosting::Module::getModulePaths` plus the
   extra folder; for each, read `moduleinfo.json` when the bundle has one (`moduleinfoparser.h`), else
   load the module and list its audio effect classes. One JSON line per module on stdout: identifier,
   name, vendor, path, or an error. A module that crashes the helper is recorded by the parent as failed
   and the scan restarts after it.
2. Built like `nereus-audio-capture`: links `NereusCore`, copied into `Helpers/` on macOS, next to the
   executable elsewhere, started by both the desktop app and `nereusd`.
3. `PluginHost::scan()` runs it with `QProcess` and a timeout, caches the list in `AppSettings`
   (`PluginScanCache`, with each module's modification time so unchanged modules are not rescanned).
   `PluginHost::load(id)` finds the path in the cache and returns a prepared `Vst3Plugin` or null.
   `PluginHost::available()` is true when built with `HAVE_PLUGIN_HOST`.
4. Nothing calls `scan()` at startup (A1).

**Test:** `tst_plugin_scan`: a folder with `adelay` and the crash fixture lists `adelay` and reports the
crash fixture as failed (A7); the cache skips an unchanged module.

### Task 7: Slice settings and `RadioModel` wiring

**Files:** `src/models/SliceModel.{h,cpp}`, `src/models/RadioModel.{h,cpp}`,
`tests/tst_slice_rx_plugin_settings.cpp`, `tests/tst_radio_model_rx_plugin.cpp`.

1. `SliceModel` properties `rxPluginId`, `rxPluginOn`, `rxPluginState` with change signals; keys
   `RxPluginId`, `RxPluginOn`, `RxPluginState` saved and restored beside `DfnrAttenLimit`
   (`SliceModel.cpp:3977-3978`, `SliceModel.cpp:4379-4384`).
2. `RadioModel`, on the main thread, as DFNR's tuning is wired (`RadioModel.cpp:27891-27900`, through
   `m_wdspEngine->rxChannel(slice->sliceIndex())`): loads with `PluginHost::load`, restores state,
   publishes into the channel's slot; on `rxPluginOn` toggles the slot; saves the plugin's state on change
   (debounced, with `scheduleSettingsSave`).
3. A slice's plugin status for the GUI: `None`, `Off`, `On`, `Bypassed(reason)`, `NotInstalled`, and
   `pluginCannotRunReason()` (no host in this build; remote window in phase 1, see the corrections table).
4. Reset after NaN, on the main thread, then clears the bypass.

**Test:** settings round trip; missing plugin gives `NotInstalled` with no warning logged at startup (A6);
a fake plugin's NaN leads to a reset and `On` again.

### Task 8: FX button, panel and chooser

**Files:** `src/gui/widgets/VfoWidget.{h,cpp}`, `src/gui/plugins/PluginChooserDialog.{h,cpp}` (new),
`src/gui/plugins/PluginParamControls.{h,cpp}` (new), `tests/tst_vfo_fx_button.cpp`.

1. `m_fxBtn = makeToggle("FX")` at `dspGrid->addWidget(m_fxBtn, 2, 3)`, after RXL
   (`VfoWidget.cpp:2363`). Not part of the NR group.
2. States, clicks and tooltips exactly as spec 4.8's table. Warning colour from the existing style
   constants (no new colour).
3. Right-click: `showFxPopup` built on `DspParamPopup`, as `showDfnrPopup` is (`VfoWidget.cpp:5701-5725`):
   plugin name and maker, Change, one control per parameter (`PluginParamControls`), latency in ms, Open
   window (local Core and `hasEditor()` only).
4. Chooser: name and maker list with a search box; the scan runs the first time it opens, with a
   "Looking for plugins..." line while it runs.
5. A remote window: disabled with the reason (corrections table).

**Test:** offscreen with a fake host: each row of the 4.8 table (look, left-click, right-click); the
chooser lists the fake scan; no "VST" in any string (A10 for this file).

### Task 9: Setup page

**Files:** `src/gui/setup/DspSetupPages.cpp` (the `NrAnfSetupPage` tabs, `DspSetupPages.h:214-228`).

A "Plugins" sub-tab: the extra plugin folder (folder picker, saved as `PluginExtraFolder`), Rescan, and
the list of found and failed plugins with the failure reason. Text: "Plugins in the standard plugin
folders, or this folder."

**Test:** extend `tst_vfo_fx_button` or add `tst_setup_plugins_tab`: folder saved, Rescan calls the host.

### Task 10: The plugin's own window (macOS, Windows)

**Files:** `src/core/plugins/IPluginEditorHost.h` (new), `src/gui/plugins/PluginEditorWindow.{h,cpp}`,
`src/gui/plugins/PluginEditorWindowMac.mm` (new), `src/gui/plugins/PluginEditorWindowWin.cpp` (new).

1. `IPluginEditorHost` in core: open and close a window for a plugin by slice. `RadioModel` holds a
   pointer set by `MainWindow`, null in `nereusd`.
2. A native top-level window (not a Qt child): `NSWindow` content view on macOS, an `HWND` on Windows.
   `IPlugView::attached` with `kPlatformTypeNSView` / `kPlatformTypeHWND`; our `IPlugFrame` handles
   `resizeView`. Closing removes the view (`removed`) before the window goes.
3. Closed when the plugin is retired, the slice goes away or the app quits.

**Test:** by hand (A9) with a real plugin on this Mac and on a Windows machine with `Clear.vst3`; note the
results in the PR. `adelay` has no view, so `hasEditor()` false is covered by Task 3's test.

### Task 11: Linux window

**Files:** `src/gui/plugins/PluginEditorWindowLinux.cpp` (new).

X11 embedding (`kPlatformTypeX11EmbedWindowID`) and the host run loop the SDK expects on Linux
(`Steinberg::Linux::IRunLoop`, cite its header). On Wayland without XWayland, Open window is disabled with
the reason. CI builds it; a hand check on a Linux desktop is noted in the PR.

### Task 12: Notices, docs, final checks

1. About box: the SDK listed with the other libraries, by licence and copyright holder.
2. CHANGELOG entry in plain words (A10).
3. `grep -rniw "vst" src/gui resources` finds no user-visible string (A10); code identifiers are fine.
4. Run the tests named in Tasks 2 to 9 together; then mark the PR ready so the full suite runs on GitHub.
5. PR description: flags the core RX path, lists which Windows and Linux lines no local compiler saw, and
   the A9 hand checks.

## After phase 1

Each gets its own plan from the spec's section 6:

- **Phase 2, remote:** built 2026-12-21 on `feature/rx-plugins-remote` for the desktop's remote window
  (spec 4.6 says how; `tst_rx_plugins_station` covers it end to end). `nereusd`'s install carries the scan
  helper. The phone followed on 2026-12-22 (`feature/rx-plugins-ios`).
  Left: plugins on `nereusd` on a real Linux Core.
- **Phase 3, isolation:** plugins in a helper process with a shared-memory ring.
- **Phase 4, more:** several slots per slice, Longpath's Audio Unit backend on the Mac, CLAP.
