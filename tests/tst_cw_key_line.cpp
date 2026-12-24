// no-port-check: NereusSDR-original test. Thetis and mi0bot file names
// appear only as cites for the bit layout asserted.
// =================================================================
// tests/tst_cw_key_line.cpp  (NereusSDR)
// =================================================================
//
// CwKeyLine (R-CW-12, R-CW-15): each setter's bit in p1Bits (dot 4, dash 2,
// cwx 1, HL2 cwxPtt 8; Thetis networkproto1.c:738-741 [v2.10.3.15], mi0bot
// networkproto1.c:1247-1252 [v2.10.3.13-beta2]), the change callback, and
// two writer threads driving different bits that never lose one.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-24 - Transverters (VHF0-VHF13): a key pressed while transmit was
//                refused. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-23 - Transverters (VHF0-VHF13): a key that lands as the line
//                starts to hold. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
//   2026-10-26: CW transmit, the host key line tests. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-23: Transverters (VHF0-VHF13): the key that waits for the output
//               pins. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <atomic>
#include <chrono>
#include <thread>
#include <utility>

#include "core/CwKeyLine.h"

using namespace NereusSDR;

using Setter = void (CwKeyLine::*)(bool);
Q_DECLARE_METATYPE(Setter)
Q_DECLARE_METATYPE(NereusSDR::CwKeyLine::Flow)

class TestCwKeyLine : public QObject {
    Q_OBJECT
private slots:
    void eachSetterAloneSetsItsBit_data()
    {
        QTest::addColumn<int>("which");
        QTest::addColumn<int>("p1");
        QTest::addColumn<int>("hl2");
        QTest::newRow("dot")    << 0 << 4 << 4;
        QTest::newRow("dash")   << 1 << 2 << 2;
        QTest::newRow("cwx")    << 2 << 1 << 1;
        QTest::newRow("cwxPtt") << 3 << 0 << 8;
    }
    void eachSetterAloneSetsItsBit()
    {
        QFETCH(int, which);
        QFETCH(int, p1);
        QFETCH(int, hl2);
        CwKeyLine line;
        QCOMPARE(int(line.p1Bits(false)), 0);
        QCOMPARE(int(line.p1Bits(true)), 0);
        switch (which) {
        case 0: line.setDot(true); break;
        case 1: line.setDash(true); break;
        case 2: line.setCwx(true); break;
        default: line.setCwxPtt(true); break;
        }
        QCOMPARE(int(line.p1Bits(false)), p1);
        QCOMPARE(int(line.p1Bits(true)), hl2);
        QCOMPARE(line.dot(), which == 0);
        QCOMPARE(line.dash(), which == 1);
        QCOMPARE(line.cwx(), which == 2);
        QCOMPARE(line.cwxPtt(), which == 3);

        line.setDot(false);
        line.setDash(false);
        line.setCwx(false);
        line.setCwxPtt(false);
        QCOMPARE(int(line.p1Bits(true)), 0);
    }

    void allBitsCombine()
    {
        CwKeyLine line;
        line.setDot(true);
        line.setCwx(true);
        QCOMPARE(int(line.p1Bits(false)), 5);
        line.setDash(true);
        line.setCwxPtt(true);
        QCOMPARE(int(line.p1Bits(false)), 7);
        QCOMPARE(int(line.p1Bits(true)), 15);
    }

    // The callback runs on the writer's thread for a change only.
    void onChangeCalledOnChangeOnly()
    {
        CwKeyLine line;
        int calls = 0;
        line.setOnChange([&calls]() { ++calls; });
        line.setDot(true);
        QCOMPARE(calls, 1);
        line.setDot(true);
        QCOMPARE(calls, 1);
        line.setDash(false);
        QCOMPARE(calls, 1);
        line.setDash(true);
        line.setDot(false);
        QCOMPARE(calls, 3);
    }

    // Two threads, each driving its own bits 100,000 times: neither
    // thread's writes ever undo the other's. Each thread checks its own bits
    // after every write, and the last state holds both threads' last values.
    void concurrentWritersNeverLoseABit()
    {
        constexpr int kIterations = 100000;
        CwKeyLine line;
        std::atomic<int> lostA{0};
        std::atomic<int> lostB{0};
        std::thread a([&]() {
            for (int i = 0; i < kIterations; ++i) {
                const bool on = (i & 1) == 0;
                line.setDot(on);
                line.setCwx(!on);
                if (line.dot() != on || line.cwx() != !on) {
                    lostA.fetch_add(1);
                }
            }
            line.setDot(true);
            line.setCwx(true);
        });
        std::thread b([&]() {
            for (int i = 0; i < kIterations; ++i) {
                const bool on = (i & 1) != 0;
                line.setDash(on);
                line.setCwxPtt(!on);
                if (line.dash() != on || line.cwxPtt() != !on) {
                    lostB.fetch_add(1);
                }
            }
            line.setDash(true);
            line.setCwxPtt(false);
        });
        a.join();
        b.join();
        QCOMPARE(lostA.load(), 0);
        QCOMPARE(lostB.load(), 0);
        QCOMPARE(int(line.p1Bits(true)), 0x07);
    }

    // ── Waiting for the output pins of a transverter ─────────────────────

    // Everything pressed before the pins have settled goes out afterwards in
    // its own lengths and spacing, all of it late by the same time.
    void whatWaitedGoesOutInItsOwnTime()
    {
        CwKeyLine line;
        CwKeyLine::Clock::time_point t{};
        line.setClockForTest([&t] { return t; });
        int posts = 0;
        line.setOnActivity([&posts] { ++posts; });
        line.hold();
        const auto to = [&t](int ms) { t = CwKeyLine::Clock::time_point{} + std::chrono::milliseconds(ms); };
        to(100); line.setCwx(true);
        to(120); line.setCwx(false);
        to(140); line.setCwx(true);
        QCOMPARE(posts, 3);
        QVERIFY(!line.cwx());
        QVERIFY(line.busy());
        QVERIFY(!line.nextDue());
        to(150); line.pass();                 // 50 ms late from here on
        QVERIFY(line.cwx());
        QCOMPARE(line.waiting().count(), 40);
        to(169); QVERIFY(line.cwx());
        QCOMPARE(std::chrono::ceil<std::chrono::milliseconds>(*line.nextDue()).count(), 1);
        to(170); QVERIFY(!line.cwx());
        to(180); line.setCwx(false);          // the last one ends in Pass
        to(189); QVERIFY(!line.cwx());
        to(190); QVERIFY(line.cwx());
        to(229); QVERIFY(line.cwx());
        QVERIFY(line.busy());
        to(230); QVERIFY(!line.cwx());
        QVERIFY(!line.busy());
        QVERIFY(line.lastOut() == t);
        QCOMPARE(line.waiting().count(), 0);
    }

    // Dropped or blocked, a key still down stays up until it is pressed
    // again, and nothing that waited goes out.
    void aDroppedKeyStaysUpUntilPressedAgain()
    {
        CwKeyLine line;
        line.hold();
        line.setDot(true);
        line.setCwx(true);
        line.drop();
        QVERIFY(!line.busy());
        line.pass();
        QCOMPARE(int(line.p1Bits(false)), 0);
        line.setCwx(false);
        QCOMPARE(int(line.p1Bits(false)), 0);
        line.setCwx(true);
        QCOMPARE(int(line.p1Bits(false)), 1);   // the dot is still held off
        line.block();
        QCOMPARE(int(line.p1Bits(false)), 0);
        line.setCwx(false);
        line.setDot(false);
        line.setDash(true);                     // pressed while blocked
        QVERIFY(!line.busy());
        line.hold();
        QVERIFY(!line.busy());                  // nor when the block ends
        line.setDash(false);
        line.setDash(true);
        QVERIFY(line.busy());
        QVERIFY(line.lastWasPaddle());
        QCOMPARE(int(line.p1Bits(false)), 0);
        line.pass();
        QCOMPARE(int(line.p1Bits(false)), 2);
        line.direct();
        QCOMPARE(int(line.p1Bits(false)), 2);
        line.setDash(false);
        QCOMPARE(int(line.p1Bits(false)), 0);
    }

    // Pressed while transmit was refused, a key sends nothing when the refusal
    // ends, whatever the line does then, until it is pressed again.
    void aKeyPressedInABlockWaitsForANewPress_data()
    {
        QTest::addColumn<Setter>("set");
        QTest::addColumn<int>("bits");
        QTest::addColumn<CwKeyLine::Flow>("after");
        const struct { const char* name; Setter set; int bits; } keys[] = {
            {"the CWX key", &CwKeyLine::setCwx, 1},
            {"the CWX PTT", &CwKeyLine::setCwxPtt, 8},
            {"a serial dot", &CwKeyLine::setDot, 4},
            {"a serial dash", &CwKeyLine::setDash, 2},
            {"a soft dot", &CwKeyLine::setSoftDot, 4},
            {"a soft dash", &CwKeyLine::setSoftDash, 2},
        };
        for (const auto& key : keys) {
            QTest::addRow("%s, then hold", key.name) << key.set << key.bits << CwKeyLine::Flow::Hold;
            QTest::addRow("%s, then pass", key.name) << key.set << key.bits << CwKeyLine::Flow::Pass;
            QTest::addRow("%s, then direct", key.name) << key.set << key.bits << CwKeyLine::Flow::Direct;
        }
    }
    void aKeyPressedInABlockWaitsForANewPress()
    {
        QFETCH(Setter, set);
        QFETCH(int, bits);
        QFETCH(CwKeyLine::Flow, after);
        CwKeyLine line;
        int posts = 0;
        line.setOnActivity([&posts] { ++posts; });
        line.block();
        (line.*set)(true);
        if (after == CwKeyLine::Flow::Direct) {
            line.direct();
        } else {
            if (after == CwKeyLine::Flow::Hold) {
                line.hold();
                QVERIFY(!line.busy());
            }
            line.pass();
        }
        QCOMPARE(posts, 0);
        QVERIFY(!line.busy());
        QCOMPARE(int(line.p1Bits(true)), 0);
        (line.*set)(false);
        QCOMPARE(int(line.p1Bits(true)), 0);
        (line.*set)(true);
        QCOMPARE(int(line.p1Bits(true)), bits);
        (line.*set)(false);
        QCOMPARE(int(line.p1Bits(true)), 0);
        QVERIFY(!line.busy());
    }

    // Straight to another band or by way of a wait, a refused key stays up
    // there too. The others on the line are not held up by it, and are told of.
    void aRefusedKeyStaysUpOnAnOrdinaryBand()
    {
        CwKeyLine line;
        int changes = 0;
        line.setOnChange([&changes] { ++changes; });
        line.block();
        line.setDot(true);
        line.hold();
        line.direct();
        QCOMPARE(int(line.p1Bits(false)), 0);
        changes = 0;
        line.setSoftDot(true);                  // the same dot, another key
        QCOMPARE(int(line.p1Bits(false)), 4);
        QCOMPARE(changes, 1);
        line.setSoftDot(false);
        QCOMPARE(int(line.p1Bits(false)), 0);
        QCOMPARE(changes, 2);
        line.setDot(false);
        QCOMPARE(changes, 2);
        line.setDot(true);
        QCOMPARE(int(line.p1Bits(false)), 4);
        QCOMPARE(changes, 3);
    }

    // With break-in off a key down as MOX comes on starts there. One refused
    // before that, or carried in from another band, does not, and neither
    // does any key when something else ends the wait.
    void aKeyDownAsMoxComesOnStartsThere()
    {
        const auto sent = [](CwKeyLine& line) {
            line.pass();
            return int(line.p1Bits(false));
        };
        {
            CwKeyLine line;
            int posts = 0;
            line.setOnActivity([&posts] { ++posts; });
            line.idle();
            line.setDash(true);
            QVERIFY(!line.busy());
            QCOMPARE(posts, 0);
            line.holdForMox();
            QVERIFY(line.busy());
            QCOMPARE(int(line.p1Bits(false)), 0);
            QCOMPARE(sent(line), 2);
            line.idle();                        // MOX off, the key still down
            QCOMPARE(int(line.p1Bits(false)), 0);
            line.holdForMox();
            QCOMPARE(sent(line), 2);
            line.drop();                        // a stop
            line.idle();
            line.holdForMox();
            QCOMPARE(sent(line), 0);
        }
        {
            CwKeyLine line;                     // refused, then break-in off
            line.block();
            line.setDash(true);
            line.idle();
            line.holdForMox();
            QCOMPARE(sent(line), 0);
            line.setDash(false);
            line.setDash(true);
            QCOMPARE(int(line.p1Bits(false)), 2);
        }
        {
            CwKeyLine line;                     // a refusal in between
            line.idle();
            line.setDash(true);
            line.block();
            line.idle();
            line.holdForMox();
            QCOMPARE(sent(line), 0);
        }
        {
            CwKeyLine line;                     // from another band
            line.setDash(true);
            line.idle();
            line.holdForMox();
            QCOMPARE(sent(line), 0);
        }
        for (const bool direct : {false, true}) {
            CwKeyLine line;                     // break-in on, or a band change
            line.idle();
            line.setDash(true);
            direct ? line.direct() : line.hold();
            QVERIFY(!line.busy());
            if (!direct) {
                line.pass();
            }
            QCOMPARE(int(line.p1Bits(false)), 0);
        }
    }

    // A refused key let go just as another key goes down is not a new press:
    // the other one alone goes out.
    void aRefusedKeyLetGoDuringAnotherPressIsNotSent()
    {
        CwKeyLine line;
        line.block();
        line.setDot(true);
        line.hold();
        CwKeyLine::Clock::time_point t{};
        std::thread releaser;
        bool first = true;
        line.setClockForTest([&]() {
            const CwKeyLine::Clock::time_point at = t;
            if (std::exchange(first, false)) {
                // The dot is up before the line has noted the press; its own
                // note waits for the lock.
                releaser = std::thread([&line]() { line.setDot(false); });
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
                t += std::chrono::milliseconds(10);
            }
            return at;
        });
        line.setCwx(true);
        releaser.join();
        line.pass();
        QCOMPARE(int(line.p1Bits(false)), 1);
        t += std::chrono::milliseconds(20);
        QCOMPARE(int(line.p1Bits(false)), 1);
    }

    // MOX let go while the line runs late: what is due still goes out, and
    // of the keys down in the end only one pressed since then is kept.
    void afterFinishOnlyANewPressIsKept()
    {
        for (const bool again : {false, true}) {
            CwKeyLine line;
            CwKeyLine::Clock::time_point t{};
            line.setClockForTest([&t] { return t; });
            const auto to = [&t](int ms) { t = CwKeyLine::Clock::time_point{} + std::chrono::milliseconds(ms); };
            line.hold();
            line.setCwx(true);
            to(50); line.pass();                 // 50 ms late
            line.setCwx(false);
            to(60); line.setDash(true);
            line.finish();
            to(70);
            if (again) {
                line.setDash(false);
                line.setDash(true);
            }
            to(99); QCOMPARE(int(line.p1Bits(false)), 1);
            to(100); QCOMPARE(int(line.p1Bits(false)), 0);
            int posts = 0;
            line.setOnActivity([&posts] { ++posts; });
            line.hold();
            QCOMPARE(line.busy(), again);
            QCOMPARE(posts, int(again));
            line.pass();
            QCOMPARE(int(line.p1Bits(false)), again ? 2 : 0);
            line.hold();                         // no finish() this time
            QVERIFY(!line.busy());
        }
    }

    // A key that lands just as the line turns from passing keys on to
    // holding them is held for its turn, not lost.
    void aKeyLandingAsTheLineTurnsToHoldIsKept()
    {
        CwKeyLine line;
        line.block();
        line.hold();
        line.pass();
        std::thread presser;
        bool first = true;
        line.setClockForTest([&]() {
            if (std::exchange(first, false)) {
                // Its bit is in before the line looks; it waits for the lock.
                presser = std::thread([&line]() { line.setCwx(true); });
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
            return CwKeyLine::Clock::now();
        });
        line.hold();
        presser.join();
        QVERIFY(line.busy());
        line.pass();
        QVERIFY(line.cwx());
        line.setCwx(false);
    }
};

QTEST_GUILESS_MAIN(TestCwKeyLine)
#include "tst_cw_key_line.moc"
