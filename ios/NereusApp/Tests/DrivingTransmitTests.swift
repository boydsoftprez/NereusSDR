// NereusSDR for iOS: the Driving page's PTT: it keys the slice in view or nothing
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMedia
import NereusMirror
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// R-IOS-02, R-IOS-66: the real app on a fake Core that lets this phone
/// transmit, with slices A and B. Every case counts the keys the fake
/// received; one where nothing may key first moves the test's clock past a
/// move's limit and waits for everything the app had queued.
@Suite("Driving PTT", .serialized, .timeLimit(.minutes(3)))
@MainActor
struct DrivingTransmitTests {
    static let phoneId = SeveralDevicesScreenTests.phoneId
    static let macBookId = SeveralDevicesScreenTests.macBookId
    static let missed = "Transmit did not move to slice B. Tap PTT to try again."

    // MARK: Keying

    @Test("holding on A with A in view: the first key names A, and from the second on one tap keys and names nothing")
    func keysAtOnce() async throws {
        let rig = try await Rig()
        // The badge is on A, but this app run has not heard the Core take it.
        rig.driving.tap()
        await rig.settled()
        try #require(rig.order == [BandSlicesModel.setTxSliceVerb] && rig.namedSlices == [0])
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await rig.keyed())
        await rig.unkey()
        rig.driving.tap()
        #expect(await rig.keyed())
        await rig.settled()
        #expect(rig.order == [BandSlicesModel.setTxSliceVerb, "tx.key", "tx.key"])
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
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        await rig.onAir(true)
        try await rig.answer(BandSlicesModel.setTxSliceVerb, moves: false)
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
        try await rig.nameInView()
        rig.driving.tap()
        #expect(await rig.keyed())
        await rig.look(at: 1)
        rig.driving.tap()
        #expect(await rig.sent("tx.unkey"))
        #expect(await Eventually.holds { !rig.fake.keyed })
        await rig.expectKeys(1)
        #expect(rig.namedSlices == [0])
        await rig.end()
    }

    /// The review's I1: the Core stopped the key and the PTT knows, but the
    /// screen has not heard. The main queue is held, so nothing can tell it.
    @Test("a tap to unkey a key the Core has just stopped never keys again")
    func unkeyTapNeverKeys() async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        rig.driving.tap()
        #expect(await rig.keyed())
        await rig.look(at: 1)
        var stopped = rig.transmit.report
        stopped.stopEpoch = rig.fake.stopKeyOnItsOwn()
        stopped.stopSerial += 1
        stopped.stopReason = "timeOut"
        let controller = rig.transmit.controller
        Self.holdingTheMainQueue { [stopped] in
            await controller.update(stopped)
            #expect(await controller.state == .idle)
        }
        try #require(rig.transmit.ptt.transmitting)
        rig.driving.tap()
        await rig.expectKeys(1)
        try #require(!rig.fake.keyed)
        #expect(rig.namedSlices == [0])
        #expect(await Eventually.holds { rig.transmit.ptt.state == .idle })
        await rig.end()
    }

    /// Runs `work` to its end while the main queue does nothing else.
    private static func holdingTheMainQueue(_ work: @escaping @Sendable () async -> Void) {
        let done = DispatchSemaphore(value: 0)
        Task.detached {
            await work()
            done.signal()
        }
        done.wait()
    }

    @Test("a tap while this phone is on the air by VOX unkeys, moves nothing, keys nothing and leaves VOX on",
          arguments: [0, 1])
    func unkeysVox(inView: Int) async throws {
        let rig = try await Rig(inView: inView)
        await rig.onAir(true)
        #expect(rig.transmit.ptt.state == .idle)
        rig.driving.tap()
        #expect(rig.driving.moving == nil)
        await rig.settled()
        try #require(rig.order.isEmpty)
        #expect(rig.unkeys == 1)
        await rig.expectKeys(0)
        #expect(!rig.fake.messages.contains {
            if case .propertyWrite(let write) = $0 {
                return write.key == TransmitModel.transmitKey
            }
            return false
        })
        #expect(await Eventually.holds { rig.transmit.ptt.state == .idle })
        await rig.onAir(false)
        try await rig.tapAndKey()
        await rig.expectKeys(1)
        await rig.end()
    }

    @Test("Stop while on the air by VOX: a key still waiting for the microphone never follows, and Stop never keys")
    func stopNeverKeys() async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        // Off the air there is nothing to stop.
        rig.page.stopTransmitting()
        await rig.expectKeys(0)
        #expect(rig.unkeys == 0)

        let gate = rig.holdMicrophone()
        rig.driving.tap()
        #expect(await Eventually.holds { gate.waiting > 0 })
        await rig.onAir(true)
        rig.page.stopTransmitting()
        gate.open()
        await rig.expectKeys(0)
        #expect(rig.unkeys == 1)
        // The key ended by itself just before Stop.
        await rig.onAir(false)
        #expect(await Eventually.holds { rig.transmit.ptt.state == .idle })
        rig.page.stopTransmitting()
        await rig.expectKeys(0)
        #expect(rig.unkeys == 1)

        // A key of the PTT's own ends as on every other tab.
        try await rig.tapAndKey()
        rig.page.stopTransmitting()
        #expect(await Eventually.holds { !rig.fake.keyed && rig.transmit.ptt.state == .idle })
        await rig.expectKeys(1)
        await rig.end()
    }

    @Test("Stop while a voice message is on the air stops the message, unkeys once and keys nothing")
    func stopEndsTheMessage() async throws {
        let rig = try await Rig()
        await rig.onAir(true)
        var stops = 0
        rig.transmit.voiceMessageStop = { stops += 1; return true }
        rig.page.stopTransmitting()
        await rig.expectKeys(0)
        #expect(stops == 1 && rig.unkeys == 1)
        await rig.end()
    }

    @Test("a tap while a voice message sends stops the message and keys nothing; on the air it also unkeys, once",
          arguments: [false, true])
    func stopsTheMessage(onAir: Bool) async throws {
        let rig = try await Rig(inView: 1)
        if onAir {
            await rig.onAir(true)
        }
        var stops = 0
        rig.transmit.voiceMessageStop = { stops += 1; return true }
        rig.driving.tap()
        #expect(stops == 1 && rig.driving.moving == nil)
        await rig.expectKeys(0)
        #expect(rig.order.isEmpty && rig.unkeys == (onAir ? 1 : 0))
        await rig.end()
    }

    /// What takes this phone off the air on the page.
    enum Press: CaseIterable, Sendable {
        case stop, tap
    }

    enum MessageAnswer: CaseIterable, Sendable {
        case accepted, refused, never
    }

    /// The Core waits between two sends of this phone's repeating message,
    /// and VOX keys the radio in that wait.
    @Test("VOX on the air while a message waits to repeat: one Stop or tap stops it and unkeys, whatever the Core answers",
          arguments: Press.allCases, MessageAnswer.allCases)
    func voxWhileAMessageWaits(_ press: Press, answer: MessageAnswer) async throws {
        let rig = try await Rig()
        try await rig.messageWaits()
        await rig.onAir(true)
        try #require(rig.transmit.ptt.state == .idle && rig.transmit.onAirHere)
        if answer == .refused {
            rig.fake.refuseNext(Rig.stopMessageVerb, reason: "The message did not stop.")
        }
        rig.press(press)
        #expect(await rig.sent(Rig.stopMessageVerb))
        if answer == .accepted {
            try await rig.answer(Rig.stopMessageVerb)
        }
        await rig.expectKeys(0)
        #expect(rig.count(Rig.stopMessageVerb) == 1 && rig.unkeys == 1)
        #expect(rig.order.isEmpty && !rig.voxWritten)
        await rig.end()
    }

    @Test("off the air, a Stop or a tap while a message waits to repeat stops the message and sends no key and no release",
          arguments: Press.allCases)
    func messageWaitsOffTheAir(_ press: Press) async throws {
        let rig = try await Rig()
        try await rig.messageWaits()
        rig.press(press)
        #expect(await rig.sent(Rig.stopMessageVerb))
        await rig.expectKeys(0)
        #expect(rig.count(Rig.stopMessageVerb) == 1 && rig.unkeys == 0 && rig.order.isEmpty)
        await rig.end()
    }

    @Test("a key of this phone's own while a message waits to repeat: one Stop or tap stops the message and unkeys",
          arguments: Press.allCases)
    func ownKeyWhileAMessageWaits(_ press: Press) async throws {
        let rig = try await Rig()
        try await rig.tapAndKey()
        try await rig.messageWaits()
        rig.press(press)
        #expect(await rig.sent(Rig.stopMessageVerb))
        #expect(await Eventually.holds { !rig.fake.keyed && rig.transmit.ptt.state == .idle })
        await rig.expectKeys(1)
        #expect(rig.count(Rig.stopMessageVerb) == 1 && rig.unkeys == 1)
        await rig.end()
    }

    @Test("another device, or the radio's own PTT, on the air: PTT is not red, and there is no Stop", arguments: [false, true])
    func othersOnTheAir(radioPtt: Bool) async throws {
        let rig = try await Rig()
        let screen = try #require(DrivingScreen.all.first { $0.description == "402-upright" })
        let window = try await DrivingWindow(rig, screen: screen)
        var state = TransmitScreenTests.holder(radioPtt ? "radio-ptt" : Self.macBookId, short: radioPtt ? "Radio" : "MacBook",
                                               keyed: true)
        if radioPtt {
            state.removeAll { $0.name == "holderSource" }
            state.append(.init(ordinal: 22, name: "holderSource", value: .utf8(TransmitStateReport.radioPttSource)))
        }
        await rig.fake.deliver(TransmitScreenTests.txStateDelta(state))
        #expect(await Eventually.holds { rig.transmit.report.keyed && rig.transmit.onAirElsewhere != nil })
        await rig.settled()
        await window.drawn()
        #expect(!rig.transmit.onAirHere && !rig.transmit.transmittingHere)
        let ptt = try #require(window.element("drivingPtt"))
        #expect(!ptt.accessibilityTraits.contains(.selected))
        // It names who transmits, in place of this phone's clock.
        #expect(ptt.accessibilityValue == (radioPtt ? "TX, Radio" : "TX, MacBook"))
        #expect(window.element("txPill") == nil && window.element("drivingLock") != nil)
        await window.close()
        await rig.end()
    }

    @Test("a tap or Stop while this phone's CW is on the air stops the CW and unkeys, once each, and keys nothing",
          arguments: Press.allCases)
    func stopsCw(_ press: Press) async throws {
        let rig = try await Rig()
        await rig.setCapabilities(["remoteCwVersion": .i64(2)])
        #expect(await Eventually.holds { rig.model.mirror.capabilityVersion("remoteCwVersion") == 2 })
        let lease = rig.transmit.remoteCwLease
        let request = lease.begin()
        await rig.fake.deliver(TransmitScreenTests.txStateDelta([
            .init(ordinal: 0, name: "keyed", value: .bool(true)),
            .init(ordinal: 54, name: "remoteCwDeviceId", value: .utf8(TransmitScreenTests.thisFingerprintHex)),
            .init(ordinal: 55, name: "remoteCwEpoch", value: .i64(72)),
            .init(ordinal: 56, name: "remoteCwActive", value: .bool(true)),
        ]))
        #expect(await Eventually.holds { rig.transmit.report.keyed && lease.epoch == 72 })
        lease.complete(request, acceptedEpoch: 72, active: true)
        try #require(rig.transmit.onAirHere && !rig.transmit.ptt.transmitting)
        rig.press(press)
        #expect(await rig.sent("cw.stop"))
        #expect(await rig.sent("tx.unkey"))
        await rig.expectKeys(0)
        #expect(rig.count("cw.stop") == 1 && rig.unkeys == 1)
        #expect(rig.order.isEmpty && lease.epoch == nil)
        await rig.end()
    }

    /// The Core still sends the text, with the radio off the air for the
    /// moment: a tap that keyed here would talk over it.
    @Test("typed CW between two characters: PTT stays red with Stop beside it, and one Stop or tap ends the CW and keys nothing",
          arguments: Press.allCases)
    func stopsCwBetweenCharacters(_ press: Press) async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        await rig.setCapabilities(["remoteCwVersion": .i64(2)])
        #expect(await Eventually.holds { rig.model.mirror.capabilityVersion("remoteCwVersion") == 2 })
        let screen = try #require(DrivingScreen.all.first { $0.description == "402-upright" })
        let window = try await DrivingWindow(rig, screen: screen)
        await rig.typedCw(active: true, keyed: true)
        #expect(await Eventually.holds { rig.transmit.transmittingHere })
        await rig.typedCw(active: true, keyed: false)
        #expect(await Eventually.holds { !rig.transmit.transmittingHere })
        await window.drawn()
        #expect(rig.transmit.sendingHere && window.element("txPill") != nil)
        let ptt = try #require(window.element("drivingPtt"))
        #expect(ptt.accessibilityTraits.contains(.selected) && ptt.accessibilityValue?.hasPrefix("TX, ") == true)
        rig.press(press)
        #expect(await rig.sent("cw.stop"))
        await rig.expectKeys(0)
        #expect(rig.count("cw.stop") == 1 && rig.unkeys == 0)
        await rig.typedCw(active: false, keyed: false)
        #expect(await Eventually.holds { !rig.transmit.sendingHere })
        await window.drawn()
        #expect(window.element("txPill") == nil)
        #expect(window.element("drivingPtt")?.accessibilityTraits.contains(.selected) == false)
        await window.close()
        await rig.end()
    }

    @Test("a CW memory waiting to repeat: a tap ends the CW and does not key, and once the Core has ended it a tap keys")
    func tapInTheCwRepeatWait() async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        await rig.setCapabilities(["remoteCwVersion": .i64(2)])
        #expect(await Eventually.holds { rig.model.mirror.capabilityVersion("remoteCwVersion") == 2 })
        await rig.typedCw(active: true, keyed: true)
        #expect(await Eventually.holds { rig.transmit.onAirHere })
        await rig.typedCw(active: true, keyed: false)
        #expect(await Eventually.holds { !rig.transmit.onAirHere })
        #expect(rig.transmit.sendingHere)
        rig.driving.tap()
        #expect(await rig.sent("cw.stop"))
        await rig.expectKeys(0)
        #expect(rig.count("cw.stop") == 1 && rig.unkeys == 0)
        await rig.typedCw(active: false, keyed: false)
        #expect(await Eventually.holds { !rig.transmit.sendingHere })
        rig.driving.tap()
        #expect(await rig.keyed())
        await rig.expectKeys(1)
        #expect(rig.count("cw.stop") == 1)
        await rig.end()
    }

    @Test("another device's typed CW is not this phone's: no Stop, and nothing of it is ended")
    func anotherDevicesCw() async throws {
        let rig = try await Rig()
        await rig.setCapabilities(["remoteCwVersion": .i64(2)])
        #expect(await Eventually.holds { rig.model.mirror.capabilityVersion("remoteCwVersion") == 2 })
        await rig.typedCw(active: true, keyed: false, from: TransmitScreenTests.desktopFingerprintHex)
        #expect(await Eventually.holds { rig.transmit.report.remoteCw?.active == true })
        #expect(rig.transmit.report.remoteCw?.deviceId == TransmitScreenTests.desktopId)
        #expect(!rig.transmit.sendingHere && !rig.transmit.stoppable)
        rig.transmit.stopAll()
        await rig.expectKeys(0)
        #expect(rig.count("cw.stop") == 0)
        await rig.end()
    }

    @Test("a key of this phone's own while its typed CW goes out: one Stop or tap ends both", arguments: Press.allCases)
    func ownKeyWithTypedCw(_ press: Press) async throws {
        let rig = try await Rig()
        await rig.setCapabilities(["remoteCwVersion": .i64(2)])
        #expect(await Eventually.holds { rig.model.mirror.capabilityVersion("remoteCwVersion") == 2 })
        try await rig.tapAndKey()
        await rig.typedCw(active: true, keyed: true)
        #expect(await Eventually.holds { rig.transmit.report.remoteCw?.active == true })
        rig.press(press)
        #expect(await rig.sent("cw.stop"))
        #expect(await Eventually.holds { !rig.fake.keyed && rig.transmit.ptt.state == .idle })
        await rig.expectKeys(1)
        #expect(rig.count("cw.stop") == 1 && rig.unkeys == 1)
        await rig.end()
    }

    // MARK: The microphone

    enum Wait: CaseIterable, Sendable {
        case limit, pageLeft, appLeft, otherSlice, lostLink, tapAgain
    }

    /// The review's C1: `tx.key` waits for the microphone after the Core's
    /// answer, or after the tap itself when transmit is settled.
    @Test("a change, or the limit, while a key waits for the microphone: no key, and the next tap keys",
          arguments: Wait.allCases, [false, true])
    func microphoneWait(_ change: Wait, settled: Bool) async throws {
        let rig = try await Rig(inView: 1)
        if settled {
            try await rig.nameInView()
        }
        let microphone = rig.holdMicrophone()
        rig.driving.tap()
        if !settled {
            #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
            if change == .limit {
                rig.clock.advance(by: .milliseconds(1900))
            }
            try await rig.answer(BandSlicesModel.setTxSliceVerb)
        }
        #expect(await Eventually.holds { microphone.waiting > 0 && rig.transmit.ptt.state == .keying })
        switch change {
        case .limit:
            rig.clock.advance(by: settled ? DrivingTransmit.limit : .milliseconds(100))
        case .pageLeft:
            rig.driving.pageChanged(onScreen: false)
        case .appLeft:
            rig.driving.sceneChanged(active: false)
        case .otherSlice:
            await rig.look(at: 0)
        case .lostLink:
            await rig.reconnect()
        case .tapAgain:
            rig.driving.tap()
        }
        // The microphone starts now: a late key would go here.
        await MainQueue.drained()
        microphone.open()
        await rig.settled()
        await rig.settled()
        try #require(rig.keys == 0)
        #expect(await Eventually.holds { rig.transmit.ptt.state == .idle })
        #expect(rig.driving.moving == nil)
        #expect(rig.driving.note == (change == .limit ? PttController.microphoneDidNotStartText : nil))
        rig.driving.pageChanged(onScreen: true)
        rig.driving.sceneChanged(active: true)
        await rig.look(at: 1)
        try await rig.tapAndKey()
        await rig.expectKeys(1)
        await rig.end()
    }

    @Test("a microphone that starts within the limit keys, once")
    func microphoneInTime() async throws {
        let rig = try await Rig(inView: 1)
        let microphone = rig.holdMicrophone()
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await Eventually.holds { microphone.waiting > 0 })
        rig.clock.advance(by: .milliseconds(1900))
        #expect(rig.keys == 0)
        microphone.open()
        #expect(await rig.keyed())
        await rig.expectKeys(1)
        #expect(rig.driving.note == nil)
        await rig.end()
    }

    /// Nothing changes but the time, and the wait for the limit does not
    /// hear it: only the PTT's own last look can see that it is late.
    @Test("a key found late by the last look alone does not go")
    func lastLookSeesTheTime() async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        let microphone = rig.holdMicrophone()
        rig.driving.tap()
        #expect(await Eventually.holds { microphone.waiting > 0 && rig.transmit.ptt.state == .keying })
        await MainQueue.drained()
        rig.clock.passUnheard(DrivingTransmit.limit)
        microphone.open()
        await rig.settled()
        await rig.settled()
        try #require(rig.keys == 0)
        #expect(await Eventually.holds { rig.transmit.ptt.state == .idle })
        #expect(rig.driving.note == PttController.microphoneDidNotStartText)
        await rig.expectKeys(0)
        await rig.end()
    }

    // MARK: The page's lock

    @Test("the lock turned on while transmit moves does not cancel it: one key, after the Core's answer")
    func lockDuringAMove() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(!rig.page.enabled(.slice) && rig.page.enabled(.band))
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        rig.page.lock()
        await rig.settled()
        #expect(rig.page.locked && rig.driving.moving?.sliceId == 1 && rig.keys == 0)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await rig.keyed())
        await rig.expectKeys(1)
        // Locked, the next tap still unkeys.
        await rig.unkey()
        await rig.expectKeys(1)
        #expect(rig.page.locked)
        await rig.end()
    }

    @Test("the page leaving the screen cancels a move of transmit, and its later answer keys nothing")
    func pageGoneDuringAMove() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        rig.page.disappeared()
        #expect(rig.driving.moving == nil)
        #expect(rig.page.enabled(.slice))
        rig.page.appeared()
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        await rig.expectKeys(0)
        await rig.end()
    }

    /// The band, slice and step pages cover PTT, so a key may not come under
    /// them. While transmit moves the slice page does not open at all.
    @Test("opening the band or step page during a move ends it, and the Core's later answer keys nothing",
          arguments: [DrivingModel.Page.band, .steps])
    func coveringPageEndsAMove(_ next: DrivingModel.Page) async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        rig.page.open(.slices)
        #expect(rig.page.page == .road && rig.driving.moving != nil)
        rig.page.open(next)
        #expect(rig.page.page == next && rig.driving.moving == nil)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        await rig.expectKeys(0)
        await rig.end()
    }

    @Test("a key that waits for the microphone: the step page ends it, Band and slices do not open, Settings lets it go",
          arguments: [DrivingModel.Page.band, .slices, .steps, .settings])
    func coveringPageEndsAKey(_ next: DrivingModel.Page) async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        let microphone = rig.holdMicrophone()
        rig.driving.tap()
        #expect(await Eventually.holds { microphone.waiting > 0 && rig.transmit.ptt.state == .keying })
        // The phone counts as transmitting from the tap, so the pages that
        // need it off the air do not open; those that do must end the key.
        rig.page.open(next)
        let opened = rig.page.page == next
        #expect(opened == (next == .steps || next == .settings))
        await MainQueue.drained()
        microphone.open()
        await rig.settled()
        #expect(rig.keys == (next == .steps ? 0 : 1))
        if next == .steps {
            await rig.expectKeys(0)
            #expect(await Eventually.holds { rig.transmit.ptt.state == .idle })
        }
        await rig.end()
    }

    // MARK: Where transmit is

    enum Moved: CaseIterable, Sendable {
        case awayAndBack, coreSaysElsewhere, otherHolder, newSession
    }

    /// The review's I2: a lit badge alone is not the Core's word.
    @Test("once transmit may have moved, the slice is named again before a key", arguments: Moved.allCases)
    func namesAgain(_ moved: Moved) async throws {
        let rig = try await Rig()
        try await rig.nameInView()
        switch moved {
        case .awayAndBack:
            await rig.bind(1)
            #expect(await Eventually.holds { rig.station.controlled.last?.slice.txSlice == true })
            await rig.bind(0)
            #expect(await Eventually.holds { rig.station.inView?.slice.txSlice == true })
        case .coreSaysElsewhere:
            await rig.fake.deliver(TransmitScreenTests.txStateDelta([.init(ordinal: 3, name: "txSliceId", value: .i64(1))]))
        case .otherHolder:
            await rig.hold(by: Self.macBookId, epoch: 5)
            await rig.hold(by: Self.phoneId, epoch: 6)
        case .newSession:
            await rig.reconnect()
        }
        await rig.settled()
        rig.driving.tap()
        await rig.settled()
        try #require(rig.keys == 0)
        #expect(rig.namedSlices == [0, 0])
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await rig.keyed())
        await rig.expectKeys(1)
        await rig.end()
    }

    @Test("an accepted slice keys only once the Core says transmit is on it")
    func waitsForTheCoresOwnWord() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        try await rig.answer(BandSlicesModel.setTxSliceVerb, moves: false)
        await rig.settled()
        try #require(rig.keys == 0)
        #expect(rig.driving.moving != nil)
        await rig.bind(1)
        #expect(await rig.keyed())
        await rig.expectKeys(1)
        await rig.end()
    }

    @Test("a slice change the page has not drawn yet stops the key it would have been under")
    func lastLookCatchesUp() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        await rig.onAir(true)
        try await rig.answer(BandSlicesModel.setTxSliceVerb, moves: false)
        await rig.settled()
        #expect(rig.driving.moving != nil && rig.keys == 0)
        // In one turn: A comes into view, the radio is free on B, and the page looks.
        let mirror = rig.model.mirror
        for id in [0, 1] {
            mirror.apply(.delta(LinkMessage.Delta(key: "slice:\(id)", properties: [
                .init(ordinal: 11, name: "active", value: .bool(id == 0)),
            ])))
        }
        mirror.apply(TransmitScreenTests.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(false)),
                                                       .init(ordinal: 3, name: "txSliceId", value: .i64(1))]))
        rig.driving.pageChanged(onScreen: true)
        await rig.expectKeys(0)
        #expect(rig.driving.moving == nil)
        await rig.end()
    }

    /// The review's I4, with the command's own five seconds.
    @Test("an answer that never came does not stop the next tap from keying")
    func unansweredChoice() async throws {
        let rig = try await Rig(inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        await rig.bind(1)
        rig.clock.advance(by: DrivingTransmit.limit)
        #expect(await Eventually.holds { rig.driving.note == Self.missed })
        #expect(await Eventually.holds {
            rig.model.mirror.isUnconfirmed("slice:0", property: "txSlice")
                && rig.model.mirror.isUnconfirmed("slice:1", property: "txSlice")
        })
        rig.driving.tap()
        #expect(await Eventually.holds { rig.namedSlices == [1, 1] })
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        await rig.settled()
        await rig.settled()
        try #require(rig.keys == 1)
        await rig.expectKeys(1)
        await rig.end()
    }

    @Test("a slice named from one pan is no longer marked as taken on another")
    func choiceClearsTheMarkEverywhere() async throws {
        let rig = try await Rig(inView: 1, pans: 2)
        rig.model.main.slices.tookControl(1, revision: 0)
        rig.station.slices.sendTransmitSlice(1)
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        #expect(rig.model.main.slices.takenHere == [1])
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        await rig.settled()
        #expect(rig.model.main.slices.takenHere.isEmpty)
        await rig.end()
    }

    // MARK: The control connection stalls

    /// Every word the three PTTs read, with how many connections had been
    /// made by then.
    @MainActor
    private final class Words {
        struct Read: Equatable {
            let state: PttController.State
            let subs: [String]
            let connections: Int

            var ready: Bool { subs.contains { $0.hasPrefix("Tap") || $0 == "Hold" } }
        }

        private(set) var reads: [Read] = []
        private var watch: AnyCancellable?

        init(_ rig: Rig) {
            watch = rig.transmit.$ptt.dropFirst().sink { [weak self, weak rig] ptt in
                guard let self, let rig else { return }
                let driving = DrivingPtt.words(ptt, clock: "0:00", moving: nil, letter: "A", linkUp: true)
                self.reads.append(Read(state: ptt.state, subs: [PttButton.words(ptt, clock: "0:00").sub,
                                                                PttButton.holdWords(ptt, clock: "0:00").sub, driving.sub],
                                       connections: rig.fake.connectionCount))
            }
        }
    }

    /// The stall of 48 s on a phone's cellular connection, whole: the app
    /// notices the silence and signs in again well before the held answers come.
    /// No transmit status comes here, as from an older Core, so nothing holds
    /// the silent connection for the over.
    @Test("a press whose every answer is held 48 s: one key goes, PTT never reads Tap or Hold while unsure, and ends ready")
    func answersHeld() async throws {
        let rig = try await Rig()
        await rig.settled()
        let words = Words(rig)
        rig.network.stall(noticed: true)
        rig.transmit.holdPtt()
        #expect(await Eventually.holds { rig.keys == 1 })
        try await rig.backAfterSilence()
        rig.transmit.releaseHeldPtt()
        #expect(await Eventually.holds { rig.transmit.ptt.state == .idle })
        // The answers held since the press come last of all.
        await rig.network.deliverHeld()
        await rig.expectKeys(1)
        #expect(rig.transmit.ptt.state == .idle && !rig.fake.keyed && !rig.transmit.holding)
        #expect(PttButton.words(rig.transmit.ptt, clock: "").sub == "Tap")
        #expect(PttButton.holdWords(rig.transmit.ptt, clock: "").sub == "Hold")
        let unsure = words.reads.prefix { $0.connections == 1 }
        #expect(!unsure.isEmpty && unsure.allSatisfy { !$0.ready }, "\(words.reads)")
        // Ready once and for all: never a moment before the Core's word.
        let ready = words.reads.drop { !$0.ready }
        #expect(!ready.isEmpty && ready.allSatisfy(\.ready), "\(words.reads)")
        await rig.end()
    }

    @Test("Transmit on slice A takes transmit first, through the take's own question where another device holds it, and never keys")
    func choosesTheSliceFromTheCard() async throws {
        let rig = try await Rig(holder: "")
        await rig.refusedForItsSlice()
        let take = rig.model.main.take
        #expect(take.keySlice?.letter == "A")
        let before = rig.order

        // Nobody holds transmit: the take goes at once, the slice after its answer.
        var chosen = 0
        take.chooseKeySlice(0) { chosen += 1 }
        #expect(take.keySliceChoice == .choosing && take.asked == nil)
        #expect(await rig.sent(TransmitTakeModel.takeVerb))
        await rig.settled()
        #expect(rig.order == before + [TransmitTakeModel.takeVerb])
        try await rig.answer(TransmitTakeModel.takeVerb)
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await Eventually.holds { chosen == 1 && take.keySliceChoice == .idle })
        #expect(rig.namedSlices == [0])

        // The MacBook holds it: the question first; Cancel sends nothing.
        await rig.hold(by: Self.macBookId, epoch: 2)
        let asked = rig.order
        take.chooseKeySlice(0) { chosen += 1 }
        #expect(take.asked != nil)
        take.cancel()
        #expect(take.keySliceChoice == .idle && take.choosesKeySlice)
        await rig.settled()
        #expect(rig.order == asked)
        // Confirmed, the take goes; refused, nothing is chosen.
        take.chooseKeySlice(0) { chosen += 1 }
        let refusing = Task { await take.confirm() }
        #expect(await Eventually.holds { rig.count(TransmitTakeModel.takeVerb) == 2 })
        try await rig.answer(TransmitTakeModel.takeVerb, refused: "The MacBook is transmitting.")
        await refusing.value
        #expect(take.answering == .refused("The MacBook is transmitting."))
        take.close()
        #expect(take.keySliceChoice == .idle)
        // Confirmed and taken, the slice is chosen.
        take.chooseKeySlice(0) { chosen += 1 }
        let confirming = Task { await take.confirm() }
        #expect(await Eventually.holds { rig.count(TransmitTakeModel.takeVerb) == 3 })
        try await rig.answer(TransmitTakeModel.takeVerb)
        await confirming.value
        #expect(await Eventually.holds { rig.namedSlices == [0, 0] })
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await Eventually.holds { chosen == 2 })
        // Only the operator's press before all this keyed.
        await rig.expectKeys(1)
        #expect(!rig.fake.keyed)
        await rig.end()
    }

    @Test("the card names the slice in view, not the lit one, and the next press keys on it", arguments: [true, false])
    func cardNamesTheSliceInView(holding: Bool) async throws {
        let rig = try await Rig(holder: holding ? Self.phoneId : "", inView: 1)
        await rig.refusedForItsSlice()
        let take = rig.model.main.take
        let named = try #require(take.keySlice)
        #expect(named.id == 1 && named.letter == "B")
        #expect(take.keySlice(inView: rig.station.inView)?.id == 1)
        // With no slice in view, the lit transmit slice.
        #expect(take.keySlice(inView: nil)?.id == 0)
        var chosen = 0
        take.chooseKeySlice(named.id) { chosen += 1 }
        if !holding {
            #expect(await rig.sent(TransmitTakeModel.takeVerb))
            try await rig.answer(TransmitTakeModel.takeVerb)
            await rig.hold(by: Self.phoneId)
        }
        #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
        #expect(rig.namedSlices == [1])
        // The button itself keys nothing: the one key is the refused press.
        await rig.expectKeys(1)
        try await rig.answer(BandSlicesModel.setTxSliceVerb)
        #expect(await Eventually.holds { chosen == 1 })
        rig.transmit.dismissNotice()
        #expect(await Eventually.holds { rig.transmit.ptt.state == .idle })
        await rig.expectKeys(1)
        // The next press lands there, with nothing more to choose.
        rig.driving.tap()
        #expect(await rig.keyed())
        await rig.expectKeys(2)
        #expect(rig.namedSlices == [1])
        await rig.end()
    }

    @Test("two pans: the card follows the pan he turned to at once, while the Core still marks the other slice active")
    func cardFollowsThePhonesOwnView() async throws {
        let rig = try await Rig(holder: "", inView: 1, onAir: 1, pans: 2)
        let take = rig.model.main.take
        #expect(take.keySlice?.id == 1)
        // B is the only slice on its pan, so it is in view before the Core's
        // mark for it arrives.
        #expect(await Eventually.holds { rig.model.mirror.object("slice:1")?["active"] == .bool(true) })
        rig.station.show(0)
        #expect(await Eventually.holds { rig.station.inView?.id == 0 })
        #expect(rig.model.mirror.object("slice:1")?["active"] == .bool(true))
        #expect(take.keySlice?.id == 0 && take.keySlice?.letter == "A")
        await rig.expectKeys(0)
        await rig.end()
    }

    @Test("a stop with no answer: PTT reads Checking everywhere, and a tap on the page sends the stop, never a key")
    func tapWhileChecking() async throws {
        let rig = try await Rig()
        await rig.checking()
        let ptt = rig.transmit.ptt
        let checking = PttButton.Words(label: "PTT", sub: "Checking")
        #expect(PttButton.words(ptt, clock: "") == checking && PttButton.holdWords(ptt, clock: "") == checking)
        #expect(PttButton.look(ptt) == .waiting && PttButton.pressStops(ptt) && !PttButton.holdKeyed(ptt))
        // Nothing older on the page's PTT stands before it.
        let moving = DrivingTransmit.Moving(sliceId: 1, letter: "B")
        #expect(DrivingPtt.words(ptt, clock: "", moving: moving, letter: "A", linkUp: false, onAir: true) == checking)
        #expect(TxNoticeCard.content(ptt: ptt, heldNote: nil) == .checking(PttController.checkingOffText))
        await rig.expectOwnStop { DrivingPtt.tap(rig.driving, rig.transmit) }
        #expect(rig.driving.moving == nil)
        #expect(rig.keys == 1)

        // A quick tap on the hold PTT, and VoiceOver's, send it too.
        await rig.expectOwnStop {
            PttButton.accessibilityActivate(rig.transmit, keyed: PttButton.pressStops(rig.transmit.ptt))
        }
        #expect(rig.keys == 1 && !rig.transmit.holding)
        await rig.end()
    }

    @Test("the Core says the key is still on: PTT looks keyed with its clock, and a tap sends the stop")
    func tapWhileStillOnAir() async throws {
        let rig = try await Rig()
        await rig.checking()
        await rig.status(1, keyEpoch: 1)
        #expect(await Eventually.holds { rig.transmit.ptt.state == .stillOnAir })
        let ptt = rig.transmit.ptt
        let keyed = PttButton.Words(label: "TX", sub: "0:09")
        #expect(PttButton.words(ptt, clock: "0:09") == keyed && PttButton.holdWords(ptt, clock: "0:09") == keyed)
        #expect(DrivingPtt.words(ptt, clock: "0:09", moving: nil, letter: "A", linkUp: true) == keyed)
        #expect(PttButton.look(ptt) == .keyed && PttButton.pressStops(ptt))
        await rig.expectOwnStop { DrivingPtt.tap(rig.driving, rig.transmit) }
        #expect(rig.keys == 1)
        await rig.end()
    }

    @Test("Checking is whole on every round PTT")
    func checkingFits() {
        let font = UIFont.monospacedDigitSystemFont(ofSize: PttButton.subPoints, weight: .semibold)
        for sub in [PttButton.checkingText, PttButton.noLinkText] {
            let width = (sub as NSString).size(withAttributes: [.font: font]).width
            for diameter in [44, EntrySheet.pttDiameter, PttButton.holdDiameter, PttButton.diameter] {
                let room = diameter - 2 * PttButton.subInset(diameter: diameter)
                #expect(width * PttButton.subLeastScale <= room, "\(sub) needs \(width) at \(diameter)")
            }
        }
    }

    enum StallPicture: String, CaseIterable, Sendable {
        case checking, stillOnAir, chooseSlice, sliceRefused
    }

    /// Each new state on the Panadapter, upright and sideways, on the usual
    /// and the smallest iPhone, with large text on each, and on the Driving
    /// page. The card with the button is whole on every one.
    @Test("pictures of each state", arguments: StallPicture.allCases)
    func pictures(_ picture: StallPicture) async throws {
        let rig = try await Rig()
        switch picture {
        case .checking:
            await rig.checking()
        case .stillOnAir:
            await rig.checking()
            await rig.status(1, keyEpoch: 1)
            #expect(await Eventually.holds { rig.transmit.ptt.state == .stillOnAir })
        case .chooseSlice:
            await rig.refusedForItsSlice()
        case .sliceRefused:
            await rig.refusedForItsSlice()
            let take = rig.model.main.take
            take.chooseKeySlice(0) { Issue.record("a refused slice was chosen") }
            #expect(await rig.sent(BandSlicesModel.setTxSliceVerb))
            try await rig.answer(BandSlicesModel.setTxSliceVerb, refused: Self.sliceRefusal)
            #expect(await Eventually.holds { take.keySliceChoice == .refused(Self.sliceRefusal) })
        }
        let state = rig.transmit.ptt.state
        let screens = SeveralDevicesScreenTests()
        let small = CGSize(width: 375, height: 667)
        let card: NoticeCard? = switch picture {
        case .checking, .stillOnAir: nil
        case .chooseSlice: NoticeCard(words: SeveralDevicesScreenTests.firstKeyWords)
        case .sliceRefused: NoticeCard(words: Self.sliceRefusal)
        }
        var upright = card
        upright?.under = true
        for (suffix, type) in [("", DynamicTypeSize.large), ("-large-type", .accessibility1)] {
            try await screens.shoot("stall-\(picture)-main\(suffix)", model: rig.model, typeSize: type, card: upright)
            try await screens.shoot("stall-\(picture)-main-small\(suffix)", model: rig.model, typeSize: type, size: small, card: upright)
            try await screens.shoot("stall-\(picture)-main-sideways\(suffix)", model: rig.model, sideways: true, typeSize: type,
                                    card: card)
            // The smallest iPhone has no rounded edge to keep off.
            try await screens.shoot("stall-\(picture)-main-small-sideways\(suffix)", model: rig.model, sideways: true,
                                    typeSize: type, size: small, safeArea: .zero, card: card)
        }
        for screen in DrivingScreen.all where !screen.iPad {
            let window = try await DrivingWindow(rig, screen: screen)
            window.feed()
            await window.drawn()
            try window.write("stall-\(picture)-driving-\(screen)", folder: "stall")
            let ptt = try #require(window.element(DrivingPtt.identifier))
            #expect(window.safeFrame.insetBy(dx: -0.5, dy: -0.5).contains(ptt.accessibilityFrame))
            if let card {
                try window.expectWhole(card)
            }
            await window.close()
        }
        #expect(rig.transmit.ptt.state == state, "the pictures are of another state")
        if picture == .checking {
            try Self.writeRoundPtts(rig)
        }
        #expect(rig.keys == 1)
        await rig.end()
    }

    static let sliceRefusal = "Slice A is still changing bands. Try again."

    /// The round PTTs as each sheet draws them, side by side.
    private static func writeRoundPtts(_ rig: Rig) throws {
        let row = HStack(spacing: 24) {
            PttButton(transmit: rig.transmit, linkUp: true)
            PttButton(transmit: rig.transmit, linkUp: true, mode: .hold(diameter: EntrySheet.pttDiameter))
            PttButton(transmit: rig.transmit, linkUp: true, mode: .hold(diameter: PttButton.holdDiameter))
            PttButton(transmit: rig.transmit, linkUp: true, mode: .hold(diameter: 44))
        }
        .padding(24)
        .background(ChromeColours.page)
        let host = UIHostingController(rootView: row)
        let size = host.sizeThatFits(in: CGSize(width: 500, height: 200))
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        window.rootViewController = host
        window.isHidden = false
        window.layoutIfNeeded()
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let format = UIGraphicsImageRendererFormat()
        format.scale = 3
        let image = UIGraphicsImageRenderer(bounds: window.bounds, format: format).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        guard let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty else {
            return
        }
        let folder = URL(fileURLWithPath: directory).appendingPathComponent("stall")
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        try image.pngData()?.write(to: folder.appendingPathComponent("stall-checking-round-ptts.png"))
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

    @Test("transmit granted here but taken by a third device first: a later take names nothing by itself")
    func grantOvertaken() async throws {
        let rig = try await Rig(holder: Self.macBookId, inView: 1)
        rig.driving.tap()
        let confirming = Task { await rig.model.main.take.confirm() }
        #expect(await rig.sent(TransmitTakeModel.takeVerb))
        try await rig.answer(TransmitTakeModel.takeVerb)
        await confirming.value
        await rig.hold(by: "other-id", epoch: 7)
        await rig.settled()
        await rig.hold(by: Self.phoneId, epoch: 8)
        await rig.expectKeys(0)
        #expect(rig.namedSlices.isEmpty)
        await rig.end()
    }

    @Test("the Core's own question about a move's take ends the move; answered, it takes transmit and keys nothing")
    func coreAsksAboutTheTake() async throws {
        let rig = try await Rig(holder: "", inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(TransmitTakeModel.takeVerb))
        let takeId = try await rig.answer(TransmitTakeModel.takeVerb, refused: SeveralDevices.waitingReason, asks: true)
        await rig.fake.deliver(TransmitTakeTests.takeQuestion(id: 60, keyed: false, forCommandId: Int64(takeId)))
        #expect(await Eventually.holds { rig.model.main.take.questionUp && rig.driving.moving == nil })
        let proceeding = Task { await rig.model.main.take.proceedCore() }
        #expect(await rig.sent(SeveralDevices.proceedVerb))
        try await rig.answer(SeveralDevices.proceedVerb)
        await proceeding.value
        await rig.hold(by: Self.phoneId)
        await rig.expectKeys(0)
        #expect(rig.order == [TransmitTakeModel.takeVerb])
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

    @Test("a take answered after two seconds names nothing and keys nothing")
    func lateTake() async throws {
        let rig = try await Rig(holder: "", inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(TransmitTakeModel.takeVerb))
        rig.clock.advance(by: DrivingTransmit.limit)
        #expect(await Eventually.holds { rig.driving.note == Self.missed && rig.driving.moving == nil })
        try await rig.answer(TransmitTakeModel.takeVerb)
        await rig.hold(by: Self.phoneId)
        await rig.expectKeys(0)
        #expect(rig.order == [TransmitTakeModel.takeVerb])
        #expect(rig.driving.note == Self.missed)
        await rig.end()
    }

    enum Change: CaseIterable, Sendable {
        case tapAgain, otherSlice, pageLeft, appLeft, otherDevice
    }

    @Test("a change during a move ends it, and the Core's later answer keys nothing",
          arguments: Change.allCases, [false, true])
    func changeEndsTheMove(_ change: Change, taking: Bool) async throws {
        let verb = taking ? TransmitTakeModel.takeVerb : BandSlicesModel.setTxSliceVerb
        let rig = try await Rig(holder: taking ? "" : Self.phoneId, inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(verb))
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
        try await rig.answer(verb)
        if taking {
            await rig.hold(by: Self.phoneId, epoch: 9)
        }
        await rig.expectKeys(0)
        #expect(rig.order == [verb])
        await rig.end()
    }

    @Test("a lost link during a move ends it, and nothing keys once the link is back", arguments: [false, true])
    func lostLinkEndsTheMove(taking: Bool) async throws {
        let rig = try await Rig(holder: taking ? "" : Self.phoneId, inView: 1)
        rig.driving.tap()
        #expect(await rig.sent(taking ? TransmitTakeModel.takeVerb : BandSlicesModel.setTxSliceVerb))
        await rig.reconnect()
        #expect(rig.driving.moving == nil)
        // The link is up, so a key would reach the Core now.
        await rig.expectKeys(0)
        try await rig.tapAndKey()
        await rig.expectKeys(1)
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
    final class Rig {
        let model: AppModel
        let fake: FakeStation
        /// The page's own state, which tells the PTT that the page and the app are there.
        let page: DrivingModel
        let clock = HandClock()
        let microphone = FakeMicrophone()
        /// While down, no connection opens, so a lost link stays lost.
        let network = TestNetwork()
        private let suite: String
        private let pans: Int
        private let remoteTxVersion: Int64

        var transmit: TransmitModel { model.main.transmit }
        var station: DrivingStation { page.station }
        var driving: DrivingTransmit { page.transmit }

        init(holder: String = DrivingTransmitTests.phoneId, inView: Int = 0, onAir: Int = 0, pans: Int = 1,
             remoteTxVersion: Int64 = 2) async throws {
            suite = "DrivingTransmitTests-\(UUID().uuidString)"
            self.pans = pans
            self.remoteTxVersion = remoteTxVersion
            let defaults = try #require(UserDefaults(suiteName: suite))
            model = AppModel(phoneSettings: PhoneSettings(defaults: defaults), mediaPeerFactory: { DrivingSilentPeer() },
                             microphone: { [microphone] _ in microphone },
                             displaySettings: BandDisplaySettingsStore(defaults: defaults))
            fake = try FakeStation(additions: FakeStation.Additions.all.union(.remoteTx))
            model.main.panStack.allowsMorePans = pans > 1
            model.main.transmit.thisDeviceId = DrivingTransmitTests.phoneId
            page = DrivingModel(main: model.main, settings: model.phoneSettings,
                                haptics: DialHaptics(generator: DialTests.Recorder()), clock: clock)
            page.sceneChanged(active: true)
            page.appeared()
            await model.connect(to: fake.endpoint, trust: fake.trust, authenticator: fake.authenticator,
                                transportFactory: network.guarding(fake.transportFactory))
            #expect(await fake.waitUntilLive())
            try await fill(holder: holder, onAir: onAir)
            if pans > 1 {
                let main = model.main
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

        /// What the Core sends of its slices and its transmit state.
        private func fill(holder: String, onAir: Int) async throws {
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
            await setCapabilities([SeveralDevices.capability: .i64(1), "remoteTxVersion": .i64(remoteTxVersion),
                                   "txPermitted": .bool(holder.isEmpty || holder == DrivingTransmitTests.phoneId)])
            let main = model.main
            #expect(await Eventually.holds {
                main.transmit.offered && main.transmit.report.held == !holder.isEmpty
                    && main.transmit.keyedReadingsCurrent && main.band.catalog != nil
                    && main.take.available == (self.remoteTxVersion >= 2)
                    && main.slices.canSelectTransmitSlice && !main.slices.entries.isEmpty
            })
        }

        /// The link drops, the app signs in again by itself, and the Core
        /// sends its state: this phone still holds transmit, on the slice in view.
        func reconnect() async {
            let inView = station.inView?.id ?? 0
            await fake.dropLink()
            #expect(await Eventually.holds { self.driving.moving == nil && !self.transmit.keyedReadingsCurrent })
            #expect(await Eventually.holds { self.fake.connectionCount == 2 && self.fake.isLive })
            do {
                try await fill(holder: DrivingTransmitTests.phoneId, onAir: inView)
            } catch {
                Issue.record(error)
            }
            await look(at: inView)
            #expect(await Eventually.holds {
                self.station.controlled.count == 2 && self.transmit.ptt.state == .idle
                    && self.station.controlled.first { $0.slice.txSlice }?.id == inView
            })
        }

        /// The app gave up on a link that had gone silent and signed in
        /// again by itself: the Core sends its state, transmit still held
        /// here on slice A and nothing keyed.
        func backAfterSilence() async throws {
            #expect(await Eventually.holds { self.fake.connectionCount == 2 && self.fake.isLive })
            try await fill(holder: DrivingTransmitTests.phoneId, onAir: 0)
            await look(at: 0)
        }

        /// The Core's transmit status, as its media connection brings it.
        func status(_ serial: UInt64, keyEpoch: UInt32) async {
            var status = TransmitStatus()
            status.serial = serial
            status.keyed = keyEpoch != 0
            status.held = true
            status.heldHere = true
            status.holderEpoch = 1
            status.keyEpoch = keyEpoch
            await transmit.controller.update(TransmitStatusReport(connection: 1, status: status))
        }

        /// PTT on the air whose stop the phone cannot confirm: from here on
        /// nothing more comes from the Core, though what it is sent arrives.
        func checking() async {
            transmit.holdPtt()
            #expect(await keyed())
            network.stall()
            transmit.releaseHeldPtt()
            #expect(await Eventually.holds {
                self.transmit.ptt.state == .checkingOff(reason: PttController.checkingOffText)
            })
        }

        /// `press` itself sends a stop, apart from the app's own repeats.
        /// The app repeats only once no stop waits for its answer, so right
        /// after one of its repeats nothing but a press can send another
        /// until that one's five seconds are over.
        func expectOwnStop(_ press: () -> Void, sourceLocation: SourceLocation = #_sourceLocation) async {
            let before = unkeys
            #expect(await Eventually.holds { self.unkeys > before }, "the app's own repeat", sourceLocation: sourceLocation)
            let repeated = ContinuousClock.now
            let count = unkeys
            press()
            #expect(await Eventually.holds { self.unkeys > count }, sourceLocation: sourceLocation)
            #expect(ContinuousClock.now - repeated < .seconds(4), "too late to tell the press from a repeat",
                    sourceLocation: sourceLocation)
        }

        /// The Core refuses this phone's first key until its slice is chosen.
        func refusedForItsSlice() async {
            fake.refuseNext("tx.key", reason: SeveralDevicesScreenTests.firstKeyWords,
                            code: BandSlicesModel.chooseTransmitSliceCode)
            transmit.holdPtt()
            #expect(await Eventually.holds { BandSlicesModel.refusedForTransmitChoice(self.transmit.ptt) })
        }

        /// The link drops and does not come back.
        func loseLink() async {
            network.isDown = true
            await fake.dropLink()
            #expect(await Eventually.holds { self.linkLost })
        }

        var linkLost: Bool {
            if case .waitingToRetry = model.connection {
                return true
            }
            return false
        }

        static func short(_ holder: String) -> String {
            holder == DrivingTransmitTests.phoneId ? "iPhone" : holder.isEmpty ? "" : holder == DrivingTransmitTests.macBookId ? "MacBook" : "iPad"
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
        func hold(by id: String, epoch: Int64 = 1) async {
            var state = TransmitScreenTests.holder(id, short: Self.short(id), keyed: false)
            state.removeAll { $0.name == "holderEpoch" }
            state.append(.init(ordinal: 24, name: "holderEpoch", value: .i64(epoch)))
            await fake.deliver(TransmitScreenTests.txStateDelta(state))
            #expect(await Eventually.holds {
                self.transmit.report.held && self.transmit.report.heldHere == (id == DrivingTransmitTests.phoneId)
                    && self.transmit.report.holderEpoch == epoch
            })
        }

        /// The Core moves transmit to `sliceId`: the badges, and its own word.
        func bind(_ sliceId: Int) async {
            for id in [0, 1] {
                await fake.deliver(.delta(LinkMessage.Delta(key: "slice:\(id)", properties: [
                    .init(name: "txSlice", value: .bool(id == sliceId)),
                ])))
            }
            await fake.deliver(TransmitScreenTests.txStateDelta([
                .init(ordinal: 3, name: "txSliceId", value: .i64(Int64(sliceId))),
            ]))
        }

        /// The radio goes on the air for this phone, by no key of its PTT, or off it.
        func onAir(_ keyed: Bool) async {
            await fake.deliver(TransmitScreenTests.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(keyed))]))
            #expect(await Eventually.holds { self.transmit.report.keyed == keyed })
        }

        /// The Core sends this phone's typed CW, or `sender`'s (a fingerprint in hexadecimal), or has ended it,
        /// with the radio keyed or not for the moment.
        func typedCw(active: Bool, keyed: Bool, from sender: String = TransmitScreenTests.thisFingerprintHex) async {
            await fake.deliver(TransmitScreenTests.txStateDelta([
                .init(ordinal: 0, name: "keyed", value: .bool(keyed)),
                .init(ordinal: 54, name: "remoteCwDeviceId", value: .utf8(sender)),
                .init(ordinal: 55, name: "remoteCwEpoch", value: .i64(72)),
                .init(ordinal: 56, name: "remoteCwActive", value: .bool(active)),
            ]))
        }

        static let stopMessageVerb = "voiceKeyer.stop"

        /// The Core's voice keyer waits to repeat this phone's message M1.
        func messageWaits() async throws {
            await setCapabilities([RecordingsClient.capabilityName: .i64(RecordingsClient.voiceKeyerVersion)])
            #expect(await Eventually.holds {
                self.model.mirror.capabilityVersion(RecordingsClient.capabilityName) == RecordingsClient.voiceKeyerVersion
            })
            // The client reads the Core's version as a session gets ready.
            model.recordings.handle(.stateChanged(.ready))
            let waiting = VoiceKeyerTests.sending(1, deviceId: DrivingTransmitTests.phoneId, waitingMs: 4_000)
            let json = try JSONSerialization.data(withJSONObject: VoiceKeyerTests.document(sending: waiting, repeat: true))
            await fake.deliver(.schema(LinkMessage.Schema(className: "RecordingsFacade", fields: [
                .init(ordinal: 0, name: "json", kind: .utf8), .init(ordinal: 1, name: "revision", kind: .i64),
            ])))
            await fake.deliver(.objectCreate(LinkMessage.ObjectCreate(
                key: RecordingsDocument.objectKey, className: "RecordingsFacade", properties: [
                    .init(ordinal: 0, name: "json", value: .utf8(String(decoding: json, as: UTF8.self))),
                    .init(ordinal: 1, name: "revision", value: .i64(1)),
                ])))
            #expect(await Eventually.holds { self.model.recordings.voiceMessageSending })
            try #require(model.voiceKeyer.reason == nil)
        }

        /// Every start of the microphone waits until the gate opens.
        func holdMicrophone() -> MicrophoneGate {
            let gate = MicrophoneGate()
            microphone.hold = { await gate.pass() }
            return gate
        }

        // MARK: The operator

        /// The TX button on the slice in view: the Core takes it as the transmit slice.
        func nameInView() async throws {
            let id = try #require(station.inView?.id)
            station.slices.sendTransmitSlice(id, evenIfShown: true)
            #expect(await sent(BandSlicesModel.setTxSliceVerb))
            try await answer(BandSlicesModel.setTxSliceVerb)
            await settled()
            #expect(station.slices.transmitSliceIsSettled(id))
        }

        /// One tap that keys, the Core answering whatever it asks first.
        func tapAndKey() async throws {
            let before = keys
            let asked = order.count
            driving.tap()
            var answered = asked
            #expect(await Eventually.holds { self.order.count > answered })
            while keys == before, let verb = order.last {
                try await answer(verb)
                answered = order.count
                #expect(await Eventually.holds { self.order.count > answered })
            }
            #expect(await keyed())
        }

        func press(_ press: Press) {
            switch press {
            case .stop: page.stopTransmitting()
            case .tap: driving.tap()
            }
        }

        func unkey() async {
            driving.tap()
            #expect(await Eventually.holds { !self.fake.keyed && self.transmit.ptt.state == .idle })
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

        /// Something of the radio's transmit was written: VOX is switched there.
        var voxWritten: Bool {
            fake.messages.contains {
                if case .propertyWrite(let write) = $0 {
                    return write.key == TransmitModel.transmitKey
                }
                return false
            }
        }

        /// Releases of a key.
        var unkeys: Int { count("tx.unkey") }

        func count(_ verb: String) -> Int { invokes.filter { $0.verb == verb }.count }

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

        /// Answers the last `verb`; an accepted slice also moves transmit,
        /// unless `moves` is false. `asks`: held for the Core's own question.
        @discardableResult
        func answer(_ verb: String, refused reason: String? = nil, moves: Bool = true,
                    asks: Bool = false) async throws -> UInt32 {
            let invoke = try #require(invokes.last { $0.verb == verb })
            await fake.deliver(.commandResult(LinkMessage.CommandResult(
                verb: verb, id: invoke.id, accepted: reason == nil, reason: reason ?? "", affected: [],
                values: asks ? [.init(name: "phase", value: .utf8(SeveralDevices.needsConfirmationPhase))] : nil)))
            if verb == BandSlicesModel.setTxSliceVerb, reason == nil, moves, case .i64(let id)? = invoke.args.first?.value {
                await bind(Int(id))
            }
            return invoke.id
        }

        func end() async {
            await model.disconnect()
            UserDefaults.standard.removePersistentDomain(forName: suite)
        }
    }
}

/// A network that can go away: while it is down every connection fails to
/// open. The connections open now can also stall: what the phone sends still
/// arrives, and nothing comes back until ``deliverHeld()``.
final class TestNetwork: @unchecked Sendable {
    private let lock = NSLock()
    private var down = false
    private var open: [Stalling] = []

    /// Every connection open now stalls; one opened later does not. With
    /// `noticed` it counts what arrives, as the control data channel does,
    /// so the session notices the silence; else it does not, as a WebSocket.
    func stall(noticed: Bool = false) {
        lock.withLock { open }.forEach { $0.stall(noticed: noticed) }
    }

    /// What the stalled connections held arrives at last, in order.
    func deliverHeld() async {
        for connection in lock.withLock({ open }) {
            await connection.deliverHeld()
        }
    }

    var isDown: Bool {
        get { lock.withLock { down } }
        set { lock.withLock { down = newValue } }
    }

    func guarding(_ factory: @escaping LinkTransportFactory) -> LinkTransportFactory {
        { [self] endpoint, trust in
            guard !isDown else {
                return NoConnection()
            }
            let connection = Stalling(inner: factory(endpoint, trust))
            lock.withLock { open.append(connection) }
            return connection
        }
    }

    /// A connection that can hold back what arrives on it.
    private final class Stalling: LinkTransport, @unchecked Sendable {
        private let inner: any LinkTransport
        private let lock = NSLock()
        private var stalled = false
        private var noticed = false
        private var arrivals: UInt64 = 0
        private var held: [LinkTransportEvent] = []
        private var onEvent: (@Sendable (LinkTransportEvent) async -> Void)?
        private let lifetime = UUID()

        init(inner: any LinkTransport) {
            self.inner = inner
        }

        func stall(noticed: Bool) {
            lock.withLock {
                stalled = true
                self.noticed = noticed
            }
        }

        func deliverHeld() async {
            let (events, tell) = lock.withLock {
                defer { held = [] }
                return (held, onEvent)
            }
            for event in events {
                await tell?(event)
            }
        }

        func open(onEvent: @escaping @Sendable (LinkTransportEvent) async -> Void) async throws -> Data {
            lock.withLock { self.onEvent = onEvent }
            return try await inner.open { [weak self] event in
                if self?.passes(event) != false {
                    await onEvent(event)
                }
            }
        }

        private func passes(_ event: LinkTransportEvent) -> Bool {
            lock.withLock {
                if stalled {
                    held.append(event)
                    return false
                }
                arrivals += 1
                return true
            }
        }

        func send(_ text: String) -> Bool { inner.send(text) }
        func ping() { inner.ping() }
        func close() { inner.close() }

        var trafficObservation: LinkTrafficObservation? {
            lock.withLock {
                LinkTrafficObservation(lifetime: lifetime, active: true, receivedPayloadBytes: 0, acceptedPayloadBytes: 0,
                                       receivedFrames: noticed ? arrivals : nil)
            }
        }
    }

    private struct NoConnection: LinkTransport {
        func open(onEvent: @escaping @Sendable (LinkTransportEvent) async -> Void) async throws -> Data {
            throw URLError(.cannotConnectToHost)
        }

        func send(_ text: String) -> Bool { false }
        func ping() {}
        func close() {}
    }
}

/// Holds each start of the microphone until it opens.
final class MicrophoneGate: @unchecked Sendable {
    private let lock = NSLock()
    private var isOpen = false
    private var held: [CheckedContinuation<Void, Never>] = []

    var waiting: Int { lock.withLock { held.count } }

    func pass() async {
        await withCheckedContinuation { (go: CheckedContinuation<Void, Never>) in
            let now = lock.withLock { () -> Bool in
                if !isOpen {
                    held.append(go)
                }
                return isOpen
            }
            if now {
                go.resume()
            }
        }
    }

    func open() {
        let ready = lock.withLock { () -> [CheckedContinuation<Void, Never>] in
            isOpen = true
            defer { held = [] }
            return held
        }
        ready.forEach { $0.resume() }
    }
}

/// A clock a test moves by hand.
final class HandClock: Clock, @unchecked Sendable {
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
    /// How many sleep on it now.
    var waiting: Int { lock.withLock { sleepers.count } }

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

    /// The time passes, and nothing that sleeps hears of it.
    func passUnheard(_ duration: Duration) {
        lock.withLock { current = current.advanced(by: duration) }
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
