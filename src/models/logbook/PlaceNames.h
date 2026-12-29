// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original names of parks and summits in a window.
#pragma once
#include "core/NereusCoreExport.h"

#include <QDeadlineTimer>
#include <QHash>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QTimer>

#include <functional>

namespace NereusSDR {

class LogbookAccess;

// What the parks and summits that a window shows are called. It asks the
// program that owns the log, which has the lists, once for each of them.
class NEREUS_CORE_EXPORT PlaceNames : public QObject {
    Q_OBJECT
public:
    static constexpr int kSettleMs = 50;            // For what is asked together.
    static constexpr int kSoonMs = 10 * 1000;       // The Core is fetching the list.
    static constexpr int kLaterMs = 10 * 60 * 1000; // It has none.

    explicit PlaceNames(QObject* parent = nullptr);
    void setLogbook(LogbookAccess* logbook); // Not owned.

    // Of "US-0001" or "W1/AM-001". Empty while it is not known, and changed()
    // says when that is over.
    QString name(const QString& reference);
    // "Park US-0001 Acadia, US-0002 Zion", each with its name. `park` may name
    // several, with commas between them.
    QString words(const QString& park, const QString& summit);
    // "Park US-0001, US-0002", for where there is less room.
    static QString shortWords(const QString& park, const QString& summit);

    // Gives the Core the summits file that the operator chose. `done` gets why
    // it was not taken, or nothing and how many summits there are now.
    void useSummitsFile(const QString& path, std::function<void(QString problem, int count)> done);

signals:
    void changed();

private:
    struct Kind {
        const char* service;
        QHash<QString, QString> known; // Empty for one that is not listed.
        QSet<QString> wanted;
        bool asking{false};
        QDeadlineTimer rest{0};
    };
    void flush();
    void ask(Kind& kind);
    void putSummits(const QByteArray& packed, const QString& id, int part,
                    const std::function<void(QString, int)>& done);

    QPointer<LogbookAccess> m_logbook;
    Kind m_parks{"pota", {}, {}};
    Kind m_summits{"sota", {}, {}};
    QTimer m_timer;
};

} // namespace NereusSDR
