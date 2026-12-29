// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original WaveNode reader, written from WaveNode's
// own published documents. No WaveNode or third-party source was read.
// 2026-12-25 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once

#include "AccessoryRecorder.h"
#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QJsonObject>
#include <QObject>
#include <QStringList>
#include <QThread>
#include <QUuid>
#include <memory>
#include <optional>

namespace NereusSDR {

enum class WaveNodeSensorType { Standard, EightKw, Lp1, Other };

// One of the meter's four couplers. A missing value is no reading, never 0.
struct WaveNodeSensor {
    WaveNodeSensorType type = WaveNodeSensorType::Standard;
    std::optional<double> forward;
    std::optional<double> reflected;
    std::optional<double> peak;
    std::optional<double> swr;
};

// Finds the meter's 64-byte packets in a stream that also carries its fast
// samples. docs/protocols/wavenode-usb.md lists each byte we had to interpret.
class NEREUS_CORE_EXPORT WaveNodeStream {
public:
    static constexpr qint64 kFreshMs = 2000;

    static std::optional<double> watts(int count, WaveNodeSensorType type);
    static std::optional<double> swr(double forward, double reflected);

    void feed(QByteArrayView bytes, qint64 atMs);
    std::optional<WaveNodeSensor> sensor(int number, qint64 nowMs) const;
    qint64 age(qint64 nowMs) const { return m_frame.isEmpty() ? -1 : nowMs - m_received; }
    int rejected() const { return m_rejected; }
    int missed() const { return m_missed; }

private:
    int count(int lowByte) const;

    QByteArray m_pending;
    QByteArray m_frame;
    qint64 m_received = 0;
    qint64 m_lastChunk = 0;
    qint64 m_sinceFrame = -1;
    int m_rejected = 0;
    int m_missed = 0;
};

// The USB side. It has no way to send: nothing here, and nothing in the
// system version, takes bytes for the meter.
class NEREUS_CORE_EXPORT WaveNodeInput {
public:
    // USB vendor 0403, product B028, measured by Joe Torrey (WD5Y).
    static constexpr quint32 kUsbId = 0x0403B028;

    struct Device {
        quint32 usbId = 0;
        QString serial;
        quint32 location = 0;
    };
    enum class Fault { None, NoDriver, Denied, Busy, Failed };

    virtual ~WaveNodeInput() = default;
    virtual Fault scan(QList<Device>* found) = 0;
    virtual Fault open(const Device& device) = 0;
    // False once the meter is gone. No new bytes is true and empty.
    virtual bool read(QByteArray* bytes) = 0;
    virtual void close() = 0;
    virtual int pollMs() const = 0;
};

// One per window or Core. Off until the operator picks a meter. All USB work
// runs on this object's own thread.
class NEREUS_CORE_EXPORT WaveNodeUsb final : public QObject {
    Q_OBJECT
public:
    // What a panel shows for the meter on this computer or on the Core.
    struct View {
        QString device;       // empty: off
        QStringList devices;
        QString status;
        bool operator==(const View&) const = default;
    };

    explicit WaveNodeUsb(QObject* parent, std::unique_ptr<WaveNodeInput> input);
    ~WaveNodeUsb() override;

    static std::unique_ptr<WaveNodeInput> systemInput();
    // The operator's words for a device: its serial number, or that it has none.
    static QString deviceLabel(const QString& device);

    bool available(bool onCore) const { return onCore ? m_coreOffered : m_reader != nullptr; }
    View view(bool onCore) const;
    void select(bool onCore, const QString& device);
    void scan(bool onCore);

    bool reading() const;
    bool capturing() const { return m_recorder.active(); }
    bool startCapture(const QString& path);
    bool finishCapture();
    bool replaying() const { return !m_replay.isEmpty(); }
    bool replayFile(const QString& path);
    void stopReplay();
    QString error() const { return m_error; }

    // Adds this computer's meter, or a replay, in the form
    // AudioTools::waveNode() gives every WaveNode panel and meter. In a window
    // onto a remote Core this computer's meter keeps an id of its own, so it
    // is never taken for the Core's.
    void addReadings(QJsonObject& sources, int sensor, bool remoteWindow);
    // A recording is for this window only. The Core never sends it on.
    static QString replayId();

    // The Core's meter, over the station link.
    void offerCore(bool offered);
    void pollCore();
    bool beginRequest(quint32 id);
    void acceptReply(quint32 id, const QString& reply);
    QString answer(const QString& request);

signals:
    void requestCore(const QString& request);

private:
    friend class WaveNodeUsbTest;
    class Reader;
    enum class Link { Off, Looking, Missing, Duplicate, NoDriver, Denied, Busy, Failed, Open };

    void advanceReplay(qint64 now);
    void receive(const QByteArray& bytes, qint64 atMs);
    QString status() const;

    QThread m_thread;
    Reader* m_reader = nullptr;
    Link m_link = Link::Off;
    QString m_device;
    QStringList m_devices;
    bool m_scanned = false;
    WaveNodeStream m_stream;
    AccessoryRecorder m_recorder;
    QString m_error;

    WaveNodeStream m_replayStream;
    QVector<AccessoryChunk> m_replay;
    qsizetype m_next = 0;
    qint64 m_replayStart = 0;

    bool m_coreOffered = false;
    View m_core;
    quint32 m_request = 0;
    qint64 m_sent = -1;
    qint64 m_answered = -1;
};

} // namespace NereusSDR
