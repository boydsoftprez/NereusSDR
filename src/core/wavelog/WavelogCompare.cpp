// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original comparison of the log with Wavelog.
#include "WavelogCompare.h"
#include "core/logbook/ContactFields.h"

#include <QDateTime>
#include <QHash>
#include <QJsonArray>
#include <QTimeZone>

#include <algorithm>
#include <cstdlib>

namespace NereusSDR {
namespace WavelogCompare {
namespace {

constexpr int kMatchSec = 2 * 60;
constexpr int kToTheMinute = 16; // "2026-01-31 14:05"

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

} // namespace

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
    const QString call = QStringLiteral("call");
    return isWhole(now) && !WavelogFields::same(call, last.value(call), now.value(call)) && !isNear(last, now);
}

bool isWavelogsOwn(const QString& field, const Values& theirs)
{
    // Wavelog 3.2.6, Logbook_model.php, import(): cqz, ituz and tx_pwr are
    // filled from the callsign and the station location, and time_off from
    // time_on.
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
    for (qsizetype i = 0; i < ours.size(); ++i) { buckets[keyOf(ours.at(i))].ours.append(i); }
    for (qsizetype i = 0; i < theirs.size(); ++i) {
        if (isWhole(theirs.at(i))) {
            buckets[keyOf(theirs.at(i))].theirs.append(i);
        } else {
            out.unsure.theirs.append(i);
        }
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
                    if (!it.value().isEmpty() && !other.isEmpty() && !WavelogFields::same(it.key(), it.value(), other)) {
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
