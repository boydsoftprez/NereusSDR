# Raspberry Pi 5 NNR CPU follow-up

On 2026-12-21 the optimized Linux ARM64 build used 42–46% less elapsed
processing time per block than the original WDSP 2.2.0 integration. All four
models produced byte-identical output relative to that integration. The results
measure the standalone NNR stage on the G2E's Pi 5. The running station Core
remained on `p1-9aac203f8` throughout.

## Matched runs

Each percentage is the median of three runs, expressed as a fraction of the
85.33 ms available per 4,096 samples at 48 kHz. Elapsed time includes scheduling
delays. CPU time counts the benchmark thread alone. The late counts sum all
177 measured blocks per build and model.

| Model | 2.1.0 elapsed | 2.2.0 elapsed | Optimized elapsed | 2.2.0 CPU | Optimized CPU | Late before → after |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Voice Standard | 40.91% | 41.88% | 24.11% | 40.10% | 23.09% | 0 → 0 |
| Voice Premium | 88.25% | 90.08% | 51.08% | 86.03% | 48.63% | 55 → 1 |
| CW Standard | — | 45.45% | 25.57% | 43.41% | 24.37% | 0 → 0 |
| CW Premium | — | 102.28% | 55.24% | 97.68% | 52.82% | 123 → 0 |

[All 30 runs](pi5-nnr-cpu.csv) record elapsed and thread CPU times, output
hashes, frequency, temperature and the radio-speaker counter. The slowest
optimized Voice Premium block took 91.15 ms. The reduction in thread time is
comparable to the wall-time reduction. No model selection, overload policy,
thread placement in the application or DSP parameter changed.

### Method

- Build the WDSP and benchmark targets for Debian trixie ARM64 with GCC 14.2,
  Release `-O3 -DNDEBUG`, FFTW 3.3.10 and the same dependencies. Compare
  `49005f8ae` (2.1.0, voice only), `cbc5a574d` (2.2.0) and this change.
  The older benchmark received equivalent clock, deadline and rest
  instrumentation around its original `xnnr` call. Both versions use the
  same deterministic generator. Compare output only within a WDSP version.
- Run each slot separately with the command below. Use 6 seconds of generated
  audio, discard 12 warm-up blocks and time the remaining 59. Sleep outside
  both timed regions. Rotate slot order and reverse build order across runs.
  Use CPU 2 and idle scheduling to limit competition with the radio worker on
  CPU 3. These settings differ from the earlier [unpaced bench](pi5-bench.md).
  End-of-run readings showed 2.4 GHz and 55.65–57.85 °C, with no throttling.
- The Core received I/Q throughout the timed runs. The Mac entered clamshell
  sleep at 10:26:36 local time and its session timed out at 10:27:19.
  The timed sequence ended at 10:30:13. Use the separate connected check
  below for conclusions about remote playback.

```sh
chrt -i 0 ./nereus-nnr-bench --cpu 2 --slot "$slot" --seconds 6 --rest-ms 50 --dump signal.raw
python3 scripts/verify-nnr-output.py /path/to/stock/nereus-nnr-bench /path/to/optimized/nereus-nnr-bench
```

## Why the change works

TAPR's `NNET_PROFILE` timers measured 320 frames after 64 warm-up frames.
Encoder and decoder together accounted for 73–78% of the original inference
time. CW Premium spent 57% in the decoder alone. These shares use measured
stage times. The upstream profiler's fixed 16 ms frame denominator does not
apply to CW Premium's 8 ms hop.

For five taps with stride two the encoder can process independent bins
together. The decoder updates neighboring even and odd bins in one pass,
preserving each bin's tap order and handling the edges separately. GCC
reported 16-byte vectorization for both loops. The general implementation
remains available for different layouts and other platforms. The relaxed
math and grouped recurrent-row experiments changed low-order output bits
and were excluded.

## Fidelity and audio checks

- The [output check](../../../scripts/verify-nnr-output.py) requires the
  full expected length, finite nonzero audio and exact equality for all four
  slots. It rejected a relaxed-math build. Independent Linux ARM64 tests
  compared 16,384 decoder updates across input lengths 2–257 to the
  five-tap scatter loop, including AddressSanitizer and UBSan runs.
- After reconnecting, the Mac streamed from the unchanged Core while six
  optimized single-model runs exercised all slots on the Pi. Both Premium
  models ran twice. Each call had 25 ms of rest outside timing. Two concurrent
  Standard processes then shared CPU 2 with 65 ms of rest per block.
  All 472 blocks met their deadlines and all hashes matched. The concurrent
  pair consumed 24.13% and 25.33% of a core in thread CPU time.
- From 11:03:55 to 11:04:32, the radio-speaker underrun count held at seven.
  The Core had zero source drops, rejected sends and radio send errors. Mac
  reports bracketing this interval showed zero missing packets, zero playback
  underflows and an unchanged 14 overflows since reconnect. Earlier exploratory
  runs stopped on radio-speaker underruns. The counters also moved between
  runs, so no specific cause is established.
- Separate 30-second concurrent pairs in an ARM64 Linux VM reproduced the
  reference output for both Standard and both Premium models. Concurrent
  processes approximate inference contention. They do not exercise the
  full multi-slice mixer or remote transport on an optimized daemon.

A follow-up station soak with the optimized Core should cover normal tuning,
multiple real slices and output devices on a scheduled maintenance window.
The benchmarks provide no guarantee that every station can run Premium
without an occasional missed deadline.
