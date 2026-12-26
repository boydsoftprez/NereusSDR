// no-port-check: NereusSDR-original test: a main thread that is held while
// the radio keeps sending collects a bounded number of posted events from the
// per-packet signals of the connection, and ends on the newest readings.
#include <QtTest/QtTest>

#include <array>
#include <thread>

#include "core/MoxController.h"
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

private slots:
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
