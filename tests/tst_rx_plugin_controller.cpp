// =================================================================
// tests/tst_rx_plugin_controller.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// Receive plugins plan, Task 7:
//   A6  a slice's plugin, FX on/off and plugin state survive a save and
//       restore; a saved plugin that is not installed leaves the slot
//       empty, says so on the slice, and logs no warning.
//   RxPluginController loads the chosen plugin (Steinberg's adelay, found
//   through the catalog) into the slice's channel, follows FX on and off,
//   saves the plugin's state into the slice, loads it again into a new
//   channel, and says why plugins cannot run in a remote window.
// The channels have no WDSP side: the slot runs regardless, and nothing
// here needs audio.
//
// Modification history (NereusSDR):
//   2026-12-27 - Bypassed during RADE before there is a receiver too.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-27 - No periodic save of a plugin's settings while keyed.
//                 J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23 - The review fixes. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 7). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-20 - A load says Loading first and runs a moment later, so
//                 the window can redraw before a slow plugin starts; a
//                 load overtaken by another choice is dropped. Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-21 - pluginLoadStarted and pluginLoadFinished bracket the
//                 load, for the window's loading overlay. Brian Sutton
//                 (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================
#include <QSignalSpy>
#include <QFile>
#include <QtTest/QtTest>

#include <atomic>
#include <memory>
#include <vector>

#include "core/AppSettings.h"
#include "core/DspControlThread.h"
#include "core/RxChannel.h"
#include "core/settings/SettingsScope.h"
#include "core/plugins/PluginHost.h"
#include "core/plugins/RxPluginSlot.h"
#include "fakes/FakeAudioPlugin.h"
#include "models/Band.h"
#include "models/RxPluginController.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

constexpr int kInSize = 64;
constexpr int kRateHz = 48000;
// adelay's Delay parameter (adelayids.h:24).
constexpr quint32 kDelayId = 100;

std::atomic<int> g_warnings{0};
std::atomic<int> g_bypassLines{0};
QtMessageHandler g_previous = nullptr;

void countWarnings(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    if (type == QtWarningMsg || type == QtCriticalMsg) {
        g_warnings.fetch_add(1);
    }
    if (g_previous != nullptr) {
        g_previous(type, context, message);
    }
}

void countBypassLines(QtMsgType type, const QMessageLogContext& context, const QString& message)
{
    if (message.contains(QStringLiteral("plugin bypassed: too slow"))) {
        g_bypassLines.fetch_add(1);
    }
    if (g_previous != nullptr) {
        g_previous(type, context, message);
    }
}

} // namespace

class TestRxPluginController : public QObject {
    Q_OBJECT

private:
    QString m_adelayId;
    std::unique_ptr<DspControlThread> m_lane;

    std::unique_ptr<RxChannel> makeChannel(int id)
    {
        return std::make_unique<RxChannel>(id, kInSize, kRateHz, m_lane.get(), nullptr);
    }

    // Runs the slot on a clock that charges each call 1 ms, over any budget,
    // until it is bypassed.
    static void makeTooSlow(RxPluginSlot& slot)
    {
        slot.setClockForTest([now = qint64{0}]() mutable { return now += 1'000'000; });
        std::vector<float> left(kInSize, 0.1f);
        std::vector<float> right(kInSize, 0.1f);
        for (int i = 0; i < RxPluginSlot::kSlowWindows * RxPluginSlot::kWindowBlocks; ++i) {
            slot.process(left.data(), right.data(), kInSize);
        }
    }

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
        m_lane = std::make_unique<DspControlThread>(DspLane::Receive);
        m_lane->start();
    }

    void cleanupTestCase()
    {
        if (m_lane) {
            m_lane->stop();
        }
    }

    void settingsRoundTrip()   // A6
    {
        {
            SliceModel slice(0);
            slice.setRxPluginId(m_adelayId);
            slice.setRxPluginOn(true);
            slice.setRxPluginState(QByteArray("\x01\x02state", 7));
            slice.saveToSettings(Band::GEN);
        }
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Slice0/RxPluginOn")).toString(),
                 QStringLiteral("True"));
        SliceModel restored(0);
        restored.restoreFromSettings(Band::GEN);
        QCOMPARE(restored.rxPluginId(), m_adelayId);
        QVERIFY(restored.rxPluginOn());
        QCOMPARE(restored.rxPluginState(), QByteArray("\x01\x02state", 7));

        // The state goes to no other device, and to no other plugin.
        const QString key = SliceModel::rxPluginStateKey(0, m_adelayId);
        QVERIFY(AppSettings::instance().contains(key));
        QCOMPARE(classifySettingsKey(key), SettingsScope::OperatorLocal);
        QVERIFY(!AppSettings::instance().contains(QStringLiteral("Slice0/RxPluginState")));
        AppSettings::instance().setValue(QStringLiteral("Slice0/RxPluginId"),
                                         QStringLiteral("vst3:OTHER"));
        SliceModel other(0);
        other.restoreFromSettings(Band::GEN);
        QCOMPARE(other.rxPluginId(), QStringLiteral("vst3:OTHER"));
        QVERIFY(other.rxPluginState().isEmpty());
    }

    void loadsFollowsOnOffAndSavesState()
    {
        auto channel = makeChannel(1);
        RxChannel* rx = channel.get();
        SliceModel slice(1);
        int saves = 0;
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; },
            [&saves](SliceModel*) { ++saves; }});
        controller.attachSlice(&slice);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::None);
        QVERIFY(controller.cannotRunReason().isEmpty());

        PluginDescriptor d;
        d.identifier = m_adelayId;
        d.name = QStringLiteral("ADelay");
        controller.choose(&slice, d);
        // Loading first: the window redraws before the plugin starts.
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Loading);
        QVERIFY(controller.plugin(&slice) == nullptr);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        QVERIFY(rx->pluginSlot().isOn());
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::On);
        QCOMPARE(slice.rxPluginName(), QStringLiteral("ADelay"));
        QVERIFY(saves > 0);

        slice.setRxPluginOn(false);
        QVERIFY(!rx->pluginSlot().isOn());
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Off);

        controller.setParameter(&slice, kDelayId, 0.25f);
        controller.captureState(&slice);
        QVERIFY(!slice.rxPluginState().isEmpty());

        // A rebuilt channel gets the plugin again, with the saved state.
        auto rebuilt = makeChannel(1);
        RxChannel* rx2 = rebuilt.get();
        RxPluginController again(RxPluginController::Hooks{
            [rx2](int) { return rx2; }, []() { return false; }, [](SliceModel*) {}});
        again.attachSlice(&slice);
        again.applyToChannel(&slice);
        QTRY_VERIFY(again.plugin(&slice) != nullptr);
        QVERIFY(qAbs(again.plugin(&slice)->parameterValue(kDelayId) - 0.25f) < 1e-6f);

        controller.clear(&slice);
        QVERIFY(controller.plugin(&slice) == nullptr);
        QVERIFY(rx->pluginSlot().hasRetiring());
        controller.tickForTest();
        QVERIFY(!rx->pluginSlot().hasRetiring());
    }

    void savedSettingsArriveAfterThePluginIsPrepared()
    {
        // LSP GOTT Compressor crashed NereusSDR at connect: its saved
        // settings reached it before it knew the sample rate.
        FakeAudioPlugin plugin;
        QVERIFY(RxPluginController::prepareWithState(plugin, QByteArray("saved")));
        QVERIFY(plugin.prepared);
        QVERIFY(!plugin.restoredBeforePrepare);
        QCOMPARE(plugin.state, QByteArray("saved"));

        FakeAudioPlugin fresh;
        QVERIFY(RxPluginController::prepareWithState(fresh, QByteArray()));
        QVERIFY(fresh.state.isEmpty());
    }

    void missingPluginIsQuiet()   // A6
    {
        auto channel = makeChannel(2);
        RxChannel* rx = channel.get();
        SliceModel slice(2);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        g_warnings = 0;
        g_previous = qInstallMessageHandler(countWarnings);
        slice.setRxPluginId(QStringLiteral("vst3:0123456789ABCDEF0123456789ABCDEF"));
        slice.setRxPluginOn(true);
        controller.attachSlice(&slice);
        controller.applyToChannel(&slice);
        QTRY_COMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::NotInstalled);
        qInstallMessageHandler(g_previous);
        QCOMPARE(g_warnings.load(), 0);
        QVERIFY(controller.plugin(&slice) == nullptr);
        QVERIFY(rx->pluginSlot().plugin() == nullptr);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::NotInstalled);
        QVERIFY(!slice.rxPluginStatusText().isEmpty());
    }

    void aLoadOvertakenByAnotherChoiceIsDropped()
    {
        auto channel = makeChannel(4);
        RxChannel* rx = channel.get();
        SliceModel slice(4);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        d.name = QStringLiteral("ADelay");
        controller.choose(&slice, d);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Loading);
        controller.clear(&slice);   // before the load has started
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::None);
        QTest::qWait(4 * RxPluginController::kLoadStartDelayMs);
        QVERIFY(controller.plugin(&slice) == nullptr);
        QVERIFY(rx->pluginSlot().plugin() == nullptr);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::None);
    }

    void loadIsBracketedByStartedAndFinished()
    {
        auto channel = makeChannel(5);
        RxChannel* rx = channel.get();
        SliceModel slice(5);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        QStringList seen;
        connect(&controller, &RxPluginController::pluginLoadStarted, this,
                [&](SliceModel* s, const QString& name) {
                    QCOMPARE(s, &slice);
                    seen << QStringLiteral("started %1 loaded=%2")
                                .arg(name).arg(controller.plugin(&slice) != nullptr);
                });
        connect(&controller, &RxPluginController::pluginLoadFinished, this,
                [&](SliceModel* s) {
                    QCOMPARE(s, &slice);
                    seen << QStringLiteral("finished loaded=%1")
                                .arg(controller.plugin(&slice) != nullptr);
                });
        PluginDescriptor d;
        d.identifier = m_adelayId;
        d.name = QStringLiteral("ADelay");
        controller.choose(&slice, d);
        QVERIFY(seen.isEmpty());   // not before the window has redrawn
        QTRY_COMPARE(seen.size(), 2);
        QCOMPARE(seen.at(0), QStringLiteral("started ADelay loaded=0"));
        QCOMPARE(seen.at(1), QStringLiteral("finished loaded=1"));

        // A plugin that is not installed still finishes.
        seen.clear();
        slice.setRxPluginId(QStringLiteral("vst3:0123456789ABCDEF0123456789ABCDEF"));
        QTRY_COMPARE(seen.size(), 2);
        QVERIFY(seen.at(1).startsWith(QStringLiteral("finished")));
    }

    void remoteWindowSaysWhy()
    {
        SliceModel slice(3);
        RxPluginController controller(RxPluginController::Hooks{
            [](int) { return nullptr; }, []() { return true; }, [](SliceModel*) {}});
        QVERIFY(!controller.cannotRunReason().isEmpty());
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);   // refused
        QVERIFY(slice.rxPluginId().isEmpty());
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::None);
        QVERIFY(controller.pluginList() == nullptr);
    }

    // A load holds the main thread, which also ends a transmission, so it
    // waits for the transmission to end.
    void aLoadWaitsWhileTransmitting()
    {
        auto channel = makeChannel(6);
        RxChannel* rx = channel.get();
        SliceModel slice(6);
        bool transmitting = true;
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {},
            [&transmitting]() { return transmitting; }});
        controller.attachSlice(&slice);
        QSignalSpy holds(&controller, &RxPluginController::transmitHoldChanged);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTest::qWait(RxPluginController::kLoadStartDelayMs + 2 * RxPluginController::kTransmitWaitMs);
        QVERIFY(controller.plugin(&slice) == nullptr);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Loading);
        // Nothing is held meanwhile: the hold would switch the radio's CW
        // keyer off mid-over.
        QCOMPARE(holds.count(), 0);
        transmitting = false;
        QTRY_VERIFY(controller.holdsTransmit());
        QVERIFY(controller.plugin(&slice) == nullptr);   // told before the load
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::On);
    }

    // Reading a plugin's settings holds the main thread too.
    void settingsAreSavedAfterTheTransmission()
    {
        auto channel = makeChannel(7);
        RxChannel* rx = channel.get();
        SliceModel slice(7);
        bool transmitting = false;
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {},
            [&transmitting]() { return transmitting; }});
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        controller.captureState(&slice);
        const QByteArray before = slice.rxPluginState();
        controller.setParameter(&slice, kDelayId, 0.75f);
        transmitting = true;
        for (int i = 0; i < 2 * RxPluginController::kStateSaveTicks; ++i) {
            controller.tickForTest();
        }
        QCOMPARE(slice.rxPluginState(), before);
        transmitting = false;
        controller.tickForTest();
        QVERIFY(slice.rxPluginState() != before);
    }

    // A plugin that ended the app while it was starting is skipped at the
    // next run, and says so, until it is chosen again.
    void aStartThatNeverFinishedIsSkipped()
    {
        QFile::remove(PluginLoadGuard::markerPath());
        AppSettings::instance().remove(QString::fromLatin1(PluginLoadGuard::kSkippedKey));
        auto channel = makeChannel(9);
        RxChannel* rx = channel.get();
        const auto hooks = [rx]() {
            return RxPluginController::Hooks{
                [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}};
        };
        // The run that crashed: its marker is all it left.
        QByteArray left;
        {
            SliceModel slice(9);
            RxPluginController controller(hooks());
            controller.attachSlice(&slice);
            bool noted = false;
            connect(&controller, &RxPluginController::pluginLoadFinished, this, [&]() {
                QFile marker(PluginLoadGuard::markerPath());
                noted = marker.open(QIODevice::ReadOnly);
                left = marker.readAll();
            });
            PluginDescriptor d;
            d.identifier = m_adelayId;
            controller.choose(&slice, d);
            QTRY_VERIFY(controller.plugin(&slice) != nullptr);
            QVERIFY(noted);
            QVERIFY(left.startsWith("run "));
            QCOMPARE(QString::fromUtf8(left).section(QLatin1Char('\n'), 1), m_adelayId);
            controller.clear(&slice);
            controller.tickForTest();
        }
        QVERIFY(!QFile::exists(PluginLoadGuard::markerPath()));   // an ordinary quit
        {
            QFile marker(PluginLoadGuard::markerPath());
            QVERIFY(marker.open(QIODevice::WriteOnly));
            // Written by the run that crashed, not by this one.
            marker.write("run earlier\n" + left.mid(left.indexOf('\n') + 1));
        }

        SliceModel slice(9);
        slice.setRxPluginId(m_adelayId);
        slice.setRxPluginOn(true);
        RxPluginController controller(hooks());
        controller.attachSlice(&slice);
        controller.applyToChannel(&slice);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Skipped);
        QVERIFY(slice.rxPluginStatusText().contains(QStringLiteral("Choose it again")));
        QVERIFY(!controller.holdsTransmit());
        QVERIFY(!QFile::exists(PluginLoadGuard::markerPath()));
        QTest::qWait(2 * RxPluginController::kLoadStartDelayMs);
        QVERIFY(controller.plugin(&slice) == nullptr);
        QCOMPARE(slice.rxPluginId(), m_adelayId);   // still the operator's choice

        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::On);
    }

    // From the announcement of a load until a moment after it.
    void transmitIsHeldWhileAPluginStarts()
    {
        auto channel = makeChannel(10);
        RxChannel* rx = channel.get();
        SliceModel slice(10);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        QSignalSpy changes(&controller, &RxPluginController::transmitHoldChanged);
        QVERIFY(!controller.holdsTransmit());
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QVERIFY(controller.holdsTransmit());
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        QVERIFY(controller.holdsTransmit());   // keys that waited behind it
        QTRY_VERIFY(!controller.holdsTransmit());
        QCOMPARE(changes.count(), 2);
        QCOMPARE(changes.at(0).at(0).toBool(), true);
        QCOMPARE(changes.at(1).at(0).toBool(), false);
        // Overtaken before it starts: the hold ends with it.
        controller.choose(&slice, d);
        controller.clear(&slice);
        QVERIFY(!controller.holdsTransmit());
    }

    // A Core still catching up after the load keeps transmit held, and a
    // moment more, so a press kept back meanwhile is refused.
    void theHoldLastsUntilTheCoreHasCaughtUp()
    {
        auto channel = makeChannel(10);
        RxChannel* rx = channel.get();
        SliceModel slice(10);
        bool old = true;
        RxPluginController::Hooks hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}};
        hooks.pressesMayBeOld = [&old]() { return old; };
        RxPluginController controller(std::move(hooks));
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        QTest::qWait(RxPluginController::kTransmitHoldAfterMs + 2 * RxPluginController::kCatchUpLookMs);
        QVERIFY(controller.holdsTransmit());
        old = false;
        QTRY_VERIFY(!controller.holdsTransmit());
    }

    // A plugin running alone may use half a block; as soon as a second one
    // runs, each has a quarter. One that is off or bypassed does not count.
    void aPluginRunningAloneHasTheLargerBudget()
    {
        auto channelA = makeChannel(11);
        auto channelB = makeChannel(12);
        RxPluginSlot& slotA = channelA->pluginSlot();
        RxPluginSlot& slotB = channelB->pluginSlot();
        SliceModel a(11);
        SliceModel b(12);
        RxPluginController controller(RxPluginController::Hooks{
            [&](int index) { return index == 11 ? channelA.get() : channelB.get(); },
            []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&a);
        controller.attachSlice(&b);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&a, d);
        QTRY_VERIFY(controller.plugin(&a) != nullptr);
        QCOMPARE(slotA.budgetNs(), RxPluginSlot::kSoleBudgetNs);

        controller.choose(&b, d);
        QTRY_VERIFY(controller.plugin(&b) != nullptr);
        QCOMPARE(slotA.budgetNs(), RxPluginSlot::kBudgetNs);
        QCOMPARE(slotB.budgetNs(), RxPluginSlot::kBudgetNs);

        b.setRxPluginOn(false);
        QCOMPARE(slotA.budgetNs(), RxPluginSlot::kSoleBudgetNs);
        b.setRxPluginOn(true);
        QCOMPARE(slotA.budgetNs(), RxPluginSlot::kBudgetNs);

        // B too slow, and bypassed: A runs alone again.
        makeTooSlow(slotB);
        QCOMPARE(slotB.bypass(), RxPluginSlot::Bypass::Overrun);
        controller.tickForTest();
        QCOMPARE(slotA.budgetNs(), RxPluginSlot::kSoleBudgetNs);

        controller.clear(&a);
        b.setRxPluginOn(false);
        b.setRxPluginOn(true);
        QCOMPARE(slotB.budgetNs(), RxPluginSlot::kSoleBudgetNs);
    }

    // Turning FX off after a bypass leaves the slot's bypass set until FX is
    // turned on again; it was logged at every look meanwhile.
    void aBypassIsLoggedOnce()
    {
        auto channel = makeChannel(13);
        RxChannel* rx = channel.get();
        SliceModel slice(13);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        g_bypassLines = 0;
        g_previous = qInstallMessageHandler(countBypassLines);
        makeTooSlow(rx->pluginSlot());
        controller.tickForTest();
        const auto status = slice.rxPluginStatus();
        controller.tickForTest();
        slice.setRxPluginOn(false);
        for (int i = 0; i < 5; ++i) {
            controller.tickForTest();
        }
        qInstallMessageHandler(g_previous);
        QCOMPARE(status, SliceModel::RxPluginStatus::Bypassed);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Off);
        QCOMPARE(g_bypassLines.load(), 1);
    }

    void choosingTheSamePluginKeepsItsSettings()
    {
        auto channel = makeChannel(14);
        RxChannel* rx = channel.get();
        SliceModel slice(14);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        controller.setParameter(&slice, kDelayId, 0.25f);
        controller.captureAll();
        const QByteArray saved = slice.rxPluginState();
        QVERIFY(!saved.isEmpty());
        controller.setOn(&slice, false);
        controller.choose(&slice, d);
        QCOMPARE(slice.rxPluginState(), saved);
        QVERIFY(controller.plugin(&slice) != nullptr);
        QVERIFY(slice.rxPluginOn());
        QVERIFY(qAbs(controller.plugin(&slice)->parameterValue(kDelayId) - 0.25f) < 1e-6f);
    }

    // The receiver outlives the slice: the plugin goes with the slice, and
    // is still alive when its window is told.
    void aClosingSliceLetsGoOfItsPlugin()
    {
        auto channel = makeChannel(15);
        RxChannel* rx = channel.get();
        auto slice = std::make_unique<SliceModel>(15);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(slice.get());
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(slice.get(), d);
        QTRY_VERIFY(controller.plugin(slice.get()) != nullptr);
        bool aliveWhenTold = false;
        connect(&controller, &RxPluginController::pluginAboutToChange, this, [&](SliceModel* s) {
            aliveWhenTold = controller.plugin(s) != nullptr;
        });
        controller.closeSlice(slice.get());
        QVERIFY(aliveWhenTold);
        QVERIFY(rx->pluginSlot().plugin() == nullptr);
        slice.reset();
        QTRY_VERIFY(!rx->pluginSlot().hasRetiring());   // freed without its slice
    }

    void badOutputIsGivenUpOn()
    {
        auto channel = makeChannel(16);
        RxChannel* rx = channel.get();
        SliceModel slice(16);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        auto stats = std::make_shared<FakePluginStats>();
        auto fake = std::make_unique<FakeAudioPlugin>(stats);
        fake->emitNaN = true;
        RxPluginSlot& slot = rx->pluginSlot();
        slot.publish(std::move(fake));
        slot.setOn(true);
        std::vector<float> left(kInSize, 0.1f);
        std::vector<float> right(kInSize, 0.1f);
        for (int i = 0; i < 3 * RxPluginController::kMaxBadOutputResets; ++i) {
            slot.process(left.data(), right.data(), kInSize);
            controller.tickForTest();
        }
        QCOMPARE(stats->resets.load(), RxPluginController::kMaxBadOutputResets);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Bypassed);
        QVERIFY(slice.rxPluginStatusText().contains(QStringLiteral("unusable audio")));
        slice.setRxPluginOn(false);
        slice.setRxPluginOn(true);   // tries again
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::None);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::On);
    }

    void radeShowsFxBypassed()
    {
        auto channel = makeChannel(17);
        RxChannel* rx = channel.get();
        SliceModel slice(17);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        slice.setDspMode(DSPMode::RADE_U);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Bypassed);
        QVERIFY(slice.rxPluginStatusText().contains(QStringLiteral("RADE")));
        for (const DSPMode mode : {DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
            slice.setDspMode(mode);
            QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Bypassed);
            QVERIFY(slice.rxPluginStatusText().contains(digitalVoiceDisplayName(mode)));
        }
        slice.setDspMode(DSPMode::USB);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::On);
    }

    void radeShowsFxBypassedBeforeThereIsAReceiver()
    {
        SliceModel slice(17);
        slice.setRxPluginId(m_adelayId);
        slice.setRxPluginOn(true);
        slice.setDspMode(DSPMode::RADE_U);
        RxPluginController controller(RxPluginController::Hooks{
            [](int) -> RxChannel* { return nullptr; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::Bypassed);
        QVERIFY(slice.rxPluginStatusText().contains(QStringLiteral("RADE")));
        slice.setDspMode(DSPMode::USB);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::On);
    }

    // Settings from another computer, or a lost list: found and loaded, with
    // its settings, without being chosen again.
    void aPluginMissingFromTheListIsLookedFor()
    {
        PluginCatalog& catalog = PluginCatalog::instance();
        catalog.setExtraFolder(QString());
        QVERIFY(catalog.scanBlocking(false));
        QVERIFY(!catalog.find(m_adelayId));
        catalog.setExtraFolder(QStringLiteral(NEREUS_TEST_VST3_DIR));
        auto channel = makeChannel(18);
        RxChannel* rx = channel.get();
        SliceModel slice(18);
        slice.setRxPluginId(m_adelayId);
        slice.setRxPluginOn(true);
        RxPluginController controller(RxPluginController::Hooks{
            [rx](int) { return rx; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        controller.applyToChannel(&slice);
        QTRY_VERIFY_WITH_TIMEOUT(controller.plugin(&slice) != nullptr, 20000);
        QCOMPARE(slice.rxPluginStatus(), SliceModel::RxPluginStatus::On);
    }

    // The window never dials a stale channel's plugin: once the channel is
    // gone or replaced, there is none until the next load.
    void aReplacedChannelHasNoPlugin()
    {
        auto first = makeChannel(7);
        auto second = makeChannel(8);
        RxChannel* current = first.get();
        SliceModel slice(7);
        RxPluginController controller(RxPluginController::Hooks{
            [&current](int) { return current; }, []() { return false; }, [](SliceModel*) {}});
        controller.attachSlice(&slice);
        PluginDescriptor d;
        d.identifier = m_adelayId;
        controller.choose(&slice, d);
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);
        current = second.get();
        QVERIFY(controller.plugin(&slice) == nullptr);
        QVERIFY(controller.controls(&slice).isEmpty());
        QTRY_VERIFY(controller.plugin(&slice) != nullptr);   // loaded again
        QVERIFY(second->pluginSlot().plugin() != nullptr);
    }
};

QTEST_GUILESS_MAIN(TestRxPluginController)
#include "tst_rx_plugin_controller.moc"
