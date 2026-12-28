# Driving Mode on the iPhone and iPad: Implementation Plan

> **Execution:** run with `crew` (`/crew <this file>`) under `cost-aware-execution`.
> Requirements and acceptance cases are binding; test order and review effort follow
> the risk-based policy; UI evidence follows `ui-verification`. No review between
> tasks; one whole-branch review at the end.

**Goal:** A Driving tab for the iPhone and iPad app, off until someone turns on Driving Mode, with a road page of a few large controls, a small band view, a tuning wheel, a lock, and a PTT that always transmits on the slice in view.

**Architecture:** Everything is in the phone app under `ios/`. Brian's (funsutton) tab from PR 943 is the starting point and becomes the page's Settings. New small types without a screen (`DrivingModel`, `DrivingTuning`, `DrivingTransmit`, `DrivingBand`) hold the behavior and write through the models the app already has; the views draw them. The band view reads the display the pan already receives and never opens a second subscription.

**Tech Stack:** Swift 6 language mode, SwiftUI, Combine, the `NereusKit` package (`NereusBand`, `NereusLink`, `NereusMirror`, `NereusMedia`, `NereusKitTesting`), Swift Testing for unit and picture tests, XCTest for `NereusSDRUITests`, XcodeGen, Xcode 27 on JJ's Mac, Python 3 for the repository checks.

**Spec:** [2026-12-27-driving-mode-design.md](2026-12-27-driving-mode-design.md), approved by JJ on 2026-12-27. Every decision is settled there; this is how it gets built. `DM`, `R-IOS` and section numbers below are the spec's. **Mockup:** [2026-12-27-driving-mode-mockup.html](2026-12-27-driving-mode-mockup.html).

## Global Constraints

**What changes and what does not**

- Nothing outside `ios/`, `docs/` and `CHANGELOG.md` changes. The desktop, the Core and the station link stay as they are.
- With Driving Mode off, the app is the same as before this branch: five tabs at their present size, the same Panadapter, and the Driving page not built at all.
- Every control writes through the model the app already uses for it. No warning, prompt or extra confirmation is added around transmit.
- A PTT tap never keys a slice other than the one in view. A late answer, a refusal or a changed situation never keys. Unkeying is always the first thing a tap can do.
- Disabled, never hidden: a control that cannot act stays in place, grayed, with its reason.

**Swift and look**

- Every new Swift file starts with these two lines:
  `// NereusSDR for iOS: <what this file is>`
  `// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission`
- No Thetis, WDSP or AetherSDR code or text under `ios/`.
- Colors only from `WorkspacePalette`, `WorkspaceStyles` and `ChromeColours`; radii `WorkspacePalette.chipRadius` and `WorkspacePalette.panelRadius`; no hex color and no numeric corner radius in a view. Red only for transmit.
- Words on screen are the spec's, exactly. American spelling, no em-dashes or en-dashes, no file or requirement names in anything a user reads.
- No `print`, no force unwraps in app code. Log with the file's `Logger`, with private data marked private.

**Commits**

- Work on branch `claude/driving-mode` in this repository. Brian's branch and his pull request are not touched, and nothing is posted there.
- Each commit is GPG signed (`git commit -S`). No `Co-Authored-By` line and no model name. If signing fails, stop and report it.
- Do not push to GitHub and do not open a pull request. That is JJ's word to give.

**Building and testing (Mac only; this PC cannot build the app)**

- The controller sets the Mac up in Task 1 and gives every implementer the script `mac.sh` in the crew workspace. It sends the committed branch to a folder of our own on the Mac and runs one command there. Use only that script to reach the Mac.
- On the Mac: work only in `~/NereusSDR-crew/2026-12-27-driving-mode/`. Never touch JJ's NereusSDR window or settings, another session's files or simulators, or `~/NereusSDR` itself.
- `mac.sh` refuses to build when less than 40 GB is free, when the load is 12 or more, or when the shared iPhone test lock `/tmp/nereus-ios-full.lock` is held. A refusal is reported to the controller, never worked around.
- An iPhone test needs the Mac's screen unlocked; `mac.sh` checks and says so.
- Commands, run from the tree's root on the Mac (`$DD` is our own build folder, `$SIM` our own simulator, `Driving iPhone 17`; `$PAD` is `Driving iPad`):
  - Project: `ios/scripts/generate-project.sh`
  - Build: `xcodebuild -project ios/NereusSDR.xcodeproj -scheme NereusSDR -destination "platform=iOS Simulator,name=$SIM" -derivedDataPath "$DD" -jobs 2 build-for-testing`
  - App tests: `ios/scripts/sim-test.sh "$SIM" "$DD" -only-testing:NereusSDRTests/<Suite>`
  - UI tests: `ios/scripts/sim-test.sh "$SIM" "$DD" -only-testing:NereusSDRUITests/<Class>`
  - Package tests: `ios/scripts/swift-test.sh --jobs 2 --filter <Suite>`
  - Pictures: the app test with `TEST_RUNNER_NEREUS_DRIVING_SHOTS=<folder>` set
- Run only the suites a task names, and after a fix only what failed. Never the whole phone suite here: GitHub runs it once, when a pull request is marked ready.
- Repository checks, on this PC: `python3 scripts/verify-ios-provenance.py` and `python3 scripts/verify-ios-workspace-colours.py`, both exit 0 before each commit that touches `ios/`.
- Waits in tests go through `settle(...)`, `LinkBarrier.roundTrip` or a clock the test supplies. No fixed sleeps in unit tests.

**Devices**

- No subagent touches a radio, a Core or JJ's phone. Those steps are the controller's or JJ's, and stay marked pending until seen.

## What already exists

Names below are on the 2026.12.3 phone branch (`claude/rel-20261203-phone-6ba5c9` at `579e3c96b`), which the work starts from and which reaches `main` with that release.

| Piece | Where | What the tasks use |
| --- | --- | --- |
| Tabs | `ios/NereusApp/App/AppTab.swift`, `TabBar.swift`, `TabGlyph.swift`, `RootView.swift` | `AppTab.allCases` is looped three times in `TabBar` and once in `RootView`; `TabBar.iPadItemWidth` is 132; `restorePlaces()` reads `PhoneSettings.navTab`; `longSession.bandShown(_:)` drives "Keep screen on" |
| Settings on the device | `App/PhoneSettings.swift` | `bool(_:default:)`, `setBool(_:for:)`; keys gain the `phone.` prefix; `dialReversed`, `dialDetentTicks`, `dialKilohertzBumps`, `dialKind`, `navTab` |
| Navigation page | `Setup/NavigationPage.swift` | `SetupPanelSection`, the helper `toggle(_:_:isOn:id:)`, `dialOffNote`, `stepNote` |
| Dial | `NereusKit/Sources/NereusBand/DialModel.swift`, `DialMomentum.swift`; `Dial/DialHaptics.swift`, `Dial/DialSpinner.swift`, `Dial/Thumbwheel.swift`; `Band/BandTuningModel.swift` | `DialEvent`, `DialModel(hz:stepHz:reversed:)`, `DialFeel.standard`, `DialMomentum`, `DialHaptics.play(_:)`, `DialImpactGenerator` |
| Slices of a pan | `Band/BandSlicesModel.swift` | `entries`, `active`, `activeSliceId`, `activate(_:)`, `isTunable(_:)`, `tap(to:)`, `drag(sliceId:to:)`, `finishDrag()`, `setStep(_:sliceId:)`, `sendTransmitSlice(_:taken:)`, `takenHere`, `canSelectTransmitSlice`, `refusal` |
| Pans | `Main/PanStackModel.swift` (`PanBand`), `Main/MainScreenModel.swift` | `panStack.open`, `panStack.band(for:)`, `panStack.lastTouched`, `main.toolbarPan`, `main.controls(for:)` (its `sheet`, `bandStack` and `tuning`). With one pan its slices model lists every slice; with several, each pan's lists its own |
| Band display | `Band/BandModel.swift`, `Main/BandSubscriber.swift`; `NereusBand/BandState.swift`, `WaterfallHistory.swift`, `BandCoverage.swift`, `BandGeometry.swift`, `BandPalette.swift` | `band.state.frame`, `.frameCoverage`, `.history` (`line(age:)`, `coverage(storageRow:)`, `storageRow(age:)`), `band.draws`, `requestedView`, `requestView(_:byHand:)`, `BandPalette.table(for:)` |
| Transmit | `Main/TransmitModel.swift`, `Main/TransmitTakeModel.swift`, `NereusLink/PttController.swift`, `Main/KeyedOverlay.swift` (`TxNoticeCard`), `Shared/ConfirmationLayer.swift` | `tapPtt()`, `ptt`, `report`, `offered`, `permission`, `voiceMessageStop`, `heldNote`; `take.available`, `take.begin(sliceId:offered:granted:)`, `take.asked`, `take.cancel()`, `take.unavailableReason`. The question about taking transmit already shows over any tab |
| Receive and sound | `Main/RxPanelModel.swift`, `App/AppModel.swift` | `setAfGain(_:)`, `afGain`, `afRange`; `setAudioMuted(_:)`, `audioMuted` |
| Band and slices | `Main/PanSheetModel.swift` | `bandGrid`, `pressBand(_:stack:)`, `addSlice()`, `addSlice(on:)`, `sliceLimitReached`, `addSliceOnPanReason(radio:)`, `note` |
| Meter | `iPad/SMeterModel.swift`, `NereusBand/Meter/SMeterReadout.swift` | `flagLevel(for:)`, `SMeterReadout.text(dbm:meter:)`, `SMeterReadout.sUnits(dbm:meter:)` |
| Brian's page | `ios/NereusApp/Driving/` on branch `claude/rel-20261203-driving-held` | `DrivingTab`, `DrivingControls`, `DrivingLevelRow`, `DrivingChoiceRow`, `DrivingPressButton`, `DrivingPtt`, `DrivingNrList`, `DrivingSteps`, `DrivingFinger` |
| Test helpers | `NereusKitTesting/FakeStation.swift`; `ios/NereusApp/Tests/WalkShape.swift`, `ShotHosting`, `ShotWait`; `TransmitTakeTests.swift`; `Shared/UITestBand.swift` | `FakeStation(fixture:requiresPairing:...)`, `refuseNext(_:reason:)`, `otherDeviceTakes(_:)`, `otherDeviceReleases()`, `dropLink()`, `deliver(_:)`, `messages`, `keyed`; `WalkShape.all` |

Four facts about transmit that Task 5 depends on:

1. `tx.key` names no slice. The Core keys the transmit slice.
2. `tx.setTxSlice` is refused while this device does not hold transmit.
3. When a device takes transmit, the Core picks its transmit slice itself, and the phone hears of it later. A slice this phone took from another device is refused at the first key until `tx.setTxSlice` names it. So after a take, the slice in view is always named with `tx.setTxSlice`, even when the badge is already on it.
4. The transmit badge on the phone moves at the touch, before the Core answers. It proves nothing until the answer.

## File Structure

**Create**

| Path | Responsibility |
| --- | --- |
| `ios/NereusApp/Driving/DrivingBand.swift` | Lends the pan's view to the page and gives it back; turns the band's stored frame and lines into the small picture |
| `ios/NereusApp/Driving/DrivingBandView.swift` | Draws that picture, the center line, the passband and the band's words when there is no display |
| `ios/NereusApp/Driving/DrivingStation.swift` | The pan and slice in view, across the open pans, and the slices this device controls |
| `ios/NereusApp/Driving/DrivingTuning.swift` | Arrows, drag, tap and wheel to whole-step frequencies and haptics |
| `ios/NereusApp/Driving/DrivingTransmit.swift` | The PTT table of spec section 8 |
| `ios/NereusApp/Driving/DrivingModel.swift` | Which page shows, the lock and the wheel's timer |
| `ios/NereusApp/Driving/DrivingRoadPage.swift` | The road page, its top row, frequency and six buttons |
| `ios/NereusApp/Driving/DrivingMeter.swift` | The signal bar, and transmit power with SWR |
| `ios/NereusApp/Driving/DrivingWheel.swift` | The wheel and the rolling digits |
| `ios/NereusApp/Driving/DrivingPickers.swift` | The band, slice and step pages |
| `ios/NereusApp/Driving/DrivingSettingsPage.swift` | Brian's ten rows in the spec's order and sizes |
| `ios/NereusApp/Tests/DrivingBandTests.swift`, `DrivingModeSwitchTests.swift`, `DrivingTuningTests.swift`, `DrivingTransmitTests.swift`, `DrivingModelTests.swift`, `DrivingShotTests.swift` | One suite for each piece, and the pictures |

**Modify**

| Path | Change |
| --- | --- |
| `ios/NereusApp/App/AppTab.swift`, `TabBar.swift`, `RootView.swift` | Draw the tabs the switch allows; saved tab; keep the screen on |
| `ios/NereusApp/App/PhoneSettings.swift` | `drivingMode` |
| `ios/NereusApp/Setup/NavigationPage.swift` | The switch, and the dial rows live with it |
| `ios/NereusKit/Sources/NereusBand/DialModel.swift`, `DialMomentum.swift` | Two options off by default; a second feel |
| `ios/NereusApp/Band/BandSlicesModel.swift` | The transmit slice's answer |
| `ios/NereusApp/Driving/DrivingTab.swift`, `DrivingControls.swift` | Brian's page becomes the container and its rows |
| `ios/NereusApp/Tests/DrivingTabTests.swift`, `ios/NereusApp/UITests/DrivingUITests.swift`, `TabBarUITests.swift` | The new page and the switch |
| `docs/manual/07-iphone-operate.md`, `docs/manual/20-phone-preferences.md`, `docs/manual/README.md`, `CHANGELOG.md`, `docs/architecture/2026-09-23-iphone-app-design.md` | What users and the design record read |

---

## Task 1: The branch, Brian's commits and the three fixes, built

**Requirements:** spec sections 4 and 15; R-IOS-67 (its "three fixes" part).

**Files:**
- Merge: PR 943 (`af0a2d7ae`), which creates `ios/NereusApp/Driving/DrivingControls.swift`, `DrivingSteps.swift`, `DrivingTab.swift`, `ios/NereusApp/Tests/DrivingTabTests.swift`, `ios/NereusApp/UITests/DrivingUITests.swift`
- Cherry-pick: `682e2f32e`, `d48b5cbdf`, `ce51513eb`, `6b6be1199` from the local branch `claude/rel-20261203-driving-held`
- Test: `ios/NereusApp/Tests/DrivingTabTests.swift`

**Interfaces:**
- Consumes: nothing.
- Produces: the branch `claude/driving-mode` with Brian's page building and its tests passing; `DrivingFinger`, `DrivingLevelRow(…, limit:)` and `DrivingPtt` as on the held branch; `mac.sh`.

**Acceptance:**
- `git log --merges -1` on the branch names PR 943, and Brian is still the author of `c60a33364`, `8f8323087` and `af0a2d7ae`.
- A drag on a level ends at the value where the finger lifts, including a lift past the last reported move.
- A touch the system takes away sends no further value.
- RF power and tune power stop at the band's limit from both the buttons and a drag, with the red mark at the limit.
- `DrivingTabTests` passes on our own simulator.

**Verification:** ordinary change; unit tests. Build, then `sim-test.sh "$SIM" "$DD" -only-testing:NereusSDRTests/DrivingTabTests`. The three fixes have never been compiled, so a fix that does not hold is corrected here, with a test that shows it.

**Execution note (advisory):** opus. Prerequisite for every other task. Steps 1 and 2 are the controller's.

- [ ] **Step 1 (controller):** JJ's word on 2026-12-27: start now from the release's iPhone branch instead of waiting for `main`. Create `claude/driving-mode` from `claude/rel-20261203-phone-6ba5c9` and bring over the spec, mockup and plan commits from `claude/admiring-lederberg-60a6f6`. When 2026.12.3 is on `main`, merge `main` into `claude/driving-mode` between two tasks and run again the driving suites of the tasks already done; this happens before the whole-branch review.
- [ ] **Step 2 (controller):** Set up the Mac. Make `~/NereusSDR-crew/2026-12-27-driving-mode/tree` as a new repository, filled by a push from this PC over SSH, and create the simulators `Driving iPhone 17` and `Driving iPad` with `xcrun simctl create`. Write `mac.sh` in the crew workspace: push the branch, check space, load, screen lock and the shared lock, take the shared lock with our own token, run the command it was given, release the lock on every exit, and bring logs and pictures back. Prove it with `mac.sh xcodebuild -version`, which prints Xcode 27.
- [ ] **Step 3:** Merge PR 943 with a merge commit. Resolve conflicts keeping the release's code and Brian's additions; `RootView.swift`, `TabBar.swift` and `TransmitModel.swift` are the likely ones.
- [ ] **Step 4:** Cherry-pick the four commits in the order listed. They carry the sign-off they have.
- [ ] **Step 5:** Generate the project, build, run `DrivingTabTests`, and run the two repository checks. All pass.

## Task 2: The small band view, first

**Requirements:** R-IOS-63 (band view part): about 50 kHz of spectrum over its waterfall, centered on the slice in view, lent by the pan and given back. DM3, DM4; spec section 5, "The band view's picture".

**Files:**
- Create: `ios/NereusApp/Driving/DrivingBand.swift`, `ios/NereusApp/Driving/DrivingBandView.swift`, `ios/NereusApp/Driving/DrivingStation.swift`
- Test: `ios/NereusApp/Tests/DrivingBandTests.swift`

**Interfaces:**
- Consumes: `MainScreenModel.panStack`, `toolbarPan`; `BandModel.state`, `draws`, `requestedView`, `requestView(_:byHand:)`, `settings.rxViewSpanHz`, `paused`.
- Produces:
  - `@MainActor final class DrivingStation: ObservableObject` with `init(main: MainScreenModel)`, `var pan: PanBand` (the pan the toolbar acts on), `var slices: BandSlicesModel` (that pan's), `@Published private(set) var inView: BandSlicesModel.Entry?`, `@Published private(set) var controlled: [BandSlicesModel.Entry]` (every open pan's slices that are not `listening`, in letter order, each once), `func show(_ sliceId: Int)` (makes it active on its own pan and sets `panStack.lastTouched` to that pan).
  - `@MainActor final class DrivingBand: ObservableObject` with `init(station: DrivingStation)`, `static let spanHz = 50_000.0`, `func appeared()`, `func disappeared()`, `var picture: DrivingBandPicture`, `var emptyText: String?`.
  - `struct DrivingBandPicture: Equatable, Sendable` with `static func make(state: BandState, centerHz: Double, spanHz: Double, columns: Int, rows: Int, palette: [UInt8]) -> DrivingBandPicture`, `trace: [Float?]` (dBm for each column, nil where the frame does not reach), `pixels: [UInt8]` (RGBA, `columns * rows * 4`, newest row first).
  - `struct DrivingBandView: View` with `init(band: DrivingBand, station: DrivingStation)`; accessibility identifier `drivingBand`.

**How it draws (settled here):** the view is a passive reader. It never calls `BandModel.prepareToDraw(size:scale:)`, never sets `lineDriver`, and makes no `BandView`: those belong to the Panadapter's band, which stays alive behind the tab and would fight over the waterfall's length and the width asked for. It redraws on `band.draws`, at most 20 times a second, and only while the page is on screen. Samples are placed by frequency from the frame's and each line's own `BandCoverage`, so the picture stays centered on the slice between the moment it tunes and the moment the Core's new view arrives.

**Acceptance:**
- `appeared()` with the Panadapter at 7.200 MHz and 192 kHz wide, and the slice at 7.236.400, asks for center 7,236,400 Hz and span 50,000 Hz with `byHand` false. `settings.rxViewSpanHz` is the same before and after, and no saved setting changes.
- Tuning to 7.237.000 asks for the same span centered there.
- `disappeared()` with the slice still inside the earlier view asks for exactly that view again. With the slice now outside it, no earlier view is asked for and the band's own rule centers it.
- The earlier view is kept from the first `appeared()` only: appearing twice, or changing slice on the same pan, does not replace it with the 50 kHz view. Changing to a slice on another pan gives the first pan's view back before borrowing the second's.
- While this phone transmits, nothing is asked for: the keyed view is the band's own.
- `make` with a frame covering 7.200 to 7.300 MHz, one strong sample at 7.240 and a 50 kHz picture at 7.240 with 101 columns puts the peak in column 50. A line stored under an older coverage lands at its own frequency in its own row.
- Columns the frame does not reach are nil in `trace` and the palette's darkest color in `pixels`.
- `emptyText` is "The band picture is paused to save data." while `band.paused`, and "No band picture from the Core." when no frame has come within 3 seconds of the page appearing; nil while frames come. (The app has no words for either today.)
- While the recorder shows the past (`band.viewHeld()` is true), nothing is asked for and the picture shows what the band has.
- No media subscription is added: the `FakeStation` sees the same number of display endpoints with the page shown and hidden.

**Verification:** device-facing, so observed before it is relied on. Unit tests with made-up frames: `-only-testing:NereusSDRTests/DrivingBandTests` and, since the shared band is involved, `-only-testing:NereusSDRTests/BandSubscriberTests`. Then the trial in Step 4, which is **pending until seen**.

**Execution note (advisory):** opus. Depends on Task 1. Nothing later starts until the trial passes. If it fails, the work stops and the finding goes to JJ (spec section 15).

- [ ] **Step 1:** Build `DrivingStation` and `DrivingBand` with their tests, using a `BandModel` fed by hand as `DialShotTests` does (`band.endpointId = 1`, then `band.receive(.context(...))` and frames).
- [ ] **Step 2:** Build `DrivingBandPicture.make` and its tests.
- [ ] **Step 3:** Build `DrivingBandView`: spectrum in the top two fifths, waterfall in the rest, the slice's passband shaded, and a fixed center line in the slice's color. Put it at the top of Brian's page for now, so it can be tried.
- [ ] **Step 4 (controller, with JJ's Core, receive only):** Run the build in our simulator on the Mac, connected to a real Core. Observe for one minute each: (a) spectrum and waterfall both move with the page showing and the Panadapter hidden; (b) the slice stays on the center line while tuning; (c) opening the app straight onto the page, with the Panadapter never shown, still gets a picture; (d) going back to the Panadapter shows its earlier zoom; (e) the app's processor use with the page showing is no higher than with the Panadapter showing. All five decide the outcome. Pairing with the Core needs JJ.

## Task 3: The Driving Mode switch

**Requirements:** R-IOS-62: the switch, off by default, kept on the device; five tabs and no Driving page when off, six when on; the saved tab falls back to Panadapter. DM1; spec section 9.

**Files:**
- Modify: `ios/NereusApp/App/PhoneSettings.swift`, `AppTab.swift`, `TabBar.swift`, `RootView.swift`, `ios/NereusApp/Setup/NavigationPage.swift`
- Test: `ios/NereusApp/Tests/DrivingModeSwitchTests.swift`, `AppTabTests.swift`, `PhoneSettingsTests.swift`

**Interfaces:**
- Consumes: Brian's `AppTab.driving` and its glyph.
- Produces: `PhoneSettings.drivingMode: Bool` (key `driving.enabled`, stored as `phone.driving.enabled`, default false); `static func AppTab.shown(drivingMode: Bool) -> [AppTab]`; `static func AppTab.restored(_ saved: AppTab?, drivingMode: Bool) -> AppTab`; `TabBar.itemWidth(tabs: Int) -> CGFloat`.

**Acceptance:**
- A fresh `UserDefaults` reads false. Set to true, a new `PhoneSettings` on the same store reads true. Nothing is sent to the Core.
- `shown(drivingMode: false)` is `[.panadapter, .modes, .tools, .radio, .setup]`; true gives `[.panadapter, .driving, .modes, .tools, .radio, .setup]`.
- `restored(.driving, drivingMode: false)` is `.panadapter`; `restored(.driving, drivingMode: true)` is `.driving`; `restored(nil, …)` is `.panadapter`; `restored(.tools, …)` is `.tools` for both.
- The iPad's tab is 132 points wide with five tabs and 116 with six; six fit the iPad mini upright (744 points).
- With the switch off, `RootView` makes no Driving view and no Driving model: a counter in the test's app model stays 0.
- Turning the switch off while the saved tab is `.driving` leaves the selection on a tab that is drawn.
- "Keep screen on" is told the band shows on the Driving tab and on the Panadapter, and not on the other four.
- The Navigation page's first section is headed "Driving" with "Driving Mode" and "Adds a Driving tab with a few large controls and PTT, for use on the road", identifier `drivingMode`.
- With the dial Off and Driving Mode off, the three dial rows are grayed as today. With the dial Off and Driving Mode on, all three are live, and the line under them ends with "On the Driving page the firmer bump is on every tenth step."
- Pictures of the tab bar with the switch off are the same as `main`'s: the existing tab bar pictures at both phone shapes and on the iPad, taken from both builds and compared pixel by pixel.

**Verification:** ordinary feature with a user-facing control; unit tests plus pictures: `DrivingModeSwitchTests`, `AppTabTests`, `PhoneSettingsTests`, `SetupRenderingTests`.

**Execution note (advisory):** opus. Depends on Task 1. Independent of Tasks 4 and 5 except for `RootView.swift`.

- [ ] **Step 1:** Add the setting and the two `AppTab` functions with their tests.
- [ ] **Step 2:** Use `AppTab.shown` in the bar's three loops and in the root; use `AppTab.restored` in `restorePlaces()`; observe the setting so the bar changes at once.
- [ ] **Step 3:** Add the Navigation page's section and the dial rows' new rule.
- [ ] **Step 4:** Update `AppTabTests` for both lists; run the four suites and compare the pictures.

## Task 4: Tuning by whole steps, and its haptics

**Requirements:** R-IOS-64: arrows, drag, tap and wheel land on whole steps; repeat, coast and haptic rules. DM5, DM6, DM7, DM12; spec sections 6.1 to 6.3.

**Files:**
- Modify: `ios/NereusKit/Sources/NereusBand/DialModel.swift`, `DialMomentum.swift`
- Create: `ios/NereusApp/Driving/DrivingTuning.swift`
- Test: `ios/NereusKit/Tests/NereusBandTests/DialModelTests.swift`, `DialMomentumTests.swift`, `ios/NereusApp/Tests/DrivingTuningTests.swift`

**Interfaces:**
- Consumes: `DrivingStation.slices` and `.inView` (Task 2); `DialHaptics`.
- Produces:
  - `DialModel.landsOnWholeSteps: Bool` and `DialModel.bumpsEveryTenthStep: Bool`, both false by default, and `DialEvent.tenthStep(Double)`.
  - `static let DialFeel.driving = DialFeel(friction: 2.5, minimumSpeed: 0.5, maximumSpeed: 7, sampleWindow: 0.1, stillBeforeRelease: 0.05, minimumTickInterval: 1.0 / 60)`.
  - `@MainActor final class DrivingTuning: ObservableObject` with `init(station: DrivingStation, settings: PhoneSettings, haptics: DialHaptics)`, `static func next(from hz: Double, stepHz: Double, up: Bool) -> Double`, `static func nearest(to hz: Double, stepHz: Double) -> Double`, `func step(up: Bool)`, `func dragBegan()`, `func drag(byPoints: Double, width: Double)`, `func dragEnded()`, `func tap(atX: Double, width: Double)`, `func wheelTouched()`, `func wheel(byPoints: Double)`, `func wheelReleased()`, `func halt()`, `static let pointsPerNotch = 24.0`, `static let repeatDelay = 0.5`, `static let repeatInterval = 0.13`, `var reason: String?`.

**Acceptance:**
- `next(from: 7_236_400, stepHz: 1_000, up: true)` is 7,237,000; down is 7,236,000. From 7,236,000 up is 7,237,000 and down 7,235,000. At 10 Hz from 7,236,405 up is 7,236,410 and down 7,236,400. Down never goes below 0.
- `nearest(to: 7_236_400, stepHz: 1_000)` is 7,236,000; 7,236,500 gives 7,237,000.
- Drag: at 50 kHz across 400 points and a 1 kHz step from 7,236,400, dragging left 80 points (10 kHz) ends on 7,246,000; dragging right 80 points ends on 7,226,000. The result depends on the total distance only, not on how many moves reported it.
- Tap: at 7,236,400 in the same view, a tap 80 points right of center tunes to 7,246,000. The Panadapter's snap, tap and drag settings have no effect.
- Wheel: rolling left 24 points tunes up one step and 23 points none; "Reverse dial direction" swaps it. The first notch from 7,236,400 at 1 kHz lands on 7,237,000.
- Coast: a release at any speed, however fast, passes at most 15 steps, and `DialFeel.driving.coastDistance(from: 40)` is 2.6 radians.
- Haptics: each step gives one light tick; reaching or passing a multiple of ten steps (7.240.000 at 1 kHz) gives one firm bump, and 7.241.000 none. A tap that tunes gives one firm bump and no tick. With "Haptic tick on each detent" off no ticks play; with "Firmer bump on each whole kHz" off no bumps play. Two ticks are never closer than the app's limit.
- A slice that is locked is not tuned, and `reason` is "Slice A is locked." A slice listened to is not tuned, and `reason` is its owner line. While transmitting nothing tunes.
- A new step picked mid-turn applies from the next notch.
- With both new options off, `DialModel` gives the same events as before for every existing test, unchanged.

**Verification:** ordinary feature with a known contract, tests first. `swift-test.sh --jobs 2 --filter 'DialModelTests|DialMomentumTests'`, then `DrivingTuningTests`, `DialTests` and `BandTuningTests`. The feel of the wheel is **pending** until JJ tries it (Task 12).

**Execution note (advisory):** opus. Depends on Task 2 for `DrivingStation`.

- [ ] **Step 1:** Write the package tests from the acceptance cases; add the two options, the new event and the second feel. Handle the new event in every `switch` over `DialEvent` so that the Panadapter's dials behave as before.
- [ ] **Step 2:** Write `DrivingTuningTests` with a recording `DialImpactGenerator` and a supplied clock; build `DrivingTuning`. Writes go through `slices.drag(sliceId:to:)` and `finishDrag()` while a finger or the coast moves, so they are paced as other drags are.
- [ ] **Step 3:** Run those suites.

## Task 5: PTT follows the slice in view

**Requirements:** R-IOS-66: every line of the table in spec section 8, the 2 second limit and every cancel rule; a tap never keys a slice other than the one in view. DM9.

**Files:**
- Modify: `ios/NereusApp/Band/BandSlicesModel.swift` (`sendTransmitSlice` and its answer)
- Create: `ios/NereusApp/Driving/DrivingTransmit.swift`
- Test: `ios/NereusApp/Tests/DrivingTransmitTests.swift`; `TransmitTakeTests.swift` unchanged and passing

**Interfaces:**
- Consumes: `DrivingStation` (Task 2); `TransmitModel`, `TransmitTakeModel`.
- Produces:
  - `enum TransmitSliceAnswer: Equatable { case accepted, refused(String), asked, notReached }`. `asked` is the Core holding the request for its own question.
  - `func BandSlicesModel.sendTransmitSlice(_ sliceId: Int, taken: Bool = false, evenIfShown: Bool = false, answered: ((TransmitSliceAnswer) -> Void)? = nil)`. Present callers compile and behave as before. `evenIfShown` sends it for a slice whose badge is already lit. When nothing can be sent, `answered` gets `.notReached` at once.
  - `func BandSlicesModel.transmitSliceIsSettled(_ sliceId: Int) -> Bool`: the badge is on that slice, no `tx.setTxSlice` waits for its answer, none is unconfirmed, and the slice is not in `takenHere`.
  - `@MainActor final class DrivingTransmit: ObservableObject` with `init(station: DrivingStation, transmit: TransmitModel, take: TransmitTakeModel, clock: any Clock<Duration> = ContinuousClock())`, `func tap()`, `func cancel()`, `@Published private(set) var moving: Moving?` (`struct Moving: Equatable { let sliceId: Int; let letter: String }`), `@Published private(set) var note: String?`, `static let limit: Duration = .seconds(2)`.

**The tap, in order; the first line that applies is the only one that happens:**

1. `transmit.ptt.transmitting`: `transmit.tapPtt()`, which unkeys.
2. `moving != nil`: `cancel()`. Nothing is sent to key.
3. `transmit.voiceMessageStop?() == true`: the message stops. Nothing else.
4. No slice in view: `note` is "There is no slice to transmit on." A slice this phone only listens to: `note` is its owner line.
5. `!transmit.offered`: `transmit.tapPtt()`, which gives the app's present reason and keys nothing.
6. Held by another device or the radio's own PTT, or changing hands. With `take.available` and `report.heldElsewhere`: `take.begin(sliceId: nil, granted:)`, which puts up the app's question. Once it is granted and `report.heldHere`, the slice then in view is named with `sendTransmitSlice(evenIfShown: true)`. This is not a move: it has no 2 second limit, because the operator is answering a question, and it never keys. Otherwise `transmit.tapPtt()`, which gives the app's present reason and keys nothing.
7. This phone holds transmit and `transmitSliceIsSettled` for the slice in view: `transmit.tapPtt()`, which keys.
8. This phone holds transmit otherwise: start a move, `sendTransmitSlice(evenIfShown: true)`, then key.
9. Nobody holds transmit and `take.available`: start a move, `take.begin(sliceId: nil, granted:)`, wait until `report.heldHere`, `sendTransmitSlice(evenIfShown: true)`, then key.
10. Nobody holds transmit and the Core has no take: with exactly one controlled slice, `transmit.tapPtt()`; with more, `note` is `take.unavailableReason`, because the phone cannot say which slice the Core would key.

**A move:** `moving` is set at the tap with a new number, the slice, and the time. Just before keying, all of these must hold: the number is the current one, less than 2 seconds have passed, the same slice is in view, the page is on screen, the app is in the foreground, the link is up, `report.heldHere`, and the PTT is idle or refused. Then `transmit.tapPtt()` once. Anything else ends the move without keying.

**Acceptance (each against `FakeStation`, each also asserting how many `tx.key` were sent):**
- Holding transmit on A with A in view: one tap sends `tx.key` once and no `tx.setTxSlice`.
- Holding transmit on A with B in view: `tx.setTxSlice` for B, then, only after its accepted answer, one `tx.key`. Before the answer no `tx.key`, although the badge already shows B.
- Nobody holding, A in view: `tx.take`, then `tx.setTxSlice` for A, then `tx.key`, in that order, each after the last one's answer.
- A slice this phone took from another device, badge already on it: `tx.setTxSlice` goes before `tx.key`.
- Another device holding: the question shows. Answered with Take transmit: `tx.take`, `tx.setTxSlice` for the slice in view, no `tx.key`. The next tap keys.
- The answer comes after 2 seconds: no `tx.key` ever, and `note` is "Transmit did not move to slice B. Tap PTT to try again."
- The Core refuses the take, or the slice: no `tx.key`, and the Core's words show.
- No `tx.key` when, during a move: the operator taps again; another slice comes into view; the tab changes; the app leaves the foreground; the link drops; another device takes transmit.
- Turning the lock on during a move does not cancel it: PTT works while locked, so it keys.
- A tap while keyed unkeys with B in view and transmit on A.
- A tap while a voice message sends stops the message and sends no `tx.key`.
- A Core without remote transmit: no command is sent and the present words show.
- iPad with two pans: with the second pan's slice in view, `tx.setTxSlice` names that slice.
- Every case of `TransmitTakeTests` still passes, unchanged.

**Verification:** what makes a radio transmit, so the regression tests come before the code and every line above has its own test. `DrivingTransmitTests`, `TransmitTakeTests`. A radio into a dummy load is **pending** until JJ's check (Task 12).

**Execution note (advisory):** opus. **Transmit-critical: the controller names this task to JJ before Task 1 as a candidate for an earlier independent look.** Depends on Task 2. Can run beside Task 4 in another worktree.

- [ ] **Step 1:** Write `DrivingTransmitTests` from the cases above, with a clock the test moves by hand. They fail to compile or fail.
- [ ] **Step 2:** Give `sendTransmitSlice` its answer and add `transmitSliceIsSettled`. An answer after the command's own timeout reaches `answered` at most once and is ignored by a finished move.
- [ ] **Step 3:** Build `DrivingTransmit`. It keeps no copy of who holds transmit; it reads `TransmitModel` each time.
- [ ] **Step 4:** Run both suites. Search the diff for every path that reaches `tapPtt()` and check each against the ten lines.

## Task 6: The page's state, the lock and the wheel's timer

**Requirements:** R-IOS-68: what the lock blocks and what it does not, the 0.8 s hold, when it stays on. DM11; spec sections 6.2 (closing) and 10.2.

**Files:**
- Create: `ios/NereusApp/Driving/DrivingModel.swift`
- Modify: `ios/NereusApp/App/AppModel.swift` (makes one `DrivingModel` when the page is first shown and keeps it while the app runs)
- Test: `ios/NereusApp/Tests/DrivingModelTests.swift`

**Interfaces:**
- Consumes: `DrivingStation`, `DrivingBand`, `DrivingTuning`, `DrivingTransmit`.
- Produces:
  - `@MainActor final class DrivingModel: ObservableObject` with `enum Page: Equatable { case road, wheel, band, slices, steps, settings }`, `enum Control: CaseIterable { case ptt, stop, volume, mute, tune, wheel, bandView, band, slice, step, settings, tabs }`, `@Published private(set) var page`, `@Published private(set) var locked`, `@Published private(set) var shakes: Int`, `init(main: MainScreenModel, settings: PhoneSettings, haptics: DialHaptics, clock: any Clock<Duration> = ContinuousClock())`, `func open(_ page: Page)`, `func close()`, `func lock()`, `func unlock()`, `func poked()`, `func touchedWheel()`, `func appeared()`, `func disappeared()`, `func enabled(_ control: Control) -> Bool`, `let station`, `let band`, `let tuning`, `let transmit`.
  - `static let wheelIdle: Duration = .seconds(4)`, `static let unlockHold: Duration = .milliseconds(800)`.

**Acceptance:**
- Locked: `enabled` is true for `.ptt`, `.stop`, `.volume` and `.mute` only, checked over `Control.allCases`.
- Transmitting and unlocked: false for `.tune`, `.wheel`, `.bandView`, `.band` and `.slice`; true for `.ptt`, `.stop`, `.volume`, `.mute` and `.settings`.
- A move of transmit in progress: `.slice` is false.
- `lock()` on the wheel page returns to the road page; `open(_:)` while locked changes nothing and adds one to `shakes`.
- The wheel closes 4 seconds after the last touch and not at 3.9. A coast that is still turning counts as a touch. It closes at once when this phone keys.
- The lock survives `disappeared()` then `appeared()`, the app going to the background and a lost link. A new `DrivingModel` is unlocked.
- `lock()` and `unlock()` each give one firm bump, subject to the haptic switch.
- `disappeared()` returns to the road page from any page except settings, halts a coast, cancels a move of transmit and gives the band's view back.
- Turning Driving Mode off gives the band's view back and unlocks.

**Verification:** ordinary feature; unit tests with a supplied clock: `DrivingModelTests`.

**Execution note (advisory):** opus. Depends on Tasks 2, 4 and 5.

- [ ] **Step 1:** Write the tests from the acceptance cases.
- [ ] **Step 2:** Build the model and have `AppModel` own it. The tab bar asks `enabled(.tabs)`.
- [ ] **Step 3:** Run the suite.

## Task 7: The road page

**Requirements:** R-IOS-63: every part at every size without scrolling, and the transmit state. DM2 to DM4; spec sections 5 and 11 (errors).

**Files:**
- Create: `ios/NereusApp/Driving/DrivingRoadPage.swift`, `DrivingMeter.swift`
- Modify: `ios/NereusApp/Driving/DrivingTab.swift` (chooses the page from `DrivingModel.page`), `DrivingControls.swift` (`DrivingPtt` taps `DrivingTransmit` and reads its state), `ios/NereusApp/App/TabBar.swift` and `RootView.swift` (the locked tab bar; `TxPill` on this tab stands in the top row)
- Test: `ios/NereusApp/Tests/DrivingShotTests.swift`, `DrivingTabTests.swift`

**Interfaces:**
- Consumes: `DrivingModel` and all it holds; `SMeterModel.flagLevel(for:)`; `TransmitModel.forwardWatts`, `.swr`.
- Produces: `DrivingRoadPage(app: AppModel, main: MainScreenModel, flow: ConnectionFlow, model: DrivingModel)`; `DrivingMeter`; `DrivingRoadLayout.frames(in size: CGSize, insets: EdgeInsets) -> [DrivingRoadLayout.Part: CGRect]` with `Part: CaseIterable { case top, frequency, meter, bandView, buttons, ptt }`. Accessibility identifiers: `drivingSlice`, `drivingLock`, `drivingSettings`, `drivingFrequency`, `drivingMeter`, `drivingBand`, `drivingTuneDown`, `drivingBandButton`, `drivingTuneUp`, `drivingVolumeDown`, `drivingMute`, `drivingVolumeUp`, `drivingPtt`, `drivingUnlock`.

**Acceptance:**
- At every `WalkShape`, at 402 by 874, and on an iPad mini and a 13 inch iPad both ways up, the six parts lie inside the safe area, none overlaps another, and there is no scroll view on the page. Each of the six buttons is at least 60 points tall upright and 50 sideways.
- Sideways, PTT runs from the top of the page to its bottom at the right edge, the meter is beside the frequency and the six buttons are one row.
- The meter's bar runs from S1 to 60 over S9 with a peak mark that holds and then falls, and the reading uses the operator's chosen unit from `main.meterReadout`.
- Transmitting: the meter shows power and SWR; PTT is red with TX and the clock; the TX pill with Stop stands where the link dot, lock and Settings were; tuning, band view, band and slice are grayed; volume and mute work.
- PTT's second line: "Tap · slice A" when ready, "Moving to slice B" during a move, "No link" with the link down. It is dimmed when the Core is receive only (`transmit.permission?.code == TransmitTakeModel.receiveOnlyCode`), as well as when it has no remote transmit.
- Volume up from 40 writes 45, volume down 35, and both stop at the Core's range. Holding repeats after 0.5 s, then every 0.13 s. Muted: volume up writes and unmutes, volume down writes and stays muted. Mute turns amber and reads "Muted" and "Tap to hear", and changes nothing at the Core but this phone's own sound.
- Link lost: "Lost" beside the dot, "--" on the meter, every radio control grayed. A listened slice: tuning and band grayed with who controls it. Locked slice: "Slice A is locked." A Core without bands: Band grayed with "Needs a newer Core".
- A swipe of more than 10 points across PTT does nothing; a tap in its corner counts.
- The hidden page's PTT is not in the accessibility tree.

**Verification:** a screen, so pictures judged by eye against the mockup (`ui-verification`), plus functional tests of each button. `DrivingShotTests`, `DrivingTabTests`. Pictures: each `WalkShape`, 402 by 874 both ways, iPad mini and 13 inch both ways, in the states ready, transmitting, moving, locked, muted, link lost and no display.

**Execution note (advisory):** opus. Depends on Tasks 3 and 6. The controller looks at every picture before the task is called complete.

- [ ] **Step 1:** Build `DrivingRoadLayout` and test its frames at every size first.
- [ ] **Step 2:** Build the top row, frequency, meter, band view, six buttons and PTT on it. Take the band view off Brian's page.
- [ ] **Step 3:** Add the transmit, locked and error states.
- [ ] **Step 4:** Write the picture tests, run both suites, bring the pictures back and compare them with the mockup.

## Task 8: The wheel

**Requirements:** R-IOS-64 (the wheel). DM7; spec section 6.2.

**Files:**
- Create: `ios/NereusApp/Driving/DrivingWheel.swift`
- Modify: `ios/NereusApp/Driving/DrivingRoadPage.swift` (the wheel in place of the six buttons, the frequency's rolling digits)
- Test: `ios/NereusApp/Tests/DrivingShotTests.swift`, `DrivingTuningTests.swift`

**Interfaces:**
- Consumes: `DrivingTuning.wheelTouched()`, `wheel(byPoints:)`, `wheelReleased()`; `DrivingModel.touchedWheel()`, `open(.steps)`, `close()`.
- Produces: `DrivingWheel(model: DrivingModel)`; `RollingFrequency(hz: Double, stepHz: Double?, size: CGFloat)`; identifiers `drivingWheel`, `drivingWheelStep`, `drivingWheelDone`.

**Acceptance:**
- A tap on the frequency opens the wheel. PTT, the meter and the band view have the same frames before and after.
- "Done", a second tap on the frequency, 4 seconds without a touch, locking and keying each close it.
- Marks are 24 points apart with the slice's frequency under the fixed mark, labeled every tenth step.
- At 7.236.400 with a 1 kHz step the digits `400` are dimmed and the rest cyan. With Reduce Motion the digits change without rolling.
- "Step" opens the step page and picking one returns to the wheel. A Core that lists no steps leaves it grayed with "Needs a newer Core".
- VoiceOver: the wheel is adjustable, and one swipe up is one step up.
- Pictures at small and big, upright and sideways, and on the iPad show the wheel whole, with "Step" and "Done" at least 44 points tall.

**Verification:** pictures by eye; `DrivingShotTests`, `DrivingTuningTests`. The feel is **pending** until JJ tries it.

**Execution note (advisory):** opus. Depends on Task 7.

- [ ] **Step 1:** Build the wheel's drawing and its drag, with the coast driven by a display link through `DialMomentum(feel: .driving)`, as `DialSpinner` does.
- [ ] **Step 2:** Build the rolling digits.
- [ ] **Step 3:** Wire opening and closing; add pictures; run both suites.

## Task 9: The band, slice and step pages

**Requirements:** R-IOS-65: band, volume, mute and slices. DM8; spec section 7.

**Files:**
- Create: `ios/NereusApp/Driving/DrivingPickers.swift`
- Modify: `ios/NereusApp/Driving/DrivingTab.swift` (shows them)
- Test: `ios/NereusApp/Tests/DrivingTabTests.swift`, `DrivingShotTests.swift`

**Interfaces:**
- Consumes: `DrivingStation.controlled`, `.show(_:)`; `main.controls(for: main.toolbarPan)` for `sheet` and `bandStack`; `BandTuningModel.steps`, `BandSlicesModel.setStep(_:sliceId:)`.
- Produces: `DrivingBandPage`, `DrivingSlicePage`, `DrivingStepPage`, each `init(main: MainScreenModel, model: DrivingModel)`; identifiers `drivingBandPick.<label>`, `drivingSlicePick.<letter>`, `drivingNewSlice`, `drivingStepPick.<hz>`, `drivingPageClose`.

**Acceptance:**
- The band page has one button for each band in `sheet.bandGrid`, in the Core's order, the current one lit. Another band calls `pressBand(_:stack:)` once and closes the page. The lit band sends nothing and closes the page.
- The slice page lists only slices this phone controls, across every open pan on an iPad, the one in view lit, each with its letter in its color, frequency, band and mode, and no picture. A tap makes it active, closes the page and sends no `tx.setTxSlice`.
- On an iPad, choosing a slice on another pan makes that pan the one the toolbar acts on.
- "New slice" adds one on the pan in view. When a slice this phone did not control before the press appears within 5 seconds, it comes into view and the band page opens. If the Core refuses, its words show and the page stays. If nothing appears in 5 seconds the page stays, and a slice that comes later is only listed.
- At the radio's limit "New slice" stays, grayed, with `addSliceOnPanReason(radio:)`.
- The step page has one button for each of the Core's steps, the slice's lit. A tap sets it and returns to where the page was opened from.
- Buttons are at least 60 points tall upright. With eight slices on the small phone the list scrolls and "New slice" can be reached.
- Volume and mute cases are in Task 7 and still pass.

**Verification:** ordinary feature with commands; functional tests against `FakeStation` plus pictures by eye. `DrivingTabTests`, `DrivingShotTests`.

**Execution note (advisory):** opus. Depends on Task 7. Can run beside Task 8 in another worktree; `DrivingShotTests.swift` is the shared file, so the second to finish merges it.

- [ ] **Step 1:** Write the functional tests.
- [ ] **Step 2:** Build the three pages on one large-button grid.
- [ ] **Step 3:** Add pictures with one, four and eight slices; run both suites.

## Task 10: The Settings page

**Requirements:** R-IOS-67: the ten rows in their order and sizes, with PR 943's behavior and the three fixes. DM10; spec section 10.1.

**Files:**
- Create: `ios/NereusApp/Driving/DrivingSettingsPage.swift`
- Modify: `ios/NereusApp/Driving/DrivingTab.swift` (Brian's rows move out of it), `DrivingControls.swift` (row heights as a parameter; Brian's old header goes)
- Test: `ios/NereusApp/Tests/DrivingTabTests.swift`, `DrivingShotTests.swift`

**Interfaces:**
- Consumes: `DrivingLevelRow`, `DrivingChoiceRow`, `DrivingNrList`, `DrivingSteps`; `ModesTabModel`, `RxPanelModel`, `TransmitModel`; `DrivingPtt`.
- Produces: `DrivingSettingsPage(app: AppModel, main: MainScreenModel, model: DrivingModel)`; `DrivingLayout.largeRow = 71`, `DrivingLayout.smallRow = 44`; Brian's row identifiers unchanged; `drivingSettingsDone`.

**Acceptance:**
- The rows from top to bottom: noise (NB, NR with its list, ANF, SNB), RX width, RF Power, Step, AGC-T with AUTO, Mic gain, Tune Power, TX width with "= RX", VOX, Anti-VOX.
- The first three are 71 points tall and the others 44, upright. At 402 by 874 all ten show without scrolling; smaller screens scroll to the last row, with PTT always in place. Sideways and on an iPad they stand in two columns, and no row is cut off, Anti-VOX sideways included.
- Presses: AGC-T 5, mic gain 1, VOX 2, anti-VOX 2, TX width's high edge 100 Hz, powers a twentieth of the range and never past the band's limit.
- A tap on a level's bar changes nothing; a drag moves it by the finger's distance; the three fixes' cases from Task 1 pass.
- A grayed row shows its whole reason, on more than one line where needed, on an older Core too.
- The slice button and link dot stay at the top; "Done" returns to the road page. The TX pill takes the link dot's and Done's place while transmitting, and Done comes back after.
- PTT here is the same button with the same rules as on the road page.

**Verification:** pictures by eye plus functional tests; `DrivingTabTests`, `DrivingShotTests`. Pictures on the two phone shapes, 402 by 874 and the iPad, both ways up, with an older Core and with everything live.

**Execution note (advisory):** opus. Depends on Task 7.

- [ ] **Step 1:** Move the rows into the new page in the spec's order with the two heights. Keep their models, words and identifiers.
- [ ] **Step 2:** Fix the cut-off sideways row and the cut-off reasons.
- [ ] **Step 3:** Extend the tests and pictures; run both suites.

## Task 11: The lock on screen, accessibility and the finger tests

**Requirements:** R-IOS-62, R-IOS-65, R-IOS-66 and R-IOS-68 (their UI test parts); spec sections 10.2 and 11 (accessibility).

**Files:**
- Modify: `ios/NereusApp/Driving/DrivingRoadPage.swift` (hold to unlock, the shake), views from Tasks 7 to 10 (spoken names and values), `ios/NereusApp/Shared/UITestBand.swift` (Driving Mode on for the fixture, by launch argument `-NereusDrivingMode`)
- Test: `ios/NereusApp/UITests/DrivingUITests.swift`, `TabBarUITests.swift`

**Interfaces:**
- Consumes: `DrivingModel.lock()`, `unlock()`, `poked()`, `shakes`; every identifier from Tasks 7 to 10.
- Produces: nothing later tasks use.

**Acceptance:**
- The padlock locks with one tap. "Hold to unlock" fills while held, unlocks at 0.8 s and not when let go at 0.5 s. A finger that slides off it before then leaves it locked.
- A UI test locks the page, taps the frequency, band view, each tune button, Band, the slice button and every other tab, and finds the frequency, page and tab unchanged; then taps volume, mute, and PTT twice, and finds it keyed and then unkeyed, still locked.
- A UI test turns Driving Mode on and off in Setup and finds six tabs, then five.
- A UI test opens each page and comes back: wheel, band, slices, steps, settings.
- A UI test swipes across PTT and nothing keys, then taps at its far edge and it keys. Brian's checks for the levels still pass, on the Settings page.
- `TabBarUITests` passes with the switch off without changes from `main`.
- Every control has a spoken name and value. VoiceOver adjusts the wheel and the band view one step at a time, and unlocks with one action. With Reduce Motion the shake does not play.

**Verification:** integration; `DrivingUITests` and `TabBarUITests` on `$SIM`, one at a time, with the Mac's screen unlocked.

**Execution note (advisory):** opus. Depends on Tasks 8, 9 and 10.

- [ ] **Step 1:** Build the hold, the fill and the shake.
- [ ] **Step 2:** Go through every control's spoken name and value.
- [ ] **Step 3:** Write the UI tests and run both classes.

## Task 12: The manual, the record, and the checks on real equipment

**Requirements:** spec section 15 (documents); the device evidence of R-IOS-62, 63, 64, 66 and 68.

**Files:**
- Modify: `docs/manual/07-iphone-operate.md`, `docs/manual/20-phone-preferences.md`, `docs/manual/README.md`, `CHANGELOG.md`, `docs/architecture/2026-09-23-iphone-app-design.md`

**Interfaces:**
- Consumes: the finished page.
- Produces: nothing.

**Acceptance:**
- The operating chapter's Driving section describes this page and not PR 943's: turning it on, the road page, the wheel, bands and slices, the lock, Settings, and that PTT moves transmit to the slice in view. It says to keep attention on the road once, plainly, and nowhere else.
- The preferences chapter names the switch and the haptic rows' new rule.
- The change log has one entry under `## [Unreleased]`, crediting Brian (funsutton) for the tab.
- The phone design document gains DM1 to DM14 in its decision table and R-IOS-62 to R-IOS-68 in its requirement table with the spec's text, and PR 943's own changes there are rewritten to match.
- `python3 docs/manual/check_manual.py` and `python3 -m pytest tests/compliance/ -q` pass. No em-dashes or en-dashes in the added text.

**Verification:** documentation for the files. The device checks below are each **pending** until seen, and are reported one by one.

**Execution note (advisory):** sonnet for the documents. The device checks are the controller's and JJ's. Depends on Task 11.

- [ ] **Step 1:** Write the documents and run the two checks.
- [ ] **Step 2 (controller):** After crew's whole-branch review and its one fix round, look at every picture once more on the finished revision, and re-run only the suites the fixes touched.
- [ ] **Step 3 (controller, with JJ's OK):** Put a build on JJ's phone through TestFlight's "Me" group or from the Mac.
- [ ] **Step 4 (JJ, parked, radio into a dummy load):**
  - Switch off: the same five tabs and the same Panadapter as the build before.
  - Switch on, phone in its mount: every part can be read at arm's length, and the buttons hit without looking closely.
  - The wheel and a drag on the band view feel right, with a tick each step and a bump on every tenth.
  - Slice A on one band and slice B on another: with B in view, PTT transmits on B's band. Back to A, PTT transmits on A's band.
  - With the desktop holding transmit: PTT asks first, taking it does not key, and the next tap does.
  - Locked: nothing but PTT, volume and mute answers, and holding unlocks.
- [ ] **Step 5:** Report code, integration and device evidence separately, each as passed, pending or failed. A pull request, and GitHub's one full phone run when it is marked ready, wait for JJ's word.

## Task 13: The mode button and the mode page

Added 2026-12-28, after JJ's first try on his phone: "Needs a mode button for driving mode". He approved the mockup, which is now in the mockup file beside this plan.

**Requirements:** R-IOS-65, which now reads "Band, mode, volume, mute and slices"; new decision DM15: "The slice button is two buttons. The letter opens the slices, the mode opens a page of every mode the Core offers. The six large buttons and PTT keep their sizes and places."

**Files:**
- Modify: `ios/NereusApp/Driving/DrivingRoadPage.swift` (`DrivingTopRow`: the slice button becomes two; `DrivingRoadPage.built`), `DrivingModel.swift` (a mode page, a mode control, its pick), `DrivingPickers.swift` (the mode page), `DrivingTab.swift` (shows it)
- Test: `DrivingModelTests.swift`, `DrivingTabTests.swift`, `DrivingShotTests.swift` in `ios/NereusApp/Tests/`, `ios/NereusApp/UITests/DrivingUITests.swift`
- Documents: the design beside this plan (sections 3, 5, 7, 10.2 and 12, the requirement table), `docs/architecture/2026-09-23-iphone-app-design.md` (R-IOS-65 and the decision table), `docs/manual/07-iphone-operate.md`, `CHANGELOG.md` if its entry lists the page's controls

**Interfaces:**
- Consumes: `BandSlicesModel.setMode(_:sliceId:)`, `StationCatalog.offeredModes`, `BandSlicesModel.Entry.mode`, `.modeLabel`, `.listening` and `.ownerLine`, `ModePicker.displayLabel(_:)` and `spokenLabel(_:)`, `DrivingWordPicks`, `CatalogFeed.needsNewerCoreText`.
- Produces: `DrivingModel.Page.modes`, `DrivingModel.Control.mode`, `DrivingModel.pickMode(_ id: Int)`, `DrivingModePage`. Identifiers: `drivingSlice` (kept, on the letter), `drivingMode`, `drivingModePick.<label>`.

**Acceptance:**
- The top row reads letter with arrow, mode with arrow, then the link dot, lock and Settings as now. Both buttons are 44 points high. The letter opens the slices as before; the mode opens "Mode". On the Settings page's row they do the same.
- With no slice in view the mode button reads "--" and is grayed.
- The row fits without wrapping, overlap or anything cut off at every size `DrivingShotTests` covers, with LSB, with RADE-U, with RADE2-U*, locked, and on the air. A long mode name gets smaller type; the lock, Settings, "Hold to unlock" and Stop keep their size.
- The mode page is the Band page's shape: title "Mode", Close, 3 columns upright and 4 sideways, every mode in `offeredModes` in the Core's order, the slice's lit, RADE2 names with the Modes tab's mark and spoken words. The usual 14 fit an iPhone 402 points wide without scrolling, upright and sideways. With more, or on a small phone, it scrolls as the Band page does.
- A tap on a mode sends one `dspMode` write for the slice in view and for no other, also when that slice is on another pan than the toolbar's or is not the one with transmit, and closes the page as a band pick does. A tap on the lit mode writes nothing and closes.
- Nothing here sends `tx.key`, moves transmit or changes the active slice beyond what is in view.
- The mode button is grayed while this phone transmits, while transmit is moving, locked, or without a link; a tap on it while locked shakes the unlock button. A slice this phone only listens to: the button is grayed or its page is grayed with the owner's line, whichever the Band button does today. If this phone goes on the air by VOX with the page open, the page closes as Band's does.
- A Core that offers no modes: the page says `CatalogFeed.needsNewerCoreText` and nothing can be tapped.
- If the Core refuses the mode, the road page shows the refusal where a refused step or band shows it today.
- VoiceOver: the letter says "Slice A", hint "Opens the slices"; the mode says "Mode, LSB", hint "Opens the modes", with the locked words when locked.
- With Driving Mode off nothing changes.
- Documents say the same as the app, in plain words, American spelling, no em-dashes or en-dashes.

**Verification:** ordinary feature. Unit tests for the writes and the gates; one UI test that opens the page, picks a mode and sees the button read it; pictures. Suites: `DrivingModelTests`, `DrivingTabTests`, `DrivingRoadLayoutTests`, `DrivingUITests`. Hand check on JJ's phone stays pending.

**Execution note (advisory):** opus. It keys nothing and does not touch `DrivingTransmit`, `TransmitModel` or `PttController`. Depends on Task 12.

- [ ] **Step 1:** Write the tests for the write, the gates and the refusal.
- [ ] **Step 2:** Build the two buttons and the page.
- [ ] **Step 3:** Pictures at every size, looked at.
- [ ] **Step 4:** The documents.
