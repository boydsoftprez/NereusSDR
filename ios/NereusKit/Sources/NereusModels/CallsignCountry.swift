// NereusSDR for iOS: the country, continent and zones a callsign is in, from the bundled country file
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// Where a contact counts: a DXCC entity by name and main prefix, with the
/// continent and zones of the place itself. Empty and 0 mean not known.
public struct LogPlace: Equatable, Sendable {
    public var country = ""
    public var prefix = ""
    public var continent = ""
    public var cqZone = 0
    public var ituZone = 0

    public init(country: String = "", prefix: String = "", continent: String = "", cqZone: Int = 0, ituZone: Int = 0) {
        self.country = country
        self.prefix = prefix
        self.continent = continent
        self.cqZone = cqZone
        self.ituZone = ituZone
    }
}

/// The country file (`cty.dat`), read once. The Core works a contact's
/// country out by the same rules, and both are held to
/// `tests/data/logbook/country-cases.json`, so a country worked on one
/// device is a country worked on every other.
///
/// In the file each country is a line of colon-separated values starting in
/// the first column, followed by indented lines with its prefixes, separated
/// by commas and ended by a semicolon. A `=` before one means the whole
/// callsign. Values that differ from the country's follow it: `(cq zone)`,
/// `[itu zone]`, `{continent}`, `<position>` and `~hours~`.
public struct CallsignCountry: Sendable {
    /// The file in the app's bundle; empty, so that no country is known, where there is none.
    public static let bundled: CallsignCountry = {
        guard let url = Bundle.main.url(forResource: "cty", withExtension: "dat"), let data = try? Data(contentsOf: url) else {
            return CallsignCountry(text: "")
        }
        return CallsignCountry(text: String(decoding: data, as: UTF8.self))
    }()

    /// The file's own version, as in `VER20260325`; empty when it has none.
    public let version: String

    /// A DXCC country, as the awards list it.
    public struct Country: Equatable, Sendable {
        public let prefix: String
        public let name: String
        public let continent: String
    }

    private var places: [LogPlace] = []
    /// Where each country is, in the order of ``places``.
    private var positions: [LogMapGeometry.Point] = []
    private var prefixes: [String: LogPlace] = [:]
    private var wholeCalls: [String: LogPlace] = [:]
    /// Countries by their main prefix, and by name in capital letters.
    private var byMainPrefix: [String: Int] = [:]
    private var byName: [String: Int] = [:]

    public var isEmpty: Bool { places.isEmpty }

    /// The DXCC list, without the places of a European award.
    public var list: [Country] {
        places.filter { !$0.prefix.hasPrefix("*") }.map { Country(prefix: $0.prefix, name: $0.country, continent: $0.continent) }
    }

    /// Where the map shows a country, by its main prefix.
    public func position(of prefix: String) -> LogMapGeometry.Point? { byMainPrefix[prefix].map { positions[$0] } }

    /// Places the file lists for a European award, marked with a star, which
    /// are part of another country for DXCC. The file does not say of which.
    private static let partOf = ["*4U1V": "OE", "*GM/S": "GM", "*IG9": "I", "*IT9": "I", "*JW/B": "JW", "*TA1": "TA"]

    public init(text: String) {
        var version = ""
        var current: LogPlace?
        // By byte: the file ends its lines with CR and LF, which Swift reads as one character.
        for line in text.utf8.split(whereSeparator: { $0 == 10 || $0 == 13 }) {
            guard let first = line.first else {
                continue
            }
            let words = String(decoding: line, as: UTF8.self)
            if first == UInt8(ascii: " ") || first == UInt8(ascii: "\t") {
                guard let country = current else {
                    continue
                }
                for item in words.split(whereSeparator: { $0 == "," || $0 == ";" }) {
                    guard let (name, whole, place) = Self.alias(item.trimmingCharacters(in: .whitespaces), of: country) else {
                        continue
                    }
                    if whole {
                        wholeCalls[name] = place
                        if name.hasPrefix("VER"), name.count == 11, name.dropFirst(3).allSatisfy(\.isNumber) {
                            version = name
                        }
                    } else {
                        prefixes[name] = place
                    }
                }
                continue
            }
            let values = words.split(separator: ":", omittingEmptySubsequences: false)
                .map { $0.trimmingCharacters(in: .whitespaces) }
            guard values.count >= 8, !values[0].isEmpty, !values[7].isEmpty else {
                current = nil
                continue
            }
            let place = LogPlace(country: values[0], prefix: values[7].uppercased(), continent: values[3],
                                 cqZone: Int(values[1]) ?? 0, ituZone: Int(values[2]) ?? 0)
            // The file counts longitude to the west.
            positions.append(LogMapGeometry.Point(latitude: Double(values[4]) ?? 0, longitude: -(Double(values[5]) ?? 0)))
            byMainPrefix[place.prefix] = places.count
            byName[place.country.uppercased()] = places.count
            places.append(place)
            current = place
        }
        self.version = version
    }

    /// One prefix or whole callsign with what is different there.
    private static func alias(_ item: String, of country: LogPlace) -> (name: String, whole: Bool, place: LogPlace)? {
        var place = country
        var name = ""
        var closing: Character?
        var value = ""
        for character in item {
            if let end = closing {
                guard character == end else {
                    value.append(character)
                    continue
                }
                switch end {
                case ")": place.cqZone = Int(value) ?? place.cqZone
                case "]": place.ituZone = Int(value) ?? place.ituZone
                case "}": place.continent = value
                default: break
                }
                closing = nil
                value = ""
                continue
            }
            switch character {
            case "(": closing = ")"
            case "[": closing = "]"
            case "{": closing = "}"
            case "<": closing = ">"
            case "~": closing = "~"
            default: name.append(character)
            }
        }
        let whole = name.hasPrefix("=")
        let bare = (whole ? String(name.dropFirst()) : name).uppercased()
        return bare.isEmpty ? nil : (bare, whole, place)
    }

    // MARK: Where a callsign is

    /// The place a callsign is in, or nil when it does not tell: at sea, in
    /// the air, or in no country of the file.
    public func place(of call: String) -> LogPlace? {
        let name = call.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        let parts = name.split(separator: "/").map(String.init)
        // In front, MM is a Scottish prefix. After the callsign it is a ship.
        guard !parts.isEmpty, !Self.isAtSeaOrInTheAir(name), let found = found(name, parts) else {
            return nil
        }
        return counted(found)
    }

    private func found(_ call: String, _ parts: [String]) -> LogPlace? {
        if let whole = wholeCalls[call] {
            return whole
        }
        let part = placePart(parts)
        if let whole = wholeCalls[part] {
            return whole
        }
        // KG4 with two letters is Guantanamo Bay. Every other KG4 call is an
        // ordinary one in the United States, which a prefix cannot say.
        if part.hasPrefix("KG4") {
            let rest = part.dropFirst(3)
            if !rest.isEmpty && !(rest.count == 2 && rest.allSatisfy(Self.isLetter)) {
                return longestPrefix(of: "K")
            }
        }
        return longestPrefix(of: part)
    }

    private func longestPrefix(of part: String) -> LogPlace? {
        var prefix = Substring(part)
        while !prefix.isEmpty {
            if let place = prefixes[String(prefix)] {
                return place
            }
            prefix = prefix.dropLast()
        }
        return nil
    }

    /// The name and prefix an award counts, with the place's own continent
    /// and zones: African Italy counts as Italy and is in zone 33.
    private func counted(_ found: LogPlace) -> LogPlace {
        guard let parent = Self.partOf[found.prefix] else {
            return found
        }
        var place = found
        place.prefix = parent
        place.country = byMainPrefix[parent].map { places[$0].country } ?? found.country
        return place
    }

    /// The part of a callsign with strokes that says where the station is.
    private func placePart(_ all: [String]) -> String {
        guard all.count > 1 else {
            return all[0]
        }
        let argentine = Self.isArgentine(all[0])
        var area: Character?
        var parts = [all[0]]
        for part in all.dropFirst() {
            if part.count == 1, let only = part.first {
                if Self.isDigit(only) {
                    area = area ?? only
                    continue
                }
                // One letter is a way of working (/P, /M, /A) unless it is a
                // country's. After an Argentine callsign it is a province.
                if argentine || !"FGIKNW".contains(only) {
                    continue
                }
            }
            if part.hasPrefix("QRP") || part == "LH" || part == "LGT" {
                continue
            }
            parts.append(part)
        }
        guard parts.count > 1 else {
            return area.map { Self.moved(parts[0], to: $0) } ?? parts[0]
        }
        let (a, b) = (parts[0], parts[1])
        if Self.isWholeCall(a) != Self.isWholeCall(b) {
            return Self.isWholeCall(a) ? b : a
        }
        if (prefixes[a] != nil) != (prefixes[b] != nil) {
            return prefixes[a] != nil ? a : b
        }
        return b.count < a.count ? b : a
    }

    /// A callsign used from another call area, which can be another country:
    /// EA1xx/8 is in the Canary Islands. For the United States, whose islands
    /// have prefixes of their own, a digit always means the mainland.
    private static func moved(_ call: String, to area: Character) -> String {
        var letters = Array(call)
        func digit(_ index: Int) -> Bool { index < letters.count && isDigit(letters[index]) }
        func letter(_ index: Int) -> Bool { index < letters.count && isLetter(letters[index]) }
        let first = letters[0]
        if "KNW".contains(first), digit(1) || (letter(1) && digit(2)) {
            return "W\(area)"
        }
        if first == "A", letter(1), letters[1] <= "L", digit(2) {
            return "W\(area)"
        }
        // The area is the digit after the prefix, and a prefix can end in one (E7, 9A).
        if letter(0), digit(1), digit(2) {
            letters[2] = area
        } else if letter(1), digit(2) {
            letters[2] = area
        } else if digit(1) {
            letters[1] = area
        }
        return String(letters)
    }

    private static func isArgentine(_ call: String) -> Bool {
        let letters = Array(call.prefix(2))
        guard letters.count == 2 else {
            return false
        }
        switch letters[0] {
        case "L": return ("O"..."W").contains(letters[1]) || ("2"..."9").contains(letters[1])
        case "A": return letters[1] == "Y" || letters[1] == "Z"
        default: return false
        }
    }

    /// A prefix of one or two characters, digits, then only letters.
    private static func isWholeCall(_ part: String) -> Bool {
        let kinds = part.map { isLetter($0) ? 1 : isDigit($0) ? 0 : 2 }
        guard !kinds.contains(2), kinds.last == 1, let lastDigit = kinds.lastIndex(of: 0) else {
            return false
        }
        // What is before the last run of digits, which itself may start in the prefix.
        var start = lastDigit
        while start > 0, kinds[start - 1] == 0 {
            start -= 1
        }
        switch start {
        case 0: return false
        case 1: return kinds[0] == 1
        case 2: return kinds[1] == 1
        case 3: return kinds[0] == 0 && kinds[1] == 1 && kinds[2] == 1
        default: return false
        }
    }

    private static func isDigit(_ character: Character) -> Bool { ("0"..."9").contains(character) }
    private static func isLetter(_ character: Character) -> Bool { ("A"..."Z").contains(character) }

    // MARK: Where a contact counts

    /// Where a contact counts: the callsign's country, or the recorded one
    /// when the callsign does not tell or the operator corrected it. A zone
    /// in the record is believed first, as zones cross large countries. A
    /// station at sea or in the air has no place, unless the operator set its
    /// country.
    public func place(for record: AdifRecord) -> LogPlace {
        let call = record["CALL"]
        let recorded = record["COUNTRY"].trimmingCharacters(in: .whitespacesAndNewlines)
        let corrected = !recorded.isEmpty && record[LogContact.countryCorrected].uppercased() == "Y"
        if !corrected, Self.isAtSeaOrInTheAir(call) {
            return LogPlace()
        }
        let named = byName[recorded.uppercased()].map { counted(places[$0]) } ?? LogPlace(country: recorded)
        var place: LogPlace
        if corrected {
            place = named
        } else if let found = self.place(of: call) {
            place = found
        } else {
            place = named
        }
        if let zone = Int(record["CQZ"].trimmingCharacters(in: .whitespaces)), (1...40).contains(zone) {
            place.cqZone = zone
        }
        if let zone = Int(record["ITUZ"].trimmingCharacters(in: .whitespaces)), (1...90).contains(zone) {
            place.ituZone = zone
        }
        return place
    }

    /// The state a contact counts for, or "": none at sea or in the air, as with ``place(for:)``.
    public static func state(of record: AdifRecord) -> String {
        let corrected = !record["COUNTRY"].trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
            && record[LogContact.countryCorrected].uppercased() == "Y"
        return !corrected && isAtSeaOrInTheAir(record["CALL"]) ? ""
            : record["STATE"].trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
    }

    /// `/MM` or `/AM`: in no country, state or zone, whatever the record says.
    /// In front, MM is a Scottish prefix.
    public static func isAtSeaOrInTheAir(_ call: String) -> Bool {
        call.uppercased().split(separator: "/").dropFirst().contains {
            let part = $0.trimmingCharacters(in: .whitespacesAndNewlines)
            return part == "MM" || part == "AM"
        }
    }
}
