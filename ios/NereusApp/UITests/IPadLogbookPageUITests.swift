// NereusSDR for iOS: a keyboard on the iPad's Logbook page: Command-F, the arrows, Return and Escape work the page, and nothing keys or tunes the radio
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import XCTest

// UI tests drive the running app through XCUIApplication, which only
// XCTest provides; swift-testing has no UI testing.
//
// The fixture has no Core: slice A on 7.2364 MHz, an invented log of three
// contacts, and a record of every ask to key.
final class IPadLogbookPageUITests: XCTestCase {
    override func setUp() {
        continueAfterFailure = false
    }

    override func tearDown() async throws {
        await MainActor.run { XCUIDevice.shared.orientation = .portrait }
    }

    @MainActor
    func testTheKeysWorkThePageAndNothingElse() throws {
        let app = try launch()
        let frequency = element(app, "flagA").label
        app.buttons["tab.tools"].tap()
        let row = element(app, "tools.logbook")
        XCTAssertTrue(row.waitForExistence(timeout: 20), "the Logbook is not under Tools")
        row.tap()
        let call = element(app, "logbook.station.call")
        XCTAssertTrue(call.waitForExistence(timeout: 20), "no station beside the list")
        let first = call.label
        try save("page")

        // The simulator loses the first key after a launch, while its keyboard is connected.
        app.typeKey(" ", modifierFlags: [])
        // The arrows go through the list, and the station follows.
        key(app, .downArrow)
        waitUntil("the arrow did not go down the list") { call.label != first }
        let second = call.label
        key(app, .downArrow)
        waitUntil("the arrow did not go on") { ![first, second].contains(call.label) }
        key(app, .downArrow)
        key(app, .upArrow)
        waitUntil("the arrow did not go back up") { call.label == second }
        Thread.sleep(forTimeInterval: 0.6)

        // Return opens the contact to edit it; under the sheet the page has no keys.
        key(app, .return)
        XCTAssertTrue(element(app, "logbook.edit.save").waitForExistence(timeout: 10), "Return did not open the contact")
        try save("edit")
        app.buttons["logbook.sheet.close"].tap()
        XCTAssertTrue(element(app, "logbook.edit.save").waitForNonExistence(timeout: 10))
        XCTAssertEqual(call.label, second)
        key(app, .upArrow)
        waitUntil("the arrows are gone after the sheet") { call.label == first }

        // Command-F from another of the Logbook's pages.
        element(app, "logbook.segment.2").tap()
        XCTAssertTrue(element(app, "awards.states").waitForExistence(timeout: 10))
        app.typeKey("f", modifierFlags: .command)
        waitUntil("Command-F did not go to the box") { self.types(app, "logbook.search") }
        app.typeText("t9p")
        XCTAssertTrue(element(app, "logbook.empty").waitForExistence(timeout: 10))
        try save("search")
        key(app, .escape)
        let search = app.textFields["logbook.search"]
        waitUntil("Escape did not clear the box") { !((search.value as? String) ?? "").uppercased().contains("T9P") }
        key(app, .escape)
        waitUntil("Escape did not leave the box") { !self.types(app, "logbook.search") }

        // Several at once: Return chooses, Escape ends it.
        app.buttons["logbook.select"].tap()
        key(app, .return)
        waitUntil("Return did not choose the contact") { self.element(app, "logbook.select.count").label == "1 selected" }
        key(app, .escape)
        XCTAssertTrue(element(app, "logbook.select.count").waitForNonExistence(timeout: 10), "Escape did not end choosing")

        // What might key or tune a radio is nothing here.
        for other in [" ", "t", "p", "m", XCUIKeyboardKey.leftArrow.rawValue, XCUIKeyboardKey.rightArrow.rawValue] {
            app.typeKey(other, modifierFlags: [])
        }
        app.typeKey("t", modifierFlags: .command)
        assertSilent(app, frequency)

        // On the radio's own screen the page behind it has no keys.
        let last = call.label
        app.buttons["tab.panadapter"].tap()
        XCTAssertTrue(element(app, "flagA").waitForExistence(timeout: 10))
        Thread.sleep(forTimeInterval: 0.5)
        for other in [XCUIKeyboardKey.downArrow, .return, .escape, .space] {
            key(app, other)
        }
        app.typeKey("f", modifierFlags: .command)
        Thread.sleep(forTimeInterval: 0.6)
        assertSilent(app, frequency)
        XCTAssertFalse(app.keyboards.firstMatch.exists, "Command-F reached the page behind")
        try save("radio")
        app.buttons["tab.tools"].tap()
        XCTAssertTrue(call.waitForExistence(timeout: 10))
        XCTAssertEqual(call.label, last, "the keys moved the list from the radio's screen")
        XCTAssertFalse(element(app, "logbook.edit.save").exists)
    }

    /// The form beside a running activation: Escape clears it, Return logs it, and no key goes further.
    @MainActor
    func testTheFormBesideAnActivationKeepsItsKeys() throws {
        let app = try launch()
        let frequency = element(app, "flagA").label
        app.buttons["tab.tools"].tap()
        let row = element(app, "tools.logbook")
        XCTAssertTrue(row.waitForExistence(timeout: 20), "the Logbook is not under Tools")
        row.tap()
        element(app, "logbook.segment.1").tap()
        let reference = app.textFields["activate.reference"]
        XCTAssertTrue(reference.waitForExistence(timeout: 10))
        reference.tap()
        app.typeText("US-9007")
        app.buttons["activate.start"].tap()
        let call = app.textFields["entry.call"]
        XCTAssertTrue(call.waitForExistence(timeout: 10), "no form beside the activation")
        XCTAssertFalse(element(app, "activate.log").exists)
        // The callsign takes the typing by itself, with no tap.
        waitUntil("the callsign is not in typing") { self.types(app, "entry.call") }
        app.typeText("w1qt")
        try save("activate")
        key(app, .escape)
        waitUntil("Escape did not clear the form") { !((call.value as? String) ?? "").uppercased().contains("W1QT") }
        XCTAssertTrue(types(app, "entry.call"))
        app.typeText("k4qsh")
        key(app, .return)
        waitUntil("Return did not log, or say why not") {
            self.element(app, "entry.logged").exists || self.element(app, "entry.problem").exists
        }
        // Whether it was logged or not, the keys stay in the form.
        app.typeText(" tpm")
        assertSilent(app, frequency)
        app.buttons["tab.panadapter"].tap()
        XCTAssertTrue(element(app, "flagA").waitForExistence(timeout: 10))
        assertSilent(app, frequency)
    }

    // MARK: Helpers

    /// Nothing asked to key, and the radio is where it was.
    @MainActor
    private func assertSilent(_ app: XCUIApplication, _ frequency: String, file: StaticString = #filePath, line: UInt = #line) {
        for log in ["pttKeyLog", "pttHoldLog"] where element(app, log).exists {
            XCTAssertEqual(element(app, log).label, "none", "something asked to key", file: file, line: line)
        }
        if element(app, "flagA").exists {
            XCTAssertEqual(element(app, "flagA").label, frequency, "the radio was tuned", file: file, line: line)
        }
    }

    @MainActor
    private func key(_ app: XCUIApplication, _ key: XCUIKeyboardKey) {
        // A simulator is sent nothing for the names of these two: a new line
        // is the Return key, and iPadOS gives an app Command and period as Escape.
        switch key {
        case .return: app.typeKey("\n", modifierFlags: [])
        case .escape: app.typeKey(".", modifierFlags: .command)
        default: app.typeKey(key.rawValue, modifierFlags: [])
        }
    }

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
        let url = URL(fileURLWithPath: directory).appendingPathComponent("page-keys-\(name).png")
        try XCUIScreen.main.screenshot().pngRepresentation.write(to: url)
    }

    @MainActor
    private func launch() throws -> XCUIApplication {
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .pad, "The page with the list beside the station is the iPad's")
        XCUIDevice.shared.orientation = .landscapeLeft
        let app = XCUIApplication()
        app.launchArguments = ["-NereusShowBand", "-NereusFlagsOnBand", "-NereusRoundtableFixture", "-NereusLogFixture"]
        let root = URL(fileURLWithPath: #filePath)
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent()
        app.launchEnvironment["NEREUS_UITEST_CATALOGUE"] = root
            .appendingPathComponent("tests/data/link/v1/sessions/catalog-anan-g2.json").path
        app.launchFresh()
        XCTAssertTrue(element(app, "flagA").waitForExistence(timeout: 30))
        Thread.sleep(forTimeInterval: 1)
        return app
    }
}
