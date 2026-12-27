// NereusSDR for iOS: what the Driving page shows, its lock, what each control may do, and the wheel's timer
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import QuartzCore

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
        case road, wheel, band, slices, steps, settings
    }

    enum Control: CaseIterable {
        case ptt, stop, volume, mute, tune, wheel, bandView, band, slice, step, settings, tabs
    }

    /// The wheel closes this long after its last touch.
    static let wheelIdle: Duration = .seconds(4)
    /// How long "Hold to unlock" is held; the view times it.
    static let unlockHold: Duration = .milliseconds(800)

    @Published private(set) var page = Page.road
    @Published private(set) var locked = false
    /// Counts the taps on something the lock blocks: each shakes "Hold to unlock".
    @Published private(set) var shakes = 0
    /// The app is active, as it last said.
    private(set) var appActive = false

    let station: DrivingStation
    let band: DrivingBand
    let tuning: DrivingTuning
    let transmit: DrivingTransmit

    private let settings: PhoneSettings
    private let haptics: DialHaptics
    private let clock: any Clock<Duration>
    /// This phone's transmit, as the whole app knows it.
    private let radio: TransmitModel
    /// The step page was opened from the wheel, and closes to it.
    private var wheelUnderSteps = false
    private var idle: DrivingIdle?
    private var idleTimer: Task<Void, Never>?
    private var watches: Set<AnyCancellable> = []

    /// `clock` times the wheel's closing and a move of transmit. `wheelClock`
    /// is the wheel's motion; tests give their own and turn it by hand
    /// (`wheelDrivesItself` false).
    init(main: MainScreenModel, settings: PhoneSettings, haptics: DialHaptics,
         clock: any Clock<Duration> = ContinuousClock(),
         wheelClock: @escaping () -> TimeInterval = { CACurrentMediaTime() }, wheelDrivesItself: Bool = true) {
        self.settings = settings
        self.haptics = haptics
        self.clock = clock
        radio = main.transmit
        station = DrivingStation(main: main)
        band = DrivingBand(station: station)
        tuning = DrivingTuning(station: station, settings: settings, haptics: haptics, clock: wheelClock,
                               drivesItself: wheelDrivesItself)
        transmit = DrivingTransmit(station: station, transmit: main.transmit, take: main.take, clock: clock)
        radio.$transmittingHere.removeDuplicates().dropFirst().sink { [weak self] transmitting in
            self?.objectWillChange.send()
            if transmitting {
                self?.closeWheel()
            }
        }.store(in: &watches)
        transmit.$moving.removeDuplicates().dropFirst()
            .sink { [weak self] _ in self?.objectWillChange.send() }.store(in: &watches)
        // Every turn of the wheel, the finger's or a coast's.
        tuning.spinner.$angle.dropFirst().sink { [weak self] _ in self?.touchedWheel() }.store(in: &watches)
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
        case .slice:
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
        if next == .band || next == .slices || next == .steps {
            transmit.cancel()
        }
        show(next, overWheel: next == .steps && page == .wheel)
    }

    /// Closes the open page: the step page to the wheel it was opened from,
    /// any other to the road page.
    func close() {
        show(page == .steps && wheelUnderSteps && mayShow(.wheel) ? .wheel : .road)
    }

    private func mayShow(_ page: Page) -> Bool {
        switch page {
        case .road: true
        case .wheel: enabled(.wheel)
        case .band: enabled(.band)
        case .slices: enabled(.slice)
        case .steps: enabled(.step)
        case .settings: enabled(.settings)
        }
    }

    private func show(_ next: Page, overWheel: Bool = false) {
        tuning.halt()
        wheelUnderSteps = overWheel
        if next != page {
            page = next
        }
        startIdleTimer()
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

    /// A finger came down on the wheel or lifted from it. A turn, and a
    /// finger that rests on it, count by themselves.
    func touchedWheel() {
        if page == .wheel {
            idle = clock.drivingIdle(Self.wheelIdle)
        }
    }

    private func closeWheel() {
        if page == .wheel || (page == .steps && wheelUnderSteps) {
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

    /// The wait ended: the wheel closes, unless it was touched meanwhile.
    private func idleOver() {
        guard let idle, idle.isOver() else {
            return
        }
        if tuning.wheelHeld || tuning.spinner.isCoasting {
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

/// The wheel's wait, from its last touch: whether it has passed, and the wait for it.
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
