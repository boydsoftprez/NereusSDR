#pragma once
// =================================================================
// src/core/spectrum/SpectrumReductionThread.h  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original.
//
// The thread one pan's spectrum reduction runs on (screen-thread plan
// Task 15, D7). Jobs run one at a time, in the order they were posted.
//
// Why a thread per pan and not the FFT thread (SpectrumThread<N>): one FFT
// engine feeds every pan that shows its receiver (FftEnginePool), so
// reducing there would put each extra pan's work on the thread that makes
// the next FFT. And the frame's settings (window, detectors, averaging,
// notches) are the pan's, read on the screen thread when the frame arrives;
// taking them there keeps the order of frames and settings the screen
// thread had, with no lock across a frame.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-11-26 - New: a pan's spectrum reduction thread (screen-thread
//                plan Task 15). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include <QString>
#include <QThread>

#include <functional>
#include <memory>

class QObject;

namespace NereusSDR {

class SpectrumReductionThread {
public:
    explicit SpectrumReductionThread(const QString& objectName);
    /// Stops the thread and waits for the job it is running. Jobs not yet
    /// started are dropped.
    ~SpectrumReductionThread();

    SpectrumReductionThread(const SpectrumReductionThread&) = delete;
    SpectrumReductionThread& operator=(const SpectrumReductionThread&) = delete;

    /// Runs `job` on the thread after the jobs posted before it.
    void post(std::function<void()> job);

    QThread* thread() { return &m_thread; }

private:
    QThread m_thread;
    // Lives on m_thread; queued calls to it run there.
    std::unique_ptr<QObject> m_context;
};

}  // namespace NereusSDR
