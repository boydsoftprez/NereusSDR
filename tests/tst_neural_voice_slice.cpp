// no-port-check: NereusSDR-original.
// tests/tst_neural_voice_slice.cpp  (NereusSDR)
//
// R-DV-04, R-DV-06, R-DV-14 and R-DV-16: a slice in NORA V2, PACE V1 or
// MONDRIAN. Its receiver's I/Q goes through RxDspWorker and WDSP to the
// channel, and what the mixer gets for the slice is read from its VAX bus.
// Real overs are used where the library matters, a stand-in codec elsewhere.
// No radio, no audio device, no network but a fake radio on 127.0.0.1.

#include <QPointer>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QtTest>

#include "core/AppSettings.h"
#include "core/AudioEngine.h"
#include "core/ModelPaths.h"
#include "core/MoxController.h"
#include "core/RadeChannel.h"
#include "core/RadeRxWorker.h"
#include "core/RxChannel.h"
#include "core/WdspEngine.h"
#include "core/voice/NeuralVoiceChannel.h"
#include "fakes/ConnectableRadioModel.h"
#include "fakes/FakeAudioBus.h"
#include "models/RadioModel.h"
#include "models/RxDecodeModel.h"
#include "models/RxDspWorker.h"
#include "models/SliceModel.h"
#include "voice/VoiceOvers.h"

#include <cmath>
#include <numbers>
#include <semaphore>

using namespace NereusSDR;
using namespace voicetest;

namespace {

constexpr int kFrames = 64;  // of 48 kHz, the mixer's block
constexpr float kAudible = 1.0e-2f;

// 24 kHz audio as the I/Q of a station on the dial's upper sideband at
// 48 kHz, and its place in it. Q lags I there, as the radio sends it.
struct Air {
    std::vector<float> i;
    std::vector<float> q;
    size_t at{0};

    explicit Air(const std::vector<float>& audio24k)
    {
        constexpr int kHalf = 127;
        Resampler up(24000, 48000, 16384);
        std::vector<float> x(size_t(kHalf), 0.0f);
        for (size_t from = 0; from < audio24k.size(); from += 16384) {
            const QByteArray out = up.process(audio24k.data() + from,
                                              int(std::min<size_t>(16384, audio24k.size() - from)));
            const auto* samples = reinterpret_cast<const float*>(out.constData());
            x.insert(x.end(), samples, samples + out.size() / qsizetype(sizeof(float)));
        }
        // The Hilbert transform; I is delayed as much.
        std::vector<float> tap(2 * kHalf + 1, 0.0f);
        for (int n = -kHalf; n <= kHalf; ++n) {
            if (n % 2 != 0) {
                const double window = 0.54 + 0.46 * std::cos(std::numbers::pi * n / kHalf);
                tap[size_t(n + kHalf)] = float(window * 2.0 / (std::numbers::pi * n));
            }
        }
        for (size_t n = 2 * kHalf; n < x.size(); ++n) {
            float sum = 0.0f;
            for (size_t k = 0; k < tap.size(); ++k) {
                sum += tap[k] * x[n - k];
            }
            i.push_back(0.3f * x[n - kHalf]);
            q.push_back(-0.3f * sum);
        }
    }
    bool more() const { return at + kFrames <= i.size(); }
    QVector<float> next()
    {
        QVector<float> block(2 * kFrames);
        for (int n = 0; n < kFrames; ++n, ++at) {
            block[2 * n] = i[at];
            block[2 * n + 1] = q[at];
        }
        return block;
    }
};

// A 1 kHz tone, loud on the upper sideband.
QVector<float> tone()
{
    static double phase = 0.0;
    QVector<float> iq(2 * kFrames);
    for (int n = 0; n < kFrames; ++n) {
        iq[2 * n] = 0.5f * float(std::cos(phase));
        iq[2 * n + 1] = -0.5f * float(std::sin(phase));
        phase = std::fmod(phase + 2.0 * std::numbers::pi / 48.0, 2.0 * std::numbers::pi);
    }
    return iq;
}

// One slice in USB on a running receiver.
struct Rig {
    RadioModel radio;
    SliceModel* slice{nullptr};
    int id{-1};
    WdspEngine* wdsp{nullptr};
    FakeAudioBus* mixed{nullptr};
    RxDspWorker worker;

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

    bool setUp()
    {
        radio.configureStreamPool(2, 2, 48000);
        id = radio.addSlice();
        slice = radio.sliceById(id);
        if (!slice) {
            return false;
        }
        slice->setDspMode(DSPMode::USB);
        slice->setVaxChannel(1);
        wdsp = radio.wdspEngine();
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
        RxChannel* const rx = wdsp->createRxChannel(id, kFrames, 4096, 48000, 48000, 48000);
        if (!rx) {
            return false;
        }
        rx->setMode(DSPMode::USB);
        rx->setFilterFreqs(100, 3100);
        rx->setActive(true);
        worker.setEngines(wdsp, radio.audioEngine());
        worker.setBufferSizes(kFrames, kFrames);
        worker.setStreamSlices(slice->streamIndex(), QVector<int>{id});
        radio.attachDspWorkerForTest(&worker);
        return true;
    }

    NeuralVoiceChannel* voice() const
    {
        return qobject_cast<NeuralVoiceChannel*>(wdsp->voiceChannel(id));
    }

    // The decoder keeps up with every block, whatever this computer's load.
    bool feed(const QVector<float>& iq)
    {
        if (!radio.waitForReceiveLaneForTest(5000)) {
            return false;
        }
        worker.processIqBatch(slice->streamIndex(), iq);
        DigitalVoiceChannel* const channel = wdsp->voiceChannel(id);
        const bool idle = !channel || channel->waitRxIdleForTest(30000);
        QCoreApplication::processEvents();
        return idle;
    }
    bool feed(Air& air)
    {
        while (air.more()) {
            if (!feed(air.next())) {
                return false;
            }
        }
        return true;
    }
    bool feedTone(int blocks)
    {
        for (int n = 0; n < blocks; ++n) {
            if (!feed(tone())) {
                return false;
            }
        }
        return true;
    }

    // Tone until the decoder follows it: the filters and resamplers fill
    // first.
    bool feedUntilSynced()
    {
        for (int n = 0; n < 2000 && !slice->radeSynced(); ++n) {
            if (!feed(tone())) {
                return false;
            }
        }
        return slice->radeSynced();
    }

    // Loudest sample the mixer got for the slice from byte `from` on.
    float peakSince(qsizetype from) const
    {
        const auto* samples = reinterpret_cast<const float*>(mixed->buffer().constData());
        float peak = 0.0f;
        for (qsizetype n = from / qsizetype(sizeof(float));
             n < mixed->buffer().size() / qsizetype(sizeof(float)); ++n) {
            peak = std::max(peak, std::fabs(samples[n]));
        }
        return peak;
    }
};

QString pathOf(DSPMode mode)
{
    return mode == DSPMode::MONDRIAN ? ModelPaths::mondrianBin() : modelOf(mode);
}

void addModes()
{
    QTest::addColumn<DSPMode>("mode");
    QTest::newRow("NORA V2") << DSPMode::NORA2;
    QTest::newRow("PACE V1") << DSPMode::PACE;
    QTest::newRow("MONDRIAN") << DSPMode::MONDRIAN;
}

} // namespace

class TestNeuralVoiceSlice : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        // The full MONDRIAN model, without measuring this computer.
        AppSettings::instance().setValue(QStringLiteral("MondrianModel"), QStringLiteral("Full"));
        AppSettings::instance().setValue(QStringLiteral("MondrianModelVersion"),
                                         QStringLiteral(NEREUSSDR_VERSION));
    }
    void cleanup() { NeuralVoiceChannel::setOpenerForTest({}); }

    // R-DV-04, R-DV-06: two stations one after the other, as I/Q.
    void anOverIsHeardOnItsSlice_data() { addModes(); }
    void anOverIsHeardOnItsSlice()
    {
        QFETCH(DSPMode, mode);
        Rig rig;
        QVERIFY(rig.setUp());
        QVERIFY(rig.feedTone(600));
        QVERIFY2(rig.peakSince(0) > kAudible, "the sideband is not loud in USB");

        rig.slice->setDspMode(mode);
        QCOMPARE(rig.slice->dspMode(), mode);  // at once, with the model still closed
        QVERIFY(!rig.radio.voiceModeReady(rig.id));
        QVERIFY(rig.slice->radeReason().isEmpty());
        qsizetype from = rig.mixed->buffer().size();
        QVERIFY(rig.feedTone(20));
        QTRY_VERIFY_WITH_TIMEOUT(rig.radio.voiceModeReady(rig.id), 30000);
        QVERIFY(rig.feedTone(600));
        QCOMPARE(rig.peakSince(from), 0.0f);  // the sideband is never heard

        QStringList shown;
        QStringList grids;
        QList<bool> syncs;
        double bestSnr = -100.0;
        connect(rig.slice, &SliceModel::lastRadeRxCallsignChanged, this,
                [&](const QString& callsign) { shown.append(callsign); });
        connect(rig.slice, &SliceModel::lastDigitalVoiceGridChanged, this,
                [&](const QString& grid) { grids.append(grid); });
        connect(rig.slice, &SliceModel::radeSyncedChanged, this,
                [&](bool synced) { syncs.append(synced); });
        connect(rig.slice, &SliceModel::snrDbChanged, this,
                [&](double db) { bestSnr = std::isnan(db) ? bestSnr : std::max(bestSnr, db); });

        from = rig.mixed->buffer().size();
        std::vector<float> audio = noise(0.5);
        append(audio, over(mode, kW1aw));
        append(audio, noise(2.0));
        Air first(audio);
        QVERIFY(rig.feed(first));
        QVERIFY(rig.peakSince(from) > 0.01f);
        QCOMPARE(syncs.value(0), true);
        QVERIFY(!rig.slice->radeSynced());
        QVERIFY2(bestSnr > 10.0, qPrintable(QString::number(bestSnr)));
        const double offset = rig.slice->radeFreqOffsetHz();
        QVERIFY2(std::abs(offset) < 20.0, qPrintable(QString::number(offset)));
        QVERIFY2(shown.contains(kW1aw.first), qPrintable(shown.join(QLatin1Char(','))));
        QVERIFY2(grids.contains(kW1aw.second), qPrintable(grids.join(QLatin1Char(','))));
        // The station stays after its over.
        QCOMPARE(rig.slice->lastRadeRxCallsign(), kW1aw.first);
        QCOMPARE(rig.slice->lastDigitalVoiceGrid(), kW1aw.second);

        shown.clear();
        audio = over(mode, kK1jt);
        append(audio, noise(2.0));
        Air second(audio);
        QVERIFY(rig.feed(second));
        QVERIFY2(shown.contains(kK1jt.first) && !shown.contains(kW1aw.first),
                 qPrintable(shown.join(QLatin1Char(','))));

        const QVector<RxDecode> log = rig.radio.rxDecodeModel()->decodes();
        QVERIFY(log.size() >= 2);
        QCOMPARE(log.first().callsign, kW1aw.first);
        QCOMPARE(log.last().callsign, kK1jt.first);
        QCOMPARE(log.first().mode, digitalVoiceDisplayName(mode));

        // Out of the mode: its sideband again.
        rig.slice->setDspMode(DSPMode::USB);
        QCoreApplication::processEvents();
        QVERIFY(rig.wdsp->voiceChannel(rig.id) == nullptr);
        from = rig.mixed->buffer().size();
        QVERIFY(rig.feedTone(600));
        QVERIFY(rig.peakSince(from) > kAudible);
    }

    // MONDRIAN's library goes on giving the last callsign. It is gone from
    // the slice once the second signal has started.
    void theFirstNameIsNotTheSeconds_data()
    {
        QTest::addColumn<double>("gap");
        QTest::newRow("0.5 s") << 0.5;
        QTest::newRow("1.5 s") << 1.5;
    }
    void theFirstNameIsNotTheSeconds()
    {
        QFETCH(double, gap);
        Rig rig;
        QVERIFY(rig.setUp());
        rig.slice->setDspMode(DSPMode::MONDRIAN);
        QTRY_VERIFY_WITH_TIMEOUT(rig.radio.voiceModeReady(rig.id), 30000);
        std::vector<QStringList> overs;  // what the slice showed from each start on
        connect(rig.slice, &SliceModel::radeSyncedChanged, this, [&](bool synced) {
            if (synced) {
                overs.push_back({rig.slice->lastRadeRxCallsign()});
            }
        });
        connect(rig.slice, &SliceModel::lastRadeRxCallsignChanged, this,
                [&](const QString& callsign) {
                    if (!overs.empty()) {
                        overs.back().append(callsign);
                    }
                });
        std::vector<float> audio = noise(0.5);
        append(audio, over(DSPMode::MONDRIAN, kW1aw));
        append(audio, noise(gap));
        append(audio, over(DSPMode::MONDRIAN, kK1jt));
        append(audio, noise(2.0));
        Air air(audio);
        QVERIFY(rig.feed(air));
        QCOMPARE(overs.size(), size_t(2));
        QVERIFY(overs[0].contains(kW1aw.first));
        QCOMPARE(overs[1].first(), QString());
        QVERIFY2(!overs[1].contains(kW1aw.first), qPrintable(overs[1].join(QLatin1Char(','))));
        // After a gap of under a second the library may not read the second
        // callsign during this over; none is shown then.
        const QString last = rig.slice->lastRadeRxCallsign();
        QVERIFY2(last == kK1jt.first || (gap < 1.0 && last.isEmpty()), qPrintable(last));
    }

    void aNameReadAsTheOverEndsStays_data()
    {
        QTest::addColumn<DSPMode>("mode");
        QTest::newRow("NORA V2") << DSPMode::NORA2;
        QTest::newRow("PACE V1") << DSPMode::PACE;
    }
    void aNameReadAsTheOverEndsStays()
    {
        QFETCH(DSPMode, mode);
        const auto script = std::make_shared<Script>();
        VoiceStatus now;
        script->onStep = [&now](int, std::vector<float>&, VoiceStatus& status) { status = now; };
        openScripts(script);
        Rig rig;
        QVERIFY(rig.setUp());
        rig.slice->setDspMode(mode);
        QTRY_VERIFY(rig.radio.voiceModeReady(rig.id));
        now.sync = true;
        QVERIFY(rig.feedUntilSynced());
        // In the last piece, the signal already gone.
        now = {};
        now.callsign = kW1aw.first;
        now.grid = kW1aw.second;
        QVERIFY(rig.feedTone(400));
        QVERIFY(!rig.slice->radeSynced());
        QCOMPARE(rig.slice->lastRadeRxCallsign(), kW1aw.first);
        QCOMPARE(rig.slice->lastDigitalVoiceGrid(), kW1aw.second);
        now = {};
        now.sync = true;
        QVERIFY(rig.feedUntilSynced());
        QVERIFY(rig.slice->lastRadeRxCallsign().isEmpty());
        QVERIFY(rig.slice->lastDigitalVoiceGrid().isEmpty());
    }

    // The name stays when the signal goes, and the next signal clears it.
    // After a fade it comes back when the library still gives it.
    void aFadeAndTheNextStation()
    {
        const auto script = std::make_shared<Script>();
        VoiceStatus now;
        script->onStep = [&now](int, std::vector<float>&, VoiceStatus& status) { status = now; };
        openScripts(script);
        Rig rig;
        QVERIFY(rig.setUp());
        rig.slice->setDspMode(DSPMode::PACE);
        QTRY_VERIFY(rig.radio.voiceModeReady(rig.id));
        // `now` is read on the decoder thread, which is idle here.
        const auto step = [&](bool sync, const Station& station) {
            now.sync = sync;
            now.callsign = station.first;
            now.grid = station.second;
            return rig.feedTone(200);  // 267 ms: two steps
        };
        const auto shown = [&] {
            return Station{rig.slice->lastRadeRxCallsign(), rig.slice->lastDigitalVoiceGrid()};
        };
        const Station none;
        now.sync = true;
        QVERIFY(rig.feedUntilSynced());
        QCOMPARE(shown(), none);
        QVERIFY(step(true, {kW1aw.first, {}}));
        QCOMPARE(shown(), (Station{kW1aw.first, {}}));
        QVERIFY(step(true, kW1aw));
        QCOMPARE(shown(), kW1aw);
        QVERIFY(step(false, kW1aw));
        QCOMPARE(shown(), kW1aw);
        QStringList names;
        const auto watch = connect(rig.slice, &SliceModel::lastRadeRxCallsignChanged, this,
                                   [&](const QString& callsign) { names.append(callsign); });
        QVERIFY(step(true, kW1aw));
        disconnect(watch);
        QCOMPARE(names, (QStringList{QString(), kW1aw.first}));
        QCOMPARE(shown(), kW1aw);
        QVERIFY(step(false, none));
        QCOMPARE(shown(), kW1aw);
        QVERIFY(step(true, none));
        QCOMPARE(shown(), none);
        QVERIFY(step(true, {kK1jt.first, {}}));
        QCOMPARE(shown(), (Station{kK1jt.first, {}}));
        // The next over follows with no loss of signal.
        QVERIFY(step(true, none));
        QCOMPARE(shown(), none);
        // Read as the over ends: logged and shown.
        const qsizetype rows = rig.radio.rxDecodeModel()->decodes().size();
        QVERIFY(step(false, kN4ip));
        QCOMPARE(shown(), kN4ip);
        QCOMPARE(rig.radio.rxDecodeModel()->decodes().size(), rows + 1);
        QVERIFY(step(true, kW1aw));
        rig.slice->setDspMode(DSPMode::NORA2);
        QCOMPARE(shown(), none);
        QVERIFY(!rig.slice->radeSynced());
    }

    // One over is one row of the decode log, however often its station is read.
    void anOverIsOneRowInTheLog()
    {
        const auto script = std::make_shared<Script>();
        openScripts(script);
        Rig rig;
        QVERIFY(rig.setUp());
        rig.slice->setFrequency(14236000.0);
        rig.slice->setDspMode(DSPMode::PACE);
        const auto rows = [&rig] {
            QStringList out;
            for (const RxDecode& row : rig.radio.rxDecodeModel()->decodes()) {
                out.append(row.payload);
            }
            return out;
        };
        const auto sync = [&rig](bool on) { rig.radio.onRadeSyncChanged(rig.id, on); };
        const auto read = [&rig](const QString& callsign, const QString& grid = {}) {
            rig.radio.onRadeTextDecoded(rig.id, callsign, grid);
        };
        const QString w1aw = kW1aw.first;
        const QString full = w1aw + QLatin1Char(' ') + kW1aw.second;

        // The grid square follows the callsign, also as the signal goes.
        sync(true);
        read(w1aw);
        QCOMPARE(rows(), QStringList{w1aw});
        sync(false);
        read(w1aw, kW1aw.second);
        QCOMPARE(rows(), QStringList{full});
        // Read again after a short fade, at first without its grid square.
        sync(true);
        read(w1aw);
        read(w1aw, kW1aw.second);
        QCOMPARE(rows(), QStringList{full});
        // A later over.
        sync(false);
        rig.radio.ageRadeSyncDropForTest(rig.id, 2000);
        sync(true);
        read(w1aw);
        QCOMPARE(rows(), (QStringList{full, w1aw}));
        // One that follows with no loss of signal.
        read({});
        read(w1aw);
        QCOMPARE(rows().size(), 3);
        // One after a signal in which nobody was named.
        sync(false);
        sync(true);
        sync(false);
        sync(true);
        read(w1aw);
        QCOMPARE(rows().size(), 4);
        // Another station, and the first one after it.
        read(kK1jt.first);
        read(w1aw);
        QCOMPARE(rows().size(), 6);
        // Another frequency, and another mode.
        rig.slice->setFrequency(14240000.0);
        read(w1aw);
        QCOMPARE(rows().size(), 7);
        rig.slice->setDspMode(DSPMode::NORA2);
        read(w1aw);
        QCOMPARE(rows().size(), 8);
        // A cleared log gets the station again.
        rig.radio.rxDecodeModel()->clear();
        read(w1aw);
        read(w1aw, kW1aw.second);
        QCOMPARE(rows(), QStringList{full});
        // RADE has a row for each report, as before.
        rig.slice->setDspMode(DSPMode::RADE_U);
        read(w1aw);
        read(w1aw);
        QCOMPARE(rows().size(), 3);
    }

    void oneModeReplacesAnother()
    {
        const auto script = std::make_shared<Script>();
        openScripts(script);
        Rig rig;
        QVERIFY(rig.setUp());
        QPointer<DigitalVoiceChannel> before;
        for (DSPMode mode : {DSPMode::NORA2, DSPMode::PACE, DSPMode::RADE_U, DSPMode::MONDRIAN,
                             DSPMode::RADE_L, DSPMode::NORA2}) {
            rig.slice->setDspMode(mode);
            QCoreApplication::processEvents();
            QVERIFY(before.isNull());
            before = rig.wdsp->voiceChannel(rig.id);
            QVERIFY(before);
            QCOMPARE(before->dspMode(), mode);
            QCOMPARE(rig.wdsp->radeChannel(rig.id) != nullptr, isRadeDspMode(mode));
            QCOMPARE(rig.worker.radeRxRouteCount(), 1);
            QTRY_VERIFY(rig.radio.voiceModeReady(rig.id));
            QVERIFY(rig.slice->radeReason().isEmpty());
        }
        // The last slice stays open, so another one first, out of the mode.
        SliceModel* const other = rig.radio.sliceById(rig.radio.addSlice());
        QVERIFY(other);
        other->setDspMode(DSPMode::USB);
        rig.radio.removeSlice(rig.id);
        QCoreApplication::processEvents();
        QVERIFY(before.isNull());
        QTRY_COMPARE(script->alive.load(), 0);  // every decoder is gone
    }

    // R-DV-16.
    void aMissingModelSaysWhy_data() { addModes(); }
    void aMissingModelSaysWhy()
    {
        QFETCH(DSPMode, mode);
        QStringList tried;  // on the opening thread; read after the reason
        NeuralVoiceChannel::setOpenerForTest(
            [&tried](DSPMode, const QString& path) -> std::unique_ptr<VoiceCodec> {
                tried.append(path);
                return nullptr;
            });
        Rig rig;
        QVERIFY(rig.setUp());
        rig.slice->setDspMode(mode);
        QTRY_COMPARE(rig.slice->radeReason(),
                     digitalVoiceDisplayName(mode)
                         + QStringLiteral(" could not start. Its model file is missing or damaged."));
        QStringList expected{pathOf(mode)};
        if (mode == DSPMode::MONDRIAN) {
            expected.append(ModelPaths::mondrianLiteBin());
        }
        QCOMPARE(tried, expected);
        QCOMPARE(rig.slice->dspMode(), mode);
        QVERIFY(!rig.radio.voiceModeReady(rig.id));
        const qsizetype from = rig.mixed->buffer().size();
        QVERIFY(rig.feedTone(600));
        QCOMPARE(rig.peakSince(from), 0.0f);
        rig.slice->setDspMode(DSPMode::USB);
        QVERIFY(rig.slice->radeReason().isEmpty());
    }

    void theOtherMondrianModelIsUsedWhenTheFirstIsDamaged()
    {
        const auto script = std::make_shared<Script>();
        const QString damaged = ModelPaths::mondrianBin();
        NeuralVoiceChannel::setOpenerForTest(
            [script, damaged](DSPMode, const QString& path) -> std::unique_ptr<VoiceCodec> {
                return path == damaged ? nullptr : std::make_unique<ScriptedCodec>(script);
            });
        Rig rig;
        QVERIFY(rig.setUp());
        rig.slice->setDspMode(DSPMode::MONDRIAN);
        QTRY_VERIFY(rig.radio.voiceModeReady(rig.id));
        QVERIFY(rig.slice->radeReason().isEmpty());
        // R-DV-17: the slice names the model that opened, not the one chosen.
        QVERIFY(rig.slice->mondrianLite());
        rig.slice->setDspMode(DSPMode::PACE);
        QVERIFY(!rig.slice->mondrianLite());
        QTRY_VERIFY(rig.radio.voiceModeReady(rig.id));
        QVERIFY(!rig.slice->mondrianLite());
    }

    // R-DV-17.
    void theSliceNamesItsMondrianModel_data()
    {
        QTest::addColumn<QString>("choice");
        QTest::addColumn<bool>("lite");
        QTest::newRow("full") << QStringLiteral("Full") << false;
        QTest::newRow("small") << QStringLiteral("Lite") << true;
    }
    void theSliceNamesItsMondrianModel()
    {
        QFETCH(QString, choice);
        QFETCH(bool, lite);
        AppSettings::instance().setValue(QStringLiteral("MondrianModel"), choice);
        openScripts(std::make_shared<Script>());
        Rig rig;
        QVERIFY(rig.setUp());
        rig.slice->setDspMode(DSPMode::MONDRIAN);
        QTRY_VERIFY(rig.radio.voiceModeReady(rig.id));
        QCOMPARE(rig.slice->mondrianLite(), lite);
    }

    // After a change of frequency, and after the slice's own over.
    void theReceiverStartsOver()
    {
        const auto script = std::make_shared<Script>();
        std::atomic<bool> signal{true};
        script->onStep = [&signal](int, std::vector<float>&, VoiceStatus& status) {
            status.sync = signal;
            status.callsign = kW1aw.first;
        };
        openScripts(script);
        Rig rig;
        QVERIFY(rig.setUp());
        QVERIFY(rig.slice->isTxSlice());
        rig.slice->setDspMode(DSPMode::NORA2);
        QTRY_VERIFY(rig.radio.voiceModeReady(rig.id));
        QVERIFY(rig.feedUntilSynced());
        QCOMPARE(rig.slice->lastRadeRxCallsign(), kW1aw.first);
        int resets = script->rxResets.load();

        rig.slice->setFrequency(rig.slice->frequency() + 3000.0);
        QVERIFY(!rig.slice->radeSynced());
        QVERIFY(rig.slice->lastRadeRxCallsign().isEmpty());
        QVERIFY(rig.feedUntilSynced());
        QCOMPARE(script->rxResets.load(), resets + 1);
        resets = script->rxResets.load();

        // The model's signal only; there is no radio.
        emit rig.radio.moxController()->moxStateChanged(true);
        QVERIFY(rig.voice()->rxGated());
        const int steps = script->steps.load();
        QVERIFY(rig.feedTone(300));
        QCOMPARE(script->steps.load(), steps);
        emit rig.radio.moxController()->moxStateChanged(false);
        QVERIFY(!rig.slice->radeSynced());
        QVERIFY(rig.slice->lastRadeRxCallsign().isEmpty());
        QVERIFY(rig.feedUntilSynced());
        QCOMPARE(script->rxResets.load(), resets + 1);

        // The signal went before the frequency change.
        signal = false;
        QVERIFY(rig.feedTone(400));
        QVERIFY(!rig.slice->radeSynced());
        QCOMPARE(rig.slice->lastRadeRxCallsign(), kW1aw.first);
        rig.slice->setFrequency(rig.slice->frequency() + 3000.0);
        QVERIFY(rig.slice->lastRadeRxCallsign().isEmpty());
    }

    // R-DV-14: the 240 ms late limit, in the mixer. A decoder 173 ms behind
    // loses nothing (RADE's limit is 140 ms); one 267 ms behind does.
    void aSlowDecoderIsWaitedFor()
    {
        const auto script = std::make_shared<Script>();
        script->onStep = [](int, std::vector<float>& speech16k, VoiceStatus& status) {
            status.sync = true;
            speech16k.assign(1920, 0.5f);
        };
        openScripts(script);
        Rig rig;
        QVERIFY(rig.setUp());
        rig.slice->setDspMode(DSPMode::PACE);
        QTRY_VERIFY(rig.radio.voiceModeReady(rig.id));
        QVERIFY(rig.feedTone(1500));
        const std::shared_ptr<RadeRxBridge> bridge = rig.voice()->rxBridge();
        QCOMPARE(bridge->lateBoundBlocks(kFrames), 180);

        std::atomic<bool> hold{false};
        std::binary_semaphore letGo{0};
        rig.voice()->setRxStallHookForTest([&] {
            if (hold.exchange(false)) {
                letGo.acquire();
            }
        });
        const auto missedWhileBehind = [&](int blocks) {
            const quint64 before = bridge->silentSlots();
            hold = true;
            for (int n = 0; n < blocks; ++n) {
                rig.worker.processIqBatch(rig.slice->streamIndex(), tone());
            }
            letGo.release();
            return rig.voice()->waitRxIdleForTest(30000) && rig.feedTone(400)
                ? int(bridge->silentSlots() - before) : -1;
        };
        const qsizetype from = rig.mixed->buffer().size();
        QCOMPARE(missedWhileBehind(130), 0);
        // Speech in every block the mixer got.
        const auto* samples = reinterpret_cast<const float*>(rig.mixed->buffer().constData());
        for (qsizetype n = from / 4; n < rig.mixed->buffer().size() / 4; ++n) {
            QVERIFY(std::fabs(samples[n]) > kAudible);
        }
        QVERIFY(missedWhileBehind(200) > 0);
        rig.voice()->setRxStallHookForTest({});
    }

    // A radio that connects with the slice already in the mode, and no
    // decoder made for it yet.
    void aRadioStartingInTheModeDecodes()
    {
        const auto script = std::make_shared<Script>();
        openScripts(script);
        auto harness = NereusSDR::Test::ConnectableRadioModel::create(
            10000, RadioModel::Role::Local, [](RadioModel& model) {
                if (model.slices().isEmpty()) {
                    model.addSlice();
                }
                SliceModel* const slice = model.slices().first();
                slice->setDspMode(DSPMode::NORA2);
                model.wdspEngine()->destroyVoiceChannel(slice->sliceIndex());
            });
        QVERIFY(harness);
        RadioModel& model = harness->model();
        SliceModel* const slice = model.slices().first();
        QCOMPARE(slice->dspMode(), DSPMode::NORA2);
        QTRY_VERIFY_WITH_TIMEOUT(model.voiceModeReady(slice->sliceIndex()), 10000);
        QVERIFY(slice->radeReason().isEmpty());
    }
};

QTEST_MAIN(TestNeuralVoiceSlice)
#include "tst_neural_voice_slice.moc"
