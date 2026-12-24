// =================================================================
// tests/tst_rx_channel_plugin_insert.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original linked-WDSP test.
//
// Receive plugins plan, Task 5: the plugin slot sits in
// RxChannel::processIq after fexchange2, DFNR and MNR, and before the TCI
// tap (audioFrameReady).
//   A1  a channel whose slot holds a plugin that is off never calls it and
//       plays its tone (that an idle slot leaves samples untouched, bit for
//       bit, is tst_rx_plugin_slot's; two WDSP channels are not compared
//       sample for sample, as they may start a few samples apart).
//   A2  with the plugin on, what reaches audioFrameReady (and the caller's
//       output) is the plugin's output: a fake that writes a constant.
// Two real WDSP channels, opened synchronously, are fed the same 1 kHz
// tone in lockstep, as RxDspWorker feeds them.
//
// Modification history (NereusSDR):
//   2026-12-23 - RADE skips the plugin. J.J. Boyd (KG4VCF),
//                 AI-assisted via Anthropic Claude Code.
//   2026-12-19 - Created for the receive plugins plan (Task 5). Brian
//                 Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
// =================================================================
#include <QtTest>
#include <QTemporaryDir>

#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

#include "core/RxChannel.h"
#include "core/SampleRateCatalog.h"
#include "core/WdspEngine.h"
#include "fakes/FakeAudioPlugin.h"

using namespace NereusSDR;

namespace {

constexpr int kRateHz = 48000;
constexpr int kDspSize = 1024;
constexpr int kOutSize = 64;
constexpr int kBlocks = 400;

struct Capture {
    std::vector<float> tapL;      // every sample audioFrameReady carried
    std::vector<float> outL;      // every sample processIq wrote to the caller
};

} // namespace

class TestRxChannelPluginInsert : public QObject {
    Q_OBJECT

private:
    QTemporaryDir m_directory;
    std::unique_ptr<WdspEngine> m_engine;

    RxChannel* open(int id)
    {
        RxChannel* rx = m_engine->createRxChannel(id, bufferSizeForRate(kRateHz), kDspSize,
                                                  kRateHz, kRateHz, kRateHz);
        if (rx != nullptr) {
            rx->setActive(true);
        }
        return rx;
    }

    // Feeds both channels the same blocks of a 1 kHz tone, in lockstep.
    void feedBoth(RxChannel* a, RxChannel* b, Capture& ca, Capture& cb)
    {
        auto tap = [](Capture* c) {
            return [c](int, const float* l, const float*, int n, int) {
                c->tapL.insert(c->tapL.end(), l, l + n);
            };
        };
        QMetaObject::Connection ka = connect(a, &RxChannel::audioFrameReady, this, tap(&ca),
                                             Qt::DirectConnection);
        QMetaObject::Connection kb = connect(b, &RxChannel::audioFrameReady, this, tap(&cb),
                                             Qt::DirectConnection);
        const int inSize = bufferSizeForRate(kRateHz);
        std::vector<float> inI(static_cast<size_t>(inSize));
        std::vector<float> inQ(static_cast<size_t>(inSize), 0.0f);
        std::vector<float> outI(static_cast<size_t>(inSize));
        std::vector<float> outQ(static_cast<size_t>(inSize));
        long n = 0;
        for (int block = 0; block < kBlocks; ++block) {
            for (int i = 0; i < inSize; ++i, ++n) {
                inI[static_cast<size_t>(i)] = static_cast<float>(
                    0.01 * std::cos(2.0 * std::numbers::pi * 1000.0 * static_cast<double>(n) / kRateHz));
            }
            for (auto [rx, cap] : {std::pair{a, &ca}, std::pair{b, &cb}}) {
                std::vector<float> legI = inI;
                std::vector<float> legQ = inQ;
                std::fill(outI.begin(), outI.end(), 0.0f);
                std::fill(outQ.begin(), outQ.end(), 0.0f);
                rx->processIq(legI.data(), legQ.data(), outI.data(), outQ.data(), inSize, kOutSize);
                cap->outL.insert(cap->outL.end(), outI.begin(), outI.begin() + kOutSize);
            }
        }
        disconnect(ka);
        disconnect(kb);
    }

private slots:
    void initTestCase()
    {
#ifndef HAVE_PLUGIN_HOST
        QSKIP("No plugin host in this build.");
#endif
        QVERIFY(m_directory.isValid());
        m_engine = std::make_unique<WdspEngine>();
        m_engine->setSynchronousInitForTest(true);
        QVERIFY(m_engine->initialize(m_directory.path() + '/'));
    }

#ifdef HAVE_PLUGIN_HOST
    void pluginOffIsNeverCalled()   // A1
    {
        RxChannel* plain = open(0);
        RxChannel* withOff = open(1);
        QVERIFY(plain && withOff);
        auto stats = std::make_shared<FakePluginStats>();
        auto fake = std::make_unique<FakeAudioPlugin>(stats);
        fake->constantOut = true;
        withOff->pluginSlot().publish(std::move(fake));   // published, never on

        Capture cp;
        Capture co;
        feedBoth(plain, withOff, cp, co);
        QVERIFY(!co.tapL.empty());
        // The plugin was never called, and the channel played its tone (an
        // idle slot leaves every sample as it is: tst_rx_plugin_slot).
        QCOMPARE(stats->processCalls.load(), 0);
        double peak = 0.0;
        bool anyConstant = false;
        for (float v : co.tapL) {
            peak = std::max(peak, static_cast<double>(std::abs(v)));
            anyConstant = anyConstant || v == 0.25f;
        }
        QVERIFY2(peak > 0.0, "the channel never played the tone");
        QVERIFY(!anyConstant);
        m_engine->destroyRxChannel(0);
        m_engine->destroyRxChannel(1);
    }

    void pluginOnIsWhatTheTapCarries()   // A2
    {
        RxChannel* plain = open(2);
        RxChannel* withOn = open(3);
        QVERIFY(plain && withOn);
        auto fake = std::make_unique<FakeAudioPlugin>();
        fake->constantOut = true;
        fake->constantValue = 0.25f;
        withOn->pluginSlot().publish(std::move(fake));
        withOn->pluginSlot().setOn(true);

        Capture cp;
        Capture con;
        feedBoth(plain, withOn, cp, con);
        QVERIFY(!con.tapL.empty());
        for (float v : con.tapL) {
            QCOMPARE(v, 0.25f);
        }
        for (float v : con.outL) {
            QCOMPARE(v, 0.25f);
        }
        bool plainDiffers = false;
        for (float v : cp.tapL) {
            plainDiffers = plainDiffers || v != 0.25f;
        }
        QVERIFY(plainDiffers);
        m_engine->destroyRxChannel(2);
        m_engine->destroyRxChannel(3);
    }

    // The RADE decoder is fed this audio, so the plugin must not touch it.
    void radeSkipsThePlugin()
    {
        RxChannel* plain = open(4);
        RxChannel* withOn = open(5);
        QVERIFY(plain && withOn);
        auto stats = std::make_shared<FakePluginStats>();
        withOn->pluginSlot().publish(std::make_unique<FakeAudioPlugin>(stats));
        withOn->pluginSlot().setOn(true);
        withOn->setMode(DSPMode::RADE_U);
        Capture cp;
        Capture co;
        feedBoth(plain, withOn, cp, co);
        QCOMPARE(stats->processCalls.load(), 0);
        QVERIFY(withOn->pluginSlot().isOn());   // the operator's choice stays
        m_engine->destroyRxChannel(4);
        m_engine->destroyRxChannel(5);
    }
#endif
};

QTEST_GUILESS_MAIN(TestRxChannelPluginInsert)
#include "tst_rx_channel_plugin_insert.moc"
