// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original USB band output.
// Independently implemented from the Thetis interface. This Qt driver
// abstraction and paired Core API contain no upstream settings or band table.
// The derived settings and band codes are in UsbBcdOutput.cpp.
#pragma once

#include "core/NereusCoreExport.h"

#include <QElapsedTimer>
#include <QObject>
#include <QStringList>
#include <QTimer>
#include <memory>

namespace NereusSDR {

enum class Band : int;
class RadioModel;

class NEREUS_CORE_EXPORT UsbBcdOutput final : public QObject {
    Q_OBJECT

public:
    struct Driver {
        virtual ~Driver() = default;
        virtual bool available() = 0;
        virtual QStringList devices() = 0;
        virtual bool open(const QString& serial) = 0;
        virtual void close() = 0;
        virtual bool connected() = 0;
        virtual bool write(quint8 code) = 0;
    };

    struct Selection {
        bool enabled{false};
        QString serial;
        int source{0}; // -1 follows the transmit slice; nonnegative values are slice ids.
        bool operator==(const Selection&) const = default;
    };

    struct View {
        Selection selection;
        QStringList devices;
        QString status;
        QString revision;
        bool operator==(const View&) const = default;
    };

    explicit UsbBcdOutput(RadioModel* radio, std::unique_ptr<Driver> driver = {});
    ~UsbBcdOutput() override;

    static quint8 bandCode(Band band);
    bool remoteWindow() const;
    bool available(bool onCore) const;
    bool held() const;
    const View& view(bool onCore) const { return onCore ? m_core : m_local; }
    bool configure(bool onCore, const Selection& selection);
    void query(bool onCore, bool scan);

    // The client sets its local namespace only after a verified snapshot.
    // Replies must match this window's one in-flight request.
    void setSession(const QByteArray& identity, bool coreOffered);
    bool beginRequest(quint32 id, bool editing);
    bool awaitingEdit() const { return m_awaitingEdit; }
    void acceptReply(quint32 id, const QString& reply);
    QString answer(const QString& request);

signals:
    void changed();
    void requestCore(const QString& request, bool editing);

private:
    class FtdiDriver;
    void followReceiver();
    void refresh();
    void closeAdapter();
    void setStatus(const QString& status);
    void load(const QString& prefix);
    void scanDevices();
    void request(const QString& action, const Selection* selection = nullptr);

    RadioModel* m_radio;
    std::unique_ptr<Driver> m_driver;
    QTimer m_timer;
    QElapsedTimer m_retry;
    QElapsedTimer m_health;
    QElapsedTimer m_lastScan;
    QString m_serial;
    int m_lastCode{-1};
    QString m_prefix;
    View m_local;
    View m_core;
    bool m_coreOffered{false};
    bool m_driverAvailable{false};
    bool m_lastHeld{false};
    quint32 m_pending{};
    bool m_awaitingEdit{false};
    QElapsedTimer m_requestTime;
};

} // namespace NereusSDR
