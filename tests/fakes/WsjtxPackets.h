// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test double.
#pragma once
#include <QByteArray>
#include <QDataStream>
#include <QDateTime>
#include <QList>
#include <QString>
#include <QTimeZone>

#include <functional>

namespace NereusSDR::Test {

// A contact as WSJT-X tells of it, in message 5 and in message 12.
struct WsjtxContact {
    QString call{QStringLiteral("K1ABCD")};
    QString grid{QStringLiteral("FN31")};
    quint64 hz{14075320};
    QString mode{QStringLiteral("FT8")};
    QString sent{QStringLiteral("-10")}, received{QStringLiteral("-12")}, power{QStringLiteral("100")};
    QString comment, name;
    QDateTime on{QDate(2026, 12, 20), QTime(18, 30, 15, 250), QTimeZone::utc()};
    QDateTime off{QDate(2026, 12, 20), QTime(18, 31, 45), QTimeZone::utc()};
    QString operatorCall, myCall{QStringLiteral("N0TEST")}, myGrid{QStringLiteral("EM85")};
    QString exchangeSent, exchangeReceived, propagation;
    QByteArray moreAdif; // Fields that only message 12 has.
};

inline void putText(QDataStream& out, const QString& text)
{
    const QByteArray bytes = text.toUtf8();
    out << quint32(bytes.size());
    out.writeRawData(bytes.constData(), int(bytes.size()));
}

inline QByteArray wsjtxPacket(quint32 type, const std::function<void(QDataStream&)>& body = {}, quint32 schema = 3,
                              quint32 magic = 0xadbccbda)
{
    QByteArray packet;
    QDataStream out(&packet, QIODevice::WriteOnly);
    out.setByteOrder(QDataStream::BigEndian);
    out << magic << schema << type;
    putText(out, QStringLiteral("WSJT-X"));
    if (body) { body(out); }
    return packet;
}

inline void putTime(QDataStream& out, const QDateTime& time)
{
    out << qint64(time.date().toJulianDay()) << quint32(time.time().msecsSinceStartOfDay()) << quint8(1);
}

inline QByteArray wsjtxLogged(const WsjtxContact& c, quint32 schema = 3, quint32 magic = 0xadbccbda)
{
    return wsjtxPacket(5, [&c](QDataStream& out) {
        putTime(out, c.off);
        putText(out, c.call);
        putText(out, c.grid);
        out << c.hz;
        for (const QString& text : {c.mode, c.sent, c.received, c.power, c.comment, c.name}) { putText(out, text); }
        putTime(out, c.on);
        for (const QString& text : {c.operatorCall, c.myCall, c.myGrid, c.exchangeSent, c.exchangeReceived, c.propagation}) {
            putText(out, text);
        }
    }, schema, magic);
}

inline QByteArray wsjtxAdif(const WsjtxContact& c, quint32 schema = 3)
{
    QByteArray adif = "\n<adif_ver:5>3.1.0\n<programid:6>WSJT-X\n<EOH>\n";
    const auto put = [&adif](const char* name, const QString& value) {
        const QByteArray bytes = value.toUtf8();
        if (!bytes.isEmpty()) { adif += '<' + QByteArray(name) + ':' + QByteArray::number(bytes.size()) + '>' + bytes + ' '; }
    };
    put("call", c.call);
    put("gridsquare", c.grid);
    const bool ofMfsk = c.mode == u"FT4" || c.mode == u"Q65";
    put("mode", ofMfsk ? QStringLiteral("MFSK") : c.mode);
    if (ofMfsk) { put("submode", c.mode); }
    put("rst_sent", c.sent);
    put("rst_rcvd", c.received);
    put("qso_date", c.on.toString(QStringLiteral("yyyyMMdd")));
    put("time_on", c.on.toString(QStringLiteral("HHmmss")));
    put("qso_date_off", c.off.toString(QStringLiteral("yyyyMMdd")));
    put("time_off", c.off.toString(QStringLiteral("HHmmss")));
    put("band", QStringLiteral("20m"));
    put("freq", QString::number(double(c.hz) / 1e6, 'f', 6));
    put("station_callsign", c.myCall);
    put("my_gridsquare", c.myGrid);
    put("tx_pwr", c.power);
    adif += c.moreAdif + " <EOR>";
    return wsjtxPacket(12, [&adif](QDataStream& out) { putText(out, QString::fromUtf8(adif)); }, schema);
}

} // namespace NereusSDR::Test
