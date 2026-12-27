// NereusSDR for iOS: the awards, held to the counts worked out by hand that the desktop's tests share, and the map's places
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkTestSupport
@testable import NereusModels
import Testing

@Suite struct LogAwardsTests {
    private struct Expected: Decodable {
        struct Line: Decodable {
            let line: Int
            let call: String
            let deleted: Bool
        }

        struct Totals: Decodable, Equatable {
            let worked, confirmed: Int
        }

        struct Contacts: Decodable, Equatable {
            let contacts, confirmed: Int
        }

        struct Entry: Decodable {
            let contacts, confirmed: Int
            let byBand, byModeGroup: [String: Contacts]
        }

        struct Award: Decodable {
            let worked, confirmed: Int
            let byBand, byModeGroup: [String: Totals]
            let entries: [String: Entry]
        }

        struct Needed: Decodable {
            let award, band, modeGroup: String
            let entries: [String]
        }

        struct Prefix: Decodable {
            let call, prefix: String
        }

        let lines: [Line]
        let awards: [String: Award]
        let needed: [Needed]
        let prefixes: [Prefix]
        let confirmedBy: [String: [String]]
    }

    static let countries = Result { CallsignCountry(text: try LinkFixtureLoader.countryFile()) }
    private static let expected = Result {
        try JSONDecoder().decode(Expected.self, from: LinkFixtureLoader.logbookFile("awards-expected.json"))
    }

    static func contact(_ fields: [String: String], deleted: Bool = false) throws -> LogContact {
        let record = AdifRecord(fields: fields)
        func confirms(_ name: String) -> Bool { ["Y", "V"].contains(record[name]) }
        return LogContact(uid: UUID(), revision: 1, deletedAt: deleted ? Date() : nil, record: record,
                          place: try countries.get().place(for: record),
                          isConfirmed: confirms("LOTW_QSL_RCVD") || confirms("QSL_RCVD"), needsYou: false, isWaiting: false)
    }

    private static func log() throws -> [LogContact] {
        let text = String(decoding: try LinkFixtureLoader.logbookFile("awards.adi"), as: UTF8.self)
        let body = try #require(text.range(of: "<EOH>")).upperBound
        let records = text[body...].components(separatedBy: "<EOR>").map { AdifRecord(bytes: Data($0.utf8)) }.filter(\.isComplete)
        let lines = try expected.get().lines
        try #require(records.count == lines.count && records.count == 62)
        return try zip(records, lines).map { record, line in
            #expect(record["CALL"] == line.call)
            return try contact(record.fields, deleted: line.deleted)
        }
    }

    @Test("Every award counts what was worked out by hand", arguments: LogAward.allCases)
    func sharedCases(_ award: LogAward) throws {
        let result = LogAwards.result(award, in: try Self.log(), countries: try Self.countries.get())
        let expected = try #require(try Self.expected.get().awards[award.rawValue])
        #expect(Set(result.rows.map(\.key)) == Set(expected.entries.keys))
        #expect(result.total == LogAwards.Count(worked: expected.worked, confirmed: expected.confirmed))
        func totals(_ counts: [String: LogAwards.Count]) -> [String: Expected.Totals] {
            counts.mapValues { Expected.Totals(worked: $0.worked, confirmed: $0.confirmed) }
        }
        func contacts(_ counts: [String: LogAwards.Count]) -> [String: Expected.Contacts] {
            counts.mapValues { Expected.Contacts(contacts: $0.worked, confirmed: $0.confirmed) }
        }
        #expect(totals(result.byBand) == expected.byBand)
        #expect(totals(result.byModeGroup) == expected.byModeGroup)
        for row in result.rows {
            let one = try #require(expected.entries[row.key])
            #expect(row.contacts == LogAwards.Count(worked: one.contacts, confirmed: one.confirmed), "\(row.key)")
            #expect(contacts(row.byBand) == one.byBand, "\(row.key)")
            #expect(contacts(row.byModeGroup) == one.byModeGroup, "\(row.key)")
        }
        let by = try #require(try Self.expected.get().confirmedBy[award.rawValue])
        #expect(award.isConfirmedByCardsOnly == (by == ["lotw", "card"]))
        #expect(award.isConfirmedByQrz == by.contains("qrz"))
    }

    @Test("What is still needed, by band and mode too")
    func needed() throws {
        let log = try Self.log(), countries = try Self.countries.get()
        for one in try Self.expected.get().needed {
            let award = try #require(LogAward(rawValue: one.award))
            let result = LogAwards.result(award, in: log, band: one.band, modeGroup: one.modeGroup, countries: countries)
            #expect(LogAwards.needed(result, countries: countries).map(\.key) == one.entries, "\(one.award) \(one.band) \(one.modeGroup)")
        }
        #expect(LogAwards.entries(.dxcc, countries: countries).count == 340)
        let sixty = LogAwards.result(.states, in: log, band: "60m", countries: countries)
        #expect(!sixty.bandCounts && sixty.total.worked == 0 && LogAwards.needed(sixty, countries: countries).isEmpty)
    }

    @Test("The prefix of a callsign")
    func prefixes() throws {
        for one in try Self.expected.get().prefixes {
            #expect(LogAwards.prefix(of: one.call) == one.prefix, "\(one.call)")
        }
    }

    @Test("At sea and in the air there is no country, state or zone, whatever the record says")
    func atSea() throws {
        let countries = try Self.countries.get()
        let said = ["QSO_DATE": "20260101", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW", "STATE": "MA", "CNTY": "MA,Essex",
                    "CQZ": "5", "ITUZ": "8", "COUNTRY": "Bermuda", "LOTW_QSL_RCVD": "Y"]
        func ship(_ call: String, _ more: [String: String] = [:]) throws -> LogContact {
            try Self.contact(said.merging(["CALL": call]) { $1 }.merging(more) { $1 })
        }
        let away = [try ship("VP9QXA/MM"), try ship("W1QRA/AM")]
        for award in [LogAward.dxcc, .states, .cqZones, .continents, .counties] {
            #expect(LogAwards.result(award, in: away, countries: countries).total.worked == 0, "\(award)")
        }
        #expect(LogAwards.result(.wpx, in: away, countries: countries).total.worked == 2)
        #expect(away.allSatisfy { $0.place == LogPlace() && CallsignCountry.state(of: $0.record).isEmpty })
        #expect(LogMapGeometry.places(of: away, countries: countries).nowhere == 2)
        // The country that the operator set stays, and in front MM is Scotland.
        let set = try ship("VP9QXB/MM", [LogContact.countryCorrected: "Y"])
        #expect(LogAwards.result(.dxcc, in: [set], countries: countries).rows.map(\.key) == ["VP9"])
        #expect(try ship("MM/W1QRA", ["COUNTRY": ""]).place.prefix == "GM")
    }

    @Test("What a record can hold and no award has")
    func oddValues() throws {
        let odd = try Self.contact(["CALL": "W1QRA", "QSO_DATE": "20260101", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW",
                                    "GRIDSQUARE": "\"]", "VUCC_GRIDS": "FN\"42\\,[", "SIG": "POTA", "SIG_INFO": "\"US-1\\",
                                    "IOTA": "everywhere", "CNTY": "ZZ,Nowhere", "SOTA_REF": "/"])
        for award in [LogAward.grids, .parks, .iota, .counties, .summits, .states] {
            #expect(LogAwards.result(award, in: [odd], countries: try Self.countries.get()).rows.isEmpty, "\(award)")
        }
    }

    // MARK: The map

    @Test("A contact is in the middle of its square, or at its country; the newest place is on top")
    func places() throws {
        let countries = try Self.countries.get()
        func made(_ call: String, _ day: String, _ grid: String) throws -> LogContact {
            try Self.contact(["CALL": call, "QSO_DATE": day, "TIME_ON": "1200", "BAND": "20m", "MODE": "CW", "GRIDSQUARE": grid])
        }
        let log = [try made("W1QRA", "20260103", "FN31"), try made("K4QSH", "20260101", "FN31"), try made("DL3QRF", "20260102", ""),
                   try made("QQ0QQQ", "20260104", "")]
        let found = LogMapGeometry.places(of: log, countries: countries)
        #expect(found.contacts == 4 && found.atCountry == 1 && found.nowhere == 1)
        #expect(found.all.map { $0.contacts.map(\.call) } == [["DL3QRF"], ["W1QRA", "K4QSH"]])
        #expect(found.all.last?.point == LogMapGeometry.Point(latitude: 41.5, longitude: -73))
        // Germany is east of Greenwich, which the country file counts the other way.
        let germany = try #require(found.all.first)
        #expect(germany.isCountry && (47...55).contains(germany.point.latitude) && (6...15).contains(germany.point.longitude))
        for wrong in ["", "F", "FN3", "SN31", "FNA1", "FN31yy", "=K"] {
            #expect(LogMapGeometry.square(wrong) == nil, "\(wrong)")
        }
    }

    @Test("The way over the date line is in two pieces, and no way has a hole in it")
    func paths() throws {
        func at(_ grid: String) throws -> LogMapGeometry.Point { try #require(LogMapGeometry.square(grid)).middle }
        // Seattle to Tokyo.
        let pieces = LogMapGeometry.path(from: try at("CN87"), to: try at("PM95"))
        #expect(pieces.count == 2)
        #expect(pieces[0].last?.longitude == -180 && pieces[1].first?.longitude == 180)
        #expect(pieces[0].last?.latitude == pieces[1].first?.latitude)
        let home = try at("FN31"), there = try at("JN58")
        let way = LogMapGeometry.path(from: home, to: there)
        #expect(way.count == 1 && way[0].count == 61)
        for point in way[0] {
            let around = LogMapGeometry.distance(from: home, to: point) + LogMapGeometry.distance(from: point, to: there)
            #expect(abs(around - LogMapGeometry.distance(from: home, to: there)) < 0.01)
        }
        for end in [home, LogMapGeometry.Point(latitude: -home.latitude, longitude: home.longitude + 180)] {
            #expect(LogMapGeometry.path(from: home, to: end).joined().allSatisfy { ($0.latitude + $0.longitude).isFinite })
        }
    }
}
