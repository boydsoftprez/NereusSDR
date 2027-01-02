#pragma once
// no-port-check: NereusSDR-original. The client of the HamDV map.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/core/HamDvReporterClient.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original (R-DV-14): signs this station on to the HamDV map
// (hamdv.rfcake.com) as a station that only reports, and sends it the
// frequency, the mode, the status message and who is heard. Written from
// N4IP's description of the service (nora docs/reporting.md [@7b4b3d1]);
// no HamDV code is used. The WebSocket and its framing are
// SocketIoReporter's.
//
// Everything the server sends is a stranger's data: its size is bounded and
// what this client does not know is ignored.
//
// In a test build (NEREUS_BUILD_TESTS) it connects to this computer only.
//
// Modification history (NereusSDR):
//   2027-01-01 - setReceiveOnly (R-DV-20). J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-31 - Created. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
// =================================================================

#include "core/SocketIoReporter.h"

#include <QList>
#include <QTimer>
#include <functional>

namespace NereusSDR {

class NEREUS_CORE_EXPORT HamDvReporterClient : public SocketIoReporter {
    Q_OBJECT

public:
    enum class Link { Off, Connecting, Connected, Error };

    /// The longest status message, in characters.
    static constexpr int kMaxMessageLength = 100;
    /// Never more than this many messages of any kind in one second.
    static constexpr int kMaxPerSecond = 5;

    explicit HamDvReporterClient(QObject* parent = nullptr);
    ~HamDvReporterClient() override;

    /// Why this client may not connect to `url`; empty when it may.
    static QString refusalToConnectTo(const QUrl& url);
    /// `text` as one plain line of at most kMaxMessageLength characters.
    static QString cutMessage(const QString& text);

    void start();
    void stop();
    /// Used at the next sign-on.
    void setIdentity(const QString& callsign, const QString& grid, const QString& message,
                     const QString& version);

    /// Shows the station as receive only: the sign-on says so, and no report
    /// says it transmits. A connection already signed on signs on again. It
    /// changes only what the map is told, never whether the radio transmits.
    void setReceiveOnly(bool on);
    bool receiveOnly() const { return m_receiveOnly; }

    // The newest of each is kept and sent once the server has the station,
    // again after a reconnect, and never twice the same.
    void setFrequency(quint64 hz);
    void setMode(const QString& wireName, bool transmitting);
    void setMessage(const QString& message);
    /// A station heard now (`callsign` empty until it is known). False when
    /// it was dropped: not connected, or something else has to be sent.
    bool sendRxReport(const QString& callsign, const QString& wireName, int snrDb);

    Link link() const { return m_link; }
    /// The state in words, for the operator.
    QString linkText() const { return m_linkText; }

    // Test seams: the clock (milliseconds, only ever forward), a look at
    // what waits to be sent, and the silence that ends a connection.
    void setClockForTest(std::function<qint64()> clock) { m_clock = std::move(clock); }
    void flushForTest() { flush(); }
    void expireSilenceForTest() { onSilence(); }

signals:
    void linkChanged();
    /// A report went out, in words, for the operator's list.
    void sent(const QString& text);

protected:
    void sendSignOn() override;
    void onSocketIoAccepted() override {}
    void onSocketIoRefused(const QString& payload) override;
    void onSocketIoEvent(const QJsonArray& event) override;
    void onSocketIoDisconnect() override;
    void onConnectionGone() override;
    QString refusalToOpen(const QUrl& url) const override { return refusalToConnectTo(url); }
    void openSocket() override;
    void onWsError(QAbstractSocket::SocketError err) override;
    void onWsDisconnected() override;
    void handleEngineIO(const QString& raw) override;

private:
    void setLink(Link link, const QString& text);
    void onLost(int retryInMs);
    void onSilence();
    void dropConnection();
    void abortSocket();
    // Sends what is due and there is room for; the rest when there is.
    void flush();
    bool roomFor(int limit);
    void sendCounted(const QString& text);
    qint64 now() const;

    std::function<qint64()> m_clock;
    QTimer* m_flushTimer{nullptr};
    QTimer* m_silenceTimer{nullptr};
    QList<qint64> m_sentAtMs;

    Link m_link{Link::Off};
    QString m_linkText;
    // Why this attempt failed, when the reason is known.
    QString m_failure;
    bool m_wasConnected{false};
    bool m_opened{false};
    bool m_abortingSocket{false};
    bool m_signOnDue{false};
    bool m_pongDue{false};

    QString m_callsign;
    QString m_grid;
    QString m_version;
    bool m_receiveOnly{false};

    // What the map should show, and what it was last told.
    struct Reported {
        quint64 hz{0};
        QString mode;
        bool transmitting{false};
        QString message;
    };
    Reported m_wanted;
    Reported m_told;

    QString m_lastHeard;
    qint64 m_lastHeardMs{0};
};

} // namespace NereusSDR
