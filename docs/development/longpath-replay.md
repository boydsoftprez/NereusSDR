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
