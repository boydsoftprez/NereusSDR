# Diagnosing LongPath pauses on the desktop

The offline probe drives the same BandwidthFilterPane as the desktop. It needs
no Core connection, audio device, user profile or radio. It uses a temporary
settings directory. Keep the replay window visible. A covered or minimized
window can be throttled by the OS.

## Build and check

From an existing desktop build with tests enabled, run

```sh
cmake --build build -j4 --target nereus_longpath_replay tst_longpath_trace tst_longpath_instruments
ctest --test-dir build -R '^tst_longpath_(trace|instruments)$' --output-on-failure
build/tests/nereus_longpath_replay --paced
build/tests/nereus_longpath_replay --paced --stall
```

With no input, a moving 511-bin test signal runs for ten seconds. The second
command stalls the replay GUI thread for 150 ms after one second. This should
register as wake lateness and a motion gap even with evenly spaced inputs.
Use a native GUI session to measure GPU submissions. An offscreen run can
test the software path but cannot establish Metal timing.

## Record one sample

Launch a fresh bench process with NEREUS_CAPTURE_LONGPATH set to a new
absolute file path in a private directory. On macOS with the app closed, use

```sh
capture="$(mktemp -d)/slice.lpt"
open --env NEREUS_CAPTURE_LONGPATH="$capture" "/path/to/NereusSDR.app"
```

Use one visible RX A filter, keep the view fixed and stay in receive. The
recorder observes the first 900 accepted slice-A RX pane updates in the
process, including additional visible copies if present. It stops at the
next input beyond 60 seconds if the frame limit has not been reached. The
bounded buffer writes once at the end and refuses to replace an existing
file. Closing early discards an incomplete buffer. The file contains
relative GUI arrival times, span, relative filter edges and cropped dBm bins.
There is no audio, I/Q, absolute frequency, user or station ID. Keep the
recordings local. They can still reveal signal activity.

## Compare

```sh
tool=build/tests/nereus_longpath_replay
"$tool" --input "$capture" --timeline --dock --paced > recorded.json
"$tool" --input "$capture" --timeline --dock --paced --regular > regular.json
"$tool" --input "$capture" --timeline --dock --paced --regular --pan > shared.json
```

The hash identifies the original frame sequence before retiming. Compare
identical hashes, display scale, window visibility, power mode and background
load. Repeat runs and vary their order. Use --paced for the Mac desktop
repaint pacer and omit it for direct Qt scheduling. The optional 800 by 580
main spectrum receives synthetic frames at 60 fps. It adds presentation
work to the same window without recreating the entire workspace. Use --dock
to reproduce ContainerContentHost’s native pane and scroll viewport policy.
Omit --dock for a bare sibling control. On macOS that control can have
severe compositing starvation that the native dock avoids.

* inputGaps measures the requested schedule. The recording point is after
  transport, GUI dispatch, presentation and cropping. A recorded gap alone
  cannot distinguish network loss, a late Core or a blocked desktop.
* deliveryGaps and wakeLateness compare actual GUI delivery and absolute
  deadlines. Late frames are drained in order without moving future deadlines.
* drawGaps measures Qt GPU submissions or entry to software paint.
  motionGaps counts only observations where the displayed bin vector changed.
  These are proxies for motion. Neither measures physical screen scanout.
  A stationary signal or the pane settling after an input gap can leave
  the trace unchanged even while Qt continues to submit.
* --timeline includes microsecond arrays for aligning those events. Summary
  values use milliseconds. Compare p95, maximum and counts above 100 ms.
  A mean rate near 30 inputs per second can conceal isolated freezes.

A pause that follows the same input gap across runs points upstream of the
pane. Pauses with steady input and late wakes point to local scheduling or
event processing. Timely wakes with delayed submissions narrow the search
to rendering. Compare live transport, audio and memory counters over the
same interval before assigning cause.

## Separate arrival, desktop dispatch and drawing

For remote RX, capture the slice A mini spectrum before presentation with
the following launch in place of the pane-only launch above. Use a fresh
private directory for each run. The two recordings start independently.

```sh
run="$(mktemp -d)"
open --env NEREUS_CAPTURE_QUEUE="$run/mini.lpt" \
     --env NEREUS_CAPTURE_LONGPATH="$run/view.lpt" \
     --env NEREUS_TRACE_MAIN_STALLS=1 "/path/to/NereusSDR.app"
```

The queue recording (LPT2) contains the wider mini spectrum and three
relative times per frame. The transport callback marks arrival. For a
split frame this is the message that completes it. The second timestamp
marks handoff after decoding on the owner thread, so the difference
includes decoding. The third is the presentation deadline derived from
the audio clock mapping available at handoff. These files have the same
capture limits and privacy considerations as the pane recording (LPT1).
With both queue capture and stall logging enabled, compare long events
in the app log with their nested event time and, on macOS, thread CPU
time. CPU time may include nested work. Do not add the two. A long wall
time with little CPU indicates waiting or descheduling, but does not
identify the particular system call responsible.

```sh
tool=build/tests/nereus_longpath_replay
for mode in queued ingress busy regular; do
    set -- --pan --dock --paced --timeline --input "$run/mini.lpt"
    if [ "$mode" != queued ]; then set -- "$@" "--$mode"; fi
    "$tool" "$@" > "$run/$mode.json"
done
```

* The default queue replay dispatches at the recorded handoff times while
  the GUI remains free to animate. The display presenter uses the recorded
  deadlines. Compare deliveryGaps, presentationGaps and motionGaps.
* --ingress delivers at callback arrival with the same deadlines.
* --busy also holds the replay GUI during recorded waits of at least
  35 ms, merging overlapping intervals. This models a blocked GUI as an
  experiment. Some of the wait can come from other work.
* --regular gives the same data a uniform 30 fps schedule and immediate
  deadlines. Use one mode at a time.

The original pane recording is still useful to test the cropped input
alone. Its timestamps already include dispatch and presentation delays.

## Check rapid tuning and audio continuity

Use the same input and window options for both runs. Omit `--input` to use
the synthetic sweep. Either LPT format works. Add `--regular` for 30 steps
per second even when the capture contains long gaps.

```sh
tool=build/tests/nereus_longpath_replay
"$tool" --retune --dock --pan --paced --timeline > tune.json
"$tool" --retune --dock --pan --paced --timeline --stall > tune-stall.json
"$tool" --retune --dock --pan --paced --timeline --input "$capture" > tune-recorded.json
```

Each presented frame moves the RX A pane and the real Roundtable panel to
the next of 20 LSB frequencies, spaced 100 Hz apart starting at 7.200 MHz.
These frequencies are synthetic. The trace keeps its recorded relative bins,
filter and timing. A local station stub supplies a model with 12 earlier
turns and one message per frequency. The optional main pan stays fixed.

Each step also republishes the active slice to MasterMixer. A separate
thread feeds and drains 240 stereo frames every 5 ms at 48 kHz. The mixer
gets a continuous 997 Hz test tone after a 10 ms startup fade. No sound
device is opened. This isolates repeated streaming notifications and GUI
load. It does not exercise network transport, WDSP or speaker playout.

* `retune.stepCost` measures synchronous pane, mixer notification and panel
  work. Compare with `wakeLateness`, `presentationGaps` and `drawGaps` to
  see delays outside that call. `retune.steps` should equal `frames`.
  `deferredSteps` counts steps with earlier turns hidden during a burst.
  After a 350 ms settling interval, `finalTurns` should be 12 for `finalHz`.
* `audio.gaps` measures time between completed drains. `missedDeadlines`
  counts blocks finishing more than 5 ms after their scheduled start.
  The worker catches up without skipping blocks. The injected GUI stall
  should create a GUI gap while the audio worker continues independently.
  Timing counts depend on the host and do not set the exit status.
* `audio.badBlocks` counts short drains or blocks with any nonfinite sample
  or absolute sample error above 0.00001 at unity gain. `shortBlocks` and
  `badSamples` separate these failures. With `--timeline`, align `audioUs`
  and `badAudioUs` completion times with `presentedUs`. `stepCostUs` gives
  the duration of each corresponding retune.
* Exit 7 preserves the JSON when the panel or model follows a wrong room,
  final history is incomplete, no audio block ran, or any block failed.
