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
//   PACE V1: the `check` step of its c/Makefile [@d779651]. It writes
//     speech.wav as an over with the callsign W1AW through 16-bit audio,
//     receives it, and looks for "heard W1AW". Done here through the same
//     library calls as its command line program.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - Written by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest>

#include "core/ModelPaths.h"
#include "voice/VoiceWav.h"

#include "pace.h"

#include <algorithm>
#include <cmath>
#include <memory>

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
};

QTEST_GUILESS_MAIN(TestVoiceVocoderSelftests)
#include "tst_voice_vocoder_selftests.moc"
