// no-port-check: NereusSDR-original unit-test file.
// =================================================================
// tests/tst_voice_vocoder_selftests.cpp  (NereusSDR)
// =================================================================
//
// R-DV-02: the checks the author of NORA, PACE and MONDRIAN ships with them,
// run on the libraries as NereusSDR builds them.
//
//   NORA V2, MONDRIAN: the author's own test programs, unchanged
//     (data/voice/*/test_*.c), built with `main` under another name.
//   PACE V1: the `check` step of its c/Makefile [@1564ab7]. It writes
//     speech.wav as an over with the callsign W1AW through 16-bit audio,
//     receives it, and looks for "heard W1AW". Done here through the same
//     library calls as its command line program.
//
// And what the receivers are to ride out, on a signal the library makes:
//   MONDRIAN (2027-01-01): a steady carrier on top of the signal.
//   PACE V1 (1.0.4): a few ms of the radio's audio lost in the middle of an over.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - Written by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
//   2027-01-01 - PACE V1 with lost audio, MONDRIAN with a carrier. J.J.
//                 Boyd (KG4VCF), with AI-assisted implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest>

#include "core/ModelPaths.h"
#include "voice/VoiceWav.h"

#include "mondrian.h"
#include "pace.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <numbers>

extern "C" int nora2_selftest_main(int argc, char** argv);
extern "C" int mondrian_selftest_main(int argc, char** argv);

using namespace NereusSDR;

namespace {

using SelfTest = int (*)(int, char**);

int run(SelfTest test, const QString& model, const char* data)
{
    QByteArray program("selftest");
    QByteArray modelPath = ModelPaths::fopenPath(model);
    QByteArray dataPath(data);
    char* argv[] = {program.data(), modelPath.data(), dataPath.data(), nullptr};
    const int result = test(3, argv);
    std::fflush(stdout);
    return result;
}

constexpr int kSpeechRate = 16000;
constexpr int kAirRate = 8000;
constexpr int kSpeechStep = 1920;  // 120 ms
constexpr int kAirStep = 960;      // 120 ms

// The first `seconds` of the test speech, in whole steps of 120 ms.
std::vector<float> someSpeech(double seconds)
{
    std::vector<float> speech =
        voicetest::readWav(NEREUS_VOICE_TEST_DATA "/pace/speech.wav", kSpeechRate);
    const size_t wanted = size_t(seconds * kSpeechRate) / kSpeechStep * kSpeechStep;
    if (speech.size() < wanted) {
        return {};
    }
    speech.resize(wanted);
    return speech;
}

} // namespace

class TestVoiceVocoderSelftests : public QObject {
    Q_OBJECT

private slots:
    void nora2()
    {
        QCOMPARE(run(&nora2_selftest_main, ModelPaths::nora2Bin(),
                     NEREUS_VOICE_TEST_DATA "/nora/testdata"), 0);
    }

    void mondrian()
    {
        QCOMPARE(run(&mondrian_selftest_main, ModelPaths::mondrianBin(),
                     NEREUS_VOICE_TEST_DATA "/mondrian/testdata"), 0);
    }

    void mondrianLite()
    {
        QCOMPARE(run(&mondrian_selftest_main, ModelPaths::mondrianLiteBin(),
                     NEREUS_VOICE_TEST_DATA "/mondrian/testdata_lite"), 0);
    }

    // A carrier with four times the power of the whole signal: the receiver of
    // 2026-12-26 finds no signal under it.
    void mondrianWithCarrier()
    {
        const std::vector<float> speech = someSpeech(8.0);
        QVERIFY(!speech.empty());
        const QByteArray model = ModelPaths::fopenPath(ModelPaths::mondrianBin());
        using Modem = std::unique_ptr<mondrian_t, void (*)(mondrian_t*)>;
        const Modem sender(mondrian_open(model.constData()), &mondrian_close);
        QVERIFY(sender != nullptr);
        QCOMPARE(mondrian_tx_set_id(sender.get(), "W1AW", ""), 0);
        mondrian_tx_reset(sender.get());

        std::vector<float> air(kAirRate / 2, 0.0f);
        std::vector<float> piece(std::max(kSpeechStep / 2 + 1024, 2048));
        for (size_t i = 0; i < speech.size(); i += kSpeechStep) {
            const int got = mondrian_tx(sender.get(), speech.data() + i, kSpeechStep, piece.data());
            air.insert(air.end(), piece.begin(), piece.begin() + got);
        }
        const int last = mondrian_tx_end(sender.get(), piece.data());
        air.insert(air.end(), piece.begin(), piece.begin() + last);

        double power = 0.0;
        for (const float v : air) {
            power += double(v) * double(v);
        }
        power /= double(air.size() - size_t(kAirRate / 2));
        const double peak = 2.0 * std::sqrt(2.0 * power);
        constexpr double kCarrierHz = 1000.0;
        for (size_t i = 0; i < air.size(); ++i) {
            air[i] += float(peak * std::cos(2.0 * std::numbers::pi * kCarrierHz * double(i) / kAirRate));
        }

        const Modem receiver(mondrian_open(model.constData()), &mondrian_close);
        QVERIFY(receiver != nullptr);
        mondrian_rx_reset(receiver.get());
        std::vector<float> out(MONDRIAN_RX_MAX_OUT(kAirStep));
        // The receiver may know of the end half a second before the last sample.
        const size_t end = air.size() - size_t(kAirRate / 2);
        bool locked = false;
        mondrian_status_t status{};
        for (size_t i = 0; i + kAirStep <= end; i += kAirStep) {
            mondrian_rx(receiver.get(), air.data() + i, kAirStep, out.data());
            mondrian_rx_status(receiver.get(), &status);
            locked = locked || status.sync;
            if (locked) {
                QVERIFY2(status.sync, qPrintable(QStringLiteral("lock lost at %1 s")
                    .arg(double(i) / kAirRate)));
            }
        }
        QVERIFY2(locked, "no lock under the carrier");
        QCOMPARE(QString::fromLatin1(status.callsign), QStringLiteral("W1AW"));
    }

    void pace()
    {
        std::vector<float> speech = voicetest::readWav(NEREUS_VOICE_TEST_DATA "/pace/speech.wav", 16000);
        QVERIFY(!speech.empty());
        const size_t spoken = speech.size();
        speech.resize(spoken + PACE_SPEECH, 0.0f);

        const QByteArray model = ModelPaths::fopenPath(ModelPaths::paceBin());
        using Modem = std::unique_ptr<pace_modem, void (*)(pace_modem*)>;
        const char* why = "";
        const Modem sender(pace_modem_open(model.constData(), &why), &pace_modem_close);
        QVERIFY2(sender != nullptr, why);
        QVERIFY(pace_modem_set_id(sender.get(), "W1AW", "") & 1);

        std::vector<float> air;
        float step[PACE_AIR];
        int busy = 1;
        for (size_t i = 0; busy || i < spoken; i += PACE_SPEECH) {
            const bool key = i < spoken;
            busy = pace_modem_tx(sender.get(), key, key ? speech.data() + i : nullptr, step);
            for (const float v : step) {
                // To 16 bits and back, as through the WAV file.
                const float scaled = std::clamp(v * 32767.0f, -32768.0f, 32767.0f);
                air.push_back(std::round(scaled) / 32768.0f);
            }
            QVERIFY2(air.size() < 8000 * 60, "the over does not end");
        }

        const Modem receiver(pace_modem_open(model.constData(), &why), &pace_modem_close);
        QVERIFY2(receiver != nullptr, why);
        std::vector<float> out(PACE_HEARD);
        size_t samples = 0;
        double energy = 0.0;
        QStringList heard;
        for (size_t i = 0; i + PACE_AIR <= air.size(); i += PACE_AIR) {
            const int got = pace_modem_rx(receiver.get(), air.data() + i, out.data());
            samples += size_t(got);
            for (int k = 0; k < got; ++k) {
                energy += double(out[size_t(k)]) * double(out[size_t(k)]);
            }
            pace_event event;
            while (pace_modem_event(receiver.get(), &event)) {
                heard << QString::fromLatin1(event.call);
            }
        }
        QVERIFY(!heard.isEmpty());
        heard.removeDuplicates();
        QCOMPARE(heard, QStringList{QStringLiteral("W1AW")});
        QVERIFY2(samples > spoken * 9 / 10, qPrintable(QString::number(samples)));
        QVERIFY2(std::sqrt(energy / double(samples)) > 0.01, "the decoded voice is silent");
    }

    // 8 ms of audio lost: 1.0.3 lets go of this over about 3 s later.
    void paceWithLostAudio()
    {
        const std::vector<float> speech = someSpeech(12.0);
        QVERIFY(!speech.empty());
        const QByteArray model = ModelPaths::fopenPath(ModelPaths::paceBin());
        using Modem = std::unique_ptr<pace_t, void (*)(pace_t*)>;
        const Modem sender(pace_open(model.constData()), &pace_close);
        QVERIFY(sender != nullptr);
        QCOMPARE(pace_tx_set_id(sender.get(), "W1AW", ""), 0);
        pace_tx_reset(sender.get());

        std::vector<float> air(kAirRate / 2, 0.0f);
        std::vector<float> piece(PACE_TX_MAX_OUT(kSpeechStep));
        for (size_t i = 0; i < speech.size(); i += kSpeechStep) {
            const int got = pace_tx(sender.get(), speech.data() + i, kSpeechStep, piece.data());
            air.insert(air.end(), piece.begin(), piece.begin() + got);
        }
        piece.resize(PACE_TX_END_MAX_OUT);
        const int last = pace_tx_end(sender.get(), piece.data());
        air.insert(air.end(), piece.begin(), piece.begin() + last);
        constexpr int kLost = 8 * kAirRate / 1000;
        const size_t lostAt = air.size() / 2;
        air.erase(air.begin() + qsizetype(lostAt), air.begin() + qsizetype(lostAt) + kLost);

        const Modem receiver(pace_open(model.constData()), &pace_close);
        QVERIFY(receiver != nullptr);
        pace_rx_reset(receiver.get());
        std::vector<float> out(PACE_RX_MAX_OUT(kAirStep));
        // The receiver may know of the end half a second before the last sample.
        const size_t end = air.size() - size_t(kAirRate / 2);
        bool locked = false;
        size_t silentSteps = 0;
        pace_status_t status{};
        for (size_t i = 0; i + kAirStep <= end; i += kAirStep) {
            const int got = pace_rx(receiver.get(), air.data() + i, kAirStep, out.data());
            pace_rx_status(receiver.get(), &status);
            locked = locked || status.sync;
            if (locked) {
                QVERIFY2(status.sync, qPrintable(QStringLiteral("lock lost at %1 s, audio lost at %2 s")
                    .arg(double(i) / kAirRate).arg(double(lostAt) / kAirRate)));
            }
            if (i > lostAt) {
                double energy = 0.0;
                for (int k = 0; k < got; ++k) {
                    energy += double(out[size_t(k)]) * double(out[size_t(k)]);
                }
                silentSteps = got > 0 && energy > 0.0 ? 0 : silentSteps + 1;
                QVERIFY2(silentSteps < 3, "the voice stops after the lost audio");
            }
        }
        QVERIFY(locked);
        QCOMPARE(QString::fromLatin1(status.callsign), QStringLiteral("W1AW"));
    }
};

QTEST_GUILESS_MAIN(TestVoiceVocoderSelftests)
#include "tst_voice_vocoder_selftests.moc"
