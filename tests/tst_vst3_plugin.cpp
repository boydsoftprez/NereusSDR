// =================================================================
// tests/tst_vst3_plugin.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// Receive plugins plan, Task 3 (acceptance case A8): Vst3Plugin loads a
// real VST3 module, Steinberg's adelay sample built in the test tree
// (tests/plugins), prepares it for 48 kHz stereo in 64-sample blocks,
// and runs it. adelay is a 100 % wet delay of Delay x one second
// (adelayprocessor.cpp:162), so an impulse comes out exactly
// Delay x 48000 samples later; a parameter change lands in the next block;
// state saved and restored brings the delay back.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 3). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include <QDir>
#include <QElapsedTimer>
#include <QProcessEnvironment>

#include <algorithm>
#include <cmath>
#include <vector>

#include "core/plugins/Vst3Plugin.h"

#ifdef Q_OS_LINUX
#include <dlfcn.h>
#endif

using namespace NereusSDR;

namespace {

constexpr double kRate = 48000.0;
constexpr int kBlock = 64;
constexpr int kMaxBlock = 1024;
// adelay's parameter ids (third_party/vst3sdk/public.sdk/samples/vst/adelay/
// source/adelayids.h:24).
constexpr quint32 kDelayId = 100;

QString adelayPath()
{
    return QDir(QStringLiteral(NEREUS_TEST_VST3_DIR)).filePath(QStringLiteral("adelay.vst3"));
}

// Runs blocks of silence after an impulse at sample 0 and returns the index
// of the first non-zero sample on each side, or -1.
std::pair<int, int> impulseArrival(Vst3Plugin& plugin, int searchSamples)
{
    int left = -1;
    int right = -1;
    std::vector<float> l(kBlock);
    std::vector<float> r(kBlock);
    for (int base = 0; base < searchSamples; base += kBlock) {
        std::fill(l.begin(), l.end(), 0.0f);
        std::fill(r.begin(), r.end(), 0.0f);
        if (base == 0) {
            l[0] = 1.0f;
            r[0] = 0.5f;
        }
        plugin.processStereo(l.data(), r.data(), kBlock);
        for (int i = 0; i < kBlock; ++i) {
            if (left < 0 && l[static_cast<size_t>(i)] != 0.0f) {
                left = base + i;
            }
            if (right < 0 && r[static_cast<size_t>(i)] != 0.0f) {
                right = base + i;
            }
        }
    }
    return {left, right};
}

} // namespace

class TestVst3Plugin : public QObject {
    Q_OBJECT

private slots:
#ifdef Q_OS_LINUX
    // A plugin that bundles RNNoise looks its own functions up in the
    // process's global scope first. The Core's copy (NR3) must not be there:
    // its model layout differs, and the plugin crashed the Core in it.
    void coreRnnoiseIsNotVisibleToPlugins()
    {
        // The lookup works at all: this one the Core does export.
        QVERIFY(dlsym(RTLD_DEFAULT, "SetRXARNNRRun") != nullptr);
        for (const char* name : {"compute_rnn", "init_rnnoise", "rnnoise_create",
                                 "rnnoise_process_frame", "rnn_compute_generic_conv1d"}) {
            QVERIFY2(dlsym(RTLD_DEFAULT, name) == nullptr, name);
        }
    }
#endif

    void loadsAdelayAndDescribesIt()
    {
        QString error;
        auto plugin = Vst3Plugin::load(adelayPath(), QString(), &error);
        QVERIFY2(plugin, qPrintable(error));
        const PluginDescriptor d = plugin->descriptor();
        QCOMPARE(d.name, QStringLiteral("ADelay"));
        QCOMPARE(d.format, QStringLiteral("VST3"));
        QVERIFY(d.identifier.startsWith(QStringLiteral("vst3:")));
        QCOMPARE(Vst3Plugin::classIdFromIdentifier(d.identifier).size(), 32);

        // Loading again by its identifier finds the same class.
        auto again = Vst3Plugin::load(adelayPath(),
                                      Vst3Plugin::classIdFromIdentifier(d.identifier), &error);
        QVERIFY2(again, qPrintable(error));
        QCOMPARE(again->descriptor().identifier, d.identifier);
    }

    void listsTheDelayButNotItsBypass()
    {
        auto plugin = Vst3Plugin::load(adelayPath(), QString());
        QVERIFY(plugin);
        const auto params = plugin->parameters();
        bool sawDelay = false;
        for (const PluginParameter& p : params) {
            QVERIFY(p.id != 101u);   // kBypassId: the FX button is ours
            sawDelay = sawDelay || p.id == kDelayId;
        }
        QVERIFY(sawDelay);
        QVERIFY(!plugin->parameterText(kDelayId, 0.5f).isEmpty());
    }

    void stereoImpulseArrivesAfterTheDelay()
    {
        auto plugin = Vst3Plugin::load(adelayPath(), QString());
        QVERIFY(plugin);
        plugin->setParameterValue(kDelayId, 0.001f);   // 48 samples
        QVERIFY(plugin->prepare(kRate, kMaxBlock));
        QVERIFY(!plugin->prefersMono());
        const auto [left, right] = impulseArrival(*plugin, 4 * kBlock);
        QCOMPARE(left, 48);
        QCOMPARE(right, 48);
    }

    void parameterChangeLandsInTheNextBlock()
    {
        auto plugin = Vst3Plugin::load(adelayPath(), QString());
        QVERIFY(plugin);
        QVERIFY(plugin->prepare(kRate, kMaxBlock));
        plugin->setParameterValue(kDelayId, 0.002f);   // 96 samples
        QCOMPARE(plugin->parameterValue(kDelayId), 0.002f);
        const auto [left, right] = impulseArrival(*plugin, 4 * kBlock);
        QCOMPARE(left, 96);
        QCOMPARE(right, 96);
    }

    void stateRoundTripRestoresTheDelay()
    {
        QByteArray saved;
        {
            auto plugin = Vst3Plugin::load(adelayPath(), QString());
            QVERIFY(plugin);
            QVERIFY(plugin->prepare(kRate, kMaxBlock));
            plugin->setParameterValue(kDelayId, 0.003f);
            std::vector<float> l(kBlock, 0.0f);
            std::vector<float> r(kBlock, 0.0f);
            plugin->processStereo(l.data(), r.data(), kBlock);   // the processor takes it
            saved = plugin->saveState();
        }
        QVERIFY(!saved.isEmpty());
        auto fresh = Vst3Plugin::load(adelayPath(), QString());
        QVERIFY(fresh);
        QVERIFY(fresh->restoreState(saved));
        QVERIFY(qAbs(fresh->parameterValue(kDelayId) - 0.003f) < 1e-6f);
        QVERIFY(fresh->prepare(kRate, kMaxBlock));
        const auto [left, right] = impulseArrival(*fresh, 4 * kBlock);
        QCOMPARE(left, 144);
        QCOMPARE(right, 144);
    }

    void badPathsReturnNull()
    {
        QString error;
        QVERIFY(!Vst3Plugin::load(QStringLiteral("/nonexistent/none.vst3"), QString(), &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!Vst3Plugin::load(adelayPath(),
                                  QStringLiteral("00000000000000000000000000000000"), &error));
        QVERIFY(Vst3Plugin::classIdFromIdentifier(QStringLiteral("au:x")).isEmpty());
    }

    // Plan Task 4 step 6: how long a plugin takes per 64-sample stereo block
    // on this machine, for RxPluginSlot's budget. Opt in with
    // NEREUS_PLUGIN_TIMING=<module>[<sep><module>...], <sep> being the PATH
    // separator (";" on Windows, where paths contain ":"); adelay is always timed.
    // Prints the mean, median, 99th percentile and longest of 3750 blocks
    // (5 s of audio) after 100 warm-up blocks, with a 1 kHz tone at -20 dBFS.
    void timesPluginsPerBlock()
    {
        QStringList modules{adelayPath()};
        const QString extra =
            QProcessEnvironment::systemEnvironment().value(QStringLiteral("NEREUS_PLUGIN_TIMING"));
        if (!extra.isEmpty()) {
            modules << extra.split(QDir::listSeparator(), Qt::SkipEmptyParts);
        }
        for (const QString& path : modules) {
            QString error;
            QElapsedTimer loadTime;
            loadTime.start();
            auto plugin = Vst3Plugin::load(path, QString(), &error);
            const qint64 loadMs = loadTime.elapsed();
            if (!plugin || !plugin->prepare(kRate, kMaxBlock)) {
                qInfo().noquote() << "timing:" << path << "did not load:" << error;
                continue;
            }
            // What the GUI thread waits for when this plugin is chosen or
            // restored (RxPluginController::applyToChannel).
            qInfo().noquote() << QStringLiteral("timing: %1 load %2 ms, load and prepare %3 ms")
                                     .arg(plugin->descriptor().name)
                                     .arg(loadMs)
                                     .arg(loadTime.elapsed());
            std::vector<float> l(kBlock);
            std::vector<float> r(kBlock);
            std::vector<qint64> ns;
            ns.reserve(3750);
            qint64 phase = 0;
            for (int block = 0; block < 3850; ++block) {
                for (int i = 0; i < kBlock; ++i, ++phase) {
                    const float v = 0.1f * static_cast<float>(
                        std::sin(2.0 * 3.14159265358979 * 1000.0 * static_cast<double>(phase) / kRate));
                    l[static_cast<size_t>(i)] = v;
                    r[static_cast<size_t>(i)] = v;
                }
                QElapsedTimer t;
                t.start();
                plugin->processStereo(l.data(), r.data(), kBlock);
                const qint64 elapsed = t.nsecsElapsed();
                if (block >= 100) {
                    ns.push_back(elapsed);
                }
            }
            double mean = 0.0;
            for (qint64 v : ns) {
                mean += static_cast<double>(v);
            }
            mean /= static_cast<double>(ns.size());
            std::sort(ns.begin(), ns.end());
            qInfo().noquote() << QStringLiteral("timing: %1 mean %2 us")
                                     .arg(plugin->descriptor().name)
                                     .arg(mean / 1000.0, 0, 'f', 1);
            qInfo().noquote() << QStringLiteral("timing: %1 (%2): median %3 us, p99 %4 us, max %5 us")
                                     .arg(plugin->descriptor().name, path)
                                     .arg(static_cast<double>(ns[ns.size() / 2]) / 1000.0, 0, 'f', 1)
                                     .arg(static_cast<double>(ns[ns.size() * 99 / 100]) / 1000.0, 0, 'f', 1)
                                     .arg(static_cast<double>(ns.back()) / 1000.0, 0, 'f', 1);
        }
    }

    void noEditorWithoutAView()
    {
        // adelay has no view without VSTGUI.
        auto plugin = Vst3Plugin::load(adelayPath(), QString());
        QVERIFY(plugin);
        QVERIFY(!plugin->hasEditor());
        QVERIFY(plugin->editorSize().isEmpty());
        QVERIFY(!plugin->attachEditor(nullptr, {}));
    }
};

QTEST_GUILESS_MAIN(TestVst3Plugin)
#include "tst_vst3_plugin.moc"
