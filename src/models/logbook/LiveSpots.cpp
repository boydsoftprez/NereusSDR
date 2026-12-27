// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original live spots against the station log.
#include "LiveSpots.h"

#include "core/LogbookStore.h"
#include "core/logbook/LogbookWorker.h"
#include "models/SpotModel.h"
#include "models/logbook/ContactInProgress.h"
#include "models/logbook/LogbookAccess.h"

#include <QUuid>

#include <algorithm>
#include <utility>

namespace NereusSDR {
namespace {

QString stationOn(const RankedSpot& spot) { return spot.call + u'|' + spot.band; }

} // namespace

LiveSpots::LiveSpots(SpotModel* spots, LogbookAccess* logbook, QObject* parent, std::function<QDateTime()> now)
    : QObject(parent), m_spots(spots), m_logbook(logbook),
      m_now(now ? std::move(now) : [] { return QDateTime::currentDateTimeUtc(); })
{
    m_timer.setInterval(kSettleMs);
    m_timer.setSingleShot(true);
    connect(&m_timer, &QTimer::timeout, this, &LiveSpots::refresh);
    if (spots) {
        connect(spots, &SpotModel::spotAdded, this, &LiveSpots::refreshSoon);
        connect(spots, &SpotModel::spotUpdated, this, &LiveSpots::refreshSoon);
        connect(spots, &SpotModel::spotRemoved, this, &LiveSpots::refreshSoon);
        connect(spots, &SpotModel::spotsCleared, this, &LiveSpots::refreshSoon);
        connect(spots, &SpotModel::spotsRefreshed, this, &LiveSpots::refreshSoon);
    }
    if (logbook) {
        connect(logbook, &LogbookAccess::changed, this, &LiveSpots::refreshSoon);
        connect(logbook, &LogbookAccess::stateChanged, this, &LiveSpots::refreshSoon);
    }
    refreshSoon();
}

QString LiveSpots::problem() const
{
    return m_logbook && m_logbook->log() ? QString() : tr("Pair with the Core to use its logbook.");
}

const RankedSpot* LiveSpots::nextNeeded(const QString& band, const QString& except) const
{
    const QString other = except.trimmed().toUpper();
    const auto found = std::find_if(spots().cbegin(), spots().cend(), [&](const RankedSpot& spot) {
        return spot.need != SpotNeed::Worked && spot.band == band && spot.call != other;
    });
    return found == spots().cend() ? nullptr : &*found;
}

// Not put off by the next spot, or a busy band would never be shown.
void LiveSpots::refreshSoon()
{
    if (!m_timer.isActive()) { m_timer.start(); }
}

void LiveSpots::refresh()
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        m_asked = nullptr;
        take({}, {});
        return;
    }
    if (m_asked == log) {
        m_again = true;
        return;
    }
    m_asked = log;
    m_again = false;
    const QVector<SpotData> heard = m_spots ? m_spots->spots().values() : QVector<SpotData>();
    struct Answer {
        SpotRanking::Ranking ranking;
        QVector<AlertRule> rules;
    };
    log->ask<Answer>(this, [heard](LogbookStore& store) {
        Answer answer{SpotRanking::rank(store, heard), {}};
        for (const QJsonObject& row : store.alerts()) {
            if (const std::optional<AlertRule> rule = AlertRule::fromJson(row)) { answer.rules.append(*rule); }
        }
        return answer;
    }, [this, log](Answer answer) {
        if (m_asked != log) { return; } // The window has another log now.
        m_asked = nullptr;
        take(std::move(answer.ranking), answer.rules);
        if (m_again) { refreshSoon(); }
    });
}

void LiveSpots::take(SpotRanking::Ranking ranking, const QVector<AlertRule>& rules)
{
    const bool same = ranking.spots == m_ranking.spots && ranking.needs == m_ranking.needs;
    m_ranking = std::move(ranking);
    const bool sameRules = rules == m_rules;
    m_rules = rules;
    if (!same) { emit changed(); }
    if (!sameRules) { emit rulesChanged(); }
    if (!same || !sameRules) { tellOfNew(); }
}

// ---- alerts ----------------------------------------------------------------

int LiveSpots::heardNow(const AlertRule& rule) const
{
    return static_cast<int>(std::count_if(spots().cbegin(), spots().cend(),
                                          [&rule](const RankedSpot& spot) { return rule.matches(spot); }));
}

void LiveSpots::tellOfNew()
{
    const QDateTime now = m_now();
    const auto quietUntil = [](const QDateTime& told) { return told.addSecs(kQuietSeconds); };
    m_toldAt.removeIf([&](const auto& it) { return it.value().addSecs(2 * kQuietSeconds) < now; });
    QVector<RankedSpot> fresh;
    bool sound = false;
    for (const RankedSpot& spot : spots()) {
        bool wanted = false;
        bool loud = false;
        for (const AlertRule& rule : std::as_const(m_rules)) {
            if (!rule.on || !rule.matches(spot)) { continue; }
            wanted = true;
            loud = loud || rule.sound;
        }
        if (!wanted) { continue; }
        const auto told = m_toldAt.constFind(stationOn(spot));
        if (told != m_toldAt.cend() && (now < quietUntil(*told) || spot.at < quietUntil(*told))) { continue; }
        m_toldAt.insert(stationOn(spot), now);
        fresh.append(spot);
        sound = sound || loud;
    }
    // One that is gone, or was worked, needs no word any more.
    const QVector<RankedSpot> before = m_told;
    QVector<RankedSpot> still = fresh;
    for (const RankedSpot& old : before) {
        const auto spot = std::find_if(spots().cbegin(), spots().cend(), [&old](const RankedSpot& row) {
            return stationOn(row) == stationOn(old) && row.modeGroup == old.modeGroup;
        });
        if (spot == spots().cend()) { continue; }
        const bool wanted = std::any_of(m_rules.cbegin(), m_rules.cend(),
                                        [&spot](const AlertRule& rule) { return rule.on && rule.matches(*spot); });
        const bool again = std::any_of(fresh.cbegin(), fresh.cend(),
                                       [&old](const RankedSpot& row) { return stationOn(row) == stationOn(old); });
        if (wanted && !again) { still.append(*spot); }
    }
    m_told = still;
    if (m_told != before) { emit toldChanged(); }
    if (!fresh.isEmpty()) { emit alerted(fresh, sound); }
}

QString LiveSpots::toldWords() const
{
    if (m_told.isEmpty()) { return {}; }
    const RankedSpot& first = m_told.first();
    const QString where = first.country.isEmpty() ? first.call : tr("%1 (%2)").arg(first.call, first.country);
    QString words = tr("%1 is on the air on %2: %3 %4. %5.")
                        .arg(where, first.band, QString::number(static_cast<double>(first.hz) / 1e6, 'f', 4), first.mode,
                             SpotRanking::words(first));
    if (m_told.size() == 1) { return words; }
    constexpr qsizetype kNamed = 3;
    QStringList others;
    for (const RankedSpot& spot : m_told.mid(1, kNamed)) { others << tr("%1 on %2").arg(spot.call, spot.band); }
    words += u' ' + tr("Also %1").arg(others.join(QStringLiteral(", ")));
    const qsizetype more = m_told.size() - 1 - others.size();
    return words + (more > 0 ? tr(", and %1 more.").arg(more) : QStringLiteral("."));
}

void LiveSpots::lightLampOf(ContactInProgress* contact)
{
    connect(this, &LiveSpots::rulesChanged, contact, [this, contact] { contact->setAlerts(m_rules); });
    connect(this, &LiveSpots::toldChanged, contact, [this, contact] { contact->setAlertNotice(toldWords()); });
    contact->setAlerts(m_rules);
    contact->setAlertNotice(toldWords());
}

void LiveSpots::dismissTold()
{
    if (m_told.isEmpty()) { return; }
    m_told.clear();
    emit toldChanged();
}

void LiveSpots::saveRule(AlertRule rule, std::function<void(QString)> done)
{
    if (rule.id.isEmpty()) { rule.id = QUuid::createUuid().toString(QUuid::WithoutBraces); }
    change([json = rule.toJson()](LogbookStore& store) { return store.saveAlert(json); }, std::move(done));
}

void LiveSpots::removeRule(const QString& id, std::function<void(QString)> done)
{
    change([id](LogbookStore& store) { return store.removeAlert(id); }, std::move(done));
}

void LiveSpots::change(std::function<bool(LogbookStore&)> how, std::function<void(QString)> done)
{
    LogbookWorker* const log = m_logbook ? m_logbook->log() : nullptr;
    if (!log) {
        if (done) { done(problem()); }
        return;
    }
    log->ask<QString>(this, [how = std::move(how)](LogbookStore& store) {
        return how(store) ? QString() : store.error();
    }, [this, done = std::move(done)](const QString& reason) {
        if (done) { done(reason); }
        refresh();
    });
}

} // namespace NereusSDR
