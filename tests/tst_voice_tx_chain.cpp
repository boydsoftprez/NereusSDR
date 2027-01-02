// no-port-check: NereusSDR-original test. The leveler copied here is
// NereusSDR's own, from src/core/TxWorkerThread.cpp.
// =================================================================
// tests/tst_voice_tx_chain.cpp  (NereusSDR)
// =================================================================
//
// R-DV-08: the voice ahead of a digital voice encoder. Microphone gain, EQ
// and leveler in that order; a muted microphone is silence at once; the EQ
// has the transmitter's own response; the leveler is TxWorkerThread's; an EQ
// change while audio runs leaves no gap and no bad sample; the levels read
// as WDSP's meters do. No radio, nothing keyed.
//
// Modification history (NereusSDR):
//   2026-12-31  J.J. Boyd / KG4VCF  Created. AI-assisted via Anthropic
//                                    Claude Code.
// =================================================================
#include <QtTest>
#include <QFile>
#include <QRegularExpression>
#include <QTemporaryDir>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <numbers>
#include <thread>
#include <vector>

#include "core/TxChannel.h"
#include "core/WdspEngine.h"
#include "core/dsp/VoiceTxChain.h"
#include "core/wdsp_api.h"

using namespace NereusSDR;

namespace {

constexpr int kBlock = 64;
constexpr int kRate = 48000;
constexpr int kChannel = 1;
constexpr int kTransmitterNc = 16384;  // third_party/wdsp/src/TXA.c create_eqp
constexpr std::array<double, 5> kTones{200.0, 500.0, 1000.0, 2000.0, 3000.0};

struct Profile {
    std::vector<double> f;
    std::vector<double> g;
    std::vector<double> q;
};

Profile tenBand()
{
    return {{0, 32, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000},
            {2, -12, -9, -6, -3, 3, 6, -4, 8, -10, -10},
            {}};
}

Profile parametric()
{
    return {{0, 100, 450, 1100, 2100, 3200}, {1, -6, 8, -7, 9, -3}, {0, 4, 3, 2, 5, 4}};
}

// `blocks` blocks of tones, each from phase 0.
std::vector<float> tones(int blocks, double amplitude, const std::vector<double>& hz)
{
    std::vector<float> out(static_cast<std::size_t>(blocks * kBlock));
    for (std::size_t i = 0; i < out.size(); ++i) {
        double v = 0.0;
        for (const double f : hz) {
            v += amplitude * std::sin(2.0 * std::numbers::pi * f * double(i) / kRate);
        }
        out[i] = float(v);
    }
    return out;
}

// Amplitude of `hz` in the last second.
double toneAmplitude(const std::vector<float>& audio, double hz)
{
    const std::size_t from = audio.size() - kRate;
    double c = 0.0;
    double s = 0.0;
    for (std::size_t i = from; i < audio.size(); ++i) {
        const double phase = 2.0 * std::numbers::pi * hz * double(i - from) / kRate;
        c += audio[i] * std::cos(phase);
        s += audio[i] * std::sin(phase);
    }
    return 2.0 * std::hypot(c, s) / kRate;
}

double db(double ratio) { return 20.0 * std::log10(std::max(ratio, 1e-30)); }

void run(VoiceTxChain& chain, std::vector<float>& audio)
{
    for (std::size_t at = 0; at + kBlock <= audio.size(); at += kBlock) {
        chain.process(audio.data() + at, kBlock);
    }
}

bool allFinite(const std::vector<float>& audio)
{
    return std::all_of(audio.begin(), audio.end(), [](float v) { return std::isfinite(v); });
}

void apply(VoiceTxChain& chain, const Profile& p) { chain.setEqProfile(p.f, p.g, p.q); }

// TxWorkerThread.cpp's leveler (dispatchOneBlock, the RADE path) as it was
// when VoiceTxChain took it over.
struct TodaysLeveler {
    int maxGdb;
    int decayMs;
    float env = 0.0f;
    void process(float* mic)
    {
        constexpr float kTargetPeak = 0.3548f;  // -9 dBFS
        const float blockTimeMs = 1000.0f * kBlock / 48000.0f;  // ~1.33 ms
        const float release =
            std::exp(-blockTimeMs / std::max(1.0f, static_cast<float>(decayMs)));
        float blockPeak = 0.0f;
        for (int i = 0; i < kBlock; ++i) {
            const float a = std::abs(mic[i]);
            if (a > blockPeak) { blockPeak = a; }
        }
        if (blockPeak > env) {
            env = blockPeak;  // instant attack
        } else {
            env = env * release + blockPeak * (1.0f - release);
        }
        if (env > 1e-5f) {
            const float maxGainLin = std::pow(10.0f, maxGdb / 20.0f);
            const float desiredGain = kTargetPeak / env;
            const float clampedGain = std::min(desiredGain, maxGainLin);
            if (std::abs(clampedGain - 1.0f) > 1e-4f) {
                for (int i = 0; i < kBlock; ++i) { mic[i] *= clampedGain; }
            }
        }
    }
};

// Two seconds of a real voice, its samples taken as 48 kHz.
std::vector<float> storedSpeech()
{
    QFile file(QStringLiteral(NEREUS_SOURCE_DIR "/third_party/rade/voice.wav"));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray bytes = file.readAll();
    constexpr qsizetype kStart = 44 + 2 * 48000;
    std::vector<float> out(2 * kRate);
    if (bytes.size() < kStart + qsizetype(2 * out.size())) {
        return {};
    }
    for (std::size_t i = 0; i < out.size(); ++i) {
        std::int16_t v = 0;
        std::memcpy(&v, bytes.constData() + kStart + qsizetype(2 * i), sizeof v);
        out[i] = float(v) / 32768.0f;
    }
    return out;
}

}  // namespace

class TestVoiceTxChain : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        QVERIFY(m_directory.isValid());
        m_engine = std::make_unique<WdspEngine>();
        m_engine->setSynchronousInitForTest(true);
        QVERIFY(m_engine->initialize(m_directory.path() + QLatin1Char('/')));
    }

    void gainAlone()
    {
        VoiceTxChain chain(kBlock, kRate);
        chain.setLevelerOn(false);
        chain.setMicGain(2.0);
        std::vector<float> audio = tones(1500, 0.1, {1000.0});  // -20 dBFS
        run(chain, audio);
        const double level = db(toneAmplitude(audio, 1000.0));
        QVERIFY2(std::abs(level + 14.0) <= 0.1, qPrintable(QString::number(level)));
    }

    // The EQ lifts 1 kHz by far more than the leveler lets through, and the
    // microphone gain is ahead of both, as the level after each stage shows.
    void gainThenEqThenLeveler()
    {
        VoiceTxChain chain(kBlock, kRate);
        chain.setLevelerMaxGainDb(15.0);
        chain.setMicGain(2.0);
        chain.setEqProfile({0, 100, 1000, 8000}, {20, 0, 0, 0}, {});
        chain.setEqRunning(true);
        std::vector<float> audio = tones(1500, 0.1, {1000.0});
        run(chain, audio);
        const VoiceTxLevels levels = chain.levels();
        QVERIFY2(std::abs(levels.micPeakDb + 14.0) <= 0.1, qPrintable(QString::number(levels.micPeakDb)));
        QVERIFY2(std::abs(levels.eqPeakDb - 6.0) <= 0.2, qPrintable(QString::number(levels.eqPeakDb)));
        QVERIFY2(std::abs(levels.levelerPeakDb + 9.0) <= 0.2,
                 qPrintable(QString::number(levels.levelerPeakDb)));
        QVERIFY2(std::abs(levels.levelerGainDb + 15.0) <= 0.2,
                 qPrintable(QString::number(levels.levelerGainDb)));
        QVERIFY(std::abs(db(toneAmplitude(audio, 1000.0)) + 9.0) <= 0.2);
    }

    void muteIsSilentInTheNextBlock_data()
    {
        QTest::addColumn<bool>("minimumPhase");
        QTest::newRow("minimum phase") << true;
        QTest::newRow("linear phase") << false;
    }

    void muteIsSilentInTheNextBlock()
    {
        QFETCH(bool, minimumPhase);
        VoiceTxChain chain(kBlock, kRate);
        chain.setEqMp(minimumPhase);
        apply(chain, tenBand());
        chain.setEqRunning(true);
        std::vector<float> audio = tones(300, 0.3, {300.0, 1000.0});
        run(chain, audio);
        QVERIFY(std::any_of(audio.end() - kBlock, audio.end(), [](float v) { return v != 0.0f; }));

        chain.setMicGain(0.0);
        std::vector<float> muted = tones(20, 0.3, {300.0, 1000.0});
        run(chain, muted);
        QVERIFY(std::all_of(muted.begin(), muted.end(), [](float v) { return v == 0.0f; }));

        // And nothing said before the mute comes out after it.
        chain.setMicGain(1.0);
        std::vector<float> after(300 * kBlock, 0.0f);
        run(chain, after);
        QVERIFY(std::all_of(after.begin(), after.end(), [](float v) { return v == 0.0f; }));
    }

    void eqMatchesTheTransmitter_data()
    {
        QTest::addColumn<bool>("withQ");
        QTest::newRow("ten bands") << false;
        QTest::newRow("parametric with Q") << true;
    }

    void eqMatchesTheTransmitter()
    {
        QFETCH(bool, withQ);
        Profile profile = withQ ? parametric() : tenBand();
        const std::vector<double> all(kTones.begin(), kTones.end());

        TxChannel* tx = m_engine->createTxChannel(kChannel, kBlock, WdspEngine::kTxDspBufferSize,
                                                  kRate, WdspEngine::kTxDspSampleRate, kRate);
        QVERIFY(tx != nullptr);
        const auto closeTx = qScopeGuard([this] { m_engine->destroyTxChannel(kChannel); });
        TXASetSipMode(kChannel, 0);  // no display analyzer here
        SetTXALevelerSt(kChannel, 0);
        SetTXAMode(kChannel, 1);     // USB
        SetTXABandpassFreqs(kChannel, 50.0, 5000.0);
        SetTXAEQProfile(kChannel, int(profile.f.size()) - 1, profile.f.data(), profile.g.data(),
                        withQ ? profile.q.data() : nullptr);
        SetChannelState(kChannel, 1, 0);
        const auto transmit = [&all] {
            const std::vector<float> in = tones(1500, 0.01, all);
            std::vector<float> sent;
            std::vector<double> iq(2 * kBlock);
            std::vector<double> out(2 * kBlock);
            for (std::size_t at = 0; at < in.size(); at += kBlock) {
                for (std::size_t i = 0; i < kBlock; ++i) {
                    iq[2 * i] = in[at + i];
                    iq[2 * i + 1] = 0.0;
                }
                int error = 0;
                fexchange0(kChannel, iq.data(), out.data(), &error);
                for (std::size_t i = 0; i < kBlock; ++i) { sent.push_back(float(out[2 * i])); }
            }
            return sent;
        };
        SetTXAEQRun(kChannel, 0);
        const std::vector<float> txFlat = transmit();
        SetTXAEQRun(kChannel, 1);
        const std::vector<float> txEq = transmit();

        VoiceTxChain chain(kBlock, kRate);
        chain.setLevelerOn(false);
        chain.setEqNc(kTransmitterNc);
        apply(chain, profile);
        chain.setEqRunning(true);
        std::vector<float> voice = tones(1500, 0.01, all);
        run(chain, voice);

        double lowest = 1e9;
        double highest = -1e9;
        for (const double hz : kTones) {
            const double theirs = db(toneAmplitude(txEq, hz) / toneAmplitude(txFlat, hz));
            const double ours = db(toneAmplitude(voice, hz) / 0.01);
            qInfo() << hz << "Hz: transmitter" << theirs << "dB, voice" << ours << "dB";
            QVERIFY2(std::abs(theirs - ours) <= 0.5,
                     qPrintable(QStringLiteral("%1 Hz: %2 against %3").arg(hz).arg(ours).arg(theirs)));
            lowest = std::min(lowest, ours);
            highest = std::max(highest, ours);
        }
        QVERIFY(highest - lowest > 3.0);  // a curve, not two flat EQs
    }

    void levelerIsTodays_data()
    {
        QTest::addColumn<int>("maxGainDb");
        QTest::addColumn<int>("decayMs");
        QTest::newRow("6 dB, 300 ms") << 6 << 300;
        QTest::newRow("15 dB, 100 ms") << 15 << 100;
    }

    void levelerIsTodays()
    {
        QFETCH(int, maxGainDb);
        QFETCH(int, decayMs);
        const std::vector<float> speech = storedSpeech();
        QCOMPARE(speech.size(), std::size_t(2 * kRate));
        std::vector<float> expected = speech;
        TodaysLeveler today{maxGainDb, decayMs};
        for (std::size_t at = 0; at < expected.size(); at += kBlock) {
            today.process(expected.data() + at);
        }
        QVERIFY(expected != speech);

        VoiceTxChain chain(kBlock, kRate);
        chain.setLevelerOn(true);
        chain.setLevelerMaxGainDb(maxGainDb);
        chain.setLevelerDecayMs(decayMs);
        std::vector<float> actual = speech;
        run(chain, actual);
        QVERIFY(actual == expected);
    }

    // A profile changed in mid-word: the old curve goes on, sample for
    // sample, until the new filter is full, and then the new curve is there.
    void anEqChangeLeavesNoGap()
    {
        VoiceTxChain changed(kBlock, kRate);
        VoiceTxChain before(kBlock, kRate);
        VoiceTxChain after(kBlock, kRate);
        for (VoiceTxChain* chain : {&changed, &before, &after}) {
            chain->setLevelerOn(false);
            chain->setEqMp(false);  // the longest delay, the widest gap
            apply(*chain, chain == &after ? parametric() : tenBand());
            chain->setEqRunning(true);
        }
        std::vector<float> a = tones(750, 0.1, {500.0, 1000.0});
        std::vector<float> b = a;
        std::vector<float> c = a;
        const auto part = [](VoiceTxChain& chain, std::vector<float>& audio, int from, int to) {
            for (int i = from; i < to; ++i) { chain.process(audio.data() + i * kBlock, kBlock); }
        };
        part(changed, a, 0, 300);
        apply(changed, parametric());
        part(changed, a, 300, 750);
        run(before, b);
        run(after, c);
        QVERIFY(allFinite(a));
        constexpr int kFull = 8192 / kBlock;  // half of the transmitter's 16384
        const auto at = [](std::vector<float>& audio, int block) {
            return audio.begin() + block * kBlock;
        };
        QVERIFY(std::equal(a.begin(), at(a, 300 + kFull), b.begin()));
        float worst = 0.0f;
        for (std::size_t i = std::size_t((300 + kFull) * kBlock); i < a.size(); ++i) {
            worst = std::max(worst, std::abs(a[i] - c[i]));
        }
        QVERIFY2(worst < 1e-6f, qPrintable(QString::number(worst)));
    }

    // The worker keeps its blocks going while another thread changes the EQ
    // in every way there is.
    void eqChangesWhileAudioRuns()
    {
        VoiceTxChain chain(kBlock, kRate);
        apply(chain, tenBand());
        chain.setEqRunning(true);
        std::atomic<bool> stop{false};
        std::atomic<bool> clean{true};
        std::atomic<int> blocks{0};
        std::thread worker([&] {
            const std::vector<float> voice = tones(kRate / kBlock, 0.2, {300.0, 1000.0});
            std::vector<float> block(kBlock);
            for (std::size_t at = 0; !stop.load(); at = (at + kBlock) % voice.size()) {
                std::copy_n(voice.begin() + std::ptrdiff_t(at), kBlock, block.begin());
                chain.process(block.data(), kBlock);
                if (!allFinite(block)) { clean = false; }
                ++blocks;
            }
        });
        for (int i = 0; i < 12; ++i) {
            apply(chain, i % 2 ? tenBand() : parametric());
            chain.setEqWintype(i % 3);
            chain.setEqNc(i % 2 ? 16384 : 4096);
            chain.setEqMp(i % 4 != 0);
            chain.setEqCtfmode(i % 2);
        }
        const int seen = blocks.load();
        const bool wentOn = QTest::qWaitFor([&] { return blocks.load() > seen + 300; }, 30000);
        stop = true;
        worker.join();
        QVERIFY(wentOn);
        QVERIFY(clean);
    }

    void invalidProfilesAreIgnoredAndLogged()
    {
        VoiceTxChain chain(kBlock, kRate);
        VoiceTxChain untouched(kBlock, kRate);
        for (VoiceTxChain* c : {&chain, &untouched}) {
            apply(*c, tenBand());
            c->setEqRunning(true);
        }
        const QRegularExpression sizes(QStringLiteral("setEqProfile: sizes"));
        const QRegularExpression finite(QStringLiteral("setEqProfile: a value is not finite"));
        QTest::ignoreMessage(QtWarningMsg, sizes);
        chain.setEqProfile({0, 100, 200}, {0, 1}, {});
        QTest::ignoreMessage(QtWarningMsg, sizes);
        chain.setEqProfile({0, 100, 200}, {0, 1, 2}, {0, 1});
        QTest::ignoreMessage(QtWarningMsg, sizes);
        chain.setEqProfile({0, 100}, {0, 1}, {});
        QTest::ignoreMessage(QtWarningMsg, finite);
        chain.setEqProfile({0, 100, 200}, {0, 1, std::numeric_limits<double>::quiet_NaN()}, {});
        std::vector<float> a = tones(200, 0.1, {1000.0});
        std::vector<float> b = a;
        run(chain, a);
        run(untouched, b);
        QVERIFY(a == b);
    }

    // The meaning and the 100 ms time constants of WDSP's transmit meters.
    void levelsReadAsWdspMetersDo()
    {
        VoiceTxChain chain(kBlock, kRate);
        chain.setLevelerOn(false);
        QCOMPARE(chain.levels().micPeakDb, -400.0);

        std::vector<float> audio = tones(1500, 0.1, {1000.0});
        run(chain, audio);
        VoiceTxLevels levels = chain.levels();
        // A steady tone: the peak is the top of the wave and the average its
        // mean power, 3 dB under it.
        QVERIFY2(std::abs(levels.micPeakDb + 20.0) <= 0.1, qPrintable(QString::number(levels.micPeakDb)));
        QVERIFY2(std::abs(levels.micAvgDb + 23.0) <= 0.1, qPrintable(QString::number(levels.micAvgDb)));
        QCOMPARE(levels.eqPeakDb, -400.0);
        QCOMPARE(levels.eqAvgDb, -400.0);
        QCOMPARE(levels.levelerPeakDb, -400.0);
        QCOMPARE(levels.levelerAvgDb, -400.0);
        QCOMPARE(levels.levelerGainDb, 0.0);

        // 0.1 s of silence, one time constant: both fall by a factor of e in
        // power, 4.34 dB.
        const VoiceTxLevels steady = levels;
        std::vector<float> silence(75 * kBlock, 0.0f);
        run(chain, silence);
        levels = chain.levels();
        QVERIFY(std::abs(steady.micPeakDb - levels.micPeakDb - 4.343) <= 0.1);
        QVERIFY(std::abs(steady.micAvgDb - levels.micAvgDb - 4.343) <= 0.01);

        chain.reset();
        QCOMPARE(chain.levels().micPeakDb, -400.0);
        QCOMPARE(chain.levels().micAvgDb, -400.0);
    }

    void resetStartsAnOverClean()
    {
        VoiceTxChain chain(kBlock, kRate);
        VoiceTxChain fresh(kBlock, kRate);
        for (VoiceTxChain* c : {&chain, &fresh}) {
            apply(*c, tenBand());
            c->setEqRunning(true);
        }
        std::vector<float> lastOver = tones(300, 0.5, {700.0});
        run(chain, lastOver);
        chain.reset();
        std::vector<float> a = tones(300, 0.02, {1000.0});
        std::vector<float> b = a;
        run(chain, a);
        run(fresh, b);
        QVERIFY(a == b);
    }

    void cleanupTestCase() { m_engine.reset(); }

private:
    QTemporaryDir m_directory;
    std::unique_ptr<WdspEngine> m_engine;
};

QTEST_GUILESS_MAIN(TestVoiceTxChain)
#include "tst_voice_tx_chain.moc"
