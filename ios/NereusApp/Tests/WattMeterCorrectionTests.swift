// NereusSDR for iOS: the watt meter's correction for each band against a Core: the numbers, the reset and why they cannot change
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import Testing

/// Setup > PA > Watt Meter: a band's number is the Core's setting for the
/// connected radio, held within 0.50 to 2.00; a band with none reads the
/// radio's starting number from the catalogue while those stand, else 1.00;
/// Reset to defaults takes the numbers away and says when the Core kept
/// one; a Core without them greys the page.
@Suite("Watt meter correction", .serialized)
@MainActor
struct WattMeterCorrectionTests {
    private static let mac = "AA:BB:CC:DD:EE:01"
    private static let base = "hardware/\(mac)/paCalibration/bandCorrection/"
    /// Made-up starting numbers, none a radio's own.
    private static let starting = ["160m": 0.87, "40m": 0.93]

    @Test("a band's number reads and writes the Core's setting, held to 0.50 to 2.00; one without has the radio's, then 1.00")
    func numbers() async throws {
        let (model, station) = try await connected()
        let watts = model.wattMeter
        await deliver(station, "20m", "0.96")
        #expect(await settle { watts.reason == nil && watts.shown("20m") == 0.96 })
        // The value in use, from which the row's pad and steps start.
        #expect(watts.shown("160m") == 0.87 && watts.shown("40m") == 0.93)
        watts.set("20m", 0.97)
        #expect(await written(station, "20m") == "0.97")
        watts.set("160m", 2.5)
        #expect(await written(station, "160m") == "2.00")
        await deliver(station, WattMeterCorrectionModel.startingValuesName, "False")
        #expect(await settle { watts.shown("40m") == 1.0 })
        await model.disconnect()
    }

    @Test("Reset to defaults removes each number and asks for the radio's starting ones")
    func reset() async throws {
        let (model, station) = try await connected()
        let watts = model.wattMeter
        await deliver(station, "20m", "0.96")
        await deliver(station, WattMeterCorrectionModel.startingValuesName, "False")
        #expect(await settle { watts.reason == nil && watts.shown("20m") == 0.96 && watts.shown("40m") == 1.0 })
        watts.reset()
        #expect(await removed(station, "20m"))
        await station.deliver(.settingsValue(.init(key: Self.base + "20m", origin: "", properties: [])))
        #expect(await written(station, WattMeterCorrectionModel.startingValuesName) == "True")
        await deliver(station, WattMeterCorrectionModel.startingValuesName, "True")
        #expect(await settle { watts.shown("20m") == 1.0 && watts.shown("40m") == 0.93 && watts.problem == nil })
        await model.disconnect()
    }

    @Test("Reset to defaults shows the Core's words for a number it kept, and the number stays")
    func resetRefused() async throws {
        let (model, station) = try await connected()
        let watts = model.wattMeter
        await deliver(station, "20m", "0.96")
        #expect(await settle { watts.reason == nil && watts.shown("20m") == 0.96 })
        watts.reset()
        #expect(await removed(station, "20m"))
        let key = Self.base + "20m"
        await station.deliver(.settingsReject(.init(key: key, properties: [.init(name: key, value: .utf8("0.96"))],
                                                    reason: "Not now.")))
        #expect(await settle { watts.problem == "Not now." && watts.shown("20m") == 0.96 })
        await model.disconnect()
    }

    @Test("a Core that does not say what the radio starts with greys the numbers until the bands have their own")
    func noStartingNumbers() async throws {
        let (model, station) = try await connected(starting: nil)
        let watts = model.wattMeter
        #expect(await settle { watts.reason == WattMeterCorrectionModel.olderCoreText })
        await deliver(station, WattMeterCorrectionModel.startingValuesName, "False")
        #expect(await settle { watts.reason == nil && watts.shown("160m") == 1.0 })
        await model.disconnect()
    }

    @Test("a Core without the correction, and one with no radio, grey the numbers with the reason and send nothing")
    func whenItCannotChange() async throws {
        let (model, station) = try await connected(version: nil)
        let watts = model.wattMeter
        #expect(await settle { watts.reason == WattMeterCorrectionModel.olderCoreText })
        let before = station.messages.count
        watts.set("20m", 0.9)
        watts.reset()
        try? await Task.sleep(for: .milliseconds(200))
        #expect(station.messages.count == before)
        await ModesTabBindingTests.deliverCapabilities(station, model: model, [
            WattMeterCorrectionModel.capability: .int(1), "radioConnected": .bool(false),
        ])
        #expect(await settle { watts.reason == WattMeterCorrectionModel.noRadioText })
        await model.disconnect()
    }

    // MARK: Inside

    private func connected(version: Int64? = 1,
                           starting: [String: Double]? = WattMeterCorrectionTests.starting) async throws -> (AppModel, FakeStation) {
        let station = try FakeStation()
        let defaults = try #require(UserDefaults(suiteName: "WattMeterCorrectionTests"))
        let model = AppModel(displaySettings: BandDisplaySettingsStore(defaults: defaults))
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        #expect(await settle { model.connection == .connected && model.mirror.isSnapshotComplete })
        var board: [String: Any] = [:]
        if let starting {
            board["wattMeterStartingValues"] = starting
        }
        let json = try #require(ModesTabBindingTests.catalogueJSON(
            ModesTabBindingTests.anan, board: board, removing: [],
            removingFromBoard: starting == nil ? ["wattMeterStartingValues"] : []))
        await station.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(json)),
            .init(ordinal: 1, name: "revision", value: .i64(2)),
        ])))
        #expect(await settle { model.main.catalogFeed.catalog?.board.wattMeterStartingValues == starting
            && model.main.catalogFeed.catalog != nil })
        var changes: [String: MirrorValue] = ["macAddress": .text(Self.mac), "radioConnected": .bool(true)]
        if let version {
            changes[WattMeterCorrectionModel.capability] = .int(version)
        }
        await ModesTabBindingTests.deliverCapabilities(station, model: model, changes)
        #expect(await settle { model.mirror.capabilities["macAddress"] == .text(Self.mac) })
        return (model, station)
    }

    private func deliver(_ station: FakeStation, _ name: String, _ value: String) async {
        await station.deliver(.settingsValue(LinkMessage.SettingsValue(key: Self.base + name, origin: "", properties: [
            .init(ordinal: 0, name: Self.base + name, value: .utf8(value)),
        ])))
    }

    /// The app asked the Core to take `name`'s number away.
    private func removed(_ station: FakeStation, _ name: String) async -> Bool {
        let key = Self.base + name
        return await station.waitForMessage(within: .seconds(30)) {
            if case .settingsRemove(let remove) = $0 {
                return remove.key == key
            }
            return false
        } != nil
    }

    /// The value the app wrote to `name`, once it reaches the Core.
    private func written(_ station: FakeStation, _ name: String) async -> String? {
        let key = Self.base + name
        let message = await station.waitForMessage(within: .seconds(30)) {
            if case .settingsWrite(let write) = $0 {
                return write.key == key
            }
            return false
        }
        guard case .settingsWrite(let write)? = message, case .utf8(let value)? = write.properties.first?.value else {
            return nil
        }
        return value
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
