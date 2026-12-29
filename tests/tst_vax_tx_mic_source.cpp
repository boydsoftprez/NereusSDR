// =================================================================
// tests/tst_vax_tx_mic_source.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original test file. Mirrors tst_pc_mic_source.cpp.
//
// Exercises VaxTxMicSource — the TxMicRouter implementation that
// taps AudioEngine::pullVaxTxMic. Verifies the dispatch shim
// behaves correctly under null engine, empty bus, and populated
// bus, and that the stereo→mono downmix in pullVaxTxMic produces
// the expected average of L and R channels.
//
// Strategy: inject a FakeAudioBus into AudioEngine's VAX-TX slot via
// the NEREUS_BUILD_TESTS seam setVaxTxBusForTest, then drive
// VaxTxMicSource::pullSamples through AudioEngine::pullVaxTxMic and
// confirm the mono float results.
//
// The VAX TX shm contract is fixed at 48 kHz stereo float32 (see
// hal-plugin/NereusSDRVAX.cpp makePCMFormat); the tests assume that
// format throughout, matching the producer side.
// =================================================================
//
// Modification history (NereusSDR):
//   2026-05-06 — Original test for NereusSDR by J.J. Boyd (KG4VCF),
//                 VAX TX → mic-source wiring, with AI-assisted
//                 implementation via Anthropic Claude Code
//                 (eager-borg-d64bed).
//   2026-12-25 - The VAX transmit gain scales the pulled audio. J.J. Boyd
//                 (KG4VCF), with AI-assisted implementation via Anthropic
//                 Claude Code.
// =================================================================

// no-port-check: NereusSDR-original test file.

#include <QtTest/QtTest>

#include "core/AudioEngine.h"
#include "core/audio/VaxTxMicSource.h"
#include "core/IAudioBus.h"

#include "ThreadEndFaults.h"
#include "fakes/FakeAudioBus.h"

#include <array>
#include <cstring>
#include <memory>
#include <thread>
#include <vector>

using namespace NereusSDR;

// ---------------------------------------------------------------------------
// Helper: pack interleaved float32 stereo frames into a QByteArray.
// ---------------------------------------------------------------------------
static QByteArray makeFloat32StereoBytes(
    std::initializer_list<std::pair<float, float>> frames)
{
    QByteArray out;
    out.reserve(static_cast<int>(frames.size()) * 2 * static_cast<int>(sizeof(float)));
    for (auto [l, r] : frames) {
        out.append(reinterpret_cast<const char*>(&l), sizeof(float));
        out.append(reinterpret_cast<const char*>(&r), sizeof(float));
    }
    return out;
}

class TstVaxTxMicSource : public QObject {
    Q_OBJECT

private:
    // Build an AudioEngine + FakeAudioBus harness with a 48 kHz
    // stereo float32 VAX-TX bus — the format the HAL plugin
    // negotiates (hal-plugin/NereusSDRVAX.cpp makePCMFormat).
    struct Harness {
        std::unique_ptr<AudioEngine> engine;
        FakeAudioBus* bus;  // non-owning; engine owns via m_vaxTxBus
    };

    static Harness makeHarness() {
        AudioFormat fmt;
        fmt.sampleRate = 48000;
        fmt.channels   = 2;
        fmt.sample     = AudioFormat::Sample::Float32;

        Harness h;
        h.engine = std::make_unique<AudioEngine>();

        auto fakeBus = std::make_unique<FakeAudioBus>(
            QStringLiteral("FakeVaxTx"));
        fakeBus->open(fmt);
        h.bus = fakeBus.get();
        h.engine->setVaxTxBusForTest(std::move(fakeBus));
        return h;
    }

private slots:

    // ── 1. Null engine: returns 0 ─────────────────────────────────────────

    void nullEngine_returnsZero()
    {
        VaxTxMicSource src(nullptr);
        std::array<float, 4> dst{1.0f, 2.0f, 3.0f, 4.0f};
        QCOMPARE(src.pullSamples(dst.data(), 4), 0);
        QCOMPARE(dst[0], 1.0f);  // buffer untouched
    }

    // ── 2. Valid engine, no data in bus: returns 0 ────────────────────────

    void validEngine_noBusData_returnsZero()
    {
        Harness h = makeHarness();
        VaxTxMicSource src(h.engine.get());

        std::array<float, 4> dst{};
        QCOMPARE(src.pullSamples(dst.data(), 4), 0);
    }

    // ── 3. Valid engine, data in bus: returns sample count ─────────────────
    // 3 stereo frames → 3 mono samples after downmix.

    void validEngine_withBusData_returnsFrameCount()
    {
        Harness h = makeHarness();
        h.bus->setPullData(makeFloat32StereoBytes({
            {0.5f,  0.5f},
            {0.25f, 0.75f},
            {-1.0f, 1.0f},
        }));

        VaxTxMicSource src(h.engine.get());
        std::array<float, 8> dst{};
        const int got = src.pullSamples(dst.data(), 8);
        QCOMPARE(got, 3);
    }

    // ── 4. Stereo→mono downmix correctness ────────────────────────────────
    // Each output sample = 0.5 * (L + R). Tests verify exact values.

    void validEngine_downmixIsAverageOfLR()
    {
        Harness h = makeHarness();
        h.bus->setPullData(makeFloat32StereoBytes({
            {0.5f,  0.5f},   // both → 0.5
            {0.25f, 0.75f},  // average → 0.5
            {-1.0f, 1.0f},   // average → 0
            {0.8f,  0.2f},   // average → 0.5
        }));

        VaxTxMicSource src(h.engine.get());
        std::array<float, 8> dst{};
        const int got = src.pullSamples(dst.data(), 8);
        QCOMPARE(got, 4);

        QCOMPARE(dst[0], 0.5f);
        QCOMPARE(dst[1], 0.5f);
        QCOMPARE(dst[2], 0.0f);
        QCOMPARE(dst[3], 0.5f);
        // Beyond `got`, samples are untouched.
        QCOMPARE(dst[4], 0.0f);
    }

    // ── 5. n = 0 guard returns 0, buffer untouched ────────────────────────

    void zeroN_returnsZero()
    {
        Harness h = makeHarness();
        h.bus->setPullData(makeFloat32StereoBytes({{0.5f, 0.5f}}));

        VaxTxMicSource src(h.engine.get());
        std::array<float, 4> dst{9.9f, 9.9f, 9.9f, 9.9f};
        QCOMPARE(src.pullSamples(dst.data(), 0), 0);
        QCOMPARE(dst[0], 9.9f);
    }

    // ── 6. null dst guard returns 0 ───────────────────────────────────────

    void nullDst_returnsZero()
    {
        Harness h = makeHarness();
        h.bus->setPullData(makeFloat32StereoBytes({{0.5f, 0.5f}}));

        VaxTxMicSource src(h.engine.get());
        QCOMPARE(src.pullSamples(nullptr, 4), 0);
    }

    // ── 7. Usable via TxMicRouter base pointer ────────────────────────────

    void viaBasePointer_dispatchWorks()
    {
        Harness h = makeHarness();
        h.bus->setPullData(makeFloat32StereoBytes({{0.4f, 0.6f}}));

        VaxTxMicSource concrete(h.engine.get());
        TxMicRouter* router = &concrete;

        std::array<float, 4> dst{};
        const int got = router->pullSamples(dst.data(), 4);
        QCOMPARE(got, 1);
        QCOMPARE(dst[0], 0.5f);  // average of 0.4 + 0.6
    }

    // ── 8. The VAX transmit gain scales what the transmitter gets ─────────
    // Unity is bit for bit the plain downmix, half is exactly half, on both
    // ways of pulling.

    void txGain_scalesPulledSamples()
    {
        const QByteArray frames = makeFloat32StereoBytes({
            {0.3f, 0.7f}, {-0.123f, 0.456f}, {0.9f, 0.9f},
        });
        const std::array<float, 3> plain{
            0.5f * (0.3f + 0.7f), 0.5f * (-0.123f + 0.456f), 0.5f * (0.9f + 0.9f)};

        for (const float gain : {1.0f, 0.5f, 0.0f}) {
            for (const bool keepBacklog : {false, true}) {
                Harness h = makeHarness();
                h.engine->setVaxTxGain(gain);
                h.bus->setPullData(frames);
                std::array<float, 3> dst{9.0f, 9.0f, 9.0f};
                const int got = keepBacklog
                    ? h.engine->pullVaxTxMicKeepingBacklog(dst.data(), 3, 480)
                    : h.engine->pullVaxTxMic(dst.data(), 3);
                QCOMPARE(got, 3);
                for (std::size_t i = 0; i < plain.size(); ++i) {
                    QVERIFY(dst[i] == plain[i] * gain);
                }
            }
        }
    }

    // ── 9. A plain thread may pull and end ────────────────────────────────
    // As tst_audio_engine_pull_tx_mic's: the remote window reads the VAX TX
    // device on a std::thread too.

    void aPlainThreadPullsAndEnds()
    {
        const Test::ThreadEndFaults faults;
        Harness h = makeHarness();
        for (int i = 0; i < 8; ++i) {
            h.bus->setPullData(makeFloat32StereoBytes({{0.25f, 0.75f}}));
            std::array<float, 480> dst{};
            int got = 0;
            std::thread([&] {
                got = h.engine->pullVaxTxMicKeepingBacklog(dst.data(), 480, 480);
            }).join();
            QCOMPARE(got, 1);
            QCOMPARE(dst[0], 0.5f);
        }
        QCOMPARE(faults.count(), 0);
    }

    // ── 10. A pull larger than the engine's buffer comes whole ────────────

    void aLargePullComesWholeAndInOrder()
    {
        constexpr int kFrames = 20000;
        Harness h = makeHarness();
        QByteArray bytes;
        for (int i = 0; i < kFrames; ++i) {
            const float frame[2] = {float(i), float(i)};
            bytes.append(reinterpret_cast<const char*>(frame), sizeof(frame));
        }
        h.bus->setPullData(bytes);
        std::vector<float> dst(kFrames, -1.0f);
        QCOMPARE(h.engine->pullVaxTxMic(dst.data(), kFrames), kFrames);
        for (int i = 0; i < kFrames; ++i) {
            QCOMPARE(dst[size_t(i)], float(i));
        }
    }
};

QTEST_APPLESS_MAIN(TstVaxTxMicSource)
#include "tst_vax_tx_mic_source.moc"
