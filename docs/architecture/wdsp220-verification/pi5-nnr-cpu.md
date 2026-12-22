# Raspberry Pi 5 NNR CPU follow-up

On 2026-12-21 the optimized Linux ARM64 build used 42–46% less elapsed
processing time per block than the original WDSP 2.2.0 integration. All four
models produced byte-identical output relative to that integration. The results
measure the standalone NNR stage on the G2E's Pi 5. The station ran `p1-9aac203f8`
during those original measurements. The later live tests below used a
temporary optimized build with the station’s Wavelog changes.

## After the WDSP merge

On December 21, the stock G2E's Pi 5 repeated the four comparisons against
the merge of [#916](https://github.com/boydsoftprez/NereusSDR/pull/916).
The [eight timed runs](pi5-nnr-after-916.csv) compare `b0d7e23b0` with
`c65701a01` using the latter's benchmark in both builds, GCC 14.2 and
`-march=armv8-a -O3`. The output of each optimized model matched its
reference byte for byte. This is a separate run from the three-trial
medians below.

| Model | Mean elapsed per block, ms | Mean thread CPU per block, ms | Late blocks out of 59 |
| --- | ---: | ---: | ---: |
| Voice Standard | 40.50 → 23.73 | 35.54 → 20.78 | 0 → 0 |
| Voice Premium | 85.87 → 50.07 | 76.35 → 43.88 | 19 → 0 |
| CW Standard | 43.46 → 24.94 | 38.40 → 21.91 | 0 → 0 |
| CW Premium | 97.55 → 53.88 | 86.35 → 47.54 | 59 → 0 |

Each model processed six seconds of synthetic audio in a separate process
on CPU 2 with idle scheduling and 35 ms of rest outside each timed block.
The first 12 blocks warmed up the model. The slowest measured optimized
block took 74.12 ms against an 85.33 ms deadline. The Pi stayed at 2.4 GHz
with no throttle flags. The single-stream Core ran the station's existing
logbook build throughout. From 19:45:47 to 19:47:03 local time, its source
averaged 48,000 frames/s. Its speaker underrun count held at 21,318. There
were no source drops, send rejections or radio send errors.

### Reproduce the audio comparison

On Linux ARM64, the optional reference executable compiles the original
general convolution loops from the same checkout. The normal benchmark
links the production WDSP library. Neither benchmark is installed.

```sh
cmake --build build --target nereus-nnr-bench-reference nereus-nnr-bench
python3 scripts/verify-nnr-output.py build/nereus-nnr-bench-reference build/nereus-nnr-bench
```

The reference exports FFTW wisdom for each slot and the candidate imports
it. Independent timing-based plan selection produced a last-bit difference
even between two runs of the same Mac executable. The check requires
exact equality with shared plans and still rejects the relaxed-math build.

### Packaged receiver comparison

A separate offline ARM64 check exercised the WDSP entry points exported by
three Core libraries. The first was a copy of the installed G2E logbook
build, verified by SHA-256. The second was the same build relinked with
only the optimized `nnet.c` object. The third came from the clean Debian
package at `22667612b`. Both optimized builds passed isolated startup.

The test fed a synthetic 1.5 kHz tone through `fexchange2` in LSB at
1.536 MHz on the first channel and 768 kHz on the second. It verified
the active model with `GetRXANNRStatus`, warmed up for 16 DSP blocks,
then compared both output arrays for 48 blocks of 4,096 samples at
48 kHz per channel. Each reference case supplied FFTW wisdom to the other
two runs. All seven cases produced byte-identical, finite output across
the three builds. The cases covered each model alone, both Standard
models together, both Premium models together and a two-channel control
with NNR off. This checks the packaged receiver code with synthetic input.
The live G2E kept its original Core during this offline comparison.

### Live G2E receive tests

The stock G2E ran the optimized logbook library from the packaged
comparison under a temporary service override. The installed daemon and
library stayed on disk. A test-only driver in a copy of the corresponding
daemon selected the reducer on each RX channel, checked the running
model slot and monitored transmit state. The driver used the station
model to add and remove the second receiver. Both receivers used the
same frequency on independent DDC streams from ADC0. The Mac client
stayed open. The CW slots were processing the received audio in the
existing mode. CW reception quality was outside this test.

The [live counters](pi5-nnr-live.csv) cover the stable portion of each
step. Model slots 0 and 1 are Voice Standard and Premium. Slots 2 and 3
are CW Standard and Premium. Process CPU includes the rest of the Core.
100% equals one of the Pi's four cores. CPU uses Linux process user and
system ticks divided by wall time, starting about three seconds into each
step. Audio rates use the first and last complete periodic reports inside
that interval. The radio speaker and Mac playback have separate counters.

| Stream rates, kHz | NNR | Core CPU | Audio interval, s | Source frames/s | New speaker underruns |
| --- | --- | ---: | ---: | ---: | ---: |
| 768 | Off | 74.4% | 22 | 47,997 | 0 |
| 768 | Voice Standard | 100.3% | 24 | 48,000 | 0 |
| 768 | Voice Premium | 123.1% | 24 | 48,000 | 0 |
| 768 | CW Standard | 107.4% | 26 | 48,000 | 0 |
| 768 | CW Premium | 135.1% | 26 | 48,000 | 0 |
| 768 + 768 | Off | 96.8% | 28 | 48,002 | 0 |
| 768 + 768 | Both Standard | 156.5% | 34 | 48,002 | 0 |
| 768 + 768 | Both Premium | 201.0% | 48 | 48,000 | 1 |
| 1,536 + 768 | Off | 117.7% | 26 | 48,000 | 0 |
| 1,536 + 768 | Both Standard | 176.3% | 28 | 48,000 | 0 |
| 1,536 + 768 | Both Premium | 232.0% | 38 | 47,997 | 6 |
| 1,536 + 768 | Off again | 117.4% | 12 | 48,000 | 0 |

In the last Premium window, the two WDSP receiver threads used about
57% and 67% of one core each. The source delivered 1,823,936 frames
while the radio sent 28,501 packets of 64 frames. The net difference
was just 128 frames, despite six underruns and 5,568 trimmed frames.
The earlier sustained shortfall below did not recur. These observations
point to variation in delivery timing. They do not identify which stage
ran late. No source drops, rejected sends, radio packet drops or send
errors appeared in the measured intervals. The Pi reported no throttling.

Outside the table the speaker count was already one on the first report.
It rose once when adding the receiver, once at each primary rate change
and once just after disabling the Premium pair. Spectrum queue drops
began with NNR off at the higher rate and reached 94 reported drops.
The CSV counts warning messages, each of which can cover multiple drops.
Mac playback reported 26 underflows and 14 missing packets by the last
minute report before rollback, across the run including transitions.
The client counters cannot be assigned to individual models at that
reporting interval.

All transmit checks stayed clear. The original Core and its settings
were restored, both installed binary hashes verified and the same Mac
client reconnected. This run measured the optimized Core only. The
matched speed comparison above comes from the standalone benchmark.

### Earlier station logs

During the earlier two-stream interval, the channel-rate log and ten-second
I/Q counts agreed on 1.536 MHz and 768 kHz. For Protocol 2 the partial
PureSignal configuration in `DDCAssign fire` is an observation, as described
in `src/models/RadioModel.cpp:24761–24765`. From 19:08:27 to 19:09:59
the running Core delivered about 42,927 source frames/s and added 342 radio
speaker underruns. After the second stream closed at 19:10:51, the same
audio context held 48,000 frames/s with zero additional underruns from
19:15:01 through 19:43:31. No source drop or send rejection was recorded
in either interval. The FFT input queue also reported drops.

In the 92-second two-stream window, the speaker sender maintained its
cadence of 69,000 packets of 64 frames each. The audio source counted
3,949,248 frames against 4,416,000 speaker frames. The 466,752-frame gap
is consistent with a shortfall in the mixed audio supply. Protocol 2
sends silence while the speaker ring refills
(`P2RadioConnection.h:1036`, `P2RadioConnection.cpp:3040–3063`,
`RadioConnection.h:1478–1504`). The single-stream comparison had no gap.
These counters cannot attribute the shortfall to one DSP stage.

A separate synthetic channel stress check on the Pi stopped at one new
speaker underrun during a two-channel case with NNR disabled in the test
process. Its source still averaged 47,999 frames/s over the surrounding
64 seconds. The following 248 seconds had zero additional underruns.
The remaining channel checks ran in a Linux ARM64 VM. Two real
WDSP RX channels at the measured rates processed 4.096 seconds of generated
I/Q after 16 warm-up blocks. Combined process CPU fell from 1.91 to 1.10 s
for the two Standard models and from 4.45 to 2.39 s for the two Premium
models. Those checks exercised the WDSP exchange and model readback. The
station's mixer, network and radio speaker were outside the VM test.

## Original matched runs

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

For simultaneous receivers, start with the Standard pair. Investigate
speaker buffer occupancy and mixer delivery intervals under the Premium
pair in a separate change. The short steady windows above cannot establish
long-term reliability or rule out glitches during tuning.
