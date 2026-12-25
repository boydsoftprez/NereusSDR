// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: Original NereusSDR implementation from serial observations.
// 2026-12-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#pragma once

#include "AccessoryRecorder.h"
#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QVector>
#include <optional>

class QSerialPort;

namespace NereusSDR {
namespace Test { class LinkAccessoryFixture; }
class HfAutoControl;

// An HF-AUTO report can be fresh while a field is unavailable or held.
struct HfAutoReport {
    enum class Mode { Startup, Auto, Manual, Bypass, Setup, Unknown };
    Mode mode = Mode::Unknown;
    int frequencyKhz = 0;
    int antenna = 0;
    std::optional<int> watts;
    std::optional<double> swr;
};

// One decoder for arbitrary serial chunks, capture replay and Core reports.
class NEREUS_CORE_EXPORT HfAutoStream {
public:
    static constexpr qint64 kFreshMs = 2000;  // display policy
    void feed(QByteArrayView bytes, qint64 atMs);
    std::optional<HfAutoReport> report(qint64 nowMs) const;
    qint64 age(qint64 nowMs) const { return m_frame.isEmpty() ? -1 : nowMs - m_received; }
    int rejected() const { return m_rejected; }
    QByteArray frame() const { return m_frame; }
    qint64 received() const { return m_received; }

private:
    QByteArray m_pending;
    QByteArray m_frame;
    qint64 m_received = 0;
    qint64 m_lastChunk = 0;
    int m_rejected = 0;
};

// One per window/station model. User-selected desktop or explicitly configured
// Core serial input only. Neither replay nor a client's port is a Core feed.
class NEREUS_CORE_EXPORT HfAutoMonitor final : public QObject {
    Q_OBJECT
public:
    enum class Source { Idle, Desktop, Core, Replay, Demo };
    explicit HfAutoMonitor(QObject* parent = nullptr);
    ~HfAutoMonitor() override;

    static QStringList ports();
    bool openSerial(const QString& name, bool serveStation = false);
    bool serving() const { return m_serveStation; }
    void stop();
    Source source() const { return m_source; }
    QString port() const { return m_port; }
    QString error() const { return m_error; }
    bool capturing() const { return m_capture.active(); }
    bool startCapture(const QString& path);
    bool finishCapture();
    bool replayFile(const QString& path);
    void demo();

    // A visible panel calls poll. No helper, timer or request on a hidden panel.
    void poll();
    qint64 age() const { return m_stream.age(m_clock.elapsed()); }
    int rejected() const { return m_stream.rejected(); }
    std::optional<HfAutoReport> report() const { return m_stream.report(m_clock.elapsed()); }
    qint64 now() const { return m_clock.elapsed(); }
    qint64 receivedAt() const { return m_stream.received(); }
    // The tuner's buttons. This class itself only ever reads.
    HfAutoControl* control() const { return m_control; }

    // A peer can only read a validated, fresh status from a real serial input.
    QString snapshot() const;
    void offerCore(bool supported);
    bool coreOffered() const { return m_coreOffered; }
    void chooseCore();
    bool beginRequest(quint32 id);
    void acceptReply(quint32 id, const QString& data, bool accepted = true);

signals:
    void readCore();

private:
    friend class HfAutoTest;
    friend class HfAutoStationTest;
    friend class Test::LinkAccessoryFixture;
#ifdef HAVE_SERIALPORT
    bool attachSerial(const QString& name);
#endif
    bool replay(const QByteArray& file, Source source);
    void advance(qint64 now);
    void receive(const QByteArray& data);

    QElapsedTimer m_clock;
    Source m_source = Source::Idle;
    QString m_port;
    QString m_error;
    HfAutoStream m_stream;
    [[maybe_unused]] QSerialPort* m_serial = nullptr;
    HfAutoControl* m_control;
    AccessoryRecorder m_capture;
    QVector<AccessoryChunk> m_replay;
    qsizetype m_next = 0;
    bool m_coreOffered = false;
    bool m_serveStation = false;
    quint32 m_request = 0;
    qint64 m_sent = -1;
};

} // namespace NereusSDR
