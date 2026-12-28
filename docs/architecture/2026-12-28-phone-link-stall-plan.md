# Phone transmit over a stalled link: Implementation Plan

> **Execution:** run with `crew` (`/crew <this file>`) under `cost-aware-execution`.
> Requirements and acceptance cases are binding; test order and review effort follow
> the risk-based policy; UI evidence follows `ui-verification`. No review between
> tasks; one whole-branch review at the end, because this changes transmit.

**Goal:** When the Core's messages to a phone stop arriving, the phone still knows whether the radio is transmitting, never locks its PTT for good, and reconnects in seconds.

**Architecture:** The Core sends a short transmit status on the media connection's existing "tx" data channel, which is unordered and never resends, so a stall of the ordered control connection does not hide it. The phone treats that status, or a repeated stop command's answer, as the proof that its key is off. The Core stops queueing stale readings behind a slow link, and the phone gives up on a silent control channel after 8 s.

**Tech Stack:** C++20, Qt 6, libdatachannel v0.24.5 (patched by `cmake/NereusRemoteMedia.cmake`) for the Core; Swift 6, SwiftUI, `NereusKit`, Swift Testing for the phone.

**Design:** approved by JJ in conversation on 2026-12-28 (five fixes, then the status message and the backlog limit). Evidence: a G2E Core's log of 2026-12-28, 15:31:01 to 15:31:49 EST: the control channel's backlog grew from 0 to 1.4 MB while the phone's own messages, its microphone and the media connection kept working; a key was accepted with its answer behind 973 KB. The start of the stall is not explained; nothing here depends on its cause.

## Global Constraints

**Transmit safety**

- Nothing in this plan keys the radio. Only an operator's press sends `tx.key`, once per press (its three copies are one command). No retry, status, reconnect, timer or button added here ever sends or repeats a key.
- A stop is always sent when asked, whatever the phone believes. Unkeying is the first thing a tap on a keyed or unsure PTT does.
- The Core's own cuts stay exactly as they are: no keepalive for 400 ms, no microphone audio for 250 ms, a lost link.
- PTT unlocks only on the Core's word for this session. An old report, a report from before a reconnect, or silence never unlocks it.
- A stop command never ends another device's transmission.
- No new warning or confirmation around transmit. A control that cannot act stays in place with its reason, never hidden.

**Compatibility**

- The session protocol minor does not change. A phone on this version works as before with an older Core, and an older phone or a desktop window works as before with this Core.
- The DSP, the audio path and the radio connection are not touched.

**Code**

- `CLAUDE.md` binds every task: no `goto`, no raw `new`/`delete`, `constexpr` constants named `kPascalCase`, braces on all control flow, `qCWarning(lcCategory)` for errors, no GUI header under `src/core/` or `src/models/`.
- No Thetis, WDSP or AetherSDR code or text under `ios/`. No `print`, no force unwraps in app code. New Swift files carry the two-line header the neighboring files have.
- Swift colors only from `WorkspacePalette`, `WorkspaceStyles` and `ChromeColours`. Red only for transmit.
- American spelling, no em-dashes or en-dashes, and no file, task or requirement names in anything a user reads.

**Commits**

- Work on branch `claude/lte-stall-fix`. Sign every commit (`git commit -S`). No `Co-Authored-By` line and no model name. If signing fails, stop and report it.
- Do not push and do not open a pull request. Leave the untracked `.agents/` and `AGENTS.md` alone.

**Building and testing**

- Core, on this PC: read `docs/development/fast-test-loop.md` first. Build only the named test targets, in this worktree's own `build/`, at idle priority with at most 12 jobs. Never build in or change another worktree's folder. Tests run offscreen.
- Phone, on JJ's Mac only, through the crew workspace's `mac.sh` and nothing else. It refuses when the Mac is busy, short of space or locked; report a refusal (exit 75), never work around it. Commands, from the tree's root on the Mac:
  - Package tests: `ios/scripts/swift-test.sh --jobs 2 --filter <Suite>`
  - Project: `ios/scripts/generate-project.sh`
  - App tests: `ios/scripts/sim-test.sh "$SIM" "$DD" -only-testing:NereusSDRTests/<Suite>`
- Before a commit that touches `ios/`: `python3 scripts/verify-ios-provenance.py` and `python3 scripts/verify-ios-workspace-colours.py`, both exit 0.
- Run only the suites a task names, and after a fix only what failed. No full suites, stress runs or repeats. Waits in tests go through a supplied clock or the suite's own settle helpers, never a fixed sleep.
- No subagent touches a radio, a Core or JJ's phone.

## What already exists

- The "tx" data channel: `docs/architecture/2026-09-20-remote-media-control-v1.md`, "The "tx" data channel". Unordered, no resends, 256 bytes at most (`IMediaTransport::kMaxTxMessageBytes`). Phone to Core it carries kinds 1 (keepalive, 13 bytes) and 2 (CW keepalive, 17 bytes): `ios/NereusKit/Sources/NereusMedia/MediaUplink.swift`.
- `MediaPeer::sendTx` (`src/core/session/media/MediaPeer.h`) sends on it and has no caller on the Core. `DaemonMediaController` hands arriving messages to `StationServer::txChannelMessage(peerEpoch, message, heldUs)`.
- The phone's `MediaPeer.receive(_:on:)` drops anything that arrives on "tx" (its `.none` route).
- `TransmitStateFacade` holds `keyed`, `txEnding`, `holderDeviceId`, `holderEpoch` and the RF hold; `RemoteKeying` answers `tx.key`, `tx.unkey`, `tx.tune` and `tx.twoTone`.
- Capabilities such as `controlSwitchVersion`: `src/core/session/StationCapabilities.cpp`, read on the phone with `mirror.capabilityVersion(_:)`.
- `PttController` (`ios/NereusKit/Sources/NereusLink/PttController.swift`): `unresolvedOffs`, `failedOff`, `registerOff`, `enqueueOff`, `finishOff`, `followHolder`, `linkChanged`, `logicalSessionChanged`.
- `StationSession` (same folder): `heartbeatDue`, `heartbeatInterval` 20 s, `acceleratedHeartbeatInterval` 2 s, `maxMissedPongs` 2, `busyGrace`.
- `MirrorView::flush` sends the newest value of each changed property; `StationServer`'s timer calls it every 50 ms. `SessionTransport::backlogBytes()` says how much waits.
- `BandSlicesModel.sendTransmitSlice(_:taken:evenIfShown:answered:)` chooses the transmit slice and never keys. `KeyedOverlay.swift` draws the notice card.

## Task 1: The Core sends transmit status on the "tx" channel

**Requirements:** design, "transmit status over the audio connection".

**Files:**
- Create: `src/core/session/TxStatusMessage.h`, `src/core/session/TxStatusMessage.cpp` (encode and decode, no Qt GUI)
- Modify: `src/core/session/StationServer.*`, `src/core/session/RemoteKeying.*` (the last keying command read from each device), `src/core/session/StationCapabilities.*`, `src/core/session/media/DaemonMediaController.*`, `CMakeLists.txt`
- Modify: `docs/architecture/2026-09-20-remote-media-control-v1.md` (the message, beside the keepalive)
- Test: `tests/tst_tx_status_message.cpp` (new), `tests/tst_remote_keying.cpp` or the suite that already covers the "tx" channel at the Core

**Interfaces:**
- Consumes: nothing.
- Produces: Core capability `txStatusVersion`, value 1. The optional media `start` field `txStatusVersion: 1`, which a device sends only to a Core that advertises it. The message, 23 bytes, integers big-endian:

| Bytes | Meaning |
| --- | --- |
| 0 | Kind, 3 |
| 1 | Layout version, 1 |
| 2 to 9 | uint64 serial, from 1, one more for each message on this media connection |
| 10 | Flags: bit 0 the radio is keyed; bit 1 an end-of-over tail; bit 2 somebody holds transmit; bit 3 the receiving device holds it; bit 4 RF is held off; bit 5 the last keying command below was accepted; bit 6 that command has been answered |
| 11 to 14 | uint32 holder epoch, 0 with no holder |
| 15 to 18 | uint32 epoch of the receiving device's key while it is on, else 0 |
| 19 to 22 | uint32 id of the last `tx.key`, `tx.unkey`, `tx.tune` or `tx.twoTone` read from the receiving device in this control session, 0 before the first |

**Acceptance:**
- A device whose start had no `txStatusVersion` gets nothing on "tx". An old phone's start is accepted exactly as before.
- A device that asked gets a message at once when any flag, epoch or command id changes; every 100 ms while the radio is keyed or one of its keying commands was read in the last 3 s; and every 1 s otherwise.
- With device A keyed at epoch 7 by command 420: A's message has keyed, held, held here, accepted and answered set, key epoch 7, command 420. Device B's message at the same moment has keyed and held set, held here clear, key epoch 0.
- After A's `tx.unkey` 459 is handled, A's next message has keyed clear, key epoch 0, command 459, answered and accepted set. A key waiting for its microphone has answered clear.
- The message goes out while the device's control transport reports a large backlog, and nothing in this path waits for that transport.
- A new control session starts the command id at 0 again. A replaced media connection starts its serial at 1.
- `decode` rejects a wrong kind, version or length. The Core still reads nothing but keepalives arriving on "tx".
- A send that the channel refuses is dropped, not queued; the next one carries the newer state.

**Verification:** highest risk tier; the two test targets above, plus `tst_media_peer` if its code changed. Hardware pending: JJ's LTE test on a dummy load.

**Execution note (advisory):** opus. Touches transmit reporting, not keying. First task.

- [ ] **Step 1:** Write the encode and decode tests with the exact bytes of the two examples above, then the code.
- [ ] **Step 2:** Advertise the capability and read the start field under the media control document's rules for optional fields.
- [ ] **Step 3:** Record each device's last keying command and its answer where the Core handles it, and send as the acceptance cases say.
- [ ] **Step 4:** Document the message and the capability. Run the tests, commit.

## Task 2: The Core does not pile stale readings on a slow link, and logs why it is slow

**Requirements:** design, "a limit on the pile" and "record more about the link".

**Files:**
- Modify: `src/core/session/StationServer.*` (the timed flush and the record streams), `src/core/session/DataChannelTransport.*`, `src/core/session/SessionTransport.h`, `src/core/session/ControlLog.*`
- Modify: `cmake/NereusRemoteMedia.cmake`; Create: `cmake/patches/libdatachannel-sctp-link-state.cpp` (with the notice its neighbors carry)
- Test: `tests/tst_mirror_view.cpp` or the suite that runs the timed flush, `tests/tst_data_channel_transport.cpp`

**Interfaces:**
- Consumes: `SessionTransport::backlogBytes()`.
- Produces: `StationServer::kMirrorBacklogLimit = 64 * 1024` bytes. Link diagnostics gain the peer's free window, the congestion window, the resend timeout in ms, unacknowledged chunks and chunks waiting.

**Acceptance:**
- While a peer's backlog is 64 KiB or more, the 50 ms timer sends that peer no property changes. They stay in its coalescer, newest value only. Other peers are not affected.
- When the backlog falls below the limit, the next tick sends each changed property once, with its value at that moment. Ten changes of one meter during the hold arrive as one, the last.
- The first snapshot, any flush the code does on purpose before a command's answer, command answers, property results, pings, pongs and `media.control` are never held.
- Record streams that carry only a current reading (the Mod Monitors, CFC, VAX levels) skip a held peer. Streams whose records are kept (spots and others) lose nothing.
- When the backlog has been 64 KiB or more for 2 s, the Core logs one line with the backlog, rtt and the five new readings, another every 5 s while it lasts, and one when it clears with its length and peak. A peer below the limit logs nothing new.
- The library patch only adds a reader. The media connection's settings and behavior do not change.

**Verification:** ordinary tier with a network boundary; the named test targets; the build shows the patch applied.

**Execution note (advisory):** opus. Needs Task 1 only because both edit `StationServer`.

- [ ] **Step 1:** Test the hold with a transport whose backlog the test sets, then gate the timer's flush.
- [ ] **Step 2:** Sort the record streams into current readings and kept records from the code, and list them in the report.
- [ ] **Step 3:** Add the library reader the way the two existing patches are added, then the log lines.
- [ ] **Step 4:** Run the tests, commit.

## Task 3: The phone's PTT follows the Core and never locks for good

**Requirements:** design, "unlock PTT by itself" and "the phone shows what the Core reports".

**Files:**
- Modify: `ios/NereusKit/Sources/NereusLink/PttController.swift`, `ios/NereusKit/Sources/NereusMirror/TransmitCommandClient.swift` (give the caller each command's id), `ios/NereusKit/Sources/NereusMedia/MediaPeer.swift`, `MediaPeerConnection.swift`, `MediaControlClient.swift` (the start field, the arriving message)
- Create: `ios/NereusKit/Sources/NereusLink/TransmitStatus.swift` (the decoded message)
- Modify: `ios/NereusApp/Main/TransmitModel.swift` and the wiring in `ios/NereusApp/App/AppModel.swift`, as little as carries the status to the controller
- Test: `ios/NereusKit/Tests/NereusLinkTests/PttControllerTests.swift`, a new `TransmitStatusTests.swift`, the media start's own suite

**Interfaces:**
- Consumes: Task 1's capability, start field and 23-byte message, exactly.
- Produces: `PttController.State` gains a case or flag the screens read as "checking that the radio is off", and one for "the radio is still on the air from this phone". `PttController.checkingOffText` = `Checking that the radio stopped. PTT comes back by itself.` replaces `unresolvedOffText` everywhere.

**Acceptance:**
- A stop with no answer is sent again, one at a time, 1 s after the last one failed, for as long as the link is up, until the Core answers it. When accepted, or refused because another device holds transmit, PTT is ready again. Any other refusal keeps it checking.
- After an automatic reconnect with a stop unresolved, the phone sends the stop in the new session at once and unlocks on its answer, with no action by the operator.
- A status message also resolves a stop: only one from the current media connection with a higher serial than the last, whose command id is that stop's id or later, with the answered flag set, and where this phone's key epoch is 0.
- A status from before the stop (lower command id), an older serial, one from a replaced connection, or a mirror report left from the old session does not unlock PTT.
- A key waiting for its answer becomes keyed when a status shows this phone holding transmit, keyed, with that key's command id accepted and a key epoch other than 0; keepalives then carry that epoch. The late answer on the control connection changes nothing.
- If the status shows this phone keyed while a stop is unresolved, the state says the radio is still on the air, and a tap sends the stop.
- If the operator let go or tapped stop before the status arrived, the status never makes the key wanted again: a stop is on its way.
- With a Core that does not advertise `txStatusVersion`, the start has no new field, nothing waits for a status, and the repeated stop still unlocks PTT.
- In a test that counts commands, a 48 s stall with one press sends exactly one `tx.key`.
- No status for 1.5 s is no news: it neither unlocks nor locks.

**Verification:** highest risk tier, tests first; `PttControllerTests`, `PttRemoteCwTests`, `PttKeyGuardTests`, `TransmitStatusTests` and the media start's suite, on the Mac.

**Execution note (advisory):** opus. Transmit; the whole-branch review covers it. Needs Task 1's format.

- [ ] **Step 1:** Write the failing tests for the lock, the reconnect and the 48 s stall.
- [ ] **Step 2:** Keep each unresolved stop's verb and command id; send it again as above. Keep the logical owner's clearing as it is.
- [ ] **Step 3:** Decode the status and carry it from the media connection to the controller with the connection it came on.
- [ ] **Step 4:** Run the suites, commit.

## Task 4: The phone gives up on a silent control channel after 8 seconds

**Requirements:** design, "catch a stall in about 8 seconds".

**Files:**
- Modify: `ios/NereusKit/Sources/NereusLink/StationSession.swift`
- Test: `ios/NereusKit/Tests/NereusLinkTests/StationSessionTests.swift`

**Interfaces:**
- Consumes: nothing.
- Produces: `StationSession.silenceDeadline = .milliseconds(8_000)` and `StationSession.silenceProbeInterval = .milliseconds(2_000)`.

**Acceptance:**
- On a ready session over a control data channel that is not already on the 2 s cadence: when nothing has arrived for 2 s, the phone sends a ping. If nothing at all arrives for 8 s after that ping, the link is lost and the normal reconnect starts. Nothing arriving means no message, chunk, ping or pong.
- Any arriving byte within the 8 s keeps the link, even with the pong still behind other data.
- A 5 s silence never ends the link. A 48 s silence ends it no later than 11 s after the last arrival.
- A session over a WebSocket, and the 2 s cadence of a relayed or tunneled path, behave exactly as before. `busyGrace` still holds off the end.
- After the phone was suspended, the count starts from the first check after it resumes; the time asleep does not count.
- One silence starts one reconnect.

**Verification:** network boundary; `StationSessionTests` and `SessionTransportSwitchTests`, on the Mac, with the suites' own clock.

**Execution note (advisory):** opus. Independent of Task 3.

- [ ] **Step 1:** Write the tests, then the check. Run the suites, commit.

## Task 5: The PTT button and the notice tell the truth

**Requirements:** design, "make the PTT button tell the truth" and "get past the choose it for transmit first message".

**Files:**
- Modify: `ios/NereusApp/Main/PttButton.swift`, `ios/NereusApp/Main/KeyedOverlay.swift`, `ios/NereusApp/Band/BandSlicesModel.swift`, `ios/NereusApp/Driving/` (the PTT's words), and every other place that draws a PTT from the controller's state (Roundtable's hold PTT, any Live Activity or widget: find them with a search and list them)
- Modify: `docs/manual/11-troubleshooting.md`, `CHANGELOG.md` (one line each, in the words an operator would use)
- Test: `ios/NereusApp/Tests/SeveralDevicesScreenTests.swift`, `ios/NereusApp/Tests/BandSlicesModelTests.swift`, `ios/NereusApp/Tests/DrivingTransmitTests.swift`, a picture of each new state

**Interfaces:**
- Consumes: Task 3's states and `checkingOffText`.
- Produces: nothing later tasks use.

**Acceptance:**
- While the phone checks that the radio is off, every PTT reads `PTT` over `Checking`, looks as it does while waiting, and never `Tap` or `Hold`. The card shows `Checking that the radio stopped. PTT comes back by itself.`
- While the Core says this phone's key is still on, PTT looks keyed and its tap sends the stop.
- The card for the refusal code `chooseTransmitSlice` has a button, `Transmit on slice A` with the slice's own letter. A tap chooses that slice, taking transmit first where it must through the take's own question, closes the card once the Core accepts, and sends no key. A refusal shows its reason in the card.
- Tapping a lit TX badge on a slice this phone took and the Core has not settled sends the choice. On a settled slice it still sends nothing.
- A test runs the whole case with the fake station: press PTT, hold every answer for 48 s, reconnect, release. PTT ends ready, one `tx.key` was sent, and the button never read `Tap` in between.
- With large text and on the smallest iPhone, `Checking` and the card's button are not cut.

**Verification:** UI and transmit; the three app suites on the Mac; the controller looks at each picture. Hardware pending: JJ on LTE into a dummy load.

**Execution note (advisory):** opus. Last; needs Tasks 3 and 4.

- [ ] **Step 1:** Write the tests, then the button, card and badge.
- [ ] **Step 2:** Take the pictures, run the suites, commit.
