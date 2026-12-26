// NereusSDR for iOS: a debug build's stand-in Core for the release pictures, now or as an older one, with every value the changed screens read
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

#if DEBUG
import Foundation
import NereusLink
import NereusMirror

/// Beside ``UITestBand/argument``, with a state's name in ``environment``:
/// the Core `ReleaseTourUITests` takes the release's pictures against. To
/// add a screen's values, extend ``capabilities``, ``slice``,
/// ``objects(setup:)`` or ``settings``; to add a state, a case here.
/// The numbers are examples for the pictures, none a radio's own.
enum UITestReleaseTour: String, Sendable {
    /// A Core with everything this release's screens use.
    case current
    /// The same Core with no radio.
    case noRadio
    /// A PA gain calibration under way on the computer at the Core. As on a
    /// real Core, that computer holds transmit from the calibration's start
    /// to its end, so this device may not key.
    case calibrating
    /// Another device holds transmit, and nothing else is going on.
    case held
    /// A radio without output pins.
    case noPins
    /// A Core from before them: each control stays, greyed, with its reason.
    case older

    static let environment = "NEREUS_UITEST_TOUR"
    /// The folder holding the Core's Setup descriptions (`resources/setup`).
    static let setupEnvironment = "NEREUS_UITEST_TOUR_SETUP"
    private static let holder = "Shack PC"
    /// The Core's words to a device that asks for what the holder has.
    private static let heldText = holder + " has the transmitter."
    private static let mac = "AA:BB:CC:DD:EE:01"
    private static let correction = "hardware/\(mac)/paCalibration/bandCorrection/"

    init?(_ environment: [String: String]) {
        guard let state = environment[Self.environment].flatMap(Self.init(rawValue:)) else {
            return nil
        }
        self = state
    }

    /// Another device holds transmit.
    private var holds: Bool { self == .calibrating || self == .held }

    // MARK: What the Core sends

    @MainActor
    var capabilities: [LinkMessage.PropertyEntry] {
        var versions: [(String, Int64)] = [(BandSlicesModel.remoteTxCapability, holds ? 2 : 1),
                                           ("propertyResultVersion", 1),
                                           ("stationCatalogVersion", 1), ("setupDescriptionVersion", 31),
                                           ("transmitSettingsVersion", 9),
                                           ("radioHardwareVersion", 12), ("paProfileVersion", 1),
                                           ("recordStreamVersion", 2)]
        if holds {
            // It names who holds transmit, and lets this device take it.
            versions += [(TransmitTakeModel.holderCapability, TransmitTakeModel.holderVersion),
                         ("sessionHolderVersion", 1)]
        }
        if self != .older {
            versions += [("anfTuningVersion", 1), ("apfShapeVersion", 1), ("wattMeterCorrectionVersion", 1),
                         ("powerLimitsVersion", 1), ("pulsedTuneVersion", 1), ("outputPinsVersion", 1),
                         ("stationFreedvVersion", 2)]
        }
        var entries: [LinkMessage.PropertyEntry] = versions.map { .init(name: $0.0, value: .i64($0.1)) }
        entries.append(.init(name: "txPermitted", value: .bool(!holds)))
        if holds {
            entries += [.init(name: "txRefusalCode", value: .utf8("otherDeviceHolds")),
                        .init(name: "txRefusalReason", value: .utf8(Self.heldText)),
                        .init(name: "txRefusalFix", value: .utf8(TxRefusalInfo.takeTransmit))]
        }
        entries.append(.init(name: "radioConnected", value: .bool(self != .noRadio)))
        entries.append(.init(name: "macAddress", value: .utf8(self == .noRadio ? "" : Self.mac)))
        return entries
    }

    /// The catalogue for a radio that shows the RX1 preamp and cannot switch
    /// it, or as an older Core sends it: no reason, and no ANF settings.
    func catalogue(_ json: String) -> String {
        guard var root = Self.object(Data(json.utf8)), var board = root["board"] as? [String: Any] else {
            return json
        }
        board["rx1Preamp"] = true
        if self == .older {
            for key in ["rx1PreampReason", "outputPins", "wattMeterStartingValues"] {
                board.removeValue(forKey: key)
            }
            var reducers = root["noiseReduction"] as? [String: Any] ?? [:]
            reducers.removeValue(forKey: "anf")
            root["noiseReduction"] = reducers
        } else {
            board["rx1PreampReason"] = "This radio has no switchable RX1 preamp. Use the step attenuator instead."
            board["outputPins"] = self != .noPins
            var starting = Dictionary(uniqueKeysWithValues: PowerLimits.bands.map { ($0, 0.9) })
            starting["160m"] = 0.87
            board["wattMeterStartingValues"] = starting
        }
        root["board"] = board
        return Self.text(root) ?? json
    }

    /// Slice A in CW with the peak filter on.
    var slice: LinkMessage.Delta {
        var entries: [LinkMessage.PropertyEntry] = [
            .init(ordinal: 2, name: "dspMode", value: .enumeration(3)),
            .init(ordinal: 3, name: "filterLow", value: .i64(-850)),
            .init(ordinal: 4, name: "filterHigh", value: .i64(-350)),
            .init(ordinal: 59, name: "activeNr", value: .enumeration(0)),
            .init(ordinal: 60, name: "nnrModelSlot", value: .i64(2)),
            .init(ordinal: 61, name: "nnrMaskFloorDb", value: .f64(-24)),
            .init(ordinal: 62, name: "nnrPosition", value: .enumeration(0)),
            .init(ordinal: 63, name: "nnrAlpha", value: .f64(1)),
            .init(ordinal: 64, name: "nnrAlphaKneeDb", value: .f64(10)),
            .init(ordinal: 65, name: "nnrTauSeconds", value: .f64(2)),
            .init(ordinal: 66, name: "nnrMaxGainDb", value: .f64(12)),
            .init(ordinal: 67, name: "nnrAttackMs", value: .f64(10)),
            .init(ordinal: 68, name: "nnrReleaseMs", value: .f64(100)),
            .init(ordinal: 69, name: "nnrAvailable", value: .bool(true)),
            .init(ordinal: 72, name: "nnrStandardAvailable", value: .bool(true)),
            .init(ordinal: 73, name: "nnrPremiumAvailable", value: .bool(true)),
            .init(ordinal: 14, name: "band", value: .enumeration(5)),
            .init(ordinal: 121, name: "anfEnabled", value: .bool(true)),
            .init(ordinal: 130, name: "apfEnabled", value: .bool(true)),
            .init(ordinal: 131, name: "apfTuneHz", value: .i64(0)),
        ]
        if self != .older {
            entries += [
                .init(ordinal: 166, name: "nnrModel2Available", value: .bool(true)),
                .init(ordinal: 167, name: "nnrModel3Available", value: .bool(true)),
                .init(ordinal: 168, name: "anfTaps", value: .i64(64)),
                .init(ordinal: 169, name: "anfDelay", value: .i64(16)),
                .init(ordinal: 170, name: "anfGain", value: .f64(0.0001)),
                .init(ordinal: 171, name: "anfLeakage", value: .f64(0.1)),
                .init(ordinal: 172, name: "anfPosition", value: .enumeration(0)),
                .init(ordinal: 173, name: "apfType", value: .i64(0)),
                .init(ordinal: 174, name: "apfBandwidthHz", value: .i64(100)),
                .init(ordinal: 175, name: "apfGain", value: .i64(20)),
            ]
        }
        return .init(key: "slice:0", properties: entries)
    }

    /// The objects beside slice A: the front end, the spot sources, the PA
    /// profiles, the transmitter at rest and Setup's DSP and PA pages.
    func objects(setup folder: String?) -> [LinkMessage] {
        var spots: [LinkMessage.PropertyEntry] = []
        for source in ["dxCluster", "rbn", "pota", "pskReporter"] {
            spots.append(.init(name: "\(source)State", value: .utf8("off")))
            spots.append(.init(name: "\(source)Text", value: .utf8("")))
        }
        if self != .older {
            spots += [.init(name: "freedvReporterState", value: .utf8("connected")),
                      .init(name: "freedvReporterText", value: .utf8("")),
                      .init(name: "freedvReporterHidden", value: .bool(false))]
        }
        var messages: [LinkMessage] = [
            .objectCreate(transmit),
            // An output pin ticked for an amplifier; on the older Core, none told.
            .objectCreate(.init(key: "radio", className: "RadioModel", properties: self == .older ? [] : [
                .init(name: "outputAmpInUse", value: .bool(self == .current || self == .calibrating)),
                .init(name: "outputAmpOn", value: .bool(false)),
                .init(name: "paGainCalibration", value: .utf8(self == .calibrating ? #"{"state":"awaitSteps"}"# : "")),
            ])),
            .objectCreate(.init(key: "stepAtt", className: "StepAttenuatorFacade", properties: [
                .init(ordinal: 0, name: "enabled", value: .bool(true)),
                .init(ordinal: 1, name: "attenuationDb", value: .i64(6)),
                .init(ordinal: 2, name: "preampMode", value: .i64(1)),
                .init(ordinal: 3, name: "rx1Preamp", value: .bool(false)),
                .init(ordinal: 4, name: "autoAttEnabled", value: .bool(false)),
                .init(ordinal: 9, name: "minDb", value: .i64(0)),
                .init(ordinal: 10, name: "maxDb", value: .i64(31)),
            ])),
            .objectCreate(.init(key: "spotSources", className: "SpotSourceHost", properties: spots)),
            .objectCreate(.init(key: "paProfiles", className: "PaProfilesFacade", properties: [
                .init(ordinal: 0, name: "json", value: .utf8(Self.paProfiles)),
                .init(ordinal: 1, name: "revision", value: .i64(1)),
            ])),
            .objectCreate(.init(key: "txState", className: "TransmitState", properties: transmitState)),
        ]
        guard let folder else {
            return messages
        }
        var fields: [LinkMessage.SchemaField] = [.init(ordinal: 0, name: "revision", kind: .i64)]
        var pages: [LinkMessage.PropertyEntry] = [.init(ordinal: 0, name: "revision", value: .i64(1))]
        // The versions the Core sends a phone at description 31.
        let versions: [(id: String, version: Int)] = [("dsp", 22), ("pa", 20), ("transmit", 15)]
        for (id, version) in versions {
            guard let json = Self.description(folder + "/\(id).json", version: version) else {
                continue
            }
            let ordinal = UInt16(fields.count)
            fields.append(.init(ordinal: ordinal, name: id, kind: .utf8))
            pages.append(.init(ordinal: ordinal, name: id, value: .utf8(json)))
        }
        messages.append(.schema(.init(className: "SetupDescription", fields: fields)))
        messages.append(.objectCreate(.init(key: "setup", className: "SetupDescription", properties: pages)))
        return messages
    }

    /// The transmitter at rest, and who holds it.
    private var transmitState: [LinkMessage.PropertyEntry] {
        var entries: [LinkMessage.PropertyEntry] = [
            .init(name: "keyed", value: .bool(false)), .init(name: "tuning", value: .bool(false)),
            .init(name: "twoTone", value: .bool(false)), .init(name: "txEnding", value: .bool(false)),
        ]
        if holds {
            entries += [.init(name: "holderDeviceId", value: .utf8("station")),
                        .init(name: "holderName", value: .utf8(Self.holder)),
                        .init(name: "holderShortName", value: .utf8(Self.holder)),
                        .init(name: "holderKind", value: .utf8("station")),
                        .init(name: "holderSource", value: .utf8("device")),
                        .init(name: "holderEpoch", value: .i64(1))]
        }
        return entries
    }

    /// The transmit settings: RF Power at 80, past the 20 m limit of 40, and
    /// the Core's limits.
    var transmit: LinkMessage.ObjectCreate {
        var entries: [LinkMessage.PropertyEntry] = [
            .init(ordinal: 2, name: "power", value: .i64(80)),
            .init(ordinal: 4, name: "filterLow", value: .i64(100)),
            .init(ordinal: 5, name: "filterHigh", value: .i64(2900)),
            .init(ordinal: 28, name: "tunePowerForTxBand", value: .i64(20)),
            .init(name: "tuneDrivePowerSource", value: .enumeration(1)),
        ]
        if self != .older {
            entries.append(.init(ordinal: 120, name: "limitPowerByBandJson", value: .utf8(Self.limits(["20m": 40]))))
            entries.append(.init(ordinal: 121, name: "limitTunePowerByBandJson", value: .utf8(Self.limits(["20m": 55]))))
            entries += [.init(ordinal: 122, name: "pulsedTune", value: .bool(false)),
                        .init(ordinal: 123, name: "pulsedTuneRate", value: .i64(10)),
                        .init(ordinal: 124, name: "pulsedTuneOnPercent", value: .i64(25)),
                        .init(ordinal: 125, name: "pulsedTuneRampMs", value: .i64(9)),
                        .init(ordinal: 126, name: "tunePulsing", value: .bool(false)),
                        .init(ordinal: 127, name: "pulsedTuneMinOnMs", value: .i64(8))]
        }
        return .init(key: "transmit", className: "TransmitModel", properties: entries)
    }

    /// The Core's settings: a number of its own on 20 m, the radio's
    /// starting ones elsewhere.
    var settings: [LinkMessage.PropertyEntry] {
        self == .current ? [.init(name: Self.correction + "StartingValues", value: .utf8("True")),
                            .init(name: Self.correction + "20m", value: .utf8("0.96"))] : []
    }

    // MARK: What it answers

    /// The link up, each setting kept or removed as the Core does it, and
    /// each command accepted.
    @MainActor
    func link(_ app: AppModel) {
        let settings = app.settings
        let commands = app.commands
        let mirror = app.mirror
        // The transmitter's settings are its holder's: the Core refuses a limit.
        let refused = holds ? PowerLimits.verb : ""
        app.useBandFixtureCommandSender { [weak settings] message in
            switch message {
            case .settingsWrite(let write):
                Task { @MainActor in
                    settings?.handle(.message(.settingsValue(.init(key: write.key, origin: write.origin,
                                                                   properties: write.properties))))
                }
            case .settingsRemove(let remove):
                Task { @MainActor in
                    settings?.handle(.message(.settingsValue(.init(key: remove.key, origin: "", properties: []))))
                }
            case .commandInvoke(let invoke):
                let on = invoke.args.contains { $0.name == "on" && $0.value == .bool(true) }
                let tune = invoke.verb == "tx.tune"
                Task { @MainActor in
                    if invoke.verb == "setOutputAmp" {
                        mirror.apply(.delta(.init(key: "radio", properties: [.init(name: "outputAmpOn", value: .bool(on))])))
                    } else if tune {
                        // The pictures' TUNE pulses. Nothing here is a radio.
                        mirror.apply(.delta(.init(key: "transmit", properties: [
                            .init(name: "tune", value: .bool(on)), .init(name: "tunePulsing", value: .bool(on)),
                        ])))
                    }
                    let accepted = invoke.verb != refused
                    await commands.handle(.message(.commandResult(.init(
                        verb: invoke.verb, id: invoke.id, accepted: accepted,
                        reason: accepted ? "" : Self.heldText, affected: [],
                        values: tune && on ? [.init(name: "epoch", value: .i64(1))] : nil))))
                }
            default:
                throw LinkSendError.notConnected
            }
        }
        settings.handle(.stateChanged(.ready))
        settings.handle(.message(.authResult(.init(accepted: true, reason: "", retryable: false))))
        settings.handle(.message(.settingsSnapshot(.init(properties: self.settings))))
        Task { await commands.handle(.stateChanged(.ready)) }
    }

    // MARK: Inside

    /// One category as the Core sends it, from the repository's own file.
    private static func description(_ path: String, version: Int) -> String? {
        guard var root = FileManager.default.contents(atPath: path).flatMap({ object($0) }) else {
            return nil
        }
        root["version"] = version
        coverage(&root, version)
        root["pages"] = (root["pages"] as? [[String: Any]] ?? []).map { (page: [String: Any]) -> [String: Any] in
            var page = page
            coverage(&page, version)
            page["sections"] = (page["sections"] as? [[String: Any]] ?? []).map { (section: [String: Any]) -> [String: Any] in
                var section = section
                section["controls"] = (section["controls"] as? [[String: Any]] ?? []).map { (control: [String: Any]) -> [String: Any] in
                    var control = control
                    fill(&control)
                    if control["id"] as? String == "pa.gain.table", var gate = control["gate"] as? [String: Any] {
                        // Version 20's table changes on the air too.
                        gate.removeValue(forKey: "offAir")
                        control["gate"] = gate
                    }
                    return control
                }
                return section
            }
            return page
        }
        return text(root)
    }

    /// The Core's words on what a page leaves out, as it sends them at a
    /// version: `coverageV15` and `coverageV19` stay with the Core.
    private static func coverage(_ part: inout [String: Any], _ version: Int) {
        for newer in [15, 19] {
            guard let words = part.removeValue(forKey: "coverageV\(newer)") as? String, version >= newer else {
                continue
            }
            part["coverage"] = words.isEmpty ? nil : words
        }
    }

    /// A row as the Core fills it for a connected radio: the watt meter's
    /// ten points, a range and the live voltage.
    private static func fill(_ control: inout [String: Any]) {
        control.removeValue(forKey: "availableOn")
        if control.removeValue(forKey: "rangeSource") != nil {
            let point = (control["id"] as? String)?.components(separatedBy: "calPoint").dropFirst().first.flatMap(Int.init)
            control["min"] = 0
            control["max"] = point == nil ? 31 : 120
            control["step"] = point == nil ? 1 : 0.1
            if let point {
                control["label"] = "\(point * 10) W"
                control["decimals"] = 1
                control["default"] = Double(point * 10)
                control["boardClass"] = 1
            }
        }
        if control.removeValue(forKey: "telemetryFor") != nil {
            control["binding"] = ["telemetry": ["object": "radio", "name": "paVolts"]]
        }
    }

    private static func limits(_ set: [String: Int]) -> String {
        text(Dictionary(uniqueKeysWithValues: PowerLimits.bands.map { ($0, set[$0] ?? PowerLimits.off) })) ?? "{}"
    }

    private static var paProfiles: String {
        let bands: [[String: Any]] = SetupDescription.bandNames.map {
            ["band": $0, "gain": 50.0, "adjust": [Double](repeating: 0, count: 9), "maxPower": 0.0, "useMax": false]
        }
        return text(["names": ["Default", "Example"], "active": "Example", "factory": false, "bands": bands]) ?? "{}"
    }

    private static func object(_ data: Data) -> [String: Any]? {
        (try? JSONSerialization.jsonObject(with: data)) as? [String: Any]
    }

    private static func text(_ object: [String: Any]) -> String? {
        (try? JSONSerialization.data(withJSONObject: object)).flatMap { String(data: $0, encoding: .utf8) }
    }
}
#endif
