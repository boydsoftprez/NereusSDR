// NereusSDR for iOS: the message with Undo after logging, and LOG's count, on the radio screen in every arrangement, and pictures of both
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Station logbook plan Task 34d. With `NEREUS_MAIN_SHOTS` set, the pictures are written there.
@Suite("The message after logging, drawn", .serialized, .timeLimit(.minutes(20)))
@MainActor
struct LogMessageShotTests {
    private static let isPad = UIDevice.current.userInterfaceIdiom == .pad
    /// What the message never covers.
    private static let never = ["ptt", "voiceKeyer.voice", "keyedGauges", "flagA", "flagB", "flagC", "flagD",
                                "foldedFlagA", "foldedFlagB", "foldedFlagC", "foldedFlagD"]
        + LogRadioScreen.kept.filter { $0.hasPrefix("bandColumn.") }
    private static let kept = LogRadioScreen.kept.union(["logMessage"])

    private func screen() async throws -> LogRadioScreen {
        let screen = try await LogRadioScreen(additions: [.remoteTx, .txStageReadings, .notchAtSlice, .logbook])
        await screen.model.logbook.use(core: "invented core")
        screen.model.logEntry.messageTime = .seconds(600)
        return screen
    }

    private func settled(_ window: UIWindow) async -> [String: CGRect] {
        var last: [String: CGRect] = [:], same = 0
        for _ in 0..<40 {
            await ShotWait.laidOut(window)
            let now = LogRadioScreen.frames(in: window, kept: Self.kept)
            same = now == last ? same + 1 : 0
            if same == 2 {
                break
            }
            last = now
            try? await Task.sleep(for: .milliseconds(40))
        }
        return last
    }

    private func check(_ screen: LogRadioScreen, _ window: UIWindow, _ name: String) async throws {
        for dial in [DialKind.off, .waterfallKnob, .thumbwheel] {
            screen.settings.dialKind = dial
            for keyed in [false, true] {
                try await screen.key(keyed)
                let frames = await settled(window), name = "\(name) \(dial.rawValue) \(keyed ? "keyed" : "receiving")"
                guard let bar = frames["logMessage"] else {
                    // The smallest phone's meters leave no room: the message waits, unseen, for them to go.
                    #expect(!Self.isPad && keyed && screen.model.logEntry.message != nil, "\(name): no room for the message")
                    continue
                }
                #expect(window.bounds.contains(bar), "\(name): \(bar)")
                for id in Self.never {
                    if let frame = frames[id] {
                        #expect(!bar.intersects(frame), "\(name): the message \(bar) on \(id) \(frame)")
                    }
                }
            }
        }
        try await screen.key(false)
    }

    /// Each arrangement on a radio of its own: a window just closed lives on for
    /// a moment, and would write its flags over those of the next one on the same radio.
    private func each(fourSlices: Bool, _ body: (LogRadioScreen, UIWindow, String) async throws -> Void) async throws {
        func opened(_ body: (LogRadioScreen) async throws -> Void) async throws {
            let screen = try await screen(), entry = screen.model.logEntry
            screen.settings.logPanelShown = false
            if fourSlices {
                try await screen.fourSlices()
            }
            entry.call = "K4QSH"
            #expect(await entry.log(), "\(entry.problem ?? "")")
            try await body(screen)
            await screen.close()
        }
        if Self.isPad {
            for pad in LogPad.all {
                for way in LogPad.Way.allCases {
                    try await opened { screen in
                        try await IPadLogbookShotTests.window(screen, pad, way) { try await body(screen, $0, "\(pad) \(way.rawValue)") }
                    }
                }
            }
        } else {
            for phone in LogPhone.all where ["se-zoomed", "se", "17e", "18-pro-max"].contains(phone.name) {
                for sideways in [false, true] {
                    try await opened { screen in
                        try await screen.window(phone, sideways: sideways) {
                            try await body(screen, $0, "\(phone) \(sideways ? "sideways" : "upright")")
                        }
                    }
                }
            }
        }
    }

    @Test("it covers neither PTT, VOICE, a frequency, the meters nor a button, and never asks to transmit")
    func coversNothing() async throws {
        try await each(fourSlices: false) { screen, window, name in
            let entry = screen.model.logEntry, sent = screen.transmitCommands
            try await check(screen, window, name)
            if name == "se-zoomed sideways" {
                // The narrowest it gets.
                LogButtonShotTests.write(window, "message-smallest")
            }
            // Keying was the test's own; Undo adds nothing to it.
            let keyed = screen.transmitCommands
            #expect(keyed.count > sent.count)
            _ = await settled(window)
            #expect(IPadShotTests.element("entry.undo", in: window)?.accessibilityActivate() == true, "\(name)")
            #expect(await ShotWait.until { entry.message?.kind == .undone }, "\(name)")
            #expect(screen.transmitCommands == keyed && !screen.model.main.transmit.ptt.transmitting)
        }
    }

    @Test("with four slices it keeps off every flag")
    func fourSlices() async throws {
        try await each(fourSlices: true) { screen, window, name in try await check(screen, window, "\(name) 4 slices") }
    }

    @Test("pictures of the message, the form with a photo's place, and LOG counting an activation, on this device")
    func pictures() async throws {
        let screen = try await screen(), app = screen.model, entry = app.logEntry, activations = app.logStudy.activations
        activations.typed = "US-9007"
        await activations.start()
        let bounds = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first).screen.bounds.size
        let pad = LogPad(name: "this iPad", width: min(bounds.width, bounds.height), height: max(bounds.width, bounds.height))
        for (count, call) in ["K4QSH", "K7QRC", "W1QRA"].enumerated() {
            entry.call = call
            #expect(await entry.log(), "\(entry.problem ?? "")")
            await activations.read()
            #expect(activations.tally(at: Date()) == .init(counted: count + 1, needed: 10))
        }
        let id = { (window: UIWindow) in
            IPadShotTests.element("bandColumn.log", in: window) ?? IPadShotTests.element("logButton", in: window)
        }
        func shoot(_ window: UIWindow, _ way: String) async throws {
            _ = await settled(window)
            #expect(id(window)?.accessibilityValue == "3 of 10 in this activation", "\(way)")
            #expect(id(window)?.accessibilityLabel == "Log a contact")
            let said = ["entry.logged", "logMessage"].contains { IPadShotTests.element($0, in: window) != nil }
            #expect(said, "\(way): the message is not drawn")
            LogButtonShotTests.write(window, "message-\(way)")
        }
        if Self.isPad {
            for panel in [true, false] {
                screen.settings.logPanelShown = panel
                for way in LogPad.Way.allCases where panel || way != .shared {
                    try await IPadLogbookShotTests.window(screen, pad, way) {
                        try await shoot($0, way.rawValue + (panel ? "" : "-panel-off"))
                    }
                }
            }
            // In the card, in its slot and in the low card's top line.
            for way in [LogPad.Way.hidden, .upright] {
                try await IPadLogbookShotTests.window(screen, pad, way) { window in
                    _ = await settled(window)
                    #expect(id(window)?.accessibilityActivate() == true)
                    #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) != nil })
                    try await shoot(window, "\(way.rawValue)-card")
                    let frames = LogRadioScreen.frames(in: window, kept: Self.kept.union(["logCard", "entry.undo", "entry.log"]))
                    #expect(frames["logMessage"] == nil, "said once")
                    // Undo is in sight in the card, over its foot.
                    let undo = try #require(frames["entry.undo"]), card = try #require(frames["logCard"])
                    #expect(card.contains(undo) && undo.maxY < (frames["entry.log"]?.minY ?? 0), "\(way.rawValue): \(undo) in \(card)")
                }
            }
        } else {
            for sideways in [false, true] {
                try await screen.window(try LogButtonShotTests.thisPhone(), sideways: sideways) { window in
                    try await shoot(window, sideways ? "sideways" : "upright")
                }
            }
        }
        await screen.close()
    }
}
