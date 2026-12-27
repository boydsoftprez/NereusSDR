// NereusSDR for iOS: what the log counts for ten awards, by the rules the desktop's logbook counts by
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// An award, by the name `tests/data/logbook/awards-expected.json` gives it.
public enum LogAward: String, CaseIterable, Identifiable, Sendable {
    case dxcc, states, cqZones, continents, grids, wpx, iota, counties, parks, summits

    public var id: String { rawValue }

    public var title: String {
        switch self {
        case .dxcc: "Countries (DXCC)"
        case .states: "Worked All States"
        case .cqZones: "CQ zones"
        case .continents: "Continents"
        case .grids: "Grid squares"
        case .wpx: "Prefixes (WPX)"
        case .iota: "Islands (IOTA)"
        case .counties: "US counties"
        case .parks: "Parks hunted"
        case .summits: "Summits worked"
        }
    }

    /// How many confirmed the award asks for; nil where it has no such number.
    public var goal: Int? {
        switch self {
        case .dxcc, .iota: 100
        case .states: 50
        case .cqZones: 40
        case .continents: 6
        case .wpx: 400
        case .counties: 500
        case .grids, .parks, .summits: nil
        }
    }

    /// Only LoTW and paper cards confirm for DXCC, States and CQ zones. For
    /// the others eQSL does too, and QRZ for all of those but the continents.
    public var isConfirmedByCardsOnly: Bool { self == .dxcc || self == .states || self == .cqZones }
    public var isConfirmedByQrz: Bool { !isConfirmedByCardsOnly && self != .continents }

    /// Contacts on 60m count for neither DXCC nor Worked All States.
    public func counts(onBand band: String) -> Bool { band != "60m" || (self != .dxcc && self != .states) }
}

/// The awards of a log, worked out on this device. The desktop does the same
/// in its database, and both are held to `awards-expected.json`.
public enum LogAwards {
    /// Something that counts for an award: a country, a square, a park.
    public struct Entry: Equatable, Identifiable, Sendable {
        public let key: String
        public let name: String

        public var id: String { key }
    }

    public struct Count: Equatable, Sendable {
        public var worked = 0
        public var confirmed = 0

        public init(worked: Int = 0, confirmed: Int = 0) {
            self.worked = worked
            self.confirmed = confirmed
        }
    }

    /// One entry with the contacts that count for it.
    public struct Row: Equatable, Identifiable, Sendable {
        public let key: String
        public let name: String
        public internal(set) var contacts = Count()
        public internal(set) var byBand: [String: Count] = [:]
        public internal(set) var byModeGroup: [String: Count] = [:]

        public var id: String { key }
        public var isConfirmed: Bool { contacts.confirmed > 0 }
    }

    public struct Result: Equatable, Sendable {
        public let award: LogAward
        /// False on a band the award does not take; nothing is needed there.
        public let bandCounts: Bool
        public internal(set) var rows: [Row] = []
        /// Entries, not contacts.
        public internal(set) var total = Count()
        public internal(set) var byBand: [String: Count] = [:]
        public internal(set) var byModeGroup: [String: Count] = [:]
    }

    /// What the contacts count for. A band leaves only its contacts in the
    /// rows and the total, and `byBand` stays whole; a mode group likewise.
    public static func result(_ award: LogAward, in contacts: [LogContact], band: String = "", modeGroup: String = "",
                              countries: CallsignCountry = .bundled) -> Result {
        var tally = Tally(award, band: band, modeGroup: modeGroup, countries: countries)
        contacts.forEach { tally.add($0) }
        return tally.result
    }

    /// Counts one contact after another, so that no more than one has to be at hand.
    public struct Tally: Sendable {
        private let award: LogAward
        private let band: String
        private let modeGroup: String
        private let names: [String: String]
        private var rows: [String: Row] = [:]

        public init(_ award: LogAward, band: String = "", modeGroup: String = "", countries: CallsignCountry = .bundled) {
            self.award = award
            self.band = band
            self.modeGroup = modeGroup
            names = Dictionary(uniqueKeysWithValues: entries(award, countries: countries).map { ($0.key, $0.name) })
        }

        public mutating func add(_ contact: LogContact) {
            let on = contact.band
            guard contact.deletedAt == nil, award.counts(onBand: on) else {
                return
            }
            let keys = keys(award, of: contact)
            guard !keys.isEmpty else {
                return
            }
            let group = LogText.modeGroup(contact.record["MODE"], contact.record["SUBMODE"])
            let one = Count(worked: 1, confirmed: isConfirmed(contact, for: award) ? 1 : 0)
            let onBand = band.isEmpty || on == band, inMode = modeGroup.isEmpty || group == modeGroup
            for key in keys {
                var row = rows.removeValue(forKey: key) ?? Row(key: key, name: names[key] ?? name(award, key))
                if inMode, !on.isEmpty {
                    row.byBand[on, default: Count()] += one
                }
                if onBand, !group.isEmpty {
                    row.byModeGroup[group, default: Count()] += one
                }
                if onBand, inMode {
                    row.contacts += one
                }
                rows[key] = row
            }
        }

        public var result: Result {
            var out = Result(award: award, bandCounts: award.counts(onBand: band))
            for row in rows.values {
                for (name, count) in row.byBand {
                    out.byBand[name, default: Count()] += Count(worked: 1, confirmed: min(1, count.confirmed))
                }
                for (name, count) in row.byModeGroup {
                    out.byModeGroup[name, default: Count()] += Count(worked: 1, confirmed: min(1, count.confirmed))
                }
                if row.contacts.worked > 0 {
                    out.rows.append(row)
                    out.total += Count(worked: 1, confirmed: row.isConfirmed ? 1 : 0)
                }
            }
            out.rows.sort { award == .cqZones ? (Int($0.key) ?? 0) < (Int($1.key) ?? 0) : $0.key < $1.key }
            return out
        }
    }

    /// The entries not confirmed yet: of an award with a fixed list all of
    /// them, else those that were worked.
    public static func needed(_ result: Result, countries: CallsignCountry = .bundled) -> [Entry] {
        guard result.bandCounts else {
            return []
        }
        let confirmed = Set(result.rows.filter(\.isConfirmed).map(\.key))
        let all = entries(result.award, countries: countries)
        return all.isEmpty ? result.rows.filter { !$0.isConfirmed }.map { Entry(key: $0.key, name: $0.name) }
            : all.filter { !confirmed.contains($0.key) }
    }

    /// Everything an award asks for, or nothing where that is no fixed list.
    public static func entries(_ award: LogAward, countries: CallsignCountry = .bundled) -> [Entry] {
        switch award {
        case .dxcc: countries.list.map { Entry(key: $0.prefix, name: $0.name) }.sorted { $0.key < $1.key }
        case .states: states.map { Entry(key: $0.key, name: $0.value) }.sorted { $0.name < $1.name }
        case .cqZones: (1...40).map { Entry(key: String($0), name: "Zone \($0)") }
        case .continents: continents
        default: []
        }
    }

    private static let continents = [
        Entry(key: "NA", name: "North America"), Entry(key: "SA", name: "South America"), Entry(key: "EU", name: "Europe"),
        Entry(key: "AF", name: "Africa"), Entry(key: "AS", name: "Asia"), Entry(key: "OC", name: "Oceania"),
    ]

    private static let states = [
        "AL": "Alabama", "AK": "Alaska", "AZ": "Arizona", "AR": "Arkansas", "CA": "California", "CO": "Colorado",
        "CT": "Connecticut", "DE": "Delaware", "FL": "Florida", "GA": "Georgia", "HI": "Hawaii", "ID": "Idaho",
        "IL": "Illinois", "IN": "Indiana", "IA": "Iowa", "KS": "Kansas", "KY": "Kentucky", "LA": "Louisiana", "ME": "Maine",
        "MD": "Maryland", "MA": "Massachusetts", "MI": "Michigan", "MN": "Minnesota", "MS": "Mississippi", "MO": "Missouri",
        "MT": "Montana", "NE": "Nebraska", "NV": "Nevada", "NH": "New Hampshire", "NJ": "New Jersey", "NM": "New Mexico",
        "NY": "New York", "NC": "North Carolina", "ND": "North Dakota", "OH": "Ohio", "OK": "Oklahoma", "OR": "Oregon",
        "PA": "Pennsylvania", "RI": "Rhode Island", "SC": "South Carolina", "SD": "South Dakota", "TN": "Tennessee",
        "TX": "Texas", "UT": "Utah", "VT": "Vermont", "VA": "Virginia", "WA": "Washington", "WV": "West Virginia",
        "WI": "Wisconsin", "WY": "Wyoming",
    ]

    /// `ESSEX, MA` for a county kept as `MA,ESSEX`; anything else as it is.
    private static func name(_ award: LogAward, _ key: String) -> String {
        guard award == .counties, let comma = key.firstIndex(of: ",") else {
            return key
        }
        return key[key.index(after: comma)...] + ", " + key[..<comma]
    }

    // MARK: What a contact counts for

    public static func isConfirmed(_ contact: LogContact, for award: LogAward) -> Bool {
        if contact.isConfirmed || award.isConfirmedByCardsOnly {
            return contact.isConfirmed
        }
        return ["Y", "V"].contains(coded(contact, "EQSL_QSL_RCVD"))
            || (award.isConfirmedByQrz && coded(contact, "APP_QRZLOG_STATUS") == "C")
    }

    private static func coded(_ contact: LogContact, _ name: String) -> String {
        contact.record[name].trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
    }

    /// The entries one contact counts for, each once.
    public static func keys(_ award: LogAward, of contact: LogContact) -> [String] {
        let inTheStates = ["K", "KL", "KH6"].contains(contact.place.prefix)
        func only(_ key: String, when holds: Bool) -> [String] { holds ? [key] : [] }
        switch award {
        case .dxcc:
            return only(contact.place.prefix, when: !contact.place.prefix.isEmpty)
        case .states:
            let state = CallsignCountry.state(of: contact.record), counted = state == "DC" ? "MD" : state
            return only(counted, when: inTheStates && states[counted] != nil)
        case .cqZones:
            return only(String(contact.place.cqZone), when: contact.place.cqZone > 0)
        case .continents:
            return only(contact.place.continent, when: continents.contains { $0.key == contact.place.continent })
        case .grids:
            // A contact on a line or a corner counts for each square it touches.
            let grid = LogText.grid(contact.record["GRIDSQUARE"])
            return once(([grid] + list(contact.record["VUCC_GRIDS"].uppercased())).filter(isSquare).map { String($0.prefix(4)) })
        case .wpx:
            let prefix = prefix(of: contact.call)
            return only(prefix, when: !prefix.isEmpty)
        case .iota:
            let island = Array(coded(contact, "IOTA").utf8)
            let fits = island.count == 6 && isLetter(island[0]) && isLetter(island[1]) && island[2] == UInt8(ascii: "-")
                && island[3...].allSatisfy(isDigit)
            return only(coded(contact, "IOTA"), when: fits)
        case .counties:
            let county = coded(contact, "CNTY").replacingOccurrences(of: ", ", with: ",")
            let parts = county.split(separator: ",", maxSplits: 1, omittingEmptySubsequences: false)
            return only(county, when: inTheStates && parts.count == 2 && !parts[1].isEmpty && states[String(parts[0])] != nil)
        case .parks:
            // "US-0001@US-WY" says in which state a park that lies in several was.
            let parks = list(LogActivations.theirReference(contact.record, .pota)).map { $0.prefix { $0 != "@" } }
            return once(parks.filter { park in
                park.indices.dropFirst().contains { at in
                    let next = park.index(after: at)
                    return park[at] == "-" && next < park.endIndex && ("0"..."9").contains(park[next])
                }
            }.map(String.init))
        case .summits:
            let summit = LogActivations.theirReference(contact.record, .sota)
            let stroke = summit.dropFirst().firstIndex(of: "/")
            return only(summit, when: stroke.map { summit.index(after: $0) < summit.endIndex } ?? false)
        }
    }

    private static func once(_ keys: [String]) -> [String] {
        keys.reduce(into: []) { out, key in
            if !out.contains(key) {
                out.append(key)
            }
        }
    }

    /// "A,B" as its parts; nothing where it has characters that no reference has.
    private static func list(_ text: String) -> [String] {
        guard text.utf8.allSatisfy({ isLetter($0) || isDigit($0) || " ,@-".utf8.contains($0) }) else {
            return []
        }
        return text.replacingOccurrences(of: " ", with: "").split(separator: ",").map(String.init)
    }

    private static func isSquare(_ grid: String) -> Bool {
        let text = Array(grid.utf8)
        let field = UInt8(ascii: "A")...UInt8(ascii: "R")
        return text.count >= 4 && field.contains(text[0]) && field.contains(text[1]) && isDigit(text[2]) && isDigit(text[3])
    }

    private static func isDigit(_ byte: UInt8) -> Bool { (UInt8(ascii: "0")...UInt8(ascii: "9")).contains(byte) }
    private static func isLetter(_ byte: UInt8) -> Bool { (UInt8(ascii: "A")...UInt8(ascii: "Z")).contains(byte) }

    // MARK: The prefix of a callsign

    /// Kinds of operation and license classes, which are no prefix. A single
    /// letter is one too, except the few that are a country.
    private static let notPrefixes: Set<String> = ["MM", "AM", "PM", "LH", "LGT", "QRP", "QRPP", "AG", "AE", "KT"]

    /// What the CQ WPX award counts of a callsign, or "" when it has none.
    public static func prefix(of call: String) -> String {
        var parts = call.trimmingCharacters(in: .whitespacesAndNewlines).uppercased().split(separator: "/").map(String.init)
        guard let first = parts.first, parts.count > 1 || first.count >= 3 else {
            return ""
        }
        var area: Character?
        for index in stride(from: parts.count - 1, to: 0, by: -1) {
            let part = parts[index]
            if part.count == 1, let only = part.first {
                if ("0"..."9").contains(only) {
                    area = only
                }
                if !"FGIKNW".contains(only) {
                    parts.remove(at: index)
                }
            } else if notPrefixes.contains(part) {
                parts.remove(at: index)
            }
        }
        if parts.count == 1 {
            var out = firstPart(parts[0])
            guard let area, !out.isEmpty else {
                return out
            }
            while let last = out.last, ("0"..."9").contains(last) {
                out.removeLast()
            }
            return out + String(area)
        }
        // The portable prefix is the part that is no callsign by itself. Where
        // both could be one, as VP2M could, it is the shorter.
        let portable = parts.min { a, b in
            isWhole(a) != isWhole(b) ? !isWhole(a) : a.count < b.count
        }
        return firstPart(portable ?? "")
    }

    /// Where the letters and then the digits after an optional first digit
    /// end; nil when the text does not begin like a callsign.
    private static func numbered(_ text: [UInt8]) -> Int? {
        var at = text.first.map(isDigit) == true ? 1 : 0
        let letters = at
        while at < text.count, isLetter(text[at]) {
            at += 1
        }
        let digits = at
        while at < text.count, isDigit(text[at]) {
            at += 1
        }
        return digits > letters && at > digits ? at : nil
    }

    private static func isWhole(_ part: String) -> Bool {
        let text = Array(part.utf8)
        guard let end = numbered(text), end < text.count else {
            return false
        }
        return text[end...].allSatisfy(isLetter)
    }

    /// Everything up to the end of the first number, with a zero after the
    /// second letter where there is no number.
    private static func firstPart(_ part: String) -> String {
        let text = Array(part.utf8)
        if let end = numbered(text) {
            return String(decoding: text[..<end], as: UTF8.self)
        }
        var out = "", letters = 0
        for one in part {
            out.append(one)
            letters += one.isLetter ? 1 : 0
            if letters == 2 {
                break
            }
        }
        return letters > 0 ? out + "0" : ""
    }
}

extension LogAwards.Count {
    static func += (left: inout Self, right: Self) {
        left.worked += right.worked
        left.confirmed += right.confirmed
    }
}
