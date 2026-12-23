// no-port-check: test-only. Thetis and mi0bot file names appear only in
// source-cite comments that say which upstream line each assertion verifies.
//
// =================================================================
// tests/tst_transverter_tx_wire.cpp  (NereusSDR)
// =================================================================
//
// Transmit through a transverter, on the wire of both protocols
// (docs/architecture/2026-10-25-transverter-design.md section 5.6):
//   - relay: P1 bank 16 C2 bit 0 (networkproto1.c:662 [v2.10.3.15]; mi0bot
//     networkproto1.c:1157 [v2.10.3.13-beta2]) and P2 high-priority byte
//     1400 bit 0 (network.c:1028 [v2.10.3.15]);
//   - paOff: the bits of "Disable HF PA", P1 bank 10 C3 bit 7
//     (networkproto1.c:586), the HL2's bank 10 C2 bit 3 (mi0bot
//     netInterface.c:628-629) and P2 CmdGeneral byte 58 (network.c:904);
//   - onTransverter: the P2 drive gate lets the drive through;
//   - nothing else moves: antenna, low-pass, PureSignal and CW bytes;
//   - paOff arriving while keyed acts at once, and clearing while keyed
//     waits for the unkey (NereusSDR's own rule).
// Nothing here keys a radio.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: No drive above 61.44 MHz off a transverter on P1, 2 m and
//               past its ends. J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code.
//   2026-12-22: Transverters (VHF0-VHF13), the route report and the CW
//               enable going off first on P1. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13), the transmit wire tests. J.J.
//               Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>
#include <QHostAddress>

#include <array>

#include "core/IoBoardHl2.h"
#include "core/P1RadioConnection.h"
#include "core/P2RadioConnection.h"
#include "core/WdspTypes.h"

using namespace NereusSDR;

namespace {

using Bank = std::array<quint8, 5>;

constexpr quint64 kIfHz = 28100000ULL;
constexpr qint64 kFrameNs = 2625000;   // P1RadioConnection::kEp2PacketIntervalUs
constexpr TransverterTx kThrough{true, true, true};

Bank p1Bank(const P1RadioConnection& conn, int bank)
{
    Bank out{};
    conn.composeCcForBankForTest(bank, out.data());
    return out;
}

bool p1PaOff(const P1RadioConnection& conn) { return (p1Bank(conn, 10)[3] & 0x80) != 0; }

// The two C&C subframes of one EP2 frame, from the sender's own pass.
struct Ep2Frame {
    Bank first{};
    Bank second{};
};

class Ep2Seam {
public:
    explicit Ep2Seam(P1RadioConnection& conn) : m_conn(conn)
    {
        m_conn.resetEp2PacerForTest();
        QList<QByteArray> none;
        m_conn.serviceEp2SendForTest(0, &none);
        // Past the banks that setting the connection up forced.
        for (int i = 0; i < 20; ++i) {
            next();
        }
    }
    Ep2Frame next()
    {
        QList<QByteArray> out;
        m_t += kFrameNs;
        m_conn.serviceEp2SendForTest(m_t, &out);
        Ep2Frame f;
        if (out.size() != 1 || out.first().size() != 1032) {
            QTest::qFail("no EP2 frame", __FILE__, __LINE__);
            return f;
        }
        for (int i = 0; i < 5; ++i) {
            f.first[size_t(i)] = quint8(out.first().at(11 + i));
            f.second[size_t(i)] = quint8(out.first().at(523 + i));
        }
        return f;
    }
private:
    P1RadioConnection& m_conn;
    qint64 m_t{0};
};

void setUpP1(P1RadioConnection& conn, HPSDRHW board)
{
    conn.init();
    conn.setBoardForTest(board);
    conn.armEp2ForTest(QHostAddress::LocalHost, 9);
    conn.setTxFrequency(kIfHz);
    conn.setTxDrive(77);
}

using High = std::array<quint8, 1444>;
using Short = std::array<quint8, 60>;

High p2High(P2RadioConnection& conn)
{
    High b{};
    conn.composeCmdHighPriorityForTest(b.data());
    return b;
}
Short p2General(P2RadioConnection& conn)
{
    Short b{};
    conn.composeCmdGeneralForTest(b.data());
    return b;
}
Short p2Tx(P2RadioConnection& conn)
{
    Short b{};
    conn.composeCmdTxForTest(b.data());
    return b;
}

// The offsets where two packets differ.
template <typename T>
QList<int> differences(const T& a, const T& b)
{
    QList<int> at;
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            at.append(int(i));
        }
    }
    return at;
}

CwWireState keyerOn()
{
    CwWireState s;
    s.enable = true;
    s.breakIn = true;
    s.speedWpm = 30;
    s.sidetoneLevel = 40;
    return s;
}

} // namespace

class TestTransverterTxWire : public QObject {
    Q_OBJECT

private slots:
    // ── Protocol 1: only the PA and relay bits move ──────────────────────
    void p1_onlyThePaAndRelayBitsMove_data()
    {
        QTest::addColumn<int>("board");
        QTest::addColumn<int>("lastBank");
        QTest::newRow("angelia") << int(HPSDRHW::Angelia) << 16;
        QTest::newRow("orion mk ii") << int(HPSDRHW::OrionMKII) << 16;
        QTest::newRow("hermes lite 2") << int(HPSDRHW::HermesLite) << 18;
    }
    void p1_onlyThePaAndRelayBitsMove()
    {
        QFETCH(int, board);
        QFETCH(int, lastBank);
        const bool hl2 = HPSDRHW(board) == HPSDRHW::HermesLite;
        P1RadioConnection conn;
        setUpP1(conn, HPSDRHW(board));
        conn.setCwWireState(keyerOn());
        conn.setPuresignalRun(true);
        conn.setMox(true);
        conn.setTrxRelay(true);

        QList<Bank> hf;
        for (int b = 0; b <= lastBank; ++b) {
            hf.append(p1Bank(conn, b));
        }
        QCOMPARE(int(hf[16][0] & 0xFE), 0x24);
        QCOMPARE(int(hf[16][2]), 0x40);          // PureSignal, no relay
        QCOMPARE(int(hf[10][3] & 0x80), 0);

        conn.setTransverterTx(kThrough);
        for (int b = 0; b <= lastBank; ++b) {
            Bank want = hf[b];
            if (b == 10) {
                want[3] |= 0x80;
                if (hl2) {
                    QVERIFY(want[2] & 0x08);
                    want[2] &= quint8(~0x08);
                }
            } else if (b == 16) {
                want[2] |= 0x01;
            }
            QVERIFY2(p1Bank(conn, b) == want, qPrintable(QStringLiteral("bank %1").arg(b)));
        }

        // The relay alone, and the PA alone.
        conn.setMox(false);
        conn.setTransverterTx({true, true, false});
        QVERIFY(!p1PaOff(conn));
        QCOMPARE(int(p1Bank(conn, 16)[2] & 0x01), 1);
        conn.setTransverterTx({true, false, true});
        QVERIFY(p1PaOff(conn));
        QCOMPARE(int(p1Bank(conn, 16)[2] & 0x01), 0);

        // Back to an ordinary band: every byte as it was.
        conn.setTransverterTx({});
        conn.setMox(true);
        for (int b = 0; b <= lastBank; ++b) {
            QVERIFY2(p1Bank(conn, b) == hf[b], qPrintable(QStringLiteral("bank %1").arg(b)));
        }
        conn.setMox(false);
    }

    // ── Protocol 1: the PA bit, the relay and MOX leave in one frame ─────
    void p1_paAndRelayLeaveWithTheKey_data()
    {
        QTest::addColumn<int>("board");
        QTest::newRow("angelia") << int(HPSDRHW::Angelia);
        QTest::newRow("hermes lite 2") << int(HPSDRHW::HermesLite);
    }
    void p1_paAndRelayLeaveWithTheKey()
    {
        QFETCH(int, board);
        P1RadioConnection conn;
        setUpP1(conn, HPSDRHW(board));
        Ep2Seam wire(conn);

        conn.setTransverterTx(kThrough);
        conn.setMox(true);
        conn.setTrxRelay(true);

        Ep2Frame f = wire.next();
        QCOMPARE(int(f.first[0]), 0x13);         // bank 10, MOX
        QVERIFY(f.first[3] & 0x80);              // PA off
        QCOMPARE(int(f.first[1]), 77);           // the drive goes with it
        QCOMPARE(int(f.second[0]), 0x25);        // bank 16, MOX
        QCOMPARE(int(f.second[2] & 0x01), 1);    // relay
        // The banks the key itself forces are not lost.
        QCOMPARE(int(wire.next().first[0]), 0x01);
        f = wire.next();
        QCOMPARE(int(f.first[0]), 0x13);
        QVERIFY(f.first[3] & 0x80);

        // The same state again forces nothing: the rotation goes on to bank 12 (C0 0x16).
        conn.setTransverterTx(kThrough);
        QCOMPARE(int(wire.next().first[0]), 0x17);
        conn.setMox(false);
    }

    // An HL2 I2C transaction that is waiting takes neither subframe.
    void p1Hl2_i2cDoesNotTakeTheFrame()
    {
        P1RadioConnection conn;
        setUpP1(conn, HPSDRHW::HermesLite);
        IoBoardHl2 io;
        io.setDetected(true);
        conn.setIoBoard(&io);
        conn.setIoBoardTxState(int(DSPMode::USB), 14074000);
        Ep2Seam wire(conn);
        conn.ioBoardPollTickForTest();
        QVERIFY(!io.i2cQueueIsEmpty());

        conn.setTransverterTx(kThrough);
        conn.setMox(true);
        const Ep2Frame f = wire.next();
        QCOMPARE(int(f.first[0]), 0x13);
        QCOMPARE(int(f.second[0]), 0x25);
        for (int i = 0; i < 4 && !io.i2cQueueIsEmpty(); ++i) {
            wire.next();
        }
        QVERIFY(io.i2cQueueIsEmpty());           // it went afterwards
        conn.setMox(false);
        conn.setIoBoard(nullptr);
    }

    // ── Protocol 1: paOff changing under a key ───────────────────────────
    void p1_paOffWhileKeyed()
    {
        P1RadioConnection conn;
        setUpP1(conn, HPSDRHW::Angelia);
        Ep2Seam wire(conn);
        // The T/R relay stays engaged throughout, so bit 7 reads the PA only.
        conn.setTrxRelay(true);
        conn.setMox(true);
        wire.next();
        wire.next();
        QVERIFY(!p1PaOff(conn));

        // Arriving: the next frame.
        conn.setTransverterTx(kThrough);
        Ep2Frame f = wire.next();
        QCOMPARE(int(f.first[0]), 0x13);
        QVERIFY(f.first[3] & 0x80);

        // Clearing: the relay goes, the PA waits.
        conn.setTransverterTx({});
        f = wire.next();
        QCOMPARE(int(f.first[0]), 0x13);
        QVERIFY(f.first[3] & 0x80);
        QCOMPARE(int(f.second[0]), 0x25);
        QCOMPARE(int(f.second[2] & 0x01), 0);
        // Not even "Disable HF PA" being cleared brings it back.
        conn.setPaDisabled(false);
        QVERIFY(p1PaOff(conn));

        // The unkey: MOX clear first, then the PA on.
        conn.setMox(false);
        f = wire.next();
        QCOMPARE(int(f.first[0]), 0x00);
        f = wire.next();
        QCOMPARE(int(f.first[0]), 0x12);
        QCOMPARE(int(f.first[3] & 0x80), 0);
        // The wait does not carry into the next key.
        conn.setMox(true);
        QVERIFY(!p1PaOff(conn));
        conn.setMox(false);
    }

    // ── Protocol 1: the CW enable goes off ahead of the transverter ──────
    void p1_keyerOffLeavesFirst()
    {
        P1RadioConnection conn;
        setUpP1(conn, HPSDRHW::Angelia);
        conn.setCwWireState(keyerOn());
        Ep2Seam wire(conn);

        // To a transverter, with an antenna change waiting too.
        conn.setTrxRelay(false);
        conn.setCwWireState({});
        conn.setTransverterTx(kThrough);
        Ep2Frame f = wire.next();
        QCOMPARE(int(f.first[0]), 0x1E);         // bank 13
        QCOMPARE(int(f.first[1] & 0x01), 0);     // the keyer off
        f = wire.next();
        QCOMPARE(int(f.first[0]), 0x12);         // then the PA
        QCOMPARE(int(f.second[0]), 0x24);        // and the relay
        QCOMPARE(int(wire.next().first[0]), 0x12);   // and what waited

        // Leaving it: the same.
        conn.setCwWireState(keyerOn());
        wire.next();
        wire.next();
        conn.setTrxRelay(false);
        conn.setCwWireState({});
        conn.setTransverterTx({});
        QCOMPARE(int(wire.next().first[0]), 0x1E);
        QCOMPARE(int(wire.next().second[0]), 0x24);
        wire.next();

        // On an ordinary band the order stays what it was.
        conn.setCwWireState(keyerOn());
        wire.next();
        wire.next();
        conn.setTrxRelay(false);
        conn.setCwWireState({});
        QCOMPARE(int(wire.next().first[0]), 0x12);
        QCOMPARE(int(wire.next().first[0]), 0x1E);
    }

    // ── The route report: once every bank has gone out ───────────────────
    void p1_routeReportWaitsForEveryBank_data()
    {
        QTest::addColumn<int>("board");
        QTest::addColumn<int>("lastBank");
        QTest::newRow("angelia") << int(HPSDRHW::Angelia) << 16;
        QTest::newRow("hermes lite 2") << int(HPSDRHW::HermesLite) << 18;
    }
    void p1_routeReportWaitsForEveryBank()
    {
        QFETCH(int, board);
        QFETCH(int, lastBank);
        P1RadioConnection conn;
        setUpP1(conn, HPSDRHW(board));
        IoBoardHl2 io;
        if (HPSDRHW(board) == HPSDRHW::HermesLite) {
            io.setDetected(true);
            conn.setIoBoard(&io);
            conn.setIoBoardTxState(int(DSPMode::USB), 14074000);
        }
        Ep2Seam wire(conn);
        QSignalSpy sent(&conn, &RadioConnection::transmitRouteSent);
        conn.setTransverterTx(kThrough);
        conn.setTxFrequency(28200000);
        conn.setTrxRelay(false);                 // forces bank 10, which moves the rotation
        conn.setTxStepAttenuation(3);            // and bank 4
        conn.reportTransmitRouteSent(7);
        if (HPSDRHW(board) == HPSDRHW::HermesLite) {
            conn.ioBoardPollTickForTest();       // I2C takes subframes
        }

        // Each bank's C0, bank 0 first; an I2C subframe has none of them.
        const QList<int> c0 = {0x00, 0x02, 0x04, 0x06, 0x1C, 0x08, 0x0A, 0x0C, 0x0E, 0x10,
                               0x12, 0x14, 0x16, 0x1E, 0x20, 0x22, 0x24, 0x2E, 0x74};
        QSet<int> banks;
        bool newFrequency = false;
        int frames = 0;
        while (sent.isEmpty() && frames < 60) {
            const Ep2Frame f = wire.next();
            ++frames;
            for (const Bank& b : {f.first, f.second}) {
                const int bank = int(c0.indexOf(b[0]));
                if (bank >= 0 && bank <= lastBank) { banks.insert(bank); }
                if (bank == 1) {
                    const quint32 hz = (quint32(b[1]) << 24) | (quint32(b[2]) << 16)
                        | (quint32(b[3]) << 8) | b[4];
                    newFrequency = newFrequency || hz == 28200000;
                }
            }
            if (banks.size() <= lastBank) {
                QStringList left;
                for (int b = 0; b <= lastBank; ++b) {
                    if (!banks.contains(b)) { left << QString::number(b); }
                }
                QVERIFY2(sent.isEmpty(), qPrintable(QStringLiteral("frame %1, banks not seen: %2")
                                                        .arg(frames).arg(left.join(QLatin1Char(' ')))));
            }
        }
        QCOMPARE(sent.size(), 1);
        QCOMPARE(sent.first().first().toULongLong(), 7ULL);
        QCOMPARE(int(banks.size()), lastBank + 1);
        QVERIFY(newFrequency);
        QVERIFY(frames > (lastBank + 1) / 2);
        // Answered once, and a call replaced by another is not answered.
        conn.reportTransmitRouteSent(8);
        wire.next();
        conn.reportTransmitRouteSent(9);
        for (int i = 0; i < 40; ++i) { wire.next(); }
        QCOMPARE(sent.size(), 2);
        QCOMPARE(sent.last().first().toULongLong(), 9ULL);
        conn.setIoBoard(nullptr);
    }

    // Protocol 2 has sent it all when the call runs.
    void p2_routeReportAnswersAtOnce()
    {
        P2RadioConnection conn;
        QSignalSpy sent(&conn, &RadioConnection::transmitRouteSent);
        conn.reportTransmitRouteSent(5);
        QCOMPARE(sent.size(), 1);
        QCOMPARE(sent.first().first().toULongLong(), 5ULL);
    }

    // ── Protocol 2: only the PA, relay and T/R bits move ─────────────────
    // 2 m itself is not a band the radio transmits on: no drive goes out,
    // whatever the model asks for. P2's own gate is in tst_p2_drive_level_wire.
    void p1_noDriveOnTwoMeters_data()
    {
        QTest::addColumn<int>("board");
        QTest::newRow("angelia") << int(HPSDRHW::Angelia);
        QTest::newRow("hermes lite 2") << int(HPSDRHW::HermesLite);
    }
    void p1_noDriveOnTwoMeters()
    {
        QFETCH(int, board);
        P1RadioConnection conn;
        setUpP1(conn, HPSDRHW(board));
        QCOMPARE(int(p1Bank(conn, 10)[1]), 77);
        conn.setTxFrequency(146500000ULL);
        QCOMPARE(int(p1Bank(conn, 10)[1]), 0);
        conn.setTxDrive(255);
        QCOMPARE(int(p1Bank(conn, 10)[1]), 0);
        // XIT past either end, and general coverage on HF, which has drive.
        for (const quint64 hz : {61440001ULL, 143997000ULL, 148001000ULL}) {
            conn.setTxFrequency(hz);
            QCOMPARE(int(p1Bank(conn, 10)[1]), 0);
        }
        for (const quint64 hz : {13000000ULL, 61440000ULL}) {
            conn.setTxFrequency(hz);
            QCOMPARE(int(p1Bank(conn, 10)[1]), 255);
        }

        // A transverter with a 2 m IF has its drive, and loses it in the
        // same frame as the relay when it is left while keyed.
        conn.setTxFrequency(144100000ULL);
        conn.setTxDrive(77);
        conn.setTransverterTx(TransverterTx{true, false, false});
        conn.setMox(true);
        QCOMPARE(int(p1Bank(conn, 10)[1]), 77);
        Ep2Seam wire(conn);
        conn.setTransverterTx({});
        const Ep2Frame left = wire.next();
        QCOMPARE(int(left.first[0]), 0x13);   // bank 10, MOX
        QCOMPARE(int(left.first[1]), 0);
        conn.setTxFrequency(kIfHz);
        QCOMPARE(int(p1Bank(conn, 10)[1]), 77);

        // Tuned onto 2 m, the drive goes off in the next frame.
        for (int i = 0; i < 20; ++i) { wire.next(); }
        conn.setTxFrequency(146500000ULL);
        const Ep2Frame moved = wire.next();
        const bool first = (moved.first[0] & 0xFE) == 0x12;
        const bool second = (moved.second[0] & 0xFE) == 0x12;
        QVERIFY(first || second);
        QCOMPARE(int((first ? moved.first : moved.second)[1]), 0);
    }

    void p2_onlyThePaAndRelayBitsMove_data()
    {
        QTest::addColumn<int>("board");
        QTest::newRow("orion mk ii") << int(HPSDRHW::OrionMKII);
        QTest::newRow("saturn") << int(HPSDRHW::Saturn);
        QTest::newRow("angelia") << int(HPSDRHW::Angelia);
    }
    void p2_onlyThePaAndRelayBitsMove()
    {
        QFETCH(int, board);
        P2RadioConnection conn;
        conn.setBoardForTest(HPSDRHW(board));
        conn.setTxFrequency(kIfHz);
        conn.setTxDrive(77);
        conn.setCwWireState(keyerOn());
        conn.setPuresignalRun(true);
        conn.setMox(true);
        conn.setTrxRelay(true);
        const High hf = p2High(conn);
        const Short hfGeneral = p2General(conn);
        const Short hfTx = p2Tx(conn);
        QCOMPARE(int(hf[1400] & 0x01), 0);
        QCOMPARE(int(hf[345]), 77);
        QCOMPARE(int(hfGeneral[58]), 1);

        // The relay alone: one bit.
        conn.setTransverterTx({true, true, false});
        High want = hf;
        want[1400] |= 0x01;
        QCOMPARE(differences(p2High(conn), want), QList<int>());
        QCOMPARE(differences(p2General(conn), hfGeneral), QList<int>());

        // With the PA off: byte 58, and the Alex T/R relay stays open as
        // Thetis leaves it (netInterface.c:374-383 SetTRXrelay).
        conn.setTransverterTx(kThrough);
        want[1432] &= quint8(~0x08);             // Alex0 bit 27, T/R relay
        want[1433] &= quint8(~0x04);             // Alex0 bit 18, TXRX status
        want[1429] &= quint8(~0x04);             // Alex1 bit 18
        QCOMPARE(differences(p2High(conn), want), QList<int>());
        Short wantGeneral = hfGeneral;
        wantGeneral[58] = 0;
        QCOMPARE(differences(p2General(conn), wantGeneral), QList<int>());
        // CmdTx (the CW fields) has not moved.
        QCOMPARE(differences(p2Tx(conn), hfTx), QList<int>());

        // Back to an ordinary band, and the next key is as it was.
        conn.setMox(false);
        conn.setTransverterTx({});
        conn.setMox(true);
        QCOMPARE(differences(p2High(conn), hf), QList<int>());
        QCOMPARE(differences(p2General(conn), hfGeneral), QList<int>());
        conn.setMox(false);
    }

    // The relay shares byte 1400 with the speaker amplifier mute.
    void p2_relayKeepsTheSpeakerAmplifierBit()
    {
        P2RadioConnection conn;
        conn.setBoardForTest(HPSDRHW::Saturn);
        conn.setSpeakerAmplifierMode(2);         // always off
        const int speaker = p2High(conn)[1400];
        QCOMPARE(speaker & 0x01, 0);
        conn.setTransverterTx({true, true, false});
        QCOMPARE(int(p2High(conn)[1400]), speaker | 0x01);
    }

    // ── Protocol 2: paOff changing under a key ───────────────────────────
    void p2_paOffWhileKeyed()
    {
        P2RadioConnection conn;
        conn.setBoardForTest(HPSDRHW::Saturn);
        conn.setTxFrequency(kIfHz);
        conn.setMox(true);
        conn.setTrxRelay(true);
        QCOMPARE(int(p2General(conn)[58]), 1);

        conn.setTransverterTx(kThrough);
        QCOMPARE(int(p2General(conn)[58]), 0);
        QCOMPARE(int(p2High(conn)[1432] & 0x08), 0);

        conn.setTransverterTx({});
        QCOMPARE(int(p2High(conn)[1400] & 0x01), 0);
        QCOMPARE(int(p2General(conn)[58]), 0);           // waits
        QCOMPARE(int(p2High(conn)[1432] & 0x08), 0);
        conn.setPaDisabled(false);
        QCOMPARE(int(p2General(conn)[58]), 0);

        conn.setMox(false);
        QCOMPARE(int(p2General(conn)[58]), 1);
        conn.setMox(true);
        QCOMPARE(int(p2General(conn)[58]), 1);
        conn.setMox(false);
    }
};

QTEST_GUILESS_MAIN(TestTransverterTxWire)
#include "tst_transverter_tx_wire.moc"
