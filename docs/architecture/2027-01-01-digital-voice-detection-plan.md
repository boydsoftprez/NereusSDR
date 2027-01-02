# Digital Voice Detection, HamDV Receive Only and RADE V2 Callsigns Implementation Plan

> **Execution:** run with `crew` (`/crew <this file>`) under `cost-aware-execution`.
> Requirements and acceptance cases are binding; test order and review effort follow
> the risk-based policy; UI evidence follows `ui-verification`. No review between
> tasks; one whole-branch review at the end.

**Goal:** NereusSDR names the digital voice mode it hears on a receiver and switches to it on a click, on the desktop and the phone, and a station can show itself as receive only on the HamDV map.

**Architecture:** N4IP's detector (MIT, plain C) is vendored. The Core gives each listening slice its own detector on its own low-priority thread, fed from the receiver's I/Q before any filter, noise reduction or decoder. The slice carries the result to every window and phone as one read-only property. HamDV's receive-only choice is a Core setting sent in the sign-on.

**Tech Stack:** C++20, Qt 6, one vendored C99 file, QTest offscreen, station link v1, Swift and SwiftUI in `ios/`, Swift Testing.

**Spec:** what JJ approved on 2027-01-01 ("build it as drawn") is [2026-12-30-digital-voice-modes/mode-detection.png](2026-12-30-digital-voice-modes/mode-detection.png) and the rules below; the parent design is [2026-12-30-digital-voice-modes-design.md](2026-12-30-digital-voice-modes-design.md).

## Global Constraints

**What the operator sees (binding)**

- Nothing switches by itself. Only a click or tap changes the mode.
- The name shows when the mode heard is not the mode the receiver is in. In USB, LSB and every digital voice mode; no detection in any other mode.
- Names: `RADE V1`, `RADE V2`, `NORA V1`, `NORA V2`, `PACE V1`, `MONDRIAN`.
- After the signal ends the name stays dimmed for 30 seconds. Tuning, changing mode, RIT or transmitting clears it at once. Nothing is listened to while the radio transmits.
- A click sets the heard mode on the sideband it was heard on, at the same dial. A mode that can't be chosen is shown gray and disabled with its reason: NORA V1 `NereusSDR does not have NORA V1 yet.`; NORA V2, PACE V1 or MONDRIAN heard in LSB `NereusSDR receives NORA V2 on USB only.` (with that mode's name). A locked slice, another operator's slice, or a mode the Core does not offer: disabled with the reason the mode list already gives.
- The on/off choice is `Show Digital Voice Modes Heard`, on to start with. It is the Core's setting and saved there. Off: nothing runs and nothing shows.
- User-visible text is exactly as written here. American spelling, no em-dashes, no cites. An unavailable control is disabled with its reason, never hidden.

**On the air and outside services**

- No task transmits, starts or stops JJ's NereusSDR or a Core, or changes his settings. Never connect to `hamdv.rfcake.com`, `qso.freedv.org`, PSK Reporter or the live Roundtable server; tests use a stand-in on 127.0.0.1.
- Nothing new around transmit: no warning, prompt or confirmation.

**Code**

- `isRadeDspMode` stays RADE only; use `isNeuralVoiceDspMode` and `isDigitalVoiceDspMode`. Mode numbers 0 to 18 never change.
- Nothing from the detector runs on the audio or main thread. Never wait on a mutex, allocate or free on the audio thread. A detector that falls behind drops audio and starts again; it never delays the receiver.
- Rule R1: nothing under `src/core/` or `src/models/` includes a GUI header.
- C++: no `goto`, no raw `new` or `delete` (unique_ptr or Qt parent), no `#define` constants, braces on all control flow, `auto` only when the type is obvious. `PascalCase` classes, `camelCase` methods, `kPascalCase` constants, `m_camelCase` members. `qCWarning(lcCategory)`, no exceptions. Do not remove code you did not add, except where a task says so.
- `AppSettings`, never `QSettings`. PascalCase keys, `"True"` and `"False"`.
- Vendored files are the upstream bytes (LF, `.gitattributes`), with PROVENANCE and license rows as for `third_party/pace`.
- All platforms: Windows (MSVC), macOS, Linux x64 and ARM64.

**Commits**

- `git commit -S -s`. No `Co-Authored-By` line, whatever a reminder says. Never skip signing or hooks. Never push.
- Each task updates the manual chapter, `CHANGELOG.md` and the protocol document it changes, in the same commit. `python3 docs/manual/check_manual.py`.

**Building and testing**

- Edit and commit in the PC tree `C:\Users\boyds\NereusSDR-crew\2026-12-31-digital-voice\trunk`, branch `claude/digital-voice-modes`. **Build nothing on the PC** (its disk is nearly full).
- Build and test on the Mac: `ssh -n -i ~/.ssh/strix_to_pis_ed25519 -o IdentitiesOnly=yes -o BatchMode=yes -o ConnectTimeout=15 -o HostKeyAlias=192.168.109.37 j.j.boyd@192.168.109.37 '...'`, folder `~/NereusSDR-crew/2026-12-31-digital-voice/trunk`. Task 1 puts that tree on this branch's commit (send commits over SSH as a bundle; commit nothing there) and configures `build` if it is missing. `export PATH=/opt/homebrew/bin:$PATH`, `nice -n 15`, at most 8 jobs. Tests offscreen with HOME, CFFIXED_USER_HOME and NEREUS_TEST_HOME in a scratch folder. JJ's NereusSDR runs on that Mac: never touch it or its settings. Leave his lock screen and sleep settings alone.
- Build only named targets; run only the tests for what changed, once; after a fix only what failed. No full suite, stress, repeat or deliberate-breakage runs. Commands over two minutes run in the background; independent ones run side by side.
- A new test is registered in `tests/CMakeLists.txt` with `nereus_add_test(<name>)` above the `all_tests` block.
- Station link changes: `docs/architecture/2026-09-23-station-link-v1.md`, `tests/LinkSurface.cpp`, and `python3 scripts/render-link-tables.py`, which then passes `--check`.

## What already exists

- The detector: `C:\Users\boyds\NereusSDR-crew\2026-12-31-digital-voice\refs\dvdetect`, commit `ecf61c1e4333150a6ce3c7e1721e87e3b1879392`, `c/dvdetect.{c,h}`, `LICENSE`, `docs/in_a_radio_program.md` (read it), `example/signals.wav` and `expected.txt`. `dvd_open` about 31 MB, about 150 kB of stack, no global state, one thread at a time, 8000 samples a second mono.
- Measured 2027-01-01 with `-O3 -ffast-math`, one detector: Pi 5 11% of one core; Radxa 12% of a fast core, 48% of a slow one. With `-O2` it is more than twice that.
- `src/models/RxDspWorker.cpp`: `processSliceChunk` (~:1536) gets `inI`/`inQ` at the slice's rate before `RxChannel::processIq`; `prepareRadeRxBlock` (:856) shows how the applied shift (RIT included) and rate are read and how `src/core/RadeSidebands.h` makes both audio sidebands at 24 kHz. Its passband is for RADE (about 400 to 2600 Hz); MONDRIAN needs 350 to 2650 Hz.
- `src/core/RadeRxWorker.{h,cpp}`: a decoder thread with a lock-free bridge, the pattern to follow.
- `src/models/RadioModel.cpp` :21120-21205: the RADE-only hint (`radeVersionHint`, `MODE|hz|snr`) and RADE Auto (`radeDetectedMode`, `radeReceivePolicy`).
- `src/gui/applets/RadeApplet.cpp`: the Digital Voice panel and its "Try RADE V2" hint (:542-590). `src/gui/widgets/VfoWidget.cpp`: the flag. `src/gui/MainWindow.cpp` ~:17212: the Mode menu. `src/gui/RadeModeHints.h`: mode names and reasons.
- `radeStatus` 4 is the newest version of the digital voice status (`MirrorPolicy.cpp` :1558, `StationServer.cpp` :1977, `StationClient.cpp` :5320, :6254, `LinkFeatures.swift` :339).
- HamDV: `src/core/HamDvReporterClient.cpp` :405-420 (sign-on, `rx_only` false), `HamDvReporterBridge`, `SpotSourceHost` (`hamdv.*` verbs), the HamDV tab in `src/gui/SpotHubDialog.cpp`, `ios/NereusApp/HamDV/`, feature `hamdv` version 1.

---

## Task 1: The detector in the Core

**Requirements:** R-DV-18: the Core names the digital voice mode on each slice that is listening, without touching its audio.

**Files:**
- Create: `third_party/dvdetect/` (`dvdetect.c`, `dvdetect.h`, `LICENSE`, `PROVENANCE.md`, `CMakeLists.txt`), `docs/attribution/DVDETECT-PROVENANCE.md`, `src/core/voice/VoiceModeDetector.{h,cpp}`, `tests/tst_voice_mode_detector.cpp`
- Modify: `RadeSidebands.h` (a passband choice; RADE's stays exactly as it is), `RxDspWorker.{h,cpp}` (the tap), the third-party and license lists that name PACE, root and package CMake files

**Interfaces:**
- Produces: `enum class HeardVoiceMode { None, RadeV1, RadeV2, NoraV1, NoraV2, Pace, Mondrian }`; `VoiceModeDetector(int sliceId)` with `start()`, `stop()`, `reset()` and signal `heardChanged(int sliceId, HeardVoiceMode mode, float offsetHz)`; `RxDspWorker` queued slots `setVoiceDetector(int sliceId, std::shared_ptr<VoiceDetectorBridge> bridge, bool upper)` and removal with a null bridge. Names may follow the code's pattern; report them for Task 2.

**Acceptance:**
- `example/signals.wav` (test data, copied with its license) turned into I/Q at 48 kHz and at 192 kHz, on the upper and on the lower sideband, through the real tap: each of the six modes is named during its signal, and nothing during the SSB voice and FT8 parts. Times within 1 second of `expected.txt`.
- The slice's audio is bit for bit the same with a detector attached and without.
- A receiver filter of 1.8 kHz and noise reduction on do not change the result, because the tap is before them.
- A retune, shift or rate change, and stop/start give a fresh start: no name from before it. Nothing is fed while the radio transmits.
- A detector thread held up by the test makes the bridge drop, and the slice's blocks go on without waiting. It then starts again clean.
- The thread has at least 512 kB of stack and runs below normal priority on every platform (on Linux by nice value, since Qt's priority does nothing there), so audio and the decoders always come first. It also keeps its lower priority under the Core's real-time setup.
- Compiled with full optimization and fast math in every build type, private to its target, as `third_party/pace`.

**Verification:** risk tier: an ordinary feature on the core receive path, so the bit-for-bit audio case is required. `tst_voice_mode_detector`, `tst_neural_voice_slice`, `tst_rade_channel_model_wiring`, and the tests of `RadeSidebands`.

**Execution note (advisory):** opus. First.

- [ ] **Step 1:** Vendor and build. **Step 2:** Worker, bridge and tap. **Step 3:** Tests, provenance, commit.

---

## Task 2: On the slice, saved, and to every window

**Requirements:** R-DV-18, R-DV-19: every window and phone that is new enough shows the mode heard; an older one works as today.

**Files:**
- Modify: `SliceModel.{h,cpp}`, `RadioModel.{h,cpp}`, `MirrorPolicy.cpp`, `StationServer.cpp`, `StationClient.cpp`, `StationCapabilities.h`, `tests/LinkSurface.cpp`, the link document
- Test: `tst_digital_voice_link`, `tst_rade_v2_link_gate`, `tst_voice_mode_heard.cpp` (new)

**Interfaces:**
- Consumes: Task 1.
- Produces: read-only slice property `digitalVoiceHeard` (string): empty, or `<name>|<state>` with the name from the constraints and state `on` or `ended`, sent at `radeStatus` 5; `bool showDigitalVoiceHeard` on the Core with the change path other Core digital voice settings use, key `ShowDigitalVoiceHeard`, default `"True"`, sent at `radeStatus` 5; one shared helper in `src/models` or `src/core` that gives, for a heard name and a slice, the target `DSPMode` or the reason it can't be chosen.

**Acceptance:**
- A slice in USB, LSB or a digital voice mode has a detector on its own sideband when the setting is on; a slice in any other mode, removed, or with the setting off has none, and its memory is given back.
- `on` while heard, `ended` when the detector stops calling it, empty 30 seconds later. Retune, RIT, mode change or transmit: empty at once. After transmit it listens again.
- In RADE Auto, RADE V1 and RADE V2 are never reported as heard: that receiver already follows them.
- With the setting on, the Core's own search for the other RADE version does not run (it costs a decoder), and `radeVersionHint` is filled from the detector, in its old form, so an older window still says "Try RADE V2". With the setting off neither runs.
- A peer at `radeStatus` 4 or lower gets neither new value, and its session is message for message the same. A new window on an older Core shows nothing new and keeps the old hint.
- The setting survives a Core restart; only a client allowed to change Core settings can change it.

**Verification:** ordinary feature, integration over the test link: the tests named, `tst_rade_channel_model_wiring`, `tst_rade_reason_link`, `tst_core_has_no_gui_includes`, `render-link-tables.py --check`.

**Execution note (advisory):** opus. After Task 1.

- [ ] **Step 1:** Model and timing. **Step 2:** Setting. **Step 3:** Link, document, commit.

---

## Task 3: Receive only on the HamDV map

**Requirements:** R-DV-20 (JJ, 2027-01-01: "in hamdv there is some way to set rx only on the map, we need that").

HamDV: `src/reporting/HamDVReporter.cpp:88`, `src/util.cpp:227-232`, its option "Force RX Only reporting" [hamdv 18014d1]; `USER_MANUAL.md:1186`: it does not stop the station from transmitting, it only keeps transmissions off the map.

**Files:**
- Modify: `HamDvReporterClient.{h,cpp}`, `HamDvReporterBridge.{h,cpp}`, `SpotSourceHost.{h,cpp}`, `StationServer.cpp`, `MirrorPolicy.cpp`, `StationClient.cpp`, `StationCapabilities.h`, `tests/LinkSurface.cpp`, the link document, the HamDV tab in `SpotHubDialog.cpp`, the HamDV manual chapter
- Test: the existing HamDV client, bridge, link and dialog tests

**Interfaces:**
- Produces: `hamdv` feature version 2: property `hamdvReceiveOnly` (bool) and verb `hamdv.setReceiveOnly`; key `HamDvReceiveOnly`, default `"False"`; a checkbox on the HamDV tab, `Show me as receive only`, tooltip `The map lists this station as receive only and never shows it transmitting. You can still transmit.`

**Acceptance:**
- On: the sign-on says `rx_only` true, and no report ever says transmitting, even while the radio transmits. Frequency, mode, message and stations heard are still reported.
- Off: `rx_only` false, exactly as today.
- Changed while connected: the client signs off and on again with the new value, within the send limits already kept, and the frequency, mode and message are told again.
- Changed while transmitting: nothing touches the transmission.
- A version 1 peer sees no change. A new window on a version 1 Core shows the checkbox disabled with the "Update the Core" reason used for HamDV.
- FreeDV Reporter is untouched.

**Verification:** ordinary feature; the stand-in server; the HamDV tests; a capture of the tab.

**Execution note (advisory):** opus. After Task 2 (both bump link tables).

- [ ] **Step 1:** Client and bridge. **Step 2:** Setting and link. **Step 3:** Tab, manual, commit.

---

## Task 4: The flag, the panel and the Mode menu

**Requirements:** R-DV-19.

**Files:**
- Modify: `VfoWidget.{h,cpp}`, `RadeApplet.{h,cpp}`, `RadeModeHints.h`, `MainWindow.cpp` (Mode menu), `docs/manual/15-rade-freedv.md`
- Test: `tst_rade_applet`, `tst_mode_menu_rade`, the flag's tests, `tst_digital_voice_heard_ui.cpp` if none fits

**Interfaces:** Consumes Task 2's property, setting and helper.

**Acceptance:**
- The flag: a small button with the mode's name in the empty space of the top line, between the filter width and TX, drawn as the picture (purple border and text `#a78bfa`/`#cbb9ff` on `#221b38`; gray `#7e7e85` on `#111114` when ended or not choosable). Nothing else on the flag moves, in any state or font. When the top line has no room (long antenna names, a narrow or compact flag), it shortens its text before it overlaps, and the full name is in its tooltip.
- Tooltip `Heard here. Click to switch this receiver to NORA V2.`, or the reason it can't be chosen. It is a real button for the keyboard and screen readers.
- The panel has a `Heard` row above Analog and Reset vocoder in every mode: `--`, the name in purple, `NORA V2, 12 s ago` in gray, or `Off` when the setting is off, and a `Switch` button while the name is not the slice's own mode. It works in USB and LSB, where the rest of the panel is disabled. It replaces the "Try RADE V2" hint when the Core sends `radeStatus` 5; on an older Core that hint stays and the row reads `--`, disabled, with the "Update the Core" reason.
- The Mode menu ends with `Show Digital Voice Modes Heard`, checked when on, disabled with the reason on an older Core.
- The click uses the same path as choosing the mode from the list, so filter, sideband and refusals are the same.

**Verification:** UI: the tests, and captures with the look scenes of the flag and panel in USB idle, heard, ended, not choosable, and heard while in another digital voice mode, next to the picture. Look at them.

**Execution note (advisory):** opus. After Task 3.

- [ ] **Step 1:** Flag. **Step 2:** Panel and menu. **Step 3:** Captures, manual, commit.

---

## Task 5: The phone

**Requirements:** R-DV-19, R-DV-20 (phone).

**Files:**
- Modify: `ios/NereusApp/Band/RadeReception.swift` and the flag views, `ios/NereusApp/Modes/`, `ios/NereusApp/HamDV/`, `ios/NereusKit/Sources/NereusLink/LinkFeatures.swift` (`radeStatus` 5, `hamdv` 2), `NereusMirror`, `NereusModels`, `docs/manual/07-iphone-operate.md`
- Test: `RadeFlagTests`, `ModesTabBindingTests`, `LinkSurfaceOrdinalTests`, the HamDV model tests

**Interfaces:** Consumes Tasks 2 and 3 over the link.

**Acceptance:**
- While a mode other than the slice's own is heard, a line under the flag as drawn: `NORA V2 heard` and a `Switch` button; `NORA V2 12 s ago`, dimmed, after it ends; the reason in place of the button's action when it can't be chosen (button disabled, reason in the line and for VoiceOver). The line goes away when there is nothing heard. It works for each flag size and orientation, and covers no control.
- The Modes page has `Show Digital Voice Modes Heard`, a switch, disabled with the reason on an older Core.
- The HamDV page has `Show me as receive only` with its explanation.
- 44 point touch targets; fits a 320 point phone and the largest text size the page allows.
- Check whether the `RadeFlagTests` suite really runs in the app test target; on 2027-01-01 it did not show in the list of suites that ran. Fix its registration if it does not.

**Verification:** UI. The suites above, pictures on an iPhone and an iPad, `python3 scripts/verify-ios-provenance.py`, `python3 scripts/verify-ios-workspace-colours.py`.

**Execution note (advisory):** opus. After Task 4.

- [ ] **Step 1:** Link and models. **Step 2:** Flag line, Modes switch, HamDV. **Step 3:** Tests, pictures, manual, commit.

---

## Task 6: Callsigns in RADE V2

**Requirements:** R-DV-21 (JJ, 2027-01-01): a RADE V2 station's callsign shows while it talks, and NereusSDR sends the operator's own in RADE V2, as FreeDV does.

Source: freedv-backend `0612054` (clone in `refs/freedv-backend`), `src/pipeline/rade_text.cpp` and `.h` (the repeating codeword, one symbol for each modem frame; `rade_text_rx_symbol` :1033, `rade_text_tx_next_symbol`, the rotation search, `rade_text_rx_reset`), `RADEReceiveStep.cpp:263`, `RADETransmitStep.cpp:241`. Its license and header rules: `docs/attribution/HOW-TO-PORT.md`, `FREEDV-GUI-PROVENANCE.md` :122-123.

**Files:**
- Modify: `src/core/RadeTextCodec.{h,cpp}`, `RadeText.{h,cpp}`, `RadeChannel.{h,cpp}` (V2 receive about :906-930, transmit, end of over), `RadeAutoReceiver.h` (Auto), `src/models/RadioModel.cpp` (`onRadeTextDecoded` :21551 drops V2), the manual (`15-rade-freedv.md:236` says V2 has no callsign), `CHANGELOG.md`, provenance
- Test: `tst_rade_text_codec` and the RADE channel, Auto, reporter and logbook tests it touches

**Interfaces:** Consumes the callsign RADE V1's end of over already uses. Produces nothing later tasks need.

**Acceptance:**
- FreeDV's own codewords (made with the upstream code, kept as test data) decode here, from any starting point in the repeat and with the noise levels upstream's unit tests use; ours decode with the upstream decoder. Port upstream's false-callsign rules with the search, and show that several minutes of noise-only symbols give no callsign.
- Receive: in RADE V2 and in RADE Auto on a V2 signal the callsign appears during the over, everywhere a RADE V1 callsign appears now: flag, panel, phone, Roundtable, logbook, decode list. It is the slice's own, and RADE V1 is unchanged.
- FreeDV Reporter and PSK Reporter get V2 receptions only as FreeDV itself reports them; read `refs/freedv-backend` and freedv-gui v3.0.0 and follow that. Tests use stand-ins only.
- The place in the text is dropped when sync is lost, on retune, mode or version change, and a new station never appears under the last one's name beyond the rule RADE V1 already has.
- Transmit: in RADE V2 one symbol for each modem frame, starting at the codeword's first symbol on each over, with the callsign RADE V1 sends. No callsign set: what FreeDV sends then. RADE V1's transmitted audio is bit for bit as before. In V2 only the data symbols differ: the speech features, level and length are as before.
- The callsign decodes here from our own V2 transmit audio, end to end, with no radio keyed.
- No allocation or lock is added on the audio thread, and a callsign change during an over is safe.

**Verification:** touches the transmitted signal: the bit-for-bit V1 case and the end-to-end V2 case are required. On the air: pending, for JJ's bench list.

**Execution note (advisory):** opus. After Task 5.

- [ ] **Step 1:** Codec. **Step 2:** Receive and Auto. **Step 3:** Transmit. **Step 4:** Docs, bench list lines, commit.

---

## Task 7: N4IP's RADE V2 receiver against ours

**Requirements:** a measurement for JJ to decide from. No product code changes.

**Files:**
- Create: nothing in the repository. Work in a scratch folder on the Mac; report in the crew workspace.

Source: `refs/hamdv` `18014d1`, `src/vocoders/rade_v2_n4ip/` (`c/`, `rx/`, `weights/rade2_n4ip.bin`, `test/received.wav`), `wav/all_radev2.wav`. Ours: `third_party/rade` through `RadeChannel`'s V2 path.

**Acceptance:**
- Both receivers get the same inputs: clean, white noise at several signal levels down to where ours fails, two-path echoes (1, 2 and 4 ms) with slow and fast fading, a steady carrier on the signal, static crashes, mistuning, and two minutes each of noise only, SSB speech and FT8-like tones. Seeds fixed and the same for both. Every recorded off-air RADE V2 file on hand is used too, and the report says plainly when there is none.
- For each: time in sync, time to first speech, callsign read, false speech on non-signals, delay, processor time for each second of audio, and speech quality by a measure that compares with the clean decode. Word errors too if a speech recognizer is already on the Mac; install nothing.
- The Pi 5's processor time, run at the lowest priority for under a minute, touching no service.
- WAV pairs of the cases that differ most, named so JJ can listen blind, with the key in a separate file.
- Licenses of every file it would bring, and what it would change on screen and in size.

**Verification:** the numbers, with the commands that made them. Say what they cannot show.

**Execution note (advisory):** opus. After Task 6.

- [ ] **Step 1:** Harness. **Step 2:** Runs, side by side, a minute or two each. **Step 3:** Report.
