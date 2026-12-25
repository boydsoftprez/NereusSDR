// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original client for https://docs.wavelog.org/developer/api/
#pragma once
#include "core/NereusCoreExport.h"
#include "core/logbook/ServiceHttp.h"
#include "core/wavelog/WavelogV2Client.h"

#include <QDeadlineTimer>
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
    QUrl endpoint() const { return endpointOf(m_server); }
    /// Empty for an address that a key may not be sent to.
    static QUrl endpointOf(const QString& server);
    /// What is known of the key in use. A refused one is not sent anywhere, here
    /// or by the uploads, until another is set or the operator enters it again.
    /// The log may hold a refusal from before, so nothing is sent before it was
    /// asked (WavelogUploads::knowKey).
    enum class KeyState { NotAsked, Usable, Refused };
    KeyState keyState() const { return m_keyState; }
    bool keyIsRefused() const { return m_keyState == KeyState::Refused; }
    void setKeyState(KeyState state);
    /// Changes when what was asked about the key no longer counts.
    int keyTurn() const { return m_keyTurn; }
    bool enabled() const { return m_timer.isActive(); }
    /// The operator wants live updates, also while a refused key stops them.
    bool wanted() const { return m_wanted; }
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
    void stop(const QString& status);
    void send(const WavelogRadio& radio);
    void send2(const WavelogRadio& radio);
    void sent(const WavelogRadio& radio);
    void failed(ServiceProblem problem, int status, int retryAfterSec);
    void report(const QString& status);
    WavelogUploads* m_uploads;
    Reader m_read;
    bool m_remoteClient = false;
    QTimer m_timer;
    ServiceHttp m_http{10 * 1000};
    WavelogV2Client m_client{this, 10 * 1000}; // For a key of version 2.
    bool m_pending = false;
    bool m_wanted = false;
    bool m_testAsked = false; // One update, once the key is known.
    QString m_server;
    QString m_name;
    QString m_key;
    KeyState m_keyState = KeyState::NotAsked;
    int m_keyTurn = 0;
    QString m_status;
    QString m_lastUpdate;
    std::optional<WavelogRadio> m_sent;
    QDeadlineTimer m_retry;
    int m_backoff = 1;
};

} // namespace NereusSDR
