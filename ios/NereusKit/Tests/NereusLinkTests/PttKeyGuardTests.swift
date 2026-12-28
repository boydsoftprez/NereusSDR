// NereusSDR for iOS: a key with conditions, and a release that can never key
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import LinkSessionTestSupport
@testable import NereusLink
import Testing

/// R-IOS-66: what ``PttController`` does with a ``PttKeyGuard``, against a
/// link that takes each command under its permit, as the real one does.
@Suite("A key with conditions", .timeLimit(.minutes(1)))
struct PttKeyGuardTests {
    actor Link: TransmitCommandSending {
        private(set) var verbs: [TransmitVerb] = []
        /// Run after the PTT let the command go and before the link takes it.
        private var before: (@Sendable () async -> Void)?

        func beforeHandoff(_ work: @escaping @Sendable () async -> Void) { before = work }

        func send(_ verb: TransmitVerb, copies: Int) async -> TransmitPending { TransmitPending { .noAnswer } }

        func send(_ verb: TransmitVerb, copies: Int, authority: CommandSendPermit) async -> TransmitPending {
            await before?()
            guard authority.handoff({ true }) else {
                return TransmitPending { .noAnswer }
            }
            verbs.append(verb)
            return TransmitPending { .accepted(epoch: 1) }
        }

        func sendKeepalive(sequence: Int64, epoch: Int64) async {}
    }

    struct Rig {
        let link = Link()
        let microphone = PttControllerTests.Gate()
        let ptt: PttController

        init() async {
            let microphone = microphone
            ptt = PttController(commands: link, clock: ManualLinkClock(), startMicrophone: { await microphone.pass() })
            await ptt.linkChanged(up: true)
            await ptt.update(TransmitStateReport())
        }

        /// The next key goes as any other does.
        func expectNextKeyGoes() async {
            #expect(await ptt.state == .idle)
            #expect(await link.verbs.isEmpty)
            #expect(await ptt.key(guardedBy: PttKeyGuard { true }))
            await ptt.settle()
            #expect(await ptt.state.isKeyed)
            #expect(await link.verbs == [.key(trigger: "screen")])
        }
    }

    @Test func aGuardThatSaysNoAfterTheMicrophoneSendsNothing() async {
        let rig = await Rig()
        let microphone = rig.microphone
        let keyGuard = PttKeyGuard {
            // Asked last: the microphone has started by now.
            #expect(await microphone.passes == 1)
            return false
        }
        #expect(await !rig.ptt.key(guardedBy: keyGuard))
        await rig.ptt.settle()
        #expect(!keyGuard.wasSent)
        await rig.expectNextKeyGoes()
    }

    @Test func withdrawnWhileTheMicrophoneStartsThePttIsIdleAtOnce() async {
        let rig = await Rig()
        await rig.microphone.close()
        let keyGuard = PttKeyGuard { true }
        async let sent = rig.ptt.key(guardedBy: keyGuard)
        while await rig.microphone.passes == 0 {
            await Task.yield()
        }
        #expect(await rig.ptt.state == .keying)
        await rig.ptt.withdraw(keyGuard)
        #expect(await rig.ptt.state == .idle)
        #expect(await !rig.ptt.snapshot.microphoneWanted)
        await rig.microphone.openUp()
        #expect(await !sent)
        await rig.ptt.settle()
        await rig.expectNextKeyGoes()
    }

    @Test func canceledOnTheWayToTheLinkNothingIsSentAndThePttIsIdle() async {
        let rig = await Rig()
        let keyGuard = PttKeyGuard { true }
        await rig.link.beforeHandoff { keyGuard.cancel() }
        #expect(await !rig.ptt.key(guardedBy: keyGuard))
        await rig.ptt.settle()
        await rig.link.beforeHandoff {}
        await rig.expectNextKeyGoes()
    }

    @Test func aKeyThatHasGoneIsNotWithdrawn() async {
        let rig = await Rig()
        let keyGuard = PttKeyGuard { true }
        #expect(await rig.ptt.key(guardedBy: keyGuard))
        #expect(!keyGuard.cancel())
        await rig.ptt.withdraw(keyGuard)
        await rig.ptt.settle()
        #expect(await rig.ptt.state.isKeyed)
    }

    @Test func aGuardedKeyNeverReleasesOne() async {
        let rig = await Rig()
        #expect(await rig.ptt.key(guardedBy: PttKeyGuard { true }))
        await rig.ptt.settle()
        #expect(await !rig.ptt.key(guardedBy: PttKeyGuard { true }))
        #expect(await rig.link.verbs == [.key(trigger: "screen")])
    }

    @Test(arguments: [false, true])
    func aReleaseWithNothingKeyedNeverKeys(onAir: Bool) async {
        let rig = await Rig()
        await rig.ptt.setVoxArmed(true)
        await rig.ptt.unkey(onAir: onAir, owner: nil, authority: CommandSendPermit())
        await rig.ptt.settle()
        #expect(await rig.link.verbs == (onAir ? [.unkey(epoch: PttController.unansweredEpoch)] : []))
        #expect(await rig.ptt.state == .idle)
        #expect(await rig.ptt.snapshot.voxArmed)
        #expect(await rig.ptt.snapshot.microphoneWanted)
    }
}
