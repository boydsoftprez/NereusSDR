# WDSP 2.2.0 on the G2E Raspberry Pi 5

Bench date 2026-12-21. The Pi ran the live arm64 Core from `db3df6ba4`
during these measurements. The benchmark used the same WDSP sources.
The later remote control changes leave the NNR implementation unchanged.

## Model timing

[All twelve measurements](pi5-nnr.csv) include the full output checksums.
Each model produced finite nonzero output, identical across its three runs
and distinct from the other models. This checks reproducibility. Assessing
speech intelligibility and CW readability requires matched listening tests.

| Slot | Network | Median processing time as % of budget | Range | Worst run p99 per block | Slowest block |
| --- | --- | ---: | ---: | ---: | ---: |
| 0 | Voice Standard | 41.79% | 41.11–42.36% | 42.47 ms | 43.07 ms |
| 1 | Voice Premium | 89.01% | 88.85–91.25% | 91.64 ms | 95.28 ms |
| 2 | CW Standard | 44.42% | 44.35–46.67% | 47.07 ms | 49.59 ms |
| 3 | CW Premium | 100.30% | 99.86–102.34% | 93.71 ms | 100.03 ms |

Each 4096-sample input block at 48 kHz has 85.33 ms to finish. Both
Standard models had headroom. Voice Premium exceeded the deadline on
individual blocks in every run. CW Premium exceeded its average time
budget twice. Prefer Standard on a busy Pi. No load threshold or default
was changed.

The standalone `nereus-nnr-bench` process ran at nice 15, without affinity,
using normal `nnet.c` and flush-to-zero off. Pass orders were 0/1/2/3,
3/2/1/0 and 2/0/3/1. The command for each slot was
`nice -n 15 ./nereus-nnr-bench --seconds 20 --slot "$slot" --dump signal.raw`.
One second of warm-up leaves approximately 19 seconds of measured audio.
A percentage measures elapsed processing time divided by audio duration
on one processing thread. The live Core and other work shared the Pi, so
scheduling delay counts. Samples at the run boundaries showed 2.4 GHz,
55.1–59.5 °C and a zero throttle mask. This was an extra synthetic load
alongside the receiver. The numbers cannot identify the cause of an
individual live audio glitch or predict the maximum slice count.

## Audio observations

- Six transmit starts in existing logs each coincided with one additional
  radio-speaker starvation event. The preceding build showed the same
  pattern at four starts on December 20. All six current microphone reports
  recorded zero underruns, overflows and dropped frames. QA did not key
  the transmitter. See `RadioConnection.h:1478–1500` and
  `P2RadioConnection.cpp:3040–3054`. The first short read
  after priming counts once per interruption. Silence keeps the codec clocked while the
  source is absent. The speaker output regression covers re-priming.
- During the extra benchmark load the radio-speaker counter rose from 9
  to 17. It remained at 17 through 09:39 local time. The Core reported
  zero source drops, rejected sends and radio send errors. No additional
  ADC overload or non-finite I/Q was observed in this interval.
- The Mac playback stream reported 30 additional rate matcher underflows
  in the interval ending 09:23:10 and one more by 09:36:17. At 09:37:18
  the stream showed 41 missing packets out of 49,822 expected, 31
  underflows and zero overflows. A counter alone cannot determine audibility.
  Compare matched runs with no background benchmarks before changing timing.
- Both Core builds retried the local ALSA default speaker about every two
  seconds with error 524. The only listed playback devices were HDMI and
  both ports reported disconnected. The radio speaker and streamed desktop
  outputs are separate. If local Pi playback is required, supply a working
  output and confirm the selection. The bench preserved all sound settings.

## Nulling acceptance

The [protocol contract](../diversity-control-v1.md) identifies why the
single-ADC G2E is ineligible. The paired desktop test uses an Orion MkII
assignment, real WDSP and coherent synthetic samples. It verifies acquisition
through to the remote Nulling indication, manual phase and gain restoration,
control loss, stale requests, v1 interoperability and denial on G2E.
A separate mixer test requires residual power below 10% for its synthetic
input. A two-antenna RF test still needs a synchronized dual-ADC radio,
a wanted signal and a shared interferer.

## Package startup

The first incremental arm64 package passed dependency and version checks
but crashed at startup. The previous package was restored. The failure
reproduced offline. The allocator in `DaemonApp::start` still reserved
14,272 bytes for `RadioModel` while the same arm64 compiler and current
header reported 14,336. Copying files with preserved timestamps into an
already built tree had left some consumers compiled against the prior
class layout.

Build from a consistent source snapshot. When using an incremental build
directory, ensure updated headers are newer than their dependent objects.
Before installing a bench package, run this check from the repository root
with a local Debian runtime image of the same architecture and a package path.

```sh
scripts/smoke-nereusd-deb.sh "$image" "$deb"
```

The check runs the extracted package against its own Core library. A
disposable container has no network, station profile or radio access.
It must reach the started message, remain alive until the timeout and
respond to shutdown. The failed package reproduced exit 139 in this test.
The previous bench package passed.

The rebuilt package for source commit `2fc2ec686` passed three isolated
starts and the packaged allocator reserved 14,336 bytes. The P1 tag
`p1-9aac203f8` uses the first nine hex digits of the SHA-256 of
`git diff db3df6ba4 2fc2ec686 -- src`. The rebuilt Debian package is
`2026.12.2+qa20261221.p1b9aac203f8`, SHA-256
`df0ebc85b3aaece3e194544a3e19cd74c3914865a583acc8655eb00585653256`.
The build and test report covers 47 focused CTest entries plus six
remote playback and clock checks. All passed. Ten consecutive runs of
the paired desktop nulling cases also passed.
