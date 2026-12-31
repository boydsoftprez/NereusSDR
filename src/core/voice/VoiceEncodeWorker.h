// no-port-check: NereusSDR-original.
// =================================================================
// src/core/voice/VoiceEncodeWorker.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original. The Core's one encoder thread ("VoiceTx") for NORA V2,
// PACE V1 and MONDRIAN. RadioModel makes it and gives it to every channel of
// theirs; the transmit slice's channel has work for it. It runs jobs in the
// order they were posted, never on the main thread or the audio thread.
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd (KG4VCF)  Created (R-DV-09, R-DV-10). AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/NereusCoreExport.h"

#include <functional>
#include <memory>

class QThread;

namespace NereusSDR {

// The vocoder libraries put up to about 90 kB on the stack in one call. A
// second thread has 512 kB by default on macOS and 8 MB on Linux; the same on
// every platform here.
inline constexpr unsigned kVoiceThreadStackBytes = 2u * 1024u * 1024u;

// Runs `job` on the one background thread that opens models and waits for the
// threads of closed channels to end. The application owns that thread and, on
// its way out, waits for what it is doing. Main thread only.
NEREUS_CORE_EXPORT void runInVoiceBackground(std::function<void()> job);

// Main thread only.
class NEREUS_CORE_EXPORT VoiceEncodeWorker {
public:
    // The thread starts with the first job.
    VoiceEncodeWorker();
    // Does not wait for the job in hand. Jobs not begun are dropped.
    ~VoiceEncodeWorker();

    VoiceEncodeWorker(const VoiceEncodeWorker&) = delete;
    VoiceEncodeWorker& operator=(const VoiceEncodeWorker&) = delete;

    // A job holds what it uses: it may run after its channel has closed.
    void post(std::function<void()> job);

#ifdef NEREUS_BUILD_TESTS
    // No job is waiting or running.
    bool idleForTest() const;
#endif

private:
    struct State;
    std::shared_ptr<State> m_state;
    std::shared_ptr<QThread> m_thread;
};

}  // namespace NereusSDR
