// NereusSDR for iOS: the link's control fixtures, decoded and written again by the app's codec
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-19: Check station TCI v3 spot clicks. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-12-12: Pin the five negotiated Core commands for zero beat, HF-Auto,
//   audio tools and USB BCD. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-30: Guarded version2 frequency verbs retain typed metadata. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: Roundtable's thirteen verbs pinned. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-26: CW transmit, the four remote CW verbs pinned.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recordings: the thirty recordings.*, voiceKeyer.* and dsr.* verbs
//   counted. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-22: txProfile.import (transmitSettingsVersion 17) pinned.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Transverters (VHF0-VHF13): the five transverter.* verbs. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import LinkTestSupport
import Testing
@testable import NereusLink

/// Link document section 16.2: each end decodes `wire`; when `decodes` is
/// true it encodes the result again and the two compare equal after
/// parsing, key order ignored. Every control fixture applies to both ends.
@Suite struct LinkConformanceControlTests {
    private struct ControlFixture {
        let id: String
        let from: String
        let wire: LinkJSON
        let decodes: Bool
    }

    /// Every control fixture of the suite. The several-devices kinds,
    /// `confirm.request` and `notice`, are the app's from Task 56c, which
    /// declares `sessionHolder`.
    private static func controlFixtures() throws -> [ControlFixture] {
        try LinkFixtureLoader.manifest().filter { $0.kind == "control" }.map { fixture in
            let object = try LinkFixtureLoader.jsonObject(at: LinkFixtureLoader.root.appendingPathComponent(fixture.file))
            let unknown = Set(object.keys).subtracting(["from", "wire", "decodes"])
            if let key = unknown.sorted().first {
                throw LinkFixtureLoader.Malformed(description: "\(fixture.id): unknown field \"\(key)\"")
            }
            guard let from = object["from"] as? String, from == "station" || from == "client",
                  let wire = object["wire"], let decodes = object["decodes"] as? Bool else {
                throw LinkFixtureLoader.Malformed(description: "\(fixture.id): from, wire or decodes is missing")
            }
            return ControlFixture(id: fixture.id, from: from, wire: try LinkJSON(foundation: wire), decodes: decodes)
        }
    }

    private static func surface() throws -> [String: Any] {
        try LinkFixtureLoader.jsonObject(at: LinkFixtureLoader.root.appendingPathComponent("surface.json"))
    }

    @Test func everyControlFixtureDecodesAndEncodesAgain() throws {
        let fixtures = try Self.controlFixtures()
        #expect(fixtures.count == 71)
        #expect(Set(fixtures.map(\.id)).count == fixtures.count)
        #expect(fixtures.contains { $0.id == "control-client-diversity-set-target" })
        // A spot on 2 m, band 27 (band2mVersion 1).
        #expect(fixtures.contains { $0.id == "control-station-record-batch-band-2m" })
        // A record stream's batch, and one whose upsert has no id (refused);
        // the spots with the Core's resolved mode, and FreeDV Reporter's stations with their bands.
        for id in ["control-station-record-batch", "control-record-batch-upsert-without-id",
                   "control-station-record-batch-resolved-mode", "control-station-freedv-stations-band"] {
            #expect(fixtures.contains { $0.id == id }, "\(id)")
        }
        for id in ["control-station-confirm-request", "control-station-notice", "control-notice-take-back-not-bool"] {
            #expect(fixtures.contains { $0.id == id }, "\(id)")
        }
        for fixture in fixtures {
            let text = fixture.wire.compactText
            if fixture.decodes {
                let message: LinkMessage
                do {
                    message = try LinkCodec.decode(text)
                } catch {
                    Issue.record("\(fixture.id): did not decode: \(error)")
                    continue
                }
                let again = try LinkJSON.parse(LinkCodec.encode(message))
                #expect(again == fixture.wire, "\(fixture.id): encoded again as \(again.compactText)")
            } else {
                #expect(throws: LinkCodecError.self, "\(fixture.id) must be refused") {
                    try LinkCodec.decode(text)
                }
            }
        }
    }


    /// The band stack's thirteen verbs, whose names, kinds and optional
    /// arguments the phone sends as the surface declares them. `ids` is JSON
    /// text, since the link has no list kind.
    @Test func bandStackVerbsKeepTheirTypedMetadata() throws {
        let commands = try #require(try Self.surface()["commands"] as? [[String: Any]])
        let expected: [(verb: String, names: [String], kinds: [String], optional: Set<String>)] = [
            ("bandStack.press", ["sliceId", "band", "direction", "viewCenterHz", "viewSpanHz"], ["i64", "utf8", "utf8", "i64", "i64"], ["viewCenterHz", "viewSpanHz"]),
            ("bandStack.step", ["sliceId", "direction", "viewCenterHz", "viewSpanHz"], ["i64", "utf8", "i64", "i64"], ["viewCenterHz", "viewSpanHz"]),
            ("bandStack.goTo", ["sliceId", "entryId", "viewCenterHz", "viewSpanHz"], ["i64", "utf8", "i64", "i64"], ["viewCenterHz", "viewSpanHz"]),
            ("bandStack.add", ["sliceId", "viewCenterHz", "viewSpanHz"], ["i64", "i64", "i64"], ["viewCenterHz", "viewSpanHz"]),
            ("bandStack.saveHere", ["sliceId", "entryId", "viewCenterHz", "viewSpanHz"], ["i64", "utf8", "i64", "i64"], ["viewCenterHz", "viewSpanHz"]),
            ("bandStack.edit", ["entryId", "name", "locked"], ["utf8", "utf8", "bool"], ["name", "locked"]),
            ("bandStack.delete", ["entryId"], ["utf8"], []),
            ("bandStack.reorder", ["band", "ids"], ["utf8", "utf8"], []),
            ("bandStack.setReturn", ["band", "mode", "entryId"], ["utf8", "utf8", "utf8"], ["entryId"]),
            ("bandStack.clear", ["band"], ["utf8"], ["band"]),
            ("bandStack.reseed", [], [], []),
            ("bandStack.options", ["dupeProtection", "expiryMinutes", "dwellSeconds"], ["bool", "i64", "i64"], ["dupeProtection", "expiryMinutes", "dwellSeconds"]),
            ("bandStack.restoreExpired", ["batchId"], ["utf8"], []),
        ]
        #expect(commands.filter { ($0["verb"] as? String)?.hasPrefix("bandStack.") == true }.count == expected.count)
        for entry in expected {
            let command = try #require(commands.first { $0["verb"] as? String == entry.verb }, "\(entry.verb)")
            #expect(command["capability"] as? String == "bandStackVersion", "\(entry.verb)")
            #expect((command["capabilityVersion"] as? NSNumber)?.intValue == 1, "\(entry.verb)")
            #expect((command["minMinor"] as? NSNumber)?.intValue == 11, "\(entry.verb)")
            let arguments = try #require(command["arguments"] as? [[String: Any]], "\(entry.verb)")
            #expect(arguments.compactMap { $0["name"] as? String } == entry.names, "\(entry.verb)")
            #expect(arguments.compactMap { $0["kind"] as? String } == entry.kinds, "\(entry.verb)")
            let optional = arguments.filter { $0["optional"] as? Bool == true }.compactMap { $0["name"] as? String }
            #expect(Set(optional) == entry.optional, "\(entry.verb)")
        }
    }

    /// New verbs retain their exact minor, capability and typed argument contracts.
    @Test func integratedCommandsKeepTheirTypedMetadata() throws {
        let commands = try #require(try Self.surface()["commands"] as? [[String: Any]])
        // Core 31d51c0a4 adds the rotor's seven verbs; refreshRotorPorts is the eighth.
        // Roundtable adds its thirteen roundtable.* verbs.
        // Remote CW adds cw.send, cw.memory, cw.stop and cw.key; hot keys add cw.paddle.
        // The band stack adds its thirteen bandStack.* verbs and the SSB Mod
        // Monitor adds txSsbModMonitor.reset.
        // Recordings add ten recordings.* verbs (recordingsVersion 1), ten
        // voiceKeyer.* verbs (3), and eight dsr.* verbs with
        // recordings.saveSoundOnly and recordings.openStretch (4).
        // Import of one TX profile adds txProfile.import (transmitSettingsVersion 17).
        // Zero beat adds one slice command. StationServer handles HF-Auto, the two
        // audio tools commands and USB BCD before generic command dispatch.
        // SessionCommandDispatcher.cpp:1145-1147 adds the station TCI v3 spot click.
        // Diversity v2 adds automatic nulling and keeps the v1 target command.
        // Transverters add their five transverter.* verbs, which the phone does not send.
                // PA gain calibration adds startPaGainCalibration and paGainCalibration,
        // and power limits add setPowerLimit.
        // The WaveNode meter adds waveNode.meter, and the HF-Auto buttons
        // hfAuto.control. The AMP button adds setOutputAmp.
        // Receive plugins phase 2 adds the five rxPlugins.* verbs.
        // The station log adds logbook.exchange.v2. Its version 1 and the
        // Wavelog settings were always taken and are listed since then.
        // The HamDV map adds four hamdv.* verbs.
        #expect(commands.count == 269)
        #expect(Set(commands.compactMap { $0["verb"] as? String }).count == commands.count)
        let expected: [(verb: String, capability: String, version: Int, names: [String], kinds: [String])] = [
            ("diversity.setAutoNull", "diversityControlVersion", 2,
             ["enabled", "stateRevision", "sourceSliceId", "sourceIncarnation", "sourceControlRevision"],
             ["bool", "i64", "i64", "i64", "i64"]),
            ("transverter.add", "transvertersVersion", 1, [], []),
            ("transverter.set", "transvertersVersion", 1, ["slot", "fields"], ["i64", "utf8"]),
            ("transverter.remove", "transvertersVersion", 1, ["slot"], ["i64"]),
            ("transverter.setTunePower", "transvertersVersion", 1, ["enabled"], ["bool"]),
            ("transverter.setPower", "transvertersVersion", 1, ["slot", "percent"], ["i64", "i64"]),
            ("diversity.setTarget", "diversityControlVersion", 1,
             ["enabled", "stateRevision", "sourceSliceId", "sourceIncarnation", "sourceControlRevision",
              "targetSliceId", "targetIncarnation", "targetControlRevision"],
             ["bool", "i64", "i64", "i64", "i64", "i64", "i64", "i64"]),
            ("setOutputAmp", "outputPinsVersion", 1, ["on"], ["bool"]),
            ("tx.setMicSource", "radioMicVersion", 2, ["source"], ["utf8"]),
            ("txSsbModMonitor.reset", "txSsbModMonitorVersion", 1, ["source"], ["i64"]),
            ("setStationCatChannel", "stationCatVersion", 1, ["channel", "config"], ["i64", "utf8"]),
            ("setStationCatGlobal", "stationCatVersion", 1, ["config"], ["utf8"]),
            ("testStationCatCommand", "stationCatVersion", 1,
             ["requestId", "channel", "command"], ["i64", "i64", "utf8"]),
            ("refreshStationCatDevices", "stationCatVersion", 1, [], []),
            ("refreshRotorPorts", "remoteRotorControlVersion", 1, [], []),
            ("roundtable.post", "stationRoundtableVersion", 1, ["roomId", "text", "clientId"], ["utf8", "utf8", "utf8"]),
            ("roundtable.postAt", "stationRoundtableVersion", 2,
             ["sliceId", "hz", "family", "text", "clientId"], ["i64", "i64", "utf8", "utf8", "utf8"]),
            ("roundtable.readAt", "stationRoundtableVersion", 2, ["hz", "family"], ["i64", "utf8"]),
            ("roundtable.history", "stationRoundtableVersion", 2, ["ids"], ["utf8"]),
            ("roundtable.unreadAt", "stationRoundtableVersion", 2, ["hz", "family"], ["i64", "utf8"]),
            ("roundtable.delete", "stationRoundtableVersion", 1, ["messageId"], ["utf8"]),
            ("roundtable.name", "stationRoundtableVersion", 1, ["turnId", "name"], ["utf8", "utf8"]),
            ("roundtable.report", "stationRoundtableVersion", 1, ["kind", "target", "reason"], ["utf8", "utf8", "utf8"]),
            ("roundtable.read", "stationRoundtableVersion", 1, ["roomId"], ["utf8"]),
            ("roundtable.unread", "stationRoundtableVersion", 1, ["roomId"], ["utf8"]),
            ("roundtable.setHidden", "stationRoundtableVersion", 1, ["hidden"], ["bool"]),
            ("roundtable.answerFirstRun", "stationRoundtableVersion", 1, ["live"], ["bool"]),
            ("roundtable.mute", "stationRoundtableVersion", 1, ["callsign"], ["utf8"]),
            ("roundtable.unmute", "stationRoundtableVersion", 1, ["callsign"], ["utf8"]),
            ("roundtable.markMentionRead", "stationRoundtableVersion", 1, ["upToMs"], ["i64"]),
            ("roundtable.webSignIn", "stationRoundtableVersion", 1, [], []),
            ("hamdv.start", "stationHamdvVersion", 1, [], []),
            ("hamdv.stop", "stationHamdvVersion", 1, [], []),
            ("hamdv.setAutoStart", "stationHamdvVersion", 1, ["on"], ["bool"]),
            ("hamdv.setMessage", "stationHamdvVersion", 1, ["text"], ["utf8"]),
            ("roundtable.deleteArchive", "stationRoundtableVersion", 1, ["confirm"], ["utf8"]),
            ("cw.send", "remoteCwVersion", 1, ["text"], ["utf8"]),
            ("cw.memory", "remoteCwVersion", 1, ["number"], ["i64"]),
            ("cw.stop", "remoteCwVersion", 1, [], []),
            ("cw.key", "remoteCwVersion", 1, ["down"], ["bool"]),
            ("cw.paddle", "remoteCwVersion", 3, ["dot", "dash"], ["bool", "bool"]),
            ("txProfile.import", "transmitSettingsVersion", 17, ["name", "keysJson"], ["utf8", "utf8"]),
            ("zeroBeat", "zeroBeatVersion", 1, ["sliceId"], ["i64"]),
            ("rxPlugins.choose", "rxPluginsVersion", 1, ["sliceId", "identifier"], ["i64", "utf8"]),
            ("rxPlugins.clear", "rxPluginsVersion", 1, ["sliceId"], ["i64"]),
            ("rxPlugins.setOn", "rxPluginsVersion", 1, ["sliceId", "on"], ["i64", "bool"]),
            ("rxPlugins.setParameter", "rxPluginsVersion", 1, ["sliceId", "parameterId", "value"], ["i64", "i64", "f64"]),
            ("rxPlugins.scan", "rxPluginsVersion", 1, ["force"], ["bool"]),
            ("hfAuto.read", "hfAutoVersion", 1, [], []),
            ("audioTools.read", "audioToolsVersion", 1, ["channel", "flags"], ["i64", "i64"]),
            ("audioTools.resetGuards", "audioToolsVersion", 1, ["token"], ["utf8"]),
            ("usbBcd.adapter", "usbBcdVersion", 1, ["request"], ["utf8"]),
            ("waveNode.meter", "waveNodeUsbVersion", 1, ["request"], ["utf8"]),
            ("hfAuto.control", "hfAutoControlVersion", 1, ["request"], ["utf8"]),
            ("logbook.exchange.v2", "logbookVersion", 2, ["batch"], ["utf8"]),
            ("notifyStationSpotClick", "stationTciVersion", 3,
             ["sliceId", "spotIndex", "call", "hz"], ["i64", "i64", "utf8", "f64"]),
            ("startPaGainCalibration", "paGainCalibrationVersion", 1, ["bands"], ["utf8"]),
            ("paGainCalibration", "paGainCalibrationVersion", 1, ["action"], ["utf8"]),
            ("setPowerLimit", "powerLimitsVersion", 1, ["slider", "band", "watts"], ["utf8", "utf8", "i64"]),
        ]
        for entry in expected {
            let command = try #require(commands.first { $0["verb"] as? String == entry.verb })
            #expect(Set(command.keys) == Set(["verb", "capability", "capabilityVersion", "minMinor", "arguments"]))
            #expect(command["capability"] as? String == entry.capability)
            #expect(command["capabilityVersion"] as? Int == entry.version)
            #expect(command["minMinor"] as? Int == 11)
            let arguments = try #require(command["arguments"] as? [[String: Any]])
            #expect(arguments.count == entry.names.count)
            #expect(arguments.compactMap { $0["name"] as? String } == entry.names)
            #expect(arguments.compactMap { $0["kind"] as? String } == entry.kinds)
            for argument in arguments {
                #expect(Set(argument.keys) == Set(["name", "kind", "optional"]))
                #expect(argument["optional"] as? Bool == false)
            }
        }
    }

    /// The desktop sends these shapes (StationClient.cpp). Exercising the
    /// generic codec here neither declares the features nor invokes a Core.
    @Test func negotiatedDesktopCommandsPreserveTheirArguments() throws {
        let commands: [LinkMessage.CommandInvoke] = [
            .init(verb: "zeroBeat", id: 1, args: [.init(name: "sliceId", value: .i64(2))]),
            .init(verb: "hfAuto.read", id: 2, args: []),
            .init(verb: "audioTools.read", id: 3, args: [
                .init(name: "channel", value: .i64(-1)), .init(name: "flags", value: .i64(2)),
            ]),
            .init(verb: "audioTools.resetGuards", id: 4, args: [.init(name: "token", value: .utf8("fixture-token"))]),
            .init(verb: "usbBcd.adapter", id: 5, args: [.init(name: "request", value: .utf8(#"{"action":"read"}"#))]),
            // StationClient.cpp:7723-7726 sends hertz as a double.
            .init(verb: "notifyStationSpotClick", id: 6, args: [
                .init(name: "sliceId", value: .i64(1)), .init(name: "spotIndex", value: .i64(3)),
                .init(name: "call", value: .utf8("K4ABC")), .init(name: "hz", value: .f64(14_225_000)),
            ]),
        ]
        for command in commands {
            let message = LinkMessage.commandInvoke(command)
            #expect(try LinkCodec.decode(LinkCodec.encode(message)) == message, "\(command.verb)")
        }
    }

    /// The client codec carries an unrecognised verb; the station owns refusal.
    @Test func anUnknownVerbKeepsItsTypedArguments() throws {
        let message = LinkMessage.commandInvoke(LinkMessage.CommandInvoke(verb: "future.fixtureVerb", id: 0,
            args: [.init(ordinal: 0, name: "enabled", value: .bool(true))]))
        let text = LinkCodec.encode(message)
        let decoded = try LinkCodec.decode(text)
        #expect(try LinkJSON.parse(LinkCodec.encode(decoded)) == LinkJSON.parse(text))
    }

    @Test func fixturesCoverEveryKindInItsDirection() throws {
        var fromClient: Set<String> = []
        var fromStation: Set<String> = []
        for fixture in try Self.controlFixtures() where fixture.decodes {
            guard case .object(let object) = fixture.wire, case .string(let type)? = object["type"] else {
                continue
            }
            if fixture.from == "client" {
                fromClient.insert(type)
            } else {
                fromStation.insert(type)
            }
        }
        let clientKinds = Set(LinkMessage.Kind.allCases.filter(\.sentByClient).map(\.rawValue))
        let stationKinds = Set(LinkMessage.Kind.allCases.filter(\.sentByStation).map(\.rawValue))
        #expect(clientKinds.count == 14)
        #expect(stationKinds.count == 25)
        #expect(fromClient == clientKinds)
        #expect(fromStation == stationKinds)
    }

    /// LinkMessage has a case for every kind in the link's surface, and no other.
    @Test func messageKindsMatchTheSurface() throws {
        guard let kinds = try Self.surface()["messageKinds"] as? [String: Any] else {
            throw LinkFixtureLoader.Malformed(description: "surface.json: messageKinds is missing")
        }
        #expect(Set(kinds.keys) == Set(LinkMessage.Kind.allCases.map(\.rawValue)))
    }

    /// Removing any key the surface marks required makes the message refused.
    @Test func everyRequiredKeyIsRequired() throws {
        guard let kinds = try Self.surface()["messageKinds"] as? [String: [String: Any]] else {
            throw LinkFixtureLoader.Malformed(description: "surface.json: messageKinds is missing")
        }
        for fixture in try Self.controlFixtures() where fixture.decodes {
            guard case .object(let object) = fixture.wire, case .string(let type)? = object["type"],
                  let required = kinds[type]?["required"] as? [String] else {
                Issue.record("\(fixture.id): no surface entry")
                continue
            }
            for key in required where key != "type" {
                var trimmed = object
                trimmed[key] = nil
                #expect(throws: LinkCodecError.self, "\(fixture.id) without \(key) must be refused") {
                    try LinkCodec.decode(LinkJSON.object(trimmed).compactText)
                }
            }
        }
    }

    /// The limits the app keeps are the ones the surface records.
    @Test func theAppKeepsTheSurfacesLimits() throws {
        guard let limits = try Self.surface()["limits"] as? [String: [String: Any]] else {
            throw LinkFixtureLoader.Malformed(description: "surface.json: limits is missing")
        }
        #expect(limits.count == 30)
        #expect(limits["shortNameMaxBytes"]?["value"] as? Int == DeviceName.shortNameMaxBytes)
        #expect(limits["shortNameMaxBytes"]?["value"] as? Int == 32)
        // The app never holds more than one connection that is still
        // connecting, well inside the Core's two per address.
        #expect(limits["maxHandshakesPerAddress"]?["value"] as? Int == 2)
        #expect(limits["clientInboundMessageBytes"]?["value"] as? Int == WebSocketLinkTransport.maxInboundMessageBytes)
        #expect(limits["stationInboundMessageBytes"]?["value"] as? Int == StationSession.maxOutboundMessageBytes)
        #expect(limits["maxDeviceSessions"]?["value"] as? Int == FoundStation.maximumDevices)
        #expect(limits["connectDeadlineMs"]?["value"] as? Int == 30_000)
        #expect(StationSession.connectDeadline == .milliseconds(30_000))
        #expect(limits["takeoverAnswerMs"]?["value"] as? Int == 60_000)
        #expect(StationSession.takeoverAnswerDeadline == .milliseconds(60_000))
        #expect(limits["telemetryBytes"]?["value"] as? Int == LinkCodec.telemetryCapBytes)
    }

    @Test func notFiniteNumbersTravelAsStrings() throws {
        let delta = LinkMessage.delta(LinkMessage.Delta(key: "slice:0", properties: [
            LinkMessage.PropertyEntry(ordinal: 1, name: "a", value: .f64(.nan)),
            LinkMessage.PropertyEntry(ordinal: 2, name: "b", value: .f64(.infinity)),
            LinkMessage.PropertyEntry(ordinal: 3, name: "c", value: .f64(-.infinity)),
        ]))
        let text = LinkCodec.encode(delta)
        #expect(text.contains("\"nan\"") && text.contains("\"inf\"") && text.contains("\"-inf\""))
        guard case .delta(let back) = try LinkCodec.decode(text) else {
            Issue.record("not a delta")
            return
        }
        guard case .f64(let nan) = back.properties[0].value, case .f64(let inf) = back.properties[1].value,
              case .f64(let negative) = back.properties[2].value else {
            Issue.record("not f64 values")
            return
        }
        #expect(nan.isNaN)
        #expect(inf == .infinity)
        #expect(negative == -.infinity)
    }

    @Test func messagesAreCompact() {
        let text = LinkCodec.encode(.authRequest(LinkMessage.AuthRequest(token: "a \"quoted\" token")))
        #expect(text == #"{"token":"a \"quoted\" token","type":"auth.request"}"#)
    }

    @Test func anEmptyShortNameIsNotWritten() throws {
        let block = LinkMessage.DeviceBlock(id: "i", publicKey: "k", name: "n", kind: "phone", signature: "s",
                                            shortName: "")
        let text = LinkCodec.encode(.authRequest(LinkMessage.AuthRequest(token: "", device: block)))
        #expect(!text.contains("shortName"))
    }

    @Test func fifthDeviceControlFixturesKeepDirectionAndSurfaceShape() throws {
        let fixtures = try Self.controlFixtures()
        for (id, expectedDirection, decodes) in [
            ("control-station-session-held", "station", true),
            ("control-client-session-takeover", "client", true),
            ("control-client-session-takeover-bad-revision", "client", false),
        ] {
            let fixture = try #require(fixtures.first { $0.id == id }, "Missing Core fixture \(id)")
            #expect(fixture.from == expectedDirection)
            #expect(fixture.decodes == decodes)
            if decodes {
                #expect(try LinkJSON.parse(LinkCodec.encode(LinkCodec.decode(fixture.wire.compactText))) == fixture.wire)
            } else {
                #expect(throws: LinkCodecError.self) { try LinkCodec.decode(fixture.wire.compactText) }
            }
        }
        #expect(LinkMessage.Kind.sessionHeld.sentByStation)
        #expect(!LinkMessage.Kind.sessionHeld.sentByClient)
        #expect(LinkMessage.Kind.sessionTakeover.sentByClient)
        #expect(!LinkMessage.Kind.sessionTakeover.sentByStation)
        guard let kinds = try Self.surface()["messageKinds"] as? [String: [String: Any]] else {
            throw LinkFixtureLoader.Malformed(description: "surface.json: messageKinds is missing")
        }
        #expect(kinds["session.held"]?["required"] as? [String] == ["devices", "revision", "type"])
        #expect(kinds["session.takeover"]?["required"] as? [String] == ["deviceId", "revision", "type"])
    }

    /// Truly unknown keys from a later Core are ignored; takeover metadata is retained.
    @Test func unknownKeysInEndsAndSignInsAreIgnored() throws {
        let end = #"{"type":"session.end","reason":"Gone.","retryable":false,"code":"takenOver","takenOverById":"x","secondsAgo":3,"later":1}"#
        #expect(try LinkCodec.decode(end) == .sessionEnd(LinkMessage.SessionEnd(reason: "Gone.", retryable: false,
                                                                                code: "takenOver", takenOverById: "x",
                                                                                secondsAgo: 3)))
        let result = #"{"type":"auth.result","accepted":true,"reason":"","later":1}"#
        #expect(try LinkCodec.decode(result) == .authResult(LinkMessage.AuthResult(accepted: true, reason: "")))
    }

    @Test(arguments: [
        #"{"type":"hello","major":1,"minor":11,"settingsSchema":0,"peer":"nereusd","challenge":""}"#,
        #"{"type":"hello","major":1,"minor":11,"settingsSchema":0,"peer":"nereusd","identity":{"publicKey":"k"}}"#,
        #"{"type":"auth.result","accepted":false,"reason":"No.","code":7}"#,
        #"{"type":"pair.start","mode":"code","device":{"publicKey":"k","name":"n"}}"#,
        #"{"type":"pair.accept","identity":{"publicKey":"k","certBinding":"b"}}"#,
        #"{"type":"pair.spake","step":-1,"data":"d"}"#,
        #"{"type":"pair.spake","step":1,"data":""}"#,
        #"{"type":"pair.confirm","box":""}"#,
        #"{"type":"pair.fail","reason":"No.","retryAfterMs":2147483648}"#,
    ])
    func shapesTheStationRefusesAreRefused(text: String) {
        #expect(throws: LinkCodecError.self) { try LinkCodec.decode(text) }
    }

    @Test func numberedFamiliesNeedAnIdFromOne() {
        let zero = #"{"type":"command.invoke","verb":"nnr.resetTuning","id":0,"args":[]}"#
        #expect(throws: LinkCodecError.self) { try LinkCodec.decode(zero) }
        let other = #"{"type":"command.invoke","verb":"notch.add","id":0,"args":[]}"#
        #expect((try? LinkCodec.decode(other)) != nil)
    }

    @Test func telemetryOverItsCapIsRefused() {
        let padding = String(repeating: "x", count: LinkCodec.telemetryCapBytes)
        let text = #"{"type":"station.metrics.v1","payload":{"pad":""# + padding + #""}}"#
        #expect(throws: LinkCodecError.self) { try LinkCodec.decode(text) }
    }
}
