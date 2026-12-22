// =================================================================
// src/core/spectrum/SpectrumFeedHold.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See SpectrumFeedHold.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-12 - #864. Hold mixed display blocks on the target stream.
//                J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-11-30 - New: the spectrum feed held into blocks per stream (I/Q
//                handoff plan Task 3). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/spectrum/SpectrumFeedHold.h"

#include "core/LogCategories.h"

#include <QMetaMethod>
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

DiversitySpectrumBuffer::DiversitySpectrumBuffer(quint32 generation, int chunkSize)
    : m_generation(generation)
{
    for (Block& block : m_blocks) {
        block.iq.resize(size_t(chunkSize) * 2);
    }
}

void DiversitySpectrumBuffer::push(const double* iq, int samples, bool gapBefore)
{
    const unsigned write = m_write.load(std::memory_order_relaxed);
    Block& block = m_blocks[write % kBlocks];
    if (write - m_read.load(std::memory_order_acquire) >= kBlocks
        || samples <= 0 || size_t(samples) * 2 > block.iq.size()) {
        m_gap = true;
        return;
    }
    block.floats = 2 * samples;
    std::transform(iq, iq + block.floats, block.iq.begin(),
                   [](double value) { return static_cast<float>(value); });
    block.gap = m_gap || gapBefore;
    m_gap = false;
    m_write.store(write + 1, std::memory_order_release);
}

bool SpectrumFeedStream::hasMeasurementSink() const
{
    return isSignalConnected(QMetaMethod::fromSignal(&SpectrumFeedStream::rawMeasurementBlock));
}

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
    if (streamIndex == m_diversityStream) {
        // Never put raw samples on the mixed display when its second
        // leg is late. Desktop measurements still need the primary.
        if (entry.feed->hasMeasurementSink()) {
            appendLocked(m_rawMeasurement, samples, epoch);
        }
        drainDiversityLocked(entry);
        return;
    }
    appendLocked(entry, samples, epoch);
}

std::shared_ptr<DiversitySpectrumBuffer> SpectrumFeedHold::startDiversity(
    int streamIndex, quint32 generation, int chunkSize)
{
    stopDiversity();
    if (chunkSize <= 0 || !feedForStream(streamIndex)) { return {}; }
    auto buffer = std::make_shared<DiversitySpectrumBuffer>(generation, chunkSize);
    QMutexLocker lock(&m_mutex);
    m_entries[streamIndex].held.clear();
    m_rawMeasurement.feed = m_entries[streamIndex].feed;
    m_rawMeasurement.blockFloats = m_entries[streamIndex].blockFloats;
    m_diversityStream = streamIndex;
    m_diversity = buffer;
    emit diversitySourceChanged(streamIndex, true);
    return buffer;
}

void SpectrumFeedHold::stopDiversity()
{
    QMutexLocker lock(&m_mutex);
    if (!m_diversity) { return; }
    const int stream = m_diversityStream;
    m_entries[stream].held.clear();
    m_rawMeasurement = {};
    m_diversityStream = -1;
    m_diversity.reset();
    emit diversitySourceChanged(stream, false);
}

bool SpectrumFeedHold::isDiversityStream(int streamIndex) const
{
    QMutexLocker lock(&m_mutex);
    return m_diversity && streamIndex == m_diversityStream;
}

void SpectrumFeedHold::drainDiversityLocked(Entry& entry)
{
    if (!m_diversity || !entry.feed || entry.feed->streamIndex() != m_diversityStream) {
        return;
    }
    DiversitySpectrumBuffer& buffer = *m_diversity;
    unsigned read = buffer.m_read.load(std::memory_order_relaxed);
    const unsigned end = buffer.m_write.load(std::memory_order_acquire);
    while (read != end) {
        const auto& block = buffer.m_blocks[read % buffer.kBlocks];
        if (block.gap) {
            sendHeldLocked(entry);
            emit mixedIqGap(m_diversityStream);
        }
        // An odd epoch makes this window ineligible for AUTO or leveler
        // measurement, even if its display and measurement share an FFT.
        appendLocked(entry, QVector<float>(block.iq.begin(), block.iq.begin() + block.floats), 1);
        buffer.m_read.store(++read, std::memory_order_release);
    }
}

void SpectrumFeedHold::appendLocked(Entry& entry, const QVector<float>& samples, quint64 epoch)
{
    // One block, one epoch: AUTO's acquisition gate reads the epoch per
    // feed (FFTEngine::feedIQForAutoAgc), so a new one starts a new block.
    if (!entry.held.isEmpty() && entry.heldEpoch != epoch) {
        sendHeldLocked(entry);
    }
    if (entry.held.isEmpty() && samples.size() >= entry.blockFloats) {
        // Unknown rate (blockFloats 0) or a packet a block long already:
        // it goes as it came, with no copy.
        deliverLocked(entry, samples, epoch);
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
    if (streamIndex == m_diversityStream) {
        sendHeldLocked(m_rawMeasurement);
        m_rawMeasurement.blockFloats = entry.blockFloats;
    }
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
        drainDiversityLocked(*it);
        sendHeldLocked(*it);
        if (streamIndex == m_diversityStream) { sendHeldLocked(m_rawMeasurement); }
    }
}

void SpectrumFeedHold::flushAll()
{
    QMutexLocker lock(&m_mutex);
    sendHeldLocked(m_rawMeasurement);
    for (Entry& entry : m_entries) {
        drainDiversityLocked(entry);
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
        deliverLocked(entry, block, entry.heldEpoch);
    }
}

void SpectrumFeedHold::deliverLocked(Entry& entry, const QVector<float>& samples, quint64 epoch)
{
    if (&entry == &m_rawMeasurement) {
        emit entry.feed->rawMeasurementBlock(samples, epoch);
        return;
    }
    emit entry.feed->iqBlock(samples, epoch);
    if (entry.feed->streamIndex() == m_diversityStream) {
        emit mixedIqBlock(m_diversityStream, samples);
    }
}

}  // namespace NereusSDR
