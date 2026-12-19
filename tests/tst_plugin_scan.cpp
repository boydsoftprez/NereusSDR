// =================================================================
// tests/tst_plugin_scan.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// Receive plugins plan, Task 6 (A7): the scan helper nereus-plugin-scan
// and PluginCatalog, run on the test tree's fixture modules only (the
// standard folders are left out): adelay is found by name with a "vst3:"
// identifier; crash_on_load aborts the helper that reads it, and the scan
// reports that module and finishes; a second scan reads nothing again
// from the helper; a forced one does. PluginHost::load finds adelay by its
// identifier; an unknown one is null, quietly (design V12).
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 6). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/plugins/PluginHost.h"
#include "core/plugins/PluginScan.h"

using namespace NereusSDR;

class TestPluginScan : public QObject {
    Q_OBJECT

private:
    void configure(PluginCatalog& catalog)
    {
        catalog.setHelperPathForTest(QStringLiteral(NEREUS_PLUGIN_SCAN_HELPER));
        catalog.setIncludeStandardFolders(false);
        catalog.setExtraFolder(QStringLiteral(NEREUS_TEST_VST3_DIR));
    }

private slots:
    void initTestCase()
    {
        AppSettings::instance().remove(QString::fromLatin1(PluginCatalog::kCacheKey));
    }

    void foldersListModulesWithoutLookingInside()
    {
        const QStringList modules = PluginScan::modulesInFolder(QStringLiteral(NEREUS_TEST_VST3_DIR));
        bool adelay = false;
        bool crash = false;
        for (const QString& m : modules) {
            adelay = adelay || m.endsWith(QStringLiteral("/adelay.vst3"));
            crash = crash || m.endsWith(QStringLiteral("/crash_on_load.vst3"));
            QVERIFY(!m.contains(QStringLiteral(".vst3/")));   // nothing inside a bundle
        }
        QVERIFY(adelay);
        QVERIFY(crash);
    }

    void protocolLinesRoundTrip()
    {
        PluginDescriptor d{QStringLiteral("vst3:ABC"), QStringLiteral("Name"),
                           QStringLiteral("Maker"), QStringLiteral("VST3"),
                           QStringLiteral("/x/y.vst3")};
        PluginScan::Line line;
        QVERIFY(PluginScan::parseLine(PluginScan::descriptorLine(d), &line));
        QCOMPARE(line.kind, PluginScan::Line::Kind::Descriptor);
        QCOMPARE(line.descriptor.identifier, d.identifier);
        QCOMPARE(line.descriptor.path, d.path);
        QVERIFY(PluginScan::parseLine(PluginScan::moduleLine(QStringLiteral("/m.vst3")), &line));
        QCOMPARE(line.kind, PluginScan::Line::Kind::Module);
        QVERIFY(PluginScan::parseLine(PluginScan::errorLine(QStringLiteral("no")), &line));
        QCOMPARE(line.kind, PluginScan::Line::Kind::Error);
        QVERIFY(!PluginScan::parseLine(QByteArray("not json"), &line));
    }

    void scanFindsAdelayAndSurvivesACrash()   // A7
    {
        PluginCatalog catalog;
        configure(catalog);
        QVERIFY(catalog.scanBlocking(true));

        bool sawAdelay = false;
        for (const PluginDescriptor& d : catalog.plugins()) {
            if (d.name == QStringLiteral("ADelay")) {
                sawAdelay = true;
                QVERIFY(d.identifier.startsWith(QStringLiteral("vst3:")));
                QVERIFY(d.path.endsWith(QStringLiteral("adelay.vst3")));
            }
        }
        QVERIFY(sawAdelay);

        bool crashReported = false;
        for (const PluginCatalog::Failure& f : catalog.failures()) {
            crashReported = crashReported || f.module.endsWith(QStringLiteral("crash_on_load.vst3"));
        }
        QVERIFY(crashReported);
        QCOMPARE(catalog.describeRunsForTest(), 2);
    }

    void unchangedModulesComeFromTheCache()
    {
        PluginCatalog catalog;
        configure(catalog);
        QVERIFY(catalog.scanBlocking(false));
        QCOMPARE(catalog.describeRunsForTest(), 0);   // both cached by the last test
        QVERIFY(!catalog.plugins().isEmpty());
        // A failed module stays reported from the cache.
        QVERIFY(!catalog.failures().isEmpty());

        QVERIFY(catalog.scanBlocking(true));
        QCOMPARE(catalog.describeRunsForTest(), 2);
    }

    void hostLoadsByIdentifier()
    {
        PluginCatalog& catalog = PluginCatalog::instance();
        configure(catalog);
        QVERIFY(catalog.scanBlocking(false));
        const QVector<PluginDescriptor> all = catalog.plugins();
        QString id;
        for (const PluginDescriptor& d : all) {
            if (d.name == QStringLiteral("ADelay")) {
                id = d.identifier;
            }
        }
        QVERIFY(!id.isEmpty());
        auto plugin = PluginHost::load(id);
        QVERIFY(plugin);
        QCOMPARE(plugin->descriptor().identifier, id);
        QVERIFY(!PluginHost::load(QStringLiteral("vst3:00000000000000000000000000000000")));
        QVERIFY(!PluginHost::load(QStringLiteral("au:aufx:dely:appl")));
        QVERIFY(PluginHost::available());
    }

    void missingHelperIsReportedAndKeepsTheCatalog()
    {
        PluginCatalog catalog;
        catalog.setHelperPathForTest(QStringLiteral("/nonexistent/nereus-plugin-scan"));
        catalog.setIncludeStandardFolders(false);
        QVERIFY(catalog.scanBlocking(true, 10000));
        QVERIFY(!catalog.failures().isEmpty());
        QVERIFY(!catalog.plugins().isEmpty());   // what the last scan found stays
    }
};

QTEST_GUILESS_MAIN(TestPluginScan)
#include "tst_plugin_scan.moc"
