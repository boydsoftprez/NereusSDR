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
// =================================================================

#include "models/PstRotatorListener.h"

#include "core/AppSettings.h"
#include "models/RotorCommandSink.h"
#include "models/RotorModel.h"
#include "models/SpotBeamTurner.h"

#include <QHostAddress>
#include <QLocale>
#include <QLoggingCategory>
#include <QNetworkDatagram>
#include <QRegularExpression>
#include <QTime>
#include <QUdpSocket>

#include <cmath>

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

void PstRotatorListener::bindSocket()
{
    closeSocket();
    m_socket = new QUdpSocket(this);
    // DontShareAddress and no ReuseAddressHint: a port another program
    // (PstRotator itself, say) already holds must show as in use, not be
    // shared so that each program hears only some of the commands.
    if (!m_socket->bind(QHostAddress(QHostAddress::LocalHost), m_port,
                        QAbstractSocket::DontShareAddress)) {
        qCWarning(lcPstRotator) << "cannot listen on 127.0.0.1 port" << m_port << ":"
                                << m_socket->errorString();
        delete m_socket;  // Qt child, never left half-open
        m_socket = nullptr;
        m_state = State::PortInUse;
        return;
    }
    connect(m_socket, &QUdpSocket::readyRead, this, &PstRotatorListener::readPending);
    m_state = State::Listening;
}

void PstRotatorListener::closeSocket()
{
    if (m_socket != nullptr) {
        m_socket->close();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_state = State::Off;
    m_lastEvent = Event::None;
    m_lastAzimuthDeg = -1.0;
    m_lastReason.clear();
    m_lastTime.clear();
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
            record(Event::Stopped, -1.0, QString());
        } else {
            record(Event::StopRefused, -1.0, why);
        }
        return;
    }

    const bool azEl = !m_rotor.isNull()
        && m_rotor->axes() == RotorLink::RotorModel::Axes::AzimuthElevation;
    double azimuth = -1.0;
    double elevation = azEl ? cmd.elevationDeg : -1.0;
    if (cmd.azimuthDeg >= 0.0) {
        azimuth = wrapAzimuth(cmd.azimuthDeg);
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
    }

    if (commands->requestRotorTarget(azimuth, elevation, &why)) {
        record(Event::Aimed, azimuth, QString());
    } else {
        record(Event::AimRefused, azimuth, why);
    }
}

void PstRotatorListener::record(Event event, double azimuthDeg, const QString& reason)
{
    m_lastEvent = event;
    m_lastAzimuthDeg = azimuthDeg;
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
        return tr("Port %1 is already in use by another program, perhaps PstRotator. "
                  "Close that program or choose another port.")
            .arg(m_port);
    case State::Listening:
        break;
    }
    QString text = tr("Listening on port %1.").arg(m_port);
    const QString heading = SpotBeamTurner::degreesText(m_lastAzimuthDeg);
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
