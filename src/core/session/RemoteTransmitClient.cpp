// =================================================================
// src/core/session/RemoteTransmitClient.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See the header.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-28: The Core's report of this window's own CW: a finished or late
//               one leaves the next request's answer due, and Stop retires
//               its activity. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//               Claude Code.
//   2026-12-25: PA gain calibration: keepalives for a run of this window.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-22: no press is sent while the Core starts a plugin. Brian
//               Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-11-05: Hot keys (R-HK-13), remote dot and dash: setCwPaddle.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-27: Add approved remote CW hold/activity integration for
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-09-25 - Created for the desktop remote window's transmit
//                (R-IOS-13, R-R3-42). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-09-25 - iPhone app plan Task 37 (R-IOS-13): the keepalive for the
//                Core's transmit watchdog. J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-12-22: coreStopped says why the Core ended this window's key.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-09-26: Transmit group fix wave: M7 coreStopped. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-26: Transmit group fix wave 2, the re-review's minors:
//               holderTransferring true while keys are refused for a
//               transfer's reasons (a dropped holder's fence, a transfer
//               ended with MOX on); stopEpoch names the key a stop ended so
//               a newer key is never ended by it; VOX at the Core listens
//               only to the device that armed it; the window says why MOX
//               and TUNE wait while another device holds. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-26: iPhone app plan Task 77 (R-IOS-02, R-IOS-03, R-IOS-13):
//               setTunerTune. J.J. Boyd (KG4VCF), with AI-assisted
//               implementation via Anthropic Claude Code.
//   2026-09-30: TX rulings (item 1): screenReleasePending and
//               tuneReleasePending, the operator's MOX or TUNE let go while
//               the Core's confirmation is on its way, so the next press
//               keys. J.J. Boyd (KG4VCF), with AI-assisted implementation
//               via Anthropic Claude Code.
//   2026-09-30: TX rulings review (I-1): the memory lasts at most
//               kReleaseConfirmGraceMs from the release, is forgotten when a
//               release is refused or cannot be sent, and never counts while
//               anything else of this window keeps the radio on the air
//               (VOX, two-tone, TUNE, a program key, MOX for TUNE). J.J.
//               Boyd (KG4VCF), with AI-assisted implementation via
//               Anthropic Claude Code.
//   2026-10-01: Tune-ended lane: tunerTuneEnded, the Core's notice that
//               this window's Tuner Genius autotune ended before its
//               carrier keyed. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-10-08: TCI program keys that bring their own audio: keyForProgram
//               records programAudio on the program key before it is
//               published; programAudioKey(). J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-13: Track PS two-tone requests, asynchronous release results
//               and superseded intent. J.J. Boyd (KG4VCF), AI-assisted via
//               OpenAI Codex.
//   2026-10-14: Retire a station session even when remote transmit was
//               already unavailable. J.J. Boyd (KG4VCF), AI-assisted via
//               OpenAI Codex.
//   2026-10-15: programAudioKeyChanged, published with the key, so the
//               microphone line follows a program key that arrives or ends
//               under the screen key (the key down does not move then).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-15: keyForProgram refuses while another program's key is on,
//               not only while one waits: the TCI server and the remote
//               window's rigctld share this one program key. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26: CW transmit, remote CW (R-CW-48): the cw.* verbs and
//               cwRefused. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-25: keepaliveTick sends the session copy even after the "tx"
//               channel accepts the same sequence. J.J. Boyd (KG4VCF),
//               AI-assisted via Grok.
//   2026-11-05: hot keys plan Task 4: screenKeyDownChanged. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-06: first-look fixes: a key's release ends only the activity
//               that key started; cwActivityEnded. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 11: a voice message the Core's voice
//               keyer sends for this window keeps the keepalives going.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/session/RemoteTransmitClient.h"

#include <QLoggingCategory>
#include <QPointer>

#include <utility>

Q_LOGGING_CATEGORY(lcRemoteTransmit, "nereus.remotetransmit")

namespace NereusSDR {

namespace {

MirrorUpdate utf8Argument(const char* name, const QString& value)
{
    return MirrorUpdate{0, QByteArray(name), MirrorWireKind::Utf8, QVariant(value)};
}

MirrorUpdate int64Argument(const char* name, qint64 value)
{
    return MirrorUpdate{0, QByteArray(name), MirrorWireKind::Int64, QVariant(value)};
}

MirrorUpdate boolArgument(const char* name, bool value)
{
    return MirrorUpdate{0, QByteArray(name), MirrorWireKind::Bool, QVariant(value)};
}

QString utf8Value(const QList<MirrorUpdate>& values, const char* name)
{
    for (const MirrorUpdate& value : values) {
        if (value.name == name && value.value.typeId() == QMetaType::QString) {
            return value.value.toString();
        }
    }
    return {};
}

} // namespace

RemoteTransmitClient::RemoteTransmitClient(Sender sender, QObject* parent)
    : QObject(parent)
    , m_sender(std::move(sender))
{
    // Task 37: the keepalive's timer.
    m_keepaliveTimer.setInterval(kKeepaliveIntervalMs);
    m_keepaliveTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_keepaliveTimer, &QTimer::timeout, this, &RemoteTransmitClient::keepaliveTick);
    // TX rulings (item 1, review I-1): the memory of a release is short.
    // Past the grace from the release (or from the Core's acceptance of
    // it), whatever the Core still reads is not the key let go, and a
    // press is the button's plain toggle again.
    m_releaseGraceTimer.setSingleShot(true);
    m_releaseGraceTimer.setInterval(kReleaseConfirmGraceMs);
    connect(&m_releaseGraceTimer, &QTimer::timeout, this,
            &RemoteTransmitClient::forgetReleases);
}

void RemoteTransmitClient::setMicSourceCapability(bool available)
{
    if (m_micSourceAvailable == available) { return; }
    m_micSourceAvailable = available;
    if (!available && m_acceptedMicSource == RemoteMicSource::RadioMic) {
        m_micSourceSettled = false;
        m_micSourceReason = remoteMicLegacyReason();
    }
    emit micSourceChanged(m_acceptedMicSource, m_micSourceSettled, m_micSourceReason);
}

bool RemoteTransmitClient::requestMicSource(RemoteMicSource source)
{
    if (!m_available || !m_micSourceAvailable || m_micSourcePending) {
        return false;
    }
    const QPointer<RemoteTransmitClient> self(this);
    const quint64 generation = m_sessionGeneration;
    m_requestedMicSource = source;
    m_micSourceSettled = false;
    m_micSourcePending = true;
    m_micSourceReason = QStringLiteral("Waiting for the Core to confirm the microphone source.");
    emit micSourceChanged(m_acceptedMicSource, false, m_micSourceReason);
    if (!self || generation != m_sessionGeneration) { return false; }
    const quint32 id = send("tx.setMicSource",
                           {utf8Argument("source", remoteMicSourceName(source))}, Kind::MicSource);
    if (!self || generation != m_sessionGeneration) { return false; }
    if (id == 0) {
        m_micSourcePending = false;
        m_micSourceReason = QString::fromLatin1(kNoLinkReason);
        emit micSourceChanged(m_acceptedMicSource, false, m_micSourceReason);
    }
    return id != 0;
}

void RemoteTransmitClient::setVoxArmed(bool armed)
{
    if (armed && (!m_micSourceSettled || m_acceptedMicSource == RemoteMicSource::RadioMic)) {
        emit refused(m_micSourceSettled ? remoteRadioVoxReason() : m_micSourceReason, {}, {});
        return;
    }
    if (m_voxArmed == armed) {
        return;
    }
    m_voxArmed = armed;
    refreshKeepalive();
}

void RemoteTransmitClient::setVoiceMessageSending(bool sending)
{
    if (m_voiceMessageSending == sending) {
        return;
    }
    m_voiceMessageSending = sending;
    refreshKeepalive();
}

void RemoteTransmitClient::setCalibrationRunning(bool running)
{
    if (m_calibrationRunning == running) {
        return;
    }
    m_calibrationRunning = running;
    refreshKeepalive();
}

quint32 RemoteTransmitClient::keepaliveEpoch() const
{
    if (m_screen.phase == Phase::On && m_screen.epoch != 0) {
        return m_screen.epoch;
    }
    if (m_program.phase == Phase::On && m_program.epoch != 0) {
        return m_program.epoch;
    }
    // Before a key's answer, or for a key that has no epoch of this
    // window's (VOX, TUNE, two-tone): never older than the Core's.
    return kReleaseAnyEpoch;
}

void RemoteTransmitClient::refreshKeepalive()
{
    const bool wanted = m_available
        && (micKeyDown() || holdsTransmit() || m_tuneAsked || m_twoToneAsked || m_voxArmed || m_cwPending || m_cwEpoch != 0
            || m_voiceMessageSending || m_calibrationRunning);
    if (wanted == m_keepaliveTimer.isActive()) {
        return;
    }
    if (wanted) {
        qCInfo(lcRemoteTransmit) << "Keepalives start";
        // The first goes at once: the Core's watch may already be running.
        m_keepaliveTimer.start();
        keepaliveTick();
    } else {
        m_keepaliveTimer.stop();
        qCInfo(lcRemoteTransmit) << "Keepalives stop after" << m_keepaliveSequence;
    }
}

void RemoteTransmitClient::keepaliveTick()
{
    if (!m_available) {
        return;
    }
    const quint64 sequence = ++m_keepaliveSequence;
    const quint32 epoch = keepaliveEpoch();
    const TxKeepalive value{sequence, epoch, m_cwEpoch};
    // A command ID does not prove the off was queued: the transport can
    // silently drop it. Until each off's own accepted Core result, neither
    // heartbeat path may keep an old key alive. Continue one sequence.
    if (m_releaseDispatches != 0 || m_pendingReleases != 0 || m_releaseFailureSticky) {
        return;
    }
    const QPointer<RemoteTransmitClient> self(this);
    const quint64 sessionGeneration = m_sessionGeneration;
    if (m_auxiliaryCwKeepalive || m_auxiliaryKeepalive) {
        const KeepaliveSender auxiliary = m_auxiliaryKeepalive;
        const bool sent = m_auxiliaryCwKeepalive ? m_auxiliaryCwKeepalive(value)
            : auxiliary(sequence, epoch);
        if (!self || m_sessionGeneration != sessionGeneration) { return; }
        if (sent) { ++m_auxiliaryKeepalives; }
    }
    // The auxiliary callback may have sent an off or reset the session.
    // It never supplants the existing media/primary delivery path.
    if (m_releaseDispatches != 0 || m_pendingReleases != 0 || m_releaseFailureSticky) {
        return;
    }
    if (m_channelCwKeepalive || m_channelKeepalive) {
        const KeepaliveSender channel = m_channelKeepalive;
        const bool sent = m_channelCwKeepalive ? m_channelCwKeepalive(value)
            : channel(sequence, epoch);
        if (!self || m_sessionGeneration != sessionGeneration) { return; }
        if (sent) {
            ++m_channelKeepalives;
        }
    }
    // The channel is unordered and never retransmitted. A send it accepts
    // can still vanish on a relay, and four lost copies is the Core's
    // quiet link: VOX off, and a live transmission cut. The session carries
    // this same sequence either way. The Core counts a sequence once.
    // A channel callback can issue an off before it returns. Recheck that
    // fence before the session copy.
    if (m_releaseDispatches != 0 || m_pendingReleases != 0 || m_releaseFailureSticky) {
        return;
    }
    if (m_sessionCwKeepalive || m_sessionKeepalive) {
        const KeepaliveSender session = m_sessionKeepalive;
        const bool sent = m_sessionCwKeepalive ? m_sessionCwKeepalive(value)
            : session(sequence, epoch);
        if (!self || m_sessionGeneration != sessionGeneration) { return; }
        if (sent) { ++m_sessionKeepalives; }
    }
}

void RemoteTransmitClient::setAvailable(bool available)
{
    if (m_available == available) {
        return;
    }
    if (!available) {
        retireSession();
        return;
    }
    m_available = available;
    const QPointer<RemoteTransmitClient> self(this);
    reset();
    if (!self || m_available != available) {
        return;
    }
    refreshKeepalive();
}

void RemoteTransmitClient::retireSession()
{
    m_available = false;
    m_cwAvailable = false;
    m_cwPaddleAvailable = false;
    m_cwReleaseAvailable = false;
    m_cwRetiredEpoch = 0;
    m_cwEpoch = 0;
    m_cwPending = false;
    m_cwEndedWhilePending = false;
    m_cwOwner = CwOwner::None;
    m_cwPaddleReported = {};
    ++m_cwGeneration;
    // The Core unkeys a device whose link drops and never keys it
    // again by itself; nothing here survives.
    // Task 37: a new link starts its keepalives from 1.
    m_keepaliveSequence = 0;
    m_channelKeepalives = 0;
    m_sessionKeepalives = 0;
    m_auxiliaryKeepalives = 0;
    const QPointer<RemoteTransmitClient> self(this);
    reset();
    if (!self) { return; }
    emit cwActivityEnded();
}

QString RemoteTransmitClient::notSentReason() const
{
    if (m_releaseFailureSticky) {
        return QString::fromLatin1(kReleaseFailedReason);
    }
    const QString hold = m_startHold ? m_startHold() : QString();
    return hold.isEmpty() ? QString::fromLatin1(kNoLinkReason) : hold;
}

quint32 RemoteTransmitClient::send(const QByteArray& verb, const QList<MirrorUpdate>& arguments,
                                   Kind kind, bool releaseIntent, bool allowUnavailableRelease,
                                   CwOwner cwOwnerBefore)
{
    if (m_releaseFailureSticky && !releaseIntent) {
        return 0;
    }
    // Named one by one: cw.stop goes as Kind::Cw, and a stop always goes.
    const bool starts = kind == Kind::ScreenKey || kind == Kind::ProgramKey
        || ((kind == Kind::Tune || kind == Kind::TwoTone) && !releaseIntent)
        || (kind == Kind::Cw && verb != "cw.stop");
    if (starts && m_startHold) {
        const QString hold = m_startHold();
        if (!hold.isEmpty()) {
            if (kind == Kind::Cw) {
                emit cwRefused(hold, QStringLiteral("notReady"), QString());
            }
            return 0;
        }
    }
    const quint64 sessionGeneration = m_sessionGeneration;
    if (releaseIntent) {
        // The sender can reenter the event loop. Once it returns, the
        // pending-off gate still waits for Core's own accepted result.
        ++m_releaseDispatches;
    }
    // Keep the callable alive if it synchronously destroys its owner.
    const Sender sender = m_sender;
    const QPointer<RemoteTransmitClient> self(this);
    const bool canSend = m_available || (releaseIntent && allowUnavailableRelease);
    const quint32 id = canSend && sender ? sender(verb, arguments) : 0;
    if (!self) {
        return 0;
    }
    if (m_sessionGeneration != sessionGeneration) {
        // The sender closed or replaced the session while reentering. The
        // reset retired this attempt; never insert its old command id.
        return 0;
    }
    if (releaseIntent) {
        --m_releaseDispatches;
    }
    if (id != 0) {
        m_pending.insert(id, Pending{kind, verb, releaseIntent, m_cwGeneration, cwOwnerBefore});
        if (releaseIntent) {
            ++m_pendingReleases;
        }
    } else if (releaseIntent) {
        m_releaseFailureSticky = true;
        // TX rulings review (I-1): a release that never went leaves the
        // radio as it was; the next press is the unkey again.
        forgetReleases();
        if (!m_releaseFailureNotified) {
            m_releaseFailureNotified = true;
            emit refused(QString::fromLatin1(kReleaseFailedReason), QString(), QString());
        }
    }
    return id;
}

// CW transmit (R-CW-48): the Core's CWX sender for this window. The Core
// answers every copy alike and acts once; a refusal is cwRefused.
void RemoteTransmitClient::setRemoteCwActivity(quint32 epoch, bool active)
{
    if (!m_available || epoch == 0) { return; }
    if (active) {
        if (epoch <= m_cwRetiredEpoch || epoch < m_cwEpoch || (!m_cwPending && m_cwEpoch == 0)) { return; }
        // It may be the activity before the waiting request's, so the request's
        // answer stays due.
        m_cwEpoch = epoch;
        refreshKeepalive();
        return;
    }
    m_cwRetiredEpoch = std::max(m_cwRetiredEpoch, epoch);
    if (m_cwEpoch != epoch) { return; }
    m_cwEpoch = 0;
    if (m_cwPending) {
        // The next text is already sent: its answer brings its own epoch.
        m_cwEndedWhilePending = true;
        return;
    }
    finishCwActivity();
}

// Nothing of this window's is sent any more, and no answer is due.
void RemoteTransmitClient::finishCwActivity()
{
    m_cwEpoch = 0;
    m_cwPending = false;
    m_cwEndedWhilePending = false;
    m_cwOwner = CwOwner::None;
    ++m_cwGeneration;
    const QPointer<RemoteTransmitClient> self(this);
    emit cwActivityEnded();
    if (!self) { return; }
    refreshKeepalive();
}

// The waiting request started nothing: what it would have replaced goes on, and
// its key's release must still find it, unless that ended during the wait.
void RemoteTransmitClient::settleUnstartedCw(CwOwner before)
{
    if (m_cwEndedWhilePending && m_cwEpoch == 0) {
        finishCwActivity();
        return;
    }
    m_cwOwner = before;
    m_cwPending = false;
    m_cwEndedWhilePending = false;
    refreshKeepalive();
}

quint32 RemoteTransmitClient::sendCwText(const QString& text)
{
    if (!cwAvailable()) { return 0; }
    ++m_cwGeneration;
    m_cwPending = true;
    refreshKeepalive();
    const CwOwner before = std::exchange(m_cwOwner, CwOwner::Message);
    const quint32 id = send("cw.send", {utf8Argument("text", text)}, Kind::Cw, false, false, before);
    if (id == 0) { m_cwOwner = before; m_cwPending = false; refreshKeepalive(); }
    return id;
}

quint32 RemoteTransmitClient::sendCwMemory(int number)
{
    if (!cwAvailable()) { return 0; }
    ++m_cwGeneration;
    m_cwPending = true;
    refreshKeepalive();
    const CwOwner before = std::exchange(m_cwOwner, CwOwner::Message);
    const quint32 id = send("cw.memory", {int64Argument("number", number)}, Kind::Cw, false, false, before);
    if (id == 0) { m_cwOwner = before; m_cwPending = false; refreshKeepalive(); }
    return id;
}

quint32 RemoteTransmitClient::stopCw()
{
    ++m_cwGeneration;
    // A late report of what Stop ended must not bring it back under the next text.
    m_cwRetiredEpoch = std::max(m_cwRetiredEpoch, m_cwEpoch);
    m_cwEpoch = 0;
    m_cwPending = false;
    m_cwEndedWhilePending = false;
    m_cwOwner = CwOwner::None;
    refreshKeepalive();
    const QPointer<RemoteTransmitClient> self(this);
    const quint32 id = m_available && m_cwReleaseAvailable ? send("cw.stop", {}, Kind::Cw) : 0;
    if (!self) { return 0; }
    emit cwActivityEnded();
    return id;
}

// A key's release ends what that key started, and only that: a message or the other
// kind of key that took over goes on, with its keepalives and its answer still due.
void RemoteTransmitClient::endCwActivityOf(CwOwner key)
{
    if (m_cwOwner == key) {
        ++m_cwGeneration;
        // Not retired: typed text sent right after may append to this activity.
        m_cwEpoch = 0;
        m_cwPending = false;
        m_cwEndedWhilePending = false;
        m_cwOwner = CwOwner::None;
        refreshKeepalive();
    }
}

quint32 RemoteTransmitClient::setCwKey(bool down)
{
    if (!down) {
        endCwActivityOf(CwOwner::Key);
        return m_available && m_cwReleaseAvailable
            ? send("cw.key", {boolArgument("down", false)}, Kind::CwRelease) : 0;
    }
    if (!cwAvailable()) { return 0; }
    ++m_cwGeneration; m_cwPending = true; refreshKeepalive();
    const CwOwner before = std::exchange(m_cwOwner, CwOwner::Key);
    const quint32 id = send("cw.key", {boolArgument("down", true)}, Kind::Cw, false, false, before);
    if (id == 0) { m_cwOwner = before; m_cwPending = false; refreshKeepalive(); }
    return id;
}

quint32 RemoteTransmitClient::setCwPaddle(bool dot, bool dash)
{
    const QList<MirrorUpdate> arguments{{0, "dot", MirrorWireKind::Bool, QVariant(dot)},
                                        {1, "dash", MirrorWireKind::Bool, QVariant(dash)}};
    const bool rises = (dot && !m_cwPaddleReported.first) || (dash && !m_cwPaddleReported.second);
    const QPair<bool, bool> before = std::exchange(m_cwPaddleReported, QPair<bool, bool>(dot, dash));
    if (!dot && !dash) {
        endCwActivityOf(CwOwner::Paddle);
        return cwPaddleAvailable() ? send("cw.paddle", arguments, Kind::CwRelease) : 0;
    }
    if (!cwPaddleAvailable()) {
        m_cwPaddleReported = before;
        return 0;
    }
    // One key lifting while a message plays: a release too, ending nothing.
    if (!rises && m_cwOwner != CwOwner::Paddle) {
        return send("cw.paddle", arguments, Kind::CwRelease);
    }
    ++m_cwGeneration; m_cwPending = true; refreshKeepalive();
    const CwOwner owner = std::exchange(m_cwOwner, CwOwner::Paddle);
    const quint32 id = send("cw.paddle", arguments, Kind::Cw, false, false, owner);
    if (id == 0) {
        m_cwOwner = owner;
        m_cwPaddleReported = before;
        m_cwPending = false;
        refreshKeepalive();
    }
    return id;
}

void RemoteTransmitClient::setScreenKey(bool down)
{
    if (down) {
        if (microphoneRequired() && !m_micSourceSettled) {
            emit refused(m_micSourceReason, {}, {});
            return;
        }
        if (m_screen.phase != Phase::Idle) {
            return;  // already pressed
        }
        m_screenReleasePending = false;
        const QPointer<RemoteTransmitClient> self(this);
        const quint32 id = send(QByteArrayLiteral("tx.key"),
                                {utf8Argument("trigger", QString::fromLatin1(kScreenTrigger))},
                                Kind::ScreenKey);
        if (!self) { return; }
        if (id == 0) {
            emit refused(notSentReason(),
                         QString(), QString());
            return;
        }
        m_screen = Key{};
        m_screen.phase = Phase::Waiting;
        m_screen.commandId = id;
        qCInfo(lcRemoteTransmit) << "Key sent, command" << id;
        publish();
        return;
    }
    if (m_screen.phase == Phase::Idle) {
        // MOX off while a program keys through this window: the MOX
        // button's off unkeys it, as it does locally.
        if (m_program.phase == Phase::On) {
            const quint32 epoch = m_program.epoch;
            m_program = Key{};
            const QPointer<RemoteTransmitClient> self(this);
            release(epoch != 0 ? epoch : kReleaseAnyEpoch);
            if (!self) { return; }
            publish();
        } else if (m_coreTransmitting) {
            // MOX off while the Core transmits for no key of this window's
            // own (its VOX key, say): the MOX button's off unkeys whatever
            // keys, locally. The Core ends this device's own key, and
            // refuses another device's in its words (the holder's rule).
            release(kReleaseAnyEpoch);
        }
        return;
    }
    // Released: the key's own epoch, or before its answer any epoch of
    // this device's (the key may already be on at the Core).
    const quint32 epoch = m_screen.phase == Phase::On ? m_screen.epoch : kReleaseAnyEpoch;
    m_screen = Key{};
    // TX rulings (item 1): until the Core says it stopped, a `transmitting`
    // that still reads true is this key's, and a press is a new key.
    m_screenReleasePending = true;
    m_releaseGraceTimer.start();
    // The program's key is the same key at the Core; the operator's
    // release ends it too, as the MOX button's off does locally.
    if (m_program.phase == Phase::On) {
        m_program = Key{};
    }
    const QPointer<RemoteTransmitClient> self(this);
    release(epoch);
    if (!self) { return; }
    publish();
}

void RemoteTransmitClient::forgetReleases()
{
    m_screenReleasePending = false;
    m_tuneReleasePending = false;
    m_releaseGraceTimer.stop();
}

bool RemoteTransmitClient::othersKeepTransmitting(bool forTune) const
{
    // TX rulings review (I-1): what else of this window's own may be
    // keeping the radio on the air after a release. While any is, the
    // Core's `transmitting` is not the key let go, and a press stops it.
    if (m_voxArmed || m_twoToneAsked || m_program.phase != Phase::Idle) {
        return true;
    }
    return forTune ? m_screen.phase != Phase::Idle : m_tuneAsked;
}

bool RemoteTransmitClient::screenReleasePending() const
{
    return m_screenReleasePending && !m_releaseFailureSticky
        && !othersKeepTransmitting(/*forTune=*/false);
}

bool RemoteTransmitClient::tuneReleasePending() const
{
    return m_tuneReleasePending && !m_releaseFailureSticky
        && !othersKeepTransmitting(/*forTune=*/true);
}

void RemoteTransmitClient::release(quint32 epoch)
{
    send(QByteArrayLiteral("tx.unkey"), {int64Argument("epoch", static_cast<qint64>(epoch))},
         Kind::Release, /*releaseIntent=*/true);
    qCInfo(lcRemoteTransmit) << "Release sent, epoch" << epoch;
}

void RemoteTransmitClient::setTune(bool on)
{
    // TX rulings (item 1): TUNE let go, as MOX above.
    m_tuneReleasePending = !on && (m_tuneAsked || m_tuneReleasePending);
    if (m_tuneReleasePending) {
        m_releaseGraceTimer.start();
    }
    const QPointer<RemoteTransmitClient> self(this);
    const quint32 id = send(QByteArrayLiteral("tx.tune"), {boolArgument("on", on)}, Kind::Tune,
                            /*releaseIntent=*/!on);
    if (!self) { return; }
    m_tuneAsked = on && id != 0;
    if (id == 0 && on) {
        emit refused(notSentReason(),
                     QString(), QString());
    }
    refreshKeepalive();
}

void RemoteTransmitClient::setTunerTune(bool on)
{
    // Answered as TUNE is (Kind::Tune): its carrier keeps this window's
    // keepalives going while it waits for the amplifier and while it is on.
    const QPointer<RemoteTransmitClient> self(this);
    const quint32 id =
        send(QByteArrayLiteral("tx.tunerTune"), {boolArgument("on", on)}, Kind::Tune,
             /*releaseIntent=*/!on);
    if (!self) { return; }
    m_tuneAsked = on && id != 0;
    if (id == 0 && on) {
        emit refused(notSentReason(),
                     QString(), QString());
    }
    refreshKeepalive();
}

void RemoteTransmitClient::tunerTuneEnded()
{
    // Tune-ended lane (2026-10-01): with no carrier keyed, no `transmitting`
    // or stop comes to end the tune this window asked for; the Core's
    // notice does.
    if (!m_tuneAsked) {
        return;
    }
    m_tuneAsked = false;
    qCInfo(lcRemoteTransmit) << "The Core ended this window's tuner tune before it keyed";
    refreshKeepalive();
}

void RemoteTransmitClient::setTwoTone(bool on)
{
    requestTwoTone(QByteArrayLiteral("tx.twoTone"), "on", on);
}

quint32 RemoteTransmitClient::requestPureSignalTwoTone(bool on)
{
    return requestTwoTone(QByteArrayLiteral("ps3.twoTone"), "enabled", on);
}

quint32 RemoteTransmitClient::requestTwoTone(const QByteArray& verb, const char* argument, bool on)
{
    const QPointer<RemoteTransmitClient> self(this);
    const quint64 generation = m_sessionGeneration;
    const quint64 request = ++m_twoToneRequestSerial;
    // PS stop remains usable on a Core without remote transmit support.
    // Its sender still checks the primary session's transport/authentication.
    const quint32 id = send(verb, {boolArgument(argument, on)}, Kind::TwoTone,
                            /*releaseIntent=*/!on,
                            /*allowUnavailableRelease=*/verb == "ps3.twoTone");
    if (!self || generation != m_sessionGeneration || request != m_twoToneRequestSerial) {
        return 0;
    }
    m_twoToneAsked = on && id != 0;
    m_twoToneCommandId = m_twoToneAsked ? id : 0;
    if (id == 0 && on) {
        emit refused(notSentReason(),
                     QString(), QString());
    }
    if (!self || generation != m_sessionGeneration || request != m_twoToneRequestSerial) {
        return 0;
    }
    refreshKeepalive();
    if (!self || generation != m_sessionGeneration || request != m_twoToneRequestSerial) {
        return 0;
    }
    return id;
}

void RemoteTransmitClient::keyForProgram(bool programAudio,
                                         std::function<void(const Answer&)> answer)
{
    if (microphoneRequired() && (!m_micSourceSettled || m_acceptedMicSource == RemoteMicSource::RadioMic)) {
        Answer refusedAnswer;
        refusedAnswer.reason = m_micSourceSettled ? remoteRadioProgramReason() : m_micSourceReason;
        if (answer) { answer(refusedAnswer); }
        return;
    }
    if (m_program.phase == Phase::Waiting) {
        // One program key at a time (the TCI server asks one at a time).
        Answer refusedAnswer;
        refusedAnswer.reason = QStringLiteral("Another program is already asking to transmit.");
        if (answer) { answer(refusedAnswer); }
        return;
    }
    if (m_program.phase == Phase::On) {
        // 2026-10-15: the TCI server and the rigctld each ask once per key,
        // so a key asked while one is on is the other's: refused, so that
        // neither one's release ends the other's transmission.
        Answer refusedAnswer;
        refusedAnswer.reason = QStringLiteral("Another program is transmitting.");
        if (answer) { answer(refusedAnswer); }
        return;
    }
    const QPointer<RemoteTransmitClient> self(this);
    const quint32 id = send(QByteArrayLiteral("tx.key"),
                            {utf8Argument("trigger", QString::fromLatin1(kProgramTrigger))},
                            Kind::ProgramKey);
    if (!self) { return; }
    if (id == 0) {
        Answer refusedAnswer;
        refusedAnswer.reason = notSentReason();
        if (answer) { answer(refusedAnswer); }
        return;
    }
    m_program = Key{};
    m_program.phase = Phase::Waiting;
    m_program.commandId = id;
    // Recorded before publish(): micKeyDownChanged starts the microphone
    // line, which reads programAudioKey() on that edge.
    m_program.programAudio = programAudio;
    m_programAnswer = std::move(answer);
    publish();
}

void RemoteTransmitClient::unkeyForProgram(quint32 epoch)
{
    const bool wasOn = m_program.phase != Phase::Idle;
    m_program = Key{};
    // While the operator's MOX holds the same key on, the program letting
    // go leaves it on: a manual key is the operator's until released
    // (MoxController's rule for a TCI release under a manual key).
    if (m_screen.phase == Phase::Idle && (wasOn || epoch != 0)) {
        const QPointer<RemoteTransmitClient> self(this);
        release(epoch != 0 ? epoch : kReleaseAnyEpoch);
        if (!self) { return; }
    }
    publish();
}

quint32 RemoteTransmitClient::epochOf(const QList<MirrorUpdate>& values)
{
    for (const MirrorUpdate& value : values) {
        if (value.name == "epoch" && value.value.typeId() == QMetaType::LongLong) {
            const qlonglong raw = value.value.toLongLong();
            if (raw > 0 && raw <= 0xFFFFFFFFLL) {
                return static_cast<quint32>(raw);
            }
        }
    }
    return 0;
}

void RemoteTransmitClient::commandFinished(quint32 commandId, const QByteArray& verb,
                                           bool accepted, const QString& reason,
                                           const QList<MirrorUpdate>& values)
{
    // Only the first answer per command counts; the copies' answers are
    // the same answer again.
    const auto pending = m_pending.constFind(commandId);
    if (pending == m_pending.cend() || pending->verb != verb) {
        return;
    }
    if (verb == "ps3.twoTone") {
        const QString phase = utf8Value(values, "phase");
        if (accepted && (phase == QLatin1String("pending") || phase == QLatin1String("accepted"))) {
            // PS actions can answer before completing. An off stays fenced
            // until its terminal result; that result must still find its ID.
            return;
        }
        accepted = accepted && phase == QLatin1String("completed");
    }
    const Pending command = pending.value();
    const Kind kind = command.kind;
    m_pending.erase(pending);
    if (command.releaseIntent) {
        --m_pendingReleases;
        // TX rulings (item 1): the Core took the release; a `transmitting`
        // still on its way from the key arrives within the grace.
        if (accepted && (m_screenReleasePending || m_tuneReleasePending)) {
            m_releaseGraceTimer.start();
        }
        if (!accepted) {
            m_releaseFailureSticky = true;
            // TX rulings review (I-1): a refused release stopped nothing;
            // the next press is the unkey again.
            forgetReleases();
            m_releaseFailureNotified = true;  // The Core's refusal is emitted below.
        }
        // Acceptance proves only this off reached the primary in order.
        // Another unresolved off may concern a different transmit mode.
    }
    const QString code = utf8Value(values, "refusalCode");
    const QString fix = utf8Value(values, "refusalFix");
    const QString shown = reason.isEmpty()
        ? QStringLiteral("The Core refused the request without giving a reason.")
        : reason;
    qCInfo(lcRemoteTransmit).noquote() << "Core answered" << QString::fromUtf8(verb) << commandId
                                       << (accepted ? "accepted" : "refused:") << reason;

    switch (kind) {
    case Kind::CwRelease:
        // Its answer starts nothing and must not settle an answer still due.
        if (!accepted && command.cwGeneration == m_cwGeneration) {
            emit cwRefused(shown, code, fix);
        }
        return;
    case Kind::Cw:
        if (command.cwGeneration != m_cwGeneration) { return; }
        if (accepted && m_cwPending) {
            quint32 epoch = 0;
            bool active = false;
            for (const MirrorUpdate& value : values) {
                if (value.name == "cwEpoch" && value.kind == MirrorWireKind::Int64) {
                    const qint64 wire = value.value.toLongLong();
                    if (wire > 0 && wire <= std::numeric_limits<quint32>::max()) { epoch = quint32(wire); }
                } else if (value.name == "cwActive" && value.kind == MirrorWireKind::Bool) {
                    active = value.value.toBool();
                }
            }
            if (epoch != 0 && active && epoch > m_cwRetiredEpoch) {
                m_cwEpoch = std::max(m_cwEpoch, epoch);
                m_cwPending = false;
                m_cwEndedWhilePending = false;
                refreshKeepalive();
                keepaliveTick();
            } else {
                settleUnstartedCw(command.cwOwnerBefore);
            }
        }
        if (!accepted) {
            const QPointer<RemoteTransmitClient> self(this);
            settleUnstartedCw(command.cwOwnerBefore);
            if (!self) { return; }
            emit cwRefused(shown, code, fix);
        }
        return;
    case Kind::MicSource: {
        m_micSourcePending = false;
        const bool valid = values.size() == 1 && values.first().ordinal == 0
            && values.first().name == "source" && values.first().kind == MirrorWireKind::Utf8
            && remoteMicSourceFromName(values.first().value.toString()) == m_requestedMicSource;
        m_micSourceSettled = accepted && valid;
        if (m_micSourceSettled) {
            m_acceptedMicSource = m_requestedMicSource;
            m_micSourceReason.clear();
        } else {
            m_micSourceReason = accepted
                ? QStringLiteral("The Core did not confirm the microphone source. Choose the input again.")
                : shown;
        }
        emit micSourceChanged(m_acceptedMicSource, m_micSourceSettled, m_micSourceReason);
        return;
    }
    case Kind::ScreenKey:
        if (m_screen.phase != Phase::Waiting || m_screen.commandId != commandId) {
            // Released before the answer: the release already went.
            // TX rulings (item 1): a key the Core refused never transmitted,
            // so nothing of it is left to stop.
            if (!accepted && m_screen.phase == Phase::Idle) {
                m_screenReleasePending = false;
            }
            return;
        }
        if (accepted) {
            m_screen.phase = Phase::On;
            m_screen.epoch = epochOf(values);
            // The Core may already say it transmits (its answer and its
            // state travel separately).
            m_screen.sawTransmitting = m_coreTransmitting;
        } else {
            m_screen = Key{};
            emit refused(shown, code, fix);
        }
        publish();
        return;
    case Kind::ProgramKey: {
        if (m_program.phase != Phase::Waiting || m_program.commandId != commandId) {
            return;
        }
        Answer answer;
        answer.accepted = accepted;
        answer.reason = accepted ? QString() : shown;
        answer.code = code;
        answer.fix = fix;
        if (accepted) {
            m_program.phase = Phase::On;
            m_program.epoch = epochOf(values);
            m_program.sawTransmitting = m_coreTransmitting;
            answer.epoch = m_program.epoch;
        } else {
            m_program = Key{};
        }
        auto reply = std::exchange(m_programAnswer, {});
        const QPointer<RemoteTransmitClient> self(this);
        publish();
        if (reply && self) {
            reply(answer);
        }
        return;
    }
    case Kind::Tune:
        if (!command.releaseIntent && !accepted && m_tuneAsked) {
            m_tuneAsked = false;
            refreshKeepalive();
        }
        if (!command.releaseIntent && !accepted) {
            m_tuneReleasePending = false;
        }
        [[fallthrough]];
    case Kind::Release:
    case Kind::TwoTone:
        if (kind == Kind::TwoTone && !command.releaseIntent && !accepted && m_twoToneAsked
            && commandId == m_twoToneCommandId) {
            m_twoToneAsked = false;
            m_twoToneCommandId = 0;
            refreshKeepalive();
        }
        // PS reports its own phase/result to the operator; only its intent
        // and release fence belong here, not a second refusal notification.
        if (!accepted && verb != "ps3.twoTone") {
            emit refused(shown, code, fix);
        }
        return;
    }
}

void RemoteTransmitClient::setCoreTransmitting(bool on)
{
    m_coreTransmitting = on;
    if (!on) {
        // The Core stopped transmitting: a TUNE or two-tone this window
        // asked for is over too.
        m_tuneAsked = false;
        m_twoToneAsked = false;
        // TX rulings (item 1): and a key let go has stopped.
        forgetReleases();
    }
    bool ended = false;
    for (Key* key : {&m_screen, &m_program}) {
        if (key->phase != Phase::On) {
            continue;
        }
        if (on) {
            key->sawTransmitting = true;
        } else if (key->sawTransmitting) {
            // The Core ended the key on its own (a safety stop, a take):
            // the next press is a new command.
            m_coreEndedEpoch = key->epoch;
            *key = Key{};
            ended = true;
        }
    }
    if (ended) {
        qCInfo(lcRemoteTransmit) << "The Core ended this window's key";
        publish();
    }
    refreshKeepalive();
}

void RemoteTransmitClient::coreStopped(quint32 stopSerial, bool coreKeyed, quint32 stopEpoch,
                                       const QString& reason)
{
    if (stopSerial == m_coreStopSerial) {
        return;
    }
    m_coreStopSerial = stopSerial;
    // TX rulings (item 1): a stop while the Core reads not transmitting
    // ends a release waiting to be confirmed (a key that never reached
    // `transmitting`). While it still reads true the tail runs on, and
    // the release waits for its false.
    if (!m_coreTransmitting) {
        forgetReleases();
    }
    bool ended = false;
    for (Key* key : {&m_screen, &m_program}) {
        if (key->phase != Phase::On) {
            continue;
        }
        // Fix wave 2 (the M7 race): the stop names the key it ended; a key
        // of this window's pressed after it (a newer epoch, answered
        // before the stop reached here) goes on. Without the epochs, a key
        // on at the Core by now is not this stop's.
        const bool stopped = stopEpoch != 0 && key->epoch != 0 ? key->epoch <= stopEpoch
                                                               : !coreKeyed;
        if (stopped) {
            *key = Key{};
            ended = true;
        }
    }
    if (ended) {
        m_tuneAsked = false;
        m_twoToneAsked = false;
        qCInfo(lcRemoteTransmit) << "The Core stopped this window's key";
        publish();
        refreshKeepalive();
    }
    // The same key may have been ended just before by `transmitting`.
    const bool wasThisKey = stopEpoch != 0 && stopEpoch == std::exchange(m_coreEndedEpoch, 0);
    if (!reason.isEmpty() && (ended || wasThisKey)) {
        emit refused(reason, QString(), QString());
    }
}

bool RemoteTransmitClient::micKeyDown() const
{
    return m_screen.phase != Phase::Idle || m_program.phase != Phase::Idle;
}

bool RemoteTransmitClient::holdsTransmit() const
{
    return m_screen.phase == Phase::On || m_program.phase == Phase::On;
}

bool RemoteTransmitClient::programAudioKey() const
{
    return m_program.phase != Phase::Idle && m_program.programAudio;
}

void RemoteTransmitClient::reset()
{
    m_screen = Key{};
    m_program = Key{};
    m_tuneAsked = false;
    m_twoToneAsked = false;
    m_twoToneCommandId = 0;
    forgetReleases();
    m_pending.clear();
    m_pendingReleases = 0;
    m_releaseDispatches = 0;
    m_releaseFailureSticky = false;
    m_releaseFailureNotified = false;
    const quint64 generation = ++m_sessionGeneration;
    m_micSourceAvailable = false;
    m_micSourcePending = false;
    m_micSourceSettled = true;
    m_acceptedMicSource = RemoteMicSource::ClientAudio;
    m_requestedMicSource = RemoteMicSource::ClientAudio;
    m_micSourceReason.clear();
    const QPointer<RemoteTransmitClient> sourceSelf(this);
    emit micSourceChanged(m_acceptedMicSource, true, {});
    if (!sourceSelf || m_sessionGeneration != generation) { return; }
    auto reply = std::exchange(m_programAnswer, {});
    const QPointer<RemoteTransmitClient> self(this);
    publish();
    if (reply && self) {
        Answer answer;
        answer.reason = QString::fromLatin1(kNoLinkReason);
        reply(answer);
    }
}

void RemoteTransmitClient::publish()
{
    const QPointer<RemoteTransmitClient> self(this);
    const bool screenDown = screenKeyDown();
    if (screenDown != m_publishedScreenDown) {
        m_publishedScreenDown = screenDown;
        emit screenKeyDownChanged(screenDown);
        if (!self) { return; }
    }
    const bool down = micKeyDown();
    if (down != m_publishedKeyDown) {
        m_publishedKeyDown = down;
        emit micKeyDownChanged(down);
        if (!self) { return; }
    }
    const bool programAudio = programAudioKey();
    if (programAudio != m_publishedProgramAudio) {
        m_publishedProgramAudio = programAudio;
        emit programAudioKeyChanged(programAudio);
        if (!self) { return; }
    }
    const bool holds = holdsTransmit();
    if (holds != m_publishedHolds) {
        m_publishedHolds = holds;
        emit holdsTransmitChanged(holds);
        if (!self) { return; }
    }
    refreshKeepalive();
}

} // namespace NereusSDR
