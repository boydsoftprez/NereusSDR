# Receive plugins: handoff to a Windows session

Written 2026-12-19 on the Mac, for a Claude Code session on Windows that picks
this work up, and updated from both machines since. **Start with "Where things stand" below**; the
sections after it are a record, newest first. In them "the maintainer" is this branch's author, not
upstream's. Read this first, then the design and plan beside it:

- [2026-12-19-rx-vst3-plugins-design.md](2026-12-19-rx-vst3-plugins-design.md) (approved)
- [2026-12-19-rx-vst3-plugins-plan.md](2026-12-19-rx-vst3-plugins-plan.md) (Tasks 0–12, all done)
- `CLAUDE.md`, `docs/development/fast-test-loop.md`, `docs/attribution/HOW-TO-PORT.md`

## Where things stand (Windows, 2026-12-23)

**PR 923** (`boydsoftprez/NereusSDR`) is open, from **`feature/rx-plugins-ios`** on the fork. It holds everything:
phase 1, phase 2 and the iPhone and iPad part. Work on that branch; `feature/rx-plugins` and
`feature/rx-plugins-remote` are older. The last code change is **`5fb79f986`** (the scaled limit, below). It awaits
the upstream maintainer's review, and that limit needs their yes. Read the PR's checks for CI: the Mac, Linux and
iOS jobs were still running on `5fb79f986` when this was written.

**On Windows:** the branch merged with `main` at `22ed7d4b4` (no conflicts) builds, and the plugin tests pass. The
headless Core and the desktop app from that build both run on the radio.

| Question left open below | Answer now |
| --- | --- |
| Does the merge with WDSP 2.2.0 build on Windows? | Yes. `tst_wdsp_recovery`, from `main`, did not link (WDSP twice, in NereusCore and `wdsp_static`); last tried at `be73b32f9`. Linux is left to CI |
| Does FX work from a real iPhone? | Yes, on 2026-12-22 against the Windows Core: it scanned, chose Clear, stayed connected through an 11.8 s load, and sent 172 control moves and 11 on/off switches in 7 minutes. The Core's log can't say how the app looked. An iPad has not been tried |
| Does FX work from the Mac with `caf5f2d1b`? | Yes, the same evening: chose Clear, 82 control moves, no bypass logged in that Core's run |
| Is Clear still bypassed? | Not since the limit scaled: over 10 minutes alone on the i5-14500T, no bypass |

**Still open, most useful first:**

1. **Every Windows result with Clear since 2026-12-21 is from a different build** in `C:\VST Plugins`; Antinode's own
   is no longer installed. The author has been asked to install it, clear the extra folder and rescan. It matters for
   the limit: Antinode's own averaged 134-137 µs on this PC in the timing test on 2026-12-20, against 333-450 µs for
   that build in the app. The two were not measured the same way, so measure Antinode's in the app.
2. **Clear sometimes takes 112-113 s to load** (twice: the Core on 2026-12-22, the app on 2026-12-23), at full CPU in
   its own startup code. Seen only with the build above; not explained. Remote clients wait 90 s at most, so such a load may drop them; not seen yet.
3. The new limit with a heavy NR model on, and with Clear on two slices.
4. Transmit pressed during Clear's load is refused; GOTT loads at connect. No log shows either.
5. Two installed files with one plugin id: which wins is still not decided.

**Learned on Windows:**

- Stop a headless Core with `nereusd ... release` (same `--profile`, `--config` and `--security-dir` as it was
  started with). Closing its console window left the ANAN reporting "in use", and the next Core then waits for it
  without saying so in the log. A power cycle, or a Protocol 1 stop, frees it.
- Run `tst_rx_plugin_controller`, `tst_rx_plugins_station` and `tst_rx_plugin_restore_at_connect` one after another.
  They share the test settings folder, so side by side one can find another's `plugin-starting` file and skip the
  plugin.

## The too-slow limit scales (Windows, 2026-12-23)

- **Why:** a tester's Xeon W-2223 bypassed Clear at a mean of 334 and 342 µs, and this branch's author's i5-14500T
  at 450 and 333 µs, one plugin running each time, against a limit of 333 µs. The i5 ran the copy of Clear in
  `C:\VST Plugins`, not Antinode's install; the tester's copy is not known.
- **Now:** a plugin running alone may use 666 µs (`RxPluginSlot::kSoleBudgetNs`, half a block). With two or
  more running, each has 333 µs as before. `RxPluginController::shareBudget` counts the plugins that are on
  and not bypassed. The three-windows rule is unchanged.
- **Log fix:** turning FX off after a bypass logged `plugin bypassed: too slow` every 50 ms until FX was
  turned on again. It is logged once now, with the limit that applied.
- **On the radio:** this branch's author ran Clear alone on the i5-14500T and it works: over 10 minutes
  in the log without a bypass, where the night before the first came within 40 seconds.
- **Seen again:** that copy of Clear took 113 s to load, all of it in its own startup code; most loads take
  0.5-17 s. A remote client waits 90 s at most.
- **It is a DSP limit, so it needs review.** Not known to have been tried: Clear alone with a heavy NR
  model on, and Clear on two slices (each still has 333 µs, so a slower PC may bypass both).

## FX on the iPhone (Mac, 2026-12-22)

On its own branch, **`feature/rx-plugins-ios`**, on top of `feature/rx-plugins-remote`. The Core needs only
the latter. Code: `RxPlugins.swift` (NereusMirror), `FxModel.swift` and `FxSection.swift` (NereusApp/Main).
A long plugin start is waited for (`StationSession.setCoreBusy`) and no key is sent meanwhile
(`PttController.setCoreLoading`).

Tested in the simulator against a stand-in Core (`UITestFx`; launch arguments `-NereusShowBand
-NereusFlagsOnBand -NereusBandMenuFixture -NereusFxFixture`). (Since run on a
real iPhone against the Windows Core, with Clear; see the top. Not on an iPad.)

## Main merged, and two fixes (Mac, later on 2026-12-22)

The maintainer confirmed on their radio that Clear no longer drops out (`caf5f2d1b`).

- **`origin/main` is merged** (`b0d7e23b0`, with WDSP 2.2.0). Main had given a fourth NNR model the bit
  `WDSP_NR_STAGE_FX` used, so FX is now `0x0800`. The link has 251 commands.
- **A plugin that crashes the app while it starts** is skipped at the next run (`PluginLoadGuard`), and FX
  says so until it is chosen again. The file `plugin-starting` beside the settings is the marker; the
  skipped ids are in `RxPluginsSkipped`. Killing the app during a slow load counts too.
- **No key while a plugin starts**, nor for half a second after (`RxPluginController::holdsTransmit`). This
  is in `RadioModel`'s MOX check and the CW keyer gate; a remote window also refuses at once.
- **Fixed:** moving a control sent the whole plugin list again, because the `rxPlugins` properties shared
  one change signal.
- `tst_link_conformance_session` runs its fixtures in parts: run `_part2` and `_part3` as well. The
  `rxPlugins` fixture had never run until this merge.

**To check on Windows:** load GOTT and Clear, and press transmit during Clear's load. (The Windows build
has since been made; see the top.)

## Phase 2 on Windows (2026-12-22)

Branch: `feature/rx-plugins-remote`. The code tip is **`77b6ceb19`**: `ff945034f` (phase 2) →
`caf5f2d1b` (one stalled call no longer bypasses a plugin) → `77b6ceb19` (the GOTT crash fix below).
A commit updating this file follows. (PR 923 has been opened since.)

### The GOTT crash, fixed in `77b6ceb19`

- **Seen:** the desktop app crashed at connect, twice (2026-12-21, 09:48 and 09:49). The maintainer
  took it for Clear. Slice A's saved plugin was in fact LSP's GOTT Compressor LeftRight
  (`vst3:647370206763316C722020206E67636C`), so each launch loaded it and crashed again.
- **Cause:** `loadNow` called `restoreState()` before `prepare()`. GOTT then divides by zero in its own
  `lsp::dspu::Delay::set_delay`, called from `gott_compressor::update_settings`. Reproduced under gdb
  with the slice's saved state, at the offset Windows recorded.
- **Fix:** `RxPluginController::prepareWithState` prepares first, then restores. In the test harness GOTT
  with that same state then loads and runs (mean 67 µs per block). Test:
  `savedSettingsArriveAfterThePluginIsPrepared` in `tst_rx_plugin_controller`.
- **Not known:** how GOTT got onto slice A; no log shows it being chosen.
- **Fixed since** (see above); this was the state then: a plugin that crashes while loading takes the whole Core down, at every connect, until
  its `RxPluginId` is removed from the settings. Nothing remembers a load that never finished. A guard for that
  changes behavior, so ask the maintainer.

### First run with the Mac as the remote window

From the Windows Core's log, 2026-12-21 23:57 to 00:29. This Core did not have `caf5f2d1b` yet.

| Question | What the log shows |
| --- | --- |
| Does choosing from the Mac pick the right plugin? | Yes: `rxPlugins.choose` at 23:58:19 loaded Clear, by its own id |
| Does the session survive the load? | Yes. The load took 7.8 s with an 8.1 s gap in control messages, and the peer stayed attached until the app closed at 00:27 |
| Does receive audio pause meanwhile? | Not at the source: the Core's audio frame count kept pace with the clock across the load. What the Mac played was not checked |
| Do the controls work from the Mac? | The Core accepted all 134 `rxPlugins.setParameter` commands it was sent |
| Did Clear keep stopping? | FX was switched 16 times in the half hour, often off and on within a second. That fits the bypass `caf5f2d1b` addresses, but this Core did not log bypasses |

**Which Clear that was.** That run loaded `C:/VST Plugins/Clear.vst3`, a different build of Clear
(see "Back from Windows"), not the official install. On 2026-12-22 the official `Clear.vst3` was no
longer in `C:\Program Files\Common Files\VST3` (its `voiceclarity*.dll` files still were), and
`PluginExtraFolder` still named `C:/VST Plugins`, so the catalog held only that build. Treat that
run's bypasses and stability as evidence about that build. The maintainer needs to reinstall the official
Clear and clear the extra folder before results about Clear count. Don't add code specific to that build.

### Checked, and still to check

- With `caf5f2d1b` and `77b6ceb19` together, in the worktree and in the maintainer's build:
  `tst_rx_plugin_slot` 9, `tst_rx_plugin_controller` 11, `tst_rx_channel_plugin_insert` 4,
  `tst_rx_plugins_station` 7, `tst_rx_plugin_restore_at_connect` 3, all passing.
- **Not confirmed on a radio yet:** `caf5f2d1b` (look for `plugin bypassed: too slow` in the log if Clear
  stops), and GOTT loading at connect. The Core in the run above was built with the GOTT fix, but no log
  shows GOTT loading since.
- **Not checked:** the Mac's `FX…` during a load, Clear's own words for its values on the Mac, a wheel moved
  in Clear's window on the Core reaching the Mac, and the iOS link tests.
- The scan helper crashed once, at 23:56:38 on 2026-12-21 (access violation, module unknown). The app is
  built to survive that; which plugin it was reading isn't known.

### Merging into a newer `main`

The maintainer's Windows `main` is ahead of this branch's base. Phase 2 conflicted there in four files;
all were resolved by keeping both sides: the history blocks in `StationClient.cpp` and `StationServer.cpp`,
`CHANGELOG.md`, and `LinkConformanceControlTests.swift`, where the command count becomes **250** (that
main's 245 plus the five `rxPlugins.*`), not 249. Expect the same when this branch meets `origin/main`.

## Phase 2, from the Mac (2026-12-21)

FX now works in a remote window: it runs the plugins on the Core. This is on its own branch,
**`feature/rx-plugins-remote`**, on top of `feature/rx-plugins`. **Both computers need a build of it**:
against an older Core the window's FX stays disabled and says the Core may need updating.

**To do on Windows (the Core):** build this branch in the desktop app there, then from the Mac's remote
window press FX and choose Clear. What to look for (written before the first run; results are in
"Phase 2 on Windows" above):

- The Core stops answering for the 10 to 27 s Clear takes. The Mac's FX should read `FX…`, and the
  session should survive (`RxPluginsFacade::coreIsLoading`, `StationClient::onHeartbeatTick`). Whether
  receive audio pauses meanwhile is unknown.
- The three Gain controls move from the Mac, with Clear's own words for the value.
- Moving a wheel in Clear's own window on the Core moves the Mac's slider within a second.

**Known gap:** a key pressed in a remote window while the Core is loading a plugin reaches the radio only
when the load ends, followed at once by its release. Fixed since, in `be73b32f9`: such a key is refused.

How it works: design 4.6, and the station link document (sections 6.3, 7.1 and 9). Code:
`src/core/session/RxPluginsFacade.*`, `handleRxPlugins` in `SessionCommandDispatcher.cpp`, the remote side
of `src/models/RxPluginController.*`, `src/core/plugins/PluginListSource.*`. Test: `tst_rx_plugins_station`.

Also changed: a plugin file may take 60 s to read in a scan (was 20 s; Clear took 25 s on Windows).

## Back from Windows (2026-12-20, updated 2026-12-21)

### What the maintainer saw

Grok built the branch on Windows the night before. Clear never loaded. After
the fixes below, Clear loaded and ran on a live radio, but:

1. the window froze for a long time while it loaded, and
2. after a relaunch FX said On, but Clear was not actually loaded.

After `c094aa13a` they saw no loading notice, only the freeze. A screenshot
taken during the freeze showed FX reading `FX…`, so the notice was drawn
but too small to notice. That led to the overlay in `c2a7b0a26`.

### What was wrong, and what is fixed

| Problem | Cause | Fix |
| --- | --- | --- |
| "signal not found in PluginCatalog / RxPluginController" in Grok's log | Grok's build came from before `68b743694` (the export fix). Grok had merged the branch at `5cb4d6f76` | Built from the branch tip. No code change |
| `nereus-plugin-scan.exe` was not built by a fresh configure | `CMakeLists.txt` tested `NEREUS_ENABLE_PLUGINS` in the scan helper block about 600 lines before `option()` declared it | **`b53db22ce`**: the `option()` moved above the helper block (Grok found it; committed here) |
| Clear crashed the scan helper ("This plugin stopped while it was being read.") | The copy in `C:\VST Plugins` was a different build, not Antinode's install. It isn't one to add support for | The maintainer installed Antinode's official Clear into `C:\Program Files\Common Files\VST3`. No code change |
| After a relaunch, slice A's saved plugin was never loaded, though FX said On | `RadioModel::activateSliceChannel` loads a slice's plugin at its end, but returns early when the channel is already active. Slice A's channel is activated earlier, in `connectToRadio`'s WDSP-ready handler. FX said On because `RxPluginController::updateStatus` reports the saved choice while a slice has no channel | **`c094aa13a`**: that handler now queues `applyToChannel` for slice A. New test `tests/tst_rx_plugin_restore_at_connect.cpp` (failed before the fix) |
| The window froze while Clear loaded | Loading runs on the GUI thread (VST 3 tags `initialize`, `setActive` and the rest `[UI-thread]`). Clear's load took 9.9 s in-process. The scan helper's `--describe`, which only loads the DLL and reads its factory and never calls `initialize`, took 25 s. So nearly all the time is in Clear's own DLL startup (`LoadLibrary`/`InitDll`/`GetPluginFactory`), not in our code. TDR Nova's describe takes 0.14 s | **`c094aa13a`**, the maintainer's choice ("loading notice only"): a new status `RxPluginStatus::Loading`. FX reads `FX…` with a tooltip saying the window may not respond, and the load starts `kLoadStartDelayMs` (50 ms; 250 ms since phase 2) later so the window redraws first. A load overtaken by another choice or a clear is dropped (a generation counter in `RxPluginController::Entry`). Each load's time is logged: `slice N loaded "Clear" in … ms` |
| The `FX…` notice went unnoticed during the freeze | It was drawn (the screenshot shows it), but a three-letter change on a small button is easy to miss, and its tooltip can't be read while the window is frozen | **`c2a7b0a26`**, asked for by the maintainer: `RxPluginController` emits `pluginLoadStarted`/`pluginLoadFinished` directly around the load, and `MainWindow` shows `PluginLoadingOverlay` (`src/gui/plugins/`), a translucent cover over the whole window saying **"Loading FX plugin…"** (the maintainer's wording; no plugin name) with "NereusSDR will respond again when the plugin has started." below. It is drawn with `repaint()` before the load starts and hidden when the load ends, loaded or not. Clicks pass through it. FX is also repainted at once when it says Loading. The maintainer confirmed it on screen |
| After a relaunch Clear still failed to load at times: `LoadLibraryW failed for path C:/VST Plugins/Clear.vst3` | Setup's extra folder still pointed to `C:\VST Plugins`, and a later scan described the build there with the same id as the official Clear. `PluginCatalog::find` takes the first match in a list sorted by name with `std::sort`, so with two "Clear" entries either file can win | **`c2a7b0a26`** only makes it visible: `PluginHost::load` logs `loading <id> from <file>`, and warns `2 installed files carry plugin …` naming the file it picked. The maintainer was asked to clear the extra folder and rescan. **Not fixed in code:** trying the next copy when one fails, or a fixed order, was offered and not yet chosen |

The freeze itself is still there; the overlay explains it. The maintainer
chose a notice over moving work off the GUI thread. One option was discussed and **not** chosen, so don't
build it without asking: load only the DLL and its factory on a worker thread
(the SDK puts no thread tag on that step, `module_win32.cpp:216-238`), then
`initialize`/`setActive` on the GUI thread. Its risks: Windows' loader lock,
and plugins that do UI-thread work in their DLL startup.

### Branch state

- Phase 1 only; for the current branch see "Phase 2 on Windows".
- `fork/feature/rx-plugins` has its last code change at **`c2a7b0a26`**:
  `b7c39ca71` (this handoff) → `b53db22ce` (CMake option) → `c094aa13a`
  (restore at connect + Loading) → `e0958478c` (handoff update) →
  `c2a7b0a26` (loading overlay + load logging). A commit updating this file
  follows them.
- No pull request was open then.
- The maintainer's Windows main checkout (`C:\Users\funsu\src\NereusSDR`, local
  `main` with Grok's merge) has all of this as uncommitted edits, and its
  `build/` was rebuilt with it.

### Checked on Windows

Windows 11, MinGW 13.1, Qt 6.8.3, Ninja, RelWithDebInfo:

- The Windows-only plugin code compiled and ran for the first time.
- Tests pass: `tst_vst3_plugin`, `tst_rx_plugin_slot`,
  `tst_rx_channel_plugin_insert`, `tst_plugin_scan`, `tst_rx_plugin_controller`
  (8, including Loading, the dropped load and the load signals),
  `tst_vfo_fx_button` (8, including `FX…`), `tst_rx_plugin_restore_at_connect`
  (3) and `tst_plugin_loading_overlay` (3).
- `verify-dll-signal-exports.py` and `check-third-party-licenses.py` pass.
  `check-new-ports.py` flags 14 files; the same 14 are flagged on the branch
  before these changes.
- The official Clear on Windows is
  `vst3:ABCDEF019182FAEB5370746E636C6572`, vendor Antinode Audio, the same as
  on the Mac. Per 64-sample block: mean 134–137 µs (budget 333 µs), p99 about
  860 µs, one max of 10.5 ms. It sits beside `voiceclarity.dll` and
  `voiceclarity_eco.dll`, which it loads itself.
- On a live radio (before `c094aa13a`), Clear loaded from the chooser and
  worked.
- On a live radio with `c094aa13a` and later: after a relaunch, slice A shows
  Loading at connect and Clear loads by itself (11 s, 27 s; up to 27 s when
  chosen). The overlay covers the window for the whole load.

### Not checked yet

- Two installed files with one plugin id: no code decides which wins (see
  the table). Ask the maintainer before choosing an order.
- Clear's own editor window on Windows (`PluginEditorWindowWin.cpp`), HiDPI.
- Slices other than A after a relaunch. They load through
  `activateSliceChannel`, which wasn't changed, but no test covers them.
- `verify-inline-tag-preservation.py` (needs `../Thetis`), and Linux.
- `PluginExtraFolder` in the maintainer's settings pointed to
  `C:/VST Plugins`. They were asked to clear it in Setup → NR/ANF → Plugins and
  rescan. On 2026-12-22 it was still set, and the catalog held only the
  build there (see "Phase 2 on Windows").
- The overlay with several slices loading at once (each load shows and hides
  it in turn), and with Setup or another dialog open on top.

### Windows notes for the next session

- Configure with `-DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64
  -DOPENSSL_ROOT_DIR=C:/msys64/mingw64 -DNEREUS_BUILD_TESTS=ON`.
- A worktree's fresh `build/` lacks the FFTW, OpenSSL and FFmpeg DLLs. Put its
  own `build/` first on PATH, then Qt and MinGW, then the main checkout's
  `build/` for those DLLs. A test that exits 127 is missing a DLL.
- In Git Bash, QtTest's console output was lost. `-o file.txt,txt` works.
- Commits are GPG-signed and the passphrase prompt needs the maintainer. Run
  `git commit` in their terminal; never skip signing.

## Where the code is

- Branch **`feature/rx-plugins`** on the maintainer's fork,
  `https://github.com/funsutton/NereusSDR.git`. It is based on `origin/main`
  `d1095bace` and holds only this feature's commits.
- Fetch it: `git fetch https://github.com/funsutton/NereusSDR.git feature/rx-plugins`,
  or add the fork as a remote named `fork` and fetch from that.
- The tip when this was written is the commit that adds this file. The two
  before it are Windows fixes: `68b743694` (signal exports) and `05902cc56`
  (the timing test's path list). See "Already fixed" below. **A Windows build
  from before `68b743694` has the export bug.** (2026-12-20: the tip has moved
  on; see "Back from Windows".)
- No pull request had been opened then; PR 923 is now.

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
| Remote control of plugin knobs | Phase 2, built 2026-12-21 (see the top) |

The maintainer also said to work through tasks without asking at each step.

## Things that are expected, not bugs

- **Remote Core** (before phase 2; see the top). Phase 1 only works when the Core runs inside the desktop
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
still pass. (2026-12-20: built and tested on Windows; it works.)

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

Never compiled or run on the Mac (Windows has since been built and tested; see "Back from Windows"):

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
   Bypassed (with the reason), NotInstalled, Unavailable, and (since
   `c094aa13a`) Loading. Bypassed for "too
   slow" means the mean went over 333 µs per block, leaving out each 125 ms
   window's longest call, for three windows in a row (since `caf5f2d1b`; before
   it, one window was enough). See `src/core/plugins/RxPluginSlot.h`:
   `kBudgetNs`, `kSoleBudgetNs` (666 µs, for a plugin running alone, since
   2026-12-23), `kWindowBlocks`, `kSlowWindows`. Clear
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
| GUI | `src/gui/plugins/` (FxPanel, PluginChooserDialog, PluginWindows, PluginLoadingOverlay, PluginEditorWindow{Mac.mm,Win.cpp,Linux.cpp}); overlay wired in `src/gui/MainWindow.cpp` (`buildUI`); FX button in `src/gui/widgets/VfoWidget.cpp`; Plugins tab in `src/gui/setup/DspSetupPages.cpp` |
| Timing tag | `WDSP_NR_STAGE_FX` in `src/core/wdsp_api.h` and `third_party/wdsp/src/dsplock.h` |
| Tests | `tests/tst_vst3_plugin.cpp`, `tst_rx_plugin_slot.cpp`, `tst_rx_channel_plugin_insert.cpp`, `tst_plugin_scan.cpp`, `tst_rx_plugin_controller.cpp`, `tst_vfo_fx_button.cpp`, `tst_rx_plugin_restore_at_connect.cpp`, `tst_plugin_loading_overlay.cpp`; `tests/plugins/`; `tests/fakes/FakeAudioPlugin.h` |
