// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_tx_stage_lights.cpp  (NereusSDR)
// =================================================================
// The audio stage lights on the transmit panel: each light says what the
// Audio Chain window says, nothing runs while they are hidden, an older Core
// disables them with the reason, and the choice is kept by this window.
//
// Modification history (NereusSDR):
//   2026-12-25 - Written. J.J. Boyd (KG4VCF), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include <QAbstractButton>
#include <QAction>
#include <QDialog>
#include <QLabel>
#include <QComboBox>
#include <QMenu>
#include <QPushButton>
#include <QTemporaryDir>

#include "core/AppSettings.h"
#include "core/settings/SettingsScope.h"
#include "gui/applets/AudioToolsDialog.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/TxStageLights.h"
#include "gui/containers/ContainerArrangeController.h"
#include "gui/containers/ContainerContentHost.h"
#include "gui/containers/ContainerContentRegistry.h"
#include "gui/containers/ContainerWorkspaceStore.h"
#include "gui/containers/WorkspaceHeader.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/AudioTools.h"
#include "models/RadioModel.h"
#include "models/TransmitModel.h"

using namespace NereusSDR;
using State = TxStageLights::State;

namespace {
enum { Lev, Eq, Cfc, Comp, Alc };

// A window on a Core, so no reading comes from a real channel.
struct Panel {
    RadioModel model{RadioModel::Role::Remote};
    TxApplet applet{&model};
    AudioTools* tools = model.findChild<AudioTools*>();

    TxStageLights* lights() { return applet.stageLights(); }
    void stages(bool lev, bool eq, bool cfc, bool comp)
    {
        TransmitModel& tx = model.transmitModel();
        tx.setTxLevelerOn(lev);
        tx.setTxEqEnabled(eq);
        tx.setCfcEnabled(cfc);
        tx.setCpdrOn(comp);
    }
    // Levels in the lights' own order; the readings travel in the channel's.
    void levels(double lev, double eq, double cfc, double comp, double alc)
    {
        emit tools->audioFrame(-1, {}, 0, {-20.0, eq, cfc, comp, lev, alc});
    }
};
}

class TestTxStageLights : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup()
    {
        AppSettings::instance().clear();
        WorkspacePreview::setEnabledForTest(false);
    }

    void startsHiddenAndRunsNothing()
    {
        Panel p;
        QVERIFY(p.tools);
        p.applet.show();
        QVERIFY(QTest::qWaitForWindowExposed(&p.applet));
        QVERIFY(!p.applet.stageLightsAction()->isChecked());
        QVERIFY(!p.lights()->isVisible());
        QVERIFY(!p.lights()->pollingForTest());

        p.applet.stageLightsAction()->setChecked(true);
        QVERIFY(p.lights()->isVisible());
        QVERIFY(p.lights()->pollingForTest());

        // Hidden with its panel, as well as by its own switch.
        p.applet.hide();
        QVERIFY(!p.lights()->pollingForTest());
        p.applet.show();
        QVERIFY(p.lights()->pollingForTest());
        p.applet.stageLightsAction()->setChecked(false);
        QVERIFY(!p.lights()->pollingForTest());
    }

    void theChoiceIsKeptByThisWindow()
    {
        const QString key = QLatin1String(TxApplet::kStageLightsKey);
        QCOMPARE(classifySettingsKey(key), SettingsScope::OperatorLocal);
        {
            Panel p;
            p.applet.stageLightsAction()->setChecked(true);
            QCOMPARE(AppSettings::instance().value(key).toString(), QStringLiteral("True"));
        }
        Panel again;
        QVERIFY(again.applet.stageLightsAction()->isChecked());
        QVERIFY(!again.lights()->isHidden());
        again.applet.stageLightsAction()->setChecked(false);
        QCOMPARE(AppSettings::instance().value(key).toString(), QStringLiteral("False"));
    }

    void sitsUnderTheButtonsAndAboveTheProfile()
    {
        Panel p;
        p.applet.stageLightsAction()->setChecked(true);
        p.applet.resize(312, 600);
        p.applet.show();
        QVERIFY(QTest::qWaitForWindowExposed(&p.applet));
        const auto top = [&](QWidget* w) { return w->mapTo(&p.applet, QPoint(0, 0)).y(); };
        auto* lev = p.applet.findChild<QWidget*>(QStringLiteral("TxLevButton"));
        auto* combo = p.applet.profileCombo();
        QVERIFY(lev && combo);
        QVERIFY(top(p.lights()) >= top(lev) + lev->height());
        QVERIFY(top(p.lights()) + p.lights()->height() <= top(combo));
    }

    // The Audio Chain window open beside the lights, fed the same readings.
    void saysWhatTheAudioChainWindowSays()
    {
        Panel p;
        QWidget window;
        QMenu menu;
        registerAudioTools(&menu, &p.model, &window);
        auto* open = menu.findChild<QAction*>(QLatin1String(kAudioChainActionName));
        if (!open) { open = window.findChild<QAction*>(QLatin1String(kAudioChainActionName)); }
        QVERIFY(open);
        open->trigger();
        auto* chain = window.findChild<QDialog*>(QLatin1String(kAudioChainDialogName));
        QVERIFY(chain);
        p.applet.stageLightsAction()->setChecked(true);
        p.applet.show();
        QVERIFY(QTest::qWaitForWindowExposed(&p.applet));

        const auto chainText = [&] {
            QString all;
            for (QLabel* label : chain->findChildren<QLabel*>()) { all += label->text() + QLatin1Char('\n'); }
            return all;
        };
        p.stages(true, true, false, true);
        p.levels(-4.0, -6.5, -3.0, 2.1, 0.0);
        QCOMPARE(p.lights()->stateForTest(Lev), State::Level);
        QCOMPARE(p.lights()->stateForTest(Eq), State::Level);
        QCOMPARE(p.lights()->stateForTest(Cfc), State::Off);
        QCOMPARE(p.lights()->stateForTest(Comp), State::Over);
        QCOMPARE(p.lights()->stateForTest(Alc), State::Over);   // 0 dBFS is over
        QVERIFY(p.lights()->textForTest(Lev).startsWith(QStringLiteral("Leveler: -4.0 dBFS\n")));
        QVERIFY(p.lights()->textForTest(Comp).startsWith(QStringLiteral("Compressor: 2.1 dBFS, OVER")));
        QVERIFY(p.lights()->textForTest(Cfc).startsWith(QStringLiteral("CFC: bypassed")));
        const QString said = chainText();
        for (const char* text : {"-4.0 dBFS", "-6.5 dBFS", "2.1 dBFS  OVER", "0.0 dBFS  OVER"}) {
            QVERIFY2(said.contains(QLatin1String(text)), qPrintable(said));
        }
        QCOMPARE(said.count(QStringLiteral("Bypassed")), 1);

        // A stage with nothing to read, as WDSP reports it, is a dash.
        p.levels(-400.0, -6.5, -3.0, 2.1, 0.0);
        QVERIFY2(!chainText().contains(QStringLiteral("400")), qPrintable(chainText()));
        QCOMPARE(chainText().count(QStringLiteral("--\n")), 1);
        QVERIFY(p.lights()->textForTest(Lev).startsWith(QStringLiteral("Leveler: --\n")));

        // No newer reading: both go quiet, the bypassed stage stays bypassed.
        QTRY_COMPARE(p.lights()->stateForTest(Comp), State::Idle);
        QCOMPARE(p.lights()->stateForTest(Cfc), State::Off);
        QVERIFY(p.lights()->textForTest(Alc).startsWith(QStringLiteral("ALC: idle")));
        QTRY_VERIFY(!chainText().contains(QStringLiteral("dBFS  OVER")));
    }

    void asksOnlyWhileTransmitting()
    {
        Panel p;
        p.applet.stageLightsAction()->setChecked(true);
        p.applet.show();
        QVERIFY(QTest::qWaitForWindowExposed(&p.applet));
        QSignalSpy asked(p.tools, &AudioTools::remoteRead);
        QTest::qWait(3 * kAudioChainPollMs);
        QCOMPARE(asked.count(), 0);
        QVERIFY(p.model.applyMirroredValue("transmitting", true).isEmpty());
        QVERIFY(p.model.isTransmitting());
        QTRY_VERIFY(asked.count() > 0);
        QCOMPARE(asked.first().at(0).toInt(), -1);
    }

    void anOlderCoreDisablesItWithTheReason()
    {
        Panel p;
        p.applet.stageLightsAction()->setChecked(true);
        p.applet.show();
        QVERIFY(QTest::qWaitForWindowExposed(&p.applet));
        p.applet.setStageLightsAvailable(false);
        QVERIFY(!p.applet.stageLightsAction()->isEnabled());
        QCOMPARE(p.applet.stageLightsAction()->toolTip(), TxApplet::stageLightsNeedNewerCoreText());
        p.levels(-4.0, -6.0, -3.0, 2.0, -1.0);
        for (int i = 0; i < TxStageLights::kStages; ++i) {
            QCOMPARE(p.lights()->stateForTest(i), State::Idle);
            QCOMPARE(p.lights()->textForTest(i), TxApplet::stageLightsNeedNewerCoreText());
        }
        p.applet.setStageLightsAvailable(true);
        QVERIFY(p.applet.stageLightsAction()->isEnabled());
        p.levels(-4.0, -6.0, -3.0, 2.0, -1.0);
        QCOMPARE(p.lights()->stateForTest(Alc), State::Level);
    }

    void aClickAsksForTheAudioChainWindow()
    {
        Panel p;
        QSignalSpy asked(&p.applet, &TxApplet::audioChainRequested);
        const auto buttons = p.lights()->findChildren<QAbstractButton*>();
        QCOMPARE(int(buttons.size()), TxStageLights::kStages);
        for (QAbstractButton* button : buttons) { button->click(); }
        QCOMPARE(asked.count(), TxStageLights::kStages);
    }

    void theSwitchIsInThePanelsMenu()
    {
        WorkspacePreview::setEnabledForTest(true);
        Panel p;
        QTemporaryDir directory;
        AppSettings settings(directory.filePath(QStringLiteral("settings.xml")));
        ContainerWorkspaceStore store(settings);
        ContainerArrangeController arrange(store);
        ContainerContentRegistry registry;
        registry.attachSingleton(QStringLiteral("applet:TX"), &p.applet);
        ContainerContentHost host(registry);
        ContainerDocument document;
        document.id = QStringLiteral("controls");
        document.layout = ContentLayout::VerticalStack;
        document.contents = {registry.makeEntry(QStringLiteral("applet:TX")),
                             registry.makeEntry(QStringLiteral("text.box"))};
        WorkspaceDocument workspace;
        workspace.mainContainerId = document.id;
        workspace.containers = {document};
        QCOMPARE(store.commit(workspace, 0).status, CommitStatus::Saved);
        host.setArrangeController(&arrange);
        host.resize(312, 700);
        host.setContainerHeaderMode(HeaderMode::Shown);
        host.reconcile(document);
        host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));

        WorkspaceEntryHeader* header = host.entryHeader(document.contents[0].id);
        QVERIFY(header);
        for (const bool available : {true, false}) {
            p.applet.setStageLightsAvailable(available);
            bool found = false;
            QTimer::singleShot(0, &host, [&] {
                auto* menu = qobject_cast<QMenu*>(QApplication::activePopupWidget());
                if (!menu) { return; }
                found = menu->actions().contains(p.applet.stageLightsAction()) && menu->toolTipsVisible();
                savePicture(menu, available ? QStringLiteral("stage-lights-menu.png")
                                            : QStringLiteral("stage-lights-menu-older-core.png"));
                menu->close();
            });
            header->optionsButton()->click();
            QVERIFY(found);
        }
        host.reconcile(ContainerDocument{});
        p.applet.setParent(nullptr);
    }

    // Pictures for the eye, only when asked: NEREUS_CAPTURE_DIR.
    void capture()
    {
        if (qEnvironmentVariable("NEREUS_CAPTURE_DIR").isEmpty()) { QSKIP("NEREUS_CAPTURE_DIR is not set"); }
        WorkspacePreview::setEnabledForTest(true);
        Panel p;
        p.applet.setAttribute(Qt::WA_StyledBackground);
        WorkspacePreview::themeSubtree(&p.applet);
        for (const int width : {260, 312}) {
            const QString tag = QStringLiteral("-%1.png").arg(width);
            p.applet.resize(width, p.applet.sizeHint().height());
            p.applet.show();
            p.stages(true, true, false, true);
            p.applet.stageLightsAction()->setChecked(false);
            settle(&p.applet, width);
            savePicture(&p.applet, QStringLiteral("stage-lights-off") + tag);
            p.applet.stageLightsAction()->setChecked(true);
            settle(&p.applet, width);
            savePicture(&p.applet, QStringLiteral("stage-lights-idle") + tag);
            p.levels(-9.0, -14.0, -60.0, -7.0, -3.0);
            savePicture(&p.applet, QStringLiteral("stage-lights-talking") + tag);
            p.stages(true, true, true, true);
            p.levels(-4.0, -6.0, -3.0, 2.1, -1.0);
            savePicture(&p.applet, QStringLiteral("stage-lights-too-loud") + tag);
            p.applet.setStageLightsAvailable(false);
            savePicture(&p.applet, QStringLiteral("stage-lights-older-core") + tag);
            p.applet.setStageLightsAvailable(true);
        }
    }

private:
    static void settle(QWidget* w, int width)
    {
        QCoreApplication::processEvents();
        w->resize(width, w->sizeHint().height());
        QCoreApplication::processEvents();
    }
    // At twice the size, over the panel's black.
    static void savePicture(QWidget* w, const QString& name)
    {
        const QString dir = qEnvironmentVariable("NEREUS_CAPTURE_DIR");
        if (dir.isEmpty()) { return; }
        QPixmap picture(w->size() * 2);
        picture.setDevicePixelRatio(2.0);
        picture.fill(QColor(0x09, 0x09, 0x0b));
        w->render(&picture);
        QVERIFY(picture.save(dir + QLatin1Char('/') + name));
    }
};

QTEST_MAIN(TestTxStageLights)
#include "tst_tx_stage_lights.moc"
