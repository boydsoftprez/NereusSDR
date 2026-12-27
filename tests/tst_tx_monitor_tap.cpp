// =================================================================
// tests/tst_tx_monitor_tap.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original test.
//
// The transmit monitor's audio (NereusTxMonitorBlock, behind
// TxChannel::sip1OutputReady), on a real WDSP transmit channel with no
// radio and no audio device. It is what MON plays and contact recordings
// keep:
//
//   - PureSignal: with a real correction running, the transmitted signal is
//     bent and the monitor is not.
//   - AM and FM: the audio itself, not the modulated signal.
//   - Pace: an unbroken tone at 96 kHz for each DSP block size and for both
//     transmit rates (48 kHz on Protocol 1, 192 kHz on Protocol 2).
//   - TUNE's tone is heard in every mode, and there is none off the air.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: original test for NereusSDR by J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/TxChannel.h"
#include "core/WdspEngine.h"
#include "core/wdsp_api.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>
#include <vector>

using namespace NereusSDR;

#ifdef HAVE_WDSP
extern "C" void pscc(int channel, int size, double* tx, double* rx);

namespace {

constexpr int kChannel = WdspEngine::kTxChannelId;
constexpr int kIn = 64;
constexpr int kMonitorFrames = 128;
constexpr int kMonitorRate = TxChannel::kTxMonitorSampleRateHz;
constexpr int kTxaUsb = 1;
constexpr int kTxaFm = 5;
constexpr int kTxaAm = 6;

double levelAt(const std::vector<float>& audio, size_t from, int rate, double hz)
{
    double c = 0.0;
    double s = 0.0;
    for (size_t i = from; i < audio.size(); ++i) {
        const double phase = 2.0 * std::numbers::pi * hz * double(i - from) / rate;
        c += audio[i] * std::cos(phase);
        s += audio[i] * std::sin(phase);
    }
    return 2.0 * std::hypot(c, s) / double(audio.size() - from);
}

// How much of the audio is not the tone at `hz`, as a share of the tone.
double impurity(const std::vector<float>& audio, size_t from, int rate, double hz)
{
    const double tone = levelAt(audio, from, rate, hz);
    double power = 0.0;
    for (size_t i = from; i < audio.size(); ++i) {
        power += double(audio[i]) * audio[i];
    }
    power /= double(audio.size() - from);
    return tone > 0.0 ? std::sqrt(std::max(0.0, power - tone * tone / 2.0) / (tone * tone / 2.0)) : 1.0e9;
}

class Rig {
public:
    Rig(std::unique_ptr<WdspEngine> engine, int outRate)
        : m_engine(std::move(engine)), m_outFrames(kIn * outRate / 48000)
    {
        tx = m_engine->createTxChannel(kChannel, kIn, WdspEngine::kTxDspBufferSize, 48000,
                                       WdspEngine::kTxDspSampleRate, outRate);
        TXASetSipMode(kChannel, 0);   // no display analyzer here
        SetTXALevelerSt(kChannel, 0);
    }
    ~Rig() { m_engine->destroyTxChannel(kChannel); }

    void key(int mode)
    {
        SetTXAMode(kChannel, mode);
        SetTXABandpassFreqs(kChannel, mode == kTxaUsb ? 100.0 : -2900.0, 2900.0);
        SetChannelState(kChannel, 1, 0);
    }

    // `blocks` mic blocks of the given tones; keeps the monitor and the I
    // leg of what is transmitted.
    void run(int blocks, double amplitude, std::initializer_list<double> tones)
    {
        std::vector<double> in(2 * kIn);
        std::vector<double> out(2 * size_t(m_outFrames));
        std::vector<float> block(kMonitorFrames);
        for (int b = 0; b < blocks; ++b) {
            for (int i = 0; i < kIn; ++i, ++m_at) {
                double v = 0.0;
                for (const double hz : tones) {
                    v += amplitude * std::sin(2.0 * std::numbers::pi * hz * double(m_at) / 48000.0);
                }
                in[size_t(2 * i)] = v;
            }
            int error = 0;
            fexchange0(kChannel, in.data(), out.data(), &error);
            std::fill(block.begin(), block.end(), 0.0f);
            got += NereusTxMonitorBlock(kChannel, block.data(), kMonitorFrames);
            monitor.insert(monitor.end(), block.begin(), block.end());
            for (int i = 0; i < m_outFrames; ++i) {
                sent.push_back(float(out[size_t(2 * i)]));
            }
        }
    }

    TxChannel* tx = nullptr;
    std::vector<float> monitor;
    std::vector<float> sent;
    int got = 0;

private:
    std::unique_ptr<WdspEngine> m_engine;
    int m_outFrames;
    qint64 m_at = 0;
};

// One calibration's worth of a power amplifier that squashes loud peaks and
// turns their phase: 16 levels of 256 samples, as CALCC collects them.
struct Amplifier {
    std::vector<double> tx = std::vector<double>(8192);
    std::vector<double> rx = std::vector<double>(8192);
    Amplifier()
    {
        for (int n = 0; n < 4096; ++n) {
            const double a = std::max(0.04, (n + 0.5) / 4096.0);
            const double gain = 0.6 * (1.0 - 0.3 * a * a);
            tx[size_t(2 * n)] = a;
            rx[size_t(2 * n)] = a * gain * std::cos(0.4 * a * a);
            rx[size_t(2 * n + 1)] = a * gain * std::sin(0.4 * a * a);
        }
    }
};

}  // namespace
#endif

class TestTxMonitorTap : public QObject {
    Q_OBJECT

private:
    static std::unique_ptr<WdspEngine> ready()
    {
        auto engine = std::make_unique<WdspEngine>();
        engine->m_initialized = true;   // friend access (NEREUS_BUILD_TESTS)
        return engine;
    }

private slots:
    void initTestCase() { AppSettings::instance().clear(); }
#ifndef HAVE_WDSP
    void needsWdsp() { QSKIP("needs WDSP"); }
#else
    void pureSignalStaysOut()
    {
        Rig rig(ready(), 192000);
        QVERIFY(rig.tx != nullptr);
        rig.key(kTxaUsb);
        rig.run(750, 0.4, {700.0, 1900.0});

        rig.tx->setPSHWPeak(1.0);
        rig.tx->setPSMoxDelay(0.0);
        rig.tx->setPSLoopDelay(0.0);
        rig.tx->setPSTXDelay(0.0);
        rig.tx->setPSRunCal(1);
        rig.tx->setPSMox(true);
        rig.tx->setPSControl(1, 0, 1, 0);
        Amplifier amplifier;
        for (int i = 0; i < 7; ++i) {
            ::pscc(kChannel, 4096, amplifier.tx.data(), amplifier.rx.data());
        }
        int run = 0;
        int busy = 0;
        QTRY_VERIFY2(GetPSCorrectionState(kChannel, &run, &busy) != 0 && run != 0,
                     "the PureSignal correction never started");
        rig.run(750, 0.4, {700.0, 1900.0});   // its fade in
        rig.monitor.clear();
        rig.sent.clear();
        rig.run(1500, 0.4, {700.0, 1900.0});

        // 2 x 1900 - 700: only distortion makes it.
        const double tone = levelAt(rig.monitor, 0, kMonitorRate, 1900.0);
        const double bent = levelAt(rig.sent, 0, 192000, 3100.0);
        const double heard = levelAt(rig.monitor, 0, kMonitorRate, 3100.0);
        qInfo() << "tone" << tone << "distortion sent" << bent << "in the monitor" << heard;
        QVERIFY(tone > 0.1);
        QVERIFY2(bent > 0.01 * tone, qPrintable(QString::number(bent)));
        QVERIFY2(heard < 0.05 * bent, qPrintable(QString::number(heard)));
    }

    void theToneIsUnbrokenInEveryMode_data()
    {
        QTest::addColumn<int>("mode");
        QTest::addColumn<int>("outRate");
        QTest::addColumn<int>("dspBlock");
        for (const int outRate : {48000, 192000}) {
            for (const int dspBlock : {64, 2048}) {
                QTest::addRow("USB %d %d", outRate, dspBlock) << kTxaUsb << outRate << dspBlock;
            }
        }
        QTest::newRow("AM") << kTxaAm << 192000 << 2048;
        QTest::newRow("FM") << kTxaFm << 192000 << 2048;
    }

    void theToneIsUnbrokenInEveryMode()
    {
        QFETCH(int, mode);
        QFETCH(int, outRate);
        QFETCH(int, dspBlock);
        Rig rig(ready(), outRate);
        QVERIFY(rig.tx != nullptr);
        SetDSPBuffsize(kChannel, dspBlock);
        rig.key(mode);
        rig.run(2250, 0.2, {1000.0});
        QCOMPARE(rig.got, 2250);
        const size_t settled = rig.monitor.size() - size_t(kMonitorRate);   // the last second
        const double tone = levelAt(rig.monitor, settled, kMonitorRate, 1000.0);
        const double rest = impurity(rig.monitor, settled, kMonitorRate, 1000.0);
        qInfo() << "tone" << tone << "everything else" << rest;
        QVERIFY(tone > 0.05);
        QVERIFY2(rest < 0.01, qPrintable(QString::number(rest)));
    }

    void tuneIsHeardAndSilenceFollowsTheUnkey()
    {
        Rig rig(ready(), 192000);
        QVERIFY(rig.tx != nullptr);
        SetTXAPostGenMode(kChannel, 0);
        SetTXAPostGenToneFreq(kChannel, 600.0);
        SetTXAPostGenToneMag(kChannel, 0.5);
        SetTXAPostGenRun(kChannel, 1);
        rig.key(kTxaAm);
        rig.run(1500, 0.0, {});
        QVERIFY(levelAt(rig.monitor, rig.monitor.size() - size_t(kMonitorRate), kMonitorRate, 600.0) > 0.4);

        // The drain ends the monitor with it: no block repeats after it.
        SetChannelState(kChannel, 0, 0);
        rig.run(300, 0.0, {});
        rig.monitor.clear();
        rig.got = 0;
        rig.run(20, 0.0, {});
        QCOMPARE(rig.got, 0);
        QVERIFY(std::all_of(rig.monitor.cbegin(), rig.monitor.cend(), [](float v) { return v == 0.0f; }));
    }
#endif
};

QTEST_GUILESS_MAIN(TestTxMonitorTap)
#include "tst_tx_monitor_tap.moc"
