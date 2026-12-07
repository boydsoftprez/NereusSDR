# Workspace diagnostics for testers

Switches that help when containers, profile switches or painting look wrong.
All are off by default and cost nothing when off. Set them in the environment
before starting NereusSDR.

## Profile switch timing

```
QT_LOGGING_RULES="nereus.container.timing.debug=true"
```

Logs where a workspace profile switch spends its time: each step of the
switch, what started each workspace rebuild, the meters' GPU set-up and first
frames, the longest time the window could not paint, and (for 4 s after the
switch) the time spent per event type and receiver. A summary follows 4 s
after each switch. The same rule also logs every workspace rebuild
(`reconcile: ... total N ms`), which shows whether a drag or resize is
rebuilding the workspace while it happens.

## Native windows on macOS: `NEREUS_NATIVE_SIBLINGS=1`

On macOS NereusSDR gives a native window only to the widgets that need one:
the spectrum, the meters, and the few widgets drawn on top of them (the pan's
status strip with the TX badge and WIDE pill, Take Transmit, the "no slice"
hint and Take a receiver button, entry headers, grips and the drop line over a
meter, and a Place Free object's header and resize corner). Qt would
otherwise make every neighbor of a native widget native too, about 190 native
windows in a large workspace, which made profile switches slow.

`NEREUS_NATIVE_SIBLINGS=1` puts Qt's default back, for comparison. If
something over the spectrum or a meter is missing or drawn underneath it
without the variable, and shows with it, report which widget it is.

The variable does nothing on Windows or Linux; they always use Qt's default.

## Paint rates: `NEREUS_TRACE_PAINT_RATES=1`

Every 10 s, logs paints per second and paint time per second for each widget
class, top 15 by time, to `nereus.app`.
