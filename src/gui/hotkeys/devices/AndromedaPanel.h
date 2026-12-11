// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include "gui/NereusGuiExport.h"

#include <QByteArray>
#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QPointer>
#include <QTcpServer>
#include <QTimer>
#include <memory>

class QIODevice;
class QTcpSocket;
class QWidget;

namespace NereusSDR {

enum class Band;

class NEREUS_GUI_EXPORT AndromedaPanel final : public QObject {
    Q_OBJECT
public:
    explicit AndromedaPanel(QObject* parent);
    ~AndromedaPanel() override;
    QWidget* createSettings(QWidget* parent);
    QString binding(int kind, int number, int gesture) const;
    static int standardControlNumber(bool saturn, int kind, int number);
    static Band saturnBand(int button);
    bool connected() const { return m_identified; }
    bool isSaturnPanel() const;
    void setRadioAddress(const QHostAddress& address);
    quint16 tcpListeningPort() const { return m_server.serverPort(); }
    void setIndicator(int number, bool on);

signals:
    void statusChanged(const QString& status);
    void connectedChanged(bool connected);
    void radioChanged();
    void tcpListeningPortChanged(quint16 port);
    void control(int kind, int number, int value);
    void panelLost();

private:
    void refresh();
    void stop();
    void closePeer();
    void receive(QIODevice* device);
    void send(const QByteArray& frame);
    void setStatus(const QString& status);
    void resetIdentity();
    void identify(int version);

    QHostAddress m_radioAddress;
    QString m_status;
    QByteArray m_buffer;
    QHash<int, bool> m_indicators;
    QHash<int, bool> m_sentIndicators;
    QTcpServer m_server;
    QPointer<QTcpSocket> m_peer;
    std::unique_ptr<QIODevice> m_serial;
    QTimer m_retry;
    QHostAddress m_expectedPeer;
    int m_pendingTcpIdentity{};
    bool m_registered{};
    bool m_identified{};
};

} // namespace NereusSDR
