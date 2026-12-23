// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original live spots against the station log.
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/SpotRanking.h"

#include <QHash>
#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QVector>

#include <functional>

namespace NereusSDR {

class ContactInProgress;
class LogbookAccess;
class LogbookWorker;
class SpotModel;

// The spots of a window ranked by what the log lacks, once for everything that
// shows them, and the operator's alerts on them. A burst of spots is one
// question to the log's thread, and so is a change to the log.
class NEREUS_CORE_EXPORT LiveSpots : public QObject {
    Q_OBJECT
public:
    static constexpr int kSettleMs = 250;
    // A station is told of again on a band after this long, once it is heard again.
    static constexpr int kQuietSeconds = 30 * 60;

    // `spots` and `logbook` are not owned.
    LiveSpots(SpotModel* spots, LogbookAccess* logbook, QObject* parent = nullptr, std::function<QDateTime()> now = {});

    // Best first, then newest. One for each station on a band in a mode group.
    const QVector<RankedSpot>& spots() const { return m_ranking.spots; }
    // By SpotRanking::keyOf(), for every spot by itself.
    const QHash<QString, SpotNeed>& needs() const { return m_ranking.needs; }
    // Why there is nothing to show. Empty when there can be.
    QString problem() const;
    QDateTime now() const { return m_now(); }
    // The best one on a band that is still needed, other than `except`. None is null.
    const RankedSpot* nextNeeded(const QString& band, const QString& except) const;

    // ---- alerts ----
    const QVector<AlertRule>& rules() const { return m_rules; }
    int heardNow(const AlertRule& rule) const; // How many stations, also when it is off.
    // `done` gets the reason when it was not saved.
    void saveRule(AlertRule rule, std::function<void(QString)> done = {});
    void removeRule(const QString& id, std::function<void(QString)> done = {});
    // Told of and not dismissed yet, newest first, while they are still spotted.
    const QVector<RankedSpot>& told() const { return m_told; }
    QString toldWords() const; // For the operator. Empty when there are none.
    void dismissTold();
    // Has the form light its Alert lamp for these alerts.
    void lightLampOf(ContactInProgress* contact);

signals:
    void changed(); // The spots, or what is needed.
    void rulesChanged();
    // Once each time, for all that came together. `sound` when one of the rules has it.
    void alerted(const QVector<NereusSDR::RankedSpot>& spots, bool sound);
    void toldChanged();

private:
    void refreshSoon();
    void refresh();
    void take(SpotRanking::Ranking ranking, const QVector<AlertRule>& rules);
    void tellOfNew();
    void change(std::function<bool(LogbookStore&)> how, std::function<void(QString)> done);

    const QPointer<SpotModel> m_spots;
    const QPointer<LogbookAccess> m_logbook;
    const std::function<QDateTime()> m_now;
    QTimer m_timer;
    QPointer<LogbookWorker> m_asked;
    bool m_again{false};
    SpotRanking::Ranking m_ranking;
    QVector<AlertRule> m_rules;
    QHash<QString, QDateTime> m_toldAt; // By callsign and band.
    QVector<RankedSpot> m_told;
};

} // namespace NereusSDR
