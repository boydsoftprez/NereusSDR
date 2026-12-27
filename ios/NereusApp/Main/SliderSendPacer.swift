// NereusSDR for iOS: paces a slider drag's writes: one at most every 50 ms, and the final value on release
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusLink
import NereusModels
import SwiftUI

/// Paces one slider's values to its owner while the finger moves: the
/// first goes at once, then at most one every 50 ms, the latest winning,
/// and when the finger lifts the final value goes if it has not already.
/// The rate is the desktop's: its remote window sends the operator's
/// changes every 50 ms (`StationClient.h:644`, `kDefaultWriteFlushMs`;
/// `StationClient.cpp`, `onWriteFlushTick`), as ``TuneThrottle`` paces a
/// drag on the band.
@MainActor
final class SliderSendPacer {
    private let clock: any LinkClock
    private var throttle = TuneThrottle()
    private var held: (any LinkTimer)?
    /// Where each paced value goes; the row sets it to its current owner.
    var send: (Double) -> Void

    init(clock: any LinkClock = SystemLinkClock(), send: @escaping (Double) -> Void = { _ in }) {
        self.clock = clock
        self.send = send
    }

    /// The finger moved to `value`.
    func move(to value: Double) {
        switch throttle.offer(value, at: now) {
        case .send(let next):
            send(next)
        case .hold(let until):
            guard held == nil else {
                return
            }
            let delay = Duration.milliseconds(max(0, Int64(((until - now) * 1_000).rounded(.up))))
            held = clock.schedule(after: delay) { [weak self] in
                await self?.heldEnded()
            }
        case .nothing:
            break
        }
    }

    /// The finger lifted: the final value goes, if it has not already.
    func release() {
        held?.cancel()
        held = nil
        if let final = throttle.finish() {
            send(final)
        }
    }

    /// A retired context never flushes its held finger value into another context.
    func retire() {
        held?.cancel()
        held = nil
        _ = throttle.finish()
    }

    private var now: TimeInterval {
        TimeInterval(clock.nowMilliseconds) / 1_000
    }

    private func heldEnded() {
        held = nil
        if let value = throttle.due(at: now) {
            send(value)
        }
    }
}

/// The gesture draft used by both slider rows. The model owns the value
/// outside a drag; a Core answer can arrive while the finger is stationary.
struct SliderGestureDraft {
    private(set) var value: Double?
    private(set) var editing = false

    mutating func begin() { editing = true }
    private var revision: UInt64 = 0
    private var submittedRevision: UInt64?

    mutating func move(to next: Double) { editing = true; revision &+= 1; value = next }
    mutating func submitted(_ next: Double) {
        if value == next { submittedRevision = revision }
    }
    mutating func modelChanged(notConfirmed: Bool = false) {
        if !editing || (notConfirmed && submittedRevision == revision) { value = nil }
    }
    mutating func disable() { value = nil }
    mutating func release(model: Double?) {
        editing = false
        value = nil
    }
}

/// The finger on a slider the app draws itself (``PanelSliderRow``). Where
/// it lifts is the last value sent. A busy phone can hand over the touch
/// and the lift together, with no move between, so the lift's own place is
/// read, never the last move's.
@MainActor
struct SliderFinger {
    let draft: Binding<SliderGestureDraft>
    let pacer: SliderSendPacer
    let onChange: (Double) -> Void

    /// The value under a finger at `x` on a slider `width` wide, its thumb
    /// `thumb` across.
    static func value(atX x: CGFloat, width: CGFloat, thumb: CGFloat, range: StationCatalog.Range) -> Double {
        let position = min(max(Double((x - thumb / 2) / max(width - thumb, 1)), 0), 1)
        return RxPanelModel.snapped(range.min + position * (range.max - range.min), to: range)
    }

    /// The finger touched or moved to `next`.
    func move(to next: Double) {
        draft.wrappedValue.begin()
        guard next != draft.wrappedValue.value else {
            return
        }
        draft.wrappedValue.move(to: next)
        sendOn()
        pacer.move(to: next)
    }

    /// The finger lifted at `last`; nil when the slider cannot change now,
    /// and then nothing goes. The mirror shows the value sent from now on,
    /// held until the Core answers.
    func lift(at last: Double?, model: Double?) {
        if let last {
            if !LabControl.old { move(to: last) }
            sendOn()
            pacer.release()
        } else {
            pacer.retire()
        }
        draft.wrappedValue.release(model: model)
    }

    /// The touch was taken away (a scroll, a call, another app): nothing more
    /// goes, and the slider shows the Core's value.
    func cancel(model: Double?) {
        if LabControl.old { return }
        pacer.retire()
        draft.wrappedValue.release(model: model)
    }

    /// Paced values go to `onChange`. The pacer keeps this closure, so it
    /// holds only what it needs, never the pacer.
    private func sendOn() {
        if LabControl.old {
            pacer.send = { value in self.draft.wrappedValue.submitted(value); self.onChange(value) }
            return
        }
        pacer.send = { [draft, onChange] value in
            draft.wrappedValue.submitted(value)
            onChange(value)
        }
    }
}

/// The last place a finger was handled at, for a control that acts on each
/// place at once: its lift acts only when it is somewhere new.
struct FingerPlace<Place: Equatable> {
    private var last: Place?

    init() {}

    /// The finger is at `place`: that place, or nil when it was there already.
    mutating func move(to place: Place) -> Place? {
        guard place != last else {
            return nil
        }
        last = place
        return place
    }

    /// The finger lifted at `place`: that place, when nothing has acted on
    /// it yet. The next touch starts afresh.
    mutating func lift(at place: Place) -> Place? {
        defer { last = nil }
        if LabControl.old { return nil }
        return move(to: place)
    }
}
