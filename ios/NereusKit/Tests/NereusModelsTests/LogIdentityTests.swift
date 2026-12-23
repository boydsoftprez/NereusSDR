// NereusSDR for iOS: a contact's identity and record, held to the cases the Core's tests share
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkTestSupport
import NereusModels
import Testing

@Suite struct LogIdentityTests {
    private struct Shared: Decodable {
        struct Case: Decodable {
            let why, adif, uid: String
        }

        let namespace: String
        let cases: [Case]
    }

    @Test("Every shared record has the identity it has on the Core")
    func sharedCases() throws {
        let shared = try JSONDecoder().decode(Shared.self, from: LinkFixtureLoader.logbookFile("identity-cases.json"))
        #expect(UUID(uuidString: shared.namespace) == LogIdentity.namespace)
        #expect(!shared.cases.isEmpty)
        for one in shared.cases {
            #expect(LogIdentity.of(Data(one.adif.utf8)).wireText == one.uid, "\(one.why)")
            #expect(AdifRecord(bytes: Data(one.adif.utf8)).isComplete, "\(one.why)")
        }
    }

    @Test("Changing one detail leaves every other byte alone")
    func changesOneDetail() {
        let record = AdifRecord(bytes: Data("<call:5>K1ABC<QSO_DATE:8>20260102 <TIME_ON:4>0304 <APP_X_SHELF:11>row 3 <top> <Name:3:S>Ann <eor>\r\n".utf8))
        #expect(record["CALL"] == "K1ABC")
        #expect(record["APP_X_SHELF"] == "row 3 <top>")
        #expect(record.madeAt == LogTime.date("2026-01-02T03:04:00Z"))
        let named = record.setting(["NAME": "さくら", "QTH": "Springfield"])
        #expect(String(decoding: named.bytes, as: UTF8.self)
            == "<call:5>K1ABC<QSO_DATE:8>20260102 <TIME_ON:4>0304 <APP_X_SHELF:11>row 3 <top> <Name:9:S>さくら <QTH:11>Springfield <eor>\r\n")
        #expect(named.setting(["NAME": "", "QTH": ""]).fields["NAME"] == nil)
        #expect(record.setting(["NAME": "Ann"]) == record)
        // Latin-1 from a program that does not write UTF-8.
        #expect(AdifRecord(bytes: Data("<NAME:4>Ren".utf8) + Data([0xe9])) ["NAME"] == "René")
        #expect(AdifRecord(fields: ["MODE": "CW", "TIME_ON": "0304", "CALL": "K1ABC", "BAND": ""]).bytes
            == Data("<CALL:5>K1ABC <TIME_ON:4>0304 <MODE:2>CW <EOR>".utf8))
    }

    @Test("Times are read and written in UTC, and only when they are real")
    func times() {
        for text in ["1970-01-01T00:00:00Z", "2024-02-29T23:59:59Z", "2026-12-31T00:00:01Z", "1969-12-31T23:59:59Z", "2000-03-01T12:00:00Z"] {
            #expect(LogTime.date(text).map(LogTime.text) == text)
        }
        #expect(LogTime.date("2026-01-02T03:04:05Z")?.timeIntervalSince1970 == 1_767_323_045)
        #expect(LogTime.adif(date: "20260230", time: "0000") == nil)
        #expect(LogTime.adif(date: "20260101", time: "2400") == nil)
        #expect(LogTime.date("") == nil)
    }

    @Test("Modes, bands and grid squares are spelled as the log spells them")
    func spelling() {
        #expect(LogText.modeGroup(" cw ") == "CW")
        #expect(LogText.modeGroup("AM") == "PHONE")
        #expect(LogText.modeGroup("", "FT4") == "DATA")
        #expect(LogText.modeGroup("") == "")
        #expect(LogText.band(hertz: 14_350_000) == "20m")
        #expect(LogText.band(hertz: 14_350_001) == "")
        #expect(LogText.grid("em85AA") == "EM85aa")
    }
}
