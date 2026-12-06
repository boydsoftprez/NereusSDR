// =================================================================
// src/core/spectrum/SpectrumFeedHold.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See SpectrumFeedHold.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-30 - New: the spectrum feed held into blocks per stream (I/Q
//                handoff plan Task 3). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/spectrum/SpectrumFeedHold.h"

#include "core/LogCategories.h"

#include <QMutexLocker>
#include <QThread>

#include <algorithm>

namespace NereusSDR {

namespace {

constexpr double kNsPerSecond = 1'000'000'000.0;

// Whole sample pairs in kSpectrumFeedHoldNs at this rate, as floats.
int blockFloatsForRate(double rateHz)
{
    if (!(rateHz > 0.0)) {
        return 0;
    }
    const double pairs = rateHz * static_cast<double>(kSpectrumFeedHoldNs) / kNsPerSecond;
    return 2 * std::max(1, static_cast<int>(pairs));
}

}  // namespace

SpectrumFeedHold::SpectrumFeedHold(QObject* parent)
    : QObject(parent)
{
}

SpectrumFeedStream* SpectrumFeedHold::feedForStream(int streamIndex)
{
    if (streamIndex < 0) {
        return nullptr;
    }
    if (QThread::currentThread() != thread()) {
        qCWarning(lcSpectrum) << "SpectrumFeedHold::feedForStream off the hold's thread; stream"
                              << streamIndex;
        return nullptr;
    }
    QMutexLocker lock(&m_mutex);
    Entry& entry = m_entries[streamIndex];
    if (entry.feed == nullptr) {
        entry.feed = new SpectrumFeedStream(streamIndex, this);
    }
    return entry.feed;
}

void SpectrumFeedHold::append(int streamIndex, const QVector<float>& samples, quint64 epoch)
{
    QMutexLocker lock(&m_mutex);
    const auto it = m_entries.find(streamIndex);
    if (it == m_entries.end() || it->feed == nullptr) {
        return;  // nothing listens to this stream
    }
    Entry& entry = *it;
    // One block, one epoch: AUTO's acquisition gate reads the epoch per
    // feed (FFTEngine::feedIQForAutoAgc), so a new one starts a new block.
    if (!entry.held.isEmpty() && entry.heldEpoch != epoch) {
        sendHeldLocked(entry);
    }
    if (entry.held.isEmpty() && samples.size() >= entry.blockFloats) {
        // Unknown rate (blockFloats 0) or a packet a block long already:
        // it goes as it came, with no copy.
        emit entry.feed->iqBlock(samples, epoch);
        return;
    }
    if (entry.held.isEmpty()) {
        entry.held.reserve(entry.blockFloats + samples.size());
    }
    entry.held += samples;
    entry.heldEpoch = epoch;
    if (entry.held.size() >= entry.blockFloats) {
        sendHeldLocked(entry);
    }
}

void SpectrumFeedHold::setStreamRate(int streamIndex, double rateHz)
{
    if (streamIndex < 0) {
        return;
    }
    QMutexLocker lock(&m_mutex);
    Entry& entry = m_entries[streamIndex];
    const double rate = rateHz > 0.0 ? rateHz : 0.0;
    if (entry.rateHz == rate) {
        return;
    }
    // The samples held came at the old rate; they go before the engine
    // can take the new one.
    sendHeldLocked(entry);
    entry.rateHz = rate;
    entry.blockFloats = blockFloatsForRate(rate);
}

QList<int> SpectrumFeedHold::streams() const
{
    QMutexLocker lock(&m_mutex);
    return m_entries.keys();
}

void SpectrumFeedHold::flushStream(int streamIndex)
{
    QMutexLocker lock(&m_mutex);
    const auto it = m_entries.find(streamIndex);
    if (it != m_entries.end()) {
        sendHeldLocked(*it);
    }
}

void SpectrumFeedHold::flushAll()
{
    QMutexLocker lock(&m_mutex);
    for (Entry& entry : m_entries) {
        sendHeldLocked(entry);
    }
}

void SpectrumFeedHold::flushBeforeGap(int streamIndex)
{
    if (streamIndex < 0) {
        flushAll();
    } else {
        flushStream(streamIndex);
    }
}

int SpectrumFeedHold::blockFloatsForStream(int streamIndex) const
{
    QMutexLocker lock(&m_mutex);
    const auto it = m_entries.constFind(streamIndex);
    return it == m_entries.cend() ? 0 : it->blockFloats;
}

int SpectrumFeedHold::heldFloatsForTest(int streamIndex) const
{
    QMutexLocker lock(&m_mutex);
    const auto it = m_entries.constFind(streamIndex);
    return it == m_entries.cend() ? 0 : static_cast<int>(it->held.size());
}

void SpectrumFeedHold::sendHeldLocked(Entry& entry)
{
    if (entry.held.isEmpty()) {
        return;
    }
    QVector<float> block;
    block.swap(entry.held);
    if (entry.feed != nullptr) {
        emit entry.feed->iqBlock(block, entry.heldEpoch);
    }
}

}  // namespace NereusSDR
