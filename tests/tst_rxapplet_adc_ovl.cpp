// no-port-check: test fixture asserts UI behavior, no Thetis port
//
// Phase 3P-B Task 10: per-ADC OVL split + RX1 preamp wire test.
//
// Part A — OVL badge count:
//   Single-ADC boards (HL2, Hermes) → 1 badge labeled "OVL".
//   Dual-ADC boards (OrionMKII)     → 2 badges labeled "OVL₀" / "OVL₁".
//   Gate: BoardCapabilities::p2PreampPerAdc (added Task 6).
//
// Part B — the P2 preamp bits of byte 1403 on a two-ADC board:
//   setRx2Preamp(true) sends bit 1 and nothing else (RX2's input).
//   setPreamp(true)    sends bit 0 and nothing else (RX1's input).
//   Default (both off) leaves the byte clear.

#include <QtTest/QtTest>
#include <QApplication>

#include "core/P2RadioConnection.h"
#include "core/HpsdrModel.h"
#include "gui/applets/RxApplet.h"
#include "models/RadioModel.h"

using namespace NereusSDR;

class TestRxAppletAdcOvl : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        if (!qApp) {
            static int   argc = 0;
            static char* argv = nullptr;
            new QApplication(argc, &argv);
        }
    }

    // ── Part A: OVL badge count per board family ──────────────────────────

    // HL2 is single-ADC → one OVL badge.
    void hl2_single_badge()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::HermesLite);
        RxApplet applet(nullptr, &model);
        QCOMPARE(applet.visibleOvlBadgeCountForTest(), 1);
    }

    // Hermes is single-ADC → one OVL badge.
    void hermes_single_badge()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Hermes);
        RxApplet applet(nullptr, &model);
        QCOMPARE(applet.visibleOvlBadgeCountForTest(), 1);
    }

    // OrionMKII has p2PreampPerAdc=true → two OVL badges.
    void orionmkii_dual_badges()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::OrionMKII);
        RxApplet applet(nullptr, &model);
        QCOMPARE(applet.visibleOvlBadgeCountForTest(), 2);
    }

    // ── Part B: byte 1403, bit 1 for RX2 and bit 0 for RX1 ───────────────

    void orionmkii_setRx2Preamp_writes_byte_1403_bit1_alone()
    {
        P2RadioConnection conn(nullptr);
        conn.setBoardForTest(HPSDRHW::OrionMKII);
        conn.setRx2Preamp(true);

        quint8 on[1444] = {};
        conn.composeCmdHighPriorityForTest(on);
        QCOMPARE(int(on[1403]), 0x02);

        conn.setRx2Preamp(false);
        quint8 off[1444] = {};
        conn.composeCmdHighPriorityForTest(off);
        QCOMPARE(int(off[1403]), 0x00);
    }

    void orionmkii_setPreamp_writes_byte_1403_bit0_alone()
    {
        P2RadioConnection conn(nullptr);
        conn.setBoardForTest(HPSDRHW::OrionMKII);
        conn.setPreamp(true);

        quint8 on[1444] = {};
        conn.composeCmdHighPriorityForTest(on);
        QCOMPARE(int(on[1403]), 0x01);
    }

    void default_preamps_are_off_byte_1403_clear()
    {
        P2RadioConnection conn(nullptr);
        conn.setBoardForTest(HPSDRHW::OrionMKII);

        quint8 buf[1444] = {};
        conn.composeCmdHighPriorityForTest(buf);
        QCOMPARE(int(buf[1403]), 0x00);
    }
};

QTEST_MAIN(TestRxAppletAdcOvl)
#include "tst_rxapplet_adc_ovl.moc"
