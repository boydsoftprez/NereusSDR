// no-port-check: NereusSDR-original.
// tests/tst_voice_mode_detector.cpp  (NereusSDR)
//
// R-DV-18: the digital voice mode heard on a slice. The detector's own example
// recording (six modes, an SSB voice, FT8) goes as I/Q through RxDspWorker, and
// the names are compared with what its author's program says about it.
// No radio, no audio device, no network.

#include <QFile>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QtTest>

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/Resampler.h"
#include "core/RxChannel.h"
#include "core/WdspEngine.h"
#include "core/voice/VoiceModeDetector.h"
#include "fakes/FakeAudioBus.h"
#include "models/RadioModel.h"
#include "models/RxDspWorker.h"
#include "models/SliceModel.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <complex>
#include <cstring>
#include <memory>
#include <numbers>
#include <semaphore>

#if defined(Q_OS_WIN)
#include <windows.h>
#elif defined(Q_OS_MAC)
#include <pthread.h>
#include <pthread/qos.h>
#elif defined(Q_OS_LINUX)
#include <pthread.h>
#include <sched.h>
#include <sys/resource.h>
#include <sys/syscall.h>
#include <unistd.h>
#endif

using namespace NereusSDR;

namespace {

using Mode = HeardVoiceMode;
constexpr int kIdleMs = 30000;
// One step of the test: 20 ms, the detector's own step.
constexpr int kStepsPerSecond = 50;

QString dataFile(const QString& name)
{
    return QStringLiteral(NEREUS_VOICE_TEST_DATA "/dvdetect/") + name;
}

// signals.wav: 8 kHz, one channel, 16 bit.
std::vector<float> recording()
{
    QFile file(dataFile(QStringLiteral("signals.wav")));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    const QByteArray wav = file.readAll();
    const qsizetype start = wav.indexOf("data") + 8;
    if (start < 8) {
        return {};
    }
    std::vector<qint16> samples(size_t(wav.size() - start) / 2);
    std::memcpy(samples.data(), wav.constData() + start, samples.size() * 2);
    std::vector<float> audio(samples.size());
    std::transform(samples.begin(), samples.end(), audio.begin(),
                   [](qint16 sample) { return float(sample) / 32768.0f; });
    return audio;
}

struct Expected {
    double from;
    double to;
    Mode mode;
    double offsetHz;
};

std::vector<Expected> expected()
{
    const QMap<QString, Mode> names{
        {QStringLiteral("RADE V1"), Mode::RadeV1}, {QStringLiteral("RADE V2"), Mode::RadeV2},
        {QStringLiteral("NORA V1"), Mode::NoraV1}, {QStringLiteral("NORA V2"), Mode::NoraV2},
        {QStringLiteral("Mondrian"), Mode::Mondrian}, {QStringLiteral("PACE"), Mode::Pace}};
    QFile file(dataFile(QStringLiteral("expected.txt")));
    if (!file.open(QIODevice::ReadOnly)) {
        return {};
    }
    static const QRegularExpression line(
        QStringLiteral("([\\d.]+) to +([\\d.]+) s +(\\S+(?: V\\d)?) +([+-]\\d+) Hz"));
    std::vector<Expected> list;
    auto match = line.globalMatch(QString::fromLatin1(file.readAll()));
    while (match.hasNext()) {
        const QRegularExpressionMatch m = match.next();
        list.push_back({m.captured(1).toDouble(), m.captured(2).toDouble(),
                        names.value(m.captured(3), Mode::None), m.captured(4).toDouble()});
    }
    return list;
}

// Audio as the I/Q of a station `shiftHz` from the middle of the receiver,
// sent on one sideband and received there.
class Air {
public:
    Air(const std::vector<float>& audio8k, int rate, bool upper, double shiftHz)
        : m_rate(rate)
        , m_turn(std::polar(1.0, 2.0 * std::numbers::pi * shiftHz / rate))
        , m_upI(8000, rate, 160)
        , m_upQ(8000, rate, 160)
    {
        // The Hilbert transform; I is delayed as much.
        constexpr int kHalf = 127;
        std::vector<float> x(size_t(kHalf), 0.0f);
        x.insert(x.end(), audio8k.begin(), audio8k.end());
        x.insert(x.end(), size_t(kHalf), 0.0f);
        for (size_t n = kHalf; n + kHalf < x.size(); ++n) {
            double sum = 0.0;
            for (int k = 1; k <= kHalf; k += 2) {
                const double window = 0.54 + 0.46 * std::cos(std::numbers::pi * k / kHalf);
                sum += window * 2.0 / (std::numbers::pi * k) * (x[n - size_t(k)] - x[n + size_t(k)]);
            }
            m_i.push_back(x[n]);
            m_q.push_back(float(upper ? sum : -sum));
        }
    }

    bool more() const { return m_at + 160 <= m_i.size(); }
    // The receiver moved: the same station is elsewhere in it.
    void moveTo(double shiftHz)
    {
        m_turn = std::polar(1.0, 2.0 * std::numbers::pi * shiftHz / m_rate);
    }
    // The next 20 ms, as the radio sends it: Q lags I above the middle.
    QVector<float> next()
    {
        while (more() && m_waitingI.size() < size_t(m_rate / kStepsPerSecond)) {
            append(m_waitingI, m_upI.process(m_i.data() + m_at, 160));
            append(m_waitingQ, m_upQ.process(m_q.data() + m_at, 160));
            m_at += 160;
        }
        const size_t count = size_t(m_rate / kStepsPerSecond);
        m_waitingI.resize(std::max(count, m_waitingI.size()));
        m_waitingQ.resize(std::max(count, m_waitingQ.size()));
        QVector<float> iq(qsizetype(2 * count));
        for (size_t n = 0; n < count; ++n) {
            const std::complex<double> z =
                0.3 * std::complex<double>(m_waitingI[n], m_waitingQ[n]) * m_phase;
            m_phase *= m_turn;
            iq[qsizetype(2 * n)] = float(z.real());
            iq[qsizetype(2 * n + 1)] = float(-z.imag());
        }
        m_phase /= std::abs(m_phase);
        m_waitingI.erase(m_waitingI.begin(), m_waitingI.begin() + std::ptrdiff_t(count));
        m_waitingQ.erase(m_waitingQ.begin(), m_waitingQ.begin() + std::ptrdiff_t(count));
        return iq;
    }

private:
    static void append(std::vector<float>& to, const QByteArray& bytes)
    {
        const auto* samples = reinterpret_cast<const float*>(bytes.constData());
        to.insert(to.end(), samples, samples + bytes.size() / qsizetype(sizeof(float)));
    }

    const int m_rate;
    std::complex<double> m_turn;
    std::complex<double> m_phase{1.0};
    Resampler m_upI;
    Resampler m_upQ;
    std::vector<float> m_i;
    std::vector<float> m_q;
    std::vector<float> m_waitingI;
    std::vector<float> m_waitingQ;
    size_t m_at{0};
};

// Holds a detector's thread before a block. Shared with the thread, which may
// outlive the test.
struct Hold {
    std::atomic<bool> next{false};
    std::binary_semaphore held{0};
    std::binary_semaphore go{0};
    void beforeBlock()
    {
        if (next.exchange(false)) {
            held.release();
            go.acquire();
        }
    }
};

struct Heard {
    double at;  // seconds of audio given when the name came
    Mode mode;
    double offsetHz;
};

// One slice on a running receiver, with a detector.
struct Rig {
    RadioModel radio;
    SliceModel* slice{nullptr};
    int id{-1};
    RxChannel* rx{nullptr};
    FakeAudioBus* mixed{nullptr};
    RxDspWorker worker;
    std::unique_ptr<VoiceModeDetector> detector;
    std::vector<Heard> heard;
    int steps{0};

    ~Rig() { radio.attachDspWorkerForTest(nullptr); }

    static std::unique_ptr<FakeAudioBus> bus(const QString& name)
    {
        auto made = std::make_unique<FakeAudioBus>(name);
        AudioFormat format;
        format.sampleRate = 48000;
        format.channels = 2;
        format.sample = AudioFormat::Sample::Float32;
        return made->open(format) ? std::move(made) : nullptr;
    }

    bool setUp(int rate, bool upper, double shiftHz, bool detect = true)
    {
        radio.configureStreamPool(2, 2, rate);
        id = radio.addSlice();
        slice = radio.sliceById(id);
        if (!slice) {
            return false;
        }
        const DSPMode mode = upper ? DSPMode::USB : DSPMode::LSB;
        slice->setDspMode(mode);
        slice->setVaxChannel(1);
        WdspEngine* const wdsp = radio.wdspEngine();
        wdsp->setSynchronousInitForTest(true);
        if (!wdsp->initialize(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))) {
            return false;
        }
        auto speakers = bus(QStringLiteral("speakers"));
        auto vax = bus(QStringLiteral("vax"));
        if (!speakers || !vax) {
            return false;
        }
        mixed = vax.get();
        radio.audioEngine()->setSpeakersBusForTest(std::move(speakers));
        radio.audioEngine()->setVaxBusForTest(1, std::move(vax));
        const int block = 64 * (rate / 48000);
        rx = wdsp->createRxChannel(id, block, 4096, rate, 48000, 48000);
        if (!rx) {
            return false;
        }
        rx->setMode(mode);
        rx->setFilterFreqs(upper ? 100 : -3100, upper ? 3100 : -100);
        rx->setShiftFrequency(shiftHz);
        rx->setActive(true);
        worker.setEngines(wdsp, radio.audioEngine());
        worker.setBufferSizes(block, 64);
        worker.setStreamSlices(slice->streamIndex(), QVector<int>{id});
        radio.attachDspWorkerForTest(&worker);
        if (detect) {
            detector = std::make_unique<VoiceModeDetector>(id);
            QObject::connect(detector.get(), &VoiceModeDetector::heardChanged, detector.get(),
                             [this](int sliceId, Mode mode, float offsetHz) {
                                 QCOMPARE(sliceId, id);
                                 heard.push_back({seconds(), mode, offsetHz});
                             });
            worker.setVoiceDetector(id, detector->bridge(), upper);
        }
        return true;
    }

    double seconds() const { return double(steps) / kStepsPerSecond; }

    // The next 20 ms. The detector keeps up, whatever this computer's load.
    bool step(Air& air, bool wait = true)
    {
        if (!radio.waitForReceiveLaneForTest(5000)) {
            return false;
        }
        worker.processIqBatch(slice->streamIndex(), air.next());
        ++steps;
        const bool idle = !wait || !detector || detector->waitIdleForTest(kIdleMs);
        QCoreApplication::processEvents();
        return idle;
    }
    bool until(Air& air, double end, bool wait = true)
    {
        while (air.more() && seconds() < end) {
            if (!step(air, wait)) {
                return false;
            }
        }
        return true;
    }
};

QString listed(const std::vector<Heard>& heard)
{
    QStringList lines;
    for (const Heard& one : heard) {
        lines.append(QStringLiteral("%1 s: %2 %3 Hz").arg(one.at).arg(int(one.mode)).arg(one.offsetHz));
    }
    return lines.join(QStringLiteral(", "));
}

// Below normal priority, and the thread's stack in bytes.
std::pair<bool, size_t> ownThread()
{
#if defined(Q_OS_WIN)
    ULONG_PTR low = 0;
    ULONG_PTR high = 0;
    GetCurrentThreadStackLimits(&low, &high);
    return {GetThreadPriority(GetCurrentThread()) < THREAD_PRIORITY_NORMAL, size_t(high - low)};
#elif defined(Q_OS_MAC)
    return {qos_class_self() == QOS_CLASS_UTILITY, pthread_get_stacksize_np(pthread_self())};
#elif defined(Q_OS_LINUX)
    pthread_attr_t attributes;
    size_t stack = 0;
    if (pthread_getattr_np(pthread_self(), &attributes) == 0) {
        pthread_attr_getstacksize(&attributes, &stack);
        pthread_attr_destroy(&attributes);
    }
    return {sched_getscheduler(0) == SCHED_OTHER
                && getpriority(PRIO_PROCESS, id_t(syscall(SYS_gettid))) > 0,
            stack};
#else
    return {true, 512 * 1024};
#endif
}

} // namespace

class TestVoiceModeDetector : public QObject {
    Q_OBJECT

    std::vector<float> m_audio;
    std::vector<Expected> m_expected;

private slots:
    void initTestCase()
    {
        m_audio = recording();
        m_expected = expected();
        QVERIFY(m_audio.size() > 90 * 8000);
        QCOMPARE(m_expected.size(), size_t(6));
    }
    void init()
    {
        AppSettings::instance().clear();
        // The Rig's detector is the only one: the model makes none of its own.
        AppSettings::instance().setValue(QStringLiteral("ShowDigitalVoiceHeard"),
                                         QStringLiteral("False"));
    }

    // All six, and nothing in the SSB voice and FT8 at the end.
    void everyModeIsNamed_data()
    {
        QTest::addColumn<int>("rate");
        QTest::addColumn<bool>("upper");
        QTest::addColumn<double>("shift");
        QTest::addColumn<bool>("narrow");
        QTest::newRow("48 kHz, USB") << 48000 << true << 0.0 << false;
        QTest::newRow("48 kHz, LSB") << 48000 << false << 7000.0 << false;
        QTest::newRow("192 kHz, USB") << 192000 << true << -61000.0 << false;
        QTest::newRow("192 kHz, LSB") << 192000 << false << 40250.0 << false;
        QTest::newRow("1.8 kHz filter, noise reduction") << 48000 << true << 0.0 << true;
    }
    void everyModeIsNamed()
    {
        QFETCH(int, rate);
        QFETCH(bool, upper);
        QFETCH(double, shift);
        QFETCH(bool, narrow);
        Rig rig;
        QVERIFY(rig.setUp(rate, upper, shift));
        if (narrow) {
            rig.rx->setFilterFreqs(600, 2400);
            QVERIFY(rig.rx->setActiveNr(NrSlot::NR2));
        }
        rig.detector->start();
        Air air(m_audio, rate, upper, shift);
        QVERIFY(rig.until(air, 1000.0));
        QCOMPARE(rig.detector->bridge()->drops(), quint64(0));

        const QString all = listed(rig.heard);
        QVERIFY2(rig.heard.size() == 2 * m_expected.size(), qPrintable(all));
        for (size_t n = 0; n < m_expected.size(); ++n) {
            const Heard& name = rig.heard[2 * n];
            const Heard& end = rig.heard[2 * n + 1];
            QVERIFY2(name.mode == m_expected[n].mode && end.mode == Mode::None, qPrintable(all));
            QVERIFY2(std::abs(name.at - m_expected[n].from) < 1.0
                         && std::abs(end.at - m_expected[n].to) < 1.0, qPrintable(all));
        }
        // RADE V1's is right at once; RADE V2's settles later.
        QVERIFY2(std::abs(rig.heard[0].offsetHz - m_expected[0].offsetHz) < 5.0, qPrintable(all));
    }

    void theSlicesAudioIsTheSame()
    {
        QByteArray audio[2];
        for (const bool detect : {false, true}) {
            Rig rig;
            QVERIFY(rig.setUp(48000, true, 1000.0, detect));
            if (detect) {
                rig.detector->start();
            }
            Air air(m_audio, 48000, true, 1000.0);
            QVERIFY(rig.until(air, 9.0));
            QCOMPARE(rig.heard.size(), size_t(detect ? 1 : 0));
            audio[detect ? 1 : 0] = rig.mixed->buffer();
        }
        QVERIFY(audio[0].size() > qsizetype(8 * 48000 * 2 * sizeof(float)));
        QVERIFY(audio[0].count('\0') < audio[0].size() / 2);
        QVERIFY(audio[0] == audio[1]);
    }

    // No name from before a fresh start, and the signal is named again when it
    // is still there.
    void aFreshStart()
    {
        Rig rig;
        QVERIFY(rig.setUp(48000, true, 0.0));
        rig.detector->start();
        Air air(m_audio, 48000, true, 0.0);
        QVERIFY(rig.until(air, 7.0));
        QCOMPARE(rig.detector->heard(), Mode::RadeV1);

        // The receiver moves under the same dial: the name stays. Once with
        // the new shift three steps late, as the radio answers in its own time.
        rig.heard.clear();
        const quint32 same = rig.detector->bridge()->epoch();
        air.moveTo(9000.0);
        rig.rx->setShiftFrequency(9000.0);
        QVERIFY(rig.until(air, 8.0));
        air.moveTo(0.0);
        QVERIFY(rig.until(air, 8.06));
        rig.rx->setShiftFrequency(0.0);
        QVERIFY(rig.until(air, 9.0));
        QVERIFY2(rig.heard.empty(), qPrintable(listed(rig.heard)));
        QCOMPARE(rig.detector->heard(), Mode::RadeV1);
        QCOMPARE(rig.detector->bridge()->epoch(), same);

        // Tuned away: forgotten without a word, and the signal is off tune.
        rig.detector->reset();
        rig.rx->setShiftFrequency(9000.0);
        QCOMPARE(rig.detector->heard(), Mode::None);
        QVERIFY(rig.until(air, 9.5));
        QVERIFY2(rig.heard.empty(), qPrintable(listed(rig.heard)));

        // Tuned back: named again.
        rig.detector->reset();
        rig.rx->setShiftFrequency(0.0);
        QVERIFY(rig.until(air, 11.0));
        QVERIFY2(rig.heard.size() == 1 && rig.heard[0].mode == Mode::RadeV1
                     && rig.heard[0].at > 9.7, qPrintable(listed(rig.heard)));

        // While the radio transmits nothing is taken.
        rig.heard.clear();
        rig.detector->setGated(true);
        QCOMPARE(rig.detector->heard(), Mode::None);
        const quint64 pushed = rig.detector->bridge()->blocksPushed();
        QVERIFY(rig.until(air, 11.5));
        QCOMPARE(rig.detector->bridge()->blocksPushed(), pushed);
        QVERIFY(rig.heard.empty());
        rig.detector->setGated(false);
        QVERIFY(rig.until(air, 19.5));
        QVERIFY2(rig.heard.size() == 3 && rig.heard[0].mode == Mode::RadeV1
                     && rig.heard[0].at > 11.7 && rig.heard[2].mode == Mode::RadeV2,
                 qPrintable(listed(rig.heard)));

        // Stopped while a name was on: nothing of it after the next start.
        rig.heard.clear();
        rig.detector->stop();
        QVERIFY(!rig.detector->isRunning());
        QVERIFY(rig.until(air, 27.0, false));
        rig.detector->start();
        QVERIFY(rig.until(air, 32.0));
        QVERIFY2(rig.heard.size() == 1 && rig.heard[0].mode == Mode::NoraV1,
                 qPrintable(listed(rig.heard)));

        // Taken off the slice and put back.
        rig.heard.clear();
        const quint32 epoch = rig.detector->bridge()->epoch();
        rig.worker.setVoiceDetector(rig.id, nullptr, true);
        QVERIFY(rig.until(air, 32.5));
        rig.worker.setVoiceDetector(rig.id, rig.detector->bridge(), true);
        QVERIFY(rig.until(air, 34.0));
        QVERIFY(rig.detector->bridge()->epoch() != epoch);
        QVERIFY2(rig.heard.size() == 2 && rig.heard[0].mode == Mode::None
                     && rig.heard[1].mode == Mode::NoraV1 && rig.heard[1].at > 32.7,
                 qPrintable(listed(rig.heard)));
    }

    // stop() does not wait for a detector that is held up, and nothing of it is
    // left once it goes on.
    void stoppingDoesNotWait()
    {
        Rig rig;
        QVERIFY(rig.setUp(48000, true, 0.0));
        const auto hold = std::make_shared<Hold>();
        rig.detector->setBeforeBlockHookForTest([hold] { hold->beforeBlock(); });
        rig.detector->start();
        Air air(m_audio, 48000, true, 0.0);
        QVERIFY(rig.until(air, 7.0));
        QCOMPARE(rig.detector->heard(), Mode::RadeV1);
        rig.heard.clear();

        hold->next = true;
        QVERIFY(rig.step(air, false));
        QVERIFY(hold->held.try_acquire_for(std::chrono::seconds(30)));
        rig.detector->stop();  // returns only if it does not wait
        QVERIFY(!rig.detector->isRunning());
        // Started again at once: the new thread hears, and the old one is silent.
        rig.detector->start();
        QVERIFY(rig.step(air, false));
        hold->go.release();
        QVERIFY(rig.until(air, 9.5));
        QVERIFY2(rig.heard.size() == 1 && rig.heard[0].mode == Mode::RadeV1
                     && rig.heard[0].at > 7.1, qPrintable(listed(rig.heard)));
        rig.heard.clear();

        // The detector itself deleted while its thread is held up.
        hold->next = true;
        QVERIFY(rig.step(air, false));
        QVERIFY(hold->held.try_acquire_for(std::chrono::seconds(30)));
        const std::weak_ptr<VoiceDetectorBridge> bridge = rig.detector->bridge();
        rig.worker.setVoiceDetector(rig.id, nullptr, true);
        rig.detector.reset();
        QCoreApplication::processEvents();
        QVERIFY(!bridge.expired());
        hold->go.release();
        QTRY_VERIFY(bridge.expired());
        QVERIFY(rig.heard.empty());
    }

    // Another rate or sideband is a fresh start; the same ones, or only
    // another shift, are not.
    void rateAndSideband()
    {
        VoiceDetectorBridge bridge;
        const std::vector<float> zeros(1920, 0.0f);
        const auto feed = [&](int rate, bool upper, double shiftHz = 500.0) {
            bridge.feed(zeros.data(), zeros.data(), rate / kStepsPerSecond, rate, shiftHz, upper);
            return bridge.epoch();
        };
        const quint32 first = feed(48000, true);
        QCOMPARE(feed(48000, true), first);
        QCOMPARE(feed(48000, true, -3000.0), first);
        const quint32 second = feed(96000, true);
        QVERIFY(second != first);
        QCOMPARE(feed(96000, true), second);
        QVERIFY(feed(96000, false) != second);
        QVERIFY(bridge.blocksPushed() > 0);
    }

    // A detector that is held up loses audio. The slice does not.
    void aDetectorHeldUp()
    {
        Rig rig;
        QVERIFY(rig.setUp(48000, true, 0.0));
        const auto hold = std::make_shared<Hold>();
        rig.detector->setBeforeBlockHookForTest([hold] { hold->beforeBlock(); });
        rig.detector->start();
        Air air(m_audio, 48000, true, 0.0);
        QVERIFY(rig.until(air, 7.0));
        QCOMPARE(rig.detector->heard(), Mode::RadeV1);
        rig.heard.clear();

        hold->next = true;
        const qsizetype before = rig.mixed->buffer().size();
        QVERIFY(rig.until(air, 9.5, false));  // ends only if the DSP side does not wait
        const quint64 drops = rig.detector->bridge()->drops();
        const qsizetype got = rig.mixed->buffer().size() - before;
        hold->go.release();
        QVERIFY(drops > 0);
        QCOMPARE(got, qsizetype(2.5 * 48000) * qsizetype(2 * sizeof(float)));

        QVERIFY(rig.detector->waitIdleForTest(kIdleMs));
        QVERIFY(rig.until(air, 11.5));
        QCOMPARE(rig.detector->bridge()->drops(), drops);
        QVERIFY2(rig.heard.size() == 2 && rig.heard[0].mode == Mode::None
                     && rig.heard[1].mode == Mode::RadeV1 && rig.heard[1].at > 9.7,
                 qPrintable(listed(rig.heard)));
    }

    void theThreadStaysBehindTheOthers()
    {
        Rig rig;
        QVERIFY(rig.setUp(48000, true, 0.0));
        struct Seen {
            std::atomic<bool> below{false};
            std::atomic<size_t> stack{0};
        };
        const auto seen = std::make_shared<Seen>();
        rig.detector->setBeforeBlockHookForTest([seen] {
            const auto [low, bytes] = ownThread();
            seen->below = low;
            seen->stack = bytes;
        });
        rig.detector->start();
        Air air(m_audio, 48000, true, 0.0);
        QVERIFY(rig.until(air, 0.2));
        QVERIFY(seen->below);
        QVERIFY(seen->stack >= size_t(512 * 1024));
    }
};

QTEST_MAIN(TestVoiceModeDetector)
#include "tst_voice_mode_detector.moc"
