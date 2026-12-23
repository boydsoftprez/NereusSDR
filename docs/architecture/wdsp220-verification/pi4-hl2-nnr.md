# Raspberry Pi 4 and Hermes Lite 2 NNR

On 22 December 2026, a single 384 kHz receiver sustained Voice Premium at
the nominal 48 kHz audio rate. CW Premium still fell behind on the live radio.
All four bundled models produced byte-identical output against the
[#921 merge](https://github.com/boydsoftprez/NereusSDR/pull/921) (`ffd4b22b3`).
These results cover Linux ARM64 on this Pi 4. They do not establish performance
for two receivers, the Pi 5 or remote playback.

## Live receive

The [live measurements](pi4-hl2-live.csv) used the same Pi 4, HL2, 384 kHz
input, one slice, no attached clients and transmit off. Both Core builds
included the station's existing Wavelog and #922 audio work. A temporary
daemon read back the selected WDSP slot, running state, worker counters and
radio speaker counters once a second. It ran on a copy of the station profile.
The comparison changed only the WDSP network implementation in the Core library.

The matched Voice Premium trials reproduced the overload without any Mac
stream. In the first 42 measured seconds, #921 completed 40,923 frames/s
at 99.62% DSP busy with 293 speaker underruns. The candidate completed
48,000 frames/s at 81.20% busy with zero underruns. The longer trial
averaged 47,999.9 frames/s at 81.26% busy over 176 measured seconds and
had one underrun. The first 42 seconds are part of that longer trial.
The throughput improvement is repeatable. Glitch-free audio remains unproven.

| First candidate pass | Seconds measured | DSP busy | Audio frames/s | Speaker underruns |
| --- | ---: | ---: | ---: | ---: |
| Off | 52 | 8.8% | 48,000 | 0 |
| Voice Standard | 23 | 45.5% | 48,003 | 0 |
| Voice Premium | 83 | 82.0% | 47,996 | 2 |
| CW Standard | 24 | 58.2% | 48,000 | 2 |
| CW Premium | 63 | 98.7% | 46,824 | 70 |

Each row starts with the fourth valid one-second sample after selection.
Frames/s is the change in completed WDSP blocks times 64, divided by elapsed
monotonic time. Busy time includes the in-progress block. The worker reports
a 1,333 µs period. NNR performs a network evaluation only when a hop fills
(`third_party/wdsp/src/nnr.c`, input accumulator). For Voice Premium, one
16 ms hop spans twelve 64-frame calls. A slow individual call is expected.
Use sustained throughput and the speaker ring counters to judge starvation.
Those counters cover the HL2 output path. They cannot measure Mac playback,
and the isolated underruns on models keeping up remain unexplained.

## Reproducible signal comparison

[Benchmark data](pi4-hl2-nnr.csv) uses `base` for #921 and `final` for this
change. Both were compiled with GCC 14.2, `-march=armv8-a -O3`. Each NNR
trial used a fresh process, idle scheduling on CPU 2, five seconds of
deterministic input and no added rest. There were 47 timed blocks after
warm-up. Each 4,096-sample block represents 85.33 ms at 48 kHz.

| Model | Mean NNR thread CPU, ms | CPU reduction | Mean elapsed, ms | Late blocks |
| --- | ---: | ---: | ---: | ---: |
| Voice Standard | 43.46 → 30.05 | 30.8% | 43.46 → 30.19 | 0 → 0 |
| Voice Premium | 92.30 → 60.36 | 34.6% | 92.53 → 60.42 | 47 → 0 |
| CW Standard | 45.23 → 31.69 | 29.9% | 45.40 → 31.71 | 0 → 0 |
| CW Premium | 97.46 → 68.15 | 30.1% | 97.71 → 68.45 | 47 → 0 |

Build the two focused targets in a configured Linux ARM64 Release tree.
The reference target uses the general TAPR loops. To repeat the #921 comparison,
use the normal benchmark from a separate build of `ffd4b22b3` as the first
argument instead. The verifier shares FFTW wisdom and checks all samples.

```sh
cmake --build build --target nereus-nnr-bench-reference nereus-nnr-bench
python3 scripts/verify-nnr-output.py build/nereus-nnr-bench-reference build/nereus-nnr-bench
for slot in 0 1 2 3; do
    chrt -i 0 taskset -c 2 build/nereus-nnr-bench --slot "$slot" --seconds 5
done
```

The separate `rx384` harness passed a synthetic 1.5 kHz LSB signal through
`fexchange2` with 512 input pairs per 64 stereo frames and a 4,096-sample
DSP buffer. It checked the running slot, warmed up for 16 blocks and compared
both output channels over 48 timed blocks. These offline passes omit radio
transport, the mixer and other live Core work. The longer candidate timings
used 720 blocks per model, retaining no audio. No throttling flags were set.

| Model | 48-block mean elapsed, ms | 720-block mean, ms | Maximum, ms | Late out of 720 |
| --- | ---: | ---: | ---: | ---: |
| Voice Standard | 47.42 → 34.42 | 34.53 | 44.03 | 0 |
| Voice Premium | 96.92 → 66.42 | 65.64 | 103.89 | 1 |
| CW Standard | 53.92 → 39.92 | 39.15 | 52.05 | 0 |
| CW Premium | 105.17 → 76.42 | 75.47 | 91.96 | 3 |

## What changed in the core RX path

TAPR WDSP 2.2.0 (`92e842f`, `Source/nnet.c`) evaluates the recurrent gates
by taking one dot product per output row and applying the gate equations.
Its decoder accumulates transposed convolution taps into the output.
TAPR's profiler attributed 46.9% of Voice Premium time to the two dual-path
layers and 34.9% to decoding. CW Premium spent 39.4% and 44.5% respectively.
Tuning for the Cortex-A72 alone made little difference.

* At load time, interleave 16 output rows of each eligible matrix. Each
  accumulator still visits inputs in the original order. Two independent
  temporal bins share a weight read. The forward and backward recurrence
  across frequency remains sequential.
* Prepare decoder weights in traversal order. Keep 16 even/odd output pairs
  in NEON registers while accumulating 16 input channels. Handle the two
  boundaries separately to avoid reading outside the input. The decoder
  uses double-precision fused multiply-add on the tested ARM64 build.
* Additional weight storage per loaded model is about 1.59, 3.55, 1.62
  and 1.68 MiB for slots 0–3, respectively, computed from the bundled tensor
  shapes. The original weights remain available for unsupported geometry or
  failed packing allocations. No new worker, audio callback allocation,
  model, parameter, rate or scheduling changes are required.

The exact comparisons also passed with packing allocations forced to fail
in a scratch build. AddressSanitizer and UndefinedBehaviorSanitizer found
no errors on the four models. A separate instrumented check compared eleven
decoder geometries over nine calls each, including a state reset. Three
used the packed kernel and eight exercised the original paths by varying
channel count, frequency length, kernel, stride or padding.
