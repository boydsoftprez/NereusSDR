// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original comparison of the log with Wavelog.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/wavelog/WavelogV2Client.h"

#include <QJsonObject>
#include <QMap>
#include <QString>
#include <QStringList>
#include <QVector>

#include <optional>

namespace NereusSDR {

// What to do about one field of a contact that both sides have.
enum class FieldDecision {
    Take,    // Only Wavelog changed it.
    Send,    // Only the log changed it.
    Nothing, // They agree, or neither changed.
    Ask      // Both changed it, and not to the same.
};

// Nothing here reads or writes anything.
namespace WavelogCompare {
using Values = WavelogFields::Values;

// `field` is Wavelog's name, which says how values are spelled. `wavelogLast`
// is what Wavelog reported before, and `agreed` what the log had then, for a
// difference that was settled. Without it that is the same.
NEREUS_CORE_EXPORT FieldDecision decide(const QString& field, const QString& core, const QString& wavelogNow,
                                        const QString& wavelogLast, const std::optional<QString>& agreed = {});

// Whether Wavelog's answer says anything about the field at all. One that is
// not in the answer is not an empty one.
NEREUS_CORE_EXPORT bool reports(const QJsonObject& contact, const QString& field);
// Whether it has a callsign, a time, a band and a mode. Nothing is done about a
// contact that has not.
NEREUS_CORE_EXPORT bool isWhole(const Values& values);
// Another contact than `last`, with another callsign and another start, however
// near. Wavelog was filled again, maybe, and gives its old numbers to other
// contacts.
NEREUS_CORE_EXPORT bool isAnother(const Values& last, const Values& now);
// Values that Wavelog works out by itself for a contact it is given: the zones,
// the power of the station location, an end that is the beginning, and the
// frequency it has for the band.
NEREUS_CORE_EXPORT bool isWavelogsOwn(const QString& field, const Values& theirs);

// As WavelogFields::same, for two contacts that were never compared before. Two
// times less than a minute apart are no difference then, and neither is a
// submode that only one side has.
NEREUS_CORE_EXPORT bool isAlike(const QString& field, const QString& ours, const QString& theirs);
// The mode that `mode` is a submode of, or `mode`. Wavelog goes by it when it
// looks for duplicates.
NEREUS_CORE_EXPORT QString mainMode(const QString& mode);

// Both logs before they were ever matched, by their places in the lists. A
// match has the callsign, band and mode group, is within 2 minutes, and is the
// only candidate on either side. Whatever has more is `unsure`, and so is what
// may be a contact of ours without a band or a mode.
struct FirstLook {
    struct Pair {
        qsizetype ours{0};
        qsizetype theirs{0};
        QStringList fields; // Where both have a value and it is not the same.
    };
    struct Unsure {
        QVector<qsizetype> ours, theirs;
    };
    QVector<Pair> same; // Some may have a value that the other side lacks.
    QVector<Pair> different;
    QVector<qsizetype> onlyWavelog, onlyHere;
    Unsure unsure;
};
NEREUS_CORE_EXPORT FirstLook compareLogs(const QVector<Values>& ours, const QVector<Values>& theirs);

// `fields` of a contact as Wavelog reports it, by their ADIF names. An empty
// value removes the field.
NEREUS_CORE_EXPORT QMap<QString, QString> adifOf(const QStringList& fields, const QJsonObject& contact);
// Everything Wavelog reports about the contact, for one that is new here.
NEREUS_CORE_EXPORT QMap<QString, QString> adifOf(const QJsonObject& contact);
} // namespace WavelogCompare

// The pages of one reading of Wavelog. It counts only when every page came, all
// of them told the same total, and that many different contacts came.
class NEREUS_CORE_EXPORT WavelogReading {
public:
    enum class State { More, Complete, Broken };
    // Contacts with a number above `sinceId`.
    explicit WavelogReading(qint64 sinceId = 0) : m_since(sinceId) {}
    int nextPage() const { return m_page + 1; }
    // What Wavelog answered for nextPage(). Once Broken it stays so.
    State take(const QJsonValue& data, const QJsonObject& meta);
    bool isComplete() const { return m_state == State::Complete; }
    // By Wavelog's number.
    const QMap<qint64, QJsonObject>& contacts() const { return m_contacts; }

private:
    const qint64 m_since;
    int m_page{0};
    qint64 m_perPage{0};
    qint64 m_total{-1};
    State m_state{State::More};
    QMap<qint64, QJsonObject> m_contacts;
};

} // namespace NereusSDR
