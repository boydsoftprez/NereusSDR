// =================================================================
// src/core/accessories/SpeAmpConnection.cpp  (NereusSDR-native)
// =================================================================
// See SpeAmpConnection.h for the source.
//
// =================================================================
// Modification history (NereusSDR):
//   2027-01-01 - Created by fecrec136, AI-assisted via Anthropic Claude Code.
// =================================================================
#include "SpeAmpConnection.h"

#include <QDir>

#ifdef HAVE_SERIALPORT
#include <QSerialPort>
#include <QSerialPortInfo>
#ifdef Q_OS_UNIX
#include <termios.h>
#endif
#endif

namespace NereusSDR {

namespace {

#ifdef HAVE_SERIALPORT
class NativeSpeDevice : public SpeSerialDevice {
public:
    NativeSpeDevice()
    {
        connect(&m_port, &QSerialPort::readyRead, this, &SpeSerialDevice::readyRead);
        connect(&m_port, &QSerialPort::errorOccurred, this,
                [this](QSerialPort::SerialPortError code) {
            // Line-control refusals are reported by setLines() itself.
            if (code == QSerialPort::ResourceError || code == QSerialPort::ReadError
                || code == QSerialPort::WriteError) {
                emit failed(m_port.errorString());
            }
        });
    }

    bool open(const QString& port, int baud, QString& error) override
    {
        m_port.setPortName(port);
        if (!m_port.setBaudRate(baud) || !m_port.setDataBits(QSerialPort::Data8)
            || !m_port.setParity(QSerialPort::NoParity)
            || !m_port.setStopBits(QSerialPort::OneStop)
            || !m_port.setFlowControl(QSerialPort::NoFlowControl)
            || !m_port.open(QIODevice::ReadWrite)) {
            error = m_port.errorString();
            return false;
        }
#ifdef Q_OS_UNIX
        // Leave the control lines alone when the port closes (spe-term).
        termios settings{};
        if (tcgetattr(m_port.handle(), &settings) == 0) {
            settings.c_cflag &= ~HUPCL;
            tcsetattr(m_port.handle(), TCSANOW, &settings);
        }
#endif
        m_port.clear();
        return true;
    }

    void close() override { m_port.close(); }
    bool write(const QByteArray& bytes) override { return m_port.write(bytes) == bytes.size(); }
    QByteArray read() override { return m_port.readAll(); }
    void drain() override
    {
        m_port.flush();
        if (m_port.bytesToWrite() > 0) {
            m_port.waitForBytesWritten(100);
        }
    }
    bool setLines(bool dtr, bool rts) override
    {
        // Drop before raising, so both lines are never briefly up together.
        bool ok = true;
        if (!dtr) { ok = m_port.setDataTerminalReady(false) && ok; }
        if (!rts) { ok = m_port.setRequestToSend(false) && ok; }
        if (dtr) { ok = m_port.setDataTerminalReady(true) && ok; }
        if (rts) { ok = m_port.setRequestToSend(true) && ok; }
        return ok;
    }

private:
    QSerialPort m_port;
};
#else
class NativeSpeDevice : public SpeSerialDevice {
public:
    bool open(const QString&, int, QString& error) override
    {
        error = QStringLiteral("this build has no serial port support");
        return false;
    }
    void close() override {}
    bool write(const QByteArray&) override { return false; }
    QByteArray read() override { return {}; }
    void drain() override {}
    bool setLines(bool, bool) override { return false; }
};
#endif

} // namespace

SpeAmpConnection::SpeAmpConnection(std::unique_ptr<SpeSerialDevice> device, QObject* parent)
    : QObject(parent)
    , m_device(device ? std::move(device) : std::make_unique<NativeSpeDevice>())
    , m_status(QStringLiteral("Not connected"))
{
    connect(m_device.get(), &SpeSerialDevice::readyRead, this, &SpeAmpConnection::onReadyRead);
    // Queued: the port must not be closed from inside its own error signal.
    connect(m_device.get(), &SpeSerialDevice::failed, this, [this](const QString& reason) {
        if (m_open) {
            finish(QStringLiteral("Serial port closed or unplugged: %1").arg(reason));
        }
    }, Qt::QueuedConnection);
    m_pollTimer.setInterval(kPollTickMs);
    connect(&m_pollTimer, &QTimer::timeout, this, &SpeAmpConnection::poll);
    m_powerTimer.setSingleShot(true);
    m_powerTimer.setInterval(kPowerPulseMs);
    connect(&m_powerTimer, &QTimer::timeout, this, [this]() {
        idleLines();
        setStatus(QStringLiteral("Power-on pulse finished, waiting for the amplifier..."));
    });
}

SpeAmpConnection::~SpeAmpConnection()
{
    // Quietly: listeners may already be half destroyed.
    blockSignals(true);
    close();
}

bool SpeAmpConnection::serialSupported()
{
#ifdef HAVE_SERIALPORT
    return true;
#else
    return false;
#endif
}

QStringList SpeAmpConnection::availablePorts()
{
    QStringList ports;
#ifdef Q_OS_LINUX
    const QDir byId(QStringLiteral("/dev/serial/by-id"));
    for (const QString& name : byId.entryList(QDir::Files | QDir::System)) {
        ports << byId.filePath(name);
    }
#endif
#ifdef HAVE_SERIALPORT
    for (const QSerialPortInfo& info : QSerialPortInfo::availablePorts()) {
#ifdef Q_OS_WIN
        ports << info.portName();
#else
        ports << info.systemLocation();
#endif
    }
#endif
    return ports;
}

bool SpeAmpConnection::open(const QString& port, Link link, int baud)
{
    if (m_open) {
        return false;
    }
    if (port.isEmpty()) {
        setStatus(QStringLiteral("Choose a serial port first"));
        return false;
    }
    QString error;
    if (!m_device->open(port, baud, error)) {
        setStatus(QStringLiteral("Cannot open %1: %2").arg(port, error));
        return false;
    }
    m_link = link;
    m_open = true;
    idleLines();
    m_parser.clear();
    m_awaitingReply = false;
    m_sentAt.invalidate();
    m_gotAt.invalidate();
    m_pollTimer.start();
    setStatus(QStringLiteral("Port open, waiting for the amplifier..."));
    emit openChanged(true);
    return true;
}

void SpeAmpConnection::close()
{
    if (m_open) {
        finish(QStringLiteral("Disconnected"));
    }
}

void SpeAmpConnection::finish(const QString& status)
{
    m_open = false;
    m_pollTimer.stop();
    m_device->write(Spe::command(Spe::Key::RemoteOff));
    m_device->drain();
    if (m_powerTimer.isActive()) {
        m_powerTimer.stop();
        idleLines();
    }
    m_device->close();
    m_parser.clear();
    m_hasDisplay = false;
    setStatus(status);
    emit openChanged(false);
    emit displayChanged();
}

bool SpeAmpConnection::sendKey(Spe::Key key)
{
    if (!m_open) {
        return false;
    }
    if (!m_device->write(Spe::command(key))) {
        finish(QStringLiteral("Write to serial port failed; disconnected"));
        return false;
    }
    return true;
}

// USB idles with DTR on and RTS off, and powers on with DTR off and RTS on.
// RS-232 idles with both off and powers on with DTR on (spe-term main.c).
void SpeAmpConnection::idleLines()
{
    m_device->setLines(m_link == Link::Usb, false);
}

void SpeAmpConnection::powerOn()
{
    if (!m_open || m_powerTimer.isActive()) {
        return;
    }
    const bool usb = m_link == Link::Usb;
    if (!m_device->setLines(!usb, usb)) {
        idleLines();
        setStatus(QStringLiteral("This port cannot drive DTR, so power-on is unavailable"));
        return;
    }
    m_powerTimer.start();
    setStatus(QStringLiteral("Sending power-on pulse..."));
}

void SpeAmpConnection::onReadyRead()
{
    if (!m_open) {
        return;
    }
    m_parser.feed(m_device->read());
    Spe::Frame next;
    bool got = false;
    while (m_parser.next(next)) {
        got = true;
    }
    if (!got) {
        return;
    }
    m_gotAt.start();
    m_awaitingReply = false;
    m_frame = next;
    if (!m_hasDisplay) {
        m_hasDisplay = true;
        setStatus(QStringLiteral("Connected: receiving amplifier display"));
    }
    emit displayChanged();
}

// One display request per reply, at least kPollGapMs apart; ask again after
// kRetryMs of silence.
void SpeAmpConnection::poll()
{
    if (m_powerTimer.isActive()) {
        return;
    }
    const bool replied = !m_awaitingReply && m_gotAt.isValid() && m_gotAt.elapsed() >= kPollGapMs;
    if (!m_sentAt.isValid() || replied || m_sentAt.elapsed() >= kRetryMs) {
        if (!sendKey(Spe::Key::RemoteOn)) {
            return;
        }
        m_sentAt.start();
        m_awaitingReply = true;
    }
    if (m_hasDisplay && m_gotAt.elapsed() > kSilenceMs) {
        m_hasDisplay = false;
        setStatus(QStringLiteral("No reply from amplifier (switched off, or cable/baud problem)"));
        emit displayChanged();
    }
}

void SpeAmpConnection::setStatus(const QString& status)
{
    m_status = status;
    emit statusChanged(status);
}

} // namespace NereusSDR
