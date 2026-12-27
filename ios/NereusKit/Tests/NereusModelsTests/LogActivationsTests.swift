// NereusSDR for iOS: parks and summits: what counts, and the files for POTA and SOTA, the same bytes as the desktop's
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkTestSupport
@testable import NereusModels
import Testing

@Suite struct LogActivationsTests {
    private static func at(_ text: String) throws -> Date { try #require(LogTime.date(text)) }

    /// A contact as another program or this one writes it. `time` is as in `2026-12-20T13:07:00Z`.
    private static func contact(_ call: String, _ time: String, _ band: String, _ mode: String,
                                _ more: [String: String] = [:]) throws -> LogContact {
        try LogAwardsTests.contact([
            "CALL": call, "QSO_DATE": time.prefix(10).replacingOccurrences(of: "-", with: ""),
            "TIME_ON": time.dropFirst(11).prefix(8).replacingOccurrences(of: ":", with: ""), "BAND": band, "MODE": mode,
        ].merging(more) { $1 })
    }

    private static func activation(_ program: LogActivation.Program, _ reference: String) throws -> LogActivation {
        LogActivation(program: program, reference: reference, start: try at("2026-12-20T13:05:00Z"))
    }

    @Test("References as they are typed")
    func references() {
        #expect(LogActivations.reference(.pota, typed: " us-0001 , us-0002;us-0001 ") == "US-0001,US-0002")
        for wrong in ["", "US-1", "US-0001 and more", "W4C/TT-903"] {
            #expect(LogActivations.reference(.pota, typed: wrong).isEmpty, "\(wrong)")
        }
        #expect(LogActivations.reference(.sota, typed: "w4c/tt-903") == "W4C/TT-903")
        #expect(LogActivations.reference(.sota, typed: "W4C/TT-903 W4C/TT-904").isEmpty)
        #expect(LogActivations.places(in: "US-0001@US-MI, US-0002,US-0001") == ["US-0001", "US-0002"])
    }

    @Test("A park: ten contacts in one UTC day, without duplicates")
    func park() throws {
        let here = ["MY_POTA_REF": "US-9004"]
        var log = [
            try Self.contact("K4QSH", "2026-12-19T23:59:59Z", "20m", "SSB", here), // The day before.
            try Self.contact("K4QSH", "2026-12-20T13:06:00Z", "20m", "SSB", here),
            try Self.contact("K4QSH", "2026-12-20T13:16:00Z", "20m", "SSB", ["MY_POTA_REF": "US-9004", "SUBMODE": "USB"]), // Again.
            try Self.contact("K4QSH", "2026-12-20T13:26:00Z", "40m", "SSB", here),
            try Self.contact("K4QSH", "2026-12-20T13:36:00Z", "20m", "CW", here),
            try Self.contact("K4QSH", "2026-12-20T13:46:00Z", "20m", "SSB",
                             ["MY_SIG": "POTA", "MY_SIG_INFO": "US-9004", "POTA_REF": "US-9010"]), // From another park.
            try Self.contact("N5QTO", "2026-12-20T13:56:00Z", "20m", "SSB"), // Not from here.
        ]
        var activation = try Self.activation(.pota, "US-9004")
        func progress(_ now: String) throws -> LogActivations.Progress {
            LogActivations(contacts: log, now: try Self.at(now)).progress(activation)
        }
        let first = try Self.at("2026-12-20T14:00:00Z")
        #expect(try progress("2026-12-20T14:00:00Z").on(first) == .init(date: "2026-12-20", counted: 4, duplicates: 1))
        log += try (1...5).map { try Self.contact("W\($0)QRA", "2026-12-20T15:00:00Z", "20m", "CW", here) }
        log.append(try Self.contact("W9QSJ", "2026-12-20T23:59:59Z", "20m", "CW", here))
        #expect(try progress("2026-12-20T23:59:59Z").on(first).counted == 10)
        // After 00:00 UTC it goes on with a count of its own.
        log.append(try Self.contact("W9QSJ", "2026-12-21T00:00:00Z", "20m", "CW", here))
        let both = try progress("2026-12-21T00:05:00Z")
        #expect(both.days.map(\.counted) == [10, 1] && both.bothPlaces == 1 && both.contacts == 12 && both.needed == 10)
        activation.end = try Self.at("2026-12-20T23:59:59Z")
        #expect(try progress("2026-12-21T00:05:00Z").contacts == 11)
        // Of two parks the one with fewer decides.
        let two = LogActivation(program: .pota, reference: "US-9004,US-9005", start: activation.start)
        log.append(try Self.contact("W6QUV", "2026-12-20T16:00:00Z", "20m", "CW", ["MY_POTA_REF": "US-9005, US-9004"]))
        #expect(LogActivations(contacts: log, now: first).progress(two).on(first).counted == 1)
    }

    @Test("A summit: four different stations")
    func summit() throws {
        let here = ["MY_SOTA_REF": "W4C/TT-903"]
        var log = [
            try Self.contact("K4QSH", "2026-12-20T13:06:00Z", "20m", "SSB", here),
            try Self.contact("K4QSH/P", "2026-12-20T13:26:00Z", "40m", "CW", here), // The same station.
            try Self.contact("N5QTO", "2026-12-20T13:36:00Z", "20m", "CW", here),
            try Self.contact("W6QUV", "2026-12-20T13:46:00Z", "20m", "CW", ["MY_SOTA_REF": "W4C/TT-903", "SOTA_REF": "W6/QR-001"]),
            try Self.contact("W9QSJ", "2026-12-20T13:50:00Z", "", "CW", here), // No band.
        ]
        let activation = try Self.activation(.sota, "W4C/TT-903"), now = try Self.at("2026-12-20T14:00:00Z")
        let before = LogActivations(contacts: log, now: now).progress(activation)
        #expect(before.on(now).counted == 3 && before.incomplete == 1 && before.bothPlaces == 1 && before.needed == 4)
        log.append(try Self.contact("W9QSJ", "2026-12-20T13:56:00Z", "20m", "CW", here))
        #expect(LogActivations(contacts: log, now: now).progress(activation).on(now).counted == 4)
    }

    /// The contacts of the desktop's `tst_activation_files`, which made `pota.adi`.
    @Test("The POTA file is the desktop's, byte for byte, one for each park")
    func potaFile() throws {
        let parks = ["MY_POTA_REF": "US-9004,US-9005"]
        let log = [
            try Self.contact("K4QSH", "2026-12-20T13:07:00Z", "20m", "SSB", parks.merging(["SUBMODE": "USB", "STATION_CALLSIGN": "W1QRA"]) { $1 }),
            try Self.contact("K4QSH/P", "2026-12-20T13:10:00Z", "", "cw", [
                "FREQ": "7.03", "MY_SIG": "POTA", "MY_SIG_INFO": "US-9004,US-9005", "SIG": "POTA", "SIG_INFO": "US-9010"]),
            try Self.contact("N5QTO", "2026-12-20T13:20:00Z", "15m", "MFSK", parks.merging([
                "SUBMODE": "FT4", "POTA_REF": "NZ-9001,NZ-9002@NZ-WGN", "OPERATOR": "K1QRB"]) { $1 }),
            try Self.contact("W9QSJ", "2026-12-20T13:21:00Z", "", "SSB", parks), // No band.
            try Self.contact("K7QRC", "2026-12-20T13:30:00Z", "20m", "SSB", ["MY_POTA_REF": "US-9999"]),
            try Self.contact("W6QUV", "2026-12-21T00:01:00Z", "20m", "FT8", parks),
        ]
        let book = LogActivations(contacts: log, call: "w1qra", now: try Self.at("2026-12-21T00:05:00Z"))
        let made = book.files(try Self.activation(.pota, "US-9004,US-9005"))
        let expected = try LinkFixtureLoader.logbookFile("pota.adi")
        #expect(made.problem == nil && made.leftOut == 1)
        #expect(made.files.map(\.name) == ["W1QRA@US-9004-20261220.adi", "W1QRA@US-9005-20261220.adi"])
        #expect(made.files.map(\.contacts) == [4, 4])
        #expect(made.files.first?.bytes == expected)
        #expect(made.files.last.map { String(decoding: $0.bytes, as: UTF8.self) }
            == String(decoding: expected, as: UTF8.self).replacingOccurrences(of: "US-9004", with: "US-9005"))
        // What is shared has the file's own name and bytes.
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        defer { try? FileManager.default.removeItem(at: folder) }
        let url = try LogActivations.file(try #require(made.files.first), in: folder)
        #expect(url.lastPathComponent == "W1QRA@US-9004-20261220.adi")
        #expect(try Data(contentsOf: url) == expected)
    }

    @Test("A POTA file for each callsign, and none without one")
    func potaCallsigns() throws {
        let activation = try Self.activation(.pota, "US-9004"), now = try Self.at("2026-12-20T14:00:00Z")
        let log = [
            try Self.contact("K4QSH", "2026-12-20T13:07:00Z", "20m", "CW", ["MY_POTA_REF": "US-9004", "STATION_CALLSIGN": "W1QRA/4"]),
            try Self.contact("K4QSH", "2026-12-20T13:09:00Z", "20m", "CW", ["MY_POTA_REF": "US-9004", "STATION_CALLSIGN": "W4QCL"]),
        ]
        #expect(LogActivations(contacts: log, now: now).files(activation).files.map(\.name)
            == ["W1QRA-4@US-9004-20261220.adi", "W4QCL@US-9004-20261220.adi"])
        let nobody = [try Self.contact("K4QSH", "2026-12-20T13:07:00Z", "20m", "CW", ["MY_POTA_REF": "US-9004"])]
        #expect(LogActivations(contacts: nobody, now: now).files(activation) == .init(problem: LogActivations.noCallText))
        #expect(LogActivations(contacts: [], now: now).files(activation).problem == LogActivations.nothingText)
    }

    @Test("The SOTA file is the desktop's, byte for byte")
    func sotaFile() throws {
        let summit = ["MY_SOTA_REF": "W4C/TT-903"]
        func made(_ call: String, _ time: String, _ band: String, _ mode: String, _ more: [String: String] = [:]) throws -> LogContact {
            try Self.contact(call, time, band, mode, summit.merging(more) { $1 })
        }
        let log = [
            try made("K4QSH", "2026-12-20T13:07:00Z", "20m", "SSB", ["SUBMODE": "USB"]),
            try made("DL3QRF/P", "2026-12-20T13:10:00Z", "2m", "FM", ["SOTA_REF": "DM/QR-001", "COMMENT": "Said \"hello\", then rain"]),
            try made("N5QTO", "2026-12-20T13:12:59Z", "160m", "CW", ["COMMENT": "Two\nlines"]),
            try made("W9QSJ", "2026-12-20T13:21:00Z", "0.0001mm", "SSB"), // Not a band of theirs.
        ]
        let files = LogActivations(contacts: log, call: "W1QRA/P", now: try Self.at("2026-12-20T14:00:00Z"))
            .files(try Self.activation(.sota, "W4C/TT-903"))
        #expect(files.files.map(\.name) == ["W1QRA-P-SOTA-W4C-TT-903-20261220.csv"])
        #expect(files.files.first?.bytes == (try LinkFixtureLoader.logbookFile("sota.csv")))
        #expect(files.files.first?.contacts == 3 && files.leftOut == 1 && files.problem == nil)
    }
}
