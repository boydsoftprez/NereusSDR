# CW Premium on Raspberry Pi 4 and Hermes Lite 2

## What changed in the core RX path

The [#924 kernels](pi4-hl2-nnr.md) preserve the TAPR network evaluation
order. GCC 14.2 generated faster code on both bench systems when we disabled
the first scheduling pass, enabled register renaming and tuned for Cortex-A72
together. Tuning for Cortex-A72 alone had little effect in #924.

Apply those options only to WDSP's `nnet.c` in GNU C Linux ARM64 Release
and RelWithDebInfo builds. `-mtune` leaves the instruction set unchanged.
Keep the same model files, floating-point options, audio buffer sizes, thread
priorities and receiver settings. The control and relaxed benchmark objects
remain independent. Other ARM64 processors and compiler releases may differ.

## CPU comparison on 22 December 2026

These are mean thread CPU milliseconds per 4,096 audio frames, with 85.33 ms
available. Each pair compares #924 (`0ebf4697a`) with this compiler change.
Both systems used GCC 14.2, Release, `-march=armv8-a`, idle scheduling on
CPU 2 and the same FFTW wisdom within a pair. Premium values average three
paired runs in alternating order. Standard values use one pair. All pairs
produced byte-identical audio. Neither Pi reported throttling.

| Model | Pi 4 before → after | CPU saved | Pi 5 before → after | CPU saved |
| --- | ---: | ---: | ---: | ---: |
| Voice Standard | 29.72 → 27.54 | 7.4% | 10.59 → 10.03 | 5.3% |
| Voice Premium | 61.22 → 57.05 | 6.8% | 22.17 → 21.20 | 4.4% |
| CW Standard | 31.65 → 29.00 | 8.4% | 11.16 → 10.56 | 5.5% |
| CW Premium | 68.45 → 63.27 | 7.6% | 23.93 → 22.43 | 6.3% |

Build the normal `nereus-nnr-bench` at both revisions and follow the
[benchmark procedure](pi4-hl2-nnr.md#reproducible-signal-comparison).
Use five seconds per run, 47 timed blocks, and share wisdom with
`--wisdom-out` and `--wisdom-in`. The additional general-loop check passed
for all four models in both Release and RelWithDebInfo. A compile database
check found the options on only the intended object and none in Debug.

For a closer simulation of the Pi 4 worker, feed 512 input pairs at 384 kHz
through `fexchange2` for each 64-frame output call, using 64 as the DSP buffer
size. Group 64 calls per timed interval and skip 16 warm-up intervals. This
differs from the earlier 4,096-sample DSP buffer trial. The synthetic signal
was 1.5 kHz LSB. Both channels compared byte for byte for both models.

| Model | Mean elapsed ms | Peak ms | Intervals over 85.33 ms out of 120 |
| --- | ---: | ---: | ---: |
| Voice Premium | 68.03 → 64.37 | 84.07 → 79.21 | 0 → 0 |
| CW Premium | 83.60 → 77.85 | 97.71 → 90.82 | 28 → 4 |

## Live single-slice receive

The Pi 4 received at the station's existing 384 kHz with transmit off, no
clients and a copy of the Wavelog profile. The candidate combined the new
NNR object with the separate P1 speaker correction (`8ac039a25`) on the
same Wavelog, #921 and #922 base as the [earlier trial](pi4-hl2-live.csv).
The test daemon logged actual running slot, worker and speaker counters and
P1 I/Q gap signals every second. It was never part of the production build.
Use the fourth running sample as the baseline as in #924. The short CW
measurement is the first 63 seconds of the long run.

| Slot 3 CW Premium | Seconds | Audio frames/s | Worker busy | Underruns | Frames trimmed |
| --- | ---: | ---: | ---: | ---: | ---: |
| #924 | 63 | 46,824 | 98.70% | 70 | 0 |
| Combined, matched window | 63 | 48,005 | 95.18% | 0 | 0 |
| Combined, timed test | 165 | 48,002 | 95.21% | 7 | 7,672 |
| Combined, through last CW sample | 167 | 47,979 | 95.21% | 11 | 8,813 |

The [per-second counters](pi4-cw-live.csv) include the transition. The last
two seconds before the model switched added four underruns as the test
controller reconnected over SSH. This timing is a correlation. The last
sample precedes the request to switch to Voice Premium. The CSV resets
time, work and busy duration at the first sample of each slot. Speaker and
gap counters remain cumulative across slots.

Two further underruns and 2,187 trimmed frames preceded the CW baseline.
The measured mean meets the 48 kHz rate with little margin. In one second
the worker completed 684 blocks of 64 frames against 750 expected. Four
underruns accumulated before the trim counter rose. Over the next three
seconds the worker completed 755, 793 and 785 blocks and the queue trimmed
6,581 frames. The P1 correction prevents counting samples due in a sender
burst as surplus. It cannot supply missing mixer output. A trim in the same
second as an underrun does not establish which happened first.

The offline receive simulation demonstrates occasional over-budget processing
even without network traffic. The live CW run had zero forward I/Q gap
signals (`P1RadioConnection.cpp`, EP6 sequence handling). This counter is
rate limited and does not measure late but intact delivery. Host UDP receive
buffer errors stayed flat during the sampled interval despite one increment
in the interface-wide RX drop count. No trace identifies that packet as HL2
traffic. Work on the host during the measurement can also perturb timing.
No blanket conclusion about LAN jitter follows from these counters.

Voice Premium on the same build completed 48,005 frames/s at 76.10%
worker busy over 138 measured seconds. One underrun and 1,107 trimmed
frames occurred together in the first measured second. The latest mixer
write was 15.5 ms old at that underrun. No further events or I/Q gap
reports occurred. Compared with one underrun in 176 seconds on #924,
this is insufficient evidence of a live reliability gain for Voice.

## Remote playback boundary

A separate prior #924 session with two 384 kHz receivers and Voice Premium
on one produced 1,037,760 source frames over 39.007 seconds, about 26,600/s.
Core recorded zero source drops and gaps up to 165 ms between sends for
40 ms packets. It accepted 526 of 526 sends at the last periodic sample,
then recorded four rejections by disconnect. Send acceptance does not
establish delivery to the Mac. The shortage was already present upstream
of transport. The one-slice results do not qualify two-slice or remote
playback, and this session did not measure end-to-end packet loss.
