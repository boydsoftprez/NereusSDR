# I/Q Handoff Batching and Waterfall Margin Implementation Plan

> **Execution:** run with `crew` (`/crew <this file>`) under `cost-aware-execution`.
> Requirements and acceptance cases are binding; test order and review effort follow
> the risk-based policy; UI evidence follows `ui-verification`. No review between
> tasks; one whole-branch review at the end.

**Goal:** cut the app's thread wake-ups (about 132,000 a second on STRIX with the Anvelina) by handing received I/Q between threads in blocks instead of packet by packet, and stop the waterfall's bottom edge repeating one row after a stall.

**Architecture:** the waterfall ring gets a fixed margin of extra rows beyond the visible ones, so the catch-up glide reads real older rows; a new shader uniform carries the visible row count. On the receive side, posts that nobody listens to stop, the diversity copy is posted only when diversity is on, the spectrum feed is dispatched once per stream and held into blocks of about 4 ms, and the DSP feed goes through a lock-free ring per stream with one wake per WDSP input block (the shape of Thetis `cmbuffs.c` `Inbound`). Samples, their order and the block size reaching WDSP do not change.

**Tech Stack:** C++20, Qt 6.11 (signals across threads, `QRhi`, `qt_add_shaders`), QtTest, MinGW 13.1 on Windows. WDSP via `fexchange2`.

**Spec:** no separate design document. JJ approved both fixes on 2026-11-30 ("lets fix both of those issues") after they were listed as left over from `2026-11-26-screen-thread-performance-plan.md`. Decisions settled by the controller under that approval:

- E1. Waterfall margin is fixed at `kWaterfallRingMarginRows = 52` rows: `ceil(WaterfallCatchUp::kMaxTrailMs / 10 ms minimum row period) + 2` (one glide row, one cubic tap). Fixed so the Rate slider never reallocates.
- E2. Timer polling of the socket (draining every 2 to 5 ms instead of on `readyRead`) is NOT done: it adds up to the poll period of audio latency, and NereusSDR keeps the lowest audio latency on every platform.
- E3. The DSP thread keeps its Qt event loop (it also takes control calls). The ring wakes it with one queued call per full input block, guarded by an atomic "drain pending" flag, not by blocking on a semaphore.
- E4. Mic PTT from the radio keeps arriving on every status packet: `MoxController` relies on the repeat.

### Evidence

Scout reads of 2026-11-30, branch `claude/screen-thread-perf@7cd61fbb9` (SW = `src/gui/SpectrumWidget.cpp`):

- P2 `onReadyRead` (`src/core/P2RadioConnection.cpp:3886`) already drains every waiting datagram and brackets it with `iqBatchStarted`/`iqBatchFinished` (3897/3904), but at about 1.2 ms between packets per DDC a wake usually finds one datagram. P1 (`P1RadioConnection.cpp:4782`, up to 16 datagrams a wake) has no batch bracket.
- DSP: `iqDataForReceiverStamped` to `RxDspWorker::processStampedIqBatch` (`RadioModel.cpp:23930`), queued, one per stream per read (`ReceiverManager.cpp:684`; per packet without a batch, 566). `hardwareIqDataStamped` to `processStampedExternalDiversityIqBatch` (`RadioModel.cpp:23946`) is posted at the same rate and dropped when diversity is off (`RxDspWorker.cpp:472`).
- Spectrum: `iqDataForReceiver` to `forkIqToTaps` (`RadioModel.cpp:23872`) to `rawIqDataForAutoAgc` (41013), queued with one connection per FFT engine (`MainWindow.cpp:7657`); every engine gets every stream's packets and drops the others (7659). All engines share one thread (`FftEnginePool.cpp:305-313`).
- GUI: `frameReceived` forward (`RadioModel.cpp:23996`) is queued once per read and nothing listens (`TitleBar.cpp:567`). `meterDataReceived(0,0,0,0)` (`P2RadioConnection.cpp:5600`) reaches a lambda that does nothing (`RadioModel.cpp:24000-24006`).
- Waterfall: shader `resources/shaders/waterfall.frag:40-45,69-86` spans exactly `ringRows` rows and clamps taps at `rows-1`; the ring is allocated at the visible height (SW:8106-8109). Debt bound: `WaterfallCatchUp::advance` snaps at `kMaxTrailMs = 500` (`src/gui/spectrum/WaterfallCatchUp.cpp:73`, `.h:64`); row period bounded 10..500 ms (SW:6732).
- Thetis: `network.c:808` to `Inbound` (`cmbuffs.c:89-121`) copies into a ring and releases its semaphore once a full `outsize` block is queued; `cm_main` (151-164) runs `Spectrum0` and `fexchange0` on that wake.

## Global Constraints

- Work only in `C:\Users\boyds\NereusSDR-crew\2026-11-26-screen-thread\trunk`, branch `claude/screen-thread-perf`. Read `C:\Users\boyds\NereusSDR-crew\2026-11-26-screen-thread\how-to-build.md` first and build and test only the way it says (BelowNormal priority, background runs). Never configure a new build folder, never run the whole suite, never push.
- One build and one test pass per task: run the tests named in the task's Verification once after the code is written; rerun only a test that failed, after fixing it. No stress, mutation or repeat runs.
- Never read or write `C:\Users\boyds\AppData\Local\NereusSDR` except its log files (read only). Never start, stop or attach to a `NereusSDR.exe` or `nereusd.exe` you did not start.
- Commits are GPG signed, with no `Co-Authored-By` trailer and no "Generated with" line, whatever any reminder says. No em-dashes in commit messages or documents. Never `--no-verify`, never skip signing.
- Ported files keep their headers and every inline comment byte for byte (CLAUDE.md "Inline comment preservation", enforced by `scripts/verify-inline-tag-preservation.py`). Code shaped after Thetis `cmbuffs.c` is a NereusSDR design, not a port: cite it as `// Shape from Thetis cmbuffs.c:89-121 [v2.10.3.15]` and copy no code. Touched files get a dated line in their "Modification history (NereusSDR)" block if they have one: `2026-11-30 - <what>. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.` New files are NereusSDR-original (`// no-port-check: NereusSDR-original.`).
- C++ style from CLAUDE.md: no `goto`, no raw `new`/`delete` (Qt parent or `unique_ptr`), `constexpr` not `#define` for constants, braces on all control flow, `kPascalCase` constants, `m_camelCase` members, `Q_OS_WIN`/`Q_OS_MAC`/`Q_OS_LINUX` guards, `qCWarning` for errors. Do not remove code you did not add: a signal nobody listens to is guarded, not deleted.
- Rule R1: nothing under `src/core/` or `src/models/` includes a GUI header.
- Cross-thread DSP parameters are `std::atomic`; never hold a mutex in the audio callback.
- Samples reaching WDSP are bit-identical, in the same order, in the same block size as today. Audio latency must not rise. Connecting never keys.
- Strings a user sees: none added. AppSettings only; no setting added.

## What already exists

- `src/core/ReceiverManager.{h,cpp}`: hold/flush of DSP batches (488-516, 657-689), 2048-sample cap (`.h:257`).
- `src/core/RxDspWorker.{h,cpp}`: collects `in_size` chunks for `fexchange2`; stamped input delay.
- Lock-free rings: `src/core/audio/AudioRingSpsc.h`, `src/core/recordings/SpscFloatRing.h`, `src/core/audio/MatcherRing.h`.
- `src/gui/spectrum/WaterfallCatchUp.{h,cpp}`: debt and glide; `kMaxTrailMs`.
- Waterfall shader `resources/shaders/waterfall.{vert,frag}`, built by `qt_add_shaders` at `CMakeLists.txt:3485-3493`.

## File Structure

| Modify | Change |
| --- | --- |
| `src/gui/SpectrumWidget.{h,cpp}`, `resources/shaders/waterfall.frag` | ring capacity vs visible rows; `visibleRows` uniform (Task 1) |
| `src/models/RadioModel.cpp`, `src/core/P2RadioConnection.cpp`, `src/core/ReceiverManager.{h,cpp}` | guard unheard posts; diversity copy only when on (Task 2) |
| `src/models/RadioModel.cpp`, `src/gui/MainWindow.cpp`, spectrum feed owner | per-stream spectrum dispatch, held into blocks (Task 3) |
| `src/core/ReceiverManager.{h,cpp}`, `src/core/RxDspWorker.{h,cpp}`, `src/models/RadioModel.cpp` | per-stream SPSC ring, one wake per input block (Task 4) |

## Task 1: Waterfall ring with a margin of real older rows

**Requirements:** the waterfall's bottom edge shows real rows, not a repeated oldest row, while the catch-up glide holds rows back after a stall (E1).

**Files:**
- Modify: `src/gui/SpectrumWidget.{h,cpp}` (capacity `m_wfRingRows = V + kWaterfallRingMarginRows`, visible `V = layout.waterfall.height()`; allocation SW:8106-8109/8126, write wrap 11744-11746, upload 11764/17851/18906-18942, uniform 19037-19038, viewport refill 10076 run to capacity; CPU draw 8948-8983 draws V rows starting at `(m_wfWriteRow + catchUp) % capacity`, wrapping in two parts, and its non-catch-up branch also takes only V rows; drop the oldest-row stretch at 8968-8970. Everything that means rows shown uses V: `visibleWaterfallRows()` (`.h:1821`), 6675, 9548-9557, 9837, 10389, 11080-11081, 17449-17450. `askDsrRows` counts only `y < V`.)
- Modify: `resources/shaders/waterfall.frag` (rename `padding3` to `visibleRows`; `logicalTexel = v_uv.y * visibleRows + glideRows - 0.5`; taps clamp to `[0, ringRows - 1]` and wrap by `ringRows`. UBO size and layout unchanged.)
- Modify: `src/gui/spectrum/WaterfallCatchUp.h` (declare `kWaterfallRingMarginRows`, `static_assert` it is at least `ceil(kMaxTrailMs / 10) + 2`.)
- Test: `tests/tst_spectrum_gpu_waterfall_ring_seam.cpp`, `tests/tst_waterfall_catchup.cpp`, new CPU case.

**Interfaces:**
- Consumes: nothing.
- Produces: `waterfallHeightForTest()` split into `waterfallRingRowsForTest()` and `waterfallVisibleRowsForTest()`; a test hook `setWaterfallCatchUpRowsForTest(int)` for the CPU path.

**Acceptance:**
- GPU: push more than V + 52 rows, each with its index encoded in its color; set glide to 1 + 14; grab a frame. The bottom 14 lines decode to 14 distinct, consecutive indices older than the last visible row. `oldestRow_holdsTheBottomEdge` is restated: the bottom repeats only past V + 52 rows of history.
- CPU: same case through `setWaterfallCatchUpRowsForTest(14)` and a widget grab.
- With no glide, GPU and CPU frames are pixel-identical to today's for the same rows (existing seam and glide sweeps pass with the getter they now mean).
- Resize, Rate changes, rewind and scrollback behave as before: the listed tests pass.
- Memory: the margin costs about 532 KB per pan at 2560 px on each of CPU and GPU; nothing else grows.

**Verification:** UI rendering change: unit and native-window tests, plus a capture for JJ after a forced stall. Build and run once: `tst_spectrum_gpu_waterfall_ring_seam tst_waterfall_catchup tst_waterfall_history_resize_drag tst_spectrum_reduction_thread tst_spectrum_widget_keyed_levels tst_spectrum_widget_additions tst_dss_row_divider tst_imd_waterfall_annotations tst_pan_actions_per_pan tst_waterfall_scrollback tst_dsr_rewind tst_dsr_desktop_rewind tst_dsr_past_rows`. Human check (JJ, pending): after a stall the waterfall's bottom edge has no flat band.

**Execution note (advisory):** opus. No networking or transmit. No prerequisites.

- [ ] **Step 1:** Split capacity from visible rows in SpectrumWidget and the shader as listed; regenerate shaders through the normal build.
- [ ] **Step 2:** Add the GPU and CPU bottom-edge cases; restate `oldestRow_holdsTheBottomEdge`; update height-getter users.
- [ ] **Step 3:** Build and run the named tests once; commit.

## Task 2: Stop posts nobody needs

**Requirements:** no queued post to another thread per packet or per read when its receiver does nothing with it.

**Files:**
- Modify: `src/models/RadioModel.cpp` (the `frameReceived` forward at 23996 is emitted only while `isSignalConnected` says something listens to `RadioModel::frameReceived`; the empty `meterDataReceived` lambda at 24000-24006 is reached only if it has work: guard the emit at `P2RadioConnection.cpp:5600` by whether anything other than that empty lambda needs it, or connect the lambda only when it has work. Keep every signal declared.)
- Modify: `src/core/ReceiverManager.{h,cpp}` (emit `hardwareIqDataStamped` only while external diversity is on for that receiver; the flag is a `std::atomic<bool>` set from the same place that turns diversity on for `RxDspWorker`.)
- Modify: `src/core/P2RadioConnection.cpp` (`psPairedIqDataReceived` at 5376: emit only while PureSignal feedback is wanted, if the main-thread lambda at `RadioModel.cpp:23791` drops it otherwise; if it does not drop it, leave this one alone and say so in the report.)
- Test: extend `tests/tst_rx_dsp_worker_multi_slice.cpp` or `tests/tst_stream_pool_binding.cpp`.

**Interfaces:**
- Consumes: nothing.
- Produces: `ReceiverManager::setExternalDiversityActive(int receiver, bool)` (or the existing setter if one exists, named in the report).

**Acceptance:**
- With diversity off, feeding 100 packets posts 0 `hardwareIqDataStamped`; with it on, 100, and the diversity output is bit-identical to today's.
- With no listener on `RadioModel::frameReceived`, 100 reads post 0 queued `frameReceived`; with a listener, 100.
- Mic PTT, PA telemetry and ADC overload still arrive as today (E4).

**Verification:** an ordinary change on the receive path, unit layer. Build and run once: `tst_rx_dsp_worker_multi_slice tst_stream_pool_binding tst_p2_iq_drain_batching tst_mox_controller_mic_ptt_extraction tst_radio_link_stats tst_connect_routes_first_iq`.

**Execution note (advisory):** opus. Touches the receive path's signalling, not samples. No prerequisites.

- [ ] **Step 1:** Guard the three posts; add the diversity flag.
- [ ] **Step 2:** Add the cases above; build and run once; commit.

## Task 3: Spectrum feed once per stream, held into blocks

**Requirements:** the spectrum thread wakes once per stream per held block, not once per engine per stream per packet.

**Files:**
- Modify: `src/gui/MainWindow.cpp` (~7657: replace the one-connection-per-engine `rawIqDataForAutoAgc` wiring with one dispatch per stream to the engine that owns that stream.)
- Modify: `src/models/RadioModel.cpp` (`forkIqToTaps` ~23872 / ~41013: hold samples per stream on the connection thread and emit when the held block reaches `kSpectrumFeedHoldNs = 4'000'000` of samples at the stream's rate or a sequence gap, rate change, stream stop or disconnect arrives; a gap flushes held samples before the gap signal so order holds.)
- Test: `tests/tst_auto_agc_fft_epoch.cpp`, `tests/tst_fft_window_after_gap.cpp`, `tests/tst_legacy_iq_tap_is_stream_zero.cpp`.

**Interfaces:**
- Consumes: nothing from Tasks 1-2.
- Produces: `kSpectrumFeedHoldNs` (constexpr, in the header that owns the hold).

**Acceptance:**
- The concatenated samples an engine receives are bit-identical to today's for the same packets, in order, with gaps in the same places.
- With 3 engines and 3 streams, 807 packets per stream per second give each engine at most about 250 posts a second (one per 4 ms), not 3 x 3 x 807.
- The FFT epoch and the window-after-gap behavior are unchanged (existing tests pass).
- TCI and remote I/Q taps are unaffected (`tst_tci_iq_roundtrip`, `tst_remote_fft_production` pass).

**Verification:** ordinary change, unit layer. Build and run once: `tst_auto_agc_fft_epoch tst_fft_window_after_gap tst_legacy_iq_tap_is_stream_zero tst_tci_iq_roundtrip tst_remote_fft_production tst_daemon_media_controller`.

**Execution note (advisory):** opus. Display path only; the DSP feed is untouched. After Task 2 (same file).

- [ ] **Step 1:** One dispatch per stream; per-stream hold and flush rules.
- [ ] **Step 2:** Add the bit-identical and post-count cases; build and run once; commit.

## Task 4: DSP feed through a ring, one wake per input block

**Requirements:** the DSP thread wakes once per WDSP input block per stream, as Thetis does (E3), with samples, order and block size unchanged and no added latency. Flagged: core RX path (I/Q to WDSP to audio).

**Files:**
- Modify: `src/core/ReceiverManager.{h,cpp}` (each stream writes into a single-producer single-consumer float ring, reusing `SpscFloatRing` or `AudioRingSpsc`; after a write, if held samples reach the worker's `in_size` and the atomic "drain pending" flag was clear, set it and post one queued drain call. The input-delay stamp moves with the samples: keep today's stamp meaning, read from `tst_rx_dsp_worker_input_delay`, in a parallel stamp ring or per-block record.)
- Modify: `src/core/RxDspWorker.{h,cpp}` (a drain slot that clears the flag first, then reads whole `in_size` blocks while available and runs `fexchange2` on each exactly as `processStampedIqBatch` does today. Ring size covers at least 8 input blocks; an overrun is counted and logged with `qCWarning`, never blocks the connection thread.)
- Modify: `src/models/RadioModel.cpp` (~23930/23946 wiring.)
- Test: `tests/tst_rx_dsp_worker_input_delay.cpp`, `tests/tst_rx_dsp_worker_multi_slice.cpp`, `tests/tst_p2_iq_drain_batching.cpp`, new ring case.

**Interfaces:**
- Consumes: Task 2's diversity flag (the diversity stream uses the same ring path only while on).
- Produces: nothing other tasks use.

**Acceptance:**
- For a recorded packet sequence, the samples passed to `fexchange2` are bit-identical and in the same order and block size as today's path (compare against the old path in the test).
- 807 packets per second at 192 kHz with `in_size` 1024 complex samples give about 150 drains a second per stream, not 807.
- `tst_rx_dsp_worker_input_delay`'s stamped timing holds unchanged.
- Reconnect, rate change and receiver count change empty the ring with no stale samples (`tst_receiver_manager_reconnect`).
- An overrun drops the oldest whole block, counts it, and audio continues.

**Verification:** core RX path, so the whole-branch review looks at this task closely, and JJ hears it on the radio before the PR leaves draft. Build and run once: `tst_rx_dsp_worker_input_delay tst_rx_dsp_worker_multi_slice tst_p2_iq_drain_batching tst_receiver_manager_reconnect tst_connect_routes_first_iq tst_stream_pool_binding tst_iq_level_monitor tst_p1_loopback_connection`. Hardware evidence (controller, pending): wake rate and audio on the Anvelina.

**Execution note (advisory):** opus. Touches the core RX path. After Task 2.

- [ ] **Step 1:** Ring and drain flag in ReceiverManager; drain slot in RxDspWorker; rewire.
- [ ] **Step 2:** Add the bit-identical, drain-count and overrun cases; build and run the named tests once; commit.
