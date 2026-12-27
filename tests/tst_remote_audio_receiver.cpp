// no-port-check: NereusSDR-original remote audio receiver integration tests.
// Modification history (NereusSDR):
//   2026-12-23: The Wi-Fi stall rows play into the speaker's own clock
//               matcher, as every speaker output of the app does.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-23: The Wi-Fi stall rows judge each skip by the delay it took
//               away, not by when it came. J.J. Boyd (KG4VCF), AI-assisted
//               via Anthropic Claude Code.
//   2026-12-22: Cover a repeated worker delay with the next available
//               packet. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-22: Distinguish late audio arrivals and late worker wakes.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-22: Cover consecutive arrival gaps and single-interval
//               rewinds in native playback. J.J. Boyd (KG4VCF),
//               AI-assisted via OpenAI Codex.
//   2026-12-22: Check a missing packet with a delayed successor before
//               and after the device runs short. J.J. Boyd (KG4VCF),
//               AI-assisted via OpenAI Codex.
//   2026-12-14: Check a second stall while the native device is playing
//               on demand. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-14: Check playback when only one delayed packet has arrived.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12: Exercise two small device reads between worker passes.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12: Pace the fake speaker and packet arrivals with precise
//               Windows waits. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12: Check native playback across live callback size changes.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12: Verify native playout timestamps against the live queue.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-12-12: Check callback audio through Opus receipt gaps.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
#include <QtTest>
#include "HighResolutionWait.h"
#include "RealtimeTestLoad.h"
#include "TestFunctionGroups.h"
#include <QTimer>
#include <QElapsedTimer>
#include <QSignalSpy>
#include <QRandomGenerator>
#include <QScopeGuard>
#include <cmath>
#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>
#include "core/AudioEngine.h"
#include "core/audio/PortAudioBus.h"
#include "core/session/media/AudioJitterBuffer.h"
#include "core/session/media/OpusAudioCodec.h"
#include "core/session/media/PcmAudioCodec.h"
#include "core/session/media/RemoteAudioRateMatcher.h"
#include "core/session/media/RemoteAudioReceiver.h"
#include "core/session/media/RemoteAudioRestartBackoff.h"
#include "fakes/FakeMatcherAudioBus.h"
#include "fakes/PacedAudioBus.h"
#include "OperatorWording.h"
#include <functional>
#include <limits>
using namespace NereusSDR;
namespace {
// A fake device callback thread with std::jthread's shape: the body polls a
// stop flag, and destruction requests stop and joins, so a check that fails
// and returns early still joins the thread. Not std::jthread itself: the
// libc++ in Xcode 16 (LLVM 19, the macos-15 CI runner) keeps jthread and
// stop_token behind -fexperimental-library.
class DeviceThread {
public:
    class StopFlag {
    public:
        bool stopRequested() const { return m_requested.load(); }
    private:
        friend class DeviceThread;
        std::atomic<bool> m_requested{false};
    };
    template <typename Body>
    explicit DeviceThread(Body body)
        : m_thread([this, body = std::move(body)]() mutable { body(m_stop); }) {}
    ~DeviceThread() { requestStop(); join(); }
    DeviceThread(const DeviceThread&) = delete;
    DeviceThread& operator=(const DeviceThread&) = delete;
    void requestStop() { m_stop.m_requested.store(true); }
    void join() { if (m_thread.joinable()) { m_thread.join(); } }
private:
    StopFlag m_stop; // before m_thread: the thread reads it from its start
    std::thread m_thread;
};
// One lossless packet of the two-tone test signal: 997 Hz left, 1703 Hz
// right, 192 frames starting at packet * 192.
QByteArray losslessTonePacket(int packet, quint32 ssrc)
{
    QVector<float> pcm(PcmAudioCodecConfig::kPacketFrames * 2);
    for (int i = 0; i < PcmAudioCodecConfig::kPacketFrames; ++i) {
        const double t = double(qint64(packet) * PcmAudioCodecConfig::kPacketFrames + i) / 48000;
        pcm[2 * i] = float(0.2 * std::sin(t * 2 * 3.141592653589793 * 997));
        pcm[2 * i + 1] = float(0.2 * std::sin(t * 2 * 3.141592653589793 * 1703));
    }
    const PcmRtpEncodeResult encoded = PcmAudioPacketiser{}.encode(
        pcm, quint16(packet), quint32(packet) * quint32(PcmAudioCodecConfig::kPacketFrames), ssrc);
    return encoded.status == OpusAudioCodecStatus::Accepted ? encoded.packet : QByteArray{};
}

// R-R3-43: one lossless packet whose every sample is `value`, so the order a
// sink receives is readable from the samples.
QByteArray losslessLevelPacket(int packet, quint32 ssrc, float value)
{
    const QVector<float> pcm(PcmAudioCodecConfig::kPacketFrames * 2, value);
    const PcmRtpEncodeResult encoded = PcmAudioPacketiser{}.encode(
        pcm, quint16(packet), quint32(packet) * quint32(PcmAudioCodecConfig::kPacketFrames), ssrc);
    return encoded.status == OpusAudioCodecStatus::Accepted ? encoded.packet : QByteArray{};
}

// R-R3-43: what a PCM sink was handed, block by block, from the worker.
struct CollectedPcm {
    mutable std::mutex mutex;
    QList<QVector<float>> blocks;
    RemoteAudioReceiver::PcmSink sink()
    {
        return [this](const float* pcm, int frames) {
            std::lock_guard<std::mutex> lock(mutex);
            blocks.append(QVector<float>(pcm, pcm + qsizetype(frames) * 2));
        };
    }
    QList<QVector<float>> snapshot() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return blocks;
    }
    qsizetype count() const
    {
        std::lock_guard<std::mutex> lock(mutex);
        return blocks.size();
    }
};

// R-R3-23: one lossless packet whose stereo frame f (counted from the
// stream's start) is `frameAt(f)`.
QByteArray losslessPacketOf(int packet, quint32 ssrc,
                            const std::function<std::pair<float, float>(qint64)>& frameAt)
{
    QVector<float> pcm(PcmAudioCodecConfig::kPacketFrames * 2);
    for (int i = 0; i < PcmAudioCodecConfig::kPacketFrames; ++i) {
        const auto [left, right] =
            frameAt(qint64(packet) * PcmAudioCodecConfig::kPacketFrames + i);
        pcm[2 * i] = left;
        pcm[2 * i + 1] = right;
    }
    const PcmRtpEncodeResult encoded = PcmAudioPacketiser{}.encode(
        pcm, quint16(packet), quint32(packet) * quint32(PcmAudioCodecConfig::kPacketFrames), ssrc);
    return encoded.status == OpusAudioCodecStatus::Accepted ? encoded.packet : QByteArray{};
}

// R-R3-23: the amplitude of a `hz` tone in one channel of audio heard at
// `rateHz` with `channels` interleaved, over `frames` frames from
// `firstFrame`.
double heardToneAmplitude(const QVector<float>& heard, int channels, int channel, double hz,
                          int rateHz, qint64 firstFrame, qint64 frames)
{
    double cosine = 0.0;
    double sine = 0.0;
    qint64 counted = 0;
    for (qint64 frame = firstFrame; frame < firstFrame + frames
         && frame * channels + channel < heard.size(); ++frame) {
        const double phase = 2.0 * 3.141592653589793 * hz * double(frame) / double(rateHz);
        const double sample = heard.at(frame * channels + channel);
        cosine += sample * std::cos(phase);
        sine += sample * std::sin(phase);
        ++counted;
    }
    return counted > 0 ? 2.0 * std::hypot(cosine, sine) / double(counted) : 0.0;
}

double blockRms(const QVector<float>& block)
{
    double sum = 0.0;
    for (float sample : block) { sum += double(sample) * sample; }
    return block.isEmpty() ? 0.0 : std::sqrt(sum / block.size());
}
// R-AUD-15: remote playback into a speakers bus's own clock matcher, on
// virtual time, one millisecond a tick. No device, no network and no wall
// clock: the receiver runs in step mode on the rig's clock, the fake bus
// holds a real DeviceRateMatcher, and the fake device reads a callback as
// each quantum of time passes (128 frames by default). Packet k is sent
// at k packet times. The link delivers whole batches (a batch arrives
// when its last packet was sent), or nothing while it is held back.
class MatcherPlaybackRig {
public:
    static constexpr quint32 kSsrc = 0x4e520a10;
    static constexpr int kCallbackFrames = 128;

    explicit MatcherPlaybackRig(RemoteAudioProfile profile, int batch = 1, int deviceDelayMs = 0,
                                qint64 firstPacket = 0, int callbackFrames = kCallbackFrames)
        : m_profile(profile), m_batch(batch),
          m_receiver(&m_engine, nullptr, [this] { return m_now; }),
          errors(&m_receiver, &RemoteAudioReceiver::errorOccurred),
          restarts(&m_receiver, &RemoteAudioReceiver::restartRequested)
    {
        m_ms = firstPacket * packetMs();
        m_nextPacket = firstPacket;
        m_engine.setVolume(1.0f);
        AudioStreamRequest request;
        request.sampleRate = 48000;
        request.delayMs = deviceDelayMs;
        auto bus = std::make_unique<FakeMatcherAudioBus>(request, true, callbackFrames);
        AudioFormat format;
        format.sampleRate = 48000;
        format.channels = 2;
        format.sample = AudioFormat::Sample::Float32;
        m_opened = bus->open(format);
        bus->writeClockForTest = [this] { return std::int64_t(m_now); };
        device = bus.get();
        m_engine.setSpeakersBusForTest(std::move(bus));
        m_receiver.setStepModeForTest(true);
    }

    int packetFrames() const
    {
        return m_profile == RemoteAudioProfile::Lossless ? PcmAudioCodecConfig::kPacketFrames
                                                         : OpusAudioCodecConfig::kFrameSamples;
    }
    int packetMs() const { return packetFrames() / 48; }

    // A context from the next packet on (the first, or a fresh one after
    // stop()).
    bool start()
    {
        return m_opened && m_engine.remotePlaybackIntoMatcher()
            && m_receiver.start(kSsrc, quint32(m_nextPacket) * quint32(packetFrames()), m_profile);
    }
    void stop() { m_receiver.stop(); }
    void submitPacket(qint64 index) { m_receiver.submit(packet(index)); }
    quint64 concealedPackets() const { return m_receiver.concealedPackets(); }

    // One millisecond. `linkDelivers` false: the link holds its packets
    // back. `workerRuns` false: the receive worker does not get to run.
    // False once the worker has ended.
    bool tick(bool linkDelivers = true, bool workerRuns = true)
    {
        m_now += 1'000'000;
        ++m_ms;
        if (linkDelivers) {
            const qint64 sent = sentByNow();
            const qint64 deliverable = sent - sent % m_batch;
            while (m_nextPacket < deliverable) {
                m_receiver.submit(packet(m_nextPacket));
                ++m_nextPacket;
            }
        }
        bool alive = true;
        if (workerRuns) { alive = m_receiver.runWorkerPassForTest(); }
        m_owedFrames += 48;
        const int callbackFrames = device->callbackFramesForTest();
        while (m_owedFrames >= callbackFrames) {
            device->pumpForTest(callbackFrames);
            m_owedFrames -= callbackFrames;
        }
        return alive;
    }
    // `ms` ticks; false if the worker ended.
    bool run(qint64 ms, bool linkDelivers = true, bool workerRuns = true)
    {
        for (qint64 i = 0; i < ms; ++i) {
            if (!tick(linkDelivers, workerRuns)) { return false; }
        }
        return true;
    }

    // 2026-10-16: the link held its packets back and lost them: whatever
    // was sent and not delivered is never delivered.
    void dropUndelivered()
    {
        const qint64 sent = sentByNow();
        m_nextPacket = std::max(m_nextPacket, sent - sent % m_batch);
    }
    // 2026-10-16: the Core's source pauses for `ms` and then goes on where
    // it stopped: nothing is sent meanwhile, and the next packet carries
    // the next timestamp, so the stream comes back behind the time this
    // computer played on. False if the worker ended.
    bool pauseSource(qint64 ms)
    {
        for (qint64 i = 0; i < ms; ++i) {
            ++m_sourcePausedMs;
            if (!tick()) { return false; }
        }
        return true;
    }
    // 2026-10-16: packets the link has held back so far, and delivering
    // the next `count` of them with no time passing; workerPass() then
    // runs the receive worker once, so a held-back burst can be split
    // across passes as submit()'s per-packet wakes can split it.
    qint64 heldPackets() const { return sentByNow() - m_nextPacket; }
    void deliverHeld(qint64 count)
    {
        for (qint64 i = 0; i < count && m_nextPacket < sentByNow(); ++i) {
            m_receiver.submit(packet(m_nextPacket));
            ++m_nextPacket;
        }
    }
    bool workerPass() { return m_receiver.runWorkerPassForTest(); }
    // The delay standing above the hold: queued in the jitter buffer plus
    // the bus matcher's fill above its target, in ms (as shedding counts
    // it); -1 when either is unavailable.
    double standingDelayMs() const
    {
        const auto telemetry = m_receiver.telemetry();
        const auto stats = device->matcherStats();
        if (!telemetry.reorderQueuedMs || !stats) { return -1.0; }
        return *telemetry.reorderQueuedMs
            + (stats->fillFrames - double(stats->rsizeFrames) / 2.0) / 48.0;
    }
    RemoteAudioReceiverTelemetry telemetry() const { return m_receiver.telemetry(); }
    quint64 decodedPackets() const { return m_receiver.decodedPackets(); }

    // The context's counts as the app's diagnostics read them, and the
    // bus matcher's own overruns since it was built.
    int underflows() const { return m_receiver.telemetry().underflows; }
    int overflows() const { return m_receiver.telemetry().overflows; }
    quint64 busOverruns() const
    {
        const auto stats = device->matcherStats();
        return stats ? stats->overruns : std::numeric_limits<quint64>::max();
    }
    qint64 sentPackets() const { return m_nextPacket; }
    quint64 heardPackets() const
    {
        return m_receiver.decodedPackets() + m_receiver.concealedPackets();
    }
    QString faults() const
    {
        QStringList all;
        for (const auto& fault : errors) { all << fault.first().toString(); }
        for (const auto& fault : restarts) { all << fault.first().toString(); }
        return all.join(QStringLiteral("; "));
    }
    AudioEngine& engine() { return m_engine; }

    FakeMatcherAudioBus* device = nullptr;

private:
    // Packets the Core has sent by now, its pauses left out.
    qint64 sentByNow() const { return (m_ms - m_sourcePausedMs) / packetMs() + 1; }
    QByteArray packet(qint64 index)
    {
        if (m_profile == RemoteAudioProfile::Lossless) {
            return losslessTonePacket(int(index), kSsrc);
        }
        QVector<float> pcm(OpusAudioCodecConfig::kFrameSamples * 2);
        for (int i = 0; i < OpusAudioCodecConfig::kFrameSamples; ++i) {
            const double t = double(index * OpusAudioCodecConfig::kFrameSamples + i) / 48000;
            pcm[2 * i] = float(0.2 * std::sin(t * 2 * 3.141592653589793 * 997));
            pcm[2 * i + 1] = pcm[2 * i];
        }
        return m_encoder.encode(pcm, quint16(index),
                                quint32(index) * quint32(OpusAudioCodecConfig::kFrameSamples),
                                kSsrc).packet;
    }

    const RemoteAudioProfile m_profile;
    const int m_batch;
    AudioEngine m_engine;
    qint64 m_now = 1'000'000'000;
    qint64 m_ms = 0;
    qint64 m_sourcePausedMs = 0;
    qint64 m_nextPacket = 0;
    int m_owedFrames = 0;
    bool m_opened = false;
    OpusAudioEncoder m_encoder;
    RemoteAudioReceiver m_receiver;

public:
    QSignalSpy errors;
    QSignalSpy restarts;
};
} // namespace
class TstRemoteAudioReceiver : public QObject {
    Q_OBJECT
private slots:
    // The load when a real-time case failed (R-R3-21, R-R3-40).
    void cleanup() { NereusSDR::RealtimeTestLoad::printLoadAverageIfFailed(); }

    void speakerTrimMuteAndLifecycle()
    {
        AudioEngine engine;
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        QVERIFY(engine.beginRemotePlayback());
        QVERIFY(!engine.isRunning()); // No microphone, VAX, or local DSP startup.
        engine.setVolume(0.25f);
        QVector<float> pcm(960, 0.8f);
        QVERIFY(engine.writeRemotePlayback(pcm));
        QCOMPARE(engine.remotePlaybackPacing()->queuedFrames, 480);
        bus->render(480);
        for (float value : bus->heard) { QVERIFY(std::abs(value - 0.2f) < 0.00001f); }
        QVERIFY(engine.writeRemotePlayback(pcm));
        engine.setMasterMuted(true);
        QCOMPARE(engine.remotePlaybackPacing()->queuedFrames, 0);
        QVERIFY(engine.writeRemotePlayback(pcm));
        QCOMPARE(engine.remotePlaybackPacing()->queuedFrames, 0);
        engine.endRemotePlayback();
        QVERIFY(!engine.remotePlaybackPacing());
        QVERIFY(!engine.writeRemotePlayback(pcm));
    }
    void telemetryTracksActualReceiverActivityAndContext()
    {
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QVERIFY(receiver.start(321, 0));

        const auto started = receiver.telemetry();
        QVERIFY(started.running);
        QCOMPARE(started.acceptedPackets, quint64(0));
        QCOMPARE(started.decodedPackets, quint64(0));
        QCOMPARE(started.rejectedHeaders, quint64(0));
        QCOMPARE(started.deviceConsumedFrames, quint64(0));
        QVERIFY(!started.lastAdmittedPacketAgeMs);
        QVERIFY(!started.lastDeviceProgressAgeMs);

        receiver.submit(QByteArrayLiteral("not an RTP packet"));
        QCOMPARE(receiver.telemetry().rejectedHeaders, quint64(1));

        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        const auto encoded = encoder.encode(pcm, 7, 0, 321);
        QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
        receiver.submit(encoded.packet);
        receiver.submit(encoded.packet); // Actual jitter-buffer duplicate decision.

        QTimer device;
        device.setTimerType(Qt::PreciseTimer);
        device.setInterval(1);
        QElapsedTimer deviceClock;
        deviceClock.start();
        quint64 renderedFrames = 0;
        connect(&device, &QTimer::timeout, this, [&] {
            const quint64 due = quint64(deviceClock.nsecsElapsed()) * 48000 / 1'000'000'000;
            while (due >= renderedFrames + 480) {
                bus->render(480);
                renderedFrames += 480;
            }
        });
        device.start();

        int packet = 1;
        QTimer source;
        source.setTimerType(Qt::PreciseTimer);
        source.setInterval(1);
        QElapsedTimer sourceClock;
        sourceClock.start();
        connect(&source, &QTimer::timeout, this, [&] {
            const int duePackets = int(sourceClock.elapsed() / 40) + 1;
            while (packet < duePackets) {
                const auto next = encoder.encode(pcm, quint16(packet), quint32(packet) * 1920, 321);
                if (next.status == OpusAudioCodecStatus::Accepted) {
                    receiver.submit(next.packet);
                }
                ++packet;
            }
        });
        source.start();
        QTRY_VERIFY_WITH_TIMEOUT([&] {
            const auto snapshot = receiver.telemetry();
            return snapshot.acceptedPackets > 0 && snapshot.duplicatePackets == 1
                && snapshot.decodedPackets > 0 && snapshot.deviceConsumedFrames > 0
                && snapshot.lastAdmittedPacketAgeMs.has_value()
                && snapshot.lastDeviceProgressAgeMs.has_value();
        }(), 1000);

        const auto active = receiver.telemetry();
        QVERIFY(active.running);
        QCOMPARE(active.rejectedHeaders, quint64(1));
        QCOMPARE(active.duplicatePackets, quint64(1));
        source.stop();
        device.stop();
        receiver.stop();

        const auto stopped = receiver.telemetry();
        QVERIFY(!stopped.running);
        QVERIFY(stopped.acceptedPackets > 0);
        QVERIFY(stopped.decodedPackets > 0);
        QCOMPARE(stopped.rejectedHeaders, quint64(1));
        QCOMPARE(stopped.duplicatePackets, quint64(1));
        QVERIFY(stopped.lastAdmittedPacketAgeMs);
        QVERIFY(stopped.lastDeviceProgressAgeMs);

        QVERIFY(receiver.start(321, 1920));
        const auto restarted = receiver.telemetry();
        QVERIFY(restarted.running);
        QVERIFY(restarted.generation > stopped.generation);
        QCOMPARE(restarted.acceptedPackets, quint64(0));
        QCOMPARE(restarted.decodedPackets, quint64(0));
        QCOMPARE(restarted.rejectedHeaders, quint64(0));
        QCOMPARE(restarted.deviceConsumedFrames, quint64(0));
        QVERIFY(!restarted.lastAdmittedPacketAgeMs);
        QVERIFY(!restarted.lastDeviceProgressAgeMs);
        receiver.stop();
    }
    // R-R3-07: the rate matcher's ratio, reported only in fault text before,
    // is a live telemetry gauge: absent before playback, present and moving
    // while audio plays, absent after stop and in a fresh context.
    void telemetryPublishesDriftRatioWhilePlaying()
    {
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QVERIFY(receiver.start(654, 0));
        QVERIFY(!receiver.telemetry().driftRatio);

        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        QTimer device;
        device.setTimerType(Qt::PreciseTimer);
        device.setInterval(1);
        QElapsedTimer deviceClock;
        deviceClock.start();
        quint64 renderedFrames = 0;
        connect(&device, &QTimer::timeout, this, [&] {
            const quint64 due = quint64(deviceClock.nsecsElapsed()) * 48000 / 1'000'000'000;
            while (due >= renderedFrames + 480) {
                bus->render(480);
                renderedFrames += 480;
            }
        });
        int packet = 0;
        QTimer source;
        source.setTimerType(Qt::PreciseTimer);
        source.setInterval(1);
        QElapsedTimer sourceClock;
        sourceClock.start();
        connect(&source, &QTimer::timeout, this, [&] {
            const int duePackets = int(sourceClock.elapsed() / 40) + 1;
            while (packet < duePackets) {
                const auto next = encoder.encode(pcm, quint16(packet), quint32(packet) * 1920, 654);
                if (next.status == OpusAudioCodecStatus::Accepted) {
                    receiver.submit(next.packet);
                }
                ++packet;
            }
        });
        device.start();
        source.start();

        // Review minor 3: the controller holds its initial ratio until
        // create_rmatchV's 3.0 s startup delay of audio has passed, both
        // written and read (rmatch.c:514, 356, 461). Before that there is
        // no measurement, so none is reported, although audio plays.
        constexpr quint64 kStartupFrames = 3 * 48'000;
        bool earlyRatio = false;
        QElapsedTimer early;
        early.start();
        while (receiver.telemetry().deviceConsumedFrames < 2 * 48'000 && early.elapsed() < 10'000) {
            const auto snapshot = receiver.telemetry();
            earlyRatio = earlyRatio || (snapshot.running && snapshot.driftRatio.has_value());
            QTest::qWait(20);
        }
        QVERIFY(receiver.telemetry().deviceConsumedFrames >= 2 * 48'000);
        QVERIFY2(!earlyRatio, "a drift ratio was reported before the matcher measured one");
        QTRY_VERIFY_WITH_TIMEOUT(receiver.telemetry().driftRatio.has_value(), 5000);
        // Device consumption trails matcher reads by at most its queue.
        QVERIFY(receiver.telemetry().deviceConsumedFrames >= kStartupFrames - 24'000);
        // The ratio stays inside WDSP rmatch's own clamp (rmatch.c control():
        // 0.96..1.04) and follows the controller as it adjusts.
        const double first = *receiver.telemetry().driftRatio;
        QVERIFY2(first >= 0.96 && first <= 1.04, qPrintable(QString::number(first, 'f', 7)));
        QTRY_VERIFY_WITH_TIMEOUT([&] {
            const auto snapshot = receiver.telemetry();
            return snapshot.running && snapshot.driftRatio && *snapshot.driftRatio != first;
        }(), 6000);
        const auto playing = receiver.telemetry();
        QVERIFY(*playing.driftRatio >= 0.96 && *playing.driftRatio <= 1.04);
        QCOMPARE(playing.underflows, 0);
        QCOMPARE(playing.overflows, 0);

        source.stop();
        device.stop();
        receiver.stop();
        QVERIFY(!receiver.telemetry().driftRatio);
        QVERIFY(receiver.start(654, 0));
        QVERIFY(!receiver.telemetry().driftRatio);
        receiver.stop();
    }
    void telemetryCountsValidOpusPayloadAndSamplesSpeakerQueue()
    {
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QVERIFY(receiver.start(987, 0));

        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        const auto malformed = encoder.encode(pcm, 0, 0, 987);
        const auto wrongSsrc = encoder.encode(pcm, 1, 1920, 988);
        QCOMPARE(malformed.status, OpusAudioCodecStatus::Accepted);
        QCOMPARE(wrongSsrc.status, OpusAudioCodecStatus::Accepted);
        QByteArray invalid = malformed.packet;
        invalid[0] = static_cast<char>(0x40);
        receiver.submit(invalid);
        receiver.submit(wrongSsrc.packet);
        QCOMPARE(receiver.telemetry().receivedAudioPayloadBytes, quint64(0));
        QCOMPARE(receiver.telemetry().rejectedHeaders, quint64(2));

        QVector<QByteArray> packets;
        quint64 expectedBytes = 0;
        for (int index = 0; index < 3; ++index) {
            const auto encoded = encoder.encode(pcm, quint16(index + 2),
                                                quint32(index) * 1920u, 987);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            const auto inspected = inspectOpusRtp(encoded.packet, 987);
            QCOMPARE(inspected.status, OpusAudioCodecStatus::Accepted);
            expectedBytes += quint64(inspected.payloadBytes);
            packets.append(encoded.packet);
            receiver.submit(encoded.packet);
        }
        // A duplicate remains received traffic even when jitter ordering later
        // rejects it as non-unique media.
        const auto duplicate = inspectOpusRtp(packets.first(), 987);
        expectedBytes += quint64(duplicate.payloadBytes);
        receiver.submit(packets.first());
        QCOMPARE(receiver.telemetry().receivedAudioPayloadBytes, expectedBytes);

        QTRY_VERIFY_WITH_TIMEOUT([&] {
            const auto snapshot = receiver.telemetry();
            return snapshot.decodedPackets > 0 && snapshot.speakerQueuedMs.has_value()
                && *snapshot.speakerQueuedMs == 20.0;
        }(), 500);
        const auto active = receiver.telemetry();
        QVERIFY(active.speakerQueuedMs);
        const auto pacing = bus->outputPacing();
        QVERIFY(pacing);
        QCOMPARE(*active.speakerQueuedMs, double(pacing->queuedFrames) / 48.0);
        QCOMPARE(*active.speakerQueuedMs, 20.0);

        receiver.stop();
        const auto stopped = receiver.telemetry();
        QCOMPARE(stopped.receivedAudioPayloadBytes, expectedBytes);
        QVERIFY(!stopped.speakerQueuedMs);
        QVERIFY(receiver.start(987, 5760));
        QCOMPARE(receiver.telemetry().receivedAudioPayloadBytes, quint64(0));
        receiver.stop();
    }
    void telemetryCountsValidPayloadBeforeIncomingQueueDrops()
    {
        AudioEngine engine;
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        // beginRemotePlayback() makes one synchronous pacing read. Block the
        // worker's following initial read so every packet in this burst has
        // crossed submit() before the bounded incoming queue is examined.
        bus->blockOutputPacingAfterCallsForTesting(1);
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        struct ReleasePacingGate {
            PacedAudioBus* bus;
            ~ReleasePacingGate() { bus->releaseOutputPacingGateForTesting(); }
        } releaseGate{bus};
        QVERIFY(receiver.start(654, 0));
        QVERIFY(bus->waitForOutputPacingGateForTesting(std::chrono::milliseconds(250)));
        OpusAudioEncoder encoder;
        const auto encoded = encoder.encode(QVector<float>(3840, 0.1f), 0, 0, 654);
        QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
        const auto inspected = inspectOpusRtp(encoded.packet, 654);
        QCOMPARE(inspected.status, OpusAudioCodecStatus::Accepted);

        // submit() accounts at the validated RTP boundary. This burst exceeds
        // the local eight-packet queue, so later queue admission cannot turn
        // valid inbound traffic into an undercount.
        constexpr int kBurstPackets = 32;
        for (int index = 0; index < kBurstPackets; ++index) {
            receiver.submit(encoded.packet);
        }
        QCOMPARE(receiver.telemetry().receivedAudioPayloadBytes,
                 quint64(kBurstPackets) * quint64(inspected.payloadBytes));
        releaseGate.bus->releaseOutputPacingGateForTesting();
        receiver.stop();
    }
    void speakerTimingUnavailableFiresThroughTheRealWorkerPath()
    {
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        // beginRemotePlayback() makes one synchronous pacing read (call 1).
        // Block the worker's own first pacing read (call 2), so the test
        // knows -- from the real worker thread, not a wall-clock guess --
        // exactly when that read has happened and it is safe to end remote
        // playback without racing the worker's own startup checks.
        bus->blockOutputPacingAfterCallsForTesting(1);
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QVERIFY(receiver.start(741, 0));
        QVERIFY(bus->waitForOutputPacingGateForTesting(std::chrono::milliseconds(250)));
        bus->releaseOutputPacingGateForTesting();
        // The worker's own initial pacing read (just unblocked above) still
        // observes remote playback as active, so decoder/rate-matcher setup
        // succeeds normally. Ending remote playback now takes effect on the
        // worker's next pacing read -- the "during play" one it reaches once
        // the packet below is decoded -- never by emitting the signal here.
        engine.endRemotePlayback();

        OpusAudioEncoder encoder;
        const auto encoded = encoder.encode(QVector<float>(3840, 0.1f), 0, 0, 741);
        QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
        receiver.submit(encoded.packet);

        QTRY_VERIFY_WITH_TIMEOUT(!errors.isEmpty(), 2000);
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().at(1).value<RemoteAudioReceiver::Fault>(),
                 RemoteAudioReceiver::Fault::SpeakerTimingUnavailable);
        receiver.stop();
    }
    void telemetryLifetimeInterruptionsSurviveContextRestart()
    {
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QVERIFY(receiver.start(654, 0));

        const auto baseline = receiver.telemetry();
        QVERIFY(baseline.lifetimeUnderflows);
        QVERIFY(baseline.lifetimeOverflows);
        QCOMPARE(*baseline.lifetimeUnderflows, quint64(0));
        QCOMPARE(*baseline.lifetimeOverflows, quint64(0));

        OpusAudioEncoder encoder;
        const auto encoded = encoder.encode(QVector<float>(3840, 0.1f), 0, 0, 654);
        QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
        receiver.submit(encoded.packet);

        // Deliberately outpace 48 kHz while the real worker drains its WDSP
        // matcher. This exercises the same interruption/restart path that a
        // stalled producer would use, rather than changing matcher counters.
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        // QtTest coalesces GUI timers, which can turn a nominal 1 ms timer
        // into normal-rate consumption. Drive the fake device independently,
        // just as the actual device callback is independent of the GUI loop.
        DeviceThread device([bus](const DeviceThread::StopFlag& stop) {
            // A 15.6 ms scheduler tick would drain less than 48 kHz.
            Test::HighResolutionWait deviceWait;
            while (!stop.stopRequested()) {
                bus->render(480);
                deviceWait.until(std::chrono::steady_clock::now() + std::chrono::milliseconds(1));
            }
        });
        QTRY_VERIFY_WITH_TIMEOUT(receiver.rateMatcherUnderflows() > 0 && !restarts.isEmpty(), 1500);
        device.requestStop();
        device.join();

        // Do not sample the retired context. A restart entirely between
        // telemetry polls must still retain the interruption in the lifetime
        // total while the new context's counters start from zero.
        receiver.stop();
        QVERIFY(receiver.start(654, 1920));
        const auto restarted = receiver.telemetry();
        QVERIFY(restarted.running);
        QCOMPARE(restarted.underflows, 0);
        QCOMPARE(restarted.overflows, 0);
        QVERIFY(restarted.lifetimeUnderflows);
        QVERIFY(*restarted.lifetimeUnderflows > 0);
        QVERIFY(restarted.lifetimeOverflows);
        QCOMPARE(*restarted.lifetimeOverflows, quint64(0));
        receiver.stop();
    }
    void rtpPlaybackLossAndFreshGeneration_data()
    {
        QTest::addColumn<int>("quantum");
        QTest::newRow("480 frames") << 480;
        QTest::newRow("1024 frames") << 1024;
        QTest::newRow("2048 frames") << 2048;
    }
    void rtpPlaybackLossAndFreshGeneration()
    {
        QFETCH(int, quantum);
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        bus->callbackFrames = quantum;
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(123, 0));
        OpusAudioEncoder encoder;
        QTimer device;
        device.setTimerType(Qt::PreciseTimer);
        device.setInterval(1);
        QElapsedTimer deviceClock;
        deviceClock.start();
        quint64 renderedFrames = 0;
        connect(&device, &QTimer::timeout, this, [&] {
            const quint64 due = quint64(deviceClock.nsecsElapsed()) * 48000 / 1'000'000'000;
            while (due >= renderedFrames + quint64(quantum)) {
                bus->render(quantum);
                renderedFrames += quint64(quantum);
            }
        });
        device.start();
        int packet = 0;
        QByteArray retired;
        QTimer source;
        source.setTimerType(Qt::PreciseTimer);
        source.setInterval(1);
        QElapsedTimer sourceClock;
        sourceClock.start();
        connect(&source, &QTimer::timeout, this, [&] {
            // QTest event-loop wakeups can coalesce timer expirations. Keep
            // the producer at 48 kHz instead of slowing it to callback count.
            const int duePackets = int(sourceClock.elapsed() / 40);
            while (packet < duePackets) {
            QVector<float> pcm(3840);
            for (int i = 0; i < 1920; ++i) {
                const double t = double(packet * 1920 + i) / 48000;
                pcm[2*i] = float(0.2 * std::sin(t * 2 * 3.141592653589793 * 997));
                pcm[2*i+1] = float(0.2 * std::sin(t * 2 * 3.141592653589793 * 1703));
            }
            const auto encoded = encoder.encode(pcm, quint16(packet), quint32(packet) * 1920u, 123);
            if (packet != 8) { receiver.submit(encoded.packet); }
            if (packet == 5) { retired = encoded.packet; receiver.submit(encoded.packet); }
            ++packet;
            }
        });
        source.start();
        QTRY_VERIFY_WITH_TIMEOUT(receiver.decodedPackets() >= 24 || !errors.isEmpty()
                                 || !restarts.isEmpty(), 3000);
        QVERIFY2(errors.isEmpty(), errors.isEmpty() ? "" : qPrintable(errors.first().first().toString()));
        QVERIFY2(restarts.isEmpty(), restarts.isEmpty() ? "" : qPrintable(restarts.first().first().toString()));
        QVERIFY(receiver.concealedPackets() >= 1);
        // Packet 8 was never submitted: exactly one real gap. Packet 5's
        // duplicate is not a gap, so it must not inflate missingPackets.
        const auto lossTelemetry = receiver.telemetry();
        QCOMPARE(lossTelemetry.missingPackets, quint64(1));
        QVERIFY(lossTelemetry.expectedPackets >= quint64(24));
        QVERIFY(lossTelemetry.arrivalJitterMs.has_value());
        QCOMPARE(errors.count(), 0);
        QCOMPARE(restarts.count(), 0);
        source.stop();
        receiver.stop();
        QCOMPARE(bus->outputPacing()->queuedFrames, 0);
        const int peak = bus->peakQueued;
        const int target = qMax(960, quantum + 480);
        QVERIFY(peak >= target && peak < target + 480);
        QCOMPARE(receiver.rateMatcherUnderflows(), 0);
        QCOMPARE(receiver.rateMatcherOverflows(), 0);
        double l = 0, r = 0, lr = 0;
        for (int i = 0; i + 1 < bus->heard.size(); i += 2) {
            l += double(bus->heard[i]) * bus->heard[i];
            r += double(bus->heard[i+1]) * bus->heard[i+1];
            lr += double(bus->heard[i]) * bus->heard[i+1];
        }
        qInfo() << "Playback stereo energies/correlation" << l << r << lr / std::sqrt(l * r);
        QVERIFY(l > 100 && r > 100);
        // The pinned 24 kbit/s Opus profile couples these two tones at
        // correlation ~0.104 even in direct decode. Measure the contract
        // (left/right placement) instead of imposing lossless correlation.
        const auto toneAmplitude = [&](int channel, double hz) {
            double real = 0, imag = 0;
            for (int i = channel; i < bus->heard.size(); i += 2) {
                const double phase = 2 * 3.141592653589793 * hz * (i / 2) / 48000;
                real += bus->heard[i] * std::cos(phase);
                imag += bus->heard[i] * std::sin(phase);
            }
            return std::hypot(real, imag);
        };
        QVERIFY(toneAmplitude(0, 997) > 8 * toneAmplitude(1, 997));
        QVERIFY(toneAmplitude(1, 1703) > 8 * toneAmplitude(0, 1703));
        QVERIFY(receiver.start(123, quint32(packet) * 1920u));
        const auto restartedTelemetry = receiver.telemetry();
        QCOMPARE(restartedTelemetry.missingPackets, quint64(0));
        QCOMPARE(restartedTelemetry.expectedPackets, quint64(0));
        QVERIFY(!restartedTelemetry.arrivalJitterMs.has_value());
        receiver.submit(retired); // Previous generation cannot be decoded.
        QTest::qWait(100);
        QCOMPARE(receiver.decodedPackets(), quint64(0));
        QCOMPARE(bus->outputPacing()->queuedFrames, 0);
        receiver.stop();
        device.stop();
    }
    void arrivalBurstsRemainBounded_data()
    {
        QTest::addColumn<int>("packets");
        QTest::newRow("three packets") << 3;
        QTest::newRow("eight packets") << 8;
    }
    void arrivalBurstsRemainBounded()
    {
        QFETCH(int, packets);
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(12, 0));
        OpusAudioEncoder encoder;
        for (int block = 0; block < packets; ++block) {
            QVector<float> pcm(3840);
            for (int i = 0; i < 1920; ++i) {
                pcm[2*i] = pcm[2*i+1] = 0.2f * float(std::sin(
                    (block * 1920 + i) * 2 * 3.141592653589793 * 997 / 48000));
            }
            const auto encoded = encoder.encode(pcm, quint16(block), quint32(block * 1920), 12);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            receiver.submit(encoded.packet); // Same arrival burst, no sleeps.
        }
        QTimer device;
        device.setTimerType(Qt::PreciseTimer);
        device.setInterval(10);
        connect(&device, &QTimer::timeout, this, [bus] { bus->render(480); });
        device.start();
        QTRY_COMPARE_WITH_TIMEOUT(receiver.decodedPackets(), quint64(packets), 1000);
        receiver.stop();
        device.stop();
        QCOMPARE(errors.count(), 0);
        QCOMPARE(restarts.count(), 0);
        QCOMPARE(receiver.rateMatcherOverflows(), 0);
        QCOMPARE(receiver.rateMatcherUnderflows(), 0);
        QCOMPARE(bus->outputPacing()->queuedFrames, 0);
    }

    // Live R3 playback showed a production-rate Core (25 packets/s, no send
    // rejection) while the GUI restarted after admitted packets arrived with
    // 100-151 ms maximum gaps and occasional two-packet callback batches.
    // Exercise that reachable arrival shape through the actual Opus decoder,
    // jitter buffer, WDSP rate matcher, AudioEngine, and a 128-frame device
    // clock. The interval cycle still averages exactly 40 ms, so this does
    // not replace the producer-clock contract with a faster test source.
    void delayedCoalescedArrivalsKeepPlaybackContinuous()
    {
        constexpr quint32 kSsrc = 731;
        constexpr int kPackets = 100;
        constexpr int kDroppedPacket = 57;
        constexpr int kCallbackFrames = 128;

        OpusAudioEncoder encoder;
        QVector<QByteArray> packets;
        packets.reserve(kPackets);
        const QVector<float> pcm(3840, 0.1f);
        for (int packet = 0; packet < kPackets; ++packet) {
            const auto encoded = encoder.encode(
                pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            packets.append(encoded.packet);
        }

        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        bus->callbackFrames = kCallbackFrames;
        engine.setSpeakersBusForTest(std::move(sink));

        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0));

        // The callback is independent of the Qt event loop, as a real audio
        // device is. Integer nanosecond deadlines preserve 48 kHz over the
        // whole run instead of accumulating a rounded 2.667 ms sleep error.
        // Keep the device callback's scheduling evidence separate from the
        // source and receiver worker: this device has its own thread.
        std::atomic<qint64> maxDeviceWakeGapNs{0};
        DeviceThread device([bus, callbackFrames = kCallbackFrames, &maxDeviceWakeGapNs](
                                const DeviceThread::StopFlag& stop) {
            using Clock = std::chrono::steady_clock;
            const auto started = Clock::now();
            auto previousWake = started;
            quint64 callback = 1;
            while (!stop.stopRequested()) {
                const auto deadline = started + std::chrono::nanoseconds(
                    callback * quint64(callbackFrames) * 1'000'000'000ull
                    / 48'000ull);
                std::this_thread::sleep_until(deadline);
                if (stop.stopRequested()) {
                    break;
                }
                const auto wake = Clock::now();
                const qint64 gapNs =
                    std::chrono::duration_cast<std::chrono::nanoseconds>(wake - previousWake)
                        .count();
                maxDeviceWakeGapNs.store(std::max(maxDeviceWakeGapNs.load(), gapNs));
                previousWake = wake;
                bus->render(callbackFrames);
                ++callback;
            }
        });

        // Every 20 inter-packet intervals are:
        //   17 * 40 ms, 100 ms, 0 ms, 20 ms = 800 ms.
        // This is still exactly 25 packets/s over each cycle, but it includes
        // the live 100 ms gap and coalesced pair. One omitted RTP timestamp
        // additionally proves the existing bounded PLC path remains viable.
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        qint64 arrivalMs = 0;
        qint64 maxSourceDeadlineLateNs = 0;
        qint64 maxSourceGapNs = 0;
        auto previousSource = started;
        for (int packet = 0; packet < kPackets; ++packet) {
            if (packet > 0) {
                const int phase = packet % 20;
                arrivalMs += phase == 18 ? 100
                    : phase == 19 ? 0
                    : phase == 0 ? 20
                    : 40;
            }
            const auto deadline = started + std::chrono::milliseconds(arrivalMs);
            std::this_thread::sleep_until(deadline);
            const auto submittedAt = Clock::now();
            const qint64 lateNs =
                std::chrono::duration_cast<std::chrono::nanoseconds>(submittedAt - deadline)
                    .count();
            const qint64 gapNs =
                std::chrono::duration_cast<std::chrono::nanoseconds>(submittedAt - previousSource)
                    .count();
            maxSourceDeadlineLateNs = std::max(maxSourceDeadlineLateNs, lateNs);
            maxSourceGapNs = std::max(maxSourceGapNs, gapNs);
            previousSource = submittedAt;
            if (packet != kDroppedPacket) {
                receiver.submit(packets.at(packet));
            }
        }

        // Sample as soon as every valid packet and the one deliberate loss
        // have traversed the real decoder. This proves that demand release did
        // not skip a valid frame, without leaving an empty stream running long
        // enough to manufacture additional end-of-test PLC.
        RemoteAudioReceiverTelemetry telemetry;
        bool completed = false;
        const auto completionDeadline = Clock::now() + std::chrono::seconds(1);
        while (Clock::now() < completionDeadline) {
            telemetry = receiver.telemetry();
            // Extra PLC already violates the final exact-one assertion.
            // Stop here so the finite source's later no-packet restart does
            // not obscure the first failure under load.
            if (telemetry.concealedPackets > 1) {
                break;
            }
            if (!receiver.isRunning()) {
                break;
            }
            if (telemetry.acceptedPackets == quint64(kPackets - 1)
                && telemetry.decodedPackets >= quint64(kPackets - 1)
                && telemetry.concealedPackets >= 1) {
                completed = true;
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        device.requestStop();
        device.join();
        QCoreApplication::processEvents();
        const bool runningAtSnapshot = receiver.isRunning();
        receiver.stop();

        const QString restartReason = restarts.isEmpty()
            ? QStringLiteral("none")
            : restarts.first().first().toString();
        const QString evidence = QStringLiteral(
            "running=%1 accepted=%2 decoded=%3 plc=%4 underflows=%5 "
            "overflows=%6 restarts=%7 errors=%8 queued=%9 reason=%10 "
            "sourceLateMs=%11 sourceGapMs=%12 deviceWakeGapMs=%13 "
            "workerWakeGapMs=%14 late=%15 missing=%16 interruptions=%17")
            .arg(runningAtSnapshot).arg(telemetry.acceptedPackets)
            .arg(telemetry.decodedPackets).arg(telemetry.concealedPackets)
            .arg(receiver.rateMatcherUnderflows())
            .arg(receiver.rateMatcherOverflows()).arg(restarts.count())
            .arg(errors.count())
            .arg(bus->outputPacing() ? bus->outputPacing()->queuedFrames : -1)
            .arg(restartReason)
            .arg(double(maxSourceDeadlineLateNs) / 1e6, 0, 'f', 1)
            .arg(double(maxSourceGapNs) / 1e6, 0, 'f', 1)
            .arg(double(maxDeviceWakeGapNs.load()) / 1e6, 0, 'f', 1)
            .arg(telemetry.maxWorkerWakeGapMs, 0, 'f', 1)
            .arg(telemetry.latePackets).arg(telemetry.missingPackets)
            .arg(telemetry.linkInterruptions);
        QVERIFY2(telemetry.concealedPackets <= 1, qPrintable(evidence));
        QVERIFY2(completed && runningAtSnapshot, qPrintable(evidence));
        QCOMPARE(telemetry.acceptedPackets, quint64(kPackets - 1));
        QCOMPARE(telemetry.decodedPackets, quint64(kPackets - 1));
        QCOMPARE(telemetry.concealedPackets, quint64(1));
        // The one deliberately withheld packet (index kDroppedPacket) is a
        // real gap; the live 100 ms/0 ms coalesced arrival pattern is
        // spacing, never counted as loss.
        QCOMPARE(telemetry.missingPackets, quint64(1));
        QVERIFY(telemetry.arrivalJitterMs.has_value());
        QVERIFY2(*telemetry.arrivalJitterMs > 5.0,
                 qPrintable(QStringLiteral("arrivalJitterMs=%1").arg(*telemetry.arrivalJitterMs)));
        QCOMPARE(receiver.rateMatcherUnderflows(), 0);
        QCOMPARE(receiver.rateMatcherOverflows(), 0);
        QCOMPARE(restarts.count(), 0);
        QCOMPARE(errors.count(), 0);
    }

    // Live connect evidence (2026-09-22): the GUI owner drained 63 RTP packets
    // in one batch about 2.5 s after the session started, the receiver raised
    // its arrival-queue overflow and audio restarted before it was ever heard.
    // A backlog that arrives before playback begins is trimmed to its newest
    // packet instead, and playback continues from there without a restart.
    void connectBacklogStartsPlaybackWithoutRestart()
    {
        constexpr quint32 kSsrc = 842;
        constexpr int kBacklog = 63;
        constexpr int kFollowing = 25;
        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        QVector<QByteArray> packets;
        for (int packet = 0; packet < kBacklog + kFollowing; ++packet) {
            const auto encoded = encoder.encode(
                pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            packets.append(encoded.packet);
        }

        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        // Hold the worker at its first pacing read so the whole backlog has
        // crossed submit() before the worker sees any of it, as when the GUI
        // owner drains a connect-time batch in one pass.
        bus->blockOutputPacingAfterCallsForTesting(1);
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        struct ReleasePacingGate {
            PacedAudioBus* bus;
            ~ReleasePacingGate() { bus->releaseOutputPacingGateForTesting(); }
        } releaseGate{bus};
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0));
        QVERIFY(bus->waitForOutputPacingGateForTesting(std::chrono::milliseconds(250)));
        for (int packet = 0; packet < kBacklog; ++packet) {
            receiver.submit(packets.at(packet));
        }

        DeviceThread device([bus](const DeviceThread::StopFlag& stop) {
            using Clock = std::chrono::steady_clock;
            const auto started = Clock::now();
            quint64 callback = 1;
            while (!stop.stopRequested()) {
                std::this_thread::sleep_until(started + std::chrono::nanoseconds(
                    callback * 480ull * 1'000'000'000ull / 48'000ull));
                if (stop.stopRequested()) { break; }
                bus->render(480);
                ++callback;
            }
        });
        bus->releaseOutputPacingGateForTesting();

        // The producer continues at its normal 40 ms cadence after the batch.
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        for (int packet = kBacklog; packet < kBacklog + kFollowing; ++packet) {
            std::this_thread::sleep_until(
                started + std::chrono::milliseconds(40 * (packet - kBacklog + 1)));
            receiver.submit(packets.at(packet));
        }
        RemoteAudioReceiverTelemetry telemetry;
        const auto deadline = Clock::now() + std::chrono::seconds(1);
        while (Clock::now() < deadline) {
            telemetry = receiver.telemetry();
            if (!receiver.isRunning()
                || telemetry.decodedPackets >= quint64(1 + kFollowing)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        device.requestStop();
        device.join();
        QCoreApplication::processEvents();
        const bool running = receiver.isRunning();
        receiver.stop();

        const QString evidence = QStringLiteral("running=%1 restarts=%2 reason=%3")
            .arg(running).arg(restarts.count())
            .arg(restarts.isEmpty() ? QStringLiteral("none")
                                    : restarts.first().first().toString());
        QVERIFY2(running && restarts.isEmpty(), qPrintable(evidence));
        QCOMPARE(errors.count(), 0);
        // Only the newest backlog packet is kept; every older one is counted
        // as discarded at start, and the kept packet onward is continuous.
        QCOMPARE(telemetry.startDiscardedPackets, quint64(kBacklog - 1));
        QCOMPARE(telemetry.acceptedPackets, quint64(1 + kFollowing));
        QCOMPARE(telemetry.decodedPackets, quint64(1 + kFollowing));
        QCOMPARE(telemetry.concealedPackets, quint64(0));
        QCOMPARE(telemetry.latePackets, quint64(0));
        QCOMPARE(telemetry.missingPackets, quint64(0));
        QCOMPARE(telemetry.expectedPackets, quint64(1 + kFollowing));
        QCOMPARE(receiver.rateMatcherUnderflows(), 0);
        QCOMPARE(receiver.rateMatcherOverflows(), 0);
    }

    // The owner's connect-time batch can straddle the worker's first wake:
    // a few packets are admitted, then the rest of the backlog arrives before
    // anything has been released for playback. That remainder must neither
    // overflow the arrival queue nor fall outside the jitter window (the
    // "fresh context after a stream gap [jitterPackets=8]" restart).
    void backlogAfterFirstAdmissionStillStartsWithoutRestart()
    {
        constexpr quint32 kSsrc = 843;
        constexpr int kFirst = 3;
        constexpr int kBacklog = 63;
        constexpr int kFollowing = 25;
        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        QVector<QByteArray> packets;
        for (int packet = 0; packet < kBacklog + kFollowing; ++packet) {
            const auto encoded = encoder.encode(
                pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            packets.append(encoded.packet);
        }

        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        struct ReleasePacingGate {
            PacedAudioBus* bus;
            ~ReleasePacingGate() { bus->releaseOutputPacingGateForTesting(); }
        } releaseGate{bus};
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0));
        for (int packet = 0; packet < kFirst; ++packet) {
            receiver.submit(packets.at(packet));
        }
        using Clock = std::chrono::steady_clock;
        const auto admitDeadline = Clock::now() + std::chrono::milliseconds(250);
        while (receiver.telemetry().acceptedPackets == 0 && Clock::now() < admitDeadline) {
            std::this_thread::sleep_for(std::chrono::microseconds(200));
        }
        QVERIFY(receiver.telemetry().acceptedPackets > 0);
        // Hold the worker at its next pacing read, well inside the 80 ms
        // jitter hold, so the rest of the batch arrives before any release.
        bus->blockNextOutputPacingForTesting();
        QVERIFY(bus->waitForOutputPacingGateForTesting(std::chrono::milliseconds(250)));
        QCOMPARE(receiver.decodedPackets(), quint64(0));
        for (int packet = kFirst; packet < kBacklog; ++packet) {
            receiver.submit(packets.at(packet));
        }

        DeviceThread device([bus](const DeviceThread::StopFlag& stop) {
            const auto started = Clock::now();
            quint64 callback = 1;
            while (!stop.stopRequested()) {
                std::this_thread::sleep_until(started + std::chrono::nanoseconds(
                    callback * 480ull * 1'000'000'000ull / 48'000ull));
                if (stop.stopRequested()) { break; }
                bus->render(480);
                ++callback;
            }
        });
        bus->releaseOutputPacingGateForTesting();

        const auto started = Clock::now();
        for (int packet = kBacklog; packet < kBacklog + kFollowing; ++packet) {
            std::this_thread::sleep_until(
                started + std::chrono::milliseconds(40 * (packet - kBacklog + 1)));
            receiver.submit(packets.at(packet));
        }
        RemoteAudioReceiverTelemetry telemetry;
        const auto deadline = Clock::now() + std::chrono::seconds(1);
        while (Clock::now() < deadline) {
            telemetry = receiver.telemetry();
            if (!receiver.isRunning()
                || telemetry.decodedPackets >= quint64(1 + kFollowing)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        device.requestStop();
        device.join();
        QCoreApplication::processEvents();
        const bool running = receiver.isRunning();
        receiver.stop();

        const QString evidence = QStringLiteral("running=%1 restarts=%2 reason=%3")
            .arg(running).arg(restarts.count())
            .arg(restarts.isEmpty() ? QStringLiteral("none")
                                    : restarts.first().first().toString());
        QVERIFY2(running && restarts.isEmpty(), qPrintable(evidence));
        QCOMPARE(errors.count(), 0);
        // Whether an older packet was admitted, still queued or dropped on
        // arrival, everything before the newest backlog packet is discarded
        // at start and never heard; loss accounting restarts with the kept one.
        QCOMPARE(telemetry.startDiscardedPackets, quint64(kBacklog - 1));
        // Fix wave M1: packets admitted and then discarded at start count as
        // discarded, not admitted, so the two counts reconcile.
        QCOMPARE(telemetry.acceptedPackets, quint64(1 + kFollowing));
        QCOMPARE(telemetry.decodedPackets, quint64(1 + kFollowing));
        QCOMPARE(telemetry.concealedPackets, quint64(0));
        QCOMPARE(telemetry.missingPackets, quint64(0));
        QCOMPARE(telemetry.expectedPackets, quint64(1 + kFollowing));
        QCOMPARE(receiver.rateMatcherUnderflows(), 0);
        QCOMPARE(receiver.rateMatcherOverflows(), 0);
    }

    // Fix wave, Important 3: once playback has begun the start phase is over
    // and the normal overflow rule applies again: a burst larger than the
    // arrival queue after the first decoded packet is not trimmed as a
    // connect backlog. R-R3-21: nor does it ask the Core for a fresh
    // context; the packets past the bound are dropped at the door and
    // concealed, and the stream plays on, counted as a local re-anchor.
    void burstAfterPlaybackStartsPlaysOnWithoutRestart()
    {
        constexpr quint32 kSsrc = 845;
        constexpr int kFirst = 3;
        constexpr int kBurst = AudioJitterBuffer::windowPackets(
            AudioJitterBuffer::kDefaultPacketDurationNs) + 4;
        constexpr int kAfter = 25; // the stream goes on after the burst
        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        QVector<QByteArray> packets;
        for (int packet = 0; packet < kFirst + kBurst + kAfter; ++packet) {
            const auto encoded = encoder.encode(
                pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            packets.append(encoded.packet);
        }

        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        struct ReleasePacingGate {
            PacedAudioBus* bus;
            ~ReleasePacingGate() { bus->releaseOutputPacingGateForTesting(); }
        } releaseGate{bus};
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0));

        using Clock = std::chrono::steady_clock;
        DeviceThread device([bus](const DeviceThread::StopFlag& stop) {
            const auto started = Clock::now();
            quint64 callback = 1;
            while (!stop.stopRequested()) {
                std::this_thread::sleep_until(started + std::chrono::nanoseconds(
                    callback * 480ull * 1'000'000'000ull / 48'000ull));
                if (stop.stopRequested()) { break; }
                bus->render(480);
                ++callback;
            }
        });
        for (int packet = 0; packet < kFirst; ++packet) {
            receiver.submit(packets.at(packet));
        }
        const auto playDeadline = Clock::now() + std::chrono::seconds(1);
        while (receiver.decodedPackets() == 0 && Clock::now() < playDeadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        QVERIFY(receiver.decodedPackets() >= 1);
        const quint64 startDiscarded = receiver.telemetry().startDiscardedPackets;

        // Hold the worker at its next pacing read so the whole burst lands
        // in the arrival queue before it can drain any of it.
        bus->blockNextOutputPacingForTesting();
        QVERIFY(bus->waitForOutputPacingGateForTesting(std::chrono::milliseconds(250)));
        for (int packet = kFirst; packet < kFirst + kBurst; ++packet) {
            receiver.submit(packets.at(packet));
        }
        bus->releaseOutputPacingGateForTesting();
        const auto after = Clock::now();
        for (int packet = kFirst + kBurst; packet < kFirst + kBurst + kAfter; ++packet) {
            std::this_thread::sleep_until(
                after + std::chrono::milliseconds(40 * (packet - kFirst - kBurst + 1)));
            receiver.submit(packets.at(packet));
        }
        QCoreApplication::processEvents();
        QVERIFY(receiver.telemetry().burstDroppedPackets >= 1);
        QVERIFY(receiver.telemetry().linkInterruptions >= 1);
        // The stream plays through to its last packet. What the window
        // could not hold was dropped oldest first to bound the delay.
        const quint32 end = quint32(kFirst + kBurst + kAfter) * 1920u;
        QTRY_VERIFY_WITH_TIMEOUT((receiver.telemetry().release
                                  && receiver.telemetry().release->rtpTimestamp == end)
                                 || !restarts.isEmpty(), 2000);
        device.requestStop();
        device.join();
        QCoreApplication::processEvents();
        QVERIFY2(restarts.isEmpty(),
                 restarts.isEmpty() ? "" : qPrintable(restarts.first().first().toString()));
        QVERIFY(receiver.isRunning());
        QVERIFY(receiver.decodedPackets() > quint64(kFirst));
        QCOMPARE(receiver.telemetry().startDiscardedPackets, startDiscarded);
        QCOMPARE(errors.count(), 0);
        receiver.stop();
    }

    // A backlog paced just slowly enough for the worker to keep up never
    // overflows the arrival queue, but before any release it fills the
    // eight-packet jitter window and the ninth packet used to force a "fresh
    // context after a stream gap [jitterPackets=8]" restart at connect.
    void pacedBacklogBeforePlaybackStaysInsideJitterWindow()
    {
        constexpr quint32 kSsrc = 844;
        constexpr int kBacklog = 30;
        constexpr int kFollowing = 25;
        constexpr int kTotal = kBacklog + kFollowing;
        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        QVector<QByteArray> packets;
        for (int packet = 0; packet < kTotal; ++packet) {
            const auto encoded = encoder.encode(
                pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            packets.append(encoded.packet);
        }

        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0));
        DeviceThread device([bus](const DeviceThread::StopFlag& stop) {
            using Clock = std::chrono::steady_clock;
            const auto started = Clock::now();
            quint64 callback = 1;
            while (!stop.stopRequested()) {
                std::this_thread::sleep_until(started + std::chrono::nanoseconds(
                    callback * 480ull * 1'000'000'000ull / 48'000ull));
                if (stop.stopRequested()) { break; }
                bus->render(480);
                ++callback;
            }
        });

        // 1 ms apart: the whole backlog lands inside the 80 ms jitter hold.
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        for (int packet = 0; packet < kBacklog; ++packet) {
            std::this_thread::sleep_until(started + std::chrono::milliseconds(packet));
            receiver.submit(packets.at(packet));
        }
        const auto following = Clock::now();
        for (int packet = kBacklog; packet < kTotal; ++packet) {
            std::this_thread::sleep_until(
                following + std::chrono::milliseconds(40 * (packet - kBacklog + 1)));
            receiver.submit(packets.at(packet));
        }
        RemoteAudioReceiverTelemetry telemetry;
        const auto deadline = Clock::now() + std::chrono::seconds(1);
        while (Clock::now() < deadline) {
            telemetry = receiver.telemetry();
            if (!receiver.isRunning()
                || telemetry.decodedPackets + telemetry.startDiscardedPackets
                           + telemetry.trimmedPackets
                    >= quint64(kTotal)) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        device.requestStop();
        device.join();
        QCoreApplication::processEvents();
        const bool running = receiver.isRunning();
        receiver.stop();

        const QString evidence = QStringLiteral("running=%1 restarts=%2 reason=%3")
            .arg(running).arg(restarts.count())
            .arg(restarts.isEmpty() ? QStringLiteral("none")
                                    : restarts.first().first().toString());
        QVERIFY2(running && restarts.isEmpty(), qPrintable(evidence));
        QCOMPARE(errors.count(), 0);
        // Every packet is either discarded before playback or played; none
        // is concealed or reported missing. Load findings 2: the backlog's
        // tail left standing past the start (about 200 ms queued, the
        // matcher full) is a standing excess; after a receive-worker stall
        // (a loaded computer) it is shed 40 ms at a time once it has stood
        // a second, and a packet so shed is counted trimmed.
        QVERIFY(telemetry.startDiscardedPackets > 0);
        QCOMPARE(telemetry.decodedPackets + telemetry.startDiscardedPackets
                     + telemetry.trimmedPackets,
                 quint64(kTotal));
        QCOMPARE(telemetry.trimmedPackets, telemetry.skippedIntervals);
        QCOMPARE(telemetry.concealedPackets, quint64(0));
        QCOMPARE(telemetry.missingPackets, quint64(0));
        QCOMPARE(receiver.rateMatcherUnderflows(), 0);
        QCOMPARE(receiver.rateMatcherOverflows(), 0);
    }

    // R-R3-23: a lossless context plays 4 ms L16 packets through the same
    // jitter queue, rate matcher and speaker. A lost packet is 4 ms of
    // silence, counted as a gap; packets of the other profile are refused
    // at the header; the stereo placement is exact.
    void losslessPlaybackLossBecomesSilence()
    {
        constexpr quint32 kSsrc = 432;
        constexpr int kLost = 60;
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));
        QCOMPARE(receiver.profile(), RemoteAudioProfile::Lossless);

        // An Opus packet is not this context's audio.
        OpusAudioEncoder encoder;
        const auto opus = encoder.encode(QVector<float>(3840, 0.1f), 0, 0, kSsrc);
        QCOMPARE(opus.status, OpusAudioCodecStatus::Accepted);
        receiver.submit(opus.packet);
        QCOMPARE(receiver.telemetry().rejectedHeaders, quint64(1));

        QTimer device;
        device.setTimerType(Qt::PreciseTimer);
        device.setInterval(1);
        QElapsedTimer deviceClock;
        deviceClock.start();
        quint64 renderedFrames = 0;
        connect(&device, &QTimer::timeout, this, [&] {
            const quint64 due = quint64(deviceClock.nsecsElapsed()) * 48000 / 1'000'000'000;
            while (due >= renderedFrames + 480) {
                bus->render(480);
                renderedFrames += 480;
            }
        });
        device.start();
        int packet = 0;
        QTimer source;
        source.setTimerType(Qt::PreciseTimer);
        source.setInterval(1);
        QElapsedTimer sourceClock;
        sourceClock.start();
        connect(&source, &QTimer::timeout, this, [&] {
            const int duePackets = int(sourceClock.elapsed() / 4);
            while (packet < duePackets) {
                const QByteArray next = losslessTonePacket(packet, kSsrc);
                if (packet != kLost) { receiver.submit(next); }
                if (packet == 20) { receiver.submit(next); } // a duplicate is no gap
                ++packet;
            }
        });
        source.start();
        QTRY_VERIFY_WITH_TIMEOUT(receiver.decodedPackets() >= 300 || !errors.isEmpty()
                                 || !restarts.isEmpty(), 5000);
        source.stop();
        QVERIFY2(errors.isEmpty(), errors.isEmpty() ? "" : qPrintable(errors.first().first().toString()));
        QVERIFY2(restarts.isEmpty(), restarts.isEmpty() ? "" : qPrintable(restarts.first().first().toString()));
        const auto telemetry = receiver.telemetry();
        QCOMPARE(telemetry.missingPackets, quint64(1));
        QCOMPARE(telemetry.duplicatePackets, quint64(1));
        QVERIFY(telemetry.concealedPackets >= 1);
        QCOMPARE(telemetry.rejectedHeaders, quint64(1));
        QVERIFY(telemetry.expectedPackets >= quint64(300));
        // Valid lossless payload is counted: 768 bytes a packet.
        QVERIFY(telemetry.receivedAudioPayloadBytes
                >= telemetry.acceptedPackets * quint64(PcmAudioCodecConfig::kPayloadBytes));
        QCOMPARE(receiver.rateMatcherUnderflows(), 0);
        QCOMPARE(receiver.rateMatcherOverflows(), 0);
        receiver.stop();
        device.stop();

        // Placement: each tone stays on its own side, far more cleanly than
        // Opus allows (arrivalBurstsRemainBounded and the Opus tests use 8x).
        const auto toneAmplitude = [&](int channel, double hz) {
            double real = 0, imag = 0;
            for (int i = channel; i < bus->heard.size(); i += 2) {
                const double phase = 2 * 3.141592653589793 * hz * (i / 2) / 48000;
                real += bus->heard[i] * std::cos(phase);
                imag += bus->heard[i] * std::sin(phase);
            }
            return std::hypot(real, imag);
        };
        QVERIFY(toneAmplitude(0, 997) > 100 * toneAmplitude(1, 997));
        QVERIFY(toneAmplitude(1, 1703) > 100 * toneAmplitude(0, 1703));
        // The lost packet is heard as silence: a run of near-zero samples on
        // both sides far longer than any zero crossing of the tones.
        int longestQuiet = 0;
        int quiet = 0;
        for (int i = 0; i + 1 < bus->heard.size(); i += 2) {
            const bool silent = std::abs(bus->heard[i]) < 0.01f && std::abs(bus->heard[i + 1]) < 0.01f;
            quiet = silent ? quiet + 1 : 0;
            longestQuiet = std::max(longestQuiet, quiet);
        }
        QVERIFY2(longestQuiet >= 100, qPrintable(QString::number(longestQuiet)));

        // An Opus context refuses lossless packets at the header.
        QVERIFY(receiver.start(kSsrc, 0));
        QCOMPARE(receiver.profile(), RemoteAudioProfile::Opus);
        receiver.submit(losslessTonePacket(0, kSsrc));
        QCOMPARE(receiver.telemetry().rejectedHeaders, quint64(1));
        receiver.stop();
    }

    // R-R3-43: a receiver for an app, with no speaker at all (no
    // AudioEngine, so none can be opened). Packets reordered on the network
    // come out in stream order, paced by their arrival (the Core's clock),
    // and a lost packet is concealed (Opus) or silence (lossless). Nothing
    // asks for a restart.
    // R-R3-43: a receiver stream's sink. The Core sends compressed receiver
    // streams at 48 kbit/s fullband; the receiver is never told a rate, so a
    // window built before that change plays them exactly as it plays 24
    // kbit/s ("opus48" beside "opus").
    void pcmSinkPlaysInOrderWithoutASpeaker_data()
    {
        QTest::addColumn<bool>("lossless");
        QTest::addColumn<int>("opusBitrate");
        QTest::newRow("lossless") << true << 0;
        QTest::newRow("opus") << false << 24'000;
        QTest::newRow("opus48") << false << 48'000;
    }
    void pcmSinkPlaysInOrderWithoutASpeaker()
    {
        QFETCH(bool, lossless);
        QFETCH(int, opusBitrate);
        constexpr quint32 kSsrc = 0x4e520001;
        const int packets = lossless ? 60 : 12;
        const int lost = lossless ? 30 : 7;
        const int packetMs = lossless ? 4 : 40;
        const int packetFrames = lossless ? PcmAudioCodecConfig::kPacketFrames : 1920;
        CollectedPcm collected;
        RemoteAudioReceiver receiver(RemoteAudioReceiver::PcmSinkMode{collected.sink()});
        QVERIFY(receiver.isPcmSink());
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0, lossless ? RemoteAudioProfile::Lossless
                                                  : RemoteAudioProfile::Opus));
        QVERIFY(receiver.isRunning());

        // Each packet is louder than the last, so the order is audible.
        const auto level = [lossless](int packet) {
            return lossless ? float(packet + 1) / 1024.0f : 0.02f * float(packet + 1);
        };
        OpusAudioCodecConfig codecConfig;
        if (!lossless) { codecConfig.bitrate = opusBitrate; }
        OpusAudioEncoder encoder(codecConfig);
        QVERIFY(lossless || encoder.isReady());
        QList<QByteArray> wire;
        for (int packet = 0; packet < packets; ++packet) {
            if (lossless) {
                wire.append(losslessLevelPacket(packet, kSsrc, level(packet)));
            } else {
                QVector<float> pcm(3840);
                for (int i = 0; i < 1920; ++i) {
                    const double t = double(packet * 1920 + i) / 48000;
                    pcm[2 * i] = pcm[2 * i + 1]
                        = float(level(packet) * std::sin(t * 2 * 3.141592653589793 * 1000));
                }
                const auto encoded = encoder.encode(pcm, quint16(packet),
                                                    quint32(packet) * 1920u, kSsrc);
                QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
                QCOMPARE(encoded.packetInfo.bandwidth, bandwidthForBitrate(opusBitrate));
                wire.append(encoded.packet);
            }
            QVERIFY(!wire.constLast().isEmpty());
        }
        // Sent at the stream's own pace; packets 3 and 4 swap on the way
        // (3 lands a quarter packet after 4, well inside the reorder hold,
        // not on its concealment deadline one packet later), and one packet
        // never arrives.
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        const auto at = [&](int slot, int quarter = 0) {
            return started + std::chrono::microseconds(1000 * packetMs * slot + 250 * packetMs * quarter);
        };
        for (int packet = 0; packet < packets; ++packet) {
            if (packet == 3) { continue; }
            std::this_thread::sleep_until(at(packet == 4 ? 3 : packet));
            if (packet != lost) { receiver.submit(wire.at(packet)); }
            if (packet == 4) {
                std::this_thread::sleep_until(at(3, 1));
                receiver.submit(wire.at(3));
            }
        }
        QTRY_VERIFY_WITH_TIMEOUT(collected.count() >= packets || !restarts.isEmpty()
                                 || !errors.isEmpty(), 3000);
        QCOMPARE(errors.count(), 0);
        QCOMPARE(restarts.count(), 0);
        const QList<QVector<float>> blocks = collected.snapshot();
        QVERIFY(blocks.size() >= packets);
        for (int packet = 0; packet < packets; ++packet) {
            QCOMPARE(blocks.at(packet).size(), packetFrames * 2);
        }
        const RemoteAudioReceiverTelemetry telemetry = receiver.telemetry();
        QCOMPARE(telemetry.missingPackets, quint64(1));
        QCOMPARE(telemetry.decodedPackets, quint64(packets - 1));
        QVERIFY(telemetry.concealedPackets >= 1);
        QCOMPARE(telemetry.rejectedHeaders, quint64(0));
        // Frames handed to the sink stand in for a speaker's progress.
        QVERIFY(telemetry.deviceConsumedFrames >= quint64(packets) * quint64(packetFrames));
        QVERIFY(telemetry.lastDeviceProgressAgeMs.has_value());
        QVERIFY(!telemetry.speakerQueuedMs.has_value());
        QVERIFY(!telemetry.driftRatio.has_value());
        QVERIFY(!telemetry.playout.has_value());
        QVERIFY(telemetry.release.has_value());
        if (lossless) {
            // Exactly the sent levels, in stream order, and the lost packet
            // as silence.
            for (int packet = 0; packet < packets; ++packet) {
                const float expected = packet == lost ? 0.0f : level(packet);
                for (float sample : blocks.at(packet)) {
                    QVERIFY2(std::abs(sample - expected) < 1.0f / 16384.0f,
                             qPrintable(QStringLiteral("packet %1: %2, expected %3")
                                            .arg(packet).arg(sample).arg(expected)));
                }
            }
        } else {
            // Louder block by block, the swapped pair included, until the
            // concealed one; Opus does not play silence for it.
            for (int packet = 2; packet < lost; ++packet) {
                QVERIFY2(blockRms(blocks.at(packet)) > blockRms(blocks.at(packet - 1)),
                         qPrintable(QString::number(packet)));
            }
            QVERIFY(blockRms(blocks.at(lost)) > 0.0);
        }
        receiver.stop();
        QVERIFY(!receiver.isRunning());
        // Stopped means stopped: nothing more reaches the sink.
        const qsizetype afterStop = collected.count();
        receiver.submit(wire.constLast());
        QTest::qWait(150);
        QCOMPARE(collected.count(), afterStop);
    }

    // R-R3-43 (risk E3): when the Core goes quiet the sink hears silence
    // for the 500 ms the speaker would have waited, then nothing, and it
    // never asks for a restart, so a retired stream cannot loop. When
    // packets come back, far ahead, it plays them on their own timestamps.
    void pcmSinkIdlesOnSilenceAndResumesWithoutARestart()
    {
        constexpr quint32 kSsrc = 0x4e520002;
        CollectedPcm collected;
        RemoteAudioReceiver receiver(RemoteAudioReceiver::PcmSinkMode{collected.sink()});
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));
        using Clock = std::chrono::steady_clock;
        Test::HighResolutionWait sourceWait;
        const auto sendRun = [&](int first, int count) {
            const auto started = Clock::now();
            for (int i = 0; i < count; ++i) {
                sourceWait.until(started + std::chrono::milliseconds(4 * i));
                receiver.submit(losslessLevelPacket(first + i, kSsrc, 0.25f));
            }
        };
        // Load findings 4: this thread paces the packets on the wall clock,
        // and a starved thread sends some after their interval was
        // concealed (decoded 23, late 2, at load 206 to 299): the sink then
        // plays those intervals as silence and counts the packets late,
        // as it should. The case is about the quiet and the resume, so it
        // waits for every packet to be handled, played or late.
        const auto handled = [&receiver]() {
            const RemoteAudioReceiverTelemetry t = receiver.telemetry();
            return t.decodedPackets + t.latePackets;
        };
        sendRun(0, 25);
        QTRY_VERIFY_WITH_TIMEOUT(handled() >= 25, 2000);
        const quint64 decodedFirst = receiver.telemetry().decodedPackets;
        QVERIFY(decodedFirst > 0);

        // Quiet: silence, then nothing.
        QTest::qWait(900);
        const qsizetype idle = collected.count();
        const RemoteAudioReceiverTelemetry quiet = receiver.telemetry();
        const quint64 concealed = quiet.concealedPackets;
        // The sink conceals on the Core's timeline until 500 ms after the
        // last packet, then idles at its first wake past that point.
        // Load findings 4: a wake that comes late past it idles at once,
        // so the silence handed over ends early (42 intervals at load 35
        // to 60): what the app hears then is less silence, never a restart
        // or audio. The lower bound (200 ms of silence) holds for a worker
        // that kept waking; the upper bound always.
        const QString evidence = QStringLiteral("concealed %1, worker's longest wake gap %2 ms")
                                     .arg(concealed).arg(quiet.maxWorkerWakeGapMs, 0, 'f', 1);
        QVERIFY2(concealed <= 160, qPrintable(evidence));
        if (quiet.maxWorkerWakeGapMs < 200.0) {
            QVERIFY2(concealed >= 50, qPrintable(evidence));
        } else {
            qInfo().noquote() << "silence lower bound not applied:" << evidence;
        }
        QTest::qWait(400);
        QCOMPARE(collected.count(), idle);
        QCOMPARE(receiver.telemetry().concealedPackets, concealed);
        QCOMPARE(restarts.count(), 0);
        QCOMPARE(errors.count(), 0);
        QVERIFY(receiver.isRunning());
        for (const QVector<float>& block : collected.snapshot().mid(25)) {
            for (float sample : block) { QCOMPARE(sample, 0.0f); }
        }

        // The Core sends again, well past the reorder window.
        const quint64 handledFirst = handled();
        sendRun(2000, 25);
        QTRY_VERIFY_WITH_TIMEOUT(handled() >= handledFirst + 25 || !restarts.isEmpty(), 2000);
        QCOMPARE(restarts.count(), 0);
        QCOMPARE(errors.count(), 0);
        // The stream resumes where it is: each of the 25 intervals once, the
        // packet's audio, or silence for one this thread sent too late.
        const quint64 decodedSecond = receiver.telemetry().decodedPackets - decodedFirst;
        QVERIFY(decodedSecond > 0);
        const QList<QVector<float>> blocks = collected.snapshot();
        QVERIFY(blocks.size() >= idle + 25);
        quint64 played = 0;
        for (qsizetype block = idle; block < idle + 25; ++block) {
            const float level = blocks.at(block).constFirst();
            if (std::abs(level - 0.25f) < 1.0f / 16384.0f) {
                ++played;
            } else {
                QCOMPARE(level, 0.0f);
            }
        }
        QCOMPARE(played, decodedSecond);
        receiver.stop();
    }

    // R-R3-21 (review I4): a receiver stream for apps stalls for 200 ms and
    // then delivers what it held back to back. The app hears concealment
    // (silence, lossless) for the intervals that came too late, then the
    // stream again exactly where it belongs: each interval once, no pause,
    // no replay, and the hold stays at 80 ms. The sink's release is paced
    // by the hold alone, so a rewind or a deeper hold there would hand the
    // app a silent pause and then a burst mid-transmission.
    void pcmSinkStallIsConcealedInPlace()
    {
        constexpr quint32 kSsrc = 0x4e520003;
        constexpr int kPackets = 150;         // 600 ms at 4 ms
        constexpr qint64 kStallFromMs = 200;  // packets 50..99 held
        constexpr qint64 kStallToMs = 400;    // and delivered with packet 100
        CollectedPcm collected;
        RemoteAudioReceiver receiver(RemoteAudioReceiver::PcmSinkMode{collected.sink()});
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));
        const auto level = [](int packet) { return float(packet + 1) / 1024.0f; };
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        for (int packet = 0; packet < kPackets; ++packet) {
            const qint64 nominal = qint64(packet) * 4;
            const qint64 at = nominal >= kStallFromMs && nominal < kStallToMs ? kStallToMs : nominal;
            std::this_thread::sleep_until(started + std::chrono::milliseconds(at));
            receiver.submit(losslessLevelPacket(packet, kSsrc, level(packet)));
        }
        QTRY_VERIFY_WITH_TIMEOUT(collected.count() >= kPackets || !restarts.isEmpty()
                                 || !errors.isEmpty(), 3000);
        const RemoteAudioReceiverTelemetry telemetry = receiver.telemetry();
        receiver.stop();
        QCOMPARE(restarts.count(), 0);
        QCOMPARE(errors.count(), 0);
        const QList<QVector<float>> blocks = collected.snapshot();
        QString heard;
        int concealed = 0;
        for (int k = 0; k < kPackets; ++k) {
            const float first = blocks.at(k).constFirst();
            const bool played = std::abs(first - level(k)) < 1.0f / 16384.0f;
            const bool silent = first == 0.0f;
            heard += played ? QLatin1Char('p') : silent ? QLatin1Char('.') : QLatin1Char('?');
            concealed += silent ? 1 : 0;
        }
        const QString evidence = QStringLiteral("heard=%1 late=%2 interruptions=%3 hold=%4")
            .arg(heard).arg(telemetry.latePackets).arg(telemetry.linkInterruptions)
            .arg(telemetry.jitterHoldMs.value_or(-1));
        // Every interval in its own place: the audio, or silence for one
        // that came too late; the stall's silence is one run, and after it
        // the stream plays on in place to its last packet.
        QVERIFY2(!heard.contains(QLatin1Char('?')), qPrintable(evidence));
        QVERIFY2(concealed > 0 && heard.indexOf(QLatin1Char('.')) >= 50, qPrintable(evidence));
        QVERIFY2(heard.lastIndexOf(QLatin1Char('.')) - heard.indexOf(QLatin1Char('.')) + 1
                     == concealed, qPrintable(evidence));
        QVERIFY2(heard.mid(100) == QString(kPackets - 100, QLatin1Char('p')), qPrintable(evidence));
        QVERIFY2(telemetry.latePackets > 0 && telemetry.linkInterruptions > 0, qPrintable(evidence));
        QVERIFY2(telemetry.jitterHoldMs && *telemetry.jitterHoldMs == 80.0, qPrintable(evidence));
    }

    // R-R3-23: the arrival queue is bounded in time, 320 ms, not in packets.
    // A 160 ms stall of lossless packets (forty, five times the old eight-
    // packet bound that restarted after 32 ms) plays on whole. R-R3-21: a
    // stall past 320 ms no longer restarts either; the packets past the
    // bound are dropped at the door and concealed, and the stream plays on.
    void losslessStallIsBoundedInTime_data()
    {
        QTest::addColumn<int>("burst");
        QTest::addColumn<bool>("overflows");
        QTest::newRow("160 ms stall plays on") << 40 << false;
        QTest::newRow("340 ms stall plays on past the bound") << 85 << true;
    }
    void losslessStallIsBoundedInTime()
    {
        QFETCH(int, burst);
        QFETCH(bool, overflows);
        constexpr quint32 kSsrc = 846;
        constexpr int kFirst = 30;
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        struct ReleasePacingGate {
            PacedAudioBus* bus;
            ~ReleasePacingGate() { bus->releaseOutputPacingGateForTesting(); }
        } releaseGate{bus};
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restartSpy(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));

        using Clock = std::chrono::steady_clock;
        DeviceThread device([bus](const DeviceThread::StopFlag& stop) {
            const auto started = Clock::now();
            quint64 callback = 1;
            while (!stop.stopRequested()) {
                std::this_thread::sleep_until(started + std::chrono::nanoseconds(
                    callback * 480ull * 1'000'000'000ull / 48'000ull));
                if (stop.stopRequested()) { break; }
                bus->render(480);
                ++callback;
            }
        });
        // Playback begins on a steady 4 ms stream.
        const auto firstStart = Clock::now();
        for (int packet = 0; packet < kFirst; ++packet) {
            std::this_thread::sleep_until(firstStart + std::chrono::milliseconds(4 * packet));
            receiver.submit(losslessTonePacket(packet, kSsrc));
        }
        const auto playDeadline = Clock::now() + std::chrono::seconds(1);
        while (receiver.decodedPackets() == 0 && Clock::now() < playDeadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        QVERIFY(receiver.decodedPackets() >= 1);

        // The worker is held at its next pacing read while the whole stall's
        // packets arrive at once.
        bus->blockNextOutputPacingForTesting();
        QVERIFY(bus->waitForOutputPacingGateForTesting(std::chrono::milliseconds(250)));
        for (int packet = kFirst; packet < kFirst + burst; ++packet) {
            receiver.submit(losslessTonePacket(packet, kSsrc));
        }
        bus->releaseOutputPacingGateForTesting();

        if (overflows) {
            // Played on: every interval decoded or concealed, no restart.
            QTRY_VERIFY_WITH_TIMEOUT(receiver.decodedPackets() + receiver.concealedPackets()
                                         >= quint64(kFirst + burst)
                                     || !restartSpy.isEmpty(), 1000);
            QVERIFY2(restartSpy.isEmpty(),
                     restartSpy.isEmpty() ? "" : qPrintable(restartSpy.first().first().toString()));
            QVERIFY(receiver.telemetry().burstDroppedPackets >= 1);
            QVERIFY(receiver.telemetry().linkInterruptions >= 1);
            QVERIFY(receiver.isRunning());
        } else {
            // Every packet of the stall is played, none of it concealed and
            // no restart, well before the 500 ms no-packet rule.
            QTRY_VERIFY_WITH_TIMEOUT(receiver.decodedPackets() >= quint64(kFirst + burst)
                                     || !restartSpy.isEmpty(), 400);
            QVERIFY2(restartSpy.isEmpty(),
                     restartSpy.isEmpty() ? "" : qPrintable(restartSpy.first().first().toString()));
            QCOMPARE(receiver.telemetry().missingPackets, quint64(0));
            QCOMPARE(receiver.telemetry().burstDroppedPackets, quint64(0));
            QCOMPARE(receiver.telemetry().linkInterruptions, quint64(0));
            QCOMPARE(receiver.rateMatcherOverflows(), 0);
        }
        device.requestStop();
        device.join();
        QCOMPARE(errors.count(), 0);
        receiver.stop();
    }
    // R-R3-35: the receiver's clock is injected (here the steady clock plus
    // 5 s, as a Core-independent domain) and every time it reports is on
    // it. While lossless audio plays it publishes when a known RTP time
    // will be heard (the newest matched packet's end, behind the matcher
    // fill, the speaker queue and the device's reported latency) and when
    // the newest packet left the reorder buffer. Both vanish with stop().
    void playoutAndReleaseTimesUseTheInjectedClock()
    {
        constexpr quint32 kSsrc = 435;
        constexpr qint64 kOffsetNs = 5'000'000'000;
        constexpr qint64 kDeviceNs = 12'000'000;
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        bus->deviceLatencyNs = kDeviceNs;
        engine.setSpeakersBusForTest(std::move(sink));
        QElapsedTimer steady;
        steady.start();
        RemoteAudioReceiver receiver(&engine, nullptr,
                                     [&steady] { return kOffsetNs + steady.nsecsElapsed(); });
        QVERIFY(receiver.nowNs() >= kOffsetNs);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));
        QVERIFY(!receiver.telemetry().playout);
        QVERIFY(!receiver.telemetry().release);

        QTimer device;
        device.setTimerType(Qt::PreciseTimer);
        device.setInterval(1);
        QElapsedTimer deviceClock;
        deviceClock.start();
        quint64 renderedFrames = 0;
        connect(&device, &QTimer::timeout, this, [&] {
            const quint64 due = quint64(deviceClock.nsecsElapsed()) * 48000 / 1'000'000'000;
            while (due >= renderedFrames + 480) {
                bus->render(480);
                renderedFrames += 480;
            }
        });
        device.start();
        int packet = 0;
        QTimer source;
        source.setTimerType(Qt::PreciseTimer);
        source.setInterval(1);
        QElapsedTimer sourceClock;
        sourceClock.start();
        connect(&source, &QTimer::timeout, this, [&] {
            const int duePackets = int(sourceClock.elapsed() / 4);
            while (packet < duePackets) {
                receiver.submit(losslessTonePacket(packet, kSsrc));
                ++packet;
            }
        });
        source.start();
        QTRY_VERIFY_WITH_TIMEOUT(receiver.decodedPackets() >= 150 || !errors.isEmpty()
                                 || !restarts.isEmpty(), 5000);
        QVERIFY2(errors.isEmpty(), errors.isEmpty() ? "" : qPrintable(errors.first().first().toString()));
        QVERIFY2(restarts.isEmpty(), restarts.isEmpty() ? "" : qPrintable(restarts.first().first().toString()));
        const qint64 readNs = receiver.nowNs();
        const auto telemetry = receiver.telemetry();
        const qint64 submittedEnd = qint64(packet) * PcmAudioCodecConfig::kPacketFrames;
        source.stop();

        QVERIFY(telemetry.playout);
        const RemoteAudioPlayoutPoint& playout = *telemetry.playout;
        // On the injected clock, measured within the last second.
        QVERIFY(playout.measuredNs <= readNs);
        QVERIFY(readNs - playout.measuredNs < 1'000'000'000);
        // A packet end on the lossless grid, of audio that was sent.
        QCOMPARE(playout.rtpTimestamp % quint32(PcmAudioCodecConfig::kPacketFrames), 0U);
        QVERIFY(playout.rtpTimestamp > 0);
        QVERIFY(qint64(playout.rtpTimestamp) <= submittedEnd);
        QVERIFY(playout.speakerQueuedFrames >= 0 && playout.speakerQueuedFrames <= 4800);
        QVERIFY(playout.matcherFillFrames >= 0);
        QCOMPARE(playout.deviceLatencyNs, std::optional<qint64>(kDeviceNs));
        // I1: a lossless context has no codec delay; the rate matcher's
        // filter delay is counted, and half the bus's 480-frame callback.
        QCOMPARE(playout.pipelineDelayFrames, RemoteAudioRateMatcher::kFilterDelayFrames);
        QCOMPARE(playout.callbackFrames, bus->callbackFrames);
        QVERIFY(playout.readWindowNs >= 0 && playout.readWindowNs < 1'000'000'000);
        QCOMPARE(playout.playoutNs(), playout.measuredNs
            + (2 * qint64(playout.matcherFillFrames + playout.speakerQueuedFrames
                          + playout.pipelineDelayFrames) + bus->callbackFrames)
                * 1'000'000'000 / 96000 + kDeviceNs);
        QCOMPARE(playout.accuracyNs(), qint64(5'000'000) + (playout.readWindowNs + 1) / 2);

        QVERIFY(telemetry.release);
        const RemoteAudioReleasePoint& release = *telemetry.release;
        QCOMPARE(release.rtpTimestamp % quint32(PcmAudioCodecConfig::kPacketFrames), 0U);
        QVERIFY(release.releasedNs >= kOffsetNs && release.releasedNs <= readNs);
        QVERIFY(qint64(release.rtpTimestamp) <= submittedEnd);
        // Arrival ages are on the same clock, so they stay small.
        QVERIFY(telemetry.lastAdmittedPacketAgeMs && *telemetry.lastAdmittedPacketAgeMs < 1000);

        receiver.stop();
        device.stop();
        const auto stopped = receiver.telemetry();
        QVERIFY(!stopped.playout);
        QVERIFY(!stopped.release);
        // A new context starts with neither.
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));
        QVERIFY(!receiver.telemetry().playout);
        QVERIFY(!receiver.telemetry().release);
        receiver.stop();
    }

    // R-AUD-15, settled call 30: on a speakers bus with its own clock
    // matcher the receiver releases by the jitter hold, and when that
    // matcher has room for the whole packet (bench regression 2026-10-10:
    // no longer by the hold alone), and writes the 48 kHz stereo stream
    // into that matcher; it runs no rate matcher of its own, its counters
    // are the bus matcher's, and begin and end restart the bus's clock
    // match. Step mode on virtual time; the fake
    // device reads 128 frames as each 128 frames of time pass.
    void playsIntoTheSpeakersOwnMatcher()
    {
        constexpr quint32 kSsrc = 0x4e520615;
        AudioEngine engine;
        engine.setVolume(1.0f);
        AudioStreamRequest request;
        request.sampleRate = 48000;
        auto bus = std::make_unique<FakeMatcherAudioBus>(request, true, 128);
        AudioFormat format;
        format.sampleRate = 48000;
        format.channels = 2;
        format.sample = AudioFormat::Sample::Float32;
        QVERIFY(bus->open(format));
        FakeMatcherAudioBus* device = bus.get();
        engine.setSpeakersBusForTest(std::move(bus));
        QVERIFY(engine.remotePlaybackIntoMatcher());

        qint64 now = 1'000'000'000;
        RemoteAudioReceiver receiver(&engine, nullptr, [&now] { return now; });
        receiver.setStepModeForTest(true);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        // start() ends any earlier playback first, then begins: begin's
        // restart is the last.
        const int restartsBefore = device->restartCount();
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));
        QVERIFY(device->restartCount() > restartsBefore);
        const int restartsAtStart = device->restartCount();
        // The format begin accepted is still the device's own.
        QCOMPARE(engine.remotePlaybackFormat(), std::optional<AudioFormat>(format));

        constexpr qint64 kMs = 1'000'000;
        constexpr int kSeconds = 3;
        int packet = 0;
        double owed = 0.0;
        float peak = 0.0f;
        for (qint64 ms = 0; ms < qint64(kSeconds) * 1000; ++ms) {
            now += kMs;
            while (qint64(packet) * 4 <= ms) {
                receiver.submit(losslessTonePacket(packet, kSsrc));
                ++packet;
            }
            QVERIFY(receiver.runWorkerPassForTest());
            owed += 48.0;
            while (owed >= 128.0) {
                device->pumpForTest(128);
                owed -= 128.0;
                if (ms > 1000) {
                    for (int i = 0; i < 256; ++i) {
                        peak = std::max(peak, std::abs(device->lastRead()[i]));
                    }
                }
            }
        }
        QCoreApplication::processEvents();
        QVERIFY2(errors.isEmpty(), errors.isEmpty() ? "" : qPrintable(errors.first().first().toString()));
        QVERIFY2(restarts.isEmpty(), restarts.isEmpty() ? "" : qPrintable(restarts.first().first().toString()));
        // Every packet but the jitter hold's last few was written, and the
        // tone reached the device.
        QVERIFY2(receiver.decodedPackets() >= quint64(packet - 40),
                 qPrintable(QStringLiteral("%1 of %2").arg(receiver.decodedPackets()).arg(packet)));
        QVERIFY2(peak > 0.15f, qPrintable(QString::number(peak)));
        const auto telemetry = receiver.telemetry();
        QCOMPARE(telemetry.underflows, 0);
        QCOMPARE(telemetry.overflows, 0);
        QVERIFY(telemetry.playout);
        QCOMPARE(telemetry.playout->speakerQueuedFrames, 0);
        QVERIFY(telemetry.playout->matcherFillFrames >= 0);
        QVERIFY(telemetry.deviceConsumedFrames > 0);

        // Muted, the stream still writes (silence) and nothing faults.
        engine.setMasterMuted(true);
        for (qint64 ms = 0; ms < 200; ++ms) {
            now += kMs;
            while (qint64(packet) * 4 <= qint64(kSeconds) * 1000 + ms) {
                receiver.submit(losslessTonePacket(packet, kSsrc));
                ++packet;
            }
            QVERIFY(receiver.runWorkerPassForTest());
            owed += 48.0;
            while (owed >= 128.0) {
                device->pumpForTest(128);
                owed -= 128.0;
            }
        }
        QCoreApplication::processEvents();
        QVERIFY(errors.isEmpty());
        QVERIFY(restarts.isEmpty());

        // The device stopping is still a stall after 500 ms.
        for (qint64 ms = 0; ms < 700 && receiver.runWorkerPassForTest(); ++ms) {
            now += kMs;
            while (qint64(packet) * 4 <= qint64(kSeconds) * 1000 + 200 + ms) {
                receiver.submit(losslessTonePacket(packet, kSsrc));
                ++packet;
            }
        }
        QCoreApplication::processEvents();
        QCOMPARE(errors.count(), 1);
        QCOMPARE(errors.first().at(1).value<RemoteAudioReceiver::Fault>(),
                 RemoteAudioReceiver::Fault::SpeakerStalled);
        receiver.stop();
        QCOMPARE(device->restartCount(), restartsAtStart + 1);
    }

    // The display needs the instant the newest packet will play. An
    // average fill applied to that packet's end timestamp adds a sawtooth
    // of up to a packet, which a fixed frame rate can sample repeatedly.
    void matcherPlayoutMapsTheLiveQueue()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        const auto initial = rig.device->matcherStats();
        QVERIFY(initial && initial->controlActive);
        for (int ms = 1; ms <= 200; ++ms) {
            const qint64 consumed = rig.device->pumpedFrames();
            QVERIFY(rig.tick());
            const auto device = rig.device->matcherStats();
            const auto playback = rig.telemetry();
            QVERIFY(device && playback.playout);
            QCOMPARE(playback.underflows, 0);
            // A tick samples the queue, then runs any device callback.
            const qint64 readAfterSample = rig.device->pumpedFrames() - consumed;
            QCOMPARE(playback.playout->matcherFillFrames, device->queuedFrames + readAfterSample);
            QCOMPARE(playback.playout->speakerQueuedFrames, 0);
        }
    }

    // The normal startup hold and loss deadline apply while the device
    // still has enough audio to wait for a reordered packet.
    void matcherWaitsForStartupAndNeverPlaysPastAHole()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        // Packet zero arrives on the first 1 ms tick.
        QVERIFY(rig.run(80));
        QCOMPARE(rig.decodedPackets(), quint64(0));
        QVERIFY(rig.tick());
        QCOMPARE(rig.decodedPackets(), quint64(1));
        QVERIFY(rig.run(4'000 - 81));

        // Lose the packet due to arrive at +40 ms. Deliver the next at
        // +88 ms. The missing packet's deadline is now +88 + 80 - 40.
        QVERIFY(rig.run(45, false));
        rig.dropUndelivered();
        QVERIFY(rig.run(43, false));
        rig.deliverHeld(1);
        QVERIFY(rig.workerPass());
        const quint64 decoded = rig.decodedPackets();
        QVERIFY(rig.run(39, false));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.decodedPackets(), decoded);
        QCOMPARE(rig.concealedPackets(), quint64(0));
        QVERIFY(rig.tick(false));
        QCOMPARE(rig.concealedPackets(), quint64(1));
        QCOMPARE(rig.decodedPackets(), decoded);
    }

    void matcherDelayedSuccessorDoesNotStarveSpeaker_data()
    {
        QTest::addColumn<int>("arrivalMs");
        QTest::newRow("delayed 28 ms") << 108;
        QTest::newRow("delayed 39 ms") << 119;
    }

    void matcherDelayedSuccessorDoesNotStarveSpeaker()
    {
        QFETCH(int, arrivalMs);
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        QVERIFY(rig.run(45, false));
        rig.dropUndelivered();
        // Packet +40 is lost. The +80 packet moves the projected loss
        // deadline past the last playable callback. Keep it in order and
        // conceal only the missing interval before the device runs dry.
        QVERIFY(rig.run(arrivalMs - 45, false));
        rig.deliverHeld(1);
        QVERIFY(rig.workerPass());
        QCOMPARE(rig.underflows(), 0);
        const quint64 before = rig.decodedPackets();
        QVERIFY(rig.run(40, false));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.decodedPackets(), before);
        QCOMPARE(rig.concealedPackets(), quint64(1));
        QVERIFY(rig.run(1'000));
        QCOMPARE(rig.underflows(), 0);
    }

    void matcherPlaysSingleDelayedPacketBeforeDryCallback()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        QVERIFY(rig.run(96, false));
        QCOMPARE(rig.heldPackets(), 2);
        const auto before = rig.telemetry();
        QCOMPARE(before.underflows, 0);

        // Only the exact next packet makes it through. Its normal release
        // at +176 ms would leave the running device dry in the meantime.
        rig.deliverHeld(1);
        QVERIFY(rig.workerPass());
        QCOMPARE(rig.decodedPackets(), before.decodedPackets);
        QVERIFY(rig.run(79, false));
        const auto after = rig.telemetry();
        QCOMPARE(after.underflows, 0);
        QCOMPARE(after.overflows, 0);
        QCOMPARE(after.decodedPackets, before.decodedPackets + 1);
        QCOMPARE(after.concealedPackets, quint64(0));
        QCOMPARE(after.rewoundIntervals, quint64(0));
        const int frames = rig.device->lastReadFrames();
        QCOMPARE(frames, MatcherPlaybackRig::kCallbackFrames);
        const float* samples = rig.device->lastRead();
        const QVector<float> heard(samples, samples + 2 * frames);
        QVERIFY(heardToneAmplitude(heard, 2, 0, 997, 48'000, 0, frames) > 0.05);
    }

    void matcherDistinguishesLateArrivalsFromLateWorkerWakes()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        QVERIFY(rig.run(99, false));
        QVERIFY(rig.tick());
        const auto link = rig.telemetry();
        QCOMPARE(link.maxArrivalGapMs, 100.0);
        QCOMPARE(link.arrivalStalls, quint64(1));
        QCOMPARE(link.workerStalls, quint64(0));

        QVERIFY(rig.run(99, true, false));
        QVERIFY(rig.tick());
        const auto worker = rig.telemetry();
        QCOMPARE(worker.maxWorkerWakeGapMs, 100.0);
        QCOMPARE(worker.workerStalls, quint64(1));
        QCOMPARE(worker.arrivalStalls, quint64(1));
        rig.stop();
        QVERIFY(rig.start());
        QVERIFY(rig.run(200));
        const auto fresh = rig.telemetry();
        QCOMPARE(fresh.maxArrivalGapMs, 40.0);
        QCOMPARE(fresh.maxWorkerWakeGapMs, 1.0);
        QCOMPARE(fresh.workerStalls, quint64(0));
        QCOMPARE(fresh.arrivalStalls, quint64(0));
    }

    void matcherCoversASecondGapAfterEarlyRelease()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        // Only one late packet arrives. Demand release saves the next
        // read, but its original deadline still delays the next loss.
        QVERIFY(rig.run(96, false));
        rig.deliverHeld(1);
        QVERIFY(rig.workerPass());
        QVERIFY(rig.run(79, false));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.concealedPackets(), quint64(0));
        QVERIFY(rig.run(36, false));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.concealedPackets(), quint64(1));
        QVERIFY(rig.run(1'000));
        QCOMPARE(rig.overflows(), 0);
        QCOMPARE(rig.underflows(), 0);
        QVERIFY2(rig.errors.isEmpty() && rig.restarts.isEmpty(), qPrintable(rig.faults()));
    }

    void matcherCoversTwoLongPacketIntervals()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus, 1, 0, 0, 256);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        // On the G2E route a packet arrived after a long stall and the
        // next took another 79 ms. The first can play before its normal
        // deadline, leaving less than a full reorder hold in the device.
        QVERIFY(rig.run(116, false));
        rig.deliverHeld(1);
        QVERIFY(rig.workerPass());
        QVERIFY(rig.run(40, false));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.concealedPackets(), quint64(0));
        QVERIFY(rig.run(39, false));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.concealedPackets(), quint64(1));
        QVERIFY(rig.run(1'000));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.overflows(), 0);
    }

    void matcherRescuesOnlyTheMostRecentlyConcealedInterval()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus, 1, 0, 0, 256);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        QVERIFY(rig.run(135, false));
        QCOMPARE(rig.concealedPackets(), quint64(1));
        const qint64 position = rig.device->lastSourceFrame();
        const quint64 decoded = rig.decodedPackets();
        rig.deliverHeld(1);
        QVERIFY(rig.workerPass());
        QCOMPARE(rig.telemetry().rewoundIntervals, quint64(1));
        QCOMPARE(rig.decodedPackets(), decoded);
        QVERIFY(rig.run(65, false));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.decodedPackets(), decoded + 1);
        QCOMPARE(rig.device->lastSourceFrame(), position);
        QVERIFY(rig.run(1'000));
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.overflows(), 0);
    }

    void matcherConcealsEmptyQueueDuringSecondStall()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        // A late batch rewinds one concealed packet, deepening the hold.
        // Only two packets get through before delivery stalls again.
        QVERIFY(rig.run(135, false));
        rig.deliverHeld(2);
        QVERIFY(rig.workerPass());
        const auto before = rig.telemetry();
        QVERIFY(before.rewoundIntervals > 0);
        QVERIFY(before.jitterHoldMs.value_or(0) > 80.0);
        QCOMPARE(before.underflows, 0);
        QVERIFY(rig.run(145, false));
        const auto stalled = rig.telemetry();
        QCOMPARE(stalled.reorderQueuedMs.value_or(-1), 0.0);
        QCOMPARE(stalled.underflows, 0);
        QVERIFY(stalled.concealedPackets > before.concealedPackets);
        QVERIFY(rig.run(1'000));
        const auto after = rig.telemetry();
        QCOMPARE(after.generation, before.generation);
        QCOMPARE(after.missingPackets, quint64(0));
        QCOMPARE(after.underflows, 0);
        QCOMPARE(after.overflows, 0);
        QVERIFY(after.decodedPackets > stalled.decodedPackets);
    }

    void matcherCoversRepeatedLateWorkerWakes_data()
    {
        QTest::addColumn<int>("frames");
        QTest::newRow("64 frames") << 64;
        QTest::newRow("128 frames") << 128;
        QTest::newRow("256 frames") << 256;
    }

    void matcherCoversRepeatedLateWorkerWakes()
    {
        QFETCH(int, frames);
        // Start each phase on a packet boundary. Only the two delayed
        // packets should be due for delivery before the late wakes begin.
        for (int phase = 0; phase < 6; ++phase) {
            MatcherPlaybackRig rig(RemoteAudioProfile::Opus, 1, 0, 0, frames);
            QVERIFY(rig.start());
            QVERIFY(rig.run(4'000));
            QVERIFY(rig.run(96 + phase, false));
            rig.deliverHeld(2);
            QVERIFY(rig.workerPass());
            const quint64 decoded = rig.decodedPackets();
            for (int pass = 0; pass < 10; ++pass) {
                QVERIFY(rig.run(6, false, false));
                QVERIFY(rig.workerPass());
                QCOMPARE(rig.underflows(), 0);
            }
            QCOMPARE(rig.decodedPackets(), decoded + 1);
            QCOMPARE(rig.concealedPackets(), quint64(0));
            QVERIFY(rig.run(1'000));
            QCOMPARE(rig.overflows(), 0);
        }
    }

    void matcherLateWakeDoesNotShortenReorderWait()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY(rig.run(4'000));
        // Lose +40 and submit +80 at +88. Its predecessor can still
        // arrive until +128. The worker misses the preceding 20 ms,
        // but the speaker has enough audio for a normal wake.
        QVERIFY(rig.run(45, false));
        rig.dropUndelivered();
        QVERIFY(rig.run(43, false));
        rig.deliverHeld(1);
        QVERIFY(rig.workerPass());
        QVERIFY(rig.run(19, false));
        QVERIFY(rig.run(20, false, false));
        const auto stats = rig.device->matcherStats();
        QVERIFY(stats);
        QVERIFY(stats->queuedFrames >= MatcherPlaybackRig::kCallbackFrames);
        QVERIFY(stats->queuedFrames < 20 * 48);
        QVERIFY(rig.workerPass());
        QCOMPARE(rig.underflows(), 0);
        QCOMPARE(rig.concealedPackets(), quint64(0));
        QVERIFY(rig.tick(false));
        QCOMPARE(rig.concealedPackets(), quint64(1));
    }

    void matcherRescueCoversTwoSmallCallbacks_data()
    {
        QTest::addColumn<int>("frames");
        QTest::newRow("second read inside worker wait") << 64;
        QTest::newRow("second read races worker wake") << 96;
    }

    void matcherRescueCoversTwoSmallCallbacks()
    {
        QFETCH(int, frames);
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus, 1, 0, 0, frames);
        QVERIFY(rig.start());
        QVERIFY2(rig.run(4'000), qPrintable(rig.faults()));
        QVERIFY(rig.run(96, false));
        QCOMPARE(rig.heldPackets(), 2);
        rig.deliverHeld(2);
        const quint64 decoded = rig.decodedPackets();
        // Both packets are present but held for reordering. Wait until
        // there is enough audio for one read but not the following one.
        for (int ms = 0; ms < 80; ++ms) {
            const auto stats = rig.device->matcherStats();
            QVERIFY(stats);
            // The fake device also reads before the first packet starts.
            QCOMPARE(rig.underflows(), 0);
            QVERIFY(stats->queuedFrames >= frames);
            QVERIFY(rig.workerPass());
            if (stats->queuedFrames < 2 * frames) {
                // The next callback may be imminent and the one after
                // that 1.33 or 2 ms away at 48 kHz. Let the device go first.
                QCOMPARE(rig.device->pumpForTest(2 * frames), 2 * frames);
                const auto after = rig.device->matcherStats();
                QVERIFY(after);
                QCOMPARE(after->dryRuns, stats->dryRuns);
                QCOMPARE(after->overruns, stats->overruns);
                QCOMPARE(rig.decodedPackets(), decoded + 1);
                QCOMPARE(rig.concealedPackets(), quint64(0));
                const float* samples = rig.device->lastRead();
                const QVector<float> heard(samples, samples + 2 * frames);
                QVERIFY(heardToneAmplitude(heard, 2, 0, 997, 48'000, 0, frames) > 0.05);
                return;
            }
            QCOMPARE(rig.decodedPackets(), decoded);
            QVERIFY(rig.tick(false, false));
        }
        QFAIL("Did not exercise the last two callbacks before the packet deadline");
    }

    void matcherRescueUsesLiveCallbackSize_data()
    {
        QTest::addColumn<int>("initialFrames");
        QTest::addColumn<int>("currentFrames");
        QTest::newRow("larger callback needs the next packet") << 128 << 1024;
        QTest::newRow("smaller callback can still wait") << 512 << 128;
    }

    void matcherRescueUsesLiveCallbackSize()
    {
        QFETCH(int, initialFrames);
        QFETCH(int, currentFrames);
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        rig.device->setCallbackFramesForTest(initialFrames);
        QVERIFY(rig.start());
        QVERIFY2(rig.run(4'000), qPrintable(rig.faults()));
        QCOMPARE(rig.device->pumpedFrames(), 4'000 * 48);
        QCOMPARE(rig.underflows(), 0);
        const auto before = rig.telemetry();
        QVERIFY(before.playout);
        QCOMPARE(before.playout->callbackFrames, initialFrames);

        // Change at a callback boundary. Hold back two packets, then
        // deliver both together while the matcher still has audio. Neither
        // is due until 80 ms after this batch arrives.
        rig.device->setCallbackFramesForTest(currentFrames);
        QVERIFY(rig.run(96, false));
        QCOMPARE(rig.heldPackets(), 2);
        rig.deliverHeld(2);
        const quint64 decoded = rig.decodedPackets();
        bool betweenSizes = false;
        bool needsPacket = false;
        for (int ms = 0; ms < 80; ++ms) {
            const auto stats = rig.device->matcherStats();
            QVERIFY(stats);
            const int queued = stats->queuedFrames;
            const bool shortOfCallback = queued < currentFrames;
            if (!betweenSizes && shortOfCallback != (queued < initialFrames)) {
                betweenSizes = true;
                qInfo() << "callback frames" << initialFrames << "to" << currentFrames
                        << "live queue" << queued << "ms since receipt" << ms;
            }
            QVERIFY(rig.workerPass());
            if (shortOfCallback) {
                needsPacket = true;
                break;
            }
            QCOMPARE(rig.decodedPackets(), decoded);
            QVERIFY(rig.tick(false, false));
        }
        QVERIFY(betweenSizes);
        QVERIFY(needsPacket);
        // Inspect the next real matcher read. It must supply the entire
        // new callback, with the tone intact and no dry run.
        const qint64 pumped = rig.device->pumpedFrames();
        for (int ms = 0; ms * 48 < currentFrames && rig.device->pumpedFrames() == pumped; ++ms) {
            QVERIFY(rig.tick(false));
        }
        QCOMPARE(rig.device->pumpedFrames() - pumped, currentFrames);
        QCOMPARE(rig.device->lastReadFrames(), currentFrames);
        const float* samples = rig.device->lastRead();
        const QVector<float> heard(samples, samples + 2 * currentFrames);
        QVERIFY(heardToneAmplitude(heard, 2, 0, 997, 48'000, 0, currentFrames) > 0.05);
        QVERIFY(rig.workerPass());
        const auto after = rig.telemetry();
        QCOMPARE(after.generation, before.generation);
        QCOMPARE(after.underflows, 0);
        QCOMPARE(after.overflows, 0);
        QCOMPARE(after.concealedPackets, quint64(0));
        QCOMPARE(after.decodedPackets, decoded + 1);
        QVERIFY(after.playout);
        QCOMPARE(after.playout->callbackFrames, currentFrames);
    }

    // Keep the 128-frame device and receive worker running while Opus RTP
    // receipts pause, then deliver every delayed packet in order. A packet
    // counter alone cannot prove the known tone reached the callback.
    void matcherPlaysToneAcrossReceiptGap_data()
    {
        QTest::addColumn<int>("receiptGapMs");
        QTest::newRow("steady") << 40;
        QTest::newRow("100 ms") << 100;
        QTest::newRow("163 ms") << 163;
        QTest::newRow("262 ms") << 262;
    }

    void matcherPlaysToneAcrossReceiptGap()
    {
        QFETCH(int, receiptGapMs);
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY2(rig.run(3'000), qPrintable(rig.faults()));
        const RemoteAudioReceiverTelemetry before = rig.telemetry();
        const qint64 startFrame = rig.device->pumpedFrames();
        constexpr int kRate = 48'000;
        constexpr int kChannels = 2;
        constexpr int kGapStartMs = 1'000;
        constexpr int kDurationMs = 4'000;
        QVector<float> heard;
        heard.reserve(kChannels * kDurationMs * (kRate / 1000));
        int dryWithBacklog = 0;
        const auto startStats = rig.device->matcherStats();
        QVERIFY(startStats);
        quint64 lastDryRuns = startStats->dryRuns;
        for (int ms = 1; ms <= kDurationMs; ++ms) {
            const bool deliver = ms <= kGapStartMs || ms >= kGapStartMs + receiptGapMs;
            QVERIFY2(rig.tick(deliver), qPrintable(rig.faults()));
            // At most one callback per 1 ms tick. Copy exactly what the
            // DeviceRateMatcher reader supplied, including any dry audio.
            const qint64 advanced = rig.device->pumpedFrames() - startFrame - heard.size() / kChannels;
            if (advanced > 0) {
                QCOMPARE(advanced, MatcherPlaybackRig::kCallbackFrames);
                const auto device = rig.device->matcherStats();
                QVERIFY(device);
                if (device->dryRuns > lastDryRuns && rig.telemetry().reorderQueuedMs.value_or(0) > 0) {
                    ++dryWithBacklog;
                }
                lastDryRuns = device->dryRuns;
                const float* samples = rig.device->lastRead();
                for (int i = 0; i < kChannels * advanced; ++i) {
                    heard.append(samples[i]);
                }
            }
        }
        QCOMPARE(heard.size(), kChannels * kDurationMs * (kRate / 1000));
        const RemoteAudioReceiverTelemetry after = rig.telemetry();
        // Match the QA audio walk's 10 ms stereo blocks below -90 dBFS.
        constexpr int kWindowSamples = kChannels * (kRate / 100);
        int quietMs = 0;
        int longestQuietMs = 0;
        for (int start = 0; start < heard.size(); start += kWindowSamples) {
            double power = 0.0;
            for (int i = start; i < start + kWindowSamples; ++i) {
                power += double(heard.at(i)) * heard.at(i);
            }
            quietMs = power / kWindowSamples < 1e-9 ? quietMs + 10 : 0;
            longestQuietMs = std::max(longestQuietMs, quietMs);
        }
        const auto levelAt = [&heard](int firstFrame) {
            return heardToneAmplitude(heard, kChannels, 0, 997, kRate, firstFrame, kRate / 10);
        };
        const double startLevel = levelAt(0);
        const double endLevel = levelAt(heard.size() / kChannels - kRate / 10);
        qInfo() << "Opus receipt gap ms" << receiptGapMs
                << "callbacks" << heard.size() / kChannels / MatcherPlaybackRig::kCallbackFrames
                << "997 Hz before/after" << startLevel << endLevel
                << "longest quiet ms" << longestQuietMs
                << "missing/late/concealed" << after.missingPackets
                << after.latePackets << after.concealedPackets
                << "underflows" << after.underflows << "skipped ms" << after.skippedAudioMs
                << "hold ms before/after" << before.jitterHoldMs.value_or(-1)
                << after.jitterHoldMs.value_or(-1)
                << "worker gap ms" << after.maxWorkerWakeGapMs
                << "dry callbacks with queued packets" << dryWithBacklog
                << "standing delay ms" << rig.standingDelayMs()
                << "ratio" << after.driftRatio.value_or(-1);
        QVERIFY(after.running);
        QCOMPARE(after.generation, before.generation);
        QCOMPARE(after.missingPackets, quint64(0));
        QCOMPARE(after.burstDroppedPackets, quint64(0));
        QVERIFY(startLevel > 0.05);
        QVERIFY(endLevel > 0.05);
        // The 100 ms gap fits the 80 ms hold plus a packet. Longer
        // gaps can require Opus concealment, but a backed-up queue of
        // playable packets must not keep the callback silent.
        QCOMPARE(dryWithBacklog, 0);
        QCOMPARE(after.underflows, 0);
        QCOMPARE(after.overflows, 0);
        if (receiptGapMs <= 100) {
            QCOMPARE(after.concealedPackets, quint64(0));
            QCOMPARE(longestQuietMs, 0);
        }
        QVERIFY(longestQuietMs <= int(after.concealedPackets) * rig.packetMs());
    }

    // R-AUD-15, bench regression 2026-10-10: the bus's matcher takes whole
    // packets (1920 frames of Opus, 192 of lossless) without one overrun,
    // steady, after the receive side was held up for 250 ms and its
    // backlog came as one batch, and when the link delivers seven packets
    // at a time. A busy system makes a dry run only while it delivers
    // nothing for longer than the audio that is buffered (the stall);
    // steady playback and batches make none.
    void matcherPlaybackTakesWholePacketsAndBursts_data()
    {
        QTest::addColumn<bool>("lossless");
        QTest::addColumn<int>("batch");
        QTest::addColumn<int>("stallMs");
        QTest::newRow("Opus, steady") << false << 1 << 0;
        QTest::newRow("lossless, steady") << true << 1 << 0;
        QTest::newRow("Opus, a 250 ms stall then its backlog at once") << false << 1 << 250;
        QTest::newRow("lossless, a 250 ms stall then its backlog at once") << true << 1 << 250;
        QTest::newRow("Opus, batches of 7") << false << 7 << 0;
        QTest::newRow("lossless, batches of 7") << true << 7 << 0;
    }
    void matcherPlaybackTakesWholePacketsAndBursts()
    {
        QFETCH(bool, lossless);
        QFETCH(int, batch);
        QFETCH(int, stallMs);
        constexpr qint64 kBeforeMs = 10'000;
        constexpr qint64 kSettleMs = 1'000;
        constexpr qint64 kAfterMs = 21'000;
        MatcherPlaybackRig rig(lossless ? RemoteAudioProfile::Lossless : RemoteAudioProfile::Opus,
                               batch);
        QVERIFY(rig.start());

        QVERIFY2(rig.run(kBeforeMs), qPrintable(rig.faults()));
        QCOMPARE(rig.busOverruns(), quint64(0));
        QCOMPARE(rig.overflows(), 0);
        QCOMPARE(rig.underflows(), 0);

        int dryAfterStall = 0;
        if (stallMs > 0) {
            // Nothing arrives and the worker does not run; the device
            // plays on. Then the whole backlog arrives in one tick.
            QVERIFY2(rig.run(stallMs, false, false), qPrintable(rig.faults()));
            QVERIFY2(rig.run(kSettleMs), qPrintable(rig.faults()));
            QCOMPARE(rig.busOverruns(), quint64(0));
            QCOMPARE(rig.overflows(), 0);
            dryAfterStall = rig.underflows();
            // The stall outlasted the buffered audio: it was heard.
            QVERIFY2(dryAfterStall >= 1, "the stall did not run the device dry");
        }

        QVERIFY2(rig.run(kAfterMs), qPrintable(rig.faults()));
        QCoreApplication::processEvents();
        QVERIFY2(rig.errors.isEmpty() && rig.restarts.isEmpty(), qPrintable(rig.faults()));
        QCOMPARE(rig.busOverruns(), quint64(0));
        QCOMPARE(rig.overflows(), 0);
        // No dry run beyond the stall's own.
        QCOMPARE(rig.underflows(), dryAfterStall);
        if (batch == 1 && stallMs == 0) {
            // A steady stream keeps the matcher's first size for a packet
            // writer: the smallest that holds a packet at the device.
            const auto stats = rig.device->matcherStats();
            QVERIFY(stats);
            QCOMPARE(stats->delayStepMs, lossless ? 10 : 40);
        }
        // The stream played: every packet sent but the last 400 ms of them
        // (the hold, the backlog a stall leaves) was decoded or concealed.
        const qint64 unheardAllowance = 400 / rig.packetMs() + batch;
        QVERIFY2(qint64(rig.heardPackets()) >= rig.sentPackets() - unheardAllowance,
                 qPrintable(QStringLiteral("%1 of %2").arg(rig.heardPackets())
                                .arg(rig.sentPackets())));
        rig.stop();
    }

    // R-AUD-15: what the receiver says to the bus's matcher of each packet
    // it writes. A steady stream's packets did not wait, each arrived the
    // jitter hold before its write, and each stands a packet after the
    // last. After the receive side was held up its backlog is kept back
    // for room: those packets say that they waited and for how long, and
    // a packet's place stays its own in the stream when the queue has
    // skipped intervals to bring the delay back, so the matcher's measure
    // of the Core's clock is not moved by what the queue did.
    void theMatcherIsToldEachPacketsWaitArrivalAndPlace()
    {
        constexpr qint64 kMs = 1'000'000;
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY2(rig.run(4'000), qPrintable(rig.faults()));
        const int steadyWrites = rig.device->packetWriteCount();
        QVERIFY2(steadyWrites > 90, qPrintable(QString::number(steadyWrites)));
        QCOMPARE(rig.device->waitedWriteCount(), 0);
        QCOMPARE(rig.device->lastArrivedAgoNs(), AudioJitterBuffer::kHoldNs);
        QCOMPARE(rig.device->lastSourceFrame(), qint64(steadyWrites - 1) * rig.packetFrames());

        // Nothing arrives and the worker does not run; then the backlog
        // arrives in one tick, and the matcher has room for one packet of
        // it at a time.
        QVERIFY2(rig.run(250, false, false), qPrintable(rig.faults()));
        QVERIFY2(rig.run(1'000), qPrintable(rig.faults()));
        QVERIFY2(rig.device->waitedWriteCount() >= 3,
                 qPrintable(QString::number(rig.device->waitedWriteCount())));
        // The longest wait is the last of the backlog's: a packet's worth
        // of playing for each packet ahead of it, and no more than the
        // backlog was long.
        QVERIFY2(rig.device->longestWaitNs() >= 40 * kMs && rig.device->longestWaitNs() <= 250 * kMs,
                 qPrintable(QString::number(rig.device->longestWaitNs() / kMs)));

        QVERIFY2(rig.run(20'000), qPrintable(rig.faults()));
        QCoreApplication::processEvents();
        QVERIFY2(rig.errors.isEmpty() && rig.restarts.isEmpty(), qPrintable(rig.faults()));
        // The stream is back in step: the last packet written arrived the
        // hold ago, or a packet's time more while one waits its turn.
        QVERIFY2(rig.device->lastArrivedAgoNs() >= AudioJitterBuffer::kHoldNs
                     && rig.device->lastArrivedAgoNs() <= AudioJitterBuffer::kHoldNs + 40 * kMs,
                 qPrintable(QString::number(rig.device->lastArrivedAgoNs() / kMs)));
        // Its place is the stream's, whatever was skipped on the way: the
        // packet sent that long ago. Counting the writes would put it
        // behind by every interval the queue skipped.
        const qint64 place = rig.device->lastSourceFrame() / rig.packetFrames();
        QCOMPARE(rig.device->lastSourceFrame() % rig.packetFrames(), qint64(0));
        const qint64 behind = rig.sentPackets() - 1 - place;
        QVERIFY2(behind >= 2 && behind <= 3, qPrintable(QString::number(behind)));
        qInfo("%d writes, place %lld, %lld sent, %d waited, longest %lld ms",
              rig.device->packetWriteCount(), static_cast<long long>(place),
              static_cast<long long>(rig.sentPackets()), rig.device->waitedWriteCount(),
              static_cast<long long>(rig.device->longestWaitNs() / kMs));
        rig.stop();
    }

    // A wrap changes the RTP timestamp's unsigned value, but each packet's
    // place stays one interval farther into this context. Restarting the
    // device matcher mid-context must not reset that source origin.
    void matcherPacketPlaceSurvivesRtpWrapAndDeviceRestart()
    {
        constexpr qint64 kFirstPacket = (qint64(1) << 32) / PcmAudioCodecConfig::kPacketFrames;
        MatcherPlaybackRig rig(RemoteAudioProfile::Lossless, 1, 0, kFirstPacket);
        QVERIFY(quint32(kFirstPacket) * quint32(rig.packetFrames())
                > quint32(kFirstPacket + 1) * quint32(rig.packetFrames()));
        QVERIFY(rig.start());
        QVERIFY2(rig.run(160), qPrintable(rig.faults()));
        const int beforeWrites = rig.device->packetWriteCount();
        QVERIFY(beforeWrites > 10);
        const qint64 beforePlace = qint64(beforeWrites - 1) * rig.packetFrames();
        QCOMPARE(rig.device->lastSourceFrame(), beforePlace);
        QCOMPARE(rig.device->lastArrivedAgoNs(), AudioJitterBuffer::kHoldNs);

        const int beforeRestarts = rig.device->restartCount();
        rig.device->restartClockMatch();
        QCOMPARE(rig.device->restartCount(), beforeRestarts + 1);
        QVERIFY2(rig.run(160), qPrintable(rig.faults()));
        const int afterWrites = rig.device->packetWriteCount();
        QVERIFY(afterWrites > beforeWrites);
        QCOMPARE(rig.device->lastSourceFrame(), qint64(afterWrites - 1) * rig.packetFrames());
        QVERIFY(rig.device->lastSourceFrame() > beforePlace);
        QCOMPARE(rig.device->lastArrivedAgoNs(), AudioJitterBuffer::kHoldNs);
        QVERIFY2(rig.errors.isEmpty() && rig.restarts.isEmpty(), qPrintable(rig.faults()));
        rig.stop();
    }

    // Two missing intervals have already reached the matcher. The late
    // first one is rewound by the jitter buffer, so its true stream place
    // moves backward even though its arrival is new and the write is new.
    void matcherPacketPlaceFollowsARewoundInterval()
    {
        MatcherPlaybackRig rig(RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        rig.submitPacket(0);
        QVERIFY2(rig.run(80, false), qPrintable(rig.faults()));
        QCOMPARE(rig.device->lastSourceFrame(), qint64(0));
        QVERIFY2(rig.run(80, false), qPrintable(rig.faults()));
        QCOMPARE(rig.concealedPackets(), quint64(2));
        QCOMPARE(rig.device->lastSourceFrame(), qint64(2 * rig.packetFrames()));
        const int writesBeforeRewind = rig.device->packetWriteCount();

        rig.submitPacket(1);
        // Replaying two intervals grows the hold from 80 to 180 ms.
        QVERIFY2(rig.run(190, false), qPrintable(rig.faults()));
        QVERIFY(rig.device->packetWriteCount() > writesBeforeRewind);
        QCOMPARE(rig.device->lastSourceFrame(), qint64(rig.packetFrames()));
        QVERIFY(rig.device->lastArrivedAgoNs() >= 180'000'000
                && rig.device->lastArrivedAgoNs() <= 190'000'000);
        QVERIFY2(rig.errors.isEmpty() && rig.restarts.isEmpty(), qPrintable(rig.faults()));
        rig.stop();
    }

    // R-AUD-15, bench regression 2026-10-10: the matcher keeps a size that
    // holds a packet through a fresh context, a restart of its clock match
    // in mid-stream (as a device event asks for one) and a mute's flush.
    // None of them makes an overrun, and the stream plays on.
    void matcherPlaybackKeepsItsSizeThroughRestarts_data()
    {
        QTest::addColumn<bool>("lossless");
        QTest::newRow("Opus") << false;
        QTest::newRow("lossless") << true;
    }
    void matcherPlaybackKeepsItsSizeThroughRestarts()
    {
        QFETCH(bool, lossless);
        constexpr qint64 kPhaseMs = 4'000;
        MatcherPlaybackRig rig(lossless ? RemoteAudioProfile::Lossless : RemoteAudioProfile::Opus);
        // A packet at the device, and the device's callback, fit the ring.
        const auto holdsAPacket = [&rig] {
            const auto stats = rig.device->matcherStats();
            return stats && stats->rsizeFrames
                >= rig.packetFrames() + MatcherPlaybackRig::kCallbackFrames;
        };
        QVERIFY(rig.start());
        QVERIFY2(rig.run(kPhaseMs), qPrintable(rig.faults()));
        QCOMPARE(rig.busOverruns(), quint64(0));
        QCOMPARE(rig.underflows(), 0);
        QVERIFY(holdsAPacket());

        // A fresh context, as a restart request or a profile change makes.
        rig.stop();
        QVERIFY(rig.start());
        QVERIFY2(rig.run(kPhaseMs), qPrintable(rig.faults()));
        QCOMPARE(rig.busOverruns(), quint64(0));
        QCOMPARE(rig.underflows(), 0);
        QVERIFY(holdsAPacket());

        // The bus restarts its clock match in mid-stream.
        rig.device->restartClockMatch();
        QVERIFY2(rig.run(kPhaseMs), qPrintable(rig.faults()));
        QCOMPARE(rig.busOverruns(), quint64(0));
        QCOMPARE(rig.underflows(), 0);
        QVERIFY(holdsAPacket());

        // Mute and unmute: each flushes the bus.
        rig.engine().setMasterMuted(true);
        QVERIFY2(rig.run(500), qPrintable(rig.faults()));
        rig.engine().setMasterMuted(false);
        QVERIFY2(rig.run(kPhaseMs), qPrintable(rig.faults()));
        QCoreApplication::processEvents();
        QVERIFY2(rig.errors.isEmpty() && rig.restarts.isEmpty(), qPrintable(rig.faults()));
        QCOMPARE(rig.busOverruns(), quint64(0));
        QCOMPARE(rig.overflows(), 0);
        QCOMPARE(rig.underflows(), 0);
        QVERIFY(holdsAPacket());
        rig.stop();
    }

    // R-R3-23: remote playback begins on every rate and channel count the
    // Devices page offers (DeviceCard kSampleRates x kChannels), names the
    // accepted format, and writes blocks in it. A PortAudio output ring
    // holds 100 ms at that format, so even 384 kHz leaves room for the
    // receiver's queue.
    void remotePlaybackAcceptsEveryOfferedSpeakerFormat_data()
    {
        QTest::addColumn<int>("rate");
        QTest::addColumn<int>("channels");
        for (int rate : {44100, 48000, 88200, 96000, 176400, 192000, 384000}) {
            for (int channels : {1, 2}) {
                QTest::addRow("%d Hz, %d ch", rate, channels) << rate << channels;
            }
        }
    }
    void remotePlaybackAcceptsEveryOfferedSpeakerFormat()
    {
        QFETCH(int, rate);
        QFETCH(int, channels);
        const AudioFormat format{rate, channels, AudioFormat::Sample::Float32};
        AudioEngine engine;
        engine.setVolume(0.5f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        QVERIFY(bus->open(format));
        engine.setSpeakersBusForTest(std::move(sink));
        QVERIFY(!engine.remotePlaybackFormat());
        QString error;
        QVERIFY2(engine.beginRemotePlayback(&error), qPrintable(error));
        QCOMPARE(engine.remotePlaybackFormat(), std::optional<AudioFormat>(format));

        // The paced bus's capacity: 100 ms of this format, never less than
        // 4800 frames of 48 kHz stereo (the ring PortAudio output streams
        // had before their clock matcher, R-AUD-15).
        const std::size_t ringSamples =
            std::max<std::size_t>(9600, std::size_t(rate / 10 * channels));
        const auto pacing = engine.remotePlaybackPacing();
        QVERIFY(pacing);
        QCOMPARE(pacing->capacityFrames, int(ringSamples) / channels);
        // Two 10 ms blocks, a callback and one more block fit (the
        // receiver's queue and write, see playsOnEverySpeakerFormat).
        const int block = rate / 100;
        QVERIFY(4 * block + bus->callbackFrames <= pacing->capacityFrames);

        const QVector<float> pcm(qsizetype(block) * channels, 0.8f);
        QVERIFY(engine.writeRemotePlayback(pcm));
        QCOMPARE(engine.remotePlaybackPacing()->queuedFrames, block);
        bus->render(block);
        QCOMPARE(bus->heard.size(), qsizetype(block) * channels);
        for (float value : bus->heard) { QVERIFY(std::abs(value - 0.4f) < 0.00001f); }
        // Not a whole frame of this format.
        if (channels == 2) { QVERIFY(!engine.writeRemotePlayback(QVector<float>(3, 0.1f))); }
        // At most kMaxRemotePlaybackFrames frames a write.
        QVERIFY(!engine.writeRemotePlayback(
            QVector<float>(qsizetype(AudioEngine::kMaxRemotePlaybackFrames) * 2 + 2, 0.1f)));

        // The device reopens in another format: this playback's pacing and
        // writes stop, so the receiver asks for a fresh start.
        const AudioFormat other{rate == 48000 ? 44100 : 48000, channels,
                                AudioFormat::Sample::Float32};
        QVERIFY(bus->open(other));
        QVERIFY(!engine.remotePlaybackPacing());
        QVERIFY(!engine.writeRemotePlayback(pcm));
        engine.endRemotePlayback();
        QVERIFY(!engine.remotePlaybackFormat());
        QVERIFY(engine.beginRemotePlayback(&error));
        QCOMPARE(engine.remotePlaybackFormat(), std::optional<AudioFormat>(other));
        engine.endRemotePlayback();
    }

    // R-R3-23: what remote playback still refuses, in plain words: a
    // channel count or rate no Devices page setting makes, and a device
    // without playback timing.
    void remotePlaybackRefusesOnlyWhatItCannotPlay()
    {
        const auto refusal = [](const AudioFormat& format, bool timing) {
            AudioEngine engine;
            auto sink = std::make_unique<PacedAudioBus>();
            sink->open(format);
            sink->setOutputPacingAvailableForTesting(timing);
            engine.setSpeakersBusForTest(std::move(sink));
            QString error;
            const bool began = engine.beginRemotePlayback(&error);
            return began ? QString() : error;
        };
        using Sample = AudioFormat::Sample;
        const QString sixChannels = refusal({48000, 6, Sample::Float32}, true);
        QCOMPARE(sixChannels, QStringLiteral(
            "Remote audio cannot play on a speaker device set to 6 channels at 48000 Hz"));
        QVERIFY(!refusal({4000, 2, Sample::Float32}, true).isEmpty());
        QVERIFY(!refusal({768000, 2, Sample::Float32}, true).isEmpty());
        QVERIFY(!refusal({48000, 2, Sample::Int16}, true).isEmpty());
        const QString noTiming = refusal({44100, 2, Sample::Float32}, false);
        QCOMPARE(noTiming,
                 QStringLiteral("The selected speaker device does not report its playback timing"));
        QVERIFY(OperatorWording::isPlain(sixChannels));
        QVERIFY(OperatorWording::isPlain(noTiming));
        QVERIFY(refusal({44100, 1, Sample::Float32}, true).isEmpty());
    }

    // R-R3-23 / R-R3-07: remote audio plays on a speaker at 44.1, 48, 96 or
    // 192 kHz, stereo or mono. The speaker plays on the same steady clock
    // that paces the stream, as a real device plays continuously. For each
    // format: nothing restarts or runs short, the two tones come out at
    // their own pitch and level at the device's rate (a mono device hears
    // them mixed, each at half), and the delay readout places a sharp onset
    // where the speaker actually played it, inside its stated accuracy.
    // Each format also runs on virtual time: the receiver in its test-only
    // step mode, and its clock, the speaker's play clock and the source all
    // on one counter the test advances 1 ms at a time. The source and the
    // speaker tick as their 1 ms timers do, and the worker runs a pass when
    // a packet arrived or its 2 ms wait ran out, as its wait_for does. The
    // same checks then hold with no scheduler in the loop: a run gives the
    // same result every time, whatever the machine's load.
    // Two more virtual-time rows hold the worker up for 120 ms inside the
    // tones while the speaker plays on, as a busy host does to the
    // wall-clock rows. The device plays about 100 ms of silence, the
    // speaker's timer plays nearly all of it out before the worker is
    // back, and the checks must still hold: the silence is the host's, and
    // the tones are measured clear of all of it. On 2026-10-11 they were
    // not: the 192 kHz wall-clock row measured a window that was about
    // 240 ms silence (level 0.008 for 0.2), because only the part of a
    // silence the timer had not yet played out was cut from it.
    void playsOnEverySpeakerFormat_data()
    {
        QTest::addColumn<int>("rate");
        QTest::addColumn<int>("channels");
        QTest::addColumn<bool>("virtualTime");
        QTest::addColumn<int>("heldFromMs");
        QTest::addColumn<int>("heldToMs");
        for (const bool virtualTime : {false, true}) {
            const char* suffix = virtualTime ? ", virtual time" : "";
            QTest::addRow("44.1 kHz stereo%s", suffix) << 44100 << 2 << virtualTime << 0 << 0;
            QTest::addRow("48 kHz stereo%s", suffix) << 48000 << 2 << virtualTime << 0 << 0;
            QTest::addRow("96 kHz stereo%s", suffix) << 96000 << 2 << virtualTime << 0 << 0;
            QTest::addRow("192 kHz stereo%s", suffix) << 192000 << 2 << virtualTime << 0 << 0;
            QTest::addRow("48 kHz mono%s", suffix) << 48000 << 1 << virtualTime << 0 << 0;
            QTest::addRow("44.1 kHz mono%s", suffix) << 44100 << 1 << virtualTime << 0 << 0;
        }
        QTest::addRow("192 kHz stereo, virtual time, worker held up in the tones")
            << 192000 << 2 << true << 1300 << 1420;
        QTest::addRow("48 kHz mono, virtual time, worker held up in the tones")
            << 48000 << 1 << true << 1300 << 1420;
    }
    void playsOnEverySpeakerFormat()
    {
        QFETCH(int, rate);
        QFETCH(int, channels);
        QFETCH(bool, virtualTime);
        QFETCH(int, heldFromMs);
        QFETCH(int, heldToMs);
        const bool workerHeld = heldToMs > heldFromMs;
        constexpr quint32 kSsrc = 623;
        constexpr qint64 kToneEndFrame = 72000;      // 1.5 s of two tones,
        constexpr qint64 kOnsetFrame = 96000 + 177;  // then silence, then
        constexpr double kOnsetHz = 200.0;           // a cosine mid-packet
        constexpr double kOnsetAmplitude = 0.5;
        // What the model leaves: where the half-height crossing falls after
        // the rate matcher's reconstruction, and the frame conventions at
        // each end (as tst_remote_audio_session's delay check allows).
        constexpr double kToleranceMs = 0.5;

        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        QVERIFY(bus->open(AudioFormat{rate, channels, AudioFormat::Sample::Float32}));
        bus->callbackFrames = rate / 1000; // a 1 ms callback device
        engine.setSpeakersBusForTest(std::move(sink));
        // One steady timeline: the receiver's clock, the speaker's play
        // clock and the source's capture clock.
        QElapsedTimer clock;
        clock.start();
        // Virtual time starts a second in, so no reading of it is zero.
        qint64 virtualNs = 1'000'000'000;
        const std::function<qint64()> nowNs = virtualTime
            ? std::function<qint64()>([&virtualNs] { return virtualNs; })
            : std::function<qint64()>([&clock] { return clock.nsecsElapsed(); });
        RemoteAudioReceiver receiver(&engine, nullptr, nowNs);
        receiver.setStepModeForTest(virtualTime);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));
        bus->setPlayClockForTesting(nowNs);
        const qint64 playOriginNs = bus->playClockOriginNs();

        const auto frameAt = [](qint64 f) -> std::pair<float, float> {
            if (f < kToneEndFrame) {
                const double t = double(f) / 48000.0;
                return {float(0.2 * std::sin(t * 2 * 3.141592653589793 * 997)),
                        float(0.2 * std::sin(t * 2 * 3.141592653589793 * 1703))};
            }
            if (f < kOnsetFrame) { return {0.0f, 0.0f}; }
            const float v = float(kOnsetAmplitude
                * std::cos(2.0 * 3.141592653589793 * kOnsetHz * double(f - kOnsetFrame) / 48000.0));
            return {v, v};
        };
        // Each packet goes when its last frame is due on the timeline.
        const qint64 sourceOriginNs = nowNs();
        int packet = 0;
        QVector<float> toneHeard;
        // R-R3-21: each timer's largest gap between ticks, so a dry event
        // says whether the harness starved (a late speaker or source tick)
        // or the receiver did.
        qint64 lastSourceTickNs = -1, maxSourceGapNs = 0;
        qint64 lastSpeakerTickNs = -1, maxSpeakerGapNs = 0;
        const auto noteTick = [&nowNs](qint64& last, qint64& maxGap) {
            const qint64 now = nowNs();
            const qint64 gap = last >= 0 ? now - last : 0;
            maxGap = std::max(maxGap, gap);
            last = now;
            return gap;
        };
        // R-R3-21: taken on the speaker tick that first sees each dry
        // event after the first push (so within a tick of it): the
        // receiver's counters, the deepest hold so far, and the gaps of
        // that tick and of the source's latest tick.
        double peakHoldMs = 0.0;
        qint64 lastSourceGapNs = 0;
        std::size_t dryEventsSeen = 0;
        QStringList drySnapshots;
        const auto sourceTick = [&] {
            lastSourceGapNs = noteTick(lastSourceTickNs, maxSourceGapNs);
            const qint64 dueFrames = (nowNs() - sourceOriginNs) * 48 / 1'000'000;
            while (qint64(packet + 1) * PcmAudioCodecConfig::kPacketFrames <= dueFrames) {
                receiver.submit(losslessPacketOf(packet, kSsrc, frameAt));
                ++packet;
            }
        };
        qint64 roughHeardFrame = -1;
        std::optional<RemoteAudioReceiverTelemetry> atOnset;
        const auto speakerTick = [&] {
            const qint64 speakerGapNs = noteTick(lastSpeakerTickNs, maxSpeakerGapNs);
            {
                const RemoteAudioReceiverTelemetry t = receiver.telemetry();
                peakHoldMs = std::max(peakHoldMs, t.jitterHoldMs.value_or(0.0));
                const auto events = bus->dryEventsForTesting();
                for (; dryEventsSeen < events.size(); ++dryEventsSeen) {
                    if (dryEventsSeen == 0) { continue; } // the first push's own
                    drySnapshots << QStringLiteral(
                        "%1 dry at %2 ms: late=%3 interruptions=%4 burstDropped=%5 gaps=%6 "
                        "skipped=%7 concealed=%8 holdMs=%9 peakHoldMs=%10 underflows=%11 "
                        "speakerQueuedMs=%12 maxWorkerWakeGapMs=%13 speakerTickGapMs=%14 "
                        "sourceTickGapMs=%15")
                        .arg(events[dryEventsSeen].frames)
                        .arg(double(events[dryEventsSeen].atFrame) * 1000.0 / rate, 0, 'f', 1)
                        .arg(t.latePackets).arg(t.linkInterruptions).arg(t.burstDroppedPackets)
                        .arg(t.streamGapReanchors).arg(t.skippedIntervals).arg(t.concealedPackets)
                        .arg(t.jitterHoldMs.value_or(-1)).arg(peakHoldMs).arg(t.underflows)
                        .arg(t.speakerQueuedMs.value_or(-1), 0, 'f', 1)
                        .arg(t.maxWorkerWakeGapMs, 0, 'f', 1)
                        .arg(double(speakerGapNs) / 1e6, 0, 'f', 1)
                        .arg(double(lastSourceGapNs) / 1e6, 0, 'f', 1);
                }
            }
            const qint64 before = bus->heard.size() / channels;
            if (bus->renderDue() <= 0) { return; }
            if (toneHeard.isEmpty()
                && qint64(packet) * PcmAudioCodecConfig::kPacketFrames >= kToneEndFrame) {
                toneHeard = bus->heard; // the source has just sent its last tone
            }
            if (qint64(packet) * PcmAudioCodecConfig::kPacketFrames < kOnsetFrame
                || roughHeardFrame >= 0) {
                return;
            }
            for (qint64 k = before; k < bus->heard.size() / channels; ++k) {
                if (std::abs(bus->heard.at(k * channels)) > 0.02f) {
                    roughHeardFrame = k;
                    atOnset = receiver.telemetry();
                    break;
                }
            }
        };
        const auto onsetHeard = [&] {
            return roughHeardFrame >= 0 || !errors.isEmpty() || !restarts.isEmpty();
        };
        const auto onsetPlayed = [&] {
            return bus->heard.size() / channels >= roughHeardFrame + rate / 50
                || !errors.isEmpty() || !restarts.isEmpty();
        };
        if (virtualTime) {
            qint64 lastPassNs = virtualNs;
            const auto runVirtual = [&](const std::function<bool()>& until, qint64 timeoutMs) {
                for (qint64 ms = 0; ms < timeoutMs && !until(); ++ms) {
                    virtualNs += 1'000'000;
                    const int sentBefore = packet;
                    sourceTick();
                    // A held worker runs no pass; the source and the
                    // speaker go on.
                    const qint64 playMs = (virtualNs - playOriginNs) / 1'000'000;
                    const bool held = workerHeld && playMs >= heldFromMs && playMs < heldToMs;
                    if (!held && (packet != sentBefore || virtualNs - lastPassNs >= 2'000'000)) {
                        receiver.runWorkerPassForTest();
                        lastPassNs = virtualNs;
                    }
                    speakerTick();
                    QCoreApplication::processEvents(); // a fault's queued signal
                }
                return until();
            };
            QVERIFY(runVirtual(onsetHeard, 10000));
            QVERIFY(runVirtual(onsetPlayed, 5000));
        } else {
            QTimer source;
            source.setTimerType(Qt::PreciseTimer);
            source.setInterval(1);
            connect(&source, &QTimer::timeout, this, sourceTick);
            QTimer speaker;
            speaker.setTimerType(Qt::PreciseTimer);
            speaker.setInterval(1);
            connect(&speaker, &QTimer::timeout, this, speakerTick);
            source.start();
            speaker.start();
            QTRY_VERIFY_WITH_TIMEOUT(onsetHeard(), 10000);
            QTRY_VERIFY_WITH_TIMEOUT(onsetPlayed(), 5000);
            source.stop();
            speaker.stop();
        }
        QVERIFY2(errors.isEmpty(), errors.isEmpty() ? "" : qPrintable(errors.first().first().toString()));
        QVERIFY2(restarts.isEmpty(), restarts.isEmpty() ? "" : qPrintable(restarts.first().first().toString()));

        // On the real clock the device plays on wall time, so it also runs
        // short when the host does not run the receiver's worker for longer
        // than the queue it keeps (seen at load 9 to 32: a 2 ms wait that
        // returned after 26 ms, no lock held). That silence is the host's,
        // not the receiver's: it counts only when the worker had left its
        // full target queued (two 10 ms blocks, or the callback and one
        // block) and the device had run out before the worker next looked.
        // A worker that was awake while the queue ran down, or left less
        // than its target, still fails. On virtual time nothing is the
        // host's, but for the rows that hold the worker up as a host does.
        // The tone check below measures 250 ms that hold none of
        // the host's silence: all of it as heard (heardFrames), not only
        // the frames the speaker's timer had yet to play out when the
        // worker came back (frames, which the dry count holds).
        const int speakerTargetFrames = std::max(2 * (rate / 100), bus->callbackFrames + rate / 100);
        qint64 hostStalledDryFrames = 0;
        std::vector<std::pair<qint64, qint64>> hostStalls; // heard frames [first, end)
        if (!virtualTime || workerHeld) {
            for (const auto& e : bus->dryEventsForTesting()) {
                if (e.wokeAfterDry && e.queuedBeforeStall >= speakerTargetFrames) {
                    hostStalledDryFrames += e.frames;
                    hostStalls.emplace_back(e.heardFrame, e.heardFrame + e.heardFrames);
                    qInfo().noquote() << QStringLiteral(
                        "host stall: %1 dry at %2 ms, the worker unscheduled %3 ms with %4 frames "
                        "queued (target %5); %6 ms of silence heard")
                        .arg(e.frames).arg(double(e.atFrame) * 1000.0 / rate, 0, 'f', 1)
                        .arg(double(e.stallNs) / 1e6, 0, 'f', 1).arg(e.queuedBeforeStall)
                        .arg(speakerTargetFrames)
                        .arg(double(e.heardFrames) * 1000.0 / rate, 0, 'f', 1);
                }
            }
        }
        // What the run held, said once, by whichever check fails first.
        // The tone check comes first, and a run whose tones read low used
        // to end there with no word on why (2026-10-11, the 48 kHz mono
        // row at 0.093 for 0.1, no host stall near its window).
        bool runExplained = false;
        const auto explainRun = [&] {
            if (runExplained) { return; }
            runExplained = true;
            QStringList events;
            for (const auto& e : bus->dryEventsForTesting()) {
                events << QStringLiteral("%1 dry at %2 ms (woke after dry %3, queued %4, stall %5 ms)")
                              .arg(e.frames)
                              .arg(double(e.atFrame) * 1000.0 / rate, 0, 'f', 1)
                              .arg(e.wokeAfterDry ? QStringLiteral("yes") : QStringLiteral("no"))
                              .arg(e.queuedBeforeStall)
                              .arg(double(e.stallNs) / 1e6, 0, 'f', 1);
            }
            qInfo().noquote() << QStringLiteral("first push at %1 ms; dry events: %2")
                .arg(double(bus->firstPushDueFrameForTesting()) * 1000.0 / rate, 0, 'f', 1)
                .arg(events.join(QStringLiteral(", ")));
            // R-R3-21: counters at zero, a peak hold of 80 and a tick gap
            // longer than the speaker's queue say the harness starved; late
            // packets, interruptions, skips or a deeper hold say the new
            // path ran. A dry event the speaker timer never saw (it ended
            // first) has no snapshot.
            for (const QString& snapshot : std::as_const(drySnapshots)) {
                qInfo().noquote() << snapshot;
            }
            qInfo().noquote() << QStringLiteral("largest tick gaps: source %1 ms, speaker %2 ms")
                .arg(double(maxSourceGapNs) / 1e6, 0, 'f', 1)
                .arg(double(maxSpeakerGapNs) / 1e6, 0, 'f', 1);
        };
        // Played at the device's rate: the tones at their own pitch and
        // level over the last 250 ms heard before the tones ended (before
        // any host stall in them).
        const qint64 toneFrames = rate / 4;
        qint64 toneEnd = toneHeard.size() / channels;
        for (bool moved = true; moved;) {
            moved = false;
            for (const auto& [first, end] : hostStalls) {
                if (first < toneEnd && end > toneEnd - toneFrames) {
                    toneEnd = first;
                    moved = true;
                }
            }
        }
        const qint64 toneFirst = toneEnd - toneFrames;
        // Stalls back to the start of playback leave nothing to measure.
        QVERIFY2(toneFirst > rate / 2,
                 qPrintable(QStringLiteral("no 250 ms of the tones is clear of the host's silence "
                                           "(%1 host stalls); this row needs a quiet machine")
                                .arg(hostStalls.size())));
        const double leftLow = heardToneAmplitude(toneHeard, channels, 0, 997, rate, toneFirst, toneFrames);
        const double leftHigh = heardToneAmplitude(toneHeard, channels, 0, 1703, rate, toneFirst, toneFrames);
        // A check that fails below says what the run held, and a tone check
        // what it measured.
        auto explainOnFailure = qScopeGuard([&] { explainRun(); });
        auto explainTonesOnFailure = qScopeGuard([&] {
            qint64 silent = 0;
            for (qint64 f = toneFirst; f < toneEnd; ++f) {
                if (toneHeard.at(f * channels) == 0.0f) { ++silent; }
            }
            qInfo().noquote() << QStringLiteral(
                "tones measured over %1 to %2 ms of the %3 ms heard when they ended: %4 ms of it "
                "silent")
                .arg(double(toneFirst) * 1000.0 / rate, 0, 'f', 1)
                .arg(double(toneEnd) * 1000.0 / rate, 0, 'f', 1)
                .arg(double(toneHeard.size() / channels) * 1000.0 / rate, 0, 'f', 1)
                .arg(double(silent) * 1000.0 / rate, 0, 'f', 1);
        });
        if (channels == 2) {
            const double rightHigh = heardToneAmplitude(toneHeard, channels, 1, 1703, rate, toneFirst, toneFrames);
            const double rightLow = heardToneAmplitude(toneHeard, channels, 1, 997, rate, toneFirst, toneFrames);
            QVERIFY2(std::abs(leftLow - 0.2) < 0.01, qPrintable(QString::number(leftLow)));
            QVERIFY2(std::abs(rightHigh - 0.2) < 0.01, qPrintable(QString::number(rightHigh)));
            QVERIFY2(leftHigh < 0.005 && rightLow < 0.005,
                     qPrintable(QStringLiteral("%1 %2").arg(leftHigh).arg(rightLow)));
        } else {
            // (left + right) / 2: each tone at half its level.
            QVERIFY2(std::abs(leftLow - 0.1) < 0.005, qPrintable(QString::number(leftLow)));
            QVERIFY2(std::abs(leftHigh - 0.1) < 0.005, qPrintable(QString::number(leftHigh)));
        }
        explainTonesOnFailure.dismiss();

        // Once playing, the speaker never ran short: any silence it played
        // for want of audio came before the receiver's first write to it.
        // R-R3-21: the baseline is the count at that first write, so the
        // check covers the tones as well as what follows them. Silence the
        // host caused is not the receiver's (above).
        QVERIFY(bus->playedDryFramesAtFirstPushForTesting() >= 0);
        const qint64 receiverDryFrames = bus->playedDryFramesForTesting() - hostStalledDryFrames;
        if (receiverDryFrames != bus->playedDryFramesAtFirstPushForTesting()) { explainRun(); }
        QCOMPARE(receiverDryFrames, bus->playedDryFramesAtFirstPushForTesting());

        // The delay readout at the moment the onset was first heard.
        QVERIFY(atOnset && atOnset->playout);
        const RemoteAudioPlayoutPoint& playout = *atOnset->playout;
        QCOMPARE(playout.deviceRateHz, rate);
        QCOMPARE(playout.callbackFrames, bus->callbackFrames);
        QCOMPARE(playout.pipelineDelayFrames, RemoteAudioRateMatcher::filterDelayFrames(rate));
        QVERIFY(atOnset->speakerQueuedMs);
        QVERIFY(*atOnset->speakerQueuedMs > 0.0 && *atOnset->speakerQueuedMs < 100.0);
        QCOMPARE(atOnset->underflows, 0);
        QCOMPARE(atOnset->overflows, 0);
        // The onset frame is heard where the newest matched frame's time
        // says, less the stream time between them (and the matcher's
        // stretch, zero on one steady clock but counted as the app does).
        const qint64 predictedNs = playout.playoutNs() - playout.matcherStretchNs()
            - (qint64(playout.rtpTimestamp) - kOnsetFrame) * 1'000'000'000 / 48000;
        float peak = 0.0f;
        for (qint64 k = roughHeardFrame; k < roughHeardFrame + rate / 50; ++k) {
            peak = std::max(peak, bus->heard.at(k * channels));
        }
        // A long host stall near the end of the tones leaves them playing
        // when the onset is sent, and the first sound heard after that is
        // then a tone (0.2 at most), not the onset (0.5).
        QVERIFY2(peak > 0.3f,
                 qPrintable(QStringLiteral("the first sound heard once the onset was sent peaks at "
                                           "%1, which is not the onset (%2 host stalls)")
                                .arg(peak).arg(hostStalls.size())));
        qint64 heardFrame = roughHeardFrame;
        while (bus->heard.at(heardFrame * channels) < peak / 2.0f) { ++heardFrame; }
        const qint64 heardNs = playOriginNs + heardFrame * 1'000'000'000 / rate;
        // A host stall (above) after the readout was measured and before the
        // onset played put its silence ahead of the onset: the onset is
        // heard exactly that much later than the readout could know.
        qint64 hostSilenceAheadNs = 0;
        for (const auto& [first, end] : hostStalls) {
            const qint64 firstNs = playOriginNs + first * 1'000'000'000 / rate;
            if (firstNs >= playout.measuredNs && first < heardFrame) {
                hostSilenceAheadNs += (end - first) * 1'000'000'000 / rate;
            }
        }
        const double missMs = double(predictedNs + hostSilenceAheadNs - heardNs) / 1e6;
        const double accuracyMs = double(playout.accuracyNs()) / 1e6;
        qInfo().noquote() << QStringLiteral(
            "%1 Hz %2 ch: onset heard %3 ms after capture, readout misses by %4 ms "
            "(accuracy %5 ms); matcher %6 + speaker %7 frames, dry %8 frames, host silence "
            "ahead %9 ms")
            .arg(rate).arg(channels)
            .arg(double(heardNs - (sourceOriginNs + kOnsetFrame * 1'000'000'000 / 48000)) / 1e6, 0, 'f', 2)
            .arg(missMs, 0, 'f', 3).arg(accuracyMs, 0, 'f', 3)
            .arg(playout.matcherFillFrames).arg(playout.speakerQueuedFrames)
            .arg(bus->playedDryFramesForTesting())
            .arg(double(hostSilenceAheadNs) / 1e6, 0, 'f', 3);
        QVERIFY2(std::abs(missMs) <= accuracyMs + kToleranceMs,
                 qPrintable(QStringLiteral("missed by %1 ms, accuracy %2 ms").arg(missMs).arg(accuracyMs)));
        explainOnFailure.dismiss();
        receiver.stop();
    }

    // R-R3-21, the operator's live test (2026-09-26): a jittery WAN path
    // stalls for 250-480 ms and then delivers what it held back to back.
    // 200 Opus packets at 40 ms, each delayed 0-30 ms on the way (seeded);
    // every 2 s the link holds some of them and delivers them in one
    // burst; 2% never arrive (seeded). Two rows: a
    // 390 ms arrival gap (350 ms held, nine packets) and the top of the
    // operator's range, a 460 ms gap (420 ms held, eleven packets). The
    // window must ride through: no restart, no error, every interval of
    // the timeline decoded, concealed or skipped (decoded + concealed +
    // skipped intervals cover it), and the hold deepens after the first
    // stall's late packets. A jittered steady stretch after it lets the
    // hold ease back at 20 ms a second, and (review I2) the delay the
    // operator hears comes back down with it, to near where it was before
    // the first stall. Audio is skipped only to take a standing delay
    // away, never once the delay is back. A
    // restart here is answered as the window would, with a fresh context
    // on the next packet, so the count is the count.
    // The speaker holds a real DeviceRateMatcher, as every speaker output
    // of the app does, so the rows run the playback the operator hears
    // (R-AUD-15) and not the receiver's own rate matcher.
    // Each row also runs on virtual time: the receiver in its test-only
    // step mode, and its clock and the speaker's callbacks on one counter
    // the test advances 1 ms at a time. Packets go in when due, and the
    // worker runs a pass when a packet arrived or its 2 ms wait ran out, as
    // its wait_for does. The same checks then hold with no scheduler in the
    // loop: a run gives the same result every time, whatever the load.
    void wifiStallBurstConcealsWithoutRestart_data()
    {
        QTest::addColumn<qint64>("heldMs");
        QTest::addColumn<int>("burst");
        QTest::addColumn<bool>("virtualTime");
        QTest::addColumn<quint32>("seed");
        constexpr quint32 kSeed = 20260926;
        QTest::newRow("390 ms gaps") << qint64(350) << 9 << false << kSeed;
        QTest::newRow("460 ms gaps") << qint64(420) << 11 << false << kSeed;
        QTest::newRow("390 ms gaps, virtual time") << qint64(350) << 9 << true << kSeed;
        QTest::newRow("460 ms gaps, virtual time") << qint64(420) << 11 << true << kSeed;
        // The receiver's own rate matcher ended this pattern 86 ms above its
        // starting delay, which crept up between skips: that matcher took
        // its own slow playing for the source's clock (2026-12-23).
        QTest::newRow("460 ms gaps, delay once crept up, virtual time")
            << qint64(420) << 11 << true << quint32(1005);
        // The pattern whose last standing delay is shed latest, about 10.6 s
        // before the run ends, of the 133 tried (1000 to 1132). None comes
        // near the end: the speaker's matcher plays the rest down itself.
        QTest::newRow("460 ms gaps, latest skip, virtual time")
            << qint64(420) << 11 << true << quint32(1066);
    }
    void wifiStallBurstConcealsWithoutRestart()
    {
        QFETCH(qint64, heldMs);
        QFETCH(int, burst);
        QFETCH(bool, virtualTime);
        QFETCH(quint32, seed);
        constexpr quint32 kSsrc = 761;
        constexpr int kStallPackets = 200;
        constexpr int kSteadyPackets = 650; // 26 s of steady link after
        constexpr int kTotal = kStallPackets + kSteadyPackets;
        constexpr int kCallbackFrames = 128;
        constexpr qint64 kStallEveryMs = 2000;
        constexpr qint64 kLeadMs = 200; // setup time before the first packet

        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        QVector<QByteArray> packets;
        for (int packet = 0; packet < kTotal; ++packet) {
            const auto encoded = encoder.encode(pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            packets.append(encoded.packet);
        }
        // When each packet arrives (ms from the start), or -1 if never.
        QRandomGenerator random(seed);
        QVector<qint64> arrivalMs(kTotal);
        int dropped = 0;
        int largestBurst = 0;
        for (int packet = 0, run = 0; packet < kTotal; ++packet) {
            const qint64 nominal = qint64(packet) * 40;
            const qint64 phase = nominal % kStallEveryMs;
            const bool stalled = packet < kStallPackets && nominal >= kStallEveryMs && phase < heldMs;
            run = stalled ? run + 1 : 0;
            largestBurst = std::max(largestBurst, run);
            arrivalMs[packet] = kLeadMs + (stalled ? nominal - phase + heldMs
                                                   : nominal + random.bounded(31));
            if (packet < kStallPackets && random.bounded(100) < 2) {
                arrivalMs[packet] = -1;
                ++dropped;
            }
        }
        QCOMPARE(largestBurst, burst);

        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        // Virtual time: ns from the start, advanced by the test.
        qint64 virtualNs = 0;
        const std::function<qint64()> elapsedNs = virtualTime
            ? std::function<qint64()>([&virtualNs] { return virtualNs; })
            : std::function<qint64()>([started] {
                  return qint64(std::chrono::duration_cast<std::chrono::nanoseconds>(
                      Clock::now() - started).count());
              });
        AudioEngine engine;
        engine.setVolume(1.0f);
        AudioStreamRequest request;
        request.sampleRate = 48000;
        auto sink = std::make_unique<FakeMatcherAudioBus>(request, true, kCallbackFrames);
        AudioFormat format;
        format.sampleRate = 48000;
        format.channels = 2;
        format.sample = AudioFormat::Sample::Float32;
        QVERIFY(sink->open(format));
        sink->writeClockForTest = elapsedNs;
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        QVERIFY(engine.remotePlaybackIntoMatcher());
        // The receiver's clock counts from the test's start, so a playout
        // point says how long after its capture a sample is heard (up to a
        // constant: the lead and the packet's own length).
        RemoteAudioReceiver receiver(&engine, nullptr, elapsedNs);
        receiver.setStepModeForTest(virtualTime);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QStringList restartReasons;
        int next = 0;
        connect(&receiver, &RemoteAudioReceiver::restartRequested, this,
                [&](const QString& reason, RemoteAudioReceiver::Fault) {
            restartReasons << reason;
            receiver.start(kSsrc, quint32(next) * 1920u);
        });
        QVERIFY(receiver.start(kSsrc, 0));

        // On virtual time the speaker plays on the same counter, a callback
        // as each one's time has passed, read each step (virtualStep).
        std::optional<Test::HighResolutionWait> sourceWait;
        std::optional<DeviceThread> device;
        if (!virtualTime) {
            sourceWait.emplace();
            device.emplace([bus](const DeviceThread::StopFlag& stop) {
                Test::HighResolutionWait deviceWait;
                const auto begun = Clock::now();
                quint64 callback = 1;
                while (!stop.stopRequested()) {
                    deviceWait.until(begun + std::chrono::nanoseconds(
                        callback * quint64(kCallbackFrames) * 1'000'000'000ull / 48'000ull));
                    if (stop.stopRequested()) { break; }
                    bus->pumpForTest(kCallbackFrames);
                    ++callback;
                }
            });
        }

        double peakHoldMs = 0.0;
        const qint64 endMs = kLeadMs + qint64(kTotal) * 40;
        // When audio was skipped in the steady stretch (ms from the start),
        // to show each skip took a standing delay away.
        constexpr qint64 kSteadyFromMs = kLeadMs + qint64(kStallPackets) * 40;
        quint64 skippedSoFar = 0;
        QList<qint64> steadySkipsMs;
        // The heard delay (ms, up to a constant) sampled over the run, by
        // when it was sampled (ms from the start).
        QList<std::pair<qint64, double>> heardDelay;
        // The same samples' reorder queue and rate-matcher fill (ms), for
        // a failure's log.
        QList<std::pair<double, double>> buffers;
        const auto sample = [&] {
            const auto telemetry = receiver.telemetry();
            if (telemetry.jitterHoldMs) {
                peakHoldMs = std::max(peakHoldMs, *telemetry.jitterHoldMs);
            }
            if (telemetry.skippedIntervals != skippedSoFar) {
                skippedSoFar = telemetry.skippedIntervals;
                const qint64 atMs = elapsedNs() / 1'000'000;
                if (atMs >= kSteadyFromMs) { steadySkipsMs.append(atMs); }
            }
            if (telemetry.playout) {
                const RemoteAudioPlayoutPoint& point = *telemetry.playout;
                const qint64 capturedNs = qint64(point.rtpTimestamp) * 1'000'000'000 / 48'000;
                // As the app reads it: less the matcher's stretch while it
                // corrects (see playsOnEverySpeakerFormat).
                heardDelay.append({elapsedNs() / 1'000'000,
                                   double(point.playoutNs() - point.matcherStretchNs() - capturedNs)
                                       / 1e6});
                buffers.append({telemetry.reorderQueuedMs.value_or(-1),
                                double(point.matcherFillFrames) / 48.0});
            }
        };
        // Virtual time, one 1 ms step: the worker's pass for what arrived
        // at this time (or its 2 ms wait running out), the speaker's
        // callbacks due so far, the Qt loop, then the clock moves on.
        qint64 lastPassNs = 0;
        bool arrived = false;
        qint64 callbacksPlayed = 0;
        const auto virtualStep = [&](bool sampling) {
            if (arrived || virtualNs - lastPassNs >= 2'000'000) {
                receiver.runWorkerPassForTest();
                lastPassNs = virtualNs;
                arrived = false;
            }
            while ((callbacksPlayed + 1) * kCallbackFrames * 1'000'000'000 / 48'000 <= virtualNs) {
                bus->pumpForTest(kCallbackFrames);
                ++callbacksPlayed;
            }
            QCoreApplication::processEvents();
            if (sampling) { sample(); }
            virtualNs += 1'000'000;
        };
        for (next = 0; next < kTotal; ++next) {
            if (arrivalMs.at(next) < 0) { continue; }
            if (virtualTime) {
                while (virtualNs < arrivalMs.at(next) * 1'000'000) { virtualStep(true); }
                receiver.submit(packets.at(next));
                arrived = true;
                continue;
            }
            const auto due = started + std::chrono::milliseconds(arrivalMs.at(next));
            // The Qt loop runs while waiting, so a restart is answered.
            while (Clock::now() < due) {
                QCoreApplication::processEvents();
                sample();
                sourceWait->until(std::min(due, Clock::now() + std::chrono::milliseconds(2)));
            }
            receiver.submit(packets.at(next));
        }
        // Wait until the last packet has been released for playback.
        RemoteAudioReceiverTelemetry telemetry;
        const qint64 deadlineNs = elapsedNs() + 1'500'000'000;
        while (elapsedNs() < deadlineNs) {
            QCoreApplication::processEvents();
            telemetry = receiver.telemetry();
            if (telemetry.release && telemetry.release->rtpTimestamp >= quint32(kTotal) * 1920u) {
                break;
            }
            if (virtualTime) {
                virtualStep(false);
            } else {
                sourceWait->until(Clock::now() + std::chrono::milliseconds(2));
            }
        }
        const std::optional<double> holdAtEnd = telemetry.jitterHoldMs;
        const std::optional<double> queuedAtEnd = telemetry.reorderQueuedMs;
        if (device) {
            device->requestStop();
            device->join();
        }
        QCoreApplication::processEvents();
        receiver.stop();

        // Before the first stall (after start-up settles), and over the
        // last second of the steady stretch.
        const auto meanDelay = [&](qint64 fromMs, qint64 toMs) {
            double sum = 0.0;
            int count = 0;
            for (const auto& [atMs, delayMs] : heardDelay) {
                if (atMs >= fromMs && atMs < toMs) { sum += delayMs; ++count; }
            }
            return count > 0 ? sum / count : -1.0;
        };
        const double baselineDelayMs = meanDelay(kLeadMs + 800, kLeadMs + kStallEveryMs - 50);
        const double endDelayMs = meanDelay(endMs - 1000, endMs);
        double peakDelayMs = 0.0;
        for (const auto& entry : heardDelay) { peakDelayMs = std::max(peakDelayMs, entry.second); }

        const QString evidence = QStringLiteral(
            "restarts=%1 errors=%2 decoded=%3 concealed=%4 late=%5 dropped=%6 skipped=%7 "
            "gaps=%8 burstDropped=%9 interruptions=%10/rewound %19 peakHoldMs=%11 holdAtEndMs=%12 "
            "queuedAtEndMs=%13 delayMs baseline=%14 peak=%15 end=%16 maxWorkerWakeGapMs=%17 "
            "first=%18")
            .arg(restartReasons.size()).arg(errors.count())
            .arg(telemetry.decodedPackets).arg(telemetry.concealedPackets)
            .arg(telemetry.latePackets).arg(dropped).arg(telemetry.skippedIntervals)
            .arg(telemetry.streamGapReanchors).arg(telemetry.burstDroppedPackets)
            .arg(telemetry.linkInterruptions)
            .arg(peakHoldMs).arg(holdAtEnd.value_or(-1)).arg(queuedAtEnd.value_or(-1))
            .arg(baselineDelayMs, 0, 'f', 1).arg(peakDelayMs, 0, 'f', 1).arg(endDelayMs, 0, 'f', 1)
            .arg(telemetry.maxWorkerWakeGapMs, 0, 'f', 1)
            .arg(restartReasons.isEmpty() ? QStringLiteral("none") : restartReasons.first())
            .arg(telemetry.rewoundIntervals);
        qInfo().noquote() << evidence;
        {
            // The heard delay second by second, for a failure's log.
            QStringList series;
            for (qint64 second = 0; second * 1000 < endMs; ++second) {
                double reorder = 0.0, fill = 0.0;
                int count = 0;
                for (qsizetype i = 0; i < heardDelay.size(); ++i) {
                    if (heardDelay.at(i).first / 1000 == second) {
                        reorder += buffers.at(i).first;
                        fill += buffers.at(i).second;
                        ++count;
                    }
                }
                series << QStringLiteral("%1/%2/%3")
                              .arg(meanDelay(second * 1000, second * 1000 + 1000), 0, 'f', 0)
                              .arg(count ? reorder / count : -1, 0, 'f', 0)
                              .arg(count ? fill / count : -1, 0, 'f', 0);
            }
            qInfo().noquote() << QStringLiteral("heard delay/reorder/matcher ms by second: %1")
                                     .arg(series.join(QLatin1Char(' ')));
            QStringList skips;
            for (const qint64 atMs : steadySkipsMs) {
                skips << QStringLiteral("%1/%2").arg(atMs).arg(meanDelay(atMs - 1000, atMs), 0, 'f', 0);
            }
            qInfo().noquote() << QStringLiteral("skips in the steady stretch, at ms/delay before: %1")
                                     .arg(skips.join(QLatin1Char(' ')));
        }
        QVERIFY2(restartReasons.isEmpty(), qPrintable(evidence));
        QVERIFY2(errors.isEmpty(), qPrintable(evidence));
        QVERIFY2(telemetry.release && telemetry.release->rtpTimestamp == quint32(kTotal) * 1920u,
                 qPrintable(evidence));
        // The whole timeline, exactly: every interval decoded, concealed or
        // skipped, less the intervals a rewind replayed (heard concealed,
        // then decoded).
        QVERIFY2(telemetry.decodedPackets + telemetry.concealedPackets + telemetry.skippedIntervals
                         - telemetry.rewoundIntervals == quint64(kTotal),
                 qPrintable(evidence));
        // Nearly all of it is the real audio: beyond the packets the link
        // lost, at most one burst's worth was concealed instead of played,
        // and what was skipped to bring the delay back down.
        QVERIFY2(telemetry.decodedPackets + telemetry.trimmedPackets
                     >= quint64(kTotal - dropped - largestBurst),
                 qPrintable(evidence));
        // Once the delay is back, on-time audio is not skipped: the jitter
        // of the steady stretch is no standing excess. A skip is right only
        // when the delay stood above the reserve shedding leaves alone for
        // the whole second before it. When the last one comes is not fixed:
        // a dip in the queue restarts that second, so a few ms of thread
        // timing can move it by seconds, into the end of the run. Load
        // findings 2: a
        // receive-worker stall (a wake gap over AudioJitterBuffer::kStallNs)
        // now arms shedding, and the backlog it leaves is shed, rightly,
        // whenever it comes; so this holds for a run without one (a 49 ms
        // gap in the last 3 s at load 149 shed one interval there).
        if (telemetry.maxWorkerWakeGapMs * 1e6 <= double(AudioJitterBuffer::kStallNs)) {
            for (const qint64 atMs : steadySkipsMs) {
                const double beforeMs =
                    meanDelay(atMs - AudioJitterBuffer::kShrinkIntervalNs / 1'000'000, atMs);
                QVERIFY2(beforeMs > baselineDelayMs
                                        + double(AudioJitterBuffer::kShedReserveNs) / 1e6,
                         qPrintable(QStringLiteral("audio skipped at %1 ms with the delay at %2 ms; %3")
                                        .arg(atMs).arg(beforeMs, 0, 'f', 1).arg(evidence)));
            }
        }
        // The first stall's packets came in late and deepened the hold.
        QVERIFY2(telemetry.latePackets > 0 && telemetry.linkInterruptions > 0, qPrintable(evidence));
        QVERIFY2(peakHoldMs > double(AudioJitterBuffer::kHoldNs) / 1e6 + 100.0,
                 qPrintable(evidence));
        QVERIFY2(peakHoldMs <= double(AudioJitterBuffer::kMaxHoldNs) / 1e6, qPrintable(evidence));
        // The steady stretch eased the hold all the way back, and the delay
        // with it: the readout's hold and what the operator hears agree.
        QVERIFY2(holdAtEnd && *holdAtEnd == double(AudioJitterBuffer::kHoldNs) / 1e6,
                 qPrintable(evidence));
        QVERIFY2(baselineDelayMs > 0.0 && peakDelayMs > baselineDelayMs + 150.0,
                 qPrintable(evidence));
        // A receive-worker stall leaves its backlog standing with no late
        // packet. Load findings 2: a stall (a wake gap over
        // AudioJitterBuffer::kStallNs) arms shedding, and that excess is
        // shed once it has stood a whole second, 40 ms a second; a worker
        // stall of 50 ms or more can still come too near the end for it to
        // be gone, so only a worker that kept waking is held to the
        // delay's return.
        if (telemetry.maxWorkerWakeGapMs < 50.0) {
            QVERIFY2(endDelayMs > 0.0 && endDelayMs <= baselineDelayMs + 80.0,
                     qPrintable(evidence));
        } else {
            qInfo().noquote() << QStringLiteral("delay-return check not applied: the worker went "
                                                "%1 ms between wakes")
                .arg(telemetry.maxWorkerWakeGapMs, 0, 'f', 1);
        }
    }

    // R-R3-21 (re-review, item 6): a deterministic look at the path the
    // playsOnEverySpeakerFormat dry events could come from. A lossless
    // stream on a 1 ms callback speaker with its own play clock: one packet
    // comes 180 ms late, after later packets have played, so it stays late
    // and deepens the hold without adding audio, and playback runs on
    // demand, with the deeper hold's audio queued ahead (about 200 ms).
    // Then the producer pauses (the paused packets arrive together at its
    // end): 40 ms, well inside that lead, and 248 ms, more than it, so the
    // queue runs empty mid-stream and the rate matcher would underflow. The
    // window must stay on the air through the stream: no restart, no
    // error, and the speaker never runs dry once playing. (The stream's
    // end, a true outage, is not judged here.)
    void lateAfterPlayedAudioThenAPauseStaysOnTheAir_data()
    {
        QTest::addColumn<int>("pausePackets");
        // Item 6's own question: a short pause after a grow-without-rewind
        // does not starve the speaker (about 200 ms is queued ahead).
        QTest::newRow("40 ms pause") << 10;
        // A pause longer than that lead runs the queue empty.
        QTest::newRow("248 ms pause") << 62;
    }
    void lateAfterPlayedAudioThenAPauseStaysOnTheAir()
    {
        QFETCH(int, pausePackets);
        constexpr quint32 kSsrc = 764;
        constexpr int kPackets = 750;               // 3 s at 4 ms
        constexpr int kLate = 250;                  // sent 180 ms late
        constexpr int kPauseFrom = 400;             // then held for the pause
        const int kPauseTo = kPauseFrom + pausePackets;
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        bus->callbackFrames = 48; // a 1 ms callback device
        engine.setSpeakersBusForTest(std::move(sink));
        QElapsedTimer clock;
        clock.start();
        RemoteAudioReceiver receiver(&engine, nullptr, [&clock] { return clock.nsecsElapsed(); });
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0, RemoteAudioProfile::Lossless));
        bus->setPlayClockForTesting([&clock] { return clock.nsecsElapsed(); });
        DeviceThread device([bus](const DeviceThread::StopFlag& stop) {
            while (!stop.stopRequested()) {
                bus->renderDue();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        });
        std::vector<std::pair<qint64, int>> schedule; // (ms, packet)
        for (int p = 0; p < kPackets; ++p) {
            qint64 at = qint64(p) * 4;
            if (p == kLate) { at += 180; }
            if (p >= kPauseFrom && p < kPauseTo) { at = qint64(kPauseTo) * 4; }
            schedule.push_back({at, p});
        }
        std::stable_sort(schedule.begin(), schedule.end(),
                         [](const auto& a, const auto& b) { return a.first < b.first; });
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now() + std::chrono::milliseconds(50);
        for (const auto& [at, p] : schedule) {
            std::this_thread::sleep_until(started + std::chrono::milliseconds(at));
            receiver.submit(losslessTonePacket(p, kSsrc));
        }
        // The stream's last packet is in; judge up to here.
        const qint64 streamEndFrame = (clock.nsecsElapsed() - bus->playClockOriginNs()) * 48 / 1'000'000;
        QCoreApplication::processEvents();
        const RemoteAudioReceiverTelemetry telemetry = receiver.telemetry();
        device.requestStop();
        device.join();
        receiver.stop();
        QStringList dry;
        qint64 dryInStream = 0;
        for (const auto& e : bus->dryEventsForTesting()) {
            dry << QStringLiteral("%1 at %2 ms").arg(e.frames).arg(double(e.atFrame) / 48.0, 0, 'f', 1);
            if (e.atFrame < streamEndFrame) { dryInStream += e.frames; }
        }
        const QString evidence = QStringLiteral(
            "restarts=%1 errors=%2 reason=%3 late=%4 interruptions=%5 concealed=%6 decoded=%7 "
            "holdMs=%8 underflows=%9 maxWakeGapMs=%10 firstPushMs=%11 dry=[%12] "
            "accepted=%13 gaps=%14 skipped=%15 burstDropped=%16 duplicate=%17 missing=%18")
            .arg(restarts.count()).arg(errors.count())
            .arg(restarts.isEmpty() ? QStringLiteral("none") : restarts.first().first().toString())
            .arg(telemetry.latePackets).arg(telemetry.linkInterruptions)
            .arg(telemetry.concealedPackets).arg(telemetry.decodedPackets)
            .arg(telemetry.jitterHoldMs.value_or(-1)).arg(telemetry.underflows)
            .arg(telemetry.maxWorkerWakeGapMs, 0, 'f', 1)
            .arg(double(bus->firstPushDueFrameForTesting()) / 48.0, 0, 'f', 1)
            .arg(dry.join(QStringLiteral(", ")))
            .arg(telemetry.acceptedPackets).arg(telemetry.streamGapReanchors)
            .arg(telemetry.skippedIntervals).arg(telemetry.burstDroppedPackets)
            .arg(telemetry.duplicatePackets).arg(telemetry.missingPackets);
        qInfo().noquote() << evidence;
        QVERIFY2(restarts.isEmpty() && errors.isEmpty(), qPrintable(evidence));
        QVERIFY2(telemetry.latePackets >= 1 && telemetry.linkInterruptions >= 1, qPrintable(evidence));
        // The long pause did run the queue dry: its intervals were
        // concealed. The short one needed none.
        if (pausePackets > 50) {
            QVERIFY2(telemetry.concealedPackets > 1, qPrintable(evidence));
        } else {
            QVERIFY2(telemetry.concealedPackets == 1, qPrintable(evidence));
        }
        // The speaker keeps 20 ms queued; a receive worker the machine left
        // unscheduled longer than that runs it dry whatever the stream does
        // (the harness starved, not this path), so only a worker that kept
        // waking is held to it. The counters above still apply.
        if (telemetry.maxWorkerWakeGapMs < 15.0) {
            QVERIFY2(dryInStream == bus->playedDryFramesAtFirstPushForTesting(),
                     qPrintable(evidence));
        } else {
            qInfo().noquote() << QStringLiteral("dry check not applied: the worker went %1 ms "
                                                "between wakes")
                .arg(telemetry.maxWorkerWakeGapMs, 0, 'f', 1);
        }
    }

    // R-R3-21: a speaker device that takes 400 ms to start pulling audio is
    // a slow device, not a dead link. Packets keep arriving at 40 ms; the
    // window must not ask the Core for a fresh context while it waits.
    void speakerThatStartsLateCausesNoRestart()
    {
        constexpr quint32 kSsrc = 762;
        constexpr int kPackets = 60;
        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        QVector<QByteArray> packets;
        for (int packet = 0; packet < kPackets; ++packet) {
            const auto encoded = encoder.encode(pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            QCOMPARE(encoded.status, OpusAudioCodecStatus::Accepted);
            packets.append(encoded.packet);
        }
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0));
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        DeviceThread device([bus, started](const DeviceThread::StopFlag& stop) {
            // Nothing is pulled for the first 400 ms.
            const auto first = started + std::chrono::milliseconds(400);
            quint64 callback = 0;
            while (!stop.stopRequested()) {
                std::this_thread::sleep_until(first + std::chrono::nanoseconds(
                    callback * 480ull * 1'000'000'000ull / 48'000ull));
                if (stop.stopRequested()) { break; }
                bus->render(480);
                ++callback;
            }
        });
        for (int packet = 0; packet < kPackets; ++packet) {
            std::this_thread::sleep_until(started + std::chrono::milliseconds(40 * packet));
            receiver.submit(packets.at(packet));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(300));
        device.requestStop();
        device.join();
        QCoreApplication::processEvents();
        const bool running = receiver.isRunning();
        const auto telemetry = receiver.telemetry();
        receiver.stop();
        const QString evidence = QStringLiteral("running=%1 restarts=%2 errors=%3 decoded=%4 "
                                                "concealed=%5 gaps=%6 reason=%7")
            .arg(running).arg(restarts.count()).arg(errors.count())
            .arg(telemetry.decodedPackets).arg(telemetry.concealedPackets)
            .arg(telemetry.streamGapReanchors)
            .arg(restarts.isEmpty() ? (errors.isEmpty() ? QStringLiteral("none")
                                                        : errors.first().first().toString())
                                    : restarts.first().first().toString());
        QVERIFY2(running && restarts.isEmpty() && errors.isEmpty(), qPrintable(evidence));
        QVERIFY2(telemetry.decodedPackets >= quint64(kPackets / 2), qPrintable(evidence));
    }

    // 2026-10-16 (JJ): a link that stalls for 0.7 s keeps its context. The
    // bench log showed a Wi-Fi, cellular or VPN link going quiet for 0.5 to
    // 0.9 s with no loss, and each stall cost a fresh context: 1.3 to 2.4 s
    // more silence and the jitter state thrown away. Now the receiver
    // conceals the gap and plays on, whatever the stall did to the packets:
    // delivered late all at once, lost, or held back at the Core, which
    // then goes on from the timestamp it stopped at (the stream comes back
    // behind what this computer played, and is re-anchored). The stall
    // counts as a link interruption, as the restart it used to cause did,
    // so the lossless link trial still sees it.
    void shortStallKeepsTheContextAndPlaysOn_data()
    {
        QTest::addColumn<bool>("lossless");
        QTest::addColumn<QString>("stall");
        for (bool lossless : {false, true}) {
            for (const char* stall : {"late", "lost", "paused"}) {
                QTest::addRow("%s, %s", lossless ? "lossless" : "Opus", stall)
                    << lossless << QString::fromLatin1(stall);
            }
        }
    }
    void shortStallKeepsTheContextAndPlaysOn()
    {
        QFETCH(bool, lossless);
        QFETCH(QString, stall);
        constexpr qint64 kStallMs = 700;
        constexpr qint64 kAfterMs = 3'000;
        MatcherPlaybackRig rig(lossless ? RemoteAudioProfile::Lossless : RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY2(rig.run(3'000), qPrintable(rig.faults()));
        const RemoteAudioReceiverTelemetry before = rig.telemetry();
        QVERIFY(before.running);

        bool alive = false;
        if (stall == QLatin1String("paused")) {
            alive = rig.pauseSource(kStallMs);
        } else {
            alive = rig.run(kStallMs, false);
            if (stall == QLatin1String("lost")) { rig.dropUndelivered(); }
        }
        QCoreApplication::processEvents();
        QVERIFY2(alive && rig.restarts.isEmpty() && rig.errors.isEmpty(),
                 qPrintable(QStringLiteral("the stall ended the context: %1").arg(rig.faults())));
        // The gap was heard as concealment (Opus) or silence (lossless).
        const RemoteAudioReceiverTelemetry during = rig.telemetry();
        QVERIFY2(during.concealedPackets - before.concealedPackets
                     >= quint64((kStallMs - 200) / rig.packetMs()),
                 qPrintable(QString::number(during.concealedPackets - before.concealedPackets)));

        QVERIFY2(rig.run(kAfterMs), qPrintable(rig.faults()));
        QCoreApplication::processEvents();
        QVERIFY2(rig.errors.isEmpty() && rig.restarts.isEmpty(), qPrintable(rig.faults()));
        const RemoteAudioReceiverTelemetry after = rig.telemetry();
        QVERIFY(after.running);
        QCOMPARE(after.generation, before.generation);
        // The stream plays again: all but the base hold and a margin of the
        // time since the link came back was decoded audio.
        const quint64 decodedSince = after.decodedPackets - during.decodedPackets;
        const quint64 expected = quint64(
            (kAfterMs - AudioJitterBuffer::kHoldNs / 1'000'000 - 300) / rig.packetMs());
        QVERIFY2(decodedSince >= expected,
                 qPrintable(QStringLiteral("%1 decoded since the stall, expected %2")
                                .arg(decodedSince).arg(expected)));
        QVERIFY2(after.linkInterruptions > before.linkInterruptions,
                 qPrintable(QString::number(after.linkInterruptions)));
        // Lowest latency (JJ): the stall's late packets were the outage's,
        // not jitter, so the hold is where it was before the stall, not
        // deepened toward kMaxHoldNs for the whole easing time.
        QVERIFY(before.jitterHoldMs.has_value());
        QVERIFY2(after.jitterHoldMs == before.jitterHoldMs,
                 qPrintable(QStringLiteral("hold %1 ms after the stall, %2 ms before")
                                .arg(after.jitterHoldMs.value_or(-1))
                                .arg(*before.jitterHoldMs)));
        if (stall == QLatin1String("paused")) {
            // The stream came back behind the head: re-anchored to it.
            QVERIFY2(after.streamGapReanchors > before.streamGapReanchors,
                     qPrintable(QString::number(after.streamGapReanchors)));
        }
        QCOMPARE(rig.busOverruns(), quint64(0));
        rig.stop();
    }

    // 2026-10-16 (JJ): a stream that stays quiet past the approved 2.5 s
    // asks for a fresh context, once, with the no-packets fault; just short
    // of the bound it is still running.
    void outagePastTheBoundAsksForAFreshContext_data()
    {
        QTest::addColumn<bool>("lossless");
        QTest::newRow("Opus") << false;
        QTest::newRow("lossless") << true;
    }
    void outagePastTheBoundAsksForAFreshContext()
    {
        QFETCH(bool, lossless);
        constexpr qint64 kRideOutMs = 2'500; // JJ, 2026-10-16
        QCOMPARE(RemoteAudioReceiver::kNoPacketsRestartNs, kRideOutMs * 1'000'000);
        MatcherPlaybackRig rig(lossless ? RemoteAudioProfile::Lossless : RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY2(rig.run(3'000), qPrintable(rig.faults()));
        // The last packet arrived up to one packet time before the link
        // went quiet, so the bound can come that much sooner.
        QVERIFY2(rig.run(kRideOutMs - rig.packetMs() - 1, false), qPrintable(rig.faults()));
        QCoreApplication::processEvents();
        QVERIFY2(rig.restarts.isEmpty() && rig.errors.isEmpty(), qPrintable(rig.faults()));
        QVERIFY(!rig.run(2 * rig.packetMs() + 2, false));
        QCoreApplication::processEvents();
        QCOMPARE(rig.errors.count(), 0);
        QCOMPARE(rig.restarts.count(), 1);
        QCOMPARE(rig.restarts.first().at(1).value<RemoteAudioReceiver::Fault>(),
                 RemoteAudioReceiver::Fault::NoPackets);
        rig.stop();
    }

    // 2026-10-16 (JJ, lowest latency): a held-back burst after a stall can
    // leave old audio queued ahead of the head. Two ways: it reaches the
    // worker in two passes (first only packets behind the head, which
    // re-anchors on the newest of them, then up to 300 ms more), or the
    // worker woke late all through the stall, so the empty-queue loss
    // deadline (which follows each actual release) lagged and one pass
    // queues part of the burst ahead. That backlog is the outage's and is
    // shed back to the hold plus its reserve, as a consumer stall's is,
    // instead of standing until some later late packet.
    void anOutageBurstsBacklogIsShed_data()
    {
        QTest::addColumn<bool>("lossless");
        QTest::addColumn<int>("passes");
        QTest::addColumn<int>("wakeMs");
        for (bool lossless : {false, true}) {
            const char* name = lossless ? "lossless" : "Opus";
            QTest::addRow("%s, two passes", name) << lossless << 2 << 1;
            // The less certain case: the worker wakes late all through the
            // stall, so the empty-queue loss deadline (which follows each
            // actual release) lags, and one pass of the burst can leave
            // packets queued ahead of the lagging head.
            QTest::addRow("%s, one pass, 8 ms wakes", name) << lossless << 1 << 8;
        }
    }
    void anOutageBurstsBacklogIsShed()
    {
        QFETCH(bool, lossless);
        QFETCH(int, passes);
        QFETCH(int, wakeMs);
        constexpr qint64 kStallMs = 700;
        constexpr qint64 kTailMs = 300;
        MatcherPlaybackRig rig(lossless ? RemoteAudioProfile::Lossless : RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY2(rig.run(3'000), qPrintable(rig.faults()));
        for (qint64 ms = 1; ms <= kStallMs; ++ms) {
            QVERIFY2(rig.tick(false, ms % wakeMs == 0), qPrintable(rig.faults()));
        }
        if (passes == 2) {
            const qint64 tail = kTailMs / rig.packetMs();
            rig.deliverHeld(rig.heldPackets() - tail);
            QVERIFY2(rig.workerPass(), qPrintable(rig.faults()));
        }
        rig.deliverHeld(rig.heldPackets());
        QVERIFY2(rig.workerPass(), qPrintable(rig.faults()));
        QCOMPARE(rig.heldPackets(), qint64(0));
        QVERIFY2(rig.run(500), qPrintable(rig.faults()));
        const double standing = rig.standingDelayMs();
        // 40 ms is shed a second once it has stood a second.
        QVERIFY2(rig.run(12'000), qPrintable(rig.faults()));
        QCoreApplication::processEvents();
        QVERIFY2(rig.restarts.isEmpty() && rig.errors.isEmpty(), qPrintable(rig.faults()));
        const auto telemetry = rig.telemetry();
        const double target = double(AudioJitterBuffer::kHoldNs + AudioJitterBuffer::kShedReserveNs)
            / 1e6 + rig.packetMs();
        const double after = rig.standingDelayMs();
        const QString evidence = QStringLiteral("%1 ms standing after shedding (%2 ms right after "
                                                "the burst, target %3 ms, skipped %4, hold %5)")
            .arg(after).arg(standing).arg(target).arg(telemetry.skippedIntervals)
            .arg(telemetry.jitterHoldMs.value_or(-1));
        // Either way the burst does leave a backlog.
        QVERIFY2(standing > 200.0, qPrintable(evidence));
        QVERIFY2(after >= 0.0 && after <= target, qPrintable(evidence));
        QCOMPARE(telemetry.jitterHoldMs.value_or(-1), double(AudioJitterBuffer::kHoldNs) / 1e6);
        rig.stop();
    }

    // 2026-10-16 (JJ): before anything has played, the 500 ms rule stands:
    // a context that never gets a packet asks for a fresh one just after
    // 500 ms, with the no-packets fault, and not before.
    void aContextThatNeverPlaysAsksAgainAfterHalfASecond_data()
    {
        QTest::addColumn<bool>("lossless");
        QTest::newRow("Opus") << false;
        QTest::newRow("lossless") << true;
    }
    void aContextThatNeverPlaysAsksAgainAfterHalfASecond()
    {
        QFETCH(bool, lossless);
        constexpr qint64 kBeforePlayMs = 500;
        QCOMPARE(RemoteAudioReceiver::kNoPacketsBeforePlayNs, kBeforePlayMs * 1'000'000);
        MatcherPlaybackRig rig(lossless ? RemoteAudioProfile::Lossless : RemoteAudioProfile::Opus);
        QVERIFY(rig.start());
        QVERIFY2(rig.run(kBeforePlayMs - 1, false), qPrintable(rig.faults()));
        QCoreApplication::processEvents();
        QVERIFY2(rig.restarts.isEmpty() && rig.errors.isEmpty(), qPrintable(rig.faults()));
        QVERIFY(!rig.run(5, false));
        QCoreApplication::processEvents();
        QCOMPARE(rig.errors.count(), 0);
        QCOMPARE(rig.restarts.count(), 1);
        QCOMPARE(rig.restarts.first().at(1).value<RemoteAudioReceiver::Fault>(),
                 RemoteAudioReceiver::Fault::NoPackets);
        QCOMPARE(rig.telemetry().decodedPackets, quint64(0));
        rig.stop();
    }

    // 2026-10-16 (JJ): on the receiver's own rate matcher, against a paced
    // device on the wall clock: 0.7 s with no packets (those sent in it
    // lost) is concealed, and the stream plays on in the same context.
    void shortGapOnTheOwnRateMatcherPlaysOn()
    {
        constexpr quint32 kSsrc = 764;
        constexpr int kPacketMs = 40;
        constexpr int kBeforeMs = 1'000;
        constexpr int kGapMs = 700;
        constexpr int kAfterMs = 1'500;
        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0));
        QVERIFY(!engine.remotePlaybackIntoMatcher());
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        DeviceThread device([bus, started](const DeviceThread::StopFlag& stop) {
            quint64 callback = 1;
            while (!stop.stopRequested()) {
                std::this_thread::sleep_until(started + std::chrono::nanoseconds(
                    callback * 480ull * 1'000'000'000ull / 48'000ull));
                if (stop.stopRequested()) { break; }
                bus->render(480);
                ++callback;
            }
        });
        const auto send = [&](int packet) {
            std::this_thread::sleep_until(started + std::chrono::milliseconds(kPacketMs * packet));
            const auto encoded = encoder.encode(pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            receiver.submit(encoded.packet);
        };
        for (int packet = 0; packet < kBeforeMs / kPacketMs; ++packet) { send(packet); }
        const quint64 generation = receiver.telemetry().generation;
        const quint64 decodedBefore = receiver.decodedPackets();
        // The gap: the packets due in it are lost.
        const int resume = (kBeforeMs + kGapMs) / kPacketMs;
        for (int packet = resume; packet < resume + kAfterMs / kPacketMs; ++packet) {
            send(packet);
        }
        QTest::qWait(300);
        device.requestStop();
        device.join();
        QCoreApplication::processEvents();
        const RemoteAudioReceiverTelemetry telemetry = receiver.telemetry();
        const QString evidence = QStringLiteral("running=%1 restarts=%2 errors=%3 decoded=%4 "
                                                "concealed=%5 reason=%6")
            .arg(receiver.isRunning()).arg(restarts.count()).arg(errors.count())
            .arg(telemetry.decodedPackets).arg(telemetry.concealedPackets)
            .arg(restarts.isEmpty() ? QStringLiteral("none")
                                    : restarts.first().first().toString());
        QVERIFY2(receiver.isRunning() && restarts.isEmpty() && errors.isEmpty(),
                 qPrintable(evidence));
        QCOMPARE(telemetry.generation, generation);
        QVERIFY2(telemetry.decodedPackets - decodedBefore >= quint64(kAfterMs / kPacketMs / 2),
                 qPrintable(evidence));
        QVERIFY2(telemetry.concealedPackets >= quint64((kGapMs - 200) / kPacketMs),
                 qPrintable(evidence));
        receiver.stop();
    }

    // R-R3-21: a true outage still asks for a fresh context, once. The
    // Core's packets stop entirely (late ones included) while the speaker
    // plays on. 2026-10-16 (JJ): the bound is 2.5 s, not 500 ms: nothing
    // is asked for 2.3 s into the outage, and the window asks for a new
    // context, with the no-packets fault, soon after 2.5 s.
    void trueOutageAsksForOneFreshContext()
    {
        constexpr quint32 kSsrc = 763;
        constexpr int kPackets = 25;
        OpusAudioEncoder encoder;
        const QVector<float> pcm(3840, 0.1f);
        AudioEngine engine;
        engine.setVolume(1.0f);
        auto sink = std::make_unique<PacedAudioBus>();
        auto* bus = sink.get();
        engine.setSpeakersBusForTest(std::move(sink));
        RemoteAudioReceiver receiver(&engine);
        QSignalSpy errors(&receiver, &RemoteAudioReceiver::errorOccurred);
        QSignalSpy restarts(&receiver, &RemoteAudioReceiver::restartRequested);
        QVERIFY(receiver.start(kSsrc, 0));
        using Clock = std::chrono::steady_clock;
        const auto started = Clock::now();
        DeviceThread device([bus, started](const DeviceThread::StopFlag& stop) {
            quint64 callback = 1;
            while (!stop.stopRequested()) {
                std::this_thread::sleep_until(started + std::chrono::nanoseconds(
                    callback * 480ull * 1'000'000'000ull / 48'000ull));
                if (stop.stopRequested()) { break; }
                bus->render(480);
                ++callback;
            }
        });
        for (int packet = 0; packet < kPackets; ++packet) {
            std::this_thread::sleep_until(started + std::chrono::milliseconds(40 * packet));
            const auto encoded = encoder.encode(pcm, quint16(packet), quint32(packet) * 1920u, kSsrc);
            receiver.submit(encoded.packet);
        }
        QCOMPARE(restarts.count(), 0);
        // Nothing at all: still running 2.3 s in.
        std::this_thread::sleep_until(started
                                      + std::chrono::milliseconds(40 * (kPackets - 1) + 2'300));
        QCoreApplication::processEvents();
        QVERIFY2(restarts.isEmpty() && errors.isEmpty(),
                 qPrintable(restarts.isEmpty() ? QStringLiteral("error")
                                               : restarts.first().first().toString()));
        QTRY_VERIFY_WITH_TIMEOUT(!restarts.isEmpty() || !errors.isEmpty(), 1500);
        QTest::qWait(100);
        device.requestStop();
        device.join();
        QCOMPARE(errors.count(), 0);
        QCOMPARE(restarts.count(), 1);
        QCOMPARE(restarts.first().at(1).value<RemoteAudioReceiver::Fault>(),
                 RemoteAudioReceiver::Fault::NoPackets);
        receiver.stop();
    }

    // R-R3-21: repeated true outages back off. The window waits 1, 2, 4 s
    // (counted from its last request, capped at 4 s) before asking the
    // Core again, and a context that stays healthy for 10 s starts the
    // count over.
    void repeatedOutagesBackOff()
    {
        RemoteAudioRestartBackoff backoff;
        // Each context fails 500 ms after it was requested.
        qint64 requestedAt = 0;
        QList<qint64> waits;
        for (int outage = 0; outage < 5; ++outage) {
            const qint64 failedAt = requestedAt + 500;
            const qint64 wait = backoff.nextDelayMs(failedAt, requestedAt);
            waits << wait + 500; // from the previous request
            requestedAt = failedAt + wait;
        }
        QCOMPARE(waits, (QList<qint64>{1000, 2000, 4000, 4000, 4000}));
        // A context that ran 10 s is healthy: the next wait is 1 s again
        // (already past, so none), then 2 s.
        QCOMPARE(backoff.nextDelayMs(requestedAt + 10'000, requestedAt), qint64(0));
        QCOMPARE(backoff.streak(), 1);
        requestedAt += 10'000;
        QCOMPARE(backoff.nextDelayMs(requestedAt + 500, requestedAt), qint64(1500));
        backoff.reset();
        QCOMPARE(backoff.nextDelayMs(700, 0), qint64(300));
    }
};

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    TstRemoteAudioReceiver test;
    QTEST_SET_MAIN_SOURCE_PATH
    // R-R3-49 load round: the whole run is about 118 s of wall-clock
    // playback, against ctest's 120 s limit whatever the load; the two
    // Wi-Fi stall rows (about 35 s each) run as their own ctest entry,
    // tst_remote_audio_receiver_wifi (tests/CMakeLists.txt).
    const std::optional<QStringList> arguments = NereusSDR::TestFunctionGroups::arguments(
        test.metaObject(), app.arguments(), "NEREUS_REMOTE_AUDIO_RECEIVER_GROUP",
        {{QStringLiteral("wifi"), {QStringLiteral("wifiStallBurstConcealsWithoutRestart")}}});
    return arguments ? QTest::qExec(&test, *arguments) : 1;
}

#include "tst_remote_audio_receiver.moc"
