// NereusSDR for iOS: the phone's copy of the log: saving, undo, the Core's changes, the shared merges, copying and a bad file
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkTestSupport
import NereusKitTesting
import NereusModels
import Testing
@testable import NereusMirror

/// A folder for one test, removed with it.
final class LogbookFolder {
    let url = FileManager.default.temporaryDirectory.appendingPathComponent("nereus-logbook-\(UUID().uuidString)", isDirectory: true)

    deinit {
        try? FileManager.default.removeItem(at: url)
    }

    static let countries = Result { CallsignCountry(text: try LinkFixtureLoader.countryFile()) }

    func open(_ name: String = "copy") throws -> LogbookCopy {
        try LogbookCopy(url: url.appendingPathComponent("\(name).sqlite"), countries: Self.countries.get())
    }
}

/// How the app marked each file, by name: a folder's path is spelled in more than one way.
private final class Marks: @unchecked Sendable {
    private let lock = NSLock()
    private var all: [String: [FileProtectionType]] = [:]

    func add(_ file: URL, _ protection: FileProtectionType) {
        lock.withLock { all[file.lastPathComponent, default: []].append(protection) }
    }

    func of(_ file: URL) -> [FileProtectionType] { lock.withLock { all[file.lastPathComponent] ?? [] } }
}

/// Invented contacts.
enum Invented {
    static func fields(_ call: String = "K1ABC", date: String = "20261220", time: String = "120000", band: String = "20m",
                       mode: String = "SSB", _ more: [String: String] = [:]) -> [String: String] {
        ["CALL": call, "QSO_DATE": date, "TIME_ON": time, "BAND": band, "MODE": mode].merging(more) { _, new in new }
    }

    /// The same contact with more details.
    static func fields(_ more: [String: String]) -> [String: String] { fields("K1ABC", more) }

    static func add(_ uid: UUID, _ fields: [String: String] = fields()) -> ChangeSet {
        ChangeSet(title: "Logged \(fields["CALL"] ?? "")", ContactChange(uid: uid, action: .add, fields: fields))
    }
}

/// Sends one answer after another between a copy and the fake Core until both agree.
@discardableResult
func putInStep(_ copy: LogbookCopy, _ core: FakeCoreLog, _ device: FakeCoreLog.Device) async throws -> [String] {
    var notices: [String] = []
    for _ in 0..<200 {
        if try await copy.needsCopy {
            try await copy.startCopy()
            var after: Int64 = 0
            repeat {
                let request = try LogWire.encode(LogWire.SnapshotRequest(after: after))
                let page = try LogWire.decode(LogWire.SnapshotReply.self, from: core.answer(request, from: device))
                try await copy.add(page)
                after = page.next
            } while after != 0
            notices += try await copy.finishCopy()
        }
        let request = try #require(try await copy.exchangeRequest())
        let reply = try LogWire.decode(LogWire.ExchangeReply.self, from: core.answer(try LogWire.encode(request), from: device))
        let received = try await copy.receive(reply, to: request)
        #expect(!received.needsCopy && !received.failed)
        notices += received.notices
        if !reply.more, try await copy.outboxCount() == 0 {
            return notices
        }
    }
    Issue.record("the copy never came into step")
    return notices
}

@Suite struct LogbookCopyTests {
    private let folder = LogbookFolder()
    private let core = FakeCoreLog()
    private let phone = FakeCoreLog.Device(id: "invented-a", name: "Bench phone")
    private let other = FakeCoreLog.Device(id: "invented-b", name: "Bench tablet")
    private let uid = UUID()

    // MARK: The fake Core against the shared conversation

    @Test("The fake Core answers the shared conversation as the real one does")
    func sharedConversation() throws {
        let shared = try #require(try JSONSerialization.jsonObject(with: LinkFixtureLoader.logbookFile("wire-cases.json")) as? [String: Any])
        let cases = try #require(shared["cases"] as? [[String: Any]])
        for one in cases {
            let name = one["name"] as? String ?? ""
            var request = try #require(one["request"] as? [String: Any])
            if request["book"] as? String == "$book" {
                request["book"] = core.book
            }
            let device = FakeCoreLog.Device(id: one["deviceId"] as? String ?? shared["deviceId"] as? String ?? "",
                                            name: one["device"] as? String ?? shared["device"] as? String ?? "")
            let text = String(decoding: try JSONSerialization.data(withJSONObject: request), as: UTF8.self)
            let answer = core.answer(text, from: device)
            let reply = try JSONSerialization.jsonObject(with: Data(answer.utf8))
            #expect(Self.differs(reply, from: one["reply"] as Any, book: core.book) == nil, "\(name): \(answer)")
            // The phone reads every one of them, and writes the requests it has the same way.
            if request["type"] as? String == "exchange", (one["reply"] as? [String: Any])?["error"] == nil {
                let read = try LogWire.decode(LogWire.ExchangeReply.self, from: answer)
                #expect(read.changes.allSatisfy { UUID(uuidString: $0.uid) != nil && LogAction(rawValue: $0.action) != nil })
            } else if (one["reply"] as? [String: Any])?["error"] != nil {
                #expect(throws: LogWire.Refusal.self, "\(name)") { try LogWire.decode(LogWire.ExchangeReply.self, from: answer) }
            }
        }
    }

    /// Where a reply is not what the case says; nil when it is.
    private static func differs(_ found: Any, from expected: Any, book: String, at path: String = "") -> String? {
        if let word = expected as? String, word.hasPrefix("$") {
            let text = found as? String ?? ""
            let fits = switch word {
            case "$any": true
            case "$book": text == book
            case "$text": !text.isEmpty
            case "$at": LogTime.date(text) != nil
            case "$now": LogTime.date(text).map { $0 <= Date() } ?? false
            default: false
            }
            return fits ? nil : path
        }
        if let expected = expected as? [String: Any] {
            guard let found = found as? [String: Any], Set(found.keys) == Set(expected.keys) else {
                return path + " keys"
            }
            return expected.keys.lazy.compactMap { differs(found[$0]!, from: expected[$0]!, book: book, at: "\(path).\($0)") }.first
        }
        if let expected = expected as? [Any] {
            guard let found = found as? [Any], found.count == expected.count else {
                return path + " count"
            }
            return expected.indices.lazy.compactMap { differs(found[$0], from: expected[$0], book: book, at: "\(path)[\($0)]") }.first
        }
        return (found as? NSObject) == (expected as? NSObject) ? nil : path
    }

    // MARK: The shared merges

    private struct Merges: Decodable {
        struct Step: Decodable {
            let device, `do`: String
            let contact, name, undo, choice: String?
            let fields: [String: String]?
        }

        struct Contact: Decodable {
            let fields: [String: String]?
            let without: [String]?
            let deleted: Bool?
        }

        struct Expected: Decodable {
            let questions: Int
            let contacts: [String: Contact]
            let history: [String: [String: [String]]]?
            let says: [String: String]?
        }

        struct Outcome: Decodable {
            let connect: [String]
            let after: [Step]?
            let expect: Expected
        }

        struct Case: Decodable {
            let name: String
            let start: [String: [String: String]]
            let offline: [String]
            let steps: [Step]
            let results: [Outcome]
        }

        let cases: [Case]
    }

    @Test("Two devices that worked apart come to the shared results, on both and on the Core")
    func sharedMerges() async throws {
        let shared = try JSONDecoder().decode(Merges.self, from: LinkFixtureLoader.logbookFile("merge-cases.json"))
        #expect(!shared.cases.isEmpty)
        for one in shared.cases {
            for (number, outcome) in one.results.enumerated() {
                try await merge(one, outcome, "\(one.name), result \(number + 1)")
            }
        }
    }

    private func merge(_ one: Merges.Case, _ outcome: Merges.Outcome, _ name: String) async throws {
        let core = FakeCoreLog()
        let devices = ["a": phone, "b": other]
        let copies = ["a": try folder.open(UUID().uuidString), "b": try folder.open(UUID().uuidString)]
        var uids: [String: UUID] = [:], groups: [String: UUID] = [:]
        for (contact, fields) in one.start {
            let id = UUID()
            uids[contact] = id
            let keeper = try folder.open(UUID().uuidString)
            _ = try await keeper.apply(Invented.add(id, fields))
            try await putInStep(keeper, core, FakeCoreLog.Device(id: "invented-c", name: "Bench desktop"))
        }
        for (letter, copy) in copies {
            try await putInStep(copy, core, devices[letter]!)
        }
        var away = Set(one.offline)

        func take(_ step: Merges.Step) async throws {
            let copy = copies[step.device]!, device = devices[step.device]!
            if step.do == "answer" {
                let question = try #require(try await copy.questions().first, "\(name)")
                let request = "{\"v\":2,\"type\":\"answer\",\"question\":\"\(question.id.wireText)\",\"choice\":\"\(step.choice ?? "")\"}"
                #expect(core.answer(request, from: device).contains("\"ok\":true"), "\(name)")
                try await putInStep(copy, core, device)
                groups["answer"] = try await copy.history(of: question.contacts[0]).last?.group
                return
            }
            let set: ChangeSet
            if step.do == "undo" {
                let group: UUID = try #require(groups[step.undo ?? ""], "\(name)")
                set = ChangeSet(undoes: group)
            } else {
                let contact = step.contact ?? ""
                uids[contact] = uids[contact] ?? UUID()
                let base = try await copy.contact(uids[contact]!)?.revision ?? 0
                set = ChangeSet(title: step.do, ContactChange(uid: uids[contact]!, action: LogAction(rawValue: step.do)!,
                                                              base: base, fields: step.fields ?? [:]))
            }
            groups[step.name ?? ""] = set.id
            let result = try await copy.apply(set)
            #expect(result == ApplyResult(.applied), "\(name)")
            if !away.contains(step.device) {
                try await putInStep(copy, core, device)
            }
        }

        for step in one.steps {
            try await take(step)
        }
        for letter in outcome.connect {
            away.remove(letter)
            try await copies[letter]!.markOffline()
            try await putInStep(copies[letter]!, core, devices[letter]!)
        }
        // Both see what the other did before anything is done about it.
        for _ in 0..<2 {
            for (letter, copy) in copies {
                try await putInStep(copy, core, devices[letter]!)
            }
        }
        for step in outcome.after ?? [] {
            try await take(step)
            for (letter, copy) in copies {
                try await putInStep(copy, core, devices[letter]!)
            }
        }

        #expect(core.openQuestions == outcome.expect.questions, "\(name)")
        for (contact, expected) in outcome.expect.contacts {
            let uid = try #require(uids[contact])
            var logs = ["the Core": try #require(core.contact(uid), "\(name)")]
            for (letter, copy) in copies {
                #expect(try await copy.questions().count == outcome.expect.questions, "\(name) on \(letter)")
                let own = try #require(try await copy.contact(uid), "\(name)")
                #expect(!own.isWaiting)
                logs[letter] = (own.record.fields, own.deletedAt != nil)
            }
            for (place, log) in logs {
                #expect(log.deleted == expected.deleted ?? false, "\(name): \(contact) on \(place)")
                for (field, value) in expected.fields ?? [:] {
                    #expect(log.fields[field] == value, "\(name): \(contact) \(field) on \(place)")
                }
                for field in expected.without ?? [] {
                    #expect(log.fields[field] == nil, "\(name): \(contact) \(field) on \(place)")
                }
            }
        }
        for (contact, fields) in outcome.expect.history ?? [:] {
            for (field, values) in fields {
                #expect(core.values(field, of: uids[contact]!) == values, "\(name)")
                for copy in copies.values {
                    // A copy's history starts where it was made; the last values are all there.
                    let own = try await copy.history(of: uids[contact]!).compactMap { $0.fields[field]?.after }
                    #expect(own == Array(values.suffix(own.count)) && own.count >= values.count - 1, "\(name)")
                }
            }
        }
        for (contact, words) in outcome.expect.says ?? [:] {
            #expect(core.titles(of: uids[contact]!).contains(words), "\(name)")
            for copy in copies.values {
                #expect(try await copy.history(of: uids[contact]!).contains { $0.title == words }, "\(name)")
            }
        }
    }

    // MARK: Saving

    @Test("What is saved is shown, waits, and is still there after a restart; the same set is saved once")
    func savesAndWaits() async throws {
        var copy = try folder.open()
        let set = Invented.add(uid, Invented.fields(["NAME": "Alma", "POTA_REF": "us-0001"]))
        #expect(try await copy.apply(set) == ApplyResult(.applied))
        #expect(try await copy.apply(set) == ApplyResult(.alreadyApplied))
        copy = try folder.open()
        #expect(try await copy.outboxCount() == 1)
        let contact = try #require(try await copy.contact(uid))
        #expect(contact.call == "K1ABC" && contact.name == "Alma" && contact.isWaiting && contact.revision == 1)
        #expect(contact.place.country == "United States")
        #expect(try await copy.history(of: uid).map(\.isWaiting) == [true])
    }

    @Test("A change that cannot be made says why and saves nothing")
    func refusals() async throws {
        let copy = try folder.open()
        let noTime = ChangeSet(title: "", ContactChange(uid: uid, action: .add, fields: ["CALL": "K1ABC"]))
        #expect(try await copy.apply(noTime).reason == "A contact needs a callsign and a valid date and time.")
        let badName = ChangeSet(title: "", ContactChange(uid: uid, action: .add, fields: Invented.fields(["A<B": "x"])))
        #expect(try await copy.apply(badName).status == .refused)
        #expect(try await copy.apply(ChangeSet(title: "", ContactChange(uid: uid, action: .delete))).status == .refused)
        let large = Invented.fields(["NOTES": String(repeating: "x", count: 200_000)])
        #expect(try await copy.apply(Invented.add(uid, large)).reason == LogbookCopy.tooLargeText)
        // One contact that cannot be saved stops the whole set.
        let both = ChangeSet(title: "", changes: [ContactChange(uid: uid, action: .add, fields: Invented.fields()),
                                                  ContactChange(uid: UUID(), action: .edit, fields: ["NAME": "Bo"])])
        #expect(try await copy.apply(both).status == .refused)
        #expect(try await copy.page(LogFilter(), offset: 0, limit: 10).total == 0)
        #expect(try await copy.outboxCount() == 0)
        #expect(try await copy.apply(Invented.add(uid)).status == .applied)
        _ = try await copy.apply(ChangeSet(title: "", ContactChange(uid: uid, action: .delete, base: 1)))
        let late = ChangeSet(title: "", ContactChange(uid: uid, action: .edit, base: 2, fields: ["NAME": "Bo"]))
        #expect(try await copy.apply(late).reason == "K1ABC is in Deleted. Restore it before changing it.")
    }

    @Test("Undo and undo of that, and not under a later change")
    func undoes() async throws {
        let copy = try folder.open()
        _ = try await copy.apply(Invented.add(uid, Invented.fields(["NAME": "Al"])))
        let edit = ChangeSet(title: "Edited K1ABC", ContactChange(uid: uid, action: .edit, base: 1, fields: ["NAME": "Alma", "QTH": "Springfield"]))
        _ = try await copy.apply(edit)
        let later = ChangeSet(title: "Edited K1ABC", ContactChange(uid: uid, action: .edit, base: 2, fields: ["COMMENT": "Later"]))
        _ = try await copy.apply(later)
        #expect(try await copy.apply(ChangeSet(undoes: edit.id)).reason == "K1ABC was changed after this. Undo that change first.")
        #expect(try await copy.apply(ChangeSet(undoes: later.id)).status == .applied)
        let undo = ChangeSet(undoes: edit.id)
        #expect(try await copy.apply(undo).status == .applied)
        var contact = try #require(try await copy.contact(uid))
        #expect(contact.name == "Al" && contact.record["QTH"].isEmpty)
        #expect(try await copy.apply(ChangeSet(undoes: edit.id)).reason == "This was already undone.")
        #expect(try await copy.apply(ChangeSet(undoes: UUID())).reason == "There is nothing to undo.")
        #expect(try await copy.apply(ChangeSet(undoes: undo.id)).status == .applied)
        contact = try #require(try await copy.contact(uid))
        #expect(contact.name == "Alma")
        #expect(try await copy.history(of: uid).last?.title == "Redid: Edited K1ABC")
        // The Core comes to the same, whatever it was sent.
        try await putInStep(copy, core, phone)
        #expect(core.contact(uid)?.fields["NAME"] == "Alma")
        #expect(try await copy.contact(uid)?.record.fields == core.contact(uid)?.fields)
    }

    @Test("Undos that lead round in a circle in a spoiled file come to an end")
    func circle() async throws {
        let copy = try folder.open()
        _ = try await copy.apply(Invented.add(uid))
        let edit = ChangeSet(title: "Edited K1ABC", ContactChange(uid: uid, action: .edit, base: 1, fields: ["NAME": "Alma"]))
        _ = try await copy.apply(edit)
        let undo = ChangeSet(undoes: edit.id)
        #expect(try await copy.apply(undo).status == .applied)
        try LogbookFile(url: folder.url.appendingPathComponent("copy.sqlite"))
            .run("UPDATE history SET undoes=? WHERE group_id=?", [.uid(undo.id), .uid(edit.id)])
        #expect(try await copy.apply(ChangeSet(undoes: edit.id)).reason == "This was already undone.")
    }

    @Test("A saved change that cannot be read is told once and does not hold up the others")
    func unreadable() async throws {
        let copy = try folder.open()
        try await putInStep(copy, core, phone)
        let other = UUID()
        _ = try await copy.apply(Invented.add(uid))
        _ = try await copy.apply(Invented.add(other, Invented.fields("W1QRA")))
        try LogbookFile(url: folder.url.appendingPathComponent("copy.sqlite"))
            .run("UPDATE outbox SET body='spoiled' WHERE id=(SELECT min(id) FROM outbox)")
        // Also one at a time, as after an answer that said the request was too large.
        let request = try #require(try await copy.exchangeRequest(most: 1))
        #expect(request.changes.flatMap(\.contacts).map(\.uid) == [other.wireText])
        #expect(await copy.takeUnreadable() == ["K1ABC: \(LogbookCopy.unreadableText)"])
        #expect(try await copy.exchangeRequest()?.changes.count == 1)
        #expect(await copy.takeUnreadable().isEmpty)
        #expect(try await copy.contact(uid)?.call == "K1ABC", "the contact stays here")
    }

    @Test("A large set is sent in parts that Undo reverses as one")
    func sendsInParts() async throws {
        let copy = try folder.open()
        let changes = (0..<150).map { ContactChange(uid: UUID(), action: .add, fields: Invented.fields("K1\(Self.letters($0))")) }
        let set = ChangeSet(title: "Imported", source: .import, changes: changes)
        _ = try await copy.apply(set)
        #expect(try await copy.outboxCount() == 150)
        try await putInStep(copy, core, phone)
        #expect(core.head == 150)
        #expect(core.requests.filter { $0 == "exchange" }.count >= 3)
        #expect(try await copy.apply(ChangeSet(undoes: set.id, source: .operator)).status == .applied)
        #expect(try await copy.outboxCount() == 1)
        try await putInStep(copy, core, phone)
        #expect(changes.allSatisfy { core.contact($0.uid)?.deleted == true })
    }

    private static func letters(_ number: Int) -> String {
        String(UnicodeScalar(UInt8(65 + number / 26))) + String(UnicodeScalar(UInt8(65 + number % 26)))
    }

    // MARK: Losing the link

    @Test("An import that reached the Core in parts is one group: its true count, one Undo, waiting while any part does")
    func importInParts() async throws {
        let copy = try folder.open()
        try await putInStep(copy, core, phone)
        let group = UUID(), uids = (0..<200).map { _ in UUID() }
        for part in stride(from: 0, to: 200, by: 50) {
            let contacts = (part..<part + 50).map { index -> [String: Any] in
                ["uid": uids[index].uuidString.lowercased(), "action": "add", "base": 0,
                 "fields": Invented.fields("K1ABC", time: String(format: "12%02d%02d", index / 60, index % 60))]
            }
            let change: [String: Any] = ["op": UUID().uuidString.lowercased(), "group": group.uuidString.lowercased(), "undoes": "",
                                         "title": "Imported contacts", "at": "", "source": "import", "contacts": contacts]
            let request: [String: Any] = ["v": 2, "type": "exchange", "book": core.book, "after": 0, "changes": [change]]
            _ = core.answer(String(decoding: try JSONSerialization.data(withJSONObject: request), as: UTF8.self), from: other)
        }
        try await putInStep(copy, core, phone)
        var groups = try await copy.groups(offset: 0, limit: 10)
        #expect(groups.map(\.contacts) == [200] && groups.first?.call == "K1ABC" && groups.first?.action == .add)
        #expect(groups.first?.isWaiting == false)
        #expect(try await copy.apply(ChangeSet(undoes: group, source: .operator)).status == .applied)
        #expect(try await copy.page(LogFilter(), offset: 0, limit: 0).total == 0)
        groups = try await copy.groups(offset: 0, limit: 10)
        #expect(groups.map(\.contacts) == [200, 200] && groups.map(\.isUndone) == [false, true])
        #expect(groups.first?.isWaiting == true && groups.first?.call == "K1ABC", "a deleted contact still has its callsign")
        try await putInStep(copy, core, phone)
        #expect(uids.allSatisfy { core.contact($0)?.deleted == true })
        #expect(try await copy.groups(offset: 0, limit: 10).map(\.contacts) == [200, 200])
        #expect(try await copy.groups(offset: 0, limit: 10).first?.isWaiting == false)
    }

    @Test("A lost answer does not log a contact twice, and a page of the answer at a time is enough")
    func lostAnswer() async throws {
        var copy = try folder.open()
        core.setSizes(reply: 1)
        try await putInStep(copy, core, phone)
        _ = try await copy.apply(Invented.add(uid))
        _ = try await copy.apply(ChangeSet(title: "Edited", ContactChange(uid: uid, action: .edit, base: 1, fields: ["NAME": "Alma"])))
        let request = try #require(try await copy.exchangeRequest())
        #expect(request.changes.count == 2)
        _ = core.answer(try LogWire.encode(request), from: phone)
        copy = try folder.open()
        #expect(try await copy.outboxCount() == 2)
        try await putInStep(copy, core, phone)
        #expect(core.head == 2)
        #expect(try await copy.contact(uid)?.revision == 2)
        #expect(try await copy.contact(uid)?.isWaiting == false)
        #expect(try await copy.history(of: uid).map(\.device) == ["Bench phone", "Bench phone"])
    }

    @Test("What the Core refuses goes back, what it keeps is said, and what failed is sent again")
    func answers() async throws {
        let copy = try folder.open(), second = try folder.open("second")
        _ = try await second.apply(Invented.add(uid))
        try await putInStep(second, core, other)
        try await putInStep(copy, core, phone)
        _ = try await second.apply(ChangeSet(title: "Edited", ContactChange(uid: uid, action: .edit, base: 1, fields: ["NAME": "Bruno"])))
        try await putInStep(second, core, other)
        _ = try await copy.apply(ChangeSet(title: "Deleted", ContactChange(uid: uid, action: .delete, base: 1)))
        #expect(try await copy.contact(uid)?.deletedAt != nil)
        let kept = try await putInStep(copy, core, phone)
        #expect(kept == ["K1ABC: Kept in the log. Another device had changed it before this delete arrived"])
        #expect(try await copy.contact(uid)?.deletedAt == nil)
        #expect(try await copy.contact(uid)?.name == "Bruno")

        // Another device undid the group first, which this one could not know.
        let group = try #require(core.titles(of: uid).isEmpty ? nil : try await copy.history(of: uid).first { $0.fields["NAME"] != nil }?.group)
        _ = try await second.apply(ChangeSet(undoes: group))
        try await putInStep(second, core, other)
        _ = try await copy.apply(ChangeSet(undoes: group))
        let refused = try await putInStep(copy, core, phone)
        #expect(refused == ["K1ABC: This was already undone."])
        #expect(try await copy.contact(uid)?.record.fields == core.contact(uid)?.fields)

        core.failNext()
        _ = try await copy.apply(ChangeSet(title: "Edited", ContactChange(uid: uid, action: .edit, base: 3, fields: ["NAME": "Alma"])))
        let request = try #require(try await copy.exchangeRequest())
        let reply = try LogWire.decode(LogWire.ExchangeReply.self, from: core.answer(try LogWire.encode(request), from: phone))
        #expect(try await copy.receive(reply, to: request).failed)
        #expect(try await copy.outboxCount() == 1)
        #expect(try await copy.contact(uid)?.name == "Alma")
        try await putInStep(copy, core, phone)
        #expect(core.contact(uid)?.fields["NAME"] == "Alma")
    }

    // MARK: The whole log

    private func fill(_ count: Int) async throws {
        let filler = try folder.open("filler-\(UUID().uuidString)")
        _ = try await filler.apply(ChangeSet(title: "Imported", source: .import, changes: (0..<count).map {
            ContactChange(uid: UUID(), action: .add, fields: Invented.fields("W9\(Self.letters($0))"))
        }))
        try await putInStep(filler, core, other)
    }

    @Test("A copy that is cut short at any page leaves the earlier one and what waits")
    func cutShort() async throws {
        try await fill(20)
        let copy = try folder.open()
        try await putInStep(copy, core, phone)
        core.startAnother()
        try await fill(25)
        core.setSizes(page: 10)
        _ = try await copy.apply(Invented.add(uid))
        for pages in 0...3 {
            try await copy.startCopy()
            var after: Int64 = 0
            for _ in 0..<pages {
                let page = try LogWire.decode(LogWire.SnapshotReply.self,
                                              from: core.answer(try LogWire.encode(LogWire.SnapshotRequest(after: after)), from: phone))
                try await copy.add(page)
                after = page.next
            }
            #expect(try await copy.page(LogFilter(), offset: 0, limit: 0).total == 21, "after \(pages) pages")
            #expect(try await copy.outboxCount() == 1)
        }
        #expect(try await folder.open().page(LogFilter(), offset: 0, limit: 0).total == 21)
        // And as the app is started again halfway.
        let again = try folder.open()
        let request = try #require(try await again.exchangeRequest())
        #expect(throws: LogWire.Refusal(error: "This copy is of another log.", resync: true)) {
            try LogWire.decode(LogWire.ExchangeReply.self, from: core.answer(try LogWire.encode(request), from: phone))
        }
        try await again.startCopy()
        var after: Int64 = 0
        repeat {
            let page = try LogWire.decode(LogWire.SnapshotReply.self,
                                          from: core.answer(try LogWire.encode(LogWire.SnapshotRequest(after: after)), from: phone))
            try await again.add(page)
            after = page.next
        } while after != 0
        let notices = try await again.finishCopy()
        #expect(notices == [LogbookCopy.anotherLogText])
        #expect(try await again.page(LogFilter(), offset: 0, limit: 0).total == 26)
        try await putInStep(again, core, phone)
        #expect(core.contact(uid) != nil)
        let kept = try #require(try FileManager.default.contentsOfDirectory(at: folder.url, includingPropertiesForKeys: nil)
            .first { $0.lastPathComponent.contains("-kept-") && $0.pathExtension == "sqlite" })
        #expect(try await LogbookCopy(url: kept, countries: LogbookFolder.countries.get()).page(LogFilter(), offset: 0, limit: 0).total == 21)
    }

    @Test("A gap in the Core's changes asks for a whole copy and changes nothing")
    func gap() async throws {
        let copy = try folder.open()
        try await fill(3)
        try await putInStep(copy, core, phone)
        try await fill(3)
        let request = try #require(try await copy.exchangeRequest())
        var reply = try LogWire.decode(LogWire.ExchangeReply.self, from: core.answer(try LogWire.encode(request), from: phone))
        reply.changes.remove(at: 1)
        #expect(try await copy.receive(reply, to: request).needsCopy)
        #expect(try await copy.page(LogFilter(), offset: 0, limit: 0).total == 3)
    }

    // MARK: The Core has an older log now

    /// Every row of a contact in the copy and the ones that are only on this device.
    private func kept() throws -> [URL] {
        try FileManager.default.contentsOfDirectory(at: folder.url, includingPropertiesForKeys: nil)
            .filter { $0.lastPathComponent.hasPrefix("copy-kept-") && $0.pathExtension == "sqlite" }
    }

    private func copyAll(_ copy: LogbookCopy) async throws -> [String] {
        try await copy.startCopy()
        try await copy.add(try LogWire.decode(LogWire.SnapshotReply.self, from: core.answer(
            try LogWire.encode(LogWire.SnapshotRequest(after: 0)), from: phone)))
        return try await copy.finishCopy()
    }

    /// Logs on the phone and puts it in step.
    private func log(_ calls: [String], _ copy: LogbookCopy) async throws {
        for call in calls {
            _ = try await copy.apply(Invented.add(UUID(), Invented.fields(call)))
        }
        try await putInStep(copy, core, phone)
    }

    @Test("Contacts the Core's older log is without are kept, offered, added with one Undo, or left out, also after a stop of the app")
    func olderLog() async throws {
        let copy = try folder.open()
        try await log(["K1QSH"], copy)
        let backup = core.backup(), book = core.book
        try await log(["K2QSH", "K3QSH"], copy)
        core.putBack(backup)
        // The phone is further on than the Core, which has another log from then on.
        let request = try #require(try await copy.exchangeRequest())
        #expect(throws: LogWire.Refusal.self) {
            try LogWire.decode(LogWire.ExchangeReply.self, from: core.answer(try LogWire.encode(request), from: phone))
        }
        #expect(core.book != book)
        #expect(try await copyAll(copy)
            == [LogbookCopy.anotherLogText])
        #expect(try kept().count == 1)
        #expect(try await copy.page(LogFilter(), offset: 0, limit: 9).rows.map(\.call) == ["K1QSH"], "nothing is added without a yes")

        let again = try folder.open()
        var only = try await again.onlyHere()
        #expect(only.count == 2 && only.calls.sorted() == ["K2QSH", "K3QSH"])
        let left = try await again.leaveOut()
        #expect(try await again.onlyHere().count == 0)
        try await again.askAgain(left)
        #expect(try await again.onlyHere().count == 2)

        let added = try await again.addOnlyHere { "Added \($0) contacts" }
        #expect(added.count == 2 && added.result.status == .applied)
        #expect(try await again.onlyHere().count == 0)
        try await putInStep(again, core, phone)
        let page = try await again.page(LogFilter(), offset: 0, limit: 9)
        #expect(page.total == 3 && page.rows.allSatisfy { core.contact($0.uid)?.deleted == false })
        #expect(try await again.apply(ChangeSet(undoes: added.group)).status == .applied)
        try await putInStep(again, core, phone)
        #expect(try await again.page(LogFilter(), offset: 0, limit: 9).total == 1)
        only = try await again.onlyHere()
        #expect(only.count == 0, "what an Undo took back is in Deleted, and not asked about again")
    }

    @Test("Copying the same log again loses nothing it does not have: with fewer contacts, after a gap, and with another country file",
          arguments: ["fewer", "gap", "countries"])
    func sameLog(_ why: String) async throws {
        var copy = try folder.open()
        try await log(["K1QSH"], copy)
        let backup = core.backup()
        try await log(["K2QSH"], copy)
        core.putBack(backup)
        switch why {
        case "countries":
            copy = try LogbookCopy(url: folder.url.appendingPathComponent("copy.sqlite"),
                                   countries: CallsignCountry(text: "Invented: 05: 08: NA: 40.0: 75.0: 5.0: K:\n    K,N,W;\n"))
            #expect(try await copy.needsCopy)
        case "gap":
            // The Core logged on from the older log, past where the phone is.
            let second = try folder.open("second")
            for call in ["W1QRA", "W2QRA"] {
                _ = try await second.apply(Invented.add(UUID(), Invented.fields(call)))
            }
            try await putInStep(second, core, other)
        default: break
        }
        #expect(try await copyAll(copy)
            == [LogbookCopy.anotherLogText])
        #expect(try await copy.onlyHere().calls == ["K2QSH"])
        #expect(try kept().count == 1)
        // The same again: nothing is missing now, so no file and no words.
        #expect(try await copyAll(copy) == [])
        #expect(try kept().count == 1)
        #expect(try await copy.onlyHere().count == 1)
        // It is there in all but name: logged again at the same minute.
        _ = try await copy.apply(Invented.add(UUID(), Invented.fields("K2QSH", time: "120130", band: "", ["FREQ": "14.250"])))
        #expect(try await copy.onlyHere().count == 0)
    }

    @Test("What the Core took and lost again is offered; what still waits goes by itself")
    func confirmedAndWaiting() async throws {
        let copy = try folder.open()
        try await log(["K1QSH"], copy)
        let backup = core.backup()
        _ = try await copy.apply(Invented.add(uid, Invented.fields("K2QSH")))
        // The Core says that it has it, and its own entry never comes.
        let request = try #require(try await copy.exchangeRequest())
        var reply = try LogWire.decode(LogWire.ExchangeReply.self, from: core.answer(try LogWire.encode(request), from: phone))
        reply.changes = []
        reply.head = request.after
        reply.more = true
        _ = try await copy.receive(reply, to: request)
        #expect(try await copy.outboxCount() == 0)
        core.putBack(backup)
        let waiting = UUID()
        _ = try await copy.apply(Invented.add(waiting, Invented.fields("K3QSH")))
        _ = try await copyAll(copy)
        #expect(try await copy.onlyHere().calls == ["K2QSH"])
        #expect(try await copy.contact(waiting) != nil)
        #expect(try await copy.contact(uid) == nil)
        try await putInStep(copy, core, phone)
        #expect(core.contact(waiting) != nil && core.contact(uid) == nil)
    }

    @Test("The phone names the Core's last change only when it is sure of it, so no Core starts a new log for nothing")
    func lastName() async throws {
        let copy = try folder.open(), book = core.book
        #expect(try await copy.exchangeRequest() == nil)
        try await putInStep(copy, core, phone)
        #expect(try await copy.exchangeRequest()?.last == nil, "the log is empty")
        try await log(["K1QSH"], copy)
        let first = try #require(try await copy.exchangeRequest())
        #expect(first.after == 1 && first.last != nil)
        #expect(try LogWire.encode(first).contains("\"last\":"))
        // An answer without changes leaves it as it is, and so does starting again.
        try await putInStep(copy, core, phone)
        #expect(try await folder.open().exchangeRequest()?.last == first.last)
        // A change that the Core has no name for has none here either.
        _ = try await copy.apply(Invented.add(uid, Invented.fields("K2QSH")))
        let sent = try #require(try await copy.exchangeRequest())
        let answer = try LogWire.encode(sent)
        _ = core.answer(answer, from: phone)
        core.forgetLastName()
        _ = try await copy.receive(try LogWire.decode(LogWire.ExchangeReply.self, from: core.answer(answer, from: phone)), to: sent)
        let nameless = try #require(try await copy.exchangeRequest())
        #expect(nameless.after == 2 && nameless.last == nil)
        #expect(try !LogWire.encode(nameless).contains("last"))
        // After a whole copy the name is not known, until the next change.
        try await log(["K3QSH"], copy)
        #expect(try await copy.exchangeRequest()?.last != nil)
        _ = try await copyAll(copy)
        #expect(try await copy.exchangeRequest()?.last == nil)
        try await log(["K4QSH"], copy)
        #expect(try await copy.exchangeRequest()?.last != nil)
        #expect(core.book == book, "the Core never took it for an older log")
        // An older log that has logged on past the phone's last change is found by the name.
        let backup = core.backup()
        try await log(["K5QSH"], copy)
        core.putBack(backup)
        let second = try folder.open("second")
        _ = try await second.apply(Invented.add(UUID(), Invented.fields("W1QRA")))
        try await putInStep(second, core, other)
        let asks = try #require(try await copy.exchangeRequest())
        #expect(core.head >= asks.after)
        _ = core.answer(try LogWire.encode(asks), from: phone)
        #expect(core.book != book)
    }

    @Test("A contact the Core refused to add stays here, to be added again")
    func refusedAdd() async throws {
        let copy = try folder.open()
        try await putInStep(copy, core, phone)
        let set = Invented.add(uid, Invented.fields("K1QSH"))
        _ = try await copy.apply(set)
        let request = try #require(try await copy.exchangeRequest())
        let reply = try LogWire.decode(LogWire.ExchangeReply.self, from: """
            {"v":2,"book":"\(core.book)","head":0,"more":false,"changes":[],
             "results":[{"op":"\(set.id.wireText)","status":"refused","reason":"Not this one."}]}
            """)
        #expect(try await copy.receive(reply, to: request).notices == ["K1QSH: Not this one."])
        #expect(try await copy.contact(uid) == nil)
        #expect(try await copy.onlyHere().calls == ["K1QSH"])
        #expect(try await copy.addOnlyHere { _ in "Again" }.count == 1)
        try await putInStep(copy, core, phone)
        #expect(core.contact(uid) != nil)
        #expect(try await copy.onlyHere().count == 0)
    }

    @Test("What waits is counted by contacts, an undo as one, and a large undo is quick")
    func counted() async throws {
        let copy = try folder.open()
        let set = ChangeSet(title: "Imported", source: .import, changes: (0..<3_000).map {
            ContactChange(uid: UUID(), action: .add, fields: Invented.fields("K\($0 % 10)\(Self.letters($0))"))
        })
        _ = try await copy.apply(set)
        #expect(try await copy.outboxCount() == 3_000)
        #expect(try await copy.apply(ChangeSet(undoes: set.group)).status == .applied)
        #expect(try await copy.outboxCount() == 3_001)
        #expect(LogbookCopy.waiting(at: folder.url.appendingPathComponent("copy.sqlite")) == 3_001)
        #expect(LogbookCopy.waiting(at: folder.url.appendingPathComponent("none.sqlite")) == 0)
    }

    // MARK: Reading

    @Test("Awards, one entry's contacts, a callsign's and a selection are read without the whole log")
    func partly() async throws {
        let copy = try folder.open()
        let more: [(String, [String: String])] = [
            ("W1QRA", ["STATE": "MA", "GRIDSQUARE": "FN42", "CNTY": "MA,Essex", "LOTW_QSL_RCVD": "Y"]),
            ("W3QRA", ["STATE": "DC", "GRIDSQUARE": "FM18"]), ("W3QRB", ["STATE": "MD", "VUCC_GRIDS": "FM18,FM19"]),
            ("G4QSZ", ["IOTA": "EU-005", "SIG": "POTA", "SIG_INFO": "GB-0001"]), ("DL1QSA", ["SOTA_REF": "DL/AL-001"]),
            ("W1QRA/P", ["POTA_REF": "US-0001,US-0002", "BAND": "60m"]), ("VP9QXA/MM", [:]),
        ]
        for (index, one) in more.enumerated() {
            _ = try await copy.apply(Invented.add(UUID(), Invented.fields(one.0, time: "12000\(index)", one.1)))
        }
        let whole = try await copy.page(LogFilter(), offset: 0, limit: -1).rows, countries = try LogbookFolder.countries.get()
        var walked: [LogContact] = [], after: Int64? = 0
        while let place = after {
            let part = try await copy.part(after: place, most: 3)
            #expect(part.contacts.count <= 3)
            walked += part.contacts
            after = part.next
        }
        #expect(Set(walked.map(\.uid)) == Set(whole.map(\.uid)) && walked.count == 7)
        for award in LogAward.allCases {
            let result = LogAwards.result(award, in: whole, countries: countries)
            #expect(LogAwards.result(award, in: walked, countries: countries) == result)
            for row in result.rows {
                let found = try await copy.contacts(for: award, row.key, most: 100).map(\.uid)
                let counted = whole.filter { award.counts(onBand: $0.band) && LogAwards.keys(award, of: $0).contains(row.key) }.map(\.uid)
                #expect(found == counted && found.count == row.contacts.worked, "\(award) \(row.key)")
                #expect(try await copy.contacts(for: award, row.key, most: 1).map(\.uid) == Array(counted.prefix(1)))
            }
        }
        #expect(LogMapGeometry.places(of: walked, countries: countries) == LogMapGeometry.places(of: whole, countries: countries))
        #expect(try await copy.contacts(with: "W1QRA").map(\.call) == ["W1QRA"])
        #expect(try await copy.identities(LogFilter(text: "w1qra")).count == 2)
        #expect(try await copy.revisions(of: [whole[1].uid, whole[0].uid, UUID()]).map(\.uid) == [whole[0].uid, whole[1].uid])
    }

    @Test("Lists are filtered, searched and sorted")
    func lists() async throws {
        let copy = try folder.open()
        let contacts = [
            Invented.fields("W1QRA", time: "100000", ["NAME": "Alma", "GRIDSQUARE": "FN42AM", "LOTW_QSL_RCVD": "Y", "STATE": "MA",
                                                      "RST_SENT": "59", "RST_RCVD": "57"]),
            Invented.fields("G4QSZ", time: "110000", band: "160M", mode: "CW", ["QTH": "Sampletown", "POTA_REF": "GB-0001",
                                                                              "RST_SENT": "599", "RST_RCVD": "559"]),
            Invented.fields("DL1QSA", time: "120000", band: "70cm", mode: "FT8", ["COMMENT": "ＦＵＬＬ width", "CONTEST_ID": "CQ-WW-CW",
                                                                                "RST_SENT": "-10", "RST_RCVD": "-05"]),
            Invented.fields("IT9QSL", date: "20250101", time: "0900", band: "80m", ["GRIDSQUARE": "JM68FR", "NAME": "さくら"]),
        ]
        for fields in contacts {
            _ = try await copy.apply(Invented.add(UUID(), fields))
        }
        func calls(_ filter: LogFilter = LogFilter(), _ sort: LogSort = LogSort()) async throws -> [String] {
            try await copy.page(filter, sort: sort, offset: 0, limit: -1).rows.map(\.call)
        }
        #expect(try await calls() == ["DL1QSA", "G4QSZ", "W1QRA", "IT9QSL"])
        #expect(try await calls(LogFilter(text: "sample g4")) == ["G4QSZ"])
        #expect(try await calls(LogFilter(text: "full")) == ["DL1QSA"])
        #expect(try await calls(LogFilter(text: "italy さくら")) == ["IT9QSL"])
        #expect(try await calls(LogFilter(), LogSort(column: .band, descending: false)) == ["G4QSZ", "IT9QSL", "W1QRA", "DL1QSA"])
        #expect(try await calls(LogFilter(), LogSort(column: .grid, descending: false)).prefix(2) == ["W1QRA", "IT9QSL"])
        // A name in any letters, and a report by its number; without one last, whichever way round.
        #expect(try await calls(LogFilter(), LogSort(column: .name, descending: false)) == ["W1QRA", "IT9QSL", "DL1QSA", "G4QSZ"])
        #expect(try await calls(LogFilter(), LogSort(column: .name, descending: true)) == ["IT9QSL", "W1QRA", "DL1QSA", "G4QSZ"])
        #expect(try await calls(LogFilter(), LogSort(column: .sent, descending: false)) == ["DL1QSA", "W1QRA", "G4QSZ", "IT9QSL"])
        #expect(try await calls(LogFilter(), LogSort(column: .received, descending: true)) == ["G4QSZ", "W1QRA", "DL1QSA", "IT9QSL"])
        func filtered(_ change: (inout LogFilter) -> Void) async throws -> [String] {
            var filter = LogFilter()
            change(&filter)
            return try await calls(filter)
        }
        #expect(try await filtered { $0.bands = ["160m", "80M"] } == ["G4QSZ", "IT9QSL"])
        #expect(try await filtered { $0.modeGroups = ["DATA"] } == ["DL1QSA"])
        #expect(try await filtered { $0.countries = ["England", "Italy"] } == ["G4QSZ", "IT9QSL"])
        #expect(try await filtered { $0.grids = ["fn42A"] } == ["W1QRA"])
        #expect(try await filtered { $0.park = "gb-0001" } == ["G4QSZ"])
        #expect(try await filtered { $0.contestId = "cq-ww-cw" } == ["DL1QSA"])
        #expect(try await filtered { $0.confirmed = true } == ["W1QRA"])
        #expect(try await filtered { $0.states = ["ma"]; $0.continents = ["na"] } == ["W1QRA"])
        #expect(try await filtered { $0.to = LogTime.date("2025-01-01T09:00:00Z") } == ["IT9QSL"])
        #expect(try await filtered { $0.from = LogTime.date("2026-12-20T11:00:00Z") } == ["DL1QSA", "G4QSZ"])
        #expect(try await filtered { $0.needsYou = true } == [])
        #expect(try await filtered { $0.deleted = true } == [])
        let part = try await copy.page(LogFilter(), offset: 1, limit: 2)
        #expect(part.total == 4 && part.rows.map(\.call) == ["G4QSZ", "W1QRA"])
    }

    @Test("What working a station would add")
    func worked() async throws {
        let copy = try folder.open()
        _ = try await copy.apply(Invented.add(uid))
        let now = try #require(LogTime.date("2026-12-21T11:00:00Z"))
        func status(_ call: String, _ band: String, _ group: String, _ at: Date? = nil) async throws -> WorkedStatus {
            try await copy.worked(call: call, band: band, modeGroup: group, now: at ?? now)
        }
        #expect(try await status("G4QSZ", "20m", "PHONE").newCountry)
        #expect(try await status("W1QRA", "40m", "PHONE").newBand)
        #expect(try await status("W1QRA", "20m", "CW").newMode)
        let same = try await status("k1abc", "20M", "phone")
        #expect(same.needsConfirmation && same.duplicateAt == LogTime.date("2026-12-20T12:00:00Z"))
        #expect(same.place.country == "United States")
        #expect(try await !status("K1ABC", "20m", "PHONE", now.addingTimeInterval(7200)).isDuplicate)
        #expect(try await status("QQ1QSA", "20m", "CW") == WorkedStatus())
        #expect(try await status("", "20m", "CW") == WorkedStatus())
    }

    // MARK: The file

    /// Whether the system says how a file is protected, shown by a plain file
    /// marked as the app marks its own. Only a simulator may say nothing:
    /// anywhere else the app's files are read back, whatever this one says.
    private static var saysHowFilesAreProtected: Bool {
        get throws {
            #if targetEnvironment(simulator)
            let plain = FileManager.default.temporaryDirectory.appendingPathComponent("plain-\(UUID().uuidString)")
            try Data("plain".utf8).write(to: plain)
            defer { try? FileManager.default.removeItem(at: plain) }
            try FileManager.default.setAttributes([.protectionKey: FileProtectionType.completeUntilFirstUserAuthentication],
                                                  ofItemAtPath: plain.path)
            return try FileManager.default.attributesOfItem(atPath: plain.path)[.protectionKey] != nil
            #else
            return true
            #endif
        }
    }

    @Test("The app asks that the file and the two beside it can be read once the phone was unlocked")
    func protectionAsked() async throws {
        let marks = Marks()
        let copy = try LogbookFile.$marked.withValue({ marks.add($0, $1) }) { try folder.open() }
        _ = try await copy.apply(Invented.add(uid))
        let files = LogbookFile.files(of: folder.url.appendingPathComponent("copy.sqlite"))
        #expect(files.count == 3)
        for file in files {
            #expect(FileManager.default.fileExists(atPath: file.path), "\(file.lastPathComponent)")
            #expect(marks.of(file) == [.completeUntilFirstUserAuthentication], "\(file.lastPathComponent)")
        }
    }

    @Test("The file and the two beside it can be read once the phone was unlocked",
          .enabled("This simulator does not say how any file is protected, also a plain one marked the same way.") {
              try saysHowFilesAreProtected
          })
    func protection() async throws {
        let copy = try folder.open()
        _ = try await copy.apply(Invented.add(uid))
        for file in LogbookFile.files(of: folder.url.appendingPathComponent("copy.sqlite")) {
            #expect(FileManager.default.fileExists(atPath: file.path), "\(file.lastPathComponent)")
            let attributes = try FileManager.default.attributesOfItem(atPath: file.path)
            #expect(attributes[.protectionKey] as? FileProtectionType == .completeUntilFirstUserAuthentication, "\(file.lastPathComponent)")
        }
    }

    @Test("A full phone saves nothing and says so")
    func full() async throws {
        let copy = try folder.open()
        _ = try await copy.apply(Invented.add(uid))
        try await copy.fillForTest()
        let large = Invented.add(UUID(), Invented.fields("W1QRA", ["NOTES": String(repeating: "x", count: 100_000)]))
        await #expect(throws: LogbookFileError.full) { try await copy.apply(large) }
        #expect(try await copy.page(LogFilter(), offset: 0, limit: 5).rows.map(\.call) == ["K1ABC"])
        #expect(try await copy.outboxCount() == 1)
    }

    @Test("A damaged file is not opened as a new one")
    func damaged() throws {
        let url = folder.url.appendingPathComponent("copy.sqlite")
        try FileManager.default.createDirectory(at: folder.url, withIntermediateDirectories: true)
        try Data(repeating: 0x5a, count: 8192).write(to: url)
        #expect(throws: LogbookFileError.damaged) { try folder.open() }
        #expect(try Data(contentsOf: url).count == 8192)
    }

    @Test("Saving with 100,000 contacts takes less than a tenth of a second")
    func large() async throws {
        let copy = try folder.open()
        try await copy.startCopy()
        let calls = (0..<200).map { "K\($0 % 10)\(Self.letters($0))" }
        for page in 0..<100 {
            let rows = (0..<1_000).map { index -> LogWire.Row in
                let number = page * 1_000 + index
                let fields = Invented.fields(calls[number % 200], date: "202\(number % 6)0\(number % 9 + 1)1\(number % 10)",
                                             time: "\(10 + number % 14)\(10 + number % 50)\(10 + number % 49)")
                return LogWire.Row(n: Int64(number + 1), uid: UUID().wireText, rev: 1, deleted: "",
                                   adif: String(decoding: AdifRecord(fields: fields).bytes, as: UTF8.self))
            }
            try await copy.add(LogWire.SnapshotReply(book: "invented", head: 0, rows: rows, next: page == 99 ? 0 : 1))
        }
        _ = try await copy.finishCopy()
        #expect(try await copy.page(LogFilter(), offset: 0, limit: 0).total == 100_000)
        let clock = ContinuousClock()
        var taken: [Duration] = []
        for _ in 0..<5 {
            let set = Invented.add(UUID())
            taken.append(try await clock.measure { _ = try await copy.apply(set) })
        }
        #expect(taken.sorted()[2] < .milliseconds(100), "\(taken)")
    }
}
