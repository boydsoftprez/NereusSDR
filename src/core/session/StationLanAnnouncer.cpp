// NereusSDR-original one-way Core LAN discovery multicast sender.
// Modification history (NereusSDR):
//   2026-11-26: announceNow() reads the interfaces and binds its sockets
//               only when the kept ones are stale (a network change, a
//               failed send or bind, 60 s); what goes on the wire is the
//               same. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
#include "StationLanAnnouncer.h"

#include <QNetworkInformation>
#include <QNetworkInterface>
#include <QUdpSocket>
#include <QVariant>

namespace NereusSDR {
namespace {

bool eligibleInterface(const QNetworkInterface& interface)
{
    const QNetworkInterface::InterfaceFlags flags = interface.flags();
    return flags.testFlag(QNetworkInterface::IsUp)
        && flags.testFlag(QNetworkInterface::IsRunning)
        && flags.testFlag(QNetworkInterface::CanMulticast)
        && !flags.testFlag(QNetworkInterface::IsLoopBack);
}

} // namespace

bool stationLanListenerServesAddress(const QHostAddress& listener,
                                     const QHostAddress& source)
{
    if (listener.isNull() || listener.isLoopback() || source.isNull() || source.isLoopback()
        || listener.isMulticast() || listener == QHostAddress::Broadcast
        || source == QHostAddress::Any || source == QHostAddress::AnyIPv4
        || source == QHostAddress::AnyIPv6 || source.isMulticast()
        || source == QHostAddress::Broadcast) {
        return false;
    }
    if (listener == QHostAddress::AnyIPv4) {
        return source.protocol() == QAbstractSocket::IPv4Protocol;
    }
    if (listener == QHostAddress::AnyIPv6) {
        return source.protocol() == QAbstractSocket::IPv6Protocol;
    }
    if (listener == QHostAddress::Any) {
        return source.protocol() == QAbstractSocket::IPv4Protocol
            || source.protocol() == QAbstractSocket::IPv6Protocol;
    }
    return listener == source;
}

std::vector<StationLanAnnouncementRoute> stationLanAnnouncementRoutes(
    const QHostAddress& listener, const QList<QNetworkInterface>& interfaces)
{
    std::vector<StationLanAnnouncementRoute> routes;
    for (const QNetworkInterface& interface : interfaces) {
        if (!eligibleInterface(interface)) {
            continue;
        }
        bool usedIpv4Source = false;
        bool usedIpv6Source = false;
        for (const QNetworkAddressEntry& entry : interface.addressEntries()) {
            QHostAddress source = entry.ip();
            if (source.protocol() == QAbstractSocket::IPv6Protocol && source.isLinkLocal()
                && source.scopeId().isEmpty()) {
                source.setScopeId(interface.name());
            }
            if (!stationLanListenerServesAddress(listener, source)) {
                continue;
            }
            const bool isIpv4 = source.protocol() == QAbstractSocket::IPv4Protocol;
            const bool isIpv6 = source.protocol() == QAbstractSocket::IPv6Protocol;
            if ((!isIpv4 && !isIpv6) || (isIpv4 && usedIpv4Source)
                || (isIpv6 && usedIpv6Source)) {
                continue;
            }
            if (isIpv4) {
                usedIpv4Source = true;
            } else {
                usedIpv6Source = true;
            }
            routes.push_back({interface, source, isIpv4});
        }
    }
    return routes;
}

StationLanAnnouncer::StationLanAnnouncer(QObject* parent)
    : QObject(parent)
{
    m_timer.setInterval(kStationLanAnnouncementIntervalMs);
    connect(&m_timer, &QTimer::timeout, this, &StationLanAnnouncer::onTimer);
    // A network change drops the kept interfaces at once. Without a
    // backend (none on this platform, or it would not load) the 60 s
    // refresh and a failed send still catch a change.
    if (QNetworkInformation::instance() == nullptr) {
        QNetworkInformation::loadDefaultBackend();
    }
    if (QNetworkInformation* info = QNetworkInformation::instance()) {
        connect(info, &QNetworkInformation::reachabilityChanged, this,
                &StationLanAnnouncer::invalidateInterfaces);
        connect(info, &QNetworkInformation::transportMediumChanged, this,
                &StationLanAnnouncer::invalidateInterfaces);
    }
}

StationLanAnnouncer::~StationLanAnnouncer() = default;

void StationLanAnnouncer::invalidateInterfaces()
{
    m_routes.clear();
    m_routesValid = false;
}

QList<QHostAddress> StationLanAnnouncer::routeSourcesForTest() const
{
    QList<QHostAddress> sources;
    for (const BoundRoute& bound : m_routes) {
        sources.append(bound.route.source);
    }
    return sources;
}

void StationLanAnnouncer::refreshRoutes()
{
    m_routes.clear();
    ++m_interfaceScans;
    m_routesValid = true;
    m_routesAge.start();
    for (StationLanAnnouncementRoute& route :
         stationLanAnnouncementRoutes(m_listenerAddress, QNetworkInterface::allInterfaces())) {
        auto socket = std::make_unique<QUdpSocket>();
        if (!socket->bind(route.source, 0)) {
            // Not sent from this source this time, as before; the next
            // announcement reads the interfaces again and retries.
            m_routesValid = false;
            m_routes.push_back({std::move(route), nullptr});
            continue;
        }
        socket->setSocketOption(QAbstractSocket::MulticastTtlOption,
                                kStationLanMulticastHopLimit);
        socket->setSocketOption(QAbstractSocket::MulticastLoopbackOption, 0);
        socket->setMulticastInterface(route.interface);
        m_routes.push_back({std::move(route), std::move(socket)});
    }
}

void StationLanAnnouncer::update(const QHostAddress& listenerAddress,
                                 const StationLanAnnouncement& announcement)
{
    QString error;
    if (listenerAddress.isNull() || listenerAddress.isLoopback()
        || listenerAddress.isMulticast() || listenerAddress == QHostAddress::Broadcast
        // iPhone app Task 16: a station sends schema 2 only. Sending schema 1
        // as well would make a desktop from before Task 16 flap between them.
        || announcement.schema != kStationLanAnnouncementSchema
        || encodeStationLanAnnouncement(announcement, &error).isEmpty()) {
        stop();
        return;
    }
    if (m_active && m_listenerAddress == listenerAddress && m_announcement == announcement) {
        return;
    }
    if (m_listenerAddress != listenerAddress) {
        // The sources that serve the listener follow its address.
        invalidateInterfaces();
    }
    m_listenerAddress = listenerAddress;
    m_announcement = announcement;
    m_active = true;
    announceNow();
    m_timer.start();
}

void StationLanAnnouncer::stop()
{
    m_timer.stop();
    m_active = false;
    m_listenerAddress = {};
    m_announcement = {};
    invalidateInterfaces();
}

void StationLanAnnouncer::announceNow()
{
    if (!m_active) {
        return;
    }
    QString error;
    const QByteArray datagram = encodeStationLanAnnouncement(m_announcement, &error);
    if (datagram.isEmpty()) {
        stop();
        return;
    }
    const QHostAddress ipv4Group(QString::fromLatin1(kStationLanIpv4MulticastGroup));
    const QHostAddress ipv6Group(QString::fromLatin1(kStationLanIpv6MulticastGroup));
    if (!m_routesValid || !m_routesAge.isValid() || m_routesAge.elapsed() >= m_interfaceRefreshMs) {
        refreshRoutes();
    }
    bool sendFailed = false;
    for (const BoundRoute& bound : m_routes) {
        if (!bound.socket) {
            continue;
        }
        const qint64 sent = bound.socket->writeDatagram(
            datagram, bound.route.ipv4 ? ipv4Group : ipv6Group, kStationLanDiscoveryPort);
        if (sent < 0) {
            sendFailed = true;
        }
    }
    if (sendFailed) {
        // An address or interface went away: read them again next time.
        m_routesValid = false;
    }
}

void StationLanAnnouncer::onTimer()
{
    announceNow();
}

} // namespace NereusSDR
