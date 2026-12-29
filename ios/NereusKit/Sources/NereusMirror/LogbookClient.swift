// NereusSDR for iOS: the station logbook on this phone: its copy kept in step with the Core's log, and what is asked of the Core
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import CryptoKit
import Foundation
import NereusLink
import NereusModels
import Observation
import os

/// Why the logbook could not do something.
public enum LogbookError: Error, Equatable, LocalizedError, Sendable {
    /// No Core was chosen yet, so there is no log to save in.
    case noCore
    case offline
    case needsCoreUpdate
    /// The Core did not do it, in its words.
    case refused(String)
    /// The Core's answer could not be read.
    case badAnswer

    public var errorDescription: String? {
        switch self {
        case .noCore: "Connect to a Core first."
        case .offline: "Core offline"
        case .needsCoreUpdate: LogbookClient.updateReason
        case .refused(let reason): reason
        case .badAnswer: "The Core's answer could not be read."
        }
    }
}

/// The Core's word on its log, from the mirrored `logbook` object.
public struct LogbookStatus: Codable, Equatable, Sendable {
    public struct Service: Codable, Equatable, Identifiable, Sendable {
        public var id: String
        public var state: String
        public var problem: String?
        public var waiting: Int?
        public var lastOk: String?
    }

    public struct Backup: Codable, Equatable, Sendable {
        public var last: LogValue?
        public var problem: String?
    }

    /// Which log it is; empty while the Core cannot share it.
    public var book: String
    /// The number of its last change.
    public var head: Int64
    public var contacts: Int?
    public var questions: Int?
    public var services: [Service]?
    public var backup: Backup?
    /// The Core's words while its own log is missing, damaged or one it cannot use; not there otherwise.
    public var logProblem: String?
}

/// What QRZ knows of a station, through the Core. Every value is text from
/// outside, to be shown as it is and never read as anything else.
public struct StationRecord: Codable, Equatable, Sendable {
    public var call: String?
    public var name: String?
    public var attn: String?
    public var street: String?
    public var city: String?
    public var state: String?
    public var zip: String?
    public var county: String?
    public var country: String?
    public var grid: String?
    public var lat: String?
    public var lon: String?
    public var licenseClass: String?
    public var previousCall: String?
    public var born: String?
    public var email: String?
    public var web: String?
    public var qslVia: String?
    public var lotw: String?
    public var eqsl: String?
    public var mailQsl: String?
    public var photoUrl: String?

    private enum CodingKeys: String, CodingKey {
        case call, name, attn, street, city, state, zip, county, country, grid, lat, lon
        case licenseClass = "class"
        case previousCall, born, email, web, qslVia, lotw, eqsl, mailQsl, photoUrl
    }
}

/// Something asked of one of the Core's services. A sign-in in it goes to
/// the Core and is kept nowhere on this phone, so it is not in what this
/// prints either.
public struct ServiceRequest: Sendable, CustomStringConvertible, CustomDebugStringConvertible, CustomReflectable {
    public enum Action: String, Sendable {
        case state, test, signIn, set, retry, signOut, places
    }

    /// `wavelog` or `qrz`.
    public let service: String
    public let action: Action
    /// What the action takes, by the name the Core gives it.
    public let options: [String: LogValue]

    public init(service: String, action: Action, options: [String: LogValue] = [:]) {
        self.service = service
        self.action = action
        self.options = options
    }

    public var description: String { "\(service) \(action.rawValue)" }
    public var debugDescription: String { description }
    public var customMirror: Mirror { Mirror(self, children: ["service": service, "action": action.rawValue]) }
}

/// A service's answer. What a service does not have is nil.
public struct ServiceStatus: Codable, Equatable, Sendable {
    public struct Refused: Codable, Equatable, Sendable {
        public var uid: String
        public var call: String
        public var attempts: Int
        public var reason: String
    }

    public struct Station: Codable, Equatable, Sendable {
        public var id: LogValue
        public var name: String
    }

    /// Only that it is there is read.
    public struct Check: Codable, Equatable, Sendable {
        public init() {}
    }

    public var state: String?
    public var problem: String?
    public var waiting: Int?
    public var waitingElsewhere: Int?
    public var refused: [Refused]?
    public var lastOk: String?
    public var nextTry: String?
    public var signedIn: Bool?
    public var canSignIn: Bool?
    public var enabled: Bool?
    public var address: String?
    public var station: LogValue?
    public var stations: [Station]?
    public var note: String?
    /// How the last look at Wavelog went. Only a key that can also change and
    /// delete contacts there has one: an older kind only adds them.
    public var check: Check?
    /// How many parks or summits the Core has, for those services.
    public var count: Int?

    public init() {}
}

/// Some of a country's parks or summits, as the Core lists them.
public struct LogPlacesPage: Equatable, Sendable {
    public struct Place: Codable, Equatable, Identifiable, Sendable {
        public var reference: String
        public var name: String
        public var latitude: Double
        public var longitude: Double

        public var id: String { reference }

        public init(reference: String, name: String, latitude: Double, longitude: Double) {
            self.reference = reference
            self.name = name
            self.latitude = latitude
            self.longitude = longitude
        }
    }

    /// Those with a known position.
    public var places: [Place]
    /// Where the next page starts; empty after the last.
    public var next: String
}

/// The log on this phone. Saving works with or without a Core: what is
/// saved waits in the copy's outbox and is sent when there is one.
///
/// Nothing asks the Core over and over. The mirrored `logbook` object names
/// the Core's last change, and the copy asks for changes when it is behind
/// that, when something was saved here, and once when a session starts.
///
/// Each Core has a log of its own, and this phone a copy of each.
/// ``use(core:)`` picks the one that is shown, also without a connection.
@MainActor
@Observable
public final class LogbookClient {
    public enum State: Equatable, Sendable {
        case offline
        /// The Core has no logbook this app can use. Contacts are saved and wait.
        case needsCoreUpdate
        case ready
    }

    nonisolated public static let capabilityName = "logbookVersion"
    nonisolated public static let featureName = "logbook"
    nonisolated public static let neededVersion: Int64 = 2
    nonisolated public static let updateReason = "This Core needs an update for the logbook."
    nonisolated static let verb = "logbook.exchange.v2"
    nonisolated static let objectKey = "logbook"
    /// The Core lets a device have four requests waiting: these, and the exchange.
    nonisolated private static let mostAsks = 3
    /// How long the Core has for an answer to a question, as on the desktop:
    /// it may first go through all of a large log and Wavelog's.
    nonisolated public static let longAnswer = Duration.seconds(900)
    nonisolated private static let firstRetry = Duration.seconds(2)
    nonisolated private static let lastRetry = Duration.seconds(300)

    private static let logger = Logger(subsystem: "NereusSDR", category: "mirror.logbook")

    // MARK: What the screens read

    public private(set) var state: State = .offline
    /// Contacts whose changes the Core does not have yet.
    public private(set) var waiting = 0
    /// Questions that wait for an answer.
    public private(set) var questions = 0
    /// Moves on when the copy changed, so a list knows to read it again.
    public private(set) var revision = 0
    /// The Core's own word on its log and services; nil without one.
    public private(set) var status: LogbookStatus?
    /// What the Core did not do with something saved here, for the operator to read and dismiss.
    public private(set) var notices: [String] = []
    /// Why the copy on this phone cannot be used; nil when it can.
    public private(set) var problem: String?
    /// The whole log is being copied.
    public private(set) var isCopying = false
    /// The copy of the chosen Core's log; nil before one is chosen, or when it cannot be opened.
    public private(set) var copy: LogbookCopy?
    /// The copy is damaged, and only another one in its place helps.
    public var isDamaged: Bool { copy == nil && openFailure as? LogbookFileError == .damaged }
    /// Contacts of this device that the Core's log does not have, until they are added or left out.
    public private(set) var onlyHere = LogbookCopy.OnlyHere()

    /// How many contacts have changes that a Core does not have, also one
    /// that is not the chosen one; nil when its copy cannot be read.
    nonisolated public static func waiting(in folder: URL, core identity: String) -> Int? {
        LogbookCopy.waiting(at: file(in: folder, core: identity))
    }

    /// Whether a Core's log was ever copied whole to this phone, to be read
    /// without the Core. One only connected to has a file, but no log in it.
    nonisolated public static func hasLog(in folder: URL, core identity: String) -> Bool {
        LogbookFile.hasCopy(at: file(in: folder, core: identity))
    }

    /// Why something that needs the Core is disabled; nil when it is not.
    public var unavailableReason: String? {
        switch state {
        case .offline: LogbookError.offline.errorDescription
        case .needsCoreUpdate: Self.updateReason
        case .ready: nil
        }
    }

    /// The Core says that it has no log it can use. What is saved here waits until it has one.
    public var coreHasNoLog: Bool { state == .ready && status?.logProblem?.isEmpty == false }

    /// Takes away the notices that were read. One that was not shown yet stays.
    public func dismissNotices(_ read: [String]) {
        notices.removeAll(where: read.contains)
    }

    // MARK: Inside state

    @ObservationIgnored private let mirror: MirrorStore
    @ObservationIgnored private let commands: CommandClient
    @ObservationIgnored private let folder: URL
    @ObservationIgnored private let countries: CallsignCountry
    @ObservationIgnored private let clock: any LinkClock
    @ObservationIgnored private let timeout: Duration
    @ObservationIgnored private let longTimeout: Duration

    @ObservationIgnored private var core: String?
    @ObservationIgnored private var openFailure: (any Error)?
    /// Counts chosen Cores: a file that is still being opened for an earlier
    /// one is not used. A session has nothing to do with it.
    @ObservationIgnored private var chosen = 0
    @ObservationIgnored private var isOpening = false
    /// Counts sessions and chosen Cores. Work begun in an earlier one stops.
    @ObservationIgnored private var session = 0
    @ObservationIgnored private var linkUp = false
    @ObservationIgnored private var lastJson: String?
    @ObservationIgnored private var lastRevision: Int64?

    /// What waited when this session started was marked as made without the Core.
    @ObservationIgnored private var isMarked = false
    @ObservationIgnored private var isWanted = false
    @ObservationIgnored private var mustCopy = false
    @ObservationIgnored private var copyWaiters: [CheckedContinuation<Void, any Error>] = []
    @ObservationIgnored private var syncing: Task<Void, Never>?
    @ObservationIgnored private var most = LogWire.mostContacts
    @ObservationIgnored private var retry: (any LinkTimer)?
    @ObservationIgnored private var retryAfter = LogbookClient.firstRetry
    @ObservationIgnored private var asks = 0
    @ObservationIgnored private var askWaiters: [CheckedContinuation<Void, Never>] = []

    /// - Parameters:
    ///   - folder: where the copies are kept, one file for each Core.
    ///   - countries: the country file the app bundles.
    ///   - timeout: how long the Core has to answer.
    ///   - longTimeout: how long it has for an answer to a question.
    public init(mirror: MirrorStore, commands: CommandClient, folder: URL, countries: CallsignCountry = .bundled,
                clock: any LinkClock = SystemLinkClock(), timeout: Duration = .seconds(60),
                longTimeout: Duration = LogbookClient.longAnswer) {
        self.mirror = mirror
        self.commands = commands
        self.folder = folder
        self.countries = countries
        self.clock = clock
        self.timeout = timeout
        self.longTimeout = longTimeout
    }

    // MARK: Which log

    /// Where the copy of a Core's log is. The name says nothing about the Core.
    nonisolated static func file(in folder: URL, core: String) -> URL {
        let name = SHA256.hash(data: Data(core.utf8)).prefix(16).map { ($0 < 16 ? "0" : "") + String($0, radix: 16) }.joined()
        return folder.appendingPathComponent("logbook-\(name).sqlite")
    }

    /// Shows the copy of a Core's log, by the identity the app knows the
    /// Core by. Call it when a Core is chosen, before its session is fed.
    public func use(core identity: String?) async {
        guard identity != core || (copy == nil && identity != nil) else {
            return
        }
        core = identity
        session += 1
        chosen += 1
        isOpening = false
        stopSyncing()
        copy = nil
        openFailure = nil
        problem = nil
        waiting = 0
        questions = 0
        onlyHere = LogbookCopy.OnlyHere()
        most = LogWire.mostContacts
        await open()
    }

    /// Tries once more to open the copy of the chosen Core's log.
    public func openAgain() async {
        if copy == nil, !isOpening {
            await open()
        }
    }

    /// Opened away from the main thread, as a large log takes a moment.
    private func open() async {
        guard let core else {
            revision += 1
            return
        }
        let mine = chosen, url = Self.file(in: folder, core: core), countries = countries
        isOpening = true
        let opened = await Task.detached { Result { try LogbookCopy(url: url, countries: countries) } }.value
        guard mine == chosen else {
            return
        }
        isOpening = false
        switch opened {
        case .success(let copy):
            self.copy = copy
            openFailure = nil
            problem = nil
            await recount()
        case .failure(let error):
            openFailure = error
            problem = error.localizedDescription
            Self.logger.error("The logbook copy could not be opened")
        }
        guard mine == chosen else {
            return
        }
        revision += 1
        sessionReady()
    }

    private func recount() async {
        guard let copy else {
            return
        }
        waiting = (try? await copy.outboxCount()) ?? waiting
        questions = (try? await copy.questions().count) ?? questions
        onlyHere = (try? await copy.onlyHere()) ?? onlyHere
        revision += 1
    }

    // MARK: Saving

    /// Saves changes on this phone and sends them when a Core is there. It
    /// throws when they could not be saved: then nothing was logged.
    public func save(_ set: ChangeSet) async throws -> ApplyResult {
        guard let copy else {
            throw openFailure ?? LogbookError.noCore
        }
        let result = try await copy.apply(set)
        if result.status == .applied {
            await recount()
            sync()
        }
        return result
    }

    /// Reverses a group of changes that were saved as one.
    public func undo(_ group: UUID) async throws -> ApplyResult {
        try await save(ChangeSet(undoes: group))
    }

    // MARK: Contacts that are only here

    /// Adds the contacts of ``onlyHere`` to the log as one change. Returns
    /// that change, for its Undo, and how many they were; nil when there are none now.
    public func addOnlyHere(_ title: @Sendable (Int) -> String) async throws -> (group: UUID, count: Int)? {
        guard let copy else {
            throw openFailure ?? LogbookError.noCore
        }
        let (group, count, result) = try await copy.addOnlyHere(title)
        guard result.status != .refused else {
            throw LogbookError.refused(result.reason)
        }
        await recount()
        sync()
        return count == 0 ? nil : (group, count)
    }

    /// Asks no more about the contacts of ``onlyHere``. The number is what ``askAgain(_:)`` takes.
    public func leaveOnlyHere() async throws -> Int64 {
        guard let copy else {
            throw openFailure ?? LogbookError.noCore
        }
        let number = try await copy.leaveOut()
        await recount()
        return number
    }

    public func askAgain(_ number: Int64) async throws {
        try await copy?.askAgain(number)
        await recount()
    }

    // MARK: Asking the Core

    private struct Answer: Decodable {
        var ok: Bool?
        var reason: String?
        var error: String?
        /// The service was off, and nobody said yet which contacts it starts with.
        var needsStart: Bool?
    }

    /// That question comes with the service's sign-in, on a computer.
    public static let needsStartText =
        "It is off. In Setup on a computer, choose whether to send contacts from today or the older ones too."

    private struct LookupAnswer: Decodable {
        var found: Bool?
        var record: StationRecord?
        var photo: String?
    }

    private struct Lookup: Encodable {
        let v = LogWire.version, type = "lookup"
        let call: String
        let photo: Bool?
    }

    private struct Answering: Encodable {
        let v = LogWire.version, type = "answer"
        let question: String
        let choice: String
        let fields: [String: String]?
        let state: String?
    }

    private struct Spot: Encodable {
        let v = LogWire.version, type = "spot", to = ["cluster"]
        let call: String
        let hz: Int64
        let comment: String
    }

    private struct SpotAnswer: Decodable {
        struct Result: Decodable {
            var to: String?
            var ok: Bool?
            var text: String?
        }

        var results: [Result]?
    }

    private struct PlacesAnswer: Decodable {
        var places: [[LogValue]]?
        var next: String?
    }

    /// The Core's word for a request it does not have.
    private static let unknownRequest = "This logbook does not know that request."
    private static let noAnswer = "The Core did not answer."
    public static let noSpotsReason = "This Core does not offer sending spots."
    public static let mayHaveGone = "The spot may have been sent."
    /// The Core may be at work on an answer, and no word came of it. That is not a failure.
    public static let mayBeWorking = [mayBeWorkingText, lostWhileWorkingText]
    static let mayBeWorkingText = "The Core has not answered so far. It may still be working on it."
    static let lostWhileWorkingText =
        "The connection to the Core was lost. The Core may still be working on it. The question goes away when it is done."

    /// What QRZ knows of a callsign, or nil when it knows nothing.
    public func lookup(_ call: String) async throws -> StationRecord? {
        let text = try await ask(Lookup(call: call, photo: nil))
        let answer = try Self.read(LookupAnswer.self, text)
        // One the Core kept from earlier is an answer also when QRZ cannot be asked now.
        if answer.found == true, let record = answer.record {
            return record
        }
        try Self.accept(text)
        return nil
    }

    /// The station's picture, a small JPEG, or nil when it has none.
    public func photo(_ call: String) async throws -> Data? {
        let text = try await ask(Lookup(call: call, photo: true))
        try Self.accept(text)
        guard let words = try Self.read(LookupAnswer.self, text).photo, !words.isEmpty else {
            return nil
        }
        guard let picture = Data(base64Encoded: words) else {
            throw LogbookError.badAnswer
        }
        return picture
    }

    /// Answers a question, for every device. ``QuestionAnswer/merge`` needs a
    /// pick for each of its lines, and says which lines were shown.
    public func answer(_ question: LogQuestion, _ answer: QuestionAnswer, picks: [String: LogQuestion.Pick] = [:]) async throws {
        let isMerge = answer == .merge, state = question.details["state"]?.text ?? ""
        let answering = Answering(question: question.id.wireText, choice: answer.rawValue,
                                  fields: isMerge ? picks.mapValues(\.rawValue) : nil,
                                  state: isMerge && !state.isEmpty ? state : nil)
        try requireCore()
        let text: String
        do {
            text = try await ask(answering, timeout: longTimeout)
        } catch LogbookError.refused(Self.noAnswer) {
            // The question may be answered by now.
            sync()
            throw LogbookError.refused(Self.mayBeWorkingText)
        } catch LogbookError.offline {
            throw LogbookError.refused(Self.lostWhileWorkingText)
        }
        try Self.accept(text)
        sync()
    }

    /// Sends a spot to the DX cluster the Core is on. It throws with what the operator should know when it was not sent.
    public func spot(_ call: String, hertz: Int64, comment: String) async throws {
        try requireCore()
        let text: String
        do {
            text = try await ask(Spot(call: call, hz: hertz, comment: comment))
        } catch LogbookError.refused(Self.noAnswer) {
            throw LogbookError.refused("\(Self.noAnswer) \(Self.mayHaveGone)")
        } catch LogbookError.offline {
            throw LogbookError.refused("The connection to the Core was lost. \(Self.mayHaveGone)")
        }
        if try Self.read(Answer.self, text).error == Self.unknownRequest {
            throw LogbookError.refused(Self.noSpotsReason)
        }
        try Self.accept(text)
        let result = try Self.read(SpotAnswer.self, text).results?.first { $0.to == "cluster" }
        guard result?.ok == true else {
            let words = result?.text ?? ""
            throw LogbookError.refused(words.isEmpty ? "The Core did not say what became of it. \(Self.mayHaveGone)" : words)
        }
    }

    /// A page of a whole country's parks or summits. Only the country is
    /// asked for, never where the operator is.
    public func places(_ program: LogActivation.Program, country: String, after: String = "") async throws -> LogPlacesPage {
        let text = try await ask(["v": .number(Double(LogWire.version)), "type": .text("service"),
                                  "service": .text(program.rawValue.lowercased()),
                                  "do": .text(ServiceRequest.Action.places.rawValue), "country": .text(country),
                                  "after": .text(after)] as [String: LogValue])
        try Self.accept(text)
        let answer = try Self.read(PlacesAnswer.self, text)
        let places = (answer.places ?? []).compactMap { row -> LogPlacesPage.Place? in
            guard row.count >= 4, !row[0].text.isEmpty, case .number(let latitude) = row[2], case .number(let longitude) = row[3] else {
                return nil
            }
            return LogPlacesPage.Place(reference: row[0].text, name: row[1].text, latitude: latitude, longitude: longitude)
        }
        return LogPlacesPage(places: places, next: answer.next ?? "")
    }

    /// Whether contacts deleted here are deleted from Wavelog too, as far as
    /// the Core's own word on its services says: Wavelog is on.
    public var hasWavelog: Bool {
        status?.services?.contains { $0.id == "wavelog" && $0.state != "off" } == true
    }

    /// The same asked of the Core, which knows whether Wavelog's key can
    /// delete; nil without an answer.
    public func deletesInWavelog() async -> Bool? {
        guard let now = try? await service(ServiceRequest(service: "wavelog", action: .state)) else {
            return nil
        }
        return now.enabled == true && now.check != nil
    }

    /// Asks one of the Core's services something, or changes how it is set up.
    public func service(_ request: ServiceRequest) async throws -> ServiceStatus {
        var message = request.options
        message["v"] = .number(Double(LogWire.version))
        message["type"] = .text("service")
        message["service"] = .text(request.service)
        message["do"] = .text(request.action.rawValue)
        let text = try await ask(message)
        try Self.accept(text)
        return try Self.read(ServiceStatus.self, text)
    }

    private static func read<Message: Decodable>(_ type: Message.Type, _ text: String) throws -> Message {
        do {
            return try JSONDecoder().decode(type, from: Data(text.utf8))
        } catch {
            throw LogbookError.badAnswer
        }
    }

    private static func accept(_ text: String) throws {
        let answer = try read(Answer.self, text)
        if let error = answer.error {
            throw LogbookError.refused(error)
        }
        guard answer.ok == true else {
            throw LogbookError.refused(answer.needsStart == true ? needsStartText : answer.reason ?? "The Core did not do this.")
        }
    }

    /// Asks beside the exchange, no more at once than the Core lets wait.
    private func ask(_ message: some Encodable, timeout: Duration? = nil) async throws -> String {
        try requireCore()
        while asks >= Self.mostAsks {
            await withCheckedContinuation { askWaiters.append($0) }
        }
        asks += 1
        defer {
            asks -= 1
            if !askWaiters.isEmpty {
                askWaiters.removeFirst().resume()
            }
        }
        try requireCore()
        return try await send(try LogWire.encode(message), timeout: timeout)
    }

    private func requireCore() throws {
        switch state {
        case .offline: throw LogbookError.offline
        case .needsCoreUpdate: throw LogbookError.needsCoreUpdate
        case .ready: break
        }
    }

    private func send(_ batch: String, timeout: Duration? = nil) async throws -> String {
        let result: CommandResult
        do {
            result = try await commands.invoke(Self.verb, arguments: [.init(name: "batch", value: .text(batch))],
                                               timeout: timeout ?? self.timeout)
        } catch CommandError.timedOut {
            throw LogbookError.refused(Self.noAnswer)
        } catch {
            throw LogbookError.offline
        }
        guard result.accepted else {
            throw LogbookError.refused(result.reason)
        }
        guard case .text(let text)? = result.values["batch"] else {
            throw LogbookError.badAnswer
        }
        return text
    }

    // MARK: Feeding

    /// One session event. Feed it after the mirror and the commands have handled it.
    public func handle(_ event: StationSession.Event) {
        switch event {
        case .message:
            if linkUp, state == .ready {
                readStatus()
            }
        case .stateChanged(let next):
            let up = next == .receivingSnapshot || next == .ready
            if linkUp && !up {
                linkLost()
            }
            linkUp = up
            if next == .ready {
                state = mirror.capabilityVersion(Self.capabilityName) >= Self.neededVersion ? .ready : .needsCoreUpdate
                session += 1
                stopSyncing()
                retryAfter = Self.firstRetry
                readStatus()
                sessionReady()
                if copy == nil, core != nil, !isDamaged {
                    // It could not be opened before, as on a phone that was not unlocked since it started.
                    Task { await openAgain() }
                }
            }
        case .refused:
            break
        }
    }

    private func linkLost() {
        state = .offline
        session += 1
        status = nil
        lastJson = nil
        lastRevision = nil
        // A copy that was on its way starts over with the next session.
        stopSyncing()
    }

    /// What waited until now was made without the Core.
    private func sessionReady() {
        guard state == .ready else {
            return
        }
        guard let copy else {
            isMarked = true
            return
        }
        let mine = session
        Task {
            try? await copy.markOffline()
            if mine == session {
                isMarked = true
                sync()
            }
        }
    }

    private func readStatus() {
        guard let object = mirror.object(Self.objectKey), case .text(let json)? = object["json"],
              case .int(let number)? = object["revision"], json != lastJson || number != lastRevision else {
            return
        }
        lastJson = json
        lastRevision = number
        // Empty until the Core has read its log.
        let next = try? JSONDecoder().decode(LogbookStatus.self, from: Data(json.utf8))
        if next != status {
            let moved = next?.book != status?.book || next?.head != status?.head || next?.questions != status?.questions
            let isBack = status?.logProblem != nil && next != nil && next?.logProblem == nil
            status = next
            if isBack {
                // What was saved meanwhile was made without the Core's log, and goes now, not when the next try is due.
                isMarked = false
                retry?.cancel()
                retry = nil
                retryAfter = Self.firstRetry
                sessionReady()
            }
            if moved {
                sync()
            }
        }
    }

    // MARK: Keeping in step

    /// Ends the work of an earlier session; what it still awaits is not used.
    private func stopSyncing() {
        syncing?.cancel()
        syncing = nil
        isMarked = false
        retry?.cancel()
        retry = nil
        isCopying = false
        failCopyWaiters(LogbookError.offline)
    }

    private func sync() {
        isWanted = true
        guard isMarked, syncing == nil, retry == nil, state == .ready, let copy, status?.book.isEmpty == false else {
            return
        }
        let mine = session
        syncing = Task { [weak self] in
            await self?.keepInStep(copy, mine)
        }
    }

    private func keepInStep(_ copy: LogbookCopy, _ mine: Int) async {
        while isWanted, mine == session {
            isWanted = false
            do {
                try await exchange(copy, mine)
            } catch {
                guard mine == session else {
                    return
                }
                Self.logger.info("The logbook is not in step; trying again")
                failCopyWaiters(error)
                isWanted = true
                tryLater()
                break
            }
        }
        if mine == session {
            syncing = nil
        }
    }

    private func tryLater() {
        let wait = retryAfter
        retryAfter = min(wait * 2, Self.lastRetry)
        retry = clock.schedule(after: wait) { [weak self] in
            await self?.retryDue()
        }
    }

    private func retryDue() {
        retry = nil
        sync()
    }

    /// One request and its answer, and the whole log first when it is needed.
    private func exchange(_ copy: LogbookCopy, _ mine: Int) async throws {
        var copied = false
        let isIncomplete = try await copy.needsCopy
        if mustCopy || isIncomplete {
            try await copyWhole(copy, mine)
            copied = true
        }
        guard mine == session, let request = try await copy.exchangeRequest(most: most) else {
            return
        }
        notices += await copy.takeUnreadable()
        let reply: LogWire.ExchangeReply
        do {
            reply = try LogWire.decode(LogWire.ExchangeReply.self, from: try await send(try LogWire.encode(request)))
        } catch let refusal as LogWire.Refusal {
            guard mine == session else {
                return
            }
            if refusal.resync == true, !copied {
                mustCopy = true
                isWanted = true
            } else if refusal.tooLarge == true, request.changes.count > 1 {
                most = max(1, request.changes.count / 2)
                isWanted = true
            } else if refusal.tooLarge == true, let only = request.changes.first {
                // It is refused by itself, and will be again.
                notices += try await copy.refuse(only.op, reason: refusal.error)
                await recount()
                isWanted = true
            } else {
                throw LogbookError.refused(refusal.error)
            }
            return
        }
        guard mine == session else {
            return
        }
        let received = try await copy.receive(reply, to: request)
        guard mine == session else {
            return
        }
        if received.needsCopy {
            guard !copied else {
                throw LogbookError.badAnswer
            }
            mustCopy = true
            isWanted = true
            return
        }
        notices += received.notices
        if !reply.changes.isEmpty || !reply.results.isEmpty || reply.questions?.count != questions {
            await recount()
        }
        guard !received.failed, request.changes.isEmpty || !reply.results.isEmpty else {
            throw LogbookError.refused("The Core could not save a change now.")
        }
        most = LogWire.mostContacts
        retryAfter = Self.firstRetry
        if reply.more || (waiting > 0 && !reply.results.isEmpty) {
            isWanted = true
        }
    }

    private func copyWhole(_ copy: LogbookCopy, _ mine: Int) async throws {
        isCopying = true
        defer {
            if mine == session {
                isCopying = false
            }
        }
        // One that came whole but could not be put in place, as with no room left, is not asked for again.
        if await !copy.hasWholeLog {
            try await copy.startCopy()
            var after: Int64 = 0
            repeat {
                let page = try LogWire.decode(LogWire.SnapshotReply.self,
                                              from: try await send(try LogWire.encode(LogWire.SnapshotRequest(after: after))))
                guard mine == session else {
                    throw LogbookError.offline
                }
                guard page.next == 0 || page.next > after else {
                    throw LogbookError.badAnswer
                }
                try await copy.add(page)
                after = page.next
            } while after != 0
        }
        guard mine == session else {
            throw LogbookError.offline
        }
        notices += try await copy.finishCopy()
        mustCopy = false
        await recount()
        copyWaiters.forEach { $0.resume() }
        copyWaiters = []
    }

    /// Copies the whole log from the Core again. The copy in use stays
    /// until the new one is complete, and what waits here is kept.
    public func copyAgain() async throws {
        try requireCore()
        await openAgain()
        if isDamaged, let core {
            // A damaged file is put aside, not thrown away: it may hold contacts that were never sent.
            let aside = try Self.putAside(Self.file(in: folder, core: core)), mine = chosen
            await openAgain()
            if mine == chosen, let copy {
                notices.append(Self.words(try await copy.rescue(from: aside)))
                await recount()
            }
        }
        guard copy != nil else {
            throw openFailure ?? LogbookError.noCore
        }
        guard status?.book.isEmpty == false else {
            throw LogbookError.refused("The Core's logbook cannot be copied now.")
        }
        mustCopy = true
        retry?.cancel()
        retry = nil
        try await withCheckedThrowingContinuation { waiter in
            copyWaiters.append(waiter)
            sync()
        }
    }

    nonisolated private static func putAside(_ url: URL) throws -> URL {
        let stem = url.deletingPathExtension().path + "-damaged-\(Int(Date().timeIntervalSince1970))"
        var aside = URL(fileURLWithPath: stem + ".sqlite"), number = 2
        while FileManager.default.fileExists(atPath: aside.path) {
            aside = URL(fileURLWithPath: stem + "-\(number).sqlite")
            number += 1
        }
        for (file, kept) in zip(LogbookFile.files(of: url), LogbookFile.files(of: aside))
        where FileManager.default.fileExists(atPath: file.path) {
            try FileManager.default.moveItem(at: file, to: kept)
        }
        return aside
    }

    nonisolated private static func words(_ rescued: LogbookCopy.Rescued) -> String {
        let changes = switch rescued.waiting {
        case nil: "Changes that waited to be sent could not be read from it."
        case 0: "No change waited to be sent in it."
        default: "The changes that waited to be sent were read from it, and go to the Core now."
        }
        return "The damaged copy is kept on this device. " + changes
    }

    private func failCopyWaiters(_ error: any Error) {
        // A copy that could not be made is not tried again by itself.
        if !copyWaiters.isEmpty {
            mustCopy = false
        }
        let shown = (error as? LogWire.Refusal).map { LogbookError.refused($0.error) } ?? error
        copyWaiters.forEach { $0.resume(throwing: shown) }
        copyWaiters = []
    }

    /// Waits until there is nothing left to do now (tests).
    func settled() async {
        while let task = syncing {
            await task.value
            await Task.yield()
        }
    }
}
