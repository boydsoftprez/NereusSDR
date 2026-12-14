// no-port-check: NereusSDR-original. Common power binding into container meters.
// Modification history (NereusSDR):
// 2026-10-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include <QtTest>
#include <memory>
#include "models/MainPowerMeter.h"
#include "models/AmplifierModel.h"
#include "models/RfKitModel.h"
#include "core/RadioStatus.h"
#include "gui/meters/MeterPoller.h"
#include "gui/meters/MeterWidget.h"
#include "gui/meters/presets/CrossNeedleItem.h"
#include "gui/meters/MeterItem.h"
using namespace NereusSDR;
class TstMainPowerMeterPoller : public QObject {
    Q_OBJECT
private slots:
    void stockCrossFollowsTheSelectedOutputOnly()
    {
        AmplifierModel pgxl;
        RfKitModel rf;
        RadioStatus radio;
        MainPowerMeter output(&pgxl, &rf, &radio);
        MeterPoller poller;
        MeterWidget live;
        MeterWidget preview;
        const auto addDial = [](MeterWidget& widget) {
            auto dial = std::make_unique<CrossNeedleItem>(&widget);
            dial->applyNewItemDefaults();
            widget.addItem(dial.get());
            return dial.release();
        };
        auto* cross = addDial(live);
        auto* draft = addDial(preview);
        poller.setRadioStatus(&radio);
        poller.setMainPowerMeter(&output);
        poller.rescalePowerMeters(100);
        poller.addTarget(&live);
        poller.setInTx(true);
        preview.resetForTxTransition(true);
        qint64 clock = 0;
        poller.setMonotonicSourceForTest([&clock] { return clock; });
        const auto settle = [&] {
            for (int i = 0; i < 65; ++i) {
                clock += 200;
                QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
                poller.copyCachedReadings(&preview, {});
                preview.advanceMeters(clock);
            }
        };
        radio.setPowerReadings(42, 2, 1.5);
        QVERIFY(rf.applyStationValue("forwardPowerW", 900.0));
        QVERIFY(rf.applyStationValue("reflectedPowerW", 36.0));
        QVERIFY(rf.applyStationValue("present", true));
        QVERIFY(rf.applyStationValue("operate", true));
        settle();
        for (auto* face : {cross, draft}) {
            QVERIFY(qAbs(face->channelValue(0) - 900.0) < 0.1);
            QVERIFY(qAbs(face->channelValue(1) - 36.0) < 0.1);
            QVERIFY(!face->crossGuidesAvailable());
        }
        QVERIFY(poller.measurementDescription(cross).contains("Reflected · RF-Kit"));
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxReversePower).value(), 2.0);
        // Reverse alone may change without an output readingChanged signal.
        QVERIFY(rf.applyStationValue("reflectedPowerW", 18.0));
        radio.setPowerReadings(38, 1, 1.4);
        settle();
        QVERIFY(qAbs(cross->channelValue(1) - 18.0) < 0.1);
        QVERIFY(qAbs(draft->channelValue(1) - 18.0) < 0.1);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxReversePower).value(), 1.0);
        poller.copyCachedReadings(&preview, {{"sessionId", "another"}});
        preview.advanceMeters(clock + 1);
        QVERIFY(!draft->channelHasReading(0));
        QVERIFY(!draft->channelHasReading(1));
        QVERIFY(rf.applyStationValue("operate", false));
        settle();
        for (auto* face : {cross, draft}) {
            QVERIFY(qAbs(face->channelValue(0) - 38.0) < 0.1);
            QVERIFY(qAbs(face->channelValue(1) - 1.0) < 0.1);
            QVERIFY(face->channelPeak(1) <= 1.01);
            QVERIFY(!face->crossGuidesAvailable());
        }
        QVERIFY(pgxl.applyStationValue("present", true));
        QVERIFY(pgxl.applyStationValue("operate", true));
        settle();
        QVERIFY(!cross->channelHasReading(1));
        QVERIFY(!draft->channelHasReading(1));
        QVERIFY(rf.applyStationValue("operate", true));
        QVERIFY(pgxl.applyStationValue("operate", false));
        settle();
        QVERIFY(qAbs(cross->channelValue(1) - 18.0) < 0.1);
        poller.setInTx(false);
        preview.resetForTxTransition(false);
        settle();
        QVERIFY(!cross->channelHasReading(0));
        QVERIFY(!cross->channelHasReading(1));
        QVERIFY(!draft->channelHasReading(0));
        QVERIFY(!draft->channelHasReading(1));
    }

    void crossGuidesRequireTheSameRadioAndFreshPower()
    {
        AmplifierModel amp;
        RfKitModel rf;
        RadioStatus radio;
        MainPowerMeter meter(&amp, &rf, &radio);
        MeterPoller poller;
        MeterWidget widget;
        auto* cross = new CrossNeedleItem(&widget);
        cross->applyNewItemDefaults();
        widget.addItem(cross);
        poller.setRadioStatus(&radio);
        poller.setMainPowerMeter(&meter);
        poller.rescalePowerMeters(100);
        poller.addTarget(&widget);
        poller.setInTx(true);
        QVERIFY(!cross->crossGuidesAvailable());
        radio.setForwardPower(65);
        radio.setReflectedPower(3.5);
        radio.setPowerSampleObserved(true);
        qint64 clock = 0;
        poller.setMonotonicSourceForTest([&clock] { return clock; });
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QVERIFY(cross->crossGuidesAvailable());
        amp.applyStationValue("forwardPowerW", 100.);
        amp.applyStationValue("present", true);
        amp.applyStationValue("operate", true);
        radio.setForwardPower(10.);
        radio.setReflectedPower(2.);
        radio.setPowerSampleObserved(true);
        for (int tick=1;tick<=60;++tick) { cross->advanceMeter(tick*200); }
        QVERIFY(cross->channelValue(0)>99.);
        QVERIFY(!cross->crossGuidesAvailable());
        amp.applyStationValue("operate", false);
        cross->advanceMeter(12200);
        QVERIFY(!cross->crossGuidesAvailable());
        radio.setPowerSampleObserved(true);
        clock = 12400;
        QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        QVERIFY(cross->channelValue(0)<=10.);
        QVERIFY(cross->channelPeak(0)<=10.);
        QVERIFY(cross->crossGuidesAvailable());
        poller.setRadioStatus(nullptr);
        QVERIFY(!cross->crossGuidesAvailable());
    }

    void steadyRadioPairAfterAmplifierAndRebuild()
    {
        AmplifierModel amp;
        RfKitModel rf;
        RadioStatus radio;
        MainPowerMeter meter(&amp, &rf, &radio);
        MeterPoller poller;
        MeterWidget widget;
        auto* cross = new CrossNeedleItem(&widget);
        cross->applyNewItemDefaults();
        widget.addItem(cross);
        poller.setRadioStatus(&radio);
        poller.setMainPowerMeter(&meter);
        poller.rescalePowerMeters(100);
        poller.addTarget(&widget);
        poller.setInTx(true);
        qint64 clock = 0;
        poller.setMonotonicSourceForTest([&clock] { return clock; });
        const auto frame = [&poller, &clock] {
            clock += 200;
            QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        };
        radio.setForwardPower(65);
        radio.setReflectedPower(3.5);
        radio.setPowerSampleObserved(true);
        frame();
        QVERIFY(cross->crossGuidesAvailable());
        amp.applyStationValue("forwardPowerW", 100.);
        amp.applyStationValue("present", true);
        amp.applyStationValue("operate", true);
        frame();
        QVERIFY(!cross->crossGuidesAvailable());
        amp.applyStationValue("operate", false);
        frame();
        QVERIFY(!cross->crossGuidesAvailable());

        // Protocol 2 repeats both watts unchanged. There is no powerChanged
        // signal, but the next observed packet is a complete radio pair.
        QSignalSpy changes(&radio, &RadioStatus::powerChanged);
        const auto repeat = [&] {
            radio.setForwardPower(65);
            radio.setReflectedPower(3.5);
            radio.setPowerSampleObserved(true);
            frame();
            QCOMPARE(changes.count(), 0);
        };
        repeat();
        QVERIFY(cross->crossGuidesAvailable());

        auto* added = new CrossNeedleItem(&widget);
        added->applyNewItemDefaults();
        widget.addItem(added);
        frame();
        QVERIFY(!added->crossGuidesAvailable());
        repeat();
        QVERIFY(added->crossGuidesAvailable());
        poller.setInTx(false);
        frame();
        QVERIFY(!cross->crossGuidesAvailable());
        QVERIFY(!added->crossGuidesAvailable());
    }

    void crossGuidesRejectUnpairedUpdates_data()
    {
        QTest::addColumn<QString>("scenario");
        QTest::newRow("invalidated") << QStringLiteral("invalidated");
        QTest::newRow("pending on session change") << QStringLiteral("session");
        QTest::newRow("remote SWR only") << QStringLiteral("remote");
    }

    void crossGuidesRejectUnpairedUpdates()
    {
        QFETCH(QString, scenario);
        RadioStatus radio;
        MeterPoller poller;
        MeterWidget widget;
        auto* cross = new CrossNeedleItem(&widget);
        cross->applyNewItemDefaults();
        widget.addItem(cross);
        QString session = QStringLiteral("first");
        poller.setSessionIdSource([&session] { return session; });
        poller.setRadioStatus(&radio);
        poller.rescalePowerMeters(100);
        poller.addTarget(&widget);
        poller.setInTx(true);
        qint64 clock = 0;
        poller.setMonotonicSourceForTest([&clock] { return clock; });
        const auto frame = [&poller, &clock] {
            clock += 200;
            QVERIFY(QMetaObject::invokeMethod(&poller, "poll", Qt::DirectConnection));
        };
        radio.setForwardPower(65);
        radio.setReflectedPower(3.5);
        radio.setPowerSampleObserved(true);
        frame();
        QVERIFY(cross->crossGuidesAvailable());

        if (scenario == QStringLiteral("session")) {
            radio.setPowerSampleObserved(true);
            session = QStringLiteral("second");
        } else if (scenario == QStringLiteral("remote")) {
            // The Core can send one changed property with two stored values.
            radio.setPowerReadings(65, 3.5, 1.7);
        } else {
            radio.setPowerSampleObserved(false);
        }
        frame();
        QVERIFY(!cross->crossGuidesAvailable());
        if (scenario == QStringLiteral("session")) {
            QVERIFY(!cross->channelHasReading(0));
            QVERIFY(!cross->channelHasReading(1));
        }
        radio.setPowerSampleObserved(true);
        frame();
        QVERIFY(cross->crossGuidesAvailable());
    }

    void powerGeniusSamplesAreIndependentDuringTransmit()
    {
        AmplifierModel amp;
        RfKitModel rf;
        RadioStatus radio;
        MainPowerMeter meter(&amp, &rf, &radio);
        MeterPoller poller;
        poller.setMainPowerMeter(&meter);
        poller.setInTx(true);
        TextItem forward;
        forward.setBindingId(MeterBinding::TxPower);
        TextItem swr;
        swr.setBindingId(MeterBinding::TxSwr);
        amp.applyStatusFrame({{"state", "TRANSMIT_A"}, {"peakfwd", "60"}});
        QVERIFY(poller.measurementDescription(&forward).contains("Power Genius · sample received"));
        QVERIFY(poller.measurementDescription(&swr).contains("sample age unknown"));
        const QElapsedTimer first = amp.forwardSample();
        amp.applyStatusFrame({{"temp", "26"}, {"swr", "-24.5"}});
        QVERIFY(poller.measurementDescription(&swr).contains("sample received"));
        const QElapsedTimer swrSample = amp.swrSample();
        QVERIFY(amp.forwardSample() == first);
        QSignalSpy updates(&amp, &AmplifierModel::statusChanged);
        QTRY_VERIFY(first.elapsed() > 0);
        amp.applyStatusFrame({{"peakfwd", "60"}});
        QVERIFY(amp.forwardSample().isValid());
        QVERIFY(amp.forwardSample() != first);
        QVERIFY(amp.swrSample() == swrSample);
        QCOMPARE(updates.count(), 0);
        amp.applyStatusFrame({{"peakfwd", "invalid"}});
        QVERIFY(poller.measurementDescription(&forward).contains("sample age unknown"));
        QVERIFY(amp.swrSample() == swrSample);
        amp.applyStatusFrame({{"state", "IDLE"}, {"peakfwd", "60"}, {"swr", "-24.5"}});
        QVERIFY(!amp.forwardSample().isValid());
        QVERIFY(!amp.swrSample().isValid());
        amp.applyStatusFrame({{"state", "TRANSMIT_B"}, {"peakfwd", "60"}});
        QVERIFY(amp.forwardSample().isValid());
        amp.setStationConnectionState({});
        QVERIFY(!amp.forwardSample().isValid());
        amp.applyStatusFrame({{"temp", "26"}});
        amp.applyStatusFrame({{"peakfwd", "60"}});
        QVERIFY(!amp.forwardSample().isValid());
        amp.applyStatusFrame({{"state", "TRANSMIT_B"}, {"peakfwd", "60"}});
        QVERIFY(amp.forwardSample().isValid());
    }

    void amplifierReadingsAndScaleSurviveRadioUpdatesAndReplay()
    {
        AmplifierModel amp;
        RfKitModel rf;
        RadioStatus radio;
        MainPowerMeter meter(&amp, &rf, &radio);
        MeterPoller poller;
        MeterWidget first;
        poller.setRadioStatus(&radio);
        poller.rescalePowerMeters(100);
        poller.setMainPowerMeter(&meter);
        poller.addTarget(&first);
        radio.setPowerReadings(42.0, 3.0, 1.2);
        amp.applyStationValue("forwardPowerW", 1236.0);
        amp.applyStationValue("swr", 1.12);
        amp.applyStationValue("present", true);
        amp.applyStationValue("operate", true);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxPower).value(), 1236.0);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxSwr).value(), 1.12);
        TextItem forward;
        forward.setBindingId(MeterBinding::TxPower);
        TextItem reverse;
        reverse.setBindingId(MeterBinding::TxReversePower);
        QVERIFY(poller.measurementDescription(&forward).contains("Power Genius"));
        QVERIFY(poller.measurementDescription(&forward).contains("idle"));
        QVERIFY(poller.measurementDescription(&reverse).contains("Radio"));
        QCOMPARE(first.powerScale(), 1500);
        QCOMPARE(first.powerScaleTop(), 2000.0);
        poller.setInTx(true);
        QVERIFY(poller.measurementDescription(&forward).contains("last power change"));
        QVERIFY(poller.measurementDescription(&forward).contains("sample age unknown"));
        QVERIFY(poller.measurementDescription(&reverse).contains("sample age unknown"));
        QVERIFY(!poller.measurementDescription(&reverse).contains("last power change"));
        QVERIFY(poller.measurementDescription(&reverse).contains("Radio"));
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxPower).value(), 1236.0);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxSwr).value(), 1.12);
        radio.setPowerReadings(98.0, 4.0, 1.4);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxPower).value(), 1236.0);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxSwr).value(), 1.12);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxReversePower).value(), 4.0);
        poller.rescalePowerMeters(200);
        QCOMPARE(first.powerScaleTop(), 2000.0);
        MeterWidget second;
        poller.addTarget(&second);
        QCOMPARE(second.powerScaleTop(), 2000.0);
        amp.applyStationValue("present", false);
        QVERIFY(amp.operate());
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxPower).value(), 98.0);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxSwr).value(), 1.4);
        QCOMPARE(first.powerScale(), 200);
        QCOMPARE(second.powerScaleTop(), 240.0);
    }
    void settingRadioStatusAfterRuleCannotOverwriteAmplifier()
    {
        AmplifierModel amp;
        RfKitModel rf;
        RadioStatus radio;
        MainPowerMeter meter(&amp, &rf, &radio);
        amp.applyStationValue("forwardPowerW", 1236.0);
        amp.applyStationValue("present", true);
        amp.applyStationValue("operate", true);
        MeterPoller poller;
        poller.setMainPowerMeter(&meter);
        poller.setRadioStatus(&radio);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxPower).value(), 1236.0);
        poller.setMainPowerMeter(nullptr);
        QCOMPARE(poller.cachedReading({}, MeterBinding::TxPower).value(), 0.0);
        poller.setRadioStatus(nullptr);
        poller.setMainPowerMeter(&meter);
        double consumerValue = 0;
        poller.addReadingConsumer(this, {}, {MeterBinding::TxPower},
            [&consumerValue](int, double value) { consumerValue = value; });
        const QMetaObject::Connection consumerConnection = connect(&poller, &MeterPoller::readingUpdated,
            this, [&consumerValue](const QJsonObject&, int binding, double value) {
                if (binding == MeterBinding::TxPower) { consumerValue = value; }
            });
        QCOMPARE(consumerValue, 1236.0);
        poller.setMainPowerMeter(nullptr);
        QVERIFY(consumerValue < 0);
        disconnect(consumerConnection);
        poller.removeReadingConsumer(this);
    }
};
QTEST_MAIN(TstMainPowerMeterPoller)
#include "tst_main_power_meter_poller.moc"
