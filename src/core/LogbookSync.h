// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original station logbook synchronization.
#pragma once

#include "core/NereusCoreExport.h"
#include <QObject>
#include <QTimer>
#include <QPointer>

namespace NereusSDR {
class StationClient;
class WavelogUploads;
struct SessionMessage;

class NEREUS_CORE_EXPORT LogbookSync final : public QObject {
    Q_OBJECT
public:
    LogbookSync(StationClient* client, QByteArray identity, QObject* parent);
    static bool serve(const QString& path, const QString& input, QString& output,
                      WavelogUploads* uploader);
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
