// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook synchronization.
#pragma once

#include "core/NereusCoreExport.h"
#include <QObject>
#include <QPointer>
#include <QUuid>

#include <functional>

namespace NereusSDR {
class LogbookService;
struct LogDevice;
class StationClient;
class WavelogUploads;
struct SessionMessage;

// The Core's half of logbook.exchange.v1 and, in a window with a paired Core,
// the state and settings of that Core's Wavelog uploads. The contacts are
// RemoteLogbookAccess's.
class NEREUS_CORE_EXPORT LogbookSync final : public QObject {
    Q_OBJECT
public:
    LogbookSync(StationClient* client, QByteArray identity, QObject* parent);
    // The Core's half of version 1: answers one logbook.exchange.v1 request on
    // the log's thread, and then runs `done` on the thread of `context` unless
    // that is gone. `session` names the session it came in, which gets one
    // backup before it adds many contacts.
    struct Served {
        bool accepted = false;
        QString reply;
        int added = 0;
        // Contacts went neither way.
        bool nothingCarried = false;
    };
    static void serve(LogbookService& logbook, const QString& input, WavelogUploads* uploader, const QUuid& session,
                      const LogDevice& device, QObject* context, std::function<void(Served)> done);
    bool canConfigureUploads() const;
    bool configureUploads(const QJsonObject& request);
    int savedStation() const { return m_savedStation; }
    bool uploadsEnabled() const { return m_uploadsEnabled; }
    QString uploadStatus() const { return m_uploadStatus; }
public slots:
    // What a version 1 answer says about the uploads.
    void takeUploads(const QJsonObject& answer);
signals:
    void configurationFinished(bool accepted);
    void uploadStatusChanged(const QString& status);
private:
    void setUploadStatus(const QString& status);
    void linkChanged();
    void stateArrived();
    void askForUploads();
    bool isLinked() const;
    void receive(const SessionMessage& answer);
    QPointer<StationClient> m_client;
    const QByteArray m_identity;
    QString m_uploadStatus;
    QString m_seenState; // Of the Core's uploads, as it last sent it.
    quint32 m_epoch = 0;
    quint32 m_requestId = 0;
    quint32 m_configurationId = 0;
    quint32 m_configurationEpoch = 0;
    bool m_serviceManaged = false;
    bool m_uploadsEnabled = false;
    int m_savedStation = 0;
};
} // namespace NereusSDR
