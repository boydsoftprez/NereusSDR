# Rotor: other programs turn the beam (PstRotator commands) — plan

> **Execution:** run with `crew` under `cost-aware-execution`. One task. Model: opus.

**Goal.** Programs on this computer that aim a beam through PstRotator, such as
GridTracker, N1MM Logger+ and Log4OM, can turn the rotor NereusSDR controls. They do
this by sending PstRotator's UDP commands to 127.0.0.1 on a port the operator picks
(12000 by default).

**Approved by JJ, 2026-12-05 (brainstorm in session; mockup
`docs/architecture/2026-12-05-rotor-other-programs-mockup.html`):**

1. The **window** listens: the desktop window the operator sits at, not the Core. It
   turns the rotor through the window's `RotorCommandSink` (RadioModel), the same path
   the Rotor applet's dial uses. That way it works whether this process runs the rotor
   or a remote Core does.
2. **Loopback only.** Bind to 127.0.0.1 (IPv4 loopback). Nothing from another
   computer is heard, and no firewall prompt appears.
3. **Off by default.** It's a window preference and starts off.
4. **Turn and stop only.** Accept azimuth, elevation and stop. Never reply. Position
   queries are out of scope (the reply format is unconfirmed).

**What GridTracker sends** (observed in GridTracker2 v2.250809.0's `aimRotator`,
2026-12-05): one UDP datagram per aim, `<PST><AZIMUTH>273</AZIMUTH></PST>`, with the
heading rounded to whole degrees, to the IP and port in its Features panel. The same
three command forms are what Thetis gives a new rotator meter item (Thetis
MeterManager.cs:16429-16431 [v2.10.3.15], already in `RotatorItem::kPstRotatorAzCommand`
and its siblings):

```
<PST><AZIMUTH>%AZ%</AZIMUTH></PST>
<PST><ELEVATION>%ELE%</ELEVATION></PST>
<PST><STOP>1</STOP></PST>
```

## Global Constraints

- Follow `CLAUDE.md` and `CONTRIBUTING.md`. No raw `new`/`delete` (unique_ptr or a Qt
  parent), braces on all control flow, `constexpr` for constants, `kPascalCase`
  constants, `m_camelCase` members, `qCWarning(lcCategory)` for errors, and no
  exceptions.
- **Rule R1:** the listener class lives in `src/models/` and includes no GUI header.
  `tst_core_has_no_gui_includes` must stay green.
- **This is NereusSDR-original code, not a port.** New files carry the
  `// no-port-check: NereusSDR-original.` first line, the SPDX line and the
  NereusSDR header block with a Modification history (2026-12-05, J.J. Boyd / KG4VCF,
  AI-assisted via Anthropic Claude Code, Opus 5.5). Copy no GridTracker code. The
  command strings come from the Thetis cite above; reuse the `RotatorItem` constants'
  wording in a comment, not by including a GUI header.
- **Settings:** `AppSettings`, never `QSettings`. Keys (window preferences, like
  `Rotor/TurnOnTune`): `Rotor/OtherProgramsEnabled` (`"True"`/`"False"`, default
  `"False"`) and `Rotor/OtherProgramsPort` (int, default `12000`, range 1024 to 65535).
- **Threads:** main thread only (QUdpSocket on the GUI thread, like the window's other
  helpers). Nothing touches the audio or RX path.
- **UI wording** is the mockup's, in American spelling, with no em dashes, no cites in
  user-visible strings, and plain English. The box is disabled when the window can't
  turn a rotor (`rotorControlAvailable` false), never hidden.
- **Tests:** only the tests for changed code, built singly (see
  `docs/development/fast-test-loop.md`). Run offscreen. No stress, repeat or mutation
  runs.
- **Commits:** GPG signed, no `--no-gpg-sign`, and no Claude co-author trailer
  (JJ's rule).

## Task 1 — PstRotator command listener and the "Other programs" box

**Model:** opus.

**Files**

- Create `src/models/PstRotatorListener.h`, `src/models/PstRotatorListener.cpp`.
- Modify `src/gui/MainWindow.{h,cpp}`: the window owns one listener, made with the
  window's `RotorCommandSink` (the RadioModel) and the rotor model. Expose it like
  `spotBeamTurner()` so the setup page can reach it.
- Modify `src/gui/setup/RotorSetupPage.{h,cpp}`: add the "Other programs" group
  below Presets.
- Modify `src/gui/SetupDialog.cpp`: the Rotor page holds both Core and window
  settings now, so its scope becomes `SetupScope::Mixed`, if that scope changes what
  the page shows correctly. Check what `Mixed` does before you change it.
- Modify the CMake source lists for the new files. Create
  `tests/tst_pst_rotator_listener.cpp`, register it in `tests/CMakeLists.txt`, and
  extend `tests/tst_rotor_setup_page.cpp`.
- Update `CHANGELOG.md` (Unreleased) with a one-line user-facing entry.

**Interfaces**

```cpp
namespace NereusSDR {
class RotorCommandSink;
namespace RotorLink { class RotorModel; }

class PstRotatorListener : public QObject {
    Q_OBJECT
public:
    enum class State { Off, Listening, PortInUse };
    static constexpr quint16 kDefaultPort = 12000;
    static constexpr const char* kEnabledKey = "Rotor/OtherProgramsEnabled";
    static constexpr const char* kPortKey    = "Rotor/OtherProgramsPort";

    PstRotatorListener(RotorCommandSink* sink, RotorLink::RotorModel* rotor,
                       QObject* parent = nullptr);
    void loadSettings();                 // read keys; start listening if enabled
    void setEnabled(bool on);            // saves the key, binds or unbinds
    void setPort(quint16 port);          // saves the key, rebinds if enabled
    bool enabled() const;
    quint16 port() const;
    State state() const;
    QString statusText() const;          // the status line, plain English

    // Parsing, testable without a socket. Returns false for anything that is not
    // one of the three commands.
    struct Command { bool stop{false}; double azimuthDeg{-1}; double elevationDeg{-1}; };
    static bool parse(const QByteArray& datagram, Command* out);
    void handleDatagram(const QByteArray& datagram);   // parse + act (tests call it)
signals:
    void stateChanged();                 // state or status text changed
};
}
```

**Behavior**

- Enabled: bind a `QUdpSocket` to `QHostAddress::LocalHost` on `port()`. If the bind
  fails (the address is in use), `state()` is `PortInUse` and nothing is heard. Do
  not use `ShareAddress` or `ReuseAddressHint`: a clash must show, not be hidden.
  Disabled: close the socket, `Off`.
- Parsing accepts one datagram holding `<PST>…</PST>` with any of `<AZIMUTH>n</AZIMUTH>`,
  `<ELEVATION>n</ELEVATION>`, `<STOP>1</STOP>`. Allow surrounding whitespace and a
  decimal heading. Tags are case-sensitive, as sent. A datagram with both AZIMUTH and
  ELEVATION carries both. Anything else is ignored silently: no log flood (at most one
  `qCDebug` per datagram).
- Azimuth: reduce into 0 to 360 (a negative value or one of 360 or more is wrapped),
  then `sink->requestRotorTarget(az, ele or -1, &why)`.
- Elevation alone: only when the rotor model says it turns in azimuth and elevation.
  Send it with the rotor's current target azimuth if it is moving, otherwise its
  current azimuth. On an azimuth-only rotor, ignore it.
- Stop: `sink->requestStopRotor(&why)`.
- Status text, as in the mockup:
  - Off: `Off.`
  - Listening: `Listening on port N.`, followed by the last event when there is one:
    `Last aim: 273° from another program at 4:59 PM.`, or
    `Stopped by another program at 4:59 PM.` Use a locale short time.
  - Refused: `Last aim (45° from another program) was not carried out: <why>`, where
    `<why>` is the sink's reason, for example when the rotor is not connected. Shown in
    the warning style.
  - Port in use: `Port N is already in use by another program, perhaps PstRotator.
    Close that program or choose another port.` Shown in the warning style.
- Turning while on the air is allowed. Add no transmit checks (JJ's rule).

**Setup page.** A group titled "Other programs" goes below Presets. It holds the check
box "Let other programs on this computer turn the rotor", the note text from the
mockup, a "Port:" spin box (1024 to 65535, disabled while the box is unticked) and the
status label (note style when Off, good style when Listening, warning style when
refused or the port is in use). Changes apply at once; no Save button. The group sits
outside the "Save and connect" flow, which stays Core-only. On a window whose sink
says no rotor control is available, the group is disabled and the existing
availability text explains why.

**Acceptance cases**

1. `parse` accepts `<PST><AZIMUTH>273</AZIMUTH></PST>` (az 273),
   `<PST><AZIMUTH>45.6</AZIMUTH></PST>`, `  <PST><STOP>1</STOP></PST>\r\n`, and the
   combined az+el form. It rejects `<PST></PST>`, `AZ:273`, `<PST><AZIMUTH>x</AZIMUTH></PST>`
   and an empty datagram.
2. `handleDatagram` with a fake sink: the azimuth calls `requestRotorTarget(273, -1)`;
   370 becomes 10, and -90 becomes 270; stop calls `requestStopRotor`. Elevation alone
   on an azimuth-only rotor calls nothing.
3. A refusal from the sink ("The rotor is not connected.") shows in `statusText()`
   with the heading.
4. Off by default. Enabling binds 127.0.0.1 on the port; a real `QUdpSocket` sending
   the GridTracker datagram to 127.0.0.1 reaches the fake sink.
5. With another socket already bound to 127.0.0.1 on the port, enabling gives
   `PortInUse` and the warning text. Changing the port to a free one gives `Listening`.
6. Settings persist: enable it and set the port to 12001, make a new listener and call
   `loadSettings()`, and it listens on 12001.
7. Setup page: the group exists; the spin box is disabled while the box is unticked;
   ticking calls through to the listener; the status label text follows `stateChanged`.

**Verification** (ordinary feature):

- Software: `tst_pst_rotator_listener` (new) and `tst_rotor_setup_page`, built and run
  singly, offscreen. Also `tst_core_has_no_gui_includes`.
- UI: the controller captures the Rotor setup page in the running build and compares it
  side by side with the mockup before JJ sees it (per `ui-verification`).
- Integration: the controller, on JJ's PC, with GridTracker aiming at a spot. The
  hardware state stays **pending** until the rotor moves.
