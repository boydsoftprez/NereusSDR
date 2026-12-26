// NereusSDR for iOS: each band's RF Power and Tune limit against a Core: the mark, the number, the choices, the request and why it cannot change
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
@testable import NereusSDR
import Testing

/// The TX panel's Limit row and Setup > Transmit > Power's Power Limits: the
/// Core's two maps, the transmit band's limit on each slider,
/// `setPowerLimit`, a refusal's words, and a Core without them.
@Suite("Power limits", .serialized)
@MainActor
struct PowerLimitsTests {
    /// 100 steps of 1, as every radio but the Hermes Lite 2.
    private static let plain = StationCatalog.TransmitRange(min: 0, max: 100, step: 1)
    /// The Hermes Lite 2's RF Power: 0 to 90 in steps of 6, shown in dB.
    private static let decibels = StationCatalog.TransmitRange(
        min: 0, max: 90, step: 6, shown: .init(min: -7.5, max: 0, decimals: 1, unit: "dB"))

    @Test("the choices are the slider's tenths on its own steps, with the limit in force; the top is Off")
    func choices() {
        #expect(PowerLimits.choices(on: Self.plain, current: 100) == [90, 80, 70, 60, 50, 40, 30, 20, 10])
        #expect(PowerLimits.choices(on: Self.plain, current: 55) == [90, 80, 70, 60, 55, 50, 40, 30, 20, 10])
        #expect(PowerLimits.choices(on: Self.decibels, current: 100).allSatisfy { $0 % 6 == 0 && $0 < 90 })
        #expect(PowerLimits.text(100, on: Self.plain) == "Off" && PowerLimits.text(40, on: Self.plain) == "40")
        // At or above a Hermes Lite 2 slider's top is no limit.
        #expect(PowerLimits.text(90, on: Self.decibels) == "Off")
        #expect(PowerLimits.text(48, on: Self.decibels) == "-3.5 dB")
        #expect(PowerLimits.value(typed: -3.5, on: Self.decibels) == 48)
        #expect(PowerLimits.value(typed: 37, on: Self.plain) == 37)
    }

    @Test("the maps read by band, one the Core leaves out is off, and a change leaves the other bands alone")
    func maps() {
        let limits = PowerLimits(rfPower: #"{"20m":40,"40m":100}"#, tune: "not json")
        #expect(limits.limit(.rfPower, "20m") == 40 && limits.limit(.rfPower, "40m") == 100)
        #expect(limits.limit(.rfPower, "6m") == PowerLimits.off && limits.limit(.tune, "20m") == PowerLimits.off)
        let changed = PowerLimits(rfPower: limits.json(.rfPower, "6m", 25))
        #expect(changed.limit(.rfPower, "6m") == 25 && changed.limit(.rfPower, "20m") == 40)
    }

    @Test("the transmit band's limit marks its slider, and a pick asks the Core for that slider and band")
    func onTheTransmitBand() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        // The stand-in Core starts on 20 m, so the band is known before the
        // limits come: wait for the limit itself.
        #expect(await settle { transmit.limitInForce(.rfPower) == 40 })
        #expect(transmit.powerLimitRowReason == nil && transmit.powerLimitBand == "20m")
        #expect(transmit.limitInForce(.tune) == nil)
        transmit.setPowerLimit(.tune, band: "20m", 30)
        #expect(await asked(station, band: "20m") == ["tune", "20m", "30"])
        // Shown at the touch.
        #expect(transmit.limitInForce(.tune) == 30)
        // Setup's row for a band that is not the transmit band; the top is Off.
        transmit.setPowerLimit(.rfPower, band: "6m", 100)
        #expect(await asked(station, band: "6m") == ["rfPower", "6m", "100"])
        #expect(transmit.limitInForce(.rfPower) == 40)
        await model.disconnect()
    }

    @Test("RF Power has no mark while TUNE sends Setup's fixed power")
    func fixedTunePower() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        #expect(await settle { transmit.limitInForce(.rfPower) == 40 })
        await station.deliver(.delta(.init(key: "transmit", properties: [
            .init(name: "tuneDrivePowerSource", value: .enumeration(2)), .init(name: "tune", value: .bool(true)),
        ])))
        #expect(await settle { transmit.coreTune && transmit.limitInForce(.rfPower) == nil })
        await model.disconnect()
    }

    @Test("a PA gain calibration greys the Tune limit with the reason, on every band, and leaves RF Power's")
    func duringCalibration() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        #expect(await settle { transmit.powerLimitsReason(.tune) == nil && transmit.limitInForce(.rfPower) == 40 })
        await station.deliver(.delta(.init(key: "transmit", properties: [
            .init(ordinal: 121, name: "limitTunePowerByBandJson", value: .utf8(#"{"20m":55}"#)),
        ])))
        #expect(await settle { transmit.limitInForce(.tune) == 55 })
        await calibration(station, "awaitSteps")
        #expect(await settle { transmit.powerLimitsReason(.tune) == PowerLimits.calibratingText })
        #expect(transmit.powerLimitsReason(.rfPower) == nil && transmit.limitInForce(.tune) == 55)
        transmit.setPowerLimit(.tune, band: "20m", 30)
        transmit.setPowerLimit(.rfPower, band: "6m", 50)
        #expect(await asked(station, band: "6m") == ["rfPower", "6m", "50"])
        let sliders = station.messages.compactMap(TransmitScreenTests.invoke).filter { $0.verb == PowerLimits.verb }
            .compactMap(\.args.first?.value)
        #expect(sliders == [.utf8("rfPower")])
        // While it keys, it sets the tune power itself: no mark.
        await calibration(station, "stepsKeying")
        #expect(await settle { transmit.limitInForce(.tune) == nil })
        // Only its question is open: the Core takes a Tune limit again.
        await calibration(station, "askKeep")
        #expect(await settle { transmit.powerLimitsReason(.tune) == nil && transmit.limitInForce(.tune) == 55 })
        await calibration(station, "done")
        #expect(await settle { transmit.powerLimitsReason(.tune) == nil && transmit.limitInForce(.tune) == 55 })
        await model.disconnect()
    }

    @Test("a refused limit goes back to the Core's and shows its words")
    func refused() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        #expect(await settle { transmit.powerLimitRowReason == nil })
        transmit.setPowerLimit(.tune, band: "20m", 30)
        let message = await station.waitForMessage(within: .seconds(30)) {
            TransmitScreenTests.invoke($0)?.verb == PowerLimits.verb
        }
        let id = try #require(message.flatMap(TransmitScreenTests.invoke)?.id)
        let words = "PA gain calibration is running. Set the Tune limit when it has finished."
        await station.deliver(.commandResult(.init(verb: PowerLimits.verb, id: id, accepted: false, reason: words,
                                                   affected: [])))
        #expect(await settle { transmit.powerLimitProblem == words && transmit.limitInForce(.tune) == nil })
        #expect(transmit.powerLimitProblemBand == "20m")
        await model.disconnect()
    }

    @Test("without transmit permission the Core refuses a limit and the tune power: the old numbers and its reason")
    func withoutPermission() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        #expect(await settle { transmit.limitInForce(.rfPower) == 40 && transmit.tunePower == 10 })
        let words = "Pair this device with the Core to transmit through it."
        transmit.setPowerLimit(.rfPower, band: "20m", 90)
        #expect(transmit.limitInForce(.rfPower) == 90)
        #expect(await refuse(station, PowerLimits.verb, words))
        // The TX panel shows `note`, Setup the band's own line.
        #expect(await settle { transmit.limitInForce(.rfPower) == 40 && transmit.note == words })
        #expect(transmit.powerLimitProblem == words && transmit.powerLimitProblemBand == "20m")
        let others = "Take transmit on this device first."
        transmit.setTunePower(80)
        #expect(await refuse(station, "setTunePowerForTxBand", others))
        #expect(await settle { transmit.tunePower == 10 && transmit.note == others })
        await model.disconnect()
    }

    @Test("a Core without power limits, and a band with none, grey the limits with the reason and send nothing")
    func whenItCannotChange() async throws {
        let (model, station) = try await connected(version: nil)
        let transmit = model.main.transmit
        #expect(await settle { transmit.powerLimitsReason == PowerLimits.olderCoreText })
        #expect(PowerLimits.olderCoreText
                == "This Core cannot set power limits for this app. Update the Core to use them.")
        transmit.setPowerLimit(.rfPower, band: "20m", 30)
        await TransmitScreenTests.barrier(model, station)
        #expect(!station.messages.contains { TransmitScreenTests.invoke($0)?.verb == PowerLimits.verb })
        await ModesTabBindingTests.deliverCapabilities(station, model: model, [PowerLimits.capability: .int(1)])
        // 49 m, a broadcast band.
        await station.deliver(.delta(.init(key: "slice:0", properties: [
            .init(ordinal: 14, name: "band", value: .enumeration(17)),
        ])))
        #expect(await settle {
            transmit.powerLimitsReason == nil && transmit.powerLimitRowReason?.hasPrefix("There is no limit for ") == true
        })
        await model.disconnect()
    }

    // MARK: Inside

    private func refuse(_ station: FakeStation, _ verb: String, _ words: String) async -> Bool {
        let message = await station.waitForMessage(within: .seconds(30)) { TransmitScreenTests.invoke($0)?.verb == verb }
        guard let id = message.flatMap(TransmitScreenTests.invoke)?.id else {
            return false
        }
        await station.deliver(.commandResult(.init(verb: verb, id: id, accepted: false, reason: words, affected: [])))
        return true
    }

    private func calibration(_ station: FakeStation, _ state: String) async {
        await station.deliver(.delta(.init(key: "radio", properties: [
            .init(name: "paGainCalibration", value: .utf8(#"{"state":"\#(state)"}"#)),
        ])))
    }

    /// A Core on 20 m with RF Power held to 40 there.
    private func connected(version: Int64? = 1) async throws -> (AppModel, FakeStation) {
        let station = try FakeStation(additions: [.remoteTx])
        let defaults = try #require(UserDefaults(suiteName: "PowerLimitsTests"))
        let model = AppModel(displaySettings: BandDisplaySettingsStore(defaults: defaults))
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        #expect(await settle { model.connection == .connected && model.mirror.isSnapshotComplete })
        if let version {
            await ModesTabBindingTests.deliverCapabilities(station, model: model, [PowerLimits.capability: .int(version)])
        }
        await TransmitScreenTests.fillTransmit(station)
        if version != nil {
            await station.deliver(.delta(.init(key: "transmit", properties: [
                .init(ordinal: 120, name: "limitPowerByBandJson", value: .utf8(#"{"20m":40,"6m":60}"#)),
                .init(ordinal: 121, name: "limitTunePowerByBandJson", value: .utf8(#"{"20m":100}"#)),
            ])))
        }
        await station.deliver(.delta(.init(key: "slice:0", properties: [
            .init(ordinal: 14, name: "band", value: .enumeration(5)),
        ])))
        return (model, station)
    }

    /// `setPowerLimit`'s slider, band and watts for `band`, once it reaches the Core.
    private func asked(_ station: FakeStation, band: String) async -> [String]? {
        let message = await station.waitForMessage(within: .seconds(30)) {
            guard let invoke = TransmitScreenTests.invoke($0), invoke.verb == PowerLimits.verb else {
                return false
            }
            return invoke.args.contains { $0.name == "band" && $0.value == .utf8(band) }
        }
        return message.flatMap(TransmitScreenTests.invoke)?.args.map { argument in
            switch argument.value {
            case .utf8(let text): return text
            case .i64(let number): return String(number)
            default: return "?"
            }
        }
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
