// NereusSDR for iOS: transmit on the main screen against a fake Core: the PTT, its keepalive, refusals, stops and the keyed view
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// 2026-10-26: CW transmit, the TX panel's CW rows in CWU, and greyed with the
//   update note on a version 15 Core (R-CW-50). J.J. Boyd (KG4VCF),
//   AI-assisted via Claude Code.
// 2026-10-27: CW transmit final fix wave F2: QSK greyed with the Core's
//   reason, a later fallback said once, VOX, LEV, EQ and CFC greyed in CW.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMedia
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// R-IOS-11, R-IOS-13, R-IOS-17: the real app keying a fake Core, which
/// reaches no radio. What the PTT sends and never sends, the screen kept
/// awake while keyed, the Core's refusals and stops on the band, and
/// transmit held by another device. With `NEREUS_MAIN_SHOTS` set to a
/// directory (through `TEST_RUNNER_NEREUS_MAIN_SHOTS`), the keyed screens
/// are written there for comparing with `01-on-the-band.jpg`,
/// `02-sideways.jpg` and `17-transmit-time-out.jpg`.
@Suite("Transmit on screen", .serialized)
@MainActor
struct TransmitScreenTests {
    /// This test's own lock, background time and idle timer.
    private let platform = TestPlatform()
    static let otherDeviceId = "macbook-device-id"
    /// This phone's id, and the same fingerprint as the Core writes it in `remoteCwDeviceId`.
    static let thisDeviceId = "Pa5WAa9YPT-T0qcapLLmvXpmSLGYWiLSyDCdsj2rU_I"
    static let thisFingerprintHex = "3dae5601af583d3f93d2a71aa4b2e6bd7a6648b1985a22d2c8309db23dab53f2"
    /// Another device's, the same way.
    static let desktopId = "dtEgvSWIwbtlH_ttk3-w0Dgmq5i2vT8wAfISdc2TJLE"
    static let desktopFingerprintHex = "76d120bd2588c1bb651ffb6d937fb0d03826ab98b6bd3f3001f21275cd9324b1"
    static let timeOutText = "Transmit stopped after 3:00, the Core's time-out for phones and tablets."

    // MARK: The PTT

    @Test("one tap keys with tx.key three times, the keepalive runs, a second tap unkeys and it stops")
    func pttKeysAndUnkeys() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        let keys = station.messages.compactMap(Self.invoke).filter { $0.verb == "tx.key" }
        #expect(keys.count == 3)
        #expect(Set(keys.map(\.id)).count == 1)
        #expect(keys.first?.args == [LinkMessage.PropertyEntry(name: "trigger", value: .utf8("screen"))])
        #expect(station.keyed)
        // The screen stays awake while keyed.
        #expect(platform.screenAwake)
        #expect(await station.waitForMessage(within: .seconds(30)) { Self.invoke($0)?.verb == "tx.keepalive" } != nil)

        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        let unkeys = station.messages.compactMap(Self.invoke).filter { $0.verb == "tx.unkey" }
        #expect(unkeys.count == 3)
        #expect(unkeys.first?.args == [LinkMessage.PropertyEntry(name: "epoch", value: .i64(1))])
        #expect(!station.keyed)
        #expect(!platform.screenAwake)
        // The controller has retired its keepalive timer after unkeying.
        #expect(await settle(seconds: 30) { !transmit.ptt.keepaliveRunning })
        await model.disconnect()
    }

    /// The Core's words for a key refused without this device's
    /// microphone, as its session fixture sends them; nil outside the
    /// checkout.
    static func microphoneRefusalWords() -> String? {
        let file = URL(fileURLWithPath: #filePath)
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent()
            .appendingPathComponent("tests/data/link/v1/sessions/key-without-microphone.json")
        guard let data = try? Data(contentsOf: file),
              let object = try? JSONSerialization.jsonObject(with: data) as? [String: Any] else {
            return nil
        }
        for step in object["steps"] as? [[String: Any]] ?? [] {
            guard let message = step["message"] as? [String: Any],
                  message["type"] as? String == "command.result",
                  let values = message["values"] as? [[String: Any]],
                  values.contains(where: {
                      $0["name"] as? String == "refusalCode"
                          && $0["value"] as? String == PttController.microphoneRefusalCode
                  }),
                  let reason = message["reason"] as? String else {
                continue
            }
            return reason
        }
        return nil
    }

    @Test("the disabled VOX's words are the Core's own for a key without the microphone")
    func voxWordsMatchTheCores() throws {
        let words = try #require(Self.microphoneRefusalWords())
        #expect(TransmitModel.voxNeedsMicrophone == words)
    }

    @Test("a refused key shows the Core's words and keys nothing")
    func refusedKey() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        let words = try #require(Self.microphoneRefusalWords())
        station.refuseNext("tx.key", reason: words)
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .refused(TxRefusalInfo(reason: words)) })
        #expect(TxNoticeCard.content(ptt: transmit.ptt, heldNote: nil) == .refusal(TxRefusalInfo(reason: words)))
        #expect(!transmit.ptt.transmitting)
        #expect(!station.keyed)
        // A keepalive may go while the key is on its way (a slow answer
        // can take longer than one 100 ms beat); none goes once refused.
        #expect(!transmit.ptt.keepaliveRunning)
        await model.disconnect()
    }

    /// A press of either PTT while a stop is unconfirmed sends the stop,
    /// never a key, even when the Core's answer crosses it.
    @Test("an unconfirmed stop shows its words, a press sends the stop and never keys, and PTT comes back")
    func unconfirmedStop() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        station.refuseNext("tx.unkey", reason: "Not now.")
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.stopUnconfirmed })
        let reason = "Not now. " + PttController.checkingOffText
        #expect(transmit.ptt.state == .checkingOff(reason: reason))
        #expect(TxNoticeCard.content(ptt: transmit.ptt, heldNote: nil) == .checking(reason))
        #expect(PttButton.look(transmit.ptt) == .waiting)
        #expect(PttButton.words(transmit.ptt, clock: "") == PttButton.Words(label: "PTT", sub: "Checking"))
        transmit.tapPtt()
        transmit.holdPtt()
        #expect(!transmit.holding)
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        await transmit.controller.settle()
        #expect(transmit.ptt.state == .idle)
        #expect(!station.keyed)
        #expect(station.messages.compactMap(Self.invoke).filter { $0.verb == "tx.key" }.count == 3)
        await model.disconnect()
    }

    /// The Core's words for `noTransmitSlice` (link section 18.3).
    static let noTransmitSliceWords = "There is no slice to transmit on. Add a slice first."

    /// The keying rule (Core 5cdb9a1ab): a key whose transmit flag would land
    /// on another device's slice, with no slice of this phone's to move it
    /// to, is refused with `noTransmitSlice`, and the Core sends no transmit
    /// change. PTT stays unkeyed and shows the Core's words as sent.
    @Test("a key refused for no transmit slice stays unkeyed, shows the Core's words and sends no release")
    func refusedForNoTransmitSlice() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        station.refuseNext("tx.key", reason: Self.noTransmitSliceWords, code: "noTransmitSlice")
        transmit.tapPtt()
        let refusal = TxRefusalInfo(reason: Self.noTransmitSliceWords, code: "noTransmitSlice")
        #expect(await settle(seconds: 30) { transmit.ptt.state == .refused(refusal) })
        #expect(TxNoticeCard.content(ptt: transmit.ptt, heldNote: nil) == .refusal(refusal))
        #expect(!transmit.ptt.transmitting && !transmit.transmittingHere)
        #expect(!station.keyed)
        #expect(await settle(seconds: 30) { !transmit.ptt.keepaliveRunning })
        // A round trip after everything the refusal set off: an unkey sent
        // on its way would be at the station before the barrier is.
        await Self.barrier(model, station)
        #expect(!station.messages.compactMap(Self.invoke).contains { $0.verb == "tx.unkey" })
        #expect(transmit.ptt.state == .refused(refusal))
        await model.disconnect()
    }

    @Test("the Core's time-out stop ends the key without an unkey, says why, and PTT reads Tap")
    func timeOutStop() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        station.stopKeyOnItsOwn()
        await station.deliver(Self.txStateDelta([
            .init(ordinal: 0, name: "keyed", value: .bool(false)),
            .init(ordinal: 15, name: "stopReason", value: .utf8("timeOut")),
            .init(ordinal: 16, name: "stopText", value: .utf8(Self.timeOutText)),
            .init(ordinal: 17, name: "stopSerial", value: .i64(1)),
            .init(ordinal: 28, name: "stopEpoch", value: .i64(1)),
        ]))
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        #expect(transmit.ptt.stop?.text == Self.timeOutText)
        #expect(PttButton.words(transmit.ptt, clock: "0:00") == PttButton.Words(label: "PTT", sub: "Tap"))
        #expect(!station.messages.compactMap(Self.invoke).contains { $0.verb == "tx.unkey" })
        await model.disconnect()
    }

    @Test("with transmit held by another device a tap sends nothing to key, and PTT names the holder")
    func heldElsewhere() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        // The fake Core refuses this phone's releases while the MacBook holds transmit.
        station.otherDeviceTakes("MacBook Pro")
        await station.deliver(Self.txStateDelta(Self.holder(Self.otherDeviceId, short: "MacBook", keyed: true)))
        #expect(await settle(seconds: 30) {
            transmit.ptt.state == .heldElsewhere(device: "MacBook", onAir: true)
        })
        #expect(PttButton.words(transmit.ptt, clock: "") == PttButton.Words(label: "TX", sub: "MacBook"))
        #expect(PttButton.look(transmit.ptt) == .elsewhere(onAir: true))
        transmit.tapPtt()
        transmit.toggleTune()
        await transmit.lastTuneOperationForTesting?.value
        #expect(!station.messages.compactMap(Self.invoke).contains { $0.verb.hasPrefix("tx.") })
        // Transmit comes free: PTT reads Tap and one tap keys.
        station.otherDeviceReleases()
        await station.deliver(Self.txStateDelta(Self.holder("", short: "", keyed: false)))
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        transmit.tapPtt()
        #expect(await station.waitForMessage(within: .seconds(30)) { Self.invoke($0)?.verb == "tx.key" } != nil)
        await model.disconnect()
    }

    @Test("a PTT tap during TUNE ends TUNE and never keys: the Core keeps one key per device")
    func pttDuringTune() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.toggleTune()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed && transmit.ptt.tuning })
        #expect(station.keyed)
        #expect(PttButton.words(transmit.ptt, clock: "0:01") == PttButton.Words(label: "TUNE", sub: "0:01"))
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        #expect(!station.keyed)
        let verbs = station.messages.compactMap(Self.invoke).map(\.verb).filter { $0 != "tx.keepalive" }
        #expect(verbs == ["tx.tune", "tx.tune", "tx.tune", "tx.tune", "tx.tune", "tx.tune"])
        await model.disconnect()
    }

    @Test("locking the phone while keyed unkeys")
    func lockWhileKeyed() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        platform.lock()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        #expect(!station.keyed)
        #expect(station.messages.compactMap(Self.invoke).contains { $0.verb == "tx.unkey" })
        await model.disconnect()
    }

    @Test("on a Core without remote transmit PTT says why and sends nothing")
    func olderCore() async throws {
        let suite = "TransmitScreenTests-\(UUID().uuidString)"
        let defaults = try #require(UserDefaults(suiteName: suite))
        let model = AppModel(displaySettings: BandDisplaySettingsStore(defaults: defaults),
                             platform: platform.platform)
        let station = try FakeStation()
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        #expect(await settle(seconds: 30) { model.connection == .connected })
        let transmit = model.main.transmit
        #expect(!transmit.offered)
        transmit.tapPtt()
        #expect(transmit.heldNote == TransmitModel.noRemoteTransmitText)
        #expect(TransmitModel.noRemoteTransmitText
                == "This Core can't take transmit from a phone. Updating the Core may help.")
        #expect(!station.messages.compactMap(Self.invoke).contains { $0.verb.hasPrefix("tx.") })
        await model.disconnect()
    }

    @Test("the link lost while keyed says the Core stops on its own, and back on the air PTT reads Tap")
    func linkLostWhileKeyed() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        await station.dropLink()
        #expect(!station.keyed)
        #expect(await settle(seconds: 30) { transmit.ptt.state == .linkLost })
        // The phone itself: no keepalive, not transmitting, PTT ready.
        #expect(!transmit.ptt.keepaliveRunning)
        #expect(!transmit.ptt.transmitting)
        #expect(!transmit.transmittingHere)
        #expect(PttButton.look(transmit.ptt) == .ready)
        #expect(TxNoticeCard.content(ptt: transmit.ptt, heldNote: nil) == .linkLost)
        #expect(!platform.screenAwake)
        #expect(await settle(seconds: 30) { model.connection == .connected })
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        #expect(PttButton.words(transmit.ptt, clock: "") == PttButton.Words(label: "PTT", sub: "Tap"))
        #expect(!transmit.ptt.keepaliveRunning)
        // Nothing keyed again by itself.
        #expect(station.messages.compactMap(Self.invoke).filter { $0.verb == "tx.key" }.count == 3)
        await model.disconnect()
    }

    @Test("the TX panel's settings come from the Core, and a verb the Core lacks is greyed with its reason")
    func txPanel() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        await Self.fillTransmit(station)
        // The amplifier, the settings and the tuner arrive as separate objects.
        #expect(await settle(seconds: 30) { transmit.amp != nil && transmit.rfPower == 100 && transmit.tuner != nil })
        #expect(transmit.amp == TransmitModel.Accessory(kind: .powerGenius, name: "Power Genius XL", operate: true))
        #expect(transmit.tuner?.kind == .tunerGenius)
        #expect(transmit.tunePower == 10)
        // This fake's Core is at remoteTxVersion 1: the tuner's TUNE is
        // greyed with the reason and sends nothing.
        #expect(transmit.tunerTuneReason == TransmitModel.tunerTuneOlderCoreText)
        #expect(TransmitModel.tunerTuneOlderCoreText
                == "This Core can't start the tuner's tune from a phone. Updating the Core may help.")
        transmit.toggleTunerTune()
        await transmit.lastTuneOperationForTesting?.value
        // This fake's Core predates the amp and tuner verbs (remotePgxlControlVersion
        // and remoteTgxlControlVersion 0): OPERATE is greyed with the reason and
        // sends nothing; its tune power verb (transmitSettingsVersion 8) is there.
        #expect(!transmit.ampOperateAvailable)
        #expect(!transmit.tunerOperateAvailable)
        #expect(transmit.tunePowerAvailable)
        transmit.setAmpOperate(false)
        #expect(transmit.note == TransmitModel.ampOlderCoreText)
        transmit.setTunePower(20)
        let tunePower = await station.waitForMessage(within: .seconds(30)) {
            Self.invoke($0)?.verb == "setTunePowerForTxBand"
        }
        #expect(tunePower.flatMap(Self.invoke)?.args == [LinkMessage.PropertyEntry(name: "watts", value: .i64(20))])
        #expect(!station.messages.compactMap(Self.invoke).contains { $0.verb == "setPgxlOperate" })
        #expect(!station.messages.compactMap(Self.invoke).contains { $0.verb == "tx.tunerTune" })
        await model.disconnect()
    }

    @Test("at remoteTxVersion 2 the tuner's TUNE keys tx.tunerTune through the PTT's queue, and a second tap ends it")
    func tunerTune() async throws {
        let (model, station) = try await connected(additions: [.remoteTx, .tunerTune])
        let transmit = model.main.transmit
        await Self.fillTransmit(station)
        #expect(await settle(seconds: 30) { transmit.tuner != nil && transmit.tunerTuneReason == nil })
        transmit.toggleTunerTune()
        await transmit.lastTuneOperationForTesting?.value
        #expect(await settle(seconds: 30) { transmit.ptt.tunerTuning && transmit.ptt.state.isKeyed })
        #expect(station.keyedVerb == "tx.tunerTune")
        let on = station.messages.compactMap(Self.invoke).first { $0.verb == "tx.tunerTune" }
        #expect(on?.args == [LinkMessage.PropertyEntry(name: "on", value: .bool(true))])
        #expect(PttButton.words(transmit.ptt, clock: "0:01") == PttButton.Words(label: "TUNE", sub: "0:01"))
        // On the air for this phone's own tune: TUNE stays pressable, to end it.
        #expect(transmit.tunerTuneReason == nil)
        transmit.toggleTunerTune()
        await transmit.lastTuneOperationForTesting?.value
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        #expect(!station.keyed)
        let verbs = station.messages.compactMap(Self.invoke).filter { $0.verb.hasPrefix("tx.") && $0.verb != "tx.keepalive" }
        #expect(verbs.map(\.verb) == ["tx.tunerTune", "tx.tunerTune", "tx.tunerTune",
                                      "tx.tunerTune", "tx.tunerTune", "tx.tunerTune"])
        #expect(verbs.last?.args == [LinkMessage.PropertyEntry(name: "on", value: .bool(false))])
        // While the PTT's key is on, the radio is on the air: the tuner's
        // TUNE is greyed with the Core's words and starts nothing.
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.pttKeyed && transmit.ptt.state.isKeyed })
        #expect(transmit.tunerTuneReason == TransmitModel.onAirText)
        transmit.toggleTunerTune()
        await transmit.lastTuneOperationForTesting?.value
        #expect(station.keyedVerb == "tx.key")
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        await model.disconnect()
    }

    @Test("the Core's tuneEnded notice ends the tuner's tune with its own off and is shown in the Core's words")
    func tunerTuneEnded() async throws {
        let (model, station) = try await connected(additions: [.remoteTx, .tunerTune])
        let transmit = model.main.transmit
        transmit.toggleTunerTune()
        await transmit.lastTuneOperationForTesting?.value
        #expect(await settle(seconds: 30) { transmit.ptt.tunerTuning && transmit.ptt.state.isKeyed })
        station.stopKeyOnItsOwn()
        let words = "The amplifier did not go to standby for tuning. Put it in standby or disconnect it in Setup, "
            + "then tune again."
        await station.deliver(.notice(LinkMessage.Notice(id: 41, kind: "tuneEnded", reason: words, secondsAgo: 0,
                                                                  takeBack: false)))
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        #expect(!transmit.ptt.keepaliveRunning)
        #expect(model.devices.notices.last?.notice.reason == words)
        // Ended through its own off (three copies), which ends nothing more at the Core.
        #expect(station.messages.compactMap(Self.invoke).filter { $0.verb == "tx.tunerTune" }.count == 6)
        await model.disconnect()
    }

    @Test("2-Tone lit by another's two-tone test is greyed with the Core's words and starts nothing; free, a tap keys it")
    func twoToneLitElsewhere() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        // The fake's Core has its PureSignal object from the snapshot on.
        await station.deliver(.delta(LinkMessage.Delta(key: "pureSignal", properties: [
            .init(ordinal: 2, name: "twoToneOn", value: .bool(true)),
        ])))
        #expect(await settle(seconds: 30) { transmit.twoToneOn })
        #expect(!transmit.ptt.twoTone)
        #expect(transmit.twoToneReason == TransmitModel.onAirText)
        transmit.toggleTwoTone()
        await transmit.lastTuneOperationForTesting?.value
        #expect(!station.messages.compactMap(Self.invoke).contains { $0.verb == "tx.twoTone" },
                "a tap on another's lit 2-Tone sends nothing")
        #expect(!station.keyed)

        await station.deliver(.delta(LinkMessage.Delta(key: "pureSignal", properties: [
            .init(ordinal: 2, name: "twoToneOn", value: .bool(false)),
        ])))
        #expect(await settle(seconds: 30) { !transmit.twoToneOn })
        #expect(transmit.twoToneReason == nil)
        transmit.toggleTwoTone()
        await transmit.lastTuneOperationForTesting?.value
        #expect(await settle(seconds: 30) { transmit.ptt.twoTone && transmit.ptt.state.isKeyed })
        // This phone's own two-tone on the air: 2-Tone stays pressable, to end it.
        #expect(transmit.twoToneReason == nil)
        transmit.toggleTwoTone()
        await transmit.lastTuneOperationForTesting?.value
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        #expect(!station.keyed)
        await model.disconnect()
    }

    @Test("the radio's transmit inhibit greys TUNE and MOX with the Core's reason, or the inhibit input's words")
    func transmitInhibit() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        #expect(transmit.inhibitReason == nil)
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(key: "radio", className: "RadioModel", properties: [
            .init(ordinal: 28, name: "txInhibitReason", value: .utf8("I/O Board: Fault Code 5")),
            .init(ordinal: 20, name: "txInhibited", value: .bool(true)),
        ])))
        #expect(await settle(seconds: 30) { transmit.inhibitReason == "I/O Board: Fault Code 5" })
        // The External TX Inhibit line sends no words: the phone shows the Core's refusal words.
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: 28, name: "txInhibitReason", value: .utf8("")),
        ])))
        #expect(await settle(seconds: 30) { transmit.inhibitReason == TransmitModel.inhibitInputText })
        #expect(TransmitModel.inhibitInputText == "The radio's transmit inhibit input is holding transmit off.")
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: 20, name: "txInhibited", value: .bool(false)),
        ])))
        #expect(await settle(seconds: 30) { transmit.inhibitReason == nil })
        await model.disconnect()
    }

    @Test("the TX filter sits on the slice's side of the carrier")
    func txFilterSide() {
        let lower = TransmitModel.txFilter(carrierHz: 7_236_400, passband: 7_233_400...7_236_300, lowHz: 100,
                                           highHz: 2900)
        #expect(lower == 7_233_500...7_236_300)
        let upper = TransmitModel.txFilter(carrierHz: 14_200_000, passband: 14_200_100...14_203_000, lowHz: 100,
                                           highHz: 2900)
        #expect(upper == 14_200_100...14_202_900)
    }

    @Test("the Sharing chip's note names who keeps a full band, in the board's words")
    func sharingNote() {
        #expect(SharingChip.note(reason: .sharedConnection, holder: "MacBook")
                == "The Core's connection is full. MacBook has transmit, so it keeps its full band and sound.")
        #expect(SharingChip.note(reason: .sharedProcessing, holder: nil) == "The Core is busy. The devices share it.")
        #expect(SharingChip.note(reason: .coreBusy, holder: nil) == "The Core is busy. The devices share it.")
    }

    // MARK: The Core's RF hold

    /// The hold's four properties (TransmitState ordinals 50 to 53), in
    /// the order the Core sends them: the serial before the length.
    static func hold(held: Bool, reason: String = "", serial: Int64, lastMs: Int64) -> [LinkMessage.PropertyEntry] {
        [
            .init(ordinal: 50, name: "rfHeld", value: .bool(held)),
            .init(ordinal: 51, name: "rfHeldReason", value: .utf8(reason)),
            .init(ordinal: 52, name: "rfHoldSerial", value: .i64(serial)),
            .init(ordinal: 53, name: "rfLastHoldMs", value: .i64(lastMs)),
        ]
    }

    @Test("a Core that sends none of the hold reads unheld, and the keyed pill reads TX")
    func olderCoreIsUnheld() async throws {
        let (model, _) = try await connected()
        let transmit = model.main.transmit
        #expect(!transmit.report.rfHeld)
        #expect(transmit.report.rfHeldReason.isEmpty)
        #expect(transmit.report.rfHoldSerial == 0)
        #expect(transmit.report.rfLastHoldMs == 0)
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        #expect(!transmit.holdShown)
        #expect(TxPill.title(held: transmit.holdShown, seconds: 4) == "TX 0:04")
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        await model.disconnect()
    }

    @Test("keyed and held: the pill reads Held with its reason, PTT stays keyed and Stop still ends the key")
    func heldWhileKeyed() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        await station.deliver(Self.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(true))]
            + Self.hold(held: true, reason: "link", serial: 0, lastMs: 0)))
        #expect(await settle(seconds: 30) { transmit.holdShown })
        #expect(transmit.holdShownReason == "link")
        #expect(TxPill.title(held: transmit.holdShown, seconds: 12) == "Held 0:12")
        #expect(TxPill.spoken(held: true, reason: "link", seconds: 12)
                == "Transmitting, RF held while the link is quiet, 0:12")
        // The key is still on: the PTT keeps its keyed look and its words.
        #expect(transmit.ptt.state.isKeyed)
        #expect(PttButton.look(transmit.ptt) == .keyed)
        #expect(PttButton.words(transmit.ptt, clock: "0:12") == PttButton.Words(label: "TX", sub: "0:12"))

        await station.deliver(Self.txStateDelta(Self.hold(held: true, reason: "mic", serial: 0, lastMs: 0)))
        #expect(await settle(seconds: 30) { transmit.holdShownReason == "mic" })
        #expect(transmit.holdShown)
        #expect(TxPill.spoken(held: true, reason: "mic", seconds: 3)
                == "Transmitting, RF held while no microphone audio arrives, 0:03")

        // Stop on the pill ends the key while it is held.
        transmit.stopAll()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        #expect(!station.keyed)
        #expect(station.messages.compactMap(Self.invoke).contains { $0.verb == "tx.unkey" })
        #expect(await settle(seconds: 30) { !transmit.holdShown })
        await model.disconnect()
    }

    @Test("a hold seen live shows nothing once it ends")
    func seenHoldEnds() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        await station.deliver(Self.txStateDelta(Self.hold(held: true, reason: "link", serial: 0, lastMs: 0)))
        #expect(await settle(seconds: 30) { transmit.holdShown })
        await station.deliver(Self.txStateDelta(Self.hold(held: false, serial: 1, lastMs: 2600)))
        #expect(await settle(seconds: 30) { transmit.report.rfHoldSerial == 1 })
        #expect(!transmit.holdShown)
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        await model.disconnect()
    }

    @Test("a hold the phone never saw held: one delta, serial before length, shows Held for its length, then TX")
    func unseenHoldShowsForItsLength() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        let sent = ContinuousClock.now
        await station.deliver(Self.txStateDelta(Self.hold(held: false, serial: 1, lastMs: 2000)))
        #expect(await settle(seconds: 30) { transmit.report.rfHoldSerial == 1 })
        // Read whole: the length that came after the serial is the one shown.
        #expect(transmit.holdShown)
        #expect(transmit.holdShownReason.isEmpty)
        #expect(TxPill.spoken(held: true, reason: transmit.holdShownReason, seconds: 5)
                == "Transmitting, RF held for a moment, 0:05")
        #expect(await settle(seconds: 30) { !transmit.holdShown })
        #expect(ContinuousClock.now - sent >= .milliseconds(1980))
        #expect(transmit.ptt.state.isKeyed)
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        await model.disconnect()
    }

    @Test("a hold serial that goes down is no hold ended; the next one up shows")
    func holdSerialGoesDown() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        // Unkeyed, the count reaches 5 and nothing shows.
        await station.deliver(Self.txStateDelta(Self.hold(held: false, serial: 5, lastMs: 2500)))
        #expect(await settle(seconds: 30) { transmit.report.rfHoldSerial == 5 })
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        #expect(!transmit.holdShown)
        await station.deliver(Self.txStateDelta(Self.hold(held: false, serial: 2, lastMs: 900)))
        #expect(await settle(seconds: 30) { transmit.report.rfHoldSerial == 2 })
        #expect(!transmit.holdShown)
        await station.deliver(Self.txStateDelta(Self.hold(held: false, serial: 3, lastMs: 2000)))
        #expect(await settle(seconds: 30) { transmit.report.rfHoldSerial == 3 })
        #expect(transmit.holdShown)
        #expect(await settle(seconds: 30) { !transmit.holdShown })
        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle })
        await model.disconnect()
    }

    @Test("the whole v2 CW tuple drives CW-only liveness and stale completion cannot end its successor")
    func cwTupleIsReadWholeAndIndependentOfMox() async throws {
        let mirror = MirrorStore(send: { _ in })
        mirror.apply(.hello(.init(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
        mirror.apply(.capabilities(.init(properties: [
            .init(name: "remoteTxVersion", value: .i64(2)),
            .init(name: "txPermitted", value: .bool(true)),
            .init(name: "remoteCwVersion", value: .i64(2)),
        ])))
        mirror.apply(.authResult(.init(accepted: true, reason: "", retryable: false)))
        mirror.apply(.objectCreate(.init(key: "txState", className: "TransmitState", properties: [
            .init(ordinal: 0, name: "keyed", value: .bool(false)),
        ])))
        mirror.apply(.snapshotComplete)
        let slices = BandSlicesModel(store: mirror, commands: nil)
        let transmit = TransmitModel(mirror: mirror, commands: nil, slices: slices, subscriber: nil,
                                     platform: platform.platform)
        transmit.thisDeviceId = Self.thisDeviceId
        await transmit.sessionChanged(.ready, owner: 1)
        let request = transmit.remoteCwLease.begin()
        // The report precedes the command result; read owner/epoch/activity
        // together after the delta, independently of keyed and RF hold.
        mirror.apply(Self.txStateDelta([
            .init(ordinal: 54, name: "remoteCwDeviceId", value: .utf8(Self.thisFingerprintHex)),
            .init(ordinal: 55, name: "remoteCwEpoch", value: .i64(72)),
            .init(ordinal: 56, name: "remoteCwActive", value: .bool(true)),
        ] + Self.hold(held: true, reason: "link", serial: 0, lastMs: 0)))
        transmit.refresh()
        #expect(transmit.report.remoteCw?.epoch == 72)
        #expect(transmit.report.remoteCw?.deviceId == Self.thisDeviceId)
        #expect(transmit.report.remoteCw?.active == true && transmit.remoteCwLease.epoch == 72)
        #expect(!transmit.report.keyed && transmit.report.rfHeld)
        transmit.remoteCwLease.complete(request, acceptedEpoch: 72, active: true)
        #expect(await settle(seconds: 30) { transmit.ptt.keepaliveRunning })
        #expect(!transmit.ptt.microphoneWanted && !transmit.ptt.transmitting)
        mirror.apply(Self.txStateDelta([
            .init(ordinal: 55, name: "remoteCwEpoch", value: .i64(71)),
            .init(ordinal: 56, name: "remoteCwActive", value: .bool(false)),
        ]))
        transmit.refresh()
        #expect(transmit.remoteCwLease.epoch == 72)
        // Microphone loss leaves independent CW alive; the operator's
        // all-content stop retires it synchronously.
        await transmit.stopEverythingHere(.microphoneLost)
        #expect(transmit.remoteCwLease.epoch == 72)
        await transmit.stopEverythingHere(.unkeyButton)
        #expect(transmit.remoteCwLease.epoch == nil)
        #expect(await settle(seconds: 30) { !transmit.ptt.keepaliveRunning })
        await transmit.sessionChanged(.idle, owner: 1)
    }

    // MARK: Pictures

    @Test("listening and keyed, the TX panel, transmit held elsewhere and the time-out, upright and sideways")
    func transmitShots() async throws {
        let (model, station) = try await connected(additions: [.remoteTx, .accessoryOperate])
        let transmit = model.main.transmit
        try await MainScreenShotTests.fill(station)
        #expect(await settle(seconds: 30) { model.main.slices.entries.count == 2 })
        let band = model.main.band
        band.endpointId = 1
        band.receive(.context(try #require(BandFlagShotTests.context())))
        // No amplifier or tuner at the Core: their rows greyed, not set up (I14).
        try await shoot("tx-panel-no-accessories-upright", sideways: false, txPanelOpen: true, model: model)
        await Self.fillTransmit(station)
        #expect(await settle(seconds: 30) { transmit.amp != nil })

        try await shoot("tx-listening-upright", sideways: false, model: model)
        try await shoot("tx-listening-sideways", sideways: true, model: model)
        try await shoot("tx-panel-upright", sideways: false, txPanelOpen: true, model: model)
        try await shoot("tx-panel-sideways", sideways: true, txPanelOpen: true, model: model)
        // A typed TX filter edge: the number pad over the TX panel (C1).
        transmit.openTxFilterPad(low: false)
        try await shoot("tx-panel-filter-pad-upright", sideways: false, txPanelOpen: true, model: model)
        transmit.closePad()

        transmit.tapPtt()
        #expect(await settle(seconds: 30) { transmit.ptt.state.isKeyed })
        await station.deliver(Self.txStateDelta([
            .init(ordinal: 0, name: "keyed", value: .bool(true)),
            .init(ordinal: 9, name: "forwardPowerWatts", value: .f64(67)),
            .init(ordinal: 11, name: "swr", value: .f64(1.3)),
            .init(ordinal: 13, name: "micLevelDb", value: .f64(-14)),
        ]))
        #expect(await settle(seconds: 30) { transmit.forwardWatts == 67 && transmit.txFilterHz != nil })
        try await shoot("tx-keyed-upright", sideways: false, model: model)
        try await shoot("tx-keyed-sideways", sideways: true, model: model)
        try await shoot("tx-keyed-panel-upright", sideways: false, txPanelOpen: true, model: model)

        await station.deliver(Self.txStateDelta([
            .init(ordinal: 0, name: "keyed", value: .bool(false)),
            .init(ordinal: 9, name: "forwardPowerWatts", value: .f64(0)),
            .init(ordinal: 15, name: "stopReason", value: .utf8("timeOut")),
            .init(ordinal: 16, name: "stopText", value: .utf8(Self.timeOutText)),
            .init(ordinal: 17, name: "stopSerial", value: .i64(1)),
            .init(ordinal: 28, name: "stopEpoch", value: .i64(1)),
        ]))
        #expect(await settle(seconds: 30) { transmit.ptt.state == .idle && transmit.ptt.stop != nil })
        try await shoot("tx-time-out-upright", sideways: false, model: model)

        transmit.dismissNotice()
        await station.deliver(Self.txStateDelta(Self.holder(Self.otherDeviceId, short: "MacBook", keyed: false)))
        #expect(await settle(seconds: 30) { transmit.ptt.state == .heldElsewhere(device: "MacBook", onAir: false) })
        try await shoot("tx-held-elsewhere-upright", sideways: false, model: model)
        await station.deliver(Self.txStateDelta(Self.holder(Self.otherDeviceId, short: "MacBook", keyed: true)))
        #expect(await settle(seconds: 30) { transmit.ptt.state == .heldElsewhere(device: "MacBook", onAir: true) })
        try await shoot("tx-held-elsewhere-on-air-upright", sideways: false, model: model)
        await model.disconnect()
    }

    // MARK: CW (R-CW-50)

    @Test("in CWU the TX panel shows Speed, Pitch, Break-in, Delay and the sidetone level, each writing its setting")
    func txPanelCwRows() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        await Self.fillTransmit(station)
        let catalogue = try #require(ModesTabBindingTests.catalogueJSON(ModesTabBindingTests.anan))
        await station.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(catalogue)),
            .init(ordinal: 1, name: "revision", value: .i64(2)),
        ])))
        #expect(await settle(seconds: 30) { model.main.catalogFeed.catalog != nil })
        let cwu = try #require(model.main.catalogFeed.catalog?.modes.first { $0.label == "CWU" })
        await station.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [
            .init(ordinal: 19, name: "monitorVolume", value: .f64(0.5)),
            .init(ordinal: 89, name: "cwKeyerSpeed", value: .i64(25)),
            .init(ordinal: 94, name: "cwBreakInMode", value: .i64(1)),
            .init(ordinal: 95, name: "cwBreakInDelayMs", value: .i64(300)),
            .init(ordinal: 98, name: "cwSidetone", value: .bool(true)),
        ])))
        await station.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 2, name: "dspMode", value: .enumeration(Int64(cwu.id))),
        ])))
        #expect(await settle(seconds: 30) { transmit.inCw && transmit.cwSpeedWpm == 25 && transmit.cwSettingsEditable })
        let window = try BandFlagShotTests.window(size: CGSize(width: 402, height: 1400))
        let wasOn = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        let host = UIHostingController(rootView: TxPanel(transmit: transmit, accessories: model.main.accessories,
                                                         micLevel: model.main.micLevel, modes: model.main.modes,
                                                         meters: nil, scrolls: false).preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
            SetupTypedEntryTests.setApplicationAccessibility(wasOn)
        }
        await ShotWait.laidOut(window)
        for label in ["CW speed", "CW pitch", "Break-in Off", "Break-in Semi", "Break-in QSK", "CW break-in delay",
                      "Sidetone", "Sidetone level"] {
            #expect(!AccessoryPagesTests.elements(labelled: label, in: window).isEmpty, "\(label)")
        }
        // Each row writes its own setting at the Core.
        transmit.setCwSpeed(18)
        let speed = await station.waitForMessage(within: .seconds(30)) { message in
            if case .propertyWrite(let write) = message {
                return write.key == "transmit" && write.properties.first?.name == "cwKeyerSpeed"
            }
            return false
        }
        guard case .propertyWrite(let write)? = speed else {
            Issue.record("no cwKeyerSpeed write reached the Core")
            return
        }
        #expect(write.properties.first?.value == .i64(18))
        #expect(!station.keyed)
        await model.disconnect()
    }

    @Test("QSK is greyed with the Core's reason, a later fallback is said once, and VOX, LEV, EQ and CFC grey in CW")
    func cwQskReasonAndNotUsedInCw() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        await Self.fillTransmit(station)
        let catalogue = try #require(ModesTabBindingTests.catalogueJSON(ModesTabBindingTests.anan))
        await station.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(catalogue)),
            .init(ordinal: 1, name: "revision", value: .i64(2)),
        ])))
        #expect(await settle(seconds: 30) { model.main.catalogFeed.catalog != nil })
        let cwu = try #require(model.main.catalogFeed.catalog?.modes.first { $0.label == "CWU" })
        // Voice first: nothing is greyed for CW.
        #expect(transmit.cwNotUsedReason == nil)
        #expect(TxPanel.voxReason(transmit) != TransmitModel.cwNotUsedText)
        await station.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [
            .init(ordinal: 19, name: "monitorVolume", value: .f64(0.5)),
            .init(ordinal: 89, name: "cwKeyerSpeed", value: .i64(25)),
            .init(ordinal: 94, name: "cwBreakInMode", value: .i64(2)),
            .init(ordinal: 95, name: "cwBreakInDelayMs", value: .i64(300)),
            .init(ordinal: 98, name: "cwSidetone", value: .bool(true)),
            .init(ordinal: 119, name: "cwQskUnavailableReason", value: .utf8("")),
        ])))
        await station.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 2, name: "dspMode", value: .enumeration(Int64(cwu.id))),
        ])))
        #expect(await settle(seconds: 30) { transmit.inCw && transmit.cwSettingsEditable })
        #expect(transmit.cwQskReason == nil)
        #expect(transmit.cwBreakInChoiceReason(TransmitModel.cwBreakInQsk) == nil)
        #expect(transmit.note == nil)
        // In CW: VOX, LEV, EQ and CFC do nothing, with the desktop's words.
        #expect(TransmitModel.cwNotUsedText == "Not used in CW: the radio makes the signal.")
        #expect(transmit.cwNotUsedReason == TransmitModel.cwNotUsedText)
        #expect(TxPanel.voxReason(transmit) == TransmitModel.cwNotUsedText)

        // The antenna changes at the Core: QSK falls back, said once.
        let antenna = "QSK needs the same antenna for receive and transmit."
        await station.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [
            .init(ordinal: 119, name: "cwQskUnavailableReason", value: .utf8(antenna)),
        ])))
        #expect(await settle(seconds: 30) { transmit.cwQskReason == antenna })
        #expect(transmit.note == antenna)
        #expect(transmit.cwBreakInChoiceReason(TransmitModel.cwBreakInQsk) == antenna)
        #expect(transmit.cwBreakInChoiceReason(TransmitModel.cwBreakInSemi) == nil)
        transmit.dismissNotice()

        let window = try BandFlagShotTests.window(size: CGSize(width: 402, height: 1600))
        let wasOn = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        let host = UIHostingController(rootView: TxPanel(transmit: transmit, accessories: model.main.accessories,
                                                         micLevel: model.main.micLevel, modes: model.main.modes,
                                                         meters: nil, scrolls: false).preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
            SetupTypedEntryTests.setApplicationAccessibility(wasOn)
        }
        await ShotWait.laidOut(window)
        // Greyed, never hidden: every control is still there, with the words.
        for label in ["Break-in QSK", "VOX", "Leveler", "EQ", "CFC", "QSK: " + antenna,
                      "VOX, LEV, EQ and CFC: " + TransmitModel.cwNotUsedText] {
            #expect(!AccessoryPagesTests.elements(labelled: label, in: window).isEmpty, "\(label)")
        }
        // QSK and VOX send nothing while greyed; Off still writes.
        transmit.setCwBreakInMode(TransmitModel.cwBreakInQsk)
        transmit.toggleVox()
        transmit.setCwBreakInMode(TransmitModel.cwBreakInOff)
        let write = await station.waitForMessage(within: .seconds(30)) { message in
            if case .propertyWrite(let write) = message {
                return write.key == "transmit"
                    && (write.properties.first?.name == "cwBreakInMode" || write.properties.first?.name == "voxEnabled")
            }
            return false
        }
        guard case .propertyWrite(let first)? = write else {
            Issue.record("no break-in write reached the Core")
            return
        }
        #expect(first.properties.first?.name == "cwBreakInMode")
        #expect(first.properties.first?.value == .i64(TransmitModel.cwBreakInOff))
        #expect(!station.keyed)
        await model.disconnect()
    }

    @Test("against a version 15 Core the CW settings are greyed with the update note and send nothing")
    func cwSettingsOnAVersion15Core() async throws {
        let outbox = SliceListTests.Outbox()
        let mirror = MirrorStore(send: { message in outbox.record(message) })
        mirror.apply(.hello(LinkMessage.Hello(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
        mirror.apply(.capabilities(LinkMessage.Capabilities(properties: [
            .init(name: "transmitSettingsVersion", value: .i64(15)),
            .init(name: "remoteTxVersion", value: .i64(2)),
            .init(name: "txPermitted", value: .bool(true)),
        ])))
        mirror.apply(.authResult(LinkMessage.AuthResult(accepted: true, reason: "", retryable: false)))
        mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: "transmit", className: "TransmitModel", properties: [
            .init(ordinal: 19, name: "monitorVolume", value: .f64(0.5)),
        ])))
        mirror.apply(.snapshotComplete)
        let slices = BandSlicesModel(store: mirror, commands: nil)
        let transmit = TransmitModel(mirror: mirror, commands: nil, slices: slices, subscriber: nil,
                                     platform: platform.platform)
        transmit.refresh()
        #expect(transmit.settingsVersion == 15)
        #expect(!transmit.cwSettingsEditable)
        #expect(transmit.cwSettingsReason == TransmitModel.cwSettingsNotTakenText)
        #expect(TransmitModel.cwSettingsNotTakenText
                == "This Core does not let this phone change the CW settings. Updating the Core may help.")
        transmit.setCwSpeed(20)
        transmit.setCwBreakInMode(TransmitModel.cwBreakInSemi)
        transmit.setCwBreakInDelay(200)
        transmit.toggleCwSidetone()
        transmit.setCwSidetoneLevel(0.3)
        transmit.setCwPitch(700)
        try? await Task.sleep(for: .milliseconds(200))
        #expect(!outbox.messages.contains { message in
            if case .propertyWrite = message { return true }
            if case .settingsWrite = message { return true }
            return false
        })
    }

    // MARK: The fake Core

    /// The app connected to a fake Core that lets it transmit, with an
    /// empty transmit state, and this phone's own device id set.
    private func connected(additions: FakeStation.Additions = [.remoteTx]) async throws -> (AppModel, FakeStation) {
        let suite = "TransmitScreenTests-\(UUID().uuidString)"
        let defaults = try #require(UserDefaults(suiteName: suite))
        let model = AppModel(displaySettings: BandDisplaySettingsStore(defaults: defaults),
                             platform: platform.platform)
        model.main.transmit.thisDeviceId = Self.thisDeviceId
        let station = try FakeStation(additions: additions)
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(key: "txState", className: "TransmitState",
                                                                    properties: Self.holder("", short: "", keyed: false)
                                                                        + [.init(ordinal: 3, name: "txSliceId", value: .i64(0)),
                                                                           .init(ordinal: 17, name: "stopSerial",
                                                                                 value: .i64(0))])))
        #expect(await settle(seconds: 30) { model.main.transmit.permitted && model.connection == .connected })
        return (model, station)
    }

    static func holder(_ id: String, short: String, keyed: Bool) -> [LinkMessage.PropertyEntry] {
        [
            .init(ordinal: 0, name: "keyed", value: .bool(keyed)),
            .init(ordinal: 18, name: "holderDeviceId", value: .utf8(id)),
            .init(ordinal: 19, name: "holderName", value: .utf8(short.isEmpty ? "" : short + " Pro")),
            .init(ordinal: 20, name: "holderShortName", value: .utf8(short)),
            .init(ordinal: 21, name: "holderKind", value: .utf8(id.isEmpty ? "" : "computer")),
            .init(ordinal: 22, name: "holderSource", value: .utf8(id.isEmpty ? "" : "device")),
            .init(ordinal: 24, name: "holderEpoch", value: .i64(id.isEmpty ? 2 : 1)),
        ]
    }

    static func txStateDelta(_ properties: [LinkMessage.PropertyEntry]) -> LinkMessage {
        .delta(LinkMessage.Delta(key: "txState", properties: properties))
    }

    /// The board's TX panel: 100 W, tune power 10, PROC on, a Power Genius
    /// operating and a Tuner Genius, and the TX filter 100 to 2900 Hz on
    /// slice A, the transmit slice.
    static func fillTransmit(_ station: FakeStation) async {
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(key: "transmit", className: "TransmitModel",
                                                                    properties: [
            .init(ordinal: 2, name: "power", value: .i64(100)),
            .init(ordinal: 4, name: "filterLow", value: .i64(100)),
            .init(ordinal: 5, name: "filterHigh", value: .i64(2900)),
            .init(ordinal: 23, name: "cpdrOn", value: .bool(true)),
            .init(ordinal: 18, name: "monEnabled", value: .bool(false)),
            .init(ordinal: 97, name: "voxEnabled", value: .bool(false)),
            .init(ordinal: 28, name: "tunePowerForTxBand", value: .i64(10)),
            .init(ordinal: 16, name: "voxThresholdDb", value: .i64(-40)),
            .init(ordinal: 17, name: "voxHangTimeMs", value: .i64(500)),
            .init(ordinal: 25, name: "amCarrierLevel", value: .i64(25)),
            .init(ordinal: 26, name: "dexpEnabled", value: .bool(false)),
            .init(ordinal: 37, name: "activeTxProfile", value: .utf8("Default")),
            .init(ordinal: 38, name: "txProfilesJson", value: .utf8("[\"AM\",\"Default\",\"Default DX\"]")),
        ])))
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(key: "amplifier", className: "AmplifierModel",
                                                                    properties: [
            .init(ordinal: 8, name: "present", value: .bool(true)),
            .init(ordinal: 11, name: "operate", value: .bool(true)),
        ])))
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(key: "tuner", className: "TunerModel",
                                                                    properties: [
            .init(ordinal: 16, name: "isPresent", value: .bool(true)),
            .init(ordinal: 11, name: "isOperate", value: .bool(true)),
        ])))
        await station.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 12, name: "txSlice", value: .bool(true)),
        ])))
    }

    nonisolated static func invoke(_ message: LinkMessage) -> LinkMessage.CommandInvoke? {
        if case .commandInvoke(let invoke) = message {
            return invoke
        }
        return nil
    }

    /// Everything the app sent before reaches the fake Core: the tasks
    /// the screen started run, the PTT's queue settles, then a fresh
    /// command goes on the same link and the Core receives it.
    static func barrier(_ model: AppModel, _ station: FakeStation) async {
        await Task { @MainActor in }.value
        await model.main.transmit.controller.settle()
        let verb = "test.barrier.\(UUID().uuidString)"
        let barrier = await model.commands.start(verb, arguments: [], copies: 1, timeout: .seconds(1))
        await barrier.sent()
        #expect(await station.waitForMessage { invoke($0)?.verb == verb } != nil)
    }

    static func keepalives(_ station: FakeStation) -> Int {
        station.messages.compactMap(invoke).filter { $0.verb == "tx.keepalive" }.count
    }

    private func settle(seconds: Double, _ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(50))
        }
        return condition()
    }

    private func shoot(_ name: String, sideways: Bool, txPanelOpen: Bool = false, model: AppModel) async throws {
        let size = sideways ? CGSize(width: 874, height: 402) : CGSize(width: 402, height: 874)
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: CGPoint(x: 0, y: sideways ? 120 : 0), size: size)
        window.windowLevel = .alert + 1
        let root = TransmitShotRoot(model: model, txPanelOpen: txPanelOpen).preferredColorScheme(.dark)
        let host = ShotHosting.host(root)
        if sideways {
            host.additionalSafeAreaInsets = UIEdgeInsets(top: 0, left: 62, bottom: 21, right: 62)
        }
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let bandDraw = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        let band = model.main.band
        BandFlagShotTests.feed(band, width: bandDraw.requestedPixels, lines: Int(size.height * 3))
        try await ShotWait.requireBandShown(band, in: window, after: bandDraw)
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        if let directory = ProcessInfo.processInfo.environment["NEREUS_MAIN_SHOTS"], !directory.isEmpty,
           let data = image.pngData() {
            let url = URL(fileURLWithPath: directory).appendingPathComponent("\(name).png")
            try data.write(to: url)
            print("Wrote \(url.path)")
        }
    }
}

/// The app's root as `RootView` lays it out, with the TX panel open or not.
private struct TransmitShotRoot: View {
    @ObservedObject var model: AppModel
    let txPanelOpen: Bool

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, txPanelOpen: txPanelOpen)
                TabBar(selection: .constant(.panadapter), sideways: proxy.size.width > proxy.size.height)
            }
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
