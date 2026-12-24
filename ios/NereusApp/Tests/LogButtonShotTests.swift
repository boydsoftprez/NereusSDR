// NereusSDR for iOS: LOG on the radio screen, drawn: every arrangement, and every other control where it was before LOG
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// An iPhone's screen, in points, with its own safe area: every size the app
/// runs on, from an iPhone SE with larger text (320 wide) to a Pro Max.
struct LogPhone: Sendable, CustomStringConvertible {
    let name: String
    let width: CGFloat
    let height: CGFloat
    /// The safe area at the top upright, and at each side sideways.
    let island: CGFloat
    /// The home bar's: upright and sideways.
    let foot: CGFloat
    let footSideways: CGFloat

    var description: String { name }

    static let all = [
        LogPhone(name: "se-zoomed", width: 320, height: 568, island: 20, foot: 0, footSideways: 0),
        LogPhone(name: "se", width: 375, height: 667, island: 20, foot: 0, footSideways: 0),
        LogPhone(name: "13-mini", width: 375, height: 812, island: 50, foot: 34, footSideways: 21),
        LogPhone(name: "17e", width: 390, height: 844, island: 47, foot: 34, footSideways: 21),
        LogPhone(name: "16", width: 393, height: 852, island: 59, foot: 34, footSideways: 21),
        LogPhone(name: "17", width: 402, height: 874, island: 62, foot: 34, footSideways: 21),
        LogPhone(name: "air", width: 420, height: 912, island: 68, foot: 34, footSideways: 21),
        LogPhone(name: "14-plus", width: 428, height: 926, island: 47, foot: 34, footSideways: 21),
        LogPhone(name: "16-plus", width: 430, height: 932, island: 59, foot: 34, footSideways: 21),
        LogPhone(name: "18-pro-max", width: 440, height: 956, island: 62, foot: 34, footSideways: 21),
    ]

    func size(sideways: Bool) -> CGSize {
        sideways ? CGSize(width: height, height: width) : CGSize(width: width, height: height)
    }

    /// An SE has no island: nothing at its sides, and no status bar sideways.
    func insets(sideways: Bool) -> UIEdgeInsets {
        guard sideways else {
            return UIEdgeInsets(top: island, left: 0, bottom: foot, right: 0)
        }
        let side = foot > 0 ? island : 0
        return UIEdgeInsets(top: 0, left: side, bottom: footSideways, right: side)
    }
}

/// The real radio screen on a fake Core that lets this phone transmit, with
/// what each control's frame is on the band.
@MainActor
final class LogRadioScreen {
    let model: AppModel
    let settings: PhoneSettings
    let station: FakeStation
    private let suite: String
    private let defaults: UserDefaults
    private let accessibility: Bool

    init(additions: FakeStation.Additions = [.remoteTx, .txStageReadings, .notchAtSlice]) async throws {
        suite = "LogRadioScreen-\(UUID().uuidString)"
        defaults = try #require(UserDefaults(suiteName: suite))
        settings = PhoneSettings(defaults: defaults)
        let platform = TestPlatform()
        model = AppModel(phoneSettings: settings, displaySettings: BandDisplaySettingsStore(defaults: defaults),
                         platform: platform.platform)
        model.main.transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        station = try FakeStation(additions: additions)
        accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        try await MainScreenShotTests.fill(station)
        await TransmitScreenTests.fillTransmit(station)
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("", short: "", keyed: false)
                + [.init(ordinal: 3, name: "txSliceId", value: .i64(0)),
                   .init(ordinal: 17, name: "stopSerial", value: .i64(0))])))
        let model = model
        try #require(await ShotWait.until {
            model.main.transmit.permitted && model.main.slices.entries.count == 2
        })
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        // The recorder's strip is on the band, as on a Core that records.
        DialShotTests.offerRecordings(model)
    }

    func close() async {
        await model.disconnect()
        SetupTypedEntryTests.setApplicationAccessibility(accessibility)
        defaults.removePersistentDomain(forName: suite)
    }

    /// Four slices in all: C and D join A and B.
    func fourSlices() async throws {
        for (index, hz) in [(2, 7_259_500.0), (3, 7_223_500.0)] {
            await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
                key: "slice:\(index)", className: "SliceModel", properties: [
                    .init(ordinal: 1, name: "frequency", value: .f64(hz)),
                    .init(ordinal: 2, name: "dspMode", value: .enumeration(0)),
                    .init(ordinal: 3, name: "filterLow", value: .i64(-3000)),
                    .init(ordinal: 4, name: "filterHigh", value: .i64(-100)),
                    .init(ordinal: 6, name: "stepHz", value: .i64(100)),
                    .init(ordinal: 11, name: "active", value: .bool(false)),
                    .init(ordinal: 12, name: "txSlice", value: .bool(false)),
                    .init(ordinal: 13, name: "sliceIndex", value: .i64(Int64(index))),
                    .init(ordinal: 28, name: "sampleRateHz", value: .i64(192_000)),
                ])))
        }
        let slices = model.main.slices
        try #require(await ShotWait.until { slices.entries.count == 4 })
    }

    /// Keys or unkeys this phone, as a tap on PTT does.
    func key(_ on: Bool) async throws {
        let transmit = model.main.transmit
        if transmit.ptt.transmitting != on {
            transmit.tapPtt()
            try #require(await ShotWait.until { transmit.ptt.transmitting == on })
        }
    }

    /// The commands the phone sent the Core about transmitting.
    var transmitCommands: [String] {
        station.messages.compactMap(TransmitScreenTests.invoke).map(\.verb)
            .filter { $0.hasPrefix("tx.") && $0 != "tx.keepalive" }
    }

    /// The radio screen in a window the size of `phone`, open while `body` runs.
    func window(_ phone: LogPhone, sideways: Bool, detent: RoundtableSheet.Detent? = nil, type: DynamicTypeSize = .large,
                body: (UIWindow) async throws -> Void) async throws {
        let size = phone.size(sideways: sideways)
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: CGPoint(x: 0, y: sideways ? 120 : 0), size: size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(LogRadioRoot(model: model, sideways: sideways, detent: detent)
            .environment(\.horizontalSizeClass, .compact)
            .preferredColorScheme(.dark).dynamicTypeSize(type))
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        window.layoutIfNeeded()
        let own = host.view.safeAreaInsets
        let wanted = phone.insets(sideways: sideways)
        host.additionalSafeAreaInsets = UIEdgeInsets(top: wanted.top - own.top, left: wanted.left - own.left,
                                                     bottom: wanted.bottom - own.bottom, right: wanted.right - own.right)
        await ShotWait.laidOut(window)
        try #require(await ShotWait.until { Self.frames(in: window)["ptt"] != nil })
        try await body(window)
    }

    /// The layout after a change has settled: the frames the same twice running.
    func settled(_ window: UIWindow) async -> [String: CGRect] {
        await ShotWait.laidOut(window)
        var last = Self.frames(in: window)
        for _ in 0..<40 {
            try? await Task.sleep(for: .milliseconds(30))
            await ShotWait.laidOut(window)
            let now = Self.frames(in: window)
            if now == last, now["ptt"] != nil {
                return now
            }
            last = now
        }
        return last
    }

    /// What of the radio screen has a frame worth keeping: the band's own
    /// controls and the flags, not words that change by themselves.
    static let kept: Set<String> = [
        "ptt", "voiceKeyer.voice", "dialStep", "thumbwheel", "tuningKnob", "bandSurface", "bandColumn", "keyedGauges",
        "bandColumn.fold", "bandColumn.rx", "bandColumn.tnf", "bandColumn.band", "bandColumn.antenna",
        "bandColumn.display", "bandColumn.vax", "bandColumn.attenuator", "Zoom in", "Zoom out",
        "flagA", "flagB", "flagC", "flagD", "foldedFlagA", "foldedFlagB", "foldedFlagC", "foldedFlagD",
        "dsr.strip", "dsr.map", "dsr.live", "dsr.save", "dsr.clock", "logButton", "bandColumn.log", "roundtableSheet",
    ]

    /// Each kept control's frame in the window, to half a point.
    static func frames(in window: UIWindow, kept: Set<String> = LogRadioScreen.kept) -> [String: CGRect] {
        var found: [String: CGRect] = [:]
        var queue: [NSObject] = [window]
        var next = 0
        while next < queue.count, next < 100_000 {
            let node = queue[next]
            next += 1
            let id = SetupTypedEntryTests.identifier(node) ?? ""
            let name = id.isEmpty ? node.accessibilityLabel ?? "" : id
            if kept.contains(name), found[name] == nil, node.accessibilityFrame.width > 0 {
                let frame = window.convert(node.accessibilityFrame, from: window.screen.coordinateSpace)
                func half(_ value: CGFloat) -> CGFloat { (value * 2).rounded() / 2 }
                found[name] = CGRect(x: half(frame.minX), y: half(frame.minY), width: half(frame.width), height: half(frame.height))
            }
            if let elements = node.accessibilityElements as? [NSObject] {
                queue += elements
            } else {
                let count = node.accessibilityElementCount()
                if count != NSNotFound, count > 0 {
                    queue += (0..<count).compactMap { node.accessibilityElement(at: $0) as? NSObject }
                }
            }
            if let view = node as? UIView {
                queue += view.subviews
            }
        }
        return found
    }
}

/// The app's root as `RootView` lays it out, on the Panadapter tab.
private struct LogRadioRoot: View {
    @ObservedObject var model: AppModel
    let sideways: Bool
    let detent: RoundtableSheet.Detent?

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, roundtableSheet: detent)
                TabBar(selection: .constant(.panadapter), sideways: sideways)
            }
            .environment(\.uprightBandWidth, proxy.uprightBandWidth)
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}

@Suite("LOG on the radio screen, drawn", .serialized)
@MainActor
struct LogButtonShotTests {
    /// The four phones the drawn screens are held to: the smallest, the two
    /// the task names, and the largest.
    static let phones = LogPhone.all.filter { ["se", "17e", "17", "18-pro-max"].contains($0.name) }

    /// One arrangement of the radio screen.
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

    /// Every control's place on the radio screen before LOG was there,
    /// recorded from the app as it stood at fb217a34a with this same test.
    static let before = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
        .appendingPathComponent("Fixtures/radio-screen-fb217a34a.json")

    /// The controls that are not where the record has them. It was made on a
    /// 3x screen: a 2x one, such as an iPhone SE's, rounds a place by up to
    /// half a point, which is allowed there and nowhere else.
    private static func moved(_ now: [String: [CGFloat]], from was: [String: [CGFloat]]) -> [String] {
        let screen = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first?.screen
        let allowed: CGFloat = screen?.scale == 2 ? 0.5 : 0
        return Set(now.keys).union(was.keys).sorted().compactMap { id in
            guard let here = now[id], let there = was[id], here.count == there.count else {
                return "\(id) is only in one"
            }
            return zip(here, there).allSatisfy { abs($0 - $1) <= allowed } ? nil : "\(id) \(there) -> \(here)"
        }
    }

    private static func places(_ frames: [String: CGRect]) -> [String: [CGFloat]] {
        frames.mapValues { [$0.minX, $0.minY, $0.width, $0.height] }
    }

    @Test("with LOG off, every other control is exactly where it was before LOG", .timeLimit(.minutes(20)))
    func everythingElseStays() async throws {
        let screen = try await LogRadioScreen()
        screen.settings.setLogButtonOffForTheRecord()
        var now: [String: [String: [CGFloat]]] = [:]
        for slices in [2, 4] {
            if slices == 4 {
                try await screen.fourSlices()
            }
            for phone in Self.phones {
                for sideways in [false, true] {
                    try await screen.window(phone, sideways: sideways) { window in
                        for state in Arrangement.all {
                            screen.settings.dialKind = state.dial
                            screen.settings.voiceButtonShown = state.voice
                            try await screen.key(state.keyed)
                            let name = "\(phone) \(sideways ? "sideways" : "upright") \(slices) slices \(state.name)"
                            now[name] = Self.places(await screen.settled(window))
                        }
                        try await screen.key(false)
                    }
                }
            }
        }
        await screen.close()
        #expect(now.count == 192)
        if let record = ProcessInfo.processInfo.environment["NEREUS_LOG_RECORD"], !record.isEmpty {
            let encoder = JSONEncoder()
            encoder.outputFormatting = [.sortedKeys]
            try encoder.encode(now).write(to: URL(fileURLWithPath: record))
            return
        }
        let before = try JSONDecoder().decode([String: [String: [CGFloat]]].self, from: Data(contentsOf: Self.before))
        #expect(Set(before.keys) == Set(now.keys))
        for (name, frames) in before {
            let moved = Self.moved(now[name] ?? [:], from: frames)
            #expect(moved.isEmpty, "\(name): \(moved)")
        }
    }

    /// What LOG may never touch, by its id on the screen.
    private static let others = LogRadioScreen.kept.subtracting(["bandSurface", "bandColumn", "logButton", "bandColumn.log"])

    /// The pairs of controls that sit on each other. LOG's row is in the block, and what the block has under it was there before.
    private static func touching(_ frames: [String: CGRect]) -> Set<String> {
        let own = frames.filter { !["bandSurface", "bandColumn", "roundtableSheet"].contains($0.key) }.sorted { $0.key < $1.key }
        var out: Set<String> = []
        for (index, one) in own.enumerated() {
            for other in own[(index + 1)...] where one.value.intersects(other.value) {
                out.insert("\(one.key) on \(other.key)")
            }
        }
        return out
    }

    /// Whether a control's place may differ with LOG on: the button block's
    /// own buttons, and VOICE where LOG's row takes its place.
    private static func mayMove(_ id: String) -> Bool {
        id.hasPrefix("bandColumn") || id == "logButton" || id == "voiceKeyer.voice"
    }

    @Test("with LOG on, PTT and all but VOICE and the button block stay, and nothing new touches", .timeLimit(.minutes(20)))
    func logTouchesNothing() async throws {
        let before = try JSONDecoder().decode([String: [String: [CGFloat]]].self, from: Data(contentsOf: Self.before))
        let screen = try await LogRadioScreen()
        var states = 0
        for slices in [2, 4] {
            if slices == 4 {
                try await screen.fourSlices()
            }
            for phone in Self.phones {
                for sideways in [false, true] {
                    try await screen.window(phone, sideways: sideways) { window in
                        for state in Arrangement.all {
                            screen.settings.dialKind = state.dial
                            screen.settings.voiceButtonShown = state.voice
                            try await screen.key(state.keyed)
                            let name = "\(phone) \(sideways ? "sideways" : "upright") \(slices) slices \(state.name)"
                            let frames = await screen.settled(window)
                            let was = try #require(before[name]).mapValues { CGRect(x: $0[0], y: $0[1], width: $0[2], height: $0[3]) }
                            states += 1
                            #expect(frames["ptt"] != nil && frames["ptt"] == was["ptt"], "\(name): PTT moved")
                            let moved = Self.moved(Self.places(frames.filter { !Self.mayMove($0.key) }),
                                                   from: Self.places(was.filter { !Self.mayMove($0.key) }))
                            #expect(moved.isEmpty, "\(name): \(moved)")
                            // The flag of a slice under the button block was under it before LOG too.
                            let new = Self.touching(frames).subtracting(Self.touching(was)).filter {
                                !($0.contains("bandColumn") && $0.contains("lagD"))
                            }
                            #expect(new.isEmpty, "\(name): \(new.sorted())")
                            if state.voice {
                                let voice = try #require(frames["voiceKeyer.voice"], "\(name)")
                                let old = try #require(was["voiceKeyer.voice"], "\(name)")
                                let block = frames.filter { $0.key.hasPrefix("bandColumn.") }.values
                                #expect(voice == old || block.contains { $0.intersects(old) }, "\(name): VOICE moved from a free place")
                                // Upright VOICE is where it was, which the check of what is new covers.
                                for (id, frame) in frames where sideways && !["voiceKeyer.voice", "bandSurface", "bandColumn"].contains(id) {
                                    #expect(!voice.intersects(frame), "\(name): VOICE \(voice) on \(id) \(frame)")
                                }
                            }
                            let log = frames[sideways ? "bandColumn.log" : "logButton"]
                            // Keyed, an iPhone SE's meters reach the row LOG has over the wheel.
                            let mayBeMissing = phone.name == "se" && !sideways && state.keyed && state.dial == .thumbwheel
                            #expect(log != nil || mayBeMissing, "\(name)")
                            if let log {
                                for (id, frame) in frames where Self.others.contains(id) {
                                    #expect(!log.intersects(frame), "\(name): LOG \(log) on \(id) \(frame)")
                                }
                            }
                            if !sideways {
                                var rest = frames
                                rest["logButton"] = nil
                                let moved = Self.moved(Self.places(rest), from: Self.places(was))
                                #expect(moved.isEmpty, "\(name): \(moved)")
                            }
                        }
                        try await screen.key(false)
                    }
                }
            }
        }
        await screen.close()
        #expect(states == 192)
    }

    @Test("PTT is where it is without LOG with each menu of the button block open, too", .timeLimit(.minutes(5)))
    func menusLeavePtt() async throws {
        let screen = try await LogRadioScreen()
        for phone in Self.phones {
            for menu in ["band", "antenna", "display", "vax", "attenuator"] {
                var places: [Bool: CGRect] = [:]
                for log in [false, true] {
                    screen.settings.logButtonShown = log
                    try await screen.window(phone, sideways: true) { window in
                        _ = await screen.settled(window)
                        let button = try #require(IPadShotTests.element("bandColumn.\(menu)", in: window))
                        #expect(button.accessibilityActivate())
                        #expect(await ShotWait.until { IPadShotTests.element("bandColumnClose", in: window) != nil }, "\(phone) \(menu)")
                        places[log] = await screen.settled(window)["ptt"]
                        if log, menu == "antenna", let here = try? Self.thisPhone(), here.name == phone.name {
                            Self.write(window, "radio-sideways-menu-open")
                        }
                    }
                }
                #expect(places[true] != nil && places[true] == places[false], "\(phone) \(menu): \(places)")
            }
        }
        await screen.close()
    }

    @Test("LOG opens the entry sheet, a contact is logged and the sheet closed, and nothing asked to transmit")
    func neverTransmits() async throws {
        let screen = try await LogRadioScreen(additions: [.remoteTx, .txStageReadings, .notchAtSlice, .logbook])
        await screen.model.logbook.use(core: "invented core")
        var asks: [String] = []
        screen.model.main.transmit.keyObserver = { asks.append($0) }
        defer { screen.model.main.transmit.keyObserver = nil }
        let sent = screen.transmitCommands
        let phone = try Self.thisPhone()
        try await screen.window(phone, sideways: false) { window in
            _ = await screen.settled(window)
            let log = try #require(IPadShotTests.element("logButton", in: window))
            #expect(log.accessibilityActivate())
            #expect(await ShotWait.until { window.rootViewController?.presentedViewController?.isBeingPresented == false })
            let entry = screen.model.logEntry
            #expect(entry.tunedText == "7.236.400 LSB", "\(entry.tunedText)")
            entry.call = "W1QRA"
            #expect(await entry.log())
            try await Task.sleep(for: .milliseconds(400))
            Self.write(window, "log-pressed")
            #expect(IPadShotTests.element("ptt", in: window) != nil, "PTT stays in reach")
            window.rootViewController?.dismiss(animated: false)
            #expect(await ShotWait.until { window.rootViewController?.presentedViewController == nil })
        }
        #expect(asks.isEmpty && screen.transmitCommands == sent && !screen.model.main.transmit.holding)
        #expect(!screen.model.main.transmit.ptt.transmitting)
        await screen.close()
    }

    /// Presses a hold PTT with a finger that rests on it, until the Core has the key.
    static func press(_ hold: PttHoldView, _ screen: LogRadioScreen) async {
        let now = ProcessInfo.processInfo.systemUptime
        hold.begin(at: CGPoint(x: hold.bounds.midX, y: hold.bounds.midY), time: now - 1)
        hold.tick(time: now)
        #expect(await ShotWait.until { screen.model.main.transmit.ptt.transmitting && screen.station.keyed })
    }

    /// The fake Core lets go of the key.
    static func letGo(_ screen: LogRadioScreen, _ why: String) async {
        let transmit = screen.model.main.transmit
        #expect(await ShotWait.until { !transmit.holding && !transmit.ptt.transmitting && !screen.station.keyed }, "\(why): still keyed")
    }

    /// The hold PTT that is shown in `window` now.
    static func holdPtt(in window: UIWindow) async throws -> PttHoldView {
        func find(_ view: UIView) -> PttHoldView? {
            (view as? PttHoldView) ?? view.subviews.lazy.compactMap(find).first
        }
        #expect(await ShotWait.until { find(window) != nil })
        return try #require(find(window))
    }

    /// The first text field takes the typing, and the screen's keyboard rises or its place is taken.
    static func type(in window: UIWindow) async throws {
        func find(_ view: UIView) -> UITextField? {
            (view as? UITextField) ?? view.subviews.lazy.compactMap(find).first
        }
        let field = try #require(find(window))
        #expect(field.becomeFirstResponder())
        try await Task.sleep(for: .milliseconds(600))
        #expect(field.isFirstResponder)
    }

    @Test("the sheet's PTT keeps the key while the keyboard rises and a message appears, and lets go when it turns or closes")
    func holdInTheSheet() async throws {
        let screen = try await LogRadioScreen(additions: [.remoteTx, .txStageReadings, .notchAtSlice, .logbook])
        await screen.model.logbook.use(core: "invented core")
        let phone = try Self.thisPhone(), transmit = screen.model.main.transmit, entry = screen.model.logEntry
        entry.messageTime = .seconds(60)
        try await screen.window(phone, sideways: false) { window in
            @MainActor func open() async throws -> PttHoldView {
                do {
                    let found = try #require(IPadShotTests.element("logButton", in: window))
                    #expect(found.accessibilityActivate())
                }
                #expect(await ShotWait.until { window.rootViewController?.presentedViewController?.isBeingPresented == false })
                return try await Self.holdPtt(in: window)
            }
            @MainActor func close() async {
                window.rootViewController?.dismiss(animated: false)
                #expect(await ShotWait.until { window.rootViewController?.presentedViewController == nil })
            }
            var hold = try await open()
            await Self.press(hold, screen)
            try await Self.type(in: window)
            #expect(hold.phase == .held && transmit.holding && screen.station.keyed, "the keyboard rose")
            entry.call = "W1QRA"
            #expect(await entry.log())
            #expect(await ShotWait.until { IPadShotTests.element("entry.undo", in: window) != nil })
            #expect(hold.phase == .held && transmit.holding && screen.station.keyed, "a message appeared")
            hold.lift()
            await Self.letGo(screen, "the finger lifted")

            // The sheet closes under the finger.
            await Self.press(hold, screen)
            await close()
            await Self.letGo(screen, "the sheet closed")
            hold.lift()
            #expect(!transmit.holding)

            // It turns: the button is another one there, and the finger is not on it.
            hold = try await open()
            await Self.press(hold, screen)
            window.frame = CGRect(origin: .zero, size: phone.size(sideways: true))
            await ShotWait.laidOut(window)
            _ = try await Self.holdPtt(in: window)
            await Self.letGo(screen, "the sheet turned")
            window.frame = CGRect(origin: .zero, size: phone.size(sideways: false))
            await ShotWait.laidOut(window)
            await Self.letGo(screen, "the sheet turned back")
            await close()

            // A key made with a tap on the radio screen is not the sheet's: it stays on, as when nothing is opened.
            try await screen.key(true)
            _ = try await open()
            await close()
            #expect(screen.station.keyed && transmit.ptt.transmitting)
            try await screen.key(false)
        }
        await screen.close()
    }

    @Test("pictures of every arrangement on this phone", .timeLimit(.minutes(10)))
    func pictures() async throws {
        let phone = try Self.thisPhone()
        let screen = try await LogRadioScreen()
        // Sideways with LOG off first, to lay the others beside.
        for (sideways, log) in [(false, true), (true, false), (true, true)] {
            screen.settings.logButtonShown = log
            let way = (sideways ? "sideways" : "upright") + (log ? "" : "-log-off")
            try await screen.window(phone, sideways: sideways) { window in
                for state in Arrangement.all {
                    screen.settings.dialKind = state.dial
                    screen.settings.voiceButtonShown = state.voice
                    try await screen.key(state.keyed)
                    _ = await screen.settled(window)
                    Self.write(window, "radio-\(way)-\(state.name.replacingOccurrences(of: " ", with: "-"))")
                }
                try await screen.key(false)
            }
            for dial in [DialKind.off, .waterfallKnob, .thumbwheel] where log {
                screen.settings.dialKind = dial
                screen.settings.voiceButtonShown = true
                try await screen.window(phone, sideways: sideways, detent: .half) { window in
                    let frames = await screen.settled(window)
                    if let log = frames["logButton"] ?? frames["bandColumn.log"], let sheet = frames["roundtableSheet"] {
                        if sideways, let block = frames["bandColumn.display"], sheet.minX < log.maxX {
                            // On a phone too narrow for both, the open sheet lies over the edge of the button block, as it
                            // did before LOG. LOG ends where the block does, so it is covered as its neighbors are, has more
                            // left to press than they, and a press on it closes the sheet.
                            #expect(log.maxX == block.maxX && sheet.minX - log.minX >= 88, "\(way) \(dial): \(log) \(sheet)")
                        } else {
                            #expect(!log.intersects(sheet), "\(way) \(dial)")
                        }
                    }
                    Self.write(window, "radio-\(way)-\(dial.rawValue)-roundtable")
                }
            }
        }
        screen.settings.dialKind = .off
        screen.settings.buttonColumnFolded = true
        try await screen.window(phone, sideways: true) { window in
            #expect(await screen.settled(window)["bandColumn.log"] == nil)
            Self.write(window, "radio-sideways-folded")
        }
        screen.settings.buttonColumnFolded = false
        try await screen.fourSlices()
        for sideways in [false, true] {
            try await screen.window(phone, sideways: sideways) { window in
                _ = await screen.settled(window)
                Self.write(window, "radio-\(sideways ? "sideways" : "upright")-four-slices")
            }
        }
        await screen.close()
    }

    /// The phone of the table that this simulator is.
    static func thisPhone() throws -> LogPhone {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let size = scene.screen.bounds.size
        let width = min(size.width, size.height), height = max(size.width, size.height)
        return try #require(LogPhone.all.first { $0.width == width && $0.height == height }, "\(size)")
    }

    static func write(_ window: UIWindow, _ name: String) {
        guard let directory = ProcessInfo.processInfo.environment["NEREUS_MAIN_SHOTS"], !directory.isEmpty else {
            return
        }
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        try? image.pngData()?.write(to: URL(fileURLWithPath: directory).appendingPathComponent("\(name).png"))
    }
}

extension PhoneSettings {
    /// LOG off by its stored key, so that this file also builds against the
    /// app as it was before LOG, which the record was made from.
    func setLogButtonOffForTheRecord() {
        setBool(false, for: "logbook.logButtonShown")
    }
}
