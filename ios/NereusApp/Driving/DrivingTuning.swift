// NereusSDR for iOS: how the Driving page tunes: arrows, drag, tap and wheel, each by whole steps, with their haptics
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import QuartzCore

/// The Driving page's tuning (R-IOS-64): the slice in view moves by its own
/// step and always lands on a whole multiple of it. An arrow moves one step;
/// a drag on the band view moves by its distance and a tap goes to where the
/// finger was, each to the nearest step; the wheel moves one step a notch and
/// coasts on after a flick (``DialSpinner``). The Panadapter's Touch settings
/// do not apply.
///
/// The wheel and the drag tick on each step and bump on each tenth one; a tap
/// that tunes gives one bump; the arrows give none. Setup's two dial haptic
/// switches apply.
///
/// Nothing tunes while ``reason`` has words. A drag, a turn or a coast ends
/// for good when that happens under it, or when another slice comes into
/// view: the finger has to come down again.
@MainActor
final class DrivingTuning: ObservableObject {
    /// The wheel's roll for one notch: twice the thumbwheel's.
    nonisolated static let pointsPerNotch = 24.0
    /// An arrow held down repeats after this many seconds, then this often.
    static let repeatDelay = 0.5
    static let repeatInterval = 0.13

    static let noSliceText = "There is no slice to tune."
    static let transmittingText = "No tuning while you transmit."

    /// The wheel's motion, for the view that draws it: its turn, in dial
    /// radians, and whether a step just passed.
    let spinner: DialSpinner

    private let station: DrivingStation
    private let settings: PhoneSettings
    private let haptics: DialHaptics
    private var watches: Set<AnyCancellable> = []

    /// The slice a tuning acts on, on the pan that has it, and its step.
    private struct Target {
        let slices: BandSlicesModel
        let entry: BandSlicesModel.Entry
        let stepHz: Double

        func isSame(as slices: BandSlicesModel, sliceId: Int) -> Bool {
            self.slices === slices && entry.id == sliceId
        }
    }

    private struct Drag {
        let slices: BandSlicesModel
        let sliceId: Int
        let startHz: Double
        var points = 0.0
        /// Where the drag last put the slice.
        var hz: Double
    }

    private struct Turn {
        let slices: BandSlicesModel
        let sliceId: Int
        var dial: DialModel
    }

    private var dragging: Drag?
    private var turning: Turn?
    /// A finger is on the wheel, moving or not.
    private(set) var wheelHeld = false

    /// `clock` is the wheel's clock; tests give their own and call the
    /// spinner's ``DialSpinner/frame(at:)`` themselves (`drivesItself` false).
    init(station: DrivingStation, settings: PhoneSettings, haptics: DialHaptics,
         clock: @escaping () -> TimeInterval = { CACurrentMediaTime() }, drivesItself: Bool = true) {
        self.station = station
        self.settings = settings
        self.haptics = haptics
        spinner = DialSpinner(feel: .driving, clock: clock, drivesItself: drivesItself)
        // ``reason`` is read from these each time.
        station.objectWillChange.sink { [weak self] in self?.objectWillChange.send() }.store(in: &watches)
        station.main.transmit.$transmittingHere.removeDuplicates().dropFirst()
            .sink { [weak self] _ in self?.objectWillChange.send() }.store(in: &watches)
    }

    // MARK: Whole steps

    /// The next whole step from `hz`, up or down, never below zero.
    static func next(from hz: Double, stepHz: Double, up: Bool) -> Double {
        max(0, DialModel.wholeStep(from: hz, stepHz: stepHz, up: up))
    }

    /// The whole step nearest `hz`; halfway goes up.
    static func nearest(to hz: Double, stepHz: Double) -> Double {
        TuneGestures.snapped(hz, stepHz: stepHz)
    }

    // MARK: Whether it tunes

    /// Why the slice in view is not tuned from here, or nil when it is.
    var reason: String? {
        let slices = station.slices
        guard let id = station.inView?.id, let entry = slices.entries.first(where: { $0.id == id }) else {
            return Self.noSliceText
        }
        // The band knows while this phone transmits.
        if station.pan.band.keyed {
            return Self.transmittingText
        }
        if let line = entry.ownerLine {
            return line
        }
        if entry.locked {
            return "Slice \(entry.slice.letter) is locked."
        }
        return step(of: entry, on: slices) == nil ? ConnectionFlow.needsNewerCoreText : nil
    }

    /// The slice in view as its pan has it now, when it can be tuned.
    private var target: Target? {
        let slices = station.slices
        guard reason == nil, let id = station.inView?.id,
              let entry = slices.entries.first(where: { $0.id == id }), let stepHz = step(of: entry, on: slices) else {
            return nil
        }
        return Target(slices: slices, entry: entry, stepHz: stepHz)
    }

    /// The slice's own step, or the Core's smallest when it has none.
    private func step(of entry: BandSlicesModel.Entry, on slices: BandSlicesModel) -> Double? {
        BandDrag.snapStep(entry, catalog: slices.catalog)
    }

    // MARK: Arrows

    /// One press of an arrow, or one repeat while it is held.
    func step(up: Bool) {
        halt()
        guard let target else {
            return
        }
        write(Self.next(from: target.entry.slice.frequencyHz, stepHz: target.stepHz, up: up), to: target)
    }

    // MARK: The band view

    /// A finger begins to drag the band view.
    func dragBegan() {
        halt()
        guard let target else {
            return
        }
        let hz = target.entry.slice.frequencyHz
        dragging = Drag(slices: target.slices, sliceId: target.entry.id, startHz: hz, hz: hz)
        haptics.prepare()
    }

    /// The finger moved `byPoints` since the last call, rightward positive,
    /// over a view `width` points wide. The band moves with it, so dragging
    /// left tunes up.
    func drag(byPoints: Double, width: Double) {
        guard var drag = dragging, byPoints != 0, byPoints.isFinite, width > 0 else {
            return
        }
        guard let target, target.isSame(as: drag.slices, sliceId: drag.sliceId) else {
            dragEnded()
            return
        }
        drag.points += byPoints
        // Whole hertz first, so many small moves add up to the same as one.
        let hz = (drag.startHz - drag.points / width * DrivingBand.spanHz).rounded()
        let from = drag.hz
        let to = Self.nearest(to: hz, stepHz: target.stepHz)
        drag.hz = to
        dragging = drag
        guard to != from else {
            return
        }
        var events: [DialEvent] = [.detent(to)]
        if DialModel.reachesTenthStep(from: from, to: to, stepHz: target.stepHz) {
            events.append(.tenthStep(to))
        }
        play(events)
        target.slices.drag(sliceId: target.entry.id, to: to)
    }

    /// The finger lifted, or was taken away: the last frequency goes, if it
    /// has not already.
    func dragEnded() {
        guard let drag = dragging else {
            return
        }
        dragging = nil
        drag.slices.finishDrag()
    }

    /// A tap `atX` points from the left of a view `width` points wide: the
    /// step nearest the finger.
    func tap(atX: Double, width: Double) {
        halt()
        guard let target, atX.isFinite, width > 0 else {
            return
        }
        let hz = target.entry.slice.frequencyHz + (atX - width / 2) / width * DrivingBand.spanHz
        let to = Self.nearest(to: hz.rounded(), stepHz: target.stepHz)
        if write(to, to: target) {
            play([.tenthStep(to)])
        }
    }

    // MARK: The wheel

    /// How far the wheel has turned past its last notch, in notches, upward
    /// in frequency positive; 0 while nothing turns it. For the view that
    /// draws it, beside ``DialSpinner/angle``, which says when it moved.
    var wheelPart: Double { turning?.dial.partDetent ?? 0 }

    /// Rolling left tunes down (Setup's "Reverse dial direction").
    var wheelReversed: Bool { settings.dialReversed }

    /// A finger comes down on the wheel: a coast stops where it is.
    func wheelTouched() {
        dragEnded()
        wheelHeld = true
        spinner.touchDown(tuning: self, reversed: settings.dialReversed)
    }

    /// The finger rolled the wheel by `byPoints` since the last call,
    /// rightward positive: rolling left tunes up, unless reversed. A wheel
    /// that cannot tune does not roll.
    func wheel(byPoints: Double) {
        guard turning != nil else {
            return
        }
        spinner.follow(byRadians: -byPoints / Self.pointsPerNotch * DialModel.radiansPerDetent)
    }

    /// The finger lifts: the wheel coasts on if it was moving.
    func wheelReleased() {
        wheelHeld = false
        guard turning != nil else {
            spinner.halt()
            return
        }
        spinner.release()
    }

    /// Stops everything where it is: the wheel closes, or the page goes.
    func halt() {
        dragEnded()
        wheelHeld = false
        spinner.halt()
        // A wheel that was never touched has no turn to end.
        endTurn()
    }

    // MARK: Inside

    private func play(_ events: [DialEvent]) {
        haptics.ticksOnDetents = settings.dialDetentTicks
        haptics.bumpsOnKilohertz = settings.dialKilohertzBumps
        haptics.play(events)
    }

    /// One frequency, sent now; whether it moves the slice.
    @discardableResult
    private func write(_ hz: Double, to target: Target) -> Bool {
        guard hz != target.entry.slice.frequencyHz else {
            return false
        }
        target.slices.drag(sliceId: target.entry.id, to: hz)
        target.slices.finishDrag()
        return true
    }
}

/// The wheel's notches, as ``DialSpinner`` turns them: the finger's and the
/// coast's alike.
extension DrivingTuning: DialTurning {
    var dialTunes: Bool { reason == nil }

    /// A touch during a coast goes on with the same turn, so a part-notch is kept.
    func beginTurn(reversed: Bool) {
        let target = target
        if let turn = turning, let target, target.isSame(as: turn.slices, sliceId: turn.sliceId) {
            turning?.dial.reversed = reversed
            return
        }
        endTurn()
        guard let target else {
            return
        }
        var dial = DialModel(hz: target.entry.slice.frequencyHz, stepHz: target.stepHz, reversed: reversed)
        dial.landsOnWholeSteps = true
        dial.bumpsEveryTenthStep = true
        turning = Turn(slices: target.slices, sliceId: target.entry.id, dial: dial)
        haptics.prepare()
    }

    func turn(byRadians radians: Double) -> [DialEvent] {
        guard var turn = turning else {
            return []
        }
        guard let target, target.isSame(as: turn.slices, sliceId: turn.sliceId) else {
            spinner.halt()
            return []
        }
        // The step as it is now, so a new one applies from the next notch.
        turn.dial.stepHz = target.stepHz
        let events = turn.dial.rotate(byRadians: radians)
        turning = turn
        if !events.isEmpty {
            play(events)
            target.slices.drag(sliceId: turn.sliceId, to: turn.dial.hz)
        }
        return events
    }

    func endTurn() {
        guard let turn = turning else {
            return
        }
        turning = nil
        turn.slices.finishDrag()
    }
}
