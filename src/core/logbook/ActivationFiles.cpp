// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original files for Parks on the Air and Summits on
// the Air.
#include "ActivationFiles.h"

#include "ContactFields.h"

#include <QBuffer>
#include <QHash>

#include <algorithm>
#include <functional>
#include <iterator>

namespace NereusSDR::LogFiles {
namespace {

using Program = Activation::Program;

QString upper(const LogContact& contact, const char* field)
{
    return contact.field(QString::fromLatin1(field)).trimmed().toUpper();
}

QString stationOf(const LogContact& contact, const QString& fallback)
{
    const QString said = upper(contact, "STATION_CALLSIGN");
    return said.isEmpty() ? fallback.trimmed().toUpper() : said;
}

QString bandOf(const LogContact& contact)
{
    const QString band = ContactFields::normalized(QStringLiteral("BAND"), contact.entry.band);
    return band.isEmpty() ? ContactFields::bandOf(contact.entry.freqMHz) : band;
}

QByteArray adif(const char* name, const QString& value)
{
    const QByteArray bytes = value.toUtf8();
    if (bytes.isEmpty()) { return {}; }
    return QByteArray("<") + name + ":" + QByteArray::number(bytes.size()) + ">" + bytes + " ";
}

bool canGo(const LogContact& contact, const QString& station)
{
    return !station.isEmpty() && !contact.entry.call.trimmed().isEmpty() && contact.entry.timeOn.isValid()
        && !bandOf(contact).isEmpty() && !contact.entry.mode.trimmed().isEmpty();
}

// What may be in the name of a file on every computer.
QString inName(const QString& text)
{
    QString out = text.trimmed().toUpper();
    for (QChar& letter : out) {
        if (!(letter >= u'A' && letter <= u'Z') && !(letter >= u'0' && letter <= u'9')) { letter = u'-'; }
    }
    return out;
}

QString noCall()
{
    return QStringLiteral("Your callsign is not known. Enter it in Tools > Spot Hub, on the Settings tab.");
}

QByteArray field(QString value)
{
    value.replace(u'\r', u' ').replace(u'\n', u' ').replace(u'"', QStringLiteral("\"\""));
    return "\"" + value.trimmed().toUtf8() + "\"";
}

} // namespace

bool writePota(QIODevice& device, const QVector<LogContact>& contacts, const QString& park, const QString& call, int* written)
{
    QByteArray out = "NereusSDR log for Parks on the Air\n<ADIF_VER:5>3.1.4 <PROGRAMID:9>NereusSDR <EOH>\n";
    int count = 0;
    for (const LogContact& contact : contacts) {
        const QString station = stationOf(contact, call);
        if (!canGo(contact, station) || !Activations::ownPlaces(contact, Program::Pota).contains(park)) { continue; }
        ++count;
        const QDateTime at = contact.entry.timeOn.toUTC();
        const QByteArray record = adif("STATION_CALLSIGN", station) + adif("OPERATOR", upper(contact, "OPERATOR"))
            + adif("CALL", contact.entry.call.trimmed().toUpper()) + adif("QSO_DATE", at.toString(QStringLiteral("yyyyMMdd")))
            + adif("TIME_ON", at.toString(QStringLiteral("HHmmss"))) + adif("BAND", bandOf(contact))
            + adif("MODE", contact.entry.mode.trimmed().toUpper()) + adif("SUBMODE", contact.entry.submode.trimmed().toUpper())
            + adif("MY_SIG", QStringLiteral("POTA")) + adif("MY_SIG_INFO", park);
        const QStringList theirs = Activations::theirPlaces(contact, Program::Pota);
        if (theirs.isEmpty()) { out += record + "<EOR>\n"; }
        for (const QString& other : theirs) {
            out += record + adif("SIG", QStringLiteral("POTA")) + adif("SIG_INFO", other) + "<EOR>\n";
        }
    }
    if (written) { *written = count; }
    return device.write(out) == out.size();
}

QString potaFileName(const QString& call, const QString& park, const QDate& day)
{
    return QStringLiteral("%1@%2-%3.adi").arg(inName(call), inName(park), day.toString(QStringLiteral("yyyyMMdd")));
}

QString sotaBand(const QString& band)
{
    static const QHash<QString, QString> names{
        {"2190m", "VLF"}, {"630m", "VLF"}, {"560m", "VLF"}, {"160m", "1.8MHz"}, {"80m", "3.5MHz"}, {"60m", "5MHz"},
        {"40m", "7MHz"}, {"30m", "10MHz"}, {"20m", "14MHz"}, {"17m", "18MHz"}, {"15m", "21MHz"}, {"12m", "24MHz"},
        {"10m", "28MHz"}, {"6m", "50MHz"}, {"4m", "70MHz"}, {"2m", "144MHz"}, {"1.25m", "220MHz"}, {"70cm", "433MHz"},
        {"33cm", "900MHz"}, {"23cm", "1240MHz"}, {"13cm", "2.3GHz"}, {"9cm", "3.4GHz"}, {"6cm", "5.6GHz"},
        {"3cm", "10GHz"}, {"1.25cm", "24GHz"}, {"6mm", "MICROWAVE"}, {"4mm", "MICROWAVE"}, {"2.5mm", "MICROWAVE"},
        {"2mm", "MICROWAVE"}, {"1mm", "MICROWAVE"}};
    return names.value(band.trimmed().toLower());
}

bool writeSotaCsv(QIODevice& device, const QVector<LogContact>& contacts, const QString& summit, const QString& call, int* written)
{
    QByteArray out;
    int count = 0;
    for (const LogContact& contact : contacts) {
        const QString station = stationOf(contact, call);
        const QString band = sotaBand(bandOf(contact));
        const QStringList own = Activations::ownPlaces(contact, Program::Sota);
        const QString theirs = Activations::theirPlaces(contact, Program::Sota).value(0);
        const bool wanted = summit.isEmpty() ? own.isEmpty() && !theirs.isEmpty() : own.contains(summit);
        if (!wanted || band.isEmpty() || !canGo(contact, station)) { continue; }
        ++count;
        const QDateTime at = contact.entry.timeOn.toUTC();
        const QStringList line{QStringLiteral("V2"), station, summit, at.toString(QStringLiteral("dd/MM/yy")),
                               at.toString(QStringLiteral("HHmm")), band, contact.entry.mode.trimmed().toUpper(),
                               contact.entry.call.trimmed().toUpper(), theirs};
        out += line.join(u',').toUtf8() + ',' + field(contact.entry.comment) + '\n';
    }
    if (written) { *written = count; }
    return device.write(out) == out.size();
}

ActivationFiles activationFiles(const Activation& activation, const QVector<LogContact>& contacts, const QString& call)
{
    ActivationFiles out;
    const QDate day = activation.startUtc.toUTC().date();
    QStringList stations;
    for (const LogContact& contact : contacts) {
        const QString station = stationOf(contact, call);
        if (station.isEmpty()) {
            out.problem = noCall();
            return out;
        }
        if (!stations.contains(station)) { stations << station; }
        const bool noBand = activation.program == Program::Sota && sotaBand(bandOf(contact)).isEmpty();
        if (noBand || !canGo(contact, station)) { ++out.leftOut; }
    }
    const auto add = [&out](const QString& name, const std::function<bool(QIODevice&, int*)>& write) {
        ActivationFiles::File file{name, {}, 0};
        QBuffer buffer(&file.bytes);
        buffer.open(QIODevice::WriteOnly);
        write(buffer, &file.contacts);
        buffer.close();
        if (file.contacts > 0) { out.files.append(file); }
    };
    if (activation.program == Program::Sota) {
        add(QStringLiteral("%1-SOTA-%2-%3.csv").arg(inName(stations.value(0)), inName(activation.reference),
                                                     day.toString(QStringLiteral("yyyyMMdd"))),
            [&](QIODevice& device, int* count) { return writeSotaCsv(device, contacts, activation.reference, call, count); });
    } else {
        for (const QString& park : Activations::placesIn(activation.reference)) {
            for (const QString& station : std::as_const(stations)) {
                QVector<LogContact> own;
                std::copy_if(contacts.cbegin(), contacts.cend(), std::back_inserter(own),
                             [&](const LogContact& contact) { return stationOf(contact, call) == station; });
                add(potaFileName(station, park, day),
                    [&](QIODevice& device, int* count) { return writePota(device, own, park, call, count); });
            }
        }
    }
    if (out.files.isEmpty()) { out.problem = QStringLiteral("There are no contacts for a file yet."); }
    return out;
}

ActivationFiles chaserFile(const QVector<LogContact>& contacts, const QString& call, const QDate& today)
{
    ActivationFiles out;
    ActivationFiles::File file;
    for (const LogContact& contact : contacts) {
        const QString station = stationOf(contact, call);
        if (station.isEmpty()) {
            out.problem = noCall();
            return out;
        }
        if (file.name.isEmpty()) {
            file.name = QStringLiteral("%1-SOTA-chaser-%2.csv").arg(inName(station), today.toString(QStringLiteral("yyyyMMdd")));
        }
    }
    QBuffer buffer(&file.bytes);
    buffer.open(QIODevice::WriteOnly);
    writeSotaCsv(buffer, contacts, {}, call, &file.contacts);
    buffer.close();
    out.leftOut = static_cast<int>(contacts.size()) - file.contacts;
    if (file.contacts == 0) {
        out.problem = QStringLiteral("There are no contacts for a file yet.");
    } else {
        out.files.append(file);
    }
    return out;
}

} // namespace NereusSDR::LogFiles
