// NereusSDR for iOS: the Driving page's PTT, which keys the slice in view or nothing
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import NereusLink

/// The Driving page's PTT (R-IOS-02, R-IOS-64). A tap while this phone
/// transmits always unkeys. Otherwise it keys the slice in view: at once
/// when transmit is settled there, and else after a move, which takes
/// transmit when nobody holds it, names the slice to the Core and keys once
/// the Core has said yes. `tx.key` names no slice, so nothing keys before.
///
/// A move ends without keying ``limit`` after its tap, and on anything that
/// changes under it: another tap, another slice in view, the page or the
/// app off the screen, a lost link, or transmit gone to another device.
/// Who holds transmit is read from ``TransmitModel`` each time, never kept.
///
/// The view says when its page is on the screen (``pageChanged(onScreen:)``)
/// and when the app is active (``sceneChanged(active:)``). Until both are
/// said to be so, no move keys.
@MainActor
final class DrivingTransmit: ObservableObject {
    /// The slice transmit is on its way to.
    struct Moving: Equatable {
        let sliceId: Int
        let letter: String
    }

    /// The longest a tap waits for transmit to reach the slice.
    static let limit: Duration = .seconds(2)
    static let noSliceText = "There is no slice to transmit on."

    static func missedText(_ letter: String) -> String {
        "Transmit did not move to slice \(letter). Tap PTT to try again."
    }

    /// The move under way; nil otherwise.
    @Published private(set) var moving: Moving?
    /// Why the last tap keyed nothing, until the next one.
    @Published private(set) var note: String?

    private enum Stage {
        /// Waiting for this phone to hold transmit.
        case taking
        /// The slice is named; the Core has not answered.
        case naming
        /// The Core took the slice; the key goes once everything agrees.
        case named
    }

    private struct Move {
        let number: Int
        let sliceId: Int
        let letter: String
        /// The slices of the pan the slice is on.
        let slices: BandSlicesModel
        let isLate: () -> Bool
        /// The refusal the first pan showed as the move began: a refused
        /// take puts a newer one there.
        let shownRefusal: Int?
        var stage: Stage
    }

    private let station: DrivingStation
    private let transmit: TransmitModel
    private let take: TransmitTakeModel
    private let clock: any Clock<Duration>
    private var move: Move?
    private var moves = 0
    private var timer: Task<Void, Never>?
    /// The Core granted the take of the app's question: the slice in view
    /// is named once this phone shows as the holder. Never keys.
    private var namesWhenHeld = false
    private var pageOnScreen = false
    private var appActive = false
    private var watches: Set<AnyCancellable> = []

    init(station: DrivingStation, transmit: TransmitModel, take: TransmitTakeModel,
         clock: any Clock<Duration> = ContinuousClock()) {
        self.station = station
        self.transmit = transmit
        self.take = take
        self.clock = clock
        station.looked.sink { [weak self] in self?.look() }.store(in: &watches)
        // These publish before they store, so the look waits a turn.
        transmit.$report.dropFirst().map { _ in }
            .merge(with: transmit.$ptt.dropFirst().map { _ in }, transmit.$keyedReadingsCurrent.dropFirst().map { _ in },
                   take.objectWillChange.map { _ in })
            .sink { [weak self] in
                Task { @MainActor in self?.look() }
            }.store(in: &watches)
    }

    // MARK: What the view says

    /// The Driving page came on the screen, or left it.
    func pageChanged(onScreen: Bool) {
        pageOnScreen = onScreen
        look()
    }

    /// The app became active, or stopped being so.
    func sceneChanged(active: Bool) {
        appActive = active
        look()
    }

    // MARK: The tap

    /// One tap of PTT: the first of these that applies is all it does.
    func tap() {
        if transmit.ptt.transmitting {
            // Unkeys.
            transmit.tapPtt()
            return
        }
        if moving != nil {
            cancel()
            return
        }
        note = nil
        namesWhenHeld = false
        if transmit.voiceMessageStop?() == true {
            return
        }
        // What the mirror holds now, not what the last turn drew.
        for slices in openSlices {
            slices.catchUp()
        }
        station.refresh()
        transmit.refresh()
        guard let entry = station.inView else {
            note = Self.noSliceText
            return
        }
        if entry.listening {
            note = entry.ownerLine
            return
        }
        guard transmit.offered else {
            // Its present reason; nothing is sent.
            transmit.tapPtt()
            return
        }
        let report = transmit.report
        if report.heldElsewhere || report.holderTransferring {
            askOrSayWhy(report)
        } else if report.heldHere {
            if isSettled(entry.id) {
                key()
            } else {
                start(entry, stage: .naming)
                name()
            }
        } else if take.available {
            start(entry, stage: .taking)
            if !take.inFlight, !take.begin(sliceId: nil) {
                missed()
            }
        } else if station.controlled.count == 1 {
            key()
        } else {
            note = take.unavailableReason
        }
    }

    /// Ends a move without keying.
    func cancel() {
        guard move != nil else {
            return
        }
        end()
    }

    /// Another device or the radio's own PTT holds transmit, or it is
    /// changing hands: the app's question where the take is offered, else
    /// its present reason. Nothing keys.
    private func askOrSayWhy(_ report: TransmitStateReport) {
        if take.available, report.heldElsewhere {
            take.begin(sliceId: nil) { [weak self] in
                self?.namesWhenHeld = true
                self?.nameAfterTheQuestion()
            }
            if take.questionUp || take.inFlight {
                return
            }
        }
        switch transmit.ptt.state {
        case .heldElsewhere, .waiting:
            transmit.tapPtt()
        default:
            // The PTT has not caught up with the report, and a tap would key.
            note = report.holderTransferring ? TransmitTakeModel.changingHandsText : transmit.permission?.reason
        }
    }

    private func nameAfterTheQuestion() {
        guard namesWhenHeld, transmit.report.heldHere else {
            return
        }
        namesWhenHeld = false
        station.refresh()
        guard let entry = station.inView, !entry.listening else {
            return
        }
        let slices = station.slices
        slices.sendTransmitSlice(entry.id, evenIfShown: true) { [weak self] answer in
            switch answer {
            case .accepted:
                self?.chosen(entry.id)
            case .refused(let reason):
                self?.note = reason
            case .asked, .notReached:
                break
            }
        }
    }

    // MARK: A move

    private func start(_ entry: BandSlicesModel.Entry, stage: Stage) {
        moves += 1
        let number = moves
        let letter = BandSlice.letter(forIndex: entry.id)
        let wait = clock.drivingWait(Self.limit)
        let over = wait.over
        move = Move(number: number, sliceId: entry.id, letter: letter, slices: station.slices, isLate: wait.isOver,
                    shownRefusal: station.main.slices.refusal?.id, stage: stage)
        moving = Moving(sliceId: entry.id, letter: letter)
        timer = Task { [weak self] in
            await over()
            guard !Task.isCancelled, let self, self.move?.number == number else {
                return
            }
            self.missed()
        }
    }

    private func end(note words: String? = nil) {
        move = nil
        timer?.cancel()
        timer = nil
        moving = nil
        note = words
    }

    private func missed() {
        guard let move else {
            return
        }
        end(note: Self.missedText(move.letter))
    }

    /// `tx.setTxSlice` for the move's slice; its answer carries the move on.
    private func name() {
        guard let move else {
            return
        }
        self.move?.stage = .naming
        move.slices.sendTransmitSlice(move.sliceId, evenIfShown: true) { [weak self] answer in
            if answer == .accepted {
                self?.chosen(move.sliceId)
            }
            guard let self, self.move?.number == move.number else {
                return
            }
            switch answer {
            case .accepted:
                self.move?.stage = .named
                self.look()
            case .refused(let reason):
                self.end(note: reason)
            case .asked:
                // The Core's question is up and says the rest.
                self.end()
            case .notReached:
                self.missed()
            }
        }
    }

    /// Looks at everything a move depends on, now: ends it, takes its next
    /// step, or leaves it waiting.
    private func look() {
        if !transmit.keyedReadingsCurrent {
            namesWhenHeld = false
        }
        nameAfterTheQuestion()
        guard let move else {
            return
        }
        transmit.refresh()
        guard pageOnScreen, appActive, transmit.keyedReadingsCurrent, !transmit.report.heldElsewhere,
              !transmit.ptt.transmitting, !take.questionUp,
              let entry = station.inView, entry.id == move.sliceId, !entry.listening, station.slices === move.slices else {
            end()
            return
        }
        guard !move.isLate() else {
            missed()
            return
        }
        switch move.stage {
        case .taking:
            if take.inFlight {
                return
            }
            if transmit.report.heldHere {
                name()
            } else if let refusal = station.main.slices.refusal, refusal.id != move.shownRefusal {
                end(note: refusal.text)
            }
        case .naming:
            if !transmit.report.heldHere {
                end()
            }
        case .named:
            guard transmit.report.heldHere else {
                end()
                return
            }
            switch transmit.ptt.state {
            case .idle, .refused:
                if !transmit.report.holderTransferring, move.slices.transmitSliceIsSettled(move.sliceId) {
                    end()
                    key()
                }
            default:
                break
            }
        }
    }

    // MARK: Keying

    /// Transmit is on the slice in view, and stays there when a key goes.
    private func isSettled(_ sliceId: Int) -> Bool {
        // A slice taken from another device is marked on the pan it was taken on.
        station.slices.transmitSliceIsSettled(sliceId) && !openSlices.contains { $0.takenHere.contains(sliceId) }
    }

    private func chosen(_ sliceId: Int) {
        for slices in openSlices {
            slices.transmitSliceChosen(sliceId)
        }
    }

    private var openSlices: [BandSlicesModel] {
        let stack = station.main.panStack
        return stack.open.map { stack.band(for: $0).slices }
    }

    /// The one place a tap or a move keys from. A frequency still held back
    /// by the pacing of a drag goes to the Core first.
    private func key() {
        station.slices.finishDrag()
        transmit.tapPtt()
    }
}

/// A stretch of a clock's time, from now: whether it has passed, and the
/// wait for it.
private struct DrivingWait {
    let isOver: () -> Bool
    let over: @Sendable () async -> Void
}

private extension Clock where Duration == Swift.Duration {
    func drivingWait(_ limit: Swift.Duration) -> DrivingWait {
        let deadline = now.advanced(by: limit)
        return DrivingWait(isOver: { now >= deadline }, over: { try? await sleep(until: deadline, tolerance: nil) })
    }
}
