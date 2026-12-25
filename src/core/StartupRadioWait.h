// =================================================================
// src/core/StartupRadioWait.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original: no Thetis or AetherSDR upstream.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Keeps trying a radio that is still booting when the program
//                 starts. Idea by Joe Torrey (WD5Y). Written for NereusSDR
//                 by J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude
//                 Code.
// =================================================================

#pragma once

#include "core/AppSettings.h"
#include "core/NereusCoreExport.h"
#include "core/RadioDiscovery.h"

#include <QElapsedTimer>
#include <QObject>
#include <QPointer>
#include <QTimer>

namespace NereusSDR {

// Looks for the radio to auto-connect again and again for kWaitMs after the
// program starts, so a radio switched on with the computer is still found.
//
// The owner makes the first attempt itself. When an attempt gets no answer
// it calls tryAgain(): true means another round is coming, false means the
// time is up. A round is a scan for the radio's MAC (a pinned entry) or one
// probe of its saved address, with a short pause before each.
//
// found(info) hands the radio over; the owner connects and calls tryAgain()
// if that connection gets no answer either. differentRadio() and timedOut()
// end the wait, and so does stop(), without a signal.
class NEREUS_CORE_EXPORT StartupRadioWait : public QObject {
    Q_OBJECT
public:
    static constexpr int kWaitMs = 60000;
    static constexpr int kPauseMs = 1500;

    // The time starts here.
    StartupRadioWait(RadioDiscovery* discovery, const SavedRadio& saved, QObject* parent = nullptr);
    ~StartupRadioWait() override;

    bool tryAgain();
    void stop();

    // True when the saved entry is looked for by its MAC, wherever it is.
    static bool looksForMac(const SavedRadio& saved);

#ifdef NEREUS_BUILD_TESTS
    static void setTimingForTest(int waitMs, int pauseMs);
#endif

signals:
    void found(const NereusSDR::RadioInfo& info);
    // Another radio answers at the saved address. `reason` is for the operator.
    void differentRadio(const QString& reason);
    void timedOut();

private:
    void startRound();
    void endRound();
    void onRadioFound(const NereusSDR::RadioInfo& info);
    void onRoundEmpty();
    void onTimeUp();
    qint64 remainingMs() const;

    QPointer<RadioDiscovery> m_discovery;
    SavedRadio m_saved;
    QElapsedTimer m_elapsed;
    QTimer m_pause;
    QTimer m_deadline;
    QPointer<QObject> m_round;
    bool m_setFastProfile{false};
    bool m_done{false};
};

} // namespace NereusSDR
