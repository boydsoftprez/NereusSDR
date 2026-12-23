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
        #expect(notices == ["This Core has a different logbook now. The copy of the earlier one is kept on this device."])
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

    // MARK: Reading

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

    @Test("The file and the two beside it can be read once the phone was unlocked")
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
