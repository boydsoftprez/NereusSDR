// NereusSDR for iOS: Roundtable's digital voice modes and the switch button on the real screens, for comparing with the mockup
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-31: New. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2027-01-01: The callsign the Core's radio decoded.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// The real radio screen with Roundtable open, on a stand-in Core with
/// made-up stations in all five digital voice modes and one unknown. With
/// `NEREUS_ROUNDTABLE_VOICE_SHOTS` set to a directory, each picture is
/// written there as `rt-<shape>-<scene>.png`.
@Suite("Roundtable's digital voice modes on screen", .serialized)
@MainActor
struct RoundtableVoiceShotTests {
    private typealias Shape = DigitalVoiceShotTests.Shape
    private static let context = "fdvu-7249000"
    private nonisolated static let hz: Int64 = 7_249_000
    private static var directory: String {
        ProcessInfo.processInfo.environment["NEREUS_ROUNDTABLE_VOICE_SHOTS"] ?? ""
    }

    private struct Person {
        var call: String
        var voice: String?
        var hz = RoundtableVoiceShotTests.hz
        var dbm: Double? = nil
        var km: Double? = nil
    }

    private static let everyone = [
        Person(call: "W1TLK", voice: "NORAV2", dbm: -72, km: 210),
        Person(call: "W3PCE", voice: "PACEV1", dbm: -81, km: 640),
        Person(call: "VE3WOW", voice: "MONDRIAN1", dbm: -88, km: 1120),
        Person(call: "VE3WIDE/PORTABLE", voice: "MONDRIAN1", dbm: -93, km: 1190),
        Person(call: "K2RDE", voice: "RADEV2", dbm: -84, km: 820),
        Person(call: "N1RAD", voice: "RADEV1", dbm: -90, km: 940),
        Person(call: "K1OLD", voice: "FUTURE9", dbm: -96, km: 1400),
    ]

    /// Everyone on one frequency, `keyed` on the air. `you` puts this station's own row there.
    private static func scene(keyed: [String], you: String? = nil, link: FakeStation.RoundtableLink = .live,
                              more: Bool = false, own: Bool = false) -> FakeStation.RoundtableScene {
        let now = Int64(Date().timeIntervalSince1970 * 1000)
        var people = everyone
        if let you { people.append(Person(call: "KG4VCF", voice: you, dbm: -79, km: 5)) }
        let doubled = keyed.count > 1
        func text(_ voice: String?) -> LinkJSON { voice.map(LinkJSON.string) ?? .null }
        var records: [LinkMessage.RecordBatch.Record] = []
        for (index, person) in people.enumerated() {
            let ref = "r/\(index)"
            let on = keyed.contains(person.call)
            records.append(.init(id: "member:\(context)/\(ref)", fields: [
                "record": .string("member"), "ref": .string(ref), "sourceRoom": .string(context), "hz": .number(Double(person.hz)),
                "callsign": .string(person.call), "nth": .number(1), "grid": .string("FN42"),
                "km": person.km.map(LinkJSON.number) ?? .null, "bearingDeg": .number(39), "offsetHz": .number(Double(index * 3 - 6)),
                "joining": .bool(false), "away": .bool(false), "keyed": .bool(on), "software": .string("NereusSDR"),
                "softwareVersion": .string("2026.12.4"), "you": .bool(person.call == "KG4VCF"), "seq": .number(Double(index)),
                "voice": text(person.voice),
            ]))
            if let dbm = person.dbm, !on, !keyed.isEmpty {
                var reading = FakeStation.roundtableReading(ref: ref, dbm: dbm, t: now - Int64(1_000 + index * 2_000), turn: 40)
                reading.id = "reading:\(context)/\(ref)"
                reading.fields["sourceRoom"] = .string(context)
                records.append(reading)
            }
        }
        if !keyed.isEmpty {
            records.append(.init(id: "turn:40", fields: [
                "record": .string("turn"), "id": .number(40), "kind": .string(doubled ? "doubled" : "talking"),
                "talkers": .array(people.enumerated().filter { keyed.contains($0.element.call) }.map {
                    .object(["ref": .string("r/\($0.offset)"), "callsign": .string($0.element.call), "nth": .number(1),
                             "hz": .number(Double($0.element.hz)), "sourceRoom": .string(context),
                             "voice": text($0.element.voice)])
                }),
                "start": .number(Double(now - 95_000)), "end": .null, "ending": .bool(false), "heard": .number(6),
                "mine": .null, "sourceRoom": .string(context),
                "hz": .number(Double(people.first { keyed.contains($0.call) }?.hz ?? hz)),
            ]))
        }
        for (id, call, voice, ago) in [(38, "VE3WOW", "MONDRIAN1", 300), (37, "K1OLD", "FUTURE9", 600)] {
            var turn = FakeStation.roundtableTurn(id: Int64(id), start: now - Int64(ago * 1000), end: now - Int64(ago * 1000) + 42_000)
            turn.fields["talkers"] = .array([.object(["ref": .null, "callsign": .string(call), "nth": .number(1),
                                                      "voice": .string(voice), "sourceRoom": .string(context)])])
            turn.fields["sourceRoom"] = .string(context)
            turn.fields["hz"] = .number(Double(hz))
            records.append(turn)
        }
        func room(_ id: String, _ family: String, _ hz: Int64, _ stations: [(String, String?, Bool, Int64)]) -> [String: LinkJSON] {
            let on = stations.filter(\.2)
            var summary = FakeStation.roundtableSummary(id: id, members: stations.count,
                                                        state: on.count > 1 ? "doubled" : on.isEmpty ? "quiet" : "talking",
                                                        talkers: on.map(\.0))
            summary["band"] = .string("40m")
            summary["stations"] = .array(stations.enumerated().map { index, station in
                guard case .object(var fields) = FakeStation.roundtableStation(ref: "r/\(index)", callsign: station.0, sourceRoom: id,
                                                                               hz: station.3, family: family, keyed: station.2) else {
                    return .null
                }
                fields["voice"] = text(station.1)
                return .object(fields)
            })
            return summary
        }
        var rooms = [room(context, "fdvu", hz, people.map { ($0.call, $0.voice, keyed.contains($0.call), $0.hz) })]
        if more {
            rooms += [
                room("lsb-7225000", "lsb", 7_225_000, [("K4ABC", nil, true, 7_225_000), ("W2ABC", nil, false, 7_225_000)]),
                room("fdvu-7177000", "fdvu", 7_177_000, [("VE3WOW", "MONDRIAN1", true, 7_177_000), ("N4XYZ", "RADEV1", true, 7_177_000)]),
                room("fdvl-7190000", "fdvl", 7_190_000, [("W5ABC", "RADEV2", false, 7_190_000), ("K1OLD", nil, false, 7_190_000)]),
            ]
        }
        var scene = FakeStation.RoundtableScene(rooms: rooms, roomRecords: [context: records], link: link, linkSince: now - 12_000,
                                                sliceRooms: [0: nil])
        if own { scene.frequencyPresences = [0: context] }
        return scene
    }

    /// Someone not on Roundtable on the air, and the callsign the Core's radio decoded, or nil.
    private static func unknownScene(_ callsign: String?, mode: String = "PACE V1", ended: Bool = false, own: Bool = false,
                                     more: Bool = false) -> FakeStation.RoundtableScene {
        let decoded: LinkJSON? = callsign.map { .object(["callsign": .string($0), "mode": .string(mode)]) }
        var scene = scene(keyed: ["W1TLK"], you: own ? "PACEV1" : nil, more: more, own: own)
        scene.rooms[0]["state"] = .string(ended ? "quiet" : "unknown")
        scene.rooms[0]["talkers"] = .array([])
        scene.rooms[0]["decoded"] = ended ? nil : decoded
        if case .array(let stations)? = scene.rooms[0]["stations"] {
            scene.rooms[0]["stations"] = .array(stations.map { station in
                guard case .object(var fields) = station else { return station }
                fields["keyed"] = .bool(false)
                return .object(fields)
            })
        }
        scene.roomRecords[context] = scene.roomRecords[context]?.map { original in
            var record = original
            if record.fields["record"] == .string("member") { record.fields["keyed"] = .bool(false) }
            if record.id == "turn:40" {
                record.fields["kind"] = .string("unknown")
                record.fields["talkers"] = .array([])
                record.fields["decoded"] = decoded
                if ended { record.fields["end"] = .number(Double(Int64(Date().timeIntervalSince1970 * 1000) - 4_000)) }
            }
            return record
        }
        return scene
    }

    private func connected() async throws -> (AppModel, FakeStation) {
        let defaults = try #require(UserDefaults(suiteName: "RoundtableVoiceShotTests-\(UUID().uuidString)"))
        let model = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                             displaySettings: BandDisplaySettingsStore(defaults: defaults))
        model.main.transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let station = try FakeStation(additions: [.remoteTx, .roundtableFrequency])
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        try await MainScreenShotTests.fill(station)
        #expect(await ShotWait.until { model.main.slices.entries.count == 2 })
        // Slice B off the frequency everyone is on, whose tag its flag would stand on.
        await station.deliver(.delta(.init(key: "slice:1", properties: [.init(name: "frequency", value: .f64(7_261_000))])))
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        model.phoneSettings.roundtableFirstRunNoteSeen = true
        model.roundtable.activeSliceId = 0
        try await slice(model, station, mode: 1)
        try await station.deliverRoundtable(Self.scene(keyed: ["W1TLK"]))
        #expect(await ShotWait.until { model.roundtable.frequencyRows.contains { $0.id == Self.context } })
        return (model, station)
    }

    private func slice(_ model: AppModel, _ station: FakeStation, mode: Int64, hz: Int64 = 7_236_400,
                       locked: Bool = false) async throws {
        await station.deliver(.delta(.init(key: "slice:0", properties: [
            .init(name: "dspMode", value: .enumeration(mode)), .init(name: "frequency", value: .f64(Double(hz))),
            .init(name: "locked", value: .bool(locked)),
        ])))
        try #require(await ShotWait.until {
            let active = model.main.slices.active
            return active?.mode == Int(mode) && active?.slice.frequencyHz == Double(hz) && active?.locked == locked
        })
    }

    /// The Core keeps the slice write last sent for `property`.
    private func keep(_ property: String, _ value: LinkMessage.PropertyValue, _ station: FakeStation) async throws {
        let id = try #require(station.messages.reversed().lazy.compactMap { message -> UInt32? in
            guard case .propertyWrite(let write) = message, write.key == "slice:0",
                  write.properties.contains(where: { $0.name == property }) else { return nil }
            return write.writeId
        }.first)
        await station.deliver(.propertyResult(LinkMessage.PropertyResult(key: "slice:0", writeId: id, results: [
            .init(property: property, accepted: true, reason: "", value: .init(name: property, value: value)),
        ])))
        await station.deliver(.delta(.init(key: "slice:0", properties: [.init(name: property, value: value)])))
    }

    private func catalogue(_ json: String?, _ station: FakeStation, revision: Int64) async throws {
        await station.deliver(.delta(.init(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(try #require(json))),
            .init(ordinal: 1, name: "revision", value: .i64(revision)),
        ])))
    }

    private func makeWindow(_ content: some View, _ shape: Shape) throws -> UIWindow {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: shape.size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(content
            .environment(\.horizontalSizeClass, shape.iPad ? .regular : .compact)
            .environment(\.iPadLayout, IPadLayout.arrangement(horizontal: shape.iPad ? .regular : .compact, size: shape.size))
            .dynamicTypeSize(shape.type)
            .preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        window.layoutIfNeeded()
        let own = host.view.safeAreaInsets
        host.additionalSafeAreaInsets = UIEdgeInsets(top: shape.safeArea.top - own.top, left: -own.left,
                                                     bottom: shape.safeArea.bottom - own.bottom, right: -own.right)
        return window
    }

    private func close(_ window: UIWindow) {
        window.isHidden = true
        window.rootViewController = nil
    }

    private func element(_ id: String, _ window: UIWindow) async throws -> NSObject {
        var found: NSObject?
        _ = await ShotWait.until { found = SetupTypedEntryTests.element(id, in: window); return found != nil }
        return try #require(found, "no \(id)")
    }

    private func write(_ window: UIWindow, _ name: String) throws {
        guard !Self.directory.isEmpty else { return }
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        try #require(image.pngData()).write(to: URL(fileURLWithPath: Self.directory).appendingPathComponent("\(name).png"))
    }

    /// The radio screen with the frequency in view, by a tap on its tag.
    /// `before` runs with the band drawn and nothing opened yet.
    private func openView(_ model: AppModel, _ shape: Shape, column: Bool, own: Bool = false,
                          before: ((UIWindow) async throws -> Void)? = nil) async throws -> UIWindow {
        let window = try makeWindow(VoiceShotRoot(model: model, columnShown: column), shape)
        let draw = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        BandFlagShotTests.feed(model.main.band, width: draw.requestedPixels, lines: Int(shape.size.height * 3))
        try await ShotWait.requireBandShown(model.main.band, in: window, after: draw)
        try await before?(window)
        if !(own && column) {
            #expect(try await element("roundtableTag.\(Self.context)", window).accessibilityActivate())
        }
        if !own {
            #expect(await ShotWait.until { model.roundtable.readingRoomId == Self.context })
        }
        _ = try await element("roundtableViewHead", window)
        #expect(await ShotWait.until { model.roundtable.cardData(context: Self.context).onFrequency.count >= 7 })
        try await Task.sleep(for: .milliseconds(700))
        return window
    }

    @Test("the switch on the real screen: the mode, then the frequency, back on your own, and nothing that keys")
    func switchFlow() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        let shape: Shape = UIDevice.current.userInterfaceIdiom == .pad ? .sideways : .phone
        let window = try await openView(model, shape, column: false)
        defer { close(window) }
        let head = try await element("roundtableViewHead", window)
        #expect(head.accessibilityLabel?.contains("W1TLK") == true && head.accessibilityLabel?.contains("NORA V2") == true)
        let button = try await element("roundtableViewSwitch", window)
        #expect(button.accessibilityLabel == "Switch slice A to NORA V2")
        #expect(button.accessibilityHint == "W1TLK is on NORA V2. This tunes your slice there and changes the mode.")
        #expect(SetupTypedEntryTests.element("roundtableViewTune", in: window) == nil)
        #expect(SetupTypedEntryTests.element("roundtableViewSwitchReason", in: window) == nil)

        let before = station.messages.count
        func writes() -> [String] {
            station.messages.dropFirst(before).compactMap { message in
                if case .propertyWrite(let write) = message {
                    return write.key + " " + write.properties.map(\.name).joined(separator: ",")
                }
                return nil
            }
        }
        #expect(button.accessibilityActivate())
        #expect(await ShotWait.until { writes() == ["slice:0 dspMode"] })
        // As the Core answers: the mode is kept, and only then does the frequency go.
        try await keep("dspMode", .enumeration(16), station)
        #expect(await ShotWait.until { writes() == ["slice:0 dspMode", "slice:0 frequency"] })
        try await keep("frequency", .f64(Double(Self.hz)), station)
        #expect(await ShotWait.until { model.roundtable.readingRoomId == nil && model.roundtable.activeContext?.id == Self.context })
        // The view stays up, now on your own frequency, with nothing left to switch.
        _ = try await element("roundtableViewHead", window)
        #expect(await ShotWait.until { SetupTypedEntryTests.element("roundtableViewSwitch", in: window) == nil })
        #expect(SetupTypedEntryTests.element("roundtableViewTune", in: window) == nil)
        let verbs = Set(station.messages.dropFirst(before).compactMap { AccessoryPagesTests.invoke($0)?.verb })
        #expect(verbs.allSatisfy { $0.hasPrefix("roundtable.") || $0.hasPrefix("records.") || $0 == FakeStation.barrierVerb },
                "sent \(verbs.sorted())")
        #expect(!model.main.transmit.ptt.transmitting)

        // Locked, it stays where it was, gray, with its reason in sight.
        try await station.deliverRoundtable(Self.scene(keyed: ["VE3WOW"], own: true))
        try await slice(model, station, mode: 16, hz: Self.hz, locked: true)
        let gray = try await element("roundtableViewSwitch", window)
        #expect(gray.accessibilityLabel == "Switch slice A to MONDRIAN" && gray.accessibilityTraits.contains(.notEnabled))
        #expect(try await element("roundtableViewSwitchReason", window).accessibilityLabel == "Slice A is locked")
        await model.disconnect()
    }

    /// The other places the button stands: a frequency opened from Tools, your own frequency, and the iPad's applet.
    @Test("the switch pressed in Tools' room, on your own frequency and in the iPad's applet", arguments: ["room", "own", "applet"])
    func switchElsewhere(_ place: String) async throws {
        let pad = UIDevice.current.userInterfaceIdiom == .pad
        guard pad || place != "applet" else { return }
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        let shape: Shape = pad ? .sideways : .phone
        let own = place == "own"
        if own {
            try await station.deliverRoundtable(Self.scene(keyed: ["VE3WOW"], you: "NORAV2", own: true))
            try await slice(model, station, mode: 16, hz: Self.hz)
            #expect(await ShotWait.until { model.roundtable.activeContext?.id == Self.context })
        }
        let window = place == "room"
            ? try makeWindow(RoundtableToolsRoomPage(roundtable: model.roundtable, slices: model.main.slices,
                                                     transmit: model.main.transmit, roomId: Self.context,
                                                     stationCallsign: "KG4VCF"), shape)
            : try await openView(model, shape, column: place == "applet", own: own)
        defer { close(window) }
        let button = try await element("roundtableViewSwitch", window)
        #expect(button.accessibilityLabel == "Switch slice A to \(own ? "MONDRIAN" : "NORA V2")" && !button.accessibilityTraits.contains(.notEnabled))
        let before = station.messages.count
        func writes() -> [String] {
            station.messages.dropFirst(before).compactMap { message in
                guard case .propertyWrite(let write) = message else { return nil }
                return write.key + " " + write.properties.map(\.name).joined(separator: ",")
            }
        }
        #expect(button.accessibilityActivate())
        #expect(await ShotWait.until { writes() == ["slice:0 dspMode"] }, "\(writes())")
        try await keep("dspMode", .enumeration(own ? 18 : 16), station)
        if !own {
            #expect(await ShotWait.until { writes() == ["slice:0 dspMode", "slice:0 frequency"] }, "\(writes())")
            try await keep("frequency", .f64(Double(Self.hz)), station)
        }
        #expect(await ShotWait.until { SetupTypedEntryTests.element("roundtableViewSwitch", in: window) == nil }, "the switch stays")
        #expect(!model.main.transmit.ptt.transmitting)
        await model.disconnect()
    }

    /// On the air with this phone's PTT idle: by VOX, from the Core's own window, or keyed by another device.
    @Test("on the air by any other key, the switch and Tune are gray and a press moves nothing",
          arguments: ["view", "room", "own", "applet"])
    func onAirByAnotherKey(_ place: String) async throws {
        let pad = UIDevice.current.userInterfaceIdiom == .pad
        guard pad || place != "applet" else { return }
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        let shape: Shape = pad ? .sideways : .phone
        let own = place == "own"
        if own {
            try await station.deliverRoundtable(Self.scene(keyed: ["VE3WOW"], you: "NORAV2", own: true))
            try await slice(model, station, mode: 16, hz: Self.hz)
            #expect(await ShotWait.until { model.roundtable.activeContext?.id == Self.context })
        }
        let window = place == "room"
            ? try makeWindow(RoundtableToolsRoomPage(roundtable: model.roundtable, slices: model.main.slices,
                                                     transmit: transmit, roomId: Self.context, stationCallsign: "KG4VCF"), shape)
            : try await openView(model, shape, column: place == "applet", own: own)
        defer { close(window) }
        func enabled(_ id: String) -> Bool? {
            SetupTypedEntryTests.element(id, in: window).map { !$0.accessibilityTraits.contains(.notEnabled) }
        }
        func onAir(_ on: Bool, by device: String = "") async {
            await station.deliver(.delta(.init(key: "radio", properties: [.init(name: "transmitting", value: .bool(on))])))
            await station.deliver(TransmitScreenTests.txStateDelta(
                TransmitScreenTests.holder(on ? device : "", short: on && !device.isEmpty ? "Desk" : "", keyed: on && !device.isEmpty)))
            #expect(await ShotWait.until { transmit.coreOnAir == on && (transmit.onAirElsewhere != nil) == (on && !device.isEmpty) })
        }
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState", properties: TransmitScreenTests.holder("", short: "", keyed: false))))
        #expect(await ShotWait.until { enabled("roundtableViewSwitch") == true })
        // What the finger came down on, before the radio went on the air.
        let offer = RoundtableVoiceSwitch.offer(model.roundtable.cardData(context: Self.context), slices: model.main.slices,
                                                transmitting: transmit.onAirAnywhere, linkUp: true)
        #expect(offer.enabled)
        let before = station.messages.count
        for device in ["", "A1B2C3D4E5F60718"] {
            await onAir(true, by: device)
            #expect(!transmit.ptt.transmitting && transmit.onAirAnywhere)
            #expect(await ShotWait.until { enabled("roundtableViewSwitch") == false }, "the switch is not gray")
            try write(window, "rt-on-air-switch-\(place)")
            #expect(try await element("roundtableViewSwitchReason", window).accessibilityLabel == "Not while you transmit")
            _ = try await element("roundtableViewSwitch", window).accessibilityActivate()
            model.main.slices.switchVoice(offer, transmitting: transmit.onAirAnywhere) { Issue.record("switched on the air") }
            await onAir(false)
            #expect(await ShotWait.until { enabled("roundtableViewSwitch") == true }, "the switch stays gray")
        }
        if !own {
            // Nothing to switch to: Tune stands there instead, by the same rule.
            let tune = place == "room" ? "roundtableTuneHere" : "roundtableViewTune"
            try await station.deliverRoundtable(Self.scene(keyed: ["K1OLD"]))
            #expect(await ShotWait.until { enabled(tune) == true })
            await onAir(true)
            #expect(await ShotWait.until { enabled(tune) == false }, "Tune is not gray")
            try write(window, "rt-on-air-tune-\(place)")
            if place == "room" {
                #expect(try await element(tune, window).accessibilityHint == "Not while you transmit")
                #expect(try await element("roundtableTuneHereReason", window).accessibilityLabel == "Not while you transmit")
            }
            _ = try await element(tune, window).accessibilityActivate()
            model.main.slices.tune(toHz: Self.hz, family: "fdvu")
        }
        // Long enough for a write to have gone.
        try await Task.sleep(for: .milliseconds(500))
        let sent = station.messages.dropFirst(before)
        #expect(!sent.contains { if case .propertyWrite = $0 { true } else { false } }, "wrote a property")
        let keys = sent.compactMap { AccessoryPagesTests.invoke($0)?.verb }.filter { $0.hasPrefix("tx.") }
        #expect(keys.isEmpty, "sent \(keys)")
        await model.disconnect()
    }

    @Test("an unknown turn the Core's radio decoded: VoiceOver's words on the band and in the view, and Unknown again without it")
    func decodedOnScreen() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        try await station.deliverRoundtable(Self.unknownScene("VA3WTB", own: true))
        try await slice(model, station, mode: 17, hz: Self.hz)
        #expect(await ShotWait.until { model.roundtable.activeContext?.id == Self.context })
        let shape: Shape = UIDevice.current.userInterfaceIdiom == .pad ? .sideways : .phone
        let spoken = "VA3WTB, PACE V1, decoded by your radio"
        let window = try await openView(model, shape, column: false, own: true) { opened in
            let line = try await self.element("roundtableLineA", opened)
            #expect(line.accessibilityLabel?.hasSuffix(spoken) == true, "\(line.accessibilityLabel ?? "")")
            let tag = try await self.element("roundtableTag.\(Self.context)", opened)
            #expect(tag.accessibilityLabel?.contains("VA3WTB") == true && tag.accessibilityLabel?.contains("decoded by your radio") == true,
                    "\(tag.accessibilityLabel ?? "")")
        }
        defer { close(window) }
        func label(_ id: String) -> String { SetupTypedEntryTests.element(id, in: window)?.accessibilityLabel ?? "" }
        #expect(await ShotWait.until { label("roundtableViewHead").contains(spoken) }, "\(label("roundtableViewHead"))")
        #expect(label("roundtableDecodedNote") == "Decoded by your radio \u{00B7} not on Roundtable")
        // The next record without the name.
        try await station.deliverRoundtable(Self.unknownScene(nil, own: true))
        #expect(await ShotWait.until { label("roundtableViewHead").contains("Unknown signal") }, "\(label("roundtableViewHead"))")
        #expect(SetupTypedEntryTests.element("roundtableDecodedNote", in: window) == nil)
        #expect(label("roundtableLineA").contains("Unknown") && !label("roundtableLineA").contains("decoded"))
        // A known talker has no such line.
        try await station.deliverRoundtable(Self.scene(keyed: ["VE3WOW"], you: "PACEV1", own: true))
        #expect(await ShotWait.until { label("roundtableViewHead").contains("VE3WOW") })
        #expect(SetupTypedEntryTests.element("roundtableDecodedNote", in: window) == nil)
        await model.disconnect()
    }

    /// Set NEREUS_ROUNDTABLE_VOICE_SHOTS to a folder to run this and write its pictures there.
    @Test("shots: the callsign the Core's radio decoded, on the band, in the view, the room and the lists",
          .enabled(if: !(ProcessInfo.processInfo.environment["NEREUS_ROUNDTABLE_VOICE_SHOTS"] ?? "").isEmpty),
          .timeLimit(.minutes(10)))
    func decodedShots() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        let pad = UIDevice.current.userInterfaceIdiom == .pad
        let shapes: [Shape] = pad ? [.upright, .sideways] : [.phone, .zoomed, .zoomed.at(.accessibility5, "largest-text")]

        /// The band alone, the view over it, and on a phone the sheet at full height.
        func shoot(_ name: String, _ shape: Shape, column: Bool = false, own: Bool) async throws {
            let window = try await openView(model, shape, column: column, own: own) { opened in
                try await Task.sleep(for: .milliseconds(500))
                try self.write(opened, "decoded-\(shape.name)-\(name)-band")
            }
            try write(window, "decoded-\(shape.name)-\(name)-view")
            if !pad {
                _ = try await element("roundtableHandle", window).accessibilityActivate()
                try await Task.sleep(for: .milliseconds(600))
                try write(window, "decoded-\(shape.name)-\(name)-full")
            }
            close(window)
            if model.roundtable.readingRoomId != nil {
                await model.roundtable.backToSlice()
                #expect(await ShotWait.until { model.roundtable.readingRoomId == nil })
            }
        }

        // Another frequency than the slice's.
        for (name, call, mode) in [("other", "VA3WTB", "PACE V1"), ("other-long", "VE3WIDE/PORTABLE", "MONDRIAN")] {
            try await station.deliverRoundtable(Self.unknownScene(call, mode: mode))
            #expect(await ShotWait.until { model.roundtable.frequencyRows.first { $0.id == Self.context }?.decoded?.callsign == call })
            for shape in shapes { try await shoot(name, shape, own: false) }
        }
        // The lists, and the room from Tools.
        try await station.deliverRoundtable(Self.unknownScene("VA3WTB", more: true))
        #expect(await ShotWait.until { model.roundtable.frequencyRows.count >= 4 })
        for shape in shapes {
            let list = try makeWindow(ScrollView {
                RoundtableToolsPage(roundtable: model.roundtable, slices: model.main.slices, open: { _ in }).padding(12)
            }.background(ChromeColours.page), shape)
            await ShotWait.laidOut(list)
            try write(list, "decoded-\(shape.name)-tools")
            close(list)
            for ended in [false, true] {
                try await station.deliverRoundtable(Self.unknownScene("VA3WTB", ended: ended, more: true))
                let room = try makeWindow(RoundtableToolsRoomPage(roundtable: model.roundtable, slices: model.main.slices,
                                                                  transmit: model.main.transmit, roomId: Self.context,
                                                                  stationCallsign: "KG4VCF"), shape)
                #expect(await ShotWait.until { (model.roundtable.room?.members.count ?? 0) >= 7 })
                try await Task.sleep(for: .milliseconds(700))
                try write(room, "decoded-\(shape.name)-room\(ended ? "-ended" : "")")
                close(room)
                #expect(await ShotWait.until { model.roundtable.readingRoomId == nil })
            }
            try await station.deliverRoundtable(Self.unknownScene("VA3WTB", more: true))
            if pad {
                let wide = try makeWindow(RoundtableWideApplet(roundtable: model.roundtable, transmit: model.main.transmit,
                                                               slices: model.main.slices, stationCallsign: "KG4VCF", toggleWide: {},
                                                               firstRunNoteSeen: .constant(true), askFirstRun: {}), shape)
                await ShotWait.laidOut(wide)
                try write(wide, "decoded-\(shape.name)-widen")
                close(wide)
            }
        }
        // The slice's own frequency: the flag's line, and on an iPad the card.
        for (name, call, mode, ended) in [("own", "VA3WTB", "PACE V1", false), ("own-long", "VE3WIDE/PORTABLE", "MONDRIAN", false),
                                          ("own-ended", "VA3WTB", "PACE V1", true)] {
            try await station.deliverRoundtable(Self.unknownScene(call, mode: mode, ended: ended, own: true))
            try await slice(model, station, mode: 17, hz: Self.hz)
            #expect(await ShotWait.until { model.roundtable.activeContext?.id == Self.context })
            for shape in shapes {
                try await shoot(name, shape, own: true)
                if pad, shape.size.width > shape.size.height { try await shoot(name + "-applet", shape, column: true, own: true) }
            }
        }
        await model.disconnect()
    }

    /// Set NEREUS_ROUNDTABLE_VOICE_SHOTS to a folder to run this and write its pictures there.
    @Test("shots: the frequency, the room, the list and the button in each case",
          .enabled(if: !(ProcessInfo.processInfo.environment["NEREUS_ROUNDTABLE_VOICE_SHOTS"] ?? "").isEmpty),
          .timeLimit(.minutes(15)))
    func shots() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        let pad = UIDevice.current.userInterfaceIdiom == .pad
        let shapes: [Shape] = pad ? [.upright, .sideways] : [.phone, .small, .zoomed, .zoomed.at(.accessibility5, "largest-text")]

        // The applet column shows only sideways.
        func shoot(_ name: String, _ shape: Shape, column: Bool = false, own: Bool = false,
                   then: (() async throws -> Void)? = nil) async throws {
            let window = try await openView(model, shape, column: column, own: own)
            if let then {
                try await then()
                try await Task.sleep(for: .milliseconds(500))
            }
            try write(window, "rt-\(shape.name)-\(name)")
            if !pad, !own {
                // Full height, where everyone and what they hear fits.
                _ = try await element("roundtableHandle", window).accessibilityActivate()
                try await Task.sleep(for: .milliseconds(600))
                try write(window, "rt-\(shape.name)-\(name)-full")
            }
            close(window)
            if model.roundtable.readingRoomId != nil {
                await model.roundtable.backToSlice()
                #expect(await ShotWait.until { model.roundtable.readingRoomId == nil })
            }
        }
        for shape in shapes {
            try await shoot("switch-nora", shape)
            if shape.size.width > shape.size.height { try await shoot("switch-nora-applet", shape, column: true) }
        }
        // The widest name with a six character call, then with a long one, then an unknown mode.
        for (name, call) in [("switch-mondrian", "VE3WOW"), ("switch-mondrian-long", "VE3WIDE/PORTABLE"),
                             ("tune-unknown", "K1OLD"), ("switch-rade", "K2RDE")] {
            try await station.deliverRoundtable(Self.scene(keyed: [call]))
            for shape in shapes { try await shoot(name, shape) }
        }
        try await station.deliverRoundtable(Self.scene(keyed: ["W1TLK", "VE3WOW"]))
        try await shoot("tune-double", shapes[0])
        try await station.deliverRoundtable(Self.scene(keyed: ["W1TLK"]))
        try await slice(model, station, mode: 1, locked: true)
        try await shoot("gray-locked", shapes[0])
        try await slice(model, station, mode: 1)
        try await catalogue(ModesTabBindingTests.withoutVoiceModes(ModesTabBindingTests.anan), station, revision: 50)
        #expect(await ShotWait.until { model.main.slices.catalog?.offeredModes.contains { $0.id == 16 } == false })
        for shape in shapes { try await shoot("gray-older-core", shape) }
        try await catalogue(ModesTabBindingTests.catalogueJSON(ModesTabBindingTests.anan), station, revision: 51)
        #expect(await ShotWait.until { model.main.slices.catalog?.offeredModes.contains { $0.id == 16 } == true })
        // The same mode elsewhere: Tune, as ever.
        try await slice(model, station, mode: 16)
        try await shoot("tune-same-mode", shapes[0])

        // On your own frequency: the switch, then nothing once the modes match.
        try await station.deliverRoundtable(Self.scene(keyed: ["VE3WOW"], you: "NORAV2", own: true))
        try await slice(model, station, mode: 16, hz: Self.hz)
        #expect(await ShotWait.until { model.roundtable.activeContext?.id == Self.context })
        for shape in shapes {
            try await shoot("own-switch", shape, own: true)
            if shape.size.width > shape.size.height { try await shoot("own-switch-applet", shape, column: true, own: true) }
        }
        try await station.deliverRoundtable(Self.scene(keyed: ["W1TLK"], you: "NORAV2", own: true))
        try await shoot("own-same-mode", shapes[0], own: true)
        try await station.deliverRoundtable(Self.scene(keyed: ["KG4VCF"], you: "NORAV2", own: true))
        try await shoot("own-you-talking", shapes[0], own: true)
        try await station.deliverRoundtable(Self.scene(keyed: [], you: "NORAV2", own: true))
        try await shoot("own-quiet", shapes[0], own: true)
        // The server goes away with the view open: a tag cannot be tapped by then.
        try await station.deliverRoundtable(Self.scene(keyed: ["VE3WOW"], you: "NORAV2", own: true))
        try await shoot("own-reconnecting", shapes[0], own: true) {
            try await station.deliverRoundtable(Self.scene(keyed: ["VE3WOW"], you: "NORAV2", link: .reconnecting, own: true))
        }

        // Tools: the list of frequencies, and one frequency's room.
        try await slice(model, station, mode: 1)
        try await station.deliverRoundtable(Self.scene(keyed: ["VE3WOW"], more: true))
        #expect(await ShotWait.until { model.roundtable.frequencyRows.count >= 4 })
        for shape in shapes {
            let list = try makeWindow(ScrollView {
                RoundtableToolsPage(roundtable: model.roundtable, slices: model.main.slices, open: { _ in }).padding(12)
            }.background(ChromeColours.page), shape)
            await ShotWait.laidOut(list)
            try write(list, "rt-\(shape.name)-list")
            close(list)
            let room = try makeWindow(RoundtableToolsRoomPage(roundtable: model.roundtable, slices: model.main.slices,
                                                          transmit: model.main.transmit, roomId: Self.context,
                                                          stationCallsign: "KG4VCF"), shape)
            #expect(await ShotWait.until { (model.roundtable.room?.members.count ?? 0) >= 7 })
            try await Task.sleep(for: .milliseconds(700))
            try write(room, "rt-\(shape.name)-room")
            close(room)
            #expect(await ShotWait.until { model.roundtable.readingRoomId == nil })
        }
        if !pad { try await cases() }
        await model.disconnect()
    }

    /// Every case of the button, as the bar draws it at the narrowest width.
    private func cases() async throws {
        let base = RoundtableVoiceSwitch.Input(otherTalking: true, talker: "W1TLK", voice: "NORAV2", family: "fdvu",
                                               talkerHz: Self.hz, hasSlice: true, sliceName: "A", sliceMode: 1, sliceHz: 7_236_400,
                                               offered: Set(0...18))
        func with(_ change: (inout RoundtableVoiceSwitch.Input) -> Void) -> RoundtableVoiceSwitch {
            var input = base
            change(&input)
            return RoundtableVoiceSwitch.offer(input)
        }
        let offers: [(String, RoundtableVoiceSwitch)] = [
            ("Other mode", with { _ in }), ("Same frequency", with { $0.sliceHz = Self.hz }),
            ("RADE V1 LSB", with { $0.voice = "RADEV1"; $0.family = "fdvl" }),
            ("Not connected", with { $0.connected = false }), ("Transmitting", with { $0.transmitting = true }),
            ("Listening only", with { $0.listenOnly = true }), ("Locked", with { $0.locked = true }),
            ("Older Core", with { $0.offered = [] }), ("No RADE V2", with { $0.voice = "RADEV2"; $0.offered = [12] }),
        ]
        let shape = Shape(name: "iphone-320", size: CGSize(width: 320, height: 760), safeArea: .zero)
        let window = try makeWindow(VStack(alignment: .leading, spacing: 2) {
            ForEach(offers, id: \.0) { name, offer in
                Text(name).font(.system(size: 10)).foregroundStyle(RoundtableColours.dim2)
                RoundtableVoiceSwitchButton(offer: offer) {}
            }
        }.padding(10).frame(maxHeight: .infinity, alignment: .top).background(RoundtableColours.ground), shape)
        await ShotWait.laidOut(window)
        try write(window, "rt-iphone-320-button-cases")
        close(window)
    }
}

private struct VoiceShotRoot: View {
    @ObservedObject var model: AppModel
    let columnShown: Bool

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, columnShown: columnShown)
                TabBar(selection: .constant(.panadapter), sideways: proxy.size.width > proxy.size.height)
            }
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
