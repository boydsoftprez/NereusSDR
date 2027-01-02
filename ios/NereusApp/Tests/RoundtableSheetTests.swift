// NereusSDR for iOS: the Roundtable flag line, sheet, hold PTT and first-run question against a fake Core
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-19: Source-room mentions and phone QA. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: Roundtable plan Task 17, the phone's Roundtable sheet and its
// press-and-hold PTT. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable fix wave: the tap PTT after a cancelled drag, a
// quick tap unkeying from the hold PTT, the hold PTT on the first run while
// keyed, the hold view pressed before it leaves, VoiceOver's activate, the
// TX line's clock, and every roundtable verb before the first-run answer.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable fix wave re-review: the first-run PTT unkeys while
// the key is still coming up, and a PTT takes a touch only in its circle.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2027-01-01: The callsign the Core's radio decoded.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-10-25: JJ's decision: a touch in either PTT's corners keys nothing
// and never reaches the band under it; one just outside still does.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: JJ's answer: hidden, the flag line reads "Hidden · 9 · K4ABC"
// with its glyph dimmed; live and the other link states are unchanged.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-10-25: JJ's answer: a missing reading, your own NOT SENT one
// included, shows "none", not S0. J.J. Boyd (KG4VCF), AI-assisted via
// Anthropic Claude Code.
// 2026-10-25: JJ's answer: on a phone the first-run question takes the
// full height. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

// 2026-10-30: Exact-frequency contexts, scoped reports, paths and native renders.
// J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-11-03: Pins follow the overlay redesign truth rules and wording (design D2, D3, D5, D6, D8).
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-18: The sheet's height where the handle is let go: its smallest, the close
// drag, the tap, the session's memory and the earlier turns at full only.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-18: What the sheet's top edge would cut is hidden whole (RoundtablePanelEdge).
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-18: A hidden flag takes no drag. J.J. Boyd (KG4VCF), AI-assisted via
// Anthropic Claude Code.
// 2026-12-12: Exercise the waterfall boundary for LIVE and SAVE as a pair.
// J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Spec 11.2 and 11.3: the flag's Roundtable line, the sheet's places on
/// the band, the hold PTT that never keys on a swipe or a drag and always
/// lets go, and the first-run question that sends nothing before its
/// answer. With `NEREUS_MAIN_SHOTS` set to a directory (through
/// `TEST_RUNNER_NEREUS_MAIN_SHOTS`), the sheet's states are written there
/// for comparing with the board's phone pictures.
@Suite("Roundtable sheet", .serialized)
@MainActor
struct RoundtableSheetTests {
    private let platform = TestPlatform()
    private static let room = "lsb-7236400"

    // MARK: The flag line

    private static func summary(members: Int64, state: String = "talking", talkers: [String] = ["K4ABC"])
        -> RoundtableModel.RoomSummary {
        RoundtableModel.RoomSummary(id: room, band: "40m", family: "lsb", hz: 7_236_400, state: state,
                                    talkers: talkers, members: members, messages: 0, last: 0, folded: false,
                                    start: nil, heard: 0, readings: [], lastMessage: nil, ended: nil)
    }

    private static func member(_ ref: String, _ callsign: String, km: Int64? = nil, you: Bool = false,
                               keyed: Bool = false, dbm: Double? = nil) -> RoundtableModel.Member {
        RoundtableModel.Member(ref: ref, callsign: callsign, nth: 1, grid: "EM73", km: km, offsetHz: 0,
                               joining: false, away: false, keyed: keyed, software: "NereusSDR",
                               softwareVersion: "26.10.3", you: you,
                               reading: dbm.map { RoundtableModel.Reading(dbm: $0, t: 1_000, present: true, turn: nil) })
    }

    private static func roomWith(_ members: [RoundtableModel.Member], talker: String?) -> RoundtableModel.Room {
        let now = talker.map { ref in
            [RoundtableModel.Turn(id: 1, kind: "talking", talkers: [.init(ref: ref, callsign: "X", nth: 1)],
                                  start: 0, end: nil, ending: false, names: [], heard: 0, mine: nil)]
        } ?? []
        return RoundtableModel.Room(id: room, band: "40m", family: "lsb", hz: 7_236_400, members: members, now: now,
                                    earlier: [], messages: [])
    }

    @Test("The compact flag keeps identity, mentions, and hidden status")
    func phoneFlag() {
        func flag(_ summary: RoundtableModel.RoomSummary, hidden: Bool = false) -> RoundtableFlagLine? {
            RoundtableFlagLine.line(available: true, link: hidden ? .hidden : .live, summary: summary, room: nil,
                                    mentions: 2, compact: true)
        }
        #expect(flag(Self.summary(members: 4))?.text == "K4ABC · talking")
        #expect(flag(Self.summary(members: 4))?.mentions == 2)
        #expect(flag(Self.summary(members: 4, state: "quiet"), hidden: true)?.text == "Hidden · 4 on frequency")
        #expect(flag(Self.summary(members: 4, state: "doubled", talkers: ["K4ABC", "N4XYZ"]))?.text
                == "K4ABC + N4XYZ · Double")
    }

    @Test("the flag line is hidden without Roundtable or with it off, and says the link's state otherwise")
    func flagLineStates() {
        let summary = Self.summary(members: 9)
        #expect(RoundtableFlagLine.line(available: false, link: .live, summary: summary, room: nil, mentions: 0) == nil)
        #expect(RoundtableFlagLine.line(available: true, link: .off, summary: summary, room: nil, mentions: 0) == nil)
        #expect(RoundtableFlagLine.line(available: true, link: .connecting, summary: summary, room: nil,
                                        mentions: 0) == RoundtableFlagLine(glyph: .waiting,
                                                                           text: "Roundtable \u{00B7} Connecting"))
        #expect(RoundtableFlagLine.line(available: true, link: .reconnecting, summary: summary, room: nil,
                                        mentions: 0)?.text == "Roundtable \u{00B7} Reconnecting")
        #expect(RoundtableFlagLine.line(available: true, link: .offline, summary: summary, room: nil,
                                        mentions: 0) == RoundtableFlagLine(glyph: .offline,
                                                                           text: "Roundtable \u{00B7} Offline"))
        #expect(RoundtableFlagLine.line(available: true, link: .live, summary: nil, room: nil,
                                        mentions: 0)?.text == "Roundtable \u{00B7} Nobody here")
    }

    @Test("an unknown turn the Core's radio decoded: the flag line, the view's head and the room's words")
    func decodedWords() {
        let name = RoundtableModel.Decoded(callsign: "VA3WTB", mode: "PACE V1")
        func summary(_ decoded: RoundtableModel.Decoded?) -> RoundtableModel.RoomSummary {
            var summary = Self.summary(members: 5, state: "unknown", talkers: [])
            summary.decoded = decoded
            return summary
        }
        func room(_ decoded: RoundtableModel.Decoded?, ended: Bool = false) -> RoundtableModel.Room {
            let turn = RoundtableModel.Turn(id: 7, kind: "unknown", talkers: [], start: 0, end: ended ? 5_000 : nil, ending: false,
                                            names: [], heard: 0, mine: nil, hz: 7_236_400, sourceRoom: "lsb-7236000", decoded: decoded)
            return RoundtableModel.Room(id: Self.room, band: "40m", family: "lsb", hz: 7_236_400, members: [Self.member("n", "N4XYZ")],
                                        now: ended ? [] : [turn], earlier: ended ? [turn] : [], messages: [], frequencyView: true)
        }
        func line(_ decoded: RoundtableModel.Decoded?, room: RoundtableModel.Room? = nil, link: RoundtableModel.LinkState = .live,
                  compact: Bool = false) -> RoundtableFlagLine? {
            RoundtableFlagLine.line(available: true, link: link, summary: summary(decoded), room: room, mentions: 0, compact: compact)
        }
        // From the band list, and from the turn itself.
        #expect(line(name, compact: true)?.text == "VA3WTB \u{00B7} PACE V1" && line(name, compact: true)?.glyph == .unknown)
        #expect(line(nil, room: room(name), compact: true)?.text == "VA3WTB \u{00B7} PACE V1")
        let full = line(name)
        #expect(full?.text == "Roundtable \u{00B7} 5 \u{00B7} VA3WTB \u{00B7} PACE V1" && full?.glyph == .unknown)
        // What a narrow flag leaves out, in order: Roundtable, then the mode.
        #expect(full?.decodedHead(short: false) == "Roundtable \u{00B7} 5 \u{00B7} VA3WTB" && full?.decodedHead(short: true) == "5 \u{00B7} VA3WTB")
        let hidden = line(name, link: .hidden, compact: true)
        #expect(hidden?.text == "Hidden \u{00B7} VA3WTB \u{00B7} PACE V1" && hidden?.dimmed == true)
        #expect(hidden?.decodedHead(short: true) == "VA3WTB")
        // The turn without a name: as before.
        #expect(line(nil, compact: true) == RoundtableFlagLine(glyph: .unknown, text: "Unknown signal"))
        #expect(line(nil)?.text == "Roundtable \u{00B7} 5 \u{00B7} Unknown")

        func words(_ decoded: RoundtableModel.Decoded?, ended: Bool = false) -> [String] {
            let view = room(decoded, ended: ended)
            let card = RoundtableTagLayout.cardData(summary: summary(decoded), view: view, now: 9_000, link: .live, linkSince: 0)
            return [RoundtableFrequencyText.head(card), RoundtableReadings.talkerTitle(room: view, keyed: false)]
        }
        #expect(words(name) == ["VA3WTB", "Talking: VA3WTB \u{00B7} PACE V1"])
        #expect(words(name, ended: true) == ["Nobody talking", "Last talker: VA3WTB \u{00B7} PACE V1"])
        #expect(words(nil) == ["Unknown signal", "Talking: Unknown signal"])
        #expect(words(nil, ended: true) == ["Nobody talking", "Last talker: Unknown signal"])
        let past = room(name, ended: true)
        #expect(RoundtableText.lastTurnText(room: past, turn: past.earlier[0], now: 9_000) == "Last turn by VA3WTB \u{00B7} PACE V1, 4 s ago")
    }

    @Test("D3: the flag line follows the card's turn, so a slice 40 Hz off a talker names them")
    func flagLineFollowsTheNearbyTurn() {
        let quiet = Self.summary(members: 2, state: "quiet", talkers: [])
        func view(_ kind: String, talkers: [RoundtableModel.Talker], ended: Bool = false,
                  keyed: Bool = true) -> RoundtableModel.Room {
            let turn = RoundtableModel.Turn(id: 7, kind: kind, talkers: talkers, start: 0, end: ended ? 5 : nil, ending: false,
                                            names: [], heard: 0, mine: nil, hz: 7_236_440, sourceRoom: "lsb-7236000")
            var members = talkers.map { talker -> RoundtableModel.Member in
                var one = Self.member(talker.ref ?? "", talker.callsign, keyed: keyed)
                one.sourceRoom = "lsb-7236000"
                return one
            }
            members.append(Self.member("me", "KG4VCF"))
            return RoundtableModel.Room(id: Self.room, band: "40m", family: "lsb", hz: 7_236_400, members: members,
                                        now: ended ? [] : [turn], earlier: ended ? [turn] : [], messages: [], frequencyView: true)
        }
        func text(_ room: RoundtableModel.Room, summary: RoundtableModel.RoomSummary? = nil) -> String? {
            RoundtableFlagLine.line(available: true, link: .live, summary: summary ?? quiet, room: room, mentions: 0)?.text
        }
        let k4abc = RoundtableModel.Talker(ref: "k", callsign: "K4ABC", nth: 2, hz: 7_236_440, sourceRoom: "lsb-7236000")
        let n4xyz = RoundtableModel.Talker(ref: "n", callsign: "N4XYZ", nth: 1, hz: 7_236_440, sourceRoom: "lsb-7236000")
        #expect(text(view("talking", talkers: [k4abc])) == "Roundtable \u{00B7} 2 \u{00B7} " + RoundtableText.withNth("K4ABC", 2))
        #expect(text(view("doubled", talkers: [k4abc, n4xyz])) == "Roundtable \u{00B7} 2 \u{00B7} Double")
        #expect(text(view("unknown", talkers: [])) == "Roundtable \u{00B7} 2 \u{00B7} Unknown")
        // An ended turn is not on the air: the row's own word stands.
        #expect(text(view("talking", talkers: [k4abc], ended: true)) == "Roundtable \u{00B7} 2 \u{00B7} Quiet")
        // Nobody on this exact frequency, and the card still names the talker.
        let alone = view("talking", talkers: [k4abc])
        #expect(RoundtableFlagLine.line(available: true, link: .live, summary: nil, room: alone, mentions: 0)?.text
            == "Roundtable \u{00B7} 2 \u{00B7} " + RoundtableText.withNth("K4ABC", 2))
    }

    @Test("the flag line reads members and talker, Double, Quiet, @N, and N hear you while you talk")
    func flagLineWords() {
        let talking = RoundtableFlagLine.line(available: true, link: .live, summary: Self.summary(members: 9),
                                              room: nil, mentions: 2)
        #expect(talking == RoundtableFlagLine(glyph: .talking, text: "Roundtable \u{00B7} 9 \u{00B7} K4ABC", mentions: 2))
        #expect(RoundtableFlagLine.line(available: true, link: .live, summary: Self.summary(members: 6, state: "doubled"),
                                        room: nil, mentions: 0)?.text == "Roundtable \u{00B7} 6 \u{00B7} Double")
        #expect(RoundtableFlagLine.line(available: true, link: .live,
                                        summary: Self.summary(members: 3, state: "quiet", talkers: []),
                                        room: nil, mentions: 0)?.glyph == .quiet)
        // You on the air: the others whose reading of you is present.
        let room = Self.roomWith([Self.member("y", "KG4VCF", you: true, keyed: true),
                                  Self.member("a", "N4XYZ", dbm: -50), Self.member("b", "K4QRS", dbm: -60),
                                  Self.member("c", "W9ABC")], talker: "y")
        #expect(RoundtableFlagLine.line(available: true, link: .live, summary: Self.summary(members: 4), room: room,
                                        mentions: 0) == RoundtableFlagLine(glyph: .you,
                                                                           text: "Roundtable \u{00B7} 2 hear you"))
    }

    @Test("hidden, the flag line shows the room with Hidden in place of Roundtable, its glyph dimmed")
    func flagLineHidden() {
        // Hidden still sees everything (D21): the room, the talker and the
        // count as when live ("You are hidden" on the sheet).
        let hidden = RoundtableFlagLine.line(available: true, link: .hidden, summary: Self.summary(members: 9),
                                             room: nil, mentions: 2)
        #expect(hidden == RoundtableFlagLine(glyph: .talking, text: "Hidden \u{00B7} 9 \u{00B7} K4ABC", mentions: 2,
                                             dimmed: true))
        #expect(RoundtableFlagLine.line(available: true, link: .hidden, summary: Self.summary(members: 6, state: "doubled"),
                                        room: nil, mentions: 0)?.text == "Hidden \u{00B7} 6 \u{00B7} Double")
        #expect(RoundtableFlagLine.line(available: true, link: .hidden, summary: nil, room: nil,
                                        mentions: 0) == RoundtableFlagLine(glyph: .quiet,
                                                                           text: "Hidden \u{00B7} Nobody here",
                                                                           dimmed: true))
        // Live, and every other link state: Roundtable, nothing dimmed.
        for link in [RoundtableModel.LinkState.live, .connecting, .reconnecting, .offline] {
            let line = RoundtableFlagLine.line(available: true, link: link, summary: Self.summary(members: 9),
                                               room: nil, mentions: 0)
            #expect(line?.dimmed == false)
            #expect(line?.text.hasPrefix("Roundtable \u{00B7} ") == true)
        }
        // The dimmed glyph: the state's colour at RoundtableColours.dimmedOpacity.
        var live: (CGFloat, CGFloat, CGFloat, CGFloat) = (0, 0, 0, 0)
        var dim: (CGFloat, CGFloat, CGFloat, CGFloat) = (0, 0, 0, 0)
        #expect(UIColor(RoundtableColours.colour(.talking)).getRed(&live.0, green: &live.1, blue: &live.2,
                                                                   alpha: &live.3))
        #expect(UIColor(RoundtableColours.dimmed(.talking)).getRed(&dim.0, green: &dim.1, blue: &dim.2,
                                                                   alpha: &dim.3))
        #expect(abs(dim.1 - live.1) < 0.01 && abs(dim.3 - CGFloat(RoundtableColours.dimmedOpacity)) < 0.01)
        #expect(live.3 > 0.99)
    }

    @Test("a missing reading shows none, your own NOT SENT one included, not S0")
    func missingReadingShowsNone() {
        // A cleared slice reads -400: your own row is not present.
        let cleared = RoundtableReadings.ownUnsent(callsign: "KG4VCF", dbm: -400, t: 1_000)
        #expect(cleared.reading?.present == false)
        let room = Self.roomWith([Self.member("t", "K4ABC", dbm: -40), Self.member("a", "N4XYZ", dbm: -50)],
                                 talker: "t")
        let rows = RoundtableReadings.rows(room: room, keyed: false, ownUnsent: cleared)
        let own = rows.first { $0.unsent }
        #expect(own != nil)
        #expect(RoundtableText.readingText(own?.member.reading) == "none")
        // A real reading of yours still reads as one.
        let real = RoundtableReadings.ownUnsent(callsign: "KG4VCF", dbm: -73, t: 1_000)
        #expect(RoundtableText.readingText(real.reading) == "S9")
        #expect(RoundtableText.readingText(RoundtableModel.Reading(dbm: -50, t: 0, present: false, turn: nil))
                == "none")
        #expect(RoundtableText.readingText(nil) == "")
        #expect(RoundtableText.readingPresent(-160) && RoundtableText.readingPresent(94))
        #expect(!RoundtableText.readingPresent(-160.5) && !RoundtableText.readingPresent(.nan))
    }

    @Test("signal display cycles and stays on this device without Core commands")
    func signalDisplayPreference() async throws {
        let defaults = try #require(UserDefaults(suiteName: "RoundtableSignal-\(UUID().uuidString)"))
        let settings = PhoneSettings(defaults: defaults)
        #expect(settings.roundtableSignalFormat == .dbm)
        let (model, station) = try await shotStation(defaults: defaults)
        let before = station.messages.count
        #expect(model.roundtable.signalFormat == .dbm)
        model.roundtable.cycleSignalFormat()
        #expect(model.roundtable.signalFormat == .sUnits)
        model.roundtable.cycleSignalFormat()
        #expect(model.roundtable.signalFormat == .both)
        #expect(model.phoneSettings.roundtableSignalFormat == .both)
        let restored = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                                displaySettings: BandDisplaySettingsStore(defaults: defaults), platform: platform.platform)
        #expect(restored.roundtable.signalFormat == .both)
        model.roundtable.setSignalFormat(.sUnits)
        #expect(model.phoneSettings.roundtableSignalFormat == .sUnits)
        model.roundtable.setSignalFormat(.both)
        model.roundtable.cycleSignalFormat()
        #expect(model.roundtable.signalFormat == .dbm)
        #expect(station.messages.count == before)
        settings.roundtableSignalFormat = .both
        #expect(PhoneSettings(defaults: defaults).roundtableSignalFormat == .both)
        defaults.set("unknown", forKey: PhoneSettings.keyPrefix + PhoneSettings.roundtableSignalFormatKey)
        #expect(settings.roundtableSignalFormat == .dbm)
        let present = RoundtableModel.Reading(dbm: -73, t: 0, present: true, turn: nil)
        let missing = RoundtableModel.Reading(dbm: -400, t: 0, present: false, turn: nil)
        #expect(RoundtableText.signalLines(present, format: .dbm) == ["-73"])
        #expect(RoundtableText.signalLines(present, format: .sUnits) == ["S9"])
        #expect(RoundtableText.signalLines(present, format: .both) == ["S9", "-73 dBm"])
        #expect(RoundtableText.signalLines(missing, format: .both) == ["none"])
        #expect(RoundtableText.signalLines(nil, format: .both).isEmpty)
        for value in [1e100, -400.0, Double.nan] {
            let invalid = RoundtableModel.Reading(dbm: value, t: 0, present: true, turn: nil)
            for format in RoundtableSignalFormat.allCases {
                #expect(RoundtableText.signalLines(invalid, format: format) == ["none"])
                #expect(RoundtableText.validSignal(invalid) == nil)
            }
        }
        #expect(RoundtableText.signalLines(.init(dbm: -67, t: 0, present: true, turn: nil), format: .sUnits) == ["S9 +6"])
        await model.disconnect()
    }

    @Test("invalid and missing numeric reports remain absent through record decoding")
    func invalidSignalRecords() async throws {
        let (model, station) = try await shotStation()
        var scene = Self.boardScene()
        scene.roomRecords[Self.room] = scene.roomRecords[Self.room]?.map { original in
            var record = original
            if record.id == "reading:n/2" { record.fields["dbm"] = .number(1e100) }
            if record.id == "reading:q/3" { record.fields["dbm"] = .number(-400) }
            if record.id == "reading:w/5" { record.fields.removeValue(forKey: "dbm") }
            return record
        }
        try await station.deliverRoundtable(scene)
        #expect(await settle { model.roundtable.room?.members.count == 5 })
        let members = try #require(model.roundtable.room?.members)
        for ref in ["n/2", "q/3", "w/5"] {
            let reading = try #require(members.first { $0.ref == ref }?.reading)
            #expect(!reading.present)
            #expect(RoundtableText.signalLines(reading, format: .both) == ["none"])
            #expect(RoundtableText.validSignal(reading) == nil)
        }
        #expect(members.first { $0.ref == "n/2" }?.reading?.dbm == 1e100)
        await model.disconnect()
    }

    @Test("on a phone the first-run question takes the full height; an iPad asks in its form sheet")
    func firstRunAtFullHeight() {
        #expect(RoundtableSheet.firstRunAtFullHeight(asking: true, asksHere: true))
        #expect(!RoundtableSheet.firstRunAtFullHeight(asking: true, asksHere: false))
        #expect(!RoundtableSheet.firstRunAtFullHeight(asking: false, asksHere: true))
    }

    @Test("readings drop the talker, and you while keyed, nearest first then by callsign")
    func readingOrder() {
        let room = Self.roomWith([Self.member("t", "K4ABC", km: 10, dbm: -40),
                                  Self.member("q", "K4QRS", km: 593, dbm: -55),
                                  Self.member("n", "N4XYZ", km: 215, dbm: -43),
                                  Self.member("w", "W9ABC", dbm: -60), Self.member("a", "AA5ABC", dbm: -62),
                                  Self.member("y", "KG4VCF", km: 300, you: true, dbm: -61)], talker: "t")
        #expect(RoundtableReadings.rows(room: room, keyed: false).map(\.member.callsign)
                == ["N4XYZ", "KG4VCF", "K4QRS", "AA5ABC", "W9ABC"])
        #expect(RoundtableReadings.rows(room: room, keyed: true).map(\.member.callsign)
                == ["N4XYZ", "K4QRS", "AA5ABC", "W9ABC"])
        #expect(RoundtableReadings.title(room: room, keyed: true) == "READINGS OF YOU")
    }

    @Test("own turns match every scoped endpoint without cross-source keyed fallback")
    func ownTurnsAreScopedAcrossSources() {
        var ownA = Self.member("same", "KG4VCF", you: true, keyed: true)
        ownA.sourceRoom = "lsb-7236000"
        var ownB = Self.member("second", "KG4VCF", you: true)
        ownB.sourceRoom = "lsb-7240000"
        var room = Self.roomWith([ownA, ownB], talker: nil)
        room.frequencyView = true
        var other = RoundtableModel.Turn(id: 100, kind: "talking",
            talkers: [.init(ref: "same", callsign: "K4ABC", nth: 1, sourceRoom: "lsb-7240000")],
            start: 100, end: nil, ending: false, names: [], heard: 1, mine: nil,
            sourceRoom: "lsb-7240000")
        #expect(!RoundtableFlagLine.turnIsYours(room, other, open: true))
        other.talkers[0].ref = "unrelated"
        #expect(!RoundtableFlagLine.turnIsYours(room, other, open: true))
        other.talkers[0].ref = "second"
        #expect(RoundtableFlagLine.turnIsYours(room, other, open: true))
        #expect(RoundtableFlagLine.turnIsYours(room, other, open: false))
        other.kind = "doubled"
        #expect(!RoundtableFlagLine.turnIsYours(room, other, open: true))
        other.kind = "talking"
        other.talkers = []
        #expect(!RoundtableFlagLine.turnIsYours(room, other, open: true))
        // Independent A and B turns coexist. B's context never inherits
        // A's You glyph, and B's reporter is not counted as hearing A.
        var ownTurn = other
        ownTurn.id = 1
        ownTurn.hz = 7_236_400
        ownTurn.sourceRoom = ownA.sourceRoom
        ownTurn.talkers = [.init(ref: ownA.ref, callsign: ownA.callsign, nth: 1, sourceRoom: ownA.sourceRoom)]
        other.hz = 7_240_000
        other.talkers = [.init(ref: "unrelated", callsign: "K4ABC", nth: 1, sourceRoom: "lsb-7240000")]
        var reporterA = Self.member("reportA", "W1AW", dbm: -73)
        reporterA.reading?.turn = ownTurn.id
        var reporterB = Self.member("reportB", "N4XYZ", dbm: -55)
        reporterB.reading?.turn = other.id
        room.members += [reporterA, reporterB]
        room.now = [ownTurn, other]
        room.hz = 7_240_000
        #expect(!RoundtableFlagLine.youAreTalking(room))
        let flagB = RoundtableFlagLine.line(available: true, link: .live, summary: Self.summary(members: 4), room: room, mentions: 0)
        #expect(flagB?.glyph != .you && flagB?.text.contains("hear you") == false)
        room.hz = 7_236_400
        let flagA = RoundtableFlagLine.line(available: true, link: .live, summary: Self.summary(members: 4), room: room, mentions: 0)
        #expect(flagA?.glyph == .you && flagA?.text == "Roundtable · 1 hear you")
        other.talkers = []
        room.frequencyView = false
        room.id = "lsb-7236000"
        room.members = [ownA]
        other.sourceRoom = room.id
        #expect(RoundtableFlagLine.turnIsYours(room, other, open: true))
        #expect(!RoundtableFlagLine.turnIsYours(room, other, open: false))
        other.sourceRoom = "lsb-7240000"
        #expect(!RoundtableFlagLine.turnIsYours(room, other, open: true))
    }

    @Test("report rows join the last turn and scope equal refs by source room")
    func frequencyReportJoin() {
        var talker = Self.member("same", "K4ABC", km: 10, dbm: -40)
        talker.sourceRoom = "lsb-7236000"
        talker.hz = 7_236_400
        talker.reading?.turn = 99
        var reporter = Self.member("same", "W1AW", km: 128, dbm: -73)
        reporter.sourceRoom = "lsb-7240000"
        reporter.hz = 7_240_000
        reporter.reading?.turn = 99
        reporter.bearingDeg = 82
        var unrelated = Self.member("third", "N4XYZ", km: 1, dbm: -50)
        unrelated.sourceRoom = "lsb-7240000"
        unrelated.hz = 7_240_000
        unrelated.reading?.turn = 98
        let turn = RoundtableModel.Turn(id: 99, kind: "talking",
                                       talkers: [.init(ref: "same", callsign: "K4ABC", nth: 1,
                                                       hz: 7_236_400, grid: "EM73", sourceRoom: "lsb-7236000")],
                                       start: 0, end: 1000, ending: false, names: [], heard: 1, mine: nil)
        let room = RoundtableModel.Room(id: "lsb-7236400", band: "40m", family: "lsb", hz: 7_236_400,
                                       members: [talker, reporter, unrelated], now: [], earlier: [turn], messages: [])
        let rows = RoundtableReadings.rows(room: room, keyed: false)
        #expect(rows.map(\.member.callsign) == ["W1AW"])
        #expect(rows.first?.member.bearingDeg == 82)
        #expect(rows.first?.member.id != talker.id)
        #expect(RoundtableReadings.title(room: room, keyed: false) == "HEARD BY")
        var doubledTurn = turn
        doubledTurn.kind = "doubled"
        doubledTurn.talkers.append(.init(ref: "other", callsign: "W1AW", nth: 1))
        var doubledRoom = room
        doubledRoom.members[0].you = true
        let doubledText = RoundtableText.lastTurnText(room: doubledRoom, turn: doubledTurn, now: 4000)
        #expect(doubledText.contains("Last double · combined RF") && doubledText.contains("K4ABC + W1AW"))
        #expect(!doubledText.contains("was yours") && !doubledText.contains("Last turn by K4ABC"))
        var liveRoom = room
        var older = turn
        older.id = 98
        older.start = -100
        older.end = nil
        var latest = turn
        latest.end = nil
        liveRoom.now = [older, latest]
        liveRoom.earlier = []
        #expect(RoundtableReadings.rows(room: liveRoom, keyed: false).map(\.member.callsign) == ["W1AW"])
    }

    @Test("a mention is a shown message, not yours, naming your base callsign as a word")
    func mentions() {
        func message(_ id: Int64, _ from: String, _ text: String, state: String = "shown") -> RoundtableModel.Message {
            RoundtableModel.Message(id: id, ref: nil, callsign: from, nth: 1, t: id, state: state, text: text, dbm: nil)
        }
        #expect(RoundtableText.names("kg4vcf you are S9", callsign: "KG4VCF/P"))
        #expect(!RoundtableText.names("KG4VCFX is not you", callsign: "KG4VCF"))
        let messages = [message(1, "N4XYZ", "hi KG4VCF"), message(2, "KG4VCF", "KG4VCF here"),
                        message(3, "K4QRS", "KG4VCF again"), message(4, "W9ABC", "KG4VCF gone", state: "deleted")]
        #expect(RoundtableText.unreadMentionIds(messages, count: 2, myRef: nil, callsign: "KG4VCF") == [1, 3])
        #expect(RoundtableText.unreadMentionIds(messages, count: 1, myRef: nil, callsign: "KG4VCF") == [3])
        var mixed = [message(1, "N4XYZ", "KG4VCF old"), message(2, "K4QRS", "KG4VCF hi"),
                     message(3, "N4XYZ", "KG4VCF copy"), message(4, "N3XYZ/P", "KG4VCF muted"),
                     message(5, "K4QRS", "KG4VCF legacy"), message(6, "K4QRS", "KG4VCF gone", state: "deleted")]
        for i in [0, 2, 3, 5] { mixed[i].sourceRoom = "a" }
        mixed[1].sourceRoom = "b"
        let muted = RoundtableModel.mutedCalls(" n3xyz, K5A, ")
        #expect(muted == ["N3XYZ", "K5A"])
        #expect(RoundtableText.unreadMentionIds(mixed, counts: ["a": 1, "b": 1, "legacy": 1],
                                               fallback: "legacy", muted: muted, myRefs: [], callsign: "KG4VCF") == [2, 3, 5])
        mixed[2].ref = "self"
        #expect(RoundtableText.unreadMentionIds(mixed, counts: ["a": 1], fallback: "legacy", muted: muted,
                                               myRefs: ["a/self"], callsign: "KG4VCF") == [1])
        // A word: nothing letter, digit or "/" before it, nothing letter or digit after.
        #expect(RoundtableText.names("KG4VCF", callsign: "KG4VCF"))
        #expect(RoundtableText.names("copy KG4VCF/P, 59", callsign: "KG4VCF"))
        #expect(RoundtableText.names("(kg4vcf)", callsign: "KG4VCF"))
        #expect(!RoundtableText.names("W1/KG4VCF portable", callsign: "KG4VCF"))
        #expect(!RoundtableText.names("XKG4VCF", callsign: "KG4VCF"))
        #expect(RoundtableText.names("KG4VCFX then KG4VCF.", callsign: "KG4VCF"))
        #expect(!RoundtableText.names("KG4VC", callsign: "KG4VCF"))
        #expect(!RoundtableText.names(nil, callsign: "KG4VCF") && !RoundtableText.names("KG4VCF", callsign: ""))
    }

    @Test("a message's time reads UTC hours and minutes")
    func utcTimes() {
        #expect(RoundtableText.utcText(0) == "00:00")
        #expect(RoundtableText.utcText(86_399_999) == "23:59")
        #expect(RoundtableText.utcText(1_761_400_000_000) == "13:46")
        #expect(RoundtableText.utcText(-60_000) == "23:59")
    }

    @Test("the TX line's clock reads the key's start, else the Core's count")
    func keyedClock() {
        let now = ContinuousClock.now
        #expect(PttButton.keyedSeconds(since: now - .seconds(5), fallback: 0, now: now) == 5)
        #expect(PttButton.keyedSeconds(since: now - .milliseconds(61_900), fallback: 9, now: now) == 61)
        #expect(PttButton.keyedSeconds(since: nil, fallback: 9, now: now) == 9)
        #expect(PttButton.keyedSince(PttController.Snapshot()) == nil)
    }

    @Test("Send is on only tuned here, live, not away, and within 500 characters and 10 lines")
    func sendRules() {
        #expect(RoundtableSheet.canSend(text: "hi", tunedHere: true, live: true, away: false, sending: false))
        #expect(!RoundtableSheet.canSend(text: "  ", tunedHere: true, live: true, away: false, sending: false))
        #expect(!RoundtableSheet.canSend(text: "hi", tunedHere: false, live: true, away: false, sending: false))
        #expect(!RoundtableSheet.canSend(text: "hi", tunedHere: true, live: false, away: false, sending: false))
        #expect(!RoundtableSheet.canSend(text: "hi", tunedHere: true, live: true, away: true, sending: false))
        #expect(!RoundtableSheet.canSend(text: String(repeating: "a", count: 501), tunedHere: true, live: true,
                                         away: false, sending: false))
        #expect(RoundtableSheet.counter(String(repeating: "a", count: 399)) == nil)
        #expect(RoundtableSheet.counter(String(repeating: "a", count: 400)) == "400 / 500")
        #expect(RoundtableSheet.counter(Array(repeating: "a", count: 11).joined(separator: "\n"))
                == "11 lines, up to 10")
    }

    // MARK: The sheet's places

    @Test("half height starts 48% down the band, full at its top, keyed below the gauges, above the dial strip")
    func sheetPlaces() {
        let half = MainScreen.roundtablePlace(bandHeight: 600, detent: .half, gaugesFoot: nil, dialStrip: false)
        #expect(half.top == 288 && half.height == 312)
        let full = MainScreen.roundtablePlace(bandHeight: 600, detent: .full, gaugesFoot: nil, dialStrip: false)
        #expect(full.top == 0 && full.height == 600)
        let keyed = MainScreen.roundtablePlace(bandHeight: 600, detent: .full, gaugesFoot: 330, dialStrip: false)
        #expect(keyed.top == 338 && keyed.height == 262)
        let strip = MainScreen.roundtablePlace(bandHeight: 600, detent: .half, gaugesFoot: nil, dialStrip: true)
        #expect(strip.top == 288 && strip.height == 600 - 92 - 288)
        #expect(DialLayer.stripHeight == 92 && DialLayer.stripKnobDiameter == 76)
        #expect(MainScreen.keepsStrip(.waterfallKnob) && MainScreen.keepsStrip(.thumbwheel))
        #expect(!MainScreen.keepsStrip(.off) && !MainScreen.keepsStrip(.sheetKnob))
        #expect(PttButton.holdDiameter < PttButton.diameter && PttButton.holdClearance == 24)
    }

    @Test("the smallest height adds the room's top, its first station row, the Tune bar and the box")
    func sheetSmallest() {
        #expect(RoundtableSheet.smallest(roomTop: 62, firstStationBottom: 52.4, tuneBar: 0, composer: 75) == 190)
        #expect(RoundtableSheet.smallest(roomTop: 62, firstStationBottom: 52, tuneBar: 49, composer: 75) == 238)
    }

    @Test("a drag holds the top between full and the smallest height, and the place never goes under it")
    func sheetDragClamps() {
        // A 600-point band, its smallest height 200: the top goes no lower than 400.
        #expect(RoundtableSheet.dragTop(startTop: 288, translation: -1000, fullHeight: 600, smallest: 200) == 0)
        #expect(RoundtableSheet.dragTop(startTop: 288, translation: 1000, fullHeight: 600, smallest: 200) == 400)
        #expect(RoundtableSheet.dragTop(startTop: 288, translation: -88, fullHeight: 600, smallest: 200) == 200)
        // A height lower than the smallest (one made before the Tune bar came) sits at the smallest.
        let low = MainScreen.roundtablePlace(bandHeight: 600, detent: .init(top: 0.95), gaugesFoot: nil,
                                             dialStrip: false, smallest: 200)
        #expect(low.top == 400 && low.height == 200)
        // With the dial strip, the smallest height stands on the strip.
        let strip = MainScreen.roundtablePlace(bandHeight: 600, detent: .init(top: 0.95), gaugesFoot: nil,
                                               dialStrip: true, smallest: 200)
        #expect(strip.top == 600 - 92 - 200 && strip.height == 200)
        // Full and half are as they were.
        #expect(MainScreen.roundtablePlace(bandHeight: 600, detent: .full, gaugesFoot: nil, dialStrip: false,
                                           smallest: 200).top == 0)
        #expect(MainScreen.roundtablePlace(bandHeight: 600, detent: .half, gaugesFoot: nil, dialStrip: false,
                                           smallest: 200).top == 288)
    }

    @Test("let go, the sheet stays where it is; let go over 60 points below its smallest height, it closes")
    func sheetDragEnds() {
        let stay = RoundtableSheet.dragEnded(startTop: 288, translation: -100, bandHeight: 600, fullHeight: 600,
                                             smallest: 200)
        #expect(stay == .stay(.at(top: 188, bandHeight: 600)))
        #expect(MainScreen.roundtablePlace(bandHeight: 600, detent: .at(top: 188, bandHeight: 600), gaugesFoot: nil,
                                           dialStrip: false, smallest: 200).top == 188)
        // Past full it stays at full.
        #expect(RoundtableSheet.dragEnded(startTop: 288, translation: -400, bandHeight: 600, fullHeight: 600,
                                          smallest: 200) == .stay(.full))
        // Under the smallest height by up to 60 points it settles at the smallest...
        #expect(RoundtableSheet.dragEnded(startTop: 288, translation: 172, bandHeight: 600, fullHeight: 600,
                                          smallest: 200) == .stay(.at(top: 400, bandHeight: 600)))
        // ...and by more, it closes.
        #expect(RoundtableSheet.closeBeyondSmallest == 60)
        #expect(RoundtableSheet.dragEnded(startTop: 288, translation: 173, bandHeight: 600, fullHeight: 600,
                                          smallest: 200) == .close)
    }

    @Test("a tap goes to full and back to the dragged height; never dragged, or dragged near full, back to half")
    func sheetToggle() {
        let dragged = RoundtableSheet.Detent.at(top: 150, bandHeight: 600)
        #expect(RoundtableSheet.toggled(dragged, lastDragged: dragged, bandHeight: 600) == .full)
        #expect(RoundtableSheet.toggled(.full, lastDragged: dragged, bandHeight: 600) == dragged)
        // Never dragged: half and full, as before.
        #expect(RoundtableSheet.toggled(.half, lastDragged: nil, bandHeight: 600) == .full)
        #expect(RoundtableSheet.toggled(.full, lastDragged: nil, bandHeight: 600) == .half)
        // Dragged to full, or within a few points of it: back to half.
        let nearFull = RoundtableSheet.Detent.at(top: 5, bandHeight: 600)
        #expect(RoundtableSheet.toggled(.full, lastDragged: nearFull, bandHeight: 600) == .half)
        #expect(RoundtableSheet.toggled(.full, lastDragged: .full, bandHeight: 600) == .half)
        // Near full counts as full: the tap goes back down.
        #expect(RoundtableSheet.toggled(nearFull, lastDragged: nearFull, bandHeight: 600) == .half)
    }

    @Test("the sheet remembers its last dragged height on this phone")
    func sheetPhoneMemory() throws {
        #expect(RoundtableSheet.opening(lastDragged: nil) == .half)
        let dragged = RoundtableSheet.Detent.at(top: 150, bandHeight: 600)
        #expect(RoundtableSheet.opening(lastDragged: dragged) == dragged)
        let suite = "roundtable-sheet-memory-\(UUID().uuidString)"
        let defaults = try #require(UserDefaults(suiteName: suite))
        defer { defaults.removePersistentDomain(forName: suite) }
        let model = AppModel(phoneSettings: PhoneSettings(defaults: defaults))
        #expect(model.roundtableSheetDragged == nil)
        model.roundtableSheetDragged = dragged
        // Closed and opened again, the same height.
        #expect(RoundtableSheet.opening(lastDragged: model.roundtableSheetDragged) == dragged)
        #expect(RoundtableSheet.opening(lastDragged: AppModel(phoneSettings: PhoneSettings(defaults: defaults))
            .roundtableSheetDragged) == dragged)
        model.roundtableSheetDragged = nil
        #expect(model.roundtableSheetDragged == nil)
    }

    @Test("LIVE and SAVE stay inside the waterfall and move together above the sheet")
    func liftedRecorderControls() throws {
        let place = DsrStripPlace(waterfall: CGRect(x: 0, y: 200, width: 350, height: 400), trailingInset: 0)
        // Two 22-point buttons, 4 points apart, with 3 clear above the sheet.
        // A lift of 5 points leaves LIVE exactly at the waterfall's top.
        for lift: CGFloat in [0, 3, 5] {
            let edge = RoundtablePanelEdge(top: place.save.maxY + 3 - lift)
            let live = try #require(place.recorderControl(place.live, edge: edge))
            let save = try #require(place.recorderControl(place.save, edge: edge))
            #expect(live == place.live.offsetBy(dx: 0, dy: -lift))
            #expect(save == place.save.offsetBy(dx: 0, dy: -lift))
            #expect(live.minY >= place.waterfall.minY)
            #expect(live.maxY < save.minY && save.maxY + 3 == edge.top)
        }
    }

    @Test("both recorder buttons hide before LIVE crosses the frequency scale and both return")
    func recorderControlsNeedRoomForBoth() {
        let place = DsrStripPlace(waterfall: CGRect(x: 0, y: 200, width: 350, height: 400), trailingInset: 0)
        let beside = RoundtablePanelEdge(top: place.save.midY, minX: 0, maxX: place.live.minX)
        for button in [place.live, place.save] {
            #expect(place.recorderControl(button, edge: nil) == button)
            #expect(place.recorderControl(button, edge: beside) == button)
            // Just short of the required 51 points, the old overlap at SAVE's
            // midpoint, then a sheet covering the waterfall and the entire band.
            for top in [place.waterfall.minY + 50.75, place.save.midY, place.waterfall.minY, 0] {
                #expect(place.recorderControl(button, edge: .init(top: top)) == nil)
            }
            #expect(place.recorderControl(button, edge: .init(top: place.save.maxY + 60)) == button)
        }
    }

    @Test("the earlier turns show at full height only, on your own frequency")
    func sheetEarlierAtFull() {
        #expect(RoundtableSheet.showsEarlier(.full, bandHeight: 600, viewing: false))
        #expect(RoundtableSheet.showsEarlier(.at(top: 5, bandHeight: 600), bandHeight: 600, viewing: false))
        #expect(!RoundtableSheet.showsEarlier(.at(top: 20, bandHeight: 600), bandHeight: 600, viewing: false))
        #expect(!RoundtableSheet.showsEarlier(.half, bandHeight: 600, viewing: false))
        #expect(!RoundtableSheet.showsEarlier(.full, bandHeight: 600, viewing: true))
    }

    // MARK: What the sheet's top edge would cut

    @Test("the sheet's top edge through a thing on the band hides it whole; clear of it, over it or at its edge, it stays")
    func panelEdgeCuts() {
        let tag = CGRect(x: 100, y: 300, width: 80, height: 22)
        // Not touched: the sheet's top is below it.
        #expect(!RoundtablePanelEdge(top: 400).cuts(tag))
        // Partly covered: hidden.
        #expect(RoundtablePanelEdge(top: 311).cuts(tag))
        #expect(RoundtablePanelEdge(top: 301.5).cuts(tag))
        #expect(RoundtablePanelEdge(top: 320.5).cuts(tag))
        // Fully under the sheet: covered by it, as before, not hidden.
        #expect(!RoundtablePanelEdge(top: 250).cuts(tag))
        #expect(!RoundtablePanelEdge(top: 0).cuts(tag))
        // At its edge, or reaching 1 point or less into it: it stays.
        #expect(RoundtablePanelEdge.tolerance == 1)
        #expect(!RoundtablePanelEdge(top: 322).cuts(tag))
        #expect(!RoundtablePanelEdge(top: 321).cuts(tag))
        #expect(!RoundtablePanelEdge(top: 300).cuts(tag))
        #expect(!RoundtablePanelEdge(top: 301).cuts(tag))
        // On its side the sheet is a column: a thing beside it is not cut.
        #expect(!RoundtablePanelEdge(top: 311, minX: 200, maxX: 700).cuts(tag))
        #expect(RoundtablePanelEdge(top: 311, minX: 150, maxX: 700).cuts(tag))
        // No sheet hides nothing.
        #expect(!RoundtablePanelEdge.hides(tag, under: nil))
        #expect(RoundtablePanelEdge.hides(tag, under: RoundtablePanelEdge(top: 311)))
    }

    @Test("the edge runs across the band upright and across the sheet's column on its side")
    func panelEdgeWidth() {
        #expect(RoundtableSheet.edge(top: 200, bandWidth: 390, sideways: false, leadingInset: 0, trailingInset: 0,
                                     sidewaysWidth: MainScreen.roundtableSidewaysWidth)
                == RoundtablePanelEdge(top: 200, minX: 0, maxX: 390))
        // On its side: at most 546 wide against the right inset...
        #expect(RoundtableSheet.edge(top: 0, bandWidth: 844, sideways: true, leadingInset: 47, trailingInset: 47,
                                     sidewaysWidth: MainScreen.roundtableSidewaysWidth)
                == RoundtablePanelEdge(top: 0, minX: 797 - 546, maxX: 797))
        // ...and never left of the left inset.
        #expect(RoundtableSheet.edge(top: 0, bandWidth: 500, sideways: true, leadingInset: 47, trailingInset: 47,
                                     sidewaysWidth: MainScreen.roundtableSidewaysWidth)
                == RoundtablePanelEdge(top: 0, minX: 47, maxX: 453))
    }

    @Test("a thing the edge cuts at a middle stop is back at the smallest height, and was whole at half")
    func panelEdgeMiddleAndSmallest() {
        // A 600-point band, its smallest height 200: the talker card from 160 to 220.
        let card = CGRect(x: 8, y: 160, width: 176, height: 60)
        func edge(_ detent: RoundtableSheet.Detent) -> RoundtablePanelEdge {
            let place = MainScreen.roundtablePlace(bandHeight: 600, detent: detent, gaugesFoot: nil, dialStrip: false,
                                                   smallest: 200)
            return RoundtableSheet.edge(top: place.top, bandWidth: 390, sideways: false, leadingInset: 0,
                                        trailingInset: 0, sidewaysWidth: MainScreen.roundtableSidewaysWidth)
        }
        #expect(edge(.at(top: 180, bandHeight: 600)).cuts(card))
        #expect(!edge(.at(top: 590, bandHeight: 600)).cuts(card), "the smallest height (top 400) leaves it whole")
        #expect(!edge(.half).cuts(card), "half (top 288) leaves it whole")
        #expect(!edge(.full).cuts(card), "full covers it, as before")
    }

    @Test("which original recorder frames the sheet cuts before LIVE and SAVE are placed together")
    func panelEdgeRecorderButtons() {
        // The waterfall from 300 to 600 on a 390-point band: LIVE 305 to 327, SAVE 331 to 353, the clock at the foot.
        let place = DsrStripPlace(waterfall: CGRect(x: 0, y: 300, width: 390, height: 300), trailingInset: 0)
        #expect(place.live == CGRect(x: 390 - 44 + 3, y: 305, width: 38, height: 22))
        #expect(place.save == CGRect(x: 390 - 44 + 3, y: 331, width: 38, height: 22))
        let throughSave = RoundtablePanelEdge(top: 342, minX: 0, maxX: 390)
        #expect(throughSave.cuts(place.save))
        #expect(!throughSave.cuts(place.live), "the original LIVE frame is above the edge")
        #expect(!throughSave.cuts(place.clock), "the clock under the sheet is covered, not hidden")
        let throughLive = RoundtablePanelEdge(top: 316, minX: 0, maxX: 390)
        #expect(throughLive.cuts(place.live) && !throughLive.cuts(place.save))
        // The smallest height: the edge below both, which stay.
        let low = RoundtablePanelEdge(top: 500, minX: 0, maxX: 390)
        #expect(!low.cuts(place.live) && !low.cuts(place.save) && !low.cuts(place.clock))
    }

    @Test("a flag the edge cuts hides whole with its round buttons, each flag on its own, and is back at the smallest height")
    func panelEdgeFlags() {
        // A 600-point band, its smallest height 200.
        func edge(_ detent: RoundtableSheet.Detent) -> RoundtablePanelEdge {
            let place = MainScreen.roundtablePlace(bandHeight: 600, detent: detent, gaugesFoot: nil, dialStrip: false,
                                                   smallest: 200)
            return RoundtableSheet.edge(top: place.top, bandWidth: 390, sideways: false, leadingInset: 0,
                                        trailingInset: 0, sidewaysWidth: MainScreen.roundtableSidewaysWidth)
        }
        let flag = CGRect(x: 100, y: 4, width: 200, height: 180)
        let column = CGRect(x: 70, y: 4, width: 26, height: 150)
        let middle = edge(.at(top: 90, bandHeight: 600))
        #expect(middle.top == 90)
        #expect(BandGestureLayer.flagHidden(flag: flag, column: column, under: middle))
        #expect(BandGestureLayer.flagHidden(flag: flag, column: nil, under: middle))
        // The smallest height (top 400): whole again.
        #expect(!BandGestureLayer.flagHidden(flag: flag, column: column, under: edge(.at(top: 590, bandHeight: 600))))
        // Full covers it, as before; no sheet hides nothing.
        #expect(!BandGestureLayer.flagHidden(flag: flag, column: column, under: edge(.full)))
        #expect(!BandGestureLayer.flagHidden(flag: flag, column: column, under: nil))
        // The edge through its round buttons alone hides the flag too.
        let short = CGRect(x: 100, y: 4, width: 200, height: 100)
        #expect(BandGestureLayer.flagHidden(flag: short, column: column, under: RoundtablePanelEdge(top: 130)))
        // Each flag on its own: one lower down, wholly under the sheet at the middle stop, is covered, not hidden.
        let lower = CGRect(x: 100, y: 200, width: 200, height: 180)
        #expect(!BandGestureLayer.flagHidden(flag: lower, column: nil, under: middle))
    }

    @Test("a drag that starts where a hidden flag stands is the band's there, not that slice's")
    func panelEdgeHiddenFlagTakesNoDrag() {
        let geometry = BandGeometry(centerHz: 7_245_000, spanHz: 48_000, size: CGSize(width: 390, height: 300),
                                    dbmRange: -140 ... -40)
        // A on lower sideband (its passband left of its line), B on upper.
        let a = BandSlice(id: 0, frequencyHz: 7_236_400, filterLowHz: -2_900, filterHighHz: -100, colour: "#102030",
                          lowerSideband: true)
        let b = BandSlice(id: 1, frequencyHz: 7_255_000, filterLowHz: 100, filterHighHz: 2_900, colour: "#102030",
                          lowerSideband: false)
        let placements = FlagLayout.layout(slices: [a, b], activeSliceId: 0, geometry: geometry)
        let flags = [(id: 0, placement: placements[0]), (id: 1, placement: placements[1])]
        let flag = placements[0].rect
        // On A's flag at its far end from A's line, clear of A's passband.
        let line = CGFloat(geometry.x(forHz: a.frequencyHz))
        let onFlag = CGPoint(x: flag.midX > line ? flag.maxX - 2 : flag.minX + 2, y: flag.midY)
        func target(_ placements: [FlagPlacement], at point: CGPoint) -> TuneGestures.DragTarget {
            TuneGestures.dragTarget(at: point, slices: [a, b], placements: placements, activeSliceId: 0,
                                    geometry: geometry, tunable: [0, 1])
        }
        #expect(target(placements, at: onFlag) == .slice(0), "a shown flag takes the drag")
        // The sheet's edge through A's flag alone.
        let edge = RoundtablePanelEdge(top: flag.midY)
        let hidden = BandGestureLayer.hiddenFlags(flags, columns: [:], under: edge)
        #expect(hidden == [0])
        let touch = BandGestureLayer.touchPlacements(flags, hidden: hidden)
        #expect(touch[1] == placements[1], "the flag the edge does not cut is unchanged")
        #expect(target(touch, at: onFlag) == .band, "a hidden flag takes no drag")
        // The passband stays in sight, and a drag on it still tunes its slice.
        let passband = CGPoint(x: geometry.x(forHz: 7_236_400 - 1_500), y: 280)
        #expect(target(touch, at: passband) == .slice(0))
        // No sheet: nothing hidden, every flag takes its drag.
        #expect(BandGestureLayer.hiddenFlags(flags, columns: [:], under: nil).isEmpty)
        #expect(BandGestureLayer.touchPlacements(flags, hidden: []) == placements)
    }

    @Test("the hold PTT reads Hold where the tap PTT reads Tap")
    func holdWords() {
        let idle = PttController.Snapshot()
        #expect(PttButton.words(idle, clock: "0:00").sub == "Tap")
        #expect(PttButton.holdWords(idle, clock: "0:00").sub == "Hold")
        #expect(PttButton.holdWords(idle, clock: "0:00").label == PttButton.words(idle, clock: "0:00").label)
    }

    // MARK: The hold, as a finger moves

    @Test("a finger at rest for the delay keys, and lifting it unkeys")
    func holdPressAndLift() {
        var hold = PttHold()
        #expect(hold.down(at: .zero, time: 10) == nil)
        #expect(hold.tick(time: 10.1) == nil)
        #expect(hold.tick(time: 10 + PttHold.delay) == .press)
        #expect(hold.move(to: CGPoint(x: 4, y: 4), inside: true) == nil)
        #expect(hold.up() == .release)
        #expect(hold.phase == .idle)
    }

    @Test("a quick tap never keys")
    func holdQuickTap() {
        var hold = PttHold()
        _ = hold.down(at: .zero, time: 10)
        #expect(hold.up() == nil)
        #expect(hold.tick(time: 11) == nil)
    }

    @Test("a swipe that starts on the button never keys, even if it comes to rest after")
    func holdSwipeNeverKeys() {
        var hold = PttHold()
        _ = hold.down(at: .zero, time: 10)
        #expect(hold.move(to: CGPoint(x: 0, y: -(PttHold.slop + 1)), inside: true) == nil)
        #expect(hold.phase == .spent)
        #expect(hold.tick(time: 12) == nil)
        #expect(hold.move(to: CGPoint(x: 0, y: -(PttHold.slop + 1)), inside: true) == nil)
        #expect(hold.tick(time: 14) == nil)
        #expect(hold.up() == nil)
    }

    @Test("a drag out of the button before the delay never keys")
    func holdDragOffNeverKeys() {
        var hold = PttHold()
        _ = hold.down(at: CGPoint(x: 20, y: 20), time: 10)
        #expect(hold.move(to: CGPoint(x: 22, y: 21), inside: false) == nil)
        #expect(hold.tick(time: 11) == nil)
        #expect(hold.up() == nil)
    }

    @Test("a held finger sliding off the button unkeys, and coming back does not key again")
    func holdSlideOffUnkeys() {
        var hold = PttHold()
        _ = hold.down(at: .zero, time: 10)
        #expect(hold.tick(time: 11) == .press)
        #expect(hold.move(to: CGPoint(x: 80, y: 0), inside: false) == .release)
        #expect(hold.move(to: .zero, inside: true) == nil)
        #expect(hold.tick(time: 12) == nil)
        #expect(hold.up() == nil)
    }

    @Test("a cancelled touch unkeys a held press and ends a press not yet held")
    func holdCancel() {
        var held = PttHold()
        _ = held.down(at: .zero, time: 10)
        _ = held.tick(time: 11)
        #expect(held.cancel() == .release)
        #expect(held.phase == .idle)
        var pressing = PttHold()
        _ = pressing.down(at: .zero, time: 10)
        #expect(pressing.cancel() == nil)
        #expect(pressing.tick(time: 11) == nil)
    }

    @Test("a second finger is ignored")
    func holdSecondFinger() {
        var hold = PttHold()
        _ = hold.down(at: .zero, time: 10)
        _ = hold.tick(time: 11)
        #expect(hold.down(at: CGPoint(x: 5, y: 5), time: 12) == nil)
        #expect(hold.phase == .held)
    }

    @Test("a quick tap on the hold PTT while the key is on unkeys; a swipe or a cancel does not")
    func holdQuickTapUnkeys() {
        var hold = PttHold()
        #expect(hold.down(at: .zero, time: 10, keyed: true) == nil)
        #expect(hold.up() == .unkey)
        #expect(hold.phase == .idle)
        // Held long enough, the key becomes the hold's: lifting lets go of it.
        _ = hold.down(at: .zero, time: 20, keyed: true)
        #expect(hold.tick(time: 20 + 2 * PttHold.delay) == .press)
        #expect(hold.up() == .release)
        // A swipe across a keyed button does nothing.
        _ = hold.down(at: .zero, time: 30, keyed: true)
        _ = hold.move(to: CGPoint(x: PttHold.slop + 1, y: 0), inside: true)
        #expect(hold.up() == nil)
        // A cancelled touch does nothing.
        _ = hold.down(at: .zero, time: 40, keyed: true)
        #expect(hold.cancel() == nil)
        #expect(hold.phase == .idle)
    }

    @Test("the hold view held past the delay lets go once when it leaves the window, and once when disabled")
    func holdViewLeavesWindow() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        for leave in ["window", "disabled"] {
            var actions: [PttHold.Action] = []
            let view = PttHoldView(frame: CGRect(x: 0, y: 0, width: 58, height: 58))
            view.act = { action in
                actions.append(action)
                PttButton.perform(action, on: transmit)
            }
            window.addSubview(view)
            let start = ProcessInfo.processInfo.systemUptime
            view.begin(at: CGPoint(x: 29, y: 29), time: start)
            view.tick(time: start + PttHold.delay + 0.05)
            #expect(actions == [.press], "\(leave)")
            #expect(view.phase == .held)
            #expect(await settle { transmit.ptt.state.isKeyed && station.keyed }, "\(leave)")
            if leave == "window" {
                view.removeFromSuperview()
            } else {
                view.enabled = false
            }
            #expect(actions == [.press, .release], "\(leave)")
            #expect(!transmit.holding)
            await transmit.settleHold()
            #expect(await settle { transmit.ptt.state == .idle && !station.keyed }, "\(leave)")
            // Nothing more once it has let go.
            view.removeFromSuperview()
            view.enabled = false
            #expect(actions == [.press, .release], "\(leave)")
        }
        await model.disconnect()
    }

    @Test("an idle hold view leaving the window or disabled sends nothing")
    func idleHoldViewLeavesQuietly() throws {
        var actions: [PttHold.Action] = []
        let view = PttHoldView(frame: CGRect(x: 0, y: 0, width: 58, height: 58))
        view.act = { actions.append($0) }
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.addSubview(view)
        view.removeFromSuperview()
        #expect(actions.isEmpty)
        view.enabled = false
        #expect(actions.isEmpty)
    }

    // MARK: The tap PTT, as a finger moves

    @Test("a still finger on the tap PTT taps; one that moved past the slop does not, even lifting on it")
    func tapReader() {
        var tap = PttTap()
        tap.down(at: CGPoint(x: 38, y: 38))
        tap.move(to: CGPoint(x: 38 + PttButton.tapSlop, y: 38))
        do { let tapped = tap.up(); #expect(tapped == true) }
        tap.down(at: CGPoint(x: 38, y: 38))
        tap.move(to: CGPoint(x: 38, y: 38 - PttButton.tapSlop - 1))
        #expect(tap.phase == .spent)
        tap.move(to: CGPoint(x: 38, y: 38))
        do { let tapped = tap.up(); #expect(tapped == false) }
        #expect(tap.phase == .idle)
    }

    @Test("a cancelled drag on the tap PTT leaves nothing behind: the next tap taps")
    func tapAfterCancelledDrag() {
        var tap = PttTap()
        tap.down(at: .zero)
        tap.move(to: CGPoint(x: 80, y: 0))
        tap.cancel()
        #expect(tap.phase == .idle)
        tap.down(at: .zero)
        do { let tapped = tap.up(); #expect(tapped == true) }
        // A touch whose end never came: the next touch starts fresh anyway.
        tap.down(at: .zero)
        tap.move(to: CGPoint(x: 80, y: 0))
        tap.down(at: .zero)
        do { let tapped = tap.up(); #expect(tapped == true) }
    }

    @Test("after a cancelled drag the tap PTT still keys, a drag neither keys nor unkeys, and a tap unkeys")
    func tapViewAfterCancelledDrag() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        var taps = 0
        let view = PttTapView(frame: CGRect(x: 0, y: 0, width: 76, height: 76))
        view.tap = {
            taps += 1
            transmit.tapPtt()
        }
        window.addSubview(view)
        defer { view.removeFromSuperview() }
        let centre = CGPoint(x: 38, y: 38)
        // A drag the system cancels (a call, Control Center): no key.
        view.begin(at: centre)
        view.move(to: CGPoint(x: 38, y: -40))
        view.touchesCancelled([], with: nil)
        #expect(view.phase == .idle)
        // A drag that lifts on the button: no key.
        view.begin(at: centre)
        view.move(to: CGPoint(x: 70, y: 38))
        view.move(to: centre)
        view.lift()
        await TransmitScreenTests.barrier(model, station)
        #expect(taps == 0 && !station.keyed && !transmit.ptt.transmitting)
        // The tap after them keys.
        view.begin(at: centre)
        view.lift()
        #expect(taps == 1)
        #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
        // Keyed, a drag cancelled midway and a drag that lifts change nothing.
        view.begin(at: centre)
        view.move(to: CGPoint(x: 38, y: 90))
        view.touchesCancelled([], with: nil)
        view.begin(at: centre)
        view.move(to: CGPoint(x: 0, y: 38))
        view.lift()
        await TransmitScreenTests.barrier(model, station)
        #expect(taps == 1 && transmit.ptt.state.isKeyed && station.keyed)
        // And the tap that unkeys still reaches it.
        view.begin(at: centre)
        view.lift()
        #expect(taps == 2)
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        await model.disconnect()
    }

    @Test("the tap PTT's view taps nothing disabled, and forgets its touch on leaving the window")
    func tapViewDisabledAndLeaving() throws {
        var taps = 0
        let view = PttTapView(frame: CGRect(x: 0, y: 0, width: 76, height: 76))
        view.tap = { taps += 1 }
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.addSubview(view)
        view.begin(at: CGPoint(x: 38, y: 38))
        view.removeFromSuperview()
        #expect(view.phase == .idle)
        view.lift()
        #expect(taps == 0)
        view.enabled = false
        view.begin(at: CGPoint(x: 38, y: 38))
        view.lift()
        #expect(taps == 0)
        view.enabled = true
        view.begin(at: CGPoint(x: 38, y: 38))
        view.lift()
        #expect(taps == 1)
    }

    // MARK: The hold, keying a fake Core

    @Test("a held press keys with tx.key and letting go unkeys with tx.unkey")
    func holdKeysAndUnkeys() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.holdPtt()
        #expect(transmit.holding)
        #expect(await settle { transmit.ptt.state.isKeyed })
        #expect(station.keyed)
        transmit.releaseHeldPtt()
        #expect(!transmit.holding)
        await transmit.settleHold()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        #expect(Self.verbs(station, "tx.unkey") > 0)
        await model.disconnect()
    }

    @Test("a press let go at once never leaves the radio keyed")
    func holdQuickRelease() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.holdPtt()
        transmit.releaseHeldPtt()
        await transmit.settleHold()
        await TransmitScreenTests.barrier(model, station)
        #expect(await settle { transmit.ptt.state == .idle })
        #expect(!station.keyed)
        #expect(!transmit.ptt.transmitting)
        await model.disconnect()
    }

    @Test("a second press while held keys nothing more, and one release unkeys")
    func holdNeverToggles() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.holdPtt()
        #expect(await settle { transmit.ptt.state.isKeyed })
        transmit.holdPtt()
        await transmit.settleHold()
        await TransmitScreenTests.barrier(model, station)
        #expect(transmit.ptt.state.isKeyed && station.keyed)
        transmit.releaseHeldPtt()
        await transmit.settleHold()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        await model.disconnect()
    }

    @Test("the scene losing focus lets go of a held press")
    func holdSceneInactive() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.holdPtt()
        #expect(await settle { transmit.ptt.state.isKeyed })
        transmit.sceneChanged(active: true)
        #expect(transmit.holding)
        transmit.sceneChanged(active: false)
        #expect(!transmit.holding)
        await transmit.settleHold()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        await model.disconnect()
    }

    @Test("the link dropping lets go of a held press, and nothing keys again by itself")
    func holdLinkDrops() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.holdPtt()
        #expect(await settle { transmit.ptt.state.isKeyed })
        await station.dropLink()
        #expect(await settle { !transmit.holding })
        #expect(await settle { !transmit.ptt.transmitting })
        #expect(!station.keyed)
        await model.disconnect()
    }

    @Test("the hold PTT leaving the screen with the sheet unkeys a held press")
    func holdSheetCloses() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        let shown = Shown()
        let (window, _) = try host(HoldHost(transmit: transmit, shown: shown))
        defer { window.isHidden = true }
        try await Task.sleep(for: .milliseconds(200))
        transmit.holdPtt()
        #expect(await settle { transmit.ptt.state.isKeyed })
        shown.on = false
        #expect(await settle { !transmit.holding })
        await transmit.settleHold()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        await model.disconnect()
    }

    @Test("a key made by a tap stays on when the sheet's hold PTT leaves the screen untouched")
    func tapKeyOutlivesTheSheet() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        let shown = Shown()
        let (window, _) = try host(HoldHost(transmit: transmit, shown: shown))
        defer { window.isHidden = true }
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state.isKeyed })
        shown.on = false
        try await Task.sleep(for: .milliseconds(300))
        await TransmitScreenTests.barrier(model, station)
        #expect(transmit.ptt.state.isKeyed && station.keyed)
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state == .idle })
        await model.disconnect()
    }

    @Test("a quick tap on the hold PTT unkeys a key made by a tap")
    func holdQuickTapUnkeysATapKey() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
        var actions: [PttHold.Action] = []
        let view = PttHoldView(frame: CGRect(x: 0, y: 0, width: 58, height: 58))
        view.act = { action in
            actions.append(action)
            PttButton.perform(action, on: transmit)
        }
        view.keyed = PttButton.look(transmit.ptt) == .keyed
        let start = ProcessInfo.processInfo.systemUptime
        view.begin(at: CGPoint(x: 29, y: 29), time: start)
        view.lift()
        #expect(actions == [.unkey])
        await transmit.settleHold()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        // Not keyed now, a quick tap keys nothing.
        view.keyed = false
        view.begin(at: CGPoint(x: 29, y: 29), time: start + 1)
        view.lift()
        await TransmitScreenTests.barrier(model, station)
        #expect(actions == [.unkey] && !station.keyed && !transmit.ptt.transmitting)
        await model.disconnect()
    }

    @Test("VoiceOver's activate on the hold PTT keys, and the next unkeys, a tap's key too")
    func holdAccessibilityActivate() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        PttButton.accessibilityActivate(transmit, keyed: PttButton.look(transmit.ptt) == .keyed)
        #expect(transmit.holding)
        #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
        PttButton.accessibilityActivate(transmit, keyed: PttButton.look(transmit.ptt) == .keyed)
        #expect(!transmit.holding)
        await transmit.settleHold()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
        PttButton.accessibilityActivate(transmit, keyed: PttButton.look(transmit.ptt) == .keyed)
        await transmit.settleHold()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        #expect(PttButton.holdHint == "Double-tap to talk, and double-tap again to stop.")
        await model.disconnect()
    }

    @Test("the sheet is keyed and the hold PTT's quick tap unkeys on one state, keying included")
    func holdKeyedIsTheSheetsKeyed() {
        let states: [PttController.State] = [.idle, .keying, .keyed(since: .now), .unkeying, .ending, .waiting, .linkLost,
                                              .heldElsewhere(device: "Radio", onAir: true)]
        for state in states {
            var ptt = PttController.Snapshot()
            ptt.state = state
            #expect(PttButton.holdKeyed(ptt) == ptt.transmitting, "\(state)")
        }
        var keying = PttController.Snapshot()
        keying.state = .keying
        #expect(PttButton.holdKeyed(keying))
    }

    @Test("while the key is still coming up, the first-run sheet's PTT shows and a quick tap on it unkeys")
    func firstRunKeyingFootUnkeys() async throws {
        let replies = HeldCommandReplies()
        let (model, station) = try await connected(additions: [.remoteTx, .roundtable], replies: replies)
        var scene = Self.boardScene()
        scene.firstRunAnswered = false
        try await station.deliverRoundtable(scene)
        let rt = model.roundtable
        #expect(await settle { rt.available && rt.room != nil && rt.askingFirstRun })
        let transmit = model.main.transmit
        // The Core keys, but its answer is held back: the PTT stays keying.
        replies.hold("tx.key")
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state == .keying && station.keyed })
        let (window, _) = try host(SheetHost(model: model, detent: .half))
        defer { window.isHidden = true }
        let hold = try #require(await settleView(PttHoldView.self, in: window))
        #expect(await settle { hold.keyed })
        hold.begin(at: CGPoint(x: hold.bounds.midX, y: hold.bounds.midY), time: ProcessInfo.processInfo.systemUptime)
        hold.lift()
        await transmit.settleHold()
        await replies.release("tx.key")
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        await model.disconnect()
    }

    @Test("a touch in the corner of either PTT's square keys nothing and never reaches the band; one in its circle keys")
    func pttCornersDoNothing() async throws {
        #expect(PttButton.inFace(CGPoint(x: 38, y: 38), of: CGRect(x: 0, y: 0, width: 76, height: 76)))
        #expect(PttButton.inFace(CGPoint(x: 38, y: 0), of: CGRect(x: 0, y: 0, width: 76, height: 76)))
        #expect(!PttButton.inFace(CGPoint(x: 4, y: 4), of: CGRect(x: 0, y: 0, width: 76, height: 76)))
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        for mode in [PttButton.Mode.tap, .hold(diameter: PttButton.holdDiameter)] {
            // The band under the PTT, as a view a touch that falls through lands on.
            let (window, _) = try host(ZStack {
                BandUnderPtt()
                PttButton(transmit: transmit, linkUp: true, mode: mode)
            })
            defer { window.isHidden = true }
            window.layoutIfNeeded()
            let band = try #require(await settleView(BandUnderPttView.self, in: window))
            let ptt: UIView
            if mode == .tap {
                ptt = try #require(await settleView(PttTapView.self, in: window))
            } else {
                ptt = try #require(await settleView(PttHoldView.self, in: window))
            }
            #expect(ptt.bounds.width > 0, "\(mode)")
            /// The view UIKit hands a touch at `point` (in the PTT's bounds) to.
            func hit(_ point: CGPoint) -> UIView? {
                window.hitTest(ptt.convert(point, to: window), with: nil)
            }
            func onPtt(_ point: CGPoint) -> Bool {
                hit(point).map { $0 === ptt || $0.isDescendant(of: ptt) } == true
            }
            func onBand(_ point: CGPoint) -> Bool {
                hit(point).map { $0 === band || $0.isDescendant(of: band) } == true
            }
            /// A whole touch, delivered where UIKit would, held past the hold's delay.
            func press(_ point: CGPoint) {
                let start = ProcessInfo.processInfo.systemUptime
                if let tap = ptt as? PttTapView {
                    tap.begin(at: point)
                    tap.lift()
                } else if let hold = ptt as? PttHoldView {
                    hold.begin(at: point, time: start)
                    hold.tick(time: start + PttHold.delay + 0.05)
                    hold.lift()
                }
            }
            // The square's corners: the PTT owns the touch, so it never
            // reaches the band to tune, and it keys nothing.
            let w = ptt.bounds.width
            for corner in [CGPoint(x: 3, y: 3), CGPoint(x: w - 3, y: 3), CGPoint(x: 3, y: w - 3),
                           CGPoint(x: w - 3, y: w - 3)] {
                #expect(onPtt(corner), "\(mode) \(corner)")
                #expect(!onBand(corner), "\(mode) \(corner)")
                press(corner)
            }
            if let hold = ptt as? PttHoldView {
                #expect(hold.phase == .idle)
            }
            await TransmitScreenTests.barrier(model, station)
            await transmit.settleHold()
            #expect(!transmit.ptt.transmitting && !station.keyed, "\(mode)")
            #expect(!transmit.holding, "\(mode)")
            // Just outside the square, the band still takes the touch.
            for outside in [CGPoint(x: w / 2, y: -3), CGPoint(x: w + 3, y: w / 2), CGPoint(x: w + 3, y: -3)] {
                #expect(onBand(outside), "\(mode) \(outside)")
                #expect(!onPtt(outside), "\(mode) \(outside)")
            }
            // Its center keys.
            let centre = CGPoint(x: ptt.bounds.midX, y: ptt.bounds.midY)
            #expect(onPtt(centre), "\(mode)")
            if let tap = ptt as? PttTapView {
                tap.begin(at: centre)
                tap.lift()
                #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
                tap.begin(at: centre)
                tap.lift()
            } else if let hold = ptt as? PttHoldView {
                let start = ProcessInfo.processInfo.systemUptime
                hold.begin(at: centre, time: start)
                hold.tick(time: start + PttHold.delay + 0.05)
                #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
                hold.lift()
                await transmit.settleHold()
            }
            #expect(await settle { transmit.ptt.state == .idle && !station.keyed }, "\(mode)")
        }
        await model.disconnect()
    }

    @Test("keyed with the first-run question open, the sheet shows a PTT, and a tap on it unkeys")
    func firstRunKeyedShowsAPtt() async throws {
        #expect(RoundtableSheet.showsKeyedFoot(asking: true, keyed: true, dialOn: false))
        #expect(!RoundtableSheet.showsKeyedFoot(asking: true, keyed: false, dialOn: false))
        #expect(!RoundtableSheet.showsKeyedFoot(asking: true, keyed: true, dialOn: true))
        #expect(!RoundtableSheet.showsKeyedFoot(asking: false, keyed: true, dialOn: false))
        let (model, station) = try await connected(additions: [.remoteTx, .roundtable])
        var scene = Self.boardScene()
        scene.firstRunAnswered = false
        try await station.deliverRoundtable(scene)
        let rt = model.roundtable
        #expect(await settle { rt.available && rt.room != nil && rt.askingFirstRun })
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
        let (window, _) = try host(SheetHost(model: model, detent: .half))
        defer { window.isHidden = true }
        // Some PTT is on screen while keyed, on top and touchable: a touch at
        // its center lands on it.
        let hold = try #require(await settleView(PttHoldView.self, in: window))
        #expect(hold.window != nil && !hold.isHidden && hold.bounds.width > 0)
        #expect(await settle {
            let center = hold.convert(CGPoint(x: hold.bounds.midX, y: hold.bounds.midY), to: window)
            return window.hitTest(center, with: nil).map { $0 === hold || $0.isDescendant(of: hold) } == true
        })
        #expect(await settle { hold.keyed })
        let start = ProcessInfo.processInfo.systemUptime
        hold.begin(at: CGPoint(x: hold.bounds.midX, y: hold.bounds.midY), time: start)
        hold.lift()
        await transmit.settleHold()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        await model.disconnect()
    }

    @Test("with the sheet closed the band's PTT still taps to key and taps again to unkey")
    func tapStillToggles() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
        transmit.releaseHeldPtt()
        await TransmitScreenTests.barrier(model, station)
        // Not a hold's key: a release that holds nothing leaves it on.
        #expect(transmit.ptt.state.isKeyed)
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        await model.disconnect()
    }

    // MARK: The app that owns the model

    @Test("Roundtable reads as not connected once the app that owns it is freed")
    func notConnectedAfterTheAppIsFreed() async throws {
        let station = try FakeStation(additions: [.roundtable])
        let defaults = try #require(UserDefaults(suiteName: "RoundtableSheetTests-\(UUID().uuidString)"))
        var model: AppModel? = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                                        displaySettings: BandDisplaySettingsStore(defaults: defaults),
                                        platform: platform.platform)
        await model?.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                             transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        let rt = try #require(model?.roundtable)
        #expect(await settle { rt.connected && rt.available })
        await model?.disconnect()
        weak var freed = model
        model = nil
        #expect(await settle { freed == nil })
        #expect(await settle { !rt.connected && !rt.available })
    }

    // MARK: The first-run question

    @Test("the first-run sheet's words are spec 11.2's")
    func firstRunWords() {
        #expect(RoundtableFirstRunSheet.title == "Roundtable is public")
        #expect(RoundtableFirstRunSheet.intro == "Roundtable shows who hears whom, live, to everyone on it and on its "
                + "web page. With your station on, they see:")
        #expect(RoundtableFirstRunSheet.readingsItem
                == "Your radio's reading of each talker, and how far you are from them")
        #expect(RoundtableFirstRunSheet.youItem == "Every station's reading of you while you talk")
        #expect(RoundtableFirstRunSheet.messagesItem == "Messages you post on your frequency")
        #expect(RoundtableFirstRunSheet.archive == "Your archive of who heard you stays private to you.")
        #expect(RoundtableFirstRunSheet.hideTitle == "Hide my station")
        #expect(RoundtableFirstRunSheet.hideText == "You still see everything. Your station and your readings are "
                + "not sent. Others can still hear you, and may name you when you talk.")
        #expect(RoundtableFirstRunSheet.stayHidden == "Stay hidden" && RoundtableFirstRunSheet.goLive == "Go live")
        #expect(RoundtableFirstRunSheet.foot == "Asked once for this station, on any of its devices. Change it any "
                + "time in Roundtable settings.")
        let who = RoundtableFirstRunSheet.whoItem(callsign: "kg4vcf", grid: "EM73")
        #expect(who.lead + (who.call ?? "") + (who.middle ?? "") + (who.grid ?? "")
                == "Your callsign KG4VCF and grid EM73")
        #expect(RoundtableFirstRunNote.head(hidden: true) == "Your station chose Stay hidden on another device.")
        #expect(RoundtableFirstRunNote.head(hidden: false) == "Your station went live from another device.")
    }

    @Test("with the question open nothing of the station is sent until it is answered")
    func firstRunSendsNothingBeforeTheAnswer() async throws {
        let (model, station) = try await connected(additions: [.remoteTx, .roundtable])
        var scene = Self.boardScene()
        scene.firstRunAnswered = false
        try await station.deliverRoundtable(scene)
        let rt = model.roundtable
        #expect(await settle { rt.available && rt.room != nil && !rt.firstRunAnswered })
        let (window, _) = try host(SheetHost(model: model, detent: .half))
        defer { window.isHidden = true }
        // Longer than a message's two seconds on screen.
        try await Task.sleep(for: .milliseconds(2_600))
        await TransmitScreenTests.barrier(model, station)
        #expect(station.roundtableAnswered.isEmpty)
        #expect(station.roundtablePosts.isEmpty)
        // D25: no roundtable verb of any kind went before the answer.
        #expect(Self.roundtableVerbs(station) == [])
        #expect(await rt.answerFirstRun(live: false) == nil)
        #expect(station.roundtableAnswered == ["answerFirstRun"])
        #expect(Self.roundtableVerbs(station).first == "roundtable.answerFirstRun")
        #expect(await settle { rt.firstRunAnswered })
        await model.disconnect()
    }

    // MARK: Shots

    @Test("shots: the flag line, half and full, keyed, the dial strip, the first run and the note")
    func shots() async throws {
        do {
            let (model, station) = try await shotStation()
            // This phone answered the question itself: no note.
            model.phoneSettings.roundtableFirstRunNoteSeen = true
            try await station.deliverRoundtable(Self.boardScene())
            #expect(await settle { model.roundtable.room != nil })
            try await shoot("01-band-flag-line", model: model, detent: nil)
            try await shoot("02-sheet-half", model: model, detent: .half)
            model.roundtable.setSignalFormat(.both)
            try await shoot("03-sheet-full-both", model: model, detent: .full)
            try await shoot("03-sheet-narrow-both", model: model, detent: .full, size: CGSize(width: 320, height: 700))
            model.roundtable.setSignalFormat(.dbm)
            model.main.transmit.tapPtt()
            #expect(await settle { model.main.transmit.ptt.transmitting })
            try await shoot("04-keyed-sheet-open", model: model, detent: .half)
            model.main.transmit.tapPtt()
            #expect(await settle { model.main.transmit.ptt.state == .idle })
            model.phoneSettings.dialKind = .waterfallKnob
            try await shoot("05-knob-sheet-open", model: model, detent: .half)
            model.phoneSettings.dialKind = .thumbwheel
            model.roundtable.setDraft("copy you 59", for: Self.room)
            model.main.transmit.tapPtt()
            #expect(await settle { model.main.transmit.ptt.transmitting })
            try await shoot("06-thumbwheel-keyed", model: model, detent: .half)
            model.main.transmit.tapPtt()
            #expect(await settle { model.main.transmit.ptt.state == .idle })
            model.phoneSettings.dialKind = .off
            await model.disconnect()
        }
        do {
            let (model, station) = try await shotStation()
            var scene = Self.boardScene()
            scene.firstRunAnswered = false
            try await station.deliverRoundtable(scene)
            #expect(await settle { model.roundtable.room != nil })
            // Opened as the line opens it, at half: the question takes the full height.
            try await shoot("07-first-run", model: model, detent: .half)
            await model.disconnect()
        }
        do {
            let (model, station) = try await shotStation()
            var scene = Self.boardScene()
            // Answered Stay hidden on another device: this phone shows the note once.
            scene.hidden = true
            scene.link = .hidden
            try await station.deliverRoundtable(scene)
            #expect(await settle { model.roundtable.room != nil })
            try await shoot("08-first-run-note", model: model, detent: .half)
            await model.disconnect()
        }
    }

    @Test("frequency phone renders exact cochannel people, last-talker reports, units and retained chat")
    func frequencyShots() async throws {
        let (model, station) = try await shotStation(frequency: true)
        model.phoneSettings.roundtableFirstRunNoteSeen = true
        var scene = Self.boardScene()
        let source = Self.room
        scene.roomRecords[source] = scene.roomRecords[source]?.map { original in
            var record = original
            if record.fields["record"] == .string("member") || record.fields["record"] == .string("reading") {
                record.fields["sourceRoom"] = .string(source)
            }
            if record.fields["record"] == .string("member") {
                record.fields["hz"] = .number(7_236_400)
                record.fields["slice"] = .number(0)
                record.fields["bearingDeg"] = .number(82)
            }
            if record.fields["record"] == .string("message") {
                record.fields["hz"] = .number(7_236_400)
                record.fields["family"] = .string("lsb")
            }
            if record.fields["record"] == .string("turn") {
                record.fields["sourceRoom"] = .string(source)
                record.fields["hz"] = .number(7_236_400)
            }
            if case .array(let talkers)? = record.fields["talkers"] {
                record.fields["talkers"] = .array(talkers.map { value in
                    guard case .object(var talker) = value else { return value }
                    talker["sourceRoom"] = .string(source)
                    talker["hz"] = .number(7_236_400)
                    talker["grid"] = .string("EM73")
                    return .object(talker)
                })
            }
            return record
        }
        scene.rooms[0]["stations"] = .array((scene.roomRecords[source] ?? []).compactMap { record in
            guard record.fields["record"] == .string("member") else { return nil }
            var station = record.fields
            station["family"] = .string("lsb")
            return .object(station)
        })
        for (call, hz, roomId) in [("W1AW", Int64(7_242_800), "lsb-7240000"),
                                   ("K9XYZ", Int64(7_256_700), "lsb-7256000")] {
            var summary = FakeStation.roundtableSummary(id: roomId, members: 1)
            summary["stations"] = .array([.object([
                "ref": .string("person-" + call), "sourceRoom": .string(roomId), "slice": .number(0),
                "hz": .number(Double(hz)), "family": .string("lsb"), "callsign": .string(call),
                "nth": .number(1), "grid": .string("EM73"), "keyed": .bool(false),
                "away": .bool(false), "joining": .bool(false),
            ])])
            scene.rooms.append(summary)
        }
        scene.frequencyPresences = [0: source]
        try await station.deliverRoundtable(scene)
        model.roundtable.activeSliceId = 0
        #expect(await settle { model.roundtable.room?.members.first?.hz != nil && model.roundtable.version == 2 })
        #expect(model.roundtable.frequencyRows.first?.stations.count == 5)
        #expect(model.roundtable.frequencyRows.map(\.hz) == [7_236_400, 7_242_800, 7_256_700])
        let tags = RoundtableTagLayout.tags(model.roundtable, sliceIds: [0, 1])
        #expect(tags.count == 3 && tags[0].label.contains("\n"))
        #expect(tags[0].card?.state == .known("K4ABC"))
        #expect(tags[0].card?.reports.first?.reporter == "N4XYZ")
        #expect(tags[0].card?.reports.first.map { RoundtableText.signalLines($0.reading, format: .dbm) } == ["-43"])
        #expect(RoundtableTagLayout.cardSignal(-43, format: .dbm, narrow: false) == "\u{2212}43")
        #expect(RoundtableTagLayout.cardSignal(-43, format: .sUnits, narrow: false) == "S9 +30")
        #expect(RoundtableTagLayout.cardSignal(-43, format: .both, narrow: false) == "S9 +30 \u{2212}43")
        #expect(RoundtableTagLayout.cardSignal(-43, format: .both, narrow: true) == "S9 +30")
        let summary = try #require(model.roundtable.frequencyRows.first)
        var reportView = try #require(model.roundtable.room)
        reportView.earlier = []
        let reportNow = Int64(Date().timeIntervalSince1970 * 1000)
        reportView.now[0].hz = 7_242_800
        #expect(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow)?.state == .waiting)
        reportView.now[0].hz = summary.hz
        // A turn in another source room still shows (D3), with no readings:
        // its turn id means nothing to this room's listeners.
        reportView.now[0].sourceRoom = "another-source"
        let elsewhere = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        #expect(elsewhere.state == .known("K4ABC") && elsewhere.reports.isEmpty)
        reportView.now[0].sourceRoom = source
        reportView.now[0].kind = "doubled"
        for i in reportView.members.indices where reportView.members[i].callsign == "K4ABC" {
            reportView.members[i].keyed = true
        }
        let doubled = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        #expect(doubled.state == .doubled && doubled.reports.first?.reporter == "N4XYZ")
        #expect(doubled.participants == ["K4ABC"])
        #expect(doubled.accessibilityText.contains("combined RF"))
        var singleStation = summary
        singleStation.stations = Array(summary.stations.prefix(1))
        #expect(RoundtableTagLayout.card(for: singleStation, view: reportView, now: reportNow)?.reports.isEmpty == false)
        var second = reportView.now[0].talkers[0]
        second.callsign = "N4XYZ"
        second.ref = reportView.members.first(where: { $0.callsign == "N4XYZ" })?.ref
        second.sourceRoom = source
        second.nth = 2
        reportView.now[0].talkers.append(second)
        for i in reportView.members.indices where reportView.members[i].callsign == "N4XYZ" {
            reportView.members[i].keyed = true
        }
        let overlapping = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        #expect(overlapping.participants == ["K4ABC", "N4XYZ (2)"])
        #expect(!overlapping.reports.contains(where: { $0.reporter == "N4XYZ" }))
        var third = second
        third.callsign = "W3XYZ"
        third.ref = "third"
        reportView.now[0].talkers.append(third)
        var thirdMember = reportView.members[0]
        thirdMember.ref = "third"
        thirdMember.callsign = "W3XYZ"
        thirdMember.keyed = true
        reportView.members.append(thirdMember)
        let three = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        #expect(RoundtableTagLayout.cardHead(RoundtableCardData(kind: .double, hz: three.reports.isEmpty ? 0 : 1, keyed: three.participants),
                                             narrow: false) == "Double \u{00B7} 3")
        reportView.now[0].end = reportNow
        reportView.earlier = [reportView.now[0]]
        reportView.now = []
        let endedDouble = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        #expect(endedDouble.ended && endedDouble.caption == "Last double")
        reportView.now = [try #require(model.roundtable.room?.now.first)]
        reportView.now[0].id += 1
        let remaining = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        #expect(remaining.state == .known("K4ABC") && remaining.reports.isEmpty)
        reportView.earlier = []
        // The unknown turn these readings belong to, with N4XYZ no longer
        // transmitting: a keyed station is never a listener (D2).
        reportView.now[0].id = 12
        reportView.now[0].kind = "unknown"
        reportView.now[0].talkers = []
        for i in reportView.members.indices where reportView.members[i].callsign == "N4XYZ" {
            reportView.members[i].keyed = false
        }
        let unknown = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        #expect(unknown.state == .unknown && unknown.reports.first?.reporter == "N4XYZ")
        reportView.now[0] = try #require(model.roundtable.room?.now.first)
        var duplicate = reportView.members[1]
        duplicate.ref = "k/1"
        duplicate.sourceRoom = "another-source"
        duplicate.callsign = "K4ABC"
        duplicate.nth = 2
        duplicate.km = 0
        reportView.members.append(duplicate)
        let scoped = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        // Turn ids are local to a source room: the same id elsewhere is another turn.
        #expect(scoped.state == .known("K4ABC") && scoped.reports.first?.reporter == "N4XYZ")
        #expect(!scoped.reports.contains { $0.id == "another-source/k/1" })
        for i in reportView.members.indices { reportView.members[i].reading?.turn = 999 }
        let mismatched = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow))
        #expect(mismatched.reports.isEmpty)
        // The two nearest members have absent/invalid readings; a later,
        // matching report must still occupy the compact card's first row.
        reportView = try #require(model.roundtable.room)
        for i in reportView.members.indices {
            if reportView.members[i].callsign == "N4XYZ" { reportView.members[i].reading?.present = false }
            if reportView.members[i].callsign == "KG4VCF" { reportView.members[i].reading?.dbm = .nan }
            if reportView.members[i].callsign == "K4QRS" { reportView.members[i].reading?.turn = 999 }
            if reportView.members[i].callsign == "W9ABC" { reportView.members[i].reading?.t = reportNow - 41_000 }
        }
        reportView.earlier = [reportView.now[0]]
        reportView.earlier[0].end = reportNow - 5000
        reportView.now = []
        let quiet = try #require(RoundtableTagLayout.card(for: summary, view: reportView, now: reportNow + 1000))
        #expect(quiet.state == .known("K4ABC") && quiet.ended)
        #expect(quiet.reports.map(\.reporter) == ["W9ABC"])
        #expect(quiet.reports.first?.age == "42 s" && quiet.reports.first?.stale == true)
        #expect(quiet.reports.first?.reading.t == reportNow - 41_000)
        try await shoot("frequency-spectrum-portrait", model: model, detent: nil)
        try await shoot("frequency-spectrum-landscape", model: model, detent: nil, size: CGSize(width: 874, height: 402))
        var longIdentityScene = scene
        longIdentityScene.rooms[0]["talkers"] = .array([.string("EA8/KG4VCF/MM/QRP")])
        if case .array(let stations)? = longIdentityScene.rooms[0]["stations"] {
            longIdentityScene.rooms[0]["stations"] = .array(stations.map { value in
                guard case .object(var station) = value, station["ref"] == .string("k/1") else { return value }
                station["callsign"] = .string("EA8/KG4VCF/MM/QRP")
                station["nth"] = .number(2)
                return .object(station)
            })
        }
        longIdentityScene.roomRecords[source] = longIdentityScene.roomRecords[source]?.map { original in
            var record = original
            if record.id == "member:k/1" {
                record.fields["callsign"] = .string("EA8/KG4VCF/MM/QRP")
                record.fields["nth"] = .number(2)
            }
            if record.id == "turn:12", case .array(let talkers)? = record.fields["talkers"] {
                record.fields["talkers"] = .array(talkers.map { value in
                    guard case .object(var talker) = value else { return value }
                    talker["callsign"] = .string("EA8/KG4VCF/MM/QRP")
                    talker["nth"] = .number(2)
                    return .object(talker)
                })
            }
            return record
        }
        try await station.deliverRoundtable(longIdentityScene)
        try #require(await settle { model.roundtable.room?.now.first?.talkers.first?.callsign == "EA8/KG4VCF/MM/QRP" })
        try await shoot("overlay-long-identity-small-portrait", model: model, detent: nil, size: CGSize(width: 393, height: 852))
        try await station.deliverRoundtable(scene)
        try #require(await settle { model.roundtable.room?.now.first?.talkers.first?.callsign == "K4ABC" })
        try await shoot("frequency-half-mi", model: model, detent: .half)
        model.roundtable.setSignalFormat(.both)
        try await shoot("overlay-both-landscape", model: model, detent: nil, size: CGSize(width: 874, height: 402))
        try await shoot("overlay-both-half-small", model: model, detent: .half, size: CGSize(width: 393, height: 852))
        model.roundtable.setSignalFormat(.dbm)
        try await shoot("frequency-full-mi", model: model, detent: .full)
        try await shoot("frequency-keyboard-mi", model: model, detent: .full, typing: true)
        model.settings.apply(.settingsValue(.init(key: "Roundtable/DistanceUnits", origin: "other",
            properties: [.init(name: "Roundtable/DistanceUnits", value: .utf8("km"))])))
        #expect(await settle { model.roundtable.distanceUnits == "km" })
        try await shoot("frequency-landscape-km", model: model, detent: .half, size: CGSize(width: 874, height: 402))
        var emptyScene = scene
        emptyScene.rooms[0]["state"] = .string("unknown")
        emptyScene.rooms[0]["members"] = .number(2)
        emptyScene.rooms[0]["talkers"] = .array([])
        if case .array(let stations)? = emptyScene.rooms[0]["stations"] {
            emptyScene.rooms[0]["stations"] = .array(Array(stations.prefix(2)))
        }
        emptyScene.roomRecords[source] = emptyScene.roomRecords[source]?.map { original in
            var record = original
            if record.fields["record"] == .string("reading") { record.fields["present"] = .bool(false) }
            if record.id == "turn:12" {
                record.fields["kind"] = .string("unknown")
                record.fields["talkers"] = .array([])
            }
            return record
        }
        try await station.deliverRoundtable(emptyScene)
        #expect(await settle { model.roundtable.frequencyRows.first?.stations.count == 2
            && model.roundtable.room?.now.first?.kind == "unknown" })
        try await shoot("overlay-unknown-no-reports-small-portrait", model: model, detent: nil, size: CGSize(width: 393, height: 852))
        try await shoot("overlay-unknown-no-reports-small-half", model: model, detent: .half, size: CGSize(width: 393, height: 852))
        var endedScene = emptyScene
        endedScene.rooms[0]["state"] = .string("quiet")
        endedScene.roomRecords[source] = endedScene.roomRecords[source]?.map { original in
            var record = original
            if record.id == "turn:12" { record.fields["end"] = .number(Double(Int64(Date().timeIntervalSince1970 * 1000) - 5000)) }
            return record
        }
        try await station.deliverRoundtable(endedScene)
        try #require(await settle { model.roundtable.room?.now.isEmpty == true
            && model.roundtable.room?.earlier.contains(where: { $0.id == 12 && $0.end != nil }) == true })
        try await shoot("overlay-ended-unknown-small-half", model: model, detent: .half, size: CGSize(width: 393, height: 852))
        await station.deliverRoundtableState { $0.link = .offline }
        #expect(await settle { model.roundtable.historyStatus == "History stale · offline" })
        try await shoot("frequency-history-offline", model: model, detent: .full)
        await model.disconnect()
    }

    // MARK: Helpers

    /// Slice A in a 40 m room of five: K4ABC on the air, readings of it
    /// near and far, you, an earlier turn and messages, the newest naming you.
    static func boardScene() -> FakeStation.RoundtableScene {
        let now = Int64(Date().timeIntervalSince1970 * 1000)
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
            FakeStation.roundtableReading(ref: ref, dbm: dbm, t: now - ageMs, turn: 12)
        }
        let records: [LinkMessage.RecordBatch.Record] = [
            member("k/1", "K4ABC", km: nil, offset: 0, seq: 0),
            member("n/2", "N4XYZ", km: 215, offset: 0, seq: 1), reading("n/2", -43, ageMs: 3_000),
            member("q/3", "K4QRS", km: 593, offset: -20, seq: 2), reading("q/3", -55, ageMs: 1_000),
            member("w/5", "W9ABC", km: 1_210, offset: 40, seq: 3), reading("w/5", -64, ageMs: 25_000),
            member("y/4", "KG4VCF", km: 340, offset: 0, seq: 4, you: true), reading("y/4", -61, ageMs: 1_000),
            .init(id: "turn:12", fields: [
                "record": .string("turn"), "id": .number(12), "kind": .string("talking"),
                "talkers": .array([.object(["ref": .string("k/1"), "callsign": .string("K4ABC"), "nth": .number(1)])]),
                "start": .number(Double(now - 78_000)), "end": .null, "ending": .bool(false), "heard": .number(3),
                "mine": .null,
            ]),
            FakeStation.roundtableTurn(id: 11, start: now - 200_000, end: now - 140_000),
            FakeStation.roundtableName(turn: 11, name: "N0CALL", count: 2),
            FakeStation.roundtableMessage(id: 21, t: now - 90_000, callsign: "N4XYZ", text: "good copy all"),
            FakeStation.roundtableMessage(id: 22, t: now - 30_000, callsign: "K4QRS", text: "KG4VCF you are S9 here"),
        ]
        return FakeStation.RoundtableScene(
            rooms: [FakeStation.roundtableSummary(id: room, members: 5, talkers: ["K4ABC"])],
            roomRecords: [room: records], linkSince: now - 600_000, mentionCounts: [room: 1], sliceRooms: [0: room])
    }

    private func connected(additions: FakeStation.Additions = [.remoteTx],
                           replies: HeldCommandReplies? = nil, defaults suppliedDefaults: UserDefaults? = nil) async throws -> (AppModel, FakeStation) {
        let defaults = try #require(suppliedDefaults ?? UserDefaults(suiteName: "RoundtableSheetTests-\(UUID().uuidString)"))
        let model = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                             displaySettings: BandDisplaySettingsStore(defaults: defaults),
                             platform: platform.platform)
        model.main.transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let station = try FakeStation(additions: additions)
        let factory = station.transportFactory
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: { endpoint, trust in
            let inner = factory(endpoint, trust)
            guard let replies else {
                return inner
            }
            return ReplyHoldingTransport(inner: inner, replies: replies)
        })
        #expect(await station.waitUntilLive())
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("", short: "", keyed: false)
                + [.init(ordinal: 3, name: "txSliceId", value: .i64(0)),
                   .init(ordinal: 17, name: "stopSerial", value: .i64(0))])))
        #expect(await settle { model.main.transmit.permitted && model.connection == .connected })
        return (model, station)
    }

    /// A fake Core with Roundtable, the main screen's two slices and a band to draw them on.
    private func shotStation(frequency: Bool = false, defaults: UserDefaults? = nil) async throws -> (AppModel, FakeStation) {
        let additions: FakeStation.Additions = frequency ? [.remoteTx, .roundtableFrequency] : [.remoteTx, .roundtable]
        let (model, station) = try await connected(additions: additions, defaults: defaults)
        try await MainScreenShotTests.fill(station)
        #expect(await settle { model.main.slices.entries.count == 2 })
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        return (model, station)
    }

    /// Every roundtable verb the phone sent, in order.
    private static func roundtableVerbs(_ station: FakeStation) -> [String] {
        station.messages.compactMap(TransmitScreenTests.invoke).map(\.verb).filter { $0.hasPrefix("roundtable.") }
    }

    /// The first `type` view in `window`, once one is there.
    private func settleView<V: UIView>(_ type: V.Type, in window: UIWindow,
                                      matching: (V) -> Bool = { _ in true }) async -> V? {
        func find(_ view: UIView) -> V? {
            if let match = view as? V, matching(match) {
                return match
            }
            for child in view.subviews {
                if let match = find(child) {
                    return match
                }
            }
            return nil
        }
        var found: V?
        _ = await settle {
            window.layoutIfNeeded()
            found = find(window)
            return found != nil
        }
        return found
    }

    private static func verbs(_ station: FakeStation, _ verb: String) -> Int {
        station.messages.compactMap(TransmitScreenTests.invoke).filter { $0.verb == verb }.count
    }

    private func settle(seconds: Double = 30, _ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(50))
        }
        return condition()
    }

    private func host<Content: View>(_ content: Content,
                                     size: CGSize = CGSize(width: 402, height: 874)) throws -> (UIWindow, UIView) {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(content.preferredColorScheme(.dark))
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        return (window, host.view)
    }

    private func reportsGlyphsAreDrawn(_ image: UIImage, in rect: CGRect) -> Bool {
        guard let raster = image.cgImage,
              let crop = raster.cropping(to: rect.applying(CGAffineTransform(scaleX: image.scale, y: image.scale)).integral) else { return false }
        let width = crop.width, height = crop.height
        var pixels = [UInt8](repeating: 0, count: width * height * 4)
        guard let context = CGContext(data: &pixels, width: width, height: height, bitsPerComponent: 8,
            bytesPerRow: width * 4, space: CGColorSpaceCreateDeviceRGB(),
            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue | CGBitmapInfo.byteOrder32Big.rawValue) else { return false }
        context.draw(crop, in: CGRect(x: 0, y: 0, width: width, height: height))
        var blueGlyphPixels = 0
        for offset in stride(from: 0, to: pixels.count, by: 4) {
            let red = Int(pixels[offset]), green = Int(pixels[offset + 1]), blue = Int(pixels[offset + 2])
            if green > 60, green * 5 > red * 6, blue * 10 > green * 11 { blueGlyphPixels += 1 }
        }
        return blueGlyphPixels >= 20
    }

    private func shoot(_ name: String, model: AppModel, detent: RoundtableSheet.Detent?,
                       size: CGSize = CGSize(width: 402, height: 874), typing: Bool = false) async throws {
        let (window, _) = try host(RoundtableShotRoot(model: model, detent: detent), size: size)
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let oldAccessibility = SetupTypedEntryTests.applicationAccessibility()
        if name.hasPrefix("overlay-") { SetupTypedEntryTests.setApplicationAccessibility(true) }
        defer { if name.hasPrefix("overlay-") { SetupTypedEntryTests.setApplicationAccessibility(oldAccessibility) } }
        let bandDraw = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        let band = model.main.band
        BandFlagShotTests.feed(band, width: bandDraw.requestedPixels, lines: Int(size.height * 3))
        try await ShotWait.requireBandShown(band, in: window, after: bandDraw)
        if typing {
            let input = try #require(await settleView(UITextView.self, in: window, matching: { $0.isEditable }))
            input.becomeFirstResponder()
            #expect(await settle { input.isFirstResponder })
        }
        try await Task.sleep(for: .milliseconds(300))
        var landscapeScroll: UIScrollView?
        if name == "frequency-landscape-km" {
            let scroll = try #require(await settleView(UIScrollView.self, in: window, matching: { scroll in
                let frame = scroll.convert(scroll.bounds, to: window)
                return frame.minX > size.width * 0.3 && frame.width > 400
                    && scroll.contentSize.height > scroll.bounds.height + 50
            }))
            #expect(scroll.bounds.height >= 100, "Landscape reports need a usable native scroll viewport")
            let composer = try #require(await settleView(UITextView.self, in: window, matching: { $0.isEditable }))
            #expect(scroll.convert(scroll.bounds, to: window).maxY <= composer.convert(composer.bounds, to: window).minY,
                    "The pinned composer must not overlap the report viewport")
            scroll.setContentOffset(.zero, animated: false)
            window.layoutIfNeeded()
            print("Landscape Roundtable viewport=\(scroll.bounds.height) content=\(scroll.contentSize.height)")
            landscapeScroll = scroll
        }
        var reportsRect: CGRect?
        if name.hasPrefix("overlay-"), let tag = RoundtableTagLayout.tags(model.roundtable, sliceIds: [0]).first {
            let node = try #require(SetupTypedEntryTests.element("roundtableTag.\(tag.roomId)", in: window))
            let frame = window.convert(node.accessibilityFrame, from: window.screen.coordinateSpace)
            // The head's frequency, in the card's blue, says the card has drawn.
            if model.roundtable.cardData(context: tag.roomId).kind != .quiet, frame.width >= RoundtableTagLayout.cardTightBelow {
                reportsRect = CGRect(x: frame.midX, y: frame.minY + 5, width: frame.width / 2 - 2, height: 15)
            }
            print("Overlay native bounds name=\(name) width=\(frame.width) height=\(frame.height)")
        }
        func save(_ captureName: String) async throws {
            var completed: UIImage?
            try #require(await ShotWait.until {
                var complete = false
                let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
                    complete = window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
                }
                // SwiftUI can commit a complete backing image before all
                // newly inserted content is drawn. These online fixtures need
                // the actual Reports glyphs, not merely a complete border.
                let reportsDrawn = reportsRect.map { reportsGlyphsAreDrawn(image, in: $0) } ?? true
                if complete && reportsDrawn { completed = image }
                return complete && reportsDrawn
            }, "Native capture must contain complete image data")
            let image = try #require(completed)
            if let directory = ProcessInfo.processInfo.environment["NEREUS_MAIN_SHOTS"], !directory.isEmpty,
               let data = image.pngData() {
                let url = URL(fileURLWithPath: directory).appendingPathComponent("roundtable-\(captureName).png")
                try data.write(to: url)
                print("Wrote \(url.path)")
            }
        }
        try await save(name)
        if let scroll = landscapeScroll {
            // SwiftUI Text is drawn inside a hosting view; UIKit accessibility
            // descendants are not a reliable visibility oracle in this render host.
            // Check the actual scroll geometry and semantic fixture independently,
            // then retain the rendered end-of-conversation image for visual review.
            #expect(model.roundtable.room?.messages.contains(where: {
                $0.text?.contains("KG4VCF you are S9 here") == true
            }) == true)
            // Page through the real viewport so LazyVStack materializes rows.
            // Jumping directly to an estimated end can expose blank estimated
            // space while reporting a self-consistent contentSize/offset pair.
            for _ in 0..<12 {
                let end = max(0, scroll.contentSize.height - scroll.bounds.height
                              + scroll.adjustedContentInset.bottom)
                let destination = min(end, scroll.contentOffset.y + scroll.bounds.height * 0.75)
                scroll.setContentOffset(CGPoint(x: 0, y: destination), animated: false)
                await ShotWait.laidOut(window)
            }
            let visibleEnd = scroll.contentOffset.y + scroll.bounds.height
                - scroll.adjustedContentInset.bottom
            #expect(scroll.contentOffset.y > 50)
            #expect(abs(visibleEnd - scroll.contentSize.height) <= 1,
                    "The native viewport must reach the conversation end")
            print("Landscape conversation end=\(visibleEnd) content=\(scroll.contentSize.height)")
            try await save(name + "-chat-scrolled")
        }
    }
}

/// Whether the hold PTT's host shows it.
@MainActor
private final class Shown: ObservableObject {
    @Published var on = true
}

/// The sheet's hold PTT alone, shown until `shown` turns off, as the sheet closing takes it away.
private struct HoldHost: View {
    @ObservedObject var transmit: TransmitModel
    @ObservedObject var shown: Shown

    var body: some View {
        ZStack {
            Color.black
            if shown.on {
                PttButton(transmit: transmit, linkUp: true, mode: .hold(diameter: PttButton.holdDiameter))
            }
        }
    }
}

/// The band under a PTT: a plain view, so a hit test shows a touch that falls through to it.
private struct BandUnderPtt: UIViewRepresentable {
    func makeUIView(context: Context) -> BandUnderPttView {
        BandUnderPttView()
    }

    func updateUIView(_ view: BandUnderPttView, context: Context) {}
}

/// See ``BandUnderPtt``.
final class BandUnderPttView: UIView {}

/// The main screen with the Roundtable sheet open.
private struct SheetHost: View {
    @ObservedObject var model: AppModel
    let detent: RoundtableSheet.Detent

    var body: some View {
        MainScreen(app: model, main: model.main, roundtableSheet: detent)
    }
}

/// The app's root as `RootView` lays it out, with the Roundtable sheet open or not.
private struct RoundtableShotRoot: View {
    @ObservedObject var model: AppModel
    let detent: RoundtableSheet.Detent?

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, roundtableSheet: detent)
                TabBar(selection: .constant(.panadapter), sideways: proxy.size.width > proxy.size.height)
            }
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
