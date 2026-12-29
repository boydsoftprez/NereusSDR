// NereusSDR for iOS: the station logbook as the screens read it: the list, what QRZ knows of a station, and every change
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusLink
import NereusMirror
import NereusModels
import Observation
import os
import UIKit

/// The app's one logbook, for the Core it is on (spec sections 9.1 and 9.5).
/// It reads this phone's copy of the log, so the list, a station's earlier
/// contacts, edits and undo need no connection. QRZ, the beam and answers to
/// questions do, and ``reason`` says what is missing.
///
/// Nothing here opens a screen. A question that arrives only moves
/// ``questions``, which the screens show where they are.
@MainActor
@Observable
final class LogbookModel {
    /// What is known of a callsign from QRZ.
    enum Lookup: Equatable {
        case asking
        case found(StationRecord)
        /// QRZ does not have the callsign.
        case unknown
        /// Why QRZ could not be asked, in plain words.
        case failed(String)
    }

    /// What this phone's log says of a callsign.
    struct Station: Equatable {
        /// The contact the page is about; nil when it is about the station.
        var contact: LogContact?
        /// The other contacts with it, newest first.
        var earlier: [LogContact] = []
        /// What happened to the contact, newest first.
        var changes: [LogChange] = []
        var status = WorkedStatus()
        /// Where this station is, for the heading; empty when the log does not say.
        var homeGrid = ""

        var all: [LogContact] { (contact.map { [$0] } ?? []) + earlier }
    }

    /// A change just made that one press takes back.
    struct Done: Equatable {
        let group: UUID
        let text: String
        /// Contacts that were left out of the log, by the number that brings the question back.
        var leftOut: Int64?
    }

    struct Refusal: Equatable {
        let group: UUID
        let reason: String
    }

    static let noSignalReason = "No signal"
    static let pageRows = 100
    /// The bands the list can be cut to, as the mockup has them.
    static let bands = ["160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m", "2m", "70cm"]

    private static let logger = Logger(subsystem: "NereusSDR", category: "logbook")

    let client: LogbookClient
    /// The phone itself has no network, so the Core is not to blame.
    var noSignal = false

    // MARK: The list

    var search = "" {
        didSet {
            if search != oldValue {
                shown = Self.pageRows
            }
        }
    }
    /// The band the list is cut to; nil shows all.
    var band: String? {
        didSet {
            if band != oldValue {
                shown = Self.pageRows
            }
        }
    }
    /// The state the list is cut to, opened from Worked All States; nil shows all.
    var state: LogAwards.Entry? {
        didSet {
            if state != oldValue {
                shown = Self.pageRows
            }
        }
    }
    /// The iPad's list: its order, and whether what is confirmed is left out.
    var sort = LogSort() {
        didSet {
            if sort != oldValue {
                shown = Self.pageRows
            }
        }
    }
    var unconfirmed = false {
        didSet {
            if unconfirmed != oldValue {
                shown = Self.pageRows
            }
        }
    }
    private var shown = LogbookModel.pageRows
    private(set) var rows: [LogContact] = []
    private(set) var total = 0
    private(set) var openQuestions: [LogQuestion] = []
    /// The callsign typed in the box, and what the log says of it; nil when the box holds something else.
    private(set) var entered: (call: String, station: Station)?

    // MARK: Stations and changes

    private(set) var lookups: [String: Lookup] = [:]
    private(set) var photos: [String: Data] = [:]
    /// The contact whose edit sheet is open.
    var editing: LogContact?
    /// The question of a contact whose sheet is open.
    var asking: LogQuestion?
    /// The delete just made, with its Undo.
    private(set) var done: Done?
    /// Why the last undo was not made.
    private(set) var undoRefusal: Refusal?
    /// Why the contacts that are only on this device were not added or left out.
    private(set) var onlyHereProblem: String?

    /// The Core's word on whether contacts deleted here are deleted from Wavelog too; nil before it said.
    private var wavelogDeletes: Bool?

    @ObservationIgnored let folder: URL
    /// A Core can be asked again.
    @ObservationIgnored var whenReady: () -> Void = {}
    /// The station's own grid square from the Core's settings; empty when not known.
    @ObservationIgnored var stationGrid: () -> String = { "" }
    /// The Core whose log is shown, by the identity it is paired by.
    private(set) var core: String?
    /// Contacts logged without the Core, by Core, that still get their QRZ details.
    @ObservationIgnored private var wanted: [String: [UUID]] = [:]
    @ObservationIgnored private var filling: Task<Void, Never>?
    /// There is more to fill in than what is being filled in now.
    @ObservationIgnored private var fillsAgain = false
    /// Contacts whose Undo is on the screen. Their details wait: filling
    /// them in is a change after the one Undo takes back, which it would refuse.
    @ObservationIgnored private var held: Set<UUID> = []

    init(client: LogbookClient, folder: URL) {
        self.client = client
        self.folder = folder
        if let data = try? Data(contentsOf: wantedFile) {
            wanted = (try? JSONDecoder().decode([String: [UUID]].self, from: data)) ?? [:]
        }
    }

    /// Where the app keeps its copies of the Cores' logs.
    static var appFolder: URL {
        #if DEBUG
        if ProcessInfo.processInfo.arguments.contains(UITestBand.logArgument) {
            return FileManager.default.temporaryDirectory.appendingPathComponent("logbook-\(UUID().uuidString)", isDirectory: true)
        }
        #endif
        return URL.applicationSupportDirectory.appendingPathComponent("Logbook", isDirectory: true)
    }

    /// The Cores whose log was found on this phone; a copy stays.
    @ObservationIgnored private var copied: Set<String> = []

    /// A Core's log was copied to this phone, and can be read and added to without the Core.
    func hasLog(core identity: String) -> Bool {
        if !copied.contains(identity), LogbookClient.hasLog(in: folder, core: identity) {
            copied.insert(identity)
        }
        return copied.contains(identity)
    }

    // MARK: Feeding

    /// Shows the log of a Core, by the identity it is paired by; nil when it was removed.
    func use(core identity: String?) async {
        if identity != core {
            core = identity
            filling?.cancel()
            filling = nil
            fillsAgain = false
            held = []
            lookups = [:]
            photos = [:]
            done = nil
            undoRefusal = nil
            onlyHereProblem = nil
            editing = nil
            entered = nil
            wavelogDeletes = nil
        }
        await client.use(core: identity)
        fillWanted()
    }

    /// One session event, after the mirror and the commands had it.
    func handle(_ event: StationSession.Event) {
        let before = client.state
        client.handle(event)
        guard client.state != before else {
            return
        }
        if client.state == .ready {
            // What could not be asked before can be asked again.
            lookups = lookups.filter { if case .found = $0.value { true } else { false } }
            fillWanted()
            whenReady()
        }
    }

    // MARK: What is waiting and why

    /// Why QRZ and answers cannot be asked for now, or nil.
    var reason: String? {
        client.state == .offline && noSignal ? Self.noSignalReason : client.unavailableReason
    }

    var questions: Int { client.questions }

    /// "1 question", or nil without one.
    static func questionsText(_ count: Int) -> String? {
        count == 0 ? nil : count == 1 ? "1 question" : "\(count) questions"
    }

    /// Moves when the list must be read again.
    var listKey: String { "\(client.revision)|\(shown)|\(sort.column)|\(sort.descending)|\(filterKey)" }

    /// Moves when the list shows other contacts, not when it is only read again.
    var filterKey: String { "\(unconfirmed)|\(band ?? "")|\(state?.key ?? "")|\(search)" }

    /// What the list is cut to.
    private var filter: LogFilter {
        var filter = LogFilter(text: search)
        filter.bands = band.map { [$0] } ?? []
        filter.confirmed = unconfirmed ? false : nil
        if let state {
            // As the award counts them: the District of Columbia with Maryland, and no other country's "CA".
            filter.states = state.key == "MD" ? ["MD", "DC"] : [state.key]
            filter.countries = ["United States", "Alaska", "Hawaii"]
        }
        return filter
    }

    /// Every contact the list is cut to, however much of it is on screen.
    func everything() async -> [UUID] { (try? await client.copy?.identities(filter)) ?? [] }

    func refresh() async {
        guard let copy = client.copy else {
            rows = []
            total = 0
            openQuestions = []
            entered = nil
            return
        }
        let call = Self.callsign(in: search)
        do {
            let page = try await copy.page(filter, sort: sort, offset: 0, limit: shown)
            let open = try await copy.questions()
            var typed: (String, Station)?
            if let call {
                typed = (call, await station(call, contact: nil))
            }
            guard !Task.isCancelled else {
                return
            }
            rows = page.rows
            total = page.total
            openQuestions = open
            entered = typed
        } catch {
            Self.logger.error("The logbook list could not be read")
        }
    }

    /// Reads the open questions alone, for a page beside the list.
    func readQuestions() async {
        if let open = try? await client.copy?.questions(), open != openQuestions {
            openQuestions = open
        }
    }

    /// The last row came on screen: the list goes on.
    func showMore() {
        if rows.count >= shown, rows.count < total {
            shown += Self.pageRows
        }
    }

    // MARK: A station

    /// The text as a callsign when it is shaped like one: a digit with
    /// letters after it, and a prefix or `/P` beside it. A band is not one.
    nonisolated static func callsign(in text: String) -> String? {
        let call = text.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        let shape = /([A-Z0-9]{1,4}\/)?(?=[0-9]?[A-Z])[A-Z0-9]{1,3}[0-9][A-Z0-9]{0,3}[A-Z](\/[A-Z0-9]{1,4})?/
        guard (3...15).contains(call.count), call.contains(where: \.isLetter), call.wholeMatch(of: shape) != nil else {
            return nil
        }
        return call
    }

    /// What this phone's log says of a callsign, and of one contact with it;
    /// `band` and `modeGroup` are what a new contact would be on.
    func station(_ call: String, contact uid: UUID?, band: String = "", modeGroup: String = "") async -> Station {
        var out = Station()
        guard let copy = client.copy else {
            return out
        }
        do {
            if let uid {
                out.contact = try await copy.contact(uid)
                out.changes = try await copy.history(of: uid).reversed()
            }
            out.earlier = try await copy.contacts(with: call).filter { $0.uid != uid }
            out.status = try await copy.worked(call: call, band: band, modeGroup: modeGroup, now: Date())
            out.homeGrid = stationGrid()
            if out.homeGrid.isEmpty {
                // The square the newest contact was logged from.
                out.homeGrid = try await copy.page(LogFilter(), offset: 0, limit: 1).rows.first?.record["MY_GRIDSQUARE"] ?? ""
            }
        } catch {
            Self.logger.error("A station's contacts could not be read")
        }
        return out
    }

    /// Asks QRZ about a callsign, through the Core, unless it was answered already.
    func lookUp(_ call: String) async {
        guard reason == nil else {
            return
        }
        switch lookups[call] {
        case .asking, .found:
            return
        case .unknown, .failed, nil:
            break
        }
        lookups[call] = .asking
        let asked = core
        do {
            let record = try await client.lookup(call)
            guard asked == core else {
                return
            }
            lookups[call] = record.map(Lookup.found) ?? .unknown
            if record?.photoUrl?.isEmpty == false, let photo = try? await client.photo(call), asked == core {
                photos[call] = photo
            }
        } catch {
            if asked == core {
                lookups[call] = .failed(Self.words(error))
            }
        }
    }

    func record(_ call: String) -> StationRecord? {
        if case .found(let record)? = lookups[call] {
            return record
        }
        return nil
    }

    /// The way to a station from here: from what QRZ knows, else from the grid in the log.
    func path(to call: String, _ station: Station) -> LogPath? {
        guard let home = LogPath.Point(grid: station.homeGrid) else {
            return nil
        }
        let record = record(call)
        var there: LogPath.Point?
        if let lat = record?.lat.flatMap(Double.init), let lon = record?.lon.flatMap(Double.init),
           abs(lat) <= 90, abs(lon) <= 180, lat != 0 || lon != 0 {
            there = LogPath.Point(latitude: lat, longitude: lon)
        }
        there = there ?? LogPath.Point(grid: record?.grid ?? "")
            ?? station.all.lazy.compactMap { LogPath.Point(grid: $0.record["GRIDSQUARE"]) }.first
        return there.flatMap { LogPath(from: home, to: $0) }
    }

    // MARK: Changing the log

    /// Saves changes here and sends them when there is a Core. It throws
    /// when nothing was saved, also when the log refused it. New contacts
    /// saved without the Core get their QRZ details later; `detailsLater`
    /// asks that too for one saved before QRZ answered. With `held` they
    /// wait until ``letGo(_:)``.
    func save(_ set: ChangeSet, detailsLater: Bool = false, held holds: Bool = false) async throws {
        let away = client.state != .ready || detailsLater
        let added = set.changes.filter { $0.action == .add }.map(\.uid)
        if holds {
            held.formUnion(added)
        }
        let result: ApplyResult
        do {
            result = try await client.save(set)
        } catch {
            held.subtract(added)
            throw error
        }
        guard result.status != .refused else {
            held.subtract(added)
            throw LogbookError.refused(result.reason)
        }
        if away, let core, !added.isEmpty, set.source == .operator {
            wanted[core, default: []] += added
            keepWanted()
            fillWanted()
        }
    }

    /// The Undo of a contact just logged is gone: its details are filled in now.
    func letGo(_ contact: UUID) {
        if held.remove(contact) != nil {
            fillWanted()
        }
    }

    /// Saves an edit; the reason when it was not saved.
    func edit(_ contact: LogContact, _ fields: [String: String], title: String) async -> String? {
        do {
            try await save(ChangeSet(title: title, ContactChange(uid: contact.uid, action: .edit, base: contact.revision,
                                                                 fields: fields)))
            return nil
        } catch {
            return Self.words(error)
        }
    }

    /// Contacts deleted here are deleted from Wavelog too; the question before says so.
    var deletesInWavelog: Bool { wavelogDeletes ?? client.hasWavelog }

    /// Asks the Core, before a delete can be asked for, so the question has it by the time it is put.
    func learnOfWavelog() async {
        let asked = core
        if let known = await client.deletesInWavelog(), core == asked {
            wavelogDeletes = known
        }
    }

    /// Moves a contact to Deleted; the reason when it was not.
    func delete(_ contact: LogContact) async -> String? { await delete([contact]) }

    /// Moves contacts to Deleted as one change, which one Undo takes back; the reason when they were not.
    func delete(_ contacts: [LogContact]) async -> String? {
        guard let first = contacts.first else {
            return nil
        }
        let one = contacts.count == 1
        let set = ChangeSet(title: "Deleted \(one ? first.call : LogbookText.contacts(contacts.count))",
                            changes: contacts.map { ContactChange(uid: $0.uid, action: .delete, base: $0.revision) })
        do {
            try await save(set)
            done = Done(group: set.group, text: one ? "Deleted \(first.call), \(LogbookText.day(first))."
                : "Deleted \(LogbookText.contacts(contacts.count)).")
            undoRefusal = nil
            return nil
        } catch {
            return Self.words(error)
        }
    }

    /// Moves many contacts to Deleted as one change, which one Undo takes back; the reason when they were not.
    func delete(all chosen: Set<UUID>) async -> String? {
        do {
            guard let copy = client.copy else {
                throw LogbookError.noCore
            }
            let there = try await copy.revisions(of: chosen)
            if there.count == 1, let one = try await copy.contact(there[0].uid) {
                return await delete([one])
            }
            guard !there.isEmpty else {
                return nil
            }
            let set = ChangeSet(title: "Deleted \(LogbookText.contacts(there.count))",
                                changes: there.map { ContactChange(uid: $0.uid, action: .delete, base: $0.revision) })
            try await save(set)
            done = Done(group: set.group, text: "Deleted \(LogbookText.contacts(there.count)).")
            undoRefusal = nil
            return nil
        } catch {
            return Self.words(error)
        }
    }

    // MARK: The Core has no log

    static let coreProblemTitle = "The Core has no log it can use."

    /// What to do while the Core has no log it can use, and what becomes of
    /// the contacts here; nil while it has one.
    var coreProblemText: String? {
        guard client.coreHasNoLog else {
            return nil
        }
        let help = "On a computer, open the logbook and choose a backup under Backups."
        guard client.copy != nil else {
            // Nothing can be said of a copy that cannot be opened.
            return help
        }
        let waits = client.waiting == 0 ? "New ones wait here."
            : "\(LogbookText.contacts(client.waiting)) \(client.waiting == 1 ? "waits" : "wait") here to be sent."
        // Before the first copy there are none here but the new ones.
        let isCopied = core.map { hasLog(core: $0) } ?? false
        return (isCopied ? "Your contacts are safe on this \(LogbookText.here). " : "") + "\(waits) \(help)"
    }

    // MARK: Contacts that are only on this device

    /// "3 contacts are only on this phone.", or nil where there are none.
    var onlyHereTitle: String? {
        let count = client.onlyHere.count
        return count == 0 ? nil : "\(LogbookText.contacts(count)) \(count == 1 ? "is" : "are") only on this \(LogbookText.here)."
    }

    /// What the Core did not do, and that it has another log. The offer says
    /// the latter in its own words, so that waits until the offer is answered.
    var notices: [String] {
        onlyHereTitle == nil ? client.notices : client.notices.filter { $0 != LogbookCopy.anotherLogText }
    }

    func dismissNotices() { client.dismissNotices(notices) }

    /// "The Core's log is without them: K1QSH, K2QSH and 4 more."
    var onlyHereText: String {
        let only = client.onlyHere, more = only.count - only.calls.count
        let calls = only.calls.joined(separator: ", ") + (more > 0 ? " and \(more) more" : "")
        return "The Core's log is without \(only.count == 1 ? "it" : "them"): \(calls)."
    }

    func addOnlyHere() async {
        let here = LogbookText.here
        do {
            let added = try await client.addOnlyHere { "Added \(LogbookText.contacts($0)) that \($0 == 1 ? "was" : "were") only on this \(here)" }
            if let added {
                done = Done(group: added.group, text: "Added \(LogbookText.contacts(added.count)) to the log.")
            }
            (onlyHereProblem, undoRefusal) = (nil, nil)
        } catch {
            onlyHereProblem = Self.words(error)
        }
    }

    func leaveOnlyHere() async {
        do {
            let count = client.onlyHere.count, number = try await client.leaveOnlyHere()
            done = Done(group: UUID(), text: "Left out. \(count == 1 ? "It is" : "They are") still kept on this \(LogbookText.here).",
                        leftOut: number)
            (onlyHereProblem, undoRefusal) = (nil, nil)
        } catch {
            onlyHereProblem = Self.words(error)
        }
    }

    /// The changes to contacts that wait on this device for a Core, also one that is not the chosen one.
    func waiting(core identity: String) -> Int {
        identity == core && client.copy != nil ? client.waiting : LogbookClient.waiting(in: folder, core: identity) ?? 0
    }

    /// Takes back a group of changes, or keeps why it could not.
    func undo(_ group: UUID) async {
        do {
            if let left = done, left.group == group, let number = left.leftOut {
                try await client.askAgain(number)
                done = nil
                return
            }
            let result = try await client.undo(group)
            guard result.status != .refused else {
                throw LogbookError.refused(result.reason)
            }
            undoRefusal = nil
            if done?.group == group {
                done = nil
            }
        } catch {
            undoRefusal = Refusal(group: group, reason: Self.words(error))
        }
    }

    func dismissDone() {
        done = nil
        undoRefusal = nil
    }

    /// Answers a question; the reason when the Core did not take it.
    func answer(_ question: LogQuestion, _ answer: QuestionAnswer, picks: [String: LogQuestion.Pick] = [:]) async -> String? {
        if let reason {
            return reason
        }
        do {
            try await client.answer(question, answer, picks: picks)
            return nil
        } catch {
            return Self.words(error)
        }
    }

    // MARK: Details from QRZ

    /// What QRZ knows that the contact does not have, by ADIF name.
    static func blanks(of contact: LogContact, from record: StationRecord) -> [String: String] {
        let known = ["NAME": record.name, "GRIDSQUARE": record.grid.map(LogText.grid), "QTH": record.city, "STATE": record.state]
        return known.compactMapValues { $0?.trimmingCharacters(in: .whitespacesAndNewlines) }
            .filter { !$0.value.isEmpty && contact.record[$0.key].trimmingCharacters(in: .whitespacesAndNewlines).isEmpty }
    }

    /// "name, grid" for the button that fills them.
    static func blanksText(_ blanks: [String: String]) -> String {
        [("NAME", "name"), ("GRIDSQUARE", "grid"), ("QTH", "town"), ("STATE", "state")]
            .filter { blanks[$0.0] != nil }.map(\.1).joined(separator: ", ")
    }

    func fill(_ contact: LogContact, from record: StationRecord) async -> String? {
        await edit(contact, Self.blanks(of: contact, from: record), title: "Filled in \(contact.call) from QRZ")
    }

    private var wantedFile: URL { folder.appendingPathComponent("details-wanted.json") }

    private func keepWanted() {
        do {
            try JSONEncoder().encode(wanted).write(to: wantedFile, options: .atomic)
        } catch {
            Self.logger.error("Which contacts still get their QRZ details could not be kept")
        }
    }

    /// Contacts logged with no Core get their QRZ details now, blanks only.
    private func fillWanted() {
        guard client.state == .ready, let core, wanted[core]?.contains(where: { !held.contains($0) }) == true, client.copy != nil else {
            return
        }
        guard filling == nil else {
            fillsAgain = true
            return
        }
        filling = Task { [weak self] in
            await self?.fillAll(of: core)
            if !Task.isCancelled {
                self?.filling = nil
                if self?.fillsAgain == true {
                    self?.fillsAgain = false
                    self?.fillWanted()
                }
            }
        }
    }

    private func fillAll(of core: String) async {
        for uid in wanted[core] ?? [] where !held.contains(uid) {
            guard !Task.isCancelled, client.state == .ready, let copy = client.copy else {
                return
            }
            do {
                if let contact = try await copy.contact(uid), contact.deletedAt == nil,
                   let record = try await client.lookup(contact.call),
                   // Only what is known of this callsign, never of another one.
                   record.call?.trimmingCharacters(in: .whitespacesAndNewlines).uppercased() == contact.call,
                   // Read again: it may have been edited while QRZ was asked.
                   let now = try await copy.contact(uid), now.deletedAt == nil, now.call == contact.call {
                    guard !Task.isCancelled else {
                        return
                    }
                    let blanks = Self.blanks(of: now, from: record)
                    if !blanks.isEmpty {
                        try await save(ChangeSet(title: "Filled in \(now.call) from QRZ",
                                                 ContactChange(uid: uid, action: .edit, base: now.revision, fields: blanks)))
                    }
                }
            } catch LogbookError.refused {
                // QRZ cannot answer for it now; the next connection asks again.
                continue
            } catch {
                return
            }
            wanted[core]?.removeAll { $0 == uid }
            keepWanted()
        }
    }

    /// Waits until the details were filled in (tests).
    func filledForTesting() async {
        await filling?.value
    }

    static func words(_ error: any Error) -> String {
        (error as? any LocalizedError)?.errorDescription ?? "The logbook on this \(LogbookText.here) could not be changed."
    }
}

/// The great-circle way from one place to another.
struct LogPath: Equatable {
    struct Point: Equatable {
        let latitude: Double
        let longitude: Double

        init(latitude: Double, longitude: Double) {
            self.latitude = latitude
            self.longitude = longitude
        }

        /// The middle of a grid square of four letters and digits or more; nil when it is not one.
        init?(grid: String) {
            let text = Array(grid.trimmingCharacters(in: .whitespacesAndNewlines).uppercased().utf8)
            func step(_ at: Int, from first: Character, count: Int) -> Double? {
                let value = Int(text[at]) - Int(first.asciiValue ?? 0)
                return (0..<count).contains(value) ? Double(value) : nil
            }
            guard text.count >= 4, let fieldLon = step(0, from: "A", count: 18), let fieldLat = step(1, from: "A", count: 18),
                  let squareLon = step(2, from: "0", count: 10), let squareLat = step(3, from: "0", count: 10) else {
                return nil
            }
            var lon = fieldLon * 20 - 180 + squareLon * 2, lat = fieldLat * 10 - 90 + squareLat
            if text.count >= 6, let smallLon = step(4, from: "A", count: 24), let smallLat = step(5, from: "A", count: 24) {
                lon += (smallLon + 0.5) / 12
                lat += (smallLat + 0.5) / 24
            } else {
                lon += 1
                lat += 0.5
            }
            self.init(latitude: lat, longitude: lon)
        }
    }

    private static let earthKilometers = 6371.0
    private static let kilometersPerMile = 1.609344

    /// Degrees from north, 0 up to 360.
    let heading: Double
    let kilometers: Double

    /// Nil between a place and itself, which has no heading.
    init?(from: Point, to: Point) {
        let turn = Double.pi / 180
        let lat1 = from.latitude * turn, lat2 = to.latitude * turn, across = (to.longitude - from.longitude) * turn
        let y = sin(across) * cos(lat2)
        let x = cos(lat1) * sin(lat2) - sin(lat1) * cos(lat2) * cos(across)
        guard hypot(x, y) > 1e-9 else {
            return nil
        }
        let degrees = atan2(y, x) / turn
        heading = degrees < 0 ? degrees + 360 : degrees
        kilometers = atan2(hypot(x, y), sin(lat1) * sin(lat2) + cos(lat1) * cos(lat2) * cos(across)) * Self.earthKilometers
    }

    /// The heading in whole degrees, 0 to 359.
    var degrees: Int { Int(heading.rounded()) % 360 }

    /// "8,573 miles (13,797 km)".
    var distanceText: String {
        func whole(_ value: Double) -> String {
            Int(value.rounded()).formatted(.number.locale(Locale(identifier: "en_US")))
        }
        return "\(whole(kilometers / Self.kilometersPerMile)) miles (\(whole(kilometers)) km)"
    }
}

/// How the logbook's screens write a contact.
enum LogbookText {
    /// What this device is called.
    @MainActor static let here = UIDevice.current.userInterfaceIdiom == .pad ? "iPad" : "phone"

    /// `2026-12-20`, or a dash for a contact without a date.
    static func day(_ contact: LogContact) -> String {
        contact.madeAt.map { String(LogTime.text($0).prefix(10)) } ?? "-"
    }

    /// `2026-12-20 22:33`, UTC.
    static func when(_ date: Date?) -> String {
        date.map { String(LogTime.text($0).prefix(16)).replacingOccurrences(of: "T", with: " ") } ?? "-"
    }

    /// FT4 and its like by their own name, which the record keeps under MFSK.
    static func mode(_ contact: LogContact) -> String {
        let sub = contact.record["SUBMODE"].trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        return contact.mode == "MFSK" && !sub.isEmpty ? sub : contact.mode
    }

    /// `14.074` megahertz, no more decimals than needed and never fewer than three.
    static func megahertz(_ hertz: Int64) -> String {
        let whole = hertz / 1_000_000, rest = String(1_000_000 + hertz % 1_000_000).dropFirst()
        var decimals = String(rest)
        while decimals.count > 3, decimals.last == "0" {
            decimals.removeLast()
        }
        return "\(whole).\(decimals)"
    }

    static func reports(_ contact: LogContact) -> String {
        [(contact.record["RST_SENT"], "sent"), (contact.record["RST_RCVD"], "received")]
            .filter { !$0.0.isEmpty }.map { "\($0.0) \($0.1)" }.joined(separator: ", ")
    }

    static func contacts(_ count: Int) -> String {
        count == 1 ? "1 contact" : "\(count.formatted(.number.locale(Locale(identifier: "en_US")))) contacts"
    }

    /// Under the question before contacts are deleted.
    static func deleting(_ count: Int, wavelog: Bool) -> String {
        count == 1
            ? "It moves to Deleted here, on the Core and on every device. Undo brings it back."
                + (wavelog ? " It is deleted from Wavelog too." : "")
            : "They move to Deleted here, on the Core and on every device. Undo brings them back."
                + (wavelog ? " They are deleted from Wavelog too." : "")
    }

    static func worked(_ count: Int) -> String {
        count == 0 ? "Never worked" : count == 1 ? "Worked once" : "Worked \(count) times"
    }

    /// Who made a change, from where.
    @MainActor
    static func by(device: String, source: LogSource) -> String {
        switch source {
        case .operator, .oldDevice:
            return device.isEmpty ? "This \(here)" : device
        case .import: return device.isEmpty ? "Imported" : "Imported on \(device)"
        case .wavelog: return "Wavelog"
        case .qrz: return "QRZ"
        case .eqsl: return "eQSL"
        case .lotw: return "LoTW"
        case .wsjtx: return "WSJT-X"
        case .backup: return "Backup"
        }
    }

    /// What a row of Changes says: what was done, and to whom. A title that
    /// names no station gets the callsign, and a contact this phone no
    /// longer has is said to be gone.
    @MainActor
    static func change(_ group: LogChangeGroup) -> (title: String, detail: String) {
        let verb = switch group.action {
        case .add: "Logged"
        case .edit: "Changed"
        case .delete: "Deleted"
        case .restore: "Brought back"
        }
        let title = group.title.trimmingCharacters(in: .whitespacesAndNewlines)
        // A title that is only a word says nothing of what it was done to.
        let isBare = title.isEmpty || ["logged", "changed", "edited", "deleted", "brought back"].contains(title.lowercased())
        guard group.contacts > 0 else {
            return (title.isEmpty ? "Changed" : title, "")
        }
        let who = switch group.call?.trimmingCharacters(in: .whitespacesAndNewlines) {
        case nil: "a contact this \(here) no longer has"
        case ""?: "a contact without a callsign"
        case let call?: call
        }
        if group.contacts > 1 {
            let others = "\(who) and \((group.contacts - 1).formatted(.number.locale(Locale(identifier: "en_US")))) more"
            return (isBare ? "\(title.isEmpty ? verb : title) \(contacts(group.contacts))" : title,
                    // Not the count twice.
                    isBare || title.contains(contacts(group.contacts)) ? others : contacts(group.contacts))
        }
        if isBare {
            return ("\(title.isEmpty ? verb : title) \(who)", "")
        }
        return (title, title.localizedCaseInsensitiveContains(who) ? "" : who.prefix(1).uppercased() + who.dropFirst())
    }

    /// What a question asks, for the line at the top of the Logbook.
    static func question(_ question: LogQuestion) -> (title: String, ask: String) {
        let call = question.details["call"]?.text ?? ""
        let who = call.isEmpty ? "A contact" : call
        switch question.kind {
        case .sameContact:
            return ("\(who) was logged on two devices.", "Is it the same contact?")
        case .bothChanged:
            return ("\(who) was changed here and in Wavelog.", "Which is right?")
        case .goneFromWavelog where question.isCorrected:
            let count = question.count
            return ("\(LogbookText.contacts(count)) \(count == 1 ? "is" : "are") different in Wavelog now.", "Check Wavelog first.")
        case .goneFromWavelog where question.isRefilled:
            return ("Wavelog may have been filled again.", "Check Wavelog first.")
        case .goneFromWavelog:
            let count = question.count
            return count > 1 ? ("\(count) contacts are gone from Wavelog.", "Check Wavelog first.")
                : ("\(who) was deleted in Wavelog.", "Delete it here too?")
        }
    }
}
