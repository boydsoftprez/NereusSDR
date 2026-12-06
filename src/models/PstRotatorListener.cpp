// no-port-check: NereusSDR-original. See PstRotatorListener.h.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/models/PstRotatorListener.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original; no upstream port. See PstRotatorListener.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-05  J.J. Boyd / KG4VCF  Created (rotor other-programs plan,
//                                    Task 1). AI-assisted via Anthropic
//                                    Claude Code (Opus 5.5).
//   2026-12-05  J.J. Boyd / KG4VCF  Final review fixes I1, M1, M3-M6 (see
//                                    PstRotatorListener.h). AI-assisted via
//                                    Anthropic Claude Code (Opus 5.5).
//   2026-12-06  J.J. Boyd / KG4VCF  PR 846 review fixes: the Core's later
//                                    refusal, and retrying a port in use
//                                    (see PstRotatorListener.h). AI-assisted
//                                    via Anthropic Claude Code (Opus 5.5).
// =================================================================

#include "models/PstRotatorListener.h"

#include "core/AppSettings.h"
#include "models/RadioModel.h"
#include "models/RotorCommandSink.h"
#include "models/RotorModel.h"
#include "models/SpotBeamTurner.h"

#include <QHostAddress>
#include <QLocale>
#include <QLoggingCategory>
#include <QNetworkDatagram>
#include <QRegularExpression>
#include <QTime>
#include <QTimer>
#include <QUdpSocket>
#include <QtEndian>

#include <cmath>
#include <memory>

#ifdef Q_OS_WIN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>

#include <vector>
#endif

Q_LOGGING_CATEGORY(lcPstRotator, "nereus.rotor.pst")

namespace NereusSDR {

namespace {

// A PstRotator command is a few dozen bytes; anything far larger is not
// one and is dropped unread.
constexpr qint64 kMaxDatagramBytes = 1024;

// "the rotor is not connected." from "The rotor is not connected.", so the
// reason reads on after a colon; an initial that starts a name or an
// abbreviation (GS-232B, COM3) stays as it is.
QString afterColon(const QString& reason)
{
    if (reason.size() >= 2 && reason.at(0).isUpper() && reason.at(1).isLower()) {
        return reason.at(0).toLower() + reason.mid(1);
    }
    return reason;
}

// Why a bind failed, in plain words, for "Could not listen on port N: ...".
// A port in use has its own status line and never reaches here.
QString plainBindFailure(QAbstractSocket::SocketError error, const QString& qtText)
{
    switch (error) {
    case QAbstractSocket::SocketAccessError:
        return PstRotatorListener::tr("this computer did not allow it");
    case QAbstractSocket::SocketAddressNotAvailableError:
        return PstRotatorListener::tr("127.0.0.1 is not available on this computer");
    case QAbstractSocket::SocketResourceError:
        return PstRotatorListener::tr("this computer is out of network resources");
    default:
        break;
    }
    QString text = afterColon(qtText.trimmed());
    while (text.endsWith(QLatin1Char('.'))) {
        text.chop(1);
    }
    return text.isEmpty() ? PstRotatorListener::tr("the computer did not say why") : text;
}

#ifdef Q_OS_WIN
// Windows lets a socket bind 127.0.0.1:N while another program holds
// 0.0.0.0:N, even with SO_EXCLUSIVEADDRUSE on ours (DontShareAddress), and
// ours then takes the datagrams on 127.0.0.1 that program was waiting for.
// So the system's UDP table is read first: an endpoint on this port, on
// 0.0.0.0 or 127.0.0.1, owned by another process, means the port is in use.
// No trial bind on 0.0.0.0: that would raise the firewall's prompt.
bool anotherProgramHoldsPort(quint16 port, quint32* ownerPid)
{
    ULONG size = 0;
    DWORD rc = ERROR_INSUFFICIENT_BUFFER;
    std::vector<unsigned char> buffer;
    // The table can grow between the size query and the read; try again.
    for (int attempt = 0; attempt < 4 && rc == ERROR_INSUFFICIENT_BUFFER; ++attempt) {
        buffer.resize(size);
        rc = GetExtendedUdpTable(buffer.empty() ? nullptr : buffer.data(), &size, FALSE,
                                 AF_INET, UDP_TABLE_OWNER_PID, 0);
    }
    if (rc != NO_ERROR || buffer.empty()) {
        qCWarning(lcPstRotator) << "cannot read this computer's UDP table, error" << rc;
        return false;
    }
    const auto* table = reinterpret_cast<const MIB_UDPTABLE_OWNER_PID*>(buffer.data());
    const DWORD self = GetCurrentProcessId();
    constexpr quint32 kAnyAddress = 0x00000000u;       // 0.0.0.0
    constexpr quint32 kLoopbackAddress = 0x7F000001u;  // 127.0.0.1
    for (DWORD i = 0; i < table->dwNumEntries; ++i) {
        const MIB_UDPROW_OWNER_PID& row = table->table[i];
        // Both are in network byte order; the port is the low 16 bits.
        const quint16 rowPort =
            qFromBigEndian<quint16>(static_cast<quint16>(row.dwLocalPort & 0xFFFFu));
        const quint32 rowAddress = qFromBigEndian<quint32>(static_cast<quint32>(row.dwLocalAddr));
        if (rowPort != port || row.dwOwningPid == self) {
            continue;
        }
        if (rowAddress == kAnyAddress || rowAddress == kLoopbackAddress) {
            if (ownerPid != nullptr) {
                *ownerPid = static_cast<quint32>(row.dwOwningPid);
            }
            return true;
        }
    }
    return false;
}
#endif

// Compass degrees reduced into 0 to under 360.
double wrapAzimuth(double deg)
{
    double az = std::fmod(deg, 360.0);
    if (az < 0.0) {
        az += 360.0;
    }
    if (az >= 360.0) {
        az = 0.0;
    }
    return az;
}

} // namespace

PstRotatorListener::PstRotatorListener(RotorCommandSink* sink, RotorLink::RotorModel* rotor,
                                       QObject* parent)
    : QObject(parent)
    , m_sink(sink)
    , m_sinkObject(dynamic_cast<QObject*>(sink))
    , m_sinkIsObject(dynamic_cast<QObject*>(sink) != nullptr)
    , m_rotor(rotor)
{
    m_retryTimer = new QTimer(this);
    m_retryTimer->setInterval(kRetryIntervalMs);
    connect(m_retryTimer, &QTimer::timeout, this, &PstRotatorListener::retryBind);
    // A remote Core answers an aim or stop later; its refusal is shown.
    if (auto* radio = qobject_cast<RadioModel*>(m_sinkObject.data())) {
        connect(radio, &RadioModel::stationCommandFinished, this,
                &PstRotatorListener::commandFinished);
    }
}

PstRotatorListener::~PstRotatorListener() = default;

RotorCommandSink* PstRotatorListener::sink() const
{
    // The window's RadioModel is its sink; once it is gone there is
    // nothing to send through.
    if (m_sinkIsObject && m_sinkObject.isNull()) {
        return nullptr;
    }
    return m_sink;
}

void PstRotatorListener::loadSettings()
{
    AppSettings& s = AppSettings::instance();
    bool ok = false;
    const int port = s.value(QString::fromLatin1(kPortKey), int(kDefaultPort)).toInt(&ok);
    m_port = (ok && port >= kMinPort && port <= kMaxPort) ? static_cast<quint16>(port)
                                                          : kDefaultPort;
    m_enabled = s.value(QString::fromLatin1(kEnabledKey), QStringLiteral("False")).toString()
        == QLatin1String("True");
    if (m_enabled) {
        bindSocket();
    } else {
        closeSocket();
    }
    emit stateChanged();
}

void PstRotatorListener::setEnabled(bool on)
{
    AppSettings::instance().setValue(QString::fromLatin1(kEnabledKey),
                                     on ? QStringLiteral("True") : QStringLiteral("False"));
    m_enabled = on;
    if (on) {
        bindSocket();
    } else {
        closeSocket();
    }
    emit stateChanged();
}

void PstRotatorListener::setPort(quint16 port)
{
    const int clamped = qBound(kMinPort, int(port), kMaxPort);
    AppSettings::instance().setValue(QString::fromLatin1(kPortKey), clamped);
    if (clamped == m_port && (!m_enabled || m_state == State::Listening)) {
        return;
    }
    m_port = static_cast<quint16>(clamped);
    if (m_enabled) {
        bindSocket();
    }
    emit stateChanged();
}

void PstRotatorListener::bindSocket(bool quiet)
{
    closeSocket();
#ifdef Q_OS_WIN
    quint32 holder = 0;
    if (anotherProgramHoldsPort(m_port, &holder)) {
        if (!quiet) {
            qCWarning(lcPstRotator) << "cannot listen on 127.0.0.1 port" << m_port
                                    << ": process" << holder << "already holds it";
        }
        m_state = State::PortInUse;
        m_retryTimer->start();
        return;
    }
#endif
    auto socket = std::make_unique<QUdpSocket>();
    // DontShareAddress and no ReuseAddressHint: a port another program
    // (PstRotator itself, say) already holds must show as in use, not be
    // shared so that each program hears only some of the commands.
    if (!socket->bind(QHostAddress(QHostAddress::LocalHost), m_port,
                      QAbstractSocket::DontShareAddress)) {
        if (!quiet) {
            qCWarning(lcPstRotator) << "cannot listen on 127.0.0.1 port" << m_port << ":"
                                    << socket->errorString();
        }
        if (socket->error() != QAbstractSocket::AddressInUseError) {
            m_bindFailure = plainBindFailure(socket->error(), socket->errorString());
        }
        m_state = State::PortInUse;
        // Tried again until the port frees (or the box is unticked).
        m_retryTimer->start();
        return;  // the socket is never left half-open
    }
    socket->setParent(this);
    m_socket = socket.release();
    connect(m_socket, &QUdpSocket::readyRead, this, &PstRotatorListener::readPending);
    m_state = State::Listening;
    if (quiet) {
        qCInfo(lcPstRotator) << "listening on 127.0.0.1 port" << m_port
                             << "now that it is free";
    }
}

void PstRotatorListener::retryBind()
{
    if (!m_enabled || m_state != State::PortInUse) {
        m_retryTimer->stop();
        return;
    }
    const QString before = statusText();
    bindSocket(true);
    if (m_state != State::PortInUse || statusText() != before) {
        emit stateChanged();
    }
}

void PstRotatorListener::setRetryIntervalForTesting(int ms)
{
    m_retryTimer->setInterval(ms);
}

void PstRotatorListener::closeSocket()
{
    if (m_socket != nullptr) {
        m_socket->close();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_retryTimer->stop();
    m_state = State::Off;
    m_bindFailure.clear();
    m_lastEvent = Event::None;
    m_lastAzimuthDeg = -1.0;
    m_lastElevationOnlyDeg = -1.0;
    m_lastReason.clear();
    m_lastTime.clear();
    m_pendingCommandId = 0;
}

void PstRotatorListener::readPending()
{
    if (m_socket == nullptr) {
        return;
    }
    while (m_socket != nullptr && m_socket->hasPendingDatagrams()) {
        if (m_socket->pendingDatagramSize() > kMaxDatagramBytes) {
            m_socket->receiveDatagram(0);  // drop it
            continue;
        }
        const QNetworkDatagram datagram = m_socket->receiveDatagram();
        // Only programs on this computer are heard.
        if (!datagram.senderAddress().isLoopback()) {
            qCDebug(lcPstRotator) << "ignored a datagram from" << datagram.senderAddress();
            continue;
        }
        handleDatagram(datagram.data());
    }
}

bool PstRotatorListener::parse(const QByteArray& datagram, Command* out)
{
    QString text = QString::fromUtf8(datagram);
    // Some senders end a datagram with a NUL; it is not part of the command.
    while (text.endsWith(QChar(0))) {
        text.chop(1);
    }
    text = text.trimmed();
    static const QLatin1String kOpen("<PST>");
    static const QLatin1String kClose("</PST>");
    if (!text.startsWith(kOpen) || !text.endsWith(kClose)
        || text.size() < kOpen.size() + kClose.size()) {
        return false;
    }
    QString body = text.mid(kOpen.size(), text.size() - kOpen.size() - kClose.size());

    // One or more of the three tags, case-sensitive as sent, with nothing
    // else between them but white space.
    static const QRegularExpression kTag(
        QStringLiteral("^\\s*<(AZIMUTH|ELEVATION|STOP)>([^<]*)</\\1>\\s*"));
    Command cmd;
    bool any = false;
    while (!body.trimmed().isEmpty()) {
        const QRegularExpressionMatch m = kTag.match(body);
        if (!m.hasMatch()) {
            return false;
        }
        const QString tag = m.captured(1);
        const QString value = m.captured(2).trimmed();
        if (tag == QLatin1String("STOP")) {
            if (value != QLatin1String("1")) {
                return false;
            }
            cmd.stop = true;
        } else {
            bool ok = false;
            const double v = value.toDouble(&ok);
            if (!ok || !std::isfinite(v)) {
                return false;
            }
            if (tag == QLatin1String("AZIMUTH")) {
                // Reduced into 0 to under 360 here, so -1 keeps meaning
                // "no azimuth" (-90 is 270).
                cmd.azimuthDeg = wrapAzimuth(v);
            } else {
                // No rotor turns below the horizon, and -1 means "no
                // elevation".
                if (v < 0.0) {
                    return false;
                }
                cmd.elevationDeg = v;
            }
        }
        any = true;
        body = body.mid(m.capturedLength(0));
    }
    if (!any) {
        return false;
    }
    if (out != nullptr) {
        *out = cmd;
    }
    return true;
}

void PstRotatorListener::handleDatagram(const QByteArray& datagram)
{
    Command cmd;
    if (!parse(datagram, &cmd)) {
        qCDebug(lcPstRotator) << "ignored a datagram that is not a PstRotator command,"
                              << datagram.size() << "bytes";
        return;
    }
    RotorCommandSink* commands = sink();
    if (commands == nullptr) {
        qCDebug(lcPstRotator) << "no rotor to command";
        return;
    }
    QString why;
    if (cmd.stop) {
        if (commands->requestStopRotor(&why)) {
            record(Event::Stopped, -1.0, -1.0, QString());
            m_pendingCommandId = commands->lastRotorCommandId();
        } else {
            record(Event::StopRefused, -1.0, -1.0, why);
        }
        return;
    }

    const bool azEl = !m_rotor.isNull()
        && m_rotor->axes() == RotorLink::RotorModel::Axes::AzimuthElevation;
    double azimuth = -1.0;
    double elevation = azEl ? cmd.elevationDeg : -1.0;
    // The status line names the elevation when it was sent alone.
    double elevationOnly = -1.0;
    if (cmd.azimuthDeg >= 0.0) {
        azimuth = cmd.azimuthDeg;  // parse() reduced it into 0 to under 360
    } else {
        // Elevation alone: only an az/el rotor turns in elevation, and it
        // keeps its azimuth (where it is turning to, if it is moving).
        if (!azEl || cmd.elevationDeg < 0.0) {
            qCDebug(lcPstRotator) << "elevation ignored: the rotor turns in azimuth only";
            return;
        }
        double held = -1.0;
        if (m_rotor->motion() != RotorLink::RotorModel::Motion::Stopped) {
            held = m_rotor->targetAzimuthDeg();
        }
        if (held < 0.0) {
            held = m_rotor->azimuthDeg();
        }
        if (held < 0.0) {
            qCDebug(lcPstRotator) << "elevation ignored: the rotor's azimuth is not known";
            return;
        }
        azimuth = wrapAzimuth(held);
        elevationOnly = cmd.elevationDeg;
    }

    if (commands->requestRotorTarget(azimuth, elevation, &why)) {
        record(Event::Aimed, azimuth, elevationOnly, QString());
        m_pendingCommandId = commands->lastRotorCommandId();
    } else {
        record(Event::AimRefused, azimuth, elevationOnly, why);
    }
}

void PstRotatorListener::commandFinished(quint32 commandId, bool accepted,
                                         const QString& reason)
{
    if (commandId == 0 || commandId != m_pendingCommandId) {
        return;
    }
    m_pendingCommandId = 0;
    if (accepted || m_state != State::Listening) {
        return;
    }
    // The Core refused what the status line reported as sent: the same
    // aim (or stop), now with the Core's reason, in the warning style.
    if (m_lastEvent == Event::Aimed) {
        record(Event::AimRefused, m_lastAzimuthDeg, m_lastElevationOnlyDeg, reason);
    } else if (m_lastEvent == Event::Stopped) {
        record(Event::StopRefused, -1.0, -1.0, reason);
    }
}

void PstRotatorListener::record(Event event, double azimuthDeg, double elevationOnlyDeg,
                                const QString& reason)
{
    // A new command (or a refusal) ends the wait on the one before.
    m_pendingCommandId = 0;
    m_lastEvent = event;
    m_lastAzimuthDeg = azimuthDeg;
    m_lastElevationOnlyDeg = elevationOnlyDeg;
    m_lastReason = reason;
    m_lastTime = QLocale().toString(QTime::currentTime(), QLocale::ShortFormat);
    emit stateChanged();
}

bool PstRotatorListener::lastCommandRefused() const
{
    return m_state == State::Listening
        && (m_lastEvent == Event::AimRefused || m_lastEvent == Event::StopRefused);
}

QString PstRotatorListener::statusText() const
{
    switch (m_state) {
    case State::Off:
        return tr("Off.");
    case State::PortInUse:
        if (!m_bindFailure.isEmpty()) {
            return tr("Could not listen on port %1: %2. Trying again every few seconds.")
                .arg(m_port)
                .arg(m_bindFailure);
        }
        return tr("Port %1 is already in use by another program, perhaps PstRotator. "
                  "Close that program or choose another port. Listening starts by itself "
                  "once the port is free.")
            .arg(m_port);
    case State::Listening:
        break;
    }
    QString text = tr("Listening on port %1.").arg(m_port);
    // An elevation sent alone reads as one ("elevation 30°"), not as the
    // azimuth the rotor kept.
    const QString heading = m_lastElevationOnlyDeg >= 0.0
        ? tr("elevation %1")
              .arg(QString::number(std::lround(m_lastElevationOnlyDeg)) + QChar(0x00B0))
        : SpotBeamTurner::degreesText(m_lastAzimuthDeg);
    const QString why = m_lastReason.isEmpty() ? tr("the rotor did not say why.")
                                               : afterColon(m_lastReason);
    switch (m_lastEvent) {
    case Event::None:
        break;
    case Event::Aimed:
        text += QLatin1Char(' ')
            + tr("Last aim: %1 from another program at %2.").arg(heading, m_lastTime);
        break;
    case Event::Stopped:
        text += QLatin1Char(' ') + tr("Stopped by another program at %1.").arg(m_lastTime);
        break;
    case Event::AimRefused:
        text += QLatin1Char(' ')
            + tr("Last aim (%1 from another program) was not carried out: %2")
                  .arg(heading, why);
        break;
    case Event::StopRefused:
        text += QLatin1Char(' ')
            + tr("Last stop from another program was not carried out: %1").arg(why);
        break;
    }
    return text;
}

} // namespace NereusSDR
