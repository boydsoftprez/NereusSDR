#pragma once
// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
// =================================================================
// src/core/session/LogbookFacade.h  (NereusSDR)
// =================================================================
//
// The mirrored `logbook` object (logbookVersion 2): the state of the Core's
// station log, so a device knows when to ask for changes instead of asking
// every few seconds. It holds no contact and no sign-in.
//
//   json      {"version":2,"book","head","contacts","questions",
//             "services":[{"id","state","problem","waiting","lastOk"}],
//             "backup":{"last","problem"}}. `head` is the number of the last
//             change, `contacts` leaves out those in Deleted, and `state` is
//             "ok", "off", "waiting" or "broken". Times are UTC, or empty.
//             Empty until the log has been read.
//   revision  moves by one each time `json` changes, and at no other time.
//
// On the Core it follows LogbookService. In a remote window it holds what the
// mirror last sent.

#include "core/NereusCoreExport.h"

#include <QByteArray>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariant>

#include <functional>

namespace NereusSDR {

class LogbookService;
class WavelogUploads;

class NEREUS_CORE_EXPORT LogbookFacade final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString json READ json NOTIFY changed)
    Q_PROPERTY(quint32 revision READ revision NOTIFY changed)

public:
    static constexpr int kVersion = 2;

    explicit LogbookFacade(QObject* parent = nullptr);

    /// Follow `service`. `uploads` finds the Core's Wavelog uploader, which may
    /// come and go, and is asked each time.
    void bind(LogbookService* service, std::function<WavelogUploads*()> uploads);

    /// Read the log's state again. `json` follows when that is done.
    void refresh();

    /// A remote window's mirror update. Ignored once bound. True when the
    /// property is one of this object's.
    bool applyStationValue(const QByteArray& propertyName, const QVariant& value);
    /// A remote window keeps no copy when the session ends.
    void clearStationValues();

    QString json() const { return m_json; }
    quint32 revision() const { return m_revision; }

signals:
    void changed();

private:
    void publish(const QString& book, qint64 head, qint64 contacts, int waiting, const QJsonObject& contest);

    QPointer<LogbookService> m_service;
    std::function<WavelogUploads*()> m_findUploads;
    QPointer<WavelogUploads> m_uploads;
    bool m_asking{false};
    bool m_askAgain{false};
    QString m_json;
    quint32 m_revision{0};
};

} // namespace NereusSDR
