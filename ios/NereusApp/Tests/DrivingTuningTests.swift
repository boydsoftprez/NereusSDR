// NereusSDR for iOS: the Driving page's tuning: every way of it lands on whole steps, with its haptics and its limits
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusLink
import NereusMirror
@testable import NereusSDR
import Testing
import UIKit

/// R-IOS-64: arrows, drag, tap and wheel move the slice in view by whole steps.
@Suite("Driving tuning", .serialized)
@MainActor
struct DrivingTuningTests {
    private static let sliceHz = 7_236_400.0
    private static let width = 400.0
    private static let frame = 1.0 / 120
    /// A sixtieth of a second and a little, so no tick is held back.
    private static let slow = 0.02

    // MARK: Whole steps

    @Test("the next whole step each way, from an offset frequency and from a whole one")
    func nextStep() {
        #expect(DrivingTuning.next(from: 7_236_400, stepHz: 1_000, up: true) == 7_237_000)
        #expect(DrivingTuning.next(from: 7_236_400, stepHz: 1_000, up: false) == 7_236_000)
        #expect(DrivingTuning.next(from: 7_236_000, stepHz: 1_000, up: true) == 7_237_000)
        #expect(DrivingTuning.next(from: 7_236_000, stepHz: 1_000, up: false) == 7_235_000)
        #expect(DrivingTuning.next(from: 7_236_405, stepHz: 10, up: true) == 7_236_410)
        #expect(DrivingTuning.next(from: 7_236_405, stepHz: 10, up: false) == 7_236_400)
        #expect(DrivingTuning.next(from: 400, stepHz: 1_000, up: false) == 0)
        #expect(DrivingTuning.next(from: 0, stepHz: 1_000, up: false) == 0)
    }

    @Test("the nearest whole step, halfway going up")
    func nearestStep() {
        #expect(DrivingTuning.nearest(to: 7_236_400, stepHz: 1_000) == 7_236_000)
        #expect(DrivingTuning.nearest(to: 7_236_500, stepHz: 1_000) == 7_237_000)
    }

    @Test("a held arrow repeats after half a second, then every 0.13 s; a notch is 24 points")
    func measures() {
        #expect(DrivingTuning.repeatDelay == 0.5)
        #expect(DrivingTuning.repeatInterval == 0.13)
        #expect(DrivingTuning.pointsPerNotch == 24)
    }

    // MARK: Arrows

    @Test("an arrow moves the slice to the next whole step, writes it, and plays nothing")
    func arrows() async throws {
        let rig = try await Rig()
        rig.tuning.step(up: true)
        #expect(rig.hz == 7_237_000)
        #expect(await settle { rig.outbox.frequencies == [7_237_000] })
        // Quick presses count from the frequency shown, not from the Core's last answer.
        rig.tuning.step(up: true)
        rig.tuning.step(up: true)
        rig.tuning.step(up: false)
        #expect(rig.hz == 7_238_000)
        rig.keepLastWrite()
        #expect(await settle { rig.outbox.frequencies == [7_237_000, 7_238_000] })
        #expect(rig.recorder.impacts.isEmpty)
    }

    // MARK: Drag

    @Test("a drag tunes by its distance to the nearest step, left up and right down", arguments: [
        (-80.0, 7_246_000.0), (80.0, 7_226_000.0),
    ])
    func drag(points: Double, ends: Double) async throws {
        for moves in [1, 7, 80] {
            let rig = try await Rig()
            rig.tuning.dragBegan()
            for _ in 0..<moves {
                rig.tuning.drag(byPoints: points / Double(moves), width: Self.width)
            }
            rig.tuning.dragEnded()
            #expect(rig.hz == ends, "\(moves) moves")
            #expect(await settle { !rig.outbox.frequencies.isEmpty })
            rig.keepLastWrite()
            #expect(await settle { rig.outbox.frequencies.last == ends })
        }
    }

    @Test("dragged out and back, the slice is where that total distance puts it")
    func dragBack() async throws {
        let rig = try await Rig()
        rig.tuning.dragBegan()
        rig.tuning.drag(byPoints: -300, width: Self.width)
        #expect(rig.hz == 7_274_000)
        rig.tuning.drag(byPoints: 220, width: Self.width)
        #expect(rig.hz == 7_246_000)
        rig.tuning.dragEnded()
        // With the finger up a move does nothing.
        rig.tuning.drag(byPoints: -80, width: Self.width)
        #expect(rig.hz == 7_246_000)
    }

    @Test("a drag ticks on each step and bumps on reaching or passing each tenth one")
    func dragHaptics() async throws {
        let rig = try await Rig()
        rig.tuning.dragBegan()
        // 8 points are 1 kHz: 7.237, .238, .239, .240 and .241.
        for _ in 0..<5 {
            rig.clock.now += Self.slow
            rig.tuning.drag(byPoints: -8, width: Self.width)
        }
        #expect(rig.recorder.impacts == [.light, .light, .light, .light, .rigid, .light])
        rig.recorder.impacts = []
        // Back past 7.240 in one move.
        rig.clock.now += Self.slow
        rig.tuning.drag(byPoints: 24, width: Self.width)
        #expect(rig.hz == 7_238_000 && rig.recorder.impacts == [.light, .rigid])
        rig.tuning.dragEnded()
    }

    // MARK: Tap

    @Test("a tap goes to the step nearest the finger with one bump, whatever the Panadapter's Touch settings say")
    func tap() async throws {
        for on in [false, true] {
            let rig = try await Rig()
            rig.settings.snapTapToStep = on
            rig.settings.tapToTune = on
            rig.settings.dragToTune = on
            rig.tuning.tap(atX: 280, width: Self.width)
            #expect(rig.hz == 7_246_000)
            #expect(rig.recorder.impacts == [.rigid])
            #expect(await settle { rig.outbox.frequencies == [7_246_000] })
            // On the slice already: nothing moves and nothing plays.
            rig.clock.now += Self.slow
            rig.tuning.tap(atX: 200, width: Self.width)
            #expect(rig.recorder.impacts == [.rigid])
            rig.tuning.dragBegan()
            rig.tuning.drag(byPoints: 80, width: Self.width)
            rig.tuning.dragEnded()
            #expect(rig.hz == 7_236_000)
        }
    }

    // MARK: The wheel

    @Test("the wheel moves one step every 24 points, rolled left up; reversed, down")
    func wheel() async throws {
        let rig = try await Rig()
        rig.tuning.wheelTouched()
        rig.tuning.wheel(byPoints: -23)
        #expect(rig.hz == Self.sliceHz)
        rig.tuning.wheel(byPoints: -1)
        #expect(rig.hz == 7_237_000)
        rig.tuning.wheel(byPoints: 24)
        #expect(rig.hz == 7_236_000)
        rig.tuning.halt()

        let other = try await Rig()
        other.settings.dialReversed = true
        other.tuning.wheelTouched()
        other.tuning.wheel(byPoints: -24)
        #expect(other.hz == 7_236_000)
        other.tuning.halt()
    }

    @Test("the wheel is drawn with the slice's frequency under its mark, and each notch ends on its step")
    func wheelMarks() async throws {
        typealias Marks = DrivingWheelMarks
        let rig = try await Rig()
        func marks() throws -> [Marks.Mark] {
            Marks.marks(width: Self.width, position: try rig.position(), stepHz: 1_000, reversed: rig.tuning.wheelReversed)
        }
        func x(_ hz: Double) throws -> Double {
            try #require(marks().first { $0.hz == hz }).x
        }
        // 7.236.400 under the mark: 7.236 stands 0.4 of 24 points left of it, 7.237 0.6 right.
        #expect(try abs(x(7_236_000) - (200 - 9.6)) < 1e-6 && abs(x(7_237_000) - (200 + 14.4)) < 1e-6)
        #expect(try marks().compactMap(\.label) == ["7.225", "7.230", "7.235", "7.240", "7.245"])
        #expect(try marks().filter { $0.kind == .fifth }.map(\.hz) == [7_225_000, 7_235_000, 7_245_000])

        rig.tuning.wheelTouched()
        rig.tuning.wheel(byPoints: -12)
        // Halfway from 7.236.400 to 7.237.
        #expect(try rig.hz == Self.sliceHz && abs(x(7_237_000) - (200 + 7.2)) < 1e-6)
        rig.tuning.wheel(byPoints: -12)
        #expect(try rig.hz == 7_237_000 && abs(x(7_237_000) - 200) < 1e-6)
        // From a whole step on it moves with the finger, point for point.
        rig.tuning.wheel(byPoints: -6)
        #expect(try abs(x(7_237_000) - 194) < 1e-6)
        rig.tuning.wheel(byPoints: 16)
        #expect(try abs(x(7_237_000) - 210) < 1e-6)
        // Lifted between two notches, the slice's frequency is under the mark again.
        rig.clock.now += 1
        rig.tuning.wheelReleased()
        #expect(try rig.hz == 7_237_000 && rig.tuning.wheelPart == 0 && abs(x(7_237_000) - 200) < 1e-6)
    }

    @Test("a reversed wheel still moves with the finger, its lower frequencies on the right")
    func reversedMarks() async throws {
        let rig = try await Rig()
        rig.settings.dialReversed = true
        rig.tuning.wheelTouched()
        rig.tuning.wheel(byPoints: -24)
        #expect(rig.hz == 7_236_000)
        rig.tuning.wheel(byPoints: -6)
        let marks = DrivingWheelMarks.marks(width: Self.width, position: try rig.position(), stepHz: 1_000, reversed: true)
        #expect(try abs(#require(marks.first { $0.hz == 7_236_000 }).x - 194) < 1e-6)
        #expect(try abs(#require(marks.first { $0.hz == 7_235_000 }).x - 218) < 1e-6)
        rig.tuning.halt()
    }

    @Test("a coast draws as far as it turned on every frame")
    func coastDrawn() async throws {
        let rig = try await Rig()
        rig.flick()
        var angle = rig.tuning.spinner.angle
        var position = try rig.position()
        for _ in 0..<360 {
            rig.clock.now += Self.frame
            rig.tuning.spinner.frame(at: rig.clock.now)
            guard rig.tuning.spinner.isCoasting else {
                break
            }
            let turned = (rig.tuning.spinner.angle - angle) / DialModel.radiansPerDetent
            angle = rig.tuning.spinner.angle
            let now = try rig.position()
            #expect(abs(now - position - turned) < 1e-6)
            position = now
        }
        #expect(!rig.tuning.spinner.isCoasting && position > 7_244)
    }

    @Test("the marks' labels keep the places every fifth step needs", arguments: [
        (1_000.0, 7_240_000.0, "7.240"), (10_000, 14_300_000, "14.300"), (100, 7_236_000, "7.2360"),
        (10, 7_236_400, "7.23640"), (1, 7_236_410, "7.236410"), (2_500, 7_225_000, "7.2250"),
    ])
    func markLabels(step: Double, hz: Double, text: String) {
        #expect(DrivingWheelMarks.label(hz: hz, stepHz: step) == text)
        let marks = DrivingWheelMarks.marks(width: 300, position: hz / step, stepHz: step, reversed: false)
        #expect(marks.first { $0.x == 150 }?.label == text)
        // Nothing below zero is marked.
        #expect(DrivingWheelMarks.marks(width: 300, position: 2, stepHz: step, reversed: false).first?.hz == 0)
    }

    @Test("every fifth mark is labeled: one shows whole on the narrowest wheel, and no two touch at any step or size",
          arguments: [1.0, 2, 10, 25, 50, 100, 250, 500, 1_000, 2_500, 6_250, 10_000, 12_500, 100_000, 1_000_000])
    func labelsNeverTouch(step: Double) throws {
        // The sizes the wheel draws in, small phone to iPad, on the longest frequencies a radio has.
        for points in [12.0, 15, 22] {
            for hz in [7_236_400.0, 52_123_456, 144_236_125] {
                let marks = DrivingWheelMarks.marks(width: 1_000, position: hz / step, stepHz: step, reversed: false)
                #expect(marks.allSatisfy { ($0.label != nil) == ($0.kind != .step) })
                let labels = marks.compactMap { mark in mark.label.map { (x: mark.x, text: $0) } }
                try #require(labels.count > 2)
                #expect(Set(labels.map(\.text)).count == labels.count, "two marks read the same")
                let size = DrivingWheelMarks.labelPoints(points, marks)
                let font = UIFont.monospacedDigitSystemFont(ofSize: size, weight: .bold)
                let width = labels.map { ($0.text as NSString).size(withAttributes: [.font: font]).width }.max() ?? 0
                #expect(size >= 12, "\(size) points")
                for (one, next) in zip(labels, labels.dropFirst()) {
                    #expect(next.x - one.x >= width + 8, "\(one.text) and \(next.text) at \(size) points")
                }
            }
        }
        // A small phone's wheel, wherever it stands.
        for part in stride(from: 0.0, to: 10, by: 0.5) {
            let marks = DrivingWheelMarks.marks(width: 200, position: 7_000 + part, stepHz: 1_000, reversed: false)
            #expect(marks.contains { $0.label != nil && (20...180).contains($0.x) }, "no label at \(part)")
        }
    }

    // MARK: The rolling digits

    @Test("the digits below the step are dimmed, at each step", arguments: [
        (1_000.0, 3), (10_000, 4), (5_000, 3), (500, 2), (2_500, 2), (100, 2), (50, 1), (10, 1), (1, 0),
    ])
    func dimmedDigits(step: Double, dimmed: Int) {
        let unit = RollingFrequency.unit(step)
        let digits = RollingFrequency.digits(hz: 7_236_400, rolled: (7_236_400 / unit).rounded(.down) * unit, unit: unit)
        #expect(digits.map(\.value) == [7, 2, 3, 6, 4, 0, 0])
        #expect(digits.map(\.dimmed) == (0..<7).map { $0 >= 7 - dimmed })
        #expect(digits.allSatisfy { $0.rolled == 0 })
    }

    @Test("a drum rolls with the turn, and one before it only from 9 to 0")
    func rollingDigits() {
        func digits(_ rolled: Double, hz: Double = 7_240_000, unit: Double = 1_000) -> [RollingFrequency.Digit] {
            RollingFrequency.digits(hz: hz, rolled: rolled, unit: unit)
        }
        let one = digits(7_236_500)
        #expect(one.map(\.value) == [7, 2, 3, 6, 0, 0, 0] && abs(one[3].rolled - 0.5) < 1e-4 && one[2].rolled == 0)
        let two = digits(7_239_500)
        #expect(two[3].value == 9 && abs(two[3].rolled - 0.5) < 1e-4 && abs(two[2].rolled - 0.5) < 1e-4 && two[1].rolled == 0)
        // Into 10 MHz: one digit more, from 0.
        let ten = digits(9_999_500, hz: 10_000_000)
        #expect(ten.map(\.value) == [0, 9, 9, 9, 9, 0, 0, 0] && ten.prefix(5).allSatisfy { $0.rolled > 0.4 })
        #expect(digits(19_999_999, hz: 19_999_999, unit: 1).map(\.value) == [1, 9, 9, 9, 9, 9, 9, 9])
        #expect(RollingFrequency.roll(reduceMotion: true) == nil && RollingFrequency.roll(reduceMotion: false) != nil)
    }

    @Test("a step picked mid-turn applies from the next notch")
    func newStep() async throws {
        let rig = try await Rig()
        rig.tuning.wheelTouched()
        rig.tuning.wheel(byPoints: -24)
        #expect(rig.hz == 7_237_000)
        rig.store.apply(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 6, name: "stepHz", value: .i64(100)),
        ])))
        #expect(await settle { rig.entry?.stepHz == 100 })
        #expect(rig.hz == 7_237_000)
        rig.tuning.wheel(byPoints: -24)
        #expect(rig.hz == 7_237_100)
        rig.tuning.halt()
    }

    @Test("a flick coasts at most 15 steps, however fast, and its last frequency is written", arguments: [
        8.0, 60, 4_000,
    ])
    func coast(pointsAFrame: Double) async throws {
        let rig = try await Rig()
        rig.tuning.wheelTouched()
        for _ in 0..<8 {
            rig.clock.now += Self.frame
            rig.tuning.wheel(byPoints: -pointsAFrame)
        }
        let released = try #require(rig.hz)
        rig.tuning.wheelReleased()
        #expect(rig.tuning.spinner.isCoasting)
        rig.coastOut()
        #expect(!rig.tuning.spinner.isCoasting)
        let ended = try #require(rig.hz)
        #expect((14...15).contains((ended - released) / 1_000))
        #expect(await settle { !rig.outbox.frequencies.isEmpty })
        rig.keepLastWrite()
        #expect(await settle { rig.outbox.frequencies.last == ended })
    }

    @Test("a touch or a halt stops the coast where it is")
    func coastStops() async throws {
        for touch in [true, false] {
            let rig = try await Rig()
            rig.flick()
            if touch {
                rig.tuning.wheelTouched()
            } else {
                rig.tuning.halt()
            }
            #expect(!rig.tuning.spinner.isCoasting)
            let hz = rig.hz
            rig.coastOut()
            #expect(rig.hz == hz)
            rig.tuning.halt()
        }
    }

    @Test("the wheel ticks on each step, bumps on each tenth, and never ticks faster than the app's limit")
    func wheelHaptics() async throws {
        let rig = try await Rig()
        rig.tuning.wheelTouched()
        for _ in 0..<5 {
            rig.clock.now += Self.slow
            rig.tuning.wheel(byPoints: -24)
        }
        #expect(rig.hz == 7_241_000)
        #expect(rig.recorder.impacts == [.light, .light, .light, .light, .rigid, .light])
        rig.recorder.impacts = []
        // A notch every 120th of a second for a second: a tick on every other one at most.
        for _ in 0..<120 {
            rig.clock.now += Self.frame
            rig.tuning.wheel(byPoints: -24)
        }
        #expect(rig.recorder.impacts.filter { $0 == .light }.count <= 60)
        #expect(rig.recorder.impacts.filter { $0 == .rigid }.count == 12)
        rig.tuning.halt()
    }

    @Test("the two haptic switches in Setup turn off the ticks and the bumps")
    func hapticSwitches() async throws {
        let rig = try await Rig()
        rig.settings.dialDetentTicks = false
        rig.tuning.wheelTouched()
        rig.tuning.wheel(byPoints: -24 * 4)
        #expect(rig.recorder.impacts == [.rigid])
        rig.settings.dialDetentTicks = true
        rig.settings.dialKilohertzBumps = false
        rig.recorder.impacts = []
        rig.clock.now += Self.slow
        rig.tuning.wheel(byPoints: 24)
        #expect(rig.recorder.impacts == [.light])
        rig.tuning.halt()
        rig.recorder.impacts = []
        rig.clock.now += Self.slow
        rig.tuning.tap(atX: 280, width: Self.width)
        #expect(rig.recorder.impacts.isEmpty)
    }

    // MARK: When it does not tune

    @Test("a locked slice is not tuned, and the reason says so")
    func locked() async throws {
        let rig = try await Rig()
        #expect(rig.tuning.reason == nil)
        rig.store.apply(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 35, name: "locked", value: .bool(true)),
        ])))
        #expect(await settle { rig.tuning.reason == "Slice A is locked." })
        await rig.expectNothingTunes()
    }

    @Test("a slice this phone listens to is not tuned, and the reason is who controls it")
    func listened() async throws {
        let rig = try await Rig()
        rig.store.apply(.capabilities(LinkMessage.Capabilities(properties: [
            .init(name: "propertyResultVersion", value: .i64(1)),
            .init(name: SliceAccess.capability, value: .i64(2)),
        ])))
        rig.store.apply(.objectCreate(LinkMessage.ObjectCreate(
            key: "access:0", className: SliceAccess.accessClass, properties: [
                .init(ordinal: 0, name: "sliceId", value: .i64(0)),
                .init(ordinal: 1, name: "incarnation", value: .i64(40)),
                .init(ordinal: 2, name: "controllerDeviceId", value: .utf8("shack-desktop")),
                .init(ordinal: 3, name: "controlRevision", value: .i64(12)),
                .init(ordinal: 4, name: "listenerDeviceIds", value: .utf8("[]")),
            ])))
        rig.main.slices.thisDeviceId = "me"
        #expect(await settle { rig.entry?.ownerLine != nil })
        rig.station.refresh()
        #expect(rig.tuning.reason == rig.entry?.ownerLine)
        await rig.expectNothingTunes()
    }

    @Test("while this phone transmits nothing tunes, and a coast under way stops for good")
    func transmitting() async throws {
        let rig = try await Rig()
        rig.flick()
        rig.main.band.keyed = true
        #expect(rig.tuning.reason == DrivingTuning.transmittingText)
        let hz = rig.hz
        rig.coastOut()
        #expect(rig.hz == hz)
        #expect(!rig.tuning.spinner.isCoasting)
        // A drag held through the transmission does not go on after it.
        rig.main.band.keyed = false
        rig.tuning.dragBegan()
        rig.main.band.keyed = true
        rig.tuning.drag(byPoints: -80, width: Self.width)
        rig.main.band.keyed = false
        rig.tuning.drag(byPoints: -80, width: Self.width)
        #expect(rig.hz == hz)
        rig.tuning.dragEnded()

        let still = try await Rig()
        still.main.band.keyed = true
        await still.expectNothingTunes()
    }

    @Test("another slice coming into view ends the drag, and neither slice moves")
    func anotherSlice() async throws {
        let rig = try await Rig()
        rig.store.apply(BandTuningTests.Rig.slice(1, hz: 7_255_000, active: false, step: 1_000))
        #expect(await settle { rig.main.slices.entries.count == 2 })
        rig.tuning.dragBegan()
        for (id, active) in [(0, false), (1, true)] {
            rig.store.apply(.delta(LinkMessage.Delta(key: "slice:\(id)", properties: [
                .init(ordinal: 11, name: "active", value: .bool(active)),
            ])))
        }
        #expect(await settle { rig.station.inView?.id == 1 })
        rig.tuning.drag(byPoints: -80, width: Self.width)
        #expect(rig.main.slices.entries.map(\.slice.frequencyHz) == [Self.sliceHz, 7_255_000])
        rig.tuning.step(up: true)
        #expect(rig.main.slices.entries.map(\.slice.frequencyHz) == [Self.sliceHz, 7_256_000])
    }

    @Test("with no slice in view there is nothing to tune")
    func noSlice() async throws {
        let rig = try await Rig()
        rig.store.apply(.objectDestroy(.init(key: "slice:0", className: "SliceModel")))
        #expect(await settle { rig.station.inView == nil })
        #expect(rig.tuning.reason == DrivingTuning.noSliceText)
        rig.tuning.step(up: true)
        rig.tuning.tap(atX: 280, width: Self.width)
        #expect(rig.recorder.impacts.isEmpty && rig.outbox.frequencies.isEmpty)
    }

    // MARK: Inside

    /// Slice A at 7.236.400 with a 1 kHz step, in view on the Driving page,
    /// with the wheel and the haptics on one clock the test moves.
    @MainActor
    private struct Rig {
        let store: MirrorStore
        let outbox = BandSlicesModelTests.Outbox()
        let main: MainScreenModel
        let station: DrivingStation
        let settings: PhoneSettings
        let recorder = DialTests.Recorder()
        let clock = DialTests.TestClock()
        let tuning: DrivingTuning

        init() async throws {
            let suite = "DrivingTuningTests-\(UUID().uuidString)"
            let defaults = try #require(UserDefaults(suiteName: suite))
            defaults.removePersistentDomain(forName: suite)
            let outbox = outbox
            let store = MirrorStore(send: { outbox.record($0) })
            store.apply(.hello(LinkMessage.Hello(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
            store.apply(.capabilities(LinkMessage.Capabilities(properties: [
                .init(name: "propertyResultVersion", value: .i64(1)),
            ])))
            store.apply(.authResult(LinkMessage.AuthResult(accepted: true, reason: "", retryable: false)))
            store.apply(BandTuningTests.Rig.slice(0, hz: DrivingTuningTests.sliceHz, active: true, step: 1_000))
            store.apply(.snapshotComplete)
            self.store = store
            settings = PhoneSettings(defaults: defaults)
            main = MainScreenModel(mirror: store, settings: SettingsProxyClient(send: { _ in }), commands: nil,
                                   operations: BandSubscriber.Operations(subscribe: { _ in }, unsubscribe: { _ in },
                                                                          retuneClarity: { _ in }),
                                   displaySettings: BandDisplaySettingsStore(defaults: defaults),
                                   phoneSettings: settings)
            let station = DrivingStation(main: main)
            self.station = station
            let clock = clock
            tuning = DrivingTuning(station: station, settings: settings,
                                   haptics: DialHaptics(generator: recorder, clock: { clock.now }),
                                   clock: { clock.now }, drivesItself: false)
            try #require(await DrivingTuningTests.settle { station.inView?.stepHz == 1_000 })
        }

        var entry: BandSlicesModel.Entry? { main.slices.entries.first { $0.id == 0 } }
        var hz: Double? { entry?.slice.frequencyHz }

        /// What the drawn wheel has under its fixed mark, in 1 kHz steps.
        func position() throws -> Double {
            DrivingWheelMarks.position(hz: try #require(hz), stepHz: 1_000, part: tuning.wheelPart)
        }

        /// Rolls the wheel left and lets go: 8 steps under the finger, and it coasts.
        func flick() {
            tuning.wheelTouched()
            for _ in 0..<8 {
                clock.now += DrivingTuningTests.frame
                tuning.wheel(byPoints: -24)
            }
            tuning.wheelReleased()
            #expect(tuning.spinner.isCoasting)
        }

        /// Three seconds of frames: longer than any coast.
        func coastOut() {
            for _ in 0..<360 {
                clock.now += DrivingTuningTests.frame
                tuning.spinner.frame(at: clock.now)
            }
        }

        /// Answers the frequency write last sent as kept.
        func keepLastWrite() {
            let writes = outbox.messages.compactMap { message -> LinkMessage.PropertyWrite? in
                if case .propertyWrite(let write) = message { return write }
                return nil
            }
            guard let write = writes.last, let writeId = write.writeId, let entry = write.properties.first else {
                return
            }
            store.apply(.propertyResult(LinkMessage.PropertyResult(key: write.key, writeId: writeId, results: [
                .init(property: entry.name, accepted: true, reason: "", value: entry),
            ])))
            store.apply(.delta(LinkMessage.Delta(key: write.key, properties: [entry])))
        }

        /// Every way of tuning, tried on slice A: it stays, nothing is sent and nothing plays.
        func expectNothingTunes() async {
            tuning.step(up: true)
            tuning.dragBegan()
            tuning.drag(byPoints: -80, width: DrivingTuningTests.width)
            tuning.dragEnded()
            tuning.tap(atX: 280, width: DrivingTuningTests.width)
            tuning.wheelTouched()
            for _ in 0..<8 {
                clock.now += DrivingTuningTests.frame
                tuning.wheel(byPoints: -24)
            }
            tuning.wheelReleased()
            #expect(!tuning.spinner.isCoasting && tuning.spinner.angle == 0)
            #expect(hz == DrivingTuningTests.sliceHz)
            #expect(recorder.impacts.isEmpty)
            for _ in 0..<200 {
                await Task.yield()
            }
            #expect(outbox.frequencies.isEmpty)
        }
    }

    private static func settle(_ condition: () -> Bool) async -> Bool {
        for _ in 0..<50_000 {
            if condition() {
                return true
            }
            await Task.yield()
        }
        return condition()
    }

    private func settle(_ condition: () -> Bool) async -> Bool {
        await Self.settle(condition)
    }
}
