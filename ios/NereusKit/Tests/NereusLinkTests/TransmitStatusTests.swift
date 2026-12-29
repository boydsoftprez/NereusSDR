// NereusSDR for iOS: the Core's transmit status, its bytes and what the PTT does with it while the control connection stalls
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import LinkSessionTestSupport
import Testing
@testable import NereusLink

/// The status the Core sends on the media connection's "tx" channel. The
/// bytes are those of the Core's own test (tests/tst_tx_status_message.cpp).
@Suite struct TransmitStatusTests {
    typealias Rig = PttControllerTests.Rig

    static func bytes(_ hex: String) -> Data {
        var out = Data()
        var rest = Substring(hex)
        while rest.count >= 2 {
            out.append(UInt8(rest.prefix(2), radix: 16) ?? 0)
            rest = rest.dropFirst(2)
        }
        return out
    }

    // MARK: The bytes

    @Test func theDeviceOnTheAirReadsTheCoresBytes() throws {
        let message = Self.bytes("0301" + "0102030405060708" + "6d" + "0a0b0c0d" + "00000007" + "000001a4")
        let status = try #require(TransmitStatus(decoding: message))
        #expect(status.serial == 0x0102_0304_0506_0708)
        #expect(status.keyed && status.held && status.heldHere)
        #expect(status.commandAccepted && status.commandAnswered)
        #expect(!status.endOfOverTail && !status.rfHeld)
        #expect(status.holderEpoch == 0x0a0b_0c0d)
        #expect(status.keyEpoch == 7)
        #expect(status.commandId == 420)
        // A slice of a longer buffer reads the same.
        #expect(TransmitStatus(decoding: (Data([9, 9]) + message).dropFirst(2)) == status)
    }

    @Test func anotherDeviceReadsTheCoresBytes() throws {
        let status = try #require(TransmitStatus(decoding: Self.bytes(
            "0301" + "0000000000000001" + "05" + "00000003" + "00000000" + "00000000")))
        #expect(status.serial == 1)
        #expect(status.keyed && status.held && !status.heldHere)
        #expect(!status.commandAccepted && !status.commandAnswered)
        #expect(status.holderEpoch == 3)
        #expect(status.keyEpoch == 0)
        #expect(status.commandId == 0)
    }

    @Test func eachFlagHasItsBit() throws {
        let flags: [(KeyPath<TransmitStatus, Bool>, UInt8)] = [
            (\.keyed, 0x01), (\.endOfOverTail, 0x02), (\.held, 0x04), (\.heldHere, 0x08), (\.rfHeld, 0x10),
            (\.commandAccepted, 0x20), (\.commandAnswered, 0x40),
        ]
        for (flag, bit) in flags {
            var message = Data(count: 23)
            message[0] = 3
            message[1] = 1
            message[10] = bit
            let status = try #require(TransmitStatus(decoding: message))
            #expect(flags.filter { status[keyPath: $0.0] }.map(\.1) == [bit])
            #expect(status[keyPath: flag])
        }
    }

    @Test func anotherKindVersionOrLengthIsTurnedAway() {
        var good = Data(count: 23)
        good[0] = 3
        good[1] = 1
        #expect(TransmitStatus(decoding: good) != nil)
        var kind = good
        kind[0] = 1
        #expect(TransmitStatus(decoding: kind) == nil)
        var version = good
        version[1] = 2
        #expect(TransmitStatus(decoding: version) == nil)
        #expect(TransmitStatus(decoding: good.dropLast()) == nil)
        #expect(TransmitStatus(decoding: good + Data([0])) == nil)
        #expect(TransmitStatus(decoding: Data()) == nil)
    }

    @Test func aCommandIsLaterAcrossTheWrapAndZeroIsNone() {
        #expect(TransmitStatus.isCommand(420, atOrAfter: 420))
        #expect(TransmitStatus.isCommand(421, atOrAfter: 420))
        #expect(!TransmitStatus.isCommand(419, atOrAfter: 420))
        #expect(!TransmitStatus.isCommand(0, atOrAfter: 420))
        #expect(TransmitStatus.isCommand(1, atOrAfter: .max))
        #expect(!TransmitStatus.isCommand(.max, atOrAfter: 1))
    }

    // MARK: The PTT and the status

    /// What the Core says after reading `command`: the key on at `keyEpoch`,
    /// or with 0 nothing of this phone's on.
    static func report(_ serial: UInt64, connection: UInt64 = 1, command: UInt32, keyEpoch: UInt32 = 0,
                       answered: Bool = true, accepted: Bool = true, heldByOther: Bool = false) -> TransmitStatusReport {
        var status = TransmitStatus()
        status.serial = serial
        status.keyed = keyEpoch != 0
        status.held = keyEpoch != 0 || heldByOther
        status.heldHere = keyEpoch != 0
        status.commandAnswered = answered
        status.commandAccepted = answered && accepted
        status.holderEpoch = status.held ? 1 : 0
        status.keyEpoch = keyEpoch
        status.commandId = command
        return TransmitStatusReport(connection: connection, status: status)
    }

    /// A PTT keyed by command 420 whose stop, command 421, had no answer.
    static func unansweredStop() async -> Rig {
        let rig = Rig()
        await rig.connected()
        await rig.ptt.tap()
        await rig.ptt.settle()
        await rig.core.script([.noAnswer])
        await rig.ptt.tap()
        await rig.ptt.settle()
        #expect(await rig.ptt.state == .checkingOff(reason: PttController.checkingOffText))
        return rig
    }

    /// Whether the Core has had `count` keying commands before long.
    static func sent(_ count: Int, by rig: Rig) async -> Bool {
        for _ in 0..<20_000 {
            if await rig.core.sent.count >= count {
                return true
            }
            await Task.yield()
        }
        return false
    }

    /// Sends what the Core repeats, serials rising, until `done` holds.
    static func repeatStatus(_ rig: Rig, from serial: UInt64, connection: UInt64 = 1, command: UInt32,
                             keyEpoch: UInt32 = 0, until done: () async -> Bool) async -> Bool {
        for turn in 0..<20_000 {
            await rig.ptt.update(report(serial + UInt64(turn), connection: connection, command: command,
                                        keyEpoch: keyEpoch))
            if await done() {
                return true
            }
            await Task.yield()
        }
        return false
    }

    @Test func aStatusAfterTheStopUnlocksPtt() async {
        let rig = await Self.unansweredStop()
        await rig.ptt.update(Self.report(1, command: 421))
        #expect(await rig.ptt.state == .idle)
        await rig.clock.advance(by: 5_000)
        #expect(await rig.core.sent.count == 2, "a resolved stop is not sent again")
    }

    @Test func aStatusOfALaterCommandUnlocksPttToo() async {
        let rig = await Self.unansweredStop()
        await rig.ptt.update(Self.report(1, command: 425))
        #expect(await rig.ptt.state == .idle)
    }

    @Test func aStatusThatDoesNotSayTheStopWorkedLeavesPttChecking() async {
        let rig = await Self.unansweredStop()
        let checking = PttController.State.checkingOff(reason: PttController.checkingOffText)
        await rig.ptt.update(Self.report(1, command: 420))
        #expect(await rig.ptt.state == checking, "from before the stop")
        await rig.ptt.update(Self.report(2, command: 0))
        #expect(await rig.ptt.state == checking, "no command read in that session")
        await rig.ptt.update(Self.report(3, command: 421, answered: false))
        #expect(await rig.ptt.state == checking, "read, not answered")
        await rig.ptt.update(Self.report(4, command: 421, accepted: false))
        #expect(await rig.ptt.state == checking, "refused")
        // Mirror reports, however they read, do not unlock it.
        await rig.ptt.update(TransmitStateReport())
        #expect(await rig.ptt.state == checking)
        // Tap sends the stop, and nothing keys.
        await rig.core.script([.noAnswer])
        await rig.ptt.tap()
        await rig.ptt.settle()
        #expect(await rig.core.verbs.last == .unkey(epoch: 1))
        #expect(await rig.keysSent == 1)
    }

    @Test func aStatusThatAnotherDeviceHoldsTransmitUnlocksPtt() async {
        let rig = await Self.unansweredStop()
        await rig.ptt.update(Self.report(1, command: 421, accepted: false, heldByOther: true))
        #expect(await rig.ptt.state == .idle)
    }

    @Test func anOlderStatusOrAReplacedConnectionsDoesNotUnlockPtt() async {
        let rig = await Self.unansweredStop()
        await rig.ptt.update(Self.report(10, command: 420, keyEpoch: 1))
        #expect(await rig.ptt.state == .stillOnAir)
        await rig.ptt.update(Self.report(9, command: 421))
        #expect(await rig.ptt.state == .stillOnAir)
        await rig.ptt.update(Self.report(10, command: 421))
        #expect(await rig.ptt.state == .stillOnAir)
        // A replacement starts its serials again; the old one is then late.
        await rig.ptt.update(Self.report(1, connection: 2, command: 420, keyEpoch: 1))
        await rig.ptt.update(Self.report(99, connection: 1, command: 421))
        #expect(await rig.ptt.state == .stillOnAir)
        await rig.ptt.update(Self.report(2, connection: 2, command: 421))
        #expect(await rig.ptt.state == .idle)
    }

    @Test func aStatusSaysTheRadioIsStillOnTheAirAndATapSendsTheStop() async {
        let rig = await Self.unansweredStop()
        await rig.ptt.update(Self.report(1, command: 420, keyEpoch: 1))
        #expect(await rig.ptt.state == .stillOnAir)
        #expect(await rig.ptt.snapshot.transmitting)
        #expect(await rig.ptt.snapshot.pttKeyed)
        #expect(await !rig.ptt.snapshot.keepaliveRunning, "nothing keeps that key alive")
        #expect(await !rig.ptt.snapshot.microphoneWanted)
        await rig.ptt.tap()
        await rig.ptt.settle()
        #expect(await rig.core.verbs == [.key(trigger: "screen"), .unkey(epoch: 1), .unkey(epoch: 1)])
        #expect(await !rig.core.keyed)
        #expect(await rig.ptt.state == .idle)
    }

    /// Ids are compared in one control session only: in a new one only the
    /// stop that was sent again there can be resolved by a status.
    @Test func afterAReconnectOnlyTheStopSentAgainIsResolvedByAStatus() async {
        let rig = await Self.unansweredStop()
        await rig.ptt.update(Self.report(5, command: 420))
        await rig.ptt.linkChanged(up: false)
        #expect(await rig.ptt.state.stopUnconfirmed)
        await rig.ptt.update(Self.report(6, command: 421))
        await rig.core.script([.noAnswer])
        await rig.ptt.linkChanged(up: true)
        await rig.ptt.settle()
        #expect(await rig.core.sent.count == 3)
        await rig.ptt.update(Self.report(7, command: 422))
        #expect(await rig.ptt.state.stopUnconfirmed, "the old session's connection")
        await rig.ptt.update(Self.report(1, connection: 2, command: 0))
        await rig.ptt.update(Self.report(2, connection: 2, command: 421))
        #expect(await rig.ptt.state.stopUnconfirmed, "not the stop sent in this session")
        await rig.ptt.update(Self.report(3, connection: 2, command: 422))
        #expect(await rig.ptt.state == .idle)
        #expect(await rig.keysSent == 1)
    }

    @Test func aStatusConfirmsAKeyWaitingForItsAnswer() async {
        let rig = Rig()
        await rig.connected()
        await rig.core.stall(on: rig.clock)
        await rig.ptt.tap()
        await rig.waitSent(1)
        #expect(await Self.repeatStatus(rig, from: 1, command: 420, keyEpoch: 9) { await rig.ptt.state.isKeyed })
        let keyed = await rig.ptt.state
        await rig.clock.advance(by: 100)
        #expect(await rig.core.keepaliveEpochs.last == 9)
        // The answer that never came, and then nothing at all for a while.
        await rig.pass(seconds: 7)
        #expect(await rig.ptt.state == keyed)
        #expect(await rig.core.verbs == [.key(trigger: "screen")])
        #expect(await rig.core.keepaliveEpochs.last == 9)
    }

    @Test func theLateAnswerToAConfirmedKeyChangesNothing() async {
        let rig = Rig()
        await rig.connected()
        await rig.core.stall(on: rig.clock)
        await rig.ptt.tap()
        await rig.waitSent(1)
        #expect(await Self.repeatStatus(rig, from: 1, command: 420, keyEpoch: 9) { await rig.ptt.state.isKeyed })
        let keyed = await rig.ptt.state
        await rig.core.endStall()
        await rig.ptt.settle()
        #expect(await rig.ptt.state == keyed)
        #expect(await rig.core.verbs == [.key(trigger: "screen")])
        await rig.clock.advance(by: 100)
        #expect(await rig.core.keepaliveEpochs.last == 9)
    }

    /// Until the stalled connection has answered the key, its state reports
    /// may be about the key before: they do not end this one.
    @Test func aStateReportFromBeforeTheKeyDoesNotEndAConfirmedKey() async {
        let rig = Rig()
        await rig.connected()
        await rig.core.stall(on: rig.clock)
        await rig.ptt.tap()
        await rig.waitSent(1)
        #expect(await Self.repeatStatus(rig, from: 1, command: 420, keyEpoch: 9) { await rig.ptt.state.isKeyed })
        var earlier = TransmitStateReport()
        earlier.keyed = true
        earlier.held = true
        earlier.heldHere = true
        await rig.ptt.update(earlier)
        earlier.keyed = false
        await rig.ptt.update(earlier)
        #expect(await rig.ptt.state.isKeyed)
        // The Core's status says when it did end, and one stop goes for it.
        await rig.ptt.update(Self.report(30_000, command: 420))
        #expect(await rig.ptt.state.stopUnconfirmed)
        #expect(await Self.sent(2, by: rig))
        #expect(await rig.core.verbs == [.key(trigger: "screen"), .unkey(epoch: 9)])
        // The key's own late answer sends no second stop, and the Core's
        // answer to the first brings PTT back.
        await rig.core.endStall()
        await rig.ptt.settle()
        #expect(await rig.core.sent.count == 2)
        #expect(await rig.ptt.state == .idle)
    }

    // MARK: The Core ends a key

    /// A key on by its ordinary answer (command 420, epoch 1), and then the
    /// control connection held up.
    static func keyedThenHeldUp(_ kind: PttController.KeyKind = .ptt) async -> Rig {
        let rig = Rig()
        await rig.connected()
        if kind == .twoTone {
            await rig.ptt.setTwoTone(true)
        } else {
            await rig.ptt.tap()
        }
        await rig.ptt.settle()
        #expect(await rig.ptt.state.isKeyed)
        await rig.core.stall(on: rig.clock)
        return rig
    }

    /// The Core stops an ordinary key while the control connection is held
    /// up: the phone shows it off, sends one stop and no key, and shows the
    /// Core's own reason, once, when it comes.
    @Test func theCoreEndingAnOrdinaryKeyShowsAtOnceAndItsReasonLater() async {
        let rig = await Self.keyedThenHeldUp()
        await rig.ptt.update(Self.report(1, command: 420, keyEpoch: 1))
        #expect(await rig.ptt.state.isKeyed)
        await rig.ptt.update(Self.report(2, command: 420))
        #expect(await rig.ptt.state == .checkingOff(reason: PttController.checkingOffText))
        #expect(await !rig.ptt.snapshot.transmitting)
        #expect(await !rig.ptt.snapshot.keepaliveRunning)
        #expect(await !rig.ptt.snapshot.microphoneWanted)
        #expect(await rig.ptt.snapshot.stop?.text == PttController.coreStoppedText)
        #expect(await Self.sent(2, by: rig))
        // Later ones like it change nothing, and the status resolves the stop.
        await rig.ptt.update(Self.report(3, command: 420))
        #expect(await rig.core.verbs == [.key(trigger: "screen"), .unkey(epoch: 1)])
        #expect(await Self.repeatStatus(rig, from: 4, command: 421) { await rig.ptt.state == .idle })
        #expect(await rig.ptt.snapshot.stop?.text == PttController.coreStoppedText)
        await rig.core.endStall()
        await rig.ptt.settle()
        await rig.ptt.update(PttControllerTests.stop(serial: 1, epoch: 1))
        #expect(await rig.ptt.snapshot.stop == TransmitStopNotice(
            reason: "timeOut", text: PttControllerTests.stopText, serial: 1))
        // Dismissed, the same stop does not come back.
        await rig.ptt.dismissNotice()
        await rig.ptt.update(PttControllerTests.stop(serial: 1, epoch: 1))
        #expect(await rig.ptt.snapshot.stop == nil)
        #expect(await rig.ptt.state == .idle)
        #expect(await rig.core.sent.count == 2)
        #expect(await rig.keysSent == 1)
    }

    /// The reason that comes first ends the key as ever: the status after it
    /// adds no words and sends nothing.
    @Test func aStatusAfterTheCoresReasonAddsNothing() async {
        let rig = await Self.keyedThenHeldUp()
        await rig.ptt.update(PttControllerTests.stop(serial: 1, epoch: 1))
        await rig.ptt.update(Self.report(1, command: 420))
        #expect(await rig.ptt.state == .idle)
        #expect(await rig.ptt.snapshot.stop?.text == PttControllerTests.stopText)
        #expect(await rig.core.sent.count == 1)
    }

    /// The reason of an ended key that comes once the next key is on is the
    /// old key's: it neither ends the new key nor shows.
    @Test func aLateReasonDoesNotTouchTheNextKey() async {
        let rig = await Self.keyedThenHeldUp()
        await rig.core.endStall()
        await rig.ptt.update(Self.report(1, command: 420))
        await rig.ptt.settle()
        await rig.ptt.tap()
        await rig.ptt.settle()
        #expect(await rig.ptt.state.isKeyed)
        await rig.ptt.update(PttControllerTests.stop(serial: 1, epoch: 1))
        #expect(await rig.ptt.state.isKeyed)
        #expect(await rig.ptt.snapshot.stop == nil)
    }

    /// The link goes before the reason has come: the next session's first
    /// state report brings it.
    @Test func theReasonComesWithTheNextSessionWhenTheLinkGoes() async {
        let rig = await Self.keyedThenHeldUp()
        await rig.ptt.update(Self.report(1, command: 420))
        #expect(await Self.sent(2, by: rig))
        await rig.core.endStall()
        await rig.ptt.linkChanged(up: false)
        await rig.ptt.linkChanged(up: true)
        await rig.ptt.update(PttControllerTests.stop(serial: 1, epoch: 1))
        await rig.ptt.settle()
        #expect(await rig.ptt.state == .idle)
        #expect(await rig.ptt.snapshot.stop?.text == PttControllerTests.stopText)
        #expect(await rig.keysSent == 1)
    }

    @Test func aStatusFromBeforeTheKeyOrAnotherConnectionDoesNotEndIt() async {
        let rig = await Self.keyedThenHeldUp()
        await rig.ptt.update(Self.report(10, connection: 2, command: 420, keyEpoch: 1))
        await rig.ptt.update(Self.report(9, connection: 2, command: 420))
        await rig.ptt.update(Self.report(10, connection: 2, command: 420))
        await rig.ptt.update(Self.report(99, connection: 1, command: 420))
        await rig.ptt.update(Self.report(11, connection: 2, command: 419))
        await rig.ptt.update(Self.report(12, connection: 2, command: 0))
        await rig.ptt.update(Self.report(13, connection: 2, command: 420, answered: false))
        // Another device's end-of-over tail, before the Core read this key.
        var tail = Self.report(14, connection: 2, command: 419, heldByOther: true)
        tail.status.keyed = true
        tail.status.endOfOverTail = true
        await rig.ptt.update(tail)
        #expect(await rig.ptt.state.isKeyed)
        // And none at all for a while.
        await rig.pass(seconds: 7)
        #expect(await rig.ptt.state.isKeyed)
        #expect(await rig.ptt.snapshot.stop == nil)
        #expect(await rig.core.sent.count == 1)
        // A later command of this session says it as well.
        await rig.ptt.update(Self.report(15, connection: 2, command: 425))
        #expect(await !rig.ptt.state.isKeyed)
    }

    /// The Core answers two-tone before it keys, so a status can say answered
    /// and accepted with no key epoch while a good one is starting. It ends
    /// only once a status has shown it on the air.
    @Test func anEarlyStatusDoesNotDropATwoToneThatIsStarting() async {
        let rig = await Self.keyedThenHeldUp(.twoTone)
        await rig.ptt.update(Self.report(1, command: 420))
        await rig.ptt.update(Self.report(2, command: 420))
        #expect(await rig.ptt.state.isKeyed)
        await rig.ptt.update(Self.report(3, command: 420, keyEpoch: 1))
        #expect(await rig.ptt.state.isKeyed)
        #expect(await rig.core.sent.count == 1)
        await rig.ptt.update(Self.report(4, command: 420))
        #expect(await !rig.ptt.state.isKeyed)
        #expect(await Self.sent(2, by: rig))
        #expect(await rig.core.verbs == [.twoTone(on: true), .twoTone(on: false)])
    }

    /// A voice key's or TUNE's epoch is there before the Core answers it, so
    /// the first status after a gap can say that it has ended.
    @Test func theFirstStatusHeardCanEndAnOrdinaryKey() async {
        let rig = await Self.keyedThenHeldUp()
        await rig.ptt.update(Self.report(50, command: 420))
        #expect(await !rig.ptt.state.isKeyed)
        #expect(await Self.sent(2, by: rig))
        #expect(await rig.keysSent == 1)
    }

    @Test func onlyThatKeysStatusConfirmsIt() async {
        let rig = Rig()
        await rig.connected()
        await rig.core.stall(on: rig.clock)
        await rig.ptt.tap()
        await rig.waitSent(1)
        for _ in 0..<500 { await Task.yield() }
        await rig.ptt.update(Self.report(1, command: 419, keyEpoch: 9))
        await rig.ptt.update(Self.report(2, command: 420, keyEpoch: 9, answered: false))
        await rig.ptt.update(Self.report(3, command: 420, keyEpoch: 9, accepted: false))
        await rig.ptt.update(Self.report(4, command: 420))
        await rig.ptt.update(Self.report(5, command: 420, heldByOther: true))
        #expect(await rig.ptt.state == .keying)
        // No status for a while is no news either way.
        await rig.clock.advance(by: 1_500)
        #expect(await rig.ptt.state == .keying)
        await rig.core.endStall()
        await rig.ptt.settle()
        #expect(await rig.ptt.state.isKeyed)
    }

    /// The operator let go before the status came: the key is never wanted
    /// again, and its own late answer neither keys nor locks PTT.
    @Test func aStatusNeverMakesAReleasedKeyWantedAgain() async {
        let rig = Rig()
        await rig.connected()
        await rig.core.stall(on: rig.clock)
        await rig.ptt.tap()
        await rig.waitSent(1)
        await rig.ptt.tap()
        await rig.waitSent(2)
        await rig.ptt.update(Self.report(1, command: 420, keyEpoch: 1))
        #expect(await rig.ptt.state == .stillOnAir)
        #expect(await !rig.ptt.snapshot.keepaliveRunning)
        await rig.ptt.tap()
        await rig.waitSent(3)
        #expect(await rig.keysSent == 1)
        #expect(await Self.repeatStatus(rig, from: 2, command: 421) { await rig.ptt.state == .idle })
        await rig.core.endStall()
        await rig.ptt.settle()
        #expect(await rig.ptt.state == .idle)
        #expect(await rig.core.verbs == [.key(trigger: "screen"), .unkey(epoch: PttController.unansweredEpoch),
                                         .unkey(epoch: PttController.unansweredEpoch)])
        // The next press is the operator's, and keys.
        await rig.ptt.tap()
        await rig.ptt.settle()
        #expect(await rig.ptt.state.isKeyed)
    }

    /// No status for 1.5 s neither unlocks PTT nor changes what it says.
    @Test func noStatusForAWhileIsNoNews() async {
        let rig = await Self.unansweredStop()
        await rig.core.stall(on: rig.clock)
        await rig.ptt.update(Self.report(1, command: 420, keyEpoch: 1))
        await rig.pass(seconds: 2)
        #expect(await rig.ptt.state == .stillOnAir)
        #expect(await rig.keysSent == 1)
    }

    /// The Core's status never names a tuner tune's commands: only the
    /// Core's own answer to its off resolves it.
    @Test func aStatusDoesNotResolveATunerTunesStop() async {
        let rig = Rig()
        await rig.connected()
        await rig.ptt.toggleTunerTune()
        await rig.ptt.settle()
        await rig.core.script([.noAnswer])
        await rig.ptt.toggleTunerTune()
        await rig.ptt.settle()
        await rig.ptt.update(Self.report(1, command: 430))
        #expect(await rig.ptt.state.stopUnconfirmed)
        await rig.clock.advance(by: 1_000)
        await rig.ptt.settle()
        #expect(await rig.ptt.state == .idle)
        #expect(await !rig.core.keyed)
    }
}
