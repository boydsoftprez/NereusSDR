// tests/fakes/P2FakeRadio.h
//
// no-port-check: NereusSDR-original loopback test fixture. It implements the
// documented Protocol 2 packet shapes needed to exercise the production UDP
// path; it is not a translation of an upstream implementation.
//
// Modification history (NereusSDR):
//   2026-10-26: CW transmit, every high-priority and DUC (CmdTx) packet
//               kept whole, for the CW wire tests. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-25: a discovery reply, a datagram observer, caller made DDC,
//               status and mic packets, and an optional log, for the
//               stand-in radio program (tests/tools/nereus_stand_in_radio.cpp).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

#pragma once

#include "core/RadioDiscovery.h"

#include <QHostAddress>
#include <QObject>
#include <QVector>

#include <array>
#include <functional>

class QUdpSocket;

namespace NereusSDR::Test {

class P2FakeRadio final : public QObject {
    Q_OBJECT

public:
    explicit P2FakeRadio(QObject* parent = nullptr);
    ~P2FakeRadio() override;

    // Bind one socket for every Protocol 2 port role. preferredOutboundBase
    // is useful when two loopback addresses must represent old/new endpoints
    // with the same negotiated layout; zero selects an available base.
    bool start(const QHostAddress& address = QHostAddress(QHostAddress::LocalHost),
               quint16 preferredOutboundBase = 0);
    void stop();

    RadioInfo radioInfo() const;
    QHostAddress localAddress() const { return m_address; }
    quint16 outboundPortBase() const { return m_outboundBase; }
    quint16 inputRolePortBase() const { return m_inputRoleBase; }

    bool hasClient() const { return m_clientPort != 0; }
    QHostAddress clientAddress() const { return m_clientAddress; }
    quint16 clientPort() const { return m_clientPort; }

    void stopIngress() { m_ingressEnabled = false; }
    void resumeIngress() { m_ingressEnabled = true; }
    bool ingressEnabled() const { return m_ingressEnabled; }

    void sendDdc(int ddc = 2, float iSample = 0.5f, float qSample = 0.0f);
    // Skip `count` DDC sequence numbers, as a radio whose I/Q datagrams were
    // lost on the way would appear (R-R3-32, parity Task 6).
    void skipDdcSequence(quint32 count) { m_ddcSequence += count; }
    void sendStatus();
    void sendWideband(int adc = 0);
    void sendStatusTo(const QHostAddress& clientAddress, quint16 clientPort);
    void sendMalformedStatus();
    void sendWrongRoleStatus();
    bool sendWrongAddressStatus();

    int totalEgressDatagrams() const { return m_totalEgressDatagrams; }
    int highPriorityDatagrams() const { return m_highPriorityDatagrams; }
    int stopCount() const { return m_stopCount; }
    int moxAssertedCount() const { return m_moxAssertedCount; }
    quint8 lastHighPriorityFlags() const { return m_lastHighPriorityFlags; }
    // Byte 1401 of the last high-priority packet, the band outputs, as the
    // OC byte (network.c: (oc_output << 1) & 0xfe). -1 before one arrives.
    int lastHighPriorityOcByte() const { return m_lastHighPriorityOcByte; }
    // Byte 4 (run, MOX) and byte 1400 (transverter out, speaker amplifier
    // mute, ATU tune) of every high-priority packet, in arrival order.
    struct HighPriorityRecord {
        quint8 flags{0};
        quint8 byte1400{0};
    };
    const QVector<HighPriorityRecord>& highPriorityRecords() const { return m_highPriorityRecords; }
    // General command packets (60 bytes, command byte 0x00, outbound base
    // port) and byte 38 of the last one, the network watchdog (R-R3-49).
    int generalDatagrams() const { return m_generalDatagrams; }
    // Every high-priority packet (1444 bytes, outbound base + 3) and every
    // DUC specific packet (CmdTx, 60 bytes, outbound base + 2), whole, in
    // arrival order.
    const QVector<QByteArray>& highPriorityPackets() const { return m_highPriorityPackets; }
    const QVector<QByteArray>& txPackets() const { return m_txPackets; }
    int lastGeneralWatchdog() const { return m_lastGeneralWatchdog; }

    // For the stand-in radio program. A test that calls none of these gets
    // the fake as it always was.
    //
    // A whole discovery reply. With one set, a Protocol 2 probe at the
    // outbound base port is answered with it (byte 4 set to 0x03 while a
    // client is running the radio), a Protocol 1 probe is ignored, and
    // neither makes its sender the client.
    void setDiscoveryReply(const QByteArray& reply) { m_discoveryReply = reply; }
    // Called with every datagram but a discovery probe: its offset from the
    // outbound base port, and the datagram.
    void setDatagramObserver(std::function<void(int, const QByteArray&)> observer)
    {
        m_observer = std::move(observer);
    }
    // Off: no packet is kept, for a run that lasts hours. On by default.
    void setKeepLogs(bool keep) { m_keepLogs = keep; }
    // One DDC packet of 238 I24/Q24 pairs (1428 bytes), numbered per DDC.
    void sendDdcSamples(int ddc, const QByteArray& iq24);
    // One status packet: the 56 bytes after the sequence number.
    void sendStatusBody(const QByteArray& body);
    // One mic packet: 64 big-endian 16-bit samples (128 bytes).
    void sendMic(const QByteArray& samples);
    // As a radio does when its host has gone: forget the client.
    void dropClient();

private:
    static constexpr int kRoleSocketCount = 18; // outbound base .. base+17

    bool bindRoleSockets(const QHostAddress& address, quint16 outboundBase);
    void clearSockets();
    void drainRoleSocket(int offset);
    void learnClient(const QHostAddress& address, quint16 port);
    void sendFromRole(int roleIndex, const QByteArray& datagram);
    QByteArray buildDdcPacket(quint32 sequence, float iSample,
                              float qSample) const;

    std::array<QUdpSocket*, kRoleSocketCount> m_roleSockets{};
    QUdpSocket* m_wrongAddressSocket{nullptr};
    QHostAddress m_address;
    quint16 m_outboundBase{0};
    quint16 m_inputRoleBase{0};
    QHostAddress m_clientAddress;
    quint16 m_clientPort{0};
    bool m_ingressEnabled{true};
    int m_totalEgressDatagrams{0};
    int m_highPriorityDatagrams{0};
    int m_stopCount{0};
    int m_moxAssertedCount{0};
    quint8 m_lastHighPriorityFlags{0};
    int m_lastHighPriorityOcByte{-1};
    QVector<HighPriorityRecord> m_highPriorityRecords;
    QVector<QByteArray> m_highPriorityPackets;
    QVector<QByteArray> m_txPackets;
    int m_generalDatagrams{0};
    int m_lastGeneralWatchdog{-1};
    quint32 m_ddcSequence{0};
    quint32 m_statusSequence{0};
    std::array<quint32, 8> m_widebandSequence{};
    QByteArray m_discoveryReply;
    std::function<void(int, const QByteArray&)> m_observer;
    bool m_keepLogs{true};
    std::array<quint32, 7> m_ddcSampleSequence{};
    quint32 m_micSequence{0};
};

} // namespace NereusSDR::Test
