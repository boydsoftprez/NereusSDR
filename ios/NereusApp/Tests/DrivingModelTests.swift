// NereusSDR for iOS: the Driving page's state: its pages, the lock, what each control may do, and the wheel's timer
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import NereusLink
import NereusMedia
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing

/// R-IOS-68. A move of transmit against the lock and the page's going is in
/// ``DrivingTransmitTests``, on a fake Core that answers.
@Suite("Driving model", .serialized, .timeLimit(.minutes(2)))
@MainActor
struct DrivingModelTests {
    private static let phoneId = "phone-id"
    private static let panadapter = TuneGestures.View(centerHz: 7_200_000, spanHz: 192_000)
    private static let pages: [DrivingModel.Page] = [.road, .wheel, .band, .modes, .slices, .steps, .settings]

    // MARK: What a control may do

    @Test("unlocked and receiving, everything is enabled; locked, only PTT, Stop, volume and mute")
    func lockedControls() async throws {
        let rig = try await Rig()
        #expect(!rig.page.locked && rig.page.page == .road)
        for control in DrivingModel.Control.allCases {
            #expect(rig.page.enabled(control), "\(control)")
        }
        rig.page.lock()
        for control in DrivingModel.Control.allCases {
            let live = [DrivingModel.Control.ptt, .stop, .volume, .mute].contains(control)
            #expect(rig.page.enabled(control) == live, "\(control)")
        }
        rig.page.unlock()
        #expect(DrivingModel.Control.allCases.allSatisfy { rig.page.enabled($0) })
    }

    @Test("while this phone transmits, tuning, the wheel, the band view, band, mode and slice are disabled")
    func transmittingControls() async throws {
        let rig = try await Rig()
        var told = 0
        let watch = rig.page.objectWillChange.sink { told += 1 }
        defer { watch.cancel() }
        await rig.onAir(true)
        #expect(told > 0)
        for control in DrivingModel.Control.allCases {
            let grayed = [DrivingModel.Control.tune, .wheel, .bandView, .band, .mode, .slice].contains(control)
            #expect(rig.page.enabled(control) == !grayed, "\(control)")
        }
        for page in [DrivingModel.Page.wheel, .band, .modes, .slices] {
            rig.page.open(page)
            #expect(rig.page.page == .road, "\(page)")
        }
        #expect(rig.page.shakes == 0)
        rig.page.open(.settings)
        #expect(rig.page.page == .settings)
        await rig.onAir(false)
        #expect(DrivingModel.Control.allCases.allSatisfy { rig.page.enabled($0) })
    }

    // MARK: Pages and the lock

    @Test("each page opens and closes to the road page; the step page closes to the wheel it was opened from")
    func pages() async throws {
        let rig = try await Rig()
        for page in Self.pages {
            rig.page.open(page)
            #expect(rig.page.page == page)
            rig.page.close()
            #expect(rig.page.page == .road, "\(page)")
        }
        rig.page.open(.wheel)
        rig.page.open(.steps)
        rig.page.close()
        #expect(rig.page.page == .wheel)
        rig.page.close()
        #expect(rig.page.page == .road)
    }

    @Test("the slice and mode pages opened from Settings go back there; going on the air and leaving still end on the road page")
    func slicesOverSettings() async throws {
        let rig = try await Rig()
        func open() {
            rig.page.open(.settings)
            rig.page.open(.slices)
            #expect(rig.page.page == .slices)
        }
        open()
        rig.page.close()
        #expect(rig.page.page == .settings)
        rig.page.close()
        #expect(rig.page.page == .road)
        rig.page.open(.settings)
        rig.page.open(.modes)
        #expect(rig.page.page == .modes)
        rig.page.close()
        #expect(rig.page.page == .settings)
        rig.page.close()
        // The slice in view: its button only closes the page.
        open()
        rig.page.pickSlice(0)
        #expect(rig.page.page == .settings)
        rig.page.close()
        rig.page.appeared()
        open()
        rig.page.disappeared()
        #expect(rig.page.page == .road)
        open()
        await rig.onAir(true)
        #expect(rig.page.page == .road)
        await rig.onAir(false)
        // From the road page it still closes to the road page.
        rig.page.open(.slices)
        rig.page.close()
        #expect(rig.page.page == .road)
    }

    @Test("locking on the wheel closes it; opening a page while locked changes nothing and shakes the button")
    func lockClosesTheWheel() async throws {
        let rig = try await Rig()
        rig.page.poked()
        #expect(rig.page.shakes == 0)
        rig.page.open(.wheel)
        rig.flick()
        rig.page.lock()
        #expect(rig.page.locked && rig.page.page == .road && !rig.page.tuning.spinner.isCoasting)
        for (index, page) in Self.pages.enumerated() {
            rig.page.open(page)
            #expect(rig.page.page == .road && rig.page.shakes == index + 1, "\(page)")
        }
        rig.page.poked()
        #expect(rig.page.shakes == Self.pages.count + 1)
        rig.page.unlock()
        rig.page.open(.band)
        #expect(rig.page.page == .band && rig.page.shakes == Self.pages.count + 1)
    }

    @Test("the lock stays on through another tab, another app and a lost link; a new page starts unlocked")
    func lockSurvives() async throws {
        let rig = try await Rig()
        rig.page.appeared()
        rig.page.lock()
        rig.page.disappeared()
        rig.page.appeared()
        #expect(rig.page.locked)
        rig.page.sceneChanged(active: false)
        rig.page.sceneChanged(active: true)
        #expect(rig.page.locked)
        rig.app.mirror.handle(.stateChanged(.ready))
        rig.app.mirror.handle(.stateChanged(.waitingToRetry(seconds: 2)))
        #expect(await Eventually.holds { !rig.app.main.transmit.keyedReadingsCurrent })
        await Self.quiet()
        #expect(rig.page.locked)
        #expect(!rig.newPage().locked)
    }

    @Test("locking and unlocking give one firm bump each, and none with the haptic switch off")
    func bumps() async throws {
        let rig = try await Rig()
        rig.page.lock()
        #expect(rig.recorder.impacts == [.rigid])
        rig.wheelClock.now += 1
        rig.page.lock()
        #expect(rig.recorder.impacts == [.rigid])
        rig.page.unlock()
        #expect(rig.recorder.impacts == [.rigid, .rigid])
        rig.wheelClock.now += 1
        rig.page.unlock()
        #expect(rig.recorder.impacts.count == 2)
        rig.app.phoneSettings.dialKilohertzBumps = false
        rig.page.lock()
        rig.wheelClock.now += 1
        rig.page.unlock()
        #expect(rig.recorder.impacts.count == 2)
    }

    @Test("locked during a drag on the band view, the finger's next moves and a tap tune nothing")
    func lockDuringADrag() async throws {
        let rig = try await Rig()
        let page = rig.page
        page.appeared()
        rig.app.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        rig.app.main.band.receive(.displayFrame(DisplayFrame(
            endpointId: 1, contextGeneration: 1, encoderSequence: 1, producerTimestamp: 1, isKeyframe: true,
            waterfallAdvance: true, minDbm: -160, maxDbm: 0, traceDbm: [-90, -90], waterfallDbm: [-90, -90], wideDbm: [])))
        #expect(await Eventually.holds { page.band.hasPicture })
        var dragged: CGFloat?
        /// The view's finger, as the page draws the view now.
        func finger() -> DrivingBandFinger {
            DrivingBandFinger(dragged: Binding(get: { dragged }, set: { dragged = $0 }), band: page.band,
                              tuning: page.tuning, tunes: page.enabled(.bandView) && page.tuning.reason == nil, width: 400)
        }
        func hz() -> Double? { rig.app.main.slices.active?.slice.frequencyHz }
        finger().move(to: -40)
        #expect(hz() == 7_241_000)
        let before = finger()
        page.lock()
        // A move that was on its way when the lock went on, then one after the view has heard of it.
        before.move(to: -80)
        #expect(hz() == 7_241_000)
        finger().lift()
        finger().move(to: -120)
        finger().move(to: -160)
        finger().tap(atX: 100)
        #expect(hz() == 7_241_000 && dragged == nil)
        page.unlock()
        finger().tap(atX: 100)
        #expect(hz() == 7_229_000)
    }

    // MARK: The wheel's timer

    @Test("the wheel closes 4 seconds after the last touch, and not at 3.9")
    func wheelCloses() async throws {
        let rig = try await Rig()
        #expect(DrivingModel.wheelIdle == .seconds(4) && DrivingModel.unlockHold == .milliseconds(800))
        rig.page.open(.wheel)
        await rig.pass(.milliseconds(3_900))
        #expect(rig.page.page == .wheel)
        rig.page.touchedWheel()
        await rig.pass(.milliseconds(3_900))
        #expect(rig.page.page == .wheel)
        rig.clock.advance(by: .milliseconds(100))
        #expect(await Eventually.holds { rig.page.page == .road })
        // Only the wheel closes by itself.
        rig.page.open(.band)
        await rig.pass(.seconds(30))
        #expect(rig.page.page == .band)
    }

    @Test("a coast still turning counts as a touch: the wheel closes 4 seconds after it ends")
    func coastKeepsTheWheel() async throws {
        let rig = try await Rig()
        rig.page.open(.wheel)
        rig.flick()
        await rig.pass(.milliseconds(3_900))
        rig.wheelClock.now += 0.01
        rig.page.tuning.spinner.frame(at: rig.wheelClock.now)
        try #require(rig.page.tuning.spinner.isCoasting)
        await rig.pass(.milliseconds(3_900))
        #expect(rig.page.page == .wheel)
        for _ in 0..<360 {
            rig.wheelClock.now += 1.0 / 120
            rig.page.tuning.spinner.frame(at: rig.wheelClock.now)
        }
        try #require(!rig.page.tuning.spinner.isCoasting)
        await rig.pass(.milliseconds(3_900))
        #expect(rig.page.page == .wheel)
        rig.clock.advance(by: .milliseconds(100))
        #expect(await Eventually.holds { rig.page.page == .road })
    }

    @Test("while VoiceOver runs the timer does not close the wheel; Done, the lock and keying do")
    func voiceOverKeepsTheWheel() async throws {
        let rig = try await Rig()
        let voiceOver = VoiceOver()
        let page = rig.newPage { voiceOver.running }
        page.open(.wheel)
        for _ in 0..<3 {
            await rig.pass(.seconds(4))
        }
        #expect(page.page == .wheel)
        page.close()
        #expect(page.page == .road)
        page.open(.wheel)
        page.lock()
        #expect(page.page == .road)
        page.unlock()
        page.open(.wheel)
        await rig.onAir(true)
        #expect(page.page == .road)
        await rig.onAir(false)
        page.open(.wheel)
        await rig.pass(.seconds(4))
        #expect(page.page == .wheel)
        // Turned off, the wheel closes at the end of the next wait.
        voiceOver.running = false
        await rig.pass(.seconds(4))
        #expect(await Eventually.holds { page.page == .road })
    }

    @Test("a finger resting on the wheel keeps it open")
    func heldWheelStays() async throws {
        let rig = try await Rig()
        rig.page.open(.wheel)
        rig.page.tuning.wheelTouched()
        rig.page.touchedWheel()
        for _ in 0..<3 {
            await rig.pass(.seconds(4))
        }
        #expect(rig.page.page == .wheel)
        rig.page.tuning.wheelReleased()
        rig.page.touchedWheel()
        await rig.pass(.milliseconds(3_900))
        #expect(rig.page.page == .wheel)
        rig.clock.advance(by: .milliseconds(100))
        #expect(await Eventually.holds { rig.page.page == .road })
    }

    /// VOX and CW key with no tap on PTT; it and Stop must then be on the screen.
    @Test("when this phone goes on the air every page without PTT closes to the road page, and Settings stays",
          arguments: [[.wheel], [.wheel, .steps], [.steps], [.band], [.modes], [.settings, .modes], [.slices], [.settings]] as [[DrivingModel.Page]])
    func onTheAir(_ opened: [DrivingModel.Page]) async throws {
        let rig = try await Rig()
        opened.forEach { rig.page.open($0) }
        #expect(rig.page.page == opened.last)
        await rig.onAir(true)
        #expect(rig.page.page == (opened == [.settings] ? .settings : .road))
    }

    // MARK: The page goes

    @Test("leaving goes back to the road page from any page but Settings, ends a coast and gives the view back")
    func leaving() async throws {
        let rig = try await Rig()
        let band = rig.app.main.band
        for page in Self.pages {
            rig.page.appeared()
            #expect(band.requestedView?.spanHz == DrivingBand.spanHz)
            rig.page.open(page)
            if page == .wheel {
                rig.flick()
            }
            rig.page.disappeared()
            #expect(rig.page.page == (page == .settings ? .settings : .road), "\(page)")
            #expect(!rig.page.tuning.spinner.isCoasting)
            #expect(band.requestedView == Self.panadapter, "\(page)")
            rig.page.close()
        }
    }

    // MARK: The app keeps it

    @Test("the app makes one page while Driving Mode is on, and lets it go, unlocked, with the band's view given back")
    func theAppKeepsOne() async throws {
        let rig = try await Rig()
        let app = rig.app
        #expect(app.drivingModel() == nil && app.driving == nil)
        app.sceneChanged(active: true)
        app.phoneSettings.drivingMode = true
        let page = try #require(app.drivingModel())
        #expect(page.appActive)
        app.sceneChanged(active: false)
        #expect(!page.appActive && app.drivingModel() === page)
        page.appeared()
        page.open(.settings)
        page.lock()
        #expect(app.main.band.requestedView?.spanHz == DrivingBand.spanHz)
        app.phoneSettings.drivingMode = false
        #expect(app.drivingModel() == nil)
        #expect(await Eventually.holds { app.driving == nil })
        #expect(!page.locked && page.page == .road)
        #expect(app.main.band.requestedView == Self.panadapter)
        app.phoneSettings.drivingMode = true
        #expect(app.drivingModel() !== page)
    }

    @Test("nothing keeps a page the app has let go")
    func released() async throws {
        let rig = try await Rig()
        rig.app.phoneSettings.drivingMode = true
        weak var page = rig.app.drivingModel()
        try #require(page != nil)
        page?.appeared()
        page?.open(.wheel)
        rig.app.phoneSettings.drivingMode = false
        #expect(await Eventually.holds { page == nil })
    }

    @Test("turned off while this phone transmits, the band's view goes back once it stops, and then the page goes")
    func turnedOffWhileTransmitting() async throws {
        let rig = try await Rig()
        let app = rig.app
        app.phoneSettings.drivingMode = true
        let page = try #require(app.drivingModel())
        page.appeared()
        page.lock()
        app.main.band.keyed = true
        app.phoneSettings.drivingMode = false
        #expect(await Eventually.holds { !page.locked })
        await Self.quiet()
        #expect(app.driving === page && app.main.band.requestedView?.spanHz == DrivingBand.spanHz)
        app.main.band.keyed = false
        #expect(await Eventually.holds { app.driving == nil })
        #expect(app.main.band.requestedView == Self.panadapter)
    }

    // MARK: Inside

    /// The app, not connected, with slice A at 7.236.400 on a 1 kHz step fed
    /// to its mirror by hand; and a Driving page on clocks the test moves.
    @MainActor
    private struct Rig {
        let app: AppModel
        let page: DrivingModel
        let recorder = DialTests.Recorder()
        let clock = HandClock()
        /// The wheel's motion and the haptics.
        let wheelClock = DialTests.TestClock()

        init() async throws {
            let suite = "DrivingModelTests-\(UUID().uuidString)"
            let defaults = try #require(UserDefaults(suiteName: suite))
            defaults.removePersistentDomain(forName: suite)
            let app = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                               displaySettings: BandDisplaySettingsStore(defaults: defaults))
            self.app = app
            app.main.transmit.thisDeviceId = DrivingModelTests.phoneId
            app.mirror.apply(.hello(LinkMessage.Hello(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
            app.mirror.apply(.capabilities(LinkMessage.Capabilities(properties: [
                .init(name: "propertyResultVersion", value: .i64(1)),
                .init(name: "remoteTxVersion", value: .i64(2)),
                .init(name: "txPermitted", value: .bool(true)),
            ])))
            app.mirror.apply(.authResult(LinkMessage.AuthResult(accepted: true, reason: "", retryable: false)))
            app.mirror.apply(BandTuningTests.Rig.slice(0, hz: 7_236_400, active: true, step: 1_000))
            app.mirror.apply(.objectCreate(LinkMessage.ObjectCreate(
                key: "txState", className: "TransmitState",
                properties: TransmitScreenTests.holder(DrivingModelTests.phoneId, short: "iPhone", keyed: false))))
            app.mirror.apply(.snapshotComplete)
            let page = Self.page(app, recorder, clock, wheelClock)
            self.page = page
            try #require(await Eventually.holds {
                page.station.inView?.stepHz == 1_000 && app.main.transmit.report.heldHere
                    && app.main.transmit.keyedReadingsCurrent
            })
            app.main.band.endpointId = 1
            app.main.band.requestView(DrivingModelTests.panadapter)
        }

        private static func page(_ app: AppModel, _ recorder: DialTests.Recorder, _ clock: HandClock,
                                 _ wheelClock: DialTests.TestClock,
                                 voiceOver: @escaping @MainActor () -> Bool = { false }) -> DrivingModel {
            DrivingModel(main: app.main, settings: app.phoneSettings,
                         haptics: DialHaptics(generator: recorder, clock: { wheelClock.now }), clock: clock,
                         wheelClock: { wheelClock.now }, wheelDrivesItself: false,
                         voiceOver: voiceOver)
        }

        func newPage(voiceOver: @escaping @MainActor () -> Bool = { false }) -> DrivingModel {
            Self.page(app, recorder, clock, wheelClock, voiceOver: voiceOver)
        }

        /// The radio goes on the air for this phone, or off it.
        func onAir(_ keyed: Bool) async {
            app.mirror.apply(TransmitScreenTests.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(keyed))]))
            #expect(await Eventually.holds { app.main.transmit.transmittingHere == keyed })
        }

        /// The page's clock moves, and everything it woke has run.
        func pass(_ duration: Duration) async {
            await DrivingModelTests.quiet()
            clock.advance(by: duration)
            await DrivingModelTests.quiet()
        }

        /// Rolls the wheel left and lets go: it coasts.
        func flick() {
            page.tuning.wheelTouched()
            for _ in 0..<8 {
                wheelClock.now += 1.0 / 120
                page.tuning.wheel(byPoints: -24)
            }
            page.tuning.wheelReleased()
            #expect(page.tuning.spinner.isCoasting)
        }
    }

    @MainActor
    private final class VoiceOver {
        var running = true
    }

    /// Lets every queued main-actor turn run.
    private static func quiet() async {
        for _ in 0..<500 {
            await Task.yield()
        }
    }
}
