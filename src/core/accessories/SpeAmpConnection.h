// =================================================================
// src/core/accessories/SpeAmpConnection.h  (NereusSDR-native)
// =================================================================
// Serial link to an SPE Expert 1.5K-FA cabled to this computer. Behaviour
// follows the contributor's "spe-term" main.c (see SpeProtocol.h).
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - Created by fecrec136, AI-assisted via Anthropic Claude Code.
// =================================================================
#pragma once

#include "core/NereusCoreExport.h"
#include "SpeProtocol.h"

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>

#include <memory>

namespace NereusSDR {

// Narrow device boundary: production uses QSerialPort, tests inject a fake.
class NEREUS_CORE_EXPORT SpeSerialDevice : public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    virtual bool open(const QString& port, int baud, QString& error) = 0;
    virtual void close() = 0;
    virtual bool write(const QByteArray& bytes) = 0;
    virtual QByteArray read() = 0;
    // Waits briefly for written bytes to leave, used before closing.
    virtual void drain() = 0;
    // False when the port cannot drive its control lines.
    virtual bool setLines(bool dtr, bool rts) = 0;
signals:
    void readyRead();
    void failed(const QString& reason);
};

class NEREUS_CORE_EXPORT SpeAmpConnection : public QObject {
    Q_OBJECT
public:
    // The two cable types drive DTR and RTS differently.
    enum class Link { Usb, Rs232 };

    static constexpr int kPollTickMs = 20;
    static constexpr int kPollGapMs = 80;
    static constexpr int kRetryMs = 500;
    static constexpr int kSilenceMs = 2000;
    static constexpr int kPowerPulseMs = 1500;

    explicit SpeAmpConnection(std::unique_ptr<SpeSerialDevice> device = nullptr,
                              QObject* parent = nullptr);
    ~SpeAmpConnection() override;

    // Serial ports of this computer, stable by-id names first on Linux.
    static QStringList availablePorts();
    static bool serialSupported();

    bool open(const QString& port, Link link, int baud);
    void close();
    bool isOpen() const { return m_open; }
    // True while the amplifier is answering with its screen.
    bool hasDisplay() const { return m_hasDisplay; }
    const Spe::Frame& frame() const { return m_frame; }
    QString status() const { return m_status; }

    bool sendKey(Spe::Key key);
    // Pulses the control line that switches the amplifier on.
    void powerOn();

signals:
    void openChanged(bool open);
    void displayChanged();
    void statusChanged(const QString& status);

private:
    void onReadyRead();
    void poll();
    void finish(const QString& status);
    void setStatus(const QString& status);
    void idleLines();

    std::unique_ptr<SpeSerialDevice> m_device;
    Spe::Parser m_parser;
    Spe::Frame m_frame;
    QTimer m_pollTimer;
    QTimer m_powerTimer;
    QElapsedTimer m_sentAt;
    QElapsedTimer m_gotAt;
    bool m_awaitingReply = false;
    bool m_open = false;
    bool m_hasDisplay = false;
    Link m_link = Link::Usb;
    QString m_status;
};

} // namespace NereusSDR
