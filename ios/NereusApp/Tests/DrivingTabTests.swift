// NereusSDR for iOS: the Driving tab: what a press changes, what it sends the Core, and how it looks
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

@Suite("Driving tab", .serialized)
@MainActor
struct DrivingTabTests {
    // MARK: What one press changes

    @Test("a press moves to the next whole multiple and stops at the range's ends")
    func nextValue() {
        let range = StationCatalog.Range(min: 0, max: 100, step: 1)
        #expect(DrivingSteps.next(from: 60, up: true, press: 5, in: range) == 65)
        #expect(DrivingSteps.next(from: 60, up: false, press: 5, in: range) == 55)
        #expect(DrivingSteps.next(from: 62, up: true, press: 5, in: range) == 65)
        #expect(DrivingSteps.next(from: 62, up: false, press: 5, in: range) == 60)
        #expect(DrivingSteps.next(from: 98, up: true, press: 5, in: range) == 100)
        #expect(DrivingSteps.next(from: 0, up: false, press: 5, in: range) == 0)
        let negative = StationCatalog.Range(min: -80, max: 0, step: 1)
        #expect(DrivingSteps.next(from: -37, up: true, press: 2, in: negative) == -36)
        #expect(DrivingSteps.next(from: -37, up: false, press: 2, in: negative) == -38)
        #expect(DrivingSteps.powerPress(range) == 5)
        #expect(DrivingSteps.powerPress(StationCatalog.Range(min: 0, max: 10, step: 1)) == 1)
    }

    @Test("a press at a power limit goes no higher, and one down begins at the limit")
    func pressAtTheLimit() {
        let range = StationCatalog.Range(min: 0, max: 100, step: 1)
        func press(_ value: Double, up: Bool, limit: Double?) -> Double? {
            DrivingSteps.pressed(from: value, up: up, press: 5, in: range, limit: limit)
        }
        #expect(press(35, up: true, limit: 42) == 40)
        #expect(press(40, up: true, limit: 42) == 42)
        #expect(press(42, up: true, limit: 42) == nil)
        // The Core's value past the limit: the number shows 42.
        #expect(press(80, up: true, limit: 42) == nil)
        #expect(press(80, up: false, limit: 42) == 40)
        #expect(press(80, up: true, limit: nil) == 85)
        #expect(press(100, up: true, limit: nil) == nil)
        #expect(press(0, up: false, limit: 42) == nil)
    }

    @Test("the filter presets go by width, each press one preset")
    func presets() {
        let presets = [2900, 2700, 2400, 2450].enumerated().map { index, width in
            RxPanelModel.Preset(slot: index, name: "F\(index)", text: "", lowHz: 100, highHz: 100 + Int64(width), lit: false)
        }
        #expect(DrivingSteps.preset(from: 2400, wider: true, in: presets)?.highHz == 2550)
        #expect(DrivingSteps.preset(from: 2500, wider: true, in: presets)?.highHz == 2800)
        #expect(DrivingSteps.preset(from: 2700, wider: false, in: presets)?.highHz == 2550)
        #expect(DrivingSteps.preset(from: 2900, wider: true, in: presets) == nil)
        #expect(DrivingSteps.preset(from: nil, wider: true, in: presets) == nil)
    }

    @Test("the TX filter's high edge stays in its range and above the low edge")
    func txEdge() {
        #expect(DrivingSteps.txHighEdge(from: 2900, lowHz: 100, up: true) == 3000)
        #expect(DrivingSteps.txHighEdge(from: 2850, lowHz: 100, up: false) == 2800)
        #expect(DrivingSteps.txHighEdge(from: 10_000, lowHz: 100, up: true) == 10_000)
        #expect(DrivingSteps.txHighEdge(from: 400, lowHz: 300, up: false) == 400)
    }

    // MARK: A finger on a level

    /// A finger on a level at 80 of 100, its bar 200 wide, as the row holds it.
    @MainActor private final class FingerRig {
        let clock = TestLinkClock()
        lazy var pacer = SliderSendPacer(clock: clock)
        var draft = SliderGestureDraft()
        var way = DrivingDrag()
        var sent: [Double] = []
        var usable = true

        var finger: DrivingFinger {
            DrivingFinger(way: Binding(get: { self.way }, set: { self.way = $0 }),
                          slider: SliderFinger(draft: Binding(get: { self.draft }, set: { self.draft = $0 }), pacer: pacer) {
                              self.sent.append($0)
                          }, range: usable ? StationCatalog.Range(min: 0, max: 100, step: 1) : nil, width: 200)
        }

        func move(_ x: CGFloat, _ y: CGFloat = 0) { finger.move(by: CGSize(width: x, height: y), model: 80) }
        func lift(_ x: CGFloat, _ y: CGFloat = 0) { finger.lift(at: CGSize(width: x, height: y), model: 80) }
        func cancel() { finger.cancel(model: 80) }
    }

    @Test("a drag ends where the finger lifts: past its last move, and with no move at all")
    func liftIsTheLastValue() async {
        let rig = FingerRig()
        rig.move(-20)
        await rig.clock.advance(by: 10)
        rig.move(-40)
        rig.lift(-120)
        #expect(rig.sent == [70, 20])
        rig.lift(-100)
        #expect(rig.sent == [70, 20, 30])
        await rig.clock.advance(by: 200)
        #expect(rig.sent == [70, 20, 30], "a value went after the last one")
        #expect(rig.draft.value == nil && !rig.draft.editing)
    }

    @Test("a touch the phone takes away sends nothing more, and the level is the Core's again")
    func takenAwaySendsNothingMore() async {
        let rig = FingerRig()
        rig.move(-20)
        rig.move(-60)
        rig.cancel()
        #expect(rig.draft.value == nil && !rig.draft.editing)
        await rig.clock.advance(by: 200)
        #expect(rig.sent == [70])
        // The next drag begins from the Core's value, whichever way the last went.
        rig.move(2, 20)
        rig.cancel()
        rig.lift(-40)
        #expect(rig.sent == [70, 60])
        rig.cancel()
        #expect(rig.sent == [70, 60], "the end of a drag after its lift sent a value")
    }

    @Test("a drag up or down scrolls the page and sends nothing, however it goes on; the next one starts afresh")
    func scrollSendsNothing() async {
        let rig = FingerRig()
        rig.move(4, 14)
        rig.move(-90, 20)
        rig.lift(-90, 20)
        await rig.clock.advance(by: 200)
        #expect(rig.sent.isEmpty && rig.draft.value == nil)
        rig.lift(-60)
        #expect(rig.sent == [50])
    }

    @Test("a drag back to where it began, and one on a level that cannot change, send nothing")
    func noChangeSendsNothing() async {
        let rig = FingerRig()
        rig.lift(0.4)
        rig.usable = false
        rig.move(-50)
        rig.lift(-90)
        await rig.clock.advance(by: 200)
        #expect(rig.sent.isEmpty && !rig.draft.editing)
    }

    @Test("the wide PTT keys from its corners; the round one does not")
    func pttCorners() {
        for round in [true, false] {
            let view = PttTapView(frame: CGRect(x: 0, y: 0, width: 300, height: 68))
            view.round = round
            var taps = 0
            view.tap = { taps += 1 }
            view.begin(at: CGPoint(x: 5, y: 5))
            view.lift()
            #expect(taps == (round ? 0 : 1))
            // A swipe across it never keys.
            view.begin(at: CGPoint(x: 150, y: 34))
            view.move(to: CGPoint(x: 200, y: 34))
            view.lift()
            #expect(taps == (round ? 0 : 1))
        }
    }

    // MARK: On a Core

    @Test("TX width moves only the high edge at the Core")
    func txWidthWrites() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        let high = try #require(transmit.txFilterHighHz)
        let low = try #require(transmit.txFilterLowHz)
        let start = station.messages.count
        transmit.stepTxFilterHigh(up: true)
        await TransmitScreenTests.barrier(model, station)
        let written = station.messages.dropFirst(start).flatMap { message -> [LinkMessage.PropertyEntry] in
            if case .propertyWrite(let write) = message {
                return write.properties
            }
            return []
        }
        #expect(written.map(\.name) == ["filterHigh"])
        #expect(written.first?.value == .i64(DrivingSteps.txHighEdge(from: high, lowHz: low, up: true)))
        await model.disconnect()
    }

    @Test("the Driving tab upright, on its side, on a small phone and on an iPad", .timeLimit(.minutes(5)))
    func shots() async throws {
        let (model, _) = try await connected()
        for (name, size) in [("upright", CGSize(width: 402, height: 778)), ("small", CGSize(width: 375, height: 647)),
                             ("sideways", CGSize(width: 750, height: 382)), ("ipad", CGSize(width: 744, height: 1089))] {
            try await shoot("driving-\(name)", DrivingShotRoot(model: model, sideways: name == "sideways",
                                                              iPad: name == "ipad"), size: size)
        }
        try await shoot("driving-nr", DrivingNrList(rx: model.main.rx) {}.background(ChromeColours.panel),
                        size: CGSize(width: 402, height: 700))
        await model.disconnect()
    }

    // MARK: Inside

    private func connected() async throws -> (AppModel, FakeStation) {
        let defaults = try #require(UserDefaults(suiteName: "DrivingTabTests"))
        let settings = PhoneSettings(defaults: defaults)
        settings.drivingMode = true
        let model = AppModel(phoneSettings: settings, displaySettings: BandDisplaySettingsStore(defaults: defaults))
        let station = try FakeStation(additions: [.remoteTx])
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        let json = try #require(ModesTabBindingTests.catalogueJSON(ModesTabBindingTests.anan))
        await station.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(json)),
            .init(ordinal: 1, name: "revision", value: .i64(2)),
        ])))
        await station.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 1, name: "frequency", value: .f64(14_255_000)),
            .init(ordinal: 58, name: "nbMode", value: .enumeration(1)),
            .init(ordinal: 59, name: "activeNr", value: .enumeration(2)),
        ])))
        await TransmitScreenTests.fillTransmit(station)
        try #require(await settle {
            model.main.transmit.settingsEditable && !model.main.rx.presets.isEmpty
                && model.main.transmit.txFilterHighHz != nil && model.main.slices.active != nil
        })
        return (model, station)
    }

    private func settle(_ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(30)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(50))
        }
        return condition()
    }

    private func shoot(_ name: String, _ view: some View, size: CGSize) async throws {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(view.preferredColorScheme(.dark))
        host.view.frame = window.frame
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        await ShotWait.laidOut(window)
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        if let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty,
           let data = image.pngData() {
            try data.write(to: URL(fileURLWithPath: directory).appendingPathComponent("\(name).png"))
        }
    }
}

/// The page over the tab bar, as the app sets them.
private struct DrivingShotRoot: View {
    @ObservedObject var model: AppModel
    let sideways: Bool
    let iPad: Bool

    var body: some View {
        VStack(spacing: 0) {
            if let driving = model.drivingModel() {
                DrivingTab(app: model, main: model.main, flow: ConnectionFlow.live(app: model, kind: .phone),
                           driving: driving)
            }
            TabBar(selection: .constant(.driving), sideways: sideways, iPad: iPad, drivingMode: true)
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
