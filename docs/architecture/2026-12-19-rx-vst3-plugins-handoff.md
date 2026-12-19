# Receive plugins: handoff to a Windows session

Written 2026-12-19 on the Mac, for a Claude Code session on Windows that picks
this work up. Read this first, then the design and plan beside it:

- [2026-12-19-rx-vst3-plugins-design.md](2026-12-19-rx-vst3-plugins-design.md) (approved)
- [2026-12-19-rx-vst3-plugins-plan.md](2026-12-19-rx-vst3-plugins-plan.md) (Tasks 0–12, all done)
- `CLAUDE.md`, `docs/development/fast-test-loop.md`, `docs/attribution/HOW-TO-PORT.md`

## Where the code is

- Branch **`feature/rx-plugins`** on the maintainer's fork,
  `https://github.com/funsutton/NereusSDR.git`. It is based on `origin/main`
  `d1095bace` and holds only this feature's commits.
- Fetch it: `git fetch https://github.com/funsutton/NereusSDR.git feature/rx-plugins`,
  or add the fork as a remote named `fork` and fetch from that.
- The tip when this was written is the commit that adds this file. The two
  before it are Windows fixes: `68b743694` (signal exports) and `05902cc56`
  (the timing test's path list). See "Already fixed" below. **A Windows build
  from before `68b743694` has the export bug.**
- No pull request has been opened.

## The problem to solve

The maintainer tried their plugin `Clear.vst3` (Antinode Audio, a noise
remover) and it "didn't quite work on the core". No more detail was given.
Nothing on the Mac logged a plugin attempt, so it most likely happened on
Windows, or on another clone. **Start by asking the maintainer exactly what
they saw**: which machine ran the Core, which build (commit), whether the FX
button showed, what the FX tooltip said, and whether the chooser listed Clear.

Their Windows copy of Clear is the old single-file VST3 format: one 64-bit DLL
named `Clear.vst3`, not a bundle folder. The SDK loads that with `LoadLibraryW`
(`third_party/vst3sdk/public.sdk/source/vst/hosting/module_win32.cpp:196-215`),
and our scan accepts single files too (`src/core/plugins/PluginScan.cpp:86`).

## Decisions already made (do not re-ask)

The maintainer has answered all of these:

| Question | Answer |
| --- | --- |
| Where plugins run | In the Core, at `RxChannel::processIq` after DFNR/MNR, before the TCI tap |
| UI placement | An **FX** button in the VFO flag's DSP grid, row 2 after RXL; right-click opens its panel |
| A plugin that is too slow | Bypass it and say so (FX turns amber, tooltip gives the reason) |
| Slots | One per slice, including diversity and multi-RX |
| Naming | Plain words only: "FX", "plugin". No "VST" anywhere user-facing (UI, CHANGELOG, release notes). Code and dev docs may say VST3 |
| Remote control of plugin knobs | Phase 2. Phase 1 is local only |

The maintainer also said to work through tasks without asking at each step.

## Things that are expected, not bugs

- **Remote Core.** Phase 1 only works when the Core runs inside the desktop
  app. A window connected to a remote Core, or to `nereusd`, shows FX disabled
  with the reason. `nereusd` doesn't ship the scan helper. If "on the core"
  meant a remote or headless Core, this is the cause. Remote plugin controls
  are phase 2 in the design.
- **Nothing scans at startup.** The first scan runs when the chooser or
  Setup → NR/ANF → Plugins opens. Results are cached.
- **The plugin's own window opens only locally**, as a separate native window.

## Already fixed: signal exports on Windows (`68b743694`)

`PluginCatalog` (`src/core/plugins/PluginHost.h`) and `RxPluginController`
(`src/models/RxPluginController.h`) lacked `NEREUS_CORE_EXPORT`. On Windows,
NereusCore and the GUI are separate DLLs, and MinGW gives the GUI an import
thunk instead of the signal's address (CONTRIBUTING.md, "Windows DLL
Boundaries"). The symptoms were:

- the chooser and Setup's Rescan never heard that a scan finished, so the list
  stayed empty or stuck,
- plugin windows didn't close when the plugin changed.

`scripts/verify-dll-signal-exports.py` caught it and now passes. Mac tests
still pass. **Not yet built on Windows.**

`05902cc56` also fixes the timing test's plugin list: it was split
on `:`, which breaks Windows paths, and now uses the platform's path list
separator (`;` on Windows).

## What has and hasn't been checked

Checked on the Mac (Apple Silicon, RelWithDebInfo):

- All new tests pass: `tst_vst3_plugin`, `tst_rx_plugin_slot`,
  `tst_rx_channel_plugin_insert`, `tst_plugin_scan`, `tst_rx_plugin_controller`,
  `tst_vfo_fx_button`, `tst_wdsp_slow_nr_calls`, plus `tst_mirror_schema`,
  `tst_core_has_no_gui_includes`, and the DFNR tests.
- The scan helper lists the Mac build of Clear as
  `vst3:ABCDEF019182FAEB5370746E636C6572`, vendor Antinode Audio.
- A scratch harness loaded Clear, prepared it at 48 kHz stereo, and opened and
  closed its 824 × 548 editor cleanly.
- Clear exposes these parameters: Ambience Gain/Solo/Mute/Diff, Voice
  Gain/Solo/Mute/Diff, Voice Reverb Gain/Solo/Mute/Diff, Mono or Stereo,
  EcoMode, MiniMode. Its three wheels are the three Gain parameters.
- Clear's timing per 64-sample block on the Mac: mean 124.5 µs, median 0.8 µs,
  p99 about 770 µs, max up to 1.5 ms. It works in bursts.

Never compiled or run:

- **Any Windows-only code**: `module_win32.cpp`, `threadchecker_win32.cpp`, the
  `Q_OS_WIN` parts of `Vst3Plugin.cpp` and `PluginHost.cpp`, and
  `src/gui/plugins/PluginEditorWindowWin.cpp`. Same for the Linux files.
- Clear on Windows, a live radio run with a plugin, and
  `scripts/verify-inline-tag-preservation.py` (it needs `../Thetis`).

## How to troubleshoot on Windows

Work in this order. Each step rules out a layer.

1. **The build.** Confirm the build is from `feature/rx-plugins` at or after
   `68b743694`, configured with `NEREUS_ENABLE_PLUGINS=ON` (the default), and
   that `nereus-plugin-scan.exe` sits next to `NereusSDR.exe`. CMake copies it
   there after build (`CMakeLists.txt`, the `nereus-plugin-scan` block). The
   app looks only there (`src/core/plugins/PluginHost.cpp:42-43`). If it's
   missing, the log says "the plugin scan helper is missing".
   - CI's Windows leg uses Qt 6.8 `win64_mingw` with MinGW 13.1 and Ninja
     (`.github/workflows/ci.yml`, "Install Qt (Windows)"). The SDK is linked
     with `shell32` and `ole32` because MinGW ignores the SDK's `#pragma comment`.
2. **The scan helper by hand.** Run these from the build folder:
   - `nereus-plugin-scan.exe --list` prints one `{"module": "<path>"}` line per
     plugin found in `C:\Program Files\Common Files\VST3`, the per-user common
     folder and the app's `VST3` folder.
   - `nereus-plugin-scan.exe --list --no-standard --extra "<folder>"` scans only
     the folder you name.
   - `nereus-plugin-scan.exe --describe "<path to Clear.vst3>"` prints
     `{"identifier": "vst3:…", "name": …, "vendor": …, "path": …}`, or
     `{"error": "…"}`. A `LoadLibraryW failed …` error carries the Windows
     reason (for example a missing runtime DLL, or a 32-bit plugin).
3. **The log.** Settings and logs live in `%LOCALAPPDATA%\NereusSDR\` (Qt's
   `GenericConfigLocation` plus `NereusSDR`, `src/core/AppSettings.cpp:185-206`).
   `nereussdr.log` points at the current log. The category is `nereus.plugins`
   (`src/core/plugins/PluginLog.cpp`), on at info level by default. For more,
   start the app with `QT_LOGGING_RULES=nereus.plugins.debug=true`. Messages
   to look for: "did not load:", "not usable:", "refused", "has no audio
   output", "takes neither stereo nor mono", "would not start processing",
   "plugin output was not a number; reset", "saved state not taken by".
4. **Settings.** In `NereusSDR.settings`:
   - `PluginScanCache` is the cached catalog (keyed by module modification
     time). Delete it to force a fresh scan.
   - `PluginExtraFolder` is the extra folder from Setup → NR/ANF → Plugins.
   - `Slice<N>/RxPluginId`, `Slice<N>/RxPluginOn` ("True"/"False") and
     `Slice<N>/RxPluginState` (base64) are each slice's choice. A bad saved
     state is a possible cause; clear `RxPluginState` to test without it.
5. **The FX button's status.** The tooltip text comes from
   `SliceModel::RxPluginStatus` (`src/models/SliceModel.h`): None, Off, On,
   Bypassed (with the reason), NotInstalled, Unavailable. Bypassed for "too
   slow" means the 125 ms mean went over 333 µs per block
   (`src/core/plugins/RxPluginSlot.h`: `kBudgetNs`, `kWindowBlocks`). Clear
   averaged 124.5 µs on the Mac; a slower Windows machine could cross the
   line. To measure, run `tst_vst3_plugin timesPluginsPerBlock` with
   `NEREUS_PLUGIN_TIMING` set to the plugin's path (several paths are separated
   by `;` on Windows; see the timing case in `tests/tst_vst3_plugin.cpp`). Don't
   change the budget without the maintainer: it's a DSP parameter.
6. **Audio but no effect.** Check that the plugin got stereo or mono buses
   (`Vst3Plugin.cpp`, bus arrangement), that it's processing (`setProcessing`),
   and that its parameters aren't at a bypass value. Clear has Solo and Mute
   parameters that can silence or pass audio unchanged.
7. **The plugin's own window.** `PluginEditorWindowWin.cpp` creates a Win32
   window; `Vst3Plugin.cpp` attaches the plugin's view to it as
   `kPlatformTypeHWND` (`Vst3Plugin.cpp:103`). Watch for HiDPI
   scaling (`IPlugViewContentScaleSupport`) and resize requests through
   `IPlugFrame::resizeView`.

When a cause is found, write a failing test first where possible. The tests
use the SDK's `adelay` sample, built into `build/tests/vst3` by
`tests/plugins/CMakeLists.txt`, and the fake in `tests/fakes/FakeAudioPlugin.h`.

## Building and testing on Windows

Follow `docs/development/fast-test-loop.md`: build only the tests for changed
code. The plugin tests are listed above. Also run
`python scripts/verify-dll-signal-exports.py`,
`python scripts/check-third-party-licenses.py` and
`python scripts/check-new-ports.py` before committing.

## How the maintainer wants branches handled

These are the maintainer's standing rules from the Mac sessions:

- Each feature or fix goes in its own git worktree from the base it needs.
  Don't switch branches, stash, or commit in the maintainer's main checkout.
- Commit on `feature/rx-plugins` (or a fix branch from it), check
  `git log origin/main..HEAD` shows only this feature's commits, and push only
  those to the fork.
- Then apply the changes uncommitted to the main checkout and rebuild it, so
  the maintainer's everyday build has them.
- Ask before opening a pull request.

## File map

| Area | Files |
| --- | --- |
| SDK (vendored, MIT) | `third_party/vst3sdk/` with `VERSION.txt`; `docs/attribution/VST3SDK-PROVENANCE.md`; `packaging/third-party-licenses/vst3sdk.txt` |
| Interface (Longpath port) | `src/core/plugins/AudioPlugin.h`; row in `docs/attribution/LONGPATH-PROVENANCE.md` |
| VST3 host | `src/core/plugins/Vst3Plugin.{h,cpp}`, `PluginLog.{h,cpp}` |
| Real-time slot | `src/core/plugins/RxPluginSlot.{h,cpp}`; used in `src/core/RxChannel.{h,cpp}` after MNR |
| Scan | `src/core/plugins/PluginScan.{h,cpp}`, `PluginHost.{h,cpp}`, `src/plugin_scan_main.cpp` |
| Slice and controller | `src/models/SliceModel.{h,cpp}` (RxPlugin* fields), `src/models/RxPluginController.{h,cpp}`, wiring in `src/models/RadioModel.cpp` |
| GUI | `src/gui/plugins/` (FxPanel, PluginChooserDialog, PluginWindows, PluginEditorWindow{Mac.mm,Win.cpp,Linux.cpp}); FX button in `src/gui/widgets/VfoWidget.cpp`; Plugins tab in `src/gui/setup/DspSetupPages.cpp` |
| Timing tag | `WDSP_NR_STAGE_FX` in `src/core/wdsp_api.h` and `third_party/wdsp/src/dsplock.h` |
| Tests | `tests/tst_vst3_plugin.cpp`, `tst_rx_plugin_slot.cpp`, `tst_rx_channel_plugin_insert.cpp`, `tst_plugin_scan.cpp`, `tst_rx_plugin_controller.cpp`, `tst_vfo_fx_button.cpp`; `tests/plugins/`; `tests/fakes/FakeAudioPlugin.h` |
