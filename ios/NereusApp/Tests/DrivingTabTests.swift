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

    @Test("a hold: whole it switches and its lift is no tap; short, or slid off, it does not; refused, its lift taps")
    func pttHold() {
        let view = PttTapView(frame: CGRect(x: 0, y: 0, width: 300, height: 68))
        view.round = false
        var taps = 0
        var switches = 0
        var pressing: [Bool] = []
        var takes = true
        view.tap = { taps += 1 }
        view.hold = PttTapView.Hold(seconds: 60, pressing: { pressing.append($0) }, held: {
            switches += takes ? 1 : 0
            return takes
        })
        let middle = CGPoint(x: 150, y: 34)
        view.begin(at: middle)
        view.holdIsWhole()
        view.holdIsWhole()
        view.lift()
        #expect(taps == 0 && switches == 1 && pressing == [true, false])
        // Short: a tap.
        view.begin(at: middle)
        view.lift()
        view.holdIsWhole()
        #expect(taps == 1 && switches == 1)
        // A busy app hears of the lift before its timer runs: the touch's times tell a hold from a tap.
        view.begin(at: middle, time: 100)
        view.lift(time: 160)
        #expect(taps == 1 && switches == 2)
        view.begin(at: middle, time: 200)
        view.lift(time: 259)
        #expect(taps == 2 && switches == 2)
        (taps, switches) = (1, 1)
        // Drifting on the button still holds; off it, the hold is over.
        view.begin(at: middle)
        view.move(to: CGPoint(x: 180, y: 40))
        view.holdIsWhole()
        view.lift()
        #expect(taps == 1 && switches == 2)
        view.begin(at: middle)
        view.move(to: CGPoint(x: 150, y: 80))
        view.move(to: middle)
        view.holdIsWhole()
        view.lift()
        #expect(taps == 1 && switches == 2)
        // The system took the touch.
        view.begin(at: middle)
        view.end()
        view.holdIsWhole()
        #expect(taps == 1 && switches == 2)
        // On the air there is no hold, and it may go under the finger: a long press still unkeys.
        takes = false
        view.begin(at: middle)
        view.holdIsWhole()
        view.lift()
        #expect(taps == 2)
        takes = true
        view.begin(at: middle)
        view.hold = nil
        view.holdIsWhole()
        view.lift()
        #expect(taps == 3 && switches == 2 && pressing.last == false)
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

    @Test("the noise reduction list on the Settings page")
    func noiseList() async throws {
        let (model, _) = try await connected()
        try await shoot("driving-nr", DrivingNrList(rx: model.main.rx) {}.background(ChromeColours.panel),
                        size: CGSize(width: 402, height: 700))
        await model.disconnect()
    }

    // MARK: The road page

    typealias Rig = DrivingTransmitTests.Rig

    private static var upright: DrivingScreen {
        get throws { try #require(DrivingScreen.all.first { $0.description == "402-upright" }) }
    }

    private static func usable(_ id: String, _ window: DrivingWindow) throws -> Bool {
        try !#require(window.element(id), "\(id)").accessibilityTraits.contains(.notEnabled)
    }

    /// Presses a control as VoiceOver does.
    private static func press(_ id: String, _ window: DrivingWindow) async throws {
        #expect(try #require(window.element(id), "\(id)").accessibilityActivate(), "\(id)")
        await window.drawn()
    }

    /// The Core says `value` for slice A's `name`.
    private static func core(_ rig: Rig, _ entries: [LinkMessage.PropertyEntry]) async {
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: entries)))
        await rig.settled()
    }

    /// What was written to `name`, each write answered as the Core does.
    private static func written(_ rig: Rig, _ name: String) async -> [Double] {
        await rig.settled()
        var values: [Double] = []
        for case .propertyWrite(let write) in rig.fake.messages {
            for entry in write.properties where entry.name == name {
                switch entry.value {
                case .i64(let value), .enumeration(let value): values.append(Double(value))
                case .f64(let value): values.append(value)
                default: break
                }
            }
        }
        return values
    }

    private static func accept(_ rig: Rig) async {
        await rig.settled()
        guard case .propertyWrite(let write)? = rig.fake.messages.last(where: {
            if case .propertyWrite = $0 { return true }
            return false
        }) else {
            return
        }
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: write.key, properties: write.properties)))
        if let id = write.writeId {
            await rig.fake.deliver(.propertyResult(LinkMessage.PropertyResult(key: write.key, writeId: id, results:
                write.properties.map { .init(property: $0.name, accepted: true, reason: "", value: $0) })))
        }
        await rig.settled()
    }

    @Test("the arrows move the slice to the next whole step", .timeLimit(.minutes(2)))
    func arrows() async throws {
        let rig = try await Rig()
        await Self.core(rig, [.init(ordinal: 1, name: "frequency", value: .f64(7_236_400)),
                              .init(ordinal: 6, name: "stepHz", value: .i64(1_000))])
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingTuneUp", window)
        #expect(await Self.written(rig, "frequency") == [7_237_000])
        await Self.accept(rig)
        try await Self.press("drivingTuneDown", window)
        #expect(await Self.written(rig, "frequency") == [7_237_000, 7_236_000])
        await window.close()
        await rig.end()
    }

    @Test("volume moves by 5 and stops at the Core's ends; up unmutes, down does not; mute is this phone's alone",
          .timeLimit(.minutes(2)))
    func volume() async throws {
        let rig = try await Rig()
        await Self.core(rig, [.init(ordinal: 7, name: "afGain", value: .i64(40))])
        let window = try await DrivingWindow(rig, screen: Self.upright)
        #expect(await Eventually.holds { rig.model.main.rx.afGain == 40 })
        await window.drawn()
        try await Self.press("drivingVolumeUp", window)
        #expect(await Self.written(rig, "afGain") == [45])
        await Self.accept(rig)
        await Self.core(rig, [.init(ordinal: 7, name: "afGain", value: .i64(40))])
        try await Self.press("drivingVolumeDown", window)
        #expect(await Self.written(rig, "afGain") == [45, 35])
        await Self.accept(rig)

        // Muted.
        let before = rig.fake.messages.count
        try await Self.press("drivingMute", window)
        #expect(rig.model.audioMuted)
        let mute = try #require(window.element("drivingMute"))
        #expect(mute.accessibilityLabel == "Muted" && mute.accessibilityTraits.contains(.selected))
        await rig.settled()
        #expect(!rig.fake.messages.dropFirst(before).contains {
            if case .propertyWrite = $0 { return true }
            return false
        }, "mute wrote to the Core")
        try await Self.press("drivingVolumeDown", window)
        #expect(rig.model.audioMuted)
        await Self.accept(rig)
        try await Self.press("drivingVolumeUp", window)
        #expect(!rig.model.audioMuted)
        #expect(await Self.written(rig, "afGain") == [45, 35, 30, 35])
        await Self.accept(rig)

        // The ends.
        let count = await Self.written(rig, "afGain").count
        for (end, up) in [(100.0, true), (0.0, false)] {
            await Self.core(rig, [.init(ordinal: 7, name: "afGain", value: .i64(Int64(end)))])
            #expect(await Eventually.holds { rig.model.main.rx.afGain == end })
            DrivingVolume(app: rig.model, station: rig.station).press(up: up)
        }
        #expect(await Self.written(rig, "afGain").count == count)
        await window.close()
        await rig.end()
    }

    @Test("volume on a slice this phone only listens to moves this phone's own level, never the slice's AF gain",
          .timeLimit(.minutes(2)))
    func listenedVolume() async throws {
        let rig = try await Rig()
        await rig.fake.deliver(SeveralDevicesScreenTests.access(0, incarnation: 40, controller: "shack-desktop", revision: 12))
        await rig.setCapabilities([SliceAccess.capability: .i64(2)])
        rig.model.main.slices.thisDeviceId = DrivingTransmitTests.phoneId
        #expect(await Eventually.holds { rig.station.inView?.listening == true })
        let slices = rig.station.slices
        slices.setListenLevel(0, level: 0.4, muted: false)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        func percent() -> Int { Int((slices.listenLevel(0).level * 100).rounded()) }
        try #require(percent() == 40)
        try await Self.press("drivingVolumeUp", window)
        #expect(percent() == 45)
        #expect(window.element("drivingVolumeUp")?.accessibilityValue == "45")
        try await Self.press("drivingVolumeDown", window)
        try await Self.press("drivingVolumeDown", window)
        #expect(percent() == 35)
        #expect(await Self.written(rig, "afGain").isEmpty)
        await window.close()
        await rig.end()
    }

    @Test("a held button acts at once, again after half a second and then every 0.13 s, until it is let go",
          .timeLimit(.minutes(1)))
    func repeats() async {
        let clock = HandClock()
        let held = DrivingRepeat(clock: clock)
        var count = 0
        // The button sleeps off the main queue: its time runs only once the clock holds it.
        func waits() async {
            #expect(await Eventually.holds { clock.waiting == 1 })
        }
        held.begin { count += 1 }
        #expect(count == 1)
        await waits()
        clock.advance(by: .milliseconds(490))
        #expect(clock.waiting == 1 && count == 1)
        clock.advance(by: .milliseconds(10))
        #expect(await Eventually.holds { count == 2 })
        for more in 3...5 {
            await waits()
            clock.advance(by: .milliseconds(120))
            #expect(clock.waiting == 1 && count == more - 1)
            clock.advance(by: .milliseconds(10))
            #expect(await Eventually.holds { count == more })
        }
        await waits()
        held.end()
        #expect(await Eventually.holds { clock.waiting == 0 })
        clock.advance(by: .seconds(2))
        await MainQueue.drained()
        await MainQueue.drained()
        #expect(count == 5)
    }

    @Test("PTT: a swipe does nothing, a tap in its corner keys, and the TX pill stands in the top row",
          .timeLimit(.minutes(2)))
    func ptt() async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        #expect(try #require(window.element("drivingPtt")).accessibilityValue == "PTT, Tap \u{B7} slice A")
        #expect(window.element("txPill") == nil)
        let surface = try #require(window.views(PttTapView.self).first)
        surface.begin(at: CGPoint(x: 150, y: 40))
        surface.move(to: CGPoint(x: 161, y: 40))
        surface.lift()
        await rig.expectKeys(0)
        surface.begin(at: CGPoint(x: 2, y: 2))
        surface.lift()
        #expect(await rig.keyed())
        await window.drawn()
        #expect(try #require(window.element("drivingPtt")).accessibilityTraits.contains(.selected))
        #expect(window.element("txPill") != nil)
        for id in ["drivingLock", "drivingSettings", "drivingUnlock"] {
            #expect(window.element(id) == nil, "\(id)")
        }
        #expect(try !Self.usable("drivingTuneUp", window) && !Self.usable("drivingTuneDown", window))
        #expect(try !Self.usable("drivingBandButton", window) && !Self.usable("drivingSlice", window))
        #expect(try !Self.usable("drivingMode", window))
        #expect(try Self.usable("drivingVolumeUp", window) && Self.usable("drivingMute", window))
        #expect(try #require(window.element("drivingMeter")).accessibilityLabel == "Transmit power")
        surface.begin(at: CGPoint(x: 2, y: 2))
        surface.lift()
        #expect(await Eventually.holds { !rig.fake.keyed })
        await window.close()
        await rig.end()
    }

    @Test("on the air by VOX or CW: both pages show PTT red with the clock, and Stop; Stop and a tap on PTT each end it, with VOX left on",
          .timeLimit(.minutes(2)), arguments: [DrivingModel.Page.road, .settings], [false, true])
    func onTheAirWithoutPtt(_ page: DrivingModel.Page, byStop: Bool) async throws {
        let rig = try await Rig()
        rig.page.open(page)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        #expect(window.element("txPill") == nil)
        // The Core has counted 75 seconds of it, as when the app comes back to a key already on.
        await rig.fake.deliver(TransmitScreenTests.txStateDelta([
            .init(ordinal: 0, name: "keyed", value: .bool(true)),
            .init(ordinal: 27, name: "keyedForSeconds", value: .i64(75)),
        ]))
        #expect(await Eventually.holds { rig.transmit.transmittingHere })
        await window.drawn()
        #expect(rig.transmit.ptt.state == .idle && rig.page.page == page)
        let ptt = try #require(window.element("drivingPtt"))
        #expect(ptt.accessibilityTraits.contains(.selected))
        #expect(ptt.accessibilityValue?.hasPrefix("TX, 1:") == true, "\(ptt.accessibilityValue ?? "")")
        let pill = try #require(window.element("txPill"))
        #expect(pill.accessibilityLabel?.hasPrefix("Transmitting, 1:") == true, "\(pill.accessibilityLabel ?? "")")
        for id in ["drivingLock", "drivingSettings", "drivingDone"] {
            #expect(window.element(id) == nil, "\(id)")
        }

        if byStop {
            #expect(pill.accessibilityActivate())
        } else {
            let surface = try #require(window.views(PttTapView.self).first)
            surface.begin(at: CGPoint(x: 20, y: 20))
            surface.lift()
        }
        await rig.settled()
        #expect(rig.unkeys == 1)
        await rig.expectKeys(0)
        #expect(!rig.fake.messages.contains {
            if case .propertyWrite(let write) = $0 { return write.key == TransmitModel.transmitKey }
            return false
        }, "VOX was switched")
        await rig.onAir(false)
        #expect(await Eventually.holds { !rig.transmit.transmittingHere })
        await window.drawn()
        #expect(window.element("txPill") == nil)
        #expect(window.element("drivingPtt")?.accessibilityValue == "PTT, Tap \u{B7} slice A")
        await window.close()
        await rig.end()
    }

    @Test("a receive-only Core: PTT is dimmed and stays in its place", .timeLimit(.minutes(2)))
    func receiveOnly() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        let frame = try #require(window.element("drivingPtt")).accessibilityFrame
        let corner = CGPoint(x: frame.minX + 24, y: frame.midY)
        let bright = Pixels.colour(window.image(), at: corner)
        await rig.setCapabilities(["txPermitted": .bool(false),
                                   "txRefusalReason": .utf8("This Core is set to receive only."),
                                   "txRefusalCode": .utf8(TransmitTakeModel.receiveOnlyCode)])
        #expect(await Eventually.holds { rig.transmit.permission?.code == TransmitTakeModel.receiveOnlyCode })
        await window.drawn()
        // The same face, so only the dimming can change its color.
        #expect(rig.transmit.ptt.state == .idle)
        let dimmed = Pixels.colour(window.image(), at: corner)
        #expect(dimmed.red < bright.red * 0.8, "\(bright) became \(dimmed)")
        #expect(try #require(window.element("drivingPtt")).accessibilityFrame == frame)
        #expect(try Self.usable("drivingPtt", window))
        await window.close()
        await rig.end()
    }

    @Test("PTT's second line, in each state")
    func pttWords() {
        let ready = PttController.Snapshot()
        let moving = DrivingTransmit.Moving(sliceId: 1, letter: "B")
        func sub(_ moving: DrivingTransmit.Moving? = nil, letter: String? = "A", linkUp: Bool = true) -> String {
            DrivingPtt.words(ready, clock: "0:12", moving: moving, letter: letter, linkUp: linkUp).sub
        }
        #expect(sub() == "Tap \u{B7} slice A")
        #expect(sub(letter: nil) == "Tap")
        #expect(sub(moving) == "Moving to slice B")
        #expect(sub(moving, linkUp: false) == "No link")
    }

    @Test("VOX's button in words, in each state")
    func voxWords() {
        let ready = PttController.Snapshot()
        let moving = DrivingTransmit.Moving(sliceId: 1, letter: "B")
        func words(_ moving: DrivingTransmit.Moving? = nil, slice: String? = "A", linkUp: Bool = true, onAir: Bool = false,
                   on: Bool = false, arming: Bool = false) -> String {
            let words = DrivingPtt.voxWords(ready, clock: "0:12", moving: moving, slice: slice, linkUp: linkUp, onAir: onAir,
                                            on: on, arming: arming)
            return words.label + ", " + words.sub
        }
        #expect(words() == "VOX, Off \u{B7} tap")
        #expect(words(on: true) == "VOX, On \u{B7} slice A")
        #expect(words(slice: nil, on: true) == "VOX, On")
        #expect(words(on: true, arming: true) == "VOX, Wait")
        #expect(words(moving) == "VOX, Moving to slice B")
        #expect(words(linkUp: false, on: true) == "VOX, No link")
        #expect(words(onAir: true, on: true) == "TX, 0:12")
        #expect(DrivingPtt.holdText(voxButton: false) == "Hold for VOX" && DrivingPtt.holdText(voxButton: true) == "Hold for PTT")
    }

    @Test("VOX's button on both pages, off and on, by VoiceOver's action and a tap", .timeLimit(.minutes(2)),
          arguments: [DrivingModel.Page.road, .settings])
    func voxButton(_ page: DrivingModel.Page) async throws {
        let rig = try await Rig()
        await rig.readyForVox()
        try await rig.nameInView()
        rig.page.open(page)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        let frame = try #require(window.element("drivingPtt")).accessibilityFrame
        let change = try #require(window.element("drivingPtt")?.accessibilityCustomActions?.first { $0.name == "Change to VOX" })
        #expect(change.actionHandler?(change) == true)
        await window.drawn()
        #expect(rig.driving.voxButton)
        #expect(window.element("drivingPtt")?.accessibilityValue == "VOX, Off \u{B7} tap")
        #expect(window.element("drivingPtt")?.accessibilityFrame == frame)
        try window.write("vox-off-\(page)")

        let surface = try #require(window.views(PttTapView.self).first)
        surface.begin(at: CGPoint(x: 20, y: 20))
        surface.lift()
        await rig.answerVox(true)
        #expect(await Eventually.holds { rig.driving.voxOn && !rig.transmit.voxArming })
        await window.drawn()
        let ptt = try #require(window.element("drivingPtt"))
        #expect(ptt.accessibilityValue == "VOX, On \u{B7} slice A" && ptt.accessibilityTraits.contains(.selected))
        try window.write("vox-on-\(page)")
        #expect(ptt.accessibilityCustomActions?.contains { $0.name == "Change to PTT" } == true)

        rig.page.lock()
        await window.drawn()
        #expect(window.element("drivingPtt")?.accessibilityCustomActions?.isEmpty != false)
        await window.close()
        await rig.end()
    }

    @Test("a page behind another tab has no PTT for VoiceOver", .timeLimit(.minutes(2)))
    func hiddenPtt() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright, onScreen: false)
        #expect(window.element("drivingPtt") == nil && window.views(PttTapView.self).isEmpty)
        await window.close()
        await rig.end()
    }

    @Test("a locked page grays tuning and keeps PTT, volume and mute; one action of VoiceOver's unlocks",
          .timeLimit(.minutes(2)))
    func locked() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingLock", window)
        #expect(rig.page.locked)
        #expect(window.element("drivingLock") == nil && window.element("drivingSettings") == nil)
        for id in ["drivingTuneUp", "drivingTuneDown", "drivingBandButton", "drivingFrequency", "drivingSlice", "drivingMode"] {
            #expect(try !Self.usable(id, window), "\(id)")
            #expect(window.element(id)?.accessibilityHint == "Locked", "\(id)")
        }
        #expect(try !Self.usable("drivingBand", window) && window.element("drivingBand")?.accessibilityHint == "Locked")
        #expect(DrivingUnlockButton.shake(3, reduceMotion: false) == 3 && DrivingUnlockButton.shake(3, reduceMotion: true) == 0)
        for id in ["drivingPtt", "drivingVolumeUp", "drivingVolumeDown", "drivingMute", "drivingUnlock"] {
            #expect(try Self.usable(id, window), "\(id)")
        }
        try await Self.press("tab.setup", window)
        #expect(rig.page.shakes == 1)
        try await Self.press("drivingUnlock", window)
        #expect(!rig.page.locked && window.element("drivingLock") != nil)
        await window.close()
        await rig.end()
    }

    @Test("a lost link: no reading, every radio control grayed, and PTT says so", .timeLimit(.minutes(2)))
    func lostLink() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await rig.loseLink()
        await window.drawn()
        for id in ["drivingPtt", "drivingTuneUp", "drivingTuneDown", "drivingVolumeUp", "drivingVolumeDown",
                   "drivingBandButton", "drivingSlice", "drivingMode", "drivingFrequency"] {
            #expect(try !Self.usable(id, window), "\(id)")
        }
        #expect(try #require(window.element("drivingPtt")).accessibilityValue == "PTT, No link")
        #expect(try #require(window.element("drivingMeter")).accessibilityValue == "No signal reading")
        await window.close()
        await rig.end()
    }

    @Test("a locked slice, and one another device controls: the arrows are grayed with the reason", .timeLimit(.minutes(2)))
    func reasons() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await Self.core(rig, [.init(ordinal: 35, name: "locked", value: .bool(true))])
        #expect(await Eventually.holds { rig.page.tuning.reason != nil })
        await window.drawn()
        #expect(try !Self.usable("drivingTuneUp", window) && Self.usable("drivingVolumeUp", window))
        #expect(window.element("drivingReason")?.accessibilityLabel == "Slice A is locked.")
        await Self.core(rig, [.init(ordinal: 35, name: "locked", value: .bool(false))])
        await rig.fake.deliver(SeveralDevicesScreenTests.access(0, incarnation: 40, controller: "shack-desktop", revision: 12))
        await rig.setCapabilities([SliceAccess.capability: .i64(2)])
        rig.model.main.slices.thisDeviceId = DrivingTransmitTests.phoneId
        #expect(await Eventually.holds { rig.station.inView?.listening == true })
        await window.drawn()
        let owner = try #require(rig.station.inView?.ownerLine)
        #expect(try !Self.usable("drivingTuneUp", window) && !Self.usable("drivingBandButton", window))
        #expect(window.element("drivingReason")?.accessibilityLabel == owner)
        #expect(try #require(window.element("drivingBandButton")).accessibilityHint == owner)
        #expect(try !Self.usable("drivingMode", window) && #require(window.element("drivingMode")).accessibilityHint == owner)
        await window.close()
        await rig.end()
    }

    @Test("a Core that sends no bands: Band is grayed and says why", .timeLimit(.minutes(2)))
    func noBands() async throws {
        let rig = try await Rig()
        let json = try #require(MainScreenTests.catalogueJSON())
        var object = try #require(JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any])
        object["bands"] = nil
        let older = String(decoding: try JSONSerialization.data(withJSONObject: object), as: UTF8.self)
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(older)),
            .init(ordinal: 1, name: "revision", value: .i64(3)),
        ])))
        #expect(await Eventually.holds { rig.station.slices.catalog?.bands?.isEmpty != false })
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        let band = try #require(window.element("drivingBandButton"))
        #expect(band.accessibilityTraits.contains(.notEnabled) && band.accessibilityHint == "Needs a newer Core")
        #expect(try Self.usable("drivingPtt", window))
        await window.close()
        await rig.end()
    }

    @Test("the frequency opens the wheel and closes it, Done closes it, and VoiceOver turns it a step at a time",
          .timeLimit(.minutes(2)))
    func wheel() async throws {
        let rig = try await Rig()
        await Self.core(rig, [.init(ordinal: 1, name: "frequency", value: .f64(7_236_400)),
                              .init(ordinal: 6, name: "stepHz", value: .i64(1_000))])
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingFrequency", window)
        #expect(rig.page.page == .wheel && window.element("drivingTuneUp") == nil)
        let step = try #require(window.element("drivingWheelStep"))
        #expect(step.accessibilityValue == "1 kHz" && !step.accessibilityTraits.contains(.notEnabled))
        let wheel = try #require(window.element("drivingWheel"))
        #expect(wheel.accessibilityTraits.contains(.adjustable) && wheel.accessibilityValue == "7.236.400")
        wheel.accessibilityIncrement()
        #expect(await Self.written(rig, "frequency") == [7_237_000])
        await Self.accept(rig)
        await window.drawn()
        #expect(window.element("drivingWheel")?.accessibilityValue == "7.237.000")
        #expect(window.element("drivingFrequency")?.accessibilityValue == "7.237.000")
        window.element("drivingWheel")?.accessibilityDecrement()
        #expect(await Self.written(rig, "frequency") == [7_237_000, 7_236_000])
        await Self.accept(rig)
        try await Self.press("drivingFrequency", window)
        #expect(rig.page.page == .road && window.element("drivingTuneUp") != nil)
        try await Self.press("drivingFrequency", window)
        try await Self.press("drivingWheelDone", window)
        #expect(rig.page.page == .road && window.element("drivingWheel") == nil)
        await window.close()
        await rig.end()
    }

    @Test("a Core that lists no steps: Step is grayed and says why, and the wheel still turns", .timeLimit(.minutes(2)))
    func noSteps() async throws {
        let rig = try await Rig()
        let json = try #require(MainScreenTests.catalogueJSON())
        var object = try #require(JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any])
        object["tuneSteps"] = [Any]()
        let older = String(decoding: try JSONSerialization.data(withJSONObject: object), as: UTF8.self)
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(older)),
            .init(ordinal: 1, name: "revision", value: .i64(3)),
        ])))
        #expect(await Eventually.holds { rig.station.slices.catalog?.tuneSteps.isEmpty == true })
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingFrequency", window)
        let step = try #require(window.element("drivingWheelStep"))
        #expect(step.accessibilityTraits.contains(.notEnabled) && step.accessibilityHint == "Needs a newer Core")
        #expect(try Self.usable("drivingWheel", window))
        // Its rise is over.
        try await Task.sleep(for: .milliseconds(300))
        await window.drawn()
        try window.write("wheel-nosteps-402-upright", folder: "wheel")
        await window.close()
        await rig.end()
    }

    // MARK: The band, slice and step pages

    /// The commands of `verb` the Core received, each with its slice and band.
    private static func asked(_ rig: Rig, _ verb: String) async -> [[String: LinkMessage.PropertyValue]] {
        await rig.settled()
        return rig.fake.messages.compactMap(TransmitScreenTests.invoke).filter { $0.verb == verb }
            .map { Dictionary($0.args.map { ($0.name, $0.value) }) { one, _ in one } }
    }

    /// Slice `id` as the Core makes it: on `pan`, not active.
    static func slice(_ id: Int, hz: Double = 14_250_000, band: Int64 = 5, mode: Int64 = 1, pan: String = "pan-0") -> LinkMessage {
        .objectCreate(LinkMessage.ObjectCreate(key: "slice:\(id)", className: "SliceModel", properties: [
            .init(ordinal: 1, name: "frequency", value: .f64(hz)), .init(ordinal: 2, name: "dspMode", value: .enumeration(mode)),
            .init(ordinal: 3, name: "filterLow", value: .i64(100)), .init(ordinal: 4, name: "filterHigh", value: .i64(2_900)),
            .init(ordinal: 6, name: "stepHz", value: .i64(100)), .init(ordinal: 11, name: "active", value: .bool(false)),
            .init(ordinal: 12, name: "txSlice", value: .bool(false)), .init(ordinal: 13, name: "sliceIndex", value: .i64(Int64(id))),
            .init(ordinal: 14, name: "band", value: .enumeration(band)), .init(ordinal: 27, name: "panKey", value: .utf8(pan)),
        ]))
    }

    /// The Core makes `id` this phone's active slice.
    private static func activate(_ rig: Rig, _ id: Int) async {
        for entry in rig.station.controlled {
            await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:\(entry.id)", properties: [
                .init(ordinal: 11, name: "active", value: .bool(entry.id == id)),
            ])))
        }
        #expect(await Eventually.holds { rig.station.inView?.id == id })
    }

    private static func lit(_ id: String, _ window: DrivingWindow) throws -> Bool {
        try #require(window.element(id), "\(id)").accessibilityTraits.contains(.selected)
    }

    @Test("the band page: the Core's bands in its order; another opens through the Core, the lit one only closes",
          .timeLimit(.minutes(2)))
    func bandPage() async throws {
        let rig = try await Rig()
        await Self.core(rig, [.init(ordinal: 14, name: "band", value: .enumeration(3))])
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingBandButton", window)
        #expect(rig.page.page == .band && window.element("drivingPtt") == nil)
        let bands = try #require(rig.station.slices.catalog?.bands)
        try #require(bands.count == 12)
        let frames = try bands.map { try #require(window.element("drivingBandPick.\($0.label)"), "\($0.label)").accessibilityFrame }
        for (one, next) in zip(frames, frames.dropFirst()) {
            #expect(next.minY > one.minY || (next.minY == one.minY && next.minX > one.minX), "out of the Core's order")
        }
        #expect(window.element("drivingBandPick.40")?.accessibilityLabel == "40 m")
        #expect(window.element("drivingBandPick.WWV")?.accessibilityLabel == "WWV")
        #expect(try bands.filter { try Self.lit("drivingBandPick.\($0.label)", window) }.map(\.label) == ["40"])
        try await Self.press("drivingBandPick.20", window)
        #expect(rig.page.page == .road)
        #expect(await Self.asked(rig, PanSheetModel.selectBandVerb) == [["sliceId": .i64(0), "band": .i64(5)]])
        #expect(await Eventually.holds { rig.station.inView?.band == 5 })
        await window.drawn()
        #expect(window.element("drivingBandButton")?.accessibilityValue == "20 m")

        try await Self.press("drivingBandButton", window)
        #expect(try Self.lit("drivingBandPick.20", window))
        try await Self.press("drivingBandPick.20", window)
        #expect(rig.page.page == .road)
        #expect(await Self.asked(rig, PanSheetModel.selectBandVerb).count == 1, "the lit band sent something")

        // Refused: the Core's words stand on the road page, until a tap.
        rig.fake.refuseNext(PanSheetModel.selectBandVerb, reason: "This radio has no 160 m filter.")
        try await Self.press("drivingBandButton", window)
        #expect(window.element("drivingNote") == nil)
        try await Self.press("drivingBandPick.160", window)
        #expect(await Eventually.holds { rig.page.note != nil })
        await window.drawn()
        #expect(window.element("drivingNote")?.accessibilityLabel == "This radio has no 160 m filter.")
        // It does not come back with the next page.
        try await Self.press("drivingBandButton", window)
        try await Self.press("drivingPageClose", window)
        #expect(rig.page.page == .road && window.element("drivingNote") == nil)
        #expect(rig.order.isEmpty)
        await window.close()
        await rig.end()
    }

    @Test("the slice page lists this phone's slices; a tap brings one into view and moves no transmit",
          .timeLimit(.minutes(2)))
    func slicePage() async throws {
        let rig = try await Rig()
        await Self.core(rig, [.init(ordinal: 14, name: "band", value: .enumeration(3))])
        await rig.fake.deliver(Self.slice(2))
        // Slice C is another device's; this phone listens to it.
        await rig.fake.deliver(SeveralDevicesScreenTests.access(2, incarnation: 40, controller: "shack-desktop", revision: 12))
        await rig.setCapabilities([SliceAccess.capability: .i64(2)])
        rig.model.main.slices.thisDeviceId = DrivingTransmitTests.phoneId
        #expect(await Eventually.holds { rig.station.slices.entries.contains { $0.id == 2 && $0.listening } })
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingSlice", window)
        #expect(rig.page.page == .slices)
        #expect(window.element("drivingSlicePick.A")?.accessibilityLabel == "Slice A, 7.236.400, 40 m, LSB")
        #expect(try Self.lit("drivingSlicePick.A", window) && !Self.lit("drivingSlicePick.B", window))
        #expect(window.element("drivingSlicePick.C") == nil, "a slice this phone only listens to is listed")
        try await Self.press("drivingSlicePick.B", window)
        #expect(rig.page.page == .road)
        #expect(await Self.asked(rig, BandSlicesModel.activateVerb) == [["sliceId": .i64(1)]])
        await Self.activate(rig, 1)

        // The one in view only closes the page.
        await window.drawn()
        try await Self.press("drivingSlice", window)
        try await Self.press("drivingSlicePick.B", window)
        #expect(rig.page.page == .road)
        #expect(await Self.asked(rig, BandSlicesModel.activateVerb).count == 1)
        #expect(rig.order.isEmpty, "a slice's button moved transmit or keyed")
        await window.close()
        await rig.end()
    }

    @Test("two pans: both pans' slices are listed, and a tap makes that slice's pan the one the toolbar acts on",
          .timeLimit(.minutes(2)))
    func slicesOnTwoPans() async throws {
        let rig = try await Rig(inView: 1, pans: 2)
        let screen = try #require(DrivingScreen.all.first { $0.description == "ipad-mini-sideways" })
        let second = rig.model.main.toolbarPan
        try #require(second != .first)
        let window = try await DrivingWindow(rig, screen: screen)
        await window.drawn()
        for (id, pan) in [("A", PanIdentity.first), ("B", second)] {
            try await Self.press("drivingSlice", window)
            try await Self.press("drivingSlicePick.\(id)", window)
            #expect(rig.page.page == .road)
            #expect(await Eventually.holds { rig.model.main.toolbarPan == pan && rig.station.inView?.slice.letter == id })
            await window.drawn()
        }
        await rig.settled()
        #expect(rig.order.isEmpty)
        await window.close()
        await rig.end()
    }

    /// The fake's own answer to the press makes slice B again, which this
    /// phone already has, so the new slice, C, comes when the test sends it.
    @Test("New slice: the slice that appears comes into view, and then the band page opens on it", .timeLimit(.minutes(2)))
    func newSlice() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingSlice", window)
        try await Self.press("drivingNewSlice", window)
        #expect(rig.page.addingSlice)
        // A second press adds no second slice.
        #expect(try !Self.usable("drivingNewSlice", window))
        rig.page.addSlice()
        #expect(await Self.asked(rig, PanSheetModel.addSliceVerb) == [["panId": .utf8("pan-0")]])
        rig.clock.advance(by: .milliseconds(4_900))
        await rig.fake.deliver(Self.slice(2))
        #expect(await Eventually.holds { rig.station.controlled.count == 3 })
        // Not the band page yet: a band picked now would open on slice A.
        await rig.settled()
        #expect(rig.page.page == .slices && rig.station.inView?.id == 0)
        #expect(await Self.asked(rig, BandSlicesModel.activateVerb) == [["sliceId": .i64(2)]])
        await Self.activate(rig, 2)
        #expect(await Eventually.holds { rig.page.page == .band })
        #expect(!rig.page.addingSlice)
        await window.drawn()
        #expect(try Self.lit("drivingBandPick.20", window))
        #expect(rig.order.isEmpty)
        await window.close()
        await rig.end()
    }

    @Test("New slice: nothing for 5 seconds, or the page closed: a slice that comes later is only listed",
          .timeLimit(.minutes(2)), arguments: [false, true])
    func newSliceTooLate(closed: Bool) async throws {
        let rig = try await Rig()
        rig.page.open(.slices)
        rig.page.addSlice()
        #expect(rig.page.addingSlice)
        await rig.settled()
        if closed {
            rig.page.close()
            rig.page.open(.slices)
        } else {
            rig.clock.advance(by: .milliseconds(4_999))
            await rig.settled()
            #expect(rig.page.addingSlice)
            rig.clock.advance(by: .milliseconds(1))
        }
        #expect(await Eventually.holds { !rig.page.addingSlice })
        await rig.fake.deliver(Self.slice(2))
        #expect(await Eventually.holds { rig.station.controlled.count == 3 })
        #expect(await Self.asked(rig, BandSlicesModel.activateVerb).isEmpty)
        #expect(rig.page.page == .slices && rig.station.inView?.id == 0)
        await rig.end()
    }

    @Test("New slice: the Core's refusal shows and the page stays; at the radio's limit it is grayed with the app's words",
          .timeLimit(.minutes(2)))
    func newSliceRefused() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingSlice", window)
        rig.fake.refuseNext(PanSheetModel.addSliceVerb, reason: "The radio has no more slices.")
        try await Self.press("drivingNewSlice", window)
        #expect(await Eventually.holds { rig.page.note != nil })
        await window.drawn()
        #expect(window.element("drivingNote")?.accessibilityLabel == "The radio has no more slices.")
        #expect(try rig.page.page == .slices && !rig.page.addingSlice && Self.usable("drivingNewSlice", window))

        await rig.setCapabilities(["effectiveMaxSlices": .i64(2)])
        let main = rig.model.main
        #expect(await Eventually.holds { main.pan.sliceLimitReached })
        await window.drawn()
        let words = try #require(main.pan.addSliceOnPanReason(radio: main.radioName))
        #expect(words.hasSuffix("runs two slices."))
        #expect(try !Self.usable("drivingNewSlice", window))
        #expect(window.element("drivingNewSlice")?.accessibilityHint == words)
        let before = await Self.asked(rig, PanSheetModel.addSliceVerb).count
        rig.page.addSlice()
        #expect(await Self.asked(rig, PanSheetModel.addSliceVerb).count == before)
        #expect(rig.order.isEmpty)
        await window.close()
        await rig.end()
    }

    @Test("the step page: each of the Core's steps, the slice's lit; a tap sets it and goes back to the wheel",
          .timeLimit(.minutes(2)))
    func stepPage() async throws {
        let rig = try await Rig()
        await Self.core(rig, [.init(ordinal: 6, name: "stepHz", value: .i64(100))])
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingFrequency", window)
        try await Self.press("drivingWheelStep", window)
        #expect(rig.page.page == .steps)
        let steps = try #require(rig.station.slices.catalog?.tuneSteps)
        try #require(steps.count > 5)
        for step in steps {
            let id = "drivingStepPick.\(Int(step.hz))"
            #expect(try #require(window.element(id), "\(id)").accessibilityLabel == step.label)
            #expect(try Self.lit(id, window) == (step.hz == 100))
        }
        try await Self.press("drivingStepPick.1000", window)
        #expect(rig.page.page == .wheel)
        #expect(await Self.written(rig, "stepHz") == [1_000])
        await Self.accept(rig)
        await window.drawn()
        #expect(window.element("drivingWheelStep")?.accessibilityValue == "1 kHz")
        rig.page.close()
        rig.page.open(.steps)
        rig.page.pickStep(100)
        #expect(rig.page.page == .road)
        #expect(await Self.written(rig, "stepHz") == [1_000, 100])
        await window.close()
        await rig.end()
    }

    // MARK: The mode page

    /// The mode writes the Core received: each slice's key and mode.
    private static func modeWrites(_ rig: Rig) async -> [String] {
        await rig.settled()
        return rig.fake.messages.flatMap { message -> [String] in
            guard case .propertyWrite(let write) = message else { return [] }
            return write.properties.filter { $0.name == "dspMode" }.map { "\(write.key) \($0.value)" }
        }
    }

    private static func wrote(_ slice: Int, _ mode: Int64) -> String {
        "slice:\(slice) \(LinkMessage.PropertyValue.enumeration(mode))"
    }

    /// The Core's catalogue again, changed.
    static func catalogue(_ rig: Rig, _ change: (inout [String: Any]) -> Void) async throws {
        let json = try #require(MainScreenTests.catalogueJSON())
        var object = try #require(JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any])
        change(&object)
        let changed = String(decoding: try JSONSerialization.data(withJSONObject: object), as: UTF8.self)
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(changed)),
            .init(ordinal: 1, name: "revision", value: .i64(3)),
        ])))
    }

    @Test("the mode page: the Core's modes in its order; another is one write for the slice in view, the lit one only closes",
          .timeLimit(.minutes(2)))
    func modePage() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        let letter = try #require(window.element("drivingSlice"))
        #expect(letter.accessibilityLabel == "Slice A" && letter.accessibilityHint == "Opens the slices")
        let button = try #require(window.element("drivingMode"))
        #expect(button.accessibilityLabel == "Mode, LSB" && button.accessibilityHint == "Opens the modes")
        try await Self.press("drivingMode", window)
        #expect(rig.page.page == .modes && window.element("drivingPtt") == nil)
        let modes = try #require(rig.station.slices.catalog?.offeredModes)
        try #require(modes.count == 16)
        let frames = try modes.map { try #require(window.element("drivingModePick.\($0.label)"), "\($0.label)").accessibilityFrame }
        for (one, next) in zip(frames, frames.dropFirst()) {
            #expect(next.minY > one.minY || (next.minY == one.minY && next.minX > one.minX), "out of the Core's order")
        }
        #expect(try modes.filter { try Self.lit("drivingModePick.\($0.label)", window) }.map(\.label) == ["LSB"])
        #expect(window.element("drivingModePick.RADE2-U")?.accessibilityLabel == "RADE2-U (Experimental)")
        try await Self.press("drivingModePick.USB", window)
        #expect(rig.page.page == .road)
        #expect(await Self.modeWrites(rig) == [Self.wrote(0, 1)])
        await Self.accept(rig)
        await window.drawn()
        #expect(window.element("drivingMode")?.accessibilityLabel == "Mode, USB")

        try await Self.press("drivingMode", window)
        try await Self.press("drivingModePick.USB", window)
        #expect(rig.page.page == .road)
        #expect(await Self.modeWrites(rig).count == 1, "the lit mode sent something")

        // From Settings, and back there.
        try await Self.press("drivingSettings", window)
        try await Self.press("drivingMode", window)
        try await Self.press("drivingModePick.RADE2-U", window)
        #expect(rig.page.page == .settings)
        #expect(await Self.modeWrites(rig) == [Self.wrote(0, 1), Self.wrote(0, 14)])
        await Self.accept(rig)
        await window.drawn()
        #expect(window.element("drivingMode")?.accessibilityLabel == "Mode, RADE2-U (Experimental)")
        // Off the page a pick does nothing.
        rig.page.pickMode(1)
        #expect(await Self.modeWrites(rig).count == 2)
        #expect(await Self.asked(rig, BandSlicesModel.activateVerb).isEmpty)
        #expect(rig.order.isEmpty, "a mode moved transmit or keyed")
        await window.close()
        await rig.end()
    }

    @Test("a refused mode: the Core's words show on the road page, and the button reads the old mode", .timeLimit(.minutes(2)))
    func refusedMode() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingMode", window)
        try await Self.press("drivingModePick.AM", window)
        #expect(await Self.modeWrites(rig) == [Self.wrote(0, 6)])
        guard case .propertyWrite(let write)? = rig.fake.messages.last(where: {
            if case .propertyWrite = $0 { return true }
            return false
        }), let id = write.writeId else {
            Issue.record("no write")
            return
        }
        await rig.fake.deliver(.propertyResult(LinkMessage.PropertyResult(key: write.key, writeId: id, results: [
            .init(property: "dspMode", accepted: false, reason: "This radio cannot do that.",
                  value: .init(ordinal: 2, name: "dspMode", value: .enumeration(0))),
        ])))
        #expect(await Eventually.holds { rig.station.slices.refusal?.text == "This radio cannot do that." })
        await window.drawn()
        #expect(rig.page.page == .road && window.element("drivingMode")?.accessibilityLabel == "Mode, LSB")
        try window.write("road-refused-402-upright", folder: "modes")
        await window.close()
        await rig.end()
    }

    @Test("two pans, transmit on slice A: a mode goes to the slice in view alone, and transmit stays", .timeLimit(.minutes(2)))
    func modeOnTwoPans() async throws {
        let rig = try await Rig(inView: 1, onAir: 0, pans: 2)
        rig.page.open(.modes)
        rig.page.pickMode(6)
        #expect(rig.page.page == .road)
        #expect(await Self.modeWrites(rig) == [Self.wrote(1, 6)])
        await Self.accept(rig)
        rig.page.open(.slices)
        rig.page.pickSlice(0)
        #expect(await Eventually.holds { rig.station.inView?.id == 0 })
        await rig.settled()
        rig.page.open(.modes)
        rig.page.pickMode(1)
        #expect(await Self.modeWrites(rig) == [Self.wrote(1, 6), Self.wrote(0, 1)])
        #expect(rig.order.isEmpty, "a mode moved transmit or keyed")
        await rig.end()
    }

    @Test("the mode button is grayed while transmit moves, and reads two dashes with no slice", .timeLimit(.minutes(2)))
    func modeGates() async throws {
        let rig = try await Rig(inView: 1)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        #expect(try Self.usable("drivingMode", window))
        rig.driving.tap()
        #expect(rig.driving.moving != nil)
        await window.drawn()
        #expect(try !Self.usable("drivingMode", window) && !Self.usable("drivingSlice", window))
        rig.driving.cancel()
        for id in [0, 1] {
            await rig.fake.deliver(.objectDestroy(LinkMessage.ObjectDestroy(key: "slice:\(id)", className: "SliceModel")))
        }
        #expect(await Eventually.holds { rig.station.inView == nil })
        await window.drawn()
        #expect(try !Self.usable("drivingMode", window) && Self.usable("drivingSlice", window))
        #expect(window.element("drivingMode")?.accessibilityLabel == "Mode, none")
        #expect(window.element("drivingSlice")?.accessibilityLabel == "No slice")
        try window.write("road-noslice-402-upright", folder: "modes")
        #expect(await Self.modeWrites(rig).isEmpty)
        await window.close()
        await rig.end()
    }

    @Test("a Core that offers no modes: the page says so and nothing can be tapped", .timeLimit(.minutes(2)))
    func noModes() async throws {
        let rig = try await Rig()
        try await Self.catalogue(rig) { $0["modes"] = [Any]() }
        #expect(await Eventually.holds { rig.station.slices.catalog?.offeredModes.isEmpty == true })
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingMode", window)
        #expect(rig.page.page == .modes)
        #expect(window.element("drivingNote")?.accessibilityLabel == "Needs a newer Core")
        #expect(window.element("drivingModePick.LSB") == nil)
        rig.page.pickMode(0)
        #expect(rig.page.page == .modes)
        #expect(await Self.modeWrites(rig).isEmpty)
        await window.close()
        await rig.end()
    }

    @Test("a lost link grays every button of the four pages, and Close still closes", .timeLimit(.minutes(2)))
    func pagesWithNoLink() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await rig.loseLink()
        for (page, id) in [(DrivingModel.Page.band, "drivingBandPick.40"), (.steps, "drivingStepPick.100"),
                           (.modes, "drivingModePick.LSB"),
                           (.slices, "drivingNewSlice")] {
            rig.page.open(page)
            await window.drawn()
            #expect(try !Self.usable(id, window) && #require(window.element(id)).accessibilityHint == "No link", "\(id)")
            try await Self.press("drivingPageClose", window)
            #expect(rig.page.page == .road)
        }
        await window.close()
        await rig.end()
    }

    @Test("Settings opens the rows with PTT, and Done goes back", .timeLimit(.minutes(2)))
    func settingsPage() async throws {
        let rig = try await Rig()
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingSettings", window)
        #expect(rig.page.page == .settings)
        for id in ["drivingRfPower", "drivingAgc", "drivingPtt", "drivingSlice", "drivingMode"] {
            #expect(window.element(id) != nil, "\(id)")
        }
        try await Self.press("drivingDone", window)
        #expect(rig.page.page == .road && window.element("drivingMeter") != nil)
        await window.close()
        await rig.end()
    }

    // MARK: The Settings page

    /// Everything a Settings row needs from the Core and this phone, so none is grayed.
    static func live(_ rig: Rig) async {
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(name: "stepHz", value: .i64(1_000)), .init(name: "nbMode", value: .enumeration(1)),
            .init(name: "activeNr", value: .enumeration(2)), .init(name: "agcThreshold", value: .i64(-80)),
            .init(name: "autoAgcEnabled", value: .bool(false)), .init(name: "anfEnabled", value: .bool(false)),
            .init(name: "snbEnabled", value: .bool(false)),
        ])))
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [
            .init(name: "power", value: .i64(60)), .init(name: "tunePowerForTxBand", value: .i64(10)),
            .init(name: "tuneDrivePowerSource", value: .i64(1)), .init(name: "micGainDb", value: .i64(-6)),
            .init(name: "voxThresholdDb", value: .i64(-40)), .init(name: "antiVoxRun", value: .bool(false)),
            .init(name: "antiVoxGainDb", value: .i64(0)),
        ])))
        rig.transmit.microphoneLineChanged(true)
        #expect(await Eventually.holds {
            let modes = rig.model.main.modes
            return rig.station.inView?.stepHz == 1_000 && modes.agcThreshold == -80 && modes.autoAgc == false
                && modes.micGainDb == -6 && rig.transmit.tunePowerSourceReason == nil && rig.transmit.antiVoxGainDb == 0
                && rig.transmit.rfPower == 60 && DrivingReasons.transmit(rig.transmit).isEmpty
        }, "\(DrivingReasons.transmit(rig.transmit))")
    }

    /// The Core holds RF Power on 20 m, where slice A now is, to `watts`.
    static func limit(_ rig: Rig, watts: Int) async {
        await rig.setCapabilities([PowerLimits.capability: .i64(1)])
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 14, name: "band", value: .enumeration(5)),
        ])))
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [
            .init(ordinal: 120, name: "limitPowerByBandJson", value: .utf8("{\"20m\":\(watts)}")),
        ])))
        #expect(await Eventually.holds { rig.transmit.limitInForce(.rfPower) == Double(watts) })
    }

    /// One control of each row, top to bottom, as tall as its row.
    static let settingsRows = ["drivingNB", "drivingRxWidthUp", "drivingRfPowerUp", "drivingStepUp", "drivingAgcUp",
                               "drivingMicGainUp", "drivingTunePowerUp", "drivingTxWidthUp", "drivingVoxLevelUp",
                               "drivingAntiVoxGainUp"]

    @Test("Settings: the ten rows in order, the first three 71 points tall and the rest 44, all in view with PTT",
          .timeLimit(.minutes(2)))
    func settingsRowSizes() async throws {
        let rig = try await Rig()
        await Self.live(rig)
        rig.page.open(.settings)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        let frames = try Self.settingsRows.map { try #require(window.element($0), "\($0)").accessibilityFrame }
        for (index, frame) in frames.enumerated() {
            #expect(abs(frame.height - (index < 3 ? DrivingLayout.largeRow : DrivingLayout.smallRow)) < 0.5,
                    "\(Self.settingsRows[index]) is \(frame.height) tall")
            #expect(index == 0 || frame.minY >= frames[index - 1].maxY, "\(Self.settingsRows[index]) is out of order")
        }
        let ptt = try #require(window.element("drivingPtt")).accessibilityFrame
        #expect(window.safeFrame.contains(ptt) && (frames.last?.maxY ?? .infinity) <= ptt.minY)
        let scroll = try #require(window.scrollViews.first)
        #expect(scroll.contentSize.height <= scroll.bounds.height + 0.5,
                "the rows scroll: \(scroll.contentSize.height) in \(scroll.bounds.height)")
        #expect(window.element("drivingRowReason0") == nil)
        await window.close()
        await rig.end()
    }

    @Test("Settings: what a press on each row sends the Core", .timeLimit(.minutes(2)))
    func settingsPresses() async throws {
        let rig = try await Rig()
        await Self.live(rig)
        rig.page.open(.settings)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        let presses: [(id: String, name: String, value: Double)] = [
            ("drivingAgcUp", "agcThreshold", -75), ("drivingMicGainUp", "micGainDb", -5),
            ("drivingVoxLevelDown", "voxThresholdDb", -42), ("drivingAntiVoxGainDown", "antiVoxGainDb", -2),
            ("drivingTxWidthUp", "filterHigh", 3_000), ("drivingRfPowerUp", "power", 65),
            ("drivingStepDown", "stepHz", 500),
        ]
        for press in presses {
            try await Self.press(press.id, window)
            #expect(await Self.written(rig, press.name) == [press.value], "\(press.id)")
            await Self.accept(rig)
            await window.drawn()
        }
        try await Self.press("drivingTunePowerUp", window)
        #expect(await Self.asked(rig, "setTunePowerForTxBand") == [["watts": .i64(15)]])
        #expect(rig.order.isEmpty)
        await window.close()
        await rig.end()
    }

    @Test("RF Power at the band's limit: + sends nothing more; a drag past it sends its own value, and the bar shows the limit",
          .timeLimit(.minutes(2)))
    func settingsPowerLimit() async throws {
        let rig = try await Rig()
        await Self.live(rig)
        await Self.limit(rig, watts: 40)
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [.init(name: "power", value: .i64(38))])))
        #expect(await Eventually.holds { rig.transmit.rfPower == 38 })
        rig.page.open(.settings)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingRfPowerUp", window)
        #expect(await Self.written(rig, "power") == [40])
        await Self.accept(rig)
        await window.drawn()
        try await Self.press("drivingRfPowerUp", window)
        #expect(await Self.written(rig, "power") == [40])

        // A finger from 40 past the limit, as the row holds it.
        var draft = SliderGestureDraft()
        var way = DrivingDrag()
        let slider = SliderFinger(draft: Binding(get: { draft }, set: { draft = $0 }), pacer: SliderSendPacer()) {
            rig.transmit.setRfPower($0)
        }
        DrivingFinger(way: Binding(get: { way }, set: { way = $0 }), slider: slider,
                      range: rig.transmit.powerControl.range, width: 200)
            .lift(at: CGSize(width: 80, height: 0), model: 40)
        #expect(await Self.written(rig, "power") == [40, 80])
        await window.drawn()
        #expect(window.element("drivingRfPower")?.accessibilityValue == "40, limit 40")
        try window.write("settings-limit-402-upright", folder: "settings")
        await window.close()
        await rig.end()
    }

    @Test("the red mark stands at the limit on a level dragged past it")
    func limitMark() throws {
        func image(limit: Double?) throws -> CGImage {
            let renderer = ImageRenderer(content: DrivingValueFace(text: "40", fraction: 0.8, limit: limit)
                .frame(width: 200, height: 44))
            renderer.scale = 1
            return try #require(renderer.uiImage?.cgImage)
        }
        /// The columns with red in them.
        func red(_ image: CGImage) throws -> [Int] {
            let width = image.width
            var bytes = [UInt8](repeating: 0, count: width * image.height * 4)
            let context = try #require(CGContext(data: &bytes, width: width, height: image.height, bitsPerComponent: 8,
                                                 bytesPerRow: width * 4, space: CGColorSpaceCreateDeviceRGB(),
                                                 bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
            context.draw(image, in: CGRect(x: 0, y: 0, width: width, height: image.height))
            return (0..<width).filter { x in
                (0..<image.height).contains { y in
                    let at = (y * width + x) * 4
                    return Int(bytes[at]) > Int(bytes[at + 1]) + 50 && Int(bytes[at]) > Int(bytes[at + 2]) + 50
                }
            }
        }
        let marked = try red(image(limit: 0.4))
        #expect(!marked.isEmpty && marked.allSatisfy { abs($0 - 80) <= 5 }, "red at \(marked)")
        #expect(try red(image(limit: nil)).isEmpty)
    }

    @Test("Settings: each grayed row says why, once, in whole words; a Core that lacks a control says it needs a newer one",
          .timeLimit(.minutes(2)))
    func settingsReasons() async throws {
        typealias Reason = DrivingReasons.Reason
        #expect(DrivingReasons.lines([Reason(row: "NB", words: "One."), Reason(row: "VOX", words: "Two."),
                                      Reason(row: "ANF", words: "One."), Reason(row: "SNB", words: "One.")])
            == ["NB, ANF and SNB: One.", "VOX: Two."])
        // Slice B is as an older Core sends one, with no noise or AGC-T.
        let rig = try await Rig(inView: 1)
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [
            .init(name: "tuneDrivePowerSource", value: .i64(0)),
        ])))
        #expect(await Eventually.holds { rig.transmit.tunePowerSourceReason != nil && rig.model.main.rx.noise.contains { $0.reason != nil } })
        rig.page.open(.settings)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        for id in ["drivingNB", "drivingANF", "drivingSNB", "drivingNr", "drivingAgcUp", "drivingAutoAgc", "drivingTunePowerUp"] {
            #expect(try !Self.usable(id, window), "\(id)")
        }
        let shown = (0..<8).compactMap { window.element("drivingRowReason\($0)")?.accessibilityLabel }
        #expect(shown.first?.hasPrefix("NB, ANF, SNB, NR") == true && shown.first?.hasSuffix(": Needs a newer Core") == true, "\(shown)")
        let tune = try #require(rig.transmit.tunePowerSourceReason)
        #expect(shown.contains("Tune Power: " + tune), "\(shown)")
        // The last can be brought above PTT.
        let scroll = try #require(window.scrollViews.first)
        scroll.setContentOffset(CGPoint(x: 0, y: max(scroll.contentSize.height - scroll.bounds.height, 0)), animated: false)
        await window.drawn()
        let last = try #require(window.element("drivingRowReason\(shown.count - 1)")).accessibilityFrame
        #expect(last.maxY <= (try #require(window.element("drivingPtt")).accessibilityFrame.minY))
        await window.close()
        await rig.end()
    }

    @Test("Settings: on the air the TX pill stands for Done and the link, and Done comes back after", .timeLimit(.minutes(2)))
    func settingsOnTheAir() async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        rig.page.open(.settings)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        #expect(window.element("drivingDone") != nil && window.element("txPill") == nil)
        try await rig.tapAndKey()
        await window.drawn()
        #expect(rig.page.page == .settings)
        #expect(window.element("txPill") != nil && window.element("drivingDone") == nil && window.element("drivingSlice") != nil)
        await rig.unkey()
        #expect(await Eventually.holds { !rig.transmit.report.keyed })
        await window.drawn()
        #expect(window.element("drivingDone") != nil && window.element("txPill") == nil)
        await window.close()
        await rig.end()
    }

    @Test("Settings: the noise reduction list leaves PTT and Done in reach; a pick sends it and closes the list",
          .timeLimit(.minutes(2)))
    func settingsNoiseList() async throws {
        let rig = try await Rig()
        await Self.live(rig)
        rig.page.open(.settings)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await window.drawn()
        try await Self.press("drivingNr", window)
        #expect(window.element(DrivingNrList.identifier) != nil)
        #expect(try Self.usable("drivingPtt", window) && Self.usable("drivingDone", window))
        try window.write("settings-nr-402-upright", folder: "settings")
        try await Self.press("drivingNr-NR4", window)
        #expect(window.element(DrivingNrList.identifier) == nil)
        #expect(await Self.written(rig, "activeNr") == [4])
        await window.close()

        // On the smallest phone, held sideways.
        let small = try #require(DrivingScreen.all.first { $0.description == "small-sideways-default" })
        let sideways = try await DrivingWindow(rig, screen: small)
        await sideways.drawn()
        try await Self.press("drivingNr", sideways)
        #expect(sideways.element("drivingNr-NNR") != nil)
        #expect(try Self.usable("drivingPtt", sideways) && Self.usable("drivingDone", sideways))
        try sideways.write("settings-nr-small-sideways", folder: "settings")
        await sideways.close()
        await rig.end()
    }

    @Test("Settings: a lost link grays every row, and Done still goes back", .timeLimit(.minutes(2)))
    func settingsLostLink() async throws {
        let rig = try await Rig()
        await Self.live(rig)
        rig.page.open(.settings)
        let window = try await DrivingWindow(rig, screen: Self.upright)
        await rig.loseLink()
        await window.drawn()
        for id in Self.settingsRows + ["drivingPtt"] {
            #expect(try !Self.usable(id, window), "\(id)")
        }
        try await Self.press("drivingDone", window)
        #expect(rig.page.page == .road)
        await window.close()
        await rig.end()
    }

    @Test("a slice's letter is dark on a light color and white on a dark one")
    func sliceLetters() {
        for light in ["#00D4FF", "#FF40FF", "#40FF40", "#FFFF00", "#FFA000", "#8090A0", "#FFFFFF"] {
            #expect(DrivingSliceBadge.isLight(light), "\(light)")
        }
        for dark in ["#000000", "#0000FF", "#800000", "#004080", "#602080"] {
            #expect(!DrivingSliceBadge.isLight(dark), "\(dark)")
        }
    }

    // MARK: The meter

    @Test("the meter runs from S1 to 60 over S9, with every other S-unit and 20 dB marked")
    func meterScale() throws {
        let meter = try #require(BandFlagShotTests.catalogue()?.meters.sMeter)
        #expect(DrivingMeter.fraction(-121, meter) == 0 && DrivingMeter.fraction(-13, meter) == 1)
        #expect(DrivingMeter.fraction(-140, meter) == 0 && DrivingMeter.fraction(0, meter) == 1)
        #expect(abs(DrivingMeter.fraction(-73, meter) - 48.0 / 108) < 1e-9)
        let marks = DrivingMeter.marks(meter)
        #expect(marks.map(\.label) == ["1", "3", "5", "7", "9", "+20", "+40", "+60"])
        #expect(marks.filter(\.over).map(\.label) == ["+20", "+40", "+60"])
        #expect(DrivingMeter.powerMarks(top: 120).map(\.label) == ["0", "25", "50", "75", "100 W"])
        #expect(DrivingMeter.powerMarks(top: 2000).map(\.label) == ["0", "500", "1000", "1500", "2000"])
        #expect(DrivingMeter.powerMarks(top: 0).isEmpty)
        let dbm = DrivingMeter.words("-72.4 dBm")
        #expect(dbm.value == "-72.4" && dbm.unit == "dBm")
        let units = DrivingMeter.words("S9+13")
        #expect(units.value == "S9+13" && units.unit == nil)
    }

    /// Without a digit after the point a glance reads the S-unit; the phone's
    /// "Show decimal point in readouts" sets the other units only.
    @Test("S-units are whole on the Driving page whatever the decimal setting says; dBm and uV follow it")
    func wholeSUnits() throws {
        let meter = try IPadLayoutTests.meters().sMeter
        for decimal in [true, false] {
            let shown = DrivingMeter.shown(SMeterReadout(unit: .sUnits, showDecimal: decimal))
            for (dbm, words) in [(-71.6, "S9+13"), (-85, "S9"), (-103.5, "S5"), (-140, "S0")] {
                #expect(shown.text(dbm: dbm, meter: meter) == words && shown.spoken(dbm: dbm, meter: meter) == words)
            }
            for unit in [SMeterUnit.dBm, .microvolts] {
                let readout = SMeterReadout(unit: unit, showDecimal: decimal)
                #expect(DrivingMeter.shown(readout) == readout)
            }
        }
        let dbm = try #require(DrivingMeter.shown(SMeterReadout(unit: .dBm, showDecimal: true)).text(dbm: -71.6, meter: meter))
        #expect(DrivingMeter.words(dbm).value == "-71.6" && DrivingMeter.words(dbm).unit == "dBm")
    }

    @Test("a reading that rounds to nothing over S9 is S9; from 1 dB over it says how much")
    func justOverS9() throws {
        let meter = try IPadLayoutTests.meters().sMeter
        let s9 = meter.s9Dbm
        let shown = DrivingMeter.shown(SMeterReadout(unit: .sUnits, showDecimal: true))
        for (over, words) in [(-6, "S8"), (0, "S9"), (0.1, "S9"), (0.4, "S9"), (1, "S9+1"), (10, "S9+10"), (13, "S9+13")] {
            #expect(DrivingMeter.atS9(shown.text(dbm: s9 + over, meter: meter)) == words)
            #expect(DrivingMeter.atS9(shown.spoken(dbm: s9 + over, meter: meter)) == words)
        }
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
