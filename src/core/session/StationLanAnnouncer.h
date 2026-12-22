// NereusSDR-original one-way Core LAN discovery multicast sender.
// Modification history (NereusSDR):
//   2026-11-26: the interface list and the bound sockets are kept between
//               announcements and found again when QNetworkInformation
//               reports a change, a send fails, or 60 s pass. J.J. Boyd
//               (KG4VCF), AI-assisted via Anthropic Claude Code.
#pragma once

#include "StationLanAnnouncement.h"

#include <QElapsedTimer>
#include <QNetworkInterface>
#include <QObject>
#include <QTimer>

#include <memory>
#include <vector>

class QUdpSocket;

namespace NereusSDR {

bool stationLanListenerServesAddress(const QHostAddress& listener,
                                     const QHostAddress& source);

/// How long the announcer keeps its interface list when nothing reports a
/// network change.
inline constexpr qint64 kStationLanInterfaceRefreshMs = 60000;

/// One source an announcement goes out from: the interface, and the one
/// address of each family on it that serves the listener.
struct StationLanAnnouncementRoute {
    QNetworkInterface interface;
    QHostAddress source;
    bool ipv4 = false;
};

/// The sources an announcement for `listener` goes out from, in the order
/// sent: per eligible interface (up, running, multicast, not loopback),
/// the first IPv4 and the first IPv6 address that serves `listener`.
std::vector<StationLanAnnouncementRoute> stationLanAnnouncementRoutes(
    const QHostAddress& listener, const QList<QNetworkInterface>& interfaces);

class StationLanAnnouncer : public QObject {
    Q_OBJECT

public:
    explicit StationLanAnnouncer(QObject* parent = nullptr);
    ~StationLanAnnouncer() override;

    /// Announces `announcement` for a listener on `listenerAddress`, or
    /// stops: a loopback, multicast or broadcast listener, an announcement
    /// that is not schema 2 (kStationLanAnnouncementSchema) or one that does
    /// not encode is never sent.
    void update(const QHostAddress& listenerAddress,
                const StationLanAnnouncement& announcement);
    void stop();
    bool isActive() const { return m_active; }
    /// What is being announced; default-constructed while stopped.
    StationLanAnnouncement announcement() const { return m_announcement; }
    void announceNow();
    /// Drops the kept interface list and sockets; the next announcement
    /// reads the interfaces again. The network change signals call it.
    void invalidateInterfaces();

    /// Tests only: how many times the interfaces were read, and the
    /// sources the kept sockets send from.
    int interfaceScansForTest() const { return m_interfaceScans; }
    QList<QHostAddress> routeSourcesForTest() const;
    void setInterfaceRefreshMsForTest(qint64 ms) { m_interfaceRefreshMs = ms; }

private:
    struct BoundRoute {
        StationLanAnnouncementRoute route;
        std::unique_ptr<QUdpSocket> socket;   // null when bind failed
    };

    void onTimer();
    void refreshRoutes();

    QTimer m_timer;
    QHostAddress m_listenerAddress;
    StationLanAnnouncement m_announcement;
    bool m_active = false;
    std::vector<BoundRoute> m_routes;
    bool m_routesValid = false;
    QElapsedTimer m_routesAge;
    qint64 m_interfaceRefreshMs = kStationLanInterfaceRefreshMs;
    int m_interfaceScans = 0;
};

} // namespace NereusSDR
