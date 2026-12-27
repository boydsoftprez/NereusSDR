// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original comparison of the log with Wavelog.
#include "WavelogCompare.h"
#include "core/logbook/ContactFields.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QSet>
#include <QTimeZone>

#include <algorithm>
#include <cstdlib>
#include <utility>

namespace NereusSDR {
namespace WavelogCompare {
namespace {

constexpr int kMatchSec = 2 * 60;
constexpr int kToTheMinute = 16; // "2026-01-31 14:05"
constexpr int kNoDifferenceSec = 60;

const QString kTimeOn = QStringLiteral("time_on");
const QString kTimeOff = QStringLiteral("time_off");

QDateTime timeIn(const QString& text)
{
    QDateTime out = QDateTime::fromString(text, text.size() == kToTheMinute ? QStringLiteral("yyyy-MM-dd HH:mm")
                                                                            : QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    out.setTimeZone(QTimeZone::utc());
    return out;
}

bool isNear(const Values& a, const Values& b)
{
    QString left = a.value(kTimeOn);
    QString right = b.value(kTimeOn);
    if (left.size() == kToTheMinute || right.size() == kToTheMinute) {
        left.truncate(kToTheMinute);
        right.truncate(kToTheMinute);
    }
    const QDateTime one = timeIn(left);
    const QDateTime other = timeIn(right);
    return one.isValid() && other.isValid() && std::abs(one.secsTo(other)) <= kMatchSec;
}

QString textOf(const QJsonValue& value) { return value.toVariant().toString().trimmed(); }

void putTime(QMap<QString, QString>& out, const char* date, const char* time, const QString& at)
{
    const QString plain = QString(at).remove(u'-').remove(u':');
    out.insert(QString::fromLatin1(date), plain.section(u' ', 0, 0));
    out.insert(QString::fromLatin1(time), plain.section(u' ', 1, 1));
}

QString megahertz(const QString& hertz)
{
    bool ok = false;
    const qint64 hz = hertz.toLongLong(&ok);
    if (!ok) { return {}; }
    return QStringLiteral("%1.%2").arg(hz / 1000000).arg(hz % 1000000, 6, 10, QLatin1Char('0'));
}

// Wavelog 3.2.6, install/assets/install.sql: the frequency of each band for
// voice, data and CW, in hertz. The last of 23 cm and 1.25 cm are odd there too.
struct Band {
    const char* name;
    qint64 voice, data, cw;
};
constexpr Band kBands[] = {
    {"160m", 1900000, 1838000, 1830000}, {"80m", 3700000, 3583000, 3550000}, {"60m", 5330000, 5330000, 5260000},
    {"40m", 7100000, 7040000, 7020000}, {"30m", 10120000, 10145000, 10120000}, {"20m", 14200000, 14080000, 14020000},
    {"17m", 18130000, 18105000, 18080000}, {"15m", 21300000, 21080000, 21020000}, {"12m", 24950000, 24925000, 24900000},
    {"10m", 28300000, 28120000, 28050000}, {"6m", 50150000, 50230000, 50090000}, {"4m", 70200000, 70200000, 70200000},
    {"2m", 144300000, 144370000, 144050000}, {"1.25m", 222100000, 222100000, 222100000},
    {"70cm", 432200000, 432088000, 432050000}, {"33cm", 902100000, 902100000, 902100000},
    {"23cm", 1296000000, 1296138000, 129600000}, {"13cm", 2320800000, 2320800000, 2320800000},
    {"9cm", 3410000000, 3410000000, 3400000000}, {"6cm", 5670000000, 5670000000, 5670000000},
    {"3cm", 10225000000, 10225000000, 10225000000}, {"1.25cm", 24000000000, 24000000000, 240000000000}};

// What Wavelog puts in for a contact that has only a band.
QString madeUpFrequency(const QString& band, const QString& mode)
{
    const QString main = mainMode(mode);
    for (const Band& one : kBands) {
        if (band.compare(QLatin1StringView(one.name), Qt::CaseInsensitive) != 0) { continue; }
        return QString::number(main == u"SSB" ? one.voice : main == u"CW" ? one.cw : one.data);
    }
    return {};
}

// Submodes by their mode, as ADIF has them. The longer lists have a common
// beginning, which mainMode() goes by.
struct Mode {
    const char* name;
    const char* submodes;
};
constexpr Mode kModes[] = {
    {"SSB", "USB,LSB"}, {"CW", "PCW"}, {"DIGITALVOICE", "C4FM,DMR,DSTAR,FREEDV,M17"}, {"CHIP", "CHIP64,CHIP128"},
    {"DOMINO", "DOMINOEX,DOMINOF,DOM-M,DOM4,DOM5,DOM8,DOM11,DOM16,DOM22,DOM44,DOM88"},
    {"DYNAMIC", "VARAHF,VARASATELLITE,VARAFM1200,VARAFM9600,VARA HF,VARA SATELLITE,VARA FM 1200,VARA FM 9600,FREEDATA"},
    {"HELL", "FMHELL,FSKHELL,HELL80,HELLX5,HELLX9,HFSK,PSKHELL,SLOWHELL"}, {"ISCAT", "ISCAT-A,ISCAT-B"},
    {"JT4", "JT4A,JT4B,JT4C,JT4D,JT4E,JT4F,JT4G"},
    {"MFSK", "FSQCALL,FST4,FST4W,FT2,FT4,JS8,JTMS,JTTY,MFSK4,MFSK8,MFSK11,MFSK16,MFSK22,MFSK31,MFSK32,MFSK64,MFSK64L,"
             "MFSK128,MFSK128L,Q65"},
    {"OFDM", "RIBBIT_PIX,RIBBIT_SMS"}, {"OPERA", "OPERA-BEACON,OPERA-QSO"}, {"PAC", "PAC2,PAC3,PAC4"}, {"PAX", "PAX2"},
    {"PSK", "FSK31,SIM31"}, {"ROS", "ROS-EME,ROS-HF,ROS-MF"}, {"RTTY", "ASCI"}, {"THRB", "THRBX"},
    {"TOR", "AMTORFEC,GTOR,NAVTEX,SITORB"}};
constexpr Mode kModesByBeginning[] = {
    {"JT9", "JT9"}, {"JT65", "JT65"}, {"OLIVIA", "OLIVIA "}, {"QRA64", "QRA64"}, {"PSK", "PSK,QPSK,8PSK"}};

} // namespace

QString mainMode(const QString& mode)
{
    const QString name = mode.trimmed().toUpper();
    if (name == u"PSK2K") { return name; }
    for (const Mode& one : kModes) {
        if (QString::fromLatin1(one.submodes).split(u',').contains(name)) { return QString::fromLatin1(one.name); }
    }
    for (const Mode& one : kModesByBeginning) {
        for (const QString& start : QString::fromLatin1(one.submodes).split(u',')) {
            if (name.startsWith(start)) { return QString::fromLatin1(one.name); }
        }
    }
    return name;
}

bool isAlike(const QString& field, const QString& ours, const QString& theirs)
{
    if (WavelogFields::same(field, ours, theirs)) { return true; }
    if (ours.isEmpty() || theirs.isEmpty()) { return false; }
    if (field == u"mode") {
        // One side says no more than the mode itself.
        return mainMode(ours) == mainMode(theirs)
            && (mainMode(ours) == ours.trimmed().toUpper() || mainMode(theirs) == theirs.trimmed().toUpper());
    }
    if (field != kTimeOn && field != kTimeOff) { return false; }
    const QDateTime one = timeIn(ours);
    const QDateTime other = timeIn(theirs);
    return one.isValid() && other.isValid() && std::abs(one.secsTo(other)) < kNoDifferenceSec;
}

FieldDecision decide(const QString& field, const QString& core, const QString& wavelogNow, const QString& wavelogLast,
                     const std::optional<QString>& agreed)
{
    if (WavelogFields::same(field, core, wavelogNow)) { return FieldDecision::Nothing; }
    const bool here = !WavelogFields::same(field, core, agreed.value_or(wavelogLast));
    const bool there = !WavelogFields::same(field, wavelogNow, wavelogLast);
    if (here && there) { return FieldDecision::Ask; }
    return there ? FieldDecision::Take : here ? FieldDecision::Send : FieldDecision::Nothing;
}

bool reports(const QJsonObject& contact, const QString& field)
{
    return contact.contains(field == kTimeOn ? QStringLiteral("qso_date")
                                             : field == kTimeOff ? QStringLiteral("qso_date_off") : field);
}

bool isWhole(const Values& values)
{
    return !values.value(QStringLiteral("call")).isEmpty() && !values.value(QStringLiteral("band")).isEmpty()
        && !values.value(QStringLiteral("mode")).isEmpty() && timeIn(values.value(kTimeOn)).isValid();
}

bool isAnother(const Values& last, const Values& now)
{
    // The same station at another time on another band or mode is another
    // contact too. Only one of these is a correction.
    const auto isOther = [&](const char* field) {
        const QString name = QString::fromLatin1(field);
        return !last.value(name).isEmpty() && !WavelogFields::same(name, last.value(name), now.value(name));
    };
    return isWhole(now) && !WavelogFields::same(kTimeOn, last.value(kTimeOn), now.value(kTimeOn))
        && (isOther("call") || isOther("band") || isOther("mode"));
}

bool isWavelogsOwn(const QString& field, const Values& theirs)
{
    // Wavelog 3.2.6, Logbook_model.php, import(): cqz, ituz and tx_pwr are
    // filled from the callsign and the station location, time_off from time_on,
    // and freq and freq_rx from band and band_rx.
    if (field == u"freq" || field == u"freq_rx") {
        const QString band = theirs.value(field == u"freq" ? QStringLiteral("band") : QStringLiteral("band_rx"));
        const QString own = madeUpFrequency(band, theirs.value(QStringLiteral("mode")));
        return !own.isEmpty() && theirs.value(field) == own;
    }
    return field == u"cqz" || field == u"ituz" || field == u"tx_pwr"
        || (field == kTimeOff && WavelogFields::same(field, theirs.value(kTimeOff), theirs.value(kTimeOn)));
}

FirstLook compareLogs(const QVector<Values>& ours, const QVector<Values>& theirs)
{
    FirstLook out;
    struct Bucket {
        QVector<qsizetype> ours, theirs;
    };
    QHash<QString, Bucket> buckets;
    const auto keyOf = [](const Values& one) {
        const QString mode = one.value(QStringLiteral("mode"));
        return one.value(QStringLiteral("call")) + u'|' + one.value(QStringLiteral("band")) + u'|'
            + ContactFields::modeGroup(mode, {});
    };
    QHash<QString, QVector<qsizetype>> vague; // Ours without a band or a mode, by callsign.
    for (qsizetype i = 0; i < ours.size(); ++i) {
        isWhole(ours.at(i)) ? buckets[keyOf(ours.at(i))].ours.append(i)
                            : vague[ours.at(i).value(QStringLiteral("call"))].append(i);
    }
    QSet<qsizetype> maybe;
    for (qsizetype i = 0; i < theirs.size(); ++i) {
        const Values& other = theirs.at(i);
        bool isUnsure = !isWhole(other);
        for (const qsizetype mine : isUnsure ? QVector<qsizetype>() : vague.value(other.value(QStringLiteral("call")))) {
            const QString band = ours.at(mine).value(QStringLiteral("band"));
            const QString mode = ours.at(mine).value(QStringLiteral("mode"));
            if (!isNear(ours.at(mine), other) || (!band.isEmpty() && band != other.value(QStringLiteral("band")))
                || (!mode.isEmpty() && ContactFields::modeGroup(mode, {}) != ContactFields::modeGroup(other.value(QStringLiteral("mode")), {}))) {
                continue;
            }
            maybe.insert(mine);
            isUnsure = true;
        }
        isUnsure ? out.unsure.theirs.append(i) : buckets[keyOf(other)].theirs.append(i);
    }
    for (const QVector<qsizetype>& list : std::as_const(vague)) {
        for (const qsizetype mine : list) { (maybe.contains(mine) ? out.unsure.ours : out.onlyHere).append(mine); }
    }
    for (Bucket& bucket : buckets) {
        const auto byTime = [](const QVector<Values>& all) {
            return [&all](qsizetype a, qsizetype b) { return all.at(a).value(kTimeOn) < all.at(b).value(kTimeOn); };
        };
        std::sort(bucket.ours.begin(), bucket.ours.end(), byTime(ours));
        std::sort(bucket.theirs.begin(), bucket.theirs.end(), byTime(theirs));
        QVector<QVector<qsizetype>> forOurs(bucket.ours.size());
        QVector<QVector<qsizetype>> forTheirs(bucket.theirs.size());
        qsizetype first = 0;
        for (qsizetype i = 0; i < bucket.ours.size(); ++i) {
            const Values& mine = ours.at(bucket.ours.at(i));
            const auto isTooEarly = [&](qsizetype j) {
                const Values& other = theirs.at(bucket.theirs.at(j));
                return other.value(kTimeOn) < mine.value(kTimeOn) && !isNear(mine, other);
            };
            while (first < bucket.theirs.size() && isTooEarly(first)) { ++first; }
            for (qsizetype j = first; j < bucket.theirs.size(); ++j) {
                const Values& other = theirs.at(bucket.theirs.at(j));
                if (!isNear(mine, other)) {
                    if (other.value(kTimeOn) > mine.value(kTimeOn)) { break; }
                    continue;
                }
                forOurs[i].append(j);
                forTheirs[j].append(i);
            }
        }
        for (qsizetype i = 0; i < bucket.ours.size(); ++i) {
            const qsizetype mine = bucket.ours.at(i);
            if (forOurs.at(i).isEmpty()) {
                out.onlyHere.append(mine);
            } else if (forOurs.at(i).size() > 1 || forTheirs.at(forOurs.at(i).first()).size() > 1) {
                out.unsure.ours.append(mine);
            } else {
                FirstLook::Pair pair{mine, bucket.theirs.at(forOurs.at(i).first()), {}};
                const Values& here = ours.at(pair.ours);
                const Values& there = theirs.at(pair.theirs);
                for (auto it = here.cbegin(); it != here.cend(); ++it) {
                    const QString other = there.value(it.key());
                    if (!it.value().isEmpty() && !other.isEmpty() && !isAlike(it.key(), it.value(), other)) {
                        pair.fields.append(it.key());
                    }
                }
                (pair.fields.isEmpty() ? out.same : out.different).append(pair);
            }
        }
        for (qsizetype j = 0; j < bucket.theirs.size(); ++j) {
            const qsizetype other = bucket.theirs.at(j);
            if (forTheirs.at(j).isEmpty()) {
                out.onlyWavelog.append(other);
            } else if (forTheirs.at(j).size() > 1 || forOurs.at(forTheirs.at(j).first()).size() > 1) {
                out.unsure.theirs.append(other);
            }
        }
    }
    // Hashes have no order of their own.
    const auto byOurs = [](const FirstLook::Pair& a, const FirstLook::Pair& b) { return a.ours < b.ours; };
    std::sort(out.same.begin(), out.same.end(), byOurs);
    std::sort(out.different.begin(), out.different.end(), byOurs);
    for (QVector<qsizetype>* list : {&out.onlyWavelog, &out.onlyHere, &out.unsure.ours, &out.unsure.theirs}) {
        std::sort(list->begin(), list->end());
    }
    return out;
}

QMap<QString, QString> adifOf(const QStringList& fields, const QJsonObject& contact)
{
    const Values has = WavelogFields::ofWavelog(contact);
    QMap<QString, QString> out;
    for (const QString& field : fields) {
        const QString value = has.value(field);
        if (field == kTimeOn) {
            putTime(out, "QSO_DATE", "TIME_ON", value);
        } else if (field == kTimeOff) {
            putTime(out, "QSO_DATE_OFF", "TIME_OFF", value);
        } else if (field == u"mode") {
            const QString mode = textOf(contact.value(QStringLiteral("mode")));
            const QString submode = textOf(contact.value(QStringLiteral("submode")));
            out.insert(QStringLiteral("MODE"), mode.isEmpty() ? submode : mode);
            out.insert(QStringLiteral("SUBMODE"), mode.isEmpty() || mode == submode ? QString() : submode);
        } else if (field == u"freq" || field == u"freq_rx") {
            out.insert(field.toUpper(), megahertz(value));
        } else if (field == u"qslsdate" || field == u"qslrdate") {
            out.insert(field.toUpper(), QString(value).remove(u'-'));
        } else {
            out.insert(field.toUpper(), value);
        }
    }
    return out;
}

QMap<QString, QString> adifOf(const QJsonObject& contact)
{
    QMap<QString, QString> out = adifOf(WavelogFields::ofWavelog(contact).keys(), contact);
    // Wavelog 3.2.6, Qso_resource.php: read_only_fields() and station_fields().
    for (const char* name : {"operator", "owner_callsign", "contest_id", "station_callsign", "my_gridsquare", "my_sota_ref",
                             "my_pota_ref", "my_wwff_ref", "my_sig", "my_sig_info"}) {
        out.insert(QString::fromLatin1(name).toUpper(), textOf(contact.value(QLatin1StringView(name))));
    }
    out.removeIf([](const auto& field) { return field.value().isEmpty(); });
    return out;
}

} // namespace WavelogCompare

WavelogReading::State WavelogReading::take(const QJsonValue& data, const QJsonObject& meta)
{
    if (m_state != State::More) { return m_state = State::Broken; }
    m_state = State::Broken;
    // Wavelog 3.2.6, Qso_resource.php, respond_qsos().
    const auto number = [&meta](const char* name) { return meta.value(QLatin1StringView(name)).toInteger(-1); };
    const qint64 perPage = number("per_page");
    const qint64 total = number("total");
    if (!data.isArray() || number("page") != m_page + 1 || perPage <= 0 || total < 0
        || !meta.value(QStringLiteral("has_more")).isBool()) { return m_state; }
    if (m_page > 0 && (perPage != m_perPage || total != m_total)) { return m_state; }
    ++m_page;
    m_perPage = perPage;
    m_total = total;
    const QJsonArray rows = data.toArray();
    const qint64 before = (m_page - 1) * perPage;
    const bool more = before + perPage < total;
    if (number("count") != rows.size() || rows.size() != std::min(perPage, std::max<qint64>(total - before, 0))
        || meta.value(QStringLiteral("has_more")).toBool() != more) { return m_state; }
    for (const QJsonValue& row : rows) {
        const QJsonObject contact = row.toObject();
        const qint64 id = contact.value(QStringLiteral("id")).toInteger();
        if (id <= m_since || m_contacts.contains(id)) { return m_state; }
        m_contacts.insert(id, contact);
    }
    if (more) { return m_state = State::More; }
    return m_contacts.size() == total ? m_state = State::Complete : m_state;
}

} // namespace NereusSDR
