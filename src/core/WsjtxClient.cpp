// SPDX-License-Identifier: GPL-3.0-or-later
//
// NereusSDR - WSJT-X UDP multicast client (implementation)
//
// Ported from AetherSDR src/core/WsjtxClient.cpp [@0cd4559].
// AetherSDR is (C) its contributors and is licensed GPL-3.0-or-later
// (see https://github.com/ten9876/AetherSDR/blob/main/LICENSE).
//
// Modification history (NereusSDR):
//   2026-12-28  J.J. Boyd / KG4VCF  A decode's spot carries its mode.
//                                  AI-assisted transformation via Anthropic
//                                  Claude Code.
//   2026-12-27  J.J. Boyd / KG4VCF  With a profile, the log file is the
//                                  profile's own. AI-assisted transformation
//                                  via Anthropic Claude Code.
//   2026-05-10  J.J. Boyd / KG4VCF  Phase 3J-2 Task B4. Initial port.
//                                    See WsjtxClient.h for full
//                                    attribution notes. Binary protocol
//                                    parser (magic 0xADBCCBDA check,
//                                    big-endian QDataStream, Status type
//                                    1 + Decode type 2 messages), the
//                                    Status->dial-freq state update, the
//                                    Decode->DxSpot field mapping
//                                    (freqMhz = (dial + delta) / 1e6,
//                                    spotterCall = "WSJT-X", source =
//                                    "WSJT-X", comment = message
//                                    trimmed, utcTime from timeMs), the
//                                    skip-non-new and skip-low-confidence
//                                    gates, and the extractCallsign()
//                                    logic for all WSJT-X message
//                                    families (CQ / CQ DX / CQ POTA /
//                                    CQ continent / directed +report /
//                                    R-report / RR73) are byte-for-byte
//                                    from upstream. AI tooling:
//                                    Anthropic Claude Code.
//   2026-12-22  J.J. Boyd / KG4VCF  Logged contacts and the limits on what
//                                    is read; see WsjtxClient.h.
//                                    AI-assisted via Anthropic Claude Code.

#include "WsjtxClient.h"
#include "AppSettings.h"
#include "AdifLog.h"
#include "LogCategories.h"
#include "logbook/ContactFields.h"

#include <QDataStream>
#include <QNetworkInterface>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <QTimeZone>

namespace NereusSDR {

// NereusSDR-original: what a logged contact is read with. The packets come from
// the network, so every length is checked against what is there before anything
// is made for it. The layout is that of WSJT-X, Network/NetworkMessage.hpp
// [wsjtx-2.7.0]; none of its code is used.
namespace {

constexpr qsizetype kLargestDatagram = 65535; // UDP has no larger one.
constexpr qsizetype kLongestText = 1024;
constexpr qsizetype kLongestAdif = 16 * 1024;
constexpr qint64 kLeftOutQuietMs = 60 * 1000;
constexpr quint32 kNoText = 0xffffffff;

bool readBytes(QDataStream& ds, QByteArray& out, qsizetype most)
{
    out.clear();
    quint32 length = 0;
    ds >> length;
    if (ds.status() != QDataStream::Ok) { return false; }
    if (length == kNoText) { return true; }
    if (qint64(length) > most || qint64(length) > ds.device()->bytesAvailable()) { return false; }
    out.resize(qsizetype(length));
    return ds.readRawData(out.data(), int(length)) == int(length);
}

bool readText(QDataStream& ds, QString& out)
{
    QByteArray bytes;
    if (!readBytes(ds, bytes, kLongestText)) { return false; }
    out = QString::fromUtf8(bytes);
    out.removeIf([](QChar c) { return c.category() == QChar::Other_Control; });
    out = out.trimmed();
    return true;
}

// What another program wrote as one line each, as readText() leaves it.
void cleanWords(LogEntry& entry)
{
    const auto clean = [](QString& text) {
        text.removeIf([](QChar c) { return c.category() == QChar::Other_Control; });
        text = text.trimmed();
    };
    for (QString LogEntry::*field : {&LogEntry::call, &LogEntry::band, &LogEntry::mode, &LogEntry::submode, &LogEntry::rstSent, &LogEntry::rstRcvd,
                                      &LogEntry::gridSquare, &LogEntry::myGridSquare, &LogEntry::mySotaRef, &LogEntry::sotaRef,
                                      &LogEntry::myPotaRef, &LogEntry::potaRef, &LogEntry::name, &LogEntry::qth, &LogEntry::country,
                                      &LogEntry::comment}) { clean(entry.*field); }
    for (auto& extra : entry.extras) { clean(extra.second); }
}

// Whole seconds in UTC, as ADIF has them. No time at all is an invalid one.
bool readTime(QDataStream& ds, QDateTime& out)
{
    qint64 day = 0;
    quint32 ms = 0;
    quint8 zone = 0;
    ds >> day >> ms >> zone;
    qint32 offset = 0;
    if (zone == 2) { ds >> offset; }
    // WSJT-X does not send the last kind, a named time zone.
    if (ds.status() != QDataStream::Ok || zone > 2) { return false; }
    out = {};
    constexpr quint32 kDayMs = 24 * 60 * 60 * 1000;
    const QDate date = QDate::fromJulianDay(day);
    const QTimeZone at = zone == 0 ? QTimeZone::systemTimeZone() : zone == 1 ? QTimeZone::utc() : QTimeZone(offset);
    if (!date.isValid() || date.year() < 1900 || date.year() > 9999 || ms >= kDayMs || !at.isValid()) { return true; }
    const QDateTime time(date, QTime::fromMSecsSinceStartOfDay(int(ms)), at);
    if (time.isValid()) { out = QDateTime::fromSecsSinceEpoch(time.toSecsSinceEpoch(), QTimeZone::utc()); }
    return true;
}

// Entered by hand in WSJT-X, with or without a unit.
double wattsIn(const QString& text)
{
    static const QRegularExpression power(QStringLiteral("^([0-9]{1,6}(?:\\.[0-9]{1,6})?)\\s*(mW|W)?$"),
                                          QRegularExpression::CaseInsensitiveOption);
    const QRegularExpressionMatch match = power.match(text);
    if (!match.hasMatch()) { return 0.0; }
    const double value = match.captured(1).toDouble();
    return match.captured(2).size() == 2 ? value / 1000.0 : value;
}

// The two messages of one contact have to give the same callsign, time, band
// and mode. False when it is no contact.
bool settle(LogEntry& entry)
{
    entry.call = entry.call.trimmed().toUpper();
    entry.mode = entry.mode.trimmed().toUpper();
    entry.submode = entry.submode.trimmed().toUpper();
    // ADIF has these as submodes. Message 5 names them alone.
    static const QSet<QString> kOfMfsk{QStringLiteral("FT4"), QStringLiteral("FST4"), QStringLiteral("FST4W"),
                                       QStringLiteral("Q65"), QStringLiteral("JS8")};
    if (kOfMfsk.contains(entry.mode)) {
        entry.submode = entry.mode;
        entry.mode = QStringLiteral("MFSK");
    }
    LogEntry who;
    who.call = entry.call;
    who.timeOn = entry.timeOn;
    who.band = QStringLiteral("20m");
    if (!ContactFields::problems(who).isEmpty()) { return false; }
    // Outside the bands there is no band, whatever the message calls it.
    if (entry.freqMHz > 0.0) {
        entry.band = ContactFields::bandOf(entry.freqMHz);
    } else {
        entry.freqMHz = 0.0;
        who.band = ContactFields::normalized(QStringLiteral("BAND"), entry.band);
        entry.band = who.band.isEmpty() || !ContactFields::problems(who).isEmpty() ? QString() : who.band;
    }
    who.band = QStringLiteral("20m");
    who.gridSquare = ContactFields::normalized(QStringLiteral("GRIDSQUARE"), entry.gridSquare);
    entry.gridSquare = ContactFields::problems(who).isEmpty() ? who.gridSquare : QString();
    return true;
}

// What another program may say about a contact, besides what LogEntry has.
// Confirmations and this program's own details are not for it to set.
bool isForContact(const QString& adifName)
{
    static const QSet<QString> kNames{
        QStringLiteral("QSO_DATE_OFF"), QStringLiteral("TIME_OFF"), QStringLiteral("STATION_CALLSIGN"),
        QStringLiteral("OPERATOR"), QStringLiteral("PROP_MODE"), QStringLiteral("SAT_NAME"), QStringLiteral("SAT_MODE"),
        QStringLiteral("FREQ_RX"), QStringLiteral("BAND_RX"), QStringLiteral("CONTEST_ID"), QStringLiteral("SRX"),
        QStringLiteral("STX"), QStringLiteral("SRX_STRING"), QStringLiteral("STX_STRING"), QStringLiteral("ARRL_SECT"),
        QStringLiteral("CLASS"), QStringLiteral("CHECK"), QStringLiteral("PRECEDENCE"), QStringLiteral("STATE")};
    return kNames.contains(adifName);
}

} // namespace

// From AetherSDR src/core/WsjtxClient.cpp:14-19 [@0cd4559]
WsjtxClient::WsjtxClient(QObject* parent)
    : QObject(parent)
    , m_socket(new QUdpSocket(this))
{
    connect(m_socket, &QUdpSocket::readyRead, this, &WsjtxClient::onReadyRead);
}

// From AetherSDR src/core/WsjtxClient.cpp:21-25 [@0cd4559]
WsjtxClient::~WsjtxClient()
{
    stopListening();
    m_logFile.close();
}

// From AetherSDR src/core/WsjtxClient.cpp:27-31 [@0cd4559]
//
// NereusSDR uses Qt's AppConfigLocation (which already lands under
// "NereusSDR/" when QCoreApplication::organizationName/applicationName
// are set) instead of AetherSDR's GenericConfigLocation +
// "AetherSDR/...". This keeps the file co-located with the rest of
// NereusSDR's per-user state, mirroring the SpotCollectorClient (B1),
// PotaClient (B2), and DxClusterClient (B3) ports.
// 2026-12-27: with a profile the file is the profile's own
// (AppSettings::profileFilePath), so it is not another profile's to empty.
QString WsjtxClient::logFilePath() const
{
    return AppSettings::profileFilePath(QStringLiteral("wsjtx.log"));
}

// From AetherSDR src/core/WsjtxClient.cpp:33-72 [@0cd4559]
void WsjtxClient::startListening(const QString& address, quint16 port)
{
    if (m_listening) return;

    m_port = port;
    m_bindAddr = QHostAddress(address);
    m_isMulticast = m_bindAddr.isMulticast();

    qCDebug(lcSpots) << "WsjtxClient: binding to" << address << ":" << port
             << (m_isMulticast ? "(multicast)" : "(unicast)");

    // NereusSDR: WSJT-X on this computer only, when that is what was asked for.
    if (!m_socket->bind(m_bindAddr.isLoopback() ? m_bindAddr : QHostAddress(QHostAddress::AnyIPv4), port,
                        QAbstractSocket::ShareAddress | QAbstractSocket::ReuseAddressHint)) {
        qCWarning(lcSpots) << "WsjtxClient: bind failed:" << m_socket->errorString();
        return;
    }

    if (m_isMulticast) {
        if (!m_socket->joinMulticastGroup(m_bindAddr)) {
            qCWarning(lcSpots) << "WsjtxClient: joinMulticastGroup failed:" << m_socket->errorString();
            m_socket->close();
            return;
        }
    }

    // Open log file (truncate on each start)
    m_logFile.close();
    m_logFile.setFileName(logFilePath());
    QDir().mkpath(QFileInfo(m_logFile).absolutePath());
    if (m_logFile.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        m_logFile.write(QString("--- WSJT-X listener started at %1 on %2:%3 ---\n")
            .arg(QDateTime::currentDateTimeUtc().toString("yyyy-MM-dd HH:mm:ss UTC"),
                 address).arg(port).toUtf8());
        m_logFile.flush();
    }

    m_listening = true;
    qCDebug(lcSpots) << "WsjtxClient: listening on" << address << ":" << port;
    emit listening();
}

// From AetherSDR src/core/WsjtxClient.cpp:74-82 [@0cd4559]
void WsjtxClient::stopListening()
{
    if (!m_listening) return;
    if (m_isMulticast)
        m_socket->leaveMulticastGroup(m_bindAddr);
    m_socket->close();
    m_listening = false;
    emit stopped();
}

// ── UDP read ────────────────────────────────────────────────────────────────

// From AetherSDR src/core/WsjtxClient.cpp:86-94 [@0cd4559]
void WsjtxClient::onReadyRead()
{
    while (m_socket->hasPendingDatagrams()) {
        QByteArray data;
        // NereusSDR: the size is checked before anything is made for it.
        const qint64 size = m_socket->pendingDatagramSize();
        if (size < 0 || size > kLargestDatagram) {
            char none = 0;
            m_socket->readDatagram(&none, 1); // The rest of it is dropped.
            leaveOut("it is too large");
            continue;
        }
        data.resize(static_cast<int>(size));
        data.resize(qMax<qint64>(0, m_socket->readDatagram(data.data(), data.size())));
        parseMessage(data);
    }
}

// From AetherSDR src/core/WsjtxClient.cpp:96-111 [@0cd4559]
void WsjtxClient::parseMessage(const QByteArray& data)
{
    if (data.size() > kLargestDatagram) {
        leaveOut("it is too large");
        return;
    }
    QDataStream ds(data);
    ds.setByteOrder(QDataStream::BigEndian);

    quint32 magic, schema, msgType;
    ds >> magic >> schema >> msgType;

    if (ds.status() != QDataStream::Ok || magic != WsjtxMagic) {
        leaveOut("it is not from WSJT-X");
        return;
    }
    // Version 1 writes times in another way, and a later one is not known.
    if (schema != 2 && schema != 3) {
        leaveOut("its version cannot be read");
        return;
    }
    emit heard();

    switch (msgType) {
    case 1:  parseStatus(ds);  break;  // Status — dial freq, mode
    case 2:  parseDecode(ds);  break;  // Decode — the spots
    case 5:  parseLogged(ds);  break;      // QSO Logged
    case 12: parseLoggedAdif(ds);  break;  // Logged ADIF, the same contact
    default: break;
    }
}

// ── Status message (type 1) — track dial frequency ──────────────────────────

// From AetherSDR src/core/WsjtxClient.cpp:115-130 [@0cd4559]
void WsjtxClient::parseStatus(QDataStream& ds)
{
    QString id;
    if (!readQString(ds, id)) return;

    quint64 dialFreq;
    ds >> dialFreq;  // dial frequency in Hz

    QString mode;
    if (!readQString(ds, mode)) return;

    m_dialFreqHz = static_cast<double>(dialFreq);
    m_mode = mode;

    emit statusReceived(id, m_dialFreqHz, mode);
}

// ── Decode message (type 2) — extract spots ─────────────────────────────────

// From AetherSDR src/core/WsjtxClient.cpp:134-195 [@0cd4559]
void WsjtxClient::parseDecode(QDataStream& ds)
{
    // Fields: Id(QString), New(bool), Time(uint32), SNR(int32),
    //         DeltaTime(double), DeltaFreq(uint32), Mode(QString),
    //         Message(QString), LowConfidence(bool), OffAir(bool)

    QString id;
    if (!readQString(ds, id)) return;

    bool isNew;
    if (!readBool(ds, isNew)) return;
    if (!isNew) return;  // skip replayed decodes

    quint32 timeMs;
    qint32 snr;
    double deltaTime;
    quint32 deltaFreqHz;
    ds >> timeMs >> snr >> deltaTime >> deltaFreqHz;

    QString mode;
    if (!readQString(ds, mode)) return;

    QString message;
    if (!readQString(ds, message)) return;

    bool lowConfidence;
    if (!readBool(ds, lowConfidence)) return;
    // Skip low-confidence decodes
    if (lowConfidence) return;

    // Extract callsign from the decoded message
    QString call = extractCallsign(message);
    if (call.isEmpty()) return;

    // Calculate actual frequency: dial + audio offset
    double freqHz = m_dialFreqHz + deltaFreqHz;
    double freqMhz = freqHz / 1.0e6;

    // Build the spot
    DxSpot spot;
    spot.dxCall = call;
    spot.freqMhz = freqMhz;
    spot.spotterCall = "WSJT-X";
    spot.comment = message.trimmed();
    spot.utcTime = QTime::fromMSecsSinceStartOfDay(static_cast<int>(timeMs));
    spot.source = "WSJT-X";
    spot.snr = snr;
    // NereusSDR addition. The mode by name is in the Status message; the
    // decode's own mode field, read above, does not have the name.
    spot.mode = m_mode.trimmed().toUpper();

    // Log the decode
    QString logLine = QString("%1  %2  %3 kHz  %4 dB  %5")
        .arg(spot.utcTime.toString("HH:mm:ss"),
             call,
             QString::number(freqMhz * 1000.0, 'f', 1),
             QString::number(snr),
             message);
    if (m_logFile.isOpen()) {
        m_logFile.write((logLine + "\n").toUtf8());
        m_logFile.flush();
    }
    emit rawLineReceived(logLine);
    emit spotReceived(spot);
}

// ── Logged contacts (types 5 and 12), NereusSDR-original ────────────────────

void WsjtxClient::parseLogged(QDataStream& ds)
{
    WsjtxLogged out;
    LogEntry& entry = out.entry;
    QDateTime off;
    quint64 hz = 0;
    QString power, operatorCall, stationCall, exchangeSent, exchangeReceived, propagation;
    const auto text = [&ds](QString& field) { return readText(ds, field); };
    const auto number = [&ds](quint64& field) {
        ds >> field;
        return ds.status() == QDataStream::Ok;
    };
    // In this order. More at the end is allowed, less is not.
    const bool whole = text(out.id) && readTime(ds, off) && text(entry.call) && text(entry.gridSquare) && number(hz)
        && text(entry.mode) && text(entry.rstSent) && text(entry.rstRcvd) && text(power) && text(entry.comment)
        && text(entry.name) && readTime(ds, entry.timeOn) && text(operatorCall) && text(stationCall)
        && text(entry.myGridSquare) && text(exchangeSent) && text(exchangeReceived) && text(propagation);
    if (!whole) {
        leaveOut("a logged contact in it is damaged");
        return;
    }
    if (!entry.timeOn.isValid()) { entry.timeOn = off; }
    entry.freqMHz = static_cast<double>(hz) / 1e6;
    entry.txPowerW = wattsIn(power);
    const auto put = [&entry](const char* name, const QString& value) {
        if (!value.isEmpty()) { entry.extras.append(qMakePair(QString::fromLatin1(name), value)); }
    };
    if (off.isValid()) {
        put("QSO_DATE_OFF", off.toString(QStringLiteral("yyyyMMdd")));
        put("TIME_OFF", off.toString(QStringLiteral("HHmmss")));
    }
    put("OPERATOR", operatorCall.toUpper());
    put("STATION_CALLSIGN", stationCall.toUpper());
    put("STX_STRING", exchangeSent);
    put("SRX_STRING", exchangeReceived);
    put("PROP_MODE", propagation.toUpper());
    if (!settle(entry)) {
        leaveOut("a logged contact in it has no callsign or no time");
        return;
    }
    emit contactLogged(out);
}

void WsjtxClient::parseLoggedAdif(QDataStream& ds)
{
    WsjtxLogged out;
    QByteArray adif;
    if (!readText(ds, out.id) || !readBytes(ds, adif, kLongestAdif)) {
        leaveOut("a logged contact in it is damaged");
        return;
    }
    const QVector<LogEntry> contacts = AdifLog::parse(adif);
    if (contacts.size() != 1) {
        leaveOut("a logged contact in it is damaged");
        return;
    }
    out.entry = contacts.first();
    cleanWords(out.entry);
    out.entry.uploadedToQrz = false;
    out.entry.extras.removeIf([](const auto& field) { return !isForContact(field.first); });
    if (!settle(out.entry)) {
        leaveOut("a logged contact in it has no callsign or no time");
        return;
    }
    emit contactLogged(out);
}

void WsjtxClient::leaveOut(const char* why)
{
    if (m_leftOut.isValid() && m_leftOut.elapsed() < kLeftOutQuietMs) { return; }
    m_leftOut.start();
    qCInfo(lcSpots) << "WsjtxClient: left out a packet:" << why;
}

// ── Callsign extraction from WSJT-X message text ───────────────────────────

// From AetherSDR src/core/WsjtxClient.cpp:199-236 [@0cd4559]
QString WsjtxClient::extractCallsign(const QString& message) const
{
    // WSJT-X message formats:
    //   "CQ W1AW FN42"           — CQ call, extract W1AW
    //   "CQ DX JA1ABC PM95"      — CQ DX, extract JA1ABC
    //   "CQ POTA K1ABC FN42"     — CQ directed, extract K1ABC
    //   "CQ NA W1AW FN42"        — CQ continent, extract W1AW
    //   "W1AW K1ABC +05"         — directed call, extract W1AW (first callsign)
    //   "W1AW K1ABC R-10"        — report, extract W1AW
    //   "W1AW K1ABC RR73"        — confirmation
    // We want to spot the OTHER station (not us). For CQ messages, that's the
    // caller. For directed messages, that's the first callsign.

    static const QRegularExpression callRx(R"(\b([A-Z0-9]{1,3}[0-9][A-Z0-9]{0,3}[A-Z])\b)");
    QStringList parts = message.trimmed().split(' ', Qt::SkipEmptyParts);

    if (parts.isEmpty()) return {};

    // CQ message: "CQ [modifier] CALLSIGN [GRID]"
    if (parts[0] == "CQ") {
        // Skip CQ and any modifier (DX, POTA, NA, SA, EU, AS, AF, OC, TEST, etc.)
        for (int i = 1; i < parts.size(); ++i) {
            auto m = callRx.match(parts[i]);
            if (m.hasMatch())
                return m.captured(1);
        }
        return {};
    }

    // Directed message: "MYCALL THEIRCALL report" — second word is who's calling
    if (parts.size() >= 2) {
        auto m = callRx.match(parts[1]);
        if (m.hasMatch())
            return m.captured(1);
    }

    return {};
}

// ── QDataStream helpers ─────────────────────────────────────────────────────

// From AetherSDR src/core/WsjtxClient.cpp:240-255 [@0cd4559]
bool WsjtxClient::readQString(QDataStream& ds, QString& out)
{
    if (ds.atEnd()) return false;
    quint32 len;
    ds >> len;
    if (len == 0xFFFFFFFF) {
        out.clear();
        return true;
    }
    if (len > 10000) return false;  // sanity check
    QByteArray buf(static_cast<int>(len), '\0');
    if (ds.readRawData(buf.data(), static_cast<int>(len)) != static_cast<int>(len))
        return false;
    out = QString::fromUtf8(buf);
    return true;
}

// From AetherSDR src/core/WsjtxClient.cpp:257-264 [@0cd4559]
bool WsjtxClient::readBool(QDataStream& ds, bool& out)
{
    if (ds.atEnd()) return false;
    quint8 v;
    ds >> v;
    out = (v != 0);
    return true;
}

} // namespace NereusSDR
