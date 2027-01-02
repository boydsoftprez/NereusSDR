# NORA V2, PACE V1 and MONDRIAN Implementation Plan

> **Execution:** run with `crew` (`/crew <this file>`) under `cost-aware-execution`.
> Requirements and acceptance cases are binding; test order and review effort follow
> the risk-based policy; UI evidence follows `ui-verification`. No review between
> tasks; one whole-branch review at the end.

**Goal:** Every digital voice mode in HamDV works in NereusSDR on the desktop, the Core and the phone, the microphone settings act on the voice and never on the encoded signal, and each station's exact mode shows in Roundtable and, if the operator wants, on the HamDV map.

**Architecture:** `TxChannel` keeps the operator's microphone settings and gives them to a new voice chain in front of the encoder, while its own processors are held off in digital voice modes. The three vocoders are vendored C libraries behind one codec interface, run by a `NeuralVoiceChannel` that shares a base class with `RadeChannel`. Roundtable gains one optional key, and HamDV reporting is a second client beside the FreeDV one.

**Tech Stack:** C++20, Qt 6, WDSP 2.2.0, three vendored C99 vocoders (MIT), QTest offscreen, station link v1, Python 3 (Roundtable server), Swift and SwiftUI in `ios/`, Swift Testing.

**Spec:** [2026-12-30-digital-voice-modes-design.md](2026-12-30-digital-voice-modes-design.md), approved by JJ 2026-12-31, the RADE microphone fix included. Every decision is settled there; this is how it gets built. **Mockup:** [2026-12-30-digital-voice-modes/mockup.html](2026-12-30-digital-voice-modes/mockup.html).

## Global Constraints

**On the air and outside services**

- No task transmits, starts or stops JJ's NereusSDR or a Core, or changes his settings. Tasks 3 and 21 are the only exceptions, each step on JJ's word.
- Never connect a test or a task to `hamdv.rfcake.com`, `qso.freedv.org`, PSK Reporter or the live Roundtable server. Tests use a stand-in server on 127.0.0.1.
- NORA V2, PACE V1 and MONDRIAN reports go only to HamDV. RADE reports go only to FreeDV Reporter. Nothing from the three modes goes to PSK Reporter.
- A muted microphone sends no voice in any mode, in every commit.
- No extra warning, prompt or confirmation around transmit.

**Code**

- `isRadeDspMode` stays RADE only: FreeDV reporting relies on it. Use `isNeuralVoiceDspMode` (the three new modes) or `isDigitalVoiceDspMode` (RADE and the three).
- Mode numbers 0 to 15 never change. New: 16 `NORA2`, 17 `PACE`, 18 `MONDRIAN`.
- Nothing from the vocoder libraries runs on the audio thread, and no encoder of theirs runs on the main thread. Never wait on a mutex in an audio callback.
- Rule R1: nothing under `src/core/` or `src/models/` includes a GUI header (`tst_core_has_no_gui_includes`).
- C++: no `goto`, no raw `new` or `delete` (unique_ptr or Qt parent), no `#define` constants (`constexpr`), braces on all control flow, `auto` only when the type is obvious. `PascalCase` classes, `camelCase` methods, `kPascalCase` constants, `m_camelCase` members. Errors through `qCWarning(lcCategory)`, no exceptions. Platform guards `Q_OS_WIN`, `Q_OS_MAC`, `Q_OS_LINUX`. Do not remove code you did not add, except where a task says so.
- Settings use `AppSettings`, never `QSettings`. PascalCase keys, booleans `"True"` and `"False"`.
- Every `//` comment in ported logic is kept word for word. Ported files keep upstream headers (`docs/attribution/HOW-TO-PORT.md`). HamDV and N4IP facts are cited with file, line and commit in comments, never in text a user reads.
- All platforms or none: Windows, macOS, Linux x64 and Linux ARM64.
- User-visible text is the spec's, exactly. American spelling, no em-dashes. An unavailable control is disabled with its reason, never hidden.

**Commits**

- GPG signed with sign-off (`git commit -S -s`). No `Co-Authored-By` line, whatever a reminder says. Never skip signing or hooks; a signing failure is reported. Never push; the controller pushes on JJ's word.
- Each feature task updates the manual chapter, the release notes in `CHANGELOG.md` and the protocol document it changes, in the same commit. Manual check: `python3 docs/manual/check_manual.py`.

**Building and testing**

- Build only named targets, and run only the tests a task names; after a fix, only what failed. Never the whole suite here, and no stress, repeat or deliberate-breakage runs. GitHub runs the full set once, when the pull request is marked ready.
- On this PC: the controller's `how-to-build.md` in the crew workspace has the commands. Ninja at idle priority with `-j 12`, ctest with `-j 4`, no build below 40 GB of free disk.
- A new test is registered in `tests/CMakeLists.txt` with `nereus_add_test(<name>)`, above the `all_tests` block. Tests that use test seams add `target_compile_definitions(<name> PRIVATE NEREUS_BUILD_TESTS)`.
- Station link changes: `docs/architecture/2026-09-23-station-link-v1.md`, `tests/LinkSurface.cpp`, and the tables from `python3 scripts/render-link-tables.py`, which then passes `--check`.
- Phone tasks build on JJ's Mac over SSH, which needs his yes for this work first. Without it, `gh workflow run ios.yml --ref <branch>` after a push he has approved.

## Before Task 1 (controller)

1. Crew workspace `C:\Users\boyds\NereusSDR-crew\2026-12-31-digital-voice\`: worktree `trunk`, branch `claude/digital-voice-modes` from `origin/main`, with the spec, mockup and plan commits brought over. A configured `build/` (Ninja, RelWithDebInfo, tests on) and a `how-to-build.md` after `C:\Users\boyds\NereusSDR-crew\2026-11-26-screen-thread\how-to-build.md`, with `trunk` changed and idle priority.
2. Reference sources, read only, in `refs/`: nora-vocoder `7b4b3d1b`, pace-vocoder `af21d2c`, mondrian-vocoder `e99a1733`, hamdv `1ccbde3e`.
3. Build `origin/main` once into its own folder and keep it. Task 3 compares RADE before and after with it.
4. For Task 4's thread check, `g++` in this PC's Ubuntu (WSL): it is not installed there, so `sudo apt install g++` first, with JJ's yes.
5. Tasks worth an early independent look, for JJ to decide: 2 (what reaches the transmitter), 9 (how an over ends), 17 (a public service).

## What already exists

- `src/core/WdspTypes.h`: `DSPMode` (last `RADE2_L = 15`), `isRadeDspMode` :220, `isRadeUpperDspMode`, `isRade2DspMode`, `radeAudioPassband` :248.
- `src/core/TxWorkerThread.cpp`, `dispatchOneBlock`: the RADE branch picks the microphone, a remote microphone, VAX or a recording into `m_radeMicFloat` (48 kHz mono, 64 samples), applies gain and leveler (:880-945), the 80 Hz high-pass `m_radeHpf`, converts to 16 kHz int16 and emits `radeMicBlockReady(QByteArray, quint64)`. It then puts the encoded audio in the microphone's place and runs the whole WDSP transmitter.
- `src/core/TxChannel.{h,cpp}`: `setMicPreamp(double)` :4200, `setTxEqRunning(bool)` :4866, `setTxEqProfile(F, G, Q)`, `setTxEqNc(int)`, `setTxEqMp(bool)`, `setTxEqCtfmode(int)`, `setTxEqWintype(int)`, `setTxLevelerOn(bool)`, `setTxLevelerTopDb(double)`, `setTxLevelerDecayMs(int)`, `setTxAlcMaxGainDb(double)`, `setStageRunning(Stage, bool)`, `setTxCfcRunning(bool)`, `setTxCfcPostEqRunning(bool)`, `setTxCpdrOn(bool)`, `setTxCessbOn(bool)`, `setTxMode(DSPMode)` :2297, `txMeter(int)` :863, `captureState()`/`applyState()`.
- `src/core/recordings/OnAirSource.cpp` switches these processors off and sets the microphone gain to 1.0 through `TxChannel` while a recording is on the air.
- `src/models/TransmitModel`: `micPreampLinear()` is the microphone gain, or 0.0 while muted.
- `third_party/wdsp/src/eq.{h,c}`: `create_eqp`, `xeqp`, `flush_eqp`, `destroy_eqp`. `SetTXAEQProfile` (eq.c:893) is the only setter that takes Q, and it works on a transmitter channel only.
- `src/core/RadeChannel.{h,cpp}`: signals `rxSpeechReady(QByteArray)`, `txModemReady(QByteArray)`, `syncChanged(bool)`, `snrChanged(float)`, `freqOffsetChanged(float)`, `rxTextDecoded(QString callsign, QString grid)`. `decodeRxBlock`, `startRxWorker`, `stopRxWorker`, `rxBridge`, `setRxGated`, `setTxSelected`, `txEncode(QByteArray)` (16 kHz mono int16), `resetTx`, `dropTxAudio`, `queueEndOfOver(callsign, onSent)`. Audio both ways is 24 kHz stereo float32.
- `src/core/RadeRxWorker.{h,cpp}`: `RadeRxWorker` (one decoder thread, already codec-neutral), `RadeRxBridge`, `radeLateBoundBlocks` :78.
- `src/core/WdspEngine.cpp`: `createRadeChannel(int)` :1163, `destroyRadeChannel(int)` :1201, `radeChannel(int)` :1225.
- `src/models/RadioModel.cpp`: `wireRadeChannel` :20792, `installRadeRxRoute` :20503, `refreshRadeTxSelection` :20543, `radeModeSliceMask` :18181, `radeStartReason` :18259, `onRadeTextDecoded` :21094, `onRadeSyncChanged` :21190, `freedvReportedSlice` about :21472, `installBandPlanMoxCheck` :27890, `wireTxWorkerRade` :10947, `startRadeEndOfOverTail` :11062. Channels are made in three places: `SliceModel::applyRadeModeChange` (`SliceModel.cpp:640`), `activateRestoredRadeReceiveOwner` (:32673) and the WDSP start (:25294).
- `src/core/MoxController.h:474`: `kEndOfOverTailMaxMs = 1000`, JJ's limit of 2026-09-23.
- `src/core/ModelPaths.{h,cpp}`: `probeModel(subdir, filename)` finds a model file in every install layout.
- `src/core/FreeDVReporterClient.{h,cpp}`, `src/core/SpotSourceHost.{h,cpp}`, `src/core/FreeDVRadeReporterBridge.{h,cpp}`, `src/gui/SpotHubDialog.cpp:1864` (`buildFreeDvTab`).
- `src/core/roundtable/RoundtableWire.{h,cpp}`, `src/gui/roundtable/`, `roundtable/server/nereus_roundtable/`, `roundtable/server/static/roundtable.js`, `roundtable/conformance/v1/control/`.
- `ios/NereusApp/` (`Modes/ModePicker.swift`, `Band/FlagMenus.swift`, `Band/RadeReception.swift`, `Roundtable/`, `FreeDV/`) and `ios/NereusKit/`.

## File Structure

**Create**

| Path | Responsibility |
| --- | --- |
| `src/core/dsp/VoiceTxChain.{h,cpp}` | Mic gain, EQ and leveler on the voice, with their meters |
| `src/core/EncodedDrive.h` | The transmit level of each digital voice mode |
| `third_party/nora/`, `third_party/pace/`, `third_party/mondrian/` | The vocoders, models, licenses, provenance and CMake files |
| `src/core/voice/VoiceCodec.{h,cpp}` | One interface over the three libraries |
| `src/core/voice/DigitalVoiceChannel.{h,cpp}` | What `RadeChannel` and `NeuralVoiceChannel` share |
| `src/core/voice/NeuralVoiceChannel.{h,cpp}` | One slice's receiver and encoder for a new mode |
| `src/core/voice/VoiceEncodeWorker.{h,cpp}` | The encoder's thread |
| `src/core/voice/MondrianModelChoice.{h,cpp}` | Times the full model and keeps the answer |
| `src/core/SocketIoReporter.{h,cpp}` | The connection FreeDV and HamDV reporting share |
| `src/core/HamDvReporterClient.{h,cpp}`, `src/core/HamDvReporterBridge.{h,cpp}` | The HamDV map |
| `ios/NereusApp/HamDV/HamDVSourcePage.swift`, `HamDVReporterModel.swift`, `ios/NereusKit/Sources/NereusMirror/HamDVStation.swift` | The phone's HamDV page |
| `docs/attribution/NORA-PROVENANCE.md`, `PACE-PROVENANCE.md`, `MONDRIAN-PROVENANCE.md` | Attribution |

**Modify:** the files each task names.

---

## Task 1: The voice chain

**Requirements:** R-DV-08 (first half); spec 6.4.

**Files:**
- Create: `src/core/dsp/VoiceTxChain.h`, `src/core/dsp/VoiceTxChain.cpp`
- Modify: `third_party/wdsp/src/eq.h`, `third_party/wdsp/src/eq.c` (one added function), `docs/attribution/WDSP-PROVENANCE.md`, `CMakeLists.txt`
- Test: `tests/tst_voice_tx_chain.cpp`

**Interfaces:**
- Consumes: nothing.
- Produces, in `NereusSDR`:
  - `struct VoiceTxLevels { double micPeakDb, micAvgDb, eqPeakDb, eqAvgDb, levelerPeakDb, levelerAvgDb, levelerGainDb; };`
  - `class VoiceTxChain { public: VoiceTxChain(int blockFrames, int sampleRate); void setMicGain(double linear); void setEqRunning(bool); void setEqProfile(const std::vector<double>& f, const std::vector<double>& g, const std::vector<double>& q); void setEqNc(int transmitterNc); void setEqMp(bool); void setEqCtfmode(int); void setEqWintype(int); void setLevelerOn(bool); void setLevelerMaxGainDb(double); void setLevelerDecayMs(int); void process(float* mono, int frames) noexcept; void reset() noexcept; VoiceTxLevels levels() const noexcept; };`
  - In eq.h: `extern void NereusSetProfile_eqp (EQP a, int nfreqs, double* F, double* G, double* Q);`

**Acceptance:**
- Order is gain, EQ, leveler. A 1 kHz tone at -20 dBFS with gain 2.0, EQ and leveler off, comes out at -14.0 dBFS within 0.1 dB.
- `setMicGain(0.0)` gives exact zeros in the very next block, with EQ and leveler on: the EQ's tail is silenced too.
- With the same profile, the EQ's response equals the transmitter's own (a `TxChannel` with only EQ on) within 0.5 dB at 200, 500, 1000, 2000 and 3000 Hz, for a ten-band profile and for a parametric profile with Q.
- The leveler gives the same output, sample for sample, as today's code at `TxWorkerThread.cpp:907-945` for a stored 2 s speech block at max gain 6 dB and decay 300 ms, and at 15 dB and 100 ms.
- Changing the EQ profile while audio runs never lets a non-finite sample out and never blocks `process` for a rebuild. An invalid profile (sizes that differ, or fewer than 2 points) is ignored and logged.
- `levels()` reports the level after each stage, with the same meaning and time constants as WDSP's microphone, EQ and leveler meters.

**Verification:** ordinary feature, unit. `tst_voice_tx_chain`.

**Execution note (advisory):** opus. No prerequisite. Can run beside Task 4.

- [ ] **Step 1:** In eq.c, `NereusSetProfile_eqp` does what `SetTXAEQProfile` (:893-915) does after it has found its `EQP`, under the same lock, and `SetTXAEQProfile` calls it. Note the change in the file's modification history and in `WDSP-PROVENANCE.md`.
- [ ] **Step 2:** `VoiceTxChain` owns an `EQP` made with `create_eqp(run, blockFrames, nc, mp, buffer, buffer, ...)` at 48000 Hz. The transmitter runs its EQ at 96 kHz, so `nc` here is half of the value given to `setEqNc`, never under `blockFrames`. Profile changes go in place through `NereusSetProfile_eqp`. A change of length, phase, or window builds a new `EQP` on the caller's thread and hands it over with an atomic pointer; the old one is destroyed on the caller's thread.
- [ ] **Step 3:** Move the leveler's arithmetic over unchanged, with its comments and its target of 0.3548f.
- [ ] **Step 4:** The test above, then commit.

---

## Task 2: Settings act on the voice, and nothing on the encoded signal

**Requirements:** R-DV-08, R-DV-16; spec 6.4, DV13.

**Files:**
- Create: `src/core/EncodedDrive.h`
- Modify: `src/core/WdspTypes.h` (`isDigitalVoiceDspMode`), `src/core/TxChannel.{h,cpp}`, `src/core/TxWorkerThread.{h,cpp}`, `src/models/RadioModel.cpp` (the four connections at :25228-25270 go; the `txModemReady` handler applies the level), `src/models/AudioTools.cpp:691`, `src/core/MicProfileManager.cpp` (the RADE profile's comment only), `docs/manual/05-transmit.md`, `docs/manual/14-voice-profiles.md`, `docs/manual/15-rade-freedv.md`, `CHANGELOG.md`
- Test: `tests/tst_encoded_signal_untouched.cpp` (new), `tests/tst_tx_worker_remote_ring.cpp`, `tests/tst_rade_tx_pump.cpp`, `tests/tst_tx_channel_mic_mute.cpp`, `tests/tst_mic_profile_rade.cpp`

**Interfaces:**
- Consumes: `VoiceTxChain` and `VoiceTxLevels` (Task 1).
- Produces:
  - `constexpr bool isDigitalVoiceDspMode(DSPMode mode)`: for now equal to `isRadeDspMode(mode)`.
  - `VoiceTxChain* TxChannel::voiceChain() noexcept;` never null.
  - `bool TxChannel::carriesEncodedSignal() const noexcept;` true while its mode is a digital voice mode.
  - `constexpr float encodedDrive(DSPMode mode);` in `EncodedDrive.h`.
  - Removed: `TxWorkerThread::setRadeMicGainDb`, `setRadeLeveler` and their members.

**Acceptance:**
- **The signal is untouched.** Feed one fixed encoded signal through the transmitter in `RADE_U` twice: once with mic gain 0 dB and every processor off; once with mic gain +10 dB, EQ on at +12 dB, leveler on at 15 dB, compressor, CESSB, CFC, CFC post-EQ, phase rotator, AM squelch and noise gate on, and ALC max gain 10 dB. The I/Q is the same within -80 dB, once both have settled. The same in `RADE_L`, `RADE2_U` and `RADE2_L`.
- **The voice is shaped once.** The same speech at mic gain 0 and +6 dB, leveler off, reaches the encoder 6.0 dB apart (within 0.2 dB). EQ on changes what reaches the encoder and not the level of the encoded signal.
- **Mute works.** Within 50 ms of muting, once the high-pass and the rate converter have emptied, the encoder gets exact zeros in RADE, from the local, the radio's and a remote microphone. Today the mute works only through the transmitter stage this task holds off, so this case comes first and stays in every commit.
- **A recording on the air** in RADE reaches the encoder at gain 1.0 with whatever its own switches hold off, muted or not.
- **Leaving puts everything back.** After RADE to USB, the transmitter runs exactly the operator's settings: the same I/Q for speech as a channel that was never in RADE. A setting changed while in RADE is the one in force. The same after `captureState()`/`applyState()`.
- **Voice modes are unchanged:** in USB the I/Q for a fixed speech block is identical before and after this task.
- **Level.** With one minute of speech, the encoded signal's envelope at the ALC peaks at 0.95 of its limit (from 0.93 to 0.97), end of over included, and the ALC's gain meter stays at 0.0 dB.
- **Meters.** In RADE, MIC, EQ, Leveler and Leveler gain show the voice, so mic gain moves the MIC meter. ALC and power show the transmitted signal. CFC and compressor read as they do when switched off.
- TUNE and two-tone in RADE give the same I/Q as before.

**Verification:** consequential state (what the radio transmits): the mute and untouched-signal tests are written first and fail for the right reason. Unit, with the real WDSP. The named tests, plus `tst_tx_channel_eq_setters`, `tst_tx_channel_leveler_alc_setters`, `tst_tx_channel_cfc_cpdr_cessb_setters`, `tst_tx_channel_rebuild`, `tst_tx_channel_rade_mode_mapping`, `tst_tx_leveler_remote_mic`, `tst_rade_end_of_over_tail`. Hardware: Task 3, pending.

**Execution note (advisory):** opus. Touches what the radio transmits: flagged for an early look. After Task 1. Alone.

- [ ] **Step 1:** Write the mute and untouched-signal tests.
- [ ] **Step 2:** Each `TxChannel` setter keeps the operator's value and does two things with it: gives it to the voice chain (gain, EQ, leveler), and gives WDSP either that value or, while `carriesEncodedSignal()`, the held one: every processor off, panel gain 1.0, ALC max gain 0 dB, ALC itself on. `setTxMode` applies the whole set when that changes. Because everything goes through these setters, mute, recordings on the air, profiles and channel rebuilds need no code of their own.
- [ ] **Step 3:** The worker's RADE branch calls `m_txChannel->voiceChain()->process(...)` in place of its own gain and leveler, before `m_radeHpf`, and `reset()` where it resets its filters at the start of an over.
- [ ] **Step 4:** Meter reads (`txMeter`, `getTxMicMeter` and the direct read in `AudioTools.cpp:691`) take the voice chain's levels for microphone, EQ and leveler while `carriesEncodedSignal()`.
- [ ] **Step 5:** `encodedDrive` for RADE V1 and V2: 0.95 divided by the envelope peak measured in the level test, written as named constants with the measurement in a comment.
- [ ] **Step 6:** Manual and release note: in RADE, mic gain, EQ and leveler now shape your voice, and the transmitted signal is left alone. Check drive after updating. Run the tests, commit.

---

## Task 3: RADE before and after, into a dummy load

**Requirements:** R-DV-16, H4.

**Files:**
- Create: `docs/architecture/2026-12-30-digital-voice-modes/h4-rade-before-after.md`

**Interfaces:** Consumes Task 2. Produces JJ's yes or a finding.

**Acceptance:**
- The same recorded sentence, sent in RADE V1 and in RADE V2 by the kept `main` build and by this branch, at the same drive, with EQ and leveler on, into a dummy load and received on a second receiver: the received signal is at least as strong, the voice at least as good to JJ's ear, and the ALC stays still on the new build.
- Mute, pressed in the middle of a RADE over, silences the received voice.
- Then one RADE V2 over each way on the air, with a station JJ chooses: both copy.

**Verification:** hardware, by JJ. Pending until he has done it. Later tasks do not wait for it; the merge does.

**Execution note (advisory):** the controller with JJ, not a subagent. After Task 2.

- [ ] **Step 1:** Agree a time and the radio. **Step 2:** The overs above. **Step 3:** Record levels and JJ's words, commit.

---

## Task 4: The three vocoders in the tree and in every package

**Requirements:** R-DV-02, R-DV-15; spec 6.1.

**Files:**
- Create: `third_party/nora/`, `third_party/pace/`, `third_party/mondrian/` (sources, `models/`, `LICENSE`, `PROVENANCE.md`, `CMakeLists.txt`), the three files in `docs/attribution/`
- Modify: `CMakeLists.txt` (`add_subdirectory` near :3524, linking near :3341, the model copies at :2998 and :4314), `src/core/ModelPaths.{h,cpp}`, `.github/workflows/release.yml` (:292, :1259, :1268, :1481, :1960 for models; :299, :1248, :1952 for licenses), `scripts/pi4/install-core-pi4.sh`, `scripts/pi4/upgrade-core-pi4.sh`, `scripts/pi4/test_pi4_retention.py`, `scripts/radxa/install-core-selector.sh`, `scripts/radxa/deploy-stage-to-rock.sh`, `packaging/station-image/verify-package.sh`, `packaging/third-party-licenses/README.md`, `docs/attribution/COMPLIANCE-INVENTORY.md`, `README.md`, the About credits
- Test: `tests/tst_voice_models.cpp`, `tests/tst_voice_vocoder_selftests.cpp`, `tests/tst_voice_two_receivers.cpp`, `tests/voice/two_receivers.cpp`

**Interfaces:**
- Consumes: nothing.
- Produces: static CMake targets `nora_static`, `pace_static`, `mondrian_static`; `QString ModelPaths::nora2Bin()`, `paceBin()`, `mondrianBin()`, `mondrianLiteBin()`, each empty when the file is missing.

**Acceptance:**
- Files taken: nora `v2/c/{nora2.c,nora2.h,rx.inc,notch.inc,tables.h}`; pace `c/{pace.c,pace.h,net.c,net.h,tables.h,base.inc,front.inc,search.inc,rx.inc,call.inc,pause.inc}`; mondrian `c/{mondrian.c,mondrian.h,rx.inc}`. Each author's `test_*.c` and `testdata` go under `tests/data/voice/`, with PACE's `example/speech.wav`.
- The four model files match the SHA-256 values in spec 6.1 in the source tree, and `tst_voice_models` checks the copies the running app finds.
- NORA V2 and both MONDRIAN models pass the author's `check`. PACE encodes `speech.wav` with callsign W1AW, decodes it and reports W1AW.
- Two receivers on two threads, fed two overs with callsigns W1AW and K1JT, each report only their own: two of MONDRIAN, two of NORA V2, two of PACE V1, and one of each together. The test's body is a plain C++ file without Qt, `tests/voice/two_receivers.cpp`, so the same file is also built by hand once with `g++ -O1 -g -fsanitize=thread` against the three libraries in this PC's Ubuntu, and reports no data race. CI has no such job and this plan adds none.
- `/O2 /fp:fast` (MSVC) or `-O3 -ffast-math` (others) appear on these three targets only, in Debug as well.
- Each package lists the four models and the MIT license: AppImage, .deb, macOS app and its nested Station copy, DMG check, Windows installer, Pi and Rock scripts. `python3 scripts/check-third-party-licenses.py` passes.
- On Windows a model opens from a folder with a non-ASCII name. The libraries use `fopen`, so the path given to them is the short path when the plain one cannot be written in the system code page.
- Credits read "NORA by Pieter Ibelings (N4IP)", and the same for PACE and MONDRIAN.

**Verification:** packaging is functional wiring, so integration evidence is needed: an install tree of the component `nereusd` and of the default component on this PC, and the package jobs in GitHub's release-candidate run before release. The two builds checked by hand, Intel macOS and Linux ARM64, are in Task 21.

**Execution note (advisory):** opus. No prerequisite. Can run beside Tasks 1 and 2, with its `CMakeLists.txt` lines in separate blocks.

- [ ] **Step 1:** Bring the files over unchanged. **Step 2:** The one change to MONDRIAN: `rx.inc:172` `static int8_t back[...]` becomes an ordinary local; record it in `PROVENANCE.md`. Draft the note to the author in the crew workspace for JJ; post nothing.
- [ ] **Step 3:** Build, lookup, packaging, licenses, credits. **Step 4:** The tests, commit.

---

## Task 5: The modes exist

**Requirements:** R-DV-01; spec 4, 7.4 (CAT, TCI, Hermes Lite 2), 10.

**Files:**
- Modify: `src/core/WdspTypes.h`, `src/models/SliceModel.cpp` (:504, :1173, :3542, :3678, :3748, :3774, :4337), `src/core/RxChannel.{h,cpp}` (:465, :692, :713, :742), `src/core/TxChannel.cpp:2317`, `src/core/P1RadioConnection.cpp:6141`, `src/core/safety/BandPlanGuard.cpp` (:729, :862, :903), `StarvationPolicy.cpp:48`, `ReceiveLayoutStore.cpp:130`, `src/core/session/StationCatalog.cpp` (:123, :146), `MirrorEnumDomain.cpp:108`, `FilterPresetStore.cpp:228`, `NewSliceDefaults.cpp:42`, `SpotRanking.cpp:50`, `RxPluginController.cpp` (:629, :656), `src/models/RadioModel.cpp` (:28772 and the RADE audio owner at :22279, :32861, :32954)
- Test: `tests/tst_dspmode_digital_voice.cpp` (new), `tst_dspmode_rade`, `tst_station_catalog` with its fixtures `tests/data/link/v1/sessions/catalog-anan-g2.json` and `catalog-hermes-lite-2.json`, `tst_band_plan_guard_mode_allow_list`, `tst_mirror_schema`, `tst_tx_channel_rade_mode_mapping`

**Interfaces:**
- Consumes: `isDigitalVoiceDspMode` (Task 2).
- Produces: `DSPMode::NORA2 = 16`, `PACE = 17`, `MONDRIAN = 18`; `constexpr bool isNeuralVoiceDspMode(DSPMode)`; `isDigitalVoiceDspMode` now RADE or neural; `constexpr std::pair<int, int> digitalVoiceAudioPassband(DSPMode)`; `QString digitalVoiceDisplayName(DSPMode)` giving `NORA V2`, `PACE V1`, `MONDRIAN`, `RADE V1`, `RADE V2`; `QString digitalVoiceWireName(DSPMode)` giving `NORAV2`, `PACEV1`, `MONDRIAN1`, `RADEV1`, `RADEV2`.

**Acceptance:**
- `SliceModel::modeName` gives `NORA2`, `PACE`, `MONDRIAN`, and `modeFromName` gives the same modes back. Settings, band memories, layouts and new-slice defaults written with each mode restore it. Numbers 0 to 15 and their names are unchanged.
- Each has one filter preset: `1.2K` 900 to 2100 Hz, `1K` 1000 to 2000 Hz, `2.7K` 150 to 2850 Hz. A slice entering the mode takes it.
- The transmit filter, band edges and transmit rules are those of RADE on upper sideband.
- WDSP runs as USB for receive and transmit in all three: a raw 16, 17 or 18 never reaches `SetRXAMode` or `SetTXAMode`.
- NR, SNB and ANF are held off on that slice and restored on leaving; NB and NB2 stay as set.
- The transmit check allows them where it allows RADE on upper sideband, at the band edge too. The Hermes Lite 2 I/O board gets DIGU.
- CAT and TCI report these modes as they report RADE today, shown by one test for each that compares the two.
- Every place that tests for RADE was read. Those that mean "digital voice" use the wider test; FreeDV reporting, RADE version, RADE Auto and the receive policy stay RADE only.
- The catalog lists 19 modes on the desktop with sideband `upper` for the three.

**Verification:** ordinary feature, unit.

**Execution note (advisory):** opus. After Task 2.

- [ ] **Step 1:** Types, names and passbands. **Step 2:** The places above, one by one, noting in the report each RADE test left as it was. **Step 3:** Fixtures regenerated by the test's own tool, tests, commit.

---

## Task 6: One channel type for the three vocoders

**Requirements:** R-DV-04, R-DV-05, R-DV-06, R-DV-07; spec 6.2, 6.3.

**Files:**
- Create: `src/core/voice/VoiceCodec.{h,cpp}`, `src/core/voice/DigitalVoiceChannel.{h,cpp}`, `src/core/voice/NeuralVoiceChannel.{h,cpp}`
- Modify: `src/core/RadeChannel.{h,cpp}` (takes the base class; no change to how it decodes or encodes), `src/core/RadeRxWorker.h` (a late limit per bridge)
- Test: `tests/tst_neural_voice_channel.cpp`, `tst_rade_channel`, `tst_rade_rx_multislice_routing`

**Interfaces:**
- Consumes: Task 4's targets and `ModelPaths`; Task 5's types.
- Produces:
  - `struct VoiceStatus { bool sync; float snrDb; float offsetHz; QString callsign; QString grid; };`
  - `class VoiceCodec { public: static std::unique_ptr<VoiceCodec> open(DSPMode mode, const QString& modelPath); virtual ~VoiceCodec(); virtual bool setTxId(const QString& callsign, const QString& grid) = 0; virtual void resetTx() = 0; virtual void encode(const float* speech16k, int n, std::vector<float>& modem8k) = 0; virtual void encodeEnd(std::vector<float>& modem8k) = 0; virtual void resetRx() = 0; virtual void decode(const float* modem8k, int n, std::vector<float>& speech16k) = 0; virtual VoiceStatus status() const = 0; };`
  - `class DigitalVoiceChannel : public QObject` with the six signals of `RadeChannel`, and `virtual DSPMode dspMode() const = 0`, `bool isActive() const`, `startRxWorker()`, `stopRxWorker()`, `rxBridge()`, `setRxGated(bool)`, `setTxSelected(bool)`, `setChannelId(int)`, virtual `txEncode(const QByteArray&)`, `resetTx()`, `resetRx()`, `dropTxAudio()`, `queueEndOfOver(const QString& callsign, std::function<void()> onSent)`.
  - `class NeuralVoiceChannel : public DigitalVoiceChannel` with `NeuralVoiceChannel(DSPMode mode, QObject* parent = nullptr)`, `void openAsync(const QString& modelPath)`, signals `opened()` and `openFailed()`.

**Acceptance:**
- An over made by each library with callsign W1AW and grid FN31, fed as 24 kHz stereo blocks of the size `RxDspWorker` sends, gives speech at 24 kHz stereo and one `rxTextDecoded("W1AW", "FN31")`, with sync, signal and offset changes. NORA V2 and PACE V1 give the callsign even when it arrives only in the last piece.
- `openAsync` returns at once. Openings are one at a time. Closing a channel that is still opening is safe, and nothing arrives from it afterwards.
- Speech at the start: if more than 500 ms (8000 samples) comes from one `decode`, only its last 300 ms (4800 samples) are played (HamDV's numbers).
- After 1.0 s without sync, MONDRIAN's receiver is reset once if it holds a callsign. Two overs, W1AW then K1JT with 1.5 s of noise between, never show W1AW during the second. With a gap under one second the callsign may be the old one for only as long as the library still reports sync.
- `resetRx()` leaves the next over decoding from a clean start.
- A decoder that needs 100 ms for each 120 ms step plays with no gap: its limit for late audio is 240 ms, where RADE keeps its own 140 ms.
- Two channels of each mode, and one of each together, decode different overs at once, each with its own callsign.
- `RadeChannel`'s tests pass unchanged.

**Verification:** ordinary feature plus a behavior-preserving refactor: run RADE's tests before and after. Unit.

**Execution note (advisory):** opus. After Tasks 4 and 5.

- [ ] **Step 1:** Baseline of RADE's tests. **Step 2:** Move the shared part into the base. **Step 3:** The codec wrappers and the channel. **Step 4:** Tests, commit.

---

## Task 7: Which MONDRIAN model

**Requirements:** R-DV-17; spec 4.1, DV12.

**Files:**
- Create: `src/core/voice/MondrianModelChoice.{h,cpp}`, `src/core/voice/MondrianTimingClip.h` (3 s of encoded audio)
- Modify: `src/core/settings/SettingsScope.cpp`
- Test: `tests/tst_mondrian_model_choice.cpp`

**Interfaces:**
- Consumes: `VoiceCodec`, `ModelPaths` (Tasks 4, 6).
- Produces: `class MondrianModelChoice : public QObject { public: enum class Model { Full, Lite }; void request(std::function<void(Model)> ready); std::optional<Model> known() const; static Model decide(double shareOfCore); };`

**Acceptance:**
- `decide(0.50)` is `Full`; `decide(0.501)` is `Lite`.
- The time is the thread's own processor time for the full receiver on the clip after one warm-up pass, so another program's load does not count. It runs in the background, at low priority, once. Two requests while it runs get one measurement.
- The answer is saved on the Core as `MondrianModel` with the app version it was made with (`MondrianModelVersion`), and measured again after an update.
- If the full file is missing the answer is `Lite`; if the small one is missing it is `Full`; if both are missing the mode cannot start (Task 8).

**Verification:** ordinary feature, unit, with an injected clock. The real timing on this PC gives `Full`; Pi 5 is part of Task 21.

**Execution note (advisory):** opus. After Task 6.

- [ ] **Step 1:** Measurement and rule. **Step 2:** Saving. **Step 3:** Test, commit.

---

## Task 8: Receive on a slice

**Requirements:** R-DV-03, R-DV-04, R-DV-06, R-DV-10 (receive), R-DV-14 (FreeDV and PSK Reporter), R-DV-16; spec 6.2, 6.3, 6.5.

**Files:**
- Modify: `src/core/WdspEngine.{h,cpp}`, `src/models/SliceModel.{h,cpp}`, `src/models/RadioModel.{h,cpp}`, `src/models/RxDspWorker.cpp:891`, `src/core/FreeDVRadeReporterBridge.cpp`
- Test: `tests/tst_neural_voice_slice.cpp` (new), `tst_slice_model_rade_swap`, `tst_rade_channel_model_wiring`, `tst_wdsp_engine_rade_lifecycle`, `tst_freedv_rade_reporter_bridge`, `tst_freedv_reporter_station`

**Interfaces:**
- Consumes: `NeuralVoiceChannel`, `MondrianModelChoice`.
- Produces: `DigitalVoiceChannel* WdspEngine::createVoiceChannel(int sliceId, DSPMode mode)`, `voiceChannel(int) const`, `destroyVoiceChannel(int)`, with `radeChannel(int)` still giving a RADE channel or null; slice property `lastDigitalVoiceGrid` (QString, read only, signal `lastDigitalVoiceGridChanged`); `bool RadioModel::voiceModeReady(int sliceId) const`.

**Acceptance:**
- Choosing each mode shows it on the slice at once, opens the model in the background, and then decodes: `radeSynced`, `snrDb`, `radeFreqOffsetHz`, `lastRadeRxCallsign` and `lastDigitalVoiceGrid` follow a recorded over fed at the receiver's I/Q, and speech reaches the mixer. The raw sideband is not heard.
- All three places that make a channel handle the three modes: a mode change, a restored layout and the radio starting with a saved mode. Going from one digital voice mode to another replaces the channel.
- The receiver starts over after a frequency change and after the station's own transmission. RADE behaves as before.
- A missing or damaged model file leaves the slice in the mode with this reason in `radeReason`: "NORA V2 could not start. Its model file is missing or damaged." (or `PACE V1`, `MONDRIAN`).
- A callsign heard in these modes never reaches FreeDV Reporter or PSK Reporter. With slice A in NORA V2 and FreeDV Reporter connected, FreeDV gets no frequency, mode or transmit report from slice A. With slice A in NORA V2 and slice B in RADE, FreeDV gets slice B's.
- The callsign and grid are cleared on leaving the mode and when another station's over starts.

**Verification:** ordinary feature with one consequential part, the reports: the two stand-in server cases are written first. Unit and integration.

**Execution note (advisory):** opus. After Tasks 6 and 7. Alone, because of `RadioModel.cpp`.

- [ ] **Step 1:** The FreeDV and PSK Reporter tests. **Step 2:** Engine and slice. **Step 3:** Wiring in the three places, reasons, starting over. **Step 4:** Tests, commit.

---

## Task 9: Transmit

**Requirements:** R-DV-05, R-DV-08 (new modes), R-DV-09, R-DV-10 (transmit); spec 6.4, DV14.

**Files:**
- Create: `src/core/voice/VoiceEncodeWorker.{h,cpp}`
- Modify: `src/core/voice/NeuralVoiceChannel.{h,cpp}`, `src/core/EncodedDrive.h`, `src/core/MoxController.{h,cpp}`, `src/core/safety/TxRefusal.{h,cpp}`, `src/models/RadioModel.cpp` (`wireTxWorkerRade`, the end-of-over functions at :11030-11215, `installBandPlanMoxCheck`), `docs/manual/05-transmit.md`
- Test: `tests/tst_neural_voice_transmit.cpp` (new), `tst_rade_end_of_over_tail`, `tst_encoded_signal_untouched`

**Interfaces:**
- Consumes: Tasks 2, 6, 8.
- Produces: slice property `digitalVoiceNotice` (QString, read only); `void MoxController::setEndOfOverTailLimitMs(int ms)`; `constexpr int endOfOverLimitMs(DSPMode mode)` in `EncodedDrive.h`, 2000 for `PACE` and 1000 for every other mode; `TxRefusal TxRefusals::voiceModeStarting(const QString& modeName)`.

**Acceptance:**
- An over in each mode, from microphone blocks through the encoder and the transmitter, decodes with that library to the speech, the callsign and the grid from Spot Hub's Settings, HamDV reporting on or off. With no callsign saved, none is sent.
- `W4/KG4VCF` in every mode, and `KG4VCF/P` in NORA V2 and MONDRIAN, are sent without a callsign, and the slice's `digitalVoiceNotice` says "NORA V2 cannot send your callsign." (or `PACE V1`, `MONDRIAN`). It is empty at all other times. `KG4VCF/P` is sent in PACE V1.
- The Core has one encoder, for the transmit slice, and it follows that slice. If no microphone audio arrives while keyed, the Core holds and then stops as it does in RADE.
- Encoding runs only on the encoder's thread, asserted by thread. With each step slowed to 100 ms, the transmitted audio has no gap after its start.
- **End of over:** after release, the last word, the callsign and the end marker all leave before the radio unkeys, and it unkeys as soon as they have, not at the limit. Over 20 overs of different lengths the longest is under 2000 ms in PACE V1 and under 1000 ms in the others. RADE's limit is still 1000 ms.
- If the end never arrives, the radio unkeys at the limit. A stop, a band edge, a mode change or a lost Core during the end unkeys at once, as in RADE.
- PTT before the encoder is ready is refused with "NORA V2 is still starting." (or the mode's name). With the model missing, it is refused with the reason of Task 8. Neither is queued, and neither keys. This holds for the desktop, the phone, the radio's own PTT, CAT and TCI.
- Released and pressed again during the end: the old end plays out and the new over follows, as in RADE.
- `encodedDrive` for the three modes meets Task 2's level case: envelope peaks at 0.93 to 0.97 of the ALC limit over a minute of speech, start and end included. The libraries' own peaks are about 1.6 (NORA V2), 1.45 (MONDRIAN) and 0.75 (PACE V1). Task 2's untouched-signal case passes for all three.

**Verification:** consequential state: refusal and limit tests first. Unit and integration. Hardware H2 and H3 pending until Task 21.

**Execution note (advisory):** opus. Touches keying: flagged for an early look. After Task 8.

- [ ] **Step 1:** Refusal and limit tests. **Step 2:** The encoder thread, using `pace_tx_end`, `nora2_tx_end` and `mondrian_tx_end` whole. **Step 3:** The limit by mode, set when an over begins. **Step 4:** Levels, manual, tests, commit.

---

## Task 10: Between the Core and its apps

**Requirements:** R-DV-10 (older Core), R-DV-17 (naming the model); spec 7.3, 10.

**Files:**
- Modify: `src/core/session/MirrorPolicy.cpp` (:558, :1542), `src/core/session/StationServer.cpp` (:1965, :9749, :16719), `src/core/session/StationClient.cpp` (:1183, :5013, :5205, :5290, :6212), `tests/LinkSurface.cpp`, `docs/architecture/2026-09-23-station-link-v1.md`
- Test: `tst_rade_reason_link`, `tst_rade_v2_link_gate`, `tests/tst_digital_voice_link.cpp` (new)

**Interfaces:**
- Consumes: `lastDigitalVoiceGrid` (Task 8), `digitalVoiceNotice` (Task 9), `MondrianModelChoice` (Task 7).
- Produces: `radeStatus` 4, which carries `lastDigitalVoiceGrid`, `digitalVoiceNotice` and `mondrianLite` (bool slice property); `bool StationClient::coreOffersMode(DSPMode mode) const`, false when the Core's catalog does not list the mode; `QString digitalVoiceNeedsCoreUpdate(DSPMode)` giving "Update the Core to use NORA V2.".

**Acceptance:**
- A window that declares `radeStatus` 4 gets the grid, the notice and the model name from a Core on this branch. One that declares 3 gets none of them, and its session is the same as today's, message for message.
- Against a Core whose catalog stops at 15, `coreOffersMode` is false for the three modes, and asking for one sends nothing.
- A receive choice (`radeReceivePolicy`) other than 0 is refused for the three modes. Choosing a mode while locked or transmitting is refused as for RADE.
- An older desktop that does not know a mode number keeps its session (spec 7.3).

**Verification:** ordinary feature, integration over the test link. `python3 scripts/render-link-tables.py --check`.

**Execution note (advisory):** opus. After Task 9.

- [ ] **Step 1:** Property, version and gate. **Step 2:** The catalog's mode list on the client. **Step 3:** Document, tests, commit.

---

## Task 11: The desktop screens

**Requirements:** R-DV-11, R-DV-10 (words); spec 7.1.

**Files:**
- Modify: `src/gui/MainWindow.{h,cpp}` (`m_modeActions` :2528, :4705, :15872, :17151-17320, :21301, the reason text :2240), `MainWindowHotKeyTargets.cpp:406`, `src/gui/RadeModeHints.h`, `src/gui/widgets/VfoWidget.cpp` (:1563-1698, :1879-1896, :2699, :2790, :3340, :3731-3769, :3909, :5798), `src/gui/applets/RxApplet.cpp` (:414, :964, :2803), `src/gui/applets/RadeApplet.{h,cpp}`, `TxApplet.cpp:1733`, `NewSliceDefaultsPage.cpp:92`, `ContainerSourceAdapter.cpp` (:83, :120), `ContainerContentRegistry.cpp` (titles only), `RxDashboard.cpp:414`, `tests/visual/PreviewScenes.cpp`, `docs/manual/02-desktop-window.md`, `docs/manual/03-receive.md`, `docs/manual/15-rade-freedv.md`
- Test: `tst_mode_menu_rade`, `tst_rade_applet`, `tst_vfo_widget_snr`, `tst_hot_key_window_actions`, `tst_waveform_containers`

**Interfaces:** Consumes Tasks 5, 8, 9, 10. Produces the screens only.

**Acceptance:**
- `NORA V2 (USB)`, `PACE V1 (USB)`, `MONDRIAN (USB)` follow `RADE V2 (USB)` in the Mode menu, the flag's list and the RX panel's list, with the tips of spec 7.1, and each sets the mode. New slice defaults and hot keys offer them. "RADE sideband" is disabled in these modes.
- The flag's tab shows `NORA2`, `PACE`, `MONDRIAN`. The row under the meter shows the callsign, or the mode's name before one is known, then sync, signal and offset.
- The panel is titled **Digital Voice**. Its internal names `RADE`, `Rade`, `applet:RADE` and the key `AppletRadeVisible` stay, so a layout saved by the present release opens with the panel in the same place. Receive and Sideband are disabled in the three modes with the tip of spec 7.1. Transmit has the three new entries. Last RX shows the callsign and grid. Analog goes to USB on the same frequency, and Reset vocoder works as it does for RADE. `digitalVoiceNotice` and the reason a mode did not start show where RADE shows its own reason. The small model shows "MONDRIAN Lite" with its tip.
- In any other mode the panel says "Choose a RADE, NORA V2, PACE V1 or MONDRIAN mode to use this panel."
- Against an older Core the three entries are there, disabled, with "Update the Core to use NORA V2.".
- The TX panel's tooltip for the three modes and for RADE does not say that the mode cannot transmit.
- Both waveform meters draw in the three modes.

**Verification:** UI (`ui-verification`). Functional: the tests above. Screens: scenes `modes`, `rade` and new `digital-voice-*` scenes for each mode, idle, receiving and transmitting, and the older Core, with `cmake --build build --target nereus_visual_preview` and `python3 tests/visual/capture.py --out <dir> --scenes 'digital-voice-*'`. The captures are opened, read and compared with the mockup.

**Execution note (advisory):** opus. After Tasks 9 and 10.

- [ ] **Step 1:** One list of modes and tips that all pickers read. **Step 2:** Flag, panel, meters. **Step 3:** Scenes, manual with pictures, tests, commit.

---

## Task 12: The logbook

**Requirements:** spec 7.4, call 7.

**Files:**
- Modify: `src/models/logbook/ContactInProgress.cpp` (:67-93, :306), `docs/manual/22-logbook.md`
- Test: `tst_contact_in_progress`

**Interfaces:** Consumes Task 5. Produces nothing new.

**Acceptance:**
- In the three modes a contact is `DIGITALVOICE` with no submode, and an empty comment becomes "NORA V2", "PACE V1" or "MONDRIAN 1". RADE is still `DIGITALVOICE` / `FREEDV` with no comment.
- A comment the operator typed is never changed. One that was filled in follows a mode change until he edits it, and is cleared on going to another kind of mode.

**Verification:** ordinary feature, unit.

**Execution note (advisory):** opus. After Task 5. Can run beside Tasks 6 to 11.

- [ ] **Step 1:** Mode and comment. **Step 2:** Test, manual, commit.

---

## Task 13: The phone's modes

**Requirements:** R-DV-11 (phone); spec 7.2, 7.3.

**Files:**
- Modify: `ios/NereusApp/Modes/ModePicker.swift`, `ios/NereusApp/Band/RadeReception.swift`, `ios/NereusApp/Band/FlagMenus.swift` (only if the shared picker needs it), `ios/NereusKit/Sources/NereusLink/LinkFeatures.swift` (`radeStatus` 4), `ios/NereusKit/Sources/NereusModels/StationCatalog.swift`, `docs/manual/07-iphone-operate.md`
- Test: `RadeFlagTests`, `ModesTabBindingTests`, `ModesShotTests`, the `StationCatalog` tests in `NereusModelsTests`

**Interfaces:** Consumes Tasks 5 and 10 over the link. Produces: `VoiceModeNames.display(modeId:)` in `NereusModels`, giving the names of spec 4.

**Acceptance:**
- With this branch's Core, the Modes page and the flag's Mode panel both show `NORA2*`, `PACE*`, `MONDRIAN*` after `RADE2-L*`, the note "* RADE2, NORA2, PACE and MONDRIAN are experimental.", and the one filter choice. Every button sets its mode.
- With an older Core the three are there, disabled, with "Update the Core to use NORA V2.".
- The flag's row shows the callsign or the mode's name, sync, signal and offset in these modes.
- `MONDRIAN*` fits its button at the smallest supported phone width and at the largest text size the page allows.
- VoiceOver says "NORA V2, experimental" and the same for the others.

**Verification:** UI. Suites above, and pictures of both pages on an iPhone and an iPad, read against the mockup. `python3 scripts/verify-ios-provenance.py`, `python3 scripts/verify-ios-workspace-colours.py`.

**Execution note (advisory):** opus. After Task 10. Needs JJ's yes for the Mac.

- [ ] **Step 1:** Names, picker, note. **Step 2:** Flag row. **Step 3:** Tests, pictures, manual, commit.

---

## Task 14: The exact mode in Roundtable, server and Core

**Requirements:** R-DV-12; spec 8.1.

**Files:**
- Modify: `src/core/roundtable/RoundtableWire.{h,cpp}` (:785, about :826, :853, :869), `src/core/roundtable/RoundtableClient.cpp` (:101, about :1053), `src/models/RadioModel.cpp` (:7197, about :7285), `src/models/RoundtableModel.cpp`, `src/gui/MainWindow.cpp:9019`, `src/gui/applets/RoundtableApplet.cpp:95`, `roundtable/server/nereus_roundtable/protocol.py`, `rooms.py` (`apply_presence`, `_settle`, `member_object`, `station_objects`), `turns.py` (:168, :403), `roundtable/conformance/v1/control/`, `docs/architecture/2026-10-23-roundtable-v1.md`
- Test: `tst_roundtable_wire`, `tst_roundtable_client`, `tst_roundtable_model`, `tst_station_roundtable_link`, `roundtable/tests/`

**Interfaces:**
- Consumes: `digitalVoiceWireName` (Task 5).
- Produces: `QString RoundtableSliceState::voice`; the key `voice` in a member, a station and the talker of the records the Core gives its apps.

**Acceptance:**
- A slice in each mode is sent as `FDVU` with `NORAV2`, `PACEV1` or `MONDRIAN1`; RADE with `RADEV1` or `RADEV2` on its own sideband; RADE Auto with the mode it would transmit; any other mode with no `voice`.
- The server and both decoders accept 1 to 12 characters from `A-Z0-9`. Anything else (`""`, `"norav2"`, 13 characters, a number, null) counts as not sent. The presence or the row is still accepted in every one of those cases.
- A change of `voice` alone reaches everyone in the room as a `delta`.
- A new app with the old server, and the old app with the new server, work with only the name missing, shown with the conformance fixtures of both.
- The three modes and RADE on one frequency and sideband are in one group.

**Verification:** ordinary feature on a public protocol: fixtures first. `python3 -m pytest roundtable/tests -q -p no:cacheprovider` and the tests above. The live server is not touched; it is updated only on JJ's word.

**Execution note (advisory):** opus. After Task 5. Can run beside Tasks 6 to 13.

- [ ] **Step 1:** Fixtures and the document. **Step 2:** Server. **Step 3:** Core. **Step 4:** Tests, commit.

---

## Task 15: Roundtable on the desktop and the website

**Requirements:** R-DV-12, R-DV-13; spec 8.2, 8.3.

**Files:**
- Modify: `src/gui/roundtable/RoundtableTagLayout.{h,cpp}`, `RoundtableFrequencyPeek.cpp` (:400, about :1124), `RoundtablePanel.{h,cpp}`, `RoundtableWindow.cpp:104`, `RoundtableChatWindow.cpp:62`, `src/gui/applets/RoundtableApplet.cpp` (:306, :334), `src/gui/MainWindow.cpp` (:9063, :9219, :9344, :9470), `src/gui/widgets/VfoWidget.cpp:1648`, `roundtable/server/static/roundtable.js`, `tests/visual/PreviewScenes.cpp`, `docs/manual/09-tools.md`
- Create: `src/models/roundtable/VoiceSwitch.{h,cpp}` (the button's rule, no GUI)
- Test: `tests/tst_roundtable_voice_switch.cpp` (new), `tst_roundtable_tag_layout`, `tst_roundtable_frequency_peek`, `tst_roundtable_flag_line`, `tst_roundtable_desktop_flow`, `roundtable/tests/test_pages.py`

**Interfaces:**
- Consumes: `voice` (Task 14), `coreOffersMode` (Task 10).
- Produces: `struct VoiceSwitch { bool shown; bool enabled; QString text; QString tip; DSPMode target; qint64 hz; };` and `VoiceSwitch voiceSwitchFor(const VoiceSwitchInput&)`; `QString voiceDisplayName(const QString& wireName)`, which gives "FreeDV" for an empty or unknown name.

**Acceptance:**
- Card, line and flag row show the talker's mode after the callsign. "On frequency" lists the others by mode in the order NORA V2, PACE V1, MONDRIAN, RADE V2, RADE V1, FreeDV, with empty ones left out. The website shows the same names, and "Digital voice" for the group.
- The button, for each case of spec 8.3: talker NORA V2 and slice A in USB shows "Switch slice A to NORA V2"; talker NORA V2 and the slice in NORA V2 keeps "Tune slice A here"; talker RADE V1 and the slice in RADE Auto keeps it; mode unknown keeps it; this station talking keeps it. Transmitting or locked: disabled, with the reason as its tip. An older Core: disabled with "Update the Core to use NORA V2.".
- Pressing it sets the mode, and tunes if the slice is on another frequency. The MOX state never changes, asserted.
- Only the mode changing redraws the card.

**Verification:** UI. The rule is a unit test over all cases. Captures of the card, line and flag row for a talker in each mode, read against the mockup, and of the website for JJ before it merges.

**Execution note (advisory):** opus. After Tasks 11 and 14.

- [ ] **Step 1:** The rule. **Step 2:** Card, line, row, other windows. **Step 3:** Website. **Step 4:** Tests, captures, commit.

---

## Task 16: Roundtable on the phone

**Requirements:** R-DV-12, R-DV-13 (phone); spec 8.2, 8.3.

**Files:**
- Modify: `ios/NereusApp/Roundtable/RoundtableModel.swift` (:84, :130, :151, :1236, :1530, :1576), `RoundtableRoomView.swift` (:167, :287, :986), `RoundtableFrequencyView.swift` (:89, :339, :368), `RoundtableTagLayer.swift:243`, `docs/manual/07-iphone-operate.md`
- Test: `RoundtableModelTests`, `RoundtableToolsPageTests`

**Interfaces:** Consumes `voice` in the Core's records (Task 14) and `VoiceModeNames` (Task 13). Produces nothing new.

**Acceptance:**
- Each row shows its mode, "FreeDV" when it is missing or unknown, and the page's title for these groups is "Digital voice".
- "Switch slice A to NORA V2" sits in the bar at the bottom and follows the desktop's cases, letter by letter: same mode, RADE Auto with a RADE talker, unknown mode, this station talking, transmitting, locked, older Core. It never keys.
- Rows, title and bar fit at the smallest phone width with `MONDRIAN` and a six-character callsign.

**Verification:** UI. Suites above, and pictures read against the mockup.

**Execution note (advisory):** opus. After Tasks 13 and 14.

- [ ] **Step 1:** Model. **Step 2:** Rows and bar. **Step 3:** Tests, pictures, manual, commit.

---

## Task 17: The HamDV connection in the Core

**Requirements:** R-DV-14; spec 9.1, 9.2, 9.3 (settings), 10.

**Files:**
- Create: `src/core/SocketIoReporter.{h,cpp}`, `src/core/HamDvReporterClient.{h,cpp}`, `src/core/HamDvReporterBridge.{h,cpp}`
- Modify: `src/core/FreeDVReporterClient.{h,cpp}` (its connection code moves to `SocketIoReporter`, with its headers and attribution), `src/core/SpotSourceHost.{h,cpp}`, `src/models/RadioModel.{h,cpp}`, `src/core/settings/SettingsScope.cpp`, `src/core/session/StationCapabilities.{h,cpp}`, `SessionCommandDispatcher.cpp`, `StationServer.cpp`, `StationClient.cpp`, `MirrorPolicy.cpp`, `tests/LinkSurface.cpp`, `docs/architecture/2026-09-23-station-link-v1.md`, `docs/attribution/FREEDV-GUI-PROVENANCE.md`
- Test: `tests/tst_hamdv_reporter.cpp` (new, with a stand-in `QWebSocketServer`), `tst_freedv_reporter_socketio`, `tst_freedv_reporter_station`, `tst_spot_source_host`

**Interfaces:**
- Consumes: Tasks 5, 8, 9.
- Produces: `class HamDvReporterClient` with `start()`, `stop()`, `setIdentity(callsign, grid, message, version)`, `setServerUrl(QString)`, `setFrequency(quint64)`, `setMode(QString wireName, bool transmitting)`, `sendRxReport(QString callsign, QString wireName, int snrDb)`, `setMessage(QString)`; mirrored state `hamdvState` (`off`, `waiting`, `connecting`, `connected`, `error`), `hamdvText`, `hamdvAutoStart`, `hamdvMessage`, `hamdvSentLog`; capability `stationHamdvVersion` 1; commands `hamdv.start`, `hamdv.stop`, `hamdv.setAutoStart`, `hamdv.setMessage`.

**Acceptance:** against the stand-in server only:
- Nothing connects before Start, on a new install, or with FreeDV Reporter on. Start without a callsign or grid is refused with "Enter your callsign and grid square in Spot Hub first."
- It connects only when started, with a radio connected and a slice in one of the three modes, and disconnects when any of these ends. Between them the state is `waiting`.
- The sign-on has role `report_wo`, protocol version 2, the callsign, the grid, and `NereusSDR` with its version. The address is `wss://hamdv.rfcake.com/socket.io/?EIO=4&transport=websocket`, and a test run cannot use it: with `NEREUS_BUILD_TESTS` the client refuses any host but this computer.
- The four reports follow spec 9.2's table: a dial that comes to rest, key and unkey, a change between the modes, one heard report a second while a signal is held, none while transmitting or for 2 seconds after, only callsigns the receiver decoded, and an empty one until it has read one. Names are `NORAV2`, `PACEV1`, `MONDRIAN1`.
- Never more than 5 messages in any second. When there are more, the newest frequency and state are sent and heard reports are dropped first.
- A lost connection is retried after 5 s, doubling to 60 s.
- With two such slices the first one made is reported. No RADE slice is ever reported here, and FreeDV's stand-in server sees nothing from the three modes.
- Messages are cut at 100 characters. `HamDvAutoStart` defaults to `"False"`; the message is `HamDvReporter/Message`.
- FreeDV Reporter's messages are the same as before the move, byte for byte.

**Verification:** consequential (a public service): the "nothing before Start" and "no crossover" cases first. Integration with the stand-in. Live: H6 only, by JJ.

**Execution note (advisory):** opus. Networking and a public service: flagged for an early look. After Tasks 9 and 10.

- [ ] **Step 1:** FreeDV's messages captured as a baseline. **Step 2:** Move the shared connection. **Step 3:** Client, bridge, conditions, rate limit. **Step 4:** Settings, link, document, tests, commit.

---

## Task 18: HamDV in the desktop Spot Hub

**Requirements:** R-DV-14 (notice), R-DV-11; spec 9.3.

**Files:**
- Modify: `src/gui/SpotHubDialog.{h,cpp}` (a tab after FreeDV, :2245), `tests/visual/PreviewScenes.cpp`, `docs/manual/16-spots-reporters.md`
- Test: `tst_spothub_dialog_smoke`, `tests/tst_spothub_hamdv_tab.cpp` (new)

**Interfaces:** Consumes Task 17's state and commands, on a local Core and a remote one.

**Acceptance:**
- The tab has everything spec 9.3 lists, with its words exactly, in the mockup's order: identity, Auto-Start, Start or Stop, the state, the message with Save, the notice, what was sent with UTC times, and Open the map, which opens the browser at `https://hamdv.rfcake.com/`.
- With no slice in one of the modes the state reads "Waiting for a slice in NORA V2, PACE V1 or MONDRIAN".
- A window on a remote Core shows and changes the same state. Against a Core without `stationHamdvVersion` the controls are disabled with "Update the Core to use HamDV."

**Verification:** UI. Functional: the two tests with a stand-in server. Captures of each state, read against the mockup.

**Execution note (advisory):** opus. After Task 17.

- [ ] **Step 1:** The tab. **Step 2:** Tests, captures, manual, commit.

---

## Task 19: HamDV on the phone

**Requirements:** R-DV-14, R-DV-11; spec 9.3, 11.

**Files:**
- Create: `ios/NereusApp/HamDV/HamDVSourcePage.swift`, `ios/NereusApp/HamDV/HamDVReporterModel.swift`, `ios/NereusKit/Sources/NereusMirror/HamDVStation.swift`
- Modify: `ios/NereusKit/Sources/NereusLink/LinkFeatures.swift`, `ios/NereusApp/` Spot Hub (`SpotHubPage.swift:51`, `SpotsModel.Source`), `docs/manual/16-spots-reporters.md`, `docs/manual/07-iphone-operate.md`
- Test: `HamDVReporterTests` (new, after `FreeDVReporterTests`)

**Interfaces:** Consumes Task 17's capability, state and commands.

**Acceptance:**
- A HamDV entry follows FreeDV in the phone's Spot Hub. The page has the desktop tab's content and words, laid out like the phone's FreeDV page.
- Start, Stop, Auto-Start and Save work and show the Core's state, also when another device changes it.
- Against an older Core the page is there, disabled, with "Update the Core to use HamDV."
- `python3 scripts/verify-ios-provenance.py` and `python3 scripts/verify-ios-workspace-colours.py` pass.

**Verification:** UI. The suite, and pictures on iPhone and iPad. The mockup has no such page, so JJ sees the pictures before it merges.

**Execution note (advisory):** opus. After Tasks 13 and 17.

- [ ] **Step 1:** Kit and model. **Step 2:** Page. **Step 3:** Tests, pictures, manual, commit.

---

## Task 20: Walk every changed screen

**Requirements:** R-DV-11, R-DV-12, R-DV-15; spec 11.

**Files:**
- Modify: `CHANGELOG.md`, `docs/development/project-status.md`, manual pictures, `website/public/manual/` (from the manual's own build), and any screen found wrong

**Interfaces:** Consumes Tasks 11, 13, 15, 16, 18, 19.

**Acceptance:**
- Every changed screen, on the desktop at real size and on an iPhone and an iPad, opened and compared with the mockup: mode lists, flag, panel, Roundtable card, line and row, switch button, Spot Hub, website. Each difference is one spec 11 lists, or is fixed.
- The app opened from an installed folder on this PC finds all four models with JJ's own window untouched, using a separate settings folder.
- The release notes say what is new, that RADE's transmit audio changed, that an older desktop should be updated, and credit N4IP.
- The pinned vocoder versions are compared with the authors' newest, and JJ is told of any change.

**Verification:** UI, by the controller's own eyes. `python3 docs/manual/check_manual.py`.

**Execution note (advisory):** the controller. After all tasks before it.

- [ ] **Step 1:** Look. **Step 2:** Fix. **Step 3:** Notes, commit, and a named build for JJ.

---

## Task 21: On the radio, with JJ

**Requirements:** H1, H2, H3, H5, H6; R-DV-02 (by hand).

**Files:**
- Create: `docs/architecture/2026-12-30-digital-voice-modes/hardware-results.md`

**Interfaces:** Consumes everything.

**Acceptance:**
- **H1:** on a Pi 5 PACE V1, and on a Pi 4 all three: share of a core, slowest 120 ms piece, time to open and memory, beside a running Core. The Pi 5 chooses the full MONDRIAN model by itself. If a receiver takes more than half a core or falls behind, stop and ask JJ before offering the mode there.
- **H2:** each mode into a dummy load, received by a second receiver and by the author's own program: voice, callsign, and an ALC that stays still.
- **H3:** the last word and the end marker arrive in all three modes, from the desktop and from the phone. PACE V1 unkeys as soon as its end has gone out.
- **H5:** a contact with a station using HamDV in NORA V2, PACE V1, MONDRIAN and RADE V2.
- **H6:** JJ starts the live map himself, checks what it shows, and stops it.
- The authors' self-tests (`tst_voice_vocoder_selftests`) pass by hand on an Intel macOS build and on Linux ARM64, before the release.

**Verification:** hardware, by JJ. A row nobody has seen stays pending and is reported so.

**Execution note (advisory):** the controller with JJ, not a subagent. Each step on his word. After Task 20 and the whole-branch review with its one fix round.

- [ ] **Step 1:** Timings. **Step 2:** Dummy load. **Step 3:** On the air and the map. **Step 4:** Record, commit.

---

## Order and what can run together

| After | Next |
| --- | --- |
| start | 1 and 4 |
| 1 | 2, then 3 with JJ whenever he has time |
| 2 | 5 |
| 4 and 5 | 6, 7, 8, 9, one after the other; 12 and 14 beside them |
| 9 | 10 |
| 10 | 11, then 17, then 18 |
| 10 | 13, beside 11 |
| 11 and 14 | 15 |
| 13 and 14 | 16 |
| 13 and 17 | 19 |
| all | 20, the review, 21 |

`RadioModel.cpp`, `MainWindow.cpp`, `CMakeLists.txt` and `tests/CMakeLists.txt` are touched by many tasks. Two tasks running together keep their lines apart, and the controller merges them one at a time. JJ can use the result after Task 2 (RADE), 11 (the desktop), 13 (the phone), 16 (Roundtable) and 19 (the map).

## Where each requirement is proved

| Requirement | Tasks | Requirement | Tasks |
| --- | --- | --- | --- |
| R-DV-01 | 5 | R-DV-10 | 8, 9, 10, 11 |
| R-DV-02 | 4, 21 | R-DV-11 | 11, 13, 18, 19, 20 |
| R-DV-03 | 8 | R-DV-12 | 14, 15, 16 |
| R-DV-04 | 4, 6, 8 | R-DV-13 | 15, 16 |
| R-DV-05 | 6, 9 | R-DV-14 | 8, 17, 18, 19 |
| R-DV-06 | 6, 8 | R-DV-15 | 4, 20 |
| R-DV-07 | 6 | R-DV-16 | 2, 3, 8 |
| R-DV-08 | 1, 2, 9 | R-DV-17 | 7, 10, 11, 21 |
| R-DV-09 | 9, 21 | H1 to H6 | 3, 21 |

## At the end

One whole-branch review and one fix round. The full test set runs once on GitHub when the pull request is marked ready. Pushing, the pull request, merging, the Roundtable server and the release are JJ's decisions.
