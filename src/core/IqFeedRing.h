// =================================================================
// src/core/IqFeedRing.h  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original.
//
// Modification history (NereusSDR):
//   2026-11-30 - The I/Q feed from the connection thread to the DSP thread:
//                 one lock-free ring per stream, woken once per WDSP input
//                 block, and one ring for the external-diversity legs.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================
#pragma once

#include <QtGlobal>

#include <array>
#include <atomic>
#include <climits>
#include <memory>
#include <mutex>
#include <vector>

#include "core/NereusCoreExport.h"

namespace NereusSDR {

// One ring of interleaved I/Q pairs, written by one producer thread (the
// connection thread, inside ReceiverManager::feedIqData) and read by one
// consumer thread (RxDspWorker on the DSP thread).
//
// Shape from Thetis cmbuffs.c:89-121 [v2.10.3.15]: the producer copies each
// packet into the ring and never waits for the reader; the reader is woken
// once a whole input block is held, and takes whole blocks. As in Thetis the
// producer never checks for room: when the reader falls a whole ring behind,
// the oldest input is overwritten. Unlike Thetis the reader notices: the
// producer announces how far it is about to write (claim) before it writes,
// so the reader can tell a block it is copying was overwritten, and drops
// the oldest whole blocks instead of reading torn ones (an overrun, counted
// by the reader). Every slot is a relaxed atomic, so a lapped read is never
// a data race; the bits are copied unchanged.
//
// Each write also leaves a record (where its samples end, the time it was
// written, and for the diversity ring which DDC it came from), so the time a
// batch left ReceiverManager travels with its samples.
class NEREUS_CORE_EXPORT IqFeedRing {
public:
    // Pairs held: 2^19, 4 MB of floats. That is 2.7 s at 192 kHz and
    // 683 ms at 768 kHz, longer than the DSP input delay bound (500 ms,
    // RxDspWorker::kDspInputDelayLimitMs), so up to 768 kHz the bound, not
    // an overrun, is what drops input when processing falls behind. It is
    // 8 blocks of the largest block RxDspWorker accepts (65536 pairs).
    static constexpr qint64 kCapacityPairs = qint64{1} << 19;
    // Write records kept. A 238-pair Protocol 2 packet per record fills the
    // ring with 2203 records; records only run out first for writes under
    // 32 pairs, and then a block's time falls back to the time it is read.
    static constexpr qint64 kRecordCapacity = qint64{1} << 14;
    // The largest single write (RxDspWorker's kMaxSaneSamplesPerBatch).
    static constexpr int kMaxWritePairs = 65536;
    // A wake threshold no ring reaches: the reader wants no wake.
    static constexpr int kNoWake = INT_MAX;

    IqFeedRing();
    ~IqFeedRing();
    IqFeedRing(const IqFeedRing&) = delete;
    IqFeedRing& operator=(const IqFeedRing&) = delete;

    // ── Producer (one thread at a time) ──────────────────────────────────
    // Copies `pairs` interleaved pairs and leaves their record. Never waits.
    void write(const float* interleaved, int pairs, qint64 stampNs,
               int tag = -1, qint64 tagStart = 0) noexcept;
    // After a write: true when the held pairs reach `need` and no wake is
    // pending yet; the caller then posts exactly one wake.
    bool armWakeIfDue(int need) noexcept;
    // The diversity ring's drain boundary (ReceiverManager::beginIqBatch,
    // or before the lowest leg's write outside a drain): where both legs of
    // what is about to be written begin.
    void markBoundary() noexcept;

    // ── Consumer (the DSP thread) ─────────────────────────────────────────
    // First thing a drain does, before it looks at what is held.
    void clearWake() noexcept;

    struct Take {
        int pairs{0};             // pairs copied (0: nothing to take)
        qint64 stampNs{0};        // the write time of the last pair (0: unknown)
        qint64 overrunPairs{0};   // oldest pairs dropped because they were overwritten
    };
    // Block reads (stream rings): exactly `want` pairs into `out`
    // (interleaved), the oldest held, or nothing. Never returns pairs written
    // before the last flush mark together with pairs written after it: a
    // partial block older than the mark is dropped, as a flushed accumulator
    // was. An overrun drops whole blocks of `want`.
    Take take(float* out, int want) noexcept;

    struct Record {
        int pairs{0};             // 0: nothing to take
        qint64 stampNs{0};
        int tag{-1};
        qint64 tagStart{0};       // the tag's own position of the first pair
    };
    // Record reads (the diversity ring): the next whole write, at most
    // `maxPairs` pairs, into `out`. Writes that were overwritten, or come
    // before a flush mark or the boundary skipped to, are passed over; the
    // reader tells what it missed from tagStart.
    Record takeRecord(float* out, int maxPairs) noexcept;
    // Moves the read position on to `position` (a drain boundary), never
    // back.
    void skipTo(qint64 position) noexcept;
    // Drops everything written before the last flush mark.
    void dropBeforeMark() noexcept;

    // ── Control (any thread) ─────────────────────────────────────────────
    // A soft flush (the stream gate shutting): the partial block written so
    // far is to be dropped; whole blocks before it are still taken, as the
    // batches already queued to the worker were processed. Also forgets a
    // pending wake.
    void markFlush() noexcept;
    // A hard flush (a reset, a new worker): everything written so far is to
    // be dropped, whole blocks too, and a pending wake is forgotten: a wake
    // posted to a worker that is gone would otherwise keep every later wake
    // from being posted.
    void markHardFlush() noexcept;
    // The wake threshold in pairs; 0 means the feed's default block.
    void setWakeNeed(int pairs) noexcept { m_wakeNeed.store(pairs, std::memory_order_seq_cst); }
    int wakeNeed() const noexcept { return m_wakeNeed.load(std::memory_order_seq_cst); }
    // Pairs written and not yet read (or dropped).
    qint64 heldPairs() const noexcept;
    // The reader's position and the latest drain boundary, in pairs.
    qint64 readPosition() const noexcept { return m_read.load(std::memory_order_seq_cst); }
    qint64 boundaryPosition() const noexcept { return m_boundary.load(std::memory_order_acquire); }

private:
    qint64 stampFor(qint64 endPos) noexcept;
    qint64 effectiveMark() const noexcept;

    std::unique_ptr<std::atomic<float>[]> m_data;
    std::unique_ptr<std::atomic<qint64>[]> m_recStart;
    std::unique_ptr<std::atomic<qint64>[]> m_recEnd;
    std::unique_ptr<std::atomic<qint64>[]> m_recStamp;
    std::unique_ptr<std::atomic<qint64>[]> m_recTag;
    std::unique_ptr<std::atomic<qint64>[]> m_recTagStart;

    // Producer-written.
    alignas(64) std::atomic<qint64> m_claim{0};      // positions being written up to
    std::atomic<qint64> m_commit{0};                 // positions written up to
    std::atomic<qint64> m_recClaim{0};
    std::atomic<qint64> m_recCommit{0};
    std::atomic<qint64> m_boundary{0};
    // Written by markFlush / markHardFlush (any thread).
    std::atomic<qint64> m_mark{0};
    std::atomic<qint64> m_hardMark{0};
    // Consumer-written.
    alignas(64) std::atomic<qint64> m_read{0};
    qint64 m_recRead{0};
    // Shared.
    std::atomic<bool> m_wakePending{false};
    std::atomic<int> m_wakeNeed{0};
};

// The rings of one ReceiverManager: one per logical stream (filled in
// feedIqData after the hardware-to-logical mapping) and one for the
// external-diversity legs (each hardware DDC set by
// setExternalDiversityActive, tagged with its DDC, in arrival order).
//
// Rings are made on the control path (createReceiver,
// setExternalDiversityActive) and kept until the feed goes, so the producer
// never allocates and a ring pointer it loaded stays valid.
class NEREUS_CORE_EXPORT IqFeed {
public:
    static constexpr int kMaxStreams = 32;
    static constexpr int kMaxDdcs = 32;

    IqFeed();
    ~IqFeed();
    IqFeed(const IqFeed&) = delete;
    IqFeed& operator=(const IqFeed&) = delete;

    void ensureStream(int streamIndex);
    void ensureDiversity();
    IqFeedRing* streamRing(int streamIndex) const noexcept;
    IqFeedRing* diversityRing() const noexcept
    {
        return m_diversity.load(std::memory_order_acquire);
    }

    // ── Producer ──────────────────────────────────────────────────────────
    // Each returns true when the caller must post the ring's wake.
    bool writeStream(int streamIndex, const float* interleaved, int pairs,
                     qint64 stampNs) noexcept;
    // `startsBoundary`: outside a socket drain, this write starts a new set
    // of legs (it is the lowest DDC diversity reads), so the legs pair from
    // here; inside a drain the boundary is the drain's start
    // (markDiversityBoundary).
    bool writeDiversity(int ddc, const float* interleaved, int pairs,
                        qint64 stampNs, bool startsBoundary) noexcept;
    void markDiversityBoundary() noexcept;

    // ── Control ───────────────────────────────────────────────────────────
    // The stream gate (Thetis cmbuffs.c's accept gate, the same shape): while
    // closed, stream writes are refused. close returns once no stream write
    // is in flight, with every stream ring marked flushed, so nothing written
    // before it can reach the DSP after the next open. It waits on the
    // producer's copy of one packet, never the other way round. The
    // diversity ring has no gate.
    void closeStreams();
    void openStreams();
    bool streamsOpen() const noexcept { return m_streamsOpen.load(std::memory_order_seq_cst); }
    // Every ring, streams and diversity, hard flushed (markHardFlush).
    void flushAll();

    // The stream wake threshold when a ring has none of its own
    // (RxDspWorker::setBufferSizes).
    void setDefaultBlockPairs(int pairs) noexcept
    {
        m_defaultBlockPairs.store(pairs, std::memory_order_seq_cst);
    }
    int defaultBlockPairs() const noexcept
    {
        return m_defaultBlockPairs.load(std::memory_order_seq_cst);
    }

private:
    std::array<std::atomic<IqFeedRing*>, kMaxStreams> m_streams{};
    std::atomic<IqFeedRing*> m_diversity{nullptr};
    std::vector<std::unique_ptr<IqFeedRing>> m_owned;
    std::mutex m_ensureMutex;   // control path only
    std::atomic<bool> m_streamsOpen{true};
    std::atomic<int> m_streamWritesInFlight{0};
    std::atomic<int> m_defaultBlockPairs{1024};
    // Pairs written per DDC to the diversity ring. Producer only.
    std::array<qint64, kMaxDdcs> m_ddcWritten{};
};

} // namespace NereusSDR
