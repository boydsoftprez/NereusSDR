// NereusSDR for iOS: this phone's copy of one Core's station log, and the changes that wait to be sent to it
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusModels

/// A whole copy of one Core's log, with an outbox.
///
/// A contact shows what the Core last said of it with the changes that wait
/// here made on top. What the Core said is kept beside it (`core_state`)
/// while anything waits. When the Core sends more, the contact goes back to
/// that, the new changes are made, and what still waits is made again. So
/// the Core's order of changes is the only one, and a change that was sent
/// but not answered is never lost or made twice.
///
/// Everything saved is saved in one transaction with its place in the
/// outbox: a contact this phone shows as logged is one it will send.
public actor LogbookCopy {
    private let url: URL
    private let file: LogbookFile
    private let countries: CallsignCountry

    /// Entries this phone made itself are numbered from here, after every
    /// one of the Core's, until the Core's own arrive.
    private static let ownSeq: Int64 = 1 << 40
    private static let layout: Int64 = 1
    /// The largest record, and one set of changes, the Core takes.
    private static let mostRecordBytes = 144 * 1024
    private static let mostSetBytes = 128 * 1024
    private static let mostSentBytes = 176 * 1024
    private static let day: Int64 = 24 * 60 * 60
    /// Another device's clock may be a little ahead.
    private static let clockAhead: Int64 = 2 * 60

    static let tooLargeText = "This contact is too large to save."
    private static let incompleteText = "A contact needs a callsign and a valid date and time."
    private static let missingText = "That contact is not in this log."
    static let unreadableText = "This change was saved on this device and cannot be read any more, so the Core does not have it. Check the contact."
    static let restoredText = "Put back in the log with this change, which was made before the delete was known"

    public init(url: URL) throws {
        try self.init(url: url, countries: .bundled)
    }

    /// - Parameter countries: the country file, which a test reads from the checkout.
    public init(url: URL, countries: CallsignCountry) throws {
        self.url = url
        self.countries = countries
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        file = try LogbookFile(url: url)
        try Self.prepare(file, countries: countries)
        try LogbookFile.protect(url)
    }

    // MARK: The file

    /// What a contact's row holds beside its record, to search and sort by.
    private static let searched = ["callsign", "utc", "band", "freq_hz", "mode", "mode_group", "country", "entity_prefix",
                                   "continent", "state", "cq_zone", "itu_zone", "grid", "my_park", "park", "my_summit",
                                   "summit", "contest_id", "confirmed", "search_text"]

    private static func contactsTable(_ name: String) -> String {
        "CREATE TABLE \(name)(id INTEGER PRIMARY KEY, uid TEXT NOT NULL UNIQUE, rev INTEGER NOT NULL, deleted_at INTEGER, "
            + searched.joined(separator: ", ") + ", adif BLOB NOT NULL)"
    }

    /// Indexes keep their names when a table is renamed, so each copy's get their own.
    private static func contactIndexes(_ table: String, number: Int64) -> [String] {
        [("time", "deleted_at, utc DESC, id DESC"), ("call", "callsign, utc"), ("worked", "country, band, mode_group, confirmed")]
            .map { "CREATE INDEX contacts_\($0.0)_\(number) ON \(table)(\($0.1))" }
    }

    /// The country file and the rules that ``searchedValues`` works places out by.
    private static func placesVersion(_ countries: CallsignCountry) -> String { countries.version + " rules 2" }

    /// Contacts that this device had and the Core's log has not, until the
    /// operator adds them or leaves them out (`left_out` numbers the press).
    private static let onlyHereTable = "CREATE TABLE IF NOT EXISTS only_here(uid TEXT PRIMARY KEY, callsign TEXT NOT NULL, "
        + "utc INTEGER NOT NULL, band TEXT, mode TEXT, adif BLOB NOT NULL, left_out INTEGER NOT NULL DEFAULT 0)"

    private static func prepare(_ file: LogbookFile, countries: CallsignCountry) throws {
        let found = try file.int("PRAGMA user_version") ?? 0
        guard found <= layout else {
            throw LogbookFileError.newerApp
        }
        guard found == 0 else {
            // A copy that a lost connection cut short.
            try file.run("DROP TABLE IF EXISTS incoming")
            try file.run(onlyHereTable)
            // The places were worked out with another country file or by other rules: copy the log again.
            if try file.text("SELECT value FROM meta WHERE key='countries'") != placesVersion(countries), !countries.isEmpty {
                try file.run("DELETE FROM meta WHERE key IN ('core_seq','core_op')")
            }
            return
        }
        try file.atOnce {
            var statements = [contactsTable("contacts")] + contactIndexes("contacts", number: 0)
            statements += [
                "CREATE TABLE history(seq INTEGER PRIMARY KEY, uid TEXT NOT NULL, rev INTEGER NOT NULL, action TEXT NOT NULL, "
                    + "fields TEXT NOT NULL, made_at INTEGER NOT NULL, device TEXT, source TEXT NOT NULL, "
                    + "group_id TEXT NOT NULL, op_id TEXT NOT NULL, undoes TEXT, title TEXT)",
                "CREATE INDEX history_contact ON history(uid, seq)",
                "CREATE INDEX history_group ON history(group_id, seq)",
                "CREATE INDEX history_op ON history(op_id)",
                "CREATE INDEX history_undoes ON history(undoes) WHERE undoes IS NOT NULL",
                "CREATE TABLE saved(op_id TEXT PRIMARY KEY) WITHOUT ROWID",
                "CREATE TABLE meta(key TEXT PRIMARY KEY, value TEXT NOT NULL) WITHOUT ROWID",
                "CREATE TABLE questions(id TEXT PRIMARY KEY, place INTEGER NOT NULL, body TEXT NOT NULL)",
                "CREATE TABLE question_contacts(uid TEXT NOT NULL, question TEXT NOT NULL)",
                "CREATE INDEX question_contact ON question_contacts(uid)",
                // `confirmed`: the Core has it, and its own entries are still to come.
                "CREATE TABLE outbox(id INTEGER PRIMARY KEY AUTOINCREMENT, op_id TEXT NOT NULL UNIQUE, body TEXT NOT NULL, "
                    + "saved_at INTEGER NOT NULL, offline INTEGER NOT NULL DEFAULT 0, confirmed INTEGER NOT NULL DEFAULT 0)",
                "CREATE TABLE outbox_contacts(outbox_id INTEGER NOT NULL, uid TEXT NOT NULL, PRIMARY KEY(uid, outbox_id)) "
                    + "WITHOUT ROWID",
                "CREATE INDEX outbox_contact ON outbox_contacts(outbox_id)",
                // No adif: the Core does not have the contact.
                "CREATE TABLE core_state(uid TEXT PRIMARY KEY, rev INTEGER NOT NULL, deleted_at INTEGER, adif BLOB)",
                onlyHereTable,
                "PRAGMA user_version=\(layout)",
            ]
            for statement in statements {
                try file.run(statement)
            }
            try file.run("INSERT INTO meta VALUES('countries',?)", [.text(placesVersion(countries))])
        }
    }

    private func meta(_ key: String) throws -> String? {
        try file.text("SELECT value FROM meta WHERE key=?", [.text(key)])
    }

    private func setMeta(_ key: String, _ value: String) throws {
        try file.run("INSERT OR REPLACE INTO meta VALUES(?,?)", [.text(key), .text(value)])
    }

    // MARK: One contact

    /// A contact without what is worked out from its record.
    private struct Stored: Equatable {
        var revision: Int64
        var deletedAt: Int64?
        var record: AdifRecord
    }

    private func stored(_ uid: UUID, in table: String = "contacts") throws -> Stored? {
        var out: Stored?
        try file.run("SELECT rev,deleted_at,adif FROM \(table) WHERE uid=?", [.uid(uid)]) { row in
            if let bytes = row.bytes(2) {
                out = Stored(revision: row.int(0) ?? 0, deletedAt: row.int(1), record: AdifRecord(bytes: bytes))
            }
        }
        return out
    }

    /// Writes a contact as it is now, or takes it out of the log when nil.
    private func write(_ uid: UUID, _ state: Stored?) throws {
        guard let state else {
            try file.run("DELETE FROM contacts WHERE uid=?", [.uid(uid)])
            return
        }
        if try file.int("SELECT id FROM contacts WHERE uid=?", [.uid(uid)]) == nil {
            try insert(uid, state, id: nil, into: "contacts")
        } else {
            let columns = (["rev", "deleted_at"] + Self.searched + ["adif"]).map { $0 + "=?" }.joined(separator: ",")
            try file.run("UPDATE contacts SET \(columns) WHERE uid=?",
                         [.int(state.revision), .optional(state.deletedAt)] + searchedValues(state.record)
                            + [.bytes(state.record.bytes), .uid(uid)])
        }
    }

    private func insert(_ uid: UUID, _ state: Stored, id: Int64?, into table: String) throws {
        let marks = Array(repeating: "?", count: Self.searched.count + 5).joined(separator: ",")
        try file.run("INSERT INTO \(table) VALUES(\(marks))",
                     [.optional(id), .uid(uid), .int(state.revision), .optional(state.deletedAt)]
                        + searchedValues(state.record) + [.bytes(state.record.bytes)])
    }

    /// In the order of ``searched``.
    private func searchedValues(_ record: AdifRecord) -> [LogbookValue] {
        let place = countries.place(for: record)
        func coded(_ name: String) -> String { record[name].trimmingCharacters(in: .whitespacesAndNewlines).uppercased() }
        func zone(_ zone: Int) -> LogbookValue { zone > 0 ? .int(zone) : .none }
        func confirms(_ name: String) -> Bool { ["Y", "V"].contains(coded(name)) }
        let grid = LogText.grid(record["GRIDSQUARE"])
        // No word holds a line break, so none is found across two details.
        let text = [record["CALL"], record["NAME"], record["QTH"], place.country, record["COUNTRY"], grid, record["COMMENT"]]
            .joined(separator: "\n")
        return [
            .text(coded("CALL")), .int(record.madeAt.map { Int64($0.timeIntervalSince1970) } ?? 0),
            .words(LogText.band(of: record)), .optional(LogText.hertz(of: record)), .words(coded("MODE")),
            .words(LogText.modeGroup(record["MODE"], record["SUBMODE"])),
            .words(place.country), .words(place.prefix), .words(place.continent), .words(CallsignCountry.state(of: record)),
            zone(place.cqZone), zone(place.ituZone), .words(grid),
            .words(coded("MY_POTA_REF")), .words(coded("POTA_REF")), .words(coded("MY_SOTA_REF")), .words(coded("SOTA_REF")),
            .words(coded("CONTEST_ID")),
            // For awards, which QRZ and eQSL do not count toward.
            .int(confirms("LOTW_QSL_RCVD") || confirms("QSL_RCVD") ? 1 : 0),
            .text(LogText.searchable(text)),
        ]
    }

    // MARK: Making a change

    /// Stops a change, and everything saved with it.
    private struct Refused: Error {
        let reason: String
        var contacts: [UUID] = []
    }

    /// What a change makes of a contact, and the entry it leaves in the history.
    private struct Step {
        var state: Stored
        var action: LogAction
        var fields: [String: [String]] = [:]
        var title: String
    }

    /// Nil when the contact already is what is asked.
    private func step(_ change: ContactChange, in set: ChangeSet, on state: Stored?, at: Int64) throws -> Step? {
        func refuse(_ reason: String) -> Refused { Refused(reason: reason, contacts: [change.uid]) }
        var fields: [String: String] = [:]
        for (name, value) in change.fields {
            guard Self.isFieldName(name.uppercased()) else {
                throw refuse("A detail of this contact has a name ADIF does not allow.")
            }
            fields[name.uppercased()] = value
        }
        if change.action == .add {
            // One that is in the log already stays as it is.
            guard state == nil else {
                return nil
            }
            let record = AdifRecord(fields: fields)
            try check(record, change.uid)
            return Step(state: Stored(revision: 1, deletedAt: nil, record: record), action: .add,
                        fields: record.fields.mapValues { ["", $0] }, title: set.title)
        }
        guard let state else {
            throw refuse(Self.missingText)
        }
        if change.action == .delete {
            return state.deletedAt != nil ? nil : changed(state, deleted: true, fields: [:], title: set.title, at: at)
        }
        if set.source == .operator, let country = fields["COUNTRY"] {
            let blank = country.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
            fields[LogContact.countryCorrected] = blank ? "" : "Y"
        }
        var title = set.title
        if change.action == .edit, state.deletedAt != nil {
            if fields.isEmpty {
                return nil
            }
            // Nothing changes a contact in Deleted, so its revision is the delete's.
            guard change.base < state.revision else {
                throw refuse("\(state.record["CALL"]) is in Deleted. Restore it before changing it.")
            }
            title = Self.restoredText
        }
        let step = changed(state, deleted: false, fields: fields, title: title, at: at)
        if let step, !step.fields.isEmpty {
            try check(step.state.record, change.uid)
        }
        return step
    }

    private func check(_ record: AdifRecord, _ uid: UUID) throws {
        guard record.isComplete else {
            throw Refused(reason: Self.incompleteText, contacts: [uid])
        }
        guard record.bytes.count <= Self.mostRecordBytes else {
            throw Refused(reason: Self.tooLargeText, contacts: [uid])
        }
    }

    private func changed(_ state: Stored, deleted: Bool, fields: [String: String], title: String, at: Int64) -> Step? {
        let differing = fields.filter { state.record[$0.key] != $0.value }
        let wasDeleted = state.deletedAt != nil
        guard !differing.isEmpty || deleted != wasDeleted else {
            return nil
        }
        let next = Stored(revision: state.revision + 1, deletedAt: deleted ? state.deletedAt ?? at : nil,
                          record: differing.isEmpty ? state.record : state.record.setting(differing))
        return Step(state: next, action: deleted == wasDeleted ? .edit : deleted ? .delete : .restore,
                    fields: Dictionary(uniqueKeysWithValues: differing.map { ($0.key, [state.record[$0.key], $0.value]) }),
                    title: title)
    }

    /// Letters, digits and signs of ASCII without the ones a tag is made of.
    private static func isFieldName(_ name: String) -> Bool {
        !name.isEmpty && name != "EOR" && name != "EOH" && name.first != " " && name.last != " "
            && name.utf8.allSatisfy { (32...126).contains($0) && !"<>:,{}".utf8.contains($0) }
    }

    /// The step that puts one contact back to before a group of changes; nil
    /// when the group did nothing to it, or the contact already is that.
    private func stepBack(_ group: UUID, of uid: UUID, on state: Stored, title: String, at: Int64) throws -> Step? {
        var first: LogAction?
        var before: [String: String] = [:]
        var noted = false
        try file.run("SELECT action,fields FROM history WHERE group_id=? AND uid=? ORDER BY seq", [.uid(group), .uid(uid)]) { row in
            let fields = Self.fields(row.text(1))
            let action = LogAction(rawValue: row.text(0) ?? "") ?? .edit
            if action == .edit, fields.isEmpty {
                noted = true
                return
            }
            first = first ?? action
            for (name, values) in fields where before[name] == nil {
                before[name] = values.first ?? ""
            }
        }
        guard let first else {
            // An answer that changed no contact is a note, and so is undoing it.
            return noted ? Step(state: state, action: .edit, title: title) : nil
        }
        // One that was added goes to Deleted as it is.
        return changed(state, deleted: first == .add || first == .restore, fields: first == .add ? [:] : before,
                       title: title, at: at)
    }

    private static func fields(_ text: String?) -> [String: [String]] {
        (try? JSONDecoder().decode([String: [String]].self, from: Data((text ?? "").utf8))) ?? [:]
    }

    private static func titleOfUndo(_ title: String) -> String {
        if title.isEmpty {
            return "Undid a change"
        }
        if title.hasPrefix("Undid: ") {
            return "Redid: " + title.dropFirst(7)
        }
        return "Undid: " + (title.hasPrefix("Redid: ") ? String(title.dropFirst(7)) : title)
    }

    private static let isNote = "(action='edit' AND fields='{}')"

    private func record(_ step: Step, _ uid: UUID, in set: ChangeSet, op: UUID, at: Int64) throws {
        let seq = max(Self.ownSeq, try file.int("SELECT max(seq) FROM history") ?? 0) + 1
        try file.run("INSERT INTO history VALUES(?,?,?,?,?,?,?,?,?,?,?,?)", [
            .int(seq), .uid(uid), .int(step.state.revision), .text(step.action.rawValue), .text(try LogWire.encode(step.fields)),
            .int(set.madeAt.map { Int64($0.timeIntervalSince1970) } ?? at), .none, .text(set.source.rawValue),
            .uid(set.group), .uid(op), set.undoes.map { .uid($0) } ?? .none, .words(step.title),
        ])
    }

    // MARK: Saving

    /// Saves changes and puts them in the outbox, all of them or none. A
    /// file that cannot be written throws, and then nothing was saved.
    public func apply(_ set: ChangeSet) throws -> ApplyResult {
        let at = Int64(Date().timeIntervalSince1970)
        do {
            return try file.atOnce {
                if try file.int("SELECT 1 FROM saved WHERE op_id=?1 UNION ALL SELECT 1 FROM history WHERE op_id=?1 LIMIT 1",
                                [.uid(set.id)]) != nil {
                    return ApplyResult(.alreadyApplied)
                }
                try checkGroup(set)
                if let group = set.undoes {
                    try undo(group, with: set, at: at)
                } else {
                    try make(set, at: at)
                }
                try file.run("INSERT INTO saved VALUES(?)", [.uid(set.id)])
                return ApplyResult(.applied)
            }
        } catch let refused as Refused {
            return ApplyResult(.refused, reason: refused.reason, blocking: refused.contacts)
        }
    }

    /// An undo is one set, and a group that was undone is closed: otherwise
    /// what Undo reverses would not be the whole group.
    private func checkGroup(_ set: ChangeSet) throws {
        var used = false, undoing = false, others = false
        try file.run("SELECT DISTINCT undoes IS NOT NULL,source FROM history WHERE group_id=?", [.uid(set.group)]) { row in
            used = true
            undoing = undoing || row.int(0) == 1
            others = others || row.text(1) != set.source.rawValue
        }
        if try undoing || (used && set.undoes != nil) || isUndone(set.group) {
            throw Refused(reason: "This belongs to a change that was undone, so nothing more can be added to it.")
        }
        if others {
            throw Refused(reason: "This belongs to a change that was made elsewhere, so nothing can be added to it.")
        }
    }

    private func make(_ set: ChangeSet, at: Int64) throws {
        var queued: [ContactChange] = []
        for change in set.changes {
            let before = try stored(change.uid)
            guard let step = try step(change, in: set, on: before, at: at) else {
                continue
            }
            let core = try keepCoreState(change.uid, before)
            try write(change.uid, step.state)
            try record(step, change.uid, in: set, op: set.id, at: at)
            // The Core counts revisions without the changes that wait here.
            var sent = change
            sent.base = change.action == .add ? 0 : min(change.base, core)
            queued.append(sent)
        }
        try queue(queued, of: set, at: at)
    }

    /// Keeps what the Core has of a contact before it is first changed here.
    /// Returns the Core's revision.
    private func keepCoreState(_ uid: UUID, _ state: Stored?) throws -> Int64 {
        if let revision = try file.int("SELECT rev FROM core_state WHERE uid=?", [.uid(uid)]) {
            return revision
        }
        try setCoreState(uid, state)
        return state?.revision ?? 0
    }

    private func setCoreState(_ uid: UUID, _ state: Stored?) throws {
        try file.run("INSERT OR REPLACE INTO core_state VALUES(?,?,?,?)",
                     [.uid(uid), .int(state?.revision ?? 0), .optional(state?.deletedAt), state.map { .bytes($0.record.bytes) } ?? .none])
    }

    /// The Core takes only so much at once. What is over that goes in
    /// further sets of the same group, so Undo still reverses all of it.
    private func queue(_ changes: [ContactChange], of set: ChangeSet, at: Int64) throws {
        let made = Date(timeIntervalSince1970: Double(at))
        var part: [ContactChange] = [], bytes = 0, parts = 0
        func sendPart() throws {
            guard !part.isEmpty else {
                return
            }
            let id = parts == 0 ? set.id : LogIdentity.named(Data(String(parts).utf8), in: set.id)
            try send(LogWire.Change(set, id: id, changes: part, at: made), id: id, contacts: part.map(\.uid), at: at)
            (part, bytes, parts) = ([], 0, parts + 1)
        }
        for change in changes {
            let size = try LogWire.encode(LogWire.Change(set, id: set.id, changes: [change], at: made)).utf8.count
            guard size <= LogWire.mostBytes - 16 * 1024 else {
                throw Refused(reason: Self.tooLargeText, contacts: [change.uid])
            }
            if part.count == LogWire.mostContacts || bytes + size > Self.mostSetBytes {
                try sendPart()
            }
            part.append(change)
            bytes += size
        }
        try sendPart()
    }

    private func send(_ change: LogWire.Change, id: UUID, contacts: [UUID], at: Int64) throws {
        try file.run("INSERT INTO outbox(op_id,body,saved_at) VALUES(?,?,?)", [.uid(id), .text(try LogWire.encode(change)), .int(at)])
        let row = file.lastRow
        for uid in contacts {
            try file.run("INSERT OR IGNORE INTO outbox_contacts VALUES(?,?)", [.int(row), .uid(uid)])
        }
    }

    // MARK: Undo

    /// Whether a group was undone, and that undo was not itself undone.
    private func isUndone(_ group: UUID, seen: Set<UUID> = []) throws -> Bool {
        var undoing: [UUID] = []
        try file.run("SELECT DISTINCT group_id FROM history WHERE undoes=? AND group_id<>undoes", [.uid(group)]) { row in
            undoing += [row.uid(0)].compactMap { $0 }
        }
        // An undo is always newer than what it reverses, so this ends. In a
        // spoiled file one may lead back to itself: it is not followed twice.
        let seen = seen.union([group])
        return try undoing.contains { try !seen.contains($0) && !isUndone($0, seen: seen) }
    }

    private func undo(_ group: UUID, with set: ChangeSet, at: Int64) throws {
        if try isUndone(group) {
            throw Refused(reason: "This was already undone.")
        }
        var contacts: [UUID] = [], known: Set<UUID> = [], title: String?
        try file.run("SELECT uid,title FROM history WHERE group_id=? ORDER BY seq", [.uid(group)]) { row in
            title = title ?? row.text(1) ?? ""
            if let uid = row.uid(0), known.insert(uid).inserted {
                contacts.append(uid)
            }
        }
        guard let title, !contacts.isEmpty else {
            throw Refused(reason: "There is nothing to undo.")
        }
        let blocking = try contacts.filter { try isChangedAfter(group, $0) }
        if let first = blocking.first {
            let call = try stored(first)?.record["CALL"] ?? "A contact"
            let others = blocking.count - 1
            throw Refused(reason: others == 0 ? "\(call) was changed after this. Undo that change first."
                : "\(call) and \(others) \(others == 1 ? "other" : "others") were changed after this. Undo those changes first.",
                contacts: blocking)
        }
        var undoing = set
        undoing.title = Self.titleOfUndo(title)
        for uid in contacts {
            guard let before = try stored(uid) else {
                throw Refused(reason: Self.missingText, contacts: [uid])
            }
            guard let step = try stepBack(group, of: uid, on: before, title: undoing.title, at: at) else {
                continue
            }
            _ = try keepCoreState(uid, before)
            try write(uid, step.state)
            try record(step, uid, in: undoing, op: set.id, at: at)
        }
        // The Core works out for itself what an undo changes.
        try send(LogWire.Change(undoing, id: set.id, changes: [], at: Date(timeIntervalSince1970: Double(at))),
                 id: set.id, contacts: contacts, at: at)
    }

    /// Whether something else changed the contact after a group did, and still counts.
    private func isChangedAfter(_ group: UUID, _ uid: UUID) throws -> Bool {
        guard let first = try file.int("SELECT min(seq) FROM history WHERE group_id=? AND uid=? AND NOT \(Self.isNote)",
                                       [.uid(group), .uid(uid)]) else {
            return false
        }
        var later: [(group: UUID, undoes: UUID?)] = []
        try file.run("SELECT DISTINCT group_id,undoes FROM history WHERE uid=? AND seq>? AND group_id<>? AND NOT \(Self.isNote)",
                     [.uid(uid), .int(first), .uid(group)]) { row in
            if let id = row.uid(0) {
                later.append((id, row.uid(1)))
            }
        }
        for change in later where try !isUndone(change.group) {
            // Undoing something that also came later left the contact as this group did.
            if let undone = change.undoes,
               try file.int("SELECT min(seq) FROM history WHERE uid=? AND group_id=?", [.uid(uid), .uid(undone)]) ?? 0 > first {
                continue
            }
            return true
        }
        return false
    }

    // MARK: The Core's side

    /// What came of an answer from the Core.
    public struct Received: Equatable, Sendable {
        /// This copy cannot be continued from: copy the whole log again.
        public var needsCopy = false
        /// The Core could not save something now. It still waits.
        public var failed = false
        /// What the Core did not do, for the operator.
        public var notices: [String] = []
    }

    public var needsCopy: Bool {
        get throws { try meta("core_seq") == nil }
    }

    /// The log this is a copy of, and how far it has the Core's changes.
    public func place() throws -> (book: String, seq: Int64)? {
        guard let book = try meta("book"), let seq = try meta("core_seq").flatMap(Int64.init) else {
            return nil
        }
        return (book, seq)
    }

    /// How many contacts have changes the Core has not taken yet; an undo counts as one.
    public func outboxCount() throws -> Int { try Self.waiting(in: file) }

    private static func waiting(in file: LogbookFile) throws -> Int {
        Int(try file.int("SELECT sum(CASE WHEN instr(o.body,'\"undoes\":\"\"')=0 THEN 1 ELSE "
            + "max(1,(SELECT count(*) FROM outbox_contacts p WHERE p.outbox_id=o.id)) END) FROM outbox o WHERE o.confirmed=0") ?? 0)
    }

    /// The same for the copy of a Core that is not the chosen one; nil when it cannot be read.
    static func waiting(at url: URL) -> Int? {
        guard FileManager.default.fileExists(atPath: url.path) else {
            return 0
        }
        return try? waiting(in: LogbookFile(reading: url))
    }

    /// Marks what waits now as made without a connection, so that the Core
    /// can ask about a contact two devices logged.
    public func markOffline() throws {
        try file.run("UPDATE outbox SET offline=1 WHERE confirmed=0 AND offline=0")
    }

    /// Changes that wait and cannot be read any more. They are kept, and not sent.
    private var unreadable: [Int64] = []
    private var untold: [String] = []

    /// The words for each change that could not be read since this was last asked.
    public func takeUnreadable() -> [String] {
        defer { untold = [] }
        return untold
    }

    /// The next request, with at most `most` changes; nil until there is a whole copy.
    public func exchangeRequest(most: Int = LogWire.mostContacts) throws -> LogWire.ExchangeRequest? {
        guard let place = try place() else {
            return nil
        }
        let known = unreadable.count
        var changes: [LogWire.Change] = [], contacts = 0, bytes = 0, isFull = false
        let left = unreadable.isEmpty ? "" : " AND id NOT IN (\(unreadable.map(String.init).joined(separator: ",")))"
        try file.run("SELECT body,offline,id FROM outbox WHERE confirmed=0\(left) ORDER BY id LIMIT ?",
                     [.int(min(max(most, 1), LogWire.mostContacts))]) { row in
            guard !isFull else {
                return
            }
            guard let body = row.text(0),
                  var change = try? JSONDecoder().decode(LogWire.Change.self, from: Data(body.utf8)) else {
                unreadable += [row.int(2)].compactMap { $0 }
                return
            }
            contacts += change.contacts.count
            bytes += body.utf8.count
            isFull = !changes.isEmpty && (contacts > LogWire.mostContacts || bytes > Self.mostSentBytes)
            if !isFull {
                change.offline = row.int(1) == 1 ? true : nil
                changes.append(change)
            }
        }
        if unreadable.count > known {
            untold += try unreadable[known...].map { try notice($0, Self.unreadableText) }
            // Again without them: they may have taken the place of others.
            return try exchangeRequest(most: most)
        }
        return LogWire.ExchangeRequest(book: place.book, after: place.seq, last: try lastOp(place), changes: changes)
    }

    /// The Core's name for the last change of it that this copy has. A wrong
    /// one makes the Core give its log another identity for every device, so
    /// it is kept with the log and the number it belongs to, and nothing is
    /// said when either is another now, or when the Core gave it no name.
    private func lastOp(_ place: (book: String, seq: Int64)) throws -> String? {
        let parts = try meta("core_op")?.split(separator: "|", omittingEmptySubsequences: false).map(String.init) ?? []
        return parts.count == 3 && place.seq > 0 && parts[0] == place.book && parts[1] == String(place.seq) ? parts[2] : nil
    }

    private func keepLastOp(_ entry: LogWire.Entry, of book: String) throws {
        if let op = entry.op.flatMap(UUID.init(uuidString:)) {
            try setMeta("core_op", "\(book)|\(entry.seq)|\(op.wireText)")
        } else {
            try file.run("DELETE FROM meta WHERE key='core_op'")
        }
    }

    /// Takes in the Core's answer to a request, all of it or nothing.
    public func receive(_ reply: LogWire.ExchangeReply, to request: LogWire.ExchangeRequest) throws -> Received {
        var last = request.after
        for entry in reply.changes {
            last += 1
            guard entry.seq == last else {
                return Received(needsCopy: true)
            }
        }
        guard reply.book == request.book, reply.more || last == reply.head else {
            return Received(needsCopy: true)
        }
        struct Gap: Error {}
        do {
            return try file.atOnce {
                guard let place = try place(), place.book == request.book, place.seq == request.after else {
                    // Another answer came first.
                    return Received()
                }
                var core: [UUID: Stored?] = [:]
                for entry in reply.changes {
                    guard let uid = UUID(uuidString: entry.uid), let action = LogAction(rawValue: entry.action) else {
                        throw Gap()
                    }
                    try keep(entry, uid)
                    let state = try core[uid] ?? coreState(uid)
                    // A whole copy can be newer than the changes that follow it.
                    if let state, entry.rev <= state.revision {
                        core[uid] = .some(state)
                        continue
                    }
                    guard let next = Self.follow(entry, action, state) else {
                        throw Gap()
                    }
                    core[uid] = .some(next)
                }
                var received = Received()
                for uid in try settle(reply, &received) where core[uid] == nil {
                    core[uid] = .some(try coreState(uid))
                }
                for (uid, state) in core {
                    try rebuild(uid, from: state)
                }
                if let questions = reply.questions {
                    try replaceQuestions(questions)
                }
                try setMeta("core_seq", String(last))
                if let entry = reply.changes.last {
                    try keepLastOp(entry, of: place.book)
                }
                return received
            }
        } catch is Gap {
            return Received(needsCopy: true)
        }
    }

    /// What the Core has of a contact, without what waits here.
    private func coreState(_ uid: UUID) throws -> Stored? {
        try file.int("SELECT 1 FROM core_state WHERE uid=?", [.uid(uid)]) == nil ? stored(uid) : stored(uid, in: "core_state")
    }

    private func keep(_ entry: LogWire.Entry, _ uid: UUID) throws {
        let made = (entry.at.flatMap(LogTime.date) ?? entry.received.flatMap(LogTime.date)).map { Int64($0.timeIntervalSince1970) }
        let op = entry.op.flatMap(UUID.init(uuidString:))
        let group = entry.group.flatMap(UUID.init(uuidString:)) ?? op ?? uid
        try file.run("INSERT OR REPLACE INTO history VALUES(?,?,?,?,?,?,?,?,?,?,?,?)", [
            .int(entry.seq), .uid(uid), .int(entry.rev), .text(entry.action), .text(try LogWire.encode(entry.fields)),
            .int(made ?? 0), .words(entry.device ?? ""), .text(entry.source ?? LogSource.operator.rawValue),
            .uid(group), .uid(op ?? group), entry.undoes.flatMap(UUID.init(uuidString:)).map { .uid($0) } ?? .none,
            .words(entry.title ?? ""),
        ])
    }

    /// The contact after one of the Core's entries, or nil when one before it is missing.
    private static func follow(_ entry: LogWire.Entry, _ action: LogAction, _ state: Stored?) -> Stored? {
        let after = entry.fields.mapValues { $0.count > 1 ? $0[1] : "" }
        guard var next = state else {
            return action == .add ? Stored(revision: entry.rev, deletedAt: nil, record: AdifRecord(fields: after)) : nil
        }
        guard entry.rev == next.revision + 1 else {
            return nil
        }
        next.revision = entry.rev
        next.record = next.record.setting(after)
        switch action {
        case .delete:
            let at = (entry.received ?? entry.at).flatMap(LogTime.date) ?? Date()
            next.deletedAt = Int64(at.timeIntervalSince1970)
        case .add, .restore: next.deletedAt = nil
        case .edit: break
        }
        return next
    }

    /// Reads what the Core did with what was sent. Returns the contacts
    /// that have one change less waiting.
    private func settle(_ reply: LogWire.ExchangeReply, _ received: inout Received) throws -> Set<UUID> {
        var gone: [Int64] = []
        for result in reply.results {
            guard let op = UUID(uuidString: result.op),
                  let row = try file.int("SELECT id FROM outbox WHERE op_id=?", [.uid(op)]) else {
                continue
            }
            switch result.status {
            case "applied", "already", "kept":
                try file.run("UPDATE outbox SET confirmed=1 WHERE id=?", [.int(row)])
                if result.status == "kept" {
                    received.notices.append(try notice(row, result.reason ?? ""))
                }
            case "refused":
                received.notices.append(try notice(row, result.reason ?? ""))
                try keepRefused(row)
                try file.run("DELETE FROM saved WHERE op_id=?", [.uid(op)])
                gone.append(row)
            default:
                received.failed = true
            }
        }
        // The Core's own entries for what it did have all arrived.
        if !reply.more {
            try file.run("SELECT id FROM outbox WHERE confirmed=1") { row in gone += [row.int(0)].compactMap { $0 } }
        }
        return try remove(gone)
    }

    private func remove(_ rows: [Int64]) throws -> Set<UUID> {
        var contacts: Set<UUID> = []
        for row in rows {
            try file.run("SELECT uid FROM outbox_contacts WHERE outbox_id=?", [.int(row)]) { found in
                if let uid = found.uid(0) {
                    contacts.insert(uid)
                }
            }
            try file.run("DELETE FROM outbox_contacts WHERE outbox_id=?", [.int(row)])
            try file.run("DELETE FROM outbox WHERE id=?", [.int(row)])
        }
        return contacts
    }

    /// `K1ABC: ` and the Core's reason.
    private func notice(_ row: Int64, _ reason: String) throws -> String {
        var calls: [String] = []
        try file.run("SELECT c.callsign FROM outbox_contacts o JOIN contacts c ON c.uid=o.uid WHERE o.outbox_id=? ORDER BY c.id",
                     [.int(row)]) { calls.append($0.text(0) ?? "") }
        let what = calls.isEmpty ? "A change" : calls.count == 1 ? calls[0] : "\(calls[0]) and \(calls.count - 1) more"
        return "\(what): \(reason)"
    }

    /// Makes a contact what the Core says it is, then makes what still
    /// waits for it again, in order.
    private func rebuild(_ uid: UUID, from core: Stored?) throws {
        try file.run("DELETE FROM history WHERE uid=? AND seq>?", [.uid(uid), .int(Self.ownSeq)])
        var waiting: [(body: String, at: Int64)] = []
        try file.run("SELECT o.body,o.saved_at FROM outbox_contacts c JOIN outbox o ON o.id=c.outbox_id WHERE c.uid=? ORDER BY o.id",
                     [.uid(uid)]) { row in
            waiting.append((row.text(0) ?? "", row.int(1) ?? 0))
        }
        guard !waiting.isEmpty else {
            try file.run("DELETE FROM core_state WHERE uid=?", [.uid(uid)])
            try write(uid, core)
            return
        }
        try setCoreState(uid, core)
        var state = core
        for one in waiting {
            guard let set = try JSONDecoder().decode(LogWire.Change.self, from: Data(one.body.utf8)).set,
                  // The Core may have made it already, and is only still to say so.
                  try file.int("SELECT 1 FROM history WHERE uid=? AND op_id=? AND seq<? LIMIT 1",
                               [.uid(uid), .uid(set.id), .int(Self.ownSeq)]) == nil else {
                continue
            }
            var steps: [ContactChange?] = set.changes.filter { $0.uid == uid }
            if set.undoes != nil {
                steps = [nil]
            }
            for change in steps {
                var made: Step?
                if let change {
                    do {
                        made = try step(change, in: set, on: state, at: one.at)
                    } catch is Refused {
                        // As the Core will refuse it when it gets there, with its reason.
                        continue
                    }
                } else if let group = set.undoes, let state {
                    made = try stepBack(group, of: uid, on: state, title: set.title, at: one.at)
                }
                if let made {
                    state = made.state
                    try record(made, uid, in: set, op: set.id, at: one.at)
                }
            }
        }
        try write(uid, state)
    }

    /// Takes a change back that the Core cannot take, even by itself.
    /// Returns the words for the operator.
    public func refuse(_ op: String, reason: String) throws -> [String] {
        try file.atOnce {
            guard let row = try file.int("SELECT id FROM outbox WHERE op_id=?", [.text(op)]) else {
                return []
            }
            let words = try notice(row, reason)
            try keepRefused(row)
            try file.run("DELETE FROM saved WHERE op_id=?", [.text(op)])
            for uid in try remove([row]) {
                try rebuild(uid, from: coreState(uid))
            }
            return [words]
        }
    }

    // MARK: The whole log again

    private struct Incoming {
        let book: String
        let head: Int64
        let number: Int64
        var isWhole = false
    }

    private var incoming: Incoming?

    /// The whole log is here, and only taking it into use is left, as when that failed before.
    public var hasWholeLog: Bool { incoming?.isWhole == true }

    /// Starts a new copy beside the one in use, which stays until ``finishCopy()``.
    public func startCopy() throws {
        incoming = nil
        try file.run("DROP TABLE IF EXISTS incoming")
    }

    /// Adds one page. Throws when the page is of another log than the first.
    public func add(_ page: LogWire.SnapshotReply) throws {
        try file.atOnce {
            if incoming == nil {
                let number = (try meta("copies").flatMap(Int64.init) ?? 0) + 1
                try setMeta("copies", String(number))
                try file.run(Self.contactsTable("incoming"))
                for statement in Self.contactIndexes("incoming", number: number) {
                    try file.run(statement)
                }
                // Changes made while the log is being sent come after its first page.
                incoming = Incoming(book: page.book, head: page.head, number: number)
            }
            guard incoming?.book == page.book else {
                throw LogWire.Refusal(error: "The Core's logbook changed while it was being copied.")
            }
            for row in page.rows {
                guard let uid = UUID(uuidString: row.uid) else {
                    throw LogWire.Refusal(error: "The Core's logbook sent something that cannot be read.")
                }
                let deleted = LogTime.date(row.deleted).map { Int64($0.timeIntervalSince1970) }
                try insert(uid, Stored(revision: row.rev, deletedAt: deleted, record: AdifRecord(bytes: Data(row.adif.utf8))),
                           id: row.n, into: "incoming")
            }
            incoming?.isWhole = page.next == 0
        }
    }

    /// The contacts that a change still on its way to the Core adds.
    private static let onTheirWay = "(SELECT json_extract(j.value,'$.uid') FROM outbox o, json_each(o.body,'$.contacts') j "
        + "WHERE o.confirmed=0 AND json_extract(j.value,'$.action')='add')"

    /// Keeps the old copy in a file of its own when the new one is without
    /// something of it. Returns the file.
    private func keepOld(_ incoming: Incoming, isAnother: Bool) throws -> URL? {
        let alone = Int(try file.int("SELECT count(*) FROM contacts c WHERE \(Self.alone)") ?? 0)
        if alone == 0 {
            // Another log is another one also where only a detail is different.
            guard isAnother, try file.int("SELECT 1 FROM contacts c LEFT JOIN incoming i ON i.uid=c.uid WHERE c.uid NOT IN \(Self.onTheirWay) "
                + "AND (i.uid IS NULL OR i.adif<>c.adif OR i.deleted_at IS NOT c.deleted_at) LIMIT 1") != nil else {
                return nil
            }
        }
        var number = incoming.number, kept: URL
        repeat {
            kept = URL(fileURLWithPath: url.deletingPathExtension().path + "-kept-\(number).sqlite")
            number += 1
        } while FileManager.default.fileExists(atPath: kept.path)
        do {
            try file.run("VACUUM INTO ?", [.text(kept.path)])
            try LogbookFile.protect(kept)
        } catch {
            try? FileManager.default.removeItem(at: kept)
            throw error
        }
        return kept
    }

    /// In the copy in use, and neither in the new one nor on its way to the Core.
    private static let alone = "c.deleted_at IS NULL AND c.uid NOT IN (SELECT uid FROM incoming) AND c.uid NOT IN \(onTheirWay)"

    /// Puts the new copy in the old one's place in one step, with what
    /// waits here made again on top. Returns words for the operator.
    public func finishCopy() throws -> [String] {
        guard let incoming else {
            throw LogbookFileError.failed
        }
        let old = try meta("book")
        // It may be all there is left of that log.
        let kept = try keepOld(incoming, isAnother: old != nil && old != incoming.book)
        do {
            try replace(with: incoming)
        } catch {
            if let kept {
                try? FileManager.default.removeItem(at: kept)
            }
            throw error
        }
        self.incoming = nil
        return kept == nil ? [] : [Self.anotherLogText]
    }

    /// Said once the old copy was kept. How many contacts are only in it is the offer's to say (``onlyHere()``).
    public static let anotherLogText = "The Core has another log now. The copy of the old one was kept on this device."

    private func replace(with incoming: Incoming) throws {
        try file.atOnce {
            try file.run(Self.keepOnlyHere + "FROM contacts c WHERE \(Self.alone)" + Self.keptAlready)
            // What waits here is made again in the order it was logged in.
            var order: [UUID: Int64] = [:]
            try file.run("SELECT uid,id FROM contacts WHERE uid IN (SELECT uid FROM outbox_contacts)") { row in
                if let uid = row.uid(0) {
                    order[uid] = row.int(1)
                }
            }
            try file.run("DROP TABLE contacts")
            try file.run("ALTER TABLE incoming RENAME TO contacts")
            try file.run("DELETE FROM history")
            try replaceQuestions([])
            try file.run("DELETE FROM core_state")
            var done: [Int64] = []
            try file.run("SELECT id FROM outbox WHERE confirmed=1") { row in done += [row.int(0)].compactMap { $0 } }
            _ = try remove(done)
            try setMeta("book", incoming.book)
            try setMeta("core_seq", String(incoming.head))
            // A whole copy does not say what the Core's last change was called.
            try file.run("DELETE FROM meta WHERE key='core_op'")
            try setMeta("countries", Self.placesVersion(countries))
            var waiting: [UUID] = []
            try file.run("SELECT DISTINCT uid FROM outbox_contacts") { row in waiting += [row.uid(0)].compactMap { $0 } }
            for uid in waiting.sorted(by: { order[$0] ?? .max < order[$1] ?? .max }) {
                try rebuild(uid, from: stored(uid))
            }
            try file.run("DELETE FROM only_here WHERE uid IN (SELECT uid FROM contacts)")
        }
    }

    // MARK: Contacts that are only here

    private static let keepOnlyHere = "INSERT INTO only_here(uid,callsign,utc,band,mode,adif) "
        + "SELECT c.uid,coalesce(c.callsign,''),coalesce(c.utc,0),c.band,c.mode,c.adif "
    private static let keptAlready = " ON CONFLICT(uid) DO UPDATE SET callsign=excluded.callsign,utc=excluded.utc,band=excluded.band,"
        + "mode=excluded.mode,adif=excluded.adif,left_out=0"

    /// A contact the Core refused to add stays on this device, to be added again or left out.
    private func keepRefused(_ row: Int64) throws {
        try file.run(Self.keepOnlyHere + "FROM contacts c WHERE c.deleted_at IS NULL AND c.uid IN (SELECT json_extract(j.value,'$.uid') "
            + "FROM outbox o, json_each(o.body,'$.contacts') j WHERE o.id=? AND json_extract(j.value,'$.action')='add')"
            + Self.keptAlready, [.int(row)])
    }

    /// What this device has and the Core's log has not.
    public struct OnlyHere: Equatable, Sendable {
        public var count = 0
        /// Of the first few.
        public var calls: [String] = []

        public init() {}
    }

    /// Not one the log has now, in Deleted or not, by its identity or as the
    /// same callsign, band and mode within two minutes, a blank fitting any.
    private static let isOnlyHere = "o.left_out=0 AND NOT EXISTS(SELECT 1 FROM contacts c WHERE c.uid=o.uid) "
        + "AND NOT EXISTS(SELECT 1 FROM contacts c WHERE c.callsign=o.callsign AND c.utc BETWEEN o.utc-120 AND o.utc+120 "
        + "AND (coalesce(c.band,'')='' OR coalesce(o.band,'')='' OR c.band=o.band COLLATE NOCASE) "
        + "AND (coalesce(c.mode,'')='' OR coalesce(o.mode,'')='' OR c.mode=o.mode COLLATE NOCASE))"

    public func onlyHere(calls most: Int = 6) throws -> OnlyHere {
        var out = OnlyHere()
        // Until the Core's log is here it is not known which these are.
        guard try !needsCopy, try file.int("SELECT 1 FROM only_here WHERE left_out=0 LIMIT 1") != nil else {
            return out
        }
        out.count = Int(try file.int("SELECT count(*) FROM only_here o WHERE \(Self.isOnlyHere)") ?? 0)
        if out.count > 0 {
            try file.run("SELECT o.callsign FROM only_here o WHERE \(Self.isOnlyHere) ORDER BY o.utc,o.uid LIMIT ?", [.int(most)]) {
                out.calls.append($0.text(0) ?? "")
            }
        }
        return out
    }

    /// Adds them to the log as one change, which one Undo takes back.
    public func addOnlyHere(_ title: @Sendable (Int) -> String) throws -> (group: UUID, count: Int, result: ApplyResult) {
        var changes: [ContactChange] = []
        try file.run("SELECT o.uid,o.adif FROM only_here o WHERE \(Self.isOnlyHere) ORDER BY o.utc,o.uid") { row in
            if let uid = row.uid(0), let bytes = row.bytes(1) {
                changes.append(ContactChange(uid: uid, action: .add, fields: AdifRecord(bytes: bytes).fields))
            }
        }
        let set = ChangeSet(title: title(changes.count), source: .import, changes: changes)
        return (set.group, changes.count, try apply(set))
    }

    /// Asks no more about them. They stay in the file, and the number that
    /// comes back brings them back with ``askAgain(_:)``.
    public func leaveOut() throws -> Int64 {
        try file.atOnce {
            let number = (try file.int("SELECT max(left_out) FROM only_here") ?? 0) + 1
            try file.run("UPDATE only_here AS o SET left_out=? WHERE \(Self.isOnlyHere)", [.int(number)])
            return number
        }
    }

    public func askAgain(_ number: Int64) throws {
        try file.run("UPDATE only_here SET left_out=0 WHERE left_out=?", [.int(number)])
    }

    /// What came out of a damaged file.
    public struct Rescued: Equatable, Sendable {
        public var contacts = 0
        /// Changes that had not been sent, and are sent now; nil when they could not be read.
        public var waiting: Int?
    }

    /// Reads what can still be read of a damaged file into this copy, before
    /// the Core's log is copied into it. The damaged file stays as it is.
    public func rescue(from damaged: URL) throws -> Rescued {
        var out = Rescued(), sent: [(op: String, body: String, at: Int64, contacts: [String])] = []
        guard let old = try? LogbookFile(reading: damaged) else {
            return out
        }
        do {
            var rows: [Int64] = []
            try old.run("SELECT id,op_id,body,saved_at FROM outbox WHERE confirmed=0 ORDER BY id") { row in
                if let id = row.int(0), let op = row.text(1), let body = row.text(2) {
                    rows.append(id)
                    sent.append((op, body, row.int(3) ?? 0, []))
                }
            }
            for (index, id) in rows.enumerated() {
                try old.run("SELECT uid FROM outbox_contacts WHERE outbox_id=?", [.int(id)]) { row in
                    sent[index].contacts += [row.text(0)].compactMap { $0 }
                }
            }
            out.waiting = sent.count
        } catch {
            sent = []
        }
        return try file.atOnce {
            var written: (any Error)?
            // Row by row: what comes before a bad page is still good.
            for table in ["only_here WHERE left_out=0", "contacts WHERE deleted_at IS NULL"] {
                try? old.run("SELECT uid,adif FROM \(table)") { row in
                    let record = AdifRecord(bytes: row.bytes(1) ?? Data())
                    guard let uid = row.uid(0), record.isComplete else {
                        return
                    }
                    func coded(_ name: String) -> String { record[name].trimmingCharacters(in: .whitespacesAndNewlines).uppercased() }
                    do {
                        try file.run("INSERT OR REPLACE INTO only_here(uid,callsign,utc,band,mode,adif) VALUES(?,?,?,?,?,?)", [
                            .uid(uid), .text(coded("CALL")), .int(Int64(record.madeAt?.timeIntervalSince1970 ?? 0)),
                            .words(LogText.band(of: record)), .words(coded("MODE")), .bytes(record.bytes)])
                    } catch {
                        written = error
                        throw error
                    }
                    out.contacts += 1
                }
            }
            if let written {
                throw written
            }
            for one in sent {
                try file.run("INSERT OR IGNORE INTO outbox(op_id,body,saved_at,offline) VALUES(?,?,?,1)",
                             [.text(one.op), .text(one.body), .int(one.at)])
                let id = file.lastRow
                for contact in one.contacts {
                    try file.run("INSERT OR IGNORE INTO outbox_contacts VALUES(?,?)", [.int(id), .text(contact)])
                }
                try file.run("INSERT OR IGNORE INTO saved VALUES(?)", [.text(one.op)])
            }
            return out
        }
    }

    // MARK: Questions

    private func replaceQuestions(_ questions: [LogWire.Question]) throws {
        try file.run("DELETE FROM questions")
        try file.run("DELETE FROM question_contacts")
        for (place, question) in questions.enumerated() where question.question != nil {
            try file.run("INSERT OR REPLACE INTO questions VALUES(?,?,?)",
                         [.text(question.id), .int(place), .text(try LogWire.encode(question))])
            for uid in question.contacts {
                try file.run("INSERT INTO question_contacts VALUES(?,?)", [.text(uid), .text(question.id)])
            }
        }
    }

    /// The questions that wait for an answer, in the Core's order.
    public func questions() throws -> [LogQuestion] {
        var out: [LogQuestion] = []
        try file.run("SELECT body FROM questions ORDER BY place") { row in
            let question = try? JSONDecoder().decode(LogWire.Question.self, from: Data((row.text(0) ?? "").utf8))
            out += [question?.question].compactMap { $0 }
        }
        return out
    }

    // MARK: Reading

    private static let shown = "c.uid,c.rev,c.deleted_at,c.adif,c.country,c.entity_prefix,c.continent,c.cq_zone,c.itu_zone,"
        + "c.confirmed,EXISTS(SELECT 1 FROM question_contacts q WHERE q.uid=c.uid),"
        + "EXISTS(SELECT 1 FROM outbox_contacts o JOIN outbox b ON b.id=o.outbox_id WHERE o.uid=c.uid AND b.confirmed=0)"

    private func contacts(_ rest: String, _ values: [LogbookValue]) throws -> [LogContact] {
        var out: [LogContact] = []
        try file.run("SELECT \(Self.shown) FROM contacts c WHERE \(rest)", values) { row in
            guard let uid = row.uid(0), let bytes = row.bytes(3) else {
                return
            }
            let place = LogPlace(country: row.text(4) ?? "", prefix: row.text(5) ?? "", continent: row.text(6) ?? "",
                                 cqZone: Int(row.int(7) ?? 0), ituZone: Int(row.int(8) ?? 0))
            out.append(LogContact(uid: uid, revision: row.int(1) ?? 0, deletedAt: row.date(2), record: AdifRecord(bytes: bytes),
                                  place: place, isConfirmed: row.int(9) == 1, needsYou: row.int(10) == 1,
                                  isWaiting: row.int(11) == 1))
        }
        return out
    }

    public func contact(_ uid: UUID) throws -> LogContact? {
        try contacts("c.uid=?", [.uid(uid)]).first
    }

    /// Everything that happened to a contact since this copy was made, oldest first.
    public func history(of uid: UUID) throws -> [LogChange] {
        var out: [LogChange] = []
        try file.run("SELECT rev,action,fields,made_at,device,source,group_id,undoes,title,seq FROM history WHERE uid=? ORDER BY seq",
                     [.uid(uid)]) { row in
            guard let action = LogAction(rawValue: row.text(1) ?? ""), let group = row.uid(6) else {
                return
            }
            let fields = Self.fields(row.text(2)).mapValues {
                LogChange.Value(before: $0.first ?? "", after: $0.count > 1 ? $0[1] : "")
            }
            out.append(LogChange(uid: uid, revision: row.int(0) ?? 0, action: action, fields: fields,
                                 madeAt: row.date(3) ?? .distantPast, device: row.text(4) ?? "",
                                 source: LogSource(rawValue: row.text(5) ?? "") ?? .operator, group: group,
                                 undoes: row.uid(7), title: row.text(8) ?? "", isWaiting: (row.int(9) ?? 0) > Self.ownSeq))
        }
        return out
    }

    /// The changes made since this copy was, newest first. What was saved as
    /// one is shown as one, in however many parts the Core has it.
    public func groups(offset: Int, limit: Int) throws -> [LogChangeGroup] {
        var out: [LogChangeGroup] = []
        // With one min(), SQLite takes the other columns from that same row.
        try file.run("SELECT group_id,min(seq),count(DISTINCT CASE WHEN NOT \(Self.isNote) THEN uid END),title,device,source,made_at,uid,"
                         + "action,sum(seq>\(Self.ownSeq)),(SELECT callsign FROM contacts c WHERE c.uid=history.uid) "
                         + "FROM history GROUP BY group_id ORDER BY min(seq) DESC LIMIT ? OFFSET ?",
                     [.int(limit), .int(max(0, offset))]) { row in
            guard let id = row.uid(0) else {
                return
            }
            out.append(LogChangeGroup(id: id, title: row.text(3) ?? "", madeAt: row.date(6) ?? .distantPast,
                                      device: row.text(4) ?? "", source: LogSource(rawValue: row.text(5) ?? "") ?? .operator,
                                      contacts: Int(row.int(2) ?? 0), contact: row.uid(7), call: row.text(10),
                                      action: LogAction(rawValue: row.text(8) ?? "") ?? .edit, isUndone: false,
                                      isWaiting: (row.int(9) ?? 0) > 0))
        }
        return try out.map { group in
            guard try isUndone(group.id) else {
                return group
            }
            return LogChangeGroup(id: group.id, title: group.title, madeAt: group.madeAt, device: group.device,
                                  source: group.source, contacts: group.contacts, contact: group.contact, call: group.call,
                                  action: group.action, isUndone: true, isWaiting: group.isWaiting)
        }
    }

    /// Part of a list. A negative `limit` is no limit.
    public func page(_ filter: LogFilter, sort: LogSort = LogSort(), offset: Int, limit: Int) throws -> LogPage {
        let (condition, values) = Self.condition(filter)
        let total = Int(try file.int("SELECT count(*) FROM contacts c WHERE \(condition)", values) ?? 0)
        guard offset < total, limit != 0 else {
            return LogPage(total: total)
        }
        let rows = try contacts("\(condition) ORDER BY \(Self.order(sort)) LIMIT ? OFFSET ?",
                                values + [.int(limit), .int(max(0, offset))])
        return LogPage(rows: rows, total: total)
    }

    // MARK: Reading much of it

    /// Some of the log's contacts in the order they came into it, from after
    /// one place of it. Saving goes between two of these.
    public func part(after place: Int64, most: Int = 1_000) throws -> (contacts: [LogContact], next: Int64?) {
        var last: Int64?, count = 0
        let rows = try contacts("c.id>? AND c.deleted_at IS NULL ORDER BY c.id LIMIT ?", [.int(place), .int(most)])
        try file.run("SELECT max(id),count(*) FROM (SELECT id FROM contacts WHERE id>? AND deleted_at IS NULL ORDER BY id LIMIT ?)",
                     [.int(place), .int(most)]) { (last, count) = ($0.int(0), Int($0.int(1) ?? 0)) }
        return (rows, count == most ? last : nil)
    }

    /// The contacts with a callsign, newest first.
    public func contacts(with call: String) throws -> [LogContact] {
        try contacts("c.callsign=? AND c.deleted_at IS NULL ORDER BY c.utc DESC,c.id DESC", [.text(call)])
    }

    /// The contacts that count for one entry of an award, newest first.
    public func contacts(for award: LogAward, _ key: String, most: Int) throws -> [LogContact] {
        // What a contact counts for is worked out from it. This only passes over those that cannot count.
        let (condition, values): (String, [LogbookValue]) = switch award {
        case .dxcc: ("c.entity_prefix=?", [.text(key)])
        case .states: ("c.state IN (?,?)", [.text(key), .text(key == "MD" ? "DC" : key)])
        case .cqZones: ("c.cq_zone=?", [.int(Int64(key) ?? 0)])
        case .continents: ("c.continent=?", [.text(key)])
        case .grids: ("(substr(c.grid,1,4)=? OR CAST(c.adif AS TEXT) LIKE '%VUCC_GRIDS%')", [.text(key)])
        case .wpx: ("1", [])
        case .iota: ("CAST(c.adif AS TEXT) LIKE '%IOTA%'", [])
        case .counties: ("CAST(c.adif AS TEXT) LIKE '%CNTY%'", [])
        case .parks: ("(c.park IS NOT NULL OR CAST(c.adif AS TEXT) LIKE '%SIG_INFO%')", [])
        case .summits: ("(c.summit IS NOT NULL OR CAST(c.adif AS TEXT) LIKE '%SIG_INFO%')", [])
        }
        struct Enough: Error {}
        var found: [UUID] = []
        do {
            let columns = award == .wpx ? "c.uid,c.callsign" : "c.uid,c.adif,c.entity_prefix,c.continent,c.cq_zone"
            try file.run("SELECT \(columns) FROM contacts c WHERE c.deleted_at IS NULL AND \(condition) ORDER BY c.utc DESC,c.id DESC",
                         values) { row in
                guard found.count < most else {
                    throw Enough()
                }
                guard let uid = row.uid(0) else {
                    return
                }
                if award == .wpx {
                    if LogAwards.prefix(of: row.text(1) ?? "") == key {
                        found.append(uid)
                    }
                    return
                }
                let contact = LogContact(uid: uid, revision: 0, deletedAt: nil, record: AdifRecord(bytes: row.bytes(1) ?? Data()),
                                         place: LogPlace(country: "", prefix: row.text(2) ?? "", continent: row.text(3) ?? "",
                                                         cqZone: Int(row.int(4) ?? 0), ituZone: 0),
                                         isConfirmed: false, needsYou: false, isWaiting: false)
                if award.counts(onBand: contact.band), LogAwards.keys(award, of: contact).contains(key) {
                    found.append(uid)
                }
            }
        } catch is Enough {}
        return try found.compactMap { try contact($0) }
    }

    /// Every contact of a list, by identity alone.
    public func identities(_ filter: LogFilter) throws -> [UUID] {
        let (condition, values) = Self.condition(filter)
        var out: [UUID] = []
        try file.run("SELECT c.uid FROM contacts c WHERE \(condition)", values) { row in out += [row.uid(0)].compactMap { $0 } }
        return out
    }

    /// Those of these contacts that are in the log, newest first, each with its revision.
    public func revisions(of uids: Set<UUID>) throws -> [(uid: UUID, revision: Int64)] {
        var out: [(uid: UUID, revision: Int64)] = []
        try file.run("SELECT uid,rev FROM contacts WHERE deleted_at IS NULL ORDER BY utc DESC,id DESC") { row in
            if let uid = row.uid(0), uids.contains(uid) {
                out.append((uid, row.int(1) ?? 0))
            }
        }
        return out
    }

    private static func condition(_ filter: LogFilter) -> (sql: String, values: [LogbookValue]) {
        var terms = [filter.deleted ? "c.deleted_at IS NOT NULL" : "c.deleted_at IS NULL"]
        var values: [LogbookValue] = []
        func spelled(_ text: String) -> String { text.trimmingCharacters(in: .whitespacesAndNewlines) }
        func any(_ column: String, _ wanted: [String]) {
            guard !wanted.isEmpty else {
                return
            }
            terms.append("c.\(column) IN (\(wanted.map { _ in "?" }.joined(separator: ",")))")
            values += wanted.map { .text($0) }
        }
        any("band", filter.bands.map { spelled($0).lowercased() })
        any("mode_group", filter.modeGroups.map { spelled($0).uppercased() })
        any("country", filter.countries)
        any("continent", filter.continents.map { spelled($0).uppercased() })
        any("state", filter.states.map { spelled($0).uppercased() })
        if !filter.grids.isEmpty {
            // Letters 5, 6, 9 and 10 are kept small, also when only some are given.
            let grids = filter.grids.map(LogText.grid).filter { !$0.isEmpty }
            terms.append(grids.isEmpty ? "0" : "(" + grids.map { _ in "substr(c.grid,1,?)=?" }.joined(separator: " OR ") + ")")
            values += grids.flatMap { [.int($0.count), .text($0)] }
        }
        if let from = filter.from {
            terms.append("c.utc>=?")
            values.append(.int(Int64(from.timeIntervalSince1970.rounded(.up))))
        }
        if let to = filter.to {
            terms.append("c.utc<=?")
            values.append(.int(Int64(to.timeIntervalSince1970.rounded(.down))))
        }
        for (wanted, columns) in [(filter.contestId, ["contest_id"]), (filter.park, ["park", "my_park"]),
                                  (filter.summit, ["summit", "my_summit"])] {
            let reference = spelled(wanted).uppercased()
            if !reference.isEmpty {
                terms.append("(" + columns.map { "c.\($0)=?" }.joined(separator: " OR ") + ")")
                values += columns.map { _ in .text(reference) }
            }
        }
        if let confirmed = filter.confirmed {
            terms.append("c.confirmed=?")
            values.append(.int(confirmed ? 1 : 0))
        }
        if filter.needsYou {
            terms.append("c.uid IN (SELECT uid FROM question_contacts)")
        }
        // Last, so that it is asked only of what the rest leaves.
        for word in LogText.searchable(filter.text).split(whereSeparator: \.isWhitespace) {
            terms.append("instr(c.search_text,?)>0")
            values.append(.text(String(word)))
        }
        return (terms.joined(separator: " AND "), values)
    }

    private static func order(_ sort: LogSort) -> String {
        let way = sort.descending ? "DESC" : "ASC"
        let column = switch sort.column {
        case .time: ""
        case .call: "c.callsign"
        // By wavelength, as 160m belongs beside 80m. The lowest band is first.
        case .band: "-CAST(c.band AS REAL)*CASE WHEN c.band LIKE '%cm' THEN 0.01 WHEN c.band LIKE '%mm' THEN 0.001 ELSE 1 END"
        case .frequency: "c.freq_hz"
        case .mode: "c.mode"
        case .modeGroup: "c.mode_group"
        case .country: "c.country"
        case .continent: "c.continent"
        case .state: "c.state"
        case .cqZone: "c.cq_zone"
        case .ituZone: "c.itu_zone"
        case .grid: "c.grid"
        case .park: "c.park"
        case .myPark: "c.my_park"
        case .summit: "c.summit"
        case .mySummit: "c.my_summit"
        case .contest: "c.contest_id"
        case .confirmed: "c.confirmed"
        case .deleted: "c.deleted_at"
        // The log has no column of its own for these.
        case .name: "adif_field(c.adif,'NAME')"
        case .sent: "CAST(adif_field(c.adif,'RST_SENT') AS INTEGER)"
        case .received: "CAST(adif_field(c.adif,'RST_RCVD') AS INTEGER)"
        }
        return column.isEmpty ? "c.utc \(way),c.id \(way)" : "\(column) \(way) NULLS LAST,c.utc DESC,c.id DESC"
    }

    /// What a contact with a station would be, on a band and in a mode group.
    public func worked(call: String, band: String, modeGroup: String, now: Date) throws -> WorkedStatus {
        var out = WorkedStatus()
        let station = call.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        guard !station.isEmpty else {
            return out
        }
        let onBand = band.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
        let inGroup = modeGroup.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        if let place = countries.place(of: station) {
            out.place = place
            func isMissing(_ term: String, _ values: [LogbookValue]) throws -> Bool {
                try file.int("SELECT 1 FROM contacts WHERE deleted_at IS NULL AND country=? \(term) LIMIT 1",
                             [.text(place.country)] + values) == nil
            }
            if try isMissing("", []) {
                out.newCountry = true
            } else if try !onBand.isEmpty && isMissing("AND band=?", [.text(onBand)]) {
                out.newBand = true
            } else if try !onBand.isEmpty && !inGroup.isEmpty
                        && isMissing("AND band=? AND mode_group=?", [.text(onBand), .text(inGroup)]) {
                out.newMode = true
            } else {
                out.needsConfirmation = try isMissing("AND +confirmed=1", [])
            }
        }
        if !onBand.isEmpty, !inGroup.isEmpty {
            let at = Int64(now.timeIntervalSince1970)
            out.duplicateAt = try file.int(
                "SELECT max(utc) FROM contacts WHERE callsign=? AND +band=? AND +mode_group=? AND +deleted_at IS NULL "
                    + "AND utc BETWEEN ? AND ?",
                [.text(station), .text(onBand), .text(inGroup), .int(at - Self.day), .int(at + Self.clockAhead)])
                .map { Date(timeIntervalSince1970: Double($0)) }
        }
        return out
    }

    // MARK: For tests

    /// Makes the file as full as a full phone would.
    func fillForTest() throws {
        try file.limitToPresentSize()
    }
}
