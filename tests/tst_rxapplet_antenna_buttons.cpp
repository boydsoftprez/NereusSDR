// no-port-check: test fixture asserts UI behavior, no Thetis port
//
// Phase 3P-F Task 4: verify RxApplet antenna buttons populate per-band from
// AlexController, and auto-switch on band change.
//
//  Scenarios covered:
//   1. Construction with Ant 2 on 20m → RX button shows "ANT2" on 20m.
//   2. Construction with bound-slice TX intent Ant 3 on 20m → TX button
//      shows "ANT3" on 20m.
//   3. The slice tuned from 20m (Ant 2) to 40m (Ant 1) → button label
//      switches; the pan moving on its own leaves it.
//   4. AlexController::antennaChanged for current band → button repopulates.
//   5. No panadapter (nullptr) → no crash; buttons default to "ANT1".
//
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): the jack in use, and why it cannot
//                be changed. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: the button shows the slice's own antenna. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.

#include <QtTest/QtTest>
#include <QApplication>

#include "core/UnbuiltFeatureList.h"
#include "core/accessories/AlexController.h"
#include "gui/applets/RxApplet.h"
#include "models/Band.h"
#include "models/PanadapterModel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransverterTable.h"

#include <QPushButton>
#include <QScopeGuard>

using namespace NereusSDR;

namespace {

Transverter transverterNamed(const QString& name)
{
    Transverter t;
    t.used = true;
    t.enabled = true;
    t.name = name;
    t.beginMhz = 144.0;
    t.endMhz = 146.0;
    t.loMhz = 116.0;
    return t;
}

} // namespace

class TestRxAppletAntennaButtons : public QObject {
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

    // Scenario 1: RX Ant 2 on 20m → RX button shows "ANT2" after construction.
    void rx_ant2_on_20m_shows_ant2_label()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Hermes);
        model.alexControllerMutable().setRxAnt(Band::Band20m, 2);

        // Add a panadapter and set it to 20m.
        model.addPanadapter();
        model.panadapters().first()->setBand(Band::Band20m);

        // Add a slice so RxApplet has a non-null slice.
        model.addSlice();
        SliceModel* slice = model.sliceById(0);

        RxApplet applet(slice, &model);
        QCOMPARE(applet.activeRxAntennaForTest(), 2);
    }

    // Scenario 2: bound-slice TX Ant 3 intent on 20m → TX button shows
    // "ANT3" after construction.
    void tx_ant3_on_20m_shows_ant3_label()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Hermes);

        model.addPanadapter();
        model.panadapters().first()->setBand(Band::Band20m);

        model.addSlice();
        SliceModel* slice = model.sliceById(0);
        slice->setFrequency(14'200'000.0);
        slice->setTxAntenna(QStringLiteral("ANT3"));
        QVERIFY(slice->isTxSlice());
        QCOMPARE(slice->txAntenna(), QStringLiteral("ANT3"));

        RxApplet applet(slice, &model);
        QCOMPARE(applet.activeTxAntennaForTest(), 3);
    }

    // Scenario 3: band change from 20m (Ant 2) to 40m (Ant 1).
    void band_change_repopulates_rx_button()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Hermes);
        // 20m → Ant 2 (RX), 40m → Ant 1 (default)
        model.alexControllerMutable().setRxAnt(Band::Band20m, 2);
        // 40m stays at default Ant 1 (AlexController default)

        model.addPanadapter();
        PanadapterModel* pan = model.panadapters().first();
        pan->setBand(Band::Band20m);

        model.addSlice();
        SliceModel* slice = model.sliceById(0);
        model.enableBandTrackingForTest();

        RxApplet applet(slice, &model);
        QCOMPARE(applet.activeRxAntennaForTest(), 2);   // on 20m → Ant 2

        // The pan alone on 40m: the slice is still on 20m and its Ant 2.
        pan->setBand(Band::Band40m);
        QCoreApplication::processEvents();
        QCOMPARE(applet.activeRxAntennaForTest(), 2);

        // Now the slice.
        slice->setFrequency(7'200'000.0);
        QCoreApplication::processEvents();

        QCOMPARE(applet.activeRxAntennaForTest(), 1);   // on 40m → Ant 1 (default)
    }

    // Scenario 4: antennaChanged for current band → button repopulates.
    void antenna_changed_signal_repopulates_button()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Hermes);
        model.alexControllerMutable().setRxAnt(Band::Band20m, 1);

        model.addPanadapter();
        model.panadapters().first()->setBand(Band::Band20m);

        model.addSlice();
        SliceModel* slice = model.sliceById(0);

        RxApplet applet(slice, &model);
        QCOMPARE(applet.activeRxAntennaForTest(), 1);

        // Mutate the controller and emit — RxApplet should observe it.
        model.alexControllerMutable().setRxAnt(Band::Band20m, 3);
        QCoreApplication::processEvents();

        QCOMPARE(applet.activeRxAntennaForTest(), 3);
    }

    // On a transverter Setup chooses the receive input, so the button is off
    // with the flag's reason, under whatever name the transverter has now.
    void transverter_holds_the_receive_button()
    {
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto reset = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Saturn);
        model.addPanadapter();
        QVERIFY(model.transverterTable().setSlot(0, transverterNamed(QStringLiteral("144H"))));
        SliceModel* const slice = model.sliceById(model.addSlice());
        slice->setFrequency(14200000.0);
        RxApplet applet(slice, &model);
        auto* const rx = applet.findChild<QPushButton*>(QStringLiteral("m_rxAntBtn"));
        auto* const tx = applet.findChild<QPushButton*>(QStringLiteral("m_txAntBtn"));
        QVERIFY(rx && tx);
        QVERIFY(rx->isEnabled());
        const QString usual = rx->toolTip();

        slice->setFrequency(144200000.0);
        QCOMPARE(slice->transverterSlot(), 0);
        QVERIFY(!rx->isEnabled());
        QCOMPARE(rx->toolTip(), QStringLiteral("Set by 144H in Setup"));
        QCOMPARE(rx->accessibleDescription(), QStringLiteral("Set by 144H in Setup"));
        QVERIFY(tx->isEnabled());

        QVERIFY(model.transverterTable().setSlot(0, transverterNamed(QStringLiteral("2M"))));
        QCOMPARE(rx->toolTip(), QStringLiteral("Set by 2M in Setup"));

        // Listening to another device's slice holds it too, and lets go to this.
        VfoWidget::SliceAccess held;
        held.state = VfoWidget::SliceAccess::State::Listening;
        held.heldReason = QStringLiteral("held");
        applet.setSliceAccess(held);
        QVERIFY(!rx->isEnabled());
        applet.setSliceAccess({});
        QVERIFY(!rx->isEnabled());
        QCOMPARE(rx->toolTip(), QStringLiteral("Set by 2M in Setup"));

        // Left while listening: live again when the hold ends.
        applet.setSliceAccess(held);
        slice->setFrequency(14200000.0);
        QCOMPARE(slice->transverterSlot(), -1);
        QVERIFY(!rx->isEnabled());
        applet.setSliceAccess({});
        QVERIFY(rx->isEnabled());
        QCOMPARE(rx->toolTip(), usual);
        QVERIFY(rx->accessibleDescription().isEmpty());
    }

    // Scenario 5: no panadapter → no crash, buttons default to "ANT1".
    void no_panadapter_no_crash()
    {
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Hermes);
        // No addPanadapter() call — model.panadapters() is empty.

        model.addSlice();
        SliceModel* slice = model.sliceById(0);

        RxApplet applet(slice, &model);
        // Buttons default to whatever SliceModel initialises them to ("ANT1").
        QCOMPARE(applet.activeRxAntennaForTest(), 1);
        QCOMPARE(applet.activeTxAntennaForTest(), 1);
    }
};

QTEST_MAIN(TestRxAppletAntennaButtons)
#include "tst_rxapplet_antenna_buttons.moc"
