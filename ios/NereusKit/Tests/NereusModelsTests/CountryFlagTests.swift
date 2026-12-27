// NereusSDR for iOS: the flag table, held to every country of the country file
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkTestSupport
@testable import NereusModels
import Testing

@Suite struct CountryFlagTests {
    private func table() throws -> (CountryFlags, CallsignCountry) {
        (CountryFlags(text: try LinkFixtureLoader.flagFile()), CallsignCountry(text: try LinkFixtureLoader.countryFile()))
    }

    /// Every country with no flag, which is a choice and not an oversight.
    private static let without: Set<String> = [
        "1A", "1S", "3Y/P", "4U1I", "BS7", "BV9P", "FT/G", "FT/J", "FT/T", "KG4", "KP1", "OJ0", "PJ5", "VP8/H", "VP8/O",
    ]

    @Test("Every country of the country file has its one line, and those without a flag are the ones chosen")
    func everyCountry() throws {
        let (flags, countries) = try table()
        #expect(countries.list.count == 340)
        #expect(flags.rows.map(\.prefix).sorted() == countries.list.map(\.prefix).sorted())
        #expect(Set(flags.rows.map(\.number)).count == flags.rows.count)
        #expect(Set(countries.list.map(\.prefix).filter { flags.flag(prefix: $0).isEmpty }) == Self.without)
    }

    @Test("Every code is a country's of ISO 3166, or one of the few more the system has a flag for")
    func codes() throws {
        let (flags, _) = try table()
        let known = Set(Locale.Region.isoRegions.map(\.identifier)).union(["AC", "TA", "UN", "XK", "GB-ENG", "GB-SCT", "GB-WLS"])
        for row in flags.rows where !row.code.isEmpty {
            #expect(known.contains(row.code), "\(row.prefix) \(row.code)")
            #expect(flags.flag(prefix: row.prefix).count == 1, "\(row.prefix): one character")
            #expect(flags.flag(number: row.number) == flags.flag(prefix: row.prefix))
        }
    }

    @Test("The flags are the ones a callsign's country has",
          arguments: [("W1QRA", 291, "\u{1F1FA}\u{1F1F8}"), ("F5QRA", 227, "\u{1F1EB}\u{1F1F7}"), ("T8XX", 22, "\u{1F1F5}\u{1F1FC}"),
                      ("KH6QRA", 110, "\u{1F1FA}\u{1F1F8}"), ("IT9QRA", 248, "\u{1F1EE}\u{1F1F9}"), ("OH0QRA", 5, "\u{1F1E6}\u{1F1FD}"),
                      ("GM3QRA", 279, "\u{1F3F4}\u{E0067}\u{E0062}\u{E0073}\u{E0063}\u{E0074}\u{E007F}"), ("OJ0QRA", 167, ""),
                      ("PJ5QRA", 519, ""), ("PJ4QRA", 520, "\u{1F1E7}\u{1F1F6}")])
    func ofCalls(call: String, number: Int, flag: String) throws {
        let (flags, countries) = try table()
        let place = try #require(countries.place(of: call))
        #expect(flags.flag(prefix: place.prefix) == flag)
        #expect(flags.flag(number: number) == flag)
    }

    @Test("A deleted country, no country and no table have no flag")
    func none() throws {
        let (flags, _) = try table()
        #expect(flags.flag(number: 28).isEmpty && flags.flag(number: 0).isEmpty && flags.flag(prefix: "").isEmpty)
        #expect(CountryFlags(text: "").flag(prefix: "F").isEmpty)
        #expect(CountryFlags.flag(code: "f1").isEmpty && CountryFlags.flag(code: "-").isEmpty)
    }
}
