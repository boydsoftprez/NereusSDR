# Roundtable Shows the Callsign Your Radio Decoded: Implementation Plan

> **Execution:** run with `crew` under `cost-aware-execution`. Requirements and
> acceptance cases are binding; test order and review effort follow the risk-based
> policy; UI evidence follows `ui-verification`. No review between tasks; one review
> at the end.

**Goal:** where Roundtable says "Unknown" and this station's own radio decoded the
caller, every screen of this station shows the callsign and the mode instead.

**Architecture:** the Core attaches `decoded: {"callsign", "mode"}` to the unknown turn
(and to the unknown summary) in its own `RoundtableModel`. The station link already
carries those records whole, so a remote window and the phone read the same field.
Nothing is sent to the Roundtable server.

**Tech Stack:** C++20, Qt 6, Swift 6 / SwiftUI.

**Spec:** agreed with JJ Boyd on 2027-01-01 from drawings of the flag, the tag, the
opened card and the phone sheet. JJ's choice: "Only me", nothing extra goes to
Roundtable. This file records it.

## Global Constraints

- Nothing new is sent to the Roundtable server, HamDV, FreeDV Reporter or PSK Reporter. `RoundtableClient` sends no new field and no `_name` request by itself.
- Never connect to a live server. Tests use the existing stand-ins.
- Never transmit, start, stop or touch a running NereusSDR or a Core, or any settings.
- A name comes only from a real decode: `RadioModel::onRadeTextDecoded` (NORA V2, PACE V1, MONDRIAN and RADE V1). Never from the FreeDV Reporter fallback (`RadioModel.cpp`, the `stationUpdated` connection that also writes `lastRadeRxCallsign`). RADE V2 stays "Unknown". (Changed later the same day by R-DV-21: a RADE V2 callsign names the turn too, as `RADE V2`.)
- The gold glyph, ring and frame stay: they mean the station is not signed in to Roundtable. The turn's kind stays `unknown` everywhere; counts, doubles, naming, reports and history requests behave as before.
- The server's own `heard` (how many stations heard a turn, a number on every turn and summary) is a different field and stays untouched.
- User-visible text, exactly: `Decoded by your radio · not on Roundtable`. Mode names as `digitalVoiceDisplayName` gives them (`NORA V2`, `PACE V1`, `MONDRIAN`; RADE V1 as Roundtable already writes it). American spelling, no em-dashes.
- Rule R1: nothing under `src/core/` or `src/models/` includes a GUI header.
- C++ style as `CLAUDE.md`. Each changed file's "Modification history (NereusSDR)" gets a dated line (2027-01-01, J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code).
- Commits: `git commit -S -s`, no `Co-Authored-By` line whatever a reminder says. Never skip signing or hooks. Never push.
- Edit and commit on the PC in `trunk`. **Build nothing on the PC** (its disk is under the 40 GB line). Build and test on the Mac, following `how-to-mac.md`, in our folder only, with `nice -n 15`.
- Run only the tests a task names; after a fix, only what failed. No stress, repeat or deliberate-breakage runs.

## What already exists

- `src/models/RoundtableModel.{h,cpp}`: `applyRoom`, `applyRoomDelta`, `applyRooms`, `applyRoomsDelta`, `room()`, `rooms()`, `roomRecords()`, `roomsRecords()`, `rebuildRoomFromRecords()`, `nowMs()`/`setClockForTest()`. Turns are JSON objects keyed by id, kept in `RoomView::turns`.
- `RadioModel::onRadeTextDecoded`, `onNeuralVoiceStation` (an empty callsign means another over began), `onRadeSyncChanged`, `roundtableModeOf`, `m_roundtableModel`.
- `StationServer` publishes `roomsRecords` and `roomRecords` as streams; `StationServer.cpp` near "isRoundtableStream(batch.stream)" strips fields for old peers.
- Desktop drawing: `src/gui/roundtable/RoundtableTagLayout.{h,cpp}` and `RoundtablePanel.cpp`. A known talker already draws a white callsign with its mode in violet.
- Phone: `ios/NereusApp/Roundtable/` and its `RoundtableModel`.
- The server ends an unknown turn 3 s after the last present reading (`roundtable/server/nereus_roundtable/turns.py`, `QUIET_MS`).

## File Structure

| Modify | Change |
|---|---|
| `src/models/RoundtableModel.{h,cpp}` | holds what each slice decodes now and attaches `decoded` to unknown turns and summaries |
| `src/models/RadioModel.cpp` | tells it of sync, over starts, decodes, retunes and mode changes |
| `src/gui/roundtable/RoundtableTagLayout.{h,cpp}`, `RoundtablePanel.cpp` | show `decoded` |
| `ios/NereusApp/Roundtable/*` and the phone's Roundtable model | show `decoded` |
| `docs/architecture/2026-09-23-station-link-v1.md`, manual chapter, `CHANGELOG.md` | describe it |

## Task 1: The Core and the desktop

**Requirements:** the Goal, on the Core, an all-in-one desktop and a remote window.

**Files:** the first three rows and the last row of File Structure. Tests:
`tests/tst_roundtable_model.cpp`, `tests/tst_roundtable_tag_layout.cpp`,
`tests/tst_roundtable_flag_line.cpp`, `tests/tst_roundtable_panel.cpp`,
`tests/tst_station_roundtable_link.cpp`.

**Interfaces:**
- Consumes: nothing.
- Produces: on a turn whose `kind` is `unknown`, and on a summary whose `state` is `unknown`, the optional JSON object `decoded` = `{"callsign": "VA3WTB", "mode": "PACE V1"}`. Absent when there is no name. `callsign` is never empty; `mode` may not be empty either.

**The rule for when a name belongs to a turn.** All times are the Core's own clock
at the moment the Core saw the event (`steadyMs()`, which a change of the computer's time
does not move), never compared with the server's. A wrong callsign is worse than
"Unknown": where two rules disagree, no name.
- For each slice the model keeps the current over: dial in Hz, family, mode, callsign (empty until decoded), when it began, whether the signal is still there, when it was lost.
- An over starts when the decoder finds a signal, or reports a new over (the empty callsign). Its callsign is then empty, and a live unknown turn there that showed the last over's name goes back to no `decoded`.
- A turn matches an over when its family is the slice's and its `hz` is within 1000 Hz of the slice's dial. Check that against how unknown turns and frequency contexts carry `hz` in rooms; if an unknown turn carries a room center instead of the dial, use the turn's frequency context or source room as `chooseTurn` does, and say so in the report. An unknown turn's `hz` is its room's center (`rooms.py:442`), so a turn whose `sourceRoom` is the slice's own room matches too.
- On a decode: the name goes to the matching live unknown turn; with none live, to the matching unknown turn that ended at most 3000 ms ago, only if that turn has no name and the over began at least 3000 ms before the Core saw the turn end (the server ends an unknown turn 3 s after its last reading, so a later over cannot be that turn's). A name that another over gave is never replaced.
- A `talking` or `doubled` turn counts while it is keyed and not ours. In its 3 s `ending` wait it does not count, so a reply that begins then is named. Our own station's turn (its talker is the view's `you` member) never counts, nor does a double of ours with one other station; a double that cannot tell counts. A room summary tells neither, so it counts only for a room no view shows.
- Nothing is named while a turn that counts is open in the matching room (the slice's own, or one within 1000 Hz, same family).
- An over whose signal is there while such a turn counts is the signed-in station's, and stays so after that station unkeys: it never names an unknown turn, and live turns it named lose the name. The same when an `ending` talker keys again, and when an over decodes the callsign of a talker whose turn is still open, `ending` too.
- When a signed-in station's turn opens, a live unknown turn there, or one that ended at most 3000 ms ago, loses the name if it is that station's own callsign.
- 4500 ms after the signal went, a turn still live loses the name that over gave, and that over does not give it back (the server ends an unknown turn 3 s after the last reading, and readings go out once a second). An ended turn keeps its name.
- When any slice's decoder finds a signal, the live turns it matches lose a name that came from a slice whose signal has gone.
- A live unknown turn that loses its name is offered to the other slices' overs, as if it had just appeared.
- When an unknown turn first appears: it takes the matching over's name if that signal is still there. If the signal was lost at most 2000 ms ago, it takes it only if that over has not named a turn yet.
- Once a turn has ended its name stays on it (last talker, earlier turns).
- A retune beyond 1000 Hz, a mode change or the slice going away ends the over. Names already on ended turns stay; a live turn there loses its name.
- A turn that becomes or is replaced by a known talker shows the known talker. `decoded` is never on a `talking` or `doubled` turn.
- Replacing a room view from the server (`applyRoom`) keeps names on turns with the same id. Names are dropped with their turns.
- Summary `decoded` is for the slice's own frequency while its state is `unknown`, by the same rule, so a second slice whose room is not in view also shows its name.

**What the desktop shows** (the drawing is
`../../2026-12-31-digital-voice-modes-plan/captures/qa-0101/name/desktop.png` from `trunk`):
- Flag row: `Roundtable · 1 · VA3WTB · PACE V1`, with the same short forms a known talker uses when it is tight. Gold glyph.
- Tag and the strip line above the waterfall: white callsign, violet mode, gold glyph, bar and frame.
- Opened card: the same heading, and under it one small dim line, `Decoded by your radio · not on Roundtable`. The line takes its own height; nothing overlaps at the smallest card, and it is elided rather than overflowing.
- Ended: the name in place of `Unknown` or `Last unknown signal` in the last-talker heading, tag text and earlier rows, worded as for a known last talker.
- `RoundtablePanel.cpp`: the same in its heading, its "Last talker" line, its rows and the big `? Unknown` title. "Name this turn" and its buttons stay as they are.
- Accessible names and tooltips that said Unknown say the callsign, the mode and `decoded by your radio`.
- `decoded` changing redraws at once: include it in whatever decides a card or tag is unchanged (`roundtableCardSameStructure` and its like).

**Acceptance:**
- PACE V1 on 7.160 with a live unknown turn at 7160000; decode `VA3WTB`: the turn and its published `turn:<id>` record carry `decoded` {VA3WTB, PACE V1}; a model fed those records gives the same `room()`.
- The decode arrives 1 s before the turn first appears, signal still there: the turn is named on arrival.
- The signal is lost, the named turn ends, and a new unknown turn starts 1 s later with no new over: no `decoded` on it.
- Another over begins in the same live turn: `decoded` goes away; decode `K1ABC`: it says K1ABC.
- RADE V1 decode 2 s after its turn ended: the ended turn is named. At 4 s: not named.
- A FreeDV Reporter name on a RADE V1 slice: no `decoded`. A RADE V2 decode: no `decoded`.
- Slice at 7.160, unknown turn at 7.163: not named.
- The turn turns into a known talker `W1AW`: screens say W1AW, no "Decoded by your radio" line.
- A captured set of everything `RoundtableClient` sends during a decode has no `name` message and no `decoded`.
- Flag, tag, card, strip and panel text with and without `decoded`, live and ended, as above. With no `decoded` every existing text is unchanged.
- A remote window fed by a stand-in Core shows the name; a peer that declared `roundtable` 1 still gets a readable record.

**Verification:** ordinary feature. Unit tests first for the rule above, with the test
clock. Then the five test files named, built and run once on the Mac. Then captures of
the flag, the tag, the strip line and the opened card with a decoded name, at normal and
smallest card size, made with the existing Roundtable render tests or capture tool, and
copied to `captures/rt-name/desktop/` in the crew workspace.
`python3 docs/manual/check_manual.py` passes, and `python3 scripts/render-link-tables.py --check`.
Hardware: pending, JJ hears a PACE or NORA station on the air.

**Execution note (advisory):** opus. No transmit, network, secret or settings path.

- [ ] **Step 1:** the rule and its tests in `RoundtableModel`, then its feed from `RadioModel`.
- [ ] **Step 2:** the desktop screens and their tests.
- [ ] **Step 3:** docs, one build and test pass, captures, one signed commit.

## Task 2: The iPhone and iPad

**Requirements:** the Goal, on the phone app.

**Files:** `ios/NereusApp/Roundtable/` (`RoundtableFlagLine.swift`,
`RoundtableTagLayer.swift`, `RoundtableRoomView.swift`, `RoundtableFrequencyView.swift`,
`RoundtableToolsPage.swift`), the phone's `RoundtableModel` (`Turn` and the summary), and
their tests in `ios/NereusApp/Tests/` (`RoundtableModelTests`, `RoundtableCardLayoutTests`,
`RoundtableSheetTests`, `RoundtableToolsPageTests`, `RoundtableVoiceShotTests`).

**Interfaces:**
- Consumes: the optional `decoded` object `{"callsign", "mode"}` on a `turn` record whose kind is `unknown` and on a room summary whose state is `unknown`, from Task 1. A Core without it sends none, and the phone then reads as before. A `decoded` with an empty or missing callsign is ignored.
- Produces: nothing.

**What the phone shows** (the drawing is `captures/qa-0101/name/phone.png` in the crew workspace):
- Every place that says `Unknown`, `Unknown signal` or `Unknown talker` for that turn says the callsign, white, with the mode in the violet a known talker's mode uses, and keeps the gold glyph.
- The compact flag line says `VA3WTB · PACE V1`.
- The opened sheet and the card have the small line `Decoded by your radio · not on Roundtable` under the heading.
- VoiceOver says the callsign, the mode and "decoded by your radio".
- Naming a turn stays as it is.

**Acceptance:**
- A turn record with `decoded` {VA3WTB, PACE V1}: flag line, tag, card, sheet, frequency view and tools rows say VA3WTB and PACE V1, glyph `.unknown`.
- The next upsert of that record without `decoded`: `Unknown` is back.
- The turn ended: the last-talker wording with the callsign.
- A known talker turn carrying a stray `decoded`: the known talker, no small line.
- No `decoded`: every existing test passes unchanged.
- On the narrowest phone (320 pt) and at the largest text size the app supports, nothing overlaps; the callsign wins over the mode when both do not fit.

**Verification:** ordinary feature with a screen. The named test files, built and run once
on `Digital Voice iPhone`, and the picture tests on `Digital Voice iPad`, one simulator at
a time. New pictures: the spectrum with the tag and flag line, the sheet small and full,
320 pt, iPad, copied to `captures/rt-name/phone/` in the crew workspace.

**Execution note (advisory):** opus. After Task 1. No transmit, network, secret or settings path.

- [ ] **Step 1:** read `decoded` in the phone's model, with tests.
- [ ] **Step 2:** the screens, tests and pictures, one signed commit.
