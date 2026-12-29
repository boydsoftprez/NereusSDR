// NereusSDR for iOS: sideways, a tap where the PTT was keyed and is held lands on it and unkeys, through the system's own hit testing
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import XCTest

// UI tests drive the running app through XCUIApplication, which only
// XCTest provides; swift-testing has no UI testing.
final class KeyedPttUITests: XCTestCase {
    override func setUp() {
        continueAfterFailure = false
    }

    override func tearDown() {
        MainActor.assumeIsolated {
            XCUIDevice.shared.orientation = .portrait
        }
    }

    /// DC15 as amended (the PR 653 re-review d, point a): on the phone held
    /// sideways the PTT moved right of what the column has out keys there
    /// and is held there for the whole key, even once that has gone, and a
    /// second tap at the very same point on the screen lands on it and
    /// unkeys. On this phone's sideways band (about 290 points tall) no
    /// slice flag reaches the PTT's row, so the column's open Display pill
    /// moves it: keyed past the pill, the pill then closed, the PTT is
    /// held where DC15's keyed place (beside the column) is not, over bare
    /// band, whose own UIKit surface lies under it. The taps are made at a
    /// point, not on the element, so they go through the system's and
    /// SwiftUI's own hit testing: anything drawn or laid over the PTT
    /// there, a clear layer or the band's surface included, would take the
    /// tap and leave the radio keyed.
    @MainActor
    func testTapWhereThePttWasKeyedUnkeysSideways() throws {
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .phone, "The phone held sideways: run on an iPhone")
        XCUIDevice.shared.orientation = .landscapeLeft
        let app = launch()
        let ptt = app.buttons["ptt"]
        XCTAssertTrue(ptt.waitForExistence(timeout: 30), "The band has no PTT")
        XCTAssertTrue(waitUntil { ptt.isEnabled }, "PTT is not usable: the fixture's link is not up")
        let column = app.buttons["bandColumn.display"]
        XCTAssertTrue(column.waitForExistence(timeout: 10), "The sideways band has no column")
        let beside = ptt.frame
        // Receiving: the open pill reaches the PTT's row and the PTT moves past it.
        column.tap()
        let pill = app.descendants(matching: .any)["bandColumnMenu.display"]
        XCTAssertTrue(pill.waitForExistence(timeout: 10), "Display opened no pill beside the column")
        XCTAssertTrue(waitUntil { ptt.frame.minX > pill.frame.maxX },
                      "The PTT at \(ptt.frame) did not move past the pill at \(pill.frame)")
        let receive = ptt.frame
        XCTAssertGreaterThan(receive.minX, beside.maxX, "The PTT did not move off its place beside the column")
        let spot = CGPoint(x: receive.midX, y: receive.midY)
        let gauges = app.descendants(matching: .any)["keyedGauges"]
        XCTAssertFalse(gauges.exists, "The keyed meters show before the PTT is keyed")

        tap(app, at: spot)
        XCTAssertTrue(gauges.waitForExistence(timeout: 10), "A tap at the PTT did not key: no keyed meters")
        XCTAssertTrue(ptt.isSelected, "The PTT does not read keyed")
        XCTAssertEqual(ptt.frame, receive, "The PTT moved when transmitting began")
        // The pill closes while keyed (a tap on the band beside it): the PTT stays.
        app.descendants(matching: .any)["bandColumnClose"].coordinate(withNormalizedOffset: CGVector(dx: 0.85, dy: 0.15)).tap()
        XCTAssertTrue(pill.waitForNonExistence(timeout: 10), "A tap off the pill did not close it")
        XCTAssertEqual(ptt.frame, receive, "The PTT moved when the pill closed while keyed")
        XCTAssertTrue(gauges.exists && ptt.isSelected, "Closing the pill unkeyed")
        XCTAssertFalse(gauges.frame.intersects(ptt.frame), "The keyed meters at \(gauges.frame) cover the PTT")

        // A second tap at the same point: what is on top there is the PTT, which unkeys.
        tap(app, at: spot)
        XCTAssertTrue(gauges.waitForNonExistence(timeout: 10),
                      "A tap where the PTT was keyed did not unkey: the keyed meters still show")
        XCTAssertFalse(ptt.isSelected, "The PTT still reads keyed")
    }

    /// DC15 as amended (the PR 653 re-review e, Minor N3): a flag that opens
    /// out under a held PTT draws below it, so a tap at the PTT's spot still
    /// lands on the PTT and unkeys, through the system's own hit testing.
    /// The PTT is held mid-band as above (keyed past the open pill, the pill
    /// then closed); slice A's Audio panel then opens out over the band. The
    /// test also writes down where the keyed meters went beside the held
    /// PTT, for the case it cannot reach on this phone: the meters cut to
    /// fit above a held PTT need a band under about 240 points with their
    /// reasons showing (the SE sideways is about 180) and a PTT held with
    /// under 204 points beside it either side; every simulator the project
    /// runs is taller and wider than that.
    @MainActor
    func testFlagOpenedUnderAHeldPttLeavesItTappable() throws {
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .phone, "The phone held sideways: run on an iPhone")
        XCUIDevice.shared.orientation = .landscapeLeft
        let app = launch()
        let ptt = app.buttons["ptt"]
        XCTAssertTrue(ptt.waitForExistence(timeout: 30), "The band has no PTT")
        XCTAssertTrue(waitUntil { ptt.isEnabled }, "PTT is not usable: the fixture's link is not up")
        let column = app.buttons["bandColumn.display"]
        XCTAssertTrue(column.waitForExistence(timeout: 10), "The sideways band has no column")
        column.tap()
        let pill = app.descendants(matching: .any)["bandColumnMenu.display"]
        XCTAssertTrue(pill.waitForExistence(timeout: 10), "Display opened no pill beside the column")
        XCTAssertTrue(waitUntil { ptt.frame.minX > pill.frame.maxX },
                      "The PTT at \(ptt.frame) did not move past the pill at \(pill.frame)")
        let held = ptt.frame
        let spot = CGPoint(x: held.midX, y: held.midY)
        let gauges = app.descendants(matching: .any)["keyedGauges"]
        tap(app, at: spot)
        XCTAssertTrue(gauges.waitForExistence(timeout: 10), "A tap at the PTT did not key: no keyed meters")
        app.descendants(matching: .any)["bandColumnClose"].coordinate(withNormalizedOffset: CGVector(dx: 0.85, dy: 0.15)).tap()
        XCTAssertTrue(pill.waitForNonExistence(timeout: 10), "A tap off the pill did not close it")
        XCTAssertEqual(ptt.frame, held, "The PTT moved when the pill closed while keyed")
        let band = app.descendants(matching: .any)["bandSurface"].frame
        print("""
            KeyedPttUITests N3: band \(band), column \(column.frame), held PTT \(held), \
            keyed meters \(gauges.frame), room over the PTT \(held.minY - band.minY - 6)
            """)

        let flagTab = app.buttons["flagTabAudioA"]
        XCTAssertTrue(flagTab.waitForExistence(timeout: 10), "Slice A's flag has no Audio tab")
        // Keyed, the meters' top runs over the tab's lower half (the tab at
        // y 181 to 225, the meters from 199, on this phone): a finger opens
        // it on its upper part, clear of them.
        print("KeyedPttUITests N3: Audio tab \(flagTab.frame)")
        flagTab.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.15)).tap()
        let panel = app.descendants(matching: .any)["flagPanelAudio"]
        XCTAssertTrue(panel.waitForExistence(timeout: 10), "Slice A's Audio panel did not open")
        print("KeyedPttUITests N3: Audio panel \(panel.frame), held PTT \(ptt.frame)")
        XCTAssertEqual(ptt.frame, held, "The PTT moved when the flag's panel opened while keyed")
        XCTAssertTrue(gauges.exists && ptt.isSelected, "Opening the flag's panel unkeyed")
        try XCTSkipUnless(panel.frame.contains(spot),
                          "Slice A's Audio panel at \(panel.frame) does not open out under the PTT at \(held)")
        // What is on top at the PTT's spot is the PTT, not the panel under it.
        tap(app, at: spot)
        XCTAssertTrue(gauges.waitForNonExistence(timeout: 10),
                      "A tap where the PTT is held over the flag's panel did not unkey")
        XCTAssertFalse(ptt.isSelected, "The PTT still reads keyed")
    }

    /// The FX sheet covers PTT, and PTT stays keyed when it opens. The
    /// sheet's own TX pill unkeys, with the sheet still open.
    @MainActor
    func testFxSheetUnkeysAKeyedPtt() throws {
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .phone, "The RX panel's drawer: run on an iPhone")
        let app = launch(extra: ["-NereusFxFixture"])
        key(app)
        app.buttons["rxPanel"].tap()
        let line = app.buttons["fxLine"]
        XCTAssertTrue(line.waitForExistence(timeout: 10), "The RX panel has no FX line")
        for _ in 0..<6 where !line.isHittable {
            app.descendants(matching: .any)["rxPanelDrawer"].firstMatch.swipeUp()
        }
        line.tap()
        try unkeyInSheet(app, "FX", done: app.buttons["fxDone"])
    }

    /// The same for the settings sheets of both modulation monitors, opened
    /// from the TX panel.
    @MainActor
    func testMonitorSettingsSheetsUnkeyAKeyedPtt() throws {
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .phone, "The TX panel's drawer: run on an iPhone")
        for (mode, identifier) in [("AM", "modMonitorSettings"), ("LSB", "ssbModMonitorSettings")] {
            let app = launch(environment: ["NEREUS_UITEST_MONITOR": mode])
            key(app)
            app.buttons["TX panel"].tap()
            let drawer = app.descendants(matching: .any)["txPanelDrawer"].firstMatch
            XCTAssertTrue(drawer.waitForExistence(timeout: 10), "The TX panel did not open")
            let settings = app.buttons[identifier]
            // By the panel's margin, clear of its sliders.
            for _ in 0..<16 where !settings.isHittable {
                drawer.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 0.8)).withOffset(CGVector(dx: 4, dy: 0))
                    .press(forDuration: 0.05,
                           thenDragTo: drawer.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 0.45))
                               .withOffset(CGVector(dx: 4, dy: 0)), withVelocity: .fast, thenHoldForDuration: 0.1)
            }
            XCTAssertTrue(settings.isHittable, "The \(mode) monitor's Settings is not in the TX panel")
            settings.tap()
            try unkeyInSheet(app, "\(mode) monitor settings", done: app.buttons[identifier + "Done"])
            app.terminate()
        }
    }

    /// The same for the Diversity sheet, opened from a flag's more menu.
    @MainActor
    func testDiversitySheetUnkeysAKeyedPtt() throws {
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .phone, "The flag's menu over the phone's band: run on an iPhone")
        let app = launch()
        key(app)
        app.buttons["flagMoreA"].tap()
        let row = app.buttons["flagMoreDiversity"]
        XCTAssertTrue(row.waitForExistence(timeout: 10), "The flag's more menu has no Diversity...")
        // The keyed meters lie over the middle of the menu: the row's left end is clear of them.
        row.coordinate(withNormalizedOffset: CGVector(dx: 0, dy: 0.5)).withOffset(CGVector(dx: 12, dy: 0)).tap()
        try unkeyInSheet(app, "Diversity", done: app.navigationBars["Diversity"].buttons["Done"])
    }

    /// The same for the recorder's "Go to a time", opened from the clock on
    /// the time strip, on an iPhone and an iPad.
    @MainActor
    func testRecorderTimeSheetUnkeysAKeyedPtt() throws {
        let app = launch(environment: ["NEREUS_UITEST_RECORDINGS": try Self.recorder()])
        key(app)
        let clock = app.buttons["dsr.clock"]
        XCTAssertTrue(clock.waitForExistence(timeout: 10), "The time strip has no clock")
        XCTAssertTrue(waitUntil { clock.isHittable }, "Keyed, the clock cannot be tapped")
        clock.tap()
        try unkeyInSheet(app, "time", done: app.buttons["dsr.timeCancel"])
    }

    /// A voice message goes out with PTT not keyed, and the same sheet
    /// covers what stops it: its Stop ends the message.
    @MainActor
    func testRecorderTimeSheetStopsAVoiceMessage() throws {
        let app = launch(environment: ["NEREUS_UITEST_RECORDINGS": try Self.recorder(message: "CQ")])
        let voice = sendVoice(app)
        let clock = app.buttons["dsr.clock"]
        XCTAssertTrue(waitUntil { clock.exists && clock.isHittable }, "The clock cannot be tapped")
        clock.tap()
        try unkeyInSheet(app, "time, voice message", done: app.buttons["dsr.timeCancel"])
        XCTAssertTrue(waitUntil { voice.label == "Voice keyer" }, "Stop did not end the message")
    }

    /// New contact and the phone's Roundtable sheet have PTT, press and
    /// hold, which a tap does not stop a voice message with: Stop is over it.
    @MainActor
    func testSheetsWithTheirOwnPttStopAVoiceMessage() throws {
        let phone = UIDevice.current.userInterfaceIdiom == .phone
        for roundtable in phone ? [false, true] : [false] {
            let app = launch(extra: [roundtable ? "-NereusRoundtableFixture" : "-NereusLogFixture"],
                             environment: ["NEREUS_UITEST_RECORDINGS": try Self.recorder(message: "CQ")])
            let voice = sendVoice(app)
            if roundtable {
                app.descendants(matching: .any)["roundtableLineA"].firstMatch.tap()
                let note = app.buttons["roundtableFirstRunNoteOk"]
                if note.waitForExistence(timeout: 3) {
                    note.tap()
                }
                try unkeyInSheet(app, "Roundtable, voice message", done: app.buttons["roundtableClose"])
            } else {
                app.buttons[phone ? "logButton" : "bandColumn.log"].tap()
                try unkeyInSheet(app, "New contact, voice message", done: app.buttons["entry.close"])
            }
            XCTAssertTrue(waitUntil { voice.exists && voice.label == "Voice keyer" }, "Stop did not end the message")
            app.terminate()
        }
    }

    /// Sends the voice keyer's message 1 from the band, and gives VOICE.
    @MainActor
    private func sendVoice(_ app: XCUIApplication) -> XCUIElement {
        let voice = app.buttons["voiceKeyer.voice"]
        XCTAssertTrue(voice.waitForExistence(timeout: 30), "The band has no VOICE")
        XCTAssertTrue(waitUntil { app.buttons["ptt"].isEnabled }, "The fixture's link is not up")
        XCTAssertEqual(voice.label, "Voice keyer")
        voice.tap()
        let message = app.buttons["voiceKeyer.tile1"]
        XCTAssertTrue(message.waitForExistence(timeout: 10), "VOICE did not open the messages")
        message.tap()
        XCTAssertTrue(waitUntil { voice.label == "Stop voice keyer" }, "The message did not go out")
        XCTAssertFalse(app.buttons["ptt"].isSelected, "The message keyed PTT")
        return voice
    }

    /// The same for the Roundtable's settings; and for its first question,
    /// which is a sheet of its own on an iPad.
    @MainActor
    func testRoundtableSheetsUnkeyAKeyedPtt() throws {
        let pad = UIDevice.current.userInterfaceIdiom == .pad
        if pad {
            XCUIDevice.shared.orientation = .landscapeLeft
        }
        for asksFirst in pad ? [false, true] : [false] {
            let app = launch(extra: ["-NereusRoundtableFixture"] + (asksFirst ? ["-NereusRoundtableFirstRun"] : []))
            if pad {
                // The iPad keeps a hidden column from one launch to the next.
                let column = app.buttons["appletColumnButton"]
                XCTAssertTrue(column.waitForExistence(timeout: 30), "The iPad has no column button")
                if column.value as? String == "Hidden" {
                    column.tap()
                }
            }
            key(app)
            if !pad {
                app.descendants(matching: .any)["roundtableLineA"].firstMatch.tap()
            }
            if asksFirst {
                let choose = app.buttons["roundtableFirstRunChoose"]
                XCTAssertTrue(choose.waitForExistence(timeout: 10), "The applet does not ask Roundtable's first question")
                choose.tap()
                try unkeyInSheet(app, "first question", done: app.buttons["roundtableStayHidden"], closes: false)
            } else {
                let note = app.buttons["roundtableFirstRunNoteOk"]
                if note.waitForExistence(timeout: 3) {
                    note.tap()
                }
                let settings = app.buttons["roundtablePathSettings"].firstMatch
                XCTAssertTrue(settings.waitForExistence(timeout: 10), "The Roundtable has no settings button")
                settings.tap()
                try unkeyInSheet(app, "Roundtable settings", done: app.buttons["roundtablePathSettingsDone"], closes: false)
            }
            app.terminate()
        }
    }

    /// The same for the Core's question, which lies over every screen.
    @MainActor
    func testTheCoresQuestionUnkeysAKeyedPtt() throws {
        let app = launch(extra: ["-NereusAskOnSignal"])
        key(app)
        CFNotificationCenterPostNotification(CFNotificationCenterGetDarwinNotifyCenter(),
                                             CFNotificationName(ConfirmWhereTappedUITests.signal as CFString), nil, nil, true)
        try unkeyInSheet(app, "question", done: app.buttons["Set ANT1"], closes: false)
    }

    /// A Core whose Digital Spectrum Recorder has kept the last two hours,
    /// with the voice keyer's message 1 recorded under the name `message`.
    private static func recorder(message: String? = nil) throws -> String {
        let now = Int64(Date().timeIntervalSince1970 * 1000)
        var slots: [[String: Any]] = (1...8).map { ["n": $0, "name": "", "lengthMs": 0, "empty": true] }
        if let message {
            slots[0] = ["n": 1, "name": message, "lengthMs": 60_000, "empty": false]
        }
        let document: [String: Any] = [
            "version": 4,
            "slices": [["slice": 0, "state": "idle", "startUtc": "", "startedBy": "", "elapsedMs": 0, "myVoice": false]],
            "kept": ["seq": 0, "slice": -1, "id": "", "name": "", "lengthMs": 0, "reason": "", "device": ""],
            "index": ["revision": 1, "count": 0, "usedBytes": 0, "freeBytes": 9_000, "folder": "/r"],
            "settings": ["keepMyVoice": true, "sidesApart": false, "autoStart": false, "autoStop": true,
                         "quietMinutes": 2, "format": "wav", "disk": "", "disks": [[String: Any]]()],
            "voiceKeyer": ["slots": slots, "repeat": false, "repeatDelaySec": 5, "sending": NSNull()],
            "dsr": ["enabled": true, "disk": "", "sizeLimitGb": 10, "recording": true, "reason": "",
                    "sizeLimitBytes": 10_000_000_000, "usedBytes": 5_000_000_000, "writePosition": 5_000_000_000,
                    "oldestUtcMs": now - 7_200_000, "newestUtcMs": now, "hoursHeld": 2.0],
        ]
        return String(decoding: try JSONSerialization.data(withJSONObject: document), as: UTF8.self)
    }

    /// The Logbook's sheets have one title row, seen here over a contact's
    /// Edit: its TX pill unkeys, and what was typed stays.
    @MainActor
    func testLogbookSheetUnkeysAKeyedPtt() throws {
        try XCTSkipIf(UIDevice.current.userInterfaceIdiom != .phone, "The phone's Logbook pages: run on an iPhone")
        let app = launch(extra: ["-NereusLogFixture"])
        key(app)
        app.buttons["tab.tools"].tap()
        // Tools opens where an earlier test left it.
        let back = app.buttons["connectBack"]
        for _ in 0..<3 where waitUntil(1, { back.exists && back.isHittable }) {
            back.tap()
        }
        let row = app.descendants(matching: .any)["tools.logbook"].firstMatch
        XCTAssertTrue(row.waitForExistence(timeout: 20), "The Logbook is not under Tools")
        row.tap()
        let contact = app.descendants(matching: .any)["logbook.contact.W1QRA"].firstMatch
        XCTAssertTrue(contact.waitForExistence(timeout: 20), "The invented log has no W1QRA")
        contact.tap()
        let edit = app.buttons["logbook.edit"]
        XCTAssertTrue(edit.waitForExistence(timeout: 10), "The contact has no Edit")
        XCTAssertTrue(waitUntil { edit.isEnabled }, "The contact cannot be edited")
        edit.tap()
        let name = app.textFields["logbook.edit.name"]
        XCTAssertTrue(name.waitForExistence(timeout: 10), "Edit did not open")
        name.tap()
        name.typeText("Alma")
        let close = app.buttons["logbook.sheet.close"]
        XCTAssertTrue(waitUntil { self.pill(app) != nil }, "Keyed, the Edit sheet shows no way to unkey")
        let stop = try XCTUnwrap(pill(app))
        XCTAssertFalse(stop.frame.intersects(close.frame), "The Edit sheet's TX pill covers Close")
        stop.tap()
        XCTAssertTrue(waitUntil { app.buttons.matching(identifier: "txPill").count == 0 }, "Stop in the Edit sheet did not unkey")
        XCTAssertEqual(name.value as? String, "Alma", "Stop lost what was typed")
        // Pulled down with something typed in it, the sheet stays.
        app.swipeDown(velocity: .fast)
        XCTAssertTrue(name.waitForExistence(timeout: 3) && name.value as? String == "Alma", "A pull down lost what was typed")
        close.tap()
        XCTAssertTrue(name.waitForNonExistence(timeout: 10), "Close did not close the Edit sheet")
        app.buttons["tab.panadapter"].tap()
        let ptt = app.buttons["ptt"]
        XCTAssertTrue(waitUntil { ptt.exists && !ptt.isSelected }, "The PTT still reads keyed")
    }

    @MainActor
    private func key(_ app: XCUIApplication) {
        let ptt = app.buttons["ptt"]
        XCTAssertTrue(ptt.waitForExistence(timeout: 30), "The band has no PTT")
        XCTAssertTrue(waitUntil { ptt.isEnabled }, "PTT is not usable: the fixture's link is not up")
        ptt.tap()
        XCTAssertTrue(waitUntil { ptt.isSelected }, "A tap at the PTT did not key")
    }

    /// The TX pill that can be tapped. The tabs behind have pills of their own.
    @MainActor
    private func pill(_ app: XCUIApplication) -> XCUIElement? {
        app.buttons.matching(identifier: "txPill").allElementsBoundByIndex.first { $0.isHittable }
    }

    /// The sheet that just opened over a keyed PTT has the TX pill, clear of
    /// Done; Stop unkeys with the sheet still open, and PTT then reads so.
    /// `closes` is false where Done leaves something else over PTT. The sheet
    /// with Stop on it is kept with the test's results and, with
    /// `NEREUS_MAIN_SHOTS` set, written there.
    @MainActor
    private func unkeyInSheet(_ app: XCUIApplication, _ sheet: String, done: XCUIElement, closes: Bool = true) throws {
        XCTAssertTrue(done.waitForExistence(timeout: 10), "The \(sheet) sheet did not open")
        XCTAssertTrue(waitUntil { self.pill(app) != nil }, "Keyed, the \(sheet) sheet has no TX pill to tap")
        guard let pill = pill(app) else {
            return
        }
        XCTAssertFalse(pill.frame.intersects(done.frame), "The \(sheet) sheet's TX pill covers Done")
        RunLoop.current.run(until: Date().addingTimeInterval(1))
        let name = "sheet-stop-" + sheet.replacingOccurrences(of: ",", with: "").replacingOccurrences(of: " ", with: "-")
        let shot = app.screenshot()
        let picture = XCTAttachment(screenshot: shot)
        picture.name = name
        picture.lifetime = .keepAlways
        add(picture)
        if let directory = ProcessInfo.processInfo.environment["NEREUS_MAIN_SHOTS"], !directory.isEmpty {
            try shot.pngRepresentation.write(to: URL(fileURLWithPath: directory).appendingPathComponent("\(name).png"))
        }
        pill.tap()
        XCTAssertTrue(waitUntil { app.buttons.matching(identifier: "txPill").count == 0 }, "Stop in the \(sheet) sheet did not unkey")
        XCTAssertTrue(done.exists, "Stop closed the \(sheet) sheet")
        guard closes else {
            return
        }
        done.tap()
        // New contact and the Roundtable have a PTT of their own, which is
        // there until the sheet has slid away: then only the band's is left.
        XCTAssertTrue(waitUntil { app.buttons.matching(identifier: "ptt").count == 1 }, "The \(sheet) sheet did not close")
        let ptt = app.buttons["ptt"]
        XCTAssertTrue(waitUntil { ptt.exists && !ptt.isSelected }, "The PTT still reads keyed")
    }

    /// A tap at `point` in the app's own coordinates.
    @MainActor
    private func tap(_ app: XCUIApplication, at point: CGPoint) {
        app.coordinate(withNormalizedOffset: .zero).withOffset(CGVector(dx: point.x, dy: point.y)).tap()
    }

    @MainActor
    private func waitUntil(_ seconds: Int = 10, _ condition: () -> Bool) -> Bool {
        for _ in 0..<(seconds * 10) {
            if condition() {
                return true
            }
            RunLoop.current.run(until: Date().addingTimeInterval(0.1))
        }
        return condition()
    }

    @MainActor
    private func launch(extra: [String] = [], environment: [String: String] = [:]) -> XCUIApplication {
        let app = XCUIApplication()
        // The band with slice A and the Core's catalogue, and a Core that
        // lets this device key, with no Core (a debug build's launch arguments).
        app.launchArguments = ["-NereusShowBand", "-NereusFlagsOnBand", "-NereusKeyedFixture"] + extra
        let root = URL(fileURLWithPath: #filePath)
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent()
        app.launchEnvironment["NEREUS_UITEST_CATALOGUE"] = root
            .appendingPathComponent("tests/data/link/v1/sessions/catalog-anan-g2.json").path
        // The Core's Display description, so the pill shows in full.
        app.launchEnvironment["NEREUS_UITEST_DISPLAY"] = root.appendingPathComponent("resources/setup/display.json").path
        app.launchEnvironment.merge(environment) { $1 }
        app.launchFresh()
        return app
    }
}
