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
//   2026-12-27 - A folder search that hangs is given up on. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23 - A helper that stops starting mid-search, and the Core
//                 inside the Mac app. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 6). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================
#include <QScopeGuard>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest/QtTest>

#include <cstdio>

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

#ifndef Q_OS_WIN
    // The helper lists a plugin, then cannot be started to read it.
    void aHelperThatStopsStartingEndsTheSearch()
    {
        QTemporaryDir dir;
        const QString helper = dir.filePath(QStringLiteral("helper"));
        QFile script(helper);
        QVERIFY(script.open(QIODevice::WriteOnly));
        script.write("#!/bin/sh\nrm \"$0\"\necho '{\"module\":\"/x/a.vst3\"}'\n"
                     "echo '{\"module\":\"/x/b.vst3\"}'\n");
        script.close();
        QVERIFY(script.setPermissions(QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
        // This search saves its own empty list: put back what was found.
        const QString key = QString::fromLatin1(PluginCatalog::kCacheKey);
        const QVariant found = AppSettings::instance().value(key);
        const auto restore = qScopeGuard([&]() { AppSettings::instance().setValue(key, found); });
        PluginCatalog catalog;
        catalog.setHelperPathForTest(helper);
        catalog.setIncludeStandardFolders(false);
        QVERIFY(catalog.scanBlocking(true, 10000));
        QCOMPARE(catalog.failures().size(), 2);
        QCOMPARE(catalog.failures().at(0).module, QStringLiteral("/x/a.vst3"));
        QVERIFY(!catalog.isScanning());
    }
#endif

#ifdef Q_OS_MAC
    void theCoreInsideTheAppFindsTheHelper()
    {
        QTemporaryDir dir;
        const QString root = QDir(dir.path()).canonicalPath();
        const auto put = [](const QString& folder) {
            QFile f(folder + QStringLiteral("/nereus-plugin-scan"));
            return QDir().mkpath(folder) && f.open(QIODevice::WriteOnly)
                && f.setPermissions(QFile::ReadOwner | QFile::ExeOwner);
        };
        const QString helpers = root + QStringLiteral("/N.app/Contents/Helpers");
        const QString core = helpers + QStringLiteral("/NereusStation.app/Contents/MacOS");
        QVERIFY(QDir().mkpath(core) && put(helpers));
        QCOMPARE(locatePluginScanHelper(core), helpers + QStringLiteral("/nereus-plugin-scan"));
        // Not from the folder an app happens to sit in.
        const QString app = root + QStringLiteral("/Downloads/N.app/Contents/MacOS");
        QVERIFY(QDir().mkpath(app) && put(root + QStringLiteral("/Downloads")));
        QVERIFY(locatePluginScanHelper(app).isEmpty());
    }
#endif

    // This program is the helper that hangs (see main).
    void aSearchThatHangsIsGivenUpOn()
    {
        PluginCatalog catalog;
        configure(catalog);
        QVERIFY(catalog.scanBlocking(true, 20000));
        QVERIFY(!catalog.plugins().isEmpty());
        const int read = catalog.describeRunsForTest();
        catalog.setHelperPathForTest(QCoreApplication::applicationFilePath());
        catalog.setListTimeoutMsForTest(200);
        QVERIFY(catalog.scanBlocking(true, 5000));
        QCOMPARE(catalog.failures().size(), 1);
        QVERIFY(catalog.failures().first().module.isEmpty());
        QCOMPARE(catalog.describeRunsForTest(), read);
        QVERIFY(!catalog.plugins().isEmpty());   // what the last scan found stays
        // And Rescan works again.
        configure(catalog);
        catalog.setListTimeoutMsForTest(PluginCatalog::kListTimeoutMs);
        QVERIFY(catalog.scanBlocking(true, 20000));
        QVERIFY(!catalog.plugins().isEmpty());
        for (const auto& failure : catalog.failures()) {
            QVERIFY(!failure.module.isEmpty());
        }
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

int main(int argc, char** argv)
{
    if (argc > 1 && QByteArrayView(argv[1]) == "--list") {
        std::puts("{\"module\":\"/x/a.vst3\"}");
        std::fflush(stdout);
        QThread::sleep(30);
        return 0;
    }
    QCoreApplication app(argc, argv);
    TestPluginScan test;
    return QTest::qExec(&test, argc, argv);
}
#include "tst_plugin_scan.moc"
