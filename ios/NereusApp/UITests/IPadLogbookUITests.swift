// NereusSDR for iOS: a keyboard in the iPad's Log panel and card: Return, Escape and Tab stay in the form, and PTT and the frequency stay as they were
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import XCTest

// UI tests drive the running app through XCUIApplication, which only
// XCTest provides; swift-testing has no UI testing.
//
// The fixture has no Core: slice A on 7.2364 MHz, an invented log, and a
// record of every ask to key.
final class IPadLogbookUITests: XCTestCase {
    override func setUp() {
        continueAfterFailure = false
    }

    override func tearDown() async throws {
        await MainActor.run { XCUIDevice.shared.orientation = .portrait }
    }

    @MainActor
    func testTheKeysInThePanelBesideTheBand() throws {
        let app = try launch(.landscapeLeft, column: true)
        let before = standing(app)
        try save("panel-idle")
        log(app).tap()
        waitUntil("LOG did not put the callsign in typing") { self.types(app, "entry.call") }
        Thread.sleep(forTimeInterval: 1)
        try save("panel-typing")
        XCTAssertFalse(element(app, "logCard").exists, "the card opened beside the panel")
        let call = app.textFields["entry.call"]
        XCTAssertGreaterThanOrEqual(call.frame.minY, element(app, "appletColumn").frame.minY, "the callsign is out of sight")
        try keys(app, before: before, name: "panel")
        assertSame(app, before)
    }

    @MainActor
    func testTheKeysInTheCardWithTheColumnHidden() throws {
        try card(.landscapeLeft, name: "card-hidden")
    }

    @MainActor
    func testTheKeysInTheCardUpright() throws {
        try card(.portrait, name: "card-upright")
    }

    /// Turned with the card open, the transmit meters keep beside it.
    @MainActor
    func testTheMetersKeepOffTheCardAsTheIPadIsTurned() throws {
        let app = try launch(.landscapeLeft, column: false, keyed: true)
        element(app, "ptt").tap()
        let gauges = element(app, "keyedGauges"), card = element(app, "logCard")
        XCTAssertTrue(gauges.waitForExistence(timeout: 10), "PTT did not key")
        log(app).tap()
        XCTAssertTrue(card.waitForExistence(timeout: 10), "LOG did not open the card")
        for (way, name) in [(UIDeviceOrientation.portrait, "upright"), (.landscapeLeft, "sideways")] {
            XCUIDevice.shared.orientation = way
            waitUntil("the iPad did not turn") { (app.frame.height > app.frame.width) == (way == .portrait) }
            Thread.sleep(forTimeInterval: 2)
            try save("card-keyed-turned-\(name)")
            XCTAssertTrue(card.exists && gauges.exists, name)
            XCTAssertFalse(card.frame.intersects(gauges.frame), "\(name): the card \(card.frame) is on the meters \(gauges.frame)")
        }
    }

    /// With no field in typing the app has no keys of its own, PTT's among them: as it was.
    @MainActor
    func testWithNoFieldInTypingTheKeysDoWhatTheyDidBefore() throws {
        let app = try launch(.landscapeLeft, column: true)
        let before = standing(app)
        pressEscape(app)
        // Not Tab: iPadOS itself takes it to the screen's first text field.
        for key in [" ", "t", "p", XCUIKeyboardKey.upArrow.rawValue, XCUIKeyboardKey.leftArrow.rawValue] {
            app.typeKey(key, modifierFlags: [])
        }
        Thread.sleep(forTimeInterval: 0.5)
        assertSame(app, before)
        element(app, "ptt").tap()
        waitUntil("PTT does not ask to key any more") { self.element(app, "pttKeyLog").label.hasPrefix("tap") }
    }

    // MARK: The same keys in both

    @MainActor
    private func card(_ way: UIDeviceOrientation, name: String) throws {
        let app = try launch(way, column: false)
        let before = standing(app)
        log(app).tap()
        let card = element(app, "logCard")
        XCTAssertTrue(card.waitForExistence(timeout: 10), "LOG did not open the card")
        waitUntil("the callsign is not in typing") { self.types(app, "entry.call") }
        Thread.sleep(forTimeInterval: 1)
        try save("\(name)-typing")
        XCTAssertFalse(card.frame.intersects(before.ptt), "the card \(card.frame) is on PTT \(before.ptt)")
        let flag = element(app, "flagA").frame
        XCTAssertFalse(card.frame.intersects(flag), "the card \(card.frame) is on the frequency \(flag)")
        if app.keyboards.firstMatch.exists {
            XCTAssertLessThanOrEqual(card.frame.maxY, app.keyboards.firstMatch.frame.minY + 1, "the card is under the keyboard")
        }
        // A tap on the card's own ground is not the band's.
        card.coordinate(withNormalizedOffset: CGVector(dx: 0.02, dy: 0.5)).tap()
        try keys(app, before: before, name: name)
        pressEscape(app)
        XCTAssertTrue(card.waitForNonExistence(timeout: 10), "Escape with nothing typed did not close the card")
        Thread.sleep(forTimeInterval: 1)
        assertSame(app, before)
        log(app).tap()
        XCTAssertTrue(card.waitForExistence(timeout: 10))
        app.buttons["entry.close"].tap()
        XCTAssertTrue(card.waitForNonExistence(timeout: 10), "Close did not close the card")
        assertSame(app, before)
    }

    /// Return, Escape and Tab, with the typing in the callsign; it ends there with nothing typed.
    @MainActor
    private func keys(_ app: XCUIApplication, before: Standing, name: String) throws {
        // The keys that key a radio or tune it elsewhere are only letters here.
        let call = app.textFields["entry.call"]
        // The choice of radio opens and closes with the typing where it was.
        app.buttons["entry.radio"].tap()
        let other = app.buttons["entry.otherRadio"]
        XCTAssertTrue(other.waitForExistence(timeout: 10))
        waitUntil("the choice of radio is out of sight") { other.isHittable }
        XCTAssertTrue(types(app, "entry.call"), "the choice of radio took the typing")
        try save("\(name)-radio")
        app.buttons["entry.radio"].tap()
        XCTAssertTrue(other.waitForNonExistence(timeout: 10))
        app.typeText("n0qrd t")
        XCTAssertEqual((call.value as? String)?.uppercased(), "N0QRD T")
        app.typeKey(XCUIKeyboardKey.upArrow.rawValue, modifierFlags: [])
        app.typeKey(XCUIKeyboardKey.leftArrow.rawValue, modifierFlags: [])
        assertSame(app, before)
        pressEscape(app)
        waitUntil("Escape did not clear") { (call.value as? String ?? "").isEmpty }
        XCTAssertTrue(types(app, "entry.call"))
        // Round the fields and back.
        for id in ["entry.sent", "entry.received", "entry.name", "entry.grid", "entry.reference", "entry.note", "entry.call"] {
            app.typeKey(XCUIKeyboardKey.tab.rawValue, modifierFlags: [])
            waitUntil("Tab did not go to \(id)") { self.types(app, id) }
        }
        app.typeKey(XCUIKeyboardKey.tab.rawValue, modifierFlags: .shift)
        waitUntil("Shift and Tab did not go back") { self.types(app, "entry.note") }
        app.typeKey(XCUIKeyboardKey.tab.rawValue, modifierFlags: [])
        waitUntil("Tab left the form") { self.types(app, "entry.call") }
        app.typeText("t8xx")
        Thread.sleep(forTimeInterval: 0.6)
        try save("\(name)-filled")
        app.typeText("\n")
        let logged = element(app, "entry.logged")
        XCTAssertTrue(logged.waitForExistence(timeout: 10), "Return did not log")
        XCTAssertTrue(logged.isHittable, "what was logged is out of sight")
        XCTAssertTrue(logged.label.hasPrefix("Logged T8XX on 40m"), logged.label)
        XCTAssertFalse(element(app, "entry.problem").exists, "Return logged twice")
        XCTAssertTrue((call.value as? String ?? "").isEmpty)
        waitUntil("the next callsign cannot be typed at once") { self.types(app, "entry.call") }
        try save("\(name)-logged")
        assertSame(app, before)
    }

    // MARK: Helpers

    /// Command and period, which iPadOS gives an app as Escape. A simulator
    /// is sent nothing at all for the Escape and Return keys' own names.
    @MainActor
    private func pressEscape(_ app: XCUIApplication) {
        app.typeKey(".", modifierFlags: .command)
    }

    private struct Standing {
        let ptt: CGRect
        let flag: String
        let surface: CGRect
    }

    @MainActor
    private func standing(_ app: XCUIApplication) -> Standing {
        Standing(ptt: bandPtt(app), flag: element(app, "flagA").label, surface: element(app, "bandSurface").frame)
    }

    /// Nothing asked to key, the frequency is the same, and PTT and the band have not moved.
    @MainActor
    private func assertSame(_ app: XCUIApplication, _ before: Standing, file: StaticString = #filePath, line: UInt = #line) {
        XCTAssertEqual(element(app, "pttKeyLog").label, "none", "something asked to key", file: file, line: line)
        XCTAssertEqual(element(app, "pttHoldLog").label, "none", file: file, line: line)
        XCTAssertEqual(element(app, "flagA").label, before.flag, "the radio was tuned", file: file, line: line)
        XCTAssertEqual(bandPtt(app), before.ptt, "PTT moved", file: file, line: line)
        XCTAssertEqual(element(app, "bandSurface").frame, before.surface, "the band moved", file: file, line: line)
    }

    /// The band's own PTT, not the one in the card or over the keyboard.
    @MainActor
    private func bandPtt(_ app: XCUIApplication) -> CGRect {
        app.descendants(matching: .any).matching(identifier: "ptt").allElementsBoundByIndex.map(\.frame)
            .max { $0.width < $1.width } ?? .null
    }

    @MainActor
    private func log(_ app: XCUIApplication) -> XCUIElement { app.buttons["bandColumn.log"] }

    @MainActor
    private func element(_ app: XCUIApplication, _ id: String) -> XCUIElement {
        app.descendants(matching: .any).matching(identifier: id).firstMatch
    }

    @MainActor
    private func types(_ app: XCUIApplication, _ id: String) -> Bool {
        app.textFields[id].value(forKey: "hasKeyboardFocus") as? Bool ?? false
    }

    @MainActor
    private func waitUntil(_ what: String, timeout: TimeInterval = 10, _ condition: @escaping @MainActor () -> Bool) {
        let predicate = NSPredicate { _, _ in
            if Thread.isMainThread {
                return MainActor.assumeIsolated { condition() }
            }
            return DispatchQueue.main.sync { MainActor.assumeIsolated { condition() } }
        }
        let expectation = XCTNSPredicateExpectation(predicate: predicate, object: nil)
        XCTAssertEqual(XCTWaiter.wait(for: [expectation], timeout: timeout), .completed, what)
    }

    @MainActor
    private func save(_ name: String) throws {
        guard let directory = ProcessInfo.processInfo.environment["NEREUS_MAIN_SHOTS"], !directory.isEmpty else {
            return
        }
        let url = URL(fileURLWithPath: directory).appendingPathComponent("keyboard-\(name).png")
        try XCUIScreen.main.screenshot().pngRepresentation.write(to: url)
    }

    @MainActor
    private func launch(_ way: UIDeviceOrientation, column: Bool, keyed: Bool = false) throws -> XCUIApplication {
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .pad, "The Log panel and the card are the iPad's")
        XCUIDevice.shared.orientation = way
        let app = XCUIApplication()
        app.launchArguments = ["-NereusShowBand", "-NereusFlagsOnBand", "-NereusRoundtableFixture", "-NereusLogFixture",
                               "-NereusCalmDrawing"] + (keyed ? ["-NereusKeyedFixture"] : [])
        let root = URL(fileURLWithPath: #filePath)
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent()
        app.launchEnvironment["NEREUS_UITEST_CATALOGUE"] = root
            .appendingPathComponent("tests/data/link/v1/sessions/catalog-anan-g2.json").path
        app.launchFresh()
        if way != .portrait {
            // The iPad remembers a hidden column across launches.
            let toggle = app.buttons["appletColumnButton"]
            XCTAssertTrue(toggle.waitForExistence(timeout: 30))
            if (toggle.value as? String != "Hidden") != column {
                toggle.tap()
            }
        }
        XCTAssertTrue(log(app).waitForExistence(timeout: 30), "LOG is not under ATT")
        Thread.sleep(forTimeInterval: 1)
        return app
    }
}
