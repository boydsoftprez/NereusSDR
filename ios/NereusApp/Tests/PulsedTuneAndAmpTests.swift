// NereusSDR for iOS: pulsed TUNE and the AMP button against a Core: what they show, what they send and why they cannot change
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import Testing

/// Setup > Transmit > Power's Pulsed tune rows (`pulsedTuneVersion`) and the
/// TX panel's AMP button (`outputPinsVersion`).
@Suite("Pulsed TUNE and AMP", .serialized)
@MainActor
struct PulsedTuneAndAmpTests {
    @Test("the line says what one pulse takes and whether it fits; one that just fills its time fits")
    func fit() {
        let start = PulsedTune()
        #expect(start.steadyReason == nil)
        #expect(start.figures == "One pulse takes 43.00 ms (25.00 ms on, 18 ms of ramps) of the 100.00 ms it has.")
        #expect(PulsedTune(on: true, rate: 10, onPercent: 82, rampMs: 9).steadyReason == nil)
        #expect(PulsedTune(on: true, rate: 10, onPercent: 83, rampMs: 9).steadyReason == PulsedTune.doesNotFitText)
        #expect(PulsedTune(on: true, rate: 50, onPercent: 25, rampMs: 9).steadyReason == PulsedTune.doesNotFitText)
    }

    @Test("an on time under what the radio needs to read its SWR says so, with the radio's own number")
    func tooShort() {
        let words = "The on time is too short. This radio needs 8 ms to read the SWR, so TUNE sends a steady carrier."
        #expect(PulsedTune(on: true, rate: 10, onPercent: 7, minOnMs: 8).steadyReason == words)
        #expect(PulsedTune(on: true, rate: 10, onPercent: 8, minOnMs: 8).steadyReason == nil)
        #expect(PulsedTune(on: true, rate: 10, onPercent: 4, minOnMs: 4).steadyReason == nil)
        // 1000 / 15 x 12 % is a hair under 8 ms as the Core counts it.
        #expect(PulsedTune(on: true, rate: 15, onPercent: 12, minOnMs: 8).steadyReason == words)
        // Not fitting comes first, as on the desktop; no radio asks for nothing.
        #expect(PulsedTune(on: true, rate: 50, onPercent: 30, minOnMs: 8).steadyReason == PulsedTune.doesNotFitText)
        #expect(PulsedTune(on: true, rate: 10, onPercent: 1).steadyReason == nil)
    }

    @Test("the option and its numbers follow the Core, are held to their ranges and are written one by one")
    func option() async throws {
        let (model, station) = try await connected([PulsedTune.capability: .int(1)])
        let transmit = model.main.transmit
        await station.deliver(.delta(.init(key: "transmit", properties: [
            .init(ordinal: 122, name: "pulsedTune", value: .bool(false)),
            .init(ordinal: 123, name: "pulsedTuneRate", value: .i64(20)),
            .init(ordinal: 124, name: "pulsedTuneOnPercent", value: .i64(40)),
            .init(ordinal: 125, name: "pulsedTuneRampMs", value: .i64(5)),
            .init(ordinal: 126, name: "tunePulsing", value: .bool(false)),
        ])))
        #expect(await settle {
            transmit.pulsedTuneReason == nil && transmit.pulsedTune == PulsedTune(rate: 20, onPercent: 40, rampMs: 5)
        })
        transmit.setPulsedTune(true)
        #expect(await written(station, "pulsedTune") == .bool(true))
        transmit.setPulsedTune(.rate, 60)
        #expect(await written(station, "pulsedTuneRate") == .i64(50))
        transmit.setPulsedTune(.onPercent, 0)
        #expect(await written(station, "pulsedTuneOnPercent") == .i64(1))
        transmit.setPulsedTune(.rampMs, 12)
        #expect(await written(station, "pulsedTuneRampMs") == .i64(12))
        await station.deliver(.delta(.init(key: "transmit", properties: [
            .init(ordinal: 126, name: "tunePulsing", value: .bool(true)),
            .init(ordinal: 127, name: "pulsedTuneMinOnMs", value: .i64(8)),
        ])))
        #expect(await settle { transmit.tunePulsing && transmit.pulsedTune.minOnMs == 8 })
        #expect(PulsedTune.tuneLabel(tuning: true, pulsing: transmit.tunePulsing) == "PULSING...")
        #expect(PulsedTune.tuneLabel(tuning: false, pulsing: transmit.tunePulsing) == "TUNE")
        // The Core turns this TUNE steady while it is on.
        await station.deliver(.delta(.init(key: "transmit", properties: [
            .init(ordinal: 126, name: "tunePulsing", value: .bool(false)),
        ])))
        #expect(await settle { !transmit.tunePulsing })
        #expect(PulsedTune.tuneLabel(tuning: true, pulsing: transmit.tunePulsing) == "TUNE")
        await model.disconnect()
    }

    @Test("a Core without them greys both with the reason and is sent nothing")
    func olderCore() async throws {
        let (model, station) = try await connected([:])
        let transmit = model.main.transmit
        #expect(await settle {
            transmit.pulsedTuneReason == PulsedTune.olderCoreText
                && transmit.ampPinsReason == TransmitModel.ampPinsOlderCoreText
        })
        transmit.setPulsedTune(true)
        transmit.setPulsedTune(.rate, 20)
        transmit.toggleAmpPins()
        await TransmitScreenTests.barrier(model, station)
        let sent = station.messages.contains { (message: LinkMessage) -> Bool in
            if case .propertyWrite(let write) = message {
                return write.properties.contains { $0.name.hasPrefix("pulsedTune") }
            }
            return TransmitScreenTests.invoke(message)?.verb == TransmitModel.ampVerb
        }
        #expect(!sent)
        await model.disconnect()
    }

    @Test("AMP waits for a ticked pin, asks the Core, shows the Core's state and waits while the radio is on the air")
    func amp() async throws {
        let (model, station) = try await connected([TransmitModel.ampCapability: .int(1)])
        let transmit = model.main.transmit
        #expect(await settle { transmit.ampPinsReason == TransmitModel.ampPinsNoneText })
        await radio(station, [("outputAmpInUse", true), ("outputAmpOn", false)])
        #expect(await settle { transmit.ampPinsReason == nil && !transmit.ampPinsOn })
        transmit.toggleAmpPins()
        let asked = await station.waitForMessage(within: .seconds(30)) {
            TransmitScreenTests.invoke($0)?.verb == "setOutputAmp"
        }
        #expect(asked.flatMap(TransmitScreenTests.invoke)?.args
                == [LinkMessage.PropertyEntry(name: "on", value: .bool(true))])
        // The Core's state, not the press.
        #expect(!transmit.ampPinsOn)
        await radio(station, [("outputAmpOn", true)])
        #expect(await settle { transmit.ampPinsOn })
        await radio(station, [("transmitting", true)])
        #expect(await settle { transmit.ampPinsReason == TransmitModel.onAirText })
        #expect(transmit.ampPinsOn)
        // Still amber while it waits.
        let amp = PanelButton(label: "AMP", lit: true, style: .amber, disabled: true, litWhileDisabled: true, action: {})
        let tune = PanelButton(label: "TUNE", lit: true, style: .red, disabled: true, action: {})
        #expect(amp.look == .litAmber && tune.look == .raised)
        await model.disconnect()
    }

    @Test("AMP waits for the whole of a PA gain calibration, between its keys too, and not for its keep question")
    func ampDuringCalibration() async throws {
        let (model, station) = try await connected([TransmitModel.ampCapability: .int(1)])
        let transmit = model.main.transmit
        await radio(station, [("outputAmpInUse", true), ("outputAmpOn", false)])
        #expect(await settle { transmit.ampPinsReason == nil })
        #expect(TransmitModel.ampPinsCalibratingText
                == "PA gain calibration keeps the amplifier pins off. AMP comes back when it ends.")
        for state in ["awaitSteps", "stepsKeying", "awaitFull", "fullKeying"] {
            await calibration(station, state)
            #expect(await settle { transmit.ampPinsReason == TransmitModel.ampPinsCalibratingText }, "\(state)")
            #expect(notes(transmit, about: TransmitModel.ampPinsText, reason: TransmitModel.ampPinsCalibratingText))
            // A change between two states proves each: AMP is free in between.
            await calibration(station, "askKeep")
            #expect(await settle { transmit.ampPinsReason == nil }, "after \(state)")
        }
        await calibration(station, "awaitSteps")
        #expect(await settle { transmit.ampPinsReason != nil })
        transmit.toggleAmpPins()
        await TransmitScreenTests.barrier(model, station)
        #expect(!station.messages.contains { TransmitScreenTests.invoke($0)?.verb == TransmitModel.ampVerb })
        // Its carrier is the calibration's, so the calibration is the reason.
        await radio(station, [("transmitting", true)])
        #expect(await settle { transmit.coreOnAir })
        #expect(transmit.ampPinsReason == TransmitModel.ampPinsCalibratingText)
        await radio(station, [("transmitting", false)])
        // The device running it holds transmit: still the calibration's words,
        // and then the holder's.
        let held = "Shack PC has the transmitter."
        await ModesTabBindingTests.deliverCapabilities(station, model: model, [
            "txPermitted": .bool(false), "txRefusalCode": .utf8("otherDeviceHolds"), "txRefusalReason": .utf8(held),
        ])
        #expect(await settle { !transmit.permitted && transmit.permission?.reason == held })
        #expect(transmit.ampPinsReason == TransmitModel.ampPinsCalibratingText)
        await calibration(station, "done")
        #expect(await settle { transmit.ampPinsReason == held })
        await ModesTabBindingTests.deliverCapabilities(station, model: model, ["txPermitted": .bool(true)])
        #expect(await settle { !transmit.coreOnAir && transmit.ampPinsReason == nil })
        await model.disconnect()
    }

    @Test("AMP says what it is for with the pins there, and only its reason without a radio or without pins")
    func ampNotes() async throws {
        let (model, station) = try await connected([TransmitModel.ampCapability: .int(1)])
        let transmit = model.main.transmit
        await radio(station, [("outputAmpInUse", true), ("outputAmpOn", true)])
        #expect(await settle { transmit.ampPinsReason == nil && transmit.ampPinsOn })
        #expect(notes(transmit, about: TransmitModel.ampPinsText, reason: nil))
        await radio(station, [("transmitting", true)])
        #expect(await settle { notes(transmit, about: TransmitModel.ampPinsText, reason: TransmitModel.onAirText) })
        await radio(station, [("transmitting", false)])
        // The radio drops while AMP is on.
        await ModesTabBindingTests.deliverCapabilities(station, model: model, ["radioConnected": .bool(false)])
        #expect(await settle { notes(transmit, about: nil, reason: TransmitModel.ampPinsNoRadioText) })
        transmit.toggleAmpPins()
        await TransmitScreenTests.barrier(model, station)
        #expect(!station.messages.contains { TransmitScreenTests.invoke($0)?.verb == TransmitModel.ampVerb })
        // Another radio, with no pins to tick.
        await ModesTabBindingTests.deliverCapabilities(station, model: model, ["radioConnected": .bool(true)])
        let json = try #require(ModesTabBindingTests.catalogueJSON(
            ModesTabBindingTests.anan, board: ["outputPins": false], removing: [], removingFromBoard: []))
        await station.deliver(.delta(.init(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(json)), .init(ordinal: 1, name: "revision", value: .i64(2)),
        ])))
        await radio(station, [("outputAmpInUse", false), ("outputAmpOn", false)])
        #expect(await settle { notes(transmit, about: nil, reason: TransmitModel.ampPinsAbsentText) })
        await model.disconnect()
    }

    // MARK: Inside

    private func notes(_ transmit: TransmitModel, about: String?, reason: String?) -> Bool {
        transmit.ampPinsNotes.about == about && transmit.ampPinsNotes.reason == reason
    }

    private func connected(_ capabilities: [String: MirrorValue]) async throws -> (AppModel, FakeStation) {
        let station = try FakeStation(additions: [.remoteTx])
        let defaults = try #require(UserDefaults(suiteName: "PulsedTuneAndAmpTests"))
        let model = AppModel(displaySettings: BandDisplaySettingsStore(defaults: defaults))
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        #expect(await settle { model.connection == .connected && model.mirror.isSnapshotComplete })
        if !capabilities.isEmpty {
            await ModesTabBindingTests.deliverCapabilities(station, model: model, capabilities)
        }
        await TransmitScreenTests.fillTransmit(station)
        return (model, station)
    }

    private func radio(_ station: FakeStation, _ values: [(String, Bool)]) async {
        await station.deliver(.delta(.init(key: "radio", properties: values.map {
            .init(name: $0.0, value: .bool($0.1))
        })))
    }

    private func calibration(_ station: FakeStation, _ state: String) async {
        await station.deliver(.delta(.init(key: "radio", properties: [
            .init(name: "paGainCalibration", value: .utf8(#"{"state":"\#(state)"}"#)),
        ])))
    }

    /// What the app wrote to one of `transmit`'s properties, once it reaches the Core.
    private func written(_ station: FakeStation, _ property: String) async -> LinkMessage.PropertyValue? {
        let message = await station.waitForMessage(within: .seconds(30)) {
            guard case .propertyWrite(let write) = $0, write.key == "transmit" else {
                return false
            }
            return write.properties.contains { $0.name == property }
        }
        guard case .propertyWrite(let write)? = message else {
            return nil
        }
        return write.properties.first { $0.name == property }?.value
    }

    private func settle(seconds: Double = 30, _ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(5))
        }
        return condition()
    }
}
