// NereusSDR for iOS: Roundtable's digital voice names and the switch to the talker's mode, against the desktop's cases
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-31: New, with the cases of tests/tst_roundtable_voice_switch.cpp.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import Foundation
import NereusModels
@testable import NereusSDR
import Testing

@Suite("Roundtable's digital voice modes")
@MainActor
struct RoundtableVoiceSwitchTests {
    private typealias Offer = RoundtableVoiceSwitch

    private nonisolated static let lsb = 0, usb = 1, radeU = 12, radeL = 13, rade2U = 14, rade2L = 15
    private nonisolated static let nora = 16, pace = 17, mondrian = 18

    /// W1TLK in `voice`, heard on 14.225 by slice A in `mode` on the same frequency.
    private static func input(_ voice: String?, _ family: String, mode: Int?, policy: Int = 0) -> Offer.Input {
        Offer.Input(otherTalking: true, talker: "W1TLK", voice: voice, family: family, talkerHz: 14_225_000,
                    hasSlice: true, sliceName: "A", sliceMode: mode, receivePolicy: policy, sliceHz: 14_225_000,
                    offered: Set(0...18))
    }

    @Test("a mode's name in words, FreeDV when missing or unknown, and never a stranger's word")
    func names() {
        let words = ["NORAV2": "NORA V2", "PACEV1": "PACE V1", "MONDRIAN1": "MONDRIAN", "RADEV2": "RADE V2", "RADEV1": "RADE V1"]
        for (wire, text) in words {
            #expect(VoiceModeNames.display(wireName: wire) == text)
            #expect(VoiceModeNames.known(wireName: wire, family: "fdvu") == wire)
        }
        for other in [nil, "", "NORAV3", "norav2", "NORA V2", "FreeDV", "<b>NORAV2</b>"] as [String?] {
            #expect(VoiceModeNames.display(wireName: other) == "FreeDV")
            #expect(VoiceModeNames.known(wireName: other, family: "fdvu") == nil)
        }
        // NORA V2, PACE V1 and MONDRIAN have no lower sideband form.
        for wire in ["NORAV2", "PACEV1", "MONDRIAN1"] {
            #expect(VoiceModeNames.known(wireName: wire, family: "fdvl") == nil)
        }
        for wire in ["RADEV2", "RADEV1"] {
            #expect(VoiceModeNames.known(wireName: wire, family: "fdvl") == wire)
            #expect(VoiceModeNames.known(wireName: wire, family: "usb") == nil)
        }
        #expect(VoiceModeNames.displayOrder == ["NORA V2", "PACE V1", "MONDRIAN", "RADE V2", "RADE V1", "FreeDV"])
        #expect(RoundtableText.modeLabel("fdvu") == "Digital voice" && RoundtableText.modeLabel("fdvl") == "Digital voice")
        #expect(RoundtableText.voice("NORAV3", family: "fdvu") == "FreeDV" && RoundtableText.voice("NORAV2", family: "usb") == nil)
    }

    @Test("the switch shows only when the slice would not hear the talker", arguments: [
        ("NORAV2", "fdvu", usb, 0, nora), ("NORAV2", "fdvu", lsb, 0, nora), ("NORAV2", "fdvu", pace, 0, nora),
        ("NORAV2", "fdvu", radeU, 0, nora), ("NORAV2", "fdvu", radeU, 1, nora), ("NORAV2", "fdvu", nora, 0, 0),
        ("PACEV1", "fdvu", pace, 0, 0), ("PACEV1", "fdvu", mondrian, 0, pace),
        ("MONDRIAN1", "fdvu", mondrian, 0, 0), ("MONDRIAN1", "fdvu", usb, 0, mondrian),
        ("RADEV1", "fdvu", usb, 0, radeU), ("RADEV1", "fdvu", radeU, 0, 0), ("RADEV1", "fdvu", rade2U, 0, radeU),
        ("RADEV1", "fdvu", radeL, 0, radeU), ("RADEV1", "fdvu", nora, 0, radeU),
        // RADE Auto hears either version or sideband; a chosen one hears only its own.
        ("RADEV1", "fdvu", radeU, 1, 0), ("RADEV1", "fdvu", rade2L, 1, 0), ("RADEV1", "fdvu", rade2U, 2, 0),
        ("RADEV1", "fdvu", radeU, 3, radeU), ("RADEV1", "fdvu", rade2L, 4, 0), ("RADEV1", "fdvu", rade2U, 5, 0),
        ("RADEV1", "fdvl", lsb, 0, radeL), ("RADEV2", "fdvu", usb, 0, rade2U), ("RADEV2", "fdvu", rade2U, 4, rade2U),
        ("RADEV2", "fdvl", rade2U, 0, rade2L), ("RADEV2", "fdvl", radeU, 9, 0),
        // Not known, so nothing to switch to.
        ("", "fdvu", usb, 0, 0), ("NORAV3", "fdvu", usb, 0, 0), ("NORAV2", "fdvl", lsb, 0, 0), ("RADEV1", "usb", usb, 0, 0),
    ] as [(String, String, Int, Int, Int)])
    func hears(voice: String, family: String, mode: Int, policy: Int, target: Int) {
        for away in [Int64(0), 3000] {
            var input = Self.input(voice, family, mode: mode, policy: policy)
            input.sliceHz += away
            let offer = Offer.offer(input)
            #expect(offer.shown == (target > 0) && offer.enabled == (target > 0))
            #expect(offer.target == (target > 0 ? target : nil))
            if target > 0 {
                #expect(offer.text == "Switch slice A to \(VoiceModeNames.display(modeId: target) ?? "")")
                #expect(offer.hz == 14_225_000)
            }
        }
    }

    @Test("nobody else talking, no slice, or no frequency: no switch")
    func notShown() {
        for change in [{ $0.otherTalking = false }, { $0.hasSlice = false }, { $0.talkerHz = 0 }, { $0.voice = nil }]
            as [(inout Offer.Input) -> Void] {
            var input = Self.input("NORAV2", "fdvu", mode: Self.usb)
            change(&input)
            #expect(Offer.offer(input) == Offer())
        }
    }

    @Test("what it says: what it does, or why it cannot")
    func words() {
        func tip(_ voice: String, _ family: String, _ change: (inout Offer.Input) -> Void) -> String {
            var input = Self.input(voice, family, mode: Self.usb)
            change(&input)
            let offer = Offer.offer(input)
            #expect(offer.shown)
            return (offer.enabled ? "on: " : "off: ") + offer.tip
        }
        #expect(tip("NORAV2", "fdvu") { _ in }
                == "on: W1TLK is on NORA V2. This keeps your frequency and changes the mode.")
        #expect(tip("NORAV2", "fdvu") { $0.sliceHz = 14_200_000 }
                == "on: W1TLK is on NORA V2. This tunes your slice there and changes the mode.")
        #expect(tip("RADEV1", "fdvl") { _ in }
                == "on: W1TLK is on RADE V1 LSB. This keeps your frequency and changes the mode.")
        #expect(tip("NORAV2", "fdvu") { $0.connected = false; $0.transmitting = true } == "off: No radio connected")
        #expect(tip("NORAV2", "fdvu") { $0.transmitting = true; $0.listenOnly = true } == "off: Not while you transmit")
        #expect(tip("NORAV2", "fdvu") { $0.listenOnly = true; $0.locked = true }
                == "off: You are only listening to slice A")
        #expect(tip("NORAV2", "fdvu") { $0.locked = true; $0.offered = [] } == "off: Slice A is locked")
        #expect(tip("NORAV2", "fdvu") { $0.offered = Set(0...15) } == "off: Update the Core to use NORA V2.")
        #expect(tip("RADEV2", "fdvu") { $0.offered = Set(0...13) } == "off: This Core does not offer RADE V2.")
        #expect(tip("RADEV1", "fdvu") { $0.offered = [Self.radeU] }
                == "on: W1TLK is on RADE V1. This keeps your frequency and changes the mode.")
    }

    // MARK: The card and the lists

    private static func station(_ call: String, _ voice: String?, keyed: Bool = false, family: String = "fdvu",
                                hz: Int64 = 14_225_000) -> RoundtableModel.Station {
        .init(ref: call, sourceRoom: "r1", slice: 0, hz: hz, family: family, callsign: call, nth: 1, keyed: keyed,
              away: false, joining: false, voice: voice)
    }

    private static func rows(_ stations: [RoundtableModel.Station], state: String) -> [RoundtableModel.RoomSummary] {
        RoundtableModel.frequencyRows(of: [
            .init(id: "\(stations[0].family)-\(stations[0].hz)", band: "20m", family: stations[0].family, hz: stations[0].hz,
                  state: state, talkers: [], members: Int64(stations.count), messages: 0, last: 0, folded: false, heard: 0,
                  readings: [], stations: stations),
        ])
    }

    @Test("the directory alone names the one talker's mode, and nobody's in a double or outside digital voice")
    func directoryVoice() throws {
        func card(_ stations: [RoundtableModel.Station], state: String) throws -> RoundtableCardData {
            let rows = Self.rows(stations, state: state)
            return RoundtableTagLayout.cardData(summary: try #require(rows.first), view: nil, now: 0, link: .live,
                                                linkSince: 0, directory: stations, rows: rows)
        }
        let one = try card([Self.station("W1TLK", "NORAV2", keyed: true), Self.station("K1OLD", "FUTURE9")], state: "talking")
        #expect(one.kind == .talking && one.voice == "NORAV2" && one.voiceText == "NORA V2")
        #expect(one.onFrequency.map { one.voiceText(of: $0) } == ["NORA V2", "FreeDV"])
        // The stranger's own word goes no further than the check.
        #expect(one.onFrequency.map(\.voice) == ["NORAV2", nil])
        let double = try card([Self.station("W1TLK", "NORAV2", keyed: true), Self.station("K4ABC", "PACEV1", keyed: true)],
                              state: "doubled")
        #expect(double.kind == .double && double.voice == nil && double.voiceText == nil)
        let ssb = try card([Self.station("W1TLK", "NORAV2", keyed: true, family: "usb")], state: "talking")
        #expect(ssb.kind == .talking && ssb.voice == nil && ssb.voiceText == nil && ssb.voiceText(of: ssb.onFrequency[0]) == nil)
    }

    @Test("a turn names its talker's mode, else the talker's own row does")
    func turnVoice() {
        func view(talker: String?, member: String?, kind: String = "talking", end: Int64? = nil) -> RoundtableModel.Room {
            var station = RoundtableModel.Member(ref: "t", callsign: "W1TLK", nth: 1, offsetHz: 0, joining: false, away: false,
                                                 keyed: end == nil, software: "", softwareVersion: "", you: false)
            station.hz = 14_225_000
            station.sourceRoom = "r1"
            station.voice = member
            let turn = RoundtableModel.Turn(id: 1, kind: kind, talkers: [.init(ref: "t", callsign: "W1TLK", nth: 1,
                                                                               sourceRoom: "r1", voice: talker)],
                                            start: 0, end: end, ending: false, names: [], heard: 0, hz: 14_225_000,
                                            sourceRoom: "r1")
            return .init(id: "fdvu-14225000", band: "20m", family: "fdvu", hz: 14_225_000, members: [station],
                         now: end == nil ? [turn] : [], earlier: end == nil ? [] : [turn], messages: [], frequencyView: true)
        }
        func card(_ room: RoundtableModel.Room) -> RoundtableCardData {
            RoundtableTagLayout.cardData(summary: Self.rows([Self.station("W1TLK", nil, keyed: true)], state: "talking")[0],
                                         view: room, now: 5000, link: .live, linkSince: 0)
        }
        #expect(card(view(talker: "NORAV2", member: "RADEV1")).voice == "NORAV2")
        #expect(card(view(talker: nil, member: "MONDRIAN1")).voiceText == "MONDRIAN")
        #expect(card(view(talker: "FUTURE9", member: "FUTURE9")).voiceText == "FreeDV")
        #expect(card(view(talker: "NORAV2", member: nil, kind: "unknown")).voice == nil)
        let last = card(view(talker: "PACEV1", member: nil, end: 4000))
        #expect(last.kind == .lastTalker && last.voiceText == "PACE V1")
        #expect(RoundtableReadings.talkerTitle(room: view(talker: "NORAV2", member: nil), keyed: false)
                == "Talking: W1TLK \u{00B7} NORA V2")
    }

    @Test("the lists group a digital voice frequency's stations by mode")
    func listsByMode() throws {
        let stations = [Self.station("K1OLD", "FUTURE9"), Self.station("VE3WOW", "MONDRIAN1"),
                        Self.station("W1TLK", "NORAV2", keyed: true), Self.station("KG4VCF", "NORAV2")]
        func row(_ stations: [RoundtableModel.Station], state: String) throws -> RoundtableToolsList.Row {
            try #require(RoundtableToolsList.rows(ordered: Self.rows(stations, state: state), sliceRooms: [:], letters: [:],
                                                  mentionCounts: [:], now: 0).first)
        }
        let talking = try row(stations, state: "talking")
        #expect(talking.voices == [.init(mode: "NORA V2", names: ["W1TLK", "KG4VCF"]), .init(mode: "MONDRIAN", names: ["VE3WOW"]),
                                   .init(mode: "FreeDV", names: ["K1OLD"])])
        #expect(RoundtableToolsList.wideRow(talking, keyedNames: ["W1TLK"]).voice == "NORA V2")
        let ssb = try row([Self.station("W1TLK", "NORAV2", keyed: true, family: "usb")], state: "talking")
        #expect(ssb.voices.isEmpty && ssb.voice == nil && ssb.who == "W1TLK")
    }

    @Test("the card on the band has the mode on its own line, and only in digital voice")
    func cardLine() throws {
        var card = RoundtableCardData(kind: .talking, hz: 14_225_000, keyed: ["VE3WOW"])
        card.family = "usb"
        let plain = try #require(RoundtableTagLayout.cardPlan(card, width: 176, room: 200))
        card.family = "fdvu"
        card.voice = "MONDRIAN1"
        let digital = try #require(RoundtableTagLayout.cardPlan(card, width: 176, room: 200))
        #expect(!plain.hasVoice && digital.hasVoice)
        #expect(digital.height == plain.height + RoundtableCardPlan.voiceLine + RoundtableCardPlan.gap)
        #expect(RoundtableTagLayout.cardHead(.init(kind: .you, hz: 1, family: "fdvu"), narrow: false) == "You")
    }
}
