// tests/tst_pa_gain_by_band_page_auto_cal.cpp  (NereusSDR)
//
// no-port-check: test fixture, no Thetis attribution required.
//
// PA Gain's Auto-Calibrate, Max W and Use Max are disabled. The old sweep
// took any forward power reading as the next table cell's and saved it, so
// the main case here is that readings change no gain table. The calibration
// fault was found by Joe Torrey (WD5Y).

#include <QtTest/QtTest>
#include <QCheckBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <QScrollArea>
#include <QScrollBar>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/RadioStatus.h"
#include "gui/SetupDialog.h"
#include "gui/setup/PaSetupPages.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/Band.h"
#include "models/RadioModel.h"

using namespace NereusSDR;

namespace {

void primeModelWithProfiles(RadioModel& model)
{
    PaProfileManager* mgr = model.paProfileManager();
    QVERIFY(mgr != nullptr);
    mgr->setMacAddress(QStringLiteral("AA:BB:CC:DD:EE:6B"));
    mgr->load(HPSDRModel::ANAN_G2);
    model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
}

QMap<QString, QString> savedProfiles(RadioModel& model)
{
    QMap<QString, QString> out;
    for (const QString& name : model.paProfileManager()->profileNames()) {
        out.insert(name, model.paProfileManager()->profileByName(name)->dataToString());
    }
    return out;
}

} // namespace

class TstPaGainByBandPageAutoCal : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void forwardPowerReadingsChangeNoGainTable()
    {
        RadioModel model;
        primeModelWithProfiles(model);
        PaGainByBandPage page(&model);
        page.applyCapabilityVisibility(model.boardCapabilities());
        QCheckBox* check = page.autoCalibrateCheckForTest();
        QVERIFY(check != nullptr);
        QVERIFY(!check->isEnabled() && !check->isChecked());
        QVERIFY(OperatorWording::isPlain(check->toolTip()));

        const QMap<QString, QString> before = savedProfiles(model);
        QVERIFY(!before.isEmpty());
        // A click does nothing; even forced on, readings go nowhere. The
        // last one is the zero at unkey.
        check->click();
        QVERIFY(!check->isChecked());
        for (const bool forced : {false, true}) {
            check->setChecked(forced);
            for (const double watts : {25.0, 60.0, 100.0, 0.0}) {
                emit model.radioStatus().powerChanged(watts, 1.0, 1.2);
            }
        }
        // Longer than the old sweep's 200 ms settle time.
        QTest::qWait(250);
        emit model.radioStatus().powerChanged(50.0, 1.0, 1.2);
        QCOMPARE(savedProfiles(model), before);
        for (int n = 0; n < PaGainByBandPage::kPaBandCount; ++n) {
            for (int step = 0; step < PaGainByBandPage::kAutoCalDriveSteps; ++step) {
                QCOMPARE(page.adjustSpinForTest(static_cast<Band>(n), step)->value(), 0.0);
            }
        }
    }

    // Saved Max W and Use Max show and stay in the profile; no gate opens
    // the columns.
    void maxPowerColumnsStayDisabledAndKeepTheirValues()
    {
        RadioModel model;
        primeModelWithProfiles(model);
        PaProfileManager* mgr = model.paProfileManager();
        PaProfile profile = *mgr->activeProfile();
        profile.setMaxPower(Band::Band20m, 80.0f);
        profile.setMaxPowerUse(Band::Band20m, true);
        mgr->saveProfile(profile.name(), profile);

        PaGainByBandPage page(&model);
        QDoubleSpinBox* max = page.maxPowerSpinForTest(Band::Band20m);
        QCheckBox* use = page.useMaxPowerCheckForTest(Band::Band20m);
        const QString maxReason = max->toolTip();
        page.applyCapabilityVisibility(model.boardCapabilities());
        page.setTransmitSettingsPermittedAt(6, false, QStringLiteral("Closed."));
        page.setTransmitSettingsPermittedAt(6, true, QString());
        QVERIFY(page.gainSpinForTest(Band::Band20m)->isEnabled());
        QVERIFY(!max->isEnabled() && !use->isEnabled());
        QCOMPARE(max->toolTip(), maxReason);
        QVERIFY(OperatorWording::isPlain(max->toolTip()));
        QVERIFY(OperatorWording::isPlain(use->toolTip()));
        QCOMPARE(max->value(), 80.0);
        QVERIFY(use->isChecked());

        page.gainSpinForTest(Band::Band20m)->setValue(48.0);
        QCOMPARE(mgr->activeProfile()->getMaxPower(Band::Band20m), 80.0f);
        QVERIFY(mgr->activeProfile()->getMaxPowerUse(Band::Band20m));

        QCOMPARE(page.adjustSpinForTest(Band::Band20m, 4)->toolTip(),
                 QStringLiteral("Trim at 50% drive on 20m."));
    }

    // Pictures on request: NEREUS_PA_GAIN_SHOTS names the folder.
    void pictures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_PA_GAIN_SHOTS");
        if (dir.isEmpty()) {
            QSKIP("NEREUS_PA_GAIN_SHOTS is not set");
        }
        QVERIFY(QDir().mkpath(dir));
        WorkspacePreview::setEnabledForTest(true);
        RadioModel model;
        primeModelWithProfiles(model);
        PaProfile profile = *model.paProfileManager()->activeProfile();
        profile.setMaxPower(Band::Band20m, 80.0f);
        profile.setMaxPowerUse(Band::Band20m, true);
        model.paProfileManager()->saveProfile(profile.name(), profile);
        SetupDialog dialog(&model);
        dialog.selectPage(QStringLiteral("PA Gain"));
        dialog.show();
        QVERIFY(QTest::qWaitForWindowExposed(&dialog));
        auto* page = dialog.findChild<PaGainByBandPage*>();
        QVERIFY(page != nullptr);
        const auto save = [&](const char* name) {
            QTest::qWait(200);
            QVERIFY(dialog.grab().save(QDir(dir).filePath(QLatin1String(name))));
        };
        save("pa-gain-opening-size.png");
        dialog.resize(1500, 1000);
        save("pa-gain-wide.png");
        for (QScrollArea* scroll : page->findChildren<QScrollArea*>()) {
            scroll->verticalScrollBar()->setValue(scroll->verticalScrollBar()->maximum());
        }
        save("pa-gain-wide-bottom.png");
    }
};

QTEST_MAIN(TstPaGainByBandPageAutoCal)
#include "tst_pa_gain_by_band_page_auto_cal.moc"
