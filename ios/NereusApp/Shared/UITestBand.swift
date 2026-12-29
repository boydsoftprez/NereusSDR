// NereusSDR for iOS: a debug build's stand-in for the Core's band and one slice, for the UI tests of touches on the band
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-19: Combined keyed and Roundtable fixture. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: Roundtable plan Task 17, a Roundtable room on slice A and the
// hold PTT's record for the UI tests. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable plan Task 18, the record of every ask to key, for
// the swipes' never-key tests. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable fix wave: the hold record names a quick tap's
// unkey. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-06: band stack plan Task 15, a Core with a band stack for the UI
// tests of the stack block. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-06: band stack plan Task 18, a Core that describes General and takes
// region edits, for the region question. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-08: band stack follow-up, the start-on-Panadapter flag for the UI
// tests' band launches. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-18: PR 808, a Core with recordings, its document from the UI test,
// for Setup > Recording settings at large text. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.
// 2026-12-12: Isolate the two-pan UI fixture from saved pan layouts.
// J.J. Boyd (KG4VCF), assisted by OpenAI Codex.
// 2026-12-25: The release pictures' Core (UITestReleaseTour). J.J. Boyd
// (KG4VCF), AI-assisted via Claude Code.
// 2026-12-27: Driving Mode plan Task 11, the record of what keyed, for the
// Driving tab's lock test. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 34, an invented log for the iPad's keyboard tests.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

#if DEBUG
import Combine
import Foundation
import SwiftUI
import NereusLink
import NereusMedia
import NereusMirror
import NereusModels

/// With ``argument`` on a debug build's command line (beside
/// ``ConnectionFlow/showBandArgument``), the band shows one slice, A on
/// 7.2364 MHz in a 48 kHz view, with the Core's catalogue, so the UI tests
/// can open a flag's panels and drag on the band and inside them with no
/// Core. Slice A carries an AF gain, so its Audio panel's slider moves
/// under a finger as it does with a Core. The catalogue is read at run time from the file the UI test names
/// in ``catalogueEnvironment`` (the link's conformance suite), never
/// bundled (D4). Nothing on screen reaches it, and a release build has none
/// of it.
enum UITestBand {
    static let argument = "-NereusFlagsOnBand"
    /// Beside ``argument``: a connected rotor on the Core, offered on Tools.
    static let rotorArgument = "-NereusRotorFixture"
    /// Beside ``argument``: a Core that controls rotors with none set up.
    static let noRotorArgument = "-NereusNoRotorFixture"
    /// Beside ``argument``: two spots on the band, one the Core can place (330 degrees) and one it cannot.
    static let spotsArgument = "-NereusSpotFixture"
    /// Beside ``argument`` and ``displayEnvironment``: the band menu's
    /// Core. Slice A is on 40 m, the Core takes notch requests (version 2)
    /// and the link is up for settings and commands: each settings write
    /// comes back as the Core's value, and each `notch.add`, and the band
    /// column's `addSliceOnPan` and `notch.addAtSlice`, is refused with its
    /// own arguments in the reason, so the UI test reads what was sent.
    static let bandMenuArgument = "-NereusBandMenuFixture"
    /// Beside ``bandMenuArgument``: a radio that shows two pans (four
    /// slices, two receivers) with a second slice, B on 7.2130 MHz, on Pan 1
    /// beside A, so the Pan sheet's Add a pan moves B to Pan 2; the Core
    /// takes each `panKey` write and says so.
    static let twoPansArgument = "-NereusTwoPansFixture"
    /// Beside ``argument``: a Core that lets this device transmit, with the
    /// link up for the PTT. Its `tx.key` is accepted (epoch 1) and its
    /// `tx.unkey` too, so a tap on PTT keys and a second unkeys as with a
    /// Core, and the keyed meters show while keyed. Slice A also carries an
    /// AGC-T that takes writes, for the Driving tab, and with Driving Mode on
    /// its frequency and step take them too, and a slice can be made active. The app keeps no microphone with it, so
    /// nothing asks iOS for one.
    static let keyedArgument = "-NereusKeyedFixture"
    /// The Core sends the modulation monitor for this mode, "AM" or "LSB",
    /// and slice A is in it, so the TX panel shows that monitor.
    static let monitorEnvironment = "NEREUS_UITEST_MONITOR"
    /// Beside ``ConnectionFlow/showBandArgument``: the launch's first return
    /// to where the operator was keeps the Panadapter tab, whatever tab the
    /// phone kept from an earlier run (the UI tests share one simulator).
    /// It is read once, at that first return; the kept tab is not changed or
    /// overridden, and a tab chosen later is kept as usual.
    static let startOnPanadapterArgument = "-NereusStartOnPanadapter"
    /// Whether this launch's first return to where the operator was is still to come.
    @MainActor private static var startOnPanadapterPending = true

    /// True once, at the first call, when `arguments` carry
    /// ``startOnPanadapterArgument``; false after that and without it.
    @MainActor
    static func takeStartOnPanadapter(_ arguments: [String]) -> Bool {
        guard startOnPanadapterPending else {
            return false
        }
        startOnPanadapterPending = false
        return arguments.contains(startOnPanadapterArgument)
    }
    /// Beside ``bandMenuArgument`` and ``bandStackEnvironment``: a Core with a
    /// band stack that opens bands. Each `bandStack.*` verb and
    /// `slice.selectBand` is refused with its own arguments in the reason, so
    /// the UI test reads what was sent.
    static let bandStackArgument = "-NereusBandStackFixture"
    /// Beside ``bandMenuArgument``: a Core that opens bands and has no band
    /// stack, with `slice.selectBand` answered as ``bandStackArgument`` does.
    static let bandSelectArgument = "-NereusBandSelectFixture"
    /// The file holding the band stack's document (the shared sample).
    static let bandStackEnvironment = "NEREUS_UITEST_BANDSTACK"
    /// Beside ``bandStackArgument``: the Core describes Setup > General, read
    /// from the file this names (`resources/setup/general.json`), and takes a
    /// region edit, moving the band stack document's region to it. It refuses
    /// ``regionRefused``, so a UI test can make a refused edit.
    static let generalEnvironment = "NEREUS_UITEST_GENERAL"
    static let regionSetting = "BandPlanRegion"
    /// United States, the sample document's region, as the setting holds it.
    private static let regionAtStart = "8"
    /// Japan, as the setting holds it.
    private static let regionRefused = "5"
    /// The regions the UI test picks, as the setting holds them.
    private static let regionWords = ["1": "Europe", "2": "India", "3": "Italy"]
    /// The band stack document as it stands, and its revision.
    @MainActor private static var regionDocument = (json: "", revision: Int64(1))

    /// Whether the launch arguments ask for ``keyedArgument``.
    static func keyed(_ arguments: [String]) -> Bool {
        arguments.contains(argument) && arguments.contains(keyedArgument)
    }

    /// The Live Activity's host for these launch arguments: iOS's, but none
    /// under ``keyedArgument``. That fixture's Core is connected and keys,
    /// so with iOS's host each UI test that keys would leave a card on the
    /// simulator's lock screen and Dynamic Island (the PR 653 re-review e,
    /// Minor N5).
    @MainActor
    static func liveActivityHost(arguments: [String]) -> any LiveActivityHost {
        keyed(arguments) ? NoLiveActivityHost() : SystemLiveActivityHost()
    }

    /// A Live Activity host where Live Activities are off: it starts none.
    @MainActor
    final class NoLiveActivityHost: LiveActivityHost {
        var activitiesEnabled: Bool { false }

        func start(startedAt: Date, state: StationActivityAttributes.ContentState,
                   staleDate: Date?) -> (any LiveActivityHandle)? {
            nil
        }
    }

    /// Beside ``argument``: a Core running Roundtable, live, with slice A
    /// in a room of four, a talker on the air and a message naming you.
    /// PTT takes presses with no Core, and each press and release the hold
    /// PTT makes is written in ``UITestHoldLog``.
    static let roundtableArgument = "-NereusRoundtableFixture"
    /// With ``roundtableArgument``: the station has not answered Roundtable's first question.
    static let roundtableFirstRunArgument = "-NereusRoundtableFirstRun"
    /// With ``roundtableArgument``: a server that reads frequencies, with two more
    /// frequencies on the band, and slice A's frequency writes taken as a drag makes them.
    static let roundtableFrequencyArgument = "-NereusRoundtableFrequency"
    /// An invented log of a Core that is not in reach, in a temporary folder.
    static let logArgument = "-NereusLogFixture"
    static let roundtableRoomId = "lsb-7236400"
    static let roundtableViewedRoom = "lsb-7225000"
    static let roundtableViewedHz = 7_225_000.0
    static let roundtableOtherRoom = "lsb-7262000"
    static let roundtableOtherHz = 7_262_000.0
    static let catalogueEnvironment = "NEREUS_UITEST_CATALOGUE"
    /// Beside ``argument``: the Core describes Setup > Display at version
    /// 29, read from the file this names (the repository's
    /// `resources/setup/display.json`), so the Display pill and Setup's eight
    /// Display pages show as they do with a Core.
    static let displayEnvironment = "NEREUS_UITEST_DISPLAY"
    /// Beside ``argument``: the Core offers recordings (version 3, or 4 with
    /// the Digital Spectrum Recorder in it), its document the JSON this
    /// holds, so Setup > Recording settings shows as it does with a Core.
    static let recordingsEnvironment = "NEREUS_UITEST_RECORDINGS"
    static let centreHz = 7_244_500.0
    static let spanHz = 48_000.0
    static let sliceHz = 7_236_400.0
    /// Slice B's frequency with ``twoPansArgument``.
    static let secondSliceHz = 7_213_000.0

    /// Hands the main screen's models the band, the slice and the catalogue
    /// when the launch arguments carry ``argument``.
    @MainActor
    static func show(_ app: AppModel, arguments: [String], environment: [String: String]) {
        guard arguments.contains(argument) else {
            return
        }
        let mirror = app.mirror
        let rotor = arguments.contains(rotorArgument)
        let noRotor = arguments.contains(noRotorArgument)
        let bandMenu = arguments.contains(bandMenuArgument)
        let twoPans = arguments.contains(twoPansArgument)
        let monitor = environment[monitorEnvironment]
        let fx = arguments.contains(UITestFx.argument) ? UITestFx(mirror: mirror) : nil
        Self.fx = fx
        if twoPans {
            // Each launch seeds A and B on Pan 1. Restoring a previous test's
            // empty Pan 2 would disable Add a pan before it can move B there.
            app.main.panStack.keptPans = nil
        }
        let keyed = arguments.contains(keyedArgument)
        let display = environment[displayEnvironment].flatMap { path in
            FileManager.default.contents(atPath: path).flatMap { String(data: $0, encoding: .utf8) }
        }
        let roundtable = arguments.contains(roundtableArgument)
        let recordings = environment[recordingsEnvironment].flatMap { $0.isEmpty ? nil : $0 }
        let recordingsVersion: Int64 = recordings?.contains(#""dsr":{"#) == true ? 4 : 3
        let bandStack = arguments.contains(bandStackArgument) ? environment[bandStackEnvironment].flatMap { path in
            FileManager.default.contents(atPath: path).flatMap { String(data: $0, encoding: .utf8) }
        } : nil
        let bandSelect = bandStack != nil || arguments.contains(bandSelectArgument)
        let general = environment[generalEnvironment].flatMap { path in
            FileManager.default.contents(atPath: path).flatMap { String(data: $0, encoding: .utf8) }
        }
        regionDocument = (json: bandStack ?? "", revision: 1)
        let roundtableFrequency = roundtable && arguments.contains(roundtableFrequencyArgument)
        let tour = UITestReleaseTour(environment)
        // The Driving tab tunes slice A and sets its mode; the other keyed tests keep its frequency.
        let driving = keyed && app.phoneSettings.drivingMode
        drivingKeyLog = driving ? UITestKeyLog() : nil
        app.useBandFixturePropertySender { [weak mirror] write in
            guard write.properties.count == 1, let entry = write.properties.first,
                  tour != nil || write.key == "slice:0" && entry.name == "afGain"
                    || keyed && write.key == "slice:0" && entry.name == "agcThreshold"
                    || driving && write.key == "slice:0" && ["frequency", "stepHz", "dspMode"].contains(entry.name)
                    || twoPans && write.key.hasPrefix("slice:") && entry.name == "panKey"
                    || roundtableFrequency && write.key == "slice:0" && entry.name == "frequency" else {
                throw LinkSendError.notConnected
            }
            await MainActor.run {
                guard let mirror else { return }
                if let id = write.writeId {
                    mirror.apply(.propertyResult(.init(key: write.key, writeId: id, results: [
                        .init(property: entry.name, accepted: true, reason: "", value: entry),
                    ])))
                }
                mirror.apply(.delta(.init(key: write.key, properties: [entry])))
            }
        }
        mirror.handle(.stateChanged(.receivingSnapshot))
        mirror.apply(.authResult(.init(accepted: true, reason: "", retryable: false)))
        mirror.apply(.hello(LinkMessage.Hello(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
        mirror.apply(.capabilities(LinkMessage.Capabilities(properties: [
            .init(ordinal: 0, name: BandSlicesModel.remoteTxCapability, value: .i64(1)),
            .init(ordinal: 1, name: "propertyResultVersion", value: .i64(1)),
            .init(ordinal: 2, name: "stationCatalogVersion", value: .i64(1)),
        ] + (rotor || noRotor ? [.init(ordinal: 3, name: RotorModel.capability, value: .i64(1))] : [])
          + (display == nil ? [] : displayCapabilities)
          + (bandMenu ? [.init(ordinal: 8, name: PanSheetModel.notchControlCapability,
                               value: .i64(PanSheetModel.notchAtSliceVersion))] : [])
          + (twoPans ? [.init(ordinal: 9, name: "effectiveMaxSlices", value: .i64(4)),
                        .init(ordinal: 10, name: "userDdcCount", value: .i64(2))] : [])
          + (keyed ? [.init(ordinal: 11, name: "txPermitted", value: .bool(true))] : [])
          + (roundtable ? [.init(ordinal: 12, name: RoundtableModel.capabilityName, value: .i64(roundtableFrequency ? 2 : 1))] : [])
          + (bandSelect ? [.init(ordinal: 13, name: PanSheetModel.bandSelectCapability, value: .i64(1))] : [])
          + (bandStack == nil ? [] : [.init(ordinal: 14, name: BandStack.capability, value: .i64(1))])
          + (recordings == nil ? [] : [.init(ordinal: 16, name: RecordingsClient.capabilityName, value: .i64(recordingsVersion))])
          + (fx == nil ? [] : UITestFx.capabilities)
          + (monitor == nil ? [] : [.init(name: AmModulationReading.capabilityName, value: .i64(1)),
                                    .init(name: SsbModulationReading.capabilityName, value: .i64(1))])
          + (general == nil ? [] : [.init(ordinal: 4, name: "setupDescriptionVersion", value: .i64(31)),
                                    .init(ordinal: 15, name: "transmitSettingsVersion", value: .i64(9))]))))
        if let tour {
            mirror.apply(.capabilities(LinkMessage.Capabilities(properties: tour.capabilities)))
        }
        fx?.create()
        if let bandStack {
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: BandStack.objectKey, className: "BandStackFacade",
                                                               properties: [
                .init(ordinal: 0, name: "json", value: .utf8(bandStack)),
                .init(ordinal: 1, name: "revision", value: .i64(1)),
            ])))
        }
        if let general {
            mirror.apply(.schema(.init(className: "SetupDescription", fields: [
                .init(ordinal: 0, name: "revision", kind: .i64), .init(ordinal: 1, name: "general", kind: .utf8),
            ])))
            mirror.apply(.objectCreate(.init(key: "setup", className: "SetupDescription", properties: [
                .init(ordinal: 0, name: "revision", value: .i64(1)), .init(ordinal: 1, name: "general", value: .utf8(general)),
            ])))
        }
        if let display {
            mirror.apply(.schema(.init(className: "SetupDescription", fields: [
                .init(ordinal: 0, name: "revision", kind: .i64), .init(ordinal: 1, name: "display", kind: .utf8),
            ])))
            mirror.apply(.objectCreate(.init(key: "setup", className: "SetupDescription", properties: [
                .init(ordinal: 0, name: "revision", value: .i64(1)), .init(ordinal: 1, name: "display", value: .utf8(display)),
            ])))
        }
        if let path = environment[catalogueEnvironment], var json = catalogueJSON(path: path) {
            if rotor {
                // The rotor set up, so the Core offers it.
                json = json.replacingOccurrences(of: #""id":"rotor","label":"Rotor","offered":false"#,
                                                 with: #""id":"rotor","label":"Rotor","offered":true"#)
            }
            json = tour?.catalogue(json) ?? json
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: CatalogFeed.objectKey, className: "StationCatalog",
                                                               properties: [
                .init(ordinal: 0, name: "json", value: .utf8(json)),
                .init(ordinal: 1, name: "revision", value: .i64(1)),
            ])))
        }
        mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: "slice:0", className: "SliceModel", properties: [
            .init(ordinal: 1, name: "frequency", value: .f64(sliceHz)),
            .init(ordinal: 2, name: "dspMode", value: .enumeration(monitor == "AM" ? 6 : 0)),
            .init(ordinal: 3, name: "filterLow", value: .i64(-3000)),
            .init(ordinal: 4, name: "filterHigh", value: .i64(-100)),
            .init(ordinal: 6, name: "stepHz", value: .i64(100)),
            .init(ordinal: 7, name: "afGain", value: .i64(37)),
            .init(ordinal: 9, name: "rxAntenna", value: .utf8("ANT1")),
            .init(ordinal: 10, name: "txAntenna", value: .utf8("ANT1")),
            .init(ordinal: 11, name: "active", value: .bool(true)),
            .init(ordinal: 12, name: "txSlice", value: .bool(true)),
            .init(ordinal: 13, name: "sliceIndex", value: .i64(0)),
            .init(ordinal: 15, name: "signalStrengthDbm", value: .f64(-72)),
            .init(ordinal: 28, name: "sampleRateHz", value: .i64(192_000)),
            .init(ordinal: 35, name: "locked", value: .bool(false)),
        ] + (keyed ? [.init(ordinal: 44, name: "agcThreshold", value: .i64(-80))] : [])
          + (bandMenu ? [.init(ordinal: 30, name: "band", value: .i64(3))] : [])
          + (twoPans ? [.init(ordinal: 36, name: "panKey", value: .utf8("pan-0"))] : []))))
        if let tour {
            mirror.apply(.delta(tour.slice))
            for message in tour.objects(setup: environment[UITestReleaseTour.setupEnvironment]) {
                mirror.apply(message)
            }
        }
        if twoPans {
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: "slice:1", className: "SliceModel", properties: [
                .init(ordinal: 1, name: "frequency", value: .f64(secondSliceHz)),
                .init(ordinal: 2, name: "dspMode", value: .enumeration(0)),
                .init(ordinal: 3, name: "filterLow", value: .i64(-3000)),
                .init(ordinal: 4, name: "filterHigh", value: .i64(-100)),
                .init(ordinal: 6, name: "stepHz", value: .i64(100)),
                .init(ordinal: 7, name: "afGain", value: .i64(37)),
                .init(ordinal: 9, name: "rxAntenna", value: .utf8("ANT1")),
                .init(ordinal: 10, name: "txAntenna", value: .utf8("ANT1")),
                .init(ordinal: 11, name: "active", value: .bool(false)),
                .init(ordinal: 12, name: "txSlice", value: .bool(false)),
                .init(ordinal: 13, name: "sliceIndex", value: .i64(1)),
                .init(ordinal: 15, name: "signalStrengthDbm", value: .f64(-90)),
                .init(ordinal: 28, name: "sampleRateHz", value: .i64(192_000)),
                .init(ordinal: 30, name: "band", value: .i64(3)),
                .init(ordinal: 35, name: "locked", value: .bool(false)),
                .init(ordinal: 36, name: "panKey", value: .utf8("pan-0")),
            ])))
        }
        if rotor {
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: RotorModel.objectKey, className: "RotorModel",
                                                               properties: rotorProperties)))
        } else if noRotor {
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: RotorModel.objectKey, className: "RotorModel",
                                                               properties: [
                .init(ordinal: 0, name: "connectionPhase", value: .enumeration(0)),
                .init(ordinal: 1, name: "driver", value: .enumeration(0)),
            ])))
        }
        if keyed {
            // Nobody holds transmit: this device may key.
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: "txState", className: "TransmitState", properties: [
                .init(ordinal: 0, name: "keyed", value: .bool(false)),
                .init(ordinal: 3, name: "txSliceId", value: .i64(0)),
                .init(ordinal: 18, name: "holderDeviceId", value: .utf8("")),
            ])))
        }
        if general != nil {
            // Off the air: the region row locks while the radio is on it.
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: "txState", className: "TransmitState", properties: [
                .init(ordinal: 0, name: "keyed", value: .bool(false)),
                .init(ordinal: 1, name: "tuning", value: .bool(false)),
                .init(ordinal: 2, name: "twoTone", value: .bool(false)),
            ])))
        }
        if roundtable {
            let now = Int64(Date().timeIntervalSince1970 * 1000)
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: RoundtableModel.objectKey,
                                                               className: "RoundtableState", properties: [
                .init(ordinal: 0, name: "linkState", value: .enumeration(2)),
                .init(ordinal: 1, name: "linkSince", value: .i64(now - 600_000)),
                .init(ordinal: 2, name: "firstRunAnswered", value: .bool(!arguments.contains(roundtableFirstRunArgument))),
                .init(ordinal: 3, name: "hidden", value: .bool(false)),
                .init(ordinal: 4, name: "mentionCounts", value: .utf8(#"{"\#(roundtableRoomId)":1}"#)),
                .init(ordinal: 5, name: "sliceRooms", value: .utf8(#"{"0":"\#(roundtableRoomId)"}"#)),
            ])))
        }
        if let recordings {
            mirror.apply(.schema(LinkMessage.Schema(className: "RecordingsFacade", fields: [
                .init(ordinal: 0, name: "json", kind: .utf8), .init(ordinal: 1, name: "revision", kind: .i64),
            ])))
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: RecordingsDocument.objectKey,
                                                               className: "RecordingsFacade", properties: [
                .init(ordinal: 0, name: "json", value: .utf8(recordings)),
                .init(ordinal: 1, name: "revision", value: .i64(1)),
            ])))
        }
        mirror.apply(.snapshotComplete)
        mirror.handle(.stateChanged(.ready))
        if recordings != nil {
            // The recordings client hears the session's events from the app, not the mirror.
            app.recordings.handle(.stateChanged(.receivingSnapshot))
            app.recordings.handle(.stateChanged(.ready))
        }
        if bandMenu || keyed {
            linkForBandMenu(app, keyed: keyed, activates: driving, takesRegion: general != nil, recordings: recordings,
                            reports: roundtableFrequency && keyed ? app.records : nil)
        }
        tour?.link(app)
        if keyed {
            app.useBandFixtureLinkUpForTransmit()
        }
        if arguments.contains(logArgument) {
            Task { await fillLog(app.logbook) }
        }
        if roundtable {
            // The in-process Core has no readAt handler. Seed its own stream
            // explicitly so the first batch is accepted before any read reply.
            if roundtableFrequency {
                app.records.want(RoundtableModel.frequencyStreamPrefix + roundtableRoomId, backlog: RoundtableModel.roomCapacity)
            }
            holdLog = UITestHoldLog()
            let keys = UITestKeyLog()
            keyLog = keys
            app.main.transmit.keyObserver = { [weak keys] ask in keys?.record(ask) }
            let now = Int64(Date().timeIntervalSince1970 * 1000)
            // The model wants the band list and slice A's room once it reads the object.
            _ = app.roundtable
            app.records.apply(LinkMessage.RecordBatch(stream: RoundtableModel.roomsStream, generation: 1, reset: true,
                                                      upserts: roundtableFrequency ? frequencyDirectory(now: now, clustered: arguments.contains("-NereusRoundtableCluster"))
                                                          : [roundtableSummary(now: now)], removes: []))
            app.records.apply(LinkMessage.RecordBatch(stream: (roundtableFrequency ? RoundtableModel.frequencyStreamPrefix
                                                               : RoundtableModel.roomStreamPrefix) + roundtableRoomId,
                                                      generation: 1, reset: true,
                                                      upserts: roundtableFrequency ? frequencyRecords(now: now)
                                                          : roundtableRecords(now: now), removes: []))
        }
        if arguments.contains(spotsArgument) {
            app.records.apply(LinkMessage.RecordBatch(stream: RecordStreamClient.spotsStream, generation: 1, reset: true,
                                                      upserts: spotRecords, removes: []))
        }
        showContext(app.main.band, endpointId: 1, centreHz: centreHz)
        if twoPans {
            // Each pan Add a pan opens gets its band's view as the Core's
            // context would give it, centred on slice B, so the pan has a
            // band to touch.
            let stack = app.main.panStack
            secondPans = stack.$open.sink { [weak stack] open in
                DispatchQueue.main.async {
                    guard let stack else { return }
                    for pan in open where pan != .first {
                        let band = stack.band(for: pan).band
                        if band.endpointId == nil {
                            showContext(band, endpointId: UInt32(pan.number), centreHz: secondSliceHz)
                        }
                    }
                }
            }
        }
    }

    /// The Core's plugins, with ``UITestFx/argument``.
    @MainActor
    private(set) static var fx: UITestFx?

    /// With ``twoPans``: the watch on the pans Add a pan opens.
    @MainActor
    private static var secondPans: AnyCancellable?

    /// The Core's view of the band, centred on `centreHz` in the fixture's span.
    @MainActor
    private static func showContext(_ band: BandModel, endpointId: UInt32, centreHz: Double) {
        band.endpointId = endpointId
        let payload: [String: LinkJSON] = [
            "op": .string("context"), "connectionId": .string("uitest"), "endpointId": .number(Double(endpointId)),
            "revision": .number(1), "contextGeneration": .number(1), "sourceStream": .number(0),
            "sourceCentreHz": .number(centreHz), "sampleRateHz": .number(192_000), "centreHz": .number(centreHz),
            "spanHz": .number(spanHz), "wideCentreHz": .number(0), "wideSpanHz": .number(0),
            "traceSamples": .number(1_206), "waterfallSamples": .number(1_206), "wideSamples": .number(0),
            "minDbm": .number(-160), "maxDbm": .number(0), "fps": .number(30), "framesPerLine": .number(1),
        ]
        if let context = MediaControlDecoder.context(payload, wideband: false, grant: false) {
            band.receive(.context(context))
        }
    }

    /// The settings proxy and the command client up as on a live link, and
    /// the Core's answers to what they send (``bandMenuArgument``).
    @MainActor
    private static func linkForBandMenu(_ app: AppModel, keyed: Bool, activates: Bool, takesRegion: Bool, recordings: String?,
                                        reports: RecordStreamClient?) {
        let settings = app.settings
        let mirror = app.mirror
        let commands = app.commands
        let notchVerb = PanSheetModel.addNotchAtVerb
        let sliceVerb = PanSheetModel.addSliceVerb
        let notchAtSliceVerb = PanSheetModel.addNotchVerb
        let selectBandVerb = PanSheetModel.selectBandVerb
        let activateVerb = BandSlicesModel.activateVerb
        app.useBandFixtureCommandSender { [weak app, weak settings, weak reports] message in
            switch message {
            case .settingsWrite(let write) where takesRegion && write.key == regionSetting:
                Task { @MainActor in
                    guard case .utf8(let text)? = write.properties.first?.value, text != regionRefused,
                          let region = regionWords[text] else {
                        settings?.handle(.message(.settingsReject(.init(
                            key: write.key, properties: [.init(name: write.key, value: .utf8(regionAtStart))],
                            reason: "UI fixture: this region is refused"))))
                        return
                    }
                    settings?.handle(.message(.settingsValue(.init(key: write.key, origin: write.origin,
                                                                   properties: write.properties))))
                    moveRegion(to: region, mirror: mirror)
                }
            case .settingsWrite(let write):
                // The Core keeps it and says so, after the write is sent.
                Task { @MainActor in
                    settings?.handle(.message(.settingsValue(.init(key: write.key, origin: write.origin,
                                                                   properties: write.properties))))
                }
            case .commandInvoke(let invoke) where keyed && ["tx.key", "tx.unkey"].contains(invoke.verb):
                if activates {
                    Task { @MainActor in
                        // The app sends each in several copies, with one id: the Core does it once.
                        if drivingKeyIds.insert(invoke.id).inserted {
                            drivingKeyLog?.record(invoke.verb)
                        }
                    }
                }
                // The Core keys this device (epoch 1) and releases it.
                let values: [LinkMessage.PropertyEntry]? = invoke.verb == "tx.key"
                    ? [.init(name: "epoch", value: .i64(1))] : nil
                Task { @MainActor [weak reports] in
                    freshReadings?.cancel()
                    if let reports {
                        let now = Int64(Date().timeIntervalSince1970 * 1000)
                        // The room can end before the unkey acknowledgement.
                        // Do not start a different speaker while PTT is still
                        // releasing, which correctly invalidates our sample.
                        let keyed = invoke.verb == "tx.key"
                        let records = frequencyRecords(now: now, transmitting: keyed)
                            .filter { keyed || $0.id != "turn:12" }
                        reports.apply(.init(stream: RoundtableModel.frequencyStreamPrefix + roundtableRoomId,
                                            generation: 1, reset: true, upserts: records, removes: []))
                        if keyed { sendFreshReadings(of: records, to: reports) }
                    }
                    await commands.handle(.message(.commandResult(.init(verb: invoke.verb, id: invoke.id,
                                                                        accepted: true, reason: "",
                                                                        affected: [], values: values))))
                }
            case .commandInvoke(let invoke) where activates && invoke.verb == activateVerb:
                // The Core makes the slice this device's active one.
                Task { @MainActor in
                    await commands.handle(.message(.commandResult(.init(verb: invoke.verb, id: invoke.id, accepted: true,
                                                                        reason: "", affected: []))))
                    guard case .i64(let id)? = invoke.args.first?.value else { return }
                    for slice in mirror.objects(ofClass: BandSlicesModel.sliceClass) {
                        mirror.apply(.delta(.init(key: slice.key, properties: [
                            .init(ordinal: 11, name: "active", value: .bool(slice.key == "slice:\(id)")),
                        ])))
                    }
                }
            case .commandInvoke(let invoke) where keyed && invoke.verb == "tx.keepalive":
                break
            case .commandInvoke(let invoke) where keyed && recordings != nil
                && ["voiceKeyer.send", "voiceKeyer.stop"].contains(invoke.verb):
                // The Core's voice keyer keys the radio as this device, and stops.
                let sends = invoke.verb == "voiceKeyer.send"
                Task { @MainActor [weak app] in
                    await commands.handle(.message(.commandResult(.init(
                        verb: invoke.verb, id: invoke.id, accepted: true, reason: "", affected: ["recordings"],
                        values: sends ? [.init(name: "deviceId", value: .utf8(voiceDeviceId))] : nil))))
                    guard let app, let recordings else { return }
                    voiceMessage(on: sends, in: recordings, app)
                }
            case .commandInvoke(let invoke) where invoke.verb.hasPrefix("rxPlugins."):
                Task { @MainActor in
                    guard let fx = Self.fx else { return }
                    await commands.handle(.message(fx.answer(invoke)))
                }
            case .commandInvoke(let invoke) where [notchVerb, sliceVerb, notchAtSliceVerb, selectBandVerb]
                .contains(invoke.verb) || invoke.verb.hasPrefix("bandStack."):
                let reason = "UI fixture: " + (invoke.verb == notchVerb ? notchText(invoke.args)
                                                                        : argumentsText(invoke.verb, invoke.args))
                Task {
                    await commands.handle(.message(.commandResult(.init(verb: invoke.verb, id: invoke.id,
                                                                        accepted: false, reason: reason,
                                                                        affected: []))))
                }
            default:
                throw LinkSendError.notConnected
            }
        }
        settings.handle(.stateChanged(.ready))
        settings.handle(.message(.authResult(.init(accepted: true, reason: "", retryable: false))))
        settings.handle(.message(.settingsSnapshot(.init(properties: takesRegion
            ? [.init(name: regionSetting, value: .utf8(regionAtStart))] : []))))
        Task { await commands.handle(.stateChanged(.ready)) }
    }

    /// This device, as the fixture's Core names it.
    private static let voiceDeviceId = "ui-test-device"
    @MainActor private static var recordingsRevision: Int64 = 1

    /// Message 1 of the recordings `document` goes out from this device, or has ended.
    @MainActor
    private static func voiceMessage(on: Bool, in document: String, _ app: AppModel) {
        guard var fields = (try? JSONSerialization.jsonObject(with: Data(document.utf8))) as? [String: Any],
              var keyer = fields["voiceKeyer"] as? [String: Any] else {
            return
        }
        let sending: [String: Any] = ["n": 1, "positionMs": 0, "lengthMs": 60_000, "waitingMs": 0,
                                      "by": "This device", "deviceId": voiceDeviceId]
        keyer["sending"] = on ? sending : NSNull()
        fields["voiceKeyer"] = keyer
        guard let json = try? JSONSerialization.data(withJSONObject: fields) else {
            return
        }
        recordingsRevision += 1
        let delta = LinkMessage.delta(.init(key: RecordingsDocument.objectKey, properties: [
            .init(ordinal: 0, name: "json", value: .utf8(String(decoding: json, as: UTF8.self))),
            .init(ordinal: 1, name: "revision", value: .i64(recordingsRevision)),
        ]))
        app.mirror.apply(delta)
        app.recordings.handle(.message(delta))
        app.mirror.apply(.delta(.init(key: "txState", properties: [
            .init(ordinal: 0, name: "keyed", value: .bool(on)),
            .init(name: "keyedForSeconds", value: .i64(on ? 4 : 0)),
            .init(ordinal: 18, name: "holderDeviceId",
                  value: .utf8(on ? app.main.transmit.thisDeviceId ?? voiceDeviceId : "")),
        ])))
    }

    /// The listeners' readings of our transmission, once a second while PTT
    /// is down.
    @MainActor
    private static var freshReadings: Task<Void, Never>?

    /// Sends the keyed room's readings again each second with the time they
    /// are taken, as a real Core does (RoundtableClient::kReadingIntervalMs).
    /// The app drops a reading older than 20 s, so one sent only as PTT went
    /// down was gone before a slow test let go.
    @MainActor
    private static func sendFreshReadings(of records: [LinkMessage.RecordBatch.Record],
                                          to reports: RecordStreamClient) {
        let readings = records.filter { $0.fields["record"] == .string("reading") }
        freshReadings = Task { @MainActor [weak reports] in
            while true {
                try? await Task.sleep(for: .seconds(1))
                guard !Task.isCancelled, let reports else { return }
                let now = Double(Int64(Date().timeIntervalSince1970 * 1000))
                let fresh = readings.map { original in
                    var record = original
                    record.fields["t"] = .number(now)
                    return record
                }
                reports.apply(.init(stream: RoundtableModel.frequencyStreamPrefix + roundtableRoomId,
                                    generation: 1, reset: false, upserts: fresh, removes: []))
            }
        }
    }

    /// The document's new region, sent as the Core sends a change.
    @MainActor
    private static func moveRegion(to region: String, mirror: MirrorStore) {
        let json = regionDocument.json.replacingOccurrences(of: #""region":"[^"]*""#, with: #""region":"\#(region)""#,
                                                            options: .regularExpression)
        regionDocument = (json: json, revision: regionDocument.revision + 1)
        mirror.apply(.delta(.init(key: BandStack.objectKey, properties: [
            .init(ordinal: 0, name: "json", value: .utf8(json)),
            .init(ordinal: 1, name: "revision", value: .i64(regionDocument.revision)),
        ])))
    }

    /// The band column's `addSliceOnPan` and `notch.addAtSlice` in words,
    /// each argument as sent: `addSliceOnPan panId pan-0`.
    private static func argumentsText(_ verb: String, _ args: [LinkMessage.PropertyEntry]) -> String {
        let words = args.map { entry -> String in
            switch entry.value {
            case .utf8(let text): return "\(entry.name) \(text)"
            case .i64(let value): return "\(entry.name) \(value)"
            case .f64(let value): return "\(entry.name) \(value)"
            default: return entry.name
            }
        }
        return ([verb] + words).joined(separator: " ")
    }

    /// A `notch.add`'s arguments in words, for its refusal.
    private static func notchText(_ args: [LinkMessage.PropertyEntry]) -> String {
        func number(_ name: String) -> Double? {
            switch args.first(where: { $0.name == name })?.value {
            case .f64(let value)?: return value
            case .i64(let value)?: return Double(value)
            default: return nil
            }
        }
        let centre = number("centreHz").map { String(format: "%.6f MHz", $0 / 1.0e6) } ?? "no centre"
        let width = number("widthHz").map { "\(Int($0)) Hz wide" } ?? "no width"
        let slice = number("sliceId").map { "slice \(Int($0))" } ?? "no slice"
        return "notch.add at \(centre), \(width), \(slice)"
    }

    /// What a Core that describes Display at version 31 offers, as the
    /// Display pill's tests deliver it.
    private static let displayCapabilities: [LinkMessage.PropertyEntry] = [
        .init(ordinal: 4, name: "setupDescriptionVersion", value: .i64(31)),
        .init(ordinal: 5, name: "remoteMediaVersion", value: .i64(1)),
        .init(ordinal: 6, name: "remoteWidebandDisplayVersion", value: .i64(1)),
        .init(ordinal: 7, name: "displayExtrasVersion", value: .i64(4)),
    ]

    /// A Yaesu-style rotor on an Easy Rotor Control at the Core, connected,
    /// pointing at 47 degrees, with three presets.
    private static let rotorProperties: [LinkMessage.PropertyEntry] = {
        let values: [(String, LinkMessage.PropertyValue)] = [
            ("connectionPhase", .enumeration(6)), ("connectionError", .utf8("")), ("label", .utf8("Easy Rotor Control on COM4")),
            ("driver", .enumeration(2)), ("serialPort", .utf8("COM4")), ("baud", .i64(9600)), ("host", .utf8("")),
            ("port", .i64(4533)), ("serialPorts", .utf8("COM3\nCOM4")), ("hamlibModel", .i64(0)),
            ("rotctldAvailable", .bool(false)), ("axes", .enumeration(0)), ("rangeDeg", .i64(450)),
            ("endStop", .enumeration(2)), ("offsetDeg", .f64(0)), ("spanPositionDeg", .f64(227)),
            ("travelDeg", .f64(0)), ("routeKnown", .bool(true)), ("positionFresh", .bool(true)),
            ("azimuthDeg", .f64(47)), ("elevationDeg", .f64(-1)), ("targetAzimuthDeg", .f64(-1)),
            ("targetElevationDeg", .f64(-1)), ("motion", .enumeration(0)),
            ("presets", .utf8("EU\t45\nJA\t330\nVK\t250")), ("fault", .utf8("")),
        ]
        return values.enumerated().map { index, entry in
            LinkMessage.PropertyEntry(ordinal: UInt16(index), name: entry.0, value: entry.1)
        }
    }()

    /// Two cluster spots in the band's view: JA1ABC, which the Core places at
    /// 330 degrees, and W1AW with no bearing (-1).
    private static let spotRecords: [LinkMessage.RecordBatch.Record] = [
        ("1", 7_250_000.0, "JA1ABC", 330.0),
        ("2", 7_260_000.0, "W1AW", -1.0),
    ].map { id, hz, call, bearing in
        LinkMessage.RecordBatch.Record(id: id, fields: [
            "timeUtc": .string("2026-10-07T14:02:00Z"), "frequencyHz": .number(hz), "call": .string(call),
            "mode": .string("CW"), "source": .string("Cluster"), "spotter": .string("K1TTT"),
            "comment": .string("599"), "band": .number(3), "dxccColour": .string(""), "dxccPriority": .number(0),
            "bearingDeg": .number(bearing),
        ])
    }

    /// The hold PTT's record while ``roundtableArgument`` is on, else nil.
    @MainActor static var holdLog: UITestHoldLog?
    /// With ``roundtableArgument``: every ask to key, for the swipes' never-key tests.
    @MainActor static var keyLog: UITestKeyLog?
    /// Every `tx.key` and `tx.unkey` the Core got with Driving Mode on, read on the Driving tab.
    @MainActor static var drivingKeyLog: UITestKeyLog?
    @MainActor private static var drivingKeyIds: Set<UInt32> = []

    /// Three invented contacts.
    @MainActor
    private static func fillLog(_ logbook: LogbookModel) async {
        await logbook.use(core: "invented core")
        for (call, time, band, mode) in [("K4QSH", "184400", "40m", "SSB"), ("K7QRC", "185100", "20m", "CW"),
                                         ("W1QRA", "190200", "40m", "SSB")] {
            let fields = ["CALL": call, "QSO_DATE": "20261220", "TIME_ON": time, "BAND": band, "MODE": mode]
            _ = try? await logbook.save(ChangeSet(title: "Logged \(call)", ContactChange(uid: UUID(), action: .add, fields: fields)))
        }
    }

    /// Slice A's room on the band list: four stations, K4ABC talking.
    private static func roundtableSummary(now: Int64) -> LinkMessage.RecordBatch.Record {
        LinkMessage.RecordBatch.Record(id: roundtableRoomId, fields: [
            "record": .string("room"), "id": .string(roundtableRoomId), "band": .string("40m"),
            "family": .string("lsb"), "hz": .number(7_236_400), "state": .string("talking"),
            "talkers": .array([.string("K4ABC")]), "members": .number(4), "messages": .number(2),
            "last": .number(Double(now)), "folded": .bool(false), "start": .null, "heard": .number(3),
            "readings": .array([]), "lastMessage": .null, "ended": .null,
        ])
    }

    /// The rooms stream on a server that reads frequencies: the capability, slice A's
    /// frequency, and a talker on each side of it to view.
    private static func frequencyDirectory(now: Int64, clustered: Bool) -> [LinkMessage.RecordBatch.Record] {
        func station(_ call: String, _ hz: Double, room: String, keyed: Bool) -> LinkJSON {
            .object(["ref": .string(call), "sourceRoom": .string(room), "slice": .number(0), "hz": .number(hz),
                     "family": .string("lsb"), "callsign": .string(call), "nth": .number(1), "grid": .null,
                     "keyed": .bool(keyed), "away": .bool(false), "joining": .bool(false)])
        }
        func room(_ id: String, _ call: String, _ hz: Double) -> LinkMessage.RecordBatch.Record {
            var summary = roundtableSummary(now: now)
            summary.id = id
            summary.fields["id"] = .string(id)
            summary.fields["hz"] = .number(hz)
            summary.fields["talkers"] = .array([.string(call)])
            summary.fields["stations"] = .array([station(call, hz, room: id, keyed: true)])
            return summary
        }
        var mine = roundtableSummary(now: now)
        mine.fields["stations"] = .array([station("K4ABC", sliceHz, room: roundtableRoomId, keyed: true),
                                          station("N4XYZ", sliceHz, room: roundtableRoomId, keyed: false)])
        var rows: [LinkMessage.RecordBatch.Record] = [
            .init(id: "frequency-capability", fields: ["record": .string("frequency"), "version": .number(1)]),
            mine, room(roundtableViewedRoom, "AA5ABC", roundtableViewedHz),
            room(roundtableOtherRoom, "K1SAID", roundtableOtherHz),
        ]
        if clustered {
            rows.append(room("lsb-7225800", "W1AW", 7_225_800))
            var both = room("lsb-7249000", "K0ABC", 7_249_000)
            both.fields["state"] = .string("doubled")
            both.fields["stations"] = .array([station("K0ABC", 7_249_000, room: both.id, keyed: true),
                                               station("W6ABC", 7_249_000, room: both.id, keyed: true)])
            rows.append(both)
        }
        return rows
    }

    /// Slice A's frequency, each record naming its source room as the server's do.
    private static func frequencyRecords(now: Int64, transmitting: Bool = false) -> [LinkMessage.RecordBatch.Record] {
        roundtableRecords(now: now).map { original in
            var record = original
            record.fields["sourceRoom"] = .string(roundtableRoomId)
            if transmitting {
                if record.fields["record"] == .string("member") {
                    record.fields["keyed"] = record.fields["you"]
                } else if record.fields["record"] == .string("reading") {
                    record.fields["turn"] = .number(Double(now))
                    record.fields["t"] = .number(Double(now))
                } else if record.id == "turn:12" {
                    record.fields["id"] = .number(Double(now))
                    record.fields["start"] = .number(Double(now))
                    record.fields["talkers"] = .array([.object(["ref": .string("y/4"),
                                                                 "callsign": .string("KG4VCF"), "nth": .number(1)])])
                }
            }
            if record.fields["record"] == .string("turn") {
                record.fields["hz"] = .number(sliceHz)
                if case .array(let talkers)? = record.fields["talkers"] {
                    record.fields["talkers"] = .array(talkers.map { value in
                        guard case .object(var talker) = value else { return value }
                        talker["sourceRoom"] = .string(roundtableRoomId)
                        talker["hz"] = .number(sliceHz)
                        return .object(talker)
                    })
                }
            }
            return record
        }
    }

    /// Slice A's room: K4ABC on the air, three readings of it, you, an
    /// earlier turn, and two messages, the newer naming you.
    private static func roundtableRecords(now: Int64) -> [LinkMessage.RecordBatch.Record] {
        func member(_ ref: String, _ callsign: String, km: Double?, offset: Double, seq: Int64,
                    you: Bool = false) -> LinkMessage.RecordBatch.Record {
            .init(id: "member:\(ref)", fields: [
                "record": .string("member"), "ref": .string(ref), "callsign": .string(callsign), "nth": .number(1),
                "grid": .string("EM73"), "km": km.map(LinkJSON.number) ?? .null, "offsetHz": .number(offset),
                "joining": .bool(false), "away": .bool(false), "keyed": .bool(false),
                "software": .string("NereusSDR"), "softwareVersion": .string("26.10.3"), "you": .bool(you),
                "seq": .number(Double(seq)),
            ])
        }
        func reading(_ ref: String, _ dbm: Double, ageMs: Int64) -> LinkMessage.RecordBatch.Record {
            .init(id: "reading:\(ref)", fields: [
                "record": .string("reading"), "ref": .string(ref), "dbm": .number(dbm),
                "t": .number(Double(now - ageMs)), "present": .bool(true), "turn": .number(12),
            ])
        }
        func message(_ id: Int64, _ callsign: String, _ text: String, ageMs: Int64) -> LinkMessage.RecordBatch.Record {
            .init(id: "message:\(id)", fields: [
                "record": .string("message"), "id": .number(Double(id)), "ref": .null, "callsign": .string(callsign),
                "nth": .number(1), "t": .number(Double(now - ageMs)), "state": .string("shown"),
                "text": .string(text), "dbm": .null,
            ])
        }
        return [
            member("k/1", "K4ABC", km: nil, offset: 0, seq: 0),
            member("n/2", "N4XYZ", km: 215, offset: 0, seq: 1),
            reading("n/2", -43, ageMs: 3_000),
            member("q/3", "K4QRS", km: 593, offset: -20, seq: 2),
            reading("q/3", -55, ageMs: 1_000),
            member("y/4", "KG4VCF", km: 340, offset: 0, seq: 3, you: true),
            reading("y/4", -61, ageMs: 1_000),
            .init(id: "turn:12", fields: [
                "record": .string("turn"), "id": .number(12), "kind": .string("talking"),
                "talkers": .array([.object(["ref": .string("k/1"), "callsign": .string("K4ABC"), "nth": .number(1)])]),
                "start": .number(Double(now - 78_000)), "end": .null, "ending": .bool(false), "heard": .number(3),
                "mine": .null,
            ]),
            .init(id: "turn:11", fields: [
                "record": .string("turn"), "id": .number(11), "kind": .string("talking"), "talkers": .array([]),
                "start": .number(Double(now - 200_000)), "end": .number(Double(now - 140_000)),
                "ending": .bool(false), "heard": .number(2), "mine": .null,
            ]),
            message(21, "N4XYZ", "good copy all", ageMs: 90_000),
            message(22, "K4QRS", "KG4VCF you are S9 here", ageMs: 30_000),
        ]
    }

    /// The catalogue's JSON from a conformance-suite session file: the
    /// `json` property of its `catalog` message.
    private static func catalogueJSON(path: String) -> String? {
        guard let data = FileManager.default.contents(atPath: path),
              let object = try? JSONSerialization.jsonObject(with: data) as? [String: Any] else {
            return nil
        }
        for step in object["steps"] as? [[String: Any]] ?? [] {
            guard let message = step["message"] as? [String: Any], message["key"] as? String == "catalog",
                  let properties = message["properties"] as? [[String: Any]],
                  let json = properties.first(where: { $0["name"] as? String == "json" })?["value"] as? String else {
                continue
            }
            return json
        }
        return nil
    }
}

/// The hold PTT's presses and releases, for the UI tests to read: shown as
/// the label of a tiny element, `pttHoldLog`, at the band's corner.
@MainActor
final class UITestHoldLog: ObservableObject {
    @Published private(set) var actions: [String] = []

    func record(_ action: PttHold.Action) {
        switch action {
        case .press:
            actions.append("press")
        case .release:
            actions.append("release")
        case .unkey:
            actions.append("unkey")
        }
    }

    /// The tiny element that carries the record.
    struct Label: View {
        @ObservedObject var log: UITestHoldLog

        var body: some View {
            Text(log.actions.isEmpty ? "none" : log.actions.joined(separator: ","))
                .font(.system(size: 1))
                .foregroundStyle(Color.clear)
                .frame(width: 1, height: 1)
                .accessibilityIdentifier("pttHoldLog")
                .allowsHitTesting(false)
        }
    }
}
/// Every ask to key (PTT, MOX, the hold PTT, TUNE), for the UI tests to
/// read: the label of a tiny element, `pttKeyLog`, at the band's corner.
@MainActor
final class UITestKeyLog: ObservableObject {
    @Published private(set) var asks: [String] = []

    func record(_ ask: String) {
        asks.append(ask)
    }

    struct Label: View {
        @ObservedObject var log: UITestKeyLog

        var body: some View {
            Text(log.asks.isEmpty ? "none" : log.asks.joined(separator: ","))
                .font(.system(size: 1))
                .foregroundStyle(Color.clear)
                .frame(width: 1, height: 1)
                .accessibilityIdentifier("pttKeyLog")
                .allowsHitTesting(false)
        }
    }
}
#endif
