# G2E and Mac receive audio, 2026-12-22

A late packet after a loss can leave the native speaker silent even with
more audio queued. Replaying the second measured arrival sequence through
the Mac receiver reproduced this failure. The G2E's radio speaker uses a
separate queue upstream of the Mac network link.

## Path measurements

The paired Wavelog builds stayed running. The Mac route to the Pi used
ZeroTier on this visit. The earlier December 21 measurements used a
different client address. These results describe the December 22 route.

The independent test sent numbered 240-byte UDP datagrams at 40 ms
intervals from the Pi, with synthetic contents, a monotonic send time
and a wall-clock timestamp. A separate socket on the Mac recorded the
kernel receive timestamp with SO_TIMESTAMP and the application read
time. Intervals between consecutive sequence numbers on each machine
do not require the two clocks to agree. A sequence gap between received
packets counts as an internal loss. The table excludes the first run's
14 missing leading and one missing trailing datagram from that column.

| Local time | Sent | Received | Internal losses | Longest consecutive send spacing | Longest consecutive kernel arrival spacing |
| --- | ---: | ---: | ---: | ---: | ---: |
| 10:51:57–10:54:56 | 4,500 | 4,469 | 16 | 42.7 ms | 149.8 ms |
| 10:57:14–10:58:59 | 2,625 | 2,617 | 8 | 40.1 ms | 152.6 ms |
| 11:08:20–11:10:19 | 3,000 | 2,974 | 26 | 40.2 ms | 225.0 ms |

At 10:53:24 the Pi sent consecutive probes 40.1 ms apart. They reached
the Mac kernel 149.8 ms apart. The test process read the second one
0.1 ms later. Nereus logged a 148 ms media callback gap ending within
1 ms of that arrival. At 10:58:59 a 152.6 ms kernel gap coincided with
a 151 ms Nereus gap. Arrival jitter is present before application
processing. Sixteen of the 24 internal losses fell near seconds 12, 27,
42 or 57 of the minute. The pattern recurred with a different start
time. The measurements cannot localize the loss to a particular hop,
overlay implementation, local connection or ISP. The test and Nereus
used separate flows, so their individual losses need not coincide.

Core reports spanning 164 s after a reconnect in run one and 104 s in
run two showed 48,000 source frames/s, maximum send intervals of 45.6
and 43.5 ms, and no increases in rejected sends, source drops, radio
send errors or speaker underruns. The Mac reconnected during the first
run. Its playback underflow counter moved from 13 to 19 between the
10:58:09 and 10:59:09 reports. A minute counter cannot assign those six
underflows to specific packets.

The third run included one reordering. We counted missing sequence
numbers after collecting all arrivals. At 11:08:41 two datagrams sent
40 ms apart reached the Mac kernel 225 ms apart. The reader picked up
the latter 0.1 ms later. The 99th percentile kernel-to-reader delay
was 0.21 ms. Over 116 s of Core reports the source supplied 5,568,064
frames and the sender accepted 2,900 packets with a maximum spacing
of 43.5 ms. Speaker underruns, trims, source drops, send rejections
and radio send errors did not increase. In an overlapping window of
the same Mac session (11:08:07–11:10:08), the live receiver counted
224 additional underflows and 28 additional missing packets. The two
windows have different boundaries.

### Comparison after automatic reconnection

The original w2 Mac client automatically reconnected at 11:47:53.
Core media logs show a change from the ZeroTier host addresses to a
direct UDP pair discovered through the remote service (both candidates
server reflexive). SSH over ZeroTier briefly failed, then recovered.
The installed Pi Core process stayed up. We did not change route
preferences. The app classifies an address in the subnet of any active
interface as on this network, including this virtual interface. See
`StationConnectionAttempt::pathFor` in `StationClient.cpp` and the
ranks in `PathRacer.h`. A local rank does not measure path quality.

From 11:52:37 to 11:55:07, the Pi sent 3,750 further probes to the
Mac's ZeroTier address. All arrived in order, with a 99th percentile
arrival interval of 70.7 ms. At 11:54:01, a pair sent 40 ms apart
reached the kernel 438.4 ms apart, with 0.3 ms to the application
after the second one. Over the surrounding minute on the other route
(11:53:56–11:54:57), Mac audio gained 1,525 admitted packets and no
losses, dry reads or new concealments. Both Wavelog and the patched
library replayed the probe sequence with 12 concealed intervals and
zero dry reads at all three callback sizes. This fourth trace shows
why arrival delays and loss should be reported separately.

By 11:58:59 the original Mac receiver had recorded 16,565 expected
packets and zero missing, yet 28 dry reads. A build and a file transfer
overlapped this later observation. Differences between paths and between
time windows cannot pin the problem on one link or one application.

## Native playback

The receiver's own matcher already uses AudioJitterBuffer::concealExpectedNow
when a missing interval blocks the next device read. The native device
matcher excluded this case whenever a later packet was queued. A delayed
successor moves the projected loss deadline past the device deadline.
The native path now invokes the same concealment when the device cannot
cover the next worker wake. This affects the shared receive path on
all platforms using the native device matcher.

The third run exposed two further cases. A second arrival gap after
early release can exhaust the device while the queue is empty. At
the base hold we now permit concealment when a packet interval has
elapsed since the last admission and a dry read is imminent. A late
copy of the most recently concealed packet can also play early when
its source position matches the last one submitted. A deeper rewind
keeps its deadline. Startup, normal reordering, clock matching and
configured delay stay unchanged.

In tst_remote_audio_receiver the old +108 ms successor case allowed
two dry reads before the projected deadline. A +119 ms case allowed
seven. Both now conceal the single gap before starvation. A separate
+88 ms case checks that the receiver waits through the normal reorder
deadline when audio is available.

An offline replay used the real Opus receiver and device matcher with
a simulated 48 kHz device. After four seconds of steady playback, the
test submitted generated 997 Hz tone packets with the measured sequence
gaps and relative kernel arrivals rounded to 1 ms. The first received
sequence started the trace. The final drain was 80 ms. These are dry
device reads, not durations or numbers of audible interruptions.

| Trace | 64-frame callback | 128-frame callback | 256-frame callback |
| --- | ---: | ---: | ---: |
| First, original → fixed | 0 → 0 | 0 → 0 | 0 → 0 |
| Second, original → fixed | 21 → 0 | 10 → 0 | 7 → 0 |
| Third, original → fixed | 151 → 0 | 115 → 0 | 61 → 0 |

The first two traces gave the same dry-read results on merged #916
and the Wavelog build. We replayed all three against the original
Wavelog library and a separate relink using the same Wavelog objects
with the two receive source files rebuilt. No replay overflowed. On
the first two traces decoded and concealed counts stayed identical.
On the third, the delayed-successor fix alone still left 32, 30 and
19 dry reads. The complete fix concealed 34, 34 and 36 intervals
respectively, up from 31 each. This trades empty device reads for
synthesized audio. A zero count cannot guarantee inaudible recovery,
especially during longer outages. Replay does not model a stalled Mac
scheduler, actual RF audio or a physical speaker.

The short regression cases in tst_remote_audio_receiver exercise
successive delays, a late packet at the last concealed position and
a deeper rewind. The full replay was a local experiment with synthetic
packet data. No station audio or logbook contents were captured.

## Local worker timing

In an earlier live minute (09:16:06–09:17:07) the Mac recorded 2,646
underflows, four additional missing packets, 224 trimmed packets and
164 stream reanchors. Over the surrounding 62 seconds the Pi supplied
2,976,000 source frames and accepted 1,550 sends with no new radio
underruns, trims or socket errors. The old Mac log lacks worker
timing for that minute. These readings alone cannot identify the cause.

A separate offline test withheld either delivery to the receiver or
execution of the receiver worker for the first N milliseconds of each
100 ms, 600 times. The device kept reading 64 frames per callback.
All packets arrived in order with no loss. The original Wavelog library
and the candidate produced the same results.

| N | Dry reads with delayed delivery | Dry reads with delayed worker | Packets trimmed with delayed worker |
| ---: | ---: | ---: | ---: |
| 0 ms | 0 | 0 | 0 |
| 20 ms | 0 | 0 | 0 |
| 40 ms | 0 | 231 | 92 |
| 60 ms | 0 | 3,271 | 296 |
| 80 ms | 0 | 12,277 | 895 |

This stress test shows how repeated local stalls can exhaust playback
despite uninterrupted packet arrivals. The gap fix requires the worker
to run. A similar count in a station log would not prove the same cause.

The minute log now carries two pairs of per-context measurements.
Compare counter changes within the same context. The maxima can come
from an earlier minute.

* `workerStalls` counts gaps between worker passes above the jitter
  buffer's 20 ms stall threshold. `maxWorkerWakeGapMs` gives the peak.
* `arrivalStalls` counts gaps between submitted packets observed by the
  worker above one packet duration plus 20 ms (60 ms for Opus).
  `maxArrivalGapMs` gives the peak. This includes transport and application
  dispatch. Compare with kernel timestamps to separate them.

All nine replays of the three traces with the new measurements recorded
zero dry reads, overflows and worker stalls. The three arrival stall
counts were 49, 53 and 304 at each callback size. These matched an
independent count from the rounded kernel timestamps, including gaps
across missing packets. The path table above compares consecutive
sequence numbers only.

### When the worker wakes late

The nominal wait is 2 ms. In a deterministic test with 6 ms between
passes the native matcher ran short even with the next two packets
already present. It now checks how many complete callbacks the live
queue can supply if the last wake interval repeats. Only an available
next packet can use this extra time, capped at the existing 20 ms
worker stall threshold. Missing packets use the same 2 ms demand
check as before. This leaves reordering time, initial buffering, rate
matching, the wake timer and the device callback unchanged.

The regression covers all six offsets of the delayed batch for each
of 64, 128 and 256 frames. A second case wakes the worker 1 ms before
a missing interval is due, after a 20 ms pause. It checks that the
worker waits the last millisecond when the queue still covers the
normal wake. Both cases use simulated time.

A further local comparison ran the third trace through six processes
at once, with real receiver threads and separately scheduled simulated
48 kHz callbacks. This deliberately includes scheduler variability.
Each process encoded its test tone in advance. The table counts dry
reads, with a four-second warmup and two seconds of steady arrivals
after the trace.

| Run | 64 frames | 128 frames | 256 frames |
| --- | ---: | ---: | ---: |
| Original Wavelog library, first run | 219 | 139 | 65 |
| Audio branch before wake adjustment, first run | 12 | 12 | 4 |
| Original Wavelog library, second run | 246 | 156 | 104 |
| Audio branch with wake adjustment, second run | 50 | 19 | 9 |

Both comparisons had zero overflows, errors or restarts and detected
26 missing packets per process. The longest interval between worker
passes reached 54 ms in the first run and 74 ms in the second.
Device and source threads also ran late. The trials show residual
scheduling risk and improvement relative to Wavelog in those runs.
The different scheduler conditions preclude estimating the marginal
effect of the wake adjustment from these counts. The deterministic
cases isolate that change. No physical speaker was exercised.

## G2E radio speaker

The [earlier two-stream test](https://github.com/boydsoftprez/NereusSDR/blob/217561a684c30819c5c9def888fad22592a8f2dd/docs/architecture/wdsp220-verification/pi5-nnr-cpu.md)
recorded six radio underruns and 5,568 trimmed frames in 38 seconds
with both Premium models. The consumer in RadioConnection::takeRadioAudio
needs 1,024 frames to start with a 64-frame producer. A backlog above
2,048 is cut to 1,024. In an offline P2 sender test, withholding 17
packets of 64 frames, resuming one per tick for 15 ticks, then delivering
the backlog with the next packet built a queue of 2,112 frames.
Each repeat caused an underrun followed by a trim of 1,088 frames.
The sender kept its cadence. This reproduces the size of a common trim
in the station log. It does not establish the original producer timing,
which the two-second station reports cannot resolve. The live Core
reported one more underrun and 1,088 trimmed frames at 11:17:44.
The same interval included a 57.5 ms remote send gap. Neither counter
identifies which thread ran late.

The radio diagnostics append three fields after the first underrun.
`lastMixerAgeUs` estimates time from the latest successful mixer write
to the last dry transition using a monotonic clock. A concurrent write
can make this age small. It remains fixed through re-priming.
`reprimeSilenceFrames` counts frames requested but unavailable from
the first dry read until each recovery, cumulatively. Initial clocked
silence is excluded. Divide the change between reports by 48 to get
milliseconds of unsupplied 48 kHz audio. A socket send failure has its
own counter. `lastReprimeQueued` is the number of frames waiting on the
last recovery read before any trim. It stays zero until recovery and
does not capture every event between reports. These fields describe
the sender queue. They cannot measure audio at the physical speaker.

The P2 regression counts silent samples in captured radio packets
independently of the diagnostics and checks the depth of the returning
burst. It exercises the existing buffer size, pacing and trim rules.

### Delayed P2 speaker sends

The sender can also discard audio while the mixer is on time. A late
wake leaves multiple packets due in one pass. The old drift check
counted the packets waiting for that pass as surplus. With a 64-frame
producer and 1,984 frames still in the ring, two mixer writes raised
the depth to 2,112. The sender discarded 1,088 frames. An on-time
sender saw 2,048 frames before each read and discarded nothing.

The P2 fix compares the queue with the drift limit after accounting
for the other whole packets due on this pass. It does this only during
playback while the radio still has estimated lead. The last packet
gets the ordinary check. If the queue would still be too deep, the
original trim to the cushion applies immediately. The initial fill, a
depleted lead, recovery after starvation, P1 and the 20 ms target are
unchanged. This is a NereusSDR sender fix. The wire layout and channel
order follow Thetis network.c lines 1276–1294 and 1363–1373 at
v2.10.3.15, as in the existing packet tests.

The offline Linux ARM64 comparison used the Wavelog w1 diagnostic
library and a second link with the P1 and P2 connection objects
rebuilt. Each run primed the sender, delivered tagged PCM every 64
frames, delayed one sender pass, then paused mixer writes for 20 ms.
We captured the packets in memory and compared them with an on-time
sender. Here are three of the 13 cases.

| Packets due | Trimmed frames before → after | Silent frames after startup before → after |
| ---: | ---: | ---: |
| 2 | 1,088 → 0 | 64 → 0 |
| 9 | 1,536 → 0 | 512 → 0 |
| 14 | 1,856 → 0 | 832 → 0 |

Every delay from two through fourteen packets caused one underrun
before the change. All 13 corrected runs matched every on-time packet
byte for byte, with zero trims or underruns. The regression also
checks genuine drift and complete loss of lead. This isolates a
possible source of speaker interruptions. It cannot attribute past
station events to a late sender or cover an arbitrary mixer outage.
The updated sender was tested offline, outside the live Pi trial.

### Scheduling on the stock Pi

During an 80 s receive-only observation starting at 11:31:50, the
installed Wavelog Core accepted 2,000 sends and supplied 3,839,936
frames. No new speaker underruns, trims, dropped frames, source
drops, rejected sends or radio socket errors appeared. The maximum
reported gap between remote sends was 52.9 ms.

Per-thread Linux scheduling counters sampled at 20 ms intervals
showed WDSP rx0 running for 90.1% of one CPU. For the 3,978 sample
intervals within 1 ms of target, its 99th percentile total runnable
wait was 0.012 ms, versus 0.105 ms for DspThread and 3.155 ms for
P2TxIqSender. The values sum waits over each sample and cannot time
individual mixer writes. This is a high-load comparison without a
speaker fault. No CPU optimization from PR #921 was installed.

### Temporary Pi diagnostic trial

The installed library matched the archived Wavelog w1 package. A
separate ARM64 build used the same w1 sources with the audio changes
through `80352b5fb`. The Mac ran the original Wavelog w2 application.
A temporary systemd override selected the diagnostic executable and
library while the operator controls were quiet and transmit was off.
The Pi retained its existing settings and speaker queue policy.

The first diagnostic report at 12:00:04 already included one radio
speaker underrun and 47,936 trimmed frames during startup. At the dry
transition the last successful mixer write was about 12.5 ms old.
The sender lacked 6,144 frames (128 ms) through recovery. It found
1,408 frames at the first re-prime read. Startup trim is cumulative
and cannot all be attributed to that read. From this report to
12:01:38 the Core supplied 4,510,464 frames over 93.965 seconds and
accepted 2,350 sends. There were no further underruns, trims, silent
recovery frames, drops, rejections or radio send errors. The analysis
ends before operator changes at 12:01:42.

The Mac separately reported unavailable speaker timing at 12:02:34.418
with three packets queued and an 8 ms maximum worker wake gap. The
default Core Audio output reopened 174 ms later. The receiver reported
a new Opus context 369 ms after the fault. This event occurred outside
the quiet window. A missing device timing report calls for checking
the bus lifecycle and format under `AudioEngine::remotePlaybackPacing`.
It does not establish why the device reopened.

## Focused verification

Build the individual targets and run the matching tests with the
repository's isolated test settings.

```sh
cmake --build build --target tst_remote_audio_receiver tst_audio_jitter_buffer tst_radio_codec_speaker_out tst_remote_telemetry tst_p2_tx_iq_send tst_p2_tx_iq_wire
ctest --test-dir build -R '^tst_(remote_audio_receiver(_wifi)?|audio_jitter_buffer|radio_codec_speaker_out|remote_telemetry|p2_tx_iq_send|p2_tx_iq_wire)$' --output-on-failure
```

### Protocol 1 speaker catch-up on the Hermes Lite 2

The P1 sender has a similar failure mode. Thetis sends from the 48 kHz
audio clock (networkproto1.c:700–748, v2.10.3.15). Nereus uses a timed
EP2 sender that can owe up to 16 packets in one pass. Each packet consumes
two zones of 63 stereo frames. A delayed pass lets the mixer fill the
speaker ring while packets wait to be sent. Treating every queued frame
as surplus over the drift threshold discards part of the pending burst.

With 64-frame mixer writes, the cushion is 1,024 and the trim threshold
is 2,048. Prime with 18 writes and consume one packet, leaving 1,026.
Supply two writes per subsequent packet. At eight missed wakeups the
queue holds 2,050 and the old check drops 1,026. At nine it drops 1,154
and then runs out of audio. The mixer supplied identical input on time
in both cases.

The sender now subtracts the other zones due in the current pass from
the depth used to decide whether to trim. The shared ring still checks
the full depth during startup and recovery. The packet cap, 2,625 µs
cadence, TX data, command order and 20 ms margin are unchanged.

The speaker regression compares complete EP2 frames against an on-time
sender at 1, 7, 8, 9 and 16 packets due. It also checks actual drift and
a stalled producer. An isolated ARM64 replay of the same sender captured
all burst sizes 1–16. The original mismatched nine cases, the changed
version matched all sixteen without trimming or underrunning. Mac
speaker, P1 loopback and CW overlay tests passed.

This reproduces a local source of silence without packet loss. On the
Pi 4 all three intermittent Voice Premium underruns coincided with trims
in one-second samples. Those samples cannot establish event ordering.
CW Premium separately recorded 70 underruns with no trims over 63 seconds
at 98.7% worker load. The burst correction cannot recover audio that the
DSP has yet to produce. Live confirmation and separate measurements of
I/Q sequence gaps, scheduling delays and remote playback are still needed.
