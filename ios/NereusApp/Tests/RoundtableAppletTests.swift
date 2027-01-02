// NereusSDR for iOS: tests of the iPad's Roundtable applet: its place in the column, the pinned box, the narrow columns, the swipes' iPad defaults and its pictures
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-10-25: Roundtable plan Task 19, the iPad applet's tests.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable fix wave: scrolling the column does not redraw
// the room per frame; the widened list's groups. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.
// 2026-11-05: The sheet keeps half height on an iPad; only a band too short
// for it, a phone's on its side, makes it full. J.J. Boyd (KG4VCF),
// AI-assisted via Anthropic Claude Code.
// 2026-11-16: Recording plan Task 19, the optional Recordings panel is not
//   among the places Roundtable moves to. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Station logbook plan Task 34, nor is the Log panel.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// The iPad's Roundtable applet (spec 11.4). With `NEREUS_MAIN_SHOTS` set
/// (through `TEST_RUNNER_NEREUS_MAIN_SHOTS`), its pictures are written
/// there at the iPad Pro 13-inch's size on its side and upright.
@MainActor
@Suite("Roundtable applet", .serialized)
struct RoundtableAppletTests {
    private let platform = TestPlatform()

    private func defaults() throws -> UserDefaults {
        try #require(UserDefaults(suiteName: "RoundtableAppletTests-\(UUID().uuidString)"))
    }

    // MARK: Swipes

    @Test("on an iPad both edges start Off and the tab bar widens Roundtable; a phone keeps its panels")
    func iPadSwipeDefaults() throws {
        let pad = PhoneSettings(defaults: try defaults(), isPad: true)
        #expect(pad.swipeTarget(.leftEdge) == .off)
        #expect(pad.swipeTarget(.rightEdge) == .off)
        #expect(pad.swipeTarget(.tabBar) == .roundtableMine)
        let phone = PhoneSettings(defaults: try defaults(), isPad: false)
        #expect(phone.swipeTarget(.leftEdge) == .rxPanel)
        #expect(phone.swipeTarget(.rightEdge) == .txPanel)
        #expect(phone.swipeTarget(.tabBar) == .roundtableMine)
        #expect(SwipeShortcuts.defaultTarget(.leftEdge, iPad: true) == .off)
        #expect(SwipeShortcuts.defaultTarget(.leftEdge) == .rxPanel)
    }

    @Test("an iPad's Setup choice turns an edge on, saved on that device, and Reset puts it back Off")
    func iPadSwipeChoicesPersist() throws {
        let store = try defaults()
        let pad = PhoneSettings(defaults: store, isPad: true)
        pad.setSwipeTarget(.rxPanel, for: .leftEdge)
        #expect(PhoneSettings(defaults: store, isPad: true).swipeTarget(.leftEdge) == .rxPanel)
        #expect(pad.swipesChanged)
        pad.resetSwipes()
        #expect(PhoneSettings(defaults: store, isPad: true).swipeTarget(.leftEdge) == .off)
        #expect(!pad.swipesChanged)
    }

    @Test("Setup's Reset row names each device's own defaults")
    func swipeDefaultsWords() throws {
        let pad = PhoneSettings(defaults: try defaults(), isPad: true)
        let phone = PhoneSettings(defaults: try defaults(), isPad: false)
        #expect(pad.swipeDefaultsText.hasPrefix(SwipeTarget.off.title))
        #expect(phone.swipeDefaultsText.hasPrefix(SwipeTarget.rxPanel.title))
        #expect(pad.swipeDefaultsText != phone.swipeDefaultsText)
    }

    // MARK: The column's order

    @Test("Roundtable sits second after the S-Meter, moves anywhere, and the others keep their order, Band Stack under the S-Meter")
    func appletOrder() {
        #expect(AppletOrder.order(roundtableAt: AppletOrder.roundtableDefault)
            == [.sMeter, .roundtable, .bandStack, .rx, .tx])
        #expect(AppletOrder.order(roundtableAt: 0) == [.roundtable, .sMeter, .bandStack, .rx, .tx])
        #expect(AppletOrder.order(roundtableAt: 2) == [.sMeter, .bandStack, .roundtable, .rx, .tx])
        #expect(AppletOrder.order(roundtableAt: 4) == [.sMeter, .bandStack, .rx, .tx, .roundtable])
        #expect(AppletOrder.order(roundtableAt: -4) == [.roundtable, .sMeter, .bandStack, .rx, .tx])
        #expect(AppletOrder.order(roundtableAt: 9) == [.sMeter, .bandStack, .rx, .tx, .roundtable])
        // Every applet but the optional Recordings and Log panels, which Roundtable's position does not count.
        #expect(AppletOrder.lastPosition == AppletKind.allCases.count - 3)
    }

    @Test("the applet's place is saved on the device and read back clamped")
    func appletPlaceSaved() throws {
        let store = try defaults()
        let settings = PhoneSettings(defaults: store, isPad: true)
        #expect(settings.roundtableAppletPosition == 1)
        settings.roundtableAppletPosition = 3
        #expect(PhoneSettings(defaults: store, isPad: true).roundtableAppletPosition == 3)
        settings.roundtableAppletPosition = 12
        #expect(PhoneSettings(defaults: store, isPad: true).roundtableAppletPosition == 4)
        store.set(-2, forKey: PhoneSettings.keyPrefix + PhoneSettings.roundtableAppletPositionKey)
        #expect(PhoneSettings(defaults: store, isPad: true).roundtableAppletPosition == 0)
    }

    // MARK: The pinned box

    @Test("the box is pinned while 60 points or more of the applet are in view")
    func boxPinned() {
        let height: CGFloat = 900
        func pinned(_ minY: CGFloat, _ maxY: CGFloat) -> Bool {
            RoundtableAppletFoot.boxPinned(applet: CGRect(x: 0, y: minY, width: 320, height: maxY - minY),
                                           viewportHeight: height)
        }
        #expect(pinned(260, 1_400))
        #expect(pinned(-1_000, 300))
        #expect(pinned(840, 1_400))
        #expect(!pinned(860, 1_400))
        #expect(!pinned(-1_400, 50))
        #expect(!pinned(1_000, 1_600))
        #expect(!RoundtableAppletFoot.boxPinned(applet: .zero, viewportHeight: height))
        #expect(!RoundtableAppletFoot.boxPinned(applet: CGRect(x: 0, y: 0, width: 320, height: 600),
                                                viewportHeight: 0))
    }

    @Test("the new pill counts arrivals below a reader up off the end, and reads the end only once something waits")
    func newPillCount() {
        var endRead = 0
        func atEnd(_ value: Bool) -> Bool {
            endRead += 1
            return value
        }
        #expect(RoundtableRoomPills.newCount(waiting: 3, atEnd: atEnd(false), full: true) == 3)
        #expect(RoundtableRoomPills.newCount(waiting: 3, atEnd: atEnd(true), full: true) == nil)
        #expect(endRead == 2)
        // Nothing waits, or half height: the end marker's place is not read, so a room
        // body does not lay its scroll out again each time the marker comes and goes.
        #expect(RoundtableRoomPills.newCount(waiting: 0, atEnd: atEnd(false), full: true) == nil)
        #expect(RoundtableRoomPills.newCount(waiting: 3, atEnd: atEnd(false), full: false) == nil)
        #expect(endRead == 2)
    }

    // MARK: The narrow columns

    @Test("the narrow readings fit the 320-point column: every column holds its widest value")
    func narrowColumnsFit() {
        let columns = RoundtableReadingColumns.narrow
        #expect(!columns.bar)
        let station = columns.stationWidth(rowWidth: AppletColumn.width)
        func width(_ text: String, _ font: UIFont) -> CGFloat {
            ceil((text as NSString).size(withAttributes: [.font: font]).width)
        }
        let digits = UIFont.monospacedDigitSystemFont(ofSize: 12, weight: .regular)
        let bold = UIFont.monospacedDigitSystemFont(ofSize: 12, weight: .bold)
        let call = UIFont.monospacedSystemFont(ofSize: 12, weight: .bold)
        let age = UIFont.monospacedDigitSystemFont(ofSize: 11, weight: .bold)
        let tag = UIFont.systemFont(ofSize: 11, weight: .bold)
        #expect(width("12,345", digits) <= columns.km)
        #expect(width(RoundtableText.offsetText(-1_200, unit: columns.hzUnit), digits) <= columns.offset)
        #expect(width(RoundtableText.offsetText(1_200, unit: columns.hzUnit), digits) <= columns.offset)
        #expect(RoundtableText.offsetText(-1_200, unit: false) == "-1200")
        #expect(RoundtableText.offsetText(-1_200) == "-1200 Hz")
        let header = UIFont.systemFont(ofSize: 11)
        #expect(width("km", header) <= columns.km && width("Offset", header) <= columns.offset)
        #expect(width("Reading", header) <= columns.reading && width("Age", header) <= columns.age)
        #expect(width(RoundtableText.sText(-20), bold) <= 46 && columns.reading >= 46)
        #expect(width(RoundtableText.ageText(59_000), age) <= columns.age)
        #expect(width(RoundtableText.ageText(3_540_000), age) <= columns.age)
        // A six-character call and its AWAY tag.
        #expect(width("AA5ABC", call) + 4 + width("AWAY", tag) + 6 <= station)
        // The phone's columns still fit its own room.
        #expect(RoundtableReadingColumns.regular.stationWidth(rowWidth: 402) >= station)
    }

    // MARK: Work per pass

    @Test("the widened list groups the rooms by band, lowest first, each by frequency")
    func wideListGroups() {
        func room(_ id: String, _ hz: Int64) -> RoundtableModel.RoomSummary {
            RoundtableModel.RoomSummary(id: id, band: "", family: "usb", hz: hz, state: "quiet", talkers: [],
                                        members: 1, messages: 0, last: 0, folded: false, start: nil, heard: 0,
                                        readings: [], lastMessage: nil, ended: nil)
        }
        let rooms = [room("usb-14250000", 14_250_000), room("lsb-7200000", 7_200_000),
                     room("usb-14200000", 14_200_000), room("lsb-3800000", 3_800_000)]
        let groups = RoundtableToolsList.groups(rooms)
        #expect(groups.map(\.chip.id) == ["80m", "40m", "20m"])
        #expect(groups.last?.rooms.map(\.id) == ["usb-14200000", "usb-14250000"])
        #expect(groups.map(\.chip.count) == [1, 1, 2])
        // The rows from the groups are the rows the chip gives.
        let rows = RoundtableToolsList.rows(ordered: groups[2].rooms, sliceRooms: [:], letters: [:],
                                            mentionCounts: [:], now: 0)
        #expect(rows == RoundtableToolsList.rows(rooms, chip: "20m", sliceRooms: [:], letters: [:],
                                                 mentionCounts: [:], now: 0))
    }

    @Test("scrolling the applet column does not redraw the room on every frame")
    func columnScrollKeepsTheRoom() async throws {
        let side = CGSize(width: 1376, height: 1032)
        let (model, station) = try await shotStation()
        model.phoneSettings.roundtableFirstRunNoteSeen = true
        try await station.deliverRoundtable(RoundtableSheetTests.boardScene())
        #expect(await settle { model.roundtable.room != nil && model.roundtable.available })
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: side)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(AppletShotRoot(model: model, columnShown: true, wide: false, detent: nil)
            .preferredColorScheme(.dark))
        host.view.frame = CGRect(origin: .zero, size: side)
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        // The column's scroll: the one on the right that is taller inside than out.
        func scrolls(_ view: UIView) -> [UIScrollView] {
            ((view as? UIScrollView).map { [$0] } ?? []) + view.subviews.flatMap(scrolls)
        }
        var column: UIScrollView?
        #expect(await settle {
            window.layoutIfNeeded()
            column = scrolls(window).first { scroll in
                let frame = scroll.convert(scroll.bounds, to: window)
                return frame.minX >= side.width - AppletColumn.width - 2 && frame.height > side.height / 2
                    && scroll.contentSize.height > scroll.bounds.height + 200
            }
            return column != nil
        })
        let scroll = try #require(column)
        try await Task.sleep(for: .milliseconds(500))
        RoundtableRoomView.passesForTesting = 0
        let frames = 40
        for frame in 1...frames {
            scroll.setContentOffset(CGPoint(x: 0, y: CGFloat(frame) * 4), animated: false)
            window.layoutIfNeeded()
            try await Task.sleep(for: .milliseconds(16))
        }
        let passes = RoundtableRoomView.passesForTesting
        // A pass or two for the room's own changes (its end leaving view, the box pinning, a second's tick of
        // the screen above), never one a frame.
        #expect(passes < frames / 4, "the room redrew \(passes) times in \(frames) scroll frames")
        await model.disconnect()
    }

    // MARK: Pictures

    @Test("shots: the applet, widened, keyed, the first-run line, upright and with the column hidden")
    func shots() async throws {
        let side = CGSize(width: 1376, height: 1032)
        let upright = CGSize(width: 1032, height: 1376)
        do {
            let (model, station) = try await shotStation()
            model.phoneSettings.roundtableFirstRunNoteSeen = true
            try await station.deliverRoundtable(RoundtableSheetTests.boardScene())
            #expect(await settle { model.roundtable.room != nil && model.roundtable.available })
            try await shoot("ipad-01-applet", model: model, size: side)
            try await shoot("ipad-02-widened", model: model, size: side, wide: true)
            model.main.transmit.tapPtt()
            #expect(await settle { model.main.transmit.ptt.transmitting })
            try await shoot("ipad-03-keyed", model: model, size: side)
            model.main.transmit.tapPtt()
            #expect(await settle { model.main.transmit.ptt.state == .idle })
            try await shoot("ipad-04-column-hidden-sheet", model: model, size: side, columnShown: false,
                            detent: .half)
            try await shoot("ipad-05-upright-sheet", model: model, size: upright, detent: .half)
            await model.disconnect()
        }
        do {
            let (model, station) = try await shotStation()
            var scene = RoundtableSheetTests.boardScene()
            scene.firstRunAnswered = false
            try await station.deliverRoundtable(scene)
            #expect(await settle { model.roundtable.room != nil && model.roundtable.askingFirstRun })
            try await shoot("ipad-06-first-run-line", model: model, size: side)
            await model.disconnect()
        }
    }

    // MARK: The sheet's height

    @Test("the sheet keeps half height on an iPad's band; a phone's short band on its side takes it full")
    func sheetHalfHeightByBand() async throws {
        let (model, station) = try await shotStation()
        model.phoneSettings.roundtableFirstRunNoteSeen = true
        try await station.deliverRoundtable(RoundtableSheetTests.boardScene())
        #expect(await settle { model.roundtable.room != nil })
        // The iPad Pro 11-inch upright, and the iPad mini on its side with the
        // column hidden and a Core's summary row: half height is under 350
        // points tall, with room for it.
        #expect(try await settledDetent(model, width: 834, fullHeight: 570) == .half)
        #expect(try await settledDetent(model, width: 546, fullHeight: 571) == .half)
        // The control, the tallest band a phone has on its side (a Pro Max with
        // no Core's summary row): too short for half height.
        #expect(try await settledDetent(model, width: 546, fullHeight: 340) == .full)
        await model.disconnect()
    }

    /// The detent a sheet opened at half height holds once it has decided
    /// whether it is compact, `width` across on a band `fullHeight` tall.
    private func settledDetent(_ model: AppModel, width: CGFloat, fullHeight: CGFloat) async throws
        -> RoundtableSheet.Detent {
        let half = MainScreen.roundtablePlace(bandHeight: fullHeight, detent: .half, gaugesFoot: nil, dialStrip: false)
        var detent = RoundtableSheet.Detent.half
        var decided = false
        let sheet = RoundtableSheet(roundtable: model.roundtable, transmit: model.main.transmit,
                                    slices: model.main.slices,
                                    detent: Binding(get: { detent }, set: { detent = $0 }), bandHeight: fullHeight,
                                    dialOn: false, linkUp: true, fullHeight: fullHeight,
                                    stationCallsign: "", stationGrid: "", firstRunNoteSeen: .constant(true),
                                    close: {}, back: {}, compactDecided: { decided = true })
            .frame(width: width, height: half.height)
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: CGSize(width: 1400, height: 1400))
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(sheet.preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        await ShotWait.laidOut(window)
        #expect(await ShotWait.until { decided }, "the sheet never decided whether it is compact")
        return detent
    }

    /// A server that speaks in rooms: "Tune A here" stands in the read bar.
    @Test("on the air by another key, an older server's Tune A here is gray and moves nothing", arguments: ["sheet", "applet"])
    func olderServerTuneOnAir(_ place: String) async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await shotStation()
        let transmit = model.main.transmit
        try await station.deliverRoundtable()
        #expect(await model.roundtable.read("cw-7030000") == nil)
        #expect(await settle { model.roundtable.room?.id == "cw-7030000" })
        #expect(!model.roundtable.frequencyAvailable)
        let view: AnyView = place == "sheet"
            ? AnyView(RoundtableSheet(roundtable: model.roundtable, transmit: transmit, slices: model.main.slices,
                                      detent: .constant(.full), bandHeight: 700, dialOn: false, linkUp: true, fullHeight: 700,
                                      stationCallsign: "KG4VCF", stationGrid: "", firstRunNoteSeen: .constant(true),
                                      close: {}, back: {}))
            : AnyView(RoundtableAppletRoom(roundtable: model.roundtable, transmit: transmit, slices: model.main.slices,
                                           stationCallsign: "KG4VCF", narrow: false, firstRunNoteSeen: .constant(true), askFirstRun: {}))
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(x: 0, y: 0, width: 390, height: 700)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(view.preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        func enabled() -> Bool? {
            SetupTypedEntryTests.element("roundtableTuneHere", in: window).map { !$0.accessibilityTraits.contains(.notEnabled) }
        }
        #expect(await settle { enabled() == true })
        let before = station.messages.count
        await station.deliver(.delta(.init(key: "radio", properties: [.init(name: "transmitting", value: .bool(true))])))
        #expect(await settle { enabled() == false })
        #expect(transmit.coreOnAir && !transmit.ptt.transmitting)
        #expect(SetupTypedEntryTests.element("roundtableTuneHereReason", in: window)?.accessibilityLabel == "Not while you transmit")
        _ = SetupTypedEntryTests.element("roundtableTuneHere", in: window)?.accessibilityActivate()
        try await Task.sleep(for: .milliseconds(500))
        #expect(!station.messages.dropFirst(before).contains { if case .propertyWrite = $0 { true } else { false } })
        #expect(model.roundtable.readingRoomId == "cw-7030000")
        await station.deliver(.delta(.init(key: "radio", properties: [.init(name: "transmitting", value: .bool(false))])))
        #expect(await settle { enabled() == true })
        await model.disconnect()
    }

    // MARK: Helpers

    private func shotStation() async throws -> (AppModel, FakeStation) {
        let store = try defaults()
        let model = AppModel(phoneSettings: PhoneSettings(defaults: store, isPad: true),
                             displaySettings: BandDisplaySettingsStore(defaults: store),
                             platform: platform.platform)
        model.main.transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let station = try FakeStation(additions: [.remoteTx, .roundtable])
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("", short: "", keyed: false)
                + [.init(ordinal: 3, name: "txSliceId", value: .i64(0)),
                   .init(ordinal: 17, name: "stopSerial", value: .i64(0))])))
        #expect(await settle { model.main.transmit.permitted && model.connection == .connected })
        try await MainScreenShotTests.fill(station)
        #expect(await settle { model.main.slices.entries.count == 2 })
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        return (model, station)
    }

    private func settle(seconds: Double = 30, _ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(50))
        }
        return condition()
    }

    private func shoot(_ name: String, model: AppModel, size: CGSize, columnShown: Bool = true,
                       wide: Bool = false, detent: RoundtableSheet.Detent? = nil) async throws {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        let root = AppletShotRoot(model: model, columnShown: columnShown, wide: wide, detent: detent)
        let host = ShotHosting.host(root.preferredColorScheme(.dark))
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let bandDraw = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        let band = model.main.band
        BandFlagShotTests.feed(band, width: bandDraw.requestedPixels, lines: Int(size.height * 2))
        try await ShotWait.requireBandShown(band, in: window, after: bandDraw)
        try await Task.sleep(for: .milliseconds(400))
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        if let directory = ProcessInfo.processInfo.environment["NEREUS_MAIN_SHOTS"], !directory.isEmpty,
           let data = image.pngData() {
            let url = URL(fileURLWithPath: directory).appendingPathComponent("roundtable-\(name).png")
            try data.write(to: url)
            print("Wrote \(url.path)")
        }
    }
}

/// The app's root on an iPad, as `RootView` lays it out.
private struct AppletShotRoot: View {
    @ObservedObject var model: AppModel
    let columnShown: Bool
    let wide: Bool
    let detent: RoundtableSheet.Detent?

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, columnShown: columnShown, roundtableSheet: detent,
                           roundtableWide: wide)
                TabBar(selection: .constant(.panadapter), sideways: proxy.size.width > proxy.size.height, iPad: true)
            }
        }
        .environment(\.horizontalSizeClass, .regular)
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
