// NereusSDR for iOS: the PTT's state machine: keying, releasing, the keepalive and what the Core says of transmit
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-28: CW v2 lease, heartbeat and retirement integration.
//   J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-11-16: Recording plan Task 15: the keepalive runs while the Core's
//   voice keyer sends this device's message. J.J. Boyd (KG4VCF), AI-assisted
//   via Claude Code.
// 2026-12-28: The keepalive goes on when a beat falls while its CW authority
//   is being replaced. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//   Code.
// 2026-12-28: A stop with no answer is sent again until the Core answers it,
//   and the Core's transmit status on the media connection is followed.
//   J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-12-28: A state report never hides a key the Core's status shows on,
//   and a key still on after a lost link gets its stop. J.J. Boyd (KG4VCF),
//   AI-assisted via Anthropic Claude Code.

import Foundation
import os

/// The phone's PTT (R-IOS-13; link document sections 18.6 to 18.8; spec
/// section 5.1 items 12 and 13). A toggle: one tap keys, a second unkeys.
///
/// One key: the Core keeps one key per device (`RemoteKeying`): PTT, TUNE
/// and two-tone are that one key, and the Core answers a key while this
/// device's TUNE is on with TUNE's epoch and ends TUNE on its next unkey.
/// So the phone keeps one key too, of one kind, with one epoch: while it
/// is on, a tap on PTT (or Stop) releases it, whichever kind it is, and
/// nothing else starts until it has ended.
///
/// Order: every keying verb goes through one queue, so a release always
/// reaches the Core after its key's copies, and a key the operator has
/// already released, or that belongs to a link that has gone, is never
/// sent. A key the Core accepts that is no longer wanted is released with
/// its epoch. Each key and release goes three times as one command.
///
/// Keying: a tap asks the microphone to start, so the Core's buffer is
/// filling when the key arrives, then sends `tx.key {trigger}`. A start
/// that fails, or that has not ended within ``microphoneStartDeadline``,
/// sends nothing and PTT shows why, so a release queued behind it never
/// waits on it. The snapshot's ``Snapshot/microphoneWanted`` says when the
/// microphone should run: while the PTT's key is on or on its way, and
/// while this device's VOX is armed. TUNE sends
/// `tx.tune {on}`, two-tone `tx.twoTone {on}` and the Tuner Genius's TUNE
/// `tx.tunerTune {on}` (`remoteTxVersion` 2). A release sends
/// `tx.unkey {epoch}` for PTT, with 4294967295 before the key's answer,
/// and TUNE, two-tone or the tuner's tune off for those.
///
/// The keepalive: while the key is on or on its way, or this device's VOX
/// is armed, and the link is up, it sends `tx.keepalive {sequence, epoch}`
/// once every 100 ms, the sequence never restarting within a session, the
/// epoch the key's, or 4294967295 before its answer. A release stops it at
/// once. It runs too while the Core's voice keyer sends this device's
/// message, or waits to repeat it (``setVoiceMessageSending(_:)``): the
/// message keys the radio as this device, so the Core's watchdog watches
/// this device's keepalives and would hold it at 400 ms and cut it at 3 s.
///
/// What the Core says: a `txState` stop whose `stopEpoch` is this device's
/// key's or newer ends the key here too, without an unkey, even when the
/// stop arrives before the key's answer; so does the radio going off the
/// air after it was on for this key. Transmit held by another device, or
/// by the radio's own PTT, is `.heldElsewhere`: a tap sends nothing, and a
/// key this device had on when transmit was taken simply ends here. While
/// transmit changes hands PTT waits.
///
/// A stop with no answer: until the Core has answered a release, or its
/// transmit status says the release was read and nothing of this device's
/// is on, nothing keys. The release goes again ``stopRepeatInterval`` after
/// the last one failed, one at a time, and at once in a new session, so PTT
/// comes back by itself. Meanwhile a tap sends the release, and no key.
///
/// The transmit status (``TransmitStatus``) comes beside
/// the control connection, which may be stalled. It can confirm a key still
/// wanted, end one the Core has ended, resolve a stop, or say this device's
/// key is still on. It never makes a key wanted, and none coming says nothing.
/// While it shows the key on, a state report cannot end that key here: the
/// report may be older. A key let go here that the Core never answered gets
/// a stop, and so does one a status still shows on after it was let go.
///
/// The link: when it goes while a key is on, PTT says the Core stops
/// transmitting on its own; when the session is back, PTT is idle and never
/// keys by itself: the next key is the operator's next tap.
public actor PttController {
    /// Where the PTT is.
    public enum State: Equatable, Sendable {
        /// Nothing of this device's is keyed: PTT reads Tap.
        case idle
        /// The key has been sent, or is on its way; its answer has not come.
        case keying
        /// On the air since `since`.
        case keyed(since: ContinuousClock.Instant)
        /// The Core is ending the transmission (`txState.txEnding`): "TX ending".
        case ending
        /// The release has been sent; its answer has not come.
        case unkeying
        /// The Core refused the key, or the release.
        case refused(TxRefusalInfo)
        /// The link went while a key was on; the Core stops on its own.
        case linkLost
        /// Another device, or the radio's own PTT (`device` "Radio"), holds
        /// transmit, and is on the air when `onAir`.
        case heldElsewhere(device: String, onAir: Bool)
        /// Transmit is changing hands: every key is refused until it settles.
        case waiting
        /// Checking that the radio is off: a stop has had no answer, or the
        /// Core could not confirm it. It goes again by itself; a tap sends
        /// it at once and never keys. `reason` is the Core's own words, if
        /// it gave any, then ``checkingOffText``.
        case checkingOff(reason: String)
        /// The radio is still on the air from this phone: a stop is
        /// unresolved and the Core's transmit status says this phone's key
        /// is on. A tap sends the stop.
        case stillOnAir

        /// A stop of this phone's is unresolved after it had time to work:
        /// a tap sends it again, and nothing keys.
        public var stopUnconfirmed: Bool {
            switch self {
            case .checkingOff, .stillOnAir:
                return true
            default:
                return false
            }
        }

        /// Keyed, whenever it began.
        public var isKeyed: Bool {
            if case .keyed = self {
                return true
            }
            return false
        }
    }

    /// What the key is: the PTT (and MOX), TUNE, the two-tone test, or the
    /// Tuner Genius's autotune (its carrier keys as this device once the
    /// amplifier is in standby).
    public enum KeyKind: Equatable, Sendable {
        case ptt
        case tune
        case twoTone
        case tunerTune
    }

    /// Everything the screens show of the PTT.
    public struct Snapshot: Equatable, Sendable {
        public var state: State = .idle
        public var logicalSessionOwner: UInt64?
        /// The kind of this device's key while it is on, on its way or ending.
        public var keyKind: KeyKind?
        /// The newest stop of this device's key by the Core, until the next tap.
        public var stop: TransmitStopNotice?
        /// The keepalive is being sent.
        public var keepaliveRunning = false
        /// The microphone should run: the PTT's key is on or on its way, or
        /// this device's VOX is armed, and the link is up. When it falls the
        /// microphone stops.
        public var microphoneWanted = false
        /// This device's VOX is armed (its write of `transmit.voxEnabled`
        /// on was accepted) and the link is up.
        public var voxArmed = false
        /// The Core's voice keyer sends this device's message (or waits to
        /// repeat it) and the link is up.
        public var voiceMessageSending = false

        public init() {}

        /// This device's key is on or on its way: the screen stays awake,
        /// the keyed view shows and Disconnect is not offered.
        public var transmitting: Bool {
            switch state {
            case .keying, .keyed, .unkeying, .ending, .stillOnAir:
                return true
            case .idle, .refused, .linkLost, .heldElsewhere, .waiting, .checkingOff:
                return false
            }
        }

        /// TUNE of this device's is on or on its way.
        public var tuning: Bool {
            keyKind == .tune && transmitting
        }

        /// Two-tone of this device's is on or on its way.
        public var twoTone: Bool {
            keyKind == .twoTone && transmitting
        }

        /// The Tuner Genius's autotune of this device's is on or on its way.
        public var tunerTuning: Bool {
            keyKind == .tunerTune && transmitting
        }

        /// The PTT's key (not TUNE or two-tone) is on or on its way.
        public var pttKeyed: Bool {
            keyKind == .ptt && transmitting
        }
    }

    /// How often the keepalive goes (section 18.7).
    public static let keepaliveInterval: Duration = .milliseconds(100)
    /// Each key and unkey goes this many times as one command (section 18.6).
    public static let copies = 3
    /// The epoch a keepalive and a release carry before a key's answer comes.
    public static let unansweredEpoch: Int64 = 4_294_967_295
    /// How long a command with no answer waits for the link's own news
    /// before the PTT decides the link is still up.
    public static let lostAnswerGrace: Duration = .milliseconds(500)
    /// How long this device's accepted tuner tune waits for its carrier
    /// before it ends here through its own off. The Core keys a device's
    /// cycle once its amplifier reports standby, waiting at most 1.5 s for
    /// that before it ends the cycle (src/models/RadioModel.cpp:30698-30720,
    /// continueTgxlAutotuneAfterStandby at :30759), and some of its ends
    /// send no notice (src/core/session/RemoteKeying.cpp:155-160); the
    /// rest of this wait is for the link.
    public static let tunerCarrierDeadline: Duration = .seconds(5)
    /// How long a key waits for the microphone to start before it is
    /// given up, unsent: an audio engine starts in well under a second.
    public static let microphoneStartDeadline: Duration = .seconds(2)
    /// PTT's words when the microphone did not start in time.
    public static let microphoneDidNotStartText = "This phone's microphone did not start. Try again."
    /// The refusal code a failed microphone start shows under, the Core's
    /// own for a key its microphone line could not carry (section 18.3).
    public static let microphoneRefusalCode = "micNotReady"
    /// The stop reason ``microphoneLost(_:)`` shows under: this phone's own,
    /// never one the Core sends.
    public static let microphoneLostReason = "phoneMicrophoneLost"
    /// The words PTT shows when the link goes while a key is on (spec
    /// section 5.1 item 13).
    public static let linkLostText = "The Core stops transmitting on its own when the link goes."
    /// PTT's words while a stop is unresolved.
    public static let checkingOffText = "Checking that the radio stopped. PTT comes back by itself."
    /// The words for a key the Core ended before its own reason has come,
    /// the Core's own for a stop without one (TransmitStateFacade.cpp, stationText).
    public static let coreStoppedText = "The Core stopped transmitting."
    /// The reason those words show under, the Core's own for such a stop.
    public static let coreStoppedReason = "station"
    /// How long after a stop failed it is sent again.
    public static let stopRepeatInterval: Duration = .seconds(1)
    /// How long a transmit status counts as current. The Core sends one
    /// every 100 ms while the radio is keyed.
    static let statusCurrentFor: Duration = .seconds(1)

    private static let logger = Logger(subsystem: "NereusSDR", category: "tx.ptt")

    /// Every change of the PTT's snapshot, newest kept.
    public nonisolated let snapshots: AsyncStream<Snapshot>
    private nonisolated let snapshotSink: AsyncStream<Snapshot>.Continuation

    private let commands: any TransmitCommandSending
    private let clock: any LinkClock
    private let now: @Sendable () -> ContinuousClock.Instant
    private let startMicrophone: @Sendable () async -> MicrophoneStart

    public private(set) var snapshot = Snapshot()
    private var linkUp = false
    /// Moves with each link change, so nothing queued in one session is
    /// sent in the next.
    private var session = 0
    private var logicalSessionOwner: UInt64?

    /// A stop the Core has not confirmed: until it is, nothing keys.
    private struct UnresolvedStop {
        let id: Int
        let verb: TransmitVerb
        let kind: KeyKind
        /// The operator's release, not the end of a key nobody wants.
        let isRelease: Bool
        /// The command it first went as in this session: ids of different
        /// sessions are never compared. A later command read is as good.
        var commandId: UInt32?
        /// How often it went, whether in this session, and how many of
        /// those still wait for their answer.
        var sends = 0
        var sentInSession = false
        var waiting = 0
        var failed = false
        /// The Core's words for refusing it.
        var refusal: String?
    }

    private var nextStop = 0
    private var unresolvedStops: [UnresolvedStop] = []
    private var stopTimer: (any LinkTimer)?
    /// The stop a status last resolved in this session: a key sent before
    /// it has ended, however late that key's own answer comes.
    private var stoppedThrough: UInt32?
    /// The key on was confirmed by a status, and the control connection has
    /// not answered it yet: a state report from there may still be about
    /// the key before it, so only a status says that this one ended. It
    /// ends with the key's answer, or with the wait for one.
    private var keyAheadOfAnswer = false
    /// The control connection accepted the newest key: a state report that
    /// ends it is about it, so nothing need be sent.
    private var keyAnswered = false
    /// A key let go here with no stop sent for it, because the link went or
    /// a state report ended it: a status that shows it on gets it one.
    private var lostKey: (kind: KeyKind, epoch: Int64)?
    /// The newest state report says the key on is over, but a status shows
    /// it on or its answer is still to come: it is looked at again then.
    private var reportHeld = false
    private var reportTimer: (any LinkTimer)?
    /// A status has shown the newest key on the air.
    private var statusSawKey = false
    /// The epoch of a key a status ended, until the Core's own reason for
    /// it comes on the control connection.
    private var reasonAwaited: Int64?
    /// The newest key's command, with that key's generation.
    private var keyCommand: (id: UInt32, generation: Int)?
    /// The newest status taken: its media connection and serial.
    private var statusConnection: UInt64 = 0
    private var statusSerial: UInt64 = 0
    /// Media connections up to this one belong to an earlier session.
    private var statusFloor: UInt64 = 0
    /// What the newest status said: the epoch of this phone's key, 0 when
    /// none was on, and the last command read. Cleared for a new key and,
    /// as only a later status speaks for it, for a release.
    private var statusKeyEpoch: UInt32 = 0
    private var statusCommand: UInt32 = 0
    private var statusAtMilliseconds: Int64 = 0
    /// When the newest status came, if it shows this phone's key on; it also
    /// counts time asleep, so one from before a suspension is old.
    private var ownKeyShownAtMilliseconds: Int64?
    /// The operator stopped this phone's voice message, and it has not ended.
    private var voiceMessageStopAsked = false
    /// `.ending` came from a status, so a status without the tail ends it.
    private var tailFromStatus = false
    /// The stop that status resolved, while its answer is still to come: a
    /// state report before that answer may be from before the tail.
    private var tailStop: Int?
    /// Moves with each key and release, so a late answer to an earlier one
    /// changes nothing, and a key released before it went is never sent.
    private var generation = 0
    /// The newest key's guard, when it has one, with that key's generation.
    private var guardedKey: (keyGuard: PttKeyGuard, generation: Int)?
    /// The key's epoch, once its answer came.
    private var keyEpoch: Int64?
    private var remoteCwEpoch: Int64?
    private var remoteCwAuthority: CommandSendPermit?
    private var remoteCwRevision = 0

    public var sessionGeneration: Int { session }

    /// nil retires CW; zero keeps only a pending eligible request alive.
    public func setRemoteCwActivity(epoch: Int64?, session expected: Int) async {
        await setRemoteCwActivity(epoch: epoch, session: expected, authority: CommandSendPermit())
    }

    public func setRemoteCwActivity(epoch: Int64?, session expected: Int,
                                    authority: CommandSendPermit) async {
        guard expected == session, linkUp, !authority.isRevoked,
              epoch == nil || (epoch! >= 0 && epoch! <= Int64(UInt32.max)) else { return }
        let changedEpoch = epoch != remoteCwEpoch
        remoteCwEpoch = epoch
        remoteCwAuthority = authority
        remoteCwRevision += 1
        // Retire captured old tuples even when the surviving microphone keeps
        // the same timer/grid. The new gate is tied to this CW admission.
        heartbeatGate.retire()
        heartbeatGate = TransmitHeartbeatGate(authorities: epoch == nil ? [] : [authority])
        changed()
        // Pending starts send immediately with CW epoch zero; acceptance
        // sends again with the exact server epoch on the same sequence/grid.
        if changedEpoch, epoch != nil {
            await sendHeartbeat(keepaliveToken)
        }
    }

    /// The radio was seen on the air for this key.
    private var sawKeyed = false
    /// A stop the Core reported while the key's answer was on its way.
    private var earlyStop: (epoch: Int64, notice: TransmitStopNotice)?
    /// The last release was this device's own, for the "TX ending" tail.
    private var releasedOwn = false
    /// The newest report's serial (``update(_:serial:)``).
    private var reportSerial: UInt64 = 0
    /// Serials for this device's own stop notices: below zero, so they
    /// never meet the Core's `stopSerial`.
    private var localStopSerial: Int64 = 0
    private var voxArmed = false
    /// The recordings document's `voiceKeyer.sending.deviceId` names this
    /// device. Kept across a session's start, so the document may arrive
    /// before or after the link is up; cleared when the link goes.
    private var voiceMessageSending = false
    /// The last keepalive's sequence in this session.
    private var sequence: Int64 = 0
    private var keepaliveTimer: (any LinkTimer)?
    private var keepaliveGridStartMilliseconds: Int64 = 0
    private var keepaliveToken = 0
    private var heartbeatGate = TransmitHeartbeatGate()
    private var commandAuthority = CommandSendPermit()
    /// Idle sleep expiry owns this gate until its old session leaves or the
    /// choice is cancelled. A key that reaches this actor first wins instead.
    private var idleSleepRetirement: (owner: UInt64, authority: CommandSendPermit)?
    private var graceTimer: (any LinkTimer)?
    /// A tuner tune's wait for its carrier (``tunerCarrierDeadline``).
    private var carrierTimer: (any LinkTimer)?
    /// The newest `stopSerial` seen in this session.
    private var lastStopSerial: Int64?
    /// The epoch of the key that was on when the link went (4294967295 when
    /// its answer had not come), so the stop the Core reports on the next
    /// session's first transmit state is shown, and only that one.
    private var keyAtLinkLoss: Int64?
    /// The next transmit state is the first of a new session.
    private var firstReportOfSession = true
    private var report = TransmitStateReport()
    /// The Core is starting a plugin (``setCoreLoading(_:)``).
    private var coreLoading = false
    /// The Core's own words for a key it would refuse then.
    public static let coreLoadingText = "A plugin is starting. Transmit again when it has finished."
    /// The keying verbs' queue: each waits for the one before to be sent.
    private var sendTail: Task<Void, Never>?
    /// Commands still waiting for their answers (the tests wait on them).
    private var inFlight: [Int: Task<Void, Never>] = [:]
    private var nextTaskId = 0

    public init(commands: any TransmitCommandSending, clock: any LinkClock = SystemLinkClock(),
                now: @escaping @Sendable () -> ContinuousClock.Instant = { ContinuousClock.now },
                startMicrophone: @escaping @Sendable () async -> MicrophoneStart = { .started }) {
        self.commands = commands
        self.clock = clock
        self.now = now
        self.startMicrophone = startMicrophone
        (snapshots, snapshotSink) = AsyncStream.makeStream(of: Snapshot.self, bufferingPolicy: .bufferingNewest(1))
    }

    deinit {
        keepaliveTimer?.cancel()
        graceTimer?.cancel()
        carrierTimer?.cancel()
        stopTimer?.cancel()
        reportTimer?.cancel()
        snapshotSink.finish()
    }

    /// The PTT's state now.
    public var state: State { snapshot.state }

    /// Keepalives sent in this session.
    public var keepaliveSequence: Int64 { sequence }

    // MARK: The operator

    /// The PTT, or the TX panel's MOX: keys when nothing is keyed, releases
    /// this device's key (PTT, TUNE or two-tone) when it is on or on its
    /// way, sends the stop again while one is unconfirmed, and sends nothing
    /// while another device holds transmit, transmit changes hands or a
    /// release has just gone.
    public func tap(trigger: String = TransmitVerb.screenTrigger) {
        guard linkUp else {
            return
        }
        switch snapshot.state {
        case .idle, .refused:
            start(.ptt, trigger: trigger)
        case .keying, .keyed:
            release()
        case .checkingOff, .stillOnAir:
            sendStopsAgain()
        case .unkeying, .ending, .linkLost, .heldElsewhere, .waiting:
            break
        }
    }

    /// The PTT's key, for one who sets conditions on it: starts it when
    /// nothing is keyed and never releases one. `keyGuard` is asked after
    /// the microphone has started; refused or cancelled, nothing is sent
    /// and the PTT is idle. Returns once `tx.key` has been handed to the
    /// link (true), or will not be.
    public func key(trigger: String = TransmitVerb.screenTrigger, guardedBy keyGuard: PttKeyGuard) async -> Bool {
        guard linkUp, !keyGuard.permit.isRevoked else {
            return false
        }
        switch snapshot.state {
        case .idle, .refused:
            break
        default:
            return false
        }
        guard let step = start(.ptt, trigger: trigger, guardedBy: keyGuard) else {
            return false
        }
        _ = await step.value
        return keyGuard.wasSent
    }

    /// Takes back a guarded key that has not been handed to the link: the
    /// PTT is idle at once, though the microphone may still be starting.
    /// One that has gone is left as it is.
    public func withdraw(_ keyGuard: PttKeyGuard) {
        guard keyGuard.cancel(), let guarded = guardedKey, guarded.keyGuard === keyGuard else {
            return
        }
        withdraw(generation: guarded.generation)
    }

    /// Takes off what this device has on the air, and never keys: its key,
    /// as ``stopAll()`` does; else, with `onAir` (the caller saw the radio
    /// on the air for this device with no key of its own: VOX), a release,
    /// which the Core reads as that key's end (RemoteKeying.cpp:935-946).
    /// VOX stays armed.
    public func unkey(onAir: Bool, owner: UInt64?, authority: CommandSendPermit) {
        guard owner == logicalSessionOwner, !authority.isRevoked, linkUp else {
            return
        }
        switch snapshot.state {
        case .keying, .keyed:
            release(authority: authority)
        case .idle, .refused:
            if onAir {
                release(authority: authority)
            }
        case .checkingOff, .stillOnAir:
            sendStopsAgain(authority: authority)
        case .unkeying, .ending, .linkLost, .heldElsewhere, .waiting:
            break
        }
    }

    /// TUNE on or off (the TX panel's TUNE). On starts only when nothing of
    /// this device's is keyed; off ends only this device's TUNE.
    public func setTune(_ on: Bool) {
        setKind(.tune, on: on)
    }

    /// The TX panel's TUNE button: ends this device's TUNE when it is on or
    /// on its way, else starts it. It reads the PTT's own state, never a
    /// screen's copy that may lag.
    public func toggleTune() {
        if snapshot.tuning {
            stopAll()
        } else {
            setTune(true)
        }
    }

    /// Two-tone on or off, as TUNE.
    public func setTwoTone(_ on: Bool) {
        setKind(.twoTone, on: on)
    }

    /// The Tuner Genius's TUNE (`tx.tunerTune`): ends this device's tuner
    /// tune when it is on or on its way, else starts it when nothing of
    /// this device's is keyed, as the TX panel's TUNE does.
    public func toggleTunerTune() {
        if snapshot.tunerTuning {
            stopAll()
        } else {
            setKind(.tunerTune, on: true)
        }
    }

    /// The Core told this device its accepted `tx.tunerTune` ended without
    /// keying (the `tuneEnded` notice; RemoteKeying.cpp:148-162,
    /// StationServer.cpp:2719-2729): the tune ends here through its own
    /// off, as a tap would end it, so a notice that crossed a newer cycle
    /// can never leave that cycle running unwatched; for a cycle already
    /// over the Core accepts the off and changes nothing. Nothing else of
    /// this device's is touched, nor a tuner tune whose carrier was seen on
    /// the air (the Core sends the notice only for a cycle that never keyed).
    public func tunerTuneEndedUnkeyed() {
        guard snapshot.keyKind == .tunerTune, !sawKeyed else {
            return
        }
        stopAll()
    }

    /// Stop, on the TX pill, and the phone being locked: ends this
    /// device's key, whatever kind it is, and sends an unconfirmed stop
    /// again. It never keys.
    public func stopAll() {
        switch snapshot.state {
        case .keying, .keyed:
            release()
        case .checkingOff, .stillOnAir:
            sendStopsAgain()
        default:
            break
        }
    }

    /// Async stop intents retain their logical owner through actor admission.
    public func stopAll(owner: UInt64?, authority: CommandSendPermit) {
        guard owner == logicalSessionOwner, !authority.isRevoked else { return }
        switch snapshot.state {
        case .keying, .keyed:
            release(authority: authority)
        case .checkingOff, .stillOnAir:
            sendStopsAgain(authority: authority)
        default:
            break
        }
    }

    /// This device's microphone stopped by itself while it was wanted (the
    /// phone's input could not be built again after a route change): a key
    /// on or on its way is released as ``stopAll()`` releases it, and the
    /// screen shows `text` as a stop until the next key or a dismiss.
    /// Nothing here keys. With the link down it only stops: the screen
    /// says the link went, and the Core stops transmitting on its own then.
    public func microphoneLost(_ text: String) {
        stopAll()
        guard linkUp else {
            return
        }
        localStopSerial -= 1
        snapshot.stop = TransmitStopNotice(reason: Self.microphoneLostReason, text: text, serial: localStopSerial)
        changed()
    }

    /// A delayed microphone loss cannot stop or notify a replacement owner.
    public func microphoneLost(_ text: String, owner: UInt64?, authority: CommandSendPermit) {
        guard owner == logicalSessionOwner, !authority.isRevoked else { return }
        stopAll(owner: owner, authority: authority)
        guard linkUp else { return }
        localStopSerial -= 1
        snapshot.stop = TransmitStopNotice(reason: Self.microphoneLostReason, text: text, serial: localStopSerial)
        changed()
    }

    #if DEBUG
    private var beforeMicrophoneCloseAdmissionForTesting: (@Sendable () async -> Void)?

    public func setMicrophoneCloseAdmissionForTesting(_ barrier: (@Sendable () async -> Void)?) {
        beforeMicrophoneCloseAdmissionForTesting = barrier
    }
    #endif

    /// The Core closed this phone's microphone line's track while the link
    /// and the media connection stay up: a PTT key on or on its way carries
    /// a microphone the Core no longer hears, so it is released as a tap
    /// releases it, and the screen shows `text` as a stop until the next key
    /// or a dismiss. TUNE, two-tone and the tuner's tune carry no microphone
    /// and are left on; with nothing keyed nothing changes. Returns whether
    /// a key was released. Nothing here keys.
    @discardableResult
    public func microphoneLineClosed(_ text: String) async -> Bool {
        #if DEBUG
        if let barrier = beforeMicrophoneCloseAdmissionForTesting { await barrier() }
        #endif
        return closeMicrophoneLine(text, authority: nil)
    }

    /// A buffered close and its release remain bound to their source owner
    /// and intent authority through admission and final transport handoff.
    @discardableResult
    public func microphoneLineClosed(_ text: String, owner: UInt64?, authority: CommandSendPermit) async -> Bool {
        #if DEBUG
        if let barrier = beforeMicrophoneCloseAdmissionForTesting { await barrier() }
        #endif
        guard owner == logicalSessionOwner, !authority.isRevoked else { return false }
        return closeMicrophoneLine(text, authority: authority)
    }

    private func closeMicrophoneLine(_ text: String, authority: CommandSendPermit?) -> Bool {
        guard !(authority?.isRevoked ?? false), linkUp, snapshot.keyKind == .ptt else {
            return false
        }
        switch snapshot.state {
        case .keying, .keyed:
            break
        default:
            return false
        }
        guard release(authority: authority), !(authority?.isRevoked ?? false) else { return false }
        localStopSerial -= 1
        snapshot.stop = TransmitStopNotice(reason: Self.microphoneLostReason, text: text, serial: localStopSerial)
        changed()
        return true
    }

    /// This device armed VOX (its write of `transmit.voxEnabled` on was
    /// accepted), or it went off: while armed the keepalive runs.
    public func setVoxArmed(_ armed: Bool) {
        if armed { pruneCancelledIdleSleepRetirement() }
        if armed, idleSleepRetirement != nil { return }
        let next = armed && linkUp
        guard next != voxArmed else {
            return
        }
        voxArmed = next
        changed()
    }

    /// The Core's voice keyer sends this device's message, or waits to
    /// repeat it: the recordings document's `voiceKeyer.sending.deviceId`
    /// names this device (link document, the voice keyer notes). The
    /// keepalive runs meanwhile with the epoch a key without its own answer
    /// carries, as the desktop's does (RemoteTransmitClient), and stops when
    /// the message ends. It keys nothing and sends no keying verb.
    public func setVoiceMessageSending(_ sending: Bool) {
        guard sending != voiceMessageSending else {
            return
        }
        voiceMessageSending = sending
        voiceMessageStopAsked = false
        changed()
    }

    /// The operator stopped this phone's voice message. The stop itself goes
    /// to the voice keyer, not from here.
    public func voiceMessageStopping() {
        voiceMessageStopAsked = voiceMessageSending
    }

    /// Async app completions retain the logical owner across actor admission.
    public func setVoxArmed(_ armed: Bool, owner: UInt64?, authority: CommandSendPermit? = nil) {
        guard owner == logicalSessionOwner, !(authority?.isRevoked ?? false) else { return }
        setVoxArmed(armed)
    }

    /// The actor's idle state is the admission point for sleep expiry.
    /// PTT, TUNE, two-tone and a current VOX key all make it wait.
    public func beginIdleSleepRetirement(owner: UInt64, authority: CommandSendPermit) -> Bool {
        pruneCancelledIdleSleepRetirement()
        guard logicalSessionOwner == owner, linkUp, !authority.isRevoked,
              !snapshot.transmitting, !(report.keyed && report.heldHere),
              idleSleepRetirement == nil else { return false }
        idleSleepRetirement = (owner, authority)
        return true
    }

    /// A delayed old completion cannot release a replacement's gate.
    public func endIdleSleepRetirement(owner: UInt64, authority: CommandSendPermit) {
        guard idleSleepRetirement?.owner == owner,
              idleSleepRetirement?.authority === authority else { return }
        idleSleepRetirement = nil
    }

    public func ownsIdleSleepRetirement(owner: UInt64, authority: CommandSendPermit) -> Bool {
        logicalSessionOwner == owner && linkUp && idleSleepRetirement?.owner == owner
            && idleSleepRetirement?.authority === authority && !authority.isRevoked
            && !snapshot.transmitting && !(report.keyed && report.heldHere)
    }

    /// VOX arming checks this before starting the microphone. Its bound
    /// property write still checks authority at the final transport handoff.
    public func mayArmVox(owner: UInt64?, authority: CommandSendPermit) -> Bool {
        pruneCancelledIdleSleepRetirement()
        return owner == logicalSessionOwner && linkUp && idleSleepRetirement == nil && !authority.isRevoked
    }

    private func pruneCancelledIdleSleepRetirement() {
        if idleSleepRetirement?.authority.isRevoked == true {
            idleSleepRetirement = nil
        }
    }

    /// Clears the refusal or the stop notice the screen shows.
    public func dismissNotice() {
        var dirty = false
        if snapshot.stop != nil {
            snapshot.stop = nil
            dirty = true
        }
        if case .refused = snapshot.state {
            snapshot.state = .idle
            followHolder(report)
            dirty = true
        }
        if dirty {
            changed()
        }
    }

    // MARK: The link and the Core

    /// The session is ready (`up`) or not. A new session starts idle, its
    /// keepalive sequence from 1, and keys nothing by itself; nothing
    /// queued before is sent in it.
    public func linkChanged(up: Bool) {
        guard up != linkUp else {
            return
        }
        linkUp = up
        idleSleepRetirement?.authority.revoke()
        idleSleepRetirement = nil
        commandAuthority.revoke()
        commandAuthority = CommandSendPermit()
        heartbeatGate.retire()
        heartbeatGate = TransmitHeartbeatGate()
        session += 1
        remoteCwEpoch = nil
        remoteCwAuthority = nil
        remoteCwRevision += 1
        generation += 1
        graceTimer?.cancel()
        graceTimer = nil
        beginStopSession()
        if up {
            sequence = 0
            snapshot.state = .idle
            snapshot.keyKind = nil
            // The snapshot's transmit state may already say who holds it.
            followHolder(report)
            // A stop the last session left unanswered goes at once.
            continueStops()
        } else {
            if let ended = reasonAwaited {
                // The next session's first state may bring its reason.
                keyAtLinkLoss = ended
                reasonAwaited = nil
            }
            switch snapshot.state {
            case .keying, .keyed:
                // The Core may hold it a few seconds more.
                lostKey = (snapshot.keyKind ?? .ptt, keyEpoch ?? Self.unansweredEpoch)
            default:
                break
            }
            if snapshot.transmitting {
                keyAtLinkLoss = keyEpoch ?? Self.unansweredEpoch
                snapshot.state = .linkLost
            } else if case .linkLost = snapshot.state {
                // Still lost.
            } else if case .checkingOff = snapshot.state {
                // Still checking: the stop goes when the link is back.
            } else {
                snapshot.state = .idle
            }
            snapshot.keyKind = nil
            keyEpoch = nil
            earlyStop = nil
            // The Core disarms a device's VOX when its session ends.
            voxArmed = false
            // A new session's document says again whose message goes out.
            voiceMessageSending = false
            firstReportOfSession = true
        }
        changed()
    }

    /// Called with AppModel's logical owner, which stays fixed through a
    /// physical path upgrade. Only a replacement owner clears an off fence.
    public func logicalSessionChanged(_ owner: UInt64) {
        guard logicalSessionOwner != owner else { return }
        logicalSessionOwner = owner
        idleSleepRetirement?.authority.revoke()
        idleSleepRetirement = nil
        commandAuthority.revoke()
        commandAuthority = CommandSendPermit()
        heartbeatGate.retire()
        heartbeatGate = TransmitHeartbeatGate()
        session += 1
        remoteCwEpoch = nil
        remoteCwAuthority = nil
        remoteCwRevision += 1
        generation += 1
        linkUp = false
        keepaliveTimer?.cancel()
        keepaliveTimer = nil
        keepaliveToken += 1
        graceTimer?.cancel()
        graceTimer = nil
        unresolvedStops.removeAll()
        lostKey = nil
        reasonAwaited = nil
        beginStopSession()
        snapshot.state = .idle
        snapshot.keyKind = nil
        keyEpoch = nil
        earlyStop = nil
        voxArmed = false
        voiceMessageSending = false
        changed()
    }

    /// The Core's transmit state, numbered in the order this device read
    /// it: each report reaches the actor on a task of its own, so an older
    /// one can land after a newer one, and then it changes nothing.
    public func update(_ next: TransmitStateReport, serial: UInt64) {
        guard serial > reportSerial else {
            return
        }
        reportSerial = serial
        update(next)
    }

    /// The Core's transmit state changed.
    public func update(_ next: TransmitStateReport) {
        let previous = report
        report = next
        noteStop(next)
        followKey(next)
        followHolder(next)
        if next.txEnding {
            tailStop = nil
            if releasedOwn, unresolvedStops.isEmpty, snapshot.state == .unkeying || snapshot.state == .idle,
               previous.keyed || next.keyed {
                tailFromStatus = false
                snapshot.state = .ending
            }
        } else if snapshot.state == .ending, tailStop == nil {
            snapshot.state = .idle
            snapshot.keyKind = nil
        }
        changed()
    }

    /// The Core's transmit status, from the media connection in use. An
    /// older one, or one from a connection that has been replaced or belongs
    /// to an earlier session, changes nothing.
    public func update(_ next: TransmitStatusReport) {
        guard linkUp, next.connection > statusFloor,
              next.connection > statusConnection
                || (next.connection == statusConnection && next.status.serial > statusSerial) else {
            return
        }
        statusConnection = next.connection
        statusSerial = next.status.serial
        statusKeyEpoch = next.status.keyEpoch
        statusCommand = next.status.commandId
        statusAtMilliseconds = clock.nowMilliseconds
        ownKeyShownAtMilliseconds = next.status.keyEpoch == 0 ? nil : clock.sleepInclusiveMilliseconds
        endKey(next.status)
        if unresolvedStops.isEmpty {
            confirmKey(next.status)
            stopLostKey(next.status)
            endTail(next.status)
        } else {
            followStops(next.status)
        }
        applyHeldReport()
    }

    /// The Core's newest transmit status is current and shows this phone's own
    /// key on, whatever keyed it, and nobody here has asked for a stop the
    /// Core has not confirmed. While true, a silent control connection is
    /// kept so the over can finish (``StationSession/setOwnKeyCheck(_:)``);
    /// after a stop it is not, since only a new one may carry the stop.
    public var ownKeyShownOn: Bool {
        guard linkUp, unresolvedStops.isEmpty, !voiceMessageStopAsked,
              let shownAt = ownKeyShownAtMilliseconds else {
            return false
        }
        return clock.sleepInclusiveMilliseconds - shownAt <= Self.statusCurrentFor.components.seconds * 1000
    }

    /// Waits until every command sent so far has its answer (the tests).
    public func settle() async {
        while let task = inFlight.values.first {
            await task.value
        }
    }

    // MARK: Keying

    /// TUNE and two-tone may start: nobody else holds transmit, and it is
    /// not changing hands.
    private var mayStart: Bool {
        !report.heldElsewhere && !report.holderTransferring
    }

    private func setKind(_ kind: KeyKind, on: Bool) {
        guard linkUp else {
            return
        }
        if on {
            switch snapshot.state {
            case .idle, .refused:
                guard mayStart else {
                    return
                }
                start(kind, trigger: TransmitVerb.screenTrigger)
            default:
                break
            }
        } else if snapshot.keyKind == kind {
            stopAll()
        }
    }

    /// While the Core starts a plugin no key is sent: it would wait there and
    /// reach the radio when the plugin has started. A release always goes.
    public func setCoreLoading(_ loading: Bool) {
        coreLoading = loading
    }

    @discardableResult
    private func start(_ kind: KeyKind, trigger: String,
                       guardedBy keyGuard: PttKeyGuard? = nil) -> Task<TransmitPending?, Never>? {
        pruneCancelledIdleSleepRetirement()
        guard idleSleepRetirement == nil else { return nil }
        guard !coreLoading else {
            snapshot.state = .refused(TxRefusalInfo(reason: Self.coreLoadingText, code: "notReady"))
            changed()
            return nil
        }
        guard unresolvedStops.isEmpty else {
            showUnresolvedStop()
            changed()
            return nil
        }
        generation += 1
        let mine = generation
        guardedKey = keyGuard.map { ($0, mine) }
        snapshot.state = .keying
        snapshot.keyKind = kind
        snapshot.stop = nil
        keyEpoch = nil
        keyCommand = nil
        keyAheadOfAnswer = false
        keyAnswered = false
        statusSawKey = false
        statusKeyEpoch = 0
        lostKey = nil
        dropHeldReport()
        reasonAwaited = nil
        sawKeyed = false
        earlyStop = nil
        releasedOwn = false
        changed()
        let verb: TransmitVerb
        switch kind {
        case .ptt:
            verb = .key(trigger: trigger)
        case .tune:
            verb = .tune(on: true)
        case .twoTone:
            verb = .twoTone(on: true)
        case .tunerTune:
            verb = .tunerTune(on: true)
        }
        let keySession = session
        return enqueue(verb, generation: mine, microphone: kind == .ptt, guardedBy: keyGuard) { controller, answer, command in
            await controller.settleKey(answer, generation: mine, session: keySession, kind: kind, command: command)
        }
    }

    private func settleKey(_ answer: TransmitAnswer, generation mine: Int, session keySession: Int,
                           kind: KeyKind, command: UInt32?) {
        guard keySession == session else { return }
        guard mine == generation, snapshot.state == .keying else {
            if mine == generation, snapshot.state.isKeyed {
                // The transmit status confirmed this key before its answer.
                // Whatever the answer, or with none, nothing older is on its
                // way that a status showing the key on would not outweigh.
                keyAheadOfAnswer = false
                if case .accepted = answer {
                    keyAnswered = true
                    // From before the answer, so not about this key.
                    dropHeldReport()
                } else {
                    applyHeldReport()
                }
                return
            }
            if kind != .tunerTune, let command, let stoppedThrough,
               TransmitStatus.isCommand(stoppedThrough, atOrAfter: command) {
                // The transmit status has said this key's stop was read and
                // nothing is on. A stop now would only hold up the next key.
                return
            }
            // No longer wanted (released, stopped, taken or its link gone):
            // a key the Core took is released with its own epoch. A tuner
            // tune is ended with its own off: an unkey leaves a cycle that
            // waits for the amplifier to key later (RemoteKeying.cpp:654-668).
            if case .accepted(let epoch) = answer, linkUp {
                enqueueOff(kind == .tunerTune ? .tunerTune(on: false) : .unkey(epoch: Self.answered(epoch)),
                           kind: kind)
            }
            return
        }
        switch answer {
        case .accepted(let epoch):
            keyAnswered = true
            keyAccepted(epoch: Self.answered(epoch))
            if kind == .tunerTune, snapshot.state.isKeyed {
                awaitCarrier(generation: mine)
            }
        case .refused(let refusal):
            snapshot.state = .refused(refusal)
            snapshot.keyKind = nil
        case .noAnswer:
            awaitLinkNews(generation: mine)
        }
        changed()
    }

    /// The Core took the key still wanted, by its answer or its status.
    private func keyAccepted(epoch: Int64) {
        keyEpoch = epoch
        let stop = earlyStop
        earlyStop = nil
        if let stop, epoch <= stop.epoch {
            // The Core stopped it before its answer came: it is over.
            end(notice: stop.notice)
        } else {
            snapshot.state = .keyed(since: now())
        }
    }

    /// A status that says the key waiting for its answer is on the air.
    /// Only a key still wanted is waiting: one released or stopped is not,
    /// whatever the status says.
    private func confirmKey(_ status: TransmitStatus) {
        guard snapshot.state == .keying, let keyCommand, keyCommand.generation == generation,
              status.commandId == keyCommand.id, status.commandAnswered, status.commandAccepted,
              status.keyed, status.held, status.heldHere, status.keyEpoch != 0 else {
            return
        }
        keyAheadOfAnswer = true
        statusSawKey = true
        keyAccepted(epoch: Int64(status.keyEpoch))
        changed()
    }

    /// A status that says the key on has ended, however it was confirmed:
    /// the Core read that key or a later command, has answered it, and has
    /// nothing of this device's on. The key ends here, one stop goes for it,
    /// and the Core's own words wait for its reason.
    ///
    /// The Core keys `tx.key` and TUNE before it answers them, so with that
    /// key's own answer no epoch means it has ended. It answers two-tone
    /// first and keys it after a settle, and a later command's status can
    /// have been overtaken by the key's answer; a starting key looks the
    /// same in both, so there a status must first have shown it on the air.
    private func endKey(_ status: TransmitStatus) {
        guard snapshot.state.isKeyed, let keyCommand, keyCommand.generation == generation,
              status.commandAnswered, TransmitStatus.isCommand(status.commandId, atOrAfter: keyCommand.id) else {
            return
        }
        guard status.keyEpoch == 0 else {
            statusSawKey = true
            return
        }
        let kind = snapshot.keyKind ?? .ptt
        let keysBeforeItsAnswer = (kind == .ptt || kind == .tune)
            && status.commandId == keyCommand.id && status.commandAccepted
        guard statusSawKey || keysBeforeItsAnswer else {
            return
        }
        Self.logger.info("The Core's transmit status says this key has ended")
        let epoch = keyEpoch ?? Self.unansweredEpoch
        // The key's own answer, if it is still to come, needs no other stop.
        stoppedThrough = keyCommand.id
        reasonAwaited = epoch
        localStopSerial -= 1
        end(notice: TransmitStopNotice(reason: Self.coreStoppedReason, text: Self.coreStoppedText,
                                       serial: localStopSerial))
        enqueueOff(Self.offVerb(kind, epoch: epoch), kind: kind)
    }

    /// A status that shows a key on which was let go here with no stop: the
    /// stop goes now, once. Without the key's own epoch only the first
    /// status can speak for it, and any other epoch is another key (VOX).
    private func stopLostKey(_ status: TransmitStatus) {
        guard let lost = lostKey else {
            return
        }
        lostKey = nil
        guard status.keyEpoch != 0,
              lost.epoch == Self.unansweredEpoch || lost.epoch == Int64(status.keyEpoch) else {
            return
        }
        Self.logger.info("The Core's transmit status shows a key let go here still on; stopping it")
        enqueueOff(Self.offVerb(lost.kind, epoch: Int64(status.keyEpoch)), kind: lost.kind)
    }

    /// The end-of-over tail a status told of is over.
    private func endTail(_ status: TransmitStatus) {
        guard snapshot.state == .ending, tailFromStatus, !status.endOfOverTail else {
            return
        }
        tailFromStatus = false
        tailStop = nil
        snapshot.state = .idle
        snapshot.keyKind = nil
        followHolder(report)
        changed()
    }

    @discardableResult
    private func release(authority: CommandSendPermit? = nil) -> Bool {
        guard !(authority?.isRevoked ?? false) else { return false }
        let kind = snapshot.keyKind ?? .ptt
        let epoch = keyEpoch ?? Self.unansweredEpoch
        generation += 1
        let stop = registerStop(Self.offVerb(kind, epoch: epoch), kind: kind, isRelease: true)
        snapshot.state = .unkeying
        // The release ends the Core's watch on the key at once; so does
        // this device's keepalive for it.
        keyEpoch = nil
        earlyStop = nil
        changed()
        sendStop(stop, authority: authority)
        return true
    }

    /// The release for a key of `kind`: `tx.unkey {epoch}` for the PTT,
    /// each other kind's own off.
    static func offVerb(_ kind: KeyKind, epoch: Int64) -> TransmitVerb {
        switch kind {
        case .ptt:
            return .unkey(epoch: epoch)
        case .tune:
            return .tune(on: false)
        case .twoTone:
            return .twoTone(on: false)
        case .tunerTune:
            return .tunerTune(on: false)
        }
    }

    /// A key with no answer: the link may be going. After a
    /// moment with the link still up, the key is released and PTT is idle;
    /// if the link went meanwhile, PTT already says so.
    private func awaitLinkNews(generation mine: Int) {
        graceTimer?.cancel()
        graceTimer = clock.schedule(after: Self.lostAnswerGrace) { [weak self] in
            await self?.linkNewsWaited(generation: mine)
        }
    }

    private func linkNewsWaited(generation mine: Int) {
        guard mine == generation, linkUp else {
            return
        }
        switch snapshot.state {
        case .keying:
            Self.logger.warning("A keying command had no answer from the Core; releasing it")
            generation += 1
            let kind = snapshot.keyKind ?? .ptt
            snapshot.state = .idle
            snapshot.keyKind = nil
            keyEpoch = nil
            // Whatever the Core did with it, end it: nothing stays keyed unasked.
            enqueueOff(Self.offVerb(kind, epoch: Self.unansweredEpoch), kind: kind)
            followHolder(report)
            changed()
        default:
            break
        }
    }

    /// A tuner tune the Core accepted keys its carrier within the Core's
    /// own wait or its cycle is over, and the Core does not always say so
    /// (``tunerCarrierDeadline``): with no carrier seen by then, the tune
    /// ends here through its own off, as the `tuneEnded` notice ends it.
    /// The off keys nothing: for a cycle already over the Core accepts it
    /// and changes nothing, and one still running is cancelled. A later
    /// key moves the generation, so this wait never touches it.
    private func awaitCarrier(generation mine: Int) {
        carrierTimer?.cancel()
        carrierTimer = clock.schedule(after: Self.tunerCarrierDeadline) { [weak self] in
            await self?.carrierWaited(generation: mine)
        }
    }

    private func carrierWaited(generation mine: Int) {
        carrierTimer = nil
        guard mine == generation, linkUp, snapshot.keyKind == .tunerTune, snapshot.state.isKeyed,
              !sawKeyed else {
            return
        }
        Self.logger.info("The tuner's carrier did not come; ending the tuner tune")
        stopAll()
    }

    /// Ends this device's key without sending anything: the Core ended it.
    private func end(notice: TransmitStopNotice?) {
        generation += 1
        keyEpoch = nil
        earlyStop = nil
        snapshot.state = .idle
        snapshot.keyKind = nil
        if let notice, !notice.text.isEmpty {
            snapshot.stop = notice
        }
    }

    // MARK: The queue

    /// Sends `verb` after every verb queued before it has gone. A key
    /// (`generation` set) goes only while it is still the one wanted and
    /// its session still stands; after the microphone's start, both are
    /// checked again. Every verb goes only in the session it was queued in.
    /// A guarded key asks its guard last, and one that did not go is withdrawn.
    /// `stop` is the unresolved stop the verb is for: one that could not go
    /// in a session that still stands counts as unanswered.
    @discardableResult
    private func enqueue(_ verb: TransmitVerb, generation mine: Int?, microphone: Bool,
                         authority intentAuthority: CommandSendPermit? = nil,
                         guardedBy keyGuard: PttKeyGuard? = nil, stop: Int? = nil,
                         then settle: @escaping @Sendable (PttController, TransmitAnswer, UInt32?) async -> Void)
        -> Task<TransmitPending?, Never> {
        let previous = sendTail
        let commands = commands
        let startMicrophone = startMicrophone
        let clock = clock
        let queuedIn = session
        let authority = CommandSendPermit(parents: [commandAuthority]
            + [intentAuthority, keyGuard?.permit].compactMap { $0 })
        let step = Task { [weak self] () -> TransmitPending? in
            await previous?.value
            guard !authority.isRevoked, let self, await self.maySend(generation: mine, session: queuedIn) else {
                if let keyGuard { await self?.withdraw(keyGuard) }
                return nil
            }
            if microphone {
                let started = await Self.startWithin(Self.microphoneStartDeadline, clock: clock, startMicrophone)
                if case .failed(let reason) = started {
                    await self.microphoneFailed(reason, generation: mine)
                    return nil
                }
                guard await self.maySend(generation: mine, session: queuedIn) else {
                    return nil
                }
            }
            if let keyGuard {
                guard await keyGuard.stillWanted(), await self.maySend(generation: mine, session: queuedIn) else {
                    await self.withdraw(keyGuard)
                    return nil
                }
            }
            let pending = await commands.send(verb, copies: Self.copies, authority: authority)
            if let keyGuard, keyGuard.permit.isRevoked {
                // Cancelled on its way to the link: it never went.
                await self.withdraw(keyGuard)
                return nil
            }
            await self.noteSent(pending.commandId, generation: mine, stop: stop, session: queuedIn)
            return pending
        }
        sendTail = Task {
            _ = await step.value
        }
        run { [weak self] in
            let pending = await step.value
            if pending == nil, stop == nil {
                return
            }
            let answer = await pending?.answer() ?? .noAnswer
            if let self, await self.session == queuedIn {
                await settle(self, answer, pending?.commandId)
            }
        }
        return step
    }

    /// The command a key or a stop went as, which the transmit status names.
    private func noteSent(_ command: UInt32?, generation mine: Int?, stop: Int?, session sentIn: Int) {
        guard let command, sentIn == session else {
            return
        }
        if let stop {
            if let index = unresolvedStops.firstIndex(where: { $0.id == stop }),
               unresolvedStops[index].commandId == nil {
                unresolvedStops[index].commandId = command
            }
        } else if let mine, mine == generation {
            keyCommand = (command, mine)
        }
    }

    /// A guarded key that never went: the PTT is idle, or says who holds
    /// transmit, and nothing is sent for it.
    private func withdraw(generation mine: Int) {
        guard mine == generation, snapshot.state == .keying else {
            return
        }
        Self.logger.info("A key was withdrawn before it was sent")
        generation += 1
        snapshot.state = .idle
        snapshot.keyKind = nil
        keyEpoch = nil
        earlyStop = nil
        followHolder(report)
        changed()
    }

    /// The microphone did not start for a key still wanted: nothing was
    /// sent, and PTT shows why.
    private func microphoneFailed(_ reason: String, generation mine: Int?) {
        guard let mine, mine == generation, snapshot.state == .keying else {
            return
        }
        Self.logger.warning("The microphone did not start; the key was not sent")
        generation += 1
        snapshot.state = .refused(TxRefusalInfo(reason: reason, code: Self.microphoneRefusalCode))
        snapshot.keyKind = nil
        changed()
    }

    /// Runs `start`, giving up on it after `deadline`: a start that never
    /// ends cannot hold the queue, and a release behind it, forever.
    private static func startWithin(_ deadline: Duration, clock: any LinkClock,
                                    _ start: @escaping @Sendable () async -> MicrophoneStart) async -> MicrophoneStart {
        let first = FirstAnswer<MicrophoneStart>()
        return await withCheckedContinuation { continuation in
            first.wait(continuation)
            let timer = clock.schedule(after: deadline) {
                first.answer(.failed(reason: microphoneDidNotStartText))
            }
            Task {
                let result = await start()
                timer.cancel()
                first.answer(result)
            }
        }
    }

    private func maySend(generation mine: Int?, session queuedIn: Int) -> Bool {
        guard linkUp, queuedIn == session else {
            return false
        }
        if let mine {
            return mine == generation && snapshot.state == .keying
        }
        return true
    }

    // MARK: What the Core says

    /// A stop of this device's key: its epoch is the stop's or older (a key
    /// pressed after the stop, answered before the stop's update came, goes
    /// on). The Core has already unkeyed it, so nothing is sent.
    private func noteStop(_ next: TransmitStateReport) {
        let first = firstReportOfSession
        firstReportOfSession = false
        let last = lastStopSerial
        lastStopSerial = next.stopSerial
        let notice = TransmitStopNotice(reason: next.stopReason, text: next.stopText, serial: next.stopSerial)
        if first {
            // A new session: its first state only records the last stop,
            // unless it is the stop of the key the link took away.
            if let lost = keyAtLinkLoss, let last, next.stopSerial != last,
               lost == Self.unansweredEpoch || lost <= next.stopEpoch, !next.stopText.isEmpty {
                snapshot.stop = notice
            }
            keyAtLinkLoss = nil
            return
        }
        guard let last, next.stopSerial != last else {
            return
        }
        if let ended = reasonAwaited, ended <= next.stopEpoch {
            // The reason for the key a status ended takes the place of the
            // words shown meanwhile.
            reasonAwaited = nil
            if !notice.text.isEmpty {
                snapshot.stop = notice
            }
            return
        }
        switch snapshot.state {
        case .keyed:
            if let epoch = keyEpoch, epoch <= next.stopEpoch {
                end(notice: notice)
            }
        case .keying:
            // The key's answer has not come: keep the stop for it.
            earlyStop = (next.stopEpoch, notice)
        default:
            break
        }
    }

    /// The radio went off the air after it was on for this device's key,
    /// with no release of this device's: the Core ended it.
    private func followKey(_ next: TransmitStateReport) {
        guard snapshot.state.isKeyed, !keyAheadOfAnswer else {
            return
        }
        if next.keyed {
            sawKeyed = true
        } else if sawKeyed {
            guard !statusShowsKey else {
                holdReport()
                return
            }
            leaveKey()
        }
    }

    /// A current status shows the key on.
    private var statusShowsKey: Bool {
        guard let keyEpoch, statusKeyEpoch != 0, statusIsCurrent else {
            return false
        }
        return keyEpoch == Self.unansweredEpoch || keyEpoch == Int64(statusKeyEpoch)
    }

    private var statusIsCurrent: Bool {
        clock.nowMilliseconds - statusAtMilliseconds < Self.statusCurrentFor.components.seconds * 1000
    }

    /// The newest report would end the key on, and may be older than it.
    /// The next status, the key's answer or the last status growing old
    /// decides, so the key is never left on here for want of a status.
    private func holdReport() {
        reportHeld = true
        guard reportTimer == nil else {
            return
        }
        let mine = generation
        reportTimer = clock.schedule(after: Self.statusCurrentFor) { [weak self] in
            await self?.heldReportWaited(generation: mine)
        }
    }

    private func heldReportWaited(generation mine: Int) {
        guard mine == generation else {
            return
        }
        reportTimer = nil
        applyHeldReport()
    }

    /// Looks again at a report that was held; it may be held once more.
    private func applyHeldReport() {
        guard reportHeld else {
            return
        }
        dropHeldReport()
        guard snapshot.state.isKeyed else {
            return
        }
        followKey(report)
        followHolder(report)
        changed()
    }

    private func dropHeldReport() {
        reportHeld = false
        reportTimer?.cancel()
        reportTimer = nil
    }

    /// The control connection says this device's key is over. One it had
    /// answered the Core has already unkeyed, so nothing is sent; for any
    /// other its stop goes, since the report may be older than the key.
    private func leaveKey() {
        let kind = snapshot.keyKind ?? .ptt
        let epoch = keyEpoch ?? Self.unansweredEpoch
        end(notice: nil)
        if keyAnswered {
            lostKey = (kind, epoch)
        } else {
            enqueueOff(Self.offVerb(kind, epoch: epoch), kind: kind)
        }
    }

    /// Transmit held elsewhere, changing hands, or free again.
    private func followHolder(_ next: TransmitStateReport) {
        if !unresolvedStops.isEmpty {
            showUnresolvedStop()
            return
        }
        if next.heldElsewhere {
            switch snapshot.state {
            case .keyed where keyAheadOfAnswer || statusShowsKey:
                // Perhaps from before the key. If transmit was taken, a
                // status says that the key ended (``endKey(_:)``).
                holdReport()
                return
            case .keying, .keyed:
                leaveKey()
                guard unresolvedStops.isEmpty else {
                    return
                }
            case .unkeying, .linkLost:
                return
            default:
                break
            }
            snapshot.keyKind = nil
            snapshot.state = next.holderTransferring
                ? .waiting : .heldElsewhere(device: next.holderLabel, onAir: next.keyed)
            return
        }
        if next.holderTransferring {
            switch snapshot.state {
            case .idle, .heldElsewhere, .waiting:
                snapshot.state = .waiting
            default:
                break
            }
            return
        }
        switch snapshot.state {
        case .heldElsewhere, .waiting:
            snapshot.state = .idle
        default:
            break
        }
    }

    /// An epoch as the PTT keeps it: an answer without one, or one below 1
    /// (never a real epoch), counts as not answered, which is never older.
    static func answered(_ epoch: Int64?) -> Int64 {
        guard let epoch, epoch >= 1, epoch <= unansweredEpoch else {
            return unansweredEpoch
        }
        return epoch
    }

    // MARK: The keepalive

    /// The epoch the keepalive carries: the key's, or 4294967295 while its
    /// answer has not come and for VOX alone.
    private var keepaliveEpoch: Int64 {
        // CW-only liveness must not renew a microphone key being released.
        if remoteCwWanted, !keyKeepaliveWanted { return 0 }
        return snapshot.state.isKeyed ? keyEpoch ?? Self.unansweredEpoch : Self.unansweredEpoch
    }

    private var microphoneWanted: Bool {
        guard linkUp, unresolvedStops.isEmpty else {
            return false
        }
        switch snapshot.state {
        case .keying, .keyed:
            return snapshot.keyKind == .ptt || voxArmed
        default:
            return voxArmed
        }
    }

    private var remoteCwWanted: Bool {
        remoteCwEpoch != nil && remoteCwAuthority?.isRevoked == false
    }

    private var keepaliveWanted: Bool {
        linkUp && (remoteCwWanted || keyKeepaliveWanted)
    }

    private var keyKeepaliveWanted: Bool {
        guard linkUp, unresolvedStops.isEmpty else {
            return false
        }
        switch snapshot.state {
        case .keying, .keyed:
            return true
        default:
            return voxArmed || voiceMessageSending
        }
    }

    private func refreshKeepalive() {
        let wanted = keepaliveWanted
        if !wanted {
            heartbeatGate.retire()
            heartbeatGate = TransmitHeartbeatGate()
        }
        if wanted, !heartbeatGate.isOpen {
            heartbeatGate.retire()
            heartbeatGate = TransmitHeartbeatGate(authorities: remoteCwWanted ? [remoteCwAuthority!] : [])
        }
        heartbeatGate.setOpen(wanted)
        if wanted, keepaliveTimer == nil {
            keepaliveToken += 1
            keepaliveGridStartMilliseconds = clock.nowMilliseconds
            scheduleKeepalive(keepaliveToken)
        } else if !wanted, let timer = keepaliveTimer {
            timer.cancel()
            keepaliveTimer = nil
            keepaliveToken += 1
        }
        snapshot.keepaliveRunning = keepaliveTimer != nil
    }

    private func scheduleKeepalive(_ token: Int) {
        // R-IOS-13: resume at the next deadline on the original grid when
        // dispatch runs late. Missed deadlines never become extra sends.
        let interval = Self.keepaliveInterval.components
        let intervalMilliseconds = interval.seconds * 1000
            + interval.attoseconds / 1_000_000_000_000_000
        let elapsed = max(0, clock.nowMilliseconds - keepaliveGridStartMilliseconds)
        let delay = intervalMilliseconds - elapsed % intervalMilliseconds
        keepaliveTimer = clock.schedule(after: .milliseconds(delay)) { [weak self] in
            await self?.keepaliveTick(token)
        }
    }

    private func keepaliveTick(_ token: Int) async {
        guard token == keepaliveToken else {
            return
        }
        guard keepaliveWanted else {
            // The CW authority is revoked and its successor still on its way
            // here. With no timer kept, the successor starts a new one.
            keepaliveTimer = nil
            return
        }
        scheduleKeepalive(token)
        await sendHeartbeat(token)
    }

    private func sendHeartbeat(_ token: Int) async {
        guard keepaliveWanted else { return }
        sequence += 1
        let currentSession = session
        let cwRevision = remoteCwRevision
        await commands.sendKeepalive(sequence: sequence, epoch: keepaliveEpoch,
                                     cwEpoch: remoteCwWanted ? remoteCwEpoch ?? 0 : 0,
                                     gate: heartbeatGate) { [weak self] in
            guard let self else { return false }
            return await self.keepaliveAllowed(token: token, session: currentSession, cwRevision: cwRevision)
        }
    }

    private func keepaliveAllowed(token: Int, session expected: Int, cwRevision: Int) -> Bool {
        token == keepaliveToken && expected == session && cwRevision == remoteCwRevision && keepaliveWanted
    }

    // MARK: Stops the Core has not confirmed

    private func registerStop(_ verb: TransmitVerb, kind: KeyKind, isRelease: Bool) -> Int {
        nextStop += 1
        unresolvedStops.append(UnresolvedStop(id: nextStop, verb: verb, kind: kind, isRelease: isRelease))
        if isRelease || !statusIsCurrent {
            // Only a status that comes after the stop was asked for counts.
            statusKeyEpoch = 0
        }
        refreshKeepalive()
        return nextStop
    }

    /// Ends a key nobody wants.
    private func enqueueOff(_ verb: TransmitVerb, kind: KeyKind) {
        let stop = registerStop(verb, kind: kind, isRelease: false)
        switch snapshot.state {
        case .keying, .keyed, .linkLost:
            break
        default:
            showUnresolvedStop()
        }
        changed()
        sendStop(stop)
    }

    /// Sends one unresolved stop, now. It only ever stops.
    private func sendStop(_ id: Int, authority: CommandSendPermit? = nil) {
        guard let index = unresolvedStops.firstIndex(where: { $0.id == id }) else {
            return
        }
        stopTimer?.cancel()
        stopTimer = nil
        unresolvedStops[index].sends += 1
        unresolvedStops[index].sentInSession = true
        unresolvedStops[index].waiting += 1
        enqueue(unresolvedStops[index].verb, generation: nil, microphone: false, authority: authority,
                stop: id) { controller, answer, _ in
            await controller.settleStop(id, answer: answer)
        }
    }

    /// The operator asks for the stop while one is unconfirmed: it goes now,
    /// whether or not one still waits for its answer.
    private func sendStopsAgain(authority: CommandSendPermit? = nil) {
        guard linkUp, !(authority?.isRevoked ?? false) else {
            return
        }
        for stop in unresolvedStops {
            sendStop(stop.id, authority: authority)
        }
    }

    /// One at a time: a stop not sent in this session goes now, and one that
    /// failed goes again ``stopRepeatInterval`` later, for as long as the
    /// link is up.
    private func continueStops() {
        guard linkUp, stopTimer == nil, !unresolvedStops.isEmpty,
              !unresolvedStops.contains(where: { $0.waiting > 0 }) else {
            return
        }
        if let unsent = unresolvedStops.first(where: { !$0.sentInSession }) {
            sendStop(unsent.id)
            return
        }
        let scheduledIn = session
        stopTimer = clock.schedule(after: Self.stopRepeatInterval) { [weak self] in
            await self?.repeatStop(session: scheduledIn)
        }
    }

    private func repeatStop(session scheduledIn: Int) {
        guard scheduledIn == session else {
            return
        }
        stopTimer = nil
        guard linkUp, let next = unresolvedStops.min(by: { $0.sends < $1.sends }) else {
            return
        }
        Self.logger.info("A stop had no answer from the Core; sending it again")
        sendStop(next.id)
    }

    /// The link changed: what the last session sent, and its command ids and
    /// status, say nothing in the next one.
    private func beginStopSession() {
        stopTimer?.cancel()
        stopTimer = nil
        stoppedThrough = nil
        keyCommand = nil
        statusFloor = statusConnection
        statusKeyEpoch = 0
        ownKeyShownAtMilliseconds = nil
        voiceMessageStopAsked = false
        tailFromStatus = false
        tailStop = nil
        dropHeldReport()
        for index in unresolvedStops.indices {
            unresolvedStops[index].commandId = nil
            unresolvedStops[index].sentInSession = false
            unresolvedStops[index].waiting = 0
            unresolvedStops[index].failed = true
        }
    }

    private func settleStop(_ id: Int, answer: TransmitAnswer) {
        guard let index = unresolvedStops.firstIndex(where: { $0.id == id }) else {
            if tailStop == id {
                // The control connection has caught up with the release.
                tailStop = nil
            }
            return
        }
        if case .accepted = answer {
            resolveStop(id, accepted: true, tail: report.txEnding)
        } else if Self.holdsNothing(answer) {
            // Nothing of this device's was on and another device holds
            // transmit: the release has nothing left to end.
            resolveStop(id, accepted: false, tail: false)
        } else {
            unresolvedStops[index].waiting -= 1
            unresolvedStops[index].failed = true
            if case .refused(let refusal) = answer {
                unresolvedStops[index].refusal = refusal.reason
            }
            if snapshot.state == .unkeying || snapshot.state.stopUnconfirmed {
                showUnresolvedStop()
            }
            continueStops()
        }
        changed()
    }

    /// The Core has said this stop did its work. With none left PTT is
    /// ready, or says who holds transmit; nothing is keyed.
    private func resolveStop(_ id: Int, accepted: Bool, tail: Bool) {
        guard let index = unresolvedStops.firstIndex(where: { $0.id == id }) else {
            return
        }
        let stop = unresolvedStops.remove(at: index)
        if stop.isRelease, accepted {
            releasedOwn = true
        }
        let shown = snapshot.state == .unkeying || snapshot.state.stopUnconfirmed
        guard unresolvedStops.isEmpty else {
            if shown {
                showUnresolvedStop()
            }
            continueStops()
            return
        }
        stopTimer?.cancel()
        stopTimer = nil
        statusKeyEpoch = 0
        guard shown else {
            return
        }
        if stop.isRelease, accepted, tail {
            tailFromStatus = false
            tailStop = nil
            snapshot.state = .ending
            snapshot.keyKind = stop.kind
        } else {
            snapshot.state = .idle
            snapshot.keyKind = nil
        }
        followHolder(report)
    }

    /// A status while a stop is unresolved: it resolves the stops the Core
    /// has read and answered with nothing of this device's left on, or says
    /// whether this device's key is still on.
    private func followStops(_ status: TransmitStatus) {
        // As a command's answer resolves a stop: accepted, or refused with
        // another device holding transmit. Any other refusal does not.
        let ended = status.commandAnswered && status.keyEpoch == 0
            && (status.commandAccepted || (status.held && !status.heldHere))
        if ended {
            for stop in unresolvedStops {
                // The Core's status never names a tuner tune's commands, and
                // its cycle may still be waiting to key: its own answer says.
                guard stop.kind != .tunerTune, let command = stop.commandId,
                      TransmitStatus.isCommand(status.commandId, atOrAfter: command) else {
                    continue
                }
                if stoppedThrough.map({ TransmitStatus.isCommand(command, atOrAfter: $0) }) ?? true {
                    stoppedThrough = command
                }
                resolveStop(stop.id, accepted: status.commandAccepted, tail: status.endOfOverTail)
                if snapshot.state == .ending {
                    tailFromStatus = true
                    tailStop = stop.waiting > 0 ? stop.id : nil
                }
            }
        }
        switch snapshot.state {
        case .keying, .keyed, .linkLost:
            break
        default:
            showUnresolvedStop()
        }
        changed()
    }

    /// A release has gone and not failed, and the newest status is from
    /// before the Core read it: the key it shows on says nothing yet.
    private var releaseStillOnItsWay: Bool {
        unresolvedStops.contains { stop in
            guard stop.isRelease, !stop.failed else {
                return false
            }
            guard let command = stop.commandId else {
                return true
            }
            return !TransmitStatus.isCommand(statusCommand, atOrAfter: command)
        }
    }

    /// What PTT shows while a stop is unresolved. A release that has just
    /// gone, and has not failed, is `.unkeying`.
    private func showUnresolvedStop() {
        guard linkUp, let first = unresolvedStops.first else {
            return
        }
        if statusKeyEpoch != 0, !releaseStillOnItsWay {
            snapshot.state = .stillOnAir
            snapshot.keyKind = first.kind
            return
        }
        if snapshot.state == .unkeying || snapshot.state == .stillOnAir,
           unresolvedStops.contains(where: { $0.isRelease && !$0.failed }) {
            snapshot.state = .unkeying
            return
        }
        let words = unresolvedStops.compactMap(\.refusal).last
        snapshot.state = .checkingOff(reason: [words, Self.checkingOffText].compactMap { $0 }.joined(separator: " "))
        snapshot.keyKind = nil
    }

    /// The Core's refusal of a release from a device that does not hold
    /// transmit (link 18.6, "Who may release"): RemoteKeying::stopFrom
    /// gives it only when nothing of this device's is on and another device
    /// holds transmit (src/core/session/RemoteKeying.cpp:549-556), so this
    /// device holds nothing to release.
    static func holdsNothing(_ answer: TransmitAnswer) -> Bool {
        if case .refused(let refusal) = answer, refusal.code == otherDeviceHoldsCode {
            return true
        }
        return false
    }

    /// The link document's code for that refusal (section 18.3).
    static let otherDeviceHoldsCode = "otherDeviceHolds"

    // MARK: Inside

    private func changed() {
        refreshKeepalive()
        snapshot.logicalSessionOwner = logicalSessionOwner
        snapshot.microphoneWanted = microphoneWanted
        snapshot.voxArmed = voxArmed
        snapshot.voiceMessageSending = voiceMessageSending && linkUp
        snapshotSink.yield(snapshot)
    }

    private func run(_ work: @escaping @Sendable () async -> Void) {
        let id = nextTaskId
        nextTaskId += 1
        inFlight[id] = Task { [weak self] in
            await work()
            await self?.finished(id)
        }
    }

    private func finished(_ id: Int) {
        inFlight[id] = nil
    }
}
