// =================================================================
// tests/tst_oc_outputs_transverters_tab.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original test. OC Outputs > Transverters: a row
// for each transverter the radio has, its pins, the TX pin actions the
// transverters share, the reset, and the box the HF subtab shows for its own
// bands.
//
// Modification history (NereusSDR):
//   2026-12-22 - Transverters (VHF0-VHF13): created. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QCheckBox>
#include <QLabel>
#include <QPushButton>
#include <QTabWidget>

#include "core/AppSettings.h"
#include "core/OcMatrix.h"
#include "gui/UnbuiltFeatures.h"
#include "gui/setup/hardware/OcOutputsHfTab.h"
#include "gui/setup/hardware/OcOutputsTab.h"
#include "gui/setup/hardware/OcOutputsTransvertersTab.h"
#include "gui/setup/hardware/OcPinActionBox.h"
#include "models/RadioModel.h"

using namespace NereusSDR;

namespace {

using Action = OcMatrix::TXPinAction;

Transverter transverter(const QString& name, bool enabled = true)
{
    Transverter t;
    t.used = true;
    t.enabled = enabled;
    t.name = name;
    t.beginMhz = 144.0;
    t.endMhz = 146.0;
    t.loMhz = 116.0;
    return t;
}

} // namespace

class TestOcOutputsTransvertersTab : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    }
    void cleanup() { UnbuiltFeatures::resetForTest(); }

    void aRowForEachTransverter()
    {
        RadioModel model;
        TransverterTable& table = model.transverterTable();
        QVERIFY(table.setSlot(0, transverter(QStringLiteral("144H"))));
        QVERIFY(table.setSlot(13, transverter(QStringLiteral("432"), false)));
        OcOutputsTransvertersTab tab(&model, &model.ocMatrixMutable());
        for (const bool tx : {false, true}) {
            QCOMPARE(tab.nameForTest(0, tx)->text(), QStringLiteral("144H"));
            QVERIFY(!tab.nameForTest(0, tx)->isHidden());
            QVERIFY(tab.nameForTest(0, tx)->isEnabled());
            QVERIFY(!tab.pinForTest(0, 0, tx)->isHidden());
            // Off: its name is dim, and its pins can still be set.
            QVERIFY(!tab.nameForTest(13, tx)->isHidden());
            QVERIFY(!tab.nameForTest(13, tx)->isEnabled());
            QVERIFY(tab.pinForTest(13, 6, tx)->isEnabled());
            QVERIFY(tab.nameForTest(1, tx)->isHidden());
            QVERIFY(tab.pinForTest(1, 0, tx)->isHidden());
        }

        QVERIFY(table.setSlot(1, transverter(QStringLiteral("1296"))));
        QVERIFY(!tab.nameForTest(1, false)->isHidden());
        table.removeSlot(0);
        QVERIFY(tab.nameForTest(0, true)->isHidden());
        QVERIFY(tab.pinForTest(0, 3, true)->isHidden());
    }

    void pinsGoBothWays()
    {
        RadioModel model;
        OcMatrix& pins = model.ocMatrixMutable();
        QVERIFY(model.transverterTable().setSlot(13, transverter(QStringLiteral("144H"))));
        OcOutputsTransvertersTab tab(&model, &pins);
        pins.setPin(Band::VHF13, 2, /*tx=*/false, true);
        QVERIFY(tab.pinForTest(13, 2, false)->isChecked());
        QVERIFY(!tab.pinForTest(13, 2, true)->isChecked());
        tab.pinForTest(13, 5, true)->click();
        QCOMPARE(int(pins.maskFor(Band::VHF13, /*tx=*/true)), 0x20);
        QCOMPARE(int(pins.maskFor(Band::VHF12, /*tx=*/true)), 0);
    }

    // One action per pin, for the transverters only; the HF box edits its own.
    void theActionsAreTheTransverters()
    {
        RadioModel model;
        OcMatrix& pins = model.ocMatrixMutable();
        OcOutputsTransvertersTab tab(&model, &pins);
        OcOutputsHfTab hf(&model, &pins);
        auto* const hfActions = hf.findChild<OcPinActionBox*>();
        QVERIFY(hfActions);
        QCOMPARE(hfActions->title(), QStringLiteral("TX Pin Action mapping"));
        OcPinActionBox* const actions = tab.actionsForTest();
        QCOMPARE(actions->title(), QStringLiteral("Transverters: TX pin actions"));

        actions->checkBoxForTest(1, Action::Tune)->click();
        QCOMPARE(pins.pinAction(OcGroup::Transverter, 1), Action::Tune);
        QCOMPARE(pins.pinAction(OcGroup::Hf, 1), Action::MoxTuneTwoTone);
        QVERIFY(actions->checkBoxForTest(1, Action::Tune)->isChecked());
        QVERIFY(!actions->checkBoxForTest(1, Action::MoxTuneTwoTone)->isChecked());
        QVERIFY(hfActions->checkBoxForTest(1, Action::MoxTuneTwoTone)->isChecked());

        // Clicking the one in force leaves it in force.
        actions->checkBoxForTest(1, Action::Tune)->click();
        QVERIFY(actions->checkBoxForTest(1, Action::Tune)->isChecked());
        QCOMPARE(pins.pinAction(OcGroup::Transverter, 1), Action::Tune);

        hfActions->checkBoxForTest(0, Action::Mox)->click();
        QCOMPARE(pins.pinAction(OcGroup::Hf, 0), Action::Mox);
        QVERIFY(actions->checkBoxForTest(0, Action::MoxTuneTwoTone)->isChecked());
    }

    void theResetIsTheTransvertersOnly()
    {
        RadioModel model;
        OcMatrix& pins = model.ocMatrixMutable();
        pins.setPin(Band::VHF0, 1, true, true);
        pins.setPin(Band::Band20m, 1, true, true);
        pins.setPinAction(OcGroup::Transverter, 2, Action::Mox);
        OcOutputsTransvertersTab tab(&model, &pins);
        QCOMPARE(tab.resetForTest()->text(), QStringLiteral("Reset transverter OC pins"));
        tab.resetForTest()->click();
        QVERIFY(!pins.pinEnabled(Band::VHF0, 1, true));
        QCOMPARE(pins.pinAction(OcGroup::Transverter, 2), Action::MoxTuneTwoTone);
        QVERIFY(pins.pinEnabled(Band::Band20m, 1, true));
    }

    void theGatesCloseWithTheirReason()
    {
        RadioModel model;
        QVERIFY(model.transverterTable().setSlot(0, transverter(QStringLiteral("144H"))));
        OcOutputsTransvertersTab tab(&model, &model.ocMatrixMutable());
        const QString reason = QStringLiteral("On the air");
        tab.setTransmitPinsPermitted(false, reason);
        QVERIFY(!tab.pinForTest(0, 0, true)->isEnabled());
        QVERIFY(tab.pinForTest(0, 0, false)->isEnabled());
        QVERIFY(!tab.resetForTest()->isEnabled());
        QCOMPARE(tab.resetForTest()->toolTip(), reason);
        QVERIFY(tab.actionsForTest()->isEnabled());
        tab.setPinActionsPermitted(false, reason);
        QVERIFY(!tab.actionsForTest()->isEnabled());
        tab.setTransmitPinsPermitted(true, QString());
        QVERIFY(tab.pinForTest(0, 0, true)->isEnabled());
    }

    // After SWL, and only when transverters are built; "Open OC Outputs"
    // finds it by its title.
    void theSubtabIsAfterSwl()
    {
        RadioModel model;
        const auto shown = [&model] {
            OcOutputsTab tab(&model);
            QStringList titles;
            const auto* const tabs = tab.findChild<QTabWidget*>();
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->isTabVisible(i)) { titles << tabs->tabText(i); }
            }
            return titles;
        };
        const QStringList before{QStringLiteral("HF"), QStringLiteral("SWL")};
        QCOMPARE(shown(), before + QStringList{QStringLiteral("Transverters")});
        OcOutputsTab tab(&model);
        tab.showTransverters();
        const auto* const tabs = tab.findChild<QTabWidget*>();
        QCOMPARE(tabs->tabText(tabs->currentIndex()), QStringLiteral("Transverters"));
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, false);
        QCOMPARE(shown(), before);
    }
};

QTEST_MAIN(TestOcOutputsTransvertersTab)
#include "tst_oc_outputs_transverters_tab.moc"
