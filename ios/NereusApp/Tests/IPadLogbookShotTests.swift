// NereusSDR for iOS: logging on the iPad's radio screen, drawn: the Log panel and the card in every arrangement, and every other control where it was
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// An iPad's screen upright, in points.
struct LogPad: Sendable, CustomStringConvertible {
    let name: String
    let width: CGFloat
    let height: CGFloat

    var description: String { name }

    static let mini = LogPad(name: "mini", width: 744, height: 1133)
    static let air = LogPad(name: "air-11", width: 820, height: 1180)
    static let pro = LogPad(name: "pro-13", width: 1032, height: 1376)
    static let all = [mini, air, pro]

    /// How the radio screen stands on it.
    enum Way: String, CaseIterable {
        case column
        case hidden = "column-hidden"
        case upright
        /// A narrow window beside another app: the phone's arrangement.
        case shared = "shared-window"

        var sideways: Bool { self == .column || self == .hidden }
    }

    func size(_ way: Way) -> CGSize {
        switch way {
        case .column, .hidden: CGSize(width: height, height: width)
        case .upright: CGSize(width: width, height: height)
        case .shared: CGSize(width: 375, height: width)
        }
    }
}

/// The app's root as `RootView` lays it out on an iPad, on the Panadapter tab.
private struct LogPadRoot: View {
    @ObservedObject var model: AppModel
    let way: LogPad.Way
    var detent: RoundtableSheet.Detent?

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, columnShown: way != .hidden, roundtableSheet: detent)
                TabBar(selection: .constant(.panadapter), sideways: way.sideways, iPad: way != .shared)
            }
            .environment(\.uprightBandWidth, proxy.uprightBandWidth)
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}

@Suite("Logging on the iPad's radio screen, drawn", .serialized,
       .enabled("The iPad's screens are drawn on an iPad simulator") {
           await MainActor.run { UIDevice.current.userInterfaceIdiom == .pad }
       })
@MainActor
struct IPadLogbookShotTests {
    /// The radio screen in a window the size of `pad` held `way`, open while `body` runs.
    static func window(_ screen: LogRadioScreen, _ pad: LogPad, _ way: LogPad.Way, detent: RoundtableSheet.Detent? = nil,
                       body: (UIWindow) async throws -> Void) async throws {
        let size = pad.size(way)
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: CGPoint(x: 0, y: way.sideways ? 120 : 0), size: size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(LogPadRoot(model: screen.model, way: way, detent: detent)
            .environment(\.logOpensKeyboard, false)
            .environment(\.iPadLayout, IPadLayout.arrangement(horizontal: way == .shared ? .compact : .regular, size: size))
            .environment(\.horizontalSizeClass, way == .shared ? .compact : .regular)
            .preferredColorScheme(.dark))
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        window.layoutIfNeeded()
        let own = host.view.safeAreaInsets
        host.additionalSafeAreaInsets = UIEdgeInsets(top: 24 - own.top, left: -own.left, bottom: 20 - own.bottom, right: -own.right)
        await ShotWait.laidOut(window)
        try #require(await ShotWait.until { LogRadioScreen.frames(in: window)["ptt"] != nil })
        try await body(window)
    }

    /// What of the iPad's radio screen has a frame worth keeping, over what a phone's has.
    static let kept = LogRadioScreen.kept.union([
        "analogSMeter", "bandStackApplet", "appletColumn", "frontPanel", "appletColumnButton", "rxPanelDrawer", "txPanelDrawer",
        "rxFilterLow", "rxFilterHigh", "txMox", "txTune", "txTwoTone", "txPsa", "txRfPower", "txTunePower",
        "tab.panadapter", "tab.setup", "pan.1", "pan.2",
    ])

    /// The arrangements the record holds, but for the iPad and how it is held.
    struct Arrangement {
        let dial: DialKind
        let voice: Bool
        let keyed: Bool

        static let all = [DialKind.off, .waterfallKnob, .thumbwheel].flatMap { dial in
            [true, false].flatMap { voice in
                [false, true].map { Arrangement(dial: dial, voice: voice, keyed: $0) }
            }
        }

        var name: String { "\(dial.rawValue) voice-\(voice ? "on" : "off") \(keyed ? "keyed" : "receiving")" }
    }

    /// Every control's place on the iPad's radio screen before logging was
    /// there, recorded from the app as it stood at bc9305bf4 with this same test.
    static let before = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
        .appendingPathComponent("Fixtures/ipad-screen-bc9305bf4.json")

    /// Goes through every arrangement, each settled, with two slices, with four, and with two pans.
    static func each(_ setUp: (PhoneSettings) -> Void,
                     _ body: (String, LogRadioScreen, UIWindow, [String: CGRect], LogPad.Way) async throws -> Void) async throws {
        for part in ["2 slices", "4 slices", "2 pans"] {
            let pans = part == "2 pans"
            let screen = try await LogRadioScreen(additions: pans ? [.remoteTx, .bands, .bandSelect, .notchAtSlice]
                : [.remoteTx, .txStageReadings, .notchAtSlice])
            setUp(screen.settings)
            if part == "4 slices" {
                try await screen.fourSlices()
            }
            if pans {
                let stack = screen.model.main.panStack
                try #require(stack.allowsMorePans)
                stack.addPan()
                try #require(await ShotWait.until { stack.open.count == 2 })
                let second = stack.band(for: PanIdentity(number: 2))
                try #require(await ShotWait.until { !second.slices.entries.isEmpty })
                second.band.endpointId = 1
                second.band.receive(.context(try #require(BandFlagShotTests.context())))
            }
            for pad in LogPad.all {
                for way in LogPad.Way.allCases where !(pans && way == .shared) {
                    try await window(screen, pad, way) { window in
                        for state in Arrangement.all where !pans || state.voice {
                            screen.settings.dialKind = state.dial
                            screen.settings.voiceButtonShown = state.voice
                            try await screen.key(state.keyed)
                            _ = await screen.settled(window)
                            let frames = await settled(window)
                            try await body("\(pad) \(way.rawValue) \(part) \(state.name)", screen, window, frames, way)
                        }
                        try await screen.key(false)
                    }
                }
            }
            await screen.close()
        }
    }

    /// The frames of ``kept``, the same twice running.
    static func settled(_ window: UIWindow) async -> [String: CGRect] {
        var last = LogRadioScreen.frames(in: window, kept: kept)
        for _ in 0..<40 {
            try? await Task.sleep(for: .milliseconds(30))
            await ShotWait.laidOut(window)
            let now = LogRadioScreen.frames(in: window, kept: kept)
            if now == last {
                return now
            }
            last = now
        }
        return last
    }

    @Test("with LOG and the Log panel off, every control is exactly where it was before", .timeLimit(.minutes(30)))
    func everythingStays() async throws {
        var now: [String: [String: [CGFloat]]] = [:]
        try await Self.each { settings in
            settings.logButtonShown = false
            settings.logPanelShown = false
        } _: { name, _, _, frames, _ in
            now[name] = frames.mapValues { [$0.minX, $0.minY, $0.width, $0.height] }
        }
        #expect(now.count == 342)
        if let record = ProcessInfo.processInfo.environment["NEREUS_LOG_RECORD"], !record.isEmpty {
            let encoder = JSONEncoder()
            encoder.outputFormatting = [.sortedKeys]
            try encoder.encode(now).write(to: URL(fileURLWithPath: record))
            return
        }
        let before = try JSONDecoder().decode([String: [String: [CGFloat]]].self, from: Data(contentsOf: Self.before))
        #expect(Set(before.keys) == Set(now.keys))
        for (name, frames) in before {
            #expect(now[name] == frames, "\(name)")
        }
    }

    /// What LOG and the card may never touch.
    private static let others = kept.subtracting(["bandSurface", "bandColumn", "appletColumn", "frontPanel", "logButton", "bandColumn.log"])

    @Test("with LOG and the Log panel on, PTT is exactly where it was, and LOG and the card touch nothing they may not",
          .timeLimit(.minutes(30)))
    func pttStays() async throws {
        let before = try JSONDecoder().decode([String: [String: [CGFloat]]].self, from: Data(contentsOf: Self.before))
        var states = 0
        try await Self.each { _ in } _: { name, screen, window, frames, way in
            states += 1
            let was = try #require(before[name]).mapValues { CGRect(x: $0[0], y: $0[1], width: $0[2], height: $0[3]) }
            #expect(frames["ptt"] != nil && frames["ptt"] == was["ptt"], "\(name): PTT moved")
            // The band's own controls stay but for the block's; only the panels in the column make room.
            for id in ["bandSurface", "voiceKeyer.voice", "tuningKnob", "thumbwheel", "flagA", "flagB", "Zoom in"] {
                #expect(frames[id] == was[id], "\(name): \(id) moved")
            }
            // Where LOG makes the block wider, the transmit meters keep clear of it as of any block that wide.
            if let row = frames["bandColumn.log"], let block = was["bandColumn"], row.width > block.width,
               let meters = frames["keyedGauges"], let before = was["keyedGauges"] {
                #expect(meters.size == before.size && meters.minY == before.minY && meters.minX >= before.minX, "\(name): meters")
                let ptt = try #require(frames["ptt"])
                #expect(!ptt.intersects(meters), "\(name): the meters are on PTT")
            } else {
                #expect(frames["keyedGauges"] == was["keyedGauges"], "\(name): keyedGauges moved")
            }
            // A narrow window is as wide as a small phone, whose transmit meters reach LOG's row over the wheel.
            if way == .shared, name.contains("thumbwheel"), name.hasSuffix("keyed"), frames["logButton"] == nil {
                return
            }
            let log = try #require(frames[way == .shared ? "logButton" : "bandColumn.log"], "\(name): no LOG")
            for (id, frame) in frames where Self.others.contains(id) && !id.hasPrefix("pan.") {
                // A slice's flag under the button block was under it before LOG too.
                #expect(!log.intersects(frame) || id.contains("lag") && was["bandColumn"]?.intersects(frame) == true,
                        "\(name): LOG \(log) on \(id) \(frame)")
            }
            guard way == .hidden || way == .upright else {
                return
            }
            // LOG opens the card and LOG closes it, on the air too.
            let button = try #require(IPadShotTests.element("bandColumn.log", in: window))
            #expect(button.accessibilityActivate())
            #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) != nil }, "\(name): no card")
            await ShotWait.laidOut(window)
            let card = try #require(LogRadioScreen.frames(in: window, kept: ["logCard"])["logCard"], "\(name)")
            let ptt = try #require(was["ptt"]), flag = try #require(was["flagA"] ?? was["foldedFlagA"], "\(name)")
            let block = try #require(was["bandColumn"] ?? was["bandColumn.attenuator"] ?? was["bandColumn.fold"], "\(name)")
            // Over both of two stacked pans.
            let first = try #require(was["bandSurface"], "\(name)")
            let surface = [was["pan.1"], was["pan.2"]].compactMap { $0 }.reduce(first) { $0.union($1) }
            #expect(!card.intersects(ptt) && !card.intersects(flag) && !card.intersects(block) && surface.contains(card),
                    "\(name): card \(card), PTT \(ptt), flag \(flag), block \(block), band \(surface)")
            // The transmit meters make way for it, or it for them, and PTT stays.
            let beside = await Self.settled(window)
            #expect(beside["ptt"] == ptt, "\(name): PTT moved")
            // The tightest band of all: pictures to look at.
            if name.hasPrefix("mini upright 2"), name.hasSuffix("voice-on keyed") {
                LogButtonShotTests.write(window, name.replacingOccurrences(of: " ", with: "-"))
            }
            // A small iPad upright has no room for both with two bands stacked, or with the thumbwheel, which has VOICE over PTT:
            // the card is over the meters there, and the TX panel under the band still shows power and SWR.
            let tight = name.hasPrefix("mini upright 2 pans") || name.hasPrefix("mini upright") && name.contains("thumbwheel voice-on")
            if let meters = beside["keyedGauges"], !tight {
                #expect(!meters.intersects(card) && !meters.intersects(ptt) && surface.contains(meters),
                        "\(name): meters \(meters), card \(card), PTT \(ptt), band \(surface)")
            }
            if let voice = beside["voiceKeyer.voice"] {
                #expect(!voice.intersects(card), "\(name): VOICE \(voice), card \(card)")
            }
            #expect(button.accessibilityActivate())
            #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) == nil }, "\(name): the card stayed")
        }
        #expect(states == 342)
    }

    @Test("logging in the panel and in the card sends the Core nothing about transmitting, and saves the contact")
    func neverTransmits() async throws {
        let screen = try await LogRadioScreen(additions: [.remoteTx, .txStageReadings, .notchAtSlice, .logbook])
        await screen.model.logbook.use(core: "invented core")
        let transmit = screen.model.main.transmit, entry = screen.model.logEntry
        entry.messageTime = .seconds(60)
        var asks: [String] = []
        transmit.keyObserver = { asks.append($0) }
        defer { transmit.keyObserver = nil }
        let sent = screen.transmitCommands
        for (way, call) in [(LogPad.Way.column, "W1QRA"), (.hidden, "K4QSH"), (.upright, "K7QRC")] {
            try await Self.window(screen, .air, way) { window in
                _ = await screen.settled(window)
                let log = try #require(IPadShotTests.element("bandColumn.log", in: window))
                #expect(log.accessibilityActivate())
                #expect(await ShotWait.until { IPadShotTests.element("entry.log", in: window) != nil })
                #expect((IPadShotTests.element("logCard", in: window) != nil) == (way != .column), "\(way)")
                #expect(entry.tunedText == "7.236.400 LSB", "\(entry.tunedText)")
                entry.call = call
                await ShotWait.laidOut(window)
                let save = try #require(IPadShotTests.element("entry.log", in: window))
                #expect(save.accessibilityActivate())
                #expect(await ShotWait.until { entry.message?.text.hasPrefix("Logged \(call) on 40m") == true }, "\(entry.problem ?? "")")
                // The panel's own rows have it, too.
                if way != .hidden {
                    #expect(await ShotWait.until { IPadShotTests.element("logPanel.contact.\(call)", in: window) != nil }, "\(way)")
                }
                // Its Undo, in the form or on the band.
                #expect(await ShotWait.until { IPadShotTests.element("entry.undo", in: window) != nil }, "\(way): no Undo")
                #expect(IPadShotTests.element("entry.undo", in: window)?.accessibilityActivate() == true)
                #expect(await ShotWait.until { entry.message?.kind == .undone }, "\(way): \(entry.message?.text ?? "")")
            }
        }
        #expect(asks.isEmpty && screen.transmitCommands == sent && !transmit.holding && !transmit.ptt.transmitting)
        await screen.close()
    }

    @Test("the card's PTT keeps the key while the keyboard rises and a message appears, and lets go when the iPad turns or it closes")
    func holdInTheCard() async throws {
        let screen = try await LogRadioScreen(additions: [.remoteTx, .txStageReadings, .notchAtSlice, .logbook])
        await screen.model.logbook.use(core: "invented core")
        let transmit = screen.model.main.transmit, entry = screen.model.logEntry
        entry.messageTime = .seconds(60)
        try await Self.window(screen, .air, .hidden) { window in
            _ = await screen.settled(window)
            @MainActor func open() async throws -> PttHoldView {
                do {
                    let found = try #require(IPadShotTests.element("bandColumn.log", in: window))
                    #expect(found.accessibilityActivate())
                }
                #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) != nil })
                return try await LogButtonShotTests.holdPtt(in: window)
            }
            var hold = try await open()
            await LogButtonShotTests.press(hold, screen)
            try await LogButtonShotTests.type(in: window)
            #expect(hold.phase == .held && transmit.holding && screen.station.keyed, "the keyboard rose")
            entry.call = "W1QRA"
            #expect(await entry.log())
            #expect(await ShotWait.until { IPadShotTests.element("entry.undo", in: window) != nil })
            #expect(hold.phase == .held && transmit.holding && screen.station.keyed, "a message appeared")
            // The iPad turns, and turns back: the radio screen is laid out anew, so the card stays
            // with what was typed, and its button is another one that the finger is not on.
            entry.call = "K4QSH"
            for way in [LogPad.Way.upright, .hidden] {
                await Self.turn(window, way)
                await LogButtonShotTests.letGo(screen, "\(way)")
                #expect(hold.window == nil && hold.phase != .held)
                #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) != nil }, "\(way): the card went away")
                #expect(entry.call == "K4QSH")
                hold = try await LogButtonShotTests.holdPtt(in: window)
                await LogButtonShotTests.press(hold, screen)
            }
            window.endEditing(true)
            // The card closes under the finger.
            do {
                let found = try #require(IPadShotTests.element("entry.close", in: window))
                #expect(found.accessibilityActivate())
            }
            #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) == nil })
            await LogButtonShotTests.letGo(screen, "the card closed")
            hold.lift()
            #expect(!transmit.holding)

            // A key made with a tap on the radio screen is not the card's: it stays on.
            try await screen.key(true)
            hold = try await open()
            for way in [LogPad.Way.upright, .hidden] {
                await Self.turn(window, way)
                try await Task.sleep(for: .milliseconds(400))
                #expect(screen.station.keyed && transmit.ptt.transmitting, "\(way)")
            }
            do {
                let found = try #require(IPadShotTests.element("entry.close", in: window))
                #expect(found.accessibilityActivate())
            }
            #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) == nil })
            #expect(screen.station.keyed && transmit.ptt.transmitting)
            try await screen.key(false)
        }
        // The radio screen's own PTT is press and hold beside the Roundtable sheet. It lets go in the same way.
        screen.settings.dialKind = .thumbwheel
        try await Self.window(screen, .air, .hidden, detent: .half) { window in
            for way in [LogPad.Way.upright, .hidden] {
                let hold = try await LogButtonShotTests.holdPtt(in: window)
                await LogButtonShotTests.press(hold, screen)
                await Self.turn(window, way)
                await LogButtonShotTests.letGo(screen, "the radio screen, \(way)")
                #expect(hold.window == nil && hold.phase != .held)
            }
        }
        await screen.close()
    }

    /// The iPad is held another way.
    private static func turn(_ window: UIWindow, _ way: LogPad.Way) async {
        window.frame = CGRect(origin: .zero, size: LogPad.air.size(way))
        await ShotWait.laidOut(window)
    }

    @Test("the card gives way to a menu and keeps what was typed, and in a narrow window LOG opens the phone's sheet")
    func givesWay() async throws {
        let screen = try await LogRadioScreen()
        let entry = screen.model.logEntry
        try await Self.window(screen, .air, .hidden) { window in
            _ = await screen.settled(window)
            try #expect(#require(IPadShotTests.element("bandColumn.log", in: window)).accessibilityActivate())
            #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) != nil })
            entry.call = "W1QRA"
            try #expect(#require(IPadShotTests.element("bandColumn.attenuator", in: window)).accessibilityActivate())
            #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) == nil })
            #expect(entry.call == "W1QRA")
        }
        try await Self.window(screen, .air, .shared) { window in
            _ = await screen.settled(window)
            #expect(IPadShotTests.element("logPanel", in: window) == nil)
            try #expect(#require(IPadShotTests.element("logButton", in: window)).accessibilityActivate())
            #expect(await ShotWait.until { window.rootViewController?.presentedViewController?.isBeingPresented == false })
            #expect(IPadShotTests.element("logCard", in: window) == nil)
            window.rootViewController?.dismiss(animated: false)
            #expect(await ShotWait.until { window.rootViewController?.presentedViewController == nil })
        }
        await screen.close()
    }

    @Test("pictures of logging in every arrangement on this iPad", .timeLimit(.minutes(10)))
    func pictures() async throws {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let bounds = scene.screen.bounds.size, short = min(bounds.width, bounds.height)
        let pad = LogPad(name: "this iPad", width: short, height: max(bounds.width, bounds.height))
        let screen = try await LogRadioScreen(additions: [.remoteTx, .txStageReadings, .notchAtSlice, .logbook])
        let app = screen.model
        await app.logbook.use(core: "invented core")
        for (call, time, band, mode) in [("K4QSH", "184400", "40m", "SSB"), ("K7QRC", "185100", "20m", "CW"), ("W1QRA", "190200", "15m", "SSB")] {
            let fields = ["CALL": call, "QSO_DATE": "20261220", "TIME_ON": time, "BAND": band, "MODE": mode]
            _ = try await app.logbook.save(ChangeSet(title: "Logged \(call)", ContactChange(uid: UUID(), action: .add, fields: fields)))
        }
        for way in LogPad.Way.allCases {
            try await Self.window(screen, pad, way) { window in
                _ = await screen.settled(window)
                LogButtonShotTests.write(window, "\(way.rawValue)-idle")
                guard way != .shared else {
                    return
                }
                let log = try #require(IPadShotTests.element("bandColumn.log", in: window))
                #expect(log.accessibilityActivate())
                _ = await screen.settled(window)
                LogButtonShotTests.write(window, "\(way.rawValue)-open")
                app.logEntry.call = "K4QSH"
                try await Task.sleep(for: .milliseconds(600))
                _ = await screen.settled(window)
                LogButtonShotTests.write(window, "\(way.rawValue)-typed")
                try await screen.key(true)
                _ = await screen.settled(window)
                LogButtonShotTests.write(window, "\(way.rawValue)-keyed")
                try await screen.key(false)
                app.logEntry.call = "not a call"
                _ = await screen.settled(window)
                _ = await app.logEntry.log()
                _ = await screen.settled(window)
                #expect(app.logEntry.problem != nil)
                LogButtonShotTests.write(window, "\(way.rawValue)-refused")
                app.logEntry.clear()
            }
        }
        // The panel off: beside the column LOG opens the card.
        screen.settings.logPanelShown = false
        for way in [LogPad.Way.column, .upright] {
            try await Self.window(screen, pad, way) { window in
                _ = await screen.settled(window)
                #expect(IPadShotTests.element("logPanel", in: window) == nil)
                try #expect(#require(IPadShotTests.element("bandColumn.log", in: window)).accessibilityActivate())
                #expect(await ShotWait.until { IPadShotTests.element("logCard", in: window) != nil })
                _ = await screen.settled(window)
                LogButtonShotTests.write(window, "\(way.rawValue)-panel-off-open")
            }
        }
        await screen.close()
    }
}
