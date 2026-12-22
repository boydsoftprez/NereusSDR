// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original client for https://docs.wavelog.org/developer/api/
#pragma once
#include "core/NereusCoreExport.h"

#include <QDeadlineTimer>
#include <QNetworkAccessManager>
#include <QTimer>
#include <functional>
#include <optional>

namespace NereusSDR {

class RadioModel;
class SliceModel;
class StationClient;

struct WavelogSlice {
    qint64 hz;
    QString mode;
    QChar letter;
    bool operator==(const WavelogSlice&) const = default;
};

struct WavelogRadio {
    WavelogSlice tx;
    std::optional<WavelogSlice> rx;
    bool operator==(const WavelogRadio&) const = default;
};

class WavelogUploads;

class NEREUS_CORE_EXPORT WavelogSync final : public QObject {
    Q_OBJECT
public:
    using Reader = std::function<std::optional<WavelogRadio>()>;
    explicit WavelogSync(Reader read, QObject* parent = nullptr);

    void configure(QString server, QString name, QString key, bool enabled);
    /// The slice the transmitter is bound to, keyed or idle, whether or not
    /// anybody holds transmit. Null when the Core has no binding, or while a
    /// paired desktop's link is down. `client` is null in a local window.
    static const SliceModel* logTxSlice(const RadioModel& model, const StationClient* client);
    void sendTest();
    void setRemoteClient(bool remote) { m_remoteClient = remote; }
    bool remoteClient() const { return m_remoteClient; }
    WavelogUploads* uploads() const { return m_uploads; }
    QUrl endpoint() const;
    bool enabled() const { return m_timer.isActive(); }
    bool validServer() const { return !endpoint().isEmpty(); }
    QString server() const { return m_server; }
    QString name() const { return m_name; }
    QString key() const { return m_key; }
    QString status() const { return m_status; }
    QString lastUpdate() const { return m_lastUpdate; }

signals:
    void statusChanged();

private:
    void poll();
    void cancel();
    void report(const QString& status);
    WavelogUploads* m_uploads;
    Reader m_read;
    bool m_remoteClient = false;
    QTimer m_timer;
    QNetworkAccessManager m_network;
    QNetworkReply* m_pending = nullptr;
    QString m_server;
    QString m_name;
    QString m_key;
    QString m_status;
    QString m_lastUpdate;
    std::optional<WavelogRadio> m_sent;
    QDeadlineTimer m_retry;
    int m_backoff = 1;
};

} // namespace NereusSDR
