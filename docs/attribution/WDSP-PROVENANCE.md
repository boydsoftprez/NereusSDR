# WDSP provenance and license

WDSP (Warren Pratt NR0V's DSP library) is vendored in
`third_party/wdsp/`.

## Upstream baseline

- **Author:** Warren Pratt (NR0V, W5WJ)
- **Canonical repository:** <https://github.com/TAPR/OpenHPSDR-wdsp>
- **Imported tree** [wdsp 2.2.0/Source](https://github.com/TAPR/OpenHPSDR-wdsp/tree/92e842f90aa903f56f48a5df9a9375cdb1db7c38/wdsp%202.2.0/Source)
- **Pinned commit** `92e842f90aa903f56f48a5df9a9375cdb1db7c38`
- **Import date** 2026-12-20

The [source manifest](../architecture/wdsp220-verification/source-manifest.csv)
records the SHA-256 of each upstream source, including the FFTW header under
`win/`. Of the 180 vendored C files and headers, 103 match that pin byte for
byte, 58 carry downstream changes and 19 come from the previous tree. The
explicit CMake source list includes 90 C files on POSIX and 88 on Windows,
which excludes `linux_port.c` and `wdsp_platform_posix.c`. As before,
`snoop.c` stays out and Nereus uses its own narrow declarations in
`src/core/wdsp_api.h` in place of `wdsp.h`.

## WDSP 2.2.0 integration

The release's `version.c` reports 220. TAPR supplies the common platform layer,
half-band resampling, the updated PureSignal engine, analyzer, automatic
nulling and broadcast FM sources. Broadcast FM keeps its existing
application controls. The following choices carry Nereus behaviour forward.

| Area | Downstream integration |
| --- | --- |
| RX | The channel adapter validates input geometry before creating or retiring a wrapper. Size and rate change together through `SetChannelSizesAndRates`. The 48 kHz default uses the stream pool's 64-sample block. A 238-sample network packet fails TAPR's ring divisibility check. The blankers receive interleaved doubles in preallocated storage. |
| NNR | The four TAPR arrays in `nnr_model_0.c` through `nnr_model_3.c` are verbatim. The build limits `NNET_NSLOTS` to those four. Standard (0, default) and Premium (1) have the same payloads as 2.10 and retain station overrides. Slots 2 and 3 always use bundled weights. Empty paths disable working-directory searches. |
| Linux ARM64 NNR | Nereus specializes the encoder and decoder for the five-tap stride-two geometry in TAPR `nnet.c:36–38,1240,1280` [@92e842f]. Adjacent output bins share one pass. Tap order and weights are preserved. See the [Pi 5 comparison](../architecture/wdsp220-verification/pi5-nnr-cpu.md). |
| Pi 4 NNR | Nereus packs TAPR’s GRU, linear and transposed convolution weights at model load. Adjacent temporal GRUs share weight reads. NEON processes independent decoder bins in double precision. The original weights, gate equations and general loops remain available. See the [HL2 comparison](../architecture/wdsp220-verification/pi4-hl2-nnr.md). |
| Model switching | TAPR's `nnet_probe_slot` reads geometry and training bands. Both new networks specify 200–3000 Hz at 16 kHz and a 512-point FFT. Their respective hops are 256 and 128 samples. `setNNRbypassRun` selects the passband and processing position for the current mode. The operator's requested position and model survive temporary changes. The worker applies pending load limits before the input side of the bypass. The default output mode remains 1 as in 2.10. |
| Filters | Linear EQ retains the 2.10 half-bin grid for even-length filters. The new integer grid could divide by zero at DC with Nereus profiles. Spline EQ uses the new grid. Thetis Q handling and the 2048-point CFC default remain. The 2.10 impulse cache replaces TAPR's no-op exports and uses versioned keys for bandpass and minimum-phase impulses. |
| Platform and diagnostics | Nereus retains thread placement, lock scheduling, timed drain and worker exit checks, wait-any rotation, slow-stage counters, PS3 lifecycle and display access, and the NR3 and NR4 stages. Selected private structs remain in internal headers for existing diagnostics. Read-only analyzer probes are compiled only in test builds. |

### Shutdown and cache recovery contributions

Joe Torrey (WD5Y) contributed the following approaches in
[#915](https://github.com/boydsoftprez/NereusSDR/pull/915) and his earlier
[#913](https://github.com/boydsoftprez/NereusSDR/pull/913) work. J.J. Boyd
(KG4VCF) adapted them with OpenAI Codex assistance on 2026-12-21.

| Source | Adaptation in NereusSDR |
| --- | --- |
| [WD5Y main.c, lines 64–66](https://github.com/boydsoftprez/NereusSDR/blob/c018c3b03bbf56b85f3f498ff7a912bdc8cc7536/third_party/wdsp/src/main.c#L64-L66) | Publish the counted worker exit last. The live flag covers the final channel event. The existing drain and scheduling code stays in place. |
| [WD5Y calcc.c, lines 1221–1231](https://github.com/boydsoftprez/NereusSDR/blob/c018c3b03bbf56b85f3f498ff7a912bdc8cc7536/third_party/wdsp/src/calcc.c#L1221-L1231) | Only wake and join a correction worker that started. Check for IQC during shutdown. The Nereus regression test also exposed a second access on the worker itself, which now has the same guard. |
| [WD5Y impulse_cache.c, lines 236–247](https://github.com/boydsoftprez/NereusSDR/blob/ce659fe1e4fdf90263acdffe84357fa8511e7030/third_party/wdsp/src/impulse_cache.c#L236-L247) | Validate bucket counts and coefficient lengths. A failed restore clears all entries through one cleanup path. The active cache remains the implementation carried from 2.10. |

`SetTXAPostGenPulseHold` in `gen.c` is a NereusSDR addition (2026-12-25): it
keeps the test generator's pulse on, so that a pulsed TUNE can go on as a
steady carrier with no step in level or phase.

The receiver keeps TAPR 2.2.0 gain selection in `RXAbp1Check` and
`bp1_gain`. The native recovery test measures the filtered tone before
AGC, including both one-sided and zero-crossing passbands.

### Operator controls and verification

The [WDSP 2.2.0 Guide](https://raw.githubusercontent.com/TAPR/OpenHPSDR-wdsp/92e842f90aa903f56f48a5df9a9375cdb1db7c38/wdsp%202.2.0/WDSP_Guide__Rev_2_2_0.pdf)
describes the APIs used by these Nereus controls. No additional DSP algorithm
was ported.

- **NNR** uses the names and slot IDs in §5.3.20, tables 1 and 2. The Core
  stores `NnrCwModelSlot` for CWL/CWU and `NnrVoiceModelSlot` for the
  remaining modes under each receiver's existing prefix. Both fall back to
  `NnrModelSlot`, which still records the active choice for older clients.
  Mode recall uses the normal settings applier and leaves the load limit alone.
- **Diversity** follows §§8.6–8.7 and `anull.h:91–108`. Floor mode excludes
  the receiver passband, shifted into the incoming DDC stream. The existing
  mixer feeds the estimator and slews between automatic and manual weights
  (`div.c:110–166,210–230,283–290`). The receive control lane owns the
  estimator. Changing band or antenna restarts acquisition. A PureSignal
  resource pause destroys the estimator and recreates it on the returning
  pair. The controlling desktop can select this session-only option locally
  or over [Diversity control v2](../architecture/diversity-control-v1.md).
  The receive lane reads `GetEXTANULLInfo` state (`anull.h:32–57,108`).
  Passband acquisition,
  neural interference tracking and diversity combining remain separate WDSP features.
- **PureSignal** uses `info[6] & 4` (§6.3.20, `calcc.c:2426–2434`).
  Both instrument views use the existing session snapshot. The indicator
  sends no commands and leaves the current correction in place.
- **TX evaluation** uses §6.3.11 and §6.3.15. The CFC test drives an
  in-memory tone through the TX channel at each supported FFT size (2048,
  4096, 8192, 16384) with true-peak detection off and on. It checks actual
  state, finite nonzero bounded output and profile retention after returning
  to 2048. This evaluates compatibility. The guide predicts little change
  for normal SSB at 96 kHz. Keep the 2048 default and true-peak off pending
  bench measurements of wideband intersample peaks and processing delay.

For bench verification, compare manual and automatic nulling with a wanted
station and a shared broadband noise source on coherent antennas. Check
retuning and recovery after the receive pair becomes available again.
Verify the PureSignal warning and its clearance against measured TX peaks.

The earlier [2.10 inventory](../architecture/wdsp210-verification/vendor-inventory.md)
and the following historical notes document where these adaptations came
from. The 2.2.0 inventory and the file registry below take precedence.

## WDSP 2.10 integration history

| Area | Pinned WDSP 2.10 files | Disposition |
| --- | --- | --- |
| Neural noise reduction | `nnet.c/.h`, `nnet_profile.h`, `nnio.c/.h`, `nnr.c/.h`, `nnr_model_0.c`, `nnr_model_1.c` | Imported from the pinned TAPR commit. The two model C files are upstream-generated byte arrays with their original WDSP headers and generator metadata preserved. |
| PureSignal 3 curve fitting | `calcc.c/.h`, `iqc.c/.h`, `extrapolate.c/.h`, `nurbs_fit.c/.h`, `nurbs_spline.c/.h` | Imported from the pinned TAPR commit, then given the bounded status, parser, portability, and teardown changes listed below. |
| Shared spline/CFC support | `nurbs.c/.h` | Imported from the pinned TAPR commit. |
| RX/TX dependencies | `phrot.c/.h`, `reshb.c/.h`, `wbfm.c/.h` | Imported from the pinned TAPR commit and entered in the explicit build inventory. |

The model assets remain GPLv2-or-later WDSP source files. Their encoded format,
hashes, tensor counts, decoded sizes, and parser bounds are recorded in the
vendor inventory. No separate model license was invented for this import.

### Downstream integrations at 2.10

The following pinned files differ from commit `b02d5bac` for compatibility,
portability, or input/lifetime hardening. The changes do not change their
upstream attribution.

| Category | Files | Nereus disposition |
| --- | --- | --- |
| NR3/NR4 composition | `RXA.c/.h`, `amd.c`, `anf.c`, `anr.c`, `emnr.c`, `snb.c`, `comm.h` | Retain the Thetis-derived RNNR/SBNR modes while composing them with pinned NNR creation, execution, resize/rate changes, destruction, and bandpass arbitration. |
| NNR status and parser boundary | `nnet.c/.h`, `nnio.c`, `nnr.c/.h` | Add accepted source/status readback, null/partial-build cleanup, checked descriptor arithmetic, bounded allocation, and the Nereus compatibility adapter used by Core. |
| CFC compatibility | `TXA.c`, `cfcomp.c/.h` | Preserve Nereus's measured 2048-point construction default and seven-argument `SetTXACFCOMPprofile(F,G,E,Qg,Qe)` ABI. The independent-Q Gaussian-tail compatibility path comes from the prior Thetis v2.10.3.13 integration at commit `501e3f51`; pinned split linear/NURBS setters remain available and clear only their own Q mode. |
| PS3 lifecycle and ABI | `calcc.c/.h`, `iqc.c/.h`, `nurbs_spline.c` | Add durable worker/IQC stop cancellation, confirmed worker exit before frees, active-stream and quiescent correction stop paths, retained-correction availability/reapply, bounded display copies, correction-file operation generations/results, checked 256-byte paths, and bounded v2 correction parsing. |
| POSIX/public-header portability | `extrapolate.c`, `nurbs_fit.c`, `wbfm.c`, `resample.h`, `comm.h` | Supply the audited aligned-allocation declarations, `INT_MAX` include, POSIX helper mappings, and standalone public-header spelling needed by the static macOS/Linux build. |
| Opaque run diagnostics | `cfir.c/.h`, `emph.c/.h` | Add null-safe run readbacks so host diagnostics do not dereference pinned opaque handles. |
| DSP lock turn-taking | `comm.h`, `main.c` | `comm.h` redirects `EnterCriticalSection` to the Nereus `dsplock.c` (`WdspEnterCS`), which recognises each channel's `csDSP` by address and counts threads waiting for it; every other lock takes the platform call unchanged. `main.c` takes and releases `csDSP` for each worker block through `WdspWorkerEnter`/`WdspWorkerLeave`, which hold off, within a bounded per-block budget, while control calls wait. Lock scheduling only; no DSP algorithm, constant or default changes (R-R3-39). The same two calls also time each block, from `csDSP` acquired to released, with a monotonic clock (`CLOCK_MONOTONIC`; `QueryPerformanceCounter` on Windows) and add it to per-channel counters that only the worker writes; the exported `GetChannelDspLoad` reads them without `csDSP`, including how long the block in progress has run (the worker publishes each block's start and period when it takes `csDSP`), and `TakeChannelDspIntervalMaxBlockUs` hands one periodic reader the longest block since its previous call. Measurement only; `main.c` needed no further edit (R-R3-40). |
| Channel shutdown waits for its worker | `main.c`, `channel.c` | `main.c` signals the Nereus `dsplock.c` once after the worker's loop ends (`WdspWorkerExited`). `channel.c`'s `pre_main_destroy` calls `WdspWaitWorkerExit` in place of its fixed `Sleep (25)`, so `CloseChannel` and every rebuild that tears the channel down (`SetType`, `SetInputBuffsize`, `SetDSPBuffsize`, `SetInputSamplerate`, `SetDSPSamplerate`, `SetOutputSamplerate`, `SetAllRates`) free nothing while a block is still running. The wait never gives up while the worker is inside a block and writes one `dprintf` line per 2000 ms of waiting; an idle worker exits at once. `pre_main_destroy` clears `run` and sets `exec_bypass` while holding `csDSP`, so a block that already passed its `exec_bypass` check finishes with `run` still set instead of ending its worker through `dexchange`'s `_endthread` while holding `csDSP` (which left teardown waiting forever). `channel.c`'s `start_thread` reports whether `_beginthread` started the worker (`WdspWorkerStarted`; it returns -1 on failure), and a teardown of a channel whose worker never started writes one `dprintf` line and does not wait. `main.c` also calls `dsplock.c`'s test-only `WdspWorkerTestProcessDelay` at the start of each processed block (off by default: one relaxed load). Shutdown waiting only; no DSP algorithm, constant or default changes (R-R3-39). |
| Caller check | `channel.c`, `resample.c` | `OpenChannel` and `SetChannelState` (and, in `resample.c`, the float resampler's `create_resampleFV`, `xresampleFV` and `destroy_resampleFV`) first call `WdspCallerCheck` (declared in the Nereus `dsplock.h`), which hands the channel and the call's kind to the application's caller check when one is installed through `WDSPSetCallerCheckHook`; with none installed it is one pointer load and one null test. NereusSDR installs a check only in debug and test builds, to count WDSP calls still made from the event loop (`src/core/WdspThreadCheck`). Upstream declarations, statements and headers are unchanged; the calls are added lines. No DSP algorithm, constant or default changes (R-R3-39). |
| Drain timeout waits for its flush | `channel.c`, `dsplock.c/.h` | `SetChannelState(ch, 0, 1)` notes whether the channel was exchanging as the drain begins and raises `downflag` and `flushflag` in one block under `csEXCH`, in upstream order (2026-10-27); `fexchange0`/`fexchange2` test `downflag` only under `csEXCH`, so no down-slew can end, and no flush be asked for, before `flushflag` is set (upstream sets them unlocked, Thetis `wdsp/channel.c:271-272` at v2.10.3.15). When its 100 ms wait for the flush thread times out, it resets `exchange`, `flushflag` and `downflag` while holding `csEXCH`, so no `fexchange` is mid-block, and if `exchange` was set at the start and is clear now (the `fexchange0`/`fexchange2` call that ended the down-slew clears it as it releases `Sem_Flush`), it leaves `flushflag` set and waits for `flushChannel` to clear it (`dsplock.c`'s `WdspWaitDrainFlush`, which writes one `dprintf` line per 2000 ms of waiting on the monotonic clock, as `WdspWaitWorkerExit` does). Upstream (Thetis `wdsp/channel.c:281-286` at v2.10.3.15, and mi0bot-Thetis) resets the three flags unlocked and returns with that flush still pending; when it then ran after the next `SetChannelState(ch, 1, 0)` it left a running channel with `exec_bypass` set, its worker skipping every `dexchange` and a blocking `fexchange0` caller waiting for output forever (the `tst_hl2_tune_magnitude_replay` CI hang; `tst_wdsp_drain_timeout_flush` holds the worker so the flush is certain to be late, and holds the drain between its two flags through `dsplock.c`'s test-only `WdspTestDrainHook`, off by default: one pointer test). A drain that completes inside 100 ms, or that starts on a channel not exchanging, behaves as upstream. Drain timing only; no DSP algorithm, constant or default changes. |
| Exchange order | `iobuffs.c` | `dexchange` copies the worker's input chunk out of `r1` before it releases `Sem_OutReady`, not after (2026-10-01). Upstream, and Thetis's `wdsp/iobuffs.c`, release first: a worker preempted between the release and the copy let `fexchange0`'s caller run a chunk ahead, and its next input copy overwrote the head of the chunk the worker had not read (a phase jump and a spike; on TX the Leveler and ALC then duck). `dexchange` serves every channel, RX and TX. Every upstream line is kept verbatim; only their order changed. `fexchange0` and `fexchange2` take `Sem_OutReady` only after writing their own input, and `dexchange` is the only place that releases it, so no other exchange path has the same order. `dexchange` also calls `dsplock.c`'s test-only `WdspTestExchangeHook` after the release (off by default: one pointer test). No DSP algorithm, constant or default changes. |
| Receive tuning (#896) | `shift.c/.h` | DH1KLM’s receive retuning change preserves oscillator phase and eases small frequency changes over one block. The integrated version starts from the last rendered increment even if several commands arrive within a block. The original immediate setter is retained. |
| Audio inspector and EQ spectrum | `RXA.c`, `eq.c`, `siphon.c/.h` | NereusSDR adds on-demand receive peak measurements, RX EQ profile and placement controls, and locked snapshots of the existing audio taps. The NR reading precedes optional late EQ. The output scan uses the output buffer size. Analyzer mode captures a requested frame alongside the original spectrum dispatch. A meter-only read requests no sample copy. |
| Transmit monitor | `TXA.c`, `iobuffs.c/.h` | `xtxa` copies the operator's audio (after ALC, before the PureSignal correction `xiqc`; ahead of the modulator in AM and FM) for `NereusTxMonitorBlock`. `dexchange` writes it to a shadow of the output ring, so the monitor keeps the transmission's own pace. The transmitted I/Q is not changed (2026-12-22). |
| Slow NR call timing | `RXA.c`, `nnr.c`, `nnr.h` | `xrxa` brackets each of its two noise-reduction stage groups (`xanr`, `xemnr`, `xnnr`, `xrnnr`, `xsbnr` at position 0, and again at position 1) with `dsplock.c`'s `WdspNrCallStart` / `WdspNrCallEnd`, which read the monotonic clock and count a group call that ran a stage and took longer than 50 ms per channel (2026-10-22). Before the group, `rxa_nr_stages` reads which stages run at that position (each stage's `run` and `position`, and `nnr.c`'s `nnr_log_stage` for the NNR model running); `nnr_log_state` read before and after the group tells a call in which the worker applied an NNR limit, and `rxa_nr_limit_bits` names the model before and after it. The stages, their order, their arguments and every upstream line are unchanged; the brackets and helpers are added lines. Measurement only; no DSP algorithm, constant or default changes. |
| Non-finite meter samples | `meter.c` | `xmeter` leaves a non-finite sample out of the meter's average and peak (2026-10-23). Upstream (WDSP 2.10 and Thetis v2.10.3.15 alike) adds it, so one NaN or infinite sample holds both at NaN or infinity until the meter is flushed, and `mlog10` reads that value as about 3082 to 3084 dB: a receiver whose output carried a short non-finite burst showed a pegged S-meter of about +3086 dBm on an ANAN-G2E. A skipped sample still decays the average and the peak, as a zero sample would, so Average mode falls through a non-finite stretch instead of freezing on its last reading. Finite samples are handled exactly as upstream, bit for bit. |
| NNR runtime limit | `nnr.c`, `nnr_compat.h` | `RequestRXANNRLimit` stores a limit request (0 none, 1 standard model only, 2 off) with `InterlockedExchange` and never takes `csDSP`. `xnnr` reads it with one atomic load per call and, when it differs from the applied limit, the worker applies it under the `csDSP` it already holds, using the steps the locked setters use (`setModel_nnr`, `flush_nnr`, `RXAbp1Check`/`RXAbp1Set`). `SetRXANNRRun`, `ConfigureRXANNR` and `SetRXANNRModel` apply a pending request first. The request's two stores are separate, so a request the worker sees before its owner channel stays pending until the owner is visible; the bandpass update is never skipped. `SetRXANNRModel` records the caller's model as the requested model and runs the model the limit allows, as `ConfigureRXANNR` does. The caller's accepted model and run request are kept (`requested_model`, `requested_run`) and return when the limit is cleared; `NNRRuntimeStatus` reports the accepted model, the model running (`active_model_slot`), the applied `limit` and `requested_run`. Runtime limit only; no DSP algorithm, constant or default changes (R-R3-40). |
| TX EQ Q compatibility | `eq.c` | `SetTXAEQProfile(channel, nfreqs, F, G, Q)` takes Q as Thetis's does (`dsp.cs:788`, `wdsp/eq.c:780` at Thetis v2.10.3.15, commit `3759d096`). A non-null Q is kept on the TX EQ's impulse builder, and every rebuild of that EQ (ctfmode, window, size, rate; the ctfmode and window setters rebuild a Q profile of any size, as Thetis's always rebuild) runs Thetis's "parametric eq with Q factor" branch and its ctfmode 0 rolloff, ported verbatim with its defines (`eq_impulse_q`; Richard Samphire MW0LGE, whose notices and dual-licensing statement are retained in the file header). A null Q and the graphic EQ setters (which clear Q, as Thetis's do) keep the WDSP 2.10 path unchanged, pinned by `tst_wdsp_txa_eq_q` against impulses captured before the change. Thetis's impulse cache is not ported. RX profiles are unchanged (R-R3-49). |
| EQ outside a channel | `eq.c/.h` | `NereusSetProfile_eqp(a, nfreqs, F, G, Q)` holds the body of `SetTXAEQProfile` after it has found its `EQP`, moved unchanged and under the same lock, and `SetTXAEQProfile` calls it (2026-12-31). `NereusSetShape_eqp(a, ctfmode, wintype)` stores the cutoff mode and window the next build uses, so an EQ can be used again without planning its FFTs anew. `src/core/dsp/VoiceTxChain.cpp` uses it for the EQ on a digital voice microphone. No DSP algorithm, constant or default changes. |
| Impulse cache lists | `impulse_cache.c` | `get_impulse_cache_entry` and `add_impulse_to_cache` hold `_cs_use_cache` while they walk and edit the lists (2026-12-31). Upstream (WDSP 2.10) holds it only to read the on/off setting, so two threads building filters at once, now the main thread for the voice EQ and the transmit lane for the transmitter's, could free or relink an entry the other was reading. The cache is off by default. What it stores and returns is unchanged. |
| Resampler coefficient layout | `varsamp.c/.h` | `calc_varsamp` also keeps a phase-major copy of the coefficients (`ht`, (R + 1) rows of `rsize` taps, `ht[p * rsize + m] = h[p + m * R]`), freed in `decalc_varsamp`, and `hshift` reads its two rows instead of striding through `h` R doubles (8 KB at rmatch's R = 1024) per tap. Upstream's loop, identical in Thetis v2.10.3.15, touches a different 4 KB page for each of its 140 taps on every output sample: a 48 kHz `rmatch` stream took about 0.3 s of processor time per second of audio on aarch64 Linux (Docker on Apple silicon) against 0.03 s on macOS. The same values are read and combined in the same order, so the output is bit-identical (an FNV-1a hash of ten minutes of `rmatch` output, both clock directions, was the same before the change on macOS and after it on macOS and on Linux); upstream's loop is kept as a comment. No DSP algorithm, constant or default changes (R-AUD-15). |
| Filter-resize ownership | `emph.c`, `fmd.c` | Retain the replacement filter-curve object returned after freeing the old one. Pinned `b02d5bac` discarded that return value in both coefficient-count setters, causing a use-after-free on live RX/TX filter resize. |
| Delay-line bound | `delay.c` | `create_delay` and `SetDelayValue` limit the requested delay to the longest the ring can hold (WSDEL - 1 whole samples plus the last sub-sample phase; a negative or NaN request becomes 0) before the unchanged upstream arithmetic runs, so `SetDelayValue` returns the delay really applied (2026-10-22). Pinned `b02d5bac`, and Thetis v2.10.3.15 `wdsp/delay.c` (identical), take any request: the PureSignal amp-delay field allows 25 ms (Thetis `PSForm.Designer.cs` `udPSPhnum.Maximum`), nearly five times the ring at 192 kHz, and `xdelay` folds its read index back only once, so it read past the end of the ring's allocation and reported a delay it never applied. Ported from Longpath PR 25 (commit `7b4450a1`, unchanged at `383f058`; see `LONGPATH-PROVENANCE.md`); covered by `tests/tst_wdsp_delay_clamp.cpp`. Delays the ring can hold are unchanged. |

`linux_port.c/.h` remains the existing Warren Pratt NR0V and John Melton
G0ORX/N6LYT POSIX shim, including the preserved DL1YCF comments. Nereus retains
its Linux initial-semaphore-count correction and macOS process-unique,
`O_EXCL`, immediate-unlink semaphore handling, and undefines `comm.h`'s
`EnterCriticalSection` redirect so its definition stays the platform call.
`wdsp_beginthread` now starts each thread through a small trampoline in
`linux_port.c` that runs on the new thread: it names the thread after its job
(`WDSP rx0`, `WDSP tx5`, `WDSP flush0`, otherwise `WDSP`; upstream named every
thread `WDSP` from the creating thread and skipped naming on macOS), gives a
channel worker user-interactive QoS on macOS, and calls the application's hook,
set through the exported `WDSPSetThreadStartHook` declared in `linux_port.h`,
once for each channel worker (`wdspmain`, reported as receive or transmit by
the channel's type) and flush thread (`flushChannel`) before the start routine
runs, and once more for a channel worker, with `WDSP_THREAD_WORKER_EXIT`, after
`wdspmain` returns and before the thread ends. nereusd uses the hook to place signal processing threads on the fastest
cores (R-R3-41). Thread start only; no DSP algorithm, constant or default
changes, and Windows (which removes `linux_port.c`) is unchanged. The 2.10 import adds EINTR-safe
single waits, monotonic finite deadlines, fair wait-any behavior, explicit
unsupported wait-all failure, event initial state, and the new WDSP mappings.

The narrow Nereus-authored `ps3_abi.h` publishes only the fixed display
geometry and opaque PS3 status/lifecycle boundary. Its lifecycle calls request
the pinned IQC `END`/`BEGIN` transitions, provide a separately preconditioned
quiescent stop, report retained correction availability, and expose bounded
file-operation cancellation/status; the DSP correction algorithms remain in
the imported WDSP sources. `nnr_compat.h` similarly contains
configuration/status structures and calls into WDSP's NNR implementation; it
contains no copied DSP algorithm.

### Source-derived Core adapters at 2.10

These C++ adapters retain the pinned source headers and the Nereus modification
record. They are WDSP derivatives, covered by the same GPLv2-or-later grant.

| File | Pinned source | Transformation |
| --- | --- | --- |
| `src/core/dsp/DspAssetValidation.cpp` | `nnio.c`, `nnet.c`, `nurbs_spline.c` | Validate the actual WDSPNN tensor layout and PS3 v2 correction grammar with bounded host-side arithmetic and allocation. |
| `src/core/dsp/Ps3DisplayAdapter.cpp` | `calcc.c` | Own bounded display arrays and convert measured/correction curves into magnitude, gain and phase presentation values. |
| `src/core/dsp/Ps3DisplayAdapter.h` | `calcc.h` | Typed bounded display boundary for the pinned ABI. |

### Source-derived Core adapters at 2.2.0

As above, from the 2.2.0 pin.

| File | Pinned source | Transformation |
| --- | --- | --- |
| `src/core/dsp/VoiceTxChain.cpp` | `meter.c` | The average and peak arithmetic of `calc_meter`, `flush_meter` and `xmeter` on a mono float block, published as atomics, for the levels of the voice ahead of a digital voice encoder. The EQ there is `eq.c` itself, called through `src/core/wdsp_api.h`. The leveler is NereusSDR's own. |

### Retained Thetis extensions at 2.10

`rnnr.c/.h` and `sbnr.c/.h` were ported earlier from Thetis v2.10.3.13 commit
`501e3f51`. Their full GPLv2-or-later and Richard Samphire MW0LGE notices are
preserved in the files. RNNR links to the separately tracked Xiph RNNoise
dependency; SBNR links to the separately tracked libspecbleach dependency.

The 2026-10-14 NR3 state-lifetime correction keeps `xrnnr`'s availability
check inside its existing instance critical section and clears each retired
RNNoise state before releasing that section. Thetis v2.10.3.15
(`3759d096`, `wdsp/rnnr.c:238-313,349-385`) shares the earlier check-before-lock
and retained-pointer ordering; Nereus deliberately differs so a processing
block waiting for model replacement cannot use its earlier availability
decision. Model selection, DSP calculations, gain constants and defaults are
unchanged. Authored by J.J. Boyd (KG4VCF), with OpenAI Codex assistance.

The earlier 2026-04-30 partial `cfcomp.c/.h` sync from that same Thetis commit
is superseded as a baseline by this full TAPR WDSP 2.10 import. Its independent
Qg/Qe behavior remains as a deliberate compatibility layer, with the source
lineage above retained in this record and in the sync log.

### NereusSDR-original glue at 2.10

| File | Purpose |
| --- | --- |
| `dsplock.c` / `dsplock.h` | Schedules each channel's existing `csDSP` lock: waiters announce themselves, and the worker gives them a bounded turn before its next block (R-R3-39). Counts each worker's exit and lets channel teardown wait for it (`WdspWorkerExited`, `WdspWaitWorkerExit`), except for a worker that never started (`WdspWorkerStarted`). Times each worker block and exports the per-channel load counters through `GetChannelDspLoad` (blocks, busy time, late blocks, longest block, block period, the block in progress so far, and the read time, with busy time and the block in progress read as one instant's pair, and a return of 1 for a read that never found that pair at rest), written only by the worker and read without the lock, plus `TakeChannelDspIntervalMaxBlockUs`, the longest block since one periodic reader's previous call (R-R3-40). Counts noise-reduction calls over 50 ms per channel with the stages each ran (`WDSP_NR_STAGE_*` bits: the NNR model that ran, and an NNR limit the worker applied inside the call), from `WdspNrCallStart` / `WdspNrCallEnd` in `RXA.c`'s `xrxa` and from the exported production `WdspNoteNrCall`, which NereusSDR's `RxChannel` uses for its post-WDSP DFNR and MNR stages; hands one periodic reader the count, the longest with its stages, and every stage the slow calls ran since its previous call (`TakeChannelSlowNrCalls`, 2026-10-22). Also exports the test-only `WDSPSetTestBlockDelayUs` (busy-wait before the worker's `exec_bypass` check), `WDSPSetTestProcessDelayUs` (busy-wait inside a processed block, before `dexchange`), `WDSPSetTestPeriodicDelayUs` (the same inside every Nth processed block), `WDSPSetTestHoldLoadPair` (holds the load pair open so a read is flagged), `WDSPSetTestBlockHook` (reports each block's start and end to a test, which measures the busy share from it without the load counters), `WDSPSetTestExchangeHook` (called by `iobuffs.c`'s `dexchange` right after it releases `Sem_OutReady`, so a test holds the worker there while the caller runs ahead), `WDSPSetTestNrCallDelayUs` (busy-wait inside an NR stage group call that ran a stage, before its end is timed), `WDSPGetTestWorkerExitCount`, `WDSPGetTestWorkerPauseNs` (the pause between the worker's waiter checks, so the turn-taking test times the same pause) and `WDSPGetTestLastWorkerExitWaitUs` (how long the latest teardown waited for its worker) seams; every delay is off by default. Holds the caller check (R-R3-39): `WDSPSetCallerCheckHook` installs one application function, and `WdspEnterCS` (every WDSP lock entry), `WdspWaitWorkerExit` (channel teardown) `channel.c`'s `OpenChannel` and `SetChannelState` and `resample.c`'s float resampler calls hand it the channel (-1 for a lock that is not a channel's `csDSP`) and a `WDSP_CALLER_*` kind before their work, on the calling thread; with no check installed each is one pointer test. |
| `netinterface_stub.c` | Supplies the small `SetADCSupply`/`LRAudioSwap` ChannelMaster-facing surface until the wider module is present. |
| `ps_sync_stub.c` | Supplies the retained `SetPSRxIdx`/`SetPSTxIdx` routing surface. |
| `txgain_stub.c` | Supplies the retained fixed-I/Q-gain surface. |
| `nnr_compat.h` | Defines the locked accepted-configuration and diagnostic readback boundary for Core, and the lock-free runtime-limit request `RequestRXANNRLimit` with its status fields (R-R3-40). |
| `ps3_abi.h` | Defines PS3 display geometry plus opaque run/correction state, active and quiescent stop, retained-correction apply/availability, and file-operation status/cancellation calls. |

These files are glue or declarations; none reimplements a WDSP algorithm.
The C stubs, `nnr_compat.h`, and `ps3_abi.h` carry their Nereus
authorship/license text as part of the GPLv2-or-later combined
`wdsp_static` source distribution.

## License census

The current tree contains 180 files with 90 C sources and 90 headers.
The header census finds 176 GPLv2-or-later files. Four utility headers
lack a standalone WDSP permission block.

- `fftw3.h` is the upstream FFTW public header; FFTW's provenance is tracked
  separately in `FFTW3-PROVENANCE.md`.
- `resource.h`, `resource1.h` and `version.h` are resource and version headers.
  The 2.2.0 `version.c` has a full GPL grant.

The audit normalizes both plain and star-prefixed block comments, so
`nnr_compat.h` is counted by its actual GPLv2-or-later permission text.
The WDSP gate also checks all three registered source-derived Core adapters.

No imported WDSP algorithm file carries GPLv2-only language. The pinned WDSP
sources use GPLv2-or-later. NereusSDR is distributed under GPLv3, so the
upstream "version 2 or any later version" grant permits the combined
distribution under GPLv3.

## Historical verification of 2.10

On Apple Clang/arm64 macOS, the 83-unit static library and the application
compiled after the import. The linked `tst_linux_port_wait`,
`tst_wdsp_ps_smoke`, `tst_tx_channel_ps_setters`, and
`tst_wdsp210_cfc_compat` targets passed. The real linked NNR target passed in
34.78 seconds. The frozen CFC fixture was not regenerated.

These checks establish the macOS software boundary only. Linux and Windows
build/runtime gates, sanitizer lifetime coverage, and hardware/RF acceptance
remain separate verification work; this document does not infer those results.

## Attribution chain

1. **WDSP original** — Warren Pratt NR0V, TAPR, GPLv2-or-later.
2. **WDSP POSIX shim** — Warren Pratt NR0V and John Melton G0ORX/N6LYT, with
   preserved DL1YCF contributions, GPLv2-or-later.
3. **Retained Thetis extensions** — Thetis contributors including Richard
   Samphire MW0LGE, with the GPL and contributor notices preserved in source.
4. **Nereus integration/glue** — J.J. Boyd KG4VCF and Nereus contributors,
   distributed with the GPL-compatible combined work.

The source headers are the controlling per-file notices. This record explains
the pinned baseline, retained lineages, and downstream changes; it does not
replace or narrow those notices.

## Explicit native file registry

The registry covers the 180 vendored files. Each upstream path is relative
to the pinned release directory. The 2.10 pin is `b02d5bac`.

| File | Source / lineage | Current disposition |
| --- | --- | --- |
| `third_party/wdsp/src/amd.c` | TAPR WDSP 2.2.0 @92e842f9, Source/amd.c | Verbatim. |
| `third_party/wdsp/src/amd.h` | TAPR WDSP 2.2.0 @92e842f9, Source/amd.h | Verbatim. |
| `third_party/wdsp/src/ammod.c` | TAPR WDSP 2.2.0 @92e842f9, Source/ammod.c | Verbatim. |
| `third_party/wdsp/src/ammod.h` | TAPR WDSP 2.2.0 @92e842f9, Source/ammod.h | Verbatim. |
| `third_party/wdsp/src/amsq.c` | TAPR WDSP 2.2.0 @92e842f9, Source/amsq.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/amsq.h` | TAPR WDSP 2.2.0 @92e842f9, Source/amsq.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/analyzer.c` | TAPR WDSP 2.2.0 @92e842f9, Source/analyzer.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/analyzer.h` | TAPR WDSP 2.2.0 @92e842f9, Source/analyzer.h | Verbatim. |
| `third_party/wdsp/src/anf.c` | TAPR WDSP 2.2.0 @92e842f9, Source/anf.c | Verbatim. |
| `third_party/wdsp/src/anf.h` | TAPR WDSP 2.2.0 @92e842f9, Source/anf.h | Verbatim. |
| `third_party/wdsp/src/anr.c` | TAPR WDSP 2.2.0 @92e842f9, Source/anr.c | Verbatim. |
| `third_party/wdsp/src/anr.h` | TAPR WDSP 2.2.0 @92e842f9, Source/anr.h | Verbatim. |
| `third_party/wdsp/src/anull.c` | TAPR WDSP 2.2.0 @92e842f9, Source/anull.c | Verbatim. |
| `third_party/wdsp/src/anull.h` | TAPR WDSP 2.2.0 @92e842f9, Source/anull.h | Verbatim. |
| `third_party/wdsp/src/apfshadow.c` | TAPR WDSP 2.2.0 @92e842f9, Source/apfshadow.c | Verbatim. |
| `third_party/wdsp/src/apfshadow.h` | TAPR WDSP 2.2.0 @92e842f9, Source/apfshadow.h | Verbatim. |
| `third_party/wdsp/src/bandpass.c` | TAPR WDSP 2.2.0 @92e842f9, Source/bandpass.c | Verbatim. |
| `third_party/wdsp/src/bandpass.h` | TAPR WDSP 2.2.0 @92e842f9, Source/bandpass.h | Verbatim. |
| `third_party/wdsp/src/calcc.c` | TAPR WDSP 2.2.0 @92e842f9, Source/calcc.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/calcc.h` | TAPR WDSP 2.2.0 @92e842f9, Source/calcc.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/calculus.c` | TAPR WDSP 2.2.0 @92e842f9, Source/calculus.c | Verbatim. |
| `third_party/wdsp/src/calculus.h` | TAPR WDSP 2.2.0 @92e842f9, Source/calculus.h | Verbatim. |
| `third_party/wdsp/src/cblock.c` | TAPR WDSP 2.2.0 @92e842f9, Source/cblock.c | Verbatim. |
| `third_party/wdsp/src/cblock.h` | TAPR WDSP 2.2.0 @92e842f9, Source/cblock.h | Verbatim. |
| `third_party/wdsp/src/cfcomp.c` | TAPR WDSP 2.2.0 @92e842f9, Source/cfcomp.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/cfcomp.h` | TAPR WDSP 2.2.0 @92e842f9, Source/cfcomp.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/cfir.c` | TAPR WDSP 2.2.0 @92e842f9, Source/cfir.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/cfir.h` | TAPR WDSP 2.2.0 @92e842f9, Source/cfir.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/channel.c` | TAPR WDSP 2.2.0 @92e842f9, Source/channel.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/channel.h` | TAPR WDSP 2.2.0 @92e842f9, Source/channel.h | Verbatim. |
| `third_party/wdsp/src/cmath.c` | TAPR WDSP 2.2.0 @92e842f9, Source/cmath.c | Verbatim. |
| `third_party/wdsp/src/cmath.h` | TAPR WDSP 2.2.0 @92e842f9, Source/cmath.h | Verbatim. |
| `third_party/wdsp/src/comm.h` | TAPR WDSP 2.2.0 @92e842f9, Source/comm.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/compress.c` | TAPR WDSP 2.2.0 @92e842f9, Source/compress.c | Verbatim. |
| `third_party/wdsp/src/compress.h` | TAPR WDSP 2.2.0 @92e842f9, Source/compress.h | Verbatim. |
| `third_party/wdsp/src/delay.c` | TAPR WDSP 2.2.0 @92e842f9, Source/delay.c | Verbatim. |
| `third_party/wdsp/src/delay.h` | TAPR WDSP 2.2.0 @92e842f9, Source/delay.h | Verbatim. |
| `third_party/wdsp/src/dexp.c` | TAPR WDSP 2.2.0 @92e842f9, Source/dexp.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/dexp.h` | TAPR WDSP 2.2.0 @92e842f9, Source/dexp.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/div.c` | TAPR WDSP 2.2.0 @92e842f9, Source/div.c | Verbatim. |
| `third_party/wdsp/src/div.h` | TAPR WDSP 2.2.0 @92e842f9, Source/div.h | Verbatim. |
| `third_party/wdsp/src/doublepole.c` | TAPR WDSP 2.2.0 @92e842f9, Source/doublepole.c | Verbatim. |
| `third_party/wdsp/src/doublepole.h` | TAPR WDSP 2.2.0 @92e842f9, Source/doublepole.h | Verbatim. |
| `third_party/wdsp/src/dsplock.c` | Nereus-original csDSP turn-taking, teardown-wait, block-load and caller-check glue; see the glue inventory above. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/dsplock.h` | Nereus-original csDSP turn-taking, teardown-wait, block-load and caller-check declarations; see the glue inventory above. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/eer.c` | TAPR WDSP 2.2.0 @92e842f9, Source/eer.c | Verbatim. |
| `third_party/wdsp/src/eer.h` | TAPR WDSP 2.2.0 @92e842f9, Source/eer.h | Verbatim. |
| `third_party/wdsp/src/emnr.c` | TAPR WDSP 2.2.0 @92e842f9, Source/emnr.c | Verbatim. |
| `third_party/wdsp/src/emnr.h` | TAPR WDSP 2.2.0 @92e842f9, Source/emnr.h | Verbatim. |
| `third_party/wdsp/src/emph.c` | TAPR WDSP 2.2.0 @92e842f9, Source/emph.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/emph.h` | TAPR WDSP 2.2.0 @92e842f9, Source/emph.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/eq.c` | TAPR WDSP 2.2.0 @92e842f9, Source/eq.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/eq.h` | TAPR WDSP 2.2.0 @92e842f9, Source/eq.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/extrapolate.c` | TAPR WDSP 2.2.0 @92e842f9, Source/extrapolate.c | Verbatim. |
| `third_party/wdsp/src/extrapolate.h` | TAPR WDSP 2.2.0 @92e842f9, Source/extrapolate.h | Verbatim. |
| `third_party/wdsp/src/fcurve.c` | TAPR WDSP 2.2.0 @92e842f9, Source/fcurve.c | Verbatim. |
| `third_party/wdsp/src/fcurve.h` | TAPR WDSP 2.2.0 @92e842f9, Source/fcurve.h | Verbatim. |
| `third_party/wdsp/src/fftw3.h` | TAPR WDSP 2.2.0 @92e842f9, Source/win/fftw3.h | Verbatim. |
| `third_party/wdsp/src/fir.c` | TAPR WDSP 2.2.0 @92e842f9, Source/fir.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/fir.h` | TAPR WDSP 2.2.0 @92e842f9, Source/fir.h | Verbatim. |
| `third_party/wdsp/src/firmin.c` | TAPR WDSP 2.2.0 @92e842f9, Source/firmin.c | Verbatim. |
| `third_party/wdsp/src/firmin.h` | TAPR WDSP 2.2.0 @92e842f9, Source/firmin.h | Verbatim. |
| `third_party/wdsp/src/fmd.c` | TAPR WDSP 2.2.0 @92e842f9, Source/fmd.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/fmd.h` | TAPR WDSP 2.2.0 @92e842f9, Source/fmd.h | Verbatim. |
| `third_party/wdsp/src/fmmod.c` | TAPR WDSP 2.2.0 @92e842f9, Source/fmmod.c | Verbatim. |
| `third_party/wdsp/src/fmmod.h` | TAPR WDSP 2.2.0 @92e842f9, Source/fmmod.h | Verbatim. |
| `third_party/wdsp/src/fmsq.c` | TAPR WDSP 2.2.0 @92e842f9, Source/fmsq.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/fmsq.h` | TAPR WDSP 2.2.0 @92e842f9, Source/fmsq.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/functions.c` | TAPR WDSP 2.2.0 @92e842f9, Source/functions.c | Verbatim. |
| `third_party/wdsp/src/functions.h` | TAPR WDSP 2.2.0 @92e842f9, Source/functions.h | Verbatim. |
| `third_party/wdsp/src/gain.c` | TAPR WDSP 2.2.0 @92e842f9, Source/gain.c | Verbatim. |
| `third_party/wdsp/src/gain.h` | TAPR WDSP 2.2.0 @92e842f9, Source/gain.h | Verbatim. |
| `third_party/wdsp/src/gaussian.c` | TAPR WDSP 2.2.0 @92e842f9, Source/gaussian.c | Verbatim. |
| `third_party/wdsp/src/gaussian.h` | TAPR WDSP 2.2.0 @92e842f9, Source/gaussian.h | Verbatim. |
| `third_party/wdsp/src/gen.c` | TAPR WDSP 2.2.0 @92e842f9, Source/gen.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/gen.h` | TAPR WDSP 2.2.0 @92e842f9, Source/gen.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/icfir.c` | TAPR WDSP 2.2.0 @92e842f9, Source/icfir.c | Verbatim. |
| `third_party/wdsp/src/icfir.h` | TAPR WDSP 2.2.0 @92e842f9, Source/icfir.h | Verbatim. |
| `third_party/wdsp/src/iir.c` | TAPR WDSP 2.2.0 @92e842f9, Source/iir.c | Verbatim. |
| `third_party/wdsp/src/iir.h` | TAPR WDSP 2.2.0 @92e842f9, Source/iir.h | Verbatim. |
| `third_party/wdsp/src/impulse_cache.c` | TAPR WDSP 2.10 @b02d5bac, Source/impulse_cache.c | Retained from 2.10, adapted for NereusSDR. |
| `third_party/wdsp/src/impulse_cache.h` | TAPR WDSP 2.10 @b02d5bac, Source/impulse_cache.h | Retained from 2.10. |
| `third_party/wdsp/src/iobuffs.c` | TAPR WDSP 2.2.0 @92e842f9, Source/iobuffs.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/iobuffs.h` | TAPR WDSP 2.2.0 @92e842f9, Source/iobuffs.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/iqc.c` | TAPR WDSP 2.2.0 @92e842f9, Source/iqc.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/iqc.h` | TAPR WDSP 2.2.0 @92e842f9, Source/iqc.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/linux_port.c` | Retained POSIX port; Pratt/Melton provenance, downstream semaphore changes and the thread-start trampoline and hook, including the worker exit report (R-R3-41), documented above. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/linux_port.h` | Retained POSIX port; Pratt/Melton provenance and the `WDSPSetThreadStartHook` declaration and thread kinds (R-R3-41) documented above. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/lmath.c` | TAPR WDSP 2.2.0 @92e842f9, Source/lmath.c | Verbatim. |
| `third_party/wdsp/src/lmath.h` | TAPR WDSP 2.2.0 @92e842f9, Source/lmath.h | Verbatim. |
| `third_party/wdsp/src/main.c` | TAPR WDSP 2.2.0 @92e842f9, Source/main.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/main.h` | TAPR WDSP 2.2.0 @92e842f9, Source/main.h | Verbatim. |
| `third_party/wdsp/src/matchedCW.c` | TAPR WDSP 2.2.0 @92e842f9, Source/matchedCW.c | Verbatim. |
| `third_party/wdsp/src/matchedCW.h` | TAPR WDSP 2.2.0 @92e842f9, Source/matchedCW.h | Verbatim. |
| `third_party/wdsp/src/meter.c` | TAPR WDSP 2.2.0 @92e842f9, Source/meter.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/meter.h` | TAPR WDSP 2.2.0 @92e842f9, Source/meter.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/meterlog10.c` | TAPR WDSP 2.2.0 @92e842f9, Source/meterlog10.c | Verbatim. |
| `third_party/wdsp/src/meterlog10.h` | TAPR WDSP 2.2.0 @92e842f9, Source/meterlog10.h | Verbatim. |
| `third_party/wdsp/src/nbp.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nbp.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/nbp.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nbp.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/netinterface_stub.c` | Nereus-original ChannelMaster-facing glue; see the glue inventory above. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/nnet.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nnet.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/nnet.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nnet.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/nnet_profile.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nnet_profile.h | Verbatim. |
| `third_party/wdsp/src/nnio.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nnio.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/nnio.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nnio.h | Verbatim. |
| `third_party/wdsp/src/nnr.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nnr.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/nnr.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nnr.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/nnr_compat.h` | Nereus-original bounded NNR ABI declarations, including the runtime-limit request. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/nnr_model_0.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nnr_model_0.c | Verbatim. |
| `third_party/wdsp/src/nnr_model_1.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nnr_model_1.c | Verbatim. |
| `third_party/wdsp/src/nnr_model_2.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nnr_model_2.c | Verbatim. |
| `third_party/wdsp/src/nnr_model_3.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nnr_model_3.c | Verbatim. |
| `third_party/wdsp/src/nnrbypass.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nnrbypass.c | Verbatim. |
| `third_party/wdsp/src/nnrbypass.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nnrbypass.h | Verbatim. |
| `third_party/wdsp/src/nob.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nob.c | Verbatim. |
| `third_party/wdsp/src/nob.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nob.h | Verbatim. |
| `third_party/wdsp/src/nobII.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nobII.c | Verbatim. |
| `third_party/wdsp/src/nobII.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nobII.h | Verbatim. |
| `third_party/wdsp/src/nurbs.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nurbs.c | Verbatim. |
| `third_party/wdsp/src/nurbs.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nurbs.h | Verbatim. |
| `third_party/wdsp/src/nurbs_fit.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nurbs_fit.c | Verbatim. |
| `third_party/wdsp/src/nurbs_fit.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nurbs_fit.h | Verbatim. |
| `third_party/wdsp/src/nurbs_spline.c` | TAPR WDSP 2.2.0 @92e842f9, Source/nurbs_spline.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/nurbs_spline.h` | TAPR WDSP 2.2.0 @92e842f9, Source/nurbs_spline.h | Verbatim. |
| `third_party/wdsp/src/osctrl.c` | TAPR WDSP 2.2.0 @92e842f9, Source/osctrl.c | Verbatim. |
| `third_party/wdsp/src/osctrl.h` | TAPR WDSP 2.2.0 @92e842f9, Source/osctrl.h | Verbatim. |
| `third_party/wdsp/src/patchpanel.c` | TAPR WDSP 2.2.0 @92e842f9, Source/patchpanel.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/patchpanel.h` | TAPR WDSP 2.2.0 @92e842f9, Source/patchpanel.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/phrot.c` | TAPR WDSP 2.2.0 @92e842f9, Source/phrot.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/phrot.h` | TAPR WDSP 2.2.0 @92e842f9, Source/phrot.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/ps3_abi.h` | Nereus-original bounded PS3 ABI declarations. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/ps_sync_stub.c` | Nereus-original retained PS routing glue; see the glue inventory above. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/resample.c` | TAPR WDSP 2.2.0 @92e842f9, Source/resample.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/resample.h` | TAPR WDSP 2.2.0 @92e842f9, Source/resample.h | Verbatim. |
| `third_party/wdsp/src/reshb.c` | TAPR WDSP 2.2.0 @92e842f9, Source/reshb.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/reshb.h` | TAPR WDSP 2.2.0 @92e842f9, Source/reshb.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/resource.h` | TAPR WDSP 2.10 @b02d5bac, Source/resource.h | Retained from 2.10. |
| `third_party/wdsp/src/resource1.h` | TAPR WDSP 2.2.0 @92e842f9, Source/resource1.h | Verbatim. |
| `third_party/wdsp/src/rmatch.c` | TAPR WDSP 2.2.0 @92e842f9, Source/rmatch.c | Verbatim. |
| `third_party/wdsp/src/rmatch.h` | TAPR WDSP 2.2.0 @92e842f9, Source/rmatch.h | Verbatim. |
| `third_party/wdsp/src/rnnr.c` | Retained Thetis NR3 extension, v2.10.3.13 @501e3f51. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/rnnr.h` | Retained Thetis NR3 extension, v2.10.3.13 @501e3f51. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/RXA.c` | TAPR WDSP 2.2.0 @92e842f9, Source/RXA.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/RXA.h` | TAPR WDSP 2.2.0 @92e842f9, Source/RXA.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/sbnr.c` | Retained Thetis NR4 extension, v2.10.3.13 @501e3f51. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/sbnr.h` | Retained Thetis NR4 extension, v2.10.3.13 @501e3f51. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/sender.c` | TAPR WDSP 2.2.0 @92e842f9, Source/sender.c | Verbatim. |
| `third_party/wdsp/src/sender.h` | TAPR WDSP 2.2.0 @92e842f9, Source/sender.h | Verbatim. |
| `third_party/wdsp/src/shift.c` | TAPR WDSP 2.2.0 @92e842f9, Source/shift.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/shift.h` | TAPR WDSP 2.2.0 @92e842f9, Source/shift.h | Verbatim. |
| `third_party/wdsp/src/siphon.c` | TAPR WDSP 2.2.0 @92e842f9, Source/siphon.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/siphon.h` | TAPR WDSP 2.2.0 @92e842f9, Source/siphon.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/slew.c` | TAPR WDSP 2.2.0 @92e842f9, Source/slew.c | Verbatim. |
| `third_party/wdsp/src/slew.h` | TAPR WDSP 2.2.0 @92e842f9, Source/slew.h | Verbatim. |
| `third_party/wdsp/src/snb.c` | TAPR WDSP 2.2.0 @92e842f9, Source/snb.c | Verbatim. |
| `third_party/wdsp/src/snb.h` | TAPR WDSP 2.2.0 @92e842f9, Source/snb.h | Verbatim. |
| `third_party/wdsp/src/ssql.c` | TAPR WDSP 2.2.0 @92e842f9, Source/ssql.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/ssql.h` | TAPR WDSP 2.2.0 @92e842f9, Source/ssql.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/syncbuffs.c` | TAPR WDSP 2.10 @b02d5bac, Source/syncbuffs.c | Retained from 2.10. |
| `third_party/wdsp/src/syncbuffs.h` | TAPR WDSP 2.10 @b02d5bac, Source/syncbuffs.h | Retained from 2.10. |
| `third_party/wdsp/src/TXA.c` | TAPR WDSP 2.2.0 @92e842f9, Source/TXA.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/TXA.h` | TAPR WDSP 2.2.0 @92e842f9, Source/TXA.h | Verbatim. |
| `third_party/wdsp/src/txgain_stub.c` | Nereus-original fixed-I/Q-gain glue; see the glue inventory above. | Retained or new local integration; original notices preserved. |
| `third_party/wdsp/src/utilities.c` | TAPR WDSP 2.2.0 @92e842f9, Source/utilities.c | Verbatim. |
| `third_party/wdsp/src/utilities.h` | TAPR WDSP 2.2.0 @92e842f9, Source/utilities.h | Verbatim. |
| `third_party/wdsp/src/varsamp.c` | TAPR WDSP 2.2.0 @92e842f9, Source/varsamp.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/varsamp.h` | TAPR WDSP 2.2.0 @92e842f9, Source/varsamp.h | Verbatim. |
| `third_party/wdsp/src/version.c` | TAPR WDSP 2.2.0 @92e842f9, Source/version.c | Verbatim. |
| `third_party/wdsp/src/version.h` | TAPR WDSP 2.10 @b02d5bac, Source/version.h | Retained from 2.10. |
| `third_party/wdsp/src/wbfm.c` | TAPR WDSP 2.2.0 @92e842f9, Source/wbfm.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/wbfm.h` | TAPR WDSP 2.2.0 @92e842f9, Source/wbfm.h | Verbatim. |
| `third_party/wdsp/src/wcpAGC.c` | TAPR WDSP 2.2.0 @92e842f9, Source/wcpAGC.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/wcpAGC.h` | TAPR WDSP 2.2.0 @92e842f9, Source/wcpAGC.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/wdsp_align.h` | TAPR WDSP 2.2.0 @92e842f9, Source/wdsp_align.h | Verbatim. |
| `third_party/wdsp/src/wdsp_platform.h` | TAPR WDSP 2.2.0 @92e842f9, Source/wdsp_platform.h | Adapted for NereusSDR. |
| `third_party/wdsp/src/wdsp_platform_posix.c` | TAPR WDSP 2.2.0 @92e842f9, Source/wdsp_platform_posix.c | Adapted for NereusSDR. |
| `third_party/wdsp/src/wisdom.c` | TAPR WDSP 2.2.0 @92e842f9, Source/wisdom.c | Verbatim. |
| `third_party/wdsp/src/zetaHat.c` | TAPR WDSP 2.2.0 @92e842f9, Source/zetaHat.c | Verbatim. |
| `third_party/wdsp/src/zetaHat.h` | TAPR WDSP 2.2.0 @92e842f9, Source/zetaHat.h | Verbatim. |

## Verification of 2.2.0

On 2026-12-20, the macOS arm64 build produced NereusSDR, nereusd and both
NNR benchmark targets. All 67 focused CTest targets passed. The three
NNR session cases in `tst_station_session` also passed, including version
advertisement, model selection and the temporary load limit. A two-second
synthetic benchmark produced 98,304 finite output samples per slot and
four distinct waveforms. These are software checks on one host. Radio,
RF, Windows and Linux acceptance remain open.
