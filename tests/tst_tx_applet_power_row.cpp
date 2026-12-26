// no-port-check: NereusSDR-original. Approved transmit power row behavior.
// Modification history (NereusSDR):
// 2026-12-14 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex. Check idle repaints.
// 2026-10-12 J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include <QtTest>
#include "core/AppSettings.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/TxPowerSection.h"
#include "gui/instruments/BarInstrument.h"
#include "models/RadioModel.h"
#include "models/AmplifierModel.h"
#include "models/MainPowerMeter.h"
using namespace NereusSDR;
namespace {
BarInstrument* row(TxApplet& applet, const QString& name)
{
    for (BarInstrument* bar : applet.findChildren<BarInstrument*>()) {
        if (bar->accessibleName() == name) { return bar; }
    }
    return nullptr;
}
} // namespace
class TstTxAppletPowerRow : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
        AppSettings::setProfileOverride(QStringLiteral("tx-power-row-test"));
        AppSettings::instance().clear();
    }
    void receiveRefreshClearsOnceThenLeavesTheWindowIdle()
    {
        // Drive the same refresh as the 50 ms timer, in a window with
        // just the power section so other applet updates cannot mask it.
        class PowerWindow final : public TxPowerSection {
        public:
            using TxPowerSection::TxPowerSection;
            int updates = 0;
            bool event(QEvent* event) override
            {
                if (event->type() == QEvent::UpdateRequest) { ++updates; }
                return TxPowerSection::event(event);
            }
        };
        RadioModel radio(RadioModel::Role::Remote);
        MainPowerMeter* meter = radio.mainPowerMeter();
        PowerWindow section(nullptr, 0, meter, {});
        section.show();
        QVERIFY(QTest::qWaitForWindowExposed(&section));
        const auto refresh = [&](bool transmitting) {
            section.refreshPowerReadouts(meter, transmitting, HPSDRModel::FIRST);
            QCoreApplication::sendPostedEvents(&section, QEvent::UpdateRequest);
        };

        section.setSmoothedForwardPowerW(42.0);
        refresh(true);
        QVERIFY(section.fwdPowerGauge()->hasValue());
        QVERIFY(section.swrGauge()->hasValue());
        const int beforeUnkey = section.updates;
        refresh(false);
        QVERIFY(section.updates > beforeUnkey);
        QVERIFY(!section.fwdPowerGauge()->hasValue());
        QVERIFY(!section.swrGauge()->hasValue());
        QCOMPARE(section.smoothedForwardPowerW(), 0.0);

        const int afterUnkey = section.updates;
        for (int i = 0; i < 20; ++i) {
            refresh(false);
        }
        QCOMPARE(section.updates, afterUnkey);
    }

    void amplifierReadingDriveAndUnkey()
    {
        RadioModel radio(RadioModel::Role::Remote);
        radio.setBoardForTest(HPSDRHW::Saturn);
        radio.currentRadioChanged(RadioInfo{});
        TxApplet applet(&radio);
        QVERIFY(radio.applyMirroredValue("transmitting", true).isEmpty());
        radio.radioStatus().setPowerReadings(42.0, 0.0, 1.12);
        radio.amplifierModel()->applyStationValue("forwardPowerW", 1236.0);
        radio.amplifierModel()->applyStationValue("swr", 1.12);
        radio.amplifierModel()->applyStationValue("present", true);
        radio.amplifierModel()->applyStationValue("operate", true);
        BarInstrument* power = row(applet, QStringLiteral("Forward power gauge"));
        BarInstrument* swr = row(applet, QStringLiteral("SWR gauge"));
        QVERIFY(power != nullptr);
        QVERIFY(swr != nullptr);
        QVERIFY(power->hasValue());
        QCOMPARE(power->value(), 1236.0);
        QCOMPARE(power->reading()->max, 2000.0);
        QCOMPARE(power->reading()->threshold.value(), 1500.0);
        QCOMPARE(power->compactNoteLabel(), QStringLiteral("DRIVE"));
        QCOMPARE(power->compactNoteNumber(), QStringLiteral("42 W"));
        QVERIFY(power->toolTip().contains(QStringLiteral("Power Genius")));
        QVERIFY(power->toolTip().contains(QStringLiteral("measured radio output")));
        QVERIFY(power->toolTip().contains("relative drive"));
        QVERIFY(power->toolTip().contains("measured watts"));
        QVERIFY(power->toolTip().contains("Power Genius · sample age unknown"));
        QVERIFY(power->toolTip().contains("Radio · sample age unknown"));
        QCOMPARE(power->accessibleDescription(), power->toolTip());
        QVERIFY(swr->toolTip().contains("sample age unknown"));
        QVERIFY(!swr->toolTip().contains("last power change"));
        QVERIFY(swr->accessibleDescription().contains(QStringLiteral("Power Genius")));
        QCOMPARE(swr->value(), 1.12);
        // Drive keeps changing while the amplifier supplies the display.
        radio.radioStatus().setPowerReadings(98.0, 0.0, 1.3);
        radio.amplifierModel()->applyStationValue("operate", false);
        QVERIFY(power->compactNoteLabel().isEmpty());
        QCOMPARE(power->reading()->max, 120.0);
        QCOMPARE(power->value(), 98.0);
        QVERIFY(power->toolTip().startsWith(QStringLiteral("Radio")));
        QVERIFY(power->toolTip().contains(QStringLiteral("last power change")));
        QVERIFY(power->toolTip().contains("Radio · sample age unknown"));
        QVERIFY(power->toolTip().contains("relative drive"));
        radio.radioStatus().setPowerReadings(50.0, 0.0, 1.3);
        QCOMPARE(power->value(), 98.0);
        QTRY_COMPARE(power->value(), 83.6);
        QVERIFY(radio.applyMirroredValue("transmitting", false).isEmpty());
        QVERIFY(!power->hasValue());
        QVERIFY(!swr->hasValue());
        QVERIFY(power->accessibleDescription().contains(QStringLiteral("idle")));
        QVERIFY(power->compactNoteLabel().isEmpty());
        // A late power update after unkey cannot resurrect either reading.
        radio.radioStatus().setPowerReadings(10.0, 0.0, 1.4);
        QVERIFY(!power->hasValue());
    }
    void visibleWaveNodeSupplementsTheGaugeWithoutChangingItsSource()
    {
        RadioModel radio(RadioModel::Role::Remote);
        TxApplet applet(&radio);
        auto* power = row(applet, QStringLiteral("Forward power gauge"));
        QVERIFY(power);
        QVERIFY(radio.applyMirroredValue("transmitting", true).isEmpty());
        radio.radioStatus().setPowerReadings(23.0, 0.0, 1.2);
        {
            QObject panel;
            radio.mainPowerMeter()->setWaveNodeReport(&panel, QStringLiteral("WaveNode · FWD 42.0 W"));
            QTRY_VERIFY(power->toolTip().contains("WaveNode · FWD 42.0 W"));
            QVERIFY(power->accessibleDescription().startsWith("Radio"));
            QCOMPARE(radio.mainPowerMeter()->forwardW(), 23.0);
            QTRY_VERIFY(!power->toolTip().contains("WaveNode"));
            radio.mainPowerMeter()->setWaveNodeReport(&panel, QStringLiteral("WaveNode · stale"));
            QTRY_VERIFY(power->toolTip().contains("WaveNode · stale"));
        }
        QVERIFY(radio.mainPowerMeter()->waveNodeReport().isEmpty());
    }
    // The radio's reading is announced only when it changes. The row goes on
    // to the real number by itself, 0 W too.
    void theReadingSettlesWhenTheRadiosStopsChanging()
    {
        RadioModel radio(RadioModel::Role::Remote);
        TxApplet applet(&radio);
        auto* power = row(applet, QStringLiteral("Forward power gauge"));
        QVERIFY(power);
        QVERIFY(radio.applyMirroredValue("transmitting", true).isEmpty());
        radio.radioStatus().setPowerReadings(50.0, 0.5, 1.2);
        auto* section = applet.findChild<TxPowerSection*>();
        QVERIFY(section);
        QCOMPARE(section->smoothedForwardPowerW(), 15.0);   // smoothed: one step of 0.30
        QTRY_COMPARE(power->value(), 50.0);
        radio.radioStatus().setPowerReadings(0.0, 0.0, 1.0);
        QCOMPARE(section->smoothedForwardPowerW(), 35.0);
        QTRY_COMPARE(power->value(), 0.0);
        QVERIFY(power->hasValue());
    }

    void qrpUsesOneDecimal()
    {
        RadioModel radio(RadioModel::Role::Remote);
        radio.mainPowerMeter()->setHardwareModel(HPSDRModel::HERMESLITE);
        TxApplet applet(&radio);
        BarInstrument* power = row(applet, QStringLiteral("Forward power gauge"));
        QVERIFY(power != nullptr);
        QCOMPARE(power->reading()->max, 6.0);
        QCOMPARE(power->reading()->textWithUnit(2.4), QStringLiteral("2.4 W"));
    }
};
QTEST_MAIN(TstTxAppletPowerRow)
#include "tst_tx_applet_power_row.moc"
