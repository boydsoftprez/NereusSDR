// =================================================================
// src/core/spectrum/SpectrumReductionThread.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. See SpectrumReductionThread.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-26 - New: a pan's spectrum reduction thread (screen-thread
//                plan Task 15). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/spectrum/SpectrumReductionThread.h"

#include <QMetaObject>
#include <QObject>

namespace NereusSDR {

SpectrumReductionThread::SpectrumReductionThread(const QString& objectName)
    : m_context(std::make_unique<QObject>())
{
    m_thread.setObjectName(objectName);
    m_context->moveToThread(&m_thread);
    m_thread.start();
}

SpectrumReductionThread::~SpectrumReductionThread()
{
    m_thread.quit();
    m_thread.wait();
    // The thread has finished, so nothing runs on the context any more and
    // it can be deleted here; its jobs not yet run go with it.
    m_context.reset();
}

void SpectrumReductionThread::post(std::function<void()> job)
{
    QMetaObject::invokeMethod(m_context.get(), std::move(job), Qt::QueuedConnection);
}

}  // namespace NereusSDR
