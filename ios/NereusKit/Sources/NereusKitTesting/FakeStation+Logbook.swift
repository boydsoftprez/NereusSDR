// NereusSDR for iOS: the fake Core's station log: its own small log, the logbook object and logbook.exchange.v2
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkTestSupport
import NereusLink
import NereusModels

/// A Core's log in memory, held to `tests/data/logbook/wire-cases.json` as
/// the real one is. It shares no code with the phone's copy, so the two
/// agreeing in a test means something. Everything in it is invented.
public final class FakeCoreLog: @unchecked Sendable {
    /// Who is asking: the pairing's own id, and its name to show.
    public struct Device: Sendable {
        public let id: String
        public let name: String

        public init(id: String, name: String) {
            self.id = id
            self.name = name
        }
    }

    /// How a service of the Core stands, for the settings that read it.
    public struct Service: Sendable {
        public var state: String
        public var problem: String
        public var signedIn: Bool
        public var canSignIn: Bool
        public var enabled: Bool
        /// Why everything but `state` is refused; nil when it is not.
        public var refusal: String?
        /// Off, as after a sign-in to another account: which contacts it starts with is still to be chosen.
        public var needsStart = false

        public init(state: String = "ok", problem: String = "", signedIn: Bool = true, canSignIn: Bool = true,
                    enabled: Bool = true, refusal: String? = nil) {
            self.state = state
            self.problem = problem
            self.signedIn = signedIn
            self.canSignIn = canSignIn
            self.enabled = enabled
            self.refusal = refusal
        }
    }

    private struct Contact {
        let number: Int
        var revision: Int64
        var deleted: String?
        var fields: [String: String]
    }

    private struct Entry {
        let uid: String
        let revision: Int64
        let action: String
        let fields: [String: [String]]
        let at: String
        let received: String
        let device: Device
        let source: String
        let group: String
        var op: String
        let undoes: String
        let title: String
        let offline: Bool

        var isNote: Bool { action == "edit" && fields.isEmpty }
    }

    private struct Question {
        let id: String
        let contacts: [String]
        let call: String
        let at: String
        var kind = "same-contact"
        /// What the real Core says about one that Wavelog raised.
        var details: [String: Any] = [:]
        var answerGroup: String?
        var answer: String?
    }

    /// What one request changes, all of it or nothing.
    private struct Log {
        var contacts: [String: Contact] = [:]
        var history: [Entry] = []
        var ops: Set<String> = []
        var questions: [Question] = []

        func isUndone(_ group: String) -> Bool {
            Set(history.filter { $0.undoes == group }.map(\.group)).contains { !isUndone($0) }
        }

        func isOpen(_ question: Question) -> Bool {
            (question.answerGroup.map(isUndone) ?? true) && question.contacts.allSatisfy { contacts[$0]?.deleted == nil }
        }
    }

    private struct Refusal: Error {
        let reason: String
    }

    private static let keptTitle = "Kept in the log. Another device had changed it before this delete arrived"
    private static let restoredTitle = "Put back in the log with this change, which was made before the delete was known"

    private let lock = NSLock()
    private var log = Log()
    private var bookId = UUID().wireText
    private var pageRows = 500
    private var replyEntries = 500
    private var mostContacts = 64
    private var failing = 0
    private var lost: (words: String, isNamed: Bool)?
    private var records: [String: [String: String]] = [:]
    private var photos: [String: Data] = [:]
    private var asked: [String] = []
    private var lookupRefusal: String?
    private var services: [String: Service] = [:]
    private var servicesNotRun: Set<String> = []
    private var serviceAsks: [String] = []
    private var texts: [String] = []
    private var lists: [String: [[Any]]] = [:]
    private var placesPage = 500
    private var clusterRefusal: String?
    private var spotted: [String] = []
    private var unanswered: Set<String> = []

    public init() {}

    // MARK: Set by a test

    /// How many rows a page of the whole log has, and how many entries an answer.
    public func setSizes(page: Int = 500, reply: Int = 500, contacts: Int = 64) {
        lock.withLock { (pageRows, replyEntries, mostContacts) = (page, reply, contacts) }
    }

    /// The next `count` changes fail, as when the Core's file cannot be written now.
    public func failNext(_ count: Int = 1) {
        lock.withLock { failing = count }
    }

    /// Requests of this type get no answer, as from a Core still at work on one.
    public func leaveUnanswered(_ type: String) {
        lock.withLock { _ = unanswered.insert(type) }
    }

    func isUnanswered(_ batch: String) -> Bool {
        let request = try? JSONSerialization.jsonObject(with: Data(batch.utf8)) as? [String: Any]
        return lock.withLock { unanswered.contains(request?["type"] as? String ?? "") }
    }

    /// Another log in this one's place, empty.
    public func startAnother() {
        lock.withLock {
            log = Log()
            bookId = UUID().wireText
        }
    }

    /// The log as it is now, to go back to with ``putBack(_:)``.
    public struct Backup: @unchecked Sendable {
        fileprivate let log: Any
    }

    public func backup() -> Backup { lock.withLock { Backup(log: log) } }

    /// An older file takes the log's place, and nobody saw it: the log keeps its identity.
    public func putBack(_ backup: Backup) {
        lock.withLock { log = backup.log as? Log ?? log }
    }

    /// The Core's log is missing or damaged, in these words. It says so and
    /// shares nothing. One that is damaged can still say which log it was.
    public func loseLog(_ words: String, isNamed: Bool = false) {
        lock.withLock { lost = (words, isNamed) }
    }

    /// "Use this backup": the Core has a log again, and it is another one to every device.
    public func use(_ backup: Backup) {
        lock.withLock {
            log = backup.log as? Log ?? log
            bookId = UUID().wireText
            lost = nil
        }
    }

    /// The Core's own copy of its history has no name for its last change, as one made by an older Core.
    public func forgetLastName() {
        lock.withLock {
            if !log.history.isEmpty {
                log.history[log.history.count - 1].op = ""
            }
        }
    }

    public func setStation(_ call: String, _ record: [String: String], photo: Data? = nil) {
        lock.withLock {
            records[call] = record
            photos[call] = photo
        }
    }

    /// QRZ cannot be asked, for this reason; nil and it can again.
    public func refuseLookups(_ reason: String?) {
        lock.withLock { lookupRefusal = reason }
    }

    /// How a service stands; nil when this Core does not run it.
    public func setService(_ id: String, _ service: Service?) {
        lock.withLock {
            services[id] = service
            if service == nil {
                servicesNotRun.insert(id)
            } else {
                servicesNotRun.remove(id)
            }
        }
    }

    /// Raises a question that the real Core raises from Wavelog. A
    /// both-changed one has its `lines`, each with `field`, `ours` and
    /// `theirs`; one about many contacts has `more`, as the Core sends it.
    public func ask(_ kind: LogQuestion.Kind, about contacts: [UUID], lines: [[String: String]] = [],
                    more: [String: Any] = [:]) {
        lock.withLock {
            let call = contacts.first.flatMap { log.contacts[$0.wireText]?.fields["CALL"] } ?? ""
            var details: [String: Any] = kind == .bothChanged ? ["lines": lines, "state": "shown-1"] : ["count": contacts.count]
            details.merge(more) { $1 }
            log.questions.append(Question(id: UUID().wireText, contacts: contacts.map(\.wireText), call: call, at: Self.now(),
                                          kind: kind.rawValue, details: details))
        }
    }

    /// The parks (`pota`) or summits (`sota`) this Core lists, in the order of their references.
    public func setPlaces(_ service: String, _ places: [(reference: String, name: String, latitude: Double, longitude: Double)],
                          page: Int = 500) {
        lock.withLock {
            lists[service] = places.sorted { $0.reference < $1.reference }.map { [$0.reference, $0.name, $0.latitude, $0.longitude] }
            placesPage = page
        }
    }

    /// Why the DX cluster does not take a spot; nil and it does.
    public func refuseSpots(_ reason: String?) {
        lock.withLock { clusterRefusal = reason }
    }

    // MARK: Read by a test

    public var book: String { lock.withLock { bookId } }
    public var head: Int64 { lock.withLock { Int64(log.history.count) } }
    public var openQuestions: Int { lock.withLock { log.questions.filter(log.isOpen).count } }
    /// The types of the requests so far, oldest first.
    public var requests: [String] { lock.withLock { asked } }

    /// What was asked of the services but their state, oldest first, as "wavelog set enabled=false"; never a sign-in's values.
    public var serviceRequests: [String] { lock.withLock { serviceAsks } }

    /// Every request as it was sent, oldest first, to look for what must not be in one.
    public var requestTexts: [String] { lock.withLock { texts } }

    /// The lines the DX cluster got.
    public var spots: [String] { lock.withLock { spotted } }

    /// How a service stands now.
    public func service(_ id: String) -> Service? { lock.withLock { services[id] } }

    /// A contact's details and whether it is in Deleted.
    public func contact(_ uid: UUID) -> (fields: [String: String], deleted: Bool)? {
        lock.withLock { log.contacts[uid.wireText].map { ($0.fields, $0.deleted != nil) } }
    }

    public func titles(of uid: UUID) -> [String] {
        lock.withLock { log.history.filter { $0.uid == uid.wireText }.map(\.title) }
    }

    /// Every value a detail was given, oldest first.
    public func values(_ field: String, of uid: UUID) -> [String] {
        lock.withLock { log.history.filter { $0.uid == uid.wireText }.compactMap { $0.fields[field]?.last } }
    }

    /// The `logbook` object's document.
    public var document: String {
        lock.withLock {
            let isShared = lost?.isNamed ?? true
            var told: [String: Any] = [
                "version": 2, "book": isShared ? bookId : "", "head": isShared ? log.history.count : 0,
                "contacts": isShared ? log.contacts.values.filter { $0.deleted == nil }.count : 0,
                "questions": isShared ? log.questions.filter(log.isOpen).count : 0,
                "services": [["id": "wavelog", "state": "ok", "problem": "", "waiting": 0, "lastOk": ""]],
                "backup": ["problem": ""],
            ]
            told["logProblem"] = lost?.words
            return Self.text(told)
        }
    }

    // MARK: Answering

    /// The answer to the text of one `logbook.exchange.v2`.
    public func answer(_ batch: String, from device: Device) -> String {
        lock.withLock {
            guard let request = try? JSONSerialization.jsonObject(with: Data(batch.utf8)) as? [String: Any],
                  (request["v"] as? Int) == 2, let type = request["type"] as? String else {
                return Self.text(["v": 2, "error": "The Core cannot read this request."])
            }
            asked.append(type)
            texts.append(batch)
            var reply: [String: Any]
            switch type {
            case "snapshot" where lost != nil, "exchange" where lost != nil: reply = ["error": lost?.words ?? ""]
            case "snapshot": reply = snapshot(request)
            case "exchange": reply = exchange(request, device)
            case "lookup": reply = lookup(request)
            case "answer": reply = answering(request, device)
            case "service": reply = service(request)
            case "spot": reply = spot(request)
            case "history": reply = history(request)
            case "send": reply = send(request)
            default: reply = ["error": "This logbook does not know that request."]
            }
            reply["v"] = 2
            if reply["error"] == nil {
                reply["type"] = type
            }
            return Self.text(reply)
        }
    }

    private static func text(_ object: [String: Any]) -> String {
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.sortedKeys, .withoutEscapingSlashes]) else {
            return "{}"
        }
        return String(decoding: data, as: UTF8.self)
    }

    private func snapshot(_ request: [String: Any]) -> [String: Any] {
        guard let after = request["after"] as? Int else {
            return ["error": "The request does not say where to start."]
        }
        let rest = log.contacts.filter { $0.value.number > after }.sorted { $0.value.number < $1.value.number }
        let page = rest.prefix(pageRows)
        let rows: [[String: Any]] = page.map { uid, contact in
            ["n": contact.number, "uid": uid, "rev": contact.revision, "deleted": contact.deleted ?? "",
             "adif": String(decoding: AdifRecord(fields: contact.fields).bytes, as: UTF8.self)]
        }
        return ["book": bookId, "head": log.history.count, "rows": rows,
                "next": rest.count > page.count ? page.last?.value.number ?? 0 : 0]
    }

    private func exchange(_ request: [String: Any], _ device: Device) -> [String: Any] {
        guard let after = request["after"] as? Int, let changes = request["changes"] as? [[String: Any]] else {
            return ["error": "The request does not say where to start."]
        }
        let resync: [String: Any] = ["error": "This copy is of another log.", "resync": true]
        guard request["book"] as? String == bookId else {
            return resync
        }
        // The device is further on than this log, or its last change is not the
        // one here: an older file took the log's place. It is another log now.
        let last = UUID(uuidString: request["last"] as? String ?? "")
        if after > log.history.count || (last != nil && after > 0 && UUID(uuidString: log.history[after - 1].op) != last) {
            bookId = UUID().wireText
            return resync
        }
        guard changes.reduce(0, { $0 + ($1["contacts"] as? [Any] ?? []).count }) <= mostContacts else {
            return ["error": "Too much at once.", "tooLarge": true]
        }
        var results: [[String: Any]] = []
        var stopped = false
        for change in changes {
            let op = change["op"] as? String ?? ""
            if stopped || failing > 0 {
                failing = max(0, failing - (stopped ? 0 : 1))
                stopped = true
                results.append(["op": op, "status": "failed", "reason": "The Core could not save this now."])
                continue
            }
            let before = log
            do {
                let (status, reason) = try apply(change, op, device)
                results.append(["op": op, "status": status, "reason": reason])
            } catch {
                log = before
                results.append(["op": op, "status": "refused", "reason": (error as? Refusal)?.reason ?? "It cannot be read."])
            }
        }
        let entries = log.history.enumerated().dropFirst(after).prefix(replyEntries).map { index, entry -> [String: Any] in
            Self.json(entry, at: index)
        }
        let more = after + entries.count < log.history.count
        var reply: [String: Any] = ["book": bookId, "head": log.history.count, "more": more, "results": results,
                                    "changes": entries]
        if !more {
            reply["questions"] = log.questions.filter(log.isOpen).map {
                ["id": $0.id, "kind": $0.kind, "contacts": $0.contacts, "details": $0.details.merging(["call": $0.call]) { $1 }, "at": $0.at]
                    as [String: Any]
            }
        }
        return reply
    }

    private static func json(_ entry: Entry, at index: Int) -> [String: Any] {
        ["seq": index + 1, "uid": entry.uid, "rev": entry.revision, "action": entry.action, "fields": entry.fields,
         "at": entry.at, "received": entry.received, "device": entry.device.name, "source": entry.source,
         "group": entry.group, "op": entry.op, "undoes": entry.undoes, "title": entry.title]
    }

    /// What happened to one contact, newest first. A computer asks it; the phone has its own copy to read.
    private func history(_ request: [String: Any]) -> [String: Any] {
        guard let uid = (request["uid"] as? String).flatMap(UUID.init(uuidString:)) else {
            return ["error": "The Core cannot read this request."]
        }
        let changes = log.history.enumerated().filter { $0.element.uid == uid.wireText }.reversed()
        return ["ok": true, "changes": changes.map { Self.json($0.element, at: $0.offset) }, "more": false]
    }

    /// Contacts for the logging services, asked by a computer. This Core has none that takes them.
    private func send(_ request: [String: Any]) -> [String: Any] {
        if request["names"] as? Bool == true {
            return ["ok": true, "services": [String]()]
        }
        guard let uids = request["uids"] as? [String], !uids.isEmpty, uids.allSatisfy({ UUID(uuidString: $0) != nil }) else {
            return ["error": "The Core cannot read this request."]
        }
        return ["ok": false, "reason": "No logging service is set up to take contacts."]
    }

    // MARK: Changes

    /// Where and by whom a change is written.
    private struct Writer {
        let device: Device
        let op: String
        let group: String
        var undoes = ""
        var source = "operator"
        var title = ""
        var at = ""
        var offline = false
    }

    private static func now() -> String { LogTime.text(Date()) }

    private func note(_ uid: String, _ revision: Int64, _ action: String, _ fields: [String: [String]], _ writer: Writer,
                      title: String? = nil) {
        let now = Self.now()
        let at = writer.at.isEmpty || writer.at > now ? now : writer.at
        log.history.append(Entry(uid: uid, revision: revision, action: action, fields: fields, at: at, received: now,
                                 device: writer.device, source: writer.source, group: writer.group, op: writer.op,
                                 undoes: writer.undoes, title: title ?? writer.title, offline: writer.offline))
    }

    private func apply(_ change: [String: Any], _ op: String, _ device: Device) throws -> (String, String) {
        if log.ops.contains(op) {
            let kept = log.history.contains { $0.op == op && $0.title == Self.keptTitle }
            return kept ? ("kept", Self.keptTitle) : ("already", "")
        }
        func words(_ name: String) -> String { change[name] as? String ?? "" }
        var writer = Writer(device: device, op: op, group: words("group").isEmpty ? op : words("group"))
        writer.undoes = words("undoes")
        writer.title = words("title")
        writer.at = words("at")
        writer.offline = change["offline"] as? Bool ?? false
        writer.source = change["source"] as? String ?? "operator"
        guard UUID(uuidString: op) != nil, ["operator", "import"].contains(writer.source) else {
            throw Refusal(reason: "This change cannot be read.")
        }
        let same = log.history.filter { $0.group == writer.group }
        guard !same.contains(where: { !$0.undoes.isEmpty }), !log.isUndone(writer.group) else {
            throw Refusal(reason: "This belongs to a change that was undone.")
        }
        guard same.allSatisfy({ $0.device.id == device.id && $0.source == writer.source }) else {
            throw Refusal(reason: "This belongs to a change that was made elsewhere.")
        }
        var kept = false
        if !writer.undoes.isEmpty {
            try undo(writer.undoes, &writer)
        } else {
            for contact in change["contacts"] as? [[String: Any]] ?? [] {
                kept = try apply(contact, writer) || kept
            }
        }
        log.ops.insert(op)
        return kept ? ("kept", Self.keptTitle) : ("applied", "")
    }

    /// Returns whether a delete was not made.
    private func apply(_ change: [String: Any], _ writer: Writer) throws -> Bool {
        guard let uid = change["uid"] as? String, let action = change["action"] as? String,
              var fields = change["fields"] as? [String: String] else {
            throw Refusal(reason: "This change cannot be read.")
        }
        let base = Int64(change["base"] as? Int ?? 0)
        let current = log.contacts[uid]
        switch action {
        case "add":
            guard current == nil else {
                return false
            }
            fields = fields.filter { !$0.value.isEmpty }
            guard fields["CALL"] != nil, fields["QSO_DATE"] != nil, fields["TIME_ON"] != nil else {
                throw Refusal(reason: "A contact needs a callsign and a valid date and time.")
            }
            let number = (log.contacts.values.map(\.number).max() ?? 0) + 1
            log.contacts[uid] = Contact(number: number, revision: 1, deleted: nil, fields: fields)
            note(uid, 1, "add", fields.mapValues { ["", $0] }, writer)
            askIfSame(uid, writer)
        case "delete":
            guard let current else {
                throw Refusal(reason: "That contact is not in this log.")
            }
            guard current.deleted == nil else {
                return false
            }
            let elsewhere = log.history.contains {
                $0.uid == uid && $0.revision > base && ["edit", "restore"].contains($0.action) && !$0.isNote
                    && $0.device.id != writer.device.id
            }
            if elsewhere {
                note(uid, current.revision, "edit", [:], writer, title: Self.keptTitle)
                return true
            }
            write(uid, [:], deleted: true, writer)
        case "edit", "restore":
            guard let current else {
                throw Refusal(reason: "That contact is not in this log.")
            }
            if let country = fields["COUNTRY"], writer.source == "operator" {
                fields["APP_NEREUS_COUNTRY_CORRECTED"] = country.isEmpty ? "" : "Y"
            }
            var writer = writer
            if action == "edit", current.deleted != nil {
                guard base < current.revision else {
                    throw Refusal(reason: "It is in Deleted. Restore it before changing it.")
                }
                writer.title = Self.restoredTitle
            }
            write(uid, fields, deleted: false, writer)
        default:
            throw Refusal(reason: "This change cannot be read.")
        }
        return false
    }

    /// Changes one contact and notes what was different.
    private func write(_ uid: String, _ fields: [String: String], deleted: Bool, _ writer: Writer) {
        guard var contact = log.contacts[uid] else {
            return
        }
        let changed = fields.filter { contact.fields[$0.key] ?? "" != $0.value }
        let wasDeleted = contact.deleted != nil
        guard !changed.isEmpty || deleted != wasDeleted else {
            return
        }
        var values: [String: [String]] = [:]
        for (name, value) in changed {
            values[name] = [contact.fields[name] ?? "", value]
            contact.fields[name] = value.isEmpty ? nil : value
        }
        contact.revision += 1
        contact.deleted = deleted ? contact.deleted ?? Self.now() : nil
        log.contacts[uid] = contact
        note(uid, contact.revision, deleted == wasDeleted ? "edit" : deleted ? "delete" : "restore", values, writer)
    }

    private func undo(_ group: String, _ writer: inout Writer) throws {
        guard !log.isUndone(group) else {
            throw Refusal(reason: "This was already undone.")
        }
        let entries = log.history.enumerated().filter { $0.element.group == group && $0.element.title != Self.keptTitle }
        guard let first = entries.first?.element else {
            throw Refusal(reason: "There is nothing to undo.")
        }
        writer.title = first.title.hasPrefix("Undid: ") ? "Redid: " + first.title.dropFirst(7) : "Undid: " + first.title
        var done: Set<String> = []
        for (_, entry) in entries where done.insert(entry.uid).inserted {
            let mine = entries.filter { $0.element.uid == entry.uid && !$0.element.isNote }
            guard let start = mine.first else {
                note(entry.uid, log.contacts[entry.uid]?.revision ?? 0, "edit", [:], writer)
                continue
            }
            let blocked = log.history.enumerated().contains { index, later in
                guard index > start.offset, later.uid == entry.uid, later.group != group, !later.isNote,
                      !log.isUndone(later.group) else {
                    return false
                }
                let undone = log.history.firstIndex { $0.uid == entry.uid && $0.group == later.undoes }
                return undone.map { $0 <= start.offset } ?? true
            }
            guard !blocked else {
                throw Refusal(reason: "It was changed after this. Undo that change first.")
            }
            let action = start.element.action
            var before: [String: String] = [:]
            if action != "add" {
                for one in mine {
                    before.merge(one.element.fields.mapValues { $0[0] }) { old, _ in old }
                }
            }
            write(entry.uid, before, deleted: action == "add" || action == "restore", writer)
        }
    }

    // MARK: Questions

    private static func time(_ contact: Contact) -> Date? {
        LogTime.adif(date: contact.fields["QSO_DATE"] ?? "", time: contact.fields["TIME_ON"] ?? "")
    }

    /// Two devices may have logged one contact, when one of them had no connection.
    private func askIfSame(_ uid: String, _ writer: Writer) {
        guard let new = log.contacts[uid], let at = Self.time(new), let band = new.fields["BAND"], writer.source != "import" else {
            return
        }
        let group = LogText.modeGroup(new.fields["MODE"] ?? "")
        func apart(_ contact: Contact) -> Double { Self.time(contact).map { abs($0.timeIntervalSince(at)) } ?? .infinity }
        let found = log.contacts.filter { other, contact in
            guard other != uid, contact.deleted == nil, contact.fields["CALL"] == new.fields["CALL"],
                  contact.fields["BAND"] == band, LogText.modeGroup(contact.fields["MODE"] ?? "") == group, !group.isEmpty,
                  apart(contact) <= 600, let added = log.history.first(where: { $0.uid == other && $0.action == "add" }) else {
                return false
            }
            return added.device.id != writer.device.id && added.source == "operator" && (added.offline || writer.offline)
        }.min { apart($0.value) < apart($1.value) }
        if let found {
            log.questions.append(Question(id: UUID().wireText, contacts: [uid, found.key], call: new.fields["CALL"] ?? "",
                                          at: Self.now()))
        }
    }

    private func answering(_ request: [String: Any], _ device: Device) -> [String: Any] {
        func no(_ reason: String) -> [String: Any] { ["ok": false, "reason": reason] }
        let choice = request["choice"] as? String ?? ""
        guard let index = log.questions.firstIndex(where: { $0.id == request["question"] as? String }) else {
            return no("That question is no longer in the log.")
        }
        let question = log.questions[index]
        if let group = question.answerGroup, !log.isUndone(group) {
            return question.answer == choice ? ["ok": true] : no("This question was already answered.")
        }
        if question.kind != LogQuestion.Kind.sameContact.rawValue {
            return answering(index, request, device)
        }
        guard question.contacts.count == 2, log.isOpen(question), let kept = log.contacts[question.contacts[0]], let other = log.contacts[question.contacts[1]] else {
            return no("One of these contacts is no longer in the log.")
        }
        let op = UUID().wireText
        var writer = Writer(device: device, op: op, group: op)
        switch choice {
        case "keepOne":
            writer.title = "Kept one contact with \(question.call)"
            var blanks = other.fields.filter { kept.fields[$0.key] == nil }
            if kept.fields["MODE"] != other.fields["MODE"] {
                blanks["SUBMODE"] = nil
            }
            write(question.contacts[0], blanks, deleted: false, writer)
            write(question.contacts[1], [:], deleted: true, writer)
        case "keepBoth":
            writer.title = "Kept both contacts with \(question.call)"
            for uid in question.contacts {
                note(uid, log.contacts[uid]?.revision ?? 0, "edit", [:], writer)
            }
        default:
            return no("This question cannot be answered like that.")
        }
        log.questions[index].answerGroup = op
        log.questions[index].answer = choice
        return ["ok": true]
    }

    /// The questions from Wavelog, which only it can settle.
    private func answering(_ index: Int, _ request: [String: Any], _ device: Device) -> [String: Any] {
        func no(_ reason: String) -> [String: Any] { ["ok": false, "reason": reason] }
        let question = log.questions[index], choice = request["choice"] as? String ?? "", op = UUID().wireText
        let isRefilled = question.details["refilled"] as? Bool == true
        let isCorrected = isRefilled && question.details["corrected"] as? Bool == true
        var writer = Writer(device: device, op: op, group: op)
        switch (question.kind, choice) {
        case (LogQuestion.Kind.bothChanged.rawValue, "merge"):
            let lines = question.details["lines"] as? [[String: String]] ?? [], picks = request["fields"] as? [String: String] ?? [:]
            if let state = request["state"] as? String, state != question.details["state"] as? String {
                return no("This contact was changed meanwhile. Look at the question again.")
            }
            guard Set(picks.keys) == Set(lines.compactMap { $0["field"] }), picks.values.allSatisfy({ ["ours", "theirs"].contains($0) }) else {
                return no("Choose one of the two for every line.")
            }
            writer.title = "Settled with Wavelog: \(question.call)"
            var fields: [String: String] = [:]
            for line in lines {
                if let field = line["field"], let pick = picks[field] {
                    fields[field] = line[pick] ?? ""
                }
            }
            write(question.contacts[0], fields, deleted: false, writer)
        case (LogQuestion.Kind.goneFromWavelog.rawValue, "deleteHere") where !isRefilled:
            writer.title = "Deleted in Wavelog"
            for uid in question.contacts {
                write(uid, [:], deleted: true, writer)
            }
        case (LogQuestion.Kind.goneFromWavelog.rawValue, "deleteHere"):
            return no("Nothing is deleted for this question. Keep the contacts, and look at both logs again.")
        case (LogQuestion.Kind.goneFromWavelog.rawValue, "useWavelog") where isCorrected:
            writer.title = "Corrected in Wavelog"
            for uid in question.contacts {
                write(uid, ["NAME": "As Wavelog has it"], deleted: false, writer)
            }
        case (LogQuestion.Kind.goneFromWavelog.rawValue, "putBack"), (LogQuestion.Kind.goneFromWavelog.rawValue, "firstLook"):
            guard isRefilled || choice == "putBack" else {
                return no("This question cannot be answered like that.")
            }
            writer.title = isRefilled ? "Kept, to look at both logs again" : "Put back in Wavelog"
            for uid in question.contacts {
                note(uid, log.contacts[uid]?.revision ?? 0, "edit", [:], writer)
            }
        default:
            return no("This question cannot be answered like that.")
        }
        log.questions[index].answerGroup = op
        log.questions[index].answer = choice
        return ["ok": true]
    }

    private func spot(_ request: [String: Any]) -> [String: Any] {
        guard let call = request["call"] as? String, let hertz = request["hz"] as? Int, let comment = request["comment"] as? String,
              request["to"] as? [String] == ["cluster"] else {
            return ["ok": false, "reason": "Choose where to send the spot."]
        }
        if let clusterRefusal {
            return ["ok": true, "results": [["to": "cluster", "ok": false, "text": clusterRefusal]]]
        }
        spotted.append("DX \(hertz / 1000).\(hertz / 100 % 10) \(call) \(comment)")
        return ["ok": true, "results": [["to": "cluster", "ok": true, "text": ""]]]
    }

    // MARK: Services

    /// Parks or summits: a whole country's, page by page.
    private func places(_ service: String, _ what: String, _ request: [String: Any]) -> [String: Any] {
        let all = lists[service] ?? []
        switch what {
        case "state":
            return ["ok": true, "service": service, "state": all.isEmpty ? "off" : "on", "problem": "", "count": all.count]
        case "places":
            guard !all.isEmpty else {
                return ["ok": false, "reason": "The list is being fetched.", "soon": true]
            }
            guard request["country"] as? String == "K" else {
                return ["ok": false, "reason": "The Core does not know that country."]
            }
            let after = request["after"] as? String ?? ""
            let rest = all.filter { ($0[0] as? String ?? "") > after }, page = Array(rest.prefix(placesPage))
            return ["ok": true, "places": page, "next": rest.count > page.count ? page.last?[0] ?? "" : ""]
        default:
            return ["ok": false, "reason": "This Core does not offer that for this service."]
        }
    }

    private func lookup(_ request: [String: Any]) -> [String: Any] {
        let call = request["call"] as? String ?? ""
        if let lookupRefusal {
            return ["ok": false, "signedIn": false, "reason": lookupRefusal, "found": false, "record": [:], "source": "qrz",
                    "problem": lookupRefusal]
        }
        var out: [String: Any] = ["ok": true, "signedIn": true]
        if request["photo"] as? Bool == true {
            out["photo"] = photos[call]?.base64EncodedString() ?? ""
            return out
        }
        out["found"] = records[call] != nil
        out["record"] = records[call] ?? [:]
        out["source"] = "qrz"
        out["problem"] = ""
        return out
    }

    private func service(_ request: [String: Any]) -> [String: Any] {
        let service = request["service"] as? String ?? ""
        let what = request["do"] as? String ?? ""
        if what != "state" {
            let options = request.keys.filter { !["v", "type", "service", "do"].contains($0) }.sorted().map { key in
                (request[key] as? Bool).map { "\(key)=\($0)" } ?? key
            }
            serviceAsks.append(([service, what] + options).joined(separator: " "))
        }
        if servicesNotRun.contains(service) {
            return what == "state" ? ["ok": true, "service": service, "state": "off", "problem": "", "waiting": 0]
                : ["ok": false, "reason": "This Core does not run this service."]
        }
        if service == "pota" || service == "sota" {
            return places(service, what, request)
        }
        if var one = services[service] {
            if what == "state" {
                return ["ok": true, "service": service, "state": one.state, "problem": one.problem, "waiting": 0,
                        "signedIn": one.signedIn, "canSignIn": one.canSignIn, "enabled": one.enabled]
            }
            if let refusal = one.refusal {
                return ["ok": false, "reason": refusal]
            }
            switch what {
            case "signIn": (one.signedIn, one.state) = (true, "ok")
            case "signOut": (one.signedIn, one.state) = (false, "off")
            case "set" where one.needsStart && request["enabled"] as? Bool == true && request["older"] == nil:
                return ["ok": false, "needsStart": true, "older": 12,
                        "reason": "Choose whether to start from today or to send the older contacts too."]
            case "set": one.enabled = request["enabled"] as? Bool ?? one.enabled
            default: break
            }
            services[service] = one
            return ["ok": true]
        }
        switch what {
        case "state":
            return ["ok": true, "service": service, "state": "ok", "problem": "", "waiting": 0, "refused": [], "lastOk": "",
                    "nextTry": "", "signedIn": true, "canSignIn": true, "enabled": true, "station": 3,
                    "check": ["state": "done", "at": ""]]
        case "test":
            return ["ok": true, "stations": [["id": 3, "name": "Invented shack"]]]
        case "signIn", "set", "retry", "signOut":
            return ["ok": true]
        default:
            return ["ok": false, "reason": "The Core does not know this service."]
        }
    }
}

/// The fake Core's station log: with ``Additions/logbook`` it advertises
/// `logbookVersion` 2, its snapshot carries the `logbook` object, and
/// `logbook.exchange.v2` is answered from ``coreLog``. An exchange that
/// changed the log sends the object again. Without the addition the verb is
/// unknown, as on a Core before the shared log.
extension FakeStation {
    static let logbookClass = "LogbookFacade"
    static let logbookVerb = "logbook.exchange.v2"
    /// The app under test, as the fake's log knows it.
    public static let logbookDevice = FakeCoreLog.Device(id: "invented-phone", name: "Invented phone")

    static func logbookCapabilityVersions(_ additions: Additions) -> [(String, Int)] {
        additions.contains(.logbook) ? [("logbookVersion", 2)] : []
    }

    private func logbookProperties() -> [LinkMessage.PropertyEntry] {
        [.init(ordinal: 0, name: "json", value: .utf8(coreLog.document)),
         .init(ordinal: 1, name: "revision", value: .i64(coreLog.head))]
    }

    /// The `logbook` object as it stands now, encoded.
    func logbookObject() -> String {
        LinkCodec.encode(.objectCreate(LinkMessage.ObjectCreate(key: "logbook", className: Self.logbookClass,
                                                                properties: logbookProperties())))
    }

    /// Tells the app of the log's newest change, as after one by another device.
    public func deliverLogbook() async {
        await deliver(.delta(LinkMessage.Delta(key: "logbook", properties: logbookProperties())))
    }

    /// The fake's answer to the logbook verb; nil leaves any other to the rest of the fake.
    func logbookReplies(_ invoke: LinkMessage.CommandInvoke) -> [LinkMessage]? {
        guard invoke.verb == Self.logbookVerb else {
            return nil
        }
        func result(_ accepted: Bool, _ reason: String = "", _ values: [LinkMessage.PropertyEntry]? = nil) -> LinkMessage {
            .commandResult(LinkMessage.CommandResult(verb: invoke.verb, id: invoke.id, accepted: accepted, reason: reason,
                                                     affected: accepted ? ["logbook"] : [], values: values))
        }
        guard additions.contains(.logbook), case .utf8(let batch)? = invoke.args.first?.value else {
            return [result(false, Self.unknownVerbReason)]
        }
        if let reason = takeRefusal(invoke.verb) {
            return [result(false, reason)]
        }
        if coreLog.isUnanswered(batch) {
            return []
        }
        let before = coreLog.head
        let answer = coreLog.answer(batch, from: Self.logbookDevice)
        var out = [result(true, "", [.init(ordinal: 0, name: "batch", value: .utf8(answer))])]
        if coreLog.head != before {
            out.append(.delta(LinkMessage.Delta(key: "logbook", properties: logbookProperties())))
        }
        return out
    }
}

extension FakeStation.Additions {
    /// `logbookVersion` 2, the `logbook` object and `logbook.exchange.v2`. Not in ``all``.
    public static let logbook = FakeStation.Additions(rawValue: 1 << 55)
}
