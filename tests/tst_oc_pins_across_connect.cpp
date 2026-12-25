// no-port-check: NereusSDR-original test; no upstream logic ported here.
//
// The open-collector output pins across a real connect on Protocol 1.
//   * HL2, N2ADR filter off: the operator's own pins survive two connects.
//     They were erased and saved empty at each one. Found by Joe Torrey (WD5Y).
//   * HL2, filter on: connecting still applies the preset.
//
// Modification history (NereusSDR):
//   2026-12-25 - Original. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                Claude Code.

#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/OcMatrix.h"
#include "core/RadioDiscovery.h"
#include "fakes/ConnectableRadioModel.h"
#include "models/Band.h"
#include "models/RadioModel.h"

using namespace NereusSDR;
using namespace NereusSDR::Test;

class TestOcPinsAcrossConnect : public QObject {
    Q_OBJECT

private:
    static void reconnect(ConnectableRadioModel& harness)
    {
        RadioModel& model = harness.model();
        model.disconnectFromRadio();
        RadioDiscovery::clearHoldOffForTest();
        model.connectToRadio(harness.radioInfo());
        QTRY_COMPARE_WITH_TIMEOUT(model.connectionState(), ConnectionState::Connected, 10000);
    }

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void hl2ConnectAppliesThePresetOnlyWithTheFilterOn()
    {
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& model = harness->model();
        const QString mac = harness->radioInfo().macAddress;
        const QString key = QStringLiteral("hl2IoBoard/n2adrFilter");
        QVERIFY(model.boardCapabilities().hasIoBoardHl2);

        // Never saved counts as on: 40 m is pins 3 and 7 on receive, 3 on
        // transmit (N2adrPreset.cpp).
        QCOMPARE(model.ocMatrix().maskFor(Band::Band40m, /*tx=*/false), quint8(0x44));
        QCOMPARE(model.ocMatrix().maskFor(Band::Band40m, /*tx=*/true), quint8(0x04));

        // Off, with the operator's own pins: kept over two connects.
        AppSettings::instance().setHardwareValue(mac, key, QStringLiteral("False"));
        OcMatrix& oc = model.ocMatrixMutable();
        oc.resetDefaults();
        oc.setPin(Band::Band20m, 4, /*tx=*/true, true);
        oc.setPin(Band::Band40m, 1, /*tx=*/false, true);
        oc.save();
        for (int connects = 0; connects < 2; ++connects) {
            reconnect(*harness);
            if (QTest::currentTestFailed()) { return; }
            OcMatrix saved;
            saved.setMacAddress(mac);
            saved.load();
            for (const OcMatrix* m : {&model.ocMatrix(), static_cast<const OcMatrix*>(&saved)}) {
                QCOMPARE(m->maskFor(Band::Band20m, /*tx=*/true), quint8(0x10));
                QCOMPARE(m->maskFor(Band::Band40m, /*tx=*/false), quint8(0x02));
                QCOMPARE(m->maskFor(Band::Band40m, /*tx=*/true), quint8(0x00));
            }
        }

        // On again: the preset replaces them at the next connect.
        AppSettings::instance().setHardwareValue(mac, key, QStringLiteral("True"));
        reconnect(*harness);
        if (QTest::currentTestFailed()) { return; }
        QCOMPARE(model.ocMatrix().maskFor(Band::Band40m, /*tx=*/false), quint8(0x44));
        QCOMPARE(model.ocMatrix().maskFor(Band::Band40m, /*tx=*/true), quint8(0x04));
        QCOMPARE(model.ocMatrix().maskFor(Band::Band20m, /*tx=*/true), quint8(0x08));
    }
};

QTEST_MAIN(TestOcPinsAcrossConnect)
#include "tst_oc_pins_across_connect.moc"
