// =================================================================
// src/core/IqFeedRing.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original.
//
// Modification history (NereusSDR):
//   2026-11-30 - The I/Q feed from the connection thread to the DSP thread
//                 (see IqFeedRing.h). J.J. Boyd (KG4VCF), AI-assisted via
//                 Anthropic Claude Code.
// =================================================================

#include "core/IqFeedRing.h"

#include "core/LogCategories.h"

#include <algorithm>
#include <thread>

namespace NereusSDR {

namespace {

static_assert(std::atomic<float>::is_always_lock_free,
              "the I/Q feed copies samples through lock-free atomics");

constexpr qint64 kPairMask = IqFeedRing::kCapacityPairs - 1;
constexpr qint64 kRecordMask = IqFeedRing::kRecordCapacity - 1;

} // namespace

IqFeedRing::IqFeedRing()
    : m_data(std::make_unique<std::atomic<float>[]>(size_t(2 * kCapacityPairs)))
    , m_recStart(std::make_unique<std::atomic<qint64>[]>(size_t(kRecordCapacity)))
    , m_recEnd(std::make_unique<std::atomic<qint64>[]>(size_t(kRecordCapacity)))
    , m_recStamp(std::make_unique<std::atomic<qint64>[]>(size_t(kRecordCapacity)))
    , m_recTag(std::make_unique<std::atomic<qint64>[]>(size_t(kRecordCapacity)))
    , m_recTagStart(std::make_unique<std::atomic<qint64>[]>(size_t(kRecordCapacity)))
{
}

IqFeedRing::~IqFeedRing() = default;

// Shape from Thetis cmbuffs.c:89-121 [v2.10.3.15]: copy the packet in at the
// write index and move the index on; never wait for the reader. What is
// added here is the claim, stored before any slot is written, so the reader
// can tell when the writer has lapped a block it is reading.
void IqFeedRing::write(const float* interleaved, int pairs, qint64 stampNs,
                       int tag, qint64 tagStart) noexcept
{
    if (interleaved == nullptr || pairs <= 0 || pairs > kMaxWritePairs) {
        return;
    }
    const qint64 start = m_commit.load(std::memory_order_relaxed);
    const qint64 end = start + pairs;
    const qint64 record = m_recCommit.load(std::memory_order_relaxed);
    m_claim.store(end, std::memory_order_relaxed);
    m_recClaim.store(record + 1, std::memory_order_relaxed);
    // The claims are visible before any slot they cover is overwritten.
    std::atomic_thread_fence(std::memory_order_release);
    for (int k = 0; k < pairs; ++k) {
        const qint64 slot = (start + k) & kPairMask;
        m_data[size_t(2 * slot)].store(interleaved[2 * k], std::memory_order_relaxed);
        m_data[size_t(2 * slot + 1)].store(interleaved[2 * k + 1], std::memory_order_relaxed);
    }
    const qint64 recordSlot = record & kRecordMask;
    m_recStart[size_t(recordSlot)].store(start, std::memory_order_relaxed);
    m_recEnd[size_t(recordSlot)].store(end, std::memory_order_relaxed);
    m_recStamp[size_t(recordSlot)].store(stampNs, std::memory_order_relaxed);
    m_recTag[size_t(recordSlot)].store(tag, std::memory_order_relaxed);
    m_recTagStart[size_t(recordSlot)].store(tagStart, std::memory_order_relaxed);
    m_recCommit.store(record + 1, std::memory_order_release);
    // Sequentially consistent with the reader's wake threshold store
    // (setWakeNeed, then heldPairs): either the writer sees the new
    // threshold or the reader sees this write, so no wake is missed.
    m_commit.store(end, std::memory_order_seq_cst);
}

bool IqFeedRing::armWakeIfDue(int need) noexcept
{
    if (need <= 0 || need == kNoWake || heldPairs() < need) {
        return false;
    }
    // Acquire-release: when the reader clears the flag after this, its
    // clear reads this write and sees every sample written before it.
    return !m_wakePending.exchange(true, std::memory_order_acq_rel);
}

void IqFeedRing::markBoundary() noexcept
{
    m_boundary.store(m_commit.load(std::memory_order_relaxed), std::memory_order_release);
}

void IqFeedRing::clearWake() noexcept
{
    m_wakePending.exchange(false, std::memory_order_acq_rel);
}

qint64 IqFeedRing::heldPairs() const noexcept
{
    return m_commit.load(std::memory_order_seq_cst) - m_read.load(std::memory_order_seq_cst);
}

qint64 IqFeedRing::effectiveMark() const noexcept
{
    return std::max(m_mark.load(std::memory_order_acquire),
                    m_hardMark.load(std::memory_order_acquire));
}

void IqFeedRing::markFlush() noexcept
{
    m_mark.store(m_commit.load(std::memory_order_seq_cst), std::memory_order_seq_cst);
    m_wakePending.store(false, std::memory_order_seq_cst);
}

void IqFeedRing::markHardFlush() noexcept
{
    const qint64 commit = m_commit.load(std::memory_order_seq_cst);
    m_mark.store(commit, std::memory_order_seq_cst);
    m_hardMark.store(commit, std::memory_order_seq_cst);
    m_wakePending.store(false, std::memory_order_seq_cst);
}

void IqFeedRing::dropBeforeMark() noexcept
{
    const qint64 r = m_read.load(std::memory_order_relaxed);
    const qint64 mark = effectiveMark();
    if (mark > r) {
        m_read.store(mark, std::memory_order_seq_cst);
    }
}

void IqFeedRing::skipTo(qint64 position) noexcept
{
    const qint64 r = m_read.load(std::memory_order_relaxed);
    if (position > r) {
        m_read.store(position, std::memory_order_seq_cst);
    }
}

// The write time of the pair just before `endPos`: the record of the write
// that held it. Records before it are passed over for good.
qint64 IqFeedRing::stampFor(qint64 endPos) noexcept
{
    qint64 rc = m_recRead;
    for (;;) {
        const qint64 recCommit = m_recCommit.load(std::memory_order_acquire);
        if (rc >= recCommit) {
            break;
        }
        const qint64 recClaim = m_recClaim.load(std::memory_order_acquire);
        if (recClaim - rc > kRecordCapacity) {
            rc = recClaim - kRecordCapacity;
            continue;
        }
        const qint64 slot = rc & kRecordMask;
        const qint64 end = m_recEnd[size_t(slot)].load(std::memory_order_relaxed);
        const qint64 stamp = m_recStamp[size_t(slot)].load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (m_recClaim.load(std::memory_order_relaxed) - rc > kRecordCapacity) {
            continue;   // overwritten while read
        }
        if (end < endPos) {
            ++rc;
            continue;
        }
        if (end == endPos) {
            ++rc;
        }
        m_recRead = rc;
        return stamp;
    }
    m_recRead = rc;
    return 0;
}

IqFeedRing::Take IqFeedRing::take(float* out, int want) noexcept
{
    Take result;
    if (out == nullptr || want <= 0 || want > kMaxWritePairs) {
        return result;
    }
    const qint64 unit = want;
    // Nothing before a hard flush is taken, whole blocks included.
    qint64 r = std::max(m_read.load(std::memory_order_relaxed),
                        m_hardMark.load(std::memory_order_acquire));
    for (;;) {
        const qint64 commit = m_commit.load(std::memory_order_seq_cst);
        const qint64 claim = m_claim.load(std::memory_order_acquire);
        if (claim - r > kCapacityPairs) {
            // Overrun: the writer has lapped the oldest input. Drop whole
            // blocks from the oldest until a block of room is left ahead of
            // the writer, never past what is written.
            const qint64 excess = claim - r - (kCapacityPairs - unit);
            const qint64 drop = std::min(((excess + unit - 1) / unit) * unit, commit - r);
            r += drop;
            result.overrunPairs += drop;
            continue;
        }
        const qint64 mark = m_mark.load(std::memory_order_acquire);
        const qint64 limit = r < mark ? std::min(mark, commit) : commit;
        if (limit - r < unit) {
            if (r < mark) {
                // What is left before the flush mark is less than a block:
                // it goes, as a flushed accumulator's partial did.
                r = mark;   // a mark never passes what is written
                continue;
            }
            break;
        }
        for (qint64 k = 0; k < unit; ++k) {
            const qint64 slot = (r + k) & kPairMask;
            out[2 * k] = m_data[size_t(2 * slot)].load(std::memory_order_relaxed);
            out[2 * k + 1] = m_data[size_t(2 * slot + 1)].load(std::memory_order_relaxed);
        }
        std::atomic_thread_fence(std::memory_order_acquire);
        if (m_claim.load(std::memory_order_relaxed) - r > kCapacityPairs) {
            // Lapped while copying: this block is lost too.
            r += unit;
            result.overrunPairs += unit;
            continue;
        }
        r += unit;
        result.pairs = want;
        result.stampNs = stampFor(r);
        break;
    }
    m_read.store(r, std::memory_order_seq_cst);
    return result;
}

IqFeedRing::Record IqFeedRing::takeRecord(float* out, int maxPairs) noexcept
{
    Record result;
    if (out == nullptr || maxPairs <= 0) {
        return result;
    }
    qint64 r = m_read.load(std::memory_order_relaxed);
    qint64 rc = m_recRead;
    for (;;) {
        // The data written so far, read before the records: every pair up to
        // it belongs to a record committed by now (a write commits its record
        // before its samples).
        const qint64 commit = m_commit.load(std::memory_order_seq_cst);
        const qint64 recCommit = m_recCommit.load(std::memory_order_acquire);
        if (rc >= recCommit) {
            // Every record is taken or passed over, so nothing up to `commit`
            // is left to read (records lost to an overrun leave their pairs
            // behind otherwise).
            r = std::max(r, commit);
            break;
        }
        const qint64 recClaim = m_recClaim.load(std::memory_order_acquire);
        if (recClaim - rc > kRecordCapacity) {
            rc = recClaim - kRecordCapacity;
            continue;
        }
        const qint64 slot = rc & kRecordMask;
        const qint64 start = m_recStart[size_t(slot)].load(std::memory_order_relaxed);
        const qint64 end = m_recEnd[size_t(slot)].load(std::memory_order_relaxed);
        const qint64 stamp = m_recStamp[size_t(slot)].load(std::memory_order_relaxed);
        const qint64 tag = m_recTag[size_t(slot)].load(std::memory_order_relaxed);
        const qint64 tagStart = m_recTagStart[size_t(slot)].load(std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (m_recClaim.load(std::memory_order_relaxed) - rc > kRecordCapacity) {
            continue;   // overwritten while read
        }
        ++rc;   // this write is taken or passed over
        const qint64 floor = std::max(r, effectiveMark());
        if (end <= floor) {
            r = std::max(r, end);
            continue;   // flushed, or before the boundary skipped to
        }
        const qint64 pairs = end - start;
        if (start < floor || pairs > maxPairs
            || m_claim.load(std::memory_order_acquire) - start > kCapacityPairs) {
            r = end;
            continue;   // cut by a flush, too large, or overwritten
        }
        for (qint64 k = 0; k < pairs; ++k) {
            const qint64 dataSlot = (start + k) & kPairMask;
            out[2 * k] = m_data[size_t(2 * dataSlot)].load(std::memory_order_relaxed);
            out[2 * k + 1] = m_data[size_t(2 * dataSlot + 1)].load(std::memory_order_relaxed);
        }
        std::atomic_thread_fence(std::memory_order_acquire);
        r = end;
        if (m_claim.load(std::memory_order_relaxed) - start > kCapacityPairs) {
            continue;   // lapped while copying
        }
        result.pairs = int(pairs);
        result.stampNs = stamp;
        result.tag = int(tag);
        result.tagStart = tagStart;
        break;
    }
    m_recRead = rc;
    m_read.store(r, std::memory_order_seq_cst);
    return result;
}

// ── IqFeed ──────────────────────────────────────────────────────────────────

IqFeed::IqFeed() = default;
IqFeed::~IqFeed() = default;

void IqFeed::ensureStream(int streamIndex)
{
    if (streamIndex < 0 || streamIndex >= kMaxStreams) {
        qCWarning(lcReceiver) << "I/Q feed: stream" << streamIndex
                              << "is outside the feed's" << kMaxStreams << "streams";
        return;
    }
    std::lock_guard<std::mutex> lock(m_ensureMutex);
    if (m_streams[size_t(streamIndex)].load(std::memory_order_acquire) != nullptr) {
        return;
    }
    auto ring = std::make_unique<IqFeedRing>();
    m_streams[size_t(streamIndex)].store(ring.get(), std::memory_order_release);
    m_owned.push_back(std::move(ring));
}

void IqFeed::ensureDiversity()
{
    std::lock_guard<std::mutex> lock(m_ensureMutex);
    if (m_diversity.load(std::memory_order_acquire) != nullptr) {
        return;
    }
    auto ring = std::make_unique<IqFeedRing>();
    // No wake until a worker's route says how much it needs.
    ring->setWakeNeed(IqFeedRing::kNoWake);
    m_diversity.store(ring.get(), std::memory_order_release);
    m_owned.push_back(std::move(ring));
}

IqFeedRing* IqFeed::streamRing(int streamIndex) const noexcept
{
    if (streamIndex < 0 || streamIndex >= kMaxStreams) {
        return nullptr;
    }
    return m_streams[size_t(streamIndex)].load(std::memory_order_acquire);
}

bool IqFeed::writeStream(int streamIndex, const float* interleaved, int pairs,
                         qint64 stampNs) noexcept
{
    IqFeedRing* const ring = streamRing(streamIndex);
    if (ring == nullptr || pairs <= 0 || pairs > IqFeedRing::kMaxWritePairs) {
        return false;
    }
    // Sequentially consistent with closeStreams: either this write sees the
    // gate shut, or closeStreams sees it in flight and waits for it.
    m_streamWritesInFlight.fetch_add(1, std::memory_order_seq_cst);
    bool wake = false;
    if (m_streamsOpen.load(std::memory_order_seq_cst)) {
        ring->write(interleaved, pairs, stampNs);
        const int own = ring->wakeNeed();
        wake = ring->armWakeIfDue(own > 0 ? own : defaultBlockPairs());
    }
    m_streamWritesInFlight.fetch_sub(1, std::memory_order_release);
    return wake;
}

bool IqFeed::writeDiversity(int ddc, const float* interleaved, int pairs,
                            qint64 stampNs, bool startsBoundary) noexcept
{
    IqFeedRing* const ring = diversityRing();
    if (ring == nullptr || ddc < 0 || ddc >= kMaxDdcs || pairs <= 0
        || pairs > IqFeedRing::kMaxWritePairs) {
        return false;
    }
    if (startsBoundary) {
        ring->markBoundary();
    }
    ring->write(interleaved, pairs, stampNs, ddc, m_ddcWritten[size_t(ddc)]);
    m_ddcWritten[size_t(ddc)] += pairs;
    return ring->armWakeIfDue(ring->wakeNeed());
}

void IqFeed::markDiversityBoundary() noexcept
{
    if (IqFeedRing* const ring = diversityRing()) {
        ring->markBoundary();
    }
}

void IqFeed::closeStreams()
{
    m_streamsOpen.store(false, std::memory_order_seq_cst);
    // Waits out the copy of at most one packet on the connection thread.
    while (m_streamWritesInFlight.load(std::memory_order_seq_cst) != 0) {
        std::this_thread::yield();
    }
    for (const auto& slot : m_streams) {
        if (IqFeedRing* const ring = slot.load(std::memory_order_acquire)) {
            ring->markFlush();
        }
    }
}

void IqFeed::openStreams()
{
    m_streamsOpen.store(true, std::memory_order_seq_cst);
}

void IqFeed::flushAll()
{
    for (const auto& slot : m_streams) {
        if (IqFeedRing* const ring = slot.load(std::memory_order_acquire)) {
            ring->markHardFlush();
        }
    }
    if (IqFeedRing* const ring = diversityRing()) {
        ring->markHardFlush();
    }
}

} // namespace NereusSDR
