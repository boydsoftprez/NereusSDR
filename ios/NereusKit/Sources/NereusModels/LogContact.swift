// NereusSDR for iOS: one contact of the station log, its ADIF record and its permanent identity
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import CryptoKit
import Foundation

/// The bytes of one contact in ADIF: `<NAME:length>value` one after another
/// and `<EOR>` at the end, the length counted in bytes. A change to one
/// detail leaves every other byte as it was, so what this app does not know
/// is never lost.
public struct AdifRecord: Equatable, Sendable {
    public private(set) var bytes: Data
    /// What the record says, by name in capital letters, without the empty ones.
    public private(set) var fields: [String: String]

    public init(bytes: Data) {
        self.bytes = bytes
        fields = Self.values([UInt8](bytes))
    }

    /// A new record: who and when first, the rest by name.
    public init(fields: [String: String]) {
        let first = ["CALL", "QSO_DATE", "TIME_ON"]
        let rest = fields.keys.filter { !first.contains($0) }.sorted { $0.utf8.lexicographicallyPrecedes($1.utf8) }
        var out: [UInt8] = []
        for name in first + rest {
            if let value = fields[name], !value.isEmpty {
                out += Self.field(name, value)
            }
        }
        self.init(bytes: Data(out + Array("<EOR>".utf8)))
    }

    /// The value under an ADIF name, or "" when the record does not have it.
    public subscript(name: String) -> String { fields[name] ?? "" }

    /// The record with some details changed. An empty value removes a detail.
    public func setting(_ changes: [String: String]) -> AdifRecord {
        var out = [UInt8](bytes)
        for name in changes.keys.sorted() {
            Self.set(name, to: changes[name] ?? "", in: &out)
        }
        return AdifRecord(bytes: Data(out))
    }

    /// When the contact was made, or nil when the record has no valid date and time.
    public var madeAt: Date? { LogTime.adif(date: self["QSO_DATE"], time: self["TIME_ON"]) }

    /// It has a callsign and a time, without which it is not a contact.
    public var isComplete: Bool {
        !self["CALL"].trimmingCharacters(in: .whitespacesAndNewlines).isEmpty && madeAt != nil
    }

    // MARK: Reading and writing the bytes

    /// Where a field is: from `<` to the end of its value.
    private struct Place {
        let name: String
        let start: Int
        let value: Int
        let end: Int
    }

    private static let open = UInt8(ascii: "<")
    private static let close = UInt8(ascii: ">")

    private static func places(_ bytes: [UInt8]) -> (fields: [Place], end: Int) {
        var out: [Place] = []
        var at = 0
        while let start = bytes[at...].firstIndex(of: open), let tagEnd = bytes[start...].firstIndex(of: close) {
            let tag = bytes[(start + 1)..<tagEnd].split(separator: UInt8(ascii: ":"), omittingEmptySubsequences: false)
            at = tagEnd + 1
            let name = String(decoding: tag[0], as: UTF8.self).uppercased()
            if tag.count == 1, name == "EOR" {
                return (out, start)
            }
            if tag.count == 1, name == "EOH" {
                out = []
                continue
            }
            // A tag without a length that fits is not one, and is passed over.
            guard tag.count > 1, let length = Int(String(decoding: tag[1], as: UTF8.self)), length >= 0,
                  length <= bytes.count - at else {
                continue
            }
            out.append(Place(name: name, start: start, value: at, end: at + length))
            at += length
        }
        return (out, bytes.count)
    }

    private static func text(_ bytes: ArraySlice<UInt8>) -> String {
        // Programs that do not write UTF-8 write Latin-1.
        String(bytes: bytes, encoding: .utf8) ?? String(String.UnicodeScalarView(bytes.map { Unicode.Scalar($0) }))
    }

    private static func values(_ bytes: [UInt8]) -> [String: String] {
        var out: [String: String] = [:]
        // Where a name is repeated the last one counts.
        for place in places(bytes).fields {
            out[place.name] = text(bytes[place.value..<place.end])
        }
        return out.filter { !$0.value.isEmpty }
    }

    private static func field(_ name: String, _ value: String) -> [UInt8] {
        Array("<\(name):\(value.utf8.count)>\(value) ".utf8)
    }

    private static func set(_ name: String, to value: String, in bytes: inout [UInt8]) {
        let (all, end) = places(bytes)
        let same = all.filter { $0.name == name }
        guard let field = same.last else {
            if !value.isEmpty {
                bytes.insert(contentsOf: Self.field(name, value), at: end)
            }
            return
        }
        guard text(bytes[field.value..<field.end]) != value else {
            return
        }
        if value.isEmpty {
            let spaced = field.end < bytes.count && bytes[field.end] == UInt8(ascii: " ")
            bytes.removeSubrange(field.start..<(field.end + (spaced ? 1 : 0)))
        } else {
            // The name as it was spelled, and a type if it had one.
            var tag = bytes[(field.start + 1)..<(field.value - 1)]
                .split(separator: UInt8(ascii: ":"), omittingEmptySubsequences: false).map { [UInt8]($0) }
            tag[1] = Array(String(value.utf8.count).utf8)
            let written = [open] + tag.joined(separator: [UInt8(ascii: ":")]) + [close] + Array(value.utf8)
            bytes.replaceSubrange(field.start..<field.end, with: written)
        }
        for old in same.dropLast().reversed() {
            bytes.removeSubrange(old.start..<old.end)
        }
    }
}

/// One contact, as this device's copy of the log has it.
public struct LogContact: Identifiable, Equatable, Sendable {
    /// Marks a COUNTRY that the operator set, which then counts whatever the callsign says.
    public static let countryCorrected = "APP_NEREUS_COUNTRY_CORRECTED"

    /// Its permanent identity, the same on every device.
    public let uid: UUID
    public let revision: Int64
    /// When it was deleted; nil unless it is in Deleted.
    public let deletedAt: Date?
    public let record: AdifRecord
    public let place: LogPlace
    /// Confirmed for awards, by LoTW or a card.
    public let isConfirmed: Bool
    /// A question about it waits for an answer.
    public let needsYou: Bool
    /// A change to it has not reached the Core yet.
    public let isWaiting: Bool

    public init(uid: UUID, revision: Int64, deletedAt: Date?, record: AdifRecord, place: LogPlace, isConfirmed: Bool,
                needsYou: Bool, isWaiting: Bool) {
        self.uid = uid
        self.revision = revision
        self.deletedAt = deletedAt
        self.record = record
        self.place = place
        self.isConfirmed = isConfirmed
        self.needsYou = needsYou
        self.isWaiting = isWaiting
    }

    public var id: UUID { uid }
    public var call: String { record["CALL"].trimmingCharacters(in: .whitespacesAndNewlines).uppercased() }
    public var madeAt: Date? { record.madeAt }
    public var band: String { LogText.band(of: record) }
    public var mode: String { record["MODE"].uppercased() }
    public var name: String { record["NAME"] }
}

/// The identity a contact logged before identities existed has on every
/// device: a version 5 UUID over the exact bytes of its record. A contact
/// logged on this phone keeps the identity the phone gave it.
public enum LogIdentity {
    /// The log's own namespace for these identities.
    public static let namespace = UUID(uuidString: "7a0c3a0e-6f0b-5d1c-9b1e-4e6572657573")!

    public static func of(_ record: Data) -> UUID { named(record, in: namespace) }

    /// The version 5 UUID of a name in a namespace (RFC 9562).
    public static func named(_ name: Data, in namespace: UUID) -> UUID {
        var hash = Insecure.SHA1()
        withUnsafeBytes(of: namespace.uuid) { hash.update(bufferPointer: $0) }
        hash.update(data: name)
        var bytes = Array(hash.finalize().prefix(16))
        bytes[6] = bytes[6] & 0x0f | 0x50
        bytes[8] = bytes[8] & 0x3f | 0x80
        return bytes.withUnsafeBytes { UUID(uuid: $0.loadUnaligned(as: uuid_t.self)) }
    }
}

/// How the log compares and groups what a record says.
public enum LogText {
    private static let phone: Set<String> = ["SSB", "USB", "LSB", "DSB", "AM", "SAM", "FM", "NFM", "WFM", "PHONE",
                                             "DIGITALVOICE", "DV", "FREEDV", "RADE", "C4FM", "DMR", "DSTAR", "D-STAR",
                                             "FUSION", "M17"]
    private static let telegraphy: Set<String> = ["CW", "CWL", "CWU", "CWR", "PCW"]

    /// The bands of ADIF 3.1.4, in hertz, both ends included.
    private static let bands: [(name: String, from: Int64, to: Int64)] = [
        ("2190m", 135_700, 137_800), ("630m", 472_000, 479_000), ("560m", 501_000, 504_000),
        ("160m", 1_800_000, 2_000_000), ("80m", 3_500_000, 4_000_000), ("60m", 5_060_000, 5_450_000),
        ("40m", 7_000_000, 7_300_000), ("30m", 10_100_000, 10_150_000), ("20m", 14_000_000, 14_350_000),
        ("17m", 18_068_000, 18_168_000), ("15m", 21_000_000, 21_450_000), ("12m", 24_890_000, 24_990_000),
        ("10m", 28_000_000, 29_700_000), ("8m", 40_000_000, 45_000_000), ("6m", 50_000_000, 54_000_000),
        ("5m", 54_000_001, 69_900_000), ("4m", 70_000_000, 71_000_000), ("2m", 144_000_000, 148_000_000),
        ("1.25m", 222_000_000, 225_000_000), ("70cm", 420_000_000, 450_000_000), ("33cm", 902_000_000, 928_000_000),
        ("23cm", 1_240_000_000, 1_300_000_000), ("13cm", 2_300_000_000, 2_450_000_000),
        ("9cm", 3_300_000_000, 3_500_000_000), ("6cm", 5_650_000_000, 5_925_000_000),
        ("3cm", 10_000_000_000, 10_500_000_000), ("1.25cm", 24_000_000_000, 24_250_000_000),
        ("6mm", 47_000_000_000, 47_200_000_000), ("4mm", 75_500_000_000, 81_000_000_000),
        ("2.5mm", 119_980_000_000, 123_000_000_000), ("2mm", 134_000_000_000, 149_000_000_000),
        ("1mm", 241_000_000_000, 250_000_000_000), ("submm", 300_000_000_000, 7_500_000_000_000),
    ]

    /// `CW`, `PHONE` or `DATA`, or "" when there is no mode.
    public static func modeGroup(_ mode: String, _ submode: String = "") -> String {
        let name = [mode, submode].map { trimmed($0).uppercased() }.first { !$0.isEmpty } ?? ""
        if name.isEmpty {
            return ""
        }
        return telegraphy.contains(name) ? "CW" : phone.contains(name) ? "PHONE" : "DATA"
    }

    /// The band a frequency is in, or "" outside every amateur band.
    public static func band(hertz: Int64) -> String {
        bands.first { ($0.from...$0.to).contains(hertz) }?.name ?? ""
    }

    /// The contact's frequency in hertz, or nil when the record has none.
    public static func hertz(of record: AdifRecord) -> Int64? {
        guard let megahertz = Double(trimmed(record["FREQ"])), megahertz > 0, megahertz < 1e9 else {
            return nil
        }
        return Int64((megahertz * 1e6).rounded())
    }

    /// The contact's band: the one it names, or the one its frequency is in.
    public static func band(of record: AdifRecord) -> String {
        let named = trimmed(record["BAND"]).lowercased()
        return named.isEmpty ? hertz(of: record).map(band(hertz:)) ?? "" : named
    }

    /// A grid square as the log spells it: letters small but for the first two.
    public static func grid(_ text: String) -> String {
        let square = trimmed(text)
        return square.prefix(2).uppercased() + square.dropFirst(2).lowercased()
    }

    /// What a search compares, with compatible letters made one and capitals small.
    public static func searchable(_ text: String) -> String {
        text.precomposedStringWithCompatibilityMapping.lowercased()
    }

    static func trimmed(_ text: String) -> String { text.trimmingCharacters(in: .whitespacesAndNewlines) }
}

/// Times as the log and its messages write them, always UTC.
public enum LogTime {
    /// `2026-01-02T03:04:05Z`.
    public static func text(_ date: Date) -> String {
        let seconds = Int((date.timeIntervalSince1970).rounded(.down))
        let day = Int((Double(seconds) / 86_400).rounded(.down))
        let time = seconds - day * 86_400
        let (year, month, dayOfMonth) = civil(day)
        func two(_ value: Int) -> String { value < 10 ? "0\(value)" : "\(value)" }
        let years = String(repeating: "0", count: max(0, 4 - String(year).count)) + String(year)
        return "\(years)-\(two(month))-\(two(dayOfMonth))T\(two(time / 3600)):\(two(time / 60 % 60)):\(two(time % 60))Z"
    }

    /// The time in a message, or nil when it is empty or is not one.
    public static func date(_ text: String) -> Date? {
        let digits = text.utf8.filter { (48...57).contains($0) }
        guard text.hasSuffix("Z"), text.utf8.count == 20, digits.count == 14 else {
            return nil
        }
        let plain = String(decoding: digits, as: UTF8.self)
        return adif(date: String(plain.prefix(8)), time: String(plain.suffix(6)))
    }

    /// An ADIF date (`20260102`) and time (`0304` or `030405`).
    public static func adif(date: String, time: String) -> Date? {
        let day = Array(LogText.trimmed(date).utf8), clock = Array(LogText.trimmed(time).utf8)
        guard day.count == 8, clock.count == 4 || clock.count == 6,
              (day + clock).allSatisfy({ (48...57).contains($0) }) else {
            return nil
        }
        func number(_ digits: ArraySlice<UInt8>) -> Int { digits.reduce(0) { $0 * 10 + Int($1) - 48 } }
        let year = number(day[0..<4]), month = number(day[4..<6]), dayOfMonth = number(day[6..<8])
        let hour = number(clock[0..<2]), minute = number(clock[2..<4]), second = clock.count == 6 ? number(clock[4..<6]) : 0
        guard (1...12).contains(month), dayOfMonth >= 1, hour < 24, minute < 60, second < 60 else {
            return nil
        }
        let days = dayNumber(year, month, dayOfMonth)
        // A 31st of a month without one would be a day of the next.
        guard civil(days) == (year, month, dayOfMonth) else {
            return nil
        }
        return Date(timeIntervalSince1970: Double(days * 86_400 + hour * 3600 + minute * 60 + second))
    }

    /// Days since 1970-01-01, counting years from March so the leap day is last.
    private static func dayNumber(_ year: Int, _ month: Int, _ day: Int) -> Int {
        let years = month > 2 ? year : year - 1
        let months = (month + 9) % 12
        return years * 365 + years / 4 - years / 100 + years / 400 + (months * 306 + 5) / 10 + day - 1 - 719_468
    }

    private static func civil(_ days: Int) -> (Int, Int, Int) {
        let fromMarch = days + 719_468
        var years = (fromMarch * 400) / 146_097 + 1
        func start(_ year: Int) -> Int { year * 365 + year / 4 - year / 100 + year / 400 }
        while start(years) > fromMarch {
            years -= 1
        }
        let rest = fromMarch - start(years)
        let months = (rest * 10 + 5) / 306
        let month = months < 10 ? months + 3 : months - 9
        return (month > 2 ? years : years + 1, month, rest - (months * 306 + 5) / 10 + 1)
    }
}
