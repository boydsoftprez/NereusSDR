// no-port-check: NereusSDR-original test. It cites WDSP dexp.c and Thetis
// cmaster.c only for the behavior it expects; no upstream logic is here.
// =================================================================
// tests/tst_dexp_gate_audio.cpp  (NereusSDR)
// =================================================================
//
// The noise gate (DEXP) on the transmitted audio, on a real WDSP transmit
// channel and DEXP (no radio, no audio device):
//
//   DEXP off: the block is bit for bit what came in, with VOX on and off.
//   DEXP on in a voice mode: sound over the threshold passes whole at full
//   level after the look-ahead delay; sound under it is held for the hold
//   time, then lowered by the set expansion.
//   A digital mode with DEXP on is untouched.
//   VOX reports the same moments whether or not the gate is applied, and
//   with the gate on it opens before the delayed speech comes out.
//   The transmit pump hands the gated block to the transmit channel, and
//   leaves digital, TCI-in-digital and RADE blocks alone.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Original test for NereusSDR by J.J. Boyd (KG4VCF), with
//                 AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/TxChannel.h"
#include "core/TxWorkerThread.h"
#include "core/WdspEngine.h"
#include "core/WdspTypes.h"

#include "fakes/QuietRadioConnection.h"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

using namespace NereusSDR;
using NereusSDR::Test::QuietRadioConnection;

#ifdef HAVE_WDSP
namespace {

constexpr int kBlock = TxWorkerThread::kBlockFrames;
constexpr int kRate = 48000;
constexpr int kLookAhead = 2880;          // the 60 ms create_dexp starts with
constexpr double kThreshold = 0.1;
constexpr double kHoldSeconds = 0.05;
constexpr double kExpansionDb = 20.0;     // a factor of 0.1

constexpr int ms(int t) { return t * kRate / 1000; }

// 300 ms of quiet, 500 ms of loud, 700 ms of quiet; a 1 kHz tone, I only.
constexpr int kLoudOn = ms(300) / kBlock * kBlock;
constexpr int kLoudOff = ms(800) / kBlock * kBlock;
constexpr int kFrames = ms(1500) / kBlock * kBlock;

std::vector<double> quietLoudQuiet()
{
    std::vector<double> v(static_cast<std::size_t>(kFrames));
    for (int n = 0; n < kFrames; ++n) {
        const double level = n >= kLoudOn && n < kLoudOff ? 0.5 : 0.02;
        v[static_cast<std::size_t>(n)] =
            level * std::sin(2.0 * std::numbers::pi * 1000.0 * n / kRate + 0.3);
    }
    return v;
}

struct Run {
    std::vector<double> out;      // the I samples after the gate
    bool quadratureZero = true;
    std::vector<int> voxOn;       // blocks at which VOX opened and closed
    std::vector<int> voxOff;
};

struct Setup {
    DSPMode mode = DSPMode::USB;
    bool dexp = true;
    bool vox = false;
    bool sideFilter = false;
};

// The first output frame in [from, to) that is not the input `delay` frames
// earlier times `gain`; -1 when all are.
int firstMismatch(const Run& run, const std::vector<double>& in, int from, int to, int delay, double gain)
{
    for (int n = from; n < to; ++n) {
        const double want = in[static_cast<std::size_t>(n - delay)] * gain;
        if (std::fabs(run.out[static_cast<std::size_t>(n)] - want) > 1e-12) {
            return n;
        }
    }
    return -1;
}

}  // namespace
#endif

class TestDexpGateAudio : public QObject {
    Q_OBJECT

#ifdef HAVE_WDSP
private:
    static Run runGate(const Setup& setup, const std::vector<double>& in)
    {
        WdspEngine engine;
        engine.m_initialized = true;   // friend access (NEREUS_BUILD_TESTS)
        TxChannel* const tx = engine.createTxChannel(WdspEngine::kTxChannelId, kBlock);
        Run run;
        if (tx == nullptr) {
            return run;
        }
        tx->setTxMode(setup.mode);
        tx->setVoxAttackThreshold(kThreshold);
        tx->setVoxHangTime(kHoldSeconds);
        tx->setDexpExpansionRatio(kExpansionDb);
        tx->setDexpRunSideChannelFilter(setup.sideFilter);
        tx->setVoxRun(setup.vox);
        tx->setDexpRun(setup.dexp);
        int block = 0;
        QObject::connect(tx, &TxChannel::voxActiveChanged, tx, [&](bool on) {
            (on ? run.voxOn : run.voxOff).push_back(block);
        }, Qt::DirectConnection);

        std::vector<double> iq(2 * kBlock);
        for (; block * kBlock < static_cast<int>(in.size()); ++block) {
            for (int i = 0; i < kBlock; ++i) {
                iq[static_cast<std::size_t>(2 * i)] = in[static_cast<std::size_t>(block * kBlock + i)];
                iq[static_cast<std::size_t>(2 * i + 1)] = 0.0;
            }
            tx->pumpDexpGated(iq.data());
            for (int i = 0; i < kBlock; ++i) {
                run.out.push_back(iq[static_cast<std::size_t>(2 * i)]);
                run.quadratureZero = run.quadratureZero && iq[static_cast<std::size_t>(2 * i + 1)] == 0.0;
            }
        }
        engine.destroyTxChannel(WdspEngine::kTxChannelId);
        return run;
    }
#endif

private slots:
#ifdef HAVE_WDSP
    void untouched_data()
    {
        QTest::addColumn<int>("mode");
        QTest::addColumn<bool>("dexp");
        QTest::addColumn<bool>("vox");
        const int usb = static_cast<int>(DSPMode::USB);
        QTest::newRow("DEXP off, VOX off") << usb << false << false;
        QTest::newRow("DEXP off, VOX on") << usb << false << true;
        for (const auto& [name, mode] : {std::pair{"DIGU", DSPMode::DIGU}, {"DIGL", DSPMode::DIGL},
                                         {"DRM", DSPMode::DRM}, {"RADE", DSPMode::RADE_U},
                                         {"RADE2", DSPMode::RADE2_U}}) {
            QTest::newRow(name) << static_cast<int>(mode) << true << true;
        }
    }

    void untouched()
    {
        QFETCH(int, mode);
        QFETCH(bool, dexp);
        QFETCH(bool, vox);
        const std::vector<double> in = quietLoudQuiet();
        const Run run = runGate({static_cast<DSPMode>(mode), dexp, vox}, in);
        QVERIFY(run.out == in);
        QVERIFY(run.quadratureZero);
        QCOMPARE(run.voxOn.size(), std::size_t(vox ? 1 : 0));
    }

    void voiceModesAreGated_data()
    {
        QTest::addColumn<int>("mode");
        for (const auto& [name, mode] : {std::pair{"LSB", DSPMode::LSB}, {"USB", DSPMode::USB},
                                         {"DSB", DSPMode::DSB}, {"AM", DSPMode::AM},
                                         {"SAM", DSPMode::SAM}, {"FM", DSPMode::FM}}) {
            QTest::newRow(name) << static_cast<int>(mode);
        }
    }

    void voiceModesAreGated()
    {
        QFETCH(int, mode);
        const std::vector<double> in = quietLoudQuiet();
        const Run run = runGate({static_cast<DSPMode>(mode)}, in);
        QCOMPARE(run.out.size(), in.size());
        QVERIFY(run.quadratureZero);

        // Under the threshold from the start: lowered by 20 dB.
        QCOMPARE(firstMismatch(run, in, kLookAhead, kLoudOn, kLookAhead, 0.1), -1);
        // Over it: every loud sample, the first one too, at full level.
        QCOMPARE(firstMismatch(run, in, kLoudOn + kLookAhead, kLoudOff + kLookAhead, kLookAhead, 1.0), -1);
        // The hold time (50 ms) keeps what follows at full level.
        QCOMPARE(firstMismatch(run, in, kLoudOff + kLookAhead, kLoudOff + kLookAhead + ms(50), kLookAhead, 1.0), -1);
        // Hold and the 100 ms release over: lowered by 20 dB again.
        QCOMPARE(firstMismatch(run, in, kLoudOff + kLookAhead + ms(250), kFrames, kLookAhead, 0.1), -1);
    }

    // The side-channel filter's own delay adds to the look-ahead.
    void sideFilterAddsItsDelay()
    {
        const std::vector<double> in = quietLoudQuiet();
        const Run run = runGate({DSPMode::USB, true, false, true}, in);
        int extra = -1;
        for (int d = 0; d <= 256 && extra < 0; ++d) {
            const int from = kLoudOn + ms(200);
            if (firstMismatch(run, in, from, from + ms(20), kLookAhead + d, 1.0) < 0
                && firstMismatch(run, in, kLoudOn + kLookAhead + d, kLoudOn + kLookAhead + d + ms(20),
                                 kLookAhead + d, 1.0) < 0) {
                extra = d;
            }
        }
        QVERIFY(extra >= 0);
        qInfo("side-channel filter adds %d frames (%.2f ms)", extra, extra * 1000.0 / kRate);
    }

    // The gate changes nothing about when VOX opens and closes, and VOX
    // opens before the delayed speech reaches the transmitter.
    void voxDecidesAheadOfTheGatedAudio()
    {
        const std::vector<double> in = quietLoudQuiet();
        const Run off = runGate({DSPMode::USB, false, true}, in);
        const Run on = runGate({DSPMode::USB, true, true}, in);
        QCOMPARE(on.voxOn.size(), std::size_t(1));
        QCOMPARE(on.voxOff.size(), std::size_t(1));
        QCOMPARE(on.voxOn, off.voxOn);
        QCOMPARE(on.voxOff, off.voxOff);
        const int opened = on.voxOn.front() * kBlock;
        QVERIFY(opened >= kLoudOn);
        QVERIFY(opened < kLoudOn + kLookAhead);
        qInfo("VOX opens %.1f ms after speech starts, %.1f ms before it comes out of the gate",
              (opened - kLoudOn) * 1000.0 / kRate, (kLoudOn + kLookAhead - opened) * 1000.0 / kRate);
    }

    void pumpHandsOverTheGatedBlock_data()
    {
        QTest::addColumn<int>("mode");
        QTest::addColumn<bool>("tci");
        QTest::addColumn<bool>("radePath");
        QTest::addColumn<double>("level");
        const int usb = static_cast<int>(DSPMode::USB);
        const int digu = static_cast<int>(DSPMode::DIGU);
        QTest::newRow("microphone, USB") << usb << false << false << 0.002;
        QTest::newRow("microphone, DIGU") << digu << false << false << 0.02;
        QTest::newRow("TCI, USB") << usb << true << false << 0.002;
        QTest::newRow("TCI, DIGU") << digu << true << false << 0.02;
        QTest::newRow("RADE path") << usb << false << true << 0.02;
    }

    void pumpHandsOverTheGatedBlock()
    {
        QFETCH(int, mode);
        QFETCH(bool, tci);
        QFETCH(bool, radePath);
        QFETCH(double, level);
        WdspEngine engine;
        engine.m_initialized = true;
        TxChannel* const tx = engine.createTxChannel(WdspEngine::kTxChannelId, kBlock);
        QVERIFY(tx != nullptr);
        QuietRadioConnection connection;
        tx->setConnection(&connection);
        tx->setTxMode(static_cast<DSPMode>(mode));
        tx->setVoxAttackThreshold(kThreshold);
        tx->setDexpExpansionRatio(kExpansionDb);
        tx->setDexpRun(true);
        tx->setRunning(true);
        tx->setTciAudioActive(tci);
        TxWorkerThread worker;
        worker.setTxChannel(tx);
        if (radePath) {
            worker.setCurrentTxPath(TxWorkerThread::TxPath::Rade);
        }

        // A steady quiet level, longer than the look-ahead.
        const std::vector<float> mic(kBlock, tci ? 0.0f : 0.02f);
        const std::vector<float> stereo(2 * kBlock, 0.02f);
        const QByteArray fromTci(reinterpret_cast<const char*>(stereo.data()),
                                 static_cast<qsizetype>(stereo.size() * sizeof(float)));
        for (int b = 0; b < 2 * kLookAhead / kBlock; ++b) {
            if (tci) {
                tx->feedTxAudioFromTci(fromTci, kBlock, 2, kRate);
            }
            if (radePath) {
                worker.setRadeAudioBlock(QByteArray(reinterpret_cast<const char*>(stereo.data()),
                                                    kBlock * static_cast<int>(sizeof(float))));
            }
            worker.dispatchBlockForTest(mic.data());
        }
        const std::vector<double>& block = tx->inForTest();
        for (int i = 0; i < kBlock; ++i) {
            QVERIFY(std::fabs(block[static_cast<std::size_t>(2 * i)] - level) < 1e-8);
            QCOMPARE(block[static_cast<std::size_t>(2 * i + 1)], 0.0);
        }

        tx->setRunning(false);
        worker.setTxChannel(nullptr);
        tx->setConnection(nullptr);
        engine.destroyTxChannel(WdspEngine::kTxChannelId);
    }
#endif
};

QTEST_GUILESS_MAIN(TestDexpGateAudio)
#include "tst_dexp_gate_audio.moc"
