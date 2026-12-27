// NereusSDR for iOS: activating a park or a summit: what counts, by the desktop's rules, and the files for POTA and SOTA
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// A park or a summit the operator is on, or was. It stays on this device;
/// what the log keeps of it is in the contacts.
public struct LogActivation: Codable, Equatable, Identifiable, Sendable {
    public enum Program: String, Codable, CaseIterable, Sendable {
        case pota = "POTA"
        case sota = "SOTA"

        /// What makes an activation count: contacts for a park, different stations for a summit.
        public var needed: Int { self == .pota ? 10 : 4 }
    }

    public var id: UUID
    public var program: Program
    /// `US-0001`, or several parks as `US-0001,US-0002`.
    public var reference: String
    public var start: Date
    /// Nil while it runs.
    public var end: Date?
    /// The operator's own grid there; empty when it was not given.
    public var grid: String

    public init(id: UUID = UUID(), program: Program, reference: String, start: Date, end: Date? = nil, grid: String = "") {
        self.id = id
        self.program = program
        self.reference = reference
        self.start = start
        self.end = end
        self.grid = grid
    }

    /// What a contact logged from here is marked with, by ADIF name.
    public var fields: [String: String] {
        [program == .pota ? "MY_POTA_REF" : "MY_SOTA_REF": reference, "MY_GRIDSQUARE": grid].filter { !$0.value.isEmpty }
    }
}

/// The contacts an activation is counted from, and the files made of them.
public struct LogActivations: Sendable {
    /// What counts on one UTC day.
    public struct Day: Equatable, Sendable {
        /// `2026-12-20`.
        public let date: String
        public var counted = 0
        /// Contacts that do not count because the same one was made before that day. A park's only.
        public var duplicates = 0

        public init(date: String, counted: Int = 0, duplicates: Int = 0) {
            self.date = date
            self.counted = counted
            self.duplicates = duplicates
        }
    }

    public struct Progress: Equatable, Sendable {
        public var needed: Int
        /// Oldest first. Each UTC day has a count of its own.
        public var days: [Day] = []
        public var contacts = 0
        /// Park to park, or summit to summit.
        public var bothPlaces = 0
        /// Contacts without a band or mode, which are not counted.
        public var incomplete = 0

        public init(needed: Int) {
            self.needed = needed
        }

        public func on(_ date: Date) -> Day {
            let day = LogActivations.day(date)
            return days.first { $0.date == day } ?? Day(date: day)
        }
    }

    public struct File: Equatable, Sendable {
        public let name: String
        public let bytes: Data
        public let contacts: Int

        public init(name: String, bytes: Data, contacts: Int) {
            self.name = name
            self.bytes = bytes
            self.contacts = contacts
        }
    }

    public struct Files: Equatable, Sendable {
        public var files: [File] = []
        /// Contacts that lack something the file needs, such as a band.
        public var leftOut = 0
        /// For the operator, when there is no file.
        public var problem: String?
    }

    public static let noCallText = "Your callsign is not known. Enter it in Tools > Spot Hub, on the Settings tab."
    public static let nothingText = "There are no contacts for a file."

    private let contacts: [LogContact]
    private let call: String
    private let now: Date

    /// - Parameters:
    ///   - contacts: the log, or at least what was logged since the activation's first UTC day began.
    ///   - call: the operator's own callsign, for a contact that does not say it.
    public init(contacts: [LogContact], call: String = "", now: Date = Date()) {
        self.contacts = contacts.sorted { ($0.madeAt ?? .distantPast) < ($1.madeAt ?? .distantPast) }
        self.call = Self.coded(call)
        self.now = now
    }

    // MARK: Counting

    /// The contacts made from there, oldest first: those of whole UTC days, as both programs count them.
    public func made(from activation: LogActivation) -> [LogContact] {
        let first = Self.dayNumber(activation.start), last = Self.dayNumber(activation.end ?? now)
        let places = Self.places(in: activation.reference)
        return contacts.filter { contact in
            guard contact.deletedAt == nil, let at = contact.madeAt.map(Self.dayNumber), at >= first, at <= last else {
                return false
            }
            return Self.ownPlaces(contact.record, activation.program).contains(where: places.contains)
        }
    }

    /// Progress toward 10 contacts from a park, or 4 different stations from
    /// a summit. With several parks the one with the fewest decides.
    public func progress(_ activation: LogActivation) -> Progress {
        struct Tally {
            var counted: Set<String> = []
            var all = 0
        }
        let program = activation.program, places = Self.places(in: activation.reference)
        var out = Progress(needed: program.needed)
        var days: [String: [String: Tally]] = [:]
        for contact in made(from: activation) {
            out.contacts += 1
            let theirs = Self.theirPlaces(contact.record, program).sorted()
            out.bothPlaces += theirs.isEmpty ? 0 : 1
            let mode = Self.mode(contact.record)
            guard !contact.band.isEmpty, !mode.isEmpty, let at = contact.madeAt else {
                out.incomplete += 1
                continue
            }
            // A park's duplicate has the same callsign, band, mode, UTC day and
            // both parks. A summit needs different stations.
            let key = program == .sota ? Self.station(contact.call)
                : [contact.call, contact.band, mode, theirs.joined(separator: ",")].joined(separator: "|")
            for place in Self.ownPlaces(contact.record, program) where places.contains(place) {
                days[Self.day(at), default: [:]][place, default: Tally()].counted.insert(key)
                days[Self.day(at), default: [:]][place, default: Tally()].all += 1
            }
        }
        out.days = days.sorted { $0.key < $1.key }.map { date, tallies in
            let least = places.map { tallies[$0] ?? Tally() }.min { $0.counted.count < $1.counted.count } ?? Tally()
            return Day(date: date, counted: least.counted.count,
                       duplicates: program == .pota ? least.all - least.counted.count : 0)
        }
        return out
    }

    /// `2026-12-20`, in UTC.
    public static func day(_ date: Date) -> String { String(LogTime.text(date).prefix(10)) }

    private static func dayNumber(_ date: Date) -> Int { Int((date.timeIntervalSince1970 / 86_400).rounded(.down)) }

    /// SSB is one mode, whichever sideband. FT4 and JS8 are two, though both are MFSK.
    private static func mode(_ record: AdifRecord) -> String {
        let mode = coded(record["MODE"]), submode = coded(record["SUBMODE"])
        if ["SSB", "USB", "LSB"].contains(mode) || ["USB", "LSB"].contains(submode) {
            return "SSB"
        }
        return submode.isEmpty ? mode : submode
    }

    /// K1ABC/P and W4/K1ABC are the station K1ABC.
    private static func station(_ call: String) -> String {
        call.split(separator: "/").reduce("") { $1.count > $0.count ? String($1) : $0 }
    }

    // MARK: Parks and summits

    private static func coded(_ text: String) -> String { text.trimmingCharacters(in: .whitespacesAndNewlines).uppercased() }

    /// "US-0001@US-MI, US-0002" as its places, each once.
    public static func places(in references: String) -> [String] {
        references.uppercased().split(separator: ",").reduce(into: []) { out, one in
            let place = coded(String(one.prefix { $0 != "@" }))
            if !place.isEmpty, !out.contains(place) {
                out.append(place)
            }
        }
    }

    /// The operator's own park or summit as the contact has it. Programs write
    /// a park under its own name or as the one of a "special interest" POTA.
    static func ownReference(_ record: AdifRecord, _ program: LogActivation.Program) -> String {
        reference(record, program, "MY_")
    }

    /// The other station's.
    static func theirReference(_ record: AdifRecord, _ program: LogActivation.Program) -> String {
        reference(record, program, "")
    }

    private static func reference(_ record: AdifRecord, _ program: LogActivation.Program, _ whose: String) -> String {
        if program == .sota {
            return coded(record[whose + "SOTA_REF"])
        }
        let special = coded(record[whose + "SIG"]) == "POTA" ? coded(record[whose + "SIG_INFO"]) : ""
        return special.isEmpty ? coded(record[whose + "POTA_REF"]) : special
    }

    public static func ownPlaces(_ record: AdifRecord, _ program: LogActivation.Program) -> [String] {
        places(in: ownReference(record, program))
    }

    public static func theirPlaces(_ record: AdifRecord, _ program: LogActivation.Program) -> [String] {
        places(in: theirReference(record, program))
    }

    /// What was typed as the log writes it, or "" when it is no such
    /// reference: parks as `US-0001,US-0002`, or one summit as `W4C/EM-001`.
    public static func reference(_ program: LogActivation.Program, typed: String) -> String {
        let parts = typed.uppercased().split { $0 == "," || $0 == ";" || $0.isWhitespace }.map(String.init)
        let unique = parts.reduce(into: [String]()) { out, part in
            if !out.contains(part) {
                out.append(part)
            }
        }
        switch program {
        case .pota:
            let fits = unique.allSatisfy { $0.wholeMatch(of: /[A-Z]{2}-[0-9]{4,5}/) != nil }
            return fits ? unique.joined(separator: ",") : ""
        case .sota:
            guard unique.count == 1, unique[0].wholeMatch(of: /[A-Z0-9]{1,4}\/[A-Z]{2}-[0-9]{3}/) != nil else {
                return ""
            }
            return unique[0]
        }
    }

    // MARK: The files

    /// What the program is sent when the activation is over: for POTA an ADIF
    /// file for each park and each callsign that was used, for SOTA one CSV.
    public func files(_ activation: LogActivation) -> Files {
        var out = Files(), stations: [String] = []
        let made = made(from: activation), day = Self.day(activation.start).replacingOccurrences(of: "-", with: "")
        for contact in made {
            let station = station(of: contact)
            guard !station.isEmpty else {
                return Files(problem: Self.noCallText)
            }
            if !stations.contains(station) {
                stations.append(station)
            }
            let noBand = activation.program == .sota && Self.sotaBands[contact.band] == nil
            out.leftOut += noBand || !canGo(contact) ? 1 : 0
        }
        switch activation.program {
        case .sota:
            let lines = made.compactMap { sotaLine($0, summit: activation.reference) }
            if !lines.isEmpty {
                let name = "\(Self.inName(stations.first ?? ""))-SOTA-\(Self.inName(activation.reference))-\(day).csv"
                out.files.append(File(name: name, bytes: Data(lines.joined().utf8), contacts: lines.count))
            }
        case .pota:
            for park in Self.places(in: activation.reference) {
                for station in stations {
                    let records = made.compactMap { self.station(of: $0) == station ? potaRecords($0, park: park) : nil }
                    if !records.isEmpty {
                        out.files.append(File(name: "\(Self.inName(station))@\(Self.inName(park))-\(day).adi",
                                              bytes: Data((Self.potaHeader + records.joined()).utf8), contacts: records.count))
                    }
                }
            }
        }
        if out.files.isEmpty {
            out.problem = Self.nothingText
        }
        return out
    }

    /// Writes a file where the share sheet can take it, under its own name.
    public static func file(_ file: File, in folder: URL = FileManager.default.temporaryDirectory
        .appendingPathComponent("Activations", isDirectory: true)) throws -> URL {
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let url = folder.appendingPathComponent(file.name)
        try file.bytes.write(to: url, options: .atomic)
        return url
    }

    /// Takes files away again that ``file(_:in:)`` wrote.
    public static func remove(_ files: [URL]) {
        files.forEach { try? FileManager.default.removeItem(at: $0) }
    }

    private func station(of contact: LogContact) -> String {
        let said = Self.coded(contact.record["STATION_CALLSIGN"])
        return said.isEmpty ? call : said
    }

    private func canGo(_ contact: LogContact) -> Bool {
        !station(of: contact).isEmpty && !contact.call.isEmpty && contact.madeAt != nil && !contact.band.isEmpty
            && !Self.coded(contact.record["MODE"]).isEmpty
    }

    /// What may be in the name of a file on every computer.
    private static func inName(_ text: String) -> String {
        String(coded(text).map { ("A"..."Z").contains($0) || ("0"..."9").contains($0) ? $0 : "-" })
    }

    private static let potaHeader = "NereusSDR log for Parks on the Air\n<ADIF_VER:5>3.1.4 <PROGRAMID:9>NereusSDR <EOH>\n"

    /// A record for each of their parks, or one without; nil when the contact cannot go.
    private func potaRecords(_ contact: LogContact, park: String) -> String? {
        guard canGo(contact), let at = contact.madeAt, Self.ownPlaces(contact.record, .pota).contains(park) else {
            return nil
        }
        func adif(_ name: String, _ value: String) -> String { value.isEmpty ? "" : "<\(name):\(value.utf8.count)>\(value) " }
        func coded(_ name: String) -> String { Self.coded(contact.record[name]) }
        let time = LogTime.text(at)
        let record = adif("STATION_CALLSIGN", station(of: contact)) + adif("OPERATOR", coded("OPERATOR"))
            + adif("CALL", contact.call) + adif("QSO_DATE", time.prefix(10).replacingOccurrences(of: "-", with: ""))
            + adif("TIME_ON", time.dropFirst(11).prefix(8).replacingOccurrences(of: ":", with: ""))
            + adif("BAND", contact.band) + adif("MODE", coded("MODE")) + adif("SUBMODE", coded("SUBMODE"))
            + adif("MY_SIG", "POTA") + adif("MY_SIG_INFO", park)
        let theirs = Self.theirPlaces(contact.record, .pota)
        return theirs.isEmpty ? record + "<EOR>\n"
            : theirs.map { record + adif("SIG", "POTA") + adif("SIG_INFO", $0) + "<EOR>\n" }.joined()
    }

    private static let sotaBands = [
        "2190m": "VLF", "630m": "VLF", "560m": "VLF", "160m": "1.8MHz", "80m": "3.5MHz", "60m": "5MHz", "40m": "7MHz",
        "30m": "10MHz", "20m": "14MHz", "17m": "18MHz", "15m": "21MHz", "12m": "24MHz", "10m": "28MHz", "6m": "50MHz",
        "4m": "70MHz", "2m": "144MHz", "1.25m": "220MHz", "70cm": "433MHz", "33cm": "900MHz", "23cm": "1240MHz",
        "13cm": "2.3GHz", "9cm": "3.4GHz", "6cm": "5.6GHz", "3cm": "10GHz", "1.25cm": "24GHz", "6mm": "MICROWAVE",
        "4mm": "MICROWAVE", "2.5mm": "MICROWAVE", "2mm": "MICROWAVE", "1mm": "MICROWAVE",
    ]

    /// A line of SOTA's file, version 2; nil when the contact cannot go.
    private func sotaLine(_ contact: LogContact, summit: String) -> String? {
        guard canGo(contact), let at = contact.madeAt, let band = Self.sotaBands[contact.band],
              Self.ownPlaces(contact.record, .sota).contains(summit) else {
            return nil
        }
        let time = LogTime.text(at)
        func part(_ from: Int, _ length: Int) -> Substring { time.dropFirst(from).prefix(length) }
        var comment = ""
        for scalar in contact.record["COMMENT"].unicodeScalars {
            comment += scalar == "\r" || scalar == "\n" ? " " : scalar == "\"" ? "\"\"" : String(scalar)
        }
        let theirs = Self.theirPlaces(contact.record, .sota).first ?? ""
        return ["V2", station(of: contact), summit, "\(part(8, 2))/\(part(5, 2))/\(part(2, 2))", "\(part(11, 2))\(part(14, 2))",
                band, Self.coded(contact.record["MODE"]), contact.call, theirs].joined(separator: ",")
            + ",\"" + comment.trimmingCharacters(in: .whitespacesAndNewlines) + "\"\n"
    }
}
