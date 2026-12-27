// NereusSDR for iOS: the Driving page's PTT: it keys the slice in view or nothing
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMedia
import NereusMirror
@testable import NereusSDR
import Testing

/// R-IOS-02, R-IOS-64: the real app on a fake Core that lets this phone
/// transmit, with slices A and B. Every case counts the keys the fake
/// received; one where nothing may key first moves the test's clock past a
/// move's limit and waits for everything the app had queued.
@Suite("Driving PTT", .serialized, .timeLimit(.minutes(3)))
@MainActor
struct DrivingTransmitTests {
    static let phoneId = "phone-id"
    static let macBookId = SeveralDevicesScreenTests.macBookId
    static let missed = "Transmit did not move to slice B. Tap PTT to try again."

    // MARK: Keying

    @Test("holding on A with A in view: one tap keys once and names no slice")
    func keysAtOnce() async throws {
        let rig = try await Rig()
        rig.driving.tap()
        #expect(await rig.keyed())
        await rig.settled()
        #expect(rig.order == ["tx.key"])
        #expect(rig.driving.moving == nil && rig.driving.note == nil)
        await rig.end()
    }

    @Test("holding on A with B in view: B is named, and only the Core's answer lets one key go")
    func movesThenKeys() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(rig.driving.moving == DrivingTransmit.Moving(sliceId: 1, letter: "B"))
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        #expect(rig.namedSlices == [1])
        // The badge already shows B; the Core has not said so.
        #expect(await Eventually.holds { rig.station.inView?.slice.txSlice == true })
        await rig.settled()
        #expect(rig.keys == 0)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await rig.keyed())
        await rig.settled()
        #expect(rig.order == [BandSlicesModel.setTxSliceVerb, "tx.key"])
        #expect(rig.driving.moving == nil && rig.driving.note == nil)
        await rig.end()
    }

    @Test("nobody holding: take, name the slice, key, each after the last one's answer")
    func takesThenNamesThenKeys() async throws {
        let rig = try await Rig(holder: "")
        rig.driving.tap()
        #expect(rig.driving.moving?.sliceId == 0)
        #expect(await rig.sent(TransmitTakeModel.takeVerb))
        await rig.settled()
        #expect(rig.order == [TransmitTakeModel.takeVerb])
        try await rig.answer(TransmitTakeModel.takeVerb)
        await rig.hold(by: Self.phoneId)
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        await rig.settled()
        #expect(rig.namedSlices == [0] && rig.keys == 0)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await rig.keyed())
        await rig.settled()
        #expect(rig.order == [TransmitTakeModel.takeVerb, BandSlicesModel.setTxSliceVerb, "tx.key"])
        await rig.end()
    }

    @Test("a slice this phone took is named before it keys, though its badge is lit", arguments: [1, 2])
    func takenSliceIsNamedFirst(pans: Int) async throws {
        let rig = try await Rig(inView: 1, onAir: 1, pans: pans)
        // Take control marks the slice on the first pan's slices, whichever pan shows it.
        rig.model.main.slices.tookControl(1, revision: 0)
        rig.model.main.slices.catchUp()
        #expect(rig.station.inView?.slice.txSlice == true)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        await rig.settled()
        #expect(rig.namedSlices == [1] && rig.keys == 0)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await rig.keyed())
        rig.driving.tap()
        #expect(await Eventually.holds { !rig.fake.keyed && rig.transmit.ptt.state == .idle })
        // Named once: the next tap keys at once.
        rig.driving.tap()
        #expect(await Eventually.holds { rig.keys == 2 })
        await rig.settled()
        #expect(rig.order == [BandSlicesModel.setTxSliceVerb, "tx.key", "tx.key"])
        await rig.end()
    }

    @Test("two pans: the second pan's slice in view is the one named and keyed")
    func secondPan() async throws {
        let rig = try await Rig(inView: 1, pans: 2)
        #expect(rig.station.slices !== rig.model.main.slices)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        #expect(rig.namedSlices == [1])
        await rig.settled()
        #expect(rig.keys == 0)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await rig.keyed())
        await rig.settled()
        #expect(rig.keys == 1)
        await rig.end()
    }

    @Test("a radio still leaving transmit on A keys B only once the Core shows it is off the air")
    func waitsForTheRadioToUnkey() async throws {
        let rig = try await Rig(inView: 1)
        await rig.fake.deliver(TransmitScreenTests.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(true))]))
        #expect(await Eventually.holds { rig.transmit.report.keyed })
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await Eventually.holds { rig.model.main.slices.transmitSliceIsSettled(1) == false && rig.driving.moving != nil })
        await rig.settled()
        #expect(rig.keys == 0)
        await rig.fake.deliver(TransmitScreenTests.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(false)),
                                                                 .init(ordinal: 3, name: "txSliceId", value: .i64(1))]))
        #expect(await rig.keyed())
        await rig.settled()
        #expect(rig.keys == 1)
        await rig.end()
    }

    // MARK: Stopping

    @Test("a tap while keyed unkeys, with B in view and transmit on A")
    func unkeysFirst() async throws {
        let rig = try await Rig()
        rig.driving.tap()
        #expect(await rig.keyed())
        await rig.look(at: 1)
        rig.driving.tap()
        #expect(await rig.sent("tx.unkey"))
        #expect(await Eventually.holds { !rig.fake.keyed })
        await rig.expectKeys(1)
        #expect(rig.namedSlices.isEmpty)
        await rig.end()
    }

    @Test("a tap while a voice message sends stops the message and keys nothing")
    func stopsTheMessage() async throws {
        let rig = try await Rig(inView: 1)
        var stops = 0
        rig.transmit.voiceMessageStop = { stops += 1; return true }
        rig.driving.tap()
        #expect(stops == 1 && rig.driving.moving == nil)
        await rig.expectKeys(0)
        #expect(rig.order.isEmpty)
        await rig.end()
    }

    // MARK: Another device holds transmit

    @Test("another device holding: the question; Take transmit names the slice in view and keys nothing; the next tap keys")
    func asksThenNames() async throws {
        let rig = try await Rig(holder: Self.macBookId, inView: 1)
        rig.driving.tap()
        #expect(rig.model.main.take.asked != nil)
        #expect(rig.driving.moving == nil && rig.driving.note == nil)
        await rig.settled()
        #expect(rig.order.isEmpty)
        // No limit of time on the operator's answer.
        rig.clock.advance(by: .seconds(30))
        let confirming = Task { await rig.model.main.take.confirm() }
        #expect(await rig.sent(TransmitTakeModel.takeVerb))
        try await rig.answer(TransmitTakeModel.takeVerb)
        await confirming.value
        await rig.hold(by: Self.phoneId)
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        #expect(rig.namedSlices == [1])
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        await rig.expectKeys(0)
        #expect(rig.order == [TransmitTakeModel.takeVerb, BandSlicesModel.setTxSliceVerb])
        rig.driving.tap()
        #expect(await rig.keyed())
        await rig.settled()
        #expect(rig.order == [TransmitTakeModel.takeVerb, BandSlicesModel.setTxSliceVerb, "tx.key"])
        await rig.end()
    }

    @Test("a Core that refuses the take: its words, and no key")
    func takeRefused() async throws {
        let rig = try await Rig(holder: "")
        rig.driving.tap()
        #expect(await rig.sent(TransmitTakeModel.takeVerb))
        try await rig.answer(TransmitTakeModel.takeVerb, refused: "Transmit is locked at the Core.")
        #expect(await Eventually.holds { rig.driving.note == "Transmit is locked at the Core." })
        #expect(rig.driving.moving == nil)
        await rig.expectKeys(0)
        #expect(rig.order == [TransmitTakeModel.takeVerb])
        await rig.end()
    }

    @Test("a Core that refuses the slice: its words, and no key")
    func sliceRefused() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        try await rig.answer(BandSlicesModel.setTxSliceVerb, refused: "Take transmit on this device first.")
        #expect(await Eventually.holds { rig.driving.note == "Take transmit on this device first." })
        #expect(rig.driving.moving == nil)
        await rig.expectKeys(0)
        await rig.end()
    }

    // MARK: A move that ends without keying

    @Test("an answer after two seconds never keys, and the note says what to do")
    func lateAnswer() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        rig.clock.advance(by: DrivingTransmit.limit)
        #expect(await Eventually.holds { rig.driving.note != nil })
        #expect(rig.driving.note == Self.missed && rig.driving.moving == nil)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        await rig.expectKeys(0)
        #expect(rig.driving.note == Self.missed)
        await rig.end()
    }

    enum Change: CaseIterable, Sendable {
        case tapAgain, otherSlice, pageLeft, appLeft, otherDevice
    }

    @Test("a change during a move ends it, and the Core's later answer keys nothing", arguments: Change.allCases)
    func changeEndsTheMove(_ change: Change) async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        #expect(rig.driving.moving != nil)
        switch change {
        case .tapAgain:
            rig.driving.tap()
            #expect(rig.driving.moving == nil)
        case .otherSlice:
            await rig.look(at: 0)
        case .pageLeft:
            rig.driving.pageChanged(onScreen: false)
            rig.driving.pageChanged(onScreen: true)
        case .appLeft:
            rig.driving.sceneChanged(active: false)
            rig.driving.sceneChanged(active: true)
        case .otherDevice:
            rig.fake.otherDeviceTakes("MacBook")
            await rig.hold(by: Self.macBookId)
        }
        #expect(await Eventually.holds { rig.driving.moving == nil })
        #expect(rig.driving.note == nil)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        await rig.expectKeys(0)
        #expect(rig.order == [BandSlicesModel.setTxSliceVerb])
        await rig.end()
    }

    @Test("a lost link during a move ends it, and nothing keys")
    func lostLinkEndsTheMove() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        await rig.fake.dropLink()
        #expect(await Eventually.holds { rig.driving.moving == nil })
        rig.clock.advance(by: .seconds(3))
        await MainQueue.drained()
        await rig.transmit.controller.settle()
        #expect(rig.keys == 0)
        await rig.end()
    }

    @Test("another TX button pressed during a move: the older answer keys nothing")
    func anotherChoiceEndsTheMove() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        #expect(await Eventually.holds { rig.station.controlled.first?.slice.txSlice == false })
        rig.model.main.slices.selectForTransmit(0)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await Eventually.holds { rig.namedSlices == [1, 0] })
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        await rig.expectKeys(0)
        await rig.end()
    }

    // MARK: Nothing to key

    @Test("no slice in view, and one this phone only listens to: the reason, and nothing sent")
    func nothingInView() async throws {
        let rig = try await Rig()
        await rig.fake.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "access:0", className: SliceAccess.accessClass, properties: [
                .init(ordinal: 0, name: "sliceId", value: .i64(0)),
                .init(ordinal: 1, name: "incarnation", value: .i64(40)),
                .init(ordinal: 2, name: "controllerDeviceId", value: .utf8("shack-desktop")),
                .init(ordinal: 3, name: "controlRevision", value: .i64(12)),
                .init(ordinal: 4, name: "listenerDeviceIds", value: .utf8("[]")),
            ])))
        await rig.setCapabilities([SliceAccess.capability: .i64(2)])
        rig.model.main.slices.thisDeviceId = Self.phoneId
        #expect(await Eventually.holds { rig.station.inView?.listening == true })
        rig.driving.tap()
        #expect(rig.driving.note != nil && rig.driving.note == rig.station.inView?.ownerLine)
        for id in [0, 1] {
            await rig.fake.deliver(.objectDestroy(LinkMessage.ObjectDestroy(key: "slice:\(id)", className: "SliceModel")))
        }
        #expect(await Eventually.holds { rig.station.inView == nil })
        rig.driving.tap()
        #expect(rig.driving.note == "There is no slice to transmit on.")
        await rig.expectKeys(0)
        #expect(rig.order.isEmpty)
        await rig.end()
    }

    @Test("a Core without remote transmit: no command, and the app's present words")
    func noRemoteTransmit() async throws {
        let rig = try await Rig()
        await rig.setCapabilities(["remoteTxVersion": .i64(0)])
        #expect(await Eventually.holds { !rig.transmit.offered })
        rig.driving.tap()
        #expect(rig.transmit.heldNote == TransmitModel.noRemoteTransmitText)
        #expect(rig.driving.moving == nil)
        await rig.expectKeys(0)
        #expect(rig.order.isEmpty)
        await rig.end()
    }

    @Test("a Core without the take, nobody holding: one slice keys, two say why not", arguments: [1, 2])
    func olderCore(slices: Int) async throws {
        let rig = try await Rig(holder: "", remoteTxVersion: 1)
        if slices == 1 {
            await rig.fake.deliver(.objectDestroy(LinkMessage.ObjectDestroy(key: "slice:1", className: "SliceModel")))
            #expect(await Eventually.holds { rig.station.controlled.count == 1 })
            rig.driving.tap()
            #expect(await rig.keyed())
            await rig.expectKeys(1)
            #expect(rig.driving.note == nil)
        } else {
            rig.driving.tap()
            #expect(rig.driving.note == TransmitTakeModel.olderCoreText)
            await rig.expectKeys(0)
        }
        #expect(rig.namedSlices.isEmpty)
        await rig.end()
    }

    // MARK: The fake Core

    /// The app on a fake Core with this phone's slices A and B, transmit
    /// held by `holder` ("" for nobody) on slice `onAir`, and `inView` the
    /// active slice; with two pans, B is on the second.
    @MainActor
    private final class Rig {
        let model: AppModel
        let fake: FakeStation
        let station: DrivingStation
        let driving: DrivingTransmit
        let clock = HandClock()
        private let suite: String

        var transmit: TransmitModel { model.main.transmit }

        init(holder: String = DrivingTransmitTests.phoneId, inView: Int = 0, onAir: Int = 0, pans: Int = 1,
             remoteTxVersion: Int64 = 2) async throws {
            suite = "DrivingTransmitTests-\(UUID().uuidString)"
            let defaults = try #require(UserDefaults(suiteName: suite))
            model = AppModel(phoneSettings: PhoneSettings(defaults: defaults), mediaPeerFactory: { DrivingSilentPeer() },
                             displaySettings: BandDisplaySettingsStore(defaults: defaults))
            fake = try FakeStation(additions: FakeStation.Additions.all.union(.remoteTx))
            model.main.panStack.allowsMorePans = pans > 1
            model.main.transmit.thisDeviceId = DrivingTransmitTests.phoneId
            await model.connect(to: fake.endpoint, trust: fake.trust, authenticator: fake.authenticator,
                                transportFactory: fake.transportFactory)
            #expect(await fake.waitUntilLive())
            try await MainScreenShotTests.fill(fake)
            for id in [0, 1] {
                await fake.deliver(.delta(LinkMessage.Delta(key: "slice:\(id)", properties: [
                    .init(ordinal: 27, name: "panKey", value: .utf8(id == 1 && pans > 1 ? "pan-1" : "pan-0")),
                    .init(name: "txSlice", value: .bool(id == onAir)),
                ])))
            }
            var state = TransmitScreenTests.holder(holder, short: Self.short(holder), keyed: false)
            state.append(.init(ordinal: 3, name: "txSliceId", value: .i64(Int64(onAir))))
            state.append(.init(ordinal: 17, name: "stopSerial", value: .i64(0)))
            await fake.deliver(.objectCreate(LinkMessage.ObjectCreate(key: "txState", className: "TransmitState",
                                                                     properties: state)))
            await fake.deliver(.objectCreate(LinkMessage.ObjectCreate(key: "connectedDevices",
                                                                     className: "ConnectedDevicesFacade", properties: [
                .init(ordinal: 0, name: "listJson", value: .utf8("[]")),
                .init(ordinal: 1, name: "revision", value: .i64(1)),
                .init(ordinal: 2, name: "deviceLimit", value: .i64(4)),
            ])))
            await fake.deliver(SeveralDevicesScreenTests.connectedDevices(macBookAwayFor: nil))
            station = DrivingStation(main: model.main)
            driving = DrivingTransmit(station: station, transmit: model.main.transmit, take: model.main.take, clock: clock)
            driving.pageChanged(onScreen: true)
            driving.sceneChanged(active: true)
            await setCapabilities([SeveralDevices.capability: .i64(1), "remoteTxVersion": .i64(remoteTxVersion),
                                   "txPermitted": .bool(holder.isEmpty || holder == DrivingTransmitTests.phoneId)])
            let main = model.main
            #expect(await Eventually.holds {
                main.transmit.offered && main.transmit.report.held == !holder.isEmpty
                    && main.transmit.keyedReadingsCurrent && main.band.catalog != nil
                    && main.take.available == (remoteTxVersion >= 2)
                    && main.slices.canSelectTransmitSlice && !main.slices.entries.isEmpty
            })
            if pans > 1 {
                main.panStack.addPan()
                #expect(await Eventually.holds { main.panStack.open.count == 2 && main.toolbarPan != .first })
            }
            await look(at: inView)
            let elsewhere = !holder.isEmpty && holder != DrivingTransmitTests.phoneId
            #expect(await Eventually.holds {
                self.station.controlled.count == 2
                    && self.station.controlled.first { $0.slice.txSlice }?.id == onAir
                    && (elsewhere == (self.transmit.ptt.state != .idle))
            })
        }

        static func short(_ holder: String) -> String {
            holder == DrivingTransmitTests.phoneId ? "iPhone" : holder.isEmpty ? "" : "MacBook"
        }

        /// The Core makes `sliceId` the active slice.
        func look(at sliceId: Int) async {
            for id in [0, 1] {
                await fake.deliver(.delta(LinkMessage.Delta(key: "slice:\(id)", properties: [
                    .init(ordinal: 11, name: "active", value: .bool(id == sliceId)),
                ])))
            }
            #expect(await Eventually.holds { self.station.inView?.id == sliceId })
        }

        /// The Core says who holds transmit now.
        func hold(by id: String) async {
            await fake.deliver(TransmitScreenTests.txStateDelta(
                TransmitScreenTests.holder(id, short: Self.short(id), keyed: false)))
            #expect(await Eventually.holds {
                self.transmit.report.held && self.transmit.report.heldHere == (id == DrivingTransmitTests.phoneId)
            })
        }

        func setCapabilities(_ changes: [String: LinkMessage.PropertyValue]) async {
            var capabilities = model.mirror.capabilities.compactMap { name, value in
                changes[name] == nil ? LinkMessage.PropertyEntry(name: name, value: value.wireValue) : nil
            }
            for (name, value) in changes.sorted(by: { $0.key < $1.key }) {
                capabilities.append(LinkMessage.PropertyEntry(name: name, value: value))
            }
            await fake.deliver(.capabilities(LinkMessage.Capabilities(properties: capabilities)))
        }

        // MARK: What the Core received

        /// Each command once: a key goes in three copies under one id.
        private var invokes: [LinkMessage.CommandInvoke] {
            var seen = Set<String>()
            return fake.messages.compactMap(TransmitScreenTests.invoke).filter { seen.insert("\($0.verb) \($0.id)").inserted }
        }

        /// The commands that move transmit or key, in order.
        var order: [String] {
            let verbs: Set<String> = [TransmitTakeModel.takeVerb, BandSlicesModel.setTxSliceVerb, "tx.key"]
            return invokes.map(\.verb).filter(verbs.contains)
        }

        var keys: Int { order.filter { $0 == "tx.key" }.count }

        var namedSlices: [Int64] {
            invokes.filter { $0.verb == BandSlicesModel.setTxSliceVerb }.compactMap {
                if case .i64(let id)? = $0.args.first?.value { return id }
                return nil
            }
        }

        // MARK: Waits

        func sent(_ verb: String) async -> Bool {
            await Eventually.holds { self.invokes.contains { $0.verb == verb } }
        }

        func keyed() async -> Bool {
            await Eventually.holds { self.transmit.ptt.state.isKeyed && self.fake.keyed }
        }

        /// Everything the app had queued has reached the Core, and every
        /// answer before it the app.
        func settled() async {
            for _ in 0..<2 {
                await MainQueue.drained()
                await TransmitScreenTests.barrier(model, fake)
            }
        }

        /// Past a move's limit, nothing more has keyed.
        func expectKeys(_ count: Int, sourceLocation: SourceLocation = #_sourceLocation) async {
            await settled()
            clock.advance(by: .seconds(3))
            await settled()
            #expect(keys == count, sourceLocation: sourceLocation)
        }

        func answer(_ verb: String, refused reason: String? = nil) async throws {
            let invoke = try #require(invokes.last { $0.verb == verb })
            await fake.deliver(.commandResult(LinkMessage.CommandResult(
                verb: verb, id: invoke.id, accepted: reason == nil, reason: reason ?? "", affected: [], values: nil)))
        }

        func end() async {
            await model.disconnect()
            UserDefaults.standard.removePersistentDomain(forName: suite)
        }
    }
}

/// A clock a test moves by hand.
private final class HandClock: Clock, @unchecked Sendable {
    struct Instant: InstantProtocol {
        var offset: Duration
        func advanced(by duration: Duration) -> Instant { Instant(offset: offset + duration) }
        func duration(to other: Instant) -> Duration { other.offset - offset }
        static func < (lhs: Instant, rhs: Instant) -> Bool { lhs.offset < rhs.offset }
    }

    private let lock = NSLock()
    private var current = Instant(offset: .zero)
    private var nextId = 0
    private var cancelled: Set<Int> = []
    private var sleepers: [Int: (deadline: Instant, wake: CheckedContinuation<Void, Error>)] = [:]

    var now: Instant { lock.withLock { current } }
    var minimumResolution: Duration { .zero }

    func sleep(until deadline: Instant, tolerance: Duration?) async throws {
        let id = lock.withLock { () -> Int in
            nextId += 1
            return nextId
        }
        try await withTaskCancellationHandler {
            try await withCheckedThrowingContinuation { (wake: CheckedContinuation<Void, Error>) in
                let ended = lock.withLock { () -> Result<Void, Error>? in
                    if cancelled.remove(id) != nil {
                        return .failure(CancellationError())
                    }
                    if deadline <= current {
                        return .success(())
                    }
                    sleepers[id] = (deadline, wake)
                    return nil
                }
                if let ended {
                    wake.resume(with: ended)
                }
            }
        } onCancel: {
            let wake = lock.withLock { () -> CheckedContinuation<Void, Error>? in
                if let sleeper = sleepers.removeValue(forKey: id) {
                    return sleeper.wake
                }
                cancelled.insert(id)
                return nil
            }
            wake?.resume(throwing: CancellationError())
        }
    }

    func advance(by duration: Duration) {
        let due = lock.withLock { () -> [CheckedContinuation<Void, Error>] in
            current = current.advanced(by: duration)
            let ids = sleepers.filter { $0.value.deadline <= current }.map(\.key)
            return ids.compactMap { sleepers.removeValue(forKey: $0)?.wake }
        }
        due.forEach { $0.resume() }
    }
}

/// A media peer that never connects, so the fake Core starts nothing on the network.
private final class DrivingSilentPeer: MediaPeerConnection, @unchecked Sendable {
    let localDescription = AsyncStream<String> { _ in }
    let localCandidates = AsyncStream<(candidate: String, mid: String)> { _ in }
    let audioPackets = AsyncStream<RtpPacket> { _ in }
    let displayDatagrams = AsyncStream<Data> { _ in }
    let state = AsyncStream<MediaPeer.State> { _ in }

    func setRemoteDescription(_ sdp: String) throws {}
    func addRemoteCandidate(_ candidate: String, mid: String) throws {}
    func setExpectedAudioSsrc(_ ssrc: UInt32?) {}
    func close() {}
}
