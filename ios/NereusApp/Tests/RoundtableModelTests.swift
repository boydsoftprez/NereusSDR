// NereusSDR for iOS: Roundtable's link model against a fake Core that runs it: rooms, reading, posts and windows
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-19: Split TX reporting. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: Roundtable plan Task 16, the phone's link model tests, the
// windows tested as tests/tst_roundtable_model.cpp tests the desktop's.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable fix wave: a room is built once per change of its
// records. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

// 2026-10-30: Exact-frequency contexts, scoped reports, paths and native renders.
// J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2027-01-01: The callsign the Core's radio decoded.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

// 2026-10-31: Canonical producer records restore people rows, reads and reconnect support.
// J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-11-03: A double through the real session, frozen links and peak hold (overlay design).
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import Foundation
import Combine
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import Testing

/// R-RT-15 (phone side), R-RT-17: the real app's session against a fake
/// Core that runs Roundtable (``FakeStation/Additions/roundtable``,
/// FakeStation+Roundtable.swift). The phone follows the band list and the
/// slice's room, reads another room through `roundtable.read` and the
/// stream it names, posts and gets the answer, marks mentions read, and
/// from a Core without Roundtable follows and sends nothing. The rooms read
/// as the desktop's window reads them, on a clock the test moves.
@Suite("Roundtable link model", .serialized)
@MainActor
struct RoundtableModelTests {
    private let platform = TestPlatform()
    /// Keeps the app (and so its session) alive for the whole test, used or not.
    private final class Held {
        var model: AppModel?
    }

    private let held = Held()
    private static let usb = "usb-14200000"
    private static let cw = "cw-7030000"
    private static let minute: Int64 = 60 * 1000
    private static let hour: Int64 = 60 * minute

    @Test("Core source controls follow every authoritative Roundtable state", arguments: [
        (FakeStation.RoundtableLink.off, "Start", "spots.connect"),
        (.connecting, "Stop", "spots.disconnect"), (.live, "Stop", "spots.disconnect"),
        (.reconnecting, "Stop", "spots.disconnect"), (.offline, "Stop", "spots.disconnect"),
        (.hidden, "Stop", "spots.disconnect"),
    ])
    func sourceControlFollowsCoreState(state: FakeStation.RoundtableLink, title: String, verb: String) async throws {
        let (_, station, rt, _) = try await connected()
        try await station.deliverRoundtable(.init(rooms: [], link: state))
        #expect(await settle { rt.linkState.rawValue == state.rawValue })
        #expect(rt.sourceControlReason == nil && rt.sourceControlTitle == title)
        #expect(await rt.setRunning(title == "Start") == nil)
        #expect(await sent(station, verb) == [.init(name: "source", value: .utf8("roundtable"))])
        #expect(await settle { rt.sourceControlTitle == (title == "Start" ? "Stop" : "Start") })
    }

    /// Every change the model watches reads the whole model again. A
    /// read that changes nothing must announce nothing, or each one redraws
    /// every view of the model (the band's Roundtable tags among them).
    @Test("an update that changes nothing publishes nothing")
    func unchangedUpdatePublishesNothing() async throws {
        let (model, station, rt, _) = try await connected()
        try await station.deliverRoundtable()
        #expect(await settle { rt.linkState == .live && rt.linkSince == 1_000 })
        _ = await settle(seconds: 0.5) { false }
        let status = rt.historyStatus
        var updates = 0
        let updated = model.settings.$values.dropFirst().sink { _ in updates += 1 }
        defer { updated.cancel() }
        var changes = 0
        let observation = rt.objectWillChange.sink { changes += 1 }
        defer { observation.cancel() }
        // A Core setting Roundtable does not use changes: the model reads
        // everything again, and nothing of its own has changed.
        for value in ["1", "2", "3"] {
            model.settings.apply(.settingsSnapshot(LinkMessage.SettingsSnapshot(properties: [
                .init(name: "RoundtableModelTests/Unrelated", value: .utf8(value))])))
        }
        // The updates reached the settings the model watches.
        #expect(updates == 3)
        // Each update's read runs on a later main-actor turn.
        _ = await settle(seconds: 0.5) { false }
        #expect(changes == 0)
        #expect(rt.linkState == .live && rt.historyStatus == status)
    }

    @Test("a refused start keeps the Core's state and words")
    func sourceControlRefusal() async throws {
        let (_, station, rt, _) = try await connected()
        try await station.deliverRoundtable(.init(rooms: [], link: .off))
        #expect(await settle { rt.linkState == .off })
        let reason = "Enter your callsign and grid square in Spot Hub first."
        station.refuseNext("spots.connect", reason: reason)
        #expect(await rt.setRunning(true) == reason)
        #expect(rt.note == reason && rt.linkState == .off && rt.sourceControlTitle == "Start")
    }

    @Test("disconnection and missing source capability send no source controls")
    func unavailableSourceControl() async throws {
        let (model, station, rt, _) = try await connected()
        // Roundtable's normal fake correctly implies record streams. Feed a partial capability set
        // explicitly to exercise a Core that does not offer the source-control verb surface.
        model.mirror.apply(.capabilities(.init(properties: [
            .init(name: "stationRoundtableVersion", value: .i64(1)),
            .init(name: "recordStreamVersion", value: .i64(0)),
        ])))
        #expect(await settle { rt.sourceControlVersion == 0 })
        #expect(rt.available && rt.sourceControlReason == RoundtableModel.olderCoreReason)
        #expect(await rt.setRunning(true) == RoundtableModel.olderCoreReason)
        #expect(await rt.setRunning(false) == RoundtableModel.olderCoreReason)
        await TransmitScreenTests.barrier(model, station)
        await model.disconnect()
        #expect(await settle { !rt.connected })
        #expect(await rt.setRunning(true) == RoundtableModel.notConnectedReason)
        #expect(await rt.setRunning(false) == RoundtableModel.notConnectedReason)
        #expect(!station.messages.compactMap(AccessoryPagesTests.invoke).contains {
            $0.verb == "spots.connect" || $0.verb == "spots.disconnect"
        })
    }

    // MARK: The band list and the slice's room

    @Test("the band list comes from roundtableRooms, by center, and the slice's room reads as the desktop's")
    func roomsAppear() async throws {
        let (model, station, rt, _) = try await connected()
        #expect(rt.version == 1)
        let subscribe = await sent(station, "records.subscribe") { $0.first?.value == .utf8("roundtableRooms") }
        #expect(subscribe == [.init(name: "stream", value: .utf8("roundtableRooms")),
                              .init(name: "backlog", value: .i64(500))])
        try await station.deliverRoundtable()
        #expect(await settle { rt.rooms.count == 2 && rt.room != nil })
        #expect(rt.available)
        // The band list by center frequency: 40 m before 20 m.
        #expect(rt.rooms.map(\.id) == [Self.cw, Self.usb])
        #expect(rt.rooms.last?.members == 2)
        #expect(rt.linkState == .live && rt.linkSince == 1_000)
        #expect(rt.firstRunAnswered && !rt.hidden)
        #expect(rt.mentionCounts == [Self.cw: 1])
        #expect(rt.sliceRooms == [0: Self.usb] && rt.sliceRoomId == Self.usb && rt.readingRoomId == nil)
        // The slice's room is followed, 400 records back.
        let usbStream = "roundtableRoom:\(Self.usb)"
        let room = await sent(station, "records.subscribe") { $0.first?.value == .utf8(usbStream) }
        #expect(room?.last == .init(name: "backlog", value: .i64(400)))
        #expect(model.records.isWanted(usbStream))
        let shown = try #require(rt.room)
        #expect(shown.id == Self.usb && shown.family == "usb" && shown.hz == 14_200_000 && shown.band == "20m")
        #expect(shown.members.map(\.ref) == ["a/1", "b/0"])
        #expect(shown.members.first?.reading == .init(dbm: -73.5, t: 1_000, present: true, turn: nil))
        #expect(shown.members.last?.reading == nil && shown.members.last?.you == true)
        #expect(shown.now.map(\.id) == [11])
        // A turn's names by count, highest first.
        #expect(shown.now.first?.names == [.init(name: "K1ABC", count: 3), .init(name: "W1AW", count: 1)])
        #expect(shown.now.first?.talkers.map(\.callsign) == ["W1AW"])
        // Ended turns newest first; messages oldest first.
        #expect(shown.earlier.map(\.id) == [10, 9])
        #expect(shown.earlier.first?.names == [.init(name: "N0CALL", count: 2)])
        #expect(shown.messages.map(\.id) == [20, 21])
        #expect(shown.messages.last?.text == "good signal")
        #expect(RoundtableModel.bandOf(7_030_000) == "40m" && RoundtableModel.bandOf(14_350_001) == "other")
        // The session ends: every room goes.
        await model.disconnect()
        #expect(await settle { rt.rooms.isEmpty && rt.room == nil && !rt.available })
    }

    @Test("who the Core's radio decoded comes on an unknown turn and summary, and goes with the next record without it")
    func decodedCallsign() async throws {
        let (_, station, rt, _) = try await connected()
        let name = RoundtableModel.Decoded(callsign: "VA3WTB", mode: "PACE V1")
        #expect(name.line == "VA3WTB \u{00B7} PACE V1" && name.spoken == "VA3WTB, PACE V1, decoded by your radio")
        func turn(_ kind: String, _ decoded: LinkJSON?, end: Int64? = nil) -> LinkMessage.RecordBatch.Record {
            var record = FakeStation.roundtableTurn(id: 11, start: 1_000, end: end, talkers: kind == "unknown" ? [] : ["W1AW"])
            record.fields["kind"] = .string(kind)
            record.fields["heard"] = .number(3)
            record.fields["decoded"] = decoded
            return record
        }
        func summary(_ state: String, _ decoded: LinkJSON?) -> [String: LinkJSON] {
            var fields = FakeStation.roundtableSummary(id: Self.usb, members: 2, state: state,
                                                       talkers: state == "unknown" ? [] : ["W1AW"])
            fields["decoded"] = decoded
            return fields
        }
        func shown() -> RoundtableModel.Turn? { rt.room?.now.first { $0.id == 11 } }
        let wire: LinkJSON = .object(["callsign": .string("VA3WTB"), "mode": .string("PACE V1")])
        try await station.deliverRoundtable()
        #expect(await settle { shown()?.kind == "talking" })

        await station.deliverRoundtableRoom(Self.usb, upserts: [turn("unknown", wire)])
        await station.deliverRoundtableRooms(upserts: [summary("unknown", wire)])
        #expect(await settle { shown()?.decoded == name && rt.rooms.last?.decoded == name })
        #expect(shown()?.kind == "unknown" && shown()?.heard == 3 && rt.rooms.last?.state == "unknown")
        // No callsign, no name.
        for empty: LinkJSON in [.object(["callsign": .string(""), "mode": .string("PACE V1")]),
                                .object(["mode": .string("PACE V1")]), .null] {
            await station.deliverRoundtableRoom(Self.usb, upserts: [turn("unknown", empty)])
            #expect(await settle { shown()?.kind == "unknown" && shown()?.decoded == nil })
            await station.deliverRoundtableRoom(Self.usb, upserts: [turn("unknown", wire)])
            #expect(await settle { shown()?.decoded == name })
        }
        // The next record without it: Unknown is back.
        await station.deliverRoundtableRoom(Self.usb, upserts: [turn("unknown", nil)])
        await station.deliverRoundtableRooms(upserts: [summary("unknown", nil)])
        #expect(await settle { shown()?.decoded == nil && rt.rooms.last?.decoded == nil })
        #expect(shown()?.kind == "unknown")
        // A known talker's turn and room take no name from a stray one.
        await station.deliverRoundtableRoom(Self.usb, upserts: [turn("talking", wire)])
        await station.deliverRoundtableRooms(upserts: [summary("talking", wire)])
        #expect(await settle { shown()?.kind == "talking" && rt.rooms.last?.state == "talking" })
        #expect(shown()?.decoded == nil && rt.rooms.last?.decoded == nil)
        // It ends with its name.
        await station.deliverRoundtableRoom(Self.usb, upserts: [turn("unknown", wire, end: 2_000)])
        #expect(await settle { rt.room?.earlier.first { $0.id == 11 }?.decoded == name })
    }

    @Test("a frequency's row carries the name its source room was decoded with")
    func decodedFrequencyRow() {
        let hz: Int64 = 7_200_000
        let name = RoundtableModel.Decoded(callsign: "VA3WTB", mode: "PACE V1")
        func row(keyed: Bool, decoded: RoundtableModel.Decoded?) -> RoundtableModel.RoomSummary? {
            let station = RoundtableModel.Station(ref: "a", sourceRoom: "fdvu-7200000", slice: 0, hz: hz, family: "fdvu",
                                                  callsign: "K4ABC", nth: 1, grid: nil, keyed: keyed, away: false, joining: false)
            return RoundtableModel.frequencyRows(of: [
                .init(id: "fdvu-7200000", band: "40m", family: "fdvu", hz: hz, state: "unknown", talkers: [], members: 1,
                      messages: 0, last: 0, folded: false, start: nil, heard: 0, readings: [], lastMessage: nil, ended: nil,
                      stations: [station], decoded: decoded)]).first
        }
        #expect(row(keyed: false, decoded: name)?.state == "unknown" && row(keyed: false, decoded: name)?.decoded == name)
        #expect(row(keyed: false, decoded: nil)?.state == "unknown" && row(keyed: false, decoded: nil)?.decoded == nil)
        // Someone known keyed on the frequency itself speaks for it.
        #expect(row(keyed: true, decoded: name)?.state == "talking" && row(keyed: true, decoded: name)?.decoded == nil)
    }

    @Test("members keep their joining order and a room keeps its last fifty messages")
    func joiningOrderAndFiftyMessages() async throws {
        let (_, station, rt, _) = try await connected()
        try await station.deliverRoundtable()
        #expect(await settle { rt.room?.members.count == 2 })
        // A third station joins, the first leaves: b/0 stays in its place.
        await station.deliverRoundtableRoom(Self.usb, upserts: [
            FakeStation.roundtableMember(ref: "c/2", callsign: "K1ABC", seq: 2),
        ], removes: ["member:a/1", "reading:a/1"])
        #expect(await settle { rt.room?.members.map(\.ref) == ["b/0", "c/2"] })
        let many = (0..<60).map { index in
            FakeStation.roundtableMessage(id: Int64(100 + index), t: Int64(2_000 + index), callsign: "W1AW",
                                          text: "line \(index)")
        }
        await station.deliverRoundtableRoom(Self.usb, upserts: many)
        #expect(await settle { rt.room?.messages.last?.id == 159 })
        let messages = try #require(rt.room?.messages)
        #expect(messages.count == RoundtableModel.roomMessages)
        #expect(messages.first?.id == 110)
    }

    @Test("a room is built once per change of its records, not on every read")
    func roomBuiltOncePerChange() async throws {
        let (_, station, rt, clock) = try await connected()
        let minute = Self.minute
        await clock.advance(by: 100 * minute)
        try await station.deliverRoundtable(Self.scene([
            FakeStation.roundtableMember(ref: "a/1", callsign: "W1AW", seq: 0),
            FakeStation.roundtableTurn(id: 2, start: 70 * minute, end: 75 * minute),
        ]))
        #expect(await settle { rt.room?.earlier.map(\.id) == [2] })
        let first = rt.view(of: Self.usb)
        let builds = rt.roomBuildsForTesting
        // The flag lines, the tags and the sheet ask on every pass.
        for _ in 0..<50 {
            #expect(rt.view(of: Self.usb) == first)
            _ = RoundtableFlagLine.line(rt, sliceId: 0)
        }
        #expect(rt.roomBuildsForTesting == builds)
        // A change to its records builds it anew.
        await station.deliverRoundtableRoom(Self.usb, upserts: [
            FakeStation.roundtableMember(ref: "c/2", callsign: "K1ABC", seq: 2),
        ])
        #expect(await settle { rt.view(of: Self.usb)?.members.map(\.ref) == ["a/1", "c/2"] })
        #expect(rt.roomBuildsForTesting > builds)
        // So does its earlier turn leaving the 30 minutes, with no record changed.
        await clock.advance(by: 5 * minute + 1)
        #expect(rt.view(of: Self.usb)?.earlier.isEmpty == true)
    }

    // MARK: Reading another room

    @Test("reading another room sends roundtable.read, then follows the stream the Core names")
    func readingAnotherRoom() async throws {
        let (model, station, rt, _) = try await connected()
        try await station.deliverRoundtable()
        #expect(await settle { rt.room?.id == Self.usb })
        let stream = "roundtableRoom:\(Self.cw)"
        #expect(!model.records.isWanted(stream))
        #expect(await rt.read(Self.cw) == nil)
        #expect(station.roundtableReads == [Self.cw])
        #expect(rt.readingRoomId == Self.cw)
        #expect(await sent(station, "records.subscribe") { $0.first?.value == .utf8(stream) } != nil)
        // The read went before the stream was asked for.
        let verbs = station.messages.compactMap(AccessoryPagesTests.invoke).map { invoke -> String in
            if case .utf8(let name)? = invoke.args.first?.value, invoke.verb.hasPrefix("records.") {
                return "\(invoke.verb) \(name)"
            }
            return invoke.verb
        }
        let read = try #require(verbs.firstIndex(of: "roundtable.read"))
        let follow = try #require(verbs.firstIndex(of: "records.subscribe \(stream)"))
        #expect(read < follow)
        #expect(model.records.isWanted(stream))
        #expect(await settle { rt.room?.id == Self.cw })
        #expect(rt.room?.members.map(\.callsign) == ["K1ABC"])
        // Back to the slice: the room is let go, and its stream stops.
        await rt.backToSlice()
        #expect(rt.readingRoomId == nil && !model.records.isWanted(stream))
        #expect(await sent(station, "roundtable.unread") == [.init(name: "roomId", value: .utf8(Self.cw))])
        #expect(await settle { rt.room?.id == Self.usb })
        #expect(model.records.isWanted("roundtableRoom:\(Self.usb)"))
        // A room the Core does not list: refused in its words, nothing read or followed.
        #expect(await rt.read("am-3885000") == FakeStation.roundtableNoRoomReason)
        #expect(rt.readingRoomId == nil && rt.note == FakeStation.roundtableNoRoomReason)
        #expect(!model.records.isWanted("roundtableRoom:am-3885000"))
        #expect(rt.room?.id == Self.usb)
    }

    // MARK: Actions

    @Test("a post returns the Core's answer, and its message arrives in the room")
    func posting() async throws {
        let (_, station, rt, _) = try await connected()
        try await station.deliverRoundtable()
        #expect(await settle { rt.room?.id == Self.usb })
        let result = await rt.post("73 all", in: Self.usb, clientId: "phone-1")
        #expect(result == .posted(messageId: "1001"))
        #expect(station.roundtablePosts == [.init(roomId: Self.usb, text: "73 all", clientId: "phone-1",
                                                  messageId: "1001")])
        #expect(await settle { rt.room?.messages.last?.text == "73 all" })
        // Roundtable drops: the Core says why it can't be posted.
        await station.deliverRoundtableState { $0.link = .reconnecting }
        #expect(await settle { rt.linkState == .reconnecting })
        #expect(await rt.post("again", in: Self.usb, clientId: "phone-2")
            == .refused(FakeStation.roundtableNotPostedReason))
        #expect(rt.note == FakeStation.roundtableNotPostedReason)
        #expect(station.roundtablePosts.count == 1)
    }

    @Test("a mention marked read on the phone is sent as roundtable.markMentionRead")
    func markingMentionsRead() async throws {
        let (_, station, rt, _) = try await connected()
        try await station.deliverRoundtable()
        #expect(await settle { rt.mentionCounts == [Self.cw: 1] })
        #expect(await rt.markMentionRead(upToMs: 1_790_000_000_000) == nil)
        #expect(await sent(station, "roundtable.markMentionRead")
            == [.init(name: "upToMs", value: .i64(1_790_000_000_000))])
        #expect(station.roundtableMentionsSeenMs == 1_790_000_000_000)
        // The other verbs, each with its arguments; the Core's echoes move the object.
        #expect(await rt.setHidden(true) == nil)
        #expect(await settle { rt.hidden })
        #expect(await rt.mute("k4abc/p") == nil)
        #expect(station.roundtableMuteList == ["K4ABC"])
        #expect(await rt.unmute("K4ABC") == nil)
        #expect(station.roundtableMuteList.isEmpty)
        #expect(await rt.mute("hello") == FakeStation.roundtableMuteReason)
        #expect(await rt.name(turn: "11", as: "W1AW") == nil)
        #expect(await sent(station, "roundtable.name")
            == [.init(name: "turnId", value: .utf8("11")), .init(name: "name", value: .utf8("W1AW"))])
        #expect(await rt.delete("21") == nil)
        #expect(await rt.report(kind: "message", target: "21", reason: "spam") == nil)
        #expect(await rt.answerFirstRun(live: true) == nil)
        #expect(await rt.webSignIn() == URL(string: FakeStation.roundtableWebLink))
        #expect(await rt.deleteArchive(confirm: "delete it") == FakeStation.roundtableConfirmReason)
        #expect(await rt.deleteArchive(confirm: RoundtableModel.deleteArchiveWords) == nil)
        #expect(station.roundtableAnswered == ["markMentionRead", "setHidden", "mute", "unmute", "mute", "name",
                                               "delete", "report", "answerFirstRun", "webSignIn", "deleteArchive",
                                               "deleteArchive"])
    }

    @Test("from a Core without Roundtable the model is unavailable and nothing is followed or sent")
    func aCoreWithoutRoundtable() async throws {
        let (model, station, rt, _) = try await connected(additions: [.spots])
        #expect(await settle { model.records.available })
        #expect(rt.version == 0 && !rt.available)
        #expect(rt.coreReason == RoundtableModel.olderCoreReason)
        #expect(await rt.setRunning(true) == RoundtableModel.olderCoreReason)
        #expect(await rt.setRunning(false) == RoundtableModel.olderCoreReason)
        #expect(await rt.post("hello", in: Self.usb) == .refused(RoundtableModel.olderCoreReason))
        #expect(await rt.read(Self.usb) == RoundtableModel.olderCoreReason)
        #expect(await rt.markMentionRead(upToMs: 5) == RoundtableModel.olderCoreReason)
        #expect(await rt.webSignIn() == nil)
        #expect(rt.readingRoomId == nil)
        await TransmitScreenTests.barrier(model, station)
        #expect(!model.records.isWanted("roundtableRooms"))
        #expect(!model.records.isWanted("roundtableRoom:\(Self.usb)"))
        let sent = station.messages.compactMap(AccessoryPagesTests.invoke)
        #expect(!sent.contains { $0.verb.hasPrefix("roundtable.")
            || $0.verb == "spots.connect" || $0.verb == "spots.disconnect" })
        #expect(!sent.contains { invoke in
            guard case .utf8(let stream)? = invoke.args.first?.value else {
                return false
            }
            return stream.hasPrefix("roundtableRoom")
        })
        #expect(rt.rooms.isEmpty && rt.room == nil)
    }

    // MARK: The windows (spec 8.6, wire spec 5.4.6)

    @Test("the earlier turns are the last thirty minutes, dropped on arrival, in the readers and by the timer")
    func earlierTurnsAreTheLastThirtyMinutes() async throws {
        let (_, station, rt, clock) = try await connected()
        let minute = Self.minute
        await clock.advance(by: 100 * minute)
        try await station.deliverRoundtable(Self.scene([
            FakeStation.roundtableMember(ref: "a/1", callsign: "W1AW", seq: 0),
            FakeStation.roundtableTurn(id: 1, start: 60 * minute, end: 65 * minute),
            FakeStation.roundtableTurn(id: 2, start: 70 * minute, end: 75 * minute),
            FakeStation.roundtableTurn(id: 3, start: 90 * minute, end: 95 * minute),
        ]))
        // Turn 1 ended 35 minutes ago: dropped on arrival.
        #expect(await settle { rt.room?.earlier.map(\.id) == [3, 2] })
        // Turn 2 leaves the window: the reader stops showing it at once.
        await clock.advance(by: 5 * minute + 1)
        #expect(rt.view(of: Self.usb)?.earlier.map(\.id) == [3])
        // A second past the moment, the timer drops it and the room in view follows.
        await clock.advance(by: 1_000)
        #expect(rt.room?.earlier.map(\.id) == [3])
        rt.pruneEarlierTurns()
        #expect(rt.room?.earlier.map(\.id) == [3])
        // Turn 3 ages out unasked once its time comes.
        await clock.advance(by: 20 * minute)
        #expect(rt.room?.earlier.isEmpty == true)
        #expect(rt.room?.members.map(\.ref) == ["a/1"])
    }

    @Test("the names to name a turn with are the last day's on that frequency, newest first")
    func recentNamesAreTheLastDayOnThatFrequency() async throws {
        let (_, station, rt, clock) = try await connected()
        let minute = Self.minute
        let hour = Self.hour
        await clock.advance(by: 30 * hour)
        let now = 30 * hour
        // K4ABC/P talked 10 minutes ago; an unknown turn 5 minutes ago was
        // named W4XYZ by two and k9awy by one.
        try await station.deliverRoundtable(Self.scene([
            FakeStation.roundtableMember(ref: "a/1", callsign: "W1AW", seq: 0),
            FakeStation.roundtableTurn(id: 1, start: now - 12 * minute, end: now - 10 * minute, talkers: ["K4ABC/P"]),
            FakeStation.roundtableTurn(id: 2, start: now - 6 * minute, end: now - 5 * minute),
            FakeStation.roundtableName(turn: 2, name: "W4XYZ", count: 2),
            FakeStation.roundtableName(turn: 2, name: "k9awy", count: 1),
        ]))
        let firstSeen = ["K9AWY", "W4XYZ", "K4ABC/P"]
        #expect(await settle { rt.recentNames(Self.usb) == firstSeen })
        #expect(rt.recentNames(Self.cw).isEmpty)

        // Two hours on, the earlier turns are gone from the room; their
        // names are not. W1AW talks now: used now, so first. A name given
        // as the base callsign of one already listed replaces it.
        await clock.advance(by: 2 * hour)
        #expect(rt.room?.earlier.isEmpty == true)
        await station.deliverRoundtableRoom(Self.usb, upserts: [
            FakeStation.roundtableTurn(id: 3, start: now + 2 * hour - minute, end: nil, talkers: ["W1AW"]),
            FakeStation.roundtableName(turn: 3, name: "K4ABC", count: 1),
        ])
        let later = ["K4ABC", "W1AW", "K9AWY", "W4XYZ"]
        #expect(await settle { rt.recentNames(Self.usb) == later })

        // The room closes and reopens on the same center: the same room
        // for this, so its names stay.
        await station.deliverRoundtableRoom(Self.usb, upserts: [], removes: [
            "member:a/1", "turn:1", "turn:2", "turn:3", "name:2:W4XYZ", "name:2:k9awy", "name:3:K4ABC",
        ])
        #expect(await settle { rt.room == nil })
        #expect(rt.recentNames(Self.usb) == later)
        await station.deliverRoundtableRoom(Self.usb, upserts: [
            FakeStation.roundtableMember(ref: "a/1", callsign: "W1AW", seq: 0),
        ])
        #expect(await settle { rt.room?.members.count == 1 })
        #expect(rt.recentNames(Self.usb) == later)

        // A day after each was last used, it leaves the list: turn 2's
        // names (used at 30 h less 5 minutes) go first.
        let day = 24 * hour
        await clock.advance(by: (now - 5 * minute + day + 1) - clock.now)
        #expect(rt.recentNames(Self.usb) == ["K4ABC", "W1AW"])
        await clock.advance(by: (now + 2 * hour + day + 1) - clock.now)
        #expect(rt.recentNames(Self.usb).isEmpty)
    }

    @Test("a viewed frequency's messages are that context's, and your own room's stay as they were")
    func messagesForAContext() async throws {
        let (model, station, rt, _) = try await connected(additions: [.roundtableFrequency])
        try await MainScreenShotTests.fill(station)
        #expect(await settle { !model.main.slices.entries.isEmpty })
        func message(_ id: Int64, hz: Double?, family: String?) -> LinkMessage.RecordBatch.Record {
            var record = FakeStation.roundtableMessage(id: id, t: 1_000 + id, callsign: "W1AW", text: "m\(id)")
            if let hz { record.fields["hz"] = .number(hz) }
            if let family { record.fields["family"] = .string(family) }
            return record
        }
        var scene = FakeStation.RoundtableScene(rooms: [], roomRecords: [
            "lsb-7236400": [message(1, hz: 7_236_400, family: "lsb"), message(2, hz: 7_240_000, family: "lsb"),
                            message(3, hz: 7_236_400, family: "usb"), message(4, hz: nil, family: nil)],
            "lsb-7225000": [message(5, hz: 7_225_000, family: "lsb"), message(6, hz: 7_229_500, family: "lsb")],
        ], sliceRooms: [:])
        scene.frequencyPresences = [0: "lsb-7236400"]
        try await station.deliverRoundtable(scene)
        rt.activeSliceId = 0
        #expect(await settle { rt.room?.id == "lsb-7236400" && rt.receivedMessages.count == 4 })
        #expect(rt.room?.messages.map(\.id) == [1, 2, 3, 4])
        _ = await rt.read("lsb-7225000")
        #expect(await settle { rt.receivedMessages.count == 6 })
        // Within the 5 kHz its stream carries, in its family; never another frequency's.
        #expect(rt.messages(for: "lsb-7225000").map(\.id) == [5, 6])
        #expect(await settle { rt.room?.messages.map(\.id) == [5, 6] })
        #expect(rt.messages(for: "lsb-7236400").map(\.id) == [1, 2])
        #expect(rt.messages(for: "not-a-context").isEmpty)
        await rt.backToSlice()
        #expect(await settle { rt.room?.id == "lsb-7236400" && rt.room?.messages.count == 6 })
    }

    @Test("frequency subscriptions follow exact slice Hz without an RF room, and preserve sender context and drafts")
    func frequencyContextWithoutRFMembership() async throws {
        let (model, station, rt, _) = try await connected(additions: [.roundtableFrequency])
        try await MainScreenShotTests.fill(station)
        #expect(await settle { model.main.catalogFeed.catalog != nil && !model.main.slices.entries.isEmpty })
        var message = FakeStation.roundtableMessage(id: 901, t: 1000, callsign: "W1AW", text: "Original frequency")
        message.fields["hz"] = .number(7_236_400)
        message.fields["family"] = .string("lsb")
        var scene = FakeStation.RoundtableScene(rooms: [], roomRecords: ["lsb-7236400": [message]], sliceRooms: [:])
        scene.frequencyPresences = [0: "lsb-7236400"]
        try await station.deliverRoundtable(scene)
        model.mirror.apply(.delta(.init(key: "slice:0", properties: [
            .init(name: "frequency", value: .f64(7_236_400)),
            .init(name: "dspMode", value: .enumeration(0)),
        ])))
        rt.activeSliceId = 0
        let ready = await settle { rt.activeContext?.id == "lsb-7236400" && rt.room?.messages.count == 1 }
        if !ready {
            print("Frequency fixture version=\(rt.version) context=\(String(describing: rt.activeContext)) note=\(rt.note ?? "none") reads=\(station.roundtableReads) followed=\(station.roundtableFollowed)")
        }
        try #require(ready)
        #expect(station.roundtableReads.contains("lsb-7236400"))
        #expect(station.roundtableFollowed.contains("roundtableFrequency:lsb-7236400"))
        rt.setDraft("Keep on the original frequency", for: "lsb-7236400")
        let postPrerequisites = "Frequency post prerequisites: connected=\(rt.connected) version=\(rt.version) backend=\(rt.serverFrequencyVersion) context=\(String(describing: rt.activeContext)) firstRun=\(rt.firstRunAnswered) hidden=\(rt.hidden) link=\(rt.linkState) members=\(String(describing: rt.room?.members)) note=\(rt.note ?? "none")"
        let postResult = await rt.post("hello", in: "lsb-7236400", clientId: "frequency-test")
        if postResult != .posted(messageId: "1001") {
            print("\(postPrerequisites); result=\(postResult); note after post=\(rt.note ?? "none")")
        }
        #expect(postResult == .posted(messageId: "1001"))
        let originalCount = station.roundtablePosts.count
        let otherSlice = RoundtableModel.FrequencyContext(sliceId: 1, hz: 7_236_400, family: "lsb")
        if case .refused = await rt.post("Wrong slice", in: "lsb-7236400", context: otherSlice) {} else {
            Issue.record("An original draft cannot migrate to another slice at the same Hz")
        }
        #expect(station.roundtablePosts.count == originalCount)
        let args = await sent(station, "roundtable.postAt")
        #expect(args?.contains(.init(name: "sliceId", value: .i64(0))) == true)
        #expect(args?.contains(.init(name: "hz", value: .i64(7_236_400))) == true)
        model.mirror.apply(.delta(.init(key: "slice:0", properties: [
            .init(name: "frequency", value: .f64(7_250_001)),
        ])))
        #expect(await settle { rt.activeContext?.hz == 7_250_001 })
        let before = station.roundtablePosts.count
        if case .refused = await rt.post("Keep on the original frequency", in: "lsb-7236400") {} else {
            Issue.record("A stale frequency retry must refuse")
        }
        #expect(station.roundtablePosts.count == before)
        #expect(rt.draft("lsb-7236400") == "Keep on the original frequency")
        #expect(rt.draft("lsb-7250001").isEmpty)
        #expect(rt.receivedMessages.first(where: { $0.id == 901 })?.hz == 7_236_400)
        await model.disconnect()
    }

    private static func historyMessage(_ id: Int64, state: String = "shown", text: String = "Received earlier") -> LinkMessage.RecordBatch.Record {
        var record = FakeStation.roundtableMessage(id: id, t: id, callsign: "W1AW", text: text)
        record.fields["hz"] = .number(7_236_400)
        record.fields["family"] = .string("lsb")
        record.fields["state"] = .string(state)
        if state != "shown" { record.fields["text"] = .null }
        return record
    }

    @Test("active frequency reports keep updating while another frequency's detail is open")
    func activeFrequencyRemainsLiveWhileBrowsing() async throws {
        let (model, station, rt, _) = try await historyConnected([Self.historyMessage(901)])
        let active = "lsb-7236400"
        let detail = "usb-14200000"
        await station.deliverRoundtableRoom(active, upserts: [
            FakeStation.roundtableMember(ref: "listener", callsign: "W1AW", seq: 0),
            FakeStation.roundtableReading(ref: "listener", dbm: -83, t: 1000, turn: 11),
            FakeStation.roundtableTurn(id: 11, start: 900, end: nil, talkers: ["K1ABC"]),
        ])
        await station.deliverRoundtableRoom(detail, upserts: [
            FakeStation.roundtableMember(ref: "listener", callsign: "N4XYZ", seq: 0),
            FakeStation.roundtableReading(ref: "listener", dbm: -101, t: 1000, turn: 22),
            FakeStation.roundtableTurn(id: 22, start: 900, end: nil, talkers: ["N0CALL"]),
        ])
        #expect(await rt.read(detail) == nil)
        try #require(await settle { rt.room?.id == detail && rt.room?.now.first?.id == 22 })
        #expect(Set(station.roundtableFollowed.filter { $0.hasPrefix(RoundtableModel.frequencyStreamPrefix) })
                == Set([active, detail].map { RoundtableModel.frequencyStreamPrefix + $0 }))
        let originalReads = station.roundtableReads.filter { $0 == active }.count
        var changes = 0
        let observation = rt.objectWillChange.sink { changes += 1 }
        defer { observation.cancel() }
        await station.deliverRoundtableRoom(active, upserts: [
            FakeStation.roundtableReading(ref: "listener", dbm: -67.5, t: 1100, turn: 11),
        ])
        try #require(await settle { rt.view(of: active)?.members.first?.reading?.dbm == -67.5 })
        #expect(changes > 0)
        #expect(rt.room?.id == detail && rt.room?.members.first?.reading?.dbm == -101)
        #expect(rt.activeContext?.id == active)
        await station.deliverRoundtableRoom(active, upserts: [
            FakeStation.roundtableTurn(id: 12, start: 1200, end: nil, talkers: ["K9XYZ"]),
            FakeStation.roundtableReading(ref: "listener", dbm: -65, t: 1200, turn: 12),
            Self.historyMessage(901, state: "removed"),
        ], removes: ["turn:11"])
        try #require(await settle { rt.view(of: active)?.now.map(\.id) == [12]
            && rt.receivedMessages.first { $0.id == 901 }?.state == "removed" })
        #expect(rt.room?.now.map(\.id) == [22])
        await rt.backToSlice()
        try #require(await settle { !station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + detail) })
        #expect(station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + active))
        #expect(station.roundtableReads.filter { $0 == active }.count == originalReads)
        #expect(rt.room?.members.first?.reading?.dbm == -65)
        #expect(rt.receivedMessages.contains { $0.id == 901 })
        try #require(await settle { station.roundtableFrequencyReaders == [active] })
        #expect(station.messages.allSatisfy { if case .propertyWrite = $0 { return false }; return true })
        await model.disconnect()
    }

    @Test("frequency wants deduplicate active detail and follow a selected slice change without retuning")
    func frequencyWantsFollowSelectedSlice() async throws {
        let (model, station, rt, _) = try await historyConnected([Self.historyMessage(901)])
        let active = "lsb-7236400"
        let detail = "usb-14200000"
        let initialReads = station.roundtableReads.filter { $0 == active }.count
        #expect(await rt.read(active) == nil)
        await TransmitScreenTests.barrier(model, station)
        #expect(station.roundtableReads.filter { $0 == active }.count == initialReads)
        #expect(await rt.read(detail) == nil)
        try #require(await settle { station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + detail) })
        rt.activeSliceId = 1
        let next = try #require(rt.activeContext?.id)
        #expect(next != active)
        try #require(await settle { station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + next)
            && !station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + active) })
        #expect(rt.readingRoomId == detail)
        #expect(station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + detail))
        #expect(station.messages.compactMap(AccessoryPagesTests.invoke).allSatisfy {
            !$0.verb.lowercased().contains("tune")
        })
        #expect(station.messages.allSatisfy { if case .propertyWrite = $0 { return false }; return true })
        await model.disconnect()
    }

    @Test("A split TX reader leaves the active slice and message inspector in place")
    func splitReportReader() async throws {
        let (model, station, rt, _) = try await historyConnected([Self.historyMessage(901)])
        let active = rt.activeContext
        let tx = try #require(rt.sliceContexts[1]?.id)
        let detail = "usb-14200000"
        let stream = RoundtableModel.frequencyStreamPrefix + tx
        #expect(await rt.read(detail) == nil)
        rt.followReports(on: 1)
        try #require(await settle { station.roundtableFollowed.contains(stream) })
        rt.followReports(on: nil)
        try #require(await settle { !station.roundtableFollowed.contains(stream) })
        #expect(rt.activeContext == active)
        #expect(rt.readingRoomId == detail)
        #expect(station.messages.allSatisfy { if case .propertyWrite = $0 { return false }; return true })
        await model.disconnect()
    }

    @Test("a late detail acknowledgement is released without replacing the active stream")
    func supersededFrequencyAcknowledgement() async throws {
        let replies = HeldCommandReplies()
        let (model, station, rt, _) = try await historyConnected([Self.historyMessage(901)], replies: replies)
        let active = "lsb-7236400"
        let detail = "usb-14200000"
        replies.hold("roundtable.readAt")
        #expect(await rt.read(detail) == nil)
        try #require(await settle { replies.count("roundtable.readAt") == 1 })
        await rt.backToSlice()
        await replies.release("roundtable.readAt")
        try #require(await sent(station, "roundtable.unreadAt", matching: {
            $0.contains(.init(name: "hz", value: .i64(14_200_000)))
        }) != nil)
        await TransmitScreenTests.barrier(model, station)
        #expect(rt.readingRoomId == nil && rt.room?.id == active)
        #expect(station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + active))
        #expect(!station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + detail))
        #expect(station.roundtableReads.filter { $0 == active }.count == 1)
        await model.disconnect()
    }

    @Test("a refused detail read leaves active reports subscribed and does not retry on record updates")
    func refusedFrequencyDetailKeepsActive() async throws {
        let (model, station, rt, _) = try await historyConnected([Self.historyMessage(901)])
        station.refuseNext("roundtable.readAt", reason: "Detail unavailable")
        #expect(await rt.read("usb-14200000") == nil)
        try #require(await settle { rt.note == "Detail unavailable" })
        let reads = station.messages.compactMap(AccessoryPagesTests.invoke).filter { $0.verb == "roundtable.readAt" }.count
        await station.deliverRoundtableRoom("lsb-7236400", upserts: [
            FakeStation.roundtableMember(ref: "listener", callsign: "W1AW", seq: 0),
            FakeStation.roundtableReading(ref: "listener", dbm: -63, t: 1200, turn: 11),
        ])
        try #require(await settle { rt.view(of: "lsb-7236400")?.members.first?.reading?.dbm == -63 })
        #expect(station.messages.compactMap(AccessoryPagesTests.invoke).filter { $0.verb == "roundtable.readAt" }.count == reads)
        #expect(station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + "lsb-7236400"))
        await model.disconnect()
    }

    @Test("a mismatched frequency stream acknowledgement cannot attach records to the wrong view")
    func mismatchedFrequencyAcknowledgement() async throws {
        let (model, station, rt, _) = try await historyConnected([Self.historyMessage(901)])
        let active = "lsb-7236400"
        let detail = "usb-14200000"
        station.setRoundtableReadStream(RoundtableModel.frequencyStreamPrefix + active, for: detail)
        #expect(await rt.read(detail) == nil)
        try #require(await settle { rt.note == RoundtableModel.noAnswerReason })
        try #require(await settle { station.roundtableFrequencyReaders == [active] })
        #expect(!station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + detail))
        #expect(rt.room?.id == detail && rt.room?.members.isEmpty == true)
        #expect(rt.view(of: active)?.messages.contains { $0.id == 901 } == true)
        await model.disconnect()
    }

    @Test("fresh sessions reacquire active and detail contexts and discard the previous session's late acknowledgement")
    func frequencyReadersReconnectWithDetail() async throws {
        let replies = HeldCommandReplies()
        let (model, old, rt, _) = try await historyConnected([Self.historyMessage(901)], replies: replies)
        let active = "lsb-7236400"
        let detail = "usb-14200000"
        replies.hold("roundtable.readAt")
        #expect(await rt.read(detail) == nil)
        try #require(await settle { replies.count("roundtable.readAt") == 1 })
        let generation = rt.connectionGeneration
        await model.disconnect()
        try #require(await settle { !rt.connected })
        let next = try FakeStation(additions: [.roundtableFrequency])
        await model.connect(to: next.endpoint, trust: next.trust, authenticator: next.authenticator,
                            transportFactory: next.transportFactory)
        #expect(await next.waitUntilLive())
        try #require(await settle { model.connection == .connected })
        try await MainScreenShotTests.fill(next)
        var scene = FakeStation.RoundtableScene(rooms: [], roomRecords: [
            active: [Self.historyMessage(901, state: "removed")],
            detail: [FakeStation.roundtableMember(ref: "detail", callsign: "N4XYZ", seq: 0)],
        ], sliceRooms: [:])
        scene.frequencyPresences = [0: active]
        try await next.deliverRoundtable(scene)
        try #require(await settle { rt.connectionGeneration != generation
            && next.roundtableFrequencyReaders == [active, detail]
            && next.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + detail)
            && rt.room?.members.first?.callsign == "N4XYZ" })
        let reads = next.roundtableReads
        await replies.release("roundtable.readAt")
        await TransmitScreenTests.barrier(model, next)
        #expect(next.roundtableReads == reads)
        #expect(next.roundtableFrequencyReaders == [active, detail])
        #expect(rt.readingRoomId == detail)
        #expect(rt.receivedMessages.first { $0.id == 901 }?.state == "removed")
        #expect(old.roundtableReads.contains(detail))
        await model.disconnect()
    }

    @Test("stopping or removing frequency capability releases both readers while retaining received history")
    func frequencyReadersReleaseOnStopAndDowngrade() async throws {
        let (model, station, rt, _) = try await historyConnected([Self.historyMessage(901)])
        let active = "lsb-7236400"
        let detail = "usb-14200000"
        #expect(await rt.read(detail) == nil)
        try #require(await settle { station.roundtableFrequencyReaders == [active, detail] })
        #expect(await rt.setRunning(false) == nil)
        try #require(await settle { rt.linkState == .off && station.roundtableFrequencyReaders.isEmpty
            && !station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + active)
            && !station.roundtableFollowed.contains(RoundtableModel.frequencyStreamPrefix + detail) })
        #expect(rt.receivedMessages.map(\.id) == [901])
        #expect(await rt.setRunning(true) == nil)
        try #require(await settle { station.roundtableFrequencyReaders == [active, detail] })
        await station.deliver(.recordBatch(.init(stream: FakeStation.roundtableRoomsStream, generation: 1,
            reset: false, upserts: [], removes: ["frequency-capability"])))
        try #require(await settle { !rt.frequencyAvailable && station.roundtableFrequencyReaders.isEmpty })
        #expect(rt.readingRoomId == nil)
        #expect(rt.receivedMessages.map(\.id) == [901])
        await model.disconnect()
    }

    private func historyConnected(_ messages: [LinkMessage.RecordBatch.Record], replies: HeldCommandReplies? = nil) async throws
        -> (AppModel, FakeStation, RoundtableModel, TestLinkClock) {
        let (model, station, rt, clock) = try await connected(additions: [.roundtableFrequency], replies: replies)
        try await MainScreenShotTests.fill(station)
        let context = "lsb-7236400"
        var scene = FakeStation.RoundtableScene(rooms: [], roomRecords: [context: messages], sliceRooms: [:])
        scene.frequencyPresences = [0: context]
        try await station.deliverRoundtable(scene)
        model.mirror.apply(.delta(.init(key: "slice:0", properties: [
            .init(name: "frequency", value: .f64(7_236_400)), .init(name: "dspMode", value: .enumeration(0))])))
        rt.activeSliceId = 0
        try #require(await settle { rt.receivedMessages.count == min(messages.count, 200)
            && rt.room?.frequencyView == true && rt.historyStatus == nil && !station.roundtableHistoryRequests.isEmpty })
        return (model, station, rt, clock)
    }

    @Test("retuned received IDs refresh deletion, moderation, expiry and real restoration without discovery")
    func retainedHistoryAfterRetuning() async throws {
        let (model, station, rt, clock) = try await historyConnected([Self.historyMessage(901), Self.historyMessage(902), Self.historyMessage(903)])
        let mentions = rt.mentionCounts
        model.mirror.apply(.delta(.init(key: "slice:0", properties: [.init(name: "frequency", value: .f64(7_250_001))])))
        try #require(await settle { rt.activeContext?.hz == 7_250_001
            && !station.roundtableFollowed.contains("roundtableFrequency:lsb-7236400") })
        for (id, state) in [(Int64(901), "deleted"), (902, "removed"), (903, "expired")] {
            station.setRoundtableHistoryState(.init(id: id, state: state, text: nil))
        }
        rt.refreshReceivedHistory()
        #expect(await settle { rt.receivedMessages.map(\.state) == ["deleted", "removed", "expired"] && rt.historyStatus == nil })
        #expect(rt.receivedMessages.allSatisfy { $0.text == nil && $0.hz == 7_236_400 })
        #expect(rt.mentionCounts == mentions)
        station.setRoundtableHistoryState(.init(id: 902, state: "shown", text: "Actually restored by helper"))
        await clock.advance(by: 10_000)
        #expect(await settle { rt.receivedMessages.first(where: { $0.id == 902 })?.text == "Actually restored by helper" })
        #expect(rt.receivedMessages.map(\.id) == [901, 902, 903])
        #expect(station.roundtableHistoryRequests.allSatisfy { $0.count <= 200 && Set($0).count == $0.count })
        let draftContext = try #require(rt.room?.id)
        rt.setDraft("keep this slice draft", for: draftContext)
        let draftKey = rt.draftKey(draftContext)
        await model.disconnect()
        #expect(await settle { rt.historyStatus == "History stale · offline" })
        #expect(rt.room?.messages.count == 3, "Disconnected received history stays visible")
        #expect(rt.room?.messages.first(where: { $0.id == 902 })?.text == "Actually restored by helper")
        #expect(rt.draftKey(draftContext) == draftKey)
        #expect(rt.draft(draftContext) == "keep this slice draft")
        rt.setDraft("edited while offline", for: draftContext)
        #expect(rt.drafts[draftKey] == "edited while offline")
    }

    @Test("history snapshots guard each ID against newer live tombstones and ignore unrelated busy arrivals")
    func retainedHistoryLiveGenerationGuards() async throws {
        let heldReplies = HeldCommandReplies()
        let (model, station, rt, _) = try await historyConnected([Self.historyMessage(901), Self.historyMessage(902)], replies: heldReplies)
        station.setRoundtableHistoryState(.init(id: 902, state: "removed", text: nil))
        heldReplies.hold("roundtable.history")
        rt.refreshReceivedHistory()
        try #require(await settle { heldReplies.count("roundtable.history") >= 1 })
        await station.deliverRoundtableRoom("lsb-7236400", upserts: [
            Self.historyMessage(901, state: "deleted"), Self.historyMessage(904, text: "Unrelated live arrival")])
        try #require(await settle { rt.receivedMessages.first(where: { $0.id == 901 })?.state == "deleted"
            && rt.receivedMessages.contains(where: { $0.id == 904 }) })
        await heldReplies.release("roundtable.history")
        #expect(await settle { rt.receivedMessages.first(where: { $0.id == 902 })?.state == "removed" && rt.historyStatus == nil })
        #expect(rt.receivedMessages.first(where: { $0.id == 901 })?.text == nil)
        // A history tombstone also survives reconstruction caused by a meter
        // or member record while the active stream still holds old shown text.
        await station.deliverRoundtableRoom("lsb-7236400", upserts: [FakeStation.roundtableMember(ref: "m", callsign: "N4XYZ", seq: 0)])
        #expect(await settle { rt.room?.members.count == 1 })
        #expect(rt.room?.messages.first(where: { $0.id == 902 })?.state == "removed")
        #expect(rt.room?.messages.first(where: { $0.id == 902 })?.text == nil)
        await model.disconnect()
    }

    @Test("history cache and metadata stay bounded; malformed replies cannot discover or restore text")
    func retainedHistoryBoundsAndMalformedReplies() async throws {
        let (model, station, rt, _) = try await historyConnected((1...240).map { Self.historyMessage(Int64($0)) })
        #expect(rt.receivedMessages.count == 200 && rt.receivedMessages.first?.id == 41)
        let ids = rt.receivedMessages.map(\.id)
        let mentions = rt.mentionCounts
        station.setRoundtableHistoryReplyOverride("[{\"id\":99999,\"state\":\"shown\",\"text\":\"Unrequested discovery\"}]")
        rt.refreshReceivedHistory()
        #expect(await settle { rt.historyStatus == "History stale · refresh failed" })
        #expect(rt.receivedMessages.map(\.id) == ids && rt.mentionCounts == mentions)
        #expect(!rt.receivedMessages.contains(where: { $0.id == 99999 }))
        station.setRoundtableHistoryReplyOverride("not JSON")
        rt.refreshReceivedHistory()
        #expect(await settle { rt.historyStatus == "History stale · refresh failed" })
        #expect(rt.receivedMessages.map(\.id) == ids)
        station.setRoundtableHistoryReplyOverride(nil)
        rt.refreshReceivedHistory()
        #expect(await settle { rt.historyStatus == nil })
        #expect(station.roundtableHistoryRequests.allSatisfy { $0.count <= 200 })
        await model.disconnect()
    }

    @Test("reconnect validates an old retained ID beyond fifty newer messages and cancels the old session reply")
    func retainedHistoryReconnectBeyondBacklog() async throws {
        let heldReplies = HeldCommandReplies()
        let (model, old, rt, _) = try await historyConnected([Self.historyMessage(901)], replies: heldReplies)
        heldReplies.hold("roundtable.history")
        rt.refreshReceivedHistory()
        try #require(await settle { heldReplies.count("roundtable.history") >= 1 })
        let generation = rt.connectionGeneration
        await model.disconnect()
        #expect(await settle { rt.historyStatus == "History stale · offline" })
        let next = try FakeStation(additions: [.roundtableFrequency])
        // Sixty later stored messages: only the latest fifty are in the view.
        for id in 1000..<1060 { next.setRoundtableHistoryState(.init(id: Int64(id), state: "shown", text: "Newer")) }
        next.setRoundtableHistoryState(.init(id: 901, state: "removed", text: nil))
        var scene = FakeStation.RoundtableScene(rooms: [], roomRecords: ["lsb-7236400": (1010..<1060).map { Self.historyMessage(Int64($0)) }], sliceRooms: [:])
        scene.frequencyPresences = [0: "lsb-7236400"]
        await model.connect(to: next.endpoint, trust: next.trust, authenticator: next.authenticator, transportFactory: next.transportFactory)
        #expect(await next.waitUntilLive())
        try #require(await settle { model.connection == .connected })
        try await MainScreenShotTests.fill(next)
        // Deliver the Core's live object and records after its real session
        // snapshot, as all other Roundtable fixtures do. Pre-session delivery
        // populates the generic fake catalogue without a live record owner.
        try await next.deliverRoundtable(scene)
        let refreshed = await settle { rt.connectionGeneration != generation && rt.receivedMessages.count >= 51
            && rt.receivedMessages.first(where: { $0.id == 901 })?.state == "removed" && rt.historyStatus == nil }
        if !refreshed {
            print("History reconnect version=\(rt.version) connected=\(rt.connected) link=\(rt.linkState) status=\(rt.historyStatus ?? "nil") count=\(rt.receivedMessages.count) reads=\(next.roundtableReads) history=\(next.roundtableHistoryRequests) streams=\(next.roundtableFollowed)")
        }
        try #require(refreshed)
        await heldReplies.release("roundtable.history")
        await TransmitScreenTests.barrier(model, next)
        #expect(rt.receivedMessages.first(where: { $0.id == 901 })?.text == nil)
        #expect(next.roundtableHistoryRequests.contains(where: { $0.contains(901) }))
        await model.disconnect()
    }

    @Test("exact directory preserves duplicate refs and nullable bearings without inventing sender Hz")
    func directoryAndScopedReadings() async throws {
        let (model, station, rt, _) = try await connected()
        func member(_ source: String, _ call: String, _ bearing: LinkJSON) -> LinkMessage.RecordBatch.Record {
            var record = FakeStation.roundtableMember(ref: "same", callsign: call, seq: 0)
            record.id = "member:" + source + "/same"
            record.fields["sourceRoom"] = .string(source)
            record.fields["hz"] = .number(14_200_010)
            record.fields["bearingDeg"] = bearing
            return record
        }
        func reading(_ source: String, _ dbm: Double) -> LinkMessage.RecordBatch.Record {
            var record = FakeStation.roundtableReading(ref: "same", dbm: dbm, t: 1000, turn: 9)
            record.id = "reading:" + source + "/same"
            record.fields["sourceRoom"] = .string(source)
            return record
        }
        var summary = FakeStation.roundtableSummary(id: Self.usb, members: 2)
        summary["stations"] = .array(["usb-14200000", "usb-14204000"].map { source in
            .object(["ref": .string("same"), "sourceRoom": .string(source), "slice": .number(1),
                     "hz": .number(14_200_010), "family": .string("usb"), "callsign": .string("W1AW"),
                     "nth": .number(1), "grid": .null, "keyed": .bool(false), "away": .bool(false),
                     "joining": .bool(false)])
        })
        // The directory retains every slice placement, while one scoped person
        // at the same exact Hz appears only once in a cochannel stack.
        if case .array(var stations)? = summary["stations"], case .object(var same) = stations[0] {
            same["slice"] = .number(2)
            stations.append(.object(same))
            summary["stations"] = .array(stations)
        }
        let scene = FakeStation.RoundtableScene(rooms: [summary], roomRecords: [Self.usb: [
            member("usb-14200000", "W1AW", .number(82)), reading("usb-14200000", -73),
            member("usb-14204000", "K4ABC", .number(82.5)), reading("usb-14204000", -91),
            FakeStation.roundtableMessage(id: 20, t: 1000, callsign: "Legacy", text: "No sender Hz"),
        ]], sliceRooms: [0: Self.usb])
        try await station.deliverRoundtable(scene)
        #expect(await settle { rt.room?.members.count == 2 && rt.directory.count == 3 })
        #expect(Set(rt.directory.map(\.id)).count == 2)
        let members = try #require(rt.room?.members)
        #expect(Set(members.map(\.id)).count == 2)
        #expect(members.first(where: { $0.callsign == "W1AW" })?.reading?.dbm == -73)
        #expect(members.first(where: { $0.callsign == "K4ABC" })?.reading?.dbm == -91)
        #expect(members.first(where: { $0.callsign == "W1AW" })?.bearingDeg == 82)
        #expect(members.first(where: { $0.callsign == "K4ABC" })?.bearingDeg == nil)
        #expect(rt.room?.messages.first?.hz == nil)
        var capabilities = model.mirror.capabilities.mapValues(\.wireValue)
        capabilities["stationRoundtableVersion"] = .i64(2)
        await station.deliver(.capabilities(.init(properties: capabilities.map { .init(name: $0.key, value: $0.value) })))
        await station.deliverRoundtableFrequencyCapability(true)
        #expect(await settle { rt.version == 2 && rt.frequencyAvailable })
        #expect(rt.frequencyRows.count == 1 && rt.frequencyRows.first?.stations.count == 2)
        let tags = RoundtableTagLayout.tags(rt, sliceIds: [])
        #expect(tags.count == 1 && tags.first?.hz == 14_200_010)
        #expect(tags.first?.label == "W1AW\nW1AW")
        let narrow = RoundtableTagLayout.layout([
            RoundtableTag(roomId: "earlier", hz: 10), RoundtableTag(roomId: "neighbor", hz: 20),
            RoundtableTag(roomId: "selected", hz: 90, mine: true)],
            hzPerPoint: 1, leftHz: 0, width: 100, tagWidth: 80, gap: 4)
        #expect(narrow.count == 1 && narrow.first?.roomIds == ["selected"] && narrow.first?.folded == false)
        await model.disconnect()
    }

    @Test("through the real session a non-active double reads as a double with both names, and the card freezes on a dropped link")
    func nonActiveDoubleAndFrozenCard() async throws {
        let (model, station, rt, _) = try await connected()
        let source = "lsb-7236000"
        var doubled = FakeStation.roundtableSummary(id: source, members: 2, state: "quiet", talkers: [])
        doubled["stations"] = .array([
            FakeStation.roundtableStation(ref: "a", callsign: "K4ABC", sourceRoom: source, hz: 7_236_400, keyed: true),
            FakeStation.roundtableStation(ref: "b", callsign: "N3XYZ", sourceRoom: source, hz: 7_236_700, keyed: true),
        ])
        var neighbor = FakeStation.roundtableSummary(id: "lsb-7240000", members: 1, state: "quiet", talkers: [])
        neighbor["stations"] = .array([
            FakeStation.roundtableStation(ref: "c", callsign: "W1AW", sourceRoom: "lsb-7240000", hz: 7_239_000, keyed: true),
        ])
        try await station.deliverRoundtable(.init(rooms: [doubled, neighbor], link: .live, linkSince: 3_600_000))
        var capabilities = model.mirror.capabilities.mapValues(\.wireValue)
        capabilities["stationRoundtableVersion"] = .i64(2)
        await station.deliver(.capabilities(.init(properties: capabilities.map { .init(name: $0.key, value: $0.value) })))
        await station.deliverRoundtableFrequencyCapability(true)
        #expect(await settle { rt.frequencyAvailable && rt.frequencyRows.count == 3 })
        #expect(rt.frequencyRows.map(\.state) == ["doubled", "doubled", "talking"])
        #expect(rt.frequencyRows[0].keyedNames == ["K4ABC", "N3XYZ"])
        let tags = RoundtableTagLayout.tags(rt, sliceIds: [])
        #expect(tags[0].glyph == .doubled && tags[0].label == "Double\nK4ABC\nN3XYZ")
        #expect(tags[2].glyph == .talking && tags[2].label == "W1AW")
        let live = rt.cardData(context: "lsb-7236400")
        #expect(live.kind == .double && live.keyed == ["K4ABC", "N3XYZ"] && !live.frozen && live.note == nil)
        #expect(live.people == ["K4ABC"] && live.rows.isEmpty)

        await station.deliverRoundtableState { $0.link = .offline }
        #expect(await settle { rt.linkState == .offline })
        let offline = rt.cardData(context: "lsb-7236400")
        #expect(offline.frozen && offline.note == "Offline since 01:00 UTC")
        #expect(RoundtableTagLayout.display(rt) == .stale)
        // A frequency nobody is listed on still has a card to read.
        #expect(rt.cardData(context: "lsb-7300000").hz == 7_300_000)
        await model.disconnect()
    }

    @Test("canonical Core frequency record enables people rows and exact reads")
    func canonicalFrequencyCapability() async throws {
        let (model, station, rt, _) = try await connected(additions: [.roundtableFrequency])
        var capabilities = model.mirror.capabilities.mapValues(\.wireValue)
        capabilities["stationRoundtableVersion"] = .i64(2)
        await station.deliver(.capabilities(.init(properties: capabilities.map { .init(name: $0.key, value: $0.value) })))
        var quiet = FakeStation.roundtableSummary(id: Self.usb, members: 1, state: "quiet", talkers: [])
        var joining = FakeStation.roundtableSummary(id: "usb-14204000", members: 0, state: "quiet", talkers: [])
        func presence(_ source: String, _ call: String, _ hz: Int64, joining: Bool) -> LinkJSON {
            .array([.object(["ref": .string(call), "sourceRoom": .string(source), "slice": .number(0),
                            "hz": .number(Double(hz)), "family": .string("usb"), "callsign": .string(call),
                            "nth": .number(1), "grid": .null, "keyed": .bool(false), "away": .bool(false),
                            "joining": .bool(joining)])])
        }
        quiet["stations"] = presence(Self.usb, "W1AW", 14_200_123, joining: false)
        joining["stations"] = presence("usb-14204000", "K4ABC", 14_204_321, joining: true)
        let empty = FakeStation.roundtableSummary(id: "cw-7030000", members: 0, state: "quiet", talkers: [])
        let scene = FakeStation.RoundtableScene(rooms: [quiet, joining, empty], sliceRooms: [:])
        try await station.deliverRoundtable(scene)
        try #require(await settle { rt.rooms.count == 3 && rt.version == 2 })
        await station.deliver(.recordBatch(.init(stream: "roundtableRooms", generation: 1, reset: false,
                                                upserts: [], removes: ["frequency-capability"])))
        try #require(await settle { !rt.frequencyAvailable })
        // Independent of FakeStation.roundtableFrequencyCapability: this is the
        // literal fields object emitted by C++ RoundtableModel::roomsRecords().
        let canonical = LinkMessage.RecordBatch.Record(id: "frequency-capability",
            fields: ["record": .string("frequency"), "version": .number(1)])
        await station.deliver(.recordBatch(.init(stream: "roundtableRooms", generation: 1, reset: false,
                                                upserts: [canonical], removes: [])))
        try #require(await settle(seconds: 2) { rt.frequencyAvailable })
        #expect(rt.serverFrequencyVersion == 1 && rt.frequencyReason == nil)
        #expect(rt.frequencyRows.map(\.hz) == [14_200_123, 14_204_321])
        #expect(rt.frequencyRows.map(\.members) == [1, 1])
        #expect(rt.frequencyRows.last?.stations.first?.joining == true)
        let tags = RoundtableTagLayout.tags(rt, sliceIds: [])
        #expect(tags.map(\.label) == ["W1AW", "K4ABC"])
        let chips = RoundtableToolsList.chips(rt.frequencyRows)
        #expect(chips.map(\.id) == ["all", "20m"] && chips.first?.count == 2)
        let rows = RoundtableToolsList.rows(rt.frequencyRows, chip: "all", sliceRooms: [:], letters: [:],
                                            mentionCounts: [:], now: 0)
        #expect(rows.map(\.who) == ["W1AW", "K4ABC"])
        #expect(await rt.read(rt.frequencyRows[0].id) == nil)
        #expect(await sent(station, "roundtable.readAt") != nil)
        #expect(!station.roundtableAnswered.contains("read"))
        await station.deliver(.recordBatch(.init(stream: "roundtableRooms", generation: 1, reset: false,
                                                upserts: [], removes: ["frequency-capability"])))
        #expect(await settle { !rt.frequencyAvailable && rt.frequencyReason != nil })
        await model.disconnect()
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        #expect(await settle { rt.connected && rt.version == 2 })
        await station.deliver(.recordBatch(.init(stream: "roundtableRooms", generation: 1, reset: true,
                                                upserts: [canonical], removes: [])))
        #expect(await settle { rt.frequencyAvailable && rt.frequencyRows.isEmpty && rt.frequencyReason == nil })
        await model.disconnect()
    }

    @Test("Core v2 uses honest legacy fallback until backend frequency metadata, including an empty directory")
    func backendFrequencyNegotiation() async throws {
        let (model, station, rt, _) = try await connected()
        var capabilities = model.mirror.capabilities.mapValues(\.wireValue)
        capabilities["stationRoundtableVersion"] = .i64(2)
        await station.deliver(.capabilities(.init(properties: capabilities.map { .init(name: $0.key, value: $0.value) })))
        try #require(await settle { rt.version == 2 })
        #expect(!rt.frequencyAvailable && rt.serverFrequencyVersion == 0)
        #expect(rt.frequencyReason?.contains("server") == true)
        _ = await rt.read(Self.usb)
        #expect(station.roundtableAnswered.contains("read"))
        #expect(!station.roundtableAnswered.contains("readAt"))
        await station.deliverRoundtableFrequencyCapability(true)
        try #require(await settle { rt.frequencyAvailable })
        #expect(rt.rooms.isEmpty && rt.frequencyRows.isEmpty)
        #expect(rt.serverFrequencyVersion == 1 && rt.frequencyReason == nil)
        await station.deliverRoundtableFrequencyCapability(false)
        #expect(await settle { !rt.frequencyAvailable })
        #expect(rt.rooms.isEmpty && rt.frequencyReason?.contains("server") == true)
        await model.disconnect()
    }

    @Test("a station's, a member's and a talker's digital voice mode are read as sent")
    func voiceIsRead() async throws {
        let id = "usb-14200000"
        func tagged(_ record: LinkMessage.RecordBatch.Record, _ voice: LinkJSON) -> LinkMessage.RecordBatch.Record {
            var record = record
            record.fields["voice"] = voice
            return record
        }
        var turn = FakeStation.roundtableTurn(id: 5, start: 900, end: nil)
        turn.fields["talkers"] = .array([.object(["ref": .string("a/1"), "callsign": .string("W1TLK"), "nth": .number(1),
                                                  "voice": .string("NORAV2")])])
        var summary = FakeStation.roundtableSummary(id: id, members: 1)
        guard case .object(var station) = FakeStation.roundtableStation(ref: "a/1", callsign: "W1TLK", sourceRoom: id,
                                                                       hz: 14_200_000, family: "fdvu") else { return }
        station["voice"] = .string("PACEV1")
        summary["stations"] = .array([.object(station)])
        let (_, fake, rt, _) = try await connected()
        try await fake.deliverRoundtable(.init(rooms: [summary], roomRecords: [id: [
            tagged(FakeStation.roundtableMember(ref: "a/1", callsign: "W1TLK", seq: 0), .string("MONDRIAN1")),
            tagged(FakeStation.roundtableMember(ref: "b/2", callsign: "K1OLD", seq: 1), .null), turn,
        ]], sliceRooms: [0: id]))
        #expect(await settle { rt.room?.now.first?.talkers.first?.voice == "NORAV2" })
        #expect(rt.room?.members.map(\.voice) == ["MONDRIAN1", nil])
        #expect(rt.rooms.first?.stations.map(\.voice) == ["PACEV1"])
    }

    @Test("mode families and path preferences preserve protocol meaning")
    func frequencyFamiliesAndPathDefaults() async throws {
        #expect(RoundtableModel.family(ofMode: "SAM") == "am")
        #expect(RoundtableModel.family(ofMode: "CWL") == "cw")
        #expect(RoundtableModel.family(ofMode: "CWU") == "cw")
        #expect(RoundtableModel.family(ofMode: "unrecognised") == nil)
        // A slice's mode reaches this as the catalog's label; the wire says FDVU.
        for label in ["RADE-U", "RADE2-U", "FDVU", "NORA2", "PACE", "MONDRIAN"] { #expect(RoundtableModel.family(ofMode: label) == "fdvu") }
        for label in ["RADE-L", "RADE2-L", "FDVL"] { #expect(RoundtableModel.family(ofMode: label) == "fdvl") }
        let (model, _, rt, _) = try await connected()
        #expect(rt.distanceUnits == "mi" && rt.showBearing)
        model.settings.apply(.settingsValue(.init(key: "Roundtable/DistanceUnits", origin: "other", properties: [.init(name: "Roundtable/DistanceUnits", value: .utf8("km"))])))
        model.settings.apply(.settingsValue(.init(key: "Roundtable/ShowBearing", origin: "other", properties: [.init(name: "Roundtable/ShowBearing", value: .utf8("False"))])))
        #expect(await settle { rt.distanceUnits == "km" && !rt.showBearing })
        #expect(RoundtableText.distance(128, units: "mi") == "80")
        #expect(RoundtableText.distance(128, units: "km") == "128")
        #expect(RoundtableText.distance(nil, units: "mi").isEmpty)
        await model.disconnect()
    }

    // MARK: Helpers

    /// The 20 m room alone, with `records`, slice 0 in it.
    private static func scene(_ records: [LinkMessage.RecordBatch.Record]) -> FakeStation.RoundtableScene {
        FakeStation.RoundtableScene(rooms: [FakeStation.roundtableSummary(id: usb, members: 1)],
                                    roomRecords: [usb: records], sliceRooms: [0: usb])
    }

    private func connected(additions: FakeStation.Additions = [.roundtable], replies: HeldCommandReplies? = nil) async throws
        -> (AppModel, FakeStation, RoundtableModel, TestLinkClock) {
        let defaults = try #require(UserDefaults(suiteName: "RoundtableModelTests-\(UUID().uuidString)"))
        let model = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                             displaySettings: BandDisplaySettingsStore(defaults: defaults),
                             platform: platform.platform)
        let station = try FakeStation(additions: additions)
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: { endpoint, trust in
            let inner = station.transportFactory(endpoint, trust)
            return replies.map { ReplyHoldingTransport(inner: inner, replies: $0) } ?? inner
        })
        #expect(await station.waitUntilLive())
        #expect(await settle { model.connection == .connected })
        let clock = TestLinkClock()
        let rt = RoundtableModel(mirror: model.mirror, commands: model.commands, records: model.records,
                                 clock: clock, settings: model.settings, catalogFeed: model.main.catalogFeed)
        #expect(await settle { rt.connected })
        // The model reads the session through the app's objects; the app lives as long as the test.
        held.model = model
        return (model, station, rt, clock)
    }

    /// The arguments of the next `verb` the app sent (that `matching` takes), or nil if none came.
    private func sent(_ station: FakeStation, _ verb: String,
                      matching: @escaping @Sendable ([LinkMessage.PropertyEntry]) -> Bool = { _ in true }) async
        -> [LinkMessage.PropertyEntry]? {
        await station.waitForMessage(within: .seconds(30)) { message in
            guard let invoke = AccessoryPagesTests.invoke(message) else {
                return false
            }
            return invoke.verb == verb && matching(invoke.args)
        }.flatMap(AccessoryPagesTests.invoke)?.args
    }

    private func settle(seconds: Double = 30, _ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(50))
        }
        return condition()
    }
}
