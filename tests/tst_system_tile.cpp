// no-port-check: NereusSDR-original. No upstream port.
// Modification history (NereusSDR):
//   2026-12-21 - J.J. Boyd (KG4VCF), assisted by OpenAI Codex. Adapted
//                Joe Torrey's (WD5Y) PA tile smoothing from #915 (dc94e4a3a).
//   2026-12-06: PA amps after the volts (home-built sensors, PR 840 by
//               DH1KLM, reworked). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
#include <QtTest/QtTest>
#include "core/PaTempUnit.h"
#include "gui/widgets/SystemTile.h"
#include "gui/widgets/PaRowDisplay.h"

using namespace NereusSDR;

class TstSystemTile : public QObject {
    Q_OBJECT
private slots:
    void voltageAndCurrentFollowElapsedTime()
    {
        PaReadingSmoother volts;
        PaReadingSmoother amps;
        QCOMPARE(volts.smooth(10.0, 0), 10.0);
        QCOMPARE(amps.smooth(0.0, 0), 0.0);
        // One time constant, sampled at different rates.
        double v = 0.0;
        double a = 0.0;
        for (int ms = 1; ms <= 250; ++ms) {
            v = volts.smooth(20.0, ms * 1'000'000LL);
            if (ms % 10 == 0) {
                a = amps.smooth(10.0, ms * 1'000'000LL);
            }
        }
        QVERIFY(qAbs(v - (20.0 - 10.0 / std::exp(1.0))) < 1e-9);
        QVERIFY(qAbs(a - (v - 10.0)) < 1e-9);
        // Sparse remote updates pass through exactly, as does a new calibration.
        QCOMPARE(volts.smooth(13.8, 301'000'000), 13.8);
        amps.reset();
        QCOMPARE(amps.smooth(0.25, 251'000'000), 0.25);
    }

    void burstPaintsLatestAndKeepsTheMinimumInterval()
    {
        // Record deliveries without rendering inside the timed callback.
        // First-use font resolution alone can take more than a paint interval.
        QList<qint64> paints;
        QList<PaRowDisplay::Sample> rows;
        QElapsedTimer clock;
        clock.start();
        PaRowDisplay display(this, [&](const PaRowDisplay::Sample& row) {
            paints.append(clock.elapsed());
            rows.append(row);
        });
        display.submit({12.0, 1.0, {}, false});
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows.first().volts, std::optional<double>(12.0));
        QCOMPARE(rows.first().amps, std::optional<double>(1.0));
        for (int i = 0; i < 100; ++i) {
            display.submit({13.8, 2.5, {}, false});
        }
        QCOMPARE(paints.size(), 1);
        QTRY_COMPARE(paints.size(), 2);
        QCOMPARE(rows.last().volts, std::optional<double>(13.8));
        QCOMPARE(rows.last().amps, std::optional<double>(2.5));
        // A change right after the timer fires still has to wait.
        display.submit({13.6, 0.0, {}, false});
        QCOMPARE(paints.size(), 2);
        QTRY_COMPARE(paints.size(), 3);
        QCOMPARE(rows.last().volts, std::optional<double>(13.6));
        QCOMPARE(rows.last().amps, std::optional<double>(0.0));
        // The sampled millisecond clock truncates at each end.
        QVERIFY(paints[1] - paints[0] >= 99);
        QVERIFY(paints[2] - paints[1] >= 99);
    }

    void sourceChangesCancelPendingPaints()
    {
        QList<PaRowDisplay::Sample> rows;
        PaRowDisplay display(this, [&](const PaRowDisplay::Sample& row) { rows.append(row); });
        display.submit({50.0, 2.5, {}, false});
        display.submit({51.0, 3.0, {}, false});
        display.submit({13.8, {}, {}, true});
        QCOMPARE(rows.size(), 2);
        QVERIFY(rows.last().supply);
        QCOMPARE(rows.last().volts, std::optional<double>(13.8));
        QVERIFY(!rows.last().amps);
        display.submit({13.6, {}, {}, true});
        display.submit({});
        QVERIFY(!rows.last().volts);
        display.submit({{}, {}, 42.5, false});
        QCOMPARE(rows.last().celsius, std::optional<double>(42.5));
        display.submit({{}, {}, 44.0, false});
        display.reset();
        display.submit({{}, {}, 35.0, false});
        QCOMPARE(rows.last().celsius, std::optional<double>(35.0));
        const auto count = rows.size();
        QTest::qWait(150);
        QCOMPARE(rows.size(), count);
    }

    void cpuOnlyWhenBoardHasNoPaTelemetry() {
        SystemTile t;
        t.setCpuPercent(19.0);
        QVERIFY(!t.hasPaRow());
        QCOMPARE(t.cpuRowText(), QStringLiteral("19%"));
    }

    void voltsOnlyOnMkiiClass() {
        SystemTile t;
        t.setPaVolts(13.8);
        t.setCpuPercent(19.0);
        QVERIFY(t.hasPaRow());
        QCOMPARE(t.paRowText(), QStringLiteral("13.8V"));
    }

    void tempOnlyOnHl2() {
        SystemTile t;
        t.setPaTempCelsius(42.5);
        t.setCpuPercent(19.0);
        QVERIFY(t.hasPaRow());
        // Exact match via PaTempUnitNotifier::format(), like
        // bothReadingsShareRowOne below: a literal "42.5" .contains()
        // check assumes Celsius is the ambient persisted unit and
        // silently stops meaning what it says if that unit is ever
        // Fahrenheit (42.5C formats as "108.5F"), instead of proving
        // refreshPaRow()'s temp-only branch (SystemTile.cpp) produces the
        // unprefixed PaTempUnitNotifier::format(m_celsius) it is supposed
        // to (final-fix-wave finding 9).
        QCOMPARE(t.paRowText(), PaTempUnitNotifier::format(42.5));
    }

    void bothReadingsShareRowOne() {
        SystemTile t;
        t.setPaVolts(13.8);
        t.setPaTempCelsius(42.5);
        QVERIFY(t.hasPaRow());
        // Composed-string comparison, not two independent .contains() calls:
        // a regression that dropped the separator ("13.8V42.5C") would still
        // satisfy two independent .contains() checks but must fail this one.
        const QString expected =
            QStringLiteral("13.8V ") + PaTempUnitNotifier::format(42.5);
        QCOMPARE(t.paRowText(), expected);
    }

    void cpuSurvivesWhenBothPaReadingsArrive() {
        SystemTile t;
        t.setCpuPercent(19.0);
        t.setPaVolts(13.8);
        t.setPaTempCelsius(42.5);
        QCOMPARE(t.cpuRowText(), QStringLiteral("19%"));
    }

    void clearingBothHidesRowOne() {
        SystemTile t;
        t.setPaVolts(13.8);
        t.setPaTempCelsius(42.5);
        t.clearPaVolts();
        t.clearPaTemp();
        QVERIFY(!t.hasPaRow());
    }

    void clearingBothResetsCursorToArrow() {
        SystemTile t;
        t.setPaTempCelsius(42.5);
        QCOMPARE(t.cursor().shape(), Qt::PointingHandCursor);
        t.clearPaVolts();
        t.clearPaTemp();
        QCOMPARE(t.cursor().shape(), Qt::ArrowCursor);
    }

    void paLabelIsSettableForG2ePsu() {
        SystemTile t;
        t.setPaLabel(QStringLiteral("PSU"));
        t.setPaVolts(13.4);
        QCOMPARE(t.paLabel(), QStringLiteral("PSU"));
    }

    // Home-built (DIY) sensors: amps follow the volts, and clearing them
    // leaves the row as it was.
    void ampsFollowTheVoltsAndClearBackToTheVolts() {
        SystemTile t;
        t.setPaVolts(13.8);
        t.setPaCurrent(2.5);
        QCOMPARE(t.paRowText(), QStringLiteral("13.8V 2.50A"));
        t.clearPaCurrent();
        QCOMPARE(t.paRowText(), QStringLiteral("13.8V"));
        t.clearPaVolts();
        QVERIFY(!t.hasPaRow());
    }
};
QTEST_MAIN(TstSystemTile)
#include "tst_system_tile.moc"
