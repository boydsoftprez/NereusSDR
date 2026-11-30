#pragma once
// =================================================================
// src/core/spectrum/SpectrumFeedHold.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original.
//
// The desktop spectrum's I/Q feed, held into blocks (I/Q handoff plan
// Task 3). Each stream's samples are joined, in order, on the connection
// thread and handed to the spectrum thread once per block of about
// kSpectrumFeedHoldNs at the stream's rate, through that stream's own
// SpectrumFeedStream. Only the engine that owns the stream is connected to
// it, so the spectrum thread wakes once per stream per block, not once per
// engine per stream per packet.
//
// A held block goes out early, before anything that must follow the
// samples already received: a sequence gap (flushBeforeGap), a change of
// the AUTO acquisition epoch (the next append), a new rate (setStreamRate),
// the stream stopping (flushStream) and the connection going (flushAll).
// A stream whose rate is not known yet is passed through packet by packet.
//
// Shape from Thetis cmbuffs.c:89-121 [v2.10.3.15]: Inbound copies each
// packet into a ring and wakes its reader once a full block is queued.
// NereusSDR's block is time, not an FFT size, and no code is copied.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-30 - New: the spectrum feed held into blocks per stream (I/Q
//                handoff plan Task 3). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/NereusCoreExport.h"

#include <QHash>
#include <QList>
#include <QMutex>
#include <QObject>
#include <QVector>

namespace NereusSDR {

/// How much of a stream's I/Q is held before it goes to the spectrum
/// thread: 4 ms of samples at the stream's rate.
inline constexpr qint64 kSpectrumFeedHoldNs = 4'000'000;

/// One stream's held I/Q, as it leaves the hold. Connect the engine that
/// owns the stream to iqBlock with the engine as context (a queued
/// delivery onto its thread). The signal is emitted with the hold's lock
/// held, so a direct connection must not call back into the hold.
class NEREUS_CORE_EXPORT SpectrumFeedStream final : public QObject {
    Q_OBJECT
public:
    explicit SpectrumFeedStream(int streamIndex, QObject* parent = nullptr)
        : QObject(parent), m_streamIndex(streamIndex) {}
    int streamIndex() const { return m_streamIndex; }

signals:
    /// Interleaved I/Q of one or more packets of this stream, in order,
    /// all with one AUTO acquisition epoch.
    void iqBlock(const QVector<float>& samples, quint64 epoch);

private:
    const int m_streamIndex;
};

class NEREUS_CORE_EXPORT SpectrumFeedHold final : public QObject {
    Q_OBJECT
public:
    explicit SpectrumFeedHold(QObject* parent = nullptr);

    /// The feed for a stream, made the first time it is asked for. Lives
    /// as long as the hold. Until it exists, the stream's samples are not
    /// held (nothing listens). The hold's own thread (the main thread), so
    /// the feed can be its child.
    SpectrumFeedStream* feedForStream(int streamIndex);

    /// The connection thread: one packet of a stream's I/Q. Bit-identical
    /// samples leave in the same order, in blocks.
    void append(int streamIndex, const QVector<float>& samples, quint64 epoch);

    /// The stream's rate. A change sends what is held first. 0 or less:
    /// not known, so the stream passes through unheld. Any thread.
    void setStreamRate(int streamIndex, double rateHz);
    /// Every stream the hold knows (a feed or a rate). Any thread.
    QList<int> streams() const;

    /// Sends what a stream holds now (a stopped stream). Any thread.
    void flushStream(int streamIndex);
    /// Sends what every stream holds now (the connection went). Any thread.
    void flushAll();
    /// A sequence gap on a stream (-1: every stream): sends what is held
    /// before the gap goes out, so the gap lands between the samples
    /// before and after it.
    void flushBeforeGap(int streamIndex);

    /// Floats (2 per sample pair) a full block of this stream holds; 0
    /// when the rate is not known.
    int blockFloatsForStream(int streamIndex) const;
    /// Floats a stream holds now. For tests.
    int heldFloatsForTest(int streamIndex) const;

private:
    struct Entry {
        SpectrumFeedStream* feed{nullptr};
        double rateHz{0.0};
        int blockFloats{0};
        QVector<float> held;
        quint64 heldEpoch{0};
    };

    // m_mutex held.
    void sendHeldLocked(Entry& entry);

    mutable QMutex m_mutex;
    QHash<int, Entry> m_entries;
};

}  // namespace NereusSDR
