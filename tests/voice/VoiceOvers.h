// tests/voice/VoiceOvers.h  (NereusSDR)
//
// Overs of NORA V2, PACE V1 and MONDRIAN made by the real libraries, once per
// mode and station in each test program, and a stand-in codec that does what a
// test tells it to. Needs NEREUS_VOICE_TEST_DATA and NEREUS_BUILD_TESTS.

#pragma once

#include "core/ModelPaths.h"
#include "core/Resampler.h"
#include "core/voice/NeuralVoiceChannel.h"
#include "core/voice/VoiceCodec.h"
#include "VoiceWav.h"

#include <QByteArray>
#include <QString>
#include <QThread>

#include <algorithm>
#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <utility>
#include <vector>

namespace voicetest {

using namespace NereusSDR;

using Station = std::pair<QString, QString>;
inline const Station kW1aw{QStringLiteral("W1AW"), QStringLiteral("FN31")};
inline const Station kK1jt{QStringLiteral("K1JT"), QStringLiteral("FN20")};
inline const Station kN4ip{QStringLiteral("N4IP"), QStringLiteral("EL96")};

inline QString modelOf(DSPMode mode)
{
    switch (mode) {
    case DSPMode::NORA2: return ModelPaths::nora2Bin();
    case DSPMode::PACE:  return ModelPaths::paceBin();
    default:             return ModelPaths::mondrianBin();
    }
}

inline const std::vector<float>& speech()
{
    static const std::vector<float> samples = voicetest::readWav(
        ModelPaths::fopenPath(QStringLiteral(NEREUS_VOICE_TEST_DATA "/pace/speech.wav")).toStdString(),
        16000);
    return samples;
}

// What an over says. PACE V1 sends the grid square only inside a pause, at the
// earliest 10 s into an over, so its W1AW over is longer and has one.
inline std::vector<float> wordsOf(DSPMode mode, const Station& station)
{
    const bool withPause = mode == DSPMode::PACE && station == kW1aw;
    std::vector<float> said(speech().begin(), speech().begin() + (withPause ? 12 : 6) * 16000);
    if (withPause) {
        said.insert(said.begin() + 11 * 16000, 16000, 0.0f);
    }
    return said;
}

// A whole over as 24 kHz mono, made once per mode and station. A station with
// no callsign sends none.
inline const std::vector<float>& over(DSPMode mode, const Station& station)
{
    static std::map<std::pair<int, QString>, std::vector<float>> made;
    std::vector<float>& audio = made[{int(mode), station.first}];
    if (!audio.empty()) {
        return audio;
    }
    const std::unique_ptr<VoiceCodec> codec = VoiceCodec::open(mode, modelOf(mode));
    if (!codec || (!station.first.isEmpty() && !codec->setTxId(station.first, station.second))) {
        return audio;
    }
    std::vector<float> modem;
    std::vector<float> piece;
    codec->resetTx();
    if (mode == DSPMode::PACE && station == kW1aw) {
        // Every third such pause has the grid square, counted across overs:
        // two go by in an over nobody hears.
        std::vector<float> before(speech().begin(), speech().begin() + 16000);
        before.resize(26 * 16000);
        for (size_t at = 0; at < before.size(); at += 1920) {
            codec->encode(before.data() + at, int(std::min<size_t>(1920, before.size() - at)), piece);
        }
        codec->encodeEnd(piece);
        codec->resetTx();
    }
    const std::vector<float> said = wordsOf(mode, station);
    for (size_t at = 0; at < said.size(); at += 1920) {
        codec->encode(said.data() + at, int(std::min<size_t>(1920, said.size() - at)), piece);
        modem.insert(modem.end(), piece.begin(), piece.end());
    }
    codec->encodeEnd(piece);
    modem.insert(modem.end(), piece.begin(), piece.end());
    Resampler up(8000, 24000, 16384);
    modem.resize(modem.size() + size_t(up.latencyInputSamples()));
    const QByteArray out = up.process(modem.data(), int(modem.size()));
    const auto* samples = reinterpret_cast<const float*>(out.constData());
    audio.assign(samples, samples + out.size() / qsizetype(sizeof(float)));
    return audio;
}

inline std::vector<float> noise(double seconds)
{
    std::mt19937 random(7);
    std::normal_distribution<float> level(0.0f, 0.02f);
    std::vector<float> out(size_t(seconds * 24000));
    std::generate(out.begin(), out.end(), [&] { return level(random); });
    return out;
}

inline void append(std::vector<float>& to, const std::vector<float>& more)
{
    to.insert(to.end(), more.begin(), more.end());
}

// A codec that does what a test tells it to.
struct Script {
    std::function<void(int step, std::vector<float>& speech, VoiceStatus& status)> onStep;
    std::function<void()> beforeDecode;
    std::function<void()> beforeEncode;
    std::atomic<int> steps{0};
    std::atomic<int> rxResets{0};
    std::atomic<int> txResets{0};
    std::atomic<int> alive{0};
    std::atomic<Qt::HANDLE> encodedOn{nullptr};
    std::vector<Station> ids;  // encoder thread; read it once that is idle
};

class ScriptedCodec : public VoiceCodec {
public:
    explicit ScriptedCodec(std::shared_ptr<Script> script)
        : m_script(std::move(script))
    {
        ++m_script->alive;
    }
    ~ScriptedCodec() override { --m_script->alive; }
    bool setTxId(const QString& callsign, const QString& grid) override
    {
        m_script->ids.push_back({callsign, grid});
        return true;
    }
    void resetTx() override { ++m_script->txResets; }
    void encode(const float*, int n, std::vector<float>& modem8k) override
    {
        m_script->encodedOn = QThread::currentThreadId();
        if (m_script->beforeEncode) {
            m_script->beforeEncode();
        }
        modem8k.assign(size_t(n / 2), 0.25f);
    }
    void encodeEnd(std::vector<float>& modem8k) override { modem8k.assign(4000, 0.75f); }
    void resetRx() override
    {
        ++m_script->rxResets;
        m_status = {};
        m_waiting = 0;
    }
    void decode(const float*, int n, std::vector<float>& speech16k) override
    {
        if (m_script->beforeDecode) {
            m_script->beforeDecode();
        }
        speech16k.clear();
        m_waiting += n;
        if (m_waiting >= kStepModem8k) {
            m_waiting -= kStepModem8k;
            const int step = m_script->steps++;
            if (m_script->onStep) {
                m_script->onStep(step, speech16k, m_status);
            }
        }
    }
    VoiceStatus status() const override { return m_status; }

private:
    std::shared_ptr<Script> m_script;
    VoiceStatus m_status;
    int m_waiting{0};
};

inline void openScripts(const std::shared_ptr<Script>& script)
{
    NeuralVoiceChannel::setOpenerForTest([script](DSPMode, const QString&) {
        return std::make_unique<ScriptedCodec>(script);
    });
}

} // namespace voicetest
