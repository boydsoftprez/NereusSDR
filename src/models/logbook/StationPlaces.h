// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station locations of the logbook.
#pragma once
#include "core/NereusCoreExport.h"

#include <QJsonObject>
#include <QMap>
#include <QObject>
#include <QPointer>
#include <QVector>

#include <functional>

namespace NereusSDR {

class LogbookAccess;

// The station locations of the log, and the one that this computer logs from.
// The Core keeps them. The copy of the log here has them too, so that contacts
// can be stamped without a Core. Changing them needs one.
//
// Setting: Logbook/Location, the id of the one in use.
class NEREUS_CORE_EXPORT StationPlaces final : public QObject {
    Q_OBJECT
public:
    explicit StationPlaces(LogbookAccess* logbook, QObject* parent = nullptr);

    // Each has id, name, callsign, grid, watts, antenna, park and summit, and
    // "contacts" when the Core said how many. By name.
    const QVector<QJsonObject>& all() const { return m_all; }
    QJsonObject place(const QString& id) const; // Empty when there is none.
    QString inUse() const;                      // Empty when none is.
    QJsonObject current() const { return place(inUse()); }
    void use(const QString& id);

    // Another device may have changed them.
    void refresh();
    // Why they cannot be changed now. Empty when they can.
    QString problem() const;
    // `done` has the reason when it was not done.
    void save(const QJsonObject& place, std::function<void(QString reason)> done);
    void remove(const QString& id, std::function<void(QString reason)> done);

    // "Home, EM85RV", also with another word between the two.
    static QString inWords(const QJsonObject& place, const QString& between = QStringLiteral(", "));
    // What a contact made there says about it, by ADIF name.
    static QMap<QString, QString> fieldsOf(const QJsonObject& place);

signals:
    void changed();

private:
    void readHere();
    void take(const QJsonObject& answer);
    void ask(const QJsonObject& request, std::function<void(QString)> done);
    void set(const QVector<QJsonObject>& all);

    const QPointer<LogbookAccess> m_logbook;
    QVector<QJsonObject> m_all;
    bool m_fromCore{false}; // The list is the Core's, not the copy's.
};

} // namespace NereusSDR
