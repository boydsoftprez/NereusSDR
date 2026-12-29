// NereusSDR for iOS: the logbook client: coming into step, losing the link, an older Core, asking the Core and a bad file
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkSessionTestSupport
import LinkTestSupport
import NereusKitTesting
import NereusLink
import NereusModels
import Testing
@testable import NereusMirror

@MainActor
@Suite struct LogbookClientTests {
    /// Carries what the client sends to a fake Core's log and the answers back.
    final class Line: @unchecked Sendable {
        let core = FakeCoreLog()
        private let device = FakeCoreLog.Device(id: "invented-phone", name: "Invented phone")
        private let lock = NSLock()
        private var commands: CommandClient?
        private var sent: [String] = []
        private var losing = 0
        private var isHolding = false
        private var held: [@Sendable () -> Void] = []
        private var replacing: [String] = []

        func connect(_ commands: CommandClient) { lock.withLock { self.commands = commands } }
        var requests: [String] { lock.withLock { sent } }
        /// The answers wait until ``letGo()``, though the Core has the requests.
        func hold() { lock.withLock { isHolding = true } }
        func letGo() {
            let all = lock.withLock {
                defer { held = [] }
                isHolding = false
                return held
            }
            all.forEach { $0() }
        }
        /// The next answers are lost, though the Core did what was asked.
        func loseNext(_ count: Int) { lock.withLock { losing = count } }
        /// The next answer is this text, and the Core is not asked.
        func replaceNext(_ text: String) { lock.withLock { replacing.append(text) } }

        var sender: @Sendable (LinkMessage) async throws -> Void {
            { [self] message in
                guard case .commandInvoke(let invoke) = message, case .utf8(let batch)? = invoke.args.first?.value else {
                    return
                }
                let answer: String? = lock.withLock {
                    sent.append(batch)
                    if !replacing.isEmpty {
                        return replacing.removeFirst()
                    }
                    let text = core.answer(batch, from: device)
                    guard losing == 0 else {
                        losing -= 1
                        return nil
                    }
                    return text
                }
                guard let answer, let commands = lock.withLock({ commands }) else {
                    return
                }
                let deliver: @Sendable () -> Void = {
                    Task {
                        await commands.receive(.commandResult(LinkMessage.CommandResult(
                            verb: invoke.verb, id: invoke.id, accepted: true, reason: "", affected: [],
                            values: [.init(ordinal: 0, name: "batch", value: .utf8(answer))])))
                    }
                }
                let waits = lock.withLock {
                    if isHolding {
                        held.append(deliver)
                    }
                    return isHolding
                }
                if !waits {
                    deliver()
                }
            }
        }
    }

    private let folder = LogbookFolder()
    private let line = Line()
    private let clock = ManualLinkClock()
    private let mirror: MirrorStore
    private let commands: CommandClient
    private let client: LogbookClient

    init() async throws {
        mirror = MirrorStore(send: line.sender)
        commands = CommandClient(clock: clock, send: line.sender)
        client = LogbookClient(mirror: mirror, commands: commands, folder: folder.url, countries: try LogbookFolder.countries.get(),
                               clock: clock)
        line.connect(commands)
        await client.use(core: "invented core")
    }

    private func connect(version: Int64? = 2) async {
        mirror.apply(FixtureReplay.stationHello())
        mirror.apply(FixtureReplay.capabilities(version.map { [LogbookClient.capabilityName: .i64($0)] } ?? ["stationName": .utf8("")]))
        await feed(.stateChanged(.receivingSnapshot))
        if version != nil {
            mirror.apply(.objectCreate(LinkMessage.ObjectCreate(key: "logbook", className: "LogbookFacade", properties: properties())))
        }
        await feed(.stateChanged(.ready))
        await settle()
    }

    private func properties() -> [LinkMessage.PropertyEntry] {
        [.init(ordinal: 0, name: "json", value: .utf8(line.core.document)),
         .init(ordinal: 1, name: "revision", value: .i64(line.core.head + 1))]
    }

    /// The Core tells of its newest change.
    private func tell() async {
        let delta = LinkMessage.delta(LinkMessage.Delta(key: "logbook", properties: properties()))
        mirror.apply(delta)
        await feed(.message(delta))
        await settle()
    }

    private func drop() async {
        await feed(.stateChanged(.idle))
    }

    private func feed(_ event: StationSession.Event) async {
        if case .stateChanged = event {
            await commands.handle(event)
        }
        client.handle(event)
    }

    private func settle() async {
        for _ in 0..<50 {
            await Task.yield()
        }
        // Marking what waited goes before the first exchange.
        for _ in 0..<2_000 where line.requests.isEmpty && client.state == .ready {
            await Task.yield()
        }
        await client.settled()
    }

    private func total(_ copy: LogbookCopy?) async throws -> Int {
        try await #require(copy).page(LogFilter(), offset: 0, limit: 0).total
    }

    @Test("It copies the log, sends what is saved, and asks for nothing more until something changes")
    func comesIntoStep() async throws {
        #expect(client.state == .offline)
        #expect(client.unavailableReason == "Core offline")
        await connect()
        #expect(client.state == .ready && client.unavailableReason == nil)
        let uid = UUID()
        #expect(try await client.save(Invented.add(uid)).status == .applied)
        await client.settled()
        #expect(line.core.contact(uid) != nil)
        #expect(client.waiting == 0)
        // Its own change comes back as the Core's newest, which it has.
        await tell()
        let asked = line.requests.count
        await tell()
        await clock.advance(by: 3_600_000)
        #expect(line.requests.count == asked)

        // Another device's change is asked for when the object names it.
        let second = try folder.open("second")
        let other = FakeCoreLog.Device(id: "invented-other", name: "Bench tablet")
        try await putInStep(second, line.core, other)
        _ = try await second.apply(ChangeSet(title: "Edited", ContactChange(uid: uid, action: .edit, base: 1, fields: ["NAME": "Alma"])))
        try await putInStep(second, line.core, other)
        let before = client.revision
        await tell()
        #expect(try await client.copy?.contact(uid)?.name == "Alma")
        #expect(client.revision > before)
        let history = try await #require(client.copy).history(of: uid)
        #expect(try await client.undo(try #require(history.first?.group)).reason == "K1ABC was changed after this. Undo that change first.")
    }

    @Test("A contact logged with no signal is sent once, though its answer is lost and the app is started again")
    func offline() async throws {
        let uid = UUID()
        _ = try await client.save(Invented.add(uid))
        #expect(client.waiting == 1 && client.state == .offline)
        await connect()
        #expect(client.waiting == 0 && line.core.head == 1)
        #expect(line.requests.contains { $0.contains("\"offline\":true") })
        await drop()

        let second = UUID()
        _ = try await client.save(Invented.add(second, Invented.fields("W1QRA")))
        line.loseNext(1)
        await feed(.stateChanged(.receivingSnapshot))
        await feed(.stateChanged(.ready))
        for _ in 0..<20_000 where line.core.head < 2 {
            await Task.yield()
        }
        #expect(line.core.head == 2)
        await drop()
        await client.settled()
        #expect(client.waiting == 1)

        let again = LogbookClient(mirror: mirror, commands: commands, folder: folder.url,
                                  countries: try LogbookFolder.countries.get(), clock: clock)
        await again.use(core: "invented core")
        #expect(again.waiting == 1)
        let asked = line.requests.count
        await commands.handle(.stateChanged(.receivingSnapshot))
        again.handle(.stateChanged(.receivingSnapshot))
        await commands.handle(.stateChanged(.ready))
        again.handle(.stateChanged(.ready))
        for _ in 0..<20_000 where line.requests.count == asked {
            await Task.yield()
        }
        await again.settled()
        #expect(again.waiting == 0 && line.core.head == 2)
        #expect(try await total(again.copy) == 2)
    }

    @Test("With an older Core contacts are saved and wait, and nothing is sent")
    func olderCore() async throws {
        for version: Int64? in [nil, 1] {
            await connect(version: version)
            #expect(client.state == .needsCoreUpdate)
            #expect(client.unavailableReason == "This Core needs an update for the logbook.")
            #expect(try await client.save(Invented.add(UUID())).status == .applied)
            await #expect(throws: LogbookError.needsCoreUpdate) { try await client.lookup("K1ABC") }
            await #expect(throws: LogbookError.needsCoreUpdate) { try await client.copyAgain() }
            await drop()
        }
        #expect(client.waiting == 2)
        #expect(line.requests.isEmpty)
        await connect()
        #expect(client.waiting == 0 && line.core.head == 2)
    }

    @Test("Copying again replaces the copy only when it is complete, and keeps what waits")
    func copiesAgain() async throws {
        await connect()
        for call in ["K1ABC", "W1QRA", "G4QSZ"] {
            _ = try await client.save(Invented.add(UUID(), Invented.fields(call)))
        }
        await client.settled()
        #expect(try await total(client.copy) == 3)
        line.core.setSizes(page: 2)
        // The second page never comes.
        line.replaceNext(line.core.answer("{\"v\":2,\"type\":\"snapshot\",\"after\":0}", from: FakeCoreLog.Device(id: "x", name: "x")))
        line.replaceNext("{\"v\":2,\"error\":\"Not now.\"}")
        await #expect(throws: LogbookError.refused("Not now.")) { try await client.copyAgain() }
        #expect(try await total(client.copy) == 3)
        #expect(!client.isCopying)
        let uid = UUID()
        _ = try await client.save(Invented.add(uid, Invented.fields("DL1QSA")))
        #expect(client.waiting == 1)
        try await client.copyAgain()
        await client.settled()
        #expect(try await total(client.copy) == 4)
        #expect(client.waiting == 0 && line.core.contact(uid) != nil)
        await drop()
        await #expect(throws: LogbookError.offline) { try await client.copyAgain() }
    }

    @Test("Another log on the Core is copied by itself")
    func resync() async throws {
        await connect()
        _ = try await client.save(Invented.add(UUID()))
        await client.settled()
        line.core.startAnother()
        await tell()
        #expect(try await total(client.copy) == 0)
        #expect(client.notices == [LogbookCopy.anotherLogText])
        client.dismissNotices(["Another notice."])
        #expect(client.notices.count == 1, "one that was not read stays")
        client.dismissNotices(client.notices)
        #expect(client.notices.isEmpty)
        #expect(client.onlyHere.count == 1 && client.onlyHere.calls == ["K1ABC"])
        let left = try await client.leaveOnlyHere()
        #expect(client.onlyHere.count == 0)
        try await client.askAgain(left)
        #expect(client.onlyHere.count == 1)
        let added = try #require(try await client.addOnlyHere { "Added \($0)" })
        await client.settled()
        #expect(added.count == 1 && client.onlyHere.count == 0 && client.waiting == 0)
        #expect(try await total(client.copy) == 1)
        #expect(line.core.head == 1)
        #expect(try await client.undo(added.group).status == .applied)
        #expect(try await total(client.copy) == 0)
    }

    @Test("A copy still being opened when the connection comes, or goes, is used all the same")
    func openedLate() async throws {
        for goes in [false, true] {
            let using = Task { await client.use(core: "large core \(goes)") }
            // The file opens beside the main thread, and the session starts meanwhile.
            for _ in 0..<1 {
                await Task.yield()
            }
            #expect(client.copy == nil)
            client.handle(.stateChanged(.receivingSnapshot))
            if goes {
                client.handle(.stateChanged(.idle))
            } else {
                client.handle(.stateChanged(.ready))
            }
            await using.value
            #expect(client.copy != nil && client.problem == nil, "goes: \(goes)")
            #expect(try await client.save(Invented.add(UUID())).status == .applied)
            client.handle(.stateChanged(.idle))
        }
    }

    @Test("A copy that could not be opened is tried again when the Core comes, and stays where it is")
    func openedAgain() async throws {
        let file = LogbookClient.file(in: folder.url, core: "locked core")
        // As a file that is still locked away: there, and not to be opened.
        try FileManager.default.createDirectory(at: file, withIntermediateDirectories: true)
        await client.use(core: "locked core")
        #expect(client.copy == nil && client.problem != nil && !client.isDamaged)
        await #expect(throws: LogbookError.offline) { try await client.copyAgain() }
        try FileManager.default.removeItem(at: file)
        await connect()
        for _ in 0..<20_000 where client.copy == nil {
            await Task.yield()
        }
        #expect(client.copy != nil && client.problem == nil)
        #expect(try !FileManager.default.contentsOfDirectory(atPath: folder.url.path).contains { $0.contains("-damaged-") })
    }

    @Test("What waited in a damaged copy, and what only it has, is read out of it where that can be read")
    func rescued() async throws {
        await connect()
        let sent = UUID(), waiting = UUID()
        _ = try await client.save(Invented.add(sent, Invented.fields("K1QSH")))
        await client.settled()
        await drop()
        _ = try await client.save(Invented.add(waiting, Invented.fields("K2QSH")))
        await client.use(core: nil)
        // The part of the file that says who has which contacts is spoiled, and the contacts are not.
        let file = LogbookClient.file(in: folder.url, core: "invented core")
        var page: UInt64 = 0, size: UInt64 = 0
        do {
            let raw = try LogbookFile(url: file)
            try raw.run("PRAGMA wal_checkpoint(TRUNCATE)")
            try raw.run("SELECT rootpage FROM sqlite_master WHERE name='meta'") { page = UInt64($0.int(0) ?? 0) }
            try raw.run("PRAGMA page_size") { size = UInt64($0.int(0) ?? 0) }
        }
        #expect(page > 1 && size > 0)
        let bytes = try FileHandle(forWritingTo: file)
        try bytes.seek(toOffset: (page - 1) * size)
        try bytes.write(contentsOf: Data(repeating: 0xFF, count: Int(size)))
        try bytes.close()
        await client.use(core: "invented core")
        #expect(client.isDamaged, "\(client.problem ?? "")")
        // The Core has lost the first one meanwhile.
        line.core.startAnother()
        await connect()
        try await client.copyAgain()
        await client.settled()
        #expect(client.notices.first == "The damaged copy is kept on this device. "
            + "The changes that waited to be sent were read from it, and go to the Core now.")
        #expect(line.core.contact(waiting) != nil && client.waiting == 0)
        #expect(client.onlyHere.calls == ["K1QSH"])
    }

    @Test("A whole copy that could not be put in place is not fetched again")
    func fetchedOnce() async throws {
        await connect()
        _ = try await client.save(Invented.add(UUID()))
        await client.settled()
        let copy = try #require(client.copy)
        let page = line.core.answer("{\"v\":2,\"type\":\"snapshot\",\"after\":0}", from: FakeCoreLog.Device(id: "x", name: "x"))
        try await copy.startCopy()
        try await copy.add(try LogWire.decode(LogWire.SnapshotReply.self, from: page))
        #expect(await copy.hasWholeLog)
        let asked = line.requests.filter { $0.contains("\"snapshot\"") }.count
        try await client.copyAgain()
        #expect(line.requests.filter { $0.contains("\"snapshot\"") }.count == asked)
        #expect(try await total(client.copy) == 1)
    }

    @Test("Too much at once is sent in smaller parts, and what is too large by itself goes back with the reason")
    func tooLarge() async throws {
        for call in ["K1ABC", "W1QRA", "G4QSZ", "DL1QSA"] {
            _ = try await client.save(Invented.add(UUID(), Invented.fields(call)))
        }
        line.core.setSizes(contacts: 1)
        let large = UUID()
        _ = try await client.save(ChangeSet(title: "Two", changes: [
            ContactChange(uid: large, action: .add, fields: Invented.fields("VE3QSA")),
            ContactChange(uid: UUID(), action: .add, fields: Invented.fields("VK4QSA"))]))
        #expect(client.waiting == 6)
        await connect()
        #expect(line.core.head == 4 && client.waiting == 0)
        #expect(client.notices == ["VE3QSA and 1 more: Too much at once."])
        #expect(try await client.copy?.contact(large) == nil)
    }

    @Test("What fails is tried again after a while, and each wait is longer")
    func triesAgain() async throws {
        await connect()
        line.core.failNext(2)
        _ = try await client.save(Invented.add(UUID()))
        await client.settled()
        #expect(client.waiting == 1)
        #expect(clock.pendingDueTimes == [2_000])
        await clock.advance(by: 2_000)
        await client.settled()
        #expect(client.waiting == 1)
        #expect(clock.pendingDueTimes == [6_000])
        await clock.advance(by: 4_000)
        await client.settled()
        #expect(client.waiting == 0 && line.core.head == 1)
    }

    @Test("While the Core has no log, contacts are kept and wait; with an older backup they go once, and what it lacks is offered",
          arguments: [false, true])
    func coreHasNoLog(isNamed: Bool) async throws {
        await connect()
        let kept = UUID(), later = UUID(), changed = UUID(), new = UUID(), second = UUID()
        _ = try await client.save(Invented.add(kept, Invented.fields("K1QSH")))
        await client.settled()
        let backup = line.core.backup()
        for (uid, call) in [(later, "K2QSH"), (changed, "K3QSH")] {
            _ = try await client.save(Invented.add(uid, Invented.fields(call)))
        }
        await client.settled()
        #expect(client.waiting == 0 && line.core.head == 3 && !client.coreHasNoLog)

        line.core.loseLog("The log file is damaged.", isNamed: isNamed)
        await tell()
        #expect(client.coreHasNoLog && client.status?.logProblem == "The log file is damaged.")
        #expect(try await total(client.copy) == 3 && client.onlyHere.count == 0)
        // Logging goes on: two new ones, and details of one the backup has and of one it lacks.
        for (uid, call) in [(new, "W1QRA"), (second, "W2QRA")] {
            #expect(try await client.save(Invented.add(uid, Invented.fields(call))).status == .applied)
        }
        for uid in [kept, changed] {
            let base = try #require(try await client.copy?.contact(uid)).revision
            let set = ChangeSet(title: "Changed", ContactChange(uid: uid, action: .edit, base: base, fields: ["NAME": "Alma"]))
            #expect(try await client.save(set).status == .applied)
        }
        await client.settled()
        #expect(client.waiting == 4 && client.notices.isEmpty && line.core.head == 3)
        #expect(try await total(client.copy) == 5)
        // It waits longer after each try, but not once the Core has a log again.
        await clock.advance(by: 2_000)
        await client.settled()
        #expect(client.waiting == 4 && clock.pendingDueTimes.isEmpty == !isNamed)

        line.core.use(backup)
        await tell()
        #expect(!client.coreHasNoLog && client.waiting == 0 && clock.pendingDueTimes.isEmpty)
        #expect(line.core.contact(new) != nil && line.core.contact(second) != nil)
        #expect(line.core.contact(kept)?.fields["NAME"] == "Alma")
        #expect(line.core.contact(later) == nil && client.onlyHere.calls.sorted() == ["K2QSH", "K3QSH"])
        #expect(line.requests.contains { $0.contains("W1QRA") && $0.contains("\"offline\":true") })
        _ = try await client.addOnlyHere { "Added \($0)" }
        await client.settled()
        #expect(client.waiting == 0 && client.onlyHere.count == 0)
        #expect(line.core.contact(later) != nil && line.core.contact(changed)?.fields["NAME"] == "Alma")
        #expect(try await #require(client.copy).page(LogFilter(), offset: 0, limit: -1).rows.map(\.call).sorted()
            == ["K1QSH", "K2QSH", "K3QSH", "W1QRA", "W2QRA"], "none lost, none twice")
    }

    @Test("A question is shown, answered and gone")
    func question() async throws {
        let mine = UUID(), theirs = UUID()
        _ = try await client.save(Invented.add(mine, Invented.fields(["NAME": "Alma"])))
        let second = try folder.open("second")
        let other = FakeCoreLog.Device(id: "invented-other", name: "Bench tablet")
        _ = try await second.apply(Invented.add(theirs, Invented.fields(time: "120100", ["QTH": "Springfield"])))
        try await putInStep(second, line.core, other)
        await connect()
        #expect(client.questions == 1)
        let copy = try #require(client.copy)
        let question = try #require(try await copy.questions().first)
        #expect(question.kind == .sameContact && question.contacts == [mine, theirs] && question.details["call"]?.text == "K1ABC")
        #expect(try await copy.contact(mine)?.needsYou == true)
        #expect(try await copy.page({ var filter = LogFilter(); filter.needsYou = true; return filter }(), offset: 0, limit: 9).total == 2)
        try await client.answer(question, .keepOne)
        await client.settled()
        #expect(client.questions == 0)
        #expect(try await copy.contact(mine)?.record["QTH"] == "Springfield")
        #expect(try await copy.contact(theirs)?.deletedAt != nil)
        await #expect(throws: LogbookError.refused("This question was already answered.")) {
            try await client.answer(question, .keepBoth)
        }
    }

    /// A contact on the Core's log that it says is gone from Wavelog, and its question.
    private func gone() async throws -> LogQuestion {
        let uid = UUID()
        await connect()
        _ = try await client.save(Invented.add(uid))
        await client.settled()
        line.core.ask(.goneFromWavelog, about: [uid])
        await tell()
        let copy = try #require(client.copy)
        return try #require(try await copy.questions().first)
    }

    private func sent(_ kind: String) async -> Bool {
        for _ in 0..<20_000 where !line.requests.contains(where: { $0.contains(kind) }) {
            await Task.yield()
        }
        return line.requests.contains { $0.contains(kind) }
    }

    @Test("An answer to a question may take minutes")
    func longAnswer() async throws {
        let question = try await gone()
        line.hold()
        let answering = Task { try await client.answer(question, .deleteHere) }
        #expect(await sent("\"choice\":\"deleteHere\""))
        await clock.advance(by: 899_000)
        line.letGo()
        try await answering.value
        await client.settled()
        #expect(client.questions == 0)
    }

    @Test("When no word comes of a long answer it is not called a failure, and the log is read again")
    func noWordOfLongAnswer() async throws {
        let question = try await gone()
        line.loseNext(1)
        let answering = Task { try await client.answer(question, .deleteHere) }
        #expect(await sent("\"choice\":\"deleteHere\""))
        await clock.advance(by: 900_000)
        await #expect(throws: LogbookError.refused(LogbookClient.mayBeWorkingText)) { try await answering.value }
        await client.settled()
        #expect(client.questions == 0, "the Core had done it")

        // The link goes while the Core works on another.
        await drop()
        let second = try await gone()
        line.hold()
        let again = Task { try await client.answer(second, .putBack) }
        #expect(await sent("\"choice\":\"putBack\""))
        await drop()
        await #expect(throws: LogbookError.refused(LogbookClient.lostWhileWorkingText)) { try await again.value }
        // Not sent at all is nothing to wait for.
        await #expect(throws: LogbookError.offline) { try await client.answer(second, .putBack) }
    }

    @Test("QRZ and the services are asked through the Core")
    func asks() async throws {
        await #expect(throws: LogbookError.offline) { try await client.lookup("K1ABC") }
        line.core.setStation("K1ABC", ["call": "K1ABC", "name": "Alma <b>Example</b>", "class": "E", "attn": "Bo"],
                             photo: Data([0xff, 0xd8, 0xff]))
        await connect()
        let record = try #require(try await client.lookup("K1ABC"))
        #expect(record.name == "Alma <b>Example</b>" && record.licenseClass == "E" && record.attn == "Bo" && record.zip == nil)
        #expect(try await client.lookup("W1QRA") == nil)
        #expect(try await client.photo("K1ABC") == Data([0xff, 0xd8, 0xff]))
        #expect(try await client.photo("W1QRA") == nil)
        let state = try await client.service(ServiceRequest(service: "wavelog", action: .state))
        #expect(state.state == "ok" && state.signedIn == true && state.station == .number(3) && state.refused == [])
        // Contacts deleted here go from Wavelog too, where it is on with a key that can delete.
        #expect(client.hasWavelog)
        #expect(await client.deletesInWavelog() == true)
        let on = "{\"v\":2,\"type\":\"service\",\"ok\":true,\"service\":\"wavelog\",\"state\":\"ok\",\"enabled\":"
        line.replaceNext(on + "true}")
        #expect(await client.deletesInWavelog() == false, "a key that only adds")
        line.replaceNext(on + "false,\"check\":{\"state\":\"done\",\"contacts\":[1]}}")
        #expect(await client.deletesInWavelog() == false, "turned off")
        line.replaceNext("{\"v\":2,\"type\":\"service\",\"ok\":false,\"reason\":\"No.\"}")
        #expect(await client.deletesInWavelog() == nil)
        let test = try await client.service(ServiceRequest(service: "wavelog", action: .test, options: ["address": .text("https://log.example")]))
        #expect(test.stations == [ServiceStatus.Station(id: .number(3), name: "Invented shack")])
        line.replaceNext("{\"v\":2,\"type\":\"lookup\",\"ok\":false,\"signedIn\":false,\"found\":false,\"record\":{},\"reason\":\"QRZ is not set up on this Core.\"}")
        await #expect(throws: LogbookError.refused("QRZ is not set up on this Core.")) { try await client.lookup("G4QSZ") }
        // A sign-in is in no words this app could print.
        let signIn = ServiceRequest(service: "qrz", action: .signIn, options: ["user": .text("INVENTED"), "password": .text("madeup-word")])
        var dumped = ""
        dump(signIn, to: &dumped)
        #expect(!"\(signIn) \(String(reflecting: signIn)) \(dumped)".contains("madeup-word"))
        _ = try await client.service(signIn)
        let sent = try #require(line.requests.last)
        #expect(sent.contains("\"do\":\"signIn\"") && sent.contains("\"password\":\"madeup-word\"") && sent.contains("\"v\":2}"))
    }

    @Test("Each Core has a copy of its own")
    func copies() async throws {
        _ = try await client.save(Invented.add(UUID()))
        await client.use(core: "another invented core")
        #expect(client.waiting == 0)
        #expect(try await total(client.copy) == 0)
        await client.use(core: "invented core")
        #expect(client.waiting == 1)
        await client.use(core: nil)
        await #expect(throws: LogbookError.noCore) { try await client.save(Invented.add(UUID())) }
        let names = try FileManager.default.contentsOfDirectory(atPath: folder.url.path).filter { $0.hasSuffix(".sqlite") }
        #expect(names.count == 2 && !names.contains { $0.contains("invented") })
    }

    @Test("A damaged copy saves nothing and says so, and copying again puts it aside")
    func damaged() async throws {
        let file = LogbookClient.file(in: folder.url, core: "damaged core")
        try Data(repeating: 0x5a, count: 8192).write(to: file)
        await client.use(core: "damaged core")
        #expect(client.problem == "The copy of the logbook on this device is damaged. Nothing was saved.")
        await #expect(throws: LogbookFileError.damaged) { try await client.save(Invented.add(UUID())) }
        #expect(client.waiting == 0)
        await feed(.stateChanged(.idle))
        await connect()
        try await client.copyAgain()
        #expect(client.problem == nil)
        #expect(try await client.save(Invented.add(UUID())).status == .applied)
        #expect(try FileManager.default.contentsOfDirectory(atPath: folder.url.path).contains { $0.contains("-damaged-") })
        #expect(client.notices == ["The damaged copy is kept on this device. Changes that waited to be sent could not be read from it."])
    }

    @Test("Over a session with the fake Core the feature, the object and the verb fit together")
    func overASession() async throws {
        #expect(LinkFeatures.app[LogbookClient.featureName] == 2)
        let station = try FakeStation(additions: [.logbook])
        let session = station.makeSession()
        let mirror = MirrorStore(session: session)
        let commands = CommandClient(session: session)
        let client = LogbookClient(mirror: mirror, commands: commands, folder: folder.url, countries: try LogbookFolder.countries.get())
        await client.use(core: "fake core")
        let events = session.events
        let feeding = Task { @MainActor in
            for await event in events {
                mirror.handle(event)
                await commands.handle(event)
                client.handle(event)
            }
        }
        defer { feeding.cancel() }
        let uid = UUID()
        _ = try await client.save(Invented.add(uid))
        await session.connect()
        #expect(await station.waitUntilLive())
        for _ in 0..<50_000 where client.waiting > 0 {
            await Task.yield()
        }
        #expect(client.waiting == 0)
        #expect(station.coreLog.contact(uid)?.fields["CALL"] == "K1ABC")
        #expect(client.status?.services?.first?.id == "wavelog")
        await session.disconnect()
    }
}
