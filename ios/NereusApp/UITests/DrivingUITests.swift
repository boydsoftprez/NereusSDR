// NereusSDR for iOS: the Driving tab under a finger: a tap on a level changes nothing, a drag moves it, PTT keys and unkeys
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import XCTest

final class DrivingUITests: XCTestCase {
    override func setUp() {
        continueAfterFailure = false
    }

    @MainActor
    func testLevelsMoveByTheDragAndPttKeys() throws {
        let app = launch()
        let tab = app.otherElements["Sections"].buttons["Driving"]
        XCTAssertTrue(tab.waitForExistence(timeout: 30))
        // Behind the Panadapter this tab's PTT would lie over the band's.
        XCTAssertTrue(app.buttons["ptt"].waitForExistence(timeout: 10))
        XCTAssertFalse(app.buttons["drivingPtt"].exists, "the hidden tab's PTT lies over the band's")
        tab.tap()
        XCTAssertTrue(app.buttons["drivingTuneUp"].waitForExistence(timeout: 10), "the road page did not open")
        app.buttons["drivingSettings"].tap()

        // AGC-T, from the fixture's -80.
        let level = app.descendants(matching: .any)["drivingAgc"]
        XCTAssertTrue(level.waitForExistence(timeout: 10))
        XCTAssertTrue(waitUntil { level.value as? String == "-80" }, "AGC-T reads \(String(describing: level.value))")
        // A tap at the far end is not a jump there.
        level.coordinate(withNormalizedOffset: CGVector(dx: 0.95, dy: 0.5)).tap()
        Thread.sleep(forTimeInterval: 0.5)
        XCTAssertEqual(level.value as? String, "-80", "a tap on the bar changed the level")
        app.buttons["drivingAgcDown"].tap()
        XCTAssertTrue(waitUntil { level.value as? String == "-85" }, "− did not take 5 off: \(String(describing: level.value))")
        // A drag moves it by the drag's length, not to the finger: from the
        // bar's right end to its middle it falls, by less than half the range.
        let before = try XCTUnwrap(Double(level.value as? String ?? ""))
        level.coordinate(withNormalizedOffset: CGVector(dx: 0.95, dy: 0.5))
            .press(forDuration: 0.1, thenDragTo: level.coordinate(withNormalizedOffset: CGVector(dx: 0.65, dy: 0.5)))
        XCTAssertTrue(waitUntil {
            guard let now = Double(level.value as? String ?? "") else {
                return false
            }
            return now < before - 5 && now > before - 80
        }, "a drag left did not lower AGC-T from \(before) by its length: \(String(describing: level.value))")

        // A swipe across PTT never keys, and a tap keys.
        let ptt = app.buttons["drivingPtt"]
        XCTAssertTrue(waitUntil { ptt.isEnabled }, "PTT is not usable: the fixture's link is not up")
        ptt.coordinate(withNormalizedOffset: CGVector(dx: 0.2, dy: 0.5))
            .press(forDuration: 0.1, thenDragTo: ptt.coordinate(withNormalizedOffset: CGVector(dx: 0.8, dy: 0.5)))
        Thread.sleep(forTimeInterval: 0.5)
        XCTAssertFalse(ptt.isSelected, "a swipe across PTT keyed")
        ptt.coordinate(withNormalizedOffset: CGVector(dx: 0.03, dy: 0.5)).tap()
        XCTAssertTrue(waitUntil { ptt.isSelected }, "a tap at the end of PTT did not key")
        XCTAssertTrue(app.buttons["txPill"].exists, "the TX pill does not show")
        ptt.tap()
        XCTAssertTrue(waitUntil { !ptt.isSelected }, "a second tap did not unkey")

        // Back on the Panadapter the bar goes again.
        app.otherElements["Sections"].buttons["Panadapter"].tap()
        XCTAssertTrue(waitUntil { !app.buttons["drivingPtt"].exists }, "PTT stayed after its tab was left")
        app.otherElements["Sections"].buttons["Driving"].tap()
        XCTAssertTrue(ptt.waitForExistence(timeout: 10), "PTT did not come back with its tab")

        keepPicture(of: app, "driving")
        if let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty {
            try app.screenshot().pngRepresentation.write(to: URL(fileURLWithPath: directory)
                .appendingPathComponent("driving-app.png"))
        }
    }

    /// A busy phone hands over a touch and its lift with no move between.
    @MainActor
    func testADragEndsAtTheLiftWithoutItsMoves() {
        let app = launch("-NereusDropTouchMoves")
        app.otherElements["Sections"].buttons["Driving"].tap()
        app.buttons["drivingSettings"].tap()
        let level = app.descendants(matching: .any)["drivingAgc"]
        XCTAssertTrue(level.waitForExistence(timeout: 10))
        XCTAssertTrue(waitUntil { level.value as? String == "-80" }, "AGC-T reads \(String(describing: level.value))")
        level.coordinate(withNormalizedOffset: CGVector(dx: 0.2, dy: 0.5))
            .press(forDuration: 0.1, thenDragTo: level.coordinate(withNormalizedOffset: CGVector(dx: 0.7, dy: 0.5)))
        // The bar is -160 to 2, so half of it from -80 is about 1.
        XCTAssertTrue(waitUntil { Double(level.value as? String ?? "").map { $0 > -20 } ?? false },
                      "the drag stopped short of the lift: \(String(describing: level.value))")
    }

    /// The wheel under a real finger: it tunes by whole steps, and Done closes
    /// it. A busy Mac needs more than the wheel's 4 seconds from one touch to
    /// the next, so it stays open here; DrivingModelTests has the 4 seconds.
    @MainActor
    func testTheWheelTunesByWholeSteps() throws {
        let app = launch("-NereusWheelStays")
        app.otherElements["Sections"].buttons["Driving"].tap()
        let frequency = app.buttons["drivingFrequency"]
        XCTAssertTrue(frequency.waitForExistence(timeout: 10))
        XCTAssertTrue(waitUntil { frequency.isEnabled }, "the frequency does not open the wheel")
        func hertz() -> Int { self.hertz(app) }
        XCTAssertEqual(hertz(), 7_236_400)
        let ptt = app.buttons["drivingPtt"].frame
        frequency.tap()
        let wheel = app.descendants(matching: .any)["drivingWheel"]
        XCTAssertTrue(wheel.waitForExistence(timeout: 5), "the wheel did not open")
        XCTAssertEqual(app.buttons["drivingPtt"].frame, ptt)
        XCTAssertFalse(app.buttons["drivingTuneUp"].exists)

        // Rolled left and held still at the end, so it does not coast: the
        // fixture's step is 100 Hz and a notch 24 points.
        let from = wheel.coordinate(withNormalizedOffset: CGVector(dx: 0.8, dy: 0.5))
        from.press(forDuration: 0.05, thenDragTo: from.withOffset(CGVector(dx: -130, dy: 0)), withVelocity: .slow,
                   thenHoldForDuration: 0.4)
        XCTAssertTrue(waitUntil(timeout: 3) { hertz() > 7_236_400 }, "the wheel did not tune up")
        let up = hertz()
        XCTAssertEqual(up % 100, 0, "not a whole step: \(up)")
        XCTAssertTrue((4...6).contains((up - 7_236_400) / 100), "130 points made \((up - 7_236_400) / 100) steps")
        if let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty {
            try app.screenshot().pngRepresentation.write(to: URL(fileURLWithPath: directory)
                .appendingPathComponent("wheel-app.png"))
        }
        app.buttons["drivingWheelDone"].tap()
        XCTAssertTrue(app.buttons["drivingTuneUp"].waitForExistence(timeout: 3), "Done did not close the wheel")
        XCTAssertEqual(hertz(), up)
    }

    /// The band, slice and step pages under a finger: each opens, takes a pick and goes back.
    @MainActor
    func testTheBandSliceAndStepPages() throws {
        // The fixture's Core takes a slice and a step, and answers a band and a new slice with what was asked.
        // The wheel stays open for as long as a busy Mac takes to find Step and Done.
        let app = launch("-NereusBandSelectFixture", "-NereusTwoPansFixture", "-NereusWheelStays")
        app.otherElements["Sections"].buttons["Driving"].tap()
        let band = app.buttons["drivingBandButton"]
        XCTAssertTrue(band.waitForExistence(timeout: 10))
        XCTAssertTrue(waitUntil { band.isEnabled }, "Band is grayed")
        let note = app.staticTexts["drivingNote"]
        band.tap()
        let twenty = app.buttons["drivingBandPick.20"]
        XCTAssertTrue(twenty.waitForExistence(timeout: 5), "the band page did not open")
        XCTAssertFalse(app.buttons["drivingPtt"].exists)
        twenty.tap()
        XCTAssertTrue(band.waitForExistence(timeout: 5), "a band did not close its page")
        XCTAssertTrue(note.waitForExistence(timeout: 5), "the Core's answer does not show")
        XCTAssertEqual(note.label, "UI fixture: slice.selectBand sliceId 0 band 5")
        note.tap()
        XCTAssertTrue(waitUntil { !note.exists }, "a tap did not close the words")

        let slices = app.buttons["drivingSlice"]
        let frequency = app.buttons["drivingFrequency"]
        slices.tap()
        let second = app.buttons["drivingSlicePick.B"]
        XCTAssertTrue(second.waitForExistence(timeout: 5), "the slice page did not open")
        XCTAssertTrue(app.buttons["drivingSlicePick.A"].isSelected && !second.isSelected)
        second.tap()
        XCTAssertTrue(frequency.waitForExistence(timeout: 5), "a slice did not close its page")
        XCTAssertTrue(waitUntil { frequency.value as? String == "7.213.000" }, "slice B is not in view")
        slices.tap()
        let new = app.buttons["drivingNewSlice"]
        XCTAssertTrue(new.waitForExistence(timeout: 5))
        XCTAssertTrue(second.isSelected)
        new.tap()
        XCTAssertTrue(note.waitForExistence(timeout: 5), "the Core's answer does not show")
        XCTAssertEqual(note.label, "UI fixture: addSliceOnPan panId pan-0")
        XCTAssertTrue(new.isEnabled, "the page did not stay as it was")
        app.buttons["drivingSlicePick.A"].tap()
        XCTAssertTrue(waitUntil { frequency.exists && frequency.value as? String == "7.236.400" }, "slice A is not in view")

        XCTAssertTrue(waitUntil { frequency.isEnabled }, "the frequency does not open the wheel")
        frequency.tap()
        let step = app.buttons["drivingWheelStep"]
        if !step.waitForExistence(timeout: 3) {
            keepPicture(of: app, "driving-wheel-did-not-open")
            XCTFail("the wheel did not open: the frequency \(frequency.isEnabled ? "takes" : "does not take") a tap, "
                    + "\(app.buttons["drivingTuneUp"].exists ? "the six buttons stand" : "the six buttons are gone"), "
                    + "\(note.exists ? "words show" : "no words show")")
        }
        step.tap()
        let kilohertz = app.buttons["drivingStepPick.1000"]
        XCTAssertTrue(kilohertz.waitForExistence(timeout: 5), "the step page did not open")
        kilohertz.tap()
        XCTAssertTrue(step.waitForExistence(timeout: 3), "a step did not go back to the wheel")
        XCTAssertTrue(waitUntil(timeout: 3) { step.value as? String == "1 kHz" }, "the step did not change")
        app.buttons["drivingWheelDone"].tap()
        XCTAssertTrue(app.buttons["drivingTuneUp"].waitForExistence(timeout: 3))
        XCTAssertFalse(app.buttons["txPill"].exists, "something keyed")

        // Settings, and the slice page over it, each back to where it was opened.
        app.buttons["drivingSettings"].tap()
        let done = app.buttons["drivingDone"]
        XCTAssertTrue(done.waitForExistence(timeout: 5), "Settings did not open")
        slices.tap()
        XCTAssertTrue(app.buttons["drivingPageClose"].waitForExistence(timeout: 5), "the slice page did not open")
        app.buttons["drivingPageClose"].tap()
        XCTAssertTrue(done.waitForExistence(timeout: 5), "the slice page did not close to Settings")
        done.tap()
        XCTAssertTrue(app.buttons["drivingTuneUp"].waitForExistence(timeout: 5), "Done did not close Settings")
        XCTAssertEqual(keys(app), "none", "something keyed")
    }

    /// The mode page under a finger: a mode closes it, and the button reads it.
    @MainActor
    func testTheModePage() {
        let app = launch()
        app.otherElements["Sections"].buttons["Driving"].tap()
        let mode = app.buttons["drivingMode"]
        XCTAssertTrue(mode.waitForExistence(timeout: 10))
        XCTAssertTrue(waitUntil { mode.isEnabled }, "the mode button is grayed")
        XCTAssertEqual(mode.label, "Mode, LSB")
        XCTAssertEqual(app.buttons["drivingSlice"].label, "Slice A")
        mode.tap()
        let usb = app.buttons["drivingModePick.USB"]
        XCTAssertTrue(usb.waitForExistence(timeout: 5), "the mode page did not open")
        XCTAssertTrue(app.buttons["drivingModePick.LSB"].isSelected && !usb.isSelected)
        XCTAssertFalse(app.buttons["drivingPtt"].exists)
        usb.tap()
        XCTAssertTrue(mode.waitForExistence(timeout: 5), "a mode did not close its page")
        XCTAssertTrue(waitUntil { mode.label == "Mode, USB" }, "the button reads \(mode.label)")
        mode.tap()
        XCTAssertTrue(usb.waitForExistence(timeout: 5))
        XCTAssertTrue(usb.isSelected)
        app.buttons["drivingPageClose"].tap()
        XCTAssertTrue(app.buttons["drivingTuneUp"].waitForExistence(timeout: 5), "Close did not close the page")
        XCTAssertEqual(mode.label, "Mode, USB")
        XCTAssertEqual(keys(app), "none", "something keyed")
    }

    /// Locked, only PTT, volume, mute and "Hold to unlock" answer a finger.
    @MainActor
    func testTheLockLeavesOnlyPttVolumeAndMute() {
        let app = launch()
        app.otherElements["Sections"].buttons["Driving"].tap()
        let band = app.buttons["drivingBandButton"]
        XCTAssertTrue(band.waitForExistence(timeout: 10))
        XCTAssertTrue(waitUntil { band.isEnabled && app.buttons["drivingFrequency"].isEnabled }, "the page is grayed")
        // A place on the screen: once locked, the button itself is gone.
        let settings = app.buttons["drivingSettings"].frame
        app.buttons["drivingLock"].tap()
        let unlock = app.buttons["drivingUnlock"]
        XCTAssertTrue(unlock.waitForExistence(timeout: 5), "one tap did not lock")
        XCTAssertFalse(app.buttons["drivingSettings"].exists || app.buttons["drivingLock"].exists)

        func expectNothingMoved(_ after: String) {
            Thread.sleep(forTimeInterval: 0.3)
            XCTAssertEqual(hertz(app), 7_236_400, "\(after) tuned")
            XCTAssertTrue(app.buttons["drivingTuneUp"].exists, "\(after) opened the wheel")
            for id in ["drivingWheel", "drivingPageClose", "drivingDone"] {
                XCTAssertFalse(app.descendants(matching: .any)[id].exists, "\(after) opened a page: \(id)")
            }
            XCTAssertTrue(app.otherElements["Sections"].buttons["Driving"].isSelected, "\(after) left the tab")
            XCTAssertTrue(unlock.exists, "\(after) unlocked")
        }
        for id in ["drivingFrequency", "drivingBand", "drivingTuneDown", "drivingBandButton", "drivingTuneUp", "drivingSlice", "drivingMode"] {
            // By kind: a grayed button's own text answers to its identifier too.
            center(id == "drivingBand" ? app.descendants(matching: .any)[id] : app.buttons[id]).tap()
            expectNothingMoved("a tap on \(id)")
        }
        let picture = center(app.descendants(matching: .any)["drivingBand"])
        picture.press(forDuration: 0.05, thenDragTo: picture.withOffset(CGVector(dx: -120, dy: 0)))
        expectNothingMoved("a drag on the band view")
        center(app.buttons["drivingTuneUp"]).press(forDuration: 0.9)
        expectNothingMoved("a held arrow")
        // Where Settings was; "Hold to unlock" is there now, and a tap is no hold.
        app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: settings.midX, dy: settings.midY)).tap()
        expectNothingMoved("a tap where Settings was")
        for tab in ["Panadapter", "Modes", "Tools", "Radio", "Setup"] {
            center(app.otherElements["Sections"].buttons[tab]).tap()
            expectNothingMoved("a tap on \(tab)")
        }
        XCTAssertEqual(keys(app), "none", "a blocked tap keyed")

        let mute = app.buttons["drivingMute"]
        XCTAssertEqual(mute.value as? String, "Volume 37")
        app.buttons["drivingVolumeUp"].tap()
        // To the next whole five.
        XCTAssertTrue(waitUntil { mute.value as? String == "Volume 40" }, "volume up: \(String(describing: mute.value))")
        mute.tap()
        XCTAssertTrue(waitUntil { mute.label == "Muted" }, "mute did not mute")
        mute.tap()
        XCTAssertTrue(waitUntil { mute.label == "Mute" }, "mute did not unmute")

        let ptt = app.buttons["drivingPtt"]
        ptt.tap()
        XCTAssertTrue(waitUntil { ptt.isSelected && self.keys(app) == "tx.key" }, "PTT did not key once: \(keys(app))")
        ptt.tap()
        XCTAssertTrue(waitUntil { !ptt.isSelected && self.keys(app) == "tx.key,tx.unkey" },
                      "PTT did not unkey once: \(keys(app))")
        XCTAssertTrue(unlock.waitForExistence(timeout: 5), "keying unlocked the page")

        // Let go early, then slid off before it filled: both leave it locked.
        let hold = center(unlock)
        hold.press(forDuration: 0.5)
        expectNothingMoved("a hold of half a second")
        hold.press(forDuration: 0.1, thenDragTo: hold.withOffset(CGVector(dx: 0, dy: 45)), withVelocity: .fast,
                   thenHoldForDuration: 1.2)
        expectNothingMoved("a finger that slid off")
        hold.press(forDuration: 1.2)
        XCTAssertTrue(app.buttons["drivingLock"].waitForExistence(timeout: 5), "a whole hold did not unlock")
        app.buttons["drivingTuneUp"].tap()
        XCTAssertTrue(waitUntil { self.hertz(app) == 7_236_500 }, "unlocked, an arrow does not tune")
        XCTAssertEqual(keys(app), "tx.key,tx.unkey")
    }

    /// Held, PTT becomes VOX's button and keys nothing; held again it is PTT,
    /// and a tap keys. A long press while on the air takes the radio off it.
    @MainActor
    func testHoldingPttTurnsItIntoVoxAndBack() {
        let app = launch()
        app.otherElements["Sections"].buttons["Driving"].tap()
        let ptt = app.buttons["drivingPtt"]
        XCTAssertTrue(ptt.waitForExistence(timeout: 10))
        func says(_ start: String) -> Bool { (ptt.value as? String)?.hasPrefix(start) == true }
        XCTAssertTrue(waitUntil { says("PTT, Tap") }, "\(String(describing: ptt.value))")
        let frame = ptt.frame
        let finger = center(ptt)
        finger.press(forDuration: 1.3)
        XCTAssertTrue(waitUntil { says("VOX, Off") }, "a hold did not switch: \(String(describing: ptt.value))")
        XCTAssertEqual(ptt.frame, frame)
        keepPicture(of: app, "driving-vox-off")
        // Slid off before it filled: nothing.
        finger.press(forDuration: 0.1, thenDragTo: finger.withOffset(CGVector(dx: 0, dy: -frame.height)), withVelocity: .fast,
                     thenHoldForDuration: 1.2)
        XCTAssertTrue(says("VOX, Off"), "\(String(describing: ptt.value))")
        finger.press(forDuration: 1.3)
        XCTAssertTrue(waitUntil { says("PTT, Tap") }, "a second hold did not switch back: \(String(describing: ptt.value))")
        XCTAssertEqual(keys(app), "none", "a hold keyed")
        ptt.tap()
        XCTAssertTrue(waitUntil { ptt.isSelected && self.keys(app) == "tx.key" }, "PTT did not key: \(keys(app))")
        finger.press(forDuration: 1.3)
        XCTAssertTrue(waitUntil { self.keys(app) == "tx.key,tx.unkey" && says("PTT, Tap") },
                      "a long press on the air: \(keys(app)), \(String(describing: ptt.value))")
    }

    /// Held, an arrow and a volume button repeat until the finger lifts. With
    /// no band picture the band view follows a drag by whole steps, and a tap
    /// on it does nothing.
    @MainActor
    func testHeldButtonsRepeatAndTheBandViewTunes() {
        let app = launch()
        app.otherElements["Sections"].buttons["Driving"].tap()
        let up = app.buttons["drivingTuneUp"]
        XCTAssertTrue(up.waitForExistence(timeout: 10))
        XCTAssertTrue(waitUntil { up.isEnabled }, "the arrows are grayed")
        XCTAssertEqual(hertz(app), 7_236_400)
        center(up).press(forDuration: 1.5)
        let held = hertz(app)
        XCTAssertEqual(held % 100, 0)
        // One as it lands, then one each 0.13 s after half a second; fewer on a busy Mac.
        XCTAssertTrue((3...11).contains((held - 7_236_400) / 100), "a hold of 1.5 s made \((held - 7_236_400) / 100) steps")
        Thread.sleep(forTimeInterval: 0.6)
        XCTAssertEqual(hertz(app), held, "the arrow went on after the finger lifted")

        func volume() -> Int { Int(app.buttons["drivingVolumeUp"].value as? String ?? "") ?? -1 }
        XCTAssertEqual(volume(), 37)
        center(app.buttons["drivingVolumeUp"]).press(forDuration: 1.2)
        let louder = volume()
        XCTAssertTrue(louder.isMultiple(of: 5) && louder >= 50, "volume held up: \(louder)")
        Thread.sleep(forTimeInterval: 0.6)
        XCTAssertEqual(volume(), louder, "the volume went on after the finger lifted")

        // The fixture sends no band picture; the words over it must let a finger through.
        let picture = app.descendants(matching: .any)["drivingBand"]
        XCTAssertTrue(waitUntil { (picture.value as? String ?? "").hasSuffix("No band picture from the Core.") },
                      "the band view reads \(String(describing: picture.value))")
        let width = Double(picture.frame.width)
        let from = center(picture)
        from.press(forDuration: 0.05, thenDragTo: from.withOffset(CGVector(dx: -100, dy: 0)))
        // The view is 50 kHz wide, and dragging left tunes up.
        let dragged = Double(held) + 100 / width * 50_000
        XCTAssertTrue(waitUntil(timeout: 3) { abs(Double(self.hertz(app)) - dragged) <= 200 },
                      "a drag of 100 points went from \(held) to \(hertz(app)), not \(dragged)")
        let before = hertz(app)
        XCTAssertEqual(before % 100, 0)
        picture.coordinate(withNormalizedOffset: CGVector(dx: 0.25, dy: 0.5)).tap()
        Thread.sleep(forTimeInterval: 0.6)
        XCTAssertEqual(hertz(app), before, "a tap tuned with no picture to aim at")
        XCTAssertEqual(keys(app), "none", "something keyed")
    }

    /// Setup's switch, with no launch argument: that would win over the switch.
    @MainActor
    func testTheSwitchInSetupAddsAndRemovesTheTab() {
        let app = XCUIApplication()
        app.launchArguments = ["-NereusShowBand"]
        app.launchFresh()
        let tabs = app.otherElements["Sections"]
        XCTAssertTrue(tabs.waitForExistence(timeout: 30))
        tabs.buttons["Setup"].tap()
        app.buttons["General"].tap()
        let navigation = app.buttons["Navigation"]
        XCTAssertTrue(navigation.waitForExistence(timeout: 10))
        navigation.tap()
        let on = app.switches["drivingMode"]
        XCTAssertTrue(on.waitForExistence(timeout: 10), "Navigation has no Driving Mode switch")
        // The simulator keeps the switch for the tests after this one: off, however this ends.
        addTeardownBlock { @MainActor in
            if on.exists, on.value as? String == "1" {
                Self.flip(on)
            }
        }
        func titles() -> [String] { tabs.buttons.allElementsBoundByIndex.map(\.label) }
        let five = ["Panadapter", "Modes", "Tools", "Radio", "Setup"]
        XCTAssertEqual(on.value as? String, "0", "Driving Mode is on from the start")
        XCTAssertEqual(titles(), five)
        Self.flip(on)
        XCTAssertTrue(waitUntil { titles() == ["Panadapter", "Driving", "Modes", "Tools", "Radio", "Setup"] }, "on: \(titles())")
        XCTAssertTrue(tabs.buttons["Setup"].isSelected)
        Self.flip(on)
        XCTAssertTrue(waitUntil { titles() == five }, "off: \(titles())")
        XCTAssertEqual(on.value as? String, "0")
    }

    /// A switch takes its tap on the track at the row's end.
    @MainActor
    private static func flip(_ row: XCUIElement) {
        row.coordinate(withNormalizedOffset: CGVector(dx: 1, dy: 0.5)).withOffset(CGVector(dx: -25, dy: 0)).tap()
    }

    @MainActor
    private func hertz(_ app: XCUIApplication) -> Int {
        Int((app.buttons["drivingFrequency"].value as? String ?? "").replacingOccurrences(of: ".", with: "")) ?? 0
    }

    @MainActor
    private func keepPicture(of app: XCUIApplication, _ name: String) {
        let shot = XCTAttachment(screenshot: app.screenshot())
        shot.name = name
        shot.lifetime = .keepAlways
        add(shot)
    }

    /// Every key and unkey the fixture's Core got, in order.
    @MainActor
    private func keys(_ app: XCUIApplication) -> String {
        app.staticTexts["pttKeyLog"].label
    }

    /// A finger's place on an element, grayed or not.
    @MainActor
    private func center(_ element: XCUIElement) -> XCUICoordinate {
        element.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
    }

    @MainActor
    private func launch(_ arguments: String...) -> XCUIApplication {
        let app = XCUIApplication()
        app.launchArguments = ["-NereusShowBand", "-NereusFlagsOnBand", "-NereusKeyedFixture",
                               // Driving Mode on, as Setup would.
                               "-phone.driving.enabled", "YES"] + arguments
        let root = URL(fileURLWithPath: #filePath)
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent()
        app.launchEnvironment["NEREUS_UITEST_CATALOGUE"] = root
            .appendingPathComponent("tests/data/link/v1/sessions/catalog-anan-g2.json").path
        app.launchFresh()
        return app
    }

    @MainActor
    private func waitUntil(timeout: TimeInterval = 10, _ condition: () -> Bool) -> Bool {
        let deadline = Date().addingTimeInterval(timeout)
        while Date() < deadline {
            if condition() {
                return true
            }
            Thread.sleep(forTimeInterval: 0.1)
        }
        return condition()
    }
}
