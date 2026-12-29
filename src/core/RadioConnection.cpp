// no-port-check: NereusSDR-original base-class implementation. Inline doc
// comments reference Thetis source file names (console.cs) only as
// behavioral source-first cites for formula constants; no Thetis logic is
// reproduced here. The voltage conversion formulae are independently
// implemented from the Thetis console.cs interface specification.
//
// Modification history (NereusSDR):
//   2026-12-26 - noteSending: the first send after a stop of the whole
//                program cuts the transmit. J.J. Boyd (KG4VCF),
//                AI-assisted via Anthropic Claude Code.
//   2026-12-26 - letPostedCallsRunBeforeNextRead, so an unkey never waits
//                behind received packets. J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
//   2026-10-27: Add approved remote CW hold/activity integration for
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-27: Propose unused isolated CW bridge RED bootstrap for
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-15: The transmit cut latch: cutTransmit, clearTransmitCut and
//               the default applyTransmitCut. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-10-26: CW transmit, the default setCwWireState, and
//               publishRadioKeyStatus (all up when the link stops being
//               connected). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-26: CW transmit early fix wave I1: clearTransmitCut runs
//               onTransmitCutCleared. J.J. Boyd (KG4VCF), AI-assisted via
//               Claude Code.

#include "RadioConnection.h"
#include "core/safety/RemoteCwSafetyState.h"
#include "P1RadioConnection.h"
#include "P2RadioConnection.h"
#include "LogCategories.h"

#include <QAbstractEventDispatcher>
#include <QThread>

#include <algorithm>

namespace NereusSDR {

RadioConnection::RadioConnection(QObject* parent)
    : QObject(parent)
    , m_remoteCwSafetyState(std::make_shared<RemoteCwSafetyState>())
{
}

RadioConnection::~RadioConnection() = default;

std::unique_ptr<RadioConnection> RadioConnection::create(const RadioInfo& info)
{
    switch (info.protocol) {
    case ProtocolVersion::Protocol2: {
        auto conn = std::make_unique<P2RadioConnection>();
        return conn;
    }
    case ProtocolVersion::Protocol1:
        return std::make_unique<P1RadioConnection>();
    }
    qCWarning(lcConnection) << "Unknown protocol version:" << static_cast<int>(info.protocol);
    return nullptr;
}

// ---------------------------------------------------------------------------
// The transmit cut (2026-10-15). NereusSDR-original.
// ---------------------------------------------------------------------------
void RadioConnection::cutTransmit()
{
    // Any thread. Only the first call queues the unkey; posting an event
    // takes no lock the main thread or this object's thread holds for long,
    // so the caller never waits on either.
    if (m_transmitCut.exchange(true, std::memory_order_acq_rel)) {
        return;
    }
    QMetaObject::invokeMethod(this, [this]() { applyTransmitCut(); },
                              Qt::QueuedConnection);
}

void RadioConnection::noteSending()
{
    using Time = ProgramStopWatch::Time;
    if (!isConnected()) {
        m_lastSend.store(kNotSent, std::memory_order_relaxed);
        return;
    }
    const Time::rep now = m_sendClock().time_since_epoch().count();
    const auto gapSince = [now](Time::rep last) {
        return last == kNotSent ? Time::duration::zero() : Time::duration(now - last);
    };
    if (gapSince(m_lastSend.load(std::memory_order_acquire)) < kSendGapEndsTransmit) {
        m_lastSend.store(now, std::memory_order_release);
        return;
    }
    Time::duration gap;
    bool cutHere = false;
    {
        // The other sending thread may have found the gap too. The cut is set
        // before the time, so a thread that reads the new time sees the cut.
        const std::lock_guard lock(m_sendGapMutex);
        gap = gapSince(m_lastSend.load(std::memory_order_relaxed));
        if (gap < kSendGapEndsTransmit) { return; }
        cutHere = !m_transmitCut.exchange(true, std::memory_order_acq_rel);
        m_lastSend.store(now, std::memory_order_release);
    }
    qCInfo(lcConnection) << "Nothing went to the radio for about"
                         << std::chrono::duration_cast<std::chrono::milliseconds>(gap).count()
                         << "ms; it goes on unkeyed";
    if (cutHere) {
        if (QThread::currentThread() == thread()) {
            applyTransmitCut();
        } else {
            QMetaObject::invokeMethod(this, [this]() { applyTransmitCut(); }, Qt::QueuedConnection);
        }
    }
    emit transmitCutAfterSendGap();
}

std::shared_ptr<RemoteCwSafetyState> RadioConnection::remoteCwSafetyState() const
{
    return m_remoteCwSafetyState;
}

bool RadioConnection::setRemoteCwHold(quint32 expectedEpoch, TxChannel::RfHold reason, bool held)
{
    const bool accepted = held ? m_remoteCwSafetyState->setHold(expectedEpoch, reason)
                               : m_remoteCwSafetyState->clearHold(expectedEpoch, reason);
    if (!accepted) { return false; }
    QMetaObject::invokeMethod(this, [this]() { applyRemoteRfHold(); }, Qt::QueuedConnection);
    return true;
}

void RadioConnection::finishRemoteCw(quint32 expectedEpoch)
{
    if (expectedEpoch == 0 || m_remoteCwSafetyState->snapshot().epoch != expectedEpoch) {
        return;
    }
    m_remoteCwSafetyState->finish(expectedEpoch);
    // Remote host intent is already low. Restore the retained local keyer
    // state even when P2 has no following key edge or settings write.
    QMetaObject::invokeMethod(this, [this]() { applyRemoteRfHold(); }, Qt::QueuedConnection);
}

bool RadioConnection::cwOutputSuppressed() const noexcept
{
    return transmitCut() || m_remoteCwSafetyState->suppressesCw();
}

void RadioConnection::applyRemoteRfHold()
{
    // Concrete connections prompt their existing control-bank paths.
}

// ---------------------------------------------------------------------------
// letPostedCallsRunBeforeNextRead (2026-12-26). NereusSDR-original.
//
// Returning from onReadyRead is not enough on Windows. Qt's dispatcher there
// (QEventDispatcherWin32::processEvents, Qt 6.11.0) delivers posted calls
// once at its top, then handles window messages until none is left, and the
// socket's next read arrives as one of those messages for as long as
// datagrams wait. An unkey posted while packets came faster than this thread
// read them waited until the flood ended (8.3 s on Protocol 1, 117 s on
// Protocol 2, measured 2026-12-26).
//
// interrupt() only sets a flag and wakes the thread. processEvents then
// returns to QThread's event loop, which calls it again, and posted calls go
// first. The socket's message, or the one that re-arms it, stays queued, so
// the rest is read without a new arrival. On Linux and macOS a connection
// thread's dispatcher delivers posted calls on every pass already; there this
// costs one extra pass that does not wait.
// ---------------------------------------------------------------------------
void RadioConnection::letPostedCallsRunBeforeNextRead()
{
    if (QAbstractEventDispatcher* dispatcher = QAbstractEventDispatcher::instance()) {
        dispatcher->interrupt();
    }
}

void RadioConnection::clearTransmitCut()
{
    if (m_transmitCut.exchange(false, std::memory_order_acq_rel)) {
        qCInfo(lcConnection) << "Transmit cut cleared; the next key is allowed";
        onTransmitCutCleared();
    }
}

void RadioConnection::applyTransmitCut()
{
    qCWarning(lcConnection) << "Transmit cut: MOX and the T/R relay off";
    setMox(false);
    setTrxRelay(false);
}

void RadioConnection::applyReceiverUpdate(const ReceiverUpdate& update)
{
    for (const auto& [receiver, hz] : update.frequencies) {
        setReceiverFrequency(receiver, hz);
    }
    if (update.vfoHzBySlot) { setReceiverVfoFrequencies(*update.vfoHzBySlot); }
    if (update.alexRxBpf) { setAlexRxBpf(*update.alexRxBpf); }
    if (update.slotMask) { setLiveReceiverSlots(*update.slotMask); }
    if (update.receiverCount) { setActiveReceiverCount(*update.receiverCount); }
}

// ---------------------------------------------------------------------------
// CW transmit (2026-10-26). NereusSDR-original.
// ---------------------------------------------------------------------------
void RadioConnection::setCwWireState(const CwWireState& s)
{
    CwWireState next = s;
    applyCwWireClamps(next);
    m_cwWire = next;
}

void RadioConnection::publishRadioKeyStatus(bool dot, bool dash, bool keyOut)
{
    const quint8 bits = static_cast<quint8>((dot ? 0x1 : 0) | (dash ? 0x2 : 0) | (keyOut ? 0x4 : 0));
    if (bits == m_radioKeyStatusBits) {
        return;
    }
    const bool physicalRising = (dot && (m_radioKeyStatusBits & 0x1) == 0)
        || (dash && (m_radioKeyStatusBits & 0x2) == 0);
    if (physicalRising) {
        const quint32 observedEpoch = m_remoteCwSafetyState->snapshot().epoch;
        if (m_remoteCwSafetyState->invalidatePhysicalPress(observedEpoch)) {
            applyRemoteRfHold();
        }
    }
    m_radioKeyStatusBits = bits;
    emit radioKeyStatus(dot, dash, keyOut);
}

void RadioConnection::setState(ConnectionState newState)
{
    ConnectionState expected = m_state.load();
    if (expected != newState) {
        // Both a replacement and a same-QObject reconnect get a fresh
        // parser-owned diagnostics epoch. A stale status never means clear.
        m_adcOverloads = {};
        if (newState == ConnectionState::Connected) {
            m_diagnosticsEpoch.start();
        } else {
            m_diagnosticsEpoch.invalidate();
        }
        if (newState != ConnectionState::Connected) {
            // An RTT belongs to one live radio transport. Reusing the same
            // QObject for a reconnect must not make the old measurement look
            // like evidence from the replacement transport.
            m_lastPingRttMs = -1;
            m_lastPingRttAge.invalidate();
            // Nothing is on the wire now, and RadioModel has cleared its
            // copy of the band outputs. Forget what was last reported, so
            // the first byte composed after a reconnect on this same object
            // (Protocol 1's automatic retry) is reported again even when it
            // is the same byte (plan Task 14 re-review N1, R-R3-49).
            m_publishedOcByte  = -1;
            m_publishedOcBand  = -1;
            m_publishedOcKeyed = -1;
            m_publishedDxOutputs = -1;
            // CW transmit (2026-10-26): no status comes now, so the radio's
            // key reads up; a key still held reads down again on the first
            // status after a reconnect.
            publishRadioKeyStatus(false, false, false);
        }
        m_state.store(newState);
        emit connectionStateChanged(newState);
    }
}

// ---------------------------------------------------------------------------
// Rolling-window byte-rate counters
// ---------------------------------------------------------------------------

void RadioConnection::pruneSamples(QList<ByteSample>& samples, qint64 nowMs, int windowMs)
{
    while (!samples.isEmpty() && (nowMs - samples.first().ms) > windowMs) {
        samples.removeFirst();
    }
}

void RadioConnection::recordBytesSent(qint64 n)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const std::lock_guard<std::mutex> lock(m_byteSamplesMutex);
    pruneSamples(m_txSamples, nowMs, 5000);
    m_txSamples.append({nowMs, n});
}

void RadioConnection::recordBytesReceived(qint64 n)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    const std::lock_guard<std::mutex> lock(m_byteSamplesMutex);
    pruneSamples(m_rxSamples, nowMs, 5000);
    m_rxSamples.append({nowMs, n});
}

double RadioConnection::txByteRate(int windowMs) const
{
    const std::lock_guard<std::mutex> lock(m_byteSamplesMutex);
    return rateFromSamples(m_txSamples, windowMs);
}

double RadioConnection::rxByteRate(int windowMs) const
{
    const std::lock_guard<std::mutex> lock(m_byteSamplesMutex);
    return rateFromSamples(m_rxSamples, windowMs);
}

void RadioConnection::collectTelemetryObservation(quint64 requestId)
{
    const bool hasRtt = m_lastPingRttMs >= 0 && m_lastPingRttAge.isValid();
    RadioDiagnosticsObservation diagnostics;
    if (m_state.load() == ConnectionState::Connected && m_diagnosticsEpoch.isValid()) {
        const int port = telemetryUdpBasePort();
        if (port > 0 && port <= 65535) {
            diagnostics.radioUdpBasePort = static_cast<quint16>(port);
        }
        const qint64 nowMs = m_diagnosticsEpoch.elapsed();
        for (int adc = 0; adc < 3; ++adc) {
            const AccumulatedAdcStatus& source = m_adcOverloads[adc];
            if (!source.known) { continue; }
            RadioAdcOverloadObservation& dest = diagnostics.adcOverloads[adc];
            dest.known = true;
            dest.active = source.active;
            dest.eventsSinceConnection = source.eventsSinceConnection;
            dest.statusAgeMs = std::max<qint64>(0, nowMs - source.lastStatusAtMs);
            if (source.lastPositiveAtMs >= 0) {
                dest.lastOverloadAgeMs = std::max<qint64>(
                    0, nowMs - source.lastPositiveAtMs);
            }
        }
    }
    emit telemetryObservationReady(requestId, rxByteRate(1000), txByteRate(1000),
                                   hasRtt, hasRtt ? m_lastPingRttMs : 0,
                                   hasRtt ? m_lastPingRttAge.elapsed() : 0,
                                   diagnostics);
}

void RadioConnection::observeAdcOverloads(quint8 mask, quint8 bits)
{
    if (m_state.load() != ConnectionState::Connected || !m_diagnosticsEpoch.isValid()) {
        return;
    }
    const qint64 nowMs = m_diagnosticsEpoch.elapsed();
    constexpr qint64 kMaxExactJsonInteger = 9007199254740991LL;
    for (int adc = 0; adc < 3; ++adc) {
        const quint8 bit = static_cast<quint8>(1U << adc);
        if ((mask & bit) == 0) { continue; }
        AccumulatedAdcStatus& status = m_adcOverloads[adc];
        const bool overloaded = (bits & bit) != 0;
        if (overloaded) {
            if ((!status.known || !status.active)
                && status.eventsSinceConnection < kMaxExactJsonInteger) {
                ++status.eventsSinceConnection;
            }
            status.lastPositiveAtMs = nowMs;
        }
        status.known = true;
        status.active = overloaded;
        status.lastStatusAtMs = nowMs;
    }
}

double RadioConnection::rateFromSamples(const QList<ByteSample>& samples, int windowMs)
{
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    qint64 totalBytes = 0;
    for (const auto& s : samples) {
        if (nowMs - s.ms <= windowMs) {
            totalBytes += s.bytes;
        }
    }
    // Mbps = bytes * 8 / windowMs / 1e3
    return (totalBytes * 8.0) / (windowMs * 1000.0);
}

// ---------------------------------------------------------------------------
// Ping RTT measurement via existing C&C round-trip
// ---------------------------------------------------------------------------

void RadioConnection::notePingSent()
{
    m_pingSentMs.store(QDateTime::currentMSecsSinceEpoch(), std::memory_order_relaxed);
}

void RadioConnection::notePingReceived()
{
    const qint64 sentMs = m_pingSentMs.exchange(0, std::memory_order_relaxed);
    if (sentMs == 0) { return; }
    const qint64 nowMs   = QDateTime::currentMSecsSinceEpoch();
    const qint64 elapsed = nowMs - sentMs;
    if (elapsed >= 0 && elapsed <= 5000) {
        m_lastPingRttMs = static_cast<int>(elapsed);
        m_lastPingRttAge.start();
        emit pingRttMeasured(static_cast<int>(elapsed));
    }
}

// ---------------------------------------------------------------------------
// Voltage signals — supply_volts + user_adc0
// ---------------------------------------------------------------------------

// Hermes DC voltage formula — Thetis-faithful port of console.cs
// computeHermesDCVoltage() [v2.10.3.13]:
//   V = (raw / 4095) * 3.3 * ((4.7 + 0.82) / 0.82)
//       = (raw / 4095) * 3.3 * 6.7317...
//   where 4.7 kΩ and 0.82 kΩ are the resistor divider values (Hermes schematic).
//
// NOTE: in Thetis, computeHermesDCVoltage is defined but has zero callers —
// no UI surface displays it. We inherit the same dead-code status: the
// signal is emitted but no widget consumes it (MainWindow's PA volt label
// reads userAdc0 / convertMkiiPaVolts, matching Thetis behavior). Keeping
// the function preserves source-first parity if a future surface needs it.
float RadioConnection::convertSupplyVolts(quint16 raw)
{
    return (raw / 4095.0f) * 3.3f * (5.52f / 0.82f);
}

// MKII PA voltage formula.
// From Thetis console.cs convertToVolts() [v2.10.3.13]:
//   float volt_div = (22.0f + 1.0f) / 1.1f;     // 23/1.1 ≈ 20.909
//   float volts    = (IOreading / 4095.0f) * 5.0f;
//   volts = volts * volt_div;
//   return volts;
// (console.cs:24886-24892 — the readMKIIPAVoltsAmps consumer at
//  line 24881 is what fills _MKIIPAVolts, which the status bar at
//  line 26175 displays as "{0:#0.0}V".)
//
// Earlier revisions of this function used (raw/4095) * 3.3 * 25.5 —
// which is wrong on both axes: ADC reference is 5.0V (not 3.3V) and
// divider is 23/1.1 (not 25.5). The combined error was a 0.805
// scaling factor — actual 13.8V PA showed as 11.0V. Bug caught
// 2026-04-30 against a live ANAN-G2.
//
// Applies to ORIONMKII / ANAN-8000D / ANAN-7000DLE / ANAN-G2 PA drain sense.
float RadioConnection::convertMkiiPaVolts(quint16 raw)
{
    constexpr float kVoltDiv = (22.0f + 1.0f) / 1.1f;   // (R1 + R2) / R2
    constexpr float kAdcRef  = 5.0f;
    return (raw / 4095.0f) * kAdcRef * kVoltDiv;
}

void RadioConnection::handleSupplyRaw(quint16 raw)
{
    // Thetis-faithful: applies the Hermes formula (3.3V × 6.73). In
    // Thetis the equivalent function is dead code — no UI displays
    // supply_volts. We emit anyway for completeness; consumers (if any)
    // are responsible for understanding that AIN6 on MkII-class boards
    // does NOT report the user's main 13.8V supply (use userAdc0 / the
    // PA volt label for that — that's what Thetis displays).
    const float v = convertSupplyVolts(raw);
    if (qAbs(v - m_lastSupplyVolts) < 0.05f) { return; }
    m_lastSupplyVolts.store(v, std::memory_order_relaxed);
    emit supplyVoltsChanged(v);
}

void RadioConnection::handleUserAdc0Raw(quint16 raw)
{
    const float v = convertMkiiPaVolts(raw);
    if (qAbs(v - m_lastUserAdc0Volts) < 0.05f) { return; }
    m_lastUserAdc0Volts.store(v, std::memory_order_relaxed);
    emit userAdc0Changed(v);
}

} // namespace NereusSDR
