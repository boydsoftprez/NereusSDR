#pragma once
// no-port-check: NereusSDR-original. What this station reports to the HamDV map.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/core/HamDvReporterBridge.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original (R-DV-14): decides when the HamDV map's client runs
// and what it says. It is connected only while the operator started it, a
// radio is connected and a slice is in NORA V2, PACE V1 or MONDRIAN. Of
// several such slices the one on the air is reported, else the one last used
// (RadioModel::hamDvSlice), never one in RADE.
//
// It looks at the station (a function the RadioModel gives it) and changes
// nothing there. It runs in the main thread, where neither audio nor keying
// waits for it.
//
// Modification history (NereusSDR):
//   2026-12-31 - Created. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/NereusCoreExport.h"

#include <QObject>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <functional>
#include <limits>

namespace NereusSDR {

class HamDvReporterClient;

class NEREUS_CORE_EXPORT HamDvReporterBridge : public QObject {
    Q_OBJECT

public:
    enum class State { Off, Waiting, Connecting, Connected, Error };

    /// The station as it is now.
    struct Station {
        bool radioConnected{false};
        // This station is on the air, with any slice.
        bool transmitting{false};
        // The reported slice; -1 when no slice is in the three modes.
        int sliceId{-1};
        quint64 hz{0};
        QString mode;              // its name on the map
        bool sliceTransmitting{false};
        bool live{true};           // false while it plays a recording
        bool synced{false};
        QString callsign;          // decoded in this signal or the last one
    };
    using Look = std::function<Station()>;

    HamDvReporterBridge(HamDvReporterClient* client, Look look, QObject* parent = nullptr);

    /// The operator's Start and Stop. stop() keeps `reason` as the text.
    void start();
    void stop(const QString& reason = {});
    bool isStarted() const { return m_started; }

    State state() const { return m_state; }
    QString text() const { return m_text; }

    /// Test seam: the clock, in milliseconds.
    void setClockForTest(std::function<qint64()> clock) { m_clock = std::move(clock); }

public slots:
    /// Looks at the station now.
    void refresh();
    /// The same on the next turn of the event loop, once however often asked.
    void refreshSoon();
    /// A slice's decoder measured the signal it is in, in dB.
    void onSnr(int sliceId, float snrDb);

signals:
    void stateChanged();

private:
    void follow(const Station& now);
    void followDial(const Station& now);
    void followHeard(const Station& now);
    void publishDial(quint64 hz);
    void updateState();
    void setState(State state, const QString& text);
    qint64 now() const;

    QPointer<HamDvReporterClient> m_client;
    Look m_look;
    std::function<qint64()> m_clock;
    QTimer m_tick;
    bool m_refreshPending{false};

    bool m_started{false};
    bool m_radioConnected{false};
    bool m_hasSlice{false};
    State m_state{State::Off};
    QString m_text;

    // The reported slice and its dial.
    int m_sliceId{-1};
    quint64 m_lastHz{0};
    quint64 m_publishedHz{0};
    qint64 m_dialMovedMs{0};
    QString m_mode;
    bool m_keyed{false};

    // The signal being heard.
    bool m_wasTransmitting{false};
    qint64 m_quietUntilMs{0};
    bool m_synced{false};
    bool m_overHeard{false};
    bool m_needsFreshSignal{false};
    qint64 m_signalEndedMs{0};
    qint64 m_lastReportMs{0};
    bool m_reported{false};
    double m_snrDb{std::numeric_limits<double>::quiet_NaN()};
    QString m_reportedCallsign;
};

} // namespace NereusSDR
