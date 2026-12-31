// NereusSDR for iOS: what the Driving page shows, its lock, what each control may do, and the wheel's timer
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import QuartzCore
import UIKit

/// The Driving page's state (R-IOS-68): which of its pages shows, the lock,
/// and what each control may do now. It holds the page's other models, and it
/// alone tells them when the page and the app come and go.
///
/// ``AppModel/drivingModel()`` makes one while Driving Mode is on and keeps
/// it, so the lock stays on through sleep, another app, a lost link and
/// another tab, and is off when the app starts.
///
/// The lock is this page's alone. It is not the slice's own lock, and it
/// changes nothing about a move of transmit under way.
@MainActor
final class DrivingModel: ObservableObject {
    enum Page: Equatable {
        case road, wheel, band, modes, slices, steps, settings
    }

    enum Control: CaseIterable {
        case ptt, stop, volume, mute, tune, wheel, bandView, band, mode, slice, step, settings, tabs
    }

    /// The wheel closes this long after its last touch. While VoiceOver runs
    /// it stays: reaching Step or Done by swipes takes longer than that.
    static let wheelIdle: Duration = .seconds(4)
    /// How long "Hold to unlock" is held; the view times it.
    static let unlockHold: Duration = .milliseconds(800)
    /// How long PTT is held to become VOX's button, and to be PTT again: as long as the lock.
    static let pttHold = unlockHold
    /// "New slice" waits this long for its slice to appear, and as long again for it to come into view.
    static let newSliceLimit: Duration = .seconds(5)

    @Published private(set) var page = Page.road
    @Published private(set) var locked = false
    /// Counts the taps on something the lock blocks: each shakes "Hold to unlock".
    @Published private(set) var shakes = 0
    /// The Core's words for a band or a new slice it refused, until closed or the next page or press.
    @Published private(set) var note: String?
    /// "New slice" was pressed, and its slice is not in view yet.
    @Published private var newSlice: DrivingNewSlice?
    /// The app is active, as it last said.
    private(set) var appActive = false

    let station: DrivingStation
    let band: DrivingBand
    let tuning: DrivingTuning
    let transmit: DrivingTransmit

    private let settings: PhoneSettings
    private let haptics: DialHaptics
    private let clock: any Clock<Duration>
    private let voiceOver: @MainActor () -> Bool
    /// This phone's transmit, as the whole app knows it.
    private let radio: TransmitModel
    /// The page the open one was opened from and closes to: the wheel under
    /// the step page, Settings under the slice or mode page. Nil for the road page.
    private var under: Page?
    private var idle: DrivingIdle?
    private var idleTimer: Task<Void, Never>?
    private var newSliceTimer: Task<Void, Never>?
    /// The models whose words for the last press are heard.
    private var hearing: Set<AnyCancellable> = []
    private var watches: Set<AnyCancellable> = []

    /// `clock` times the wheel's closing, a move of transmit and the wait for a new slice. `wheelClock`
    /// is the wheel's motion; tests give their own and turn it by hand
    /// (`wheelDrivesItself` false). `voiceOver` says whether VoiceOver runs now.
    init(main: MainScreenModel, settings: PhoneSettings, haptics: DialHaptics,
         clock: any Clock<Duration> = ContinuousClock(),
         wheelClock: @escaping () -> TimeInterval = { CACurrentMediaTime() }, wheelDrivesItself: Bool = true,
         voiceOver: @escaping @MainActor () -> Bool = { DrivingModel.voiceOverRuns() }) {
        self.settings = settings
        self.haptics = haptics
        self.clock = clock
        self.voiceOver = voiceOver
        radio = main.transmit
        station = DrivingStation(main: main)
        band = DrivingBand(station: station)
        tuning = DrivingTuning(station: station, settings: settings, haptics: haptics, clock: wheelClock,
                               drivesItself: wheelDrivesItself)
        transmit = DrivingTransmit(station: station, transmit: main.transmit, take: main.take, clock: clock)
        radio.$transmittingHere.removeDuplicates().dropFirst().sink { [weak self] transmitting in
            self?.objectWillChange.send()
            if transmitting {
                self?.closeForPtt()
            }
        }.store(in: &watches)
        transmit.$moving.removeDuplicates().dropFirst()
            .sink { [weak self] _ in self?.objectWillChange.send() }.store(in: &watches)
        transmit.$voxButton.removeDuplicates().dropFirst()
            .sink { [weak self] _ in self?.objectWillChange.send() }.store(in: &watches)
        // Every turn of the wheel, the finger's or a coast's.
        tuning.spinner.$angle.dropFirst().sink { [weak self] _ in self?.touchedWheel() }.store(in: &watches)
        station.looked.sink { [weak self] in self?.lookForNewSlice() }.store(in: &watches)
    }

    // MARK: What a control may do

    /// Whether the page lets `control` act now. A control may have reasons of
    /// its own besides (``DrivingTuning/reason``).
    func enabled(_ control: Control) -> Bool {
        switch control {
        case .ptt, .stop, .volume, .mute:
            return true
        case .tune, .wheel, .bandView, .band:
            return !locked && !radio.transmittingHere
        case .mode, .slice:
            return !locked && !radio.transmittingHere && transmit.moving == nil
        case .step, .settings, .tabs:
            return !locked
        }
    }

    // MARK: Pages

    /// Opens one of the page's own pages, when its control may act.
    func open(_ next: Page) {
        guard !locked else {
            poked()
            return
        }
        guard next != page, mayShow(next) else {
            return
        }
        // These cover PTT, so nothing may key under them: a move of transmit
        // and a key that waits for the microphone end here.
        if [.band, .modes, .slices, .steps].contains(next) {
            transmit.cancel()
        }
        note = nil
        let over = (next == .steps && page == .wheel) || ((next == .slices || next == .modes) && page == .settings)
        show(next, over: over ? page : nil)
    }

    /// Closes the open page: the step page to the wheel it was opened from,
    /// the slice and mode pages to Settings where they were, any other to the road page.
    func close() {
        if let under, mayShow(under) {
            show(under)
        } else {
            show(.road)
        }
    }

    private func mayShow(_ page: Page) -> Bool {
        switch page {
        case .road: true
        case .wheel: enabled(.wheel)
        case .band: enabled(.band)
        case .modes: enabled(.mode)
        case .slices: enabled(.slice)
        case .steps: enabled(.step)
        case .settings: enabled(.settings)
        }
    }

    private func show(_ next: Page, over: Page? = nil) {
        tuning.halt()
        // A slice still on its way is only listed when it comes.
        stopWaitingForSlice()
        under = over
        if next != page {
            page = next
        }
        startIdleTimer()
    }

    /// This phone is on the air: PTT and Stop must be on the screen, and the
    /// wheel may not tune. Settings has PTT of its own.
    private func closeForPtt() {
        if page != .road && page != .settings {
            show(.road)
        }
    }

    /// The TX pill's Stop on this page: what Stop ends on every tab, and a
    /// key of VOX's or CW's or a voice message too, as a tap on PTT ends
    /// them. VOX stays armed. Unlike the tap it can never key, so a Stop
    /// just after the key has ended does nothing.
    func stopTransmitting() {
        radio.refresh()
        // A key still waiting for the microphone may not follow.
        transmit.cancel()
        // On the air the release goes too: the message may only wait to
        // repeat while VOX has the radio, and its stop may fail. The app's
        // Stop (``TransmitModel/stopAll()``) would leave VOX's key on.
        _ = radio.voiceMessageStop?()
        radio.unkeyPtt()
    }

    // MARK: PTT or VOX

    /// Whether holding PTT switches it now. Locked, it stays as it is: a
    /// long press is then a tap.
    var maySwitchPtt: Bool { !locked && transmit.maySwitchButton }

    /// PTT was held for ``pttHold``: it is VOX's button now, or PTT again,
    /// with the lock's bump. False when it may not switch.
    @discardableResult
    func switchPtt() -> Bool {
        guard !locked, transmit.switchButton() else {
            return false
        }
        bump()
        return true
    }

    // MARK: Picking a band, a mode, a slice or a step

    // None of these moves transmit: a slice only comes into view, and PTT
    // alone names it to the Core (``DrivingTransmit``).

    /// The controls of the pan the toolbar acts on.
    private var controls: PanControls { station.main.controls(for: station.main.toolbarPan) }

    /// A band's button: the band opens on the slice in view as from the
    /// Panadapter's band grid. The lit one only closes the page.
    func pickBand(_ id: Int) {
        guard page == .band, station.inView?.listening == false else {
            return
        }
        let controls = controls
        guard case .buttons(let bands, true) = controls.sheet.bandGrid, let band = bands.first(where: { $0.id == id }) else {
            return
        }
        if !band.lit {
            hear(controls.sheet.$note.eraseToAnyPublisher(), controls.bandStack.$note.eraseToAnyPublisher())
            _ = controls.sheet.pressBand(id, stack: controls.bandStack)
        }
        close()
    }

    /// A mode's button: one write of the slice in view's mode, as from the
    /// Modes tab. The lit one only closes the page.
    func pickMode(_ id: Int) {
        guard page == .modes, let entry = station.inView, !entry.listening,
              station.slices.catalog?.offeredModes.contains(where: { $0.id == id }) == true else {
            return
        }
        if entry.mode != id {
            station.slices.setMode(id, sliceId: entry.id)
        }
        close()
    }

    /// A slice's button: it comes into view, on its own pan.
    func pickSlice(_ id: Int) {
        guard page == .slices else {
            return
        }
        if id != station.inView?.id {
            station.show(id)
        }
        close()
    }

    /// A step's button: the slice in view's step, and back to where the page was opened.
    func pickStep(_ hz: Double) {
        guard page == .steps, let entry = station.inView, !entry.listening else {
            return
        }
        if entry.stepHz != hz {
            station.slices.setStep(hz, sliceId: entry.id)
        }
        close()
    }

    /// Whether a slice "New slice" asked for is still on its way.
    var addingSlice: Bool { newSlice != nil }

    /// "New slice": a slice on the pan in view. Once it appears it comes
    /// into view, and once it is in view the band page opens on it.
    func addSlice() {
        let main = station.main
        let sheet = controls.sheet
        guard page == .slices, newSlice == nil, sheet.addSliceOnPanReason(radio: main.radioName) == nil else {
            return
        }
        station.refresh()
        hear(sheet.$note.eraseToAnyPublisher(), station.slices.$refusal.map { $0?.text }.eraseToAnyPublisher())
        wait(for: DrivingNewSlice(before: Set(station.controlled.map(\.id)), wait: clock.drivingIdle(Self.newSliceLimit)))
        sheet.addSlice(on: main.toolbarPan)
    }

    /// The operator closed ``note``.
    func dismissNote() {
        note = nil
    }

    private func wait(for asked: DrivingNewSlice) {
        newSlice = asked
        newSliceTimer?.cancel()
        newSliceTimer = Task { [weak self] in
            await asked.wait.over()
            guard !Task.isCancelled else {
                return
            }
            self?.stopWaitingForSlice()
        }
    }

    private func stopWaitingForSlice() {
        newSliceTimer?.cancel()
        newSliceTimer = nil
        if newSlice != nil {
            newSlice = nil
        }
    }

    /// The slices changed: whether the one "New slice" asked for is there, and then in view.
    private func lookForNewSlice() {
        guard let asked = newSlice, !asked.wait.isOver() else {
            return
        }
        if asked.arrived == nil {
            guard let new = station.controlled.first(where: { !asked.before.contains($0.id) }) else {
                return
            }
            wait(for: DrivingNewSlice(before: asked.before, arrived: new.id, wait: clock.drivingIdle(Self.newSliceLimit)))
            // This looks again itself, before it returns.
            station.show(new.id)
        }
        // The Core makes it active first, so a band never opens on the slice before it.
        if let arrived = newSlice?.arrived, station.inView?.id == arrived {
            show(.band, over: under)
        }
    }

    /// Hears what the Core says to the press about to go: its words show on
    /// the page, and end a wait for a new slice.
    private func hear(_ words: AnyPublisher<String?, Never>...) {
        note = nil
        hearing = Set(words.map { words in
            words.dropFirst().sink { [weak self] text in
                guard let self else { return }
                note = text
                if text != nil {
                    stopWaitingForSlice()
                }
            }
        })
    }

    // MARK: The lock

    /// The padlock: on with one tap, back on the road page.
    func lock() {
        guard !locked else {
            return
        }
        locked = true
        show(.road)
        bump()
    }

    /// "Hold to unlock" was held for ``unlockHold``.
    func unlock() {
        guard locked else {
            return
        }
        locked = false
        bump()
    }

    /// A tap on something the lock blocks.
    func poked() {
        if locked {
            shakes += 1
        }
    }

    /// One firm bump, on the switch for the tuning's own.
    private func bump() {
        haptics.bumpsOnKilohertz = settings.dialKilohertzBumps
        haptics.play([.tenthStep(0)])
    }

    // MARK: The wheel's timer

    #if DEBUG
    /// A UI test on a busy Mac takes longer than `wheelIdle` from one touch to
    /// the next. With this launch argument a debug build keeps the wheel open
    /// as it does for VoiceOver.
    static let wheelStaysArgument = "-NereusWheelStays"
    #endif

    static func voiceOverRuns() -> Bool {
        #if DEBUG
        if ProcessInfo.processInfo.arguments.contains(wheelStaysArgument) {
            return true
        }
        #endif
        return UIAccessibility.isVoiceOverRunning
    }

    /// A finger came down on the wheel or lifted from it. A turn, and a
    /// finger that rests on it, count by themselves.
    func touchedWheel() {
        if page == .wheel {
            idle = clock.drivingIdle(Self.wheelIdle)
        }
    }

    private func closeWheel() {
        if page == .wheel || (page == .steps && under == .wheel) {
            show(.road)
        }
    }

    private func startIdleTimer() {
        idleTimer?.cancel()
        idleTimer = nil
        idle = nil
        guard page == .wheel else {
            return
        }
        touchedWheel()
        idleTimer = Task { [weak self] in
            // Nothing here holds the page while it waits.
            while let over = self?.idle?.over {
                await over()
                guard !Task.isCancelled, let self else {
                    return
                }
                self.idleOver()
            }
        }
    }

    /// The wait ended: the wheel closes, unless it was touched meanwhile or VoiceOver runs.
    private func idleOver() {
        guard let idle, idle.isOver() else {
            return
        }
        if tuning.wheelHeld || tuning.spinner.isCoasting || voiceOver() {
            touchedWheel()
        } else {
            closeWheel()
        }
    }

    // MARK: The page and the app come and go

    /// The Driving tab is on the screen. PTT counts as on the screen with it,
    /// whichever of its pages shows.
    func appeared() {
        band.appeared()
        transmit.pageChanged(onScreen: true)
    }

    /// The Driving tab left the screen. The lock stays, and so do the Settings.
    func disappeared() {
        transmit.pageChanged(onScreen: false)
        hearing = []
        note = nil
        show(page == .settings ? .settings : .road)
        band.disappeared()
    }

    /// The app became active, or stopped being so.
    func sceneChanged(active: Bool) {
        appActive = active
        transmit.sceneChanged(active: active)
    }

    /// Driving Mode was turned off.
    func turnedOff() {
        disappeared()
        show(.road)
        locked = false
    }
}

/// A slice "New slice" asked for.
private struct DrivingNewSlice {
    /// The slices this phone controlled before the press.
    let before: Set<Int>
    /// The new one, once it is there.
    var arrived: Int?
    let wait: DrivingIdle
}

/// A wait, as the wheel's from its last touch: whether it has passed, and the wait for it.
private struct DrivingIdle {
    let isOver: () -> Bool
    let over: @Sendable () async -> Void
}

private extension Clock where Duration == Swift.Duration {
    func drivingIdle(_ limit: Swift.Duration) -> DrivingIdle {
        let deadline = now.advanced(by: limit)
        return DrivingIdle(isOver: { now >= deadline }, over: { try? await sleep(until: deadline, tolerance: nil) })
    }
}
