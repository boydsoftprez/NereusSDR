// NereusSDR for iOS: the country of a callsign, held to the cases the Core's tests share
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkTestSupport
import NereusModels
import Testing

@Suite struct CallsignCountryTests {
    private struct Shared: Decodable {
        struct Case: Decodable {
            let call, country, prefix, continent: String
            let cq, itu: Int
            let adifCountry: String?
            let corrected: Bool?
        }

        let cases: [Case]
    }

    private static let countries = Result { CallsignCountry(text: try LinkFixtureLoader.countryFile()) }

    @Test("Every shared callsign is in the country it is in on the Core")
    func sharedCases() throws {
        let countries = try Self.countries.get()
        let shared = try JSONDecoder().decode(Shared.self, from: LinkFixtureLoader.logbookFile("country-cases.json"))
        #expect(!shared.cases.isEmpty)
        for one in shared.cases {
            var fields = ["CALL": one.call, "COUNTRY": one.adifCountry ?? ""]
            if one.corrected == true {
                fields[LogContact.countryCorrected] = "Y"
            }
            let place = countries.place(for: AdifRecord(fields: fields))
            let expected = LogPlace(country: one.country, prefix: one.prefix, continent: one.continent,
                                    cqZone: one.cq, ituZone: one.itu)
            #expect(place == expected, "\(one.call)")
        }
    }

    @Test("Zones in the record are believed first, and only when there are such zones")
    func recordedZones() throws {
        let countries = try Self.countries.get()
        let place = countries.place(for: AdifRecord(fields: ["CALL": "W1AW", "CQZ": "3", "ITUZ": "91"]))
        #expect(place.cqZone == 3)
        #expect(place.ituZone == 8)
    }

    @Test("Without the file no country is known and nothing fails")
    func noFile() {
        let none = CallsignCountry(text: "")
        #expect(none.isEmpty)
        #expect(none.place(of: "W1AW") == nil)
        #expect(none.place(of: "/") == nil)
        #expect(none.place(for: AdifRecord(fields: ["CALL": "W1AW", "COUNTRY": "Atlantis"])).country == "Atlantis")
    }
}
