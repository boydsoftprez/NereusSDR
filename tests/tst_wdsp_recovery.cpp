// no-port-check: NereusSDR-original regression tests for WDSP resources and RX levels.
// 2026-12-21 J.J. Boyd (KG4VCF), with OpenAI Codex assistance.
#include <QtTest>
#include <QScopeGuard>
#include <array>
#include <cmath>
#include "core/wdsp_api.h"

extern "C" {
int nereus_generate_cached_filter();
double nereus_bp1_peak(int channel);
int nereus_close_partial_ps(int channel);
}

class TestWdspRecovery : public QObject {
    Q_OBJECT

private slots:
    void interruptedCacheRestoresNothingAndCanRebuild()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QByteArray file = QFile::encodeName(dir.filePath(QStringLiteral("impulse.bin")));
        init_impulse_cache(1);
        const auto cleanup = qScopeGuard([] { destroy_impulse_cache(); });
        QFile saved(QFile::decodeName(file));
        const auto snapshot = [&]() -> QByteArray {
            if (save_impulse_cache(file.constData()) || !saved.open(QIODevice::ReadOnly)) {
                return {};
            }
            const QByteArray bytes = saved.readAll();
            saved.close();
            return bytes;
        };
        const QByteArray empty = snapshot();
        QVERIFY(!empty.isEmpty());
        QVERIFY(nereus_generate_cached_filter());
        const QByteArray full = snapshot();
        QVERIFY(full.size() > empty.size());
        destroy_impulse_cache();
        init_impulse_cache(1);
        QCOMPARE(read_impulse_cache(file.constData()), 0);
        QCOMPARE(snapshot(), full);

        // Lose the final bucket count after an earlier filter was loaded.
        QVERIFY(saved.resize(full.size() - 1));
        QCOMPARE(read_impulse_cache(file.constData()), -1);
        QCOMPARE(snapshot(), empty);
        QVERIFY(nereus_generate_cached_filter());
        QCOMPARE(snapshot(), full);
    }

    void noiseReductionKeepsAbsoluteBandpassLevel()
    {
        constexpr int kChannel = 13;
        constexpr int kRate = 48000;
        QCOMPARE(OpenChannel(kChannel, 1024, 4096, kRate, kRate, kRate,
                             0, 0, 0.010, 0.025, 0.0, 0.010, 0), 0);
        const auto close = qScopeGuard([] { CloseChannel(kChannel); });
        // CW Standard carries the explicit training band needed for
        // setNNRbypassRun (nnr.c) to engage bp1 in USB.
        constexpr int kCwStandard = 2;
        QCOMPARE(SetRXANNRModel(kChannel, kCwStandard), kCwStandard);
        // RXA.h enum rxaMode. TAPR RXA.c:900-905 [@92e842f] leaves
        // gain selection to bandpass.c:316-329, independent of NR.
        constexpr int kUsb = 1;
        constexpr int kDsb = 2;
        constexpr int kAm = 6;
        struct Filter { int mode; double low; double expected; };
        constexpr std::array<Filter, 3> kFilters{{
            {kDsb, -3000.0, 0.125}, {kUsb, 300.0, 0.125}, {kAm, -3000.0, 0.25}
        }};
        struct Reducer { const char* name; void (*setRun)(int, int); };
        const std::array<Reducer, 5> reducers{{
            {"NR1", SetRXAANRRun}, {"NR2", SetRXAEMNRRun}, {"NR3", SetRXARNNRRun},
            {"NR4", SetRXASBNRRun}, {"NNR", SetRXANNRRun}
        }};
        for (const Filter& filter : kFilters) {
            SetRXAMode(kChannel, filter.mode);
            SetRXABandpassFreqs(kChannel, filter.low, 3000.0);
            for (const Reducer& nr : reducers) {
                // nnr.c setNNRbypassRun only routes NNR through bp1 on
                // sidebands. AM runs the filter for demodulation regardless.
                if (nr.setRun == SetRXANNRRun && filter.mode == kDsb) {
                    continue;
                }
                nr.setRun(kChannel, 1);
                const double measured = nereus_bp1_peak(kChannel);
                nr.setRun(kChannel, 0);
                // Allow for fractional-sample delay of the linear-phase filter.
                QVERIFY2(std::abs(measured / filter.expected - 1.0) < 0.01,
                         qPrintable(QStringLiteral("%1 mode %2 peak %3 expected %4")
                             .arg(QLatin1String(nr.name)).arg(filter.mode)
                             .arg(measured).arg(filter.expected)));
            }
        }
    }

    void pureSignalClosesBeforeIqcIsCreated()
    {
        QVERIFY(nereus_close_partial_ps(14));
    }
};

QTEST_MAIN(TestWdspRecovery)
#include "tst_wdsp_recovery.moc"
