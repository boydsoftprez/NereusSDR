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

## Native playback

The receiver's own matcher already uses AudioJitterBuffer::concealExpectedNow
when a missing interval blocks the next device read. The native device
matcher excluded this case whenever a later packet was queued. A delayed
successor moves the projected loss deadline past the device deadline.
The native path now invokes the same concealment when the device cannot
cover the next worker wake. Startup, regular reordering, lone rewinds,
empty-queue policy, clock matching and configured delay stay unchanged.
The change is in the shared receive path and applies to native matcher
playback on all platforms.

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

The replay compared merged #916 with this patch. Neither version
overflowed. Decoded and concealed counts stayed identical for each
trace. This isolates the recovery change under deterministic scheduling.
It does not reproduce a stalled Mac scheduler or a hardware speaker.

## G2E radio speaker

The [earlier two-stream test](wdsp220-verification/pi5-nnr-cpu.md)
recorded six radio underruns and 5,568 trimmed frames in 38 seconds
with both Premium models. The consumer in RadioConnection::takeRadioAudio
needs 1,024 frames to start with a 64-frame producer. A backlog above
2,048 is cut to 1,024. In an offline P2 sender test, withholding 17
packets of 64 frames, resuming one per tick for 15 ticks, then delivering
the backlog with the next packet built a queue of 2,112 frames.
Each repeat caused an underrun followed by a trim of 1,088 frames.
The sender kept its cadence. This reproduces the size of a common trim
in the station log. It does not establish the original producer timing,
which the two-second station reports cannot resolve. Measure the time
between mixer writes and the queue at re-prime before changing the
radio's latency policy.

The radio diagnostics append two fields after the first underrun.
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

## Focused verification

Build the individual targets and run the matching tests with the
repository's isolated test settings.

```sh
cmake --build build --target tst_remote_audio_receiver tst_audio_jitter_buffer tst_radio_codec_speaker_out
ctest --test-dir build -R '^tst_(remote_audio_receiver(_wifi)?|audio_jitter_buffer|radio_codec_speaker_out)$' --output-on-failure
```
