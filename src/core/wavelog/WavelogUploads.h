// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original Wavelog v1 client interface.
#pragma once
#include "core/NereusCoreExport.h"

#include "core/LogbookStore.h"
#include <QDateTime>
#include <QMap>
#include <QNetworkAccessManager>
#include <QTimer>

namespace NereusSDR {
class WavelogSync;

class NEREUS_CORE_EXPORT WavelogUploads final : public QObject {
    Q_OBJECT
public:
    explicit WavelogUploads(WavelogSync* sync, QString path = LogbookStore::defaultPath());
    void reset();
    void restore();
    void enableServiceStation(int stationId, bool enabled = true);
    void setServiceStore(const QString& keyFile, const QString& stateFile)
    {
        m_serviceKeyFile = keyFile;
        m_serviceStateFile = stateFile;
    }
    bool serviceManaged() const { return !m_serviceStateFile.isEmpty(); }
    QString serviceKeyFile() const { return m_serviceKeyFile; }
    QString serviceStateFile() const { return m_serviceStateFile; }
    void loadStations();
    void select(int stationId, bool enabled);
    void wake();
    void retry();
    QString destination() const;
    bool enabled() const { return m_enabled; }
    int station() const { return m_station; }
    const QMap<int, QString>& stations() const { return m_stations; }
    QString status() const { return m_status; }
    // Why contacts are not getting through, for the operator. Empty when they
    // are. `stopped` when only the operator can put it right.
    QString problem() const { return m_trouble == Trouble::None ? QString() : m_status; }
    bool stopped() const { return m_trouble == Trouble::Stopped; }
    // When the station last took a contact since this started.
    QDateTime lastSuccess() const { return m_lastSuccess; }
    bool busy() const { return m_reply != nullptr; }

signals:
    void changed();
    void confirmed(qint64 id, const QString& call);

private:
    void cancel();
    void sendNext();
    enum class Trouble { None, Waiting, Stopped };
    void report(const QString& status, Trouble trouble = Trouble::None);
    QUrl api(const QString& method) const;
    WavelogSync* const m_sync;
    const QString m_path;
    QNetworkAccessManager m_network;
    QNetworkReply* m_reply = nullptr;
    QTimer m_timer;
    QMap<int, QString> m_stations;
    int m_station = 0;
    bool m_enabled = false;
    bool m_paused = false;
    qint64 m_lastRejected = 0;
    int m_rejectedCount = 0;
    int m_delay = 5;
    QString m_status;
    Trouble m_trouble = Trouble::None;
    QDateTime m_lastSuccess;
    QString m_serviceKeyFile;
    QString m_serviceStateFile;
};
} // namespace NereusSDR
