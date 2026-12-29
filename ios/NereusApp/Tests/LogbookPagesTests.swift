// NereusSDR for iOS: the Logbook against a fake Core with an invented log: search, QRZ, edits, undo, questions and no signal
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
@testable import NereusSDR
import Testing
import UIKit

/// The app on a fake Core whose log holds the invented contacts of
/// `tests/data/logbook/invented.adi`.
@MainActor
struct LogbookShack {
    /// Another paired device, whose changes reach the phone through the Core.
    static let tablet = FakeCoreLog.Device(id: "invented-tablet", name: "Bench tablet")

    let app: AppModel
    let station: FakeStation

    init(identity: String = "invented core", additions: FakeStation.Additions = [.logbook],
         longAnswer: Duration = LogbookClient.longAnswer) async throws {
        let defaults = try #require(UserDefaults(suiteName: "LogbookShack-\(UUID().uuidString)"))
        app = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                       displaySettings: BandDisplaySettingsStore(defaults: defaults), logbookLongAnswer: longAnswer)
        station = try FakeStation(additions: additions)
        await app.logbook.use(core: identity)
    }

    var logbook: LogbookModel { app.logbook }

    func connect(as state: LogbookClient.State = .ready) async {
        await app.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                          transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        #expect(await settle { app.connection == .connected && logbook.client.state == state })
    }

    /// The invented contacts, each as the file has it.
    static func invented() throws -> [[String: String]] {
        let file = URL(fileURLWithPath: #filePath).deletingLastPathComponent()
            .appendingPathComponent("../../../tests/data/logbook/invented.adi").standardizedFileURL
        let text = try String(contentsOf: file, encoding: .utf8)
        let body = try #require(text.range(of: "<EOH>")).upperBound
        return text[body...].components(separatedBy: "<EOR>").map { AdifRecord(bytes: Data($0.utf8)) }
            .filter(\.isComplete).map(\.fields)
    }

    /// Another device's contacts arrive at the Core. The first new identity is returned.
    @discardableResult
    func log(_ contacts: [[String: String]], offline: Bool = false, title: String? = nil) throws -> [UUID] {
        // As the other devices do: one press is one group, however many parts it is sent in.
        let title = title ?? "Logged \(contacts.count == 1 ? contacts[0]["CALL"] ?? "" : LogbookText.contacts(contacts.count))"
        let group = UUID().wireText
        let uids = contacts.map { _ in UUID() }
        for start in stride(from: 0, to: contacts.count, by: 50) {
            let part = start..<min(start + 50, contacts.count)
            try change(part.map { ["uid": uids[$0].wireText, "action": "add", "base": 0, "fields": contacts[$0]] },
                       title: title, group: group, offline: offline)
        }
        return uids
    }

    func change(_ contacts: [[String: Any]], title: String, group: String = "", offline: Bool = false) throws {
        var change: [String: Any] = ["op": UUID().wireText, "group": group, "undoes": "", "title": title, "at": "",
                                     "source": "operator", "contacts": contacts]
        if offline {
            change["offline"] = true
        }
        let request: [String: Any] = ["v": 2, "type": "exchange", "book": station.coreLog.book, "after": 0, "changes": [change]]
        let answer = station.coreLog.answer(String(decoding: try JSONSerialization.data(withJSONObject: request), as: UTF8.self),
                                            from: Self.tablet)
        let read = try #require(try JSONSerialization.jsonObject(with: Data(answer.utf8)) as? [String: Any])
        let results = try #require(read["results"] as? [[String: Any]], "\(answer.prefix(300))")
        #expect(results.allSatisfy { $0["status"] as? String == "applied" })
    }

    /// The Core tells the phone, and the phone's copy has it.
    func tell() async {
        await station.deliverLogbook()
        let core = station.coreLog
        #expect(await holds {
            let place = try? await logbook.client.copy?.place()
            return place?.seq == core.head
        })
        #expect(await settle {
            logbook.client.status?.head == core.head && logbook.questions == core.openQuestions
        })
        // Read only now: a list read before the copy had it all is an old one.
        await logbook.refresh()
    }

    /// The tablet logged the same contact with no connection: the Core asks.
    @discardableResult
    func ask(_ call: String = "W1QRA", at time: String = "143200") async throws -> [UUID] {
        let first: [String: String] = ["CALL": call, "QSO_DATE": "20261220", "TIME_ON": time, "BAND": "20m", "FREQ": "14.250",
                                       "MODE": "SSB", "RST_SENT": "59", "RST_RCVD": "57", "NAME": "Alma",
                                       "MY_GRIDSQUARE": "EM85AA"]
        let mine = UUID()
        _ = try await logbook.save(ChangeSet(title: "Logged \(call)", ContactChange(uid: mine, action: .add, fields: first)))
        #expect(await settle { station.coreLog.contact(mine) != nil })
        var second = first
        second["TIME_ON"] = time.prefix(2) + "3600"
        second["RST_RCVD"] = "55"
        second["COMMENT"] = "Invented: worked from the porch"
        second["NAME"] = nil
        let other = try log([second], offline: true, title: "Logged \(call)")
        await tell()
        return [mine] + other
    }

    func settle(seconds: Double = 30, _ condition: () -> Bool) async -> Bool {
        await holds(seconds: seconds) { condition() }
    }

    func holds(seconds: Double = 30, _ condition: () async -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if await condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(20))
        }
        return await condition()
    }
}

/// Station logbook plan Task 31 (design sections 9.1 and 9.5, acceptance
/// row 16). Nothing here leaves the test: the Core and QRZ are stand-ins.
@Suite("Logbook pages", .serialized, .timeLimit(.minutes(5)))
@MainActor
struct LogbookPagesTests {
    // MARK: The box and the list

    @Test("what is shaped like a callsign can be looked up; words, grids and bands cannot")
    func callsignShapes() {
        for call in ["w1abcd", "K4QSH", " t8xx ", "PY2QRU", "VP9/W1ABC", "W1ABC/P", "3DA0RN", "W1A"] {
            #expect(LogbookModel.callsign(in: call) == call.trimmingCharacters(in: .whitespaces).uppercased(), "\(call)")
        }
        for words in ["", "alma", "EM85", "20m", "160m", "20m 2026", "W1", "2026", "W1ABC W2ABC", "Test\u{00E9}1a", "W1ABC//P"] {
            #expect(LogbookModel.callsign(in: words) == nil, "\(words)")
        }
    }

    @Test("one box filters the log as it is typed, and offers QRZ for a callsign, worked or not")
    func search() async throws {
        let shack = try await LogbookShack()
        await shack.connect()
        let invented = try LogbookShack.invented()
        try shack.log(invented)
        await shack.tell()
        let logbook = shack.logbook
        #expect(logbook.total == invented.count && logbook.rows.count == LogbookModel.pageRows)
        #expect(logbook.rows.first?.call == "KH6QUP", "newest first")
        logbook.showMore()
        await logbook.refresh()
        #expect(logbook.rows.count == min(200, invented.count))
        // Each word anywhere, as the log's own search has it.
        logbook.search = "alma sampletown"
        await logbook.refresh()
        #expect(logbook.total > 0 && logbook.entered == nil)
        #expect(logbook.rows.allSatisfy { $0.name == "Alma" && $0.record["QTH"] == "Sampletown" })
        // A band leaves only its contacts.
        logbook.search = ""
        logbook.band = "80m"
        await logbook.refresh()
        #expect(logbook.total > 0 && logbook.rows.allSatisfy { $0.band == "80m" })
        logbook.band = nil
        // Worked.
        logbook.search = "w1qra"
        await logbook.refresh()
        #expect(logbook.entered?.call == "W1QRA")
        #expect(logbook.entered?.station.all.isEmpty == false && logbook.entered?.station.status.newCountry == false)
        // Never worked, and nothing listed: it is offered all the same.
        logbook.search = "T8XX"
        await logbook.refresh()
        #expect(logbook.rows.isEmpty && logbook.entered?.call == "T8XX")
        #expect(logbook.entered?.station.status.newCountry == true)
        #expect(logbook.entered?.station.status.place.country == "Palau")
        await shack.app.disconnect()
    }

    @Test("the list has every contact the Core sent, newest first, when it is read again only as the page reads it")
    func listFollowsTheCopy() async throws {
        let shack = try await LogbookShack()
        await shack.connect()
        let logbook = shack.logbook
        // As LogbookPage's task does: once as it opens, then each time the key moves.
        var read = logbook.listKey
        await logbook.refresh()
        #expect(logbook.total == 0)
        let invented = try LogbookShack.invented()
        try shack.log(invented)
        await shack.station.deliverLogbook()
        #expect(await shack.holds {
            if logbook.listKey != read {
                read = logbook.listKey
                await logbook.refresh()
            }
            return logbook.total == invented.count
        }, "the list stayed at \(logbook.total) of \(invented.count)")
        #expect(logbook.rows.count == LogbookModel.pageRows && logbook.rows.first?.call == "KH6QUP")
        await shack.app.disconnect()
    }

    // MARK: QRZ

    @Test("a station has what QRZ knows, its photo and heading; one press fills blanks and nothing else")
    func stationFromQrz() async throws {
        let shack = try await LogbookShack()
        let photo = Data([0xFF, 0xD8, 0xFF, 0xD9])
        shack.station.coreLog.setStation("K7QRC", ["call": "K7QRC", "name": "Enid Example", "city": "Example Hill", "state": "WA",
                                                   "grid": "CN87UO", "photoUrl": "https://example.invalid/k7qrc.jpg",
                                                   "lotw": "yes"], photo: photo)
        await shack.connect()
        let uid = try shack.log([["CALL": "K7QRC", "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW",
                                  "NAME": "Enid", "MY_GRIDSQUARE": "EM85AA"]])[0]
        await shack.tell()
        let logbook = shack.logbook
        await logbook.lookUp("K7QRC")
        let record = try #require(logbook.record("K7QRC"))
        #expect(logbook.photos["K7QRC"] == photo)
        var page = await logbook.station("K7QRC", contact: uid)
        let path = try #require(logbook.path(to: "K7QRC", page))
        #expect((300...320).contains(path.degrees), "\(path.degrees)")
        let contact = try #require(page.contact)
        let blanks = LogbookModel.blanks(of: contact, from: record)
        #expect(blanks == ["GRIDSQUARE": "CN87uo", "QTH": "Example Hill", "STATE": "WA"])
        #expect(LogbookModel.blanksText(blanks) == "grid, town, state")
        #expect(await logbook.fill(contact, from: record) == nil)
        page = await logbook.station("K7QRC", contact: uid)
        #expect(page.contact?.name == "Enid" && page.contact?.record["STATE"] == "WA")
        #expect(page.changes.first?.title == "Filled in K7QRC from QRZ")
        #expect(page.contact.map { LogbookModel.blanks(of: $0, from: record) } == [:])
        #expect(await shack.settle { shack.station.coreLog.contact(uid)?.fields["QTH"] == "Example Hill" })
        // QRZ does not have it, and QRZ cannot be asked: two different things.
        await logbook.lookUp("T8XX")
        #expect(logbook.lookups["T8XX"] == .unknown)
        shack.station.coreLog.refuseLookups("QRZ is not set up on this Core.")
        await logbook.lookUp("W2QRA")
        #expect(logbook.lookups["W2QRA"] == .failed("QRZ is not set up on this Core."))
        await shack.app.disconnect()
    }

    @Test("headings and distances over the globe")
    func paths() throws {
        let home = try #require(LogPath.Point(grid: "FN31"))
        let there = try #require(LogPath.Point(grid: "io91"))
        let london = try #require(LogPath(from: home, to: there))
        #expect(home == LogPath.Point(latitude: 41.5, longitude: -73))
        #expect(london.degrees == 52 && abs(london.kilometers - 5392.7) < 1)
        #expect(london.distanceText == "3,351 miles (5,393 km)")
        let sydney = try #require(LogPath(from: home, to: LogPath.Point(latitude: -33.5, longitude: 151)))
        #expect(sydney.degrees == 268 && abs(sydney.kilometers - 16077.2) < 1)
        #expect(LogPath(from: home, to: home) == nil)
        #expect(["", "FN", "F131", "FNAA", "SS11", "\u{00E9}\u{00E9}"].allSatisfy { LogPath.Point(grid: $0) == nil })
    }

    // MARK: Changing the log

    @Test("edit, delete and undo; an undo that is refused says why, and the list of changes has them all")
    func editDeleteUndo() async throws {
        let shack = try await LogbookShack()
        await shack.connect()
        let uid = try shack.log([["CALL": "W1QRA", "QSO_DATE": "20261220", "TIME_ON": "140320", "FREQ": "14.250000",
                                  "BAND": "20m", "MODE": "SSB", "NAME": "Alma"]], title: "Logged W1QRA")[0]
        await shack.tell()
        let logbook = shack.logbook
        let copy = try #require(logbook.client.copy)
        let first = try #require(try await copy.contact(uid))
        var draft = ContactDraft(first)
        draft.name = "Alma B"
        draft.megahertz = "7.2"
        let fields = try draft.changes(from: first)
        #expect(fields == ["NAME": "Alma B", "FREQ": "7.200", "BAND": "40m"])
        #expect(await logbook.edit(first, fields, title: "Edited W1QRA") == nil)
        let edited = try #require(try await copy.contact(uid))
        #expect(edited.band == "40m" && edited.name == "Alma B")
        #expect(await logbook.delete(edited) == nil)
        #expect(try await copy.contact(uid)?.deletedAt != nil)
        let done = try #require(logbook.done)
        #expect(done.text == "Deleted W1QRA, 2026-12-20.")

        // The edit cannot be undone while the delete stands.
        let groups = try await copy.groups(offset: 0, limit: 50)
        #expect(groups.map(\.title) == ["Deleted W1QRA", "Edited W1QRA", "Logged W1QRA"])
        #expect(groups.map(\.contacts) == [1, 1, 1] && groups.allSatisfy { !$0.isUndone })
        await logbook.undo(groups[1].id)
        #expect(logbook.undoRefusal == LogbookModel.Refusal(group: groups[1].id, reason:
            "W1QRA was changed after this. Undo that change first."))
        await logbook.undo(done.group)
        #expect(logbook.undoRefusal == nil && logbook.done == nil)
        #expect(try await copy.contact(uid)?.deletedAt == nil)
        await logbook.undo(groups[1].id)
        #expect(try await copy.contact(uid)?.band == "20m")
        let after = try await copy.groups(offset: 0, limit: 50)
        #expect(after.count == 5 && after.filter(\.isUndone).map(\.title) == ["Deleted W1QRA", "Edited W1QRA"])
        // A page of them, and the Core's own are named by their device.
        #expect(try await copy.groups(offset: 4, limit: 1).map(\.title) == ["Logged W1QRA"])
        #expect(after.last.map { LogbookText.by(device: $0.device, source: $0.source) } == "Bench tablet")
        #expect(await shack.settle { shack.station.coreLog.contact(uid)?.fields["BAND"] == "20m" })
        await shack.app.disconnect()
    }

    @Test("the edit sheet saves only what was changed, and says what it cannot take")
    func editorDraft() throws {
        let contact = LogContact(uid: UUID(), revision: 1, deletedAt: nil, record: AdifRecord(fields: [
            "CALL": "W6QUV", "QSO_DATE": "20210205", "TIME_ON": "155459", "FREQ": "21.074000", "BAND": "15m", "MODE": "MFSK",
            "SUBMODE": "FT4", "GRIDSQUARE": "DM04DP"]), place: LogPlace(), isConfirmed: false, needsYou: false, isWaiting: false)
        let same = ContactDraft(contact)
        #expect(same.date == "2021-02-05" && same.time == "15:54" && same.mode == "FT4" && same.megahertz == "21.074")
        #expect(try same.changes(from: contact) == [:])
        func changed(_ edit: (inout ContactDraft) -> Void) throws -> [String: String] {
            var draft = same
            edit(&draft)
            return try draft.changes(from: contact)
        }
        #expect(try changed { $0.time = "15:59" } == ["TIME_ON": "155900"])
        #expect(try changed { $0.date = "2021-02-06" } == ["QSO_DATE": "20210206"])
        #expect(try changed { $0.mode = "lsb" } == ["MODE": "SSB", "SUBMODE": "LSB"])
        #expect(try changed { $0.mode = "CW" } == ["MODE": "CW", "SUBMODE": ""])
        #expect(try changed { $0.megahertz = "" } == ["FREQ": ""])
        #expect(try changed { $0.call = "w6quw" } == ["CALL": "W6QUW"])
        #expect(try changed { $0.grid = "" } == ["GRIDSQUARE": ""])
        for (edit, reason) in [
            ({ $0.call = "" }, "Enter a callsign."),
            ({ $0.time = "25:00" }, "Enter the date as 2026-12-20 and the time as 22:33, in UTC."),
            ({ $0.mode = " " }, "Enter a mode."),
            ({ $0.megahertz = "ten" }, "Enter the frequency in MHz, such as 14.250."),
            ({ $0.megahertz = "13.5" }, "13.500 MHz is not in an amateur band."),
        ] as [((inout ContactDraft) -> Void, String)] {
            #expect(throws: ContactDraft.Problem(text: reason)) { try changed(edit) }
        }
    }

    // MARK: No connection

    @Test("without a connection the log is read and changed; what needs one says so; details follow, blanks only")
    func offline() async throws {
        let shack = try await LogbookShack()
        let logbook = shack.logbook
        #expect(logbook.reason == "Core offline")
        logbook.noSignal = true
        #expect(logbook.reason == "No signal")
        let uid = UUID()
        try await logbook.save(ChangeSet(title: "Logged K7QRC", ContactChange(uid: uid, action: .add, fields: [
            "CALL": "K7QRC", "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW", "NAME": "Enid"])))
        await logbook.refresh()
        #expect(logbook.total == 1 && logbook.rows.first?.isWaiting == true && logbook.client.waiting == 1)
        let contact = try #require(logbook.rows.first)
        #expect(await logbook.edit(contact, ["COMMENT": "Invented"], title: "Edited K7QRC") == nil)
        await logbook.lookUp("K7QRC")
        #expect(logbook.lookups.isEmpty, "QRZ is not asked without a Core")

        logbook.noSignal = false
        shack.station.coreLog.setStation("K7QRC", ["call": "K7QRC", "name": "Enid Example", "city": "Example Hill", "grid": "CN87UO"])
        await shack.connect()
        #expect(logbook.reason == nil)
        #expect(await shack.settle { shack.station.coreLog.contact(uid)?.fields["QTH"] == "Example Hill" })
        let core = try #require(shack.station.coreLog.contact(uid)).fields
        #expect(core["NAME"] == "Enid" && core["GRIDSQUARE"] == "CN87uo" && core["COMMENT"] == "Invented")
        // Once: the same contact is not looked up at the next connection.
        await logbook.filledForTesting()
        let asked = shack.station.coreLog.requests.filter { $0 == "lookup" }.count
        #expect(asked == 1)
        await shack.app.disconnect()
        #expect(logbook.reason == "Core offline")
        await logbook.refresh()
        #expect(logbook.total == 1, "the copy stays")
    }

    // MARK: Changes

    @Test("a row of Changes names who it was about, and one press made in parts is one row with one Undo")
    func changes() async throws {
        func words(_ title: String, _ call: String?, _ action: LogAction = .add, contacts: Int = 1) -> [String] {
            let words = LogbookText.change(LogChangeGroup(id: UUID(), title: title, madeAt: Date(), device: "", source: .operator,
                                                          contacts: contacts, contact: UUID(), call: call, action: action,
                                                          isUndone: false, isWaiting: false))
            return [words.title, words.detail]
        }
        #expect(words("Logged W1QRA", "W1QRA") == ["Logged W1QRA", ""])
        #expect(words("Logged", "W1QRA") == ["Logged W1QRA", ""])
        #expect(words("", "W1QRA", .delete) == ["Deleted W1QRA", ""])
        #expect(words("", "", .edit) == ["Changed a contact without a callsign", ""])
        #expect(words("Logged", nil) == ["Logged a contact this \(LogbookText.here) no longer has", ""])
        #expect(words("Grid corrected", "W1QRA", .edit) == ["Grid corrected", "W1QRA"])
        #expect(words("Grid corrected", nil, .edit) == ["Grid corrected", "A contact this \(LogbookText.here) no longer has"])
        #expect(words("Logged", "W1QRA", contacts: 50) == ["Logged 50 contacts", "W1QRA and 49 more"])
        #expect(words("Imported 1,200 contacts", "W1QRA", contacts: 1200) == ["Imported 1,200 contacts", "W1QRA and 1,199 more"])
        #expect(words("Moved to 40m", "W1QRA", .edit, contacts: 3) == ["Moved to 40m", "3 contacts"])
        #expect(words("Cleared", nil, contacts: 0) == ["Cleared", ""])

        let shack = try await LogbookShack(), logbook = shack.logbook
        await shack.connect()
        try shack.log(try LogbookShack.invented(), title: "Imported 200 contacts")
        await shack.tell()
        let groups = try #require(try await logbook.client.copy?.groups(offset: 0, limit: 100))
        let count = try LogbookShack.invented().count
        #expect(groups.count == 1 && groups.first?.contacts == count)
        await logbook.undo(try #require(groups.first).id)
        #expect(logbook.undoRefusal == nil)
        await logbook.refresh()
        #expect(logbook.total == 0, "one Undo takes back all of it")
    }

    // MARK: Questions

    @Test("an older Core says so on an empty log too, and in the log form in whole sentences")
    func olderCore() async throws {
        let shack = try await LogbookShack(additions: []), here = LogbookText.here
        await shack.connect(as: .needsCoreUpdate)
        let size = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first?.screen.bounds.size ?? .zero
        try await LogbookWindow.open(shack, size) { page in
            #expect(page.element("logbook.waiting")?.accessibilityLabel?.contains("saved on this \(here).") == true)
        }
        shack.app.logEntry.call = "K4QSH"
        #expect(shack.app.logEntry.lookupNote
            == "This Core needs an update for the logbook. The contact is saved on this \(here), and QRZ fills in the rest later.")
        await shack.app.disconnect()
    }

    @Test("contacts the Core's older log is without are offered: added with one Undo, or left out, which can be taken back")
    func onlyHere() async throws {
        let shack = try await LogbookShack(), core = shack.station.coreLog, logbook = shack.logbook, here = LogbookText.here
        await shack.connect()
        func contact(_ call: String) -> [String: String] {
            ["CALL": call, "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW"]
        }
        try shack.log([contact("K1QSH")])
        await shack.tell()
        let backup = core.backup()
        try shack.log((2...9).map { contact("K\($0)QSH") })
        await shack.tell()
        #expect(logbook.onlyHereTitle == nil)
        // The Core's computer took back an older file, and says nothing.
        core.putBack(backup)
        try shack.log([contact("W1QRA")])
        await shack.station.deliverLogbook()
        #expect(await shack.settle { logbook.client.onlyHere.count == 8 && logbook.client.state == .ready })
        await logbook.refresh()
        #expect(Set(logbook.rows.map(\.call)) == ["K1QSH", "W1QRA"], "nothing is added without a yes")
        #expect(logbook.onlyHereTitle == "8 contacts are only on this \(here).")
        #expect(logbook.onlyHereText.hasPrefix("The Core's log is without them: K") && logbook.onlyHereText.hasSuffix(" and 2 more."),
                "\(logbook.onlyHereText)")
        // The offer says it all; that the Core has another log follows once it is answered.
        #expect(logbook.client.notices == [LogbookCopy.anotherLogText] && logbook.notices.isEmpty)
        logbook.dismissNotices()
        await logbook.leaveOnlyHere()
        #expect(logbook.notices == [LogbookCopy.anotherLogText])
        #expect(logbook.onlyHereTitle == nil && logbook.done?.text == "Left out. They are still kept on this \(here).")
        await logbook.undo(try #require(logbook.done).group)
        #expect(logbook.onlyHereTitle != nil && logbook.done == nil && logbook.notices.isEmpty)
        await logbook.addOnlyHere()
        #expect(logbook.done?.text == "Added 8 contacts to the log." && logbook.onlyHereTitle == nil, "\(logbook.onlyHereProblem ?? "")")
        #expect(logbook.notices.count == 1)
        logbook.dismissNotices()
        #expect(logbook.notices.isEmpty && logbook.client.notices.isEmpty)
        #expect(await shack.settle { logbook.client.waiting == 0 && core.head == 10 })
        await logbook.undo(try #require(logbook.done).group)
        await logbook.refresh()
        #expect(logbook.total == 2 && logbook.onlyHereTitle == nil)
        await shack.app.disconnect()
    }

    @Test("while the Core has no log it can use, the page says so and logging goes on; with an older backup nothing is lost or logged twice")
    func coreHasNoLog() async throws {
        let shack = try await LogbookShack(), core = shack.station.coreLog, logbook = shack.logbook, here = LogbookText.here
        func contact(_ call: String) -> [String: String] {
            ["CALL": call, "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW"]
        }
        func save(_ call: String) async throws {
            _ = try await logbook.save(ChangeSet(title: "Logged \(call)", ContactChange(uid: UUID(), action: .add, fields: contact(call))))
        }
        let help = "On a computer, open the logbook and choose a backup under Backups."
        await shack.connect()
        try shack.log([contact("K1QSH")])
        await shack.tell()
        let backup = core.backup()
        try shack.log([contact("K2QSH")])
        await shack.tell()
        #expect(logbook.coreProblemText == nil)

        core.loseLog("The log file is missing or empty.")
        await shack.station.deliverLogbook()
        #expect(await shack.settle { logbook.coreProblemText != nil })
        #expect(logbook.coreProblemText == "Your contacts are safe on this \(here). New ones wait here. \(help)")
        try await save("W1QRA")
        #expect(logbook.coreProblemText == "Your contacts are safe on this \(here). 1 contact waits here to be sent. \(help)")
        try await save("W2QRA")
        #expect(logbook.coreProblemText == "Your contacts are safe on this \(here). 2 contacts wait here to be sent. \(help)")
        await logbook.refresh()
        #expect(logbook.total == 4 && logbook.reason == nil)
        let size = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first?.screen.bounds.size ?? .zero
        for (route, id) in [([ToolsTab.Page.logbook], "logbook.coreProblem"), ([.logbook, .logbookSettings], "logSettings.coreProblem")] {
            try await LogbookWindow.open(shack, size, route: route) { page in
                #expect(page.element(id) != nil && page.element("logbook.waiting") == nil)
                #expect(page.element("\(id).button") == nil)
            }
        }

        core.use(backup)
        await shack.station.deliverLogbook()
        #expect(await shack.settle { logbook.client.waiting == 0 && logbook.client.onlyHere.count == 1 })
        #expect(logbook.coreProblemText == nil && logbook.onlyHereTitle == "1 contact is only on this \(here).")
        try await LogbookWindow.open(shack, size) { page in
            #expect(page.element("logbook.coreProblem") == nil && page.element("logbook.onlyHere") != nil)
        }
        await logbook.addOnlyHere()
        #expect(await shack.settle { logbook.client.waiting == 0 && core.head == 4 })
        await logbook.refresh()
        #expect(logbook.rows.map(\.call).sorted() == ["K1QSH", "K2QSH", "W1QRA", "W2QRA"])
        await shack.app.disconnect()
        #expect(logbook.coreProblemText == nil, "offline, nobody says it")
    }

    @Test("a phone that never had the Core's log does not say that contacts are safe on it")
    func coreHasNoLogFromTheStart() async throws {
        let shack = try await LogbookShack(), logbook = shack.logbook
        shack.station.coreLog.loseLog("The log file is missing or empty.")
        await shack.connect()
        #expect(await shack.settle { logbook.coreProblemText != nil })
        #expect(logbook.coreProblemText == "New ones wait here. On a computer, open the logbook and choose a backup under Backups.")
        await shack.app.disconnect()
    }

    @Test("details of another callsign than the one asked for are not filled in")
    func anotherCall() async throws {
        let shack = try await LogbookShack(), logbook = shack.logbook
        shack.station.coreLog.setStation("K7QRC", ["call": "K7QRX", "name": "Somebody Else"])
        shack.station.coreLog.setStation("W1QRA", ["call": "W1QRA", "name": "Alma Example"])
        let entry = shack.app.logEntry
        entry.choose(other: true)
        entry.chooseBand("20m")
        for call in ["K7QRC", "W1QRA"] {
            entry.call = call
            #expect(await entry.log(), "\(entry.problem ?? "")")
        }
        await shack.connect()
        func name(_ call: String) async -> String? {
            try? await logbook.client.copy?.page(LogFilter(text: call), offset: 0, limit: 1).rows.first?.name
        }
        #expect(await shack.holds { await name("W1QRA") == "Alma Example" })
        #expect(await name("K7QRC") == "")
        await shack.app.disconnect()
    }

    @Test("a question shows on the row, the dot and the contact, and an answer ends it")
    func questions() async throws {
        let shack = try await LogbookShack()
        await shack.connect()
        #expect(LogbookModel.questionsText(shack.logbook.questions) == nil)
        let uids = try await shack.ask()
        let logbook = shack.logbook
        #expect(logbook.questions == 1 && LogbookModel.questionsText(1) == "1 question")
        #expect(LogbookModel.questionsText(2) == "2 questions")
        let question = try #require(logbook.openQuestions.first)
        #expect(question.kind == .sameContact && Set(question.contacts) == Set(uids))
        #expect(LogbookText.question(question).title == "W1QRA was logged on two devices.")
        #expect(logbook.rows.count == 2 && logbook.rows.allSatisfy(\.needsYou))
        #expect(await logbook.answer(question, .keepOne) == nil)
        #expect(await shack.settle { logbook.questions == 0 })
        await logbook.refresh()
        #expect(logbook.total == 1 && logbook.openQuestions.isEmpty)
        #expect(logbook.rows.first?.name == "Alma" && logbook.rows.first?.record["COMMENT"].isEmpty == false)
        // Answered already: the Core's reason, in its words.
        #expect(await logbook.answer(question, .keepBoth) == "This question was already answered.")
        await shack.app.disconnect()
        #expect(await logbook.answer(question, .keepBoth) == "Core offline")
    }

    @Test("Tools lists the Logbook first and always open, and a kept place under it comes back to its list")
    func toolsRow() throws {
        for connected in [false, true] {
            let row = try #require(StationToolList.entries(tools: nil, connected: connected, olderCore: connected).first)
            #expect(row.id == "logbook" && row.title == "Logbook" && row.enabled && row.page == .logbook && row.tag == .both)
        }
        #expect(ToolsTab.Page(.logbook) == .logbook && ToolsTab.Page.logbook.title == "Logbook")
        #expect(ToolsTab.Page.logbookStation(call: "W1QRA", contact: nil).title == "W1QRA")
    }
}
