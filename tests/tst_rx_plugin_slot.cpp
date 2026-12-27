// =================================================================
// tests/tst_rx_plugin_slot.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original test.
//
// Receive plugins plan, Task 4: RxPluginSlot with FakeAudioPlugin.
//   A3  a plugin's NaN never leaves the slot; that block is dry; the
//       plugin is bypassed, then reset on the main thread.
//   A4  a plugin over budget on average over kSlowWindows windows in a row is
//       bypassed; spikes with a mean inside the budget are forgiven;
//       turning the slot off and on clears it.
//   A5  publishing and retiring while another thread runs process() never
//       frees a plugin under that thread (CI runs this under TSan).
//   Also: off and unpublished slots leave audio untouched; a mono plugin
//   writes both sides.
//
// Modification history (NereusSDR):
//   2026-12-19 - Created for the receive plugins plan (Task 4). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================
#include <QtTest/QtTest>

#include <atomic>
#include <cmath>
#include <thread>
#include <vector>

#include "core/plugins/RxPluginSlot.h"
#include "fakes/FakeAudioPlugin.h"

using namespace NereusSDR;

namespace {

constexpr int kBlock = 64;

struct Block {
    std::vector<float> l = std::vector<float>(kBlock, 0.5f);
    std::vector<float> r = std::vector<float>(kBlock, -0.25f);
};

} // namespace

class TestRxPluginSlot : public QObject {
    Q_OBJECT

private slots:
    void emptyOrOffLeavesAudioAlone()
    {
        RxPluginSlot slot;
        Block b;
        QCOMPARE(slot.process(b.l.data(), b.r.data(), kBlock), -1);
        QCOMPARE(b.l[0], 0.5f);

        auto plugin = std::make_unique<FakeAudioPlugin>();
        plugin->gain = 2.0f;
        slot.publish(std::move(plugin));
        QCOMPARE(slot.process(b.l.data(), b.r.data(), kBlock), -1);   // still off
        QCOMPARE(b.l[0], 0.5f);
    }

    void onRunsThePluginInPlace()
    {
        RxPluginSlot slot;
        auto plugin = std::make_unique<FakeAudioPlugin>();
        plugin->gain = 0.5f;
        slot.publish(std::move(plugin));
        slot.setOn(true);
        Block b;
        QVERIFY(slot.process(b.l.data(), b.r.data(), kBlock) >= 0);
        QCOMPARE(b.l[10], 0.25f);
        QCOMPARE(b.r[10], -0.125f);
    }

    void monoPluginWritesBothSides()
    {
        RxPluginSlot slot;
        auto plugin = std::make_unique<FakeAudioPlugin>();
        plugin->mono = true;
        slot.publish(std::move(plugin));
        slot.setOn(true);
        Block b;
        slot.process(b.l.data(), b.r.data(), kBlock);
        QCOMPARE(b.l[3], 0.125f);   // (0.5 + -0.25) / 2
        QCOMPARE(b.r[3], 0.125f);
    }

    void nanIsReplacedByDryAudioThenReset()   // A3
    {
        RxPluginSlot slot;
        auto stats = std::make_shared<FakePluginStats>();
        auto plugin = std::make_unique<FakeAudioPlugin>(stats);
        FakeAudioPlugin* raw = plugin.get();
        slot.publish(std::move(plugin));
        slot.setOn(true);
        raw->emitNaN = true;

        Block b;
        slot.process(b.l.data(), b.r.data(), kBlock);
        for (int i = 0; i < kBlock; ++i) {
            QVERIFY(std::isfinite(b.l[static_cast<size_t>(i)]));
        }
        QCOMPARE(b.l[0], 0.5f);
        QCOMPARE(b.r[0], -0.25f);
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::NotANumber);
        QCOMPARE(slot.nanBlocks(), 1);

        // Bypassed: the plugin is not called again until reset.
        const int calls = stats->processCalls.load();
        Block c;
        QCOMPARE(slot.process(c.l.data(), c.r.data(), kBlock), -1);
        QCOMPARE(stats->processCalls.load(), calls);

        raw->emitNaN = false;
        QVERIFY(slot.resetAfterNaN());
        QCOMPARE(stats->resets.load(), 1);
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::None);
        QVERIFY(slot.process(c.l.data(), c.r.data(), kBlock) >= 0);
        QVERIFY(!slot.resetAfterNaN());   // nothing to do now
    }

    void slowOnAverageBypassesSpikesAreForgiven()   // A4
    {
        RxPluginSlot slot;
        std::atomic<qint64> clock{0};
        slot.setClockForTest([&clock]() { return clock.load(); });
        auto stats = std::make_shared<FakePluginStats>();
        stats->clockNs = &clock;
        auto plugin = std::make_unique<FakeAudioPlugin>(stats);
        FakeAudioPlugin* raw = plugin.get();
        slot.publish(std::move(plugin));
        slot.setOn(true);
        Block b;

        // Spikes, as a plugin working in larger frames makes them: one call
        // in six costs a whole block (1333 us), the rest nothing. The mean,
        // 222 us, is inside the budget: never bypassed.
        for (int i = 0; i < 4 * RxPluginSlot::kWindowBlocks; ++i) {
            raw->costNs = (i % 6 == 0) ? 1'333'000 : 0;
            slot.process(b.l.data(), b.r.data(), kBlock);
        }
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::None);
        QCOMPARE(slot.overrunWindows(), 0);

        // One stall per window that is not the plugin's (the system took the
        // thread for 30 ms), on a plugin well inside its budget: never
        // bypassed. Before 2026-12-22 one such call bypassed Clear.
        for (int i = 0; i < 6 * RxPluginSlot::kWindowBlocks; ++i) {
            raw->costNs = (i % RxPluginSlot::kWindowBlocks == 7) ? 30'000'000 : 140'000;
            slot.process(b.l.data(), b.r.data(), kBlock);
        }
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::None);
        QCOMPARE(slot.overrunWindows(), 0);

        // Slow windows that are not kSlowWindows in a row: never bypassed.
        // The run ends on a fast window, so none are counted going on.
        for (int w = 0; w < 4 * RxPluginSlot::kSlowWindows; ++w) {
            const bool slow = (w % RxPluginSlot::kSlowWindows) != RxPluginSlot::kSlowWindows - 1;
            for (int i = 0; i < RxPluginSlot::kWindowBlocks; ++i) {
                raw->costNs = slow ? RxPluginSlot::kBudgetNs + 1'000 : 0;
                slot.process(b.l.data(), b.r.data(), kBlock);
            }
        }
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::None);
        QVERIFY(slot.overrunWindows() > 0);
        const qint64 slowBefore = slot.overrunWindows();

        // Over budget on every call: bypassed when the kSlowWindows-th window
        // in a row closes, not before.
        raw->costNs = RxPluginSlot::kBudgetNs + 1'000;
        int calls = 0;
        while (slot.bypass() == RxPluginSlot::Bypass::None
               && calls < 2 * RxPluginSlot::kSlowWindows * RxPluginSlot::kWindowBlocks) {
            slot.process(b.l.data(), b.r.data(), kBlock);
            ++calls;
        }
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::Overrun);
        QCOMPARE(calls, RxPluginSlot::kSlowWindows * RxPluginSlot::kWindowBlocks);
        QCOMPARE(slot.overrunWindows(), slowBefore + RxPluginSlot::kSlowWindows);
        QCOMPARE(slot.lastSlowMeanNs(), RxPluginSlot::kBudgetNs + 1'000);

        // Bypassed means dry and not called.
        Block c;
        QCOMPARE(slot.process(c.l.data(), c.r.data(), kBlock), -1);
        QCOMPARE(c.l[0], 0.5f);

        // Off and on clears it.
        slot.setOn(false);
        slot.setOn(true);
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::None);
        raw->costNs = 0;
        QVERIFY(slot.process(c.l.data(), c.r.data(), kBlock) >= 0);
    }

    // The budget is the slot's own: the same plugin is kept on the larger
    // one and bypassed on the smaller.
    void theSlotsOwnBudgetDecides()
    {
        RxPluginSlot slot;
        std::atomic<qint64> clock{0};
        slot.setClockForTest([&clock]() { return clock.load(); });
        auto stats = std::make_shared<FakePluginStats>();
        stats->clockNs = &clock;
        auto plugin = std::make_unique<FakeAudioPlugin>(stats);
        plugin->costNs = 450'000;   // Clear on an i5-14500T
        slot.publish(std::move(plugin));
        slot.setOn(true);
        QCOMPARE(slot.budgetNs(), RxPluginSlot::kBudgetNs);
        Block b;
        const auto run = [&slot, &b]() {
            for (int i = 0; i < 2 * RxPluginSlot::kSlowWindows * RxPluginSlot::kWindowBlocks; ++i) {
                slot.process(b.l.data(), b.r.data(), kBlock);
            }
        };
        slot.setBudgetNs(RxPluginSlot::kSoleBudgetNs);
        run();
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::None);
        QCOMPARE(slot.overrunWindows(), 0);
        slot.setBudgetNs(RxPluginSlot::kBudgetNs);
        run();
        QCOMPARE(slot.bypass(), RxPluginSlot::Bypass::Overrun);
        QCOMPARE(slot.lastSlowBudgetNs(), RxPluginSlot::kBudgetNs);
    }

    void retiredPluginIsFreedOnlyWhenIdle()
    {
        RxPluginSlot slot;
        auto stats = std::make_shared<FakePluginStats>();
        slot.publish(std::make_unique<FakeAudioPlugin>(stats));
        slot.setOn(true);
        QVERIFY(slot.retire());
        QVERIFY(!slot.isOn());
        QVERIFY(slot.plugin() == nullptr);
        QVERIFY(slot.hasRetiring());
        QCOMPARE(stats->destroyed.load(), 0);
        QCOMPARE(slot.collectRetired(), 1);
        QCOMPARE(stats->destroyed.load(), 1);
        QVERIFY(!slot.retire());
    }

    void publishAndRetireUnderARunningDspThread()   // A5
    {
        RxPluginSlot slot;
        auto stats = std::make_shared<FakePluginStats>();
        std::atomic<bool> stop{false};
        std::atomic<qint64> blocks{0};
        std::thread dsp([&]() {
            Block b;
            while (!stop.load(std::memory_order_relaxed)) {
                slot.process(b.l.data(), b.r.data(), kBlock);
                blocks.fetch_add(1, std::memory_order_relaxed);
            }
        });

        // A busy machine can run every swap below before it starts the DSP
        // thread, so wait for a block first and again every kSwapsPerBlock:
        // the swaps then really do land under a running thread.
        const auto waitForNextBlock = [&blocks]() {
            const qint64 before = blocks.load();
            while (blocks.load() == before) {
                std::this_thread::yield();
            }
        };
        waitForNextBlock();

        constexpr int kSwaps = 10000;
        constexpr int kSwapsPerBlock = 100;
        int freed = 0;
        for (int i = 0; i < kSwaps; ++i) {
            auto plugin = std::make_unique<FakeAudioPlugin>(stats);
            plugin->gain = (i % 2 == 0) ? 1.0f : 0.5f;
            slot.publish(std::move(plugin));   // retires the last one
            slot.setOn(true);
            freed += slot.collectRetired();
            if (i % kSwapsPerBlock == 0) {
                waitForNextBlock();
            }
        }
        // The first block may have begun before the last publish; the second
        // cannot have, so the last plugin has run.
        waitForNextBlock();
        waitForNextBlock();
        slot.retire();
        // Let the DSP thread go idle once, then everything can go.
        while (slot.hasRetiring()) {
            freed += slot.collectRetired();
            std::this_thread::yield();
        }
        stop.store(true);
        dsp.join();

        QCOMPARE(freed, kSwaps);
        QCOMPARE(stats->destroyed.load(), kSwaps);
        QVERIFY(blocks.load() > 0);
        QVERIFY(stats->processCalls.load() > 0);
    }
};

QTEST_GUILESS_MAIN(TestRxPluginSlot)
#include "tst_rx_plugin_slot.moc"
