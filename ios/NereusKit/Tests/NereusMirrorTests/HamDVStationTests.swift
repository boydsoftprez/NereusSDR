// NereusSDR for iOS: tests for the Core's HamDV map connection as spotSources carries it
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-31: New (R-DV-14). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import Testing
@testable import NereusMirror

@Suite struct HamDVStationTests {
    @Test func readsTheFiveProperties() throws {
        let station = try #require(HamDVStation(values: [
            "hamdvState": .text("connected"), "hamdvText": .text("Connected"), "hamdvAutoStart": .bool(true),
            "hamdvMessage": .text("QRV"),
            "hamdvSentLog": .text(#"[{"utc":"2026-12-31T22:39:32Z","text":"PACE V1, receiving"},{"utc":"soon","text":"Message: QRV"}]"#),
        ]))
        #expect(station == HamDVStation(state: .connected, text: "Connected", autoStart: true, message: "QRV", sent: [
            .init(time: Date(timeIntervalSince1970: 1798756772), text: "PACE V1, receiving"),
            .init(time: nil, text: "Message: QRV"),
        ]))
        #expect(HamDVStation(values: ["freedvReporterState": .text("off")]) == nil)
        #expect(HamDVStation(values: ["hamdvState": .text("future")])?.state == .off)
    }

    @Test func receiveOnlyIsReadFromACoreThatHasIt() {
        #expect(HamDVStation(values: ["hamdvState": .text("off")])?.receiveOnly == nil)
        for on in [true, false] {
            #expect(HamDVStation(values: ["hamdvState": .text("off"), "hamdvReceiveOnly": .bool(on)])?.receiveOnly == on)
        }
    }

    @Test func aListThatIsNotTheCoresShowsNothing() {
        for json in ["", "{}", "not json", #"[1, 2]"#, "[" + String(repeating: " ", count: 70_000) + "]"] {
            #expect(HamDVStation.sentLog(json).isEmpty)
        }
        let many = "[" + (0..<50).map { #"{"utc":"","text":"line \#($0)"}"# }.joined(separator: ",") + "]"
        #expect(HamDVStation.sentLog(many).map(\.text) == (0..<20).map { "line \($0)" })
    }

    @Test func wordsFromTheServerAreOnePlainShortLine() {
        #expect(HamDVStation.plainLine(" a\nb\u{0}c\u{202E}d ", limit: 240) == "a b c d")
        #expect(HamDVStation.plainLine("**bold** <b>x</b>", limit: 240) == "**bold** <b>x</b>")
        #expect(HamDVStation.plainLine(String(repeating: "x", count: 5_000), limit: 240).count == 240)
        // A character that would pass the limit is left whole or left out.
        #expect(HamDVStation.cutMessage(String(repeating: "x", count: 99) + "\u{1F600}").utf16.count == 99)
        #expect(HamDVStation.cutMessage(String(repeating: "x", count: 120)).count == 100)
    }
}
