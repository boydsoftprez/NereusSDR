// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_p1_no_drive_above_hf.cpp  (NereusSDR)
// =================================================================
//
// Protocol 1 sends no drive while the transmit frequency is above the radio's
// own 61.44 MHz (2 m, and what XIT reaches past its ends), whatever the model
// asks for. Below it, general coverage included, the drive is as it was.
// Protocol 2's own gate is in tst_p2_drive_level_wire.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27: original implementation for NereusSDR by J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>
#include <QHostAddress>

#include <array>

#include "core/P1RadioConnection.h"

using namespace NereusSDR;

namespace {

using Bank = std::array<quint8, 5>;

constexpr quint64 k10mHz = 28100000ULL;
constexpr qint64 kFrameNs = 2625000;   // P1RadioConnection::kEp2PacketIntervalUs

Bank p1Bank(const P1RadioConnection& conn, int bank)
{
    Bank out{};
    conn.composeCcForBankForTest(bank, out.data());
    return out;
}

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
    conn.setTxFrequency(k10mHz);
    conn.setTxDrive(77);
}

} // namespace

class TestP1NoDriveAboveHf : public QObject {
    Q_OBJECT

private slots:
    void noDriveAboveTheRadiosOwnRange_data()
    {
        QTest::addColumn<int>("board");
        QTest::newRow("angelia") << int(HPSDRHW::Angelia);
        QTest::newRow("hermes lite 2") << int(HPSDRHW::HermesLite);
    }
    void noDriveAboveTheRadiosOwnRange()
    {
        QFETCH(int, board);
        P1RadioConnection conn;
        setUpP1(conn, HPSDRHW(board));
        QCOMPARE(int(p1Bank(conn, 10)[1]), 77);
        conn.setTxFrequency(146500000ULL);
        QCOMPARE(int(p1Bank(conn, 10)[1]), 0);
        conn.setTxDrive(255);
        QCOMPARE(int(p1Bank(conn, 10)[1]), 0);
        // XIT past either end of 2 m, and general coverage on HF, which has
        // drive.
        for (const quint64 hz : {61440001ULL, 143997000ULL, 148001000ULL}) {
            conn.setTxFrequency(hz);
            QCOMPARE(int(p1Bank(conn, 10)[1]), 0);
        }
        for (const quint64 hz : {13000000ULL, 61440000ULL}) {
            conn.setTxFrequency(hz);
            QCOMPARE(int(p1Bank(conn, 10)[1]), 255);
        }

        // Tuned onto 2 m, the drive goes off in the next frame.
        Ep2Seam wire(conn);
        conn.setTxFrequency(146500000ULL);
        const Ep2Frame moved = wire.next();
        const bool first = (moved.first[0] & 0xFE) == 0x12;
        const bool second = (moved.second[0] & 0xFE) == 0x12;
        QVERIFY(first || second);
        QCOMPARE(int((first ? moved.first : moved.second)[1]), 0);
    }
};

QTEST_GUILESS_MAIN(TestP1NoDriveAboveHf)
#include "tst_p1_no_drive_above_hf.moc"
