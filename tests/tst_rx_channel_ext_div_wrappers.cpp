// =================================================================
// tests/tst_rx_channel_ext_div_wrappers.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original lifecycle test infrastructure.
//
// WDSP external diversity is not an RXA-channel property. It lives in the
// separate two-slot pdiv[] table in div.c and therefore belongs to the
// engine that owns WDSP process-wide state. This target keeps its historical
// name to avoid unrelated CMake churn while testing the WdspEngine contract.
// =================================================================

#include <QtTest/QtTest>

#include "core/WdspEngine.h"
#include "core/wdsp_api.h"
#include <array>
#include <cmath>
#include <random>

using namespace NereusSDR;

class TestWdspEngineExternalDiversity : public QObject {
    Q_OBJECT

    static inline QStringList* s_calls = nullptr;

    static void recordCreate(int id, int run, int nr, int size)
    {
        s_calls->append(QStringLiteral("create:%1:%2:%3:%4")
                            .arg(id).arg(run).arg(nr).arg(size));
    }

    static void recordDestroy(int id)
    {
        s_calls->append(QStringLiteral("destroy:%1").arg(id));
    }

    static void recordProcess(int id, int samples, double**, double* output)
    {
        s_calls->append(QStringLiteral("process:%1:%2").arg(id).arg(samples));
        if (output && samples > 0) {
            output[0] = 123.0;
        }
    }

    static void recordRun(int id, int run)
    {
        s_calls->append(QStringLiteral("run:%1:%2").arg(id).arg(run));
    }

    static void recordNr(int id, int nr)
    {
        s_calls->append(QStringLiteral("nr:%1:%2").arg(id).arg(nr));
    }

    static void recordOutput(int id, int output)
    {
        s_calls->append(QStringLiteral("output:%1:%2").arg(id).arg(output));
    }

    static void recordRotate(int id, int nr, double*, double*)
    {
        s_calls->append(QStringLiteral("rotate:%1:%2").arg(id).arg(nr));
    }

    static WdspEngine::ExternalDiversityApiForTest recordingApi()
    {
        return {
            &recordCreate,
            &recordDestroy,
            &recordProcess,
            &recordRun,
            &recordNr,
            &recordOutput,
            &recordRotate,
        };
    }

private slots:
#ifdef HAVE_WDSP
    void floorNullCancelsCoherentNoiseAndReturnsToManualRotation()
    {
        WdspEngine engine;
        constexpr int kBlock = 1024;
        constexpr int kRate = 48000;
        constexpr int kSlot = 0;
        QVERIFY(engine.createExternalDiversity(kSlot, 2, kBlock));
        const double real[] = {1.0, 0.5};
        const double imaginary[] = {0.0, 0.0};
        engine.configureExternalDiversity(kSlot, 2, real, imaginary, 2);
        engine.setExternalDiversityRunning(kSlot, true);
        std::array<double, 2 * kBlock> primary{}, reference{}, output{};
        double* inputs[] = {primary.data(), reference.data()};
        std::mt19937 rng(17);
        std::normal_distribution<double> noise(0.0, 0.02);
        const auto feed = [&]() {
            for (double& sample : primary) { sample = noise(rng); }
            reference = primary;
            return engine.processExternalDiversity(kSlot, kBlock, inputs, output.data());
        };
        QVERIFY(feed());
        QVERIFY(std::abs(output[0] - 1.5 * primary[0]) < 1e-12);
        engine.configureAutoNull(kSlot, kRate, 200, 3000, 500, false);
        // anull.h:32–53 [@92e842f]. The estimator owns a worker thread.
        std::array<double, 16> info{};
        constexpr int kNulling = 2;
        for (int frame = 0; frame < 200 && info[0] != kNulling; ++frame) {
            QVERIFY(feed());
            QTest::qWait(5);
            GetEXTANULLInfo(kSlot, info.data());
        }
        QCOMPARE(info[0], double(kNulling));
        QVERIFY(feed()); // Mixer slews to new weights over a block.
        QVERIFY(feed());
        double residual = 0.0;
        double power = 0.0;
        for (size_t i = 0; i < primary.size(); ++i) {
            residual += output[i] * output[i];
            power += primary[i] * primary[i];
        }
        QVERIFY(residual < power * 0.1);
        engine.disableAutoNull(kSlot);
        QVERIFY(feed());
        QVERIFY(feed());
        QVERIFY(std::abs(output[0] - 1.5 * primary[0]) < 1e-12);
        engine.configureAutoNull(kSlot, kRate, -3000, -200, 0, true);
        engine.destroyExternalDiversity(kSlot);
        GetEXTANULLInfo(kSlot, info.data());
        QCOMPARE(info[13], 0.0); // No surviving estimator FFT.
    }
#endif

    void configure_before_create_is_a_noop()
    {
        QStringList calls;
        s_calls = &calls;
        WdspEngine engine;
        engine.setExternalDiversityApiForTest(recordingApi());

        double iRotate[2] = {1.0, 1.0};
        double qRotate[2] = {0.0, 0.0};
        double input0[8]{};
        double input1[8]{};
        double* inputs[2] = {input0, input1};
        double output[8]{};

        engine.configureExternalDiversity(0, 2, iRotate, qRotate, 2);
        engine.setExternalDiversityRunning(0, true);
        QVERIFY(!engine.processExternalDiversity(0, 4, inputs, output));
        engine.destroyExternalDiversity(0);

        QVERIFY(calls.isEmpty());
    }

    void create_configure_run_process_stop_destroy_are_ordered()
    {
        QStringList calls;
        s_calls = &calls;
        WdspEngine engine;
        engine.setExternalDiversityApiForTest(recordingApi());

        double iRotate[2] = {1.0, 0.5};
        double qRotate[2] = {0.0, 0.25};
        double input0[8]{};
        double input1[8]{};
        double* inputs[2] = {input0, input1};
        double output[8]{};

        QVERIFY(engine.createExternalDiversity(0, 2, 4));
        engine.configureExternalDiversity(0, 2, iRotate, qRotate, 2);
        engine.setExternalDiversityRunning(0, true);
        QVERIFY(engine.processExternalDiversity(0, 4, inputs, output));
        QCOMPARE(output[0], 123.0);
        engine.setExternalDiversityRunning(0, false);
        engine.destroyExternalDiversity(0);

        QCOMPARE(calls, QStringList({
            QStringLiteral("create:0:0:2:4"),
            QStringLiteral("nr:0:2"),
            QStringLiteral("output:0:2"),
            QStringLiteral("rotate:0:2"),
            QStringLiteral("run:0:1"),
            QStringLiteral("process:0:4"),
            QStringLiteral("run:0:0"),
            QStringLiteral("destroy:0"),
        }));
    }

    void process_requires_created_and_running_state()
    {
        QStringList calls;
        s_calls = &calls;
        WdspEngine engine;
        engine.setExternalDiversityApiForTest(recordingApi());

        double input0[4]{};
        double input1[4]{};
        double* inputs[2] = {input0, input1};
        double output[4]{};

        QVERIFY(!engine.processExternalDiversity(1, 2, inputs, output));
        QVERIFY(engine.createExternalDiversity(1, 2, 2));
        QVERIFY(!engine.processExternalDiversity(1, 2, inputs, output));
        engine.setExternalDiversityRunning(1, true);
        QVERIFY(engine.processExternalDiversity(1, 2, inputs, output));
        engine.setExternalDiversityRunning(1, false);
        QVERIFY(!engine.processExternalDiversity(1, 2, inputs, output));
        engine.destroyExternalDiversity(1);

        QCOMPARE(calls.count(QStringLiteral("process:1:2")), 1);
    }

    void repeated_disable_shutdown_and_destructor_destroy_once()
    {
        QStringList calls;
        s_calls = &calls;
        {
            WdspEngine engine;
            engine.setExternalDiversityApiForTest(recordingApi());
            QVERIFY(engine.createExternalDiversity(0, 2, 4));
            engine.setExternalDiversityRunning(0, true);
            engine.setExternalDiversityRunning(0, false);
            engine.setExternalDiversityRunning(0, false);
            engine.destroyExternalDiversity(0);
            engine.destroyExternalDiversity(0);
            engine.shutdown();
        }

        QCOMPARE(calls.count(QStringLiteral("run:0:0")), 1);
        QCOMPARE(calls.count(QStringLiteral("destroy:0")), 1);
        QVERIFY(calls.indexOf(QStringLiteral("run:0:0"))
                < calls.indexOf(QStringLiteral("destroy:0")));
    }

    void destructor_stops_then_destroys_a_live_slot()
    {
        QStringList calls;
        s_calls = &calls;
        {
            WdspEngine engine;
            engine.setExternalDiversityApiForTest(recordingApi());
            QVERIFY(engine.createExternalDiversity(1, 2, 4));
            engine.setExternalDiversityRunning(1, true);
        }

        QCOMPARE(calls, QStringList({
            QStringLiteral("create:1:0:2:4"),
            QStringLiteral("run:1:1"),
            QStringLiteral("run:1:0"),
            QStringLiteral("destroy:1"),
        }));
    }

    void ids_outside_the_two_wdsp_slots_are_rejected()
    {
        QStringList calls;
        s_calls = &calls;
        WdspEngine engine;
        engine.setExternalDiversityApiForTest(recordingApi());

        QVERIFY(!engine.createExternalDiversity(-1, 2, 4));
        QVERIFY(!engine.createExternalDiversity(2, 2, 4));
        engine.setExternalDiversityRunning(-1, true);
        engine.setExternalDiversityRunning(2, true);
        engine.destroyExternalDiversity(-1);
        engine.destroyExternalDiversity(2);

        QVERIFY(calls.isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestWdspEngineExternalDiversity)
#include "tst_rx_channel_ext_div_wrappers.moc"
