// no-port-check: NereusSDR-original.
// tests/tst_voice_mode_heard.cpp  (NereusSDR)
//
// R-DV-18, R-DV-19: the digital voice mode heard, as a slice shows it. Which
// slices listen, what a retune, a mode change or an over does to the name, the
// old "try the other RADE version" suggestion, the saved setting, and what
// choosing a heard mode does. The detector itself is tst_voice_mode_detector's.
// No radio, no audio device, no network.

#include <QFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QtTest>

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/MoxController.h"
#include "core/Resampler.h"
#include "core/RxChannel.h"
#include "core/WdspEngine.h"
#include "core/voice/VoiceModeDetector.h"
#include "models/DigitalVoiceHeard.h"
#include "models/RadioModel.h"
#include "models/RxDspWorker.h"
#include "models/SliceModel.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstring>
#include <functional>
#include <memory>
#include <numbers>

using namespace NereusSDR;

namespace {

using Mode = HeardVoiceMode;
constexpr int kStepsPerSecond = 50;
const QString kSettingKey = QStringLiteral("ShowDigitalVoiceHeard");

// signals.wav: 8 kHz, one channel, 16 bit.
std::vector<float> recording()
{
    QFile file(QStringLiteral(NEREUS_VOICE_TEST_DATA "/dvdetect/signals.wav"));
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

// The external diversity mixer, reduced to passing its first input on.
struct FirstInput {
    static inline int samples{0};
    static void create(int, int, int, int size) { samples = size; }
    static void destroy(int) {}
    static void process(int, int, double** in, double* out)
    {
        std::copy_n(in[0], 2 * samples, out);
    }
    static void run(int, int) {}
    static void nr(int, int) {}
    static void output(int, int) {}
    static void rotate(int, int, double*, double*) {}
};

// A Core with one slice, in USB, and a receive worker.
struct Rig {
    RadioModel radio;
    SliceModel* slice{nullptr};
    int id{-1};
    RxDspWorker worker;

    Rig()
    {
        radio.configureStreamPool(2, 2, 48000);
        id = radio.addSlice();
        slice = radio.sliceById(id);
        slice->setDspMode(DSPMode::USB);
        slice->setFrequency(14236000.0);
        radio.attachDspWorkerForTest(&worker);
    }
    ~Rig() { radio.attachDspWorkerForTest(nullptr); }

    // A receiver too, for the recording.
    bool receive()
    {
        WdspEngine* const wdsp = radio.wdspEngine();
        wdsp->setSynchronousInitForTest(true);
        if (!wdsp->initialize(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation))) {
            return false;
        }
        RxChannel* const rx = wdsp->createRxChannel(id, 64, 4096, 48000, 48000, 48000);
        if (!rx) {
            return false;
        }
        rx->setMode(DSPMode::USB);
        rx->setFilterFreqs(100, 3100);
        rx->setShiftFrequency(0.0);
        rx->setActive(true);
        worker.setEngines(wdsp, radio.audioEngine());
        worker.setBufferSizes(64, 64);
        worker.setStreamSlices(slice->streamIndex(), QVector<int>{id});
        QCoreApplication::processEvents();
        return true;
    }

    DigitalVoiceListener* listener() const { return radio.voiceListenerForTest(); }
    VoiceModeDetector* detector() const { return listener()->detectorForTest(id); }
    // As the detector says it.
    void hear(Mode mode) const { emit detector()->heardChanged(id, mode, 0.0f); }
    QString shown() const { return slice->digitalVoiceHeard(); }

    bool step(Air& air)
    {
        if (!radio.waitForReceiveLaneForTest(5000)) {
            return false;
        }
        worker.processIqBatch(slice->streamIndex(), air.next());
        ++steps;
        const bool idle = detector() == nullptr || detector()->waitIdleForTest(30000);
        QCoreApplication::processEvents();
        return idle;
    }
    bool until(Air& air, double end)
    {
        while (air.more() && double(steps) / kStepsPerSecond < end) {
            if (!step(air)) {
                return false;
            }
        }
        return true;
    }
    int steps{0};
};

} // namespace

class TestVoiceModeHeard : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }

    // From the recording's I/Q to the slice, over two signals and an over.
    void aSignalIsNamedOnTheSlice()
    {
        const std::vector<float> audio = recording();
        QVERIFY(audio.size() > 90 * 8000);
        Rig rig;
        QVERIFY(rig.receive());
        QSignalSpy shown(rig.slice, &SliceModel::digitalVoiceHeardChanged);
        Air air(audio, 48000, true, 0.0);
        QVERIFY(rig.until(air, 7.0));
        QCOMPARE(rig.shown(), QStringLiteral("RADE V1|on"));

        MoxController* const mox = rig.radio.moxController();
        mox->setMoxCheck({});
        mox->setMox(true);  // logical test state only, no radio transport
        QVERIFY(rig.radio.isTransmitting());
        QCOMPARE(rig.shown(), QString());
        // Nothing is taken on the air.
        const quint64 taken = rig.detector()->bridge()->blocksPushed();
        for (int n = 0; n < 25; ++n) {
            rig.worker.processIqBatch(rig.slice->streamIndex(), air.next());
            ++rig.steps;
            QCoreApplication::processEvents();
        }
        QCOMPARE(rig.detector()->bridge()->blocksPushed(), taken);
        QCOMPARE(rig.shown(), QString());
        mox->setMox(false);
        QTRY_VERIFY(!rig.radio.isTransmitting());
        QVERIFY(rig.until(air, 19.5));

        QStringList values;
        for (const QList<QVariant>& one : std::as_const(shown)) {
            values.append(one.at(0).toString());
        }
        QCOMPARE(values, QStringList({QStringLiteral("RADE V1|on"), QString(),
                                      QStringLiteral("RADE V1|on"), QStringLiteral("RADE V1|ended"),
                                      QStringLiteral("RADE V2|on")}));
    }

    // Dragging the panadapter moves the receiver, not the dial.
    void aRecenteredReceiverKeepsTheName()
    {
        const std::vector<float> audio = recording();
        Rig rig;
        QVERIFY(rig.receive());
        Air air(audio, 48000, true, 0.0);
        QVERIFY(rig.until(air, 7.0));
        QCOMPARE(rig.shown(), QStringLiteral("RADE V1|on"));
        QSignalSpy shown(rig.slice, &SliceModel::digitalVoiceHeardChanged);
        air.moveTo(-6000.0);
        rig.radio.wdspEngine()->rxChannel(rig.id)->setShiftFrequency(-6000.0);
        QVERIFY(rig.until(air, 9.0));
        QCOMPARE(shown.count(), 0);
        QCOMPARE(rig.shown(), QStringLiteral("RADE V1|on"));
        // Tuning clears it at once.
        rig.slice->setFrequency(14240000.0);
        QCOMPARE(rig.shown(), QString());
    }

    void onlyVoiceSlicesListen()
    {
        Rig rig;
        for (const DSPMode mode : {DSPMode::USB, DSPMode::LSB, DSPMode::RADE_U, DSPMode::RADE_L,
                                   DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN}) {
            rig.slice->setDspMode(mode);
            QVERIFY2(rig.detector() != nullptr && rig.detector()->isRunning(),
                     qPrintable(SliceModel::modeName(mode)));
        }
        for (const DSPMode mode : {DSPMode::AM, DSPMode::FM, DSPMode::CWU, DSPMode::DIGU,
                                   DSPMode::DIGL}) {
            rig.slice->setDspMode(DSPMode::USB);
            QCoreApplication::processEvents();
            const std::weak_ptr<VoiceDetectorBridge> bridge = rig.detector()->bridge();
            rig.slice->setDspMode(mode);
            QVERIFY2(rig.detector() == nullptr, qPrintable(SliceModel::modeName(mode)));
            QCoreApplication::processEvents();
            QTRY_VERIFY(bridge.expired());  // and its memory given back
        }
        rig.slice->setDspMode(DSPMode::USB);

        // Each slice has its own; a slice removed takes its own away.
        const int second = rig.radio.addSlice();
        rig.radio.sliceById(second)->setDspMode(DSPMode::LSB);
        QPointer<VoiceModeDetector> other = rig.listener()->detectorForTest(second);
        QVERIFY(other && other != rig.detector());
        rig.radio.removeSlice(second);
        QVERIFY(other.isNull());
        QVERIFY(rig.detector() != nullptr);

        // With the setting off none listens, and nothing heard stays.
        rig.hear(Mode::NoraV2);
        QCOMPARE(rig.shown(), QStringLiteral("NORA V2|on"));
        rig.radio.setShowDigitalVoiceHeard(false);
        QVERIFY(rig.detector() == nullptr);
        QCOMPARE(rig.shown(), QString());
        rig.radio.setShowDigitalVoiceHeard(true);
        QVERIFY(rig.detector() != nullptr);

        // Without a receiver there is nothing to hear.
        rig.radio.attachDspWorkerForTest(nullptr);
        rig.listener()->setWorker(nullptr);
        QVERIFY(rig.detector() == nullptr);
    }

    void anEndedNameGoesAfterAWhile()
    {
        QCOMPARE(DigitalVoiceListener::kEndedMs, 30000);
        Rig rig;
        rig.listener()->setEndedMsForTest(300);
        const QList<std::pair<Mode, QString>> names{
            {Mode::RadeV1, QStringLiteral("RADE V1")}, {Mode::RadeV2, QStringLiteral("RADE V2")},
            {Mode::NoraV1, QStringLiteral("NORA V1")}, {Mode::NoraV2, QStringLiteral("NORA V2")},
            {Mode::Pace, QStringLiteral("PACE V1")}, {Mode::Mondrian, QStringLiteral("MONDRIAN")}};
        for (const auto& [mode, name] : names) {
            rig.hear(mode);
            QCOMPARE(rig.shown(), name + QStringLiteral("|on"));
            QCOMPARE(parseHeardVoice(rig.shown()).name, name);
            QVERIFY(!parseHeardVoice(rig.shown()).ended);
            rig.hear(Mode::None);
            QCOMPARE(rig.shown(), name + QStringLiteral("|ended"));
            QVERIFY(parseHeardVoice(rig.shown()).ended);
        }
        QTRY_COMPARE(rig.shown(), QString());
        QVERIFY(parseHeardVoice(rig.shown()).name.isEmpty());

        // Back within that time: it stays.
        rig.hear(Mode::Pace);
        rig.hear(Mode::None);
        rig.hear(Mode::Pace);
        QTest::qWait(600);
        QCOMPARE(rig.shown(), QStringLiteral("PACE V1|on"));
    }

    void aRetuneForgets()
    {
        Rig rig;
        SliceModel* const slice = rig.slice;
        const auto forgets = [&rig](const std::function<void()>& change) {
            rig.hear(Mode::NoraV2);
            const bool named = rig.shown() == QStringLiteral("NORA V2|on");
            change();
            return named && rig.shown().isEmpty();
        };
        QVERIFY(forgets([&] { slice->setFrequency(14240000.0); }));
        QVERIFY(forgets([&] { slice->setRitEnabled(true); }));
        QVERIFY(forgets([&] { slice->setRitHz(200); }));
        QVERIFY(forgets([&] { slice->setRitEnabled(false); }));
        QVERIFY(!forgets([&] { slice->setRitHz(300); }));  // RIT is off
        QVERIFY(forgets([&] { slice->setDspMode(DSPMode::LSB); }));
        QVERIFY(forgets([&] { slice->setDspMode(DSPMode::AM); }));
    }

    // The slice's own mode is not news, nor either RADE version in RADE Auto.
    void whatTheSliceReceivesIsNotNamed()
    {
        Rig rig;
        rig.slice->setDspMode(DSPMode::NORA2);
        rig.hear(Mode::NoraV2);
        QCOMPARE(rig.shown(), QString());
        rig.hear(Mode::Pace);
        QCOMPARE(rig.shown(), QStringLiteral("PACE V1|on"));
        rig.hear(Mode::NoraV2);
        QCOMPARE(rig.shown(), QStringLiteral("PACE V1|ended"));

        rig.slice->setDspMode(DSPMode::RADE_U);
        rig.hear(Mode::RadeV1);
        QCOMPARE(rig.shown(), QString());
        QCOMPARE(rig.slice->radeVersionHint(), QString());
        if (!rig.radio.radeV2Enabled()) {
            QSKIP("This build has no RADE V2.");
        }
        // RADE V2 in RADE V1: named, and suggested as older windows know it.
        rig.hear(Mode::RadeV2);
        QCOMPARE(rig.shown(), QStringLiteral("RADE V2|on"));
        QCOMPARE(rig.slice->radeVersionHint(), QStringLiteral("RADE2-U|14236000|0"));
        rig.slice->setRadeSynced(true);
        QCOMPARE(rig.slice->radeVersionHint(), QString());
        rig.slice->setRadeSynced(false);
        QCOMPARE(rig.slice->radeVersionHint(), QStringLiteral("RADE2-U|14236000|0"));
        rig.hear(Mode::None);
        QCOMPARE(rig.slice->radeVersionHint(), QString());
        rig.hear(Mode::RadeV2);
        rig.slice->setFrequency(14240000.0);
        QCOMPARE(rig.slice->radeVersionHint(), QString());
        rig.hear(Mode::RadeV2);
        QCOMPARE(rig.slice->radeVersionHint(), QStringLiteral("RADE2-U|14240000|0"));
        rig.slice->setDspMode(DSPMode::RADE2_L);
        QCOMPARE(rig.slice->radeVersionHint(), QString());
        rig.hear(Mode::RadeV1);
        QCOMPARE(rig.slice->radeVersionHint(), QStringLiteral("RADE-L|14240000|0"));

        rig.slice->setRadeReceivePolicy(1);
        QCOMPARE(rig.slice->radeReceivePolicy(), 1);
        QCOMPARE(rig.shown(), QString());
        for (const Mode mode : {Mode::RadeV1, Mode::RadeV2}) {
            rig.hear(mode);
            QCOMPARE(rig.shown(), QString());
            QCOMPARE(rig.slice->radeVersionHint(), QString());
        }
        rig.hear(Mode::Mondrian);
        QCOMPARE(rig.shown(), QStringLiteral("MONDRIAN|on"));
    }

    void theSettingIsKept()
    {
        {
            RadioModel radio;
            QVERIFY(radio.showDigitalVoiceHeard());
            QVERIFY(radio.digitalVoiceHeardAvailable());
            QSignalSpy changed(&radio, &RadioModel::showDigitalVoiceHeardChanged);
            radio.setShowDigitalVoiceHeard(false);
            radio.setShowDigitalVoiceHeard(false);
            QCOMPARE(changed.count(), 1);
            QCOMPARE(AppSettings::instance().value(kSettingKey).toString(),
                     QStringLiteral("False"));
        }
        RadioModel radio;
        QVERIFY(!radio.showDigitalVoiceHeard());
        radio.setShowDigitalVoiceHeard(true);
        QCOMPARE(AppSettings::instance().value(kSettingKey).toString(), QStringLiteral("True"));
    }

    void whatChoosingAHeardModeDoes()
    {
        Rig rig;
        SliceModel* const slice = rig.slice;
        const auto target = [&](const char* name) {
            return heardVoiceTarget(QString::fromLatin1(name), &rig.radio, slice);
        };
        QCOMPARE(target("NORA V1").reason, QStringLiteral("NereusSDR does not have NORA V1."));
        QVERIFY(!target("NORA V1").canChoose() && !target("NORA V1").mode);
        QVERIFY(!target("FT8").canChoose());
        QVERIFY(!heardVoiceTarget(QStringLiteral("PACE V1"), &rig.radio, nullptr).canChoose());

        const bool v2 = rig.radio.radeV2Enabled();
        const auto chooses = [&](const char* name, DSPMode mode) {
            const HeardVoiceTarget one = target(name);
            return one.canChoose() && *one.mode == mode;
        };
        QVERIFY(chooses("RADE V1", DSPMode::RADE_U));
        QCOMPARE(chooses("RADE V2", DSPMode::RADE2_U), v2);
        QVERIFY(chooses("NORA V2", DSPMode::NORA2));
        QVERIFY(chooses("PACE V1", DSPMode::PACE));
        QVERIFY(chooses("MONDRIAN", DSPMode::MONDRIAN));
        for (const DSPMode lower : {DSPMode::LSB, DSPMode::RADE_L}) {
            slice->setDspMode(lower);
            QVERIFY(chooses("RADE V1", DSPMode::RADE_L));
            QCOMPARE(chooses("RADE V2", DSPMode::RADE2_L), v2);
            for (const char* name : {"NORA V2", "PACE V1", "MONDRIAN"}) {
                QVERIFY(!target(name).canChoose());
                QCOMPARE(target(name).reason, QStringLiteral("NereusSDR receives %1 on USB only.")
                                                  .arg(QString::fromLatin1(name)));
            }
        }

        // The lock holds the dial, not the mode, as in the mode list.
        slice->setDspMode(DSPMode::RADE_U);
        slice->setLocked(true);
        QVERIFY(chooses("PACE V1", DSPMode::PACE));
        slice->setLocked(false);
        if (v2) {
            slice->setRadeReceivePolicy(1);
            slice->setLocked(true);
            QCOMPARE(target("PACE V1").reason,
                     QStringLiteral("Unlock this slice before changing RADE reception."));
            slice->setLocked(false);
        }
        slice->setReadOnlyListener(true, QStringLiteral("Someone else has slice A."));
        QCOMPARE(target("PACE V1").reason, QStringLiteral("Someone else has slice A."));
        slice->setReadOnlyListener(false, {});

        // A window of a Core that does not list the mode.
        RadioModel window{RadioModel::Role::Remote};
        window.setStationModes(QSet<int>{0, 1, 12, 13});
        QCOMPARE(heardVoiceTarget(QStringLiteral("PACE V1"), &window, slice).reason,
                 digitalVoiceNeedsCoreUpdate(DSPMode::PACE));
        QVERIFY(heardVoiceTarget(QStringLiteral("RADE V1"), &window, slice).canChoose());
    }

    // Two antennas mixed feed the slice's detector too, and let it go.
    void aDiversitySlice()
    {
        const std::vector<float> audio = recording();
        Rig rig;
        QVERIFY(rig.receive());
        WdspEngine* const wdsp = rig.radio.wdspEngine();
        wdsp->setExternalDiversityApiForTest({&FirstInput::create, &FirstInput::destroy,
                                              &FirstInput::process, &FirstInput::run,
                                              &FirstInput::nr, &FirstInput::output,
                                              &FirstInput::rotate});
        QVERIFY(wdsp->createExternalDiversity(0, 2, 64));
        wdsp->setExternalDiversityRunning(0, true);
        rig.worker.setExternalDiversityRoute(0, rig.id, 10, 11);
        Air air(audio, 48000, true, 0.0);
        const auto mix = [&](double seconds) {
            for (int n = 0; n < int(seconds * kStepsPerSecond); ++n) {
                QVERIFY(rig.radio.waitForReceiveLaneForTest(5000));
                const QVector<float> iq = air.next();
                rig.worker.processExternalDiversityIqBatch(10, iq);
                rig.worker.processExternalDiversityIqBatch(11, iq);
                if (rig.detector() != nullptr) {
                    QVERIFY(rig.detector()->waitIdleForTest(30000));
                }
                QCoreApplication::processEvents();
            }
        };
        mix(7.0);
        QCOMPARE(rig.shown(), QStringLiteral("RADE V1|on"));
        const std::weak_ptr<VoiceDetectorBridge> bridge = rig.detector()->bridge();
        rig.slice->setDspMode(DSPMode::AM);
        mix(0.5);
        QCOMPARE(rig.shown(), QString());
        QTRY_VERIFY(bridge.expired());
        rig.slice->setDspMode(DSPMode::USB);
        mix(0.5);
        QVERIFY(rig.detector()->bridge()->blocksPushed() > 0);

        // Diversity off: the same detector takes the one antenna.
        rig.worker.clearExternalDiversityRoute();
        wdsp->setExternalDiversityRunning(0, false);
        wdsp->destroyExternalDiversity(0);
        const quint64 taken = rig.detector()->bridge()->blocksPushed();
        QVERIFY(rig.step(air));
        QVERIFY(rig.detector()->bridge()->blocksPushed() > taken);
    }
};

QTEST_MAIN(TestVoiceModeHeard)
#include "tst_voice_mode_heard.moc"
