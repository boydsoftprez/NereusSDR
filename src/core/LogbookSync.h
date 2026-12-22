// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook synchronization.
#pragma once

#include "core/NereusCoreExport.h"
#include <QObject>
#include <QTimer>
#include <QPointer>
#include <QUuid>

#include <functional>

namespace NereusSDR {
class LogbookService;
struct LogDevice;
class StationClient;
class WavelogUploads;
struct SessionMessage;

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
                      const LogDevice& device,                      QObject* context, std::function<void(Served)> done);
    void wake();
    QString status() const { return m_status; }
    bool canConfigureUploads() const;
    bool configureUploads(const QJsonObject& request);
    int savedStation() const { return m_savedStation; }
    bool uploadsEnabled() const { return m_uploadsEnabled; }
    QString uploadStatus() const { return m_uploadStatus; }
signals:
    void refreshed();
    void configurationFinished(bool accepted);
    void uploadStatusChanged(const QString& status);
    void statusChanged(const QString& status);
private:
    void setUploadStatus(const QString& status);
    void poll();
    void receive(const SessionMessage& answer);
    void schedule(const QString& status, int ms);
    QPointer<StationClient> m_client;
    const QByteArray m_identity;
    const QString m_path;
    QString m_status;
    QString m_uploadStatus;
    QTimer m_timer;
    quint32 m_epoch = 0;
    quint32 m_requestId = 0;
    quint32 m_configurationId = 0;
    quint32 m_configurationEpoch = 0;
    bool m_serviceManaged = false;
    bool m_uploadsEnabled = false;
    int m_savedStation = 0;
    QString m_packet;
};
} // namespace NereusSDR
