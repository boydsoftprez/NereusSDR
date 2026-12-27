// =================================================================
// tests/tst_rx_plugin_restore_at_connect.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// Receive plugins: a slice's saved plugin is loaded into its channel when
// the app connects. Slice A's channel is built and activated by
// connectToRadio's WDSP-ready handler, so activateSliceChannel finds it
// already live and returns before its plugin step; the plugin was never
// loaded after a relaunch, while FX still said On (found on Windows with
// Antinode Clear on slice A, 2026-12-19).
//
// Modification history (NereusSDR):
//   2026-12-27 - No plugin loads while CW is sent with MOX off. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created. Brian Sutton (W4KZO), AI-assisted via Anthropic
//                 Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/RxChannel.h"
#include "core/WdspEngine.h"
#include "core/plugins/PluginHost.h"
#include "core/plugins/RxPluginSlot.h"
#include "fakes/ConnectableRadioModel.h"
#include "models/CwKeyerController.h"
#include "models/RadioModel.h"
#include "models/RxPluginController.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using NereusSDR::Test::ConnectableRadioModel;

class TestRxPluginRestoreAtConnect : public QObject {
    Q_OBJECT

private:
    QString m_adelayId;

private slots:
    void initTestCase()
    {
#ifndef HAVE_PLUGIN_HOST
        QSKIP("No plugin host in this build.");
#endif
        AppSettings::instance().clear();
        PluginCatalog& catalog = PluginCatalog::instance();
        catalog.setHelperPathForTest(QStringLiteral(NEREUS_PLUGIN_SCAN_HELPER));
        catalog.setIncludeStandardFolders(false);
        catalog.setExtraFolder(QStringLiteral(NEREUS_TEST_VST3_DIR));
        QVERIFY(catalog.scanBlocking(true));
        for (const PluginDescriptor& d : catalog.plugins()) {
            if (d.name == QStringLiteral("ADelay")) {
                m_adelayId = d.identifier;
            }
        }
        QVERIFY(!m_adelayId.isEmpty());
    }

    void savedPluginOnSliceALoadsAtConnect()
    {
        // As the app left it: slice A has a plugin, FX on.
        AppSettings& s = AppSettings::instance();
        s.setValue(QStringLiteral("Slice0/RxPluginId"), m_adelayId);
        s.setValue(QStringLiteral("Slice0/RxPluginOn"), QStringLiteral("True"));

        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& model = harness->model();
        QTRY_VERIFY_WITH_TIMEOUT(model.isConnected(), 10000);

        SliceModel* slice = model.sliceById(0);
        QVERIFY(slice != nullptr);
        QCOMPARE(slice->rxPluginId(), m_adelayId);
        RxChannel* channel = model.wdspEngine()->rxChannel(0);
        QVERIFY(channel != nullptr);
        QVERIFY(channel->isActive());

        QTRY_VERIFY_WITH_TIMEOUT(model.rxPlugins()->plugin(slice) != nullptr, 10000);
        QVERIFY(channel->pluginSlot().plugin() != nullptr);
        QCOMPARE(slice->rxPluginStatus(), SliceModel::RxPluginStatus::On);
    }

    // The radio's own keyer sends with MOX off, and the load would hold the
    // thread that ends it.
    void noPluginLoadsWhileCwIsSentWithMoxOff()
    {
        AppSettings::instance().clear();
        auto harness = ConnectableRadioModel::create();
        QVERIFY(harness);
        RadioModel& model = harness->model();
        QTRY_VERIFY_WITH_TIMEOUT(model.isConnected(), 10000);
        SliceModel* slice = model.sliceById(0);
        QVERIFY(slice != nullptr);
        QTRY_VERIFY(model.wdspEngine()->rxChannel(0) != nullptr);
        QVERIFY(model.rxPlugins()->plugin(slice) == nullptr);
        slice->setDspMode(DSPMode::CWU);
        QCoreApplication::processEvents();
        CwKeyerController* keyer = model.cwKeyerController();
        QVERIFY(keyer != nullptr);
        keyer->onRadioKeyStatus(true, false, false);
        QVERIFY(!model.moxController()->isMox());
        QVERIFY(!model.isTransmitting());

        PluginDescriptor d;
        d.identifier = m_adelayId;
        d.name = QStringLiteral("ADelay");
        model.rxPlugins()->choose(slice, d);
        QTest::qWait(RxPluginController::kLoadStartDelayMs
                     + 3 * RxPluginController::kTransmitWaitMs);
        QVERIFY(model.rxPlugins()->plugin(slice) == nullptr);
        QCOMPARE(slice->rxPluginStatus(), SliceModel::RxPluginStatus::Loading);

        keyer->onRadioKeyStatus(false, false, false);
        QTRY_VERIFY_WITH_TIMEOUT(model.rxPlugins()->plugin(slice) != nullptr, 10000);
    }
};

QTEST_MAIN(TestRxPluginRestoreAtConnect)
#include "tst_rx_plugin_restore_at_connect.moc"
