// no-port-check: NereusSDR-original. See DigitalVoiceChannel.h.
// =================================================================
// src/core/voice/DigitalVoiceChannel.cpp  (NereusSDR)
// =================================================================
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Taken out of RadeChannel (R-DV-04).
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include "core/voice/DigitalVoiceChannel.h"

#include "core/RadeRxWorker.h"

namespace NereusSDR {

DigitalVoiceChannel::DigitalVoiceChannel(QObject* parent)
    : QObject(parent)
{
}

DigitalVoiceChannel::~DigitalVoiceChannel() = default;

void DigitalVoiceChannel::stopRxWorker()
{
    if (m_rxWorker) {
        m_rxWorker->stop();
        m_rxWorker.reset();
    }
}

bool DigitalVoiceChannel::rxWorkerRunning() const
{
    return m_rxWorker && m_rxWorker->isRunning();
}

std::shared_ptr<RadeRxBridge> DigitalVoiceChannel::rxBridge() const
{
    return rxWorkerRunning() ? m_rxWorker->bridge() : nullptr;
}

void DigitalVoiceChannel::setRxGated(bool gated)
{
    m_rxGated.store(gated);
    if (m_rxWorker) {
        m_rxWorker->setGated(gated);
    }
}

#ifdef NEREUS_BUILD_TESTS
bool DigitalVoiceChannel::waitRxIdleForTest(int timeoutMs)
{
    return m_rxWorker ? m_rxWorker->waitIdleForTest(timeoutMs) : true;
}

void DigitalVoiceChannel::setRxStallHookForTest(std::function<void()> hook)
{
    if (m_rxWorker) {
        m_rxWorker->setBeforeDecodeHookForTest(std::move(hook));
    }
}

Qt::HANDLE DigitalVoiceChannel::rxThreadIdForTest() const
{
    return m_rxWorker ? m_rxWorker->threadIdForTest() : nullptr;
}

QString DigitalVoiceChannel::rxThreadNameForTest() const
{
    return m_rxWorker ? m_rxWorker->threadName() : QString();
}
#endif

}  // namespace NereusSDR
