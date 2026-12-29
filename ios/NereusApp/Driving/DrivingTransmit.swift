// NereusSDR for iOS: the Driving page's PTT, which keys the slice in view or nothing
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import NereusLink
import os

/// The Driving page's PTT (R-IOS-02, R-IOS-66). A tap while this phone
/// transmits, by its key, by VOX or by CW, unkeys and can do nothing else.
/// Otherwise it keys the slice in view: at once when the Core has said
/// that transmit is there, and else after a move, which takes transmit when
/// nobody holds it, names the slice to the Core and keys once the Core has
/// said yes. `tx.key` names no slice, so nothing keys before.
///
/// Every tap that may key ends without keying ``limit`` after it, the wait
/// for the microphone included, and on anything that changes under it:
/// another tap, another slice in view, the page or the app off the screen,
/// a lost link, or transmit gone to another device. ``PttKeyGuard`` carries
/// that to the moment `tx.key` is handed to the link. Who holds transmit is
/// read from ``TransmitModel`` each time, never kept.
///
/// A hold turns the button into VOX's and back (``switchButton()``). As
/// VOX's, a tap turns VOX on or off. On goes by the same way as a key, with
/// the same limit and the same reasons to end, so VOX arms on the slice in
/// view or not at all; off always goes, and takes the radio off the air.
///
/// The view says when its page is on the screen (``pageChanged(onScreen:)``)
/// and when the app is active (``sceneChanged(active:)``). Until both are
/// said to be so, nothing keys.
@MainActor
final class DrivingTransmit: ObservableObject {
    /// The slice transmit is on its way to.
    struct Moving: Equatable {
        let sliceId: Int
        let letter: String
    }

    /// The longest from a tap to `tx.key` leaving the phone.
    static let limit: Duration = .seconds(2)
    static let noSliceText = "There is no slice to transmit on."

    static func missedText(_ letter: String, vox: Bool = false) -> String {
        "Transmit did not move to slice \(letter). Tap \(vox ? "VOX" : "PTT") to try again."
    }

    /// The move under way; nil otherwise.
    @Published private(set) var moving: Moving?
    /// Why the last tap keyed nothing, until the next one.
    @Published private(set) var note: String?
    /// The button turns VOX on and off; else it is PTT.
    @Published private(set) var voxButton = false

    /// What a tap that starts something wants.
    private enum Purpose {
        case key, vox
    }

    private enum Stage: String {
        /// Waiting for this phone to hold transmit.
        case taking
        /// The slice is named; the Core has not answered.
        case naming
        /// The Core took the slice; the key goes once everything agrees.
        case named
        /// The PTT has the key; `tx.key` waits for the microphone.
        case keying
    }

    /// One tap that may key, until its key has gone or never will.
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
        /// False on a Core without the take, where nobody holds transmit
        /// until the key and this phone has one slice it can land on.
        let needsHold: Bool
        let purpose: Purpose
        var stage: Stage
        var keyGuard: PttKeyGuard?
    }

    /// The Core's word that transmit is on a slice: an accepted
    /// `tx.setTxSlice`, for as long as nothing could have moved it since.
    /// The badge alone is not that word: the Core may still keep the slice
    /// as taken and not chosen, and then keys another.
    private struct Chosen {
        let sliceId: Int
        let session: UInt64
        let holderEpoch: Int64
        let incarnation: Int64?
        let controlRevision: Int64?
        /// The mirror has shown transmit there since: anything else now is a move.
        var arrived: Bool
    }

    private let station: DrivingStation
    private let transmit: TransmitModel
    private let take: TransmitTakeModel
    private let clock: any Clock<Duration>
    private var move: Move?
    private var moves = 0
    private var timer: Task<Void, Never>?
    private var chosen: Chosen?
    /// The Core granted the take of the app's question: the slice in view
    /// is named once this phone shows as the holder. Never keys. It is the
    /// holder's epoch as the grant came, so a device that takes transmit
    /// after it is told from the one it was taken from.
    private var grantedAtEpoch: Int64?
    private var pageOnScreen = false
    private var appActive = false
    private var looking = false
    private var watches: Set<AnyCancellable> = []
    private static let logger = Logger(subsystem: "NereusSDR", category: "driving.ptt")

    init(station: DrivingStation, transmit: TransmitModel, take: TransmitTakeModel,
         clock: any Clock<Duration> = ContinuousClock()) {
        self.station = station
        self.transmit = transmit
        self.take = take
        self.clock = clock
        station.looked.sink { [weak self] in self?.look() }.store(in: &watches)
        station.main.panStack.transmitSliceAccepted.sink { [weak self] in self?.accepted($0) }.store(in: &watches)
        // These publish before they store, so the look waits a turn.
        transmit.$report.dropFirst().map { _ in }
            .merge(with: transmit.$ptt.dropFirst().map { _ in }, transmit.$keyedReadingsCurrent.dropFirst().map { _ in },
                   transmit.$txSliceId.dropFirst().map { _ in }, take.objectWillChange.map { _ in })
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
        transmit.refresh()
        if transmit.sendingHere {
            if voxButton {
                // First, so nothing said meanwhile keys again.
                turnVoxOff()
            }
            // The release always goes, whoever keyed. A voice message may only
            // wait to repeat while VOX has the radio, so its stop is not enough.
            unkey()
            _ = transmit.voiceMessageStop?()
            return
        }
        if move?.stage == .keying {
            unkey()
            return
        }
        if move != nil {
            cancel()
            return
        }
        note = nil
        grantedAtEpoch = nil
        if voxButton, voxOn {
            transmit.turnVoxOff()
            return
        }
        if transmit.voiceMessageStop?() == true {
            return
        }
        begin(voxButton ? .vox : .key)
    }

    /// Something for ``purpose`` starts, or the reason why not shows.
    private func begin(_ purpose: Purpose) {
        // What the mirror holds now, not what the last turn drew.
        catchUp()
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
        if purpose == .vox, let reason = voxReason(entry) {
            note = reason
            return
        }
        let report = transmit.report
        if report.heldElsewhere || report.holderTransferring {
            askOrSayWhy(report)
        } else if report.heldHere {
            if isReady(entry.id) {
                // Already there: nothing moves, and nothing says it does.
                start(entry, for: purpose, stage: .named, shown: false)
                look()
            } else {
                start(entry, for: purpose, stage: .naming)
                name()
            }
        } else if take.available {
            start(entry, for: purpose, stage: .taking)
            if !take.inFlight, !take.begin(sliceId: nil) {
                missed()
            }
        } else if station.controlled.count == 1 {
            start(entry, for: purpose, stage: .named, needsHold: false, shown: false)
            look()
        } else {
            note = take.unavailableReason
        }
    }

    // MARK: PTT or VOX

    /// VOX is on, or on its way on, and it is not another device's.
    var voxOn: Bool {
        transmit.voxOnOrArming && (transmit.ptt.voxArmed || !transmit.report.heldElsewhere)
    }

    /// Whether a hold may switch the button now. On the air, and with
    /// something on its way there, every press is a tap, so a long one
    /// takes the radio off the air as a short one does.
    var maySwitchButton: Bool {
        move == nil && !transmit.sendingHere
    }

    /// PTT becomes VOX's button, or PTT again; false when it may not now.
    /// Neither turns VOX on. PTT coming back turns it off, so the radio
    /// never keys by a voice while the button says PTT.
    func switchButton() -> Bool {
        transmit.refresh()
        guard maySwitchButton else {
            return false
        }
        note = nil
        if voxButton {
            turnVoxOff()
        }
        voxButton.toggle()
        return true
    }

    private func turnVoxOff() {
        if voxOn {
            transmit.turnVoxOff()
        }
    }

    /// Why VOX cannot turn on for `entry`: in CW it does nothing, and it
    /// needs this phone's microphone line.
    private func voxReason(_ entry: BandSlicesModel.Entry) -> String? {
        if BandSlice.isCw(modeLabel: entry.modeLabel) {
            return TransmitModel.cwNotUsedText
        }
        return transmit.microphoneLine ? nil : TransmitModel.voxNeedsMicrophone
    }

    /// Ends a move without keying.
    func cancel() {
        guard move != nil else {
            return
        }
        end("canceled")
    }

    /// Takes this phone off the air, and a key still on its way with it.
    /// Nothing here can key.
    private func unkey() {
        let keyGuard = move?.keyGuard
        if move != nil {
            end("a tap to unkey")
        }
        note = nil
        transmit.unkeyPtt(withdrawing: keyGuard)
    }

    /// Another device or the radio's own PTT holds transmit, or it is
    /// changing hands: the app's question where the take is offered, else
    /// its present reason. Nothing keys.
    private func askOrSayWhy(_ report: TransmitStateReport) {
        if take.available, report.heldElsewhere {
            take.begin(sliceId: nil) { [weak self] in
                guard let self else { return }
                self.transmit.refresh()
                self.grantedAtEpoch = self.transmit.report.holderEpoch
                self.nameAfterTheQuestion()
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
        guard let epoch = grantedAtEpoch else {
            return
        }
        let report = transmit.report
        if !transmit.keyedReadingsCurrent || (report.heldElsewhere && report.holderEpoch != epoch) {
            // The link went, or another device took transmit after the grant.
            grantedAtEpoch = nil
            return
        }
        guard report.heldHere else {
            return
        }
        grantedAtEpoch = nil
        station.refresh()
        guard let entry = station.inView, !entry.listening else {
            return
        }
        station.slices.sendTransmitSlice(entry.id, evenIfShown: true) { [weak self] answer in
            if case .refused(let reason) = answer {
                self?.note = reason
            }
        }
    }

    // MARK: A move

    private func start(_ entry: BandSlicesModel.Entry, for purpose: Purpose, stage: Stage, needsHold: Bool = true, shown: Bool = true) {
        moves += 1
        let number = moves
        let letter = BandSlice.letter(forIndex: entry.id)
        let wait = clock.drivingWait(Self.limit)
        let over = wait.over
        move = Move(number: number, sliceId: entry.id, letter: letter, slices: station.slices, isLate: wait.isOver,
                    shownRefusal: station.main.slices.refusal?.id, needsHold: needsHold, purpose: purpose, stage: stage)
        moving = shown ? Moving(sliceId: entry.id, letter: letter) : nil
        timer = Task { [weak self] in
            await over()
            guard !Task.isCancelled, let self, self.move?.number == number else {
                return
            }
            self.missed()
        }
    }

    /// The move is over. A key it asked for that has not gone to the link
    /// never does, and the PTT is idle again; one that has gone stays.
    private func end(_ why: String, note words: String? = nil) {
        guard let ended = move else {
            return
        }
        move = nil
        timer?.cancel()
        timer = nil
        moving = nil
        if let keyGuard = ended.keyGuard {
            guard keyGuard.cancel() else {
                note = nil
                return
            }
            transmit.withdraw(keyGuard)
        }
        note = words
        Self.logger.info("No key: \(why, privacy: .public), \(ended.stage.rawValue, privacy: .public)")
    }

    /// Out of time. The words say what did not happen: transmit reached the
    /// slice when only the microphone, or the PTT, was late.
    private func missed() {
        guard let move else {
            return
        }
        switch move.stage {
        case .taking, .naming:
            end("out of time", note: Self.missedText(move.letter, vox: move.purpose == .vox))
        case .named:
            let there = !move.needsHold || isReady(move.sliceId)
            end("out of time", note: there ? transmit.permission?.reason
                : Self.missedText(move.letter, vox: move.purpose == .vox))
        case .keying:
            end("out of time", note: PttController.microphoneDidNotStartText)
        }
    }

    /// `tx.setTxSlice` for the move's slice; its answer carries the move on.
    private func name() {
        guard let move else {
            return
        }
        self.move?.stage = .naming
        move.slices.sendTransmitSlice(move.sliceId, evenIfShown: true) { [weak self] answer in
            guard let self, self.move?.number == move.number else {
                return
            }
            switch answer {
            case .accepted:
                self.move?.stage = .named
                self.look()
            case .refused(let reason):
                self.end("the Core refused the slice", note: reason)
            case .asked:
                // The Core's question is up and says the rest.
                self.end("the Core asks first")
            case .notReached:
                self.missed()
            }
        }
    }

    /// Looks at everything a move depends on, now: ends it, takes its next
    /// step, or leaves it waiting.
    private func look() {
        // Catching up makes the station look again.
        guard !looking else {
            return
        }
        looking = true
        defer { looking = false }
        nameAfterTheQuestion()
        checkChosen()
        guard move != nil else {
            return
        }
        transmit.refresh()
        guard stillHolds(), let move else {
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
                end("the Core refused the take", note: refusal.text)
            }
        case .naming, .keying:
            break
        case .named:
            guard mayKey(move) else {
                return
            }
            catchUp()
            if stillHolds(), mayKey(move) {
                switch move.purpose {
                case .key: key()
                case .vox: armVox()
                }
            }
        }
    }

    /// Whether the tap still means what it did; ends the move when not.
    private func stillHolds() -> Bool {
        guard let move else {
            return false
        }
        if let why = changed(move) {
            end(why)
            return false
        }
        if move.isLate() {
            missed()
            return false
        }
        return true
    }

    /// What changed under the move; nil when nothing did.
    private func changed(_ move: Move) -> String? {
        let report = transmit.report
        if !pageOnScreen {
            return "the page is off the screen"
        }
        if !appActive {
            return "the app is not active"
        }
        if !transmit.keyedReadingsCurrent {
            return "the link is down"
        }
        if report.heldElsewhere {
            return "another device holds transmit"
        }
        if take.questionUp {
            return "a question about transmit is up"
        }
        guard let entry = station.inView, entry.id == move.sliceId, !entry.listening, station.slices === move.slices else {
            return "another slice is in view"
        }
        if move.stage != .keying, transmit.ptt.transmitting {
            return "this phone transmits"
        }
        if move.stage != .taking, move.needsHold, !report.heldHere {
            return "this phone no longer holds transmit"
        }
        if !move.needsHold, station.controlled.count != 1 {
            return "there is more than one slice"
        }
        if move.stage == .keying, move.needsHold, report.holderTransferring || !isReady(move.sliceId) {
            return "transmit moved"
        }
        return nil
    }

    /// Transmit is where the move wants it, and the PTT is free.
    private func mayKey(_ move: Move) -> Bool {
        switch transmit.ptt.state {
        case .idle, .refused:
            return !transmit.report.holderTransferring && (!move.needsHold || isReady(move.sliceId))
        default:
            return false
        }
    }

    // MARK: Keying

    /// Draws what the mirror holds now, on every open pan.
    private func catchUp() {
        for slices in openSlices {
            slices.catchUp()
        }
        station.refresh()
        transmit.refresh()
        checkChosen()
    }

    /// Transmit is on the slice, stays there when a key goes, and the Core
    /// has said so to this app since it could last have moved.
    private func isReady(_ sliceId: Int) -> Bool {
        chosen?.sliceId == sliceId && isSettled(sliceId)
    }

    private func isSettled(_ sliceId: Int) -> Bool {
        // A slice taken from another device is marked on the pan it was taken on.
        station.slices.transmitSliceIsSettled(sliceId) && !openSlices.contains { $0.takenHere.contains(sliceId) }
    }

    /// The Core accepted `sliceId` as this phone's transmit slice, from the
    /// page or from any TX button.
    private func accepted(_ sliceId: Int) {
        transmit.refresh()
        guard transmit.keyedReadingsCurrent, transmit.report.heldHere, let entry = controlledEntry(sliceId) else {
            chosen = nil
            return
        }
        chosen = Chosen(sliceId: sliceId, session: transmit.snapshotIdentity, holderEpoch: transmit.report.holderEpoch,
                        incarnation: entry.access?.incarnation, controlRevision: entry.access?.controlRevision,
                        arrived: isSettled(sliceId))
    }

    /// Forgets the Core's word once transmit may have moved: another
    /// session or holder, the slice closed or in other hands since, or
    /// transmit seen anywhere else.
    private func checkChosen() {
        guard let chosen else {
            return
        }
        guard transmit.keyedReadingsCurrent, transmit.snapshotIdentity == chosen.session, transmit.report.heldHere,
              transmit.report.holderEpoch == chosen.holderEpoch, let entry = controlledEntry(chosen.sliceId),
              entry.access?.incarnation == chosen.incarnation,
              entry.access?.controlRevision == chosen.controlRevision else {
            self.chosen = nil
            return
        }
        if isSettled(chosen.sliceId) {
            self.chosen?.arrived = true
        } else if chosen.arrived {
            self.chosen = nil
        }
    }

    private func controlledEntry(_ sliceId: Int) -> BandSlicesModel.Entry? {
        openSlices.lazy.flatMap(\.entries).first { $0.id == sliceId && !$0.listening }
    }

    private var openSlices: [BandSlicesModel] {
        let stack = station.main.panStack
        return stack.open.map { stack.band(for: $0).slices }
    }

    /// The one place a tap or a move keys from. A frequency still held back
    /// by the pacing of a drag goes to the Core first. The PTT asks
    /// ``stillKeys(_:)`` once the microphone runs.
    private func key() {
        guard let move else {
            return
        }
        let number = move.number
        let keyGuard = PttKeyGuard { [weak self] in await self?.stillKeys(number) ?? false }
        self.move?.stage = .keying
        self.move?.keyGuard = keyGuard
        // The PTT itself says the rest.
        moving = nil
        move.slices.finishDrag()
        let asked = transmit.keyPtt(guardedBy: keyGuard) { [weak self] sent in
            guard let self, self.move?.number == number else {
                return
            }
            // Not sent: the PTT says why (the microphone's own words, a refusal).
            self.end(sent ? "sent" : "the PTT did not key")
        }
        if !asked {
            end("the PTT took no key")
        }
    }

    /// The one place VOX turns on from. The same held-back frequency goes first.
    private func armVox() {
        guard let move else {
            return
        }
        end("VOX turns on instead")
        move.slices.finishDrag()
        if !transmit.voxOnOrArming {
            transmit.toggleVox()
        }
    }

    /// The last look, right before `tx.key` is handed to the link.
    private func stillKeys(_ number: Int) -> Bool {
        guard move?.number == number, !looking else {
            return false
        }
        looking = true
        defer { looking = false }
        catchUp()
        return stillHolds()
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
