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

        let shot = XCTAttachment(screenshot: app.screenshot())
        shot.name = "driving"
        shot.lifetime = .keepAlways
        add(shot)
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

    /// The wheel under a real finger: it tunes by whole steps, and Done closes it.
    @MainActor
    func testTheWheelTunesByWholeSteps() throws {
        let app = launch()
        app.otherElements["Sections"].buttons["Driving"].tap()
        let frequency = app.buttons["drivingFrequency"]
        XCTAssertTrue(frequency.waitForExistence(timeout: 10))
        XCTAssertTrue(waitUntil { frequency.isEnabled }, "the frequency does not open the wheel")
        func hertz() -> Int {
            Int((frequency.value as? String ?? "").replacingOccurrences(of: ".", with: "")) ?? 0
        }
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
        let app = launch("-NereusBandSelectFixture", "-NereusTwoPansFixture")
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

        frequency.tap()
        let step = app.buttons["drivingWheelStep"]
        XCTAssertTrue(step.waitForExistence(timeout: 3), "the wheel did not open")
        step.tap()
        let kilohertz = app.buttons["drivingStepPick.1000"]
        XCTAssertTrue(kilohertz.waitForExistence(timeout: 5), "the step page did not open")
        kilohertz.tap()
        XCTAssertTrue(step.waitForExistence(timeout: 3), "a step did not go back to the wheel")
        XCTAssertTrue(waitUntil(timeout: 3) { step.value as? String == "1 kHz" }, "the step did not change")
        app.buttons["drivingWheelDone"].tap()
        XCTAssertTrue(app.buttons["drivingTuneUp"].waitForExistence(timeout: 3))
        XCTAssertFalse(app.buttons["txPill"].exists, "something keyed")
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
