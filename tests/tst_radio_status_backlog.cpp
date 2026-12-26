// no-port-check: NereusSDR-original test: a main thread that is held while
// the radio keeps sending collects a bounded number of posted events from the
// per-packet signals of the connection, and ends on the newest readings.
#include <QtTest/QtTest>
#include <QSignalSpy>

#include <array>
#include <chrono>
#include <thread>

#include "core/MoxController.h"
#include "core/P2RadioConnection.h"
#include "core/StepAttenuatorController.h"
#include "fakes/QuietRadioConnection.h"
#include "models/RadioModel.h"

using namespace NereusSDR;

class TestRadioStatusBacklog : public QObject {
    Q_OBJECT

    struct MetaCallCounter : QObject {
        int count{0};
        bool eventFilter(QObject*, QEvent* event) override
        {
            if (event->type() == QEvent::MetaCall) { ++count; }
            return false;
        }
    };

    // Runs `send` on another thread while the main thread is held, then lets
    // the main thread take what waits.
    template <typename Send>
    static void whileHeld(const Send& send)
    {
        std::thread(send).join();
        QCoreApplication::sendPostedEvents();
    }

private slots:
    void thePttLevelArrivesAndEndsOnTheNewest()
    {
        Test::QuietRadioConnection connection;
        RadioModel model;
        model.injectConnectionForTest(&connection);
        model.wireRadioStatusForwardsForTest();
        MoxController* const mox = model.moxController();
        QVERIFY(mox);
        QTest::qWait(20);
        MetaCallCounter counter;
        mox->installEventFilter(&counter);
        const auto send = [&connection](bool pressed) { emit connection.micPttFromRadio(pressed); };

        whileHeld([&] { send(true); });
        QVERIFY(mox->isMicPttHeld());
        whileHeld([&] { send(false); });
        QVERIFY(!mox->isMicPttHeld());

        // A stall with a press, a release and a press in it ends pressed.
        whileHeld([&] {
            for (bool pressed : {true, false, true}) {
                for (int i = 0; i < 100; ++i) { send(pressed); }
            }
        });
        QVERIFY(mox->isMicPttHeld());
        whileHeld([&] {
            for (bool pressed : {true, false, true, false}) {
                for (int i = 0; i < 100; ++i) { send(pressed); }
            }
        });
        QVERIFY(!mox->isMicPttHeld());

        // Longer than the store holds, the level changing on the last frame.
        for (bool last : {true, false}) {
            counter.count = 0;
            whileHeld([&] {
                for (int i = 0; i < 20000; ++i) { send(!last); }
                send(last);
            });
            QCOMPARE(mox->isMicPttHeld(), last);
            QVERIFY2(counter.count <= 4, qPrintable(QString::number(counter.count)));
        }

        model.injectConnectionForTest(nullptr);
    }

    void onlyTheNewestPaVoltsWait()
    {
        Test::QuietRadioConnection connection;
        RadioModel model;
        model.injectConnectionForTest(&connection);
        model.wireRadioStatusForwardsForTest();
        QTest::qWait(20);
        MetaCallCounter counter;
        model.installEventFilter(&counter);
        QSignalSpy readings(&model, &RadioModel::paReadingsChanged);

        // A supply that moves by more than 0.05 V on every status frame.
        whileHeld([&connection] {
            for (int i = 0; i < 20000; ++i) {
                emit connection.userAdc0Changed(12.0f + 0.1f * float(i % 7));
                emit connection.supplyVoltsChanged(12.0f + 0.1f * float(i % 7));
            }
        });
        QCOMPARE(counter.count, 1);
        QCOMPARE(readings.size(), 1);
        whileHeld([&connection] { emit connection.userAdc0Changed(13.8f); });
        QCOMPARE(readings.size(), 2);
        model.injectConnectionForTest(nullptr);
    }

    void widebandFramesOfAHeldThreadStopAtTwoSeconds()
    {
        P2RadioConnection p2;
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Saturn);
        model.setConnectionStateForTest(ConnectionState::Connected);
        p2.setBoardForTest(HPSDRHW::Saturn);
        model.injectConnectionForTest(&p2);
        RadioInfo info;
        info.protocol = ProtocolVersion::Protocol2;
        model.setLastRadioInfoForTest(info);
        model.wireWidebandConnectionForTest();
        QVERIFY(model.widebandAdcRateHz(0).has_value());
        QSignalSpy ready(&model, &RadioModel::widebandSpectrumReady);
        const quint64 generation = p2.widebandCaptureEpoch(0)->load();
        const auto send = [&](int count) {
            const QVector<float> samples(16384, 0.01f);
            for (int i = 0; i < count; ++i) {
                const qint64 now = std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now().time_since_epoch()).count();
                emit p2.widebandFrameReadyForGeneration(0, generation, samples, now);
            }
        };
        // One at a time, and a short stall: every frame.
        whileHeld([&] { send(1); });
        QCOMPARE(ready.size(), 1);
        whileHeld([&] { send(10); });
        QCOMPARE(ready.size(), 11);
        // A long one: the newest 30, two seconds at one each 70 ms.
        whileHeld([&] { send(500); });
        QCOMPARE(ready.size(), 41);
        whileHeld([&] { send(1); });
        QCOMPARE(ready.size(), 42);
        model.injectConnectionForTest(nullptr);
    }

    void aHeldMainThreadCollectsFewEvents()
    {
        // Outlives the model, which holds it.
        Test::QuietRadioConnection connection;
        RadioModel model;
        model.injectConnectionForTest(&connection);
        model.wireRadioStatusForwardsForTest();
        StepAttenuatorController attenuatorObject;
        StepAttenuatorController* const attenuator = &attenuatorObject;
        MoxController* const mox = model.moxController();
        QVERIFY(mox);
        attenuator->setRadioConnection(&connection);
        QTest::qWait(20);

        std::array<MetaCallCounter, 3> counters;
        model.installEventFilter(&counters[0]);
        attenuator->installEventFilter(&counters[1]);
        mox->installEventFilter(&counters[2]);

        // The main thread waits here for as long as the packets take.
        constexpr int kPackets = 20000;
        std::thread radio([&connection] {
            const QVector<float> feedback(8, 0.25f);
            const QVector<float> monitor(8, 0.5f);
            for (int i = 1; i <= kPackets; ++i) {
                emit connection.psPairedIqDataReceived(2, feedback, 3, monitor);
                emit connection.micPttFromRadio(false);
                emit connection.adcOverflow(0);
                emit connection.paTelemetryUpdated(quint16(i), quint16(i / 2), 0, 0, 0, 0);
            }
        });
        radio.join();
        QCoreApplication::sendPostedEvents();

        QVERIFY2(counters[0].count <= 8, qPrintable(QString::number(counters[0].count)));
        QVERIFY2(counters[1].count <= 2, qPrintable(QString::number(counters[1].count)));
        QVERIFY2(counters[2].count <= 2, qPrintable(QString::number(counters[2].count)));
        QCOMPARE(model.paRawAdc().forward, quint16(kPackets));
        QVERIFY(!mox->isMicPttHeld());

        // Afterwards each reading arrives as it did before.
        std::thread([&connection] {
            emit connection.paTelemetryUpdated(77, 7, 0, 0, 0, 0);
        }).join();
        QCoreApplication::sendPostedEvents();
        QCOMPARE(model.paRawAdc().forward, quint16(77));

        attenuator->setRadioConnection(nullptr);
        model.injectConnectionForTest(nullptr);
    }
};

QTEST_MAIN(TestRadioStatusBacklog)
#include "tst_radio_status_backlog.moc"
