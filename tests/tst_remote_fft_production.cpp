// =================================================================
// tests/tst_remote_fft_production.cpp  (NereusSDR)
// =================================================================
// no-port-check: NereusSDR-original. Headless source/pool production tests.
// Modification history (NereusSDR):
//   2026-12-12 - #864. Follow the two-leg sweep through the desktop pan,
//                Max Bin source, waterfall and Core display. J.J. Boyd
//                (KG4VCF), AI-assisted via OpenAI Codex.
// =================================================================

#include <QtTest>

// The source's engines are private; the teardown-order case below reads
// them to watch one being destroyed.
#define private public
#include "core/session/media/DaemonSpectrumSource.h"
#include "core/spectrum/FftEnginePool.h"
#undef private
#include "core/FFTEngine.h"
#include "core/NoiseFloorTracker.h"
#include "models/RadioModel.h"
#include "models/RxDspWorker.h"
#include "models/SliceModel.h"
#include "core/ReceiverManager.h"
#include "core/codec/P2CodecOrionMkII.h"
#include "core/spectrum/SpectrumFeedHold.h"
#include "gui/SpectrumWidget.h"
#include "gui/meters/MeterPoller.h"

#include <QElapsedTimer>
#include <QScopeGuard>
#include <QSemaphore>
#include <QThread>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <functional>
#include <limits>
#include <random>
#include <memory>
#include <numbers>
#include <utility>

using namespace NereusSDR;

namespace {

DaemonSpectrumSourceConfig sourceConfig(int fftSize, double centreHz,
                                        double sampleRateHz)
{
    DaemonSpectrumSourceConfig config;
    config.fft.fftSize = fftSize;
    config.fft.fps = 60;
    config.fft.windowType = static_cast<int>(WindowFunction::Hann);
    config.centreHz = centreHz;
    config.sampleRateHz = sampleRateHz;
    // The production service must choose this budget explicitly.  The test
    // uses four 1024-complex-sample packets' worth of interleaved storage.
    config.maxPendingIqFloats = 8192;
    return config;
}

QVector<float> syntheticIq(int complexSamples, double cyclesPerSample)
{
    QVector<float> iq;
    iq.reserve(complexSamples * 2);
    for (int sample = 0; sample < complexSamples; ++sample) {
        const double phase = 2.0 * std::numbers::pi * cyclesPerSample * sample;
        iq.append(static_cast<float>(std::cos(phase)));
        iq.append(static_cast<float>(std::sin(phase)));
    }
    return iq;
}

// A clock for the engine's 5 ms minimum frame gap
// (setEngineFrameGapClockForTest) that moves 10 ms at each read, so the gap
// has always passed. A test that feeds one block and waits for its frame
// then gets that frame however fast the block follows the frame before it:
// the engine drops a block that lands inside the gap and, with no more
// input coming, the wait would run out. The clock's count lives in the
// lambda, so each source's worker thread reads its own and it cannot
// outlive its engine.
std::function<qint64()> frameGapAlwaysPassedClock()
{
    return [ms = qint64(0)]() mutable { return ms += 10; };
}

// The conversion exactly as DaemonAgcSource::onFrameAvailable ran it on the
// main thread before it moved to the engine threads (2026-09-30), kept here
// as the reference the moved code must match bit for bit.
bool mainThreadAgcDbm(const QVector<float>& binsLinear, double dbmOffset,
                      QVector<float>& binsDbm)
{
    constexpr float kFftPowerFloor = 1.0e-20f;
    constexpr float kFftDbmFloor = -200.0f;
    binsDbm.clear();
    binsDbm.reserve(binsLinear.size());
    for (const float power : binsLinear) {
        if (!std::isfinite(power)) {
            return false;
        }
        const float dbm = power < kFftPowerFloor
            ? kFftDbmFloor
            : static_cast<float>(10.0 * std::log10(static_cast<double>(power))
                                 + dbmOffset);
        if (!std::isfinite(dbm)) {
            return false;
        }
        binsDbm.append(dbm);
    }
    return true;
}

bool bitIdentical(const QVector<float>& a, const QVector<float>& b)
{
    return a.size() == b.size()
        && (a.isEmpty()
            || std::memcmp(a.constData(), b.constData(),
                           size_t(a.size()) * sizeof(float)) == 0);
}

// QObject::receivers() is protected; a member pointer named through a
// derived class reads it on any QObject.
struct ReceiverCount : QObject {
    static int of(const QObject& object, const char* signal)
    {
        return (object.*(&ReceiverCount::receivers))(signal);
    }
};

int dominantBin(const QVector<float>& bins)
{
    int index = -1;
    float highest = -std::numeric_limits<float>::infinity();
    for (int i = 0; i < bins.size(); ++i) {
        if (bins.at(i) > highest) {
            highest = bins.at(i);
            index = i;
        }
    }
    return index;
}

} // namespace

class TstRemoteFftProduction : public QObject {
    Q_OBJECT
private slots:
    void initTestCase()
    {
#ifndef HAVE_FFTW3
        QSKIP("FFTEngine has no FFTW3 backend in this build");
#endif
        qRegisterMetaType<MediaSourceKey>();
    }

    void wrappedWindowsMatchFreshTransforms()
    {
        constexpr int kSize = 4096;
        constexpr int kHop = 701;
        constexpr int kFrames = 16;
        constexpr int kFps = 30;
        QVector<float> input(2 * (kSize + (kFrames - 1) * kHop + 1));
        std::mt19937 rng(277);
        for (float& value : input) {
            value = float(int(rng() % 2001) - 1000) / 1024.0f;
        }
        NereusSDR::FFTEngine streaming(0);
        streaming.setFftSize(kSize);
        streaming.setSampleRate(kFps * kHop);
        streaming.setOutputFps(kFps);
        streaming.setRemoteDisplayMode(true);
        streaming.setFrameGapClockForTest(frameGapAlwaysPassedClock());
        QSignalSpy linear(&streaming, &NereusSDR::FFTEngine::fftReadyLinear);
        // The first frame uses the linear-only path. Connect an AGC-only
        // consumer after the engine starts and disconnect it mid-stream.
        // feedIQ uses an ineligible epoch. Use the same receiving epoch
        // for the whole overlap, including before the listener connects.
        constexpr quint64 kReceivingEpoch = 2;
        streaming.feedIQForAutoAgc(input.first(2 * (kSize + 1)), kReceivingEpoch);
        QCOMPARE(linear.size(), 1);
        QVector<float> agc;
        const auto connection = connect(&streaming, &NereusSDR::FFTEngine::autoAgcFrameReady,
            this, [&agc](int, const QVector<float>& bins, quint64) { agc = bins; });

        NereusSDR::FFTEngine reference(0);
        reference.setFftSize(kSize);
        reference.setSampleRate(kFps * kHop);
        reference.setOutputFps(kFps);
        reference.setFrameGapClockForTest(frameGapAlwaysPassedClock());
        QSignalSpy dbm(&reference, &NereusSDR::FFTEngine::fftReady);
        QSignalSpy power(&reference, &NereusSDR::FFTEngine::fftReadyLinear);
        for (int i = 0; i < kFrames; ++i) {
            if (i == 9) {
                disconnect(connection);
            }
            agc.clear();
            if (i > 0) {
                streaming.feedIQForAutoAgc(
                    input.mid(2 * (kSize + 1 + (i - 1) * kHop), 2 * kHop), kReceivingEpoch);
            }
            reference.resetInputHistory();
            reference.feedIQ(input.mid(2 * i * kHop, 2 * (kSize + 1)));
            QCOMPARE(linear.size(), 1);
            QCOMPARE(power.size(), 1);
            QCOMPARE(dbm.size(), 1);
            QVERIFY(bitIdentical(linear.takeFirst().at(1).value<QVector<float>>(),
                                 power.takeFirst().at(1).value<QVector<float>>()));
            if (i > 0 && i < 9) {
                QVERIFY(bitIdentical(agc, dbm.first().at(1).value<QVector<float>>()));
            } else {
                QVERIFY(agc.isEmpty());
            }
            dbm.clear();
        }
    }

    void largeDisplayKeepsStrongAndWeakSignals()
    {
        NereusSDR::FFTEngine reference(0);
        NereusSDR::FFTEngine display(0);
        display.setRemoteDisplayMode(true);
        for (NereusSDR::FFTEngine* engine : {&reference, &display}) {
            engine->setWindowFunction(WindowFunction::Hann);
            engine->setSampleRate(1536000);
            engine->setOutputFps(60);
            engine->setFrameGapClockForTest(frameGapAlwaysPassedClock());
        }
        QSignalSpy expected(&reference, &NereusSDR::FFTEngine::fftReadyLinear);
        QSignalSpy actual(&display, &NereusSDR::FFTEngine::fftReadyLinear);
        // Exercise both directions of a replan across the in-place boundary.
        for (const int size : {65536, 131072, 262144, 65536}) {
            QVector<float> iq = syntheticIq(size + 1, 0.25);
            const QVector<float> weak = syntheticIq(size + 1, -0.125);
            for (int i = 0; i < iq.size(); ++i) {
                iq[i] += 0.001f * weak[i];
            }
            for (NereusSDR::FFTEngine* engine : {&reference, &display}) {
                engine->setFftSize(size);
                engine->feedIQ(iq);
            }
            QCOMPARE(expected.size(), 1);
            QCOMPARE(actual.size(), 1);
            const auto oldFrame = expected.takeFirst();
            const auto newFrame = actual.takeFirst();
            const auto oldPower = oldFrame.at(1).value<QVector<float>>();
            const auto newPower = newFrame.at(1).value<QVector<float>>();
            QCOMPARE(oldPower.size(), size);
            QCOMPARE(newPower.size(), size);
            QCOMPARE(oldFrame.at(2), newFrame.at(2));
            QCOMPARE(oldFrame.at(3), newFrame.at(3));
            const auto peak = [](const QVector<float>& bins, int first, int last) {
                return int(std::max_element(bins.cbegin() + first,
                                            bins.cbegin() + last) - bins.cbegin());
            };
            // The spectrum's I/Q swap reverses the two tone frequencies.
            const int strongBin = size / 4;
            const int weakBin = size * 5 / 8;
            QCOMPARE(peak(newPower, 0, size), strongBin);
            QCOMPARE(peak(newPower, size / 2, size), weakBin);
            for (int bin : {strongBin, weakBin}) {
                const double errorDb = 10.0 * std::log10(double(newPower[bin]) / oldPower[bin]);
                QVERIFY2(std::abs(errorDb) < 0.01, qPrintable(QString::number(errorDb)));
            }
            double difference = 0;
            double total = 0;
            for (int i = 0; i < size; ++i) {
                difference += std::abs(double(newPower[i]) - oldPower[i]);
                total += oldPower[i];
            }
            QVERIFY(difference / total < 1.0e-5);
        }
    }

    void displayGuardCountsTimeSpentComputing()
    {
        // During each 16 ms period the FFT takes 14 ms. The test clock
        // returns the start on the first read and completion on a second.
        for (bool display : {false, true}) {
            constexpr int kSize = 4096;
            constexpr int kHop = 1024;
            NereusSDR::FFTEngine engine(0);
            engine.setFftSize(kSize);
            engine.setOutputFps(60);
            engine.setSampleRate(kHop * 60);
            engine.setRemoteDisplayMode(display);
            qint64 clock = 0;
            engine.setFrameGapClockForTest([&clock]() {
                const qint64 result = clock;
                clock += 14;
                return result;
            });
            QSignalSpy frames(&engine, &NereusSDR::FFTEngine::fftReadyLinear);
            engine.feedIQ(syntheticIq(kSize + 1, 0.125));
            clock = 16;
            engine.feedIQ(syntheticIq(kHop, 0.125));
            clock = 32;
            engine.feedIQ(syntheticIq(kHop, 0.125));
            QCOMPARE(frames.size(), display ? 3 : 2);
            QCOMPARE(engine.minimumGapSkips(), display ? 0ULL : 1ULL);
            if (display) {
                clock = 33;
                engine.feedIQ(syntheticIq(kHop, 0.125));
                QCOMPARE(frames.size(), 3);
                QCOMPARE(engine.minimumGapSkips(), 1ULL);
                clock = 37;
                engine.feedIQ(syntheticIq(1, 0.125));
                QCOMPARE(frames.size(), 4);
            }
        }
    }

    void sourceDoesNotStartBeforeExplicitActivation()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(source.activeSources().isEmpty());
        QVERIFY(!source.activate(key, {}));
        QVERIFY(source.activeSources().isEmpty());
    }

    // R-R3-49: the radio delivers raw I/Q to each engine from its
    // connection thread over a direct connection. When an engine is
    // destroyed while that route is still connected, Qt's ~QObject clears
    // the route's slot object under any emission already in flight, and the
    // connection thread then calls into the dying engine (the Core crash
    // at stop, tst_receive_layout_native). Destroying a source must take
    // the route down before any of its engines goes.
    void destroyingTheSourceDisconnectsTheRadioBeforeItsEngines()
    {
        RadioModel radio;
        const char* const iqSignal = SIGNAL(rawIqDataForStream(int,QList<float>));
        const int baseline = ReceiverCount::of(radio, iqSignal);
        auto source = std::make_unique<DaemonSpectrumSource>();
        source->setRadioModel(&radio);
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(source->activate(key, sourceConfig(1024, 7100000.0, 48000.0)));
        QTRY_VERIFY(source->isActive(key));
        QCOMPARE(ReceiverCount::of(radio, iqSignal), baseline + 1);

        const QList<NereusSDR::FFTEngine*> engines = source->m_pool->m_engines.values();
        QCOMPARE(engines.size(), 1);
        int routesWhenEngineDestroyed = -1;
        // destroyed() is emitted from ~QObject before Qt removes the
        // engine's incoming connections: exactly the moment of the crash.
        connect(engines.first(), &QObject::destroyed, this,
                [&radio, iqSignal, &routesWhenEngineDestroyed]() {
            routesWhenEngineDestroyed = ReceiverCount::of(radio, iqSignal);
        }, Qt::DirectConnection);

        source.reset();
        QCOMPARE(routesWhenEngineDestroyed, baseline);
        QCOMPARE(ReceiverCount::of(radio, iqSignal), baseline);
    }

    void rejectsUnknownTierAndNonFiniteHzPerBinTarget()
    {
        DaemonSpectrumSource source;
        auto config = sourceConfig(1024, 7100000.0, 48000.0);
        const MediaSourceKey invalidTier{0, static_cast<FftTier>(99)};
        QVERIFY(!source.activate(invalidTier, config));

        config.fft.hzPerBinTarget = std::numeric_limits<double>::quiet_NaN();
        QVERIFY(!source.activate({0, FftTier::Wide}, config));
        QVERIFY(source.activeSources().isEmpty());
    }

    void diversityBufferDropsWholeBlocksAndRetiresWithItsRoute()
    {
        SpectrumFeedHold hold;
        QSignalSpy local(hold.feedForStream(2), &SpectrumFeedStream::iqBlock);
        QSignalSpy core(&hold, &SpectrumFeedHold::mixedIqBlock);
        QSignalSpy gap(&hold, &SpectrumFeedHold::mixedIqGap);
        const QVector<float> raw{99.0f, -99.0f};
        const auto old = hold.startDiversity(2, 7, 1);
        QVERIFY(old);
        hold.append(2, raw, 6);
        QCOMPARE(local.size(), 0);  // Late secondary cannot leak the primary.
        for (int i = 0; i < 33; ++i) {
            const double sample[]{double(i), -double(i)};
            old->push(sample, 1);
        }
        hold.append(2, raw, 6);
        QCOMPARE(local.size(), 32);
        QCOMPARE(core.size(), 32);
        QCOMPARE(gap.size(), 0);
        for (int i = 0; i < 32; ++i) {
            const QVector<float> expected{float(i), -float(i)};
            QCOMPARE(local.at(i).at(0).value<QVector<float>>(), expected);
            QCOMPARE(core.at(i).at(1).value<QVector<float>>(), expected);
            QCOMPARE(local.at(i).at(1).toULongLong(), quint64(1));
        }
        const double resumed[]{33.0, -33.0};
        old->push(resumed, 1);
        hold.append(2, raw, 8);
        QCOMPARE(gap.size(), 1);
        QCOMPARE(gap.first().at(0).toInt(), 2);
        QCOMPARE(local.size(), 33);
        QCOMPARE(local.last().at(1).toULongLong(), quint64(1));

        old->push(resumed, 1);
        hold.stopDiversity();
        QVERIFY(hold.startDiversity(2, 9, 1));
        old->push(resumed, 1);  // A late producer still owns the retired ring.
        hold.append(2, raw, 8);
        hold.flushAll();
        QCOMPARE(local.size(), 33);
        QCOMPARE(core.size(), 33);
        hold.stopDiversity();
        hold.append(2, raw, 8);
        QCOMPARE(local.size(), 34);
        QCOMPARE(local.last().at(0).value<QVector<float>>(), raw);
        QCOMPARE(core.size(), 33);
    }

    void smallDisplayQueueUsesTheNewestMixAndMeasurementsStayRaw()
    {
        RadioModel model;
        DaemonSpectrumSource display;
        DaemonSpectrumSource measurement(nullptr, DaemonSpectrumSource::RadioInput::Raw);
        const MediaSourceKey key{0, FftTier::Wide};
        constexpr int kRate = 1536000;
        constexpr int kFft = 1024;
        auto config = sourceConfig(kFft, 7100000.0, kRate);
        config.maxPendingIqFloats = 4 * kFft;
        for (auto* source : {&display, &measurement}) {
            source->setRadioModel(&model);
            QVERIFY(source->activate(key, config));
            QTRY_VERIFY(source->isActive(key));
            QVERIFY(source->setEngineFrameGapClockForTest(key, frameGapAlwaysPassedClock()));
        }
        const auto generation = measurement.currentGeneration(key);
        SpectrumFeedHold* hold = model.spectrumFeedHold();
        hold->setStreamRate(0, kRate);
        // At this rate a 4 ms hold spans three 2048-pair blocks, while
        // the source budget holds just one. Only the last has a tone.
        const auto buffer = hold->startDiversity(0, 7, 2 * kFft);
        QVERIFY(buffer);
        const QVector<float> raw(4 * kFft, 0.0f);
        const QVector<double> quiet(4 * kFft, 0.0);
        const auto tone = syntheticIq(2 * kFft, 0.125);
        const QVector<double> mixed(tone.begin(), tone.end());
        buffer->push(quiet.constData(), 2 * kFft);
        buffer->push(quiet.constData(), 2 * kFft);
        buffer->push(mixed.constData(), 2 * kFft);
        model.forkIqToTapsForTest(0, raw);
        QTRY_VERIFY(display.publishedFrames(key) > 0);
        QTRY_VERIFY(measurement.publishedFrames(key) > 0);
        const auto frame = display.takeLatest(key);
        const auto measured = measurement.takeLatest(key);
        QVERIFY(frame && measured);
        const int peak = dominantBin(frame->binsLinear);
        QVERIFY(peak >= 0);
        QVERIFY(frame->binsLinear.at(peak) > 0.0f);
        QCOMPARE(measured->binsLinear.at(peak), 0.0f);
        QCOMPARE(display.inputQueueOverflows(key), quint64(1));
        QCOMPARE(display.inputQueueDiagnostics(key).maxPendingIqFloats, 4 * kFft);
        QCOMPARE(measurement.inputQueueOverflows(key), quint64(0));
        QCOMPARE(measurement.currentGeneration(key), generation);
        hold->stopDiversity();
        QVERIFY(display.currentGeneration(key) != frame->generation);
        QVERIFY(!display.takeLatest(key));
    }

    // #864. Use the real WDSP external slot without opening an audio
    // channel. Two distinct coherent legs distinguish the phase sign,
    // gain scaling, raw input leakage and a fake that always adds.
    void diversityFeedsTheLocalAndCoreDisplaysOnce()
    {
#ifndef HAVE_WDSP
        QSKIP("External diversity needs WDSP");
#else
        constexpr int kRate = 48000;
        constexpr int kChunk = 64;
        constexpr int kBlocks = 48;
        RxDspWorker worker;
        P2CodecOrionMkII codec;
        NoiseFloorTracker tracker;
        RadioModel model;
        model.setBoardForTest(HPSDRHW::OrionMKII);
        model.setConnectionStateForTest(ConnectionState::Connected);
        model.configureStreamPool(5, 5, kRate);
        ReceiverManager* receivers = model.receiverManager();
        receivers->setMaxReceivers(5);
        receivers->setP2Codec(&codec);
        QCOMPARE(model.addSlice("pan-0"), 0);
        SliceModel* target = model.sliceById(0);
        QVERIFY(target);
        QCOMPARE(target->streamIndex(), 0);
        target->setDspMode(DSPMode::USB);
        target->setFilter(100, 2900);
        target->setRxLevelerMode(RxLevelerMode::Auto);
        target->setFrequency(model.streamCentreHz(0));
        model.updateRxLevelers();
        QVERIFY(model.m_rxLevelerTracks.contains(0));
        QVERIFY(!model.autoAgcAcquisitionInhibited());
        model.setStreamNoiseFloorTracker(0, &tracker);
        worker.setEngines(model.wdspEngine(), nullptr);
        worker.setBufferSizes(kChunk, kChunk);
        model.attachDspWorkerForTest(&worker);
        connect(receivers, &ReceiverManager::hardwareIqDataStamped, &worker,
                &RxDspWorker::processStampedExternalDiversityIqBatch, Qt::DirectConnection);
        connect(receivers, &ReceiverManager::hardwareIqGapStamped, &worker,
                &RxDspWorker::noteExternalDiversityGap, Qt::DirectConnection);
        const auto stop = qScopeGuard([&]() {
            target->setDiversityEnabled(false);
            model.waitForReceiveLaneForTest();
        });
        SpectrumFeedHold* hold = model.spectrumFeedHold();
        hold->setStreamRate(0, kRate);
        hold->setStreamRate(1, kRate);
        QSignalSpy local(hold->feedForStream(0), &SpectrumFeedStream::iqBlock);
        QSignalSpy independent(hold->feedForStream(1), &SpectrumFeedStream::iqBlock);
        QSignalSpy raw(&model, &RadioModel::rawIqDataForStream);
        // The same two feeds and the same attached tracker and station
        // check as MainWindow::ensureStreamWired. Use a non-default size
        // and window to catch a measurement engine using its defaults.
        NereusSDR::FFTEngine desktop(0);
        desktop.setFftSize(1024);
        desktop.setWindowFunction(WindowFunction::Hann);
        desktop.setOutputFps(60);
        desktop.setSampleRate(kRate);
        desktop.setFrameGapClockForTest(frameGapAlwaysPassedClock());
        connect(hold, &SpectrumFeedHold::diversitySourceChanged, &desktop,
                [&desktop](int, bool) { desktop.resetInputHistory(); });
        connect(hold->feedForStream(0), &SpectrumFeedStream::iqBlock,
                &desktop, &NereusSDR::FFTEngine::feedIQForAutoAgc);
        connect(hold->feedForStream(0), &SpectrumFeedStream::rawMeasurementBlock,
                &desktop, &NereusSDR::FFTEngine::feedDiversityPrimary);
        connect(&model, &RadioModel::iqSequenceGapForStream, &desktop,
                &NereusSDR::FFTEngine::requestRadioWindowReset);
        connect(hold, &SpectrumFeedHold::mixedIqGap, &desktop,
                &NereusSDR::FFTEngine::requestWindowReset);
        QSignalSpy desktopFrames(&desktop, &NereusSDR::FFTEngine::fftReadyLinear);
        QVector<QVector<float>> measurements;
        connect(&desktop, &NereusSDR::FFTEngine::autoAgcFrameReady, &model,
                [&](int stream, const QVector<float>& bins, quint64 epoch) {
            tracker.feedForEpoch(bins, 33.0f, epoch);
            model.feedRxLevelerSpectrum(stream, bins);
            measurements.append(bins);
        });
        QVector<float> referenceBins;
        DaemonSpectrumSource source;
        source.setRadioModel(&model);
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(source.activate(key, sourceConfig(1024, 7100000.0, kRate)));
        QTRY_VERIFY(source.isActive(key));
        QVERIFY(source.setEngineFrameGapClockForTest(key, frameGapAlwaysPassedClock()));

        // As in tst_notch_visual_does_not_perturb_noise_floor_or_maxbin,
        // use the actual pan reducers offscreen with both averages off.
        NereusSDR::SpectrumWidget pan;
        pan.resize(800, 400);
        pan.setFrequencyRange(target->frequency(), kRate);
        pan.setDdcCenterFrequency(target->frequency());
        pan.setSampleRate(kRate);
        pan.setVfoFrequency(target->frequency());
        pan.setFilterOffset(target->filterLow(), target->filterHigh());
        pan.setSpectrumDetector(SpectrumDetector::Peak);
        pan.setSpectrumAveraging(SpectrumAveraging::None);
        pan.setWaterfallDetector(SpectrumDetector::Peak);
        pan.setWaterfallAveraging(SpectrumAveraging::None);
        const auto meter = MeterPoller::panMaxBinSourceForSlice(
            [&pan, target](const SliceModel* slice) { return slice == target ? &pan : nullptr; });
        // FFTEngine swaps I/Q before the transform. Negative input phase
        // advance puts the displayed tone at +750 Hz, in the USB passband.
        QVector<float> primary = syntheticIq(kChunk, -1.0 / kChunk);
        for (float& value : primary) { value *= 0.125f; }
        QVector<float> secondary(primary.size());
        for (int i = 0; i < primary.size(); i += 2) {
            secondary[i] = -0.5f * primary[i + 1];
            secondary[i + 1] = 0.5f * primary[i];
        }
        double referencePower = 0.0;
        double referenceMaxBin = 0.0;
        double referenceWaterfall = 0.0;
        const auto check = [&](double scale, double initialScale) {
            local.clear();
            independent.clear();
            raw.clear();
            measurements.clear();
            desktopFrames.clear();
            const quint64 frames = source.publishedFrames(key);
            for (int block = 0; block < kBlocks; ++block) {
                receivers->beginIqBatch();
                receivers->feedIqData(0, primary);
                receivers->feedIqData(1, secondary);
                receivers->endIqBatch();
                // Same logical tap as wireConnectionSignals. This model
                // has no radio connection to install that connection.
                model.forkIqToTapsForTest(0, primary);
                model.forkIqToTapsForTest(1, secondary);
            }
            hold->flushAll();
            QCOMPARE(raw.size(), 2 * kBlocks);
            QCOMPARE(raw.first().at(1).value<QVector<float>>(), primary);
            QVERIFY(!measurements.isEmpty());
            QCOMPARE(measurements.size(), desktopFrames.size());
            QVERIFY(tracker.acquisitionCurrent());
            QVERIFY(model.m_rxLevelerTracks[0].voice.take() >= 0.0);
            if (referenceBins.isEmpty()) {
                referenceBins = measurements.first();
                QCOMPARE(referenceBins.size(), 1024);
                QVERIFY(referenceBins.at(dominantBin(referenceBins)) > -100.0f);
            }
            // In particular the cancelling pair still measures the full
            // primary. No intervening mixed frame may reach either sink.
            const int carrier = dominantBin(referenceBins);
            for (const auto& bins : std::as_const(measurements)) {
                QCOMPARE(bins.size(), referenceBins.size());
                QCOMPARE(dominantBin(bins), carrier);
                QVERIFY(std::abs(bins.at(carrier) - referenceBins.at(carrier)) < 0.001f);
            }
            const auto joined = [](const QSignalSpy& blocks) {
                QVector<float> samples;
                for (const auto& block : blocks) { samples += block.at(0).value<QVector<float>>(); }
                return samples;
            };
            const QVector<float> display = joined(local);
            const QVector<float> other = joined(independent);
            QCOMPARE(display.size(), primary.size() * kBlocks);
            QCOMPARE(other.size(), secondary.size() * kBlocks);
            for (int i = 0; i < display.size(); ++i) {
                // TAPR div.c:147-164 [@92e842f] interpolates an active
                // rotation over one block. Both components of each I/Q
                // pair use the same weight, reaching the target at its end.
                const double fraction = double(i / 2 + 1) / kChunk;
                const double weight = i < primary.size()
                    ? initialScale + fraction * (scale - initialScale) : scale;
                QVERIFY(std::abs(display[i] - weight * primary[i % primary.size()]) < 1e-6);
                QCOMPARE(other[i], secondary[i % secondary.size()]);
            }

            // Use the last complete desktop FFT so overlap carried over
            // from the previous rotation cannot dilute the measurement.
            const auto& last = desktopFrames.last();
            const auto bins = last.at(1).value<QVector<float>>();
            QCOMPARE(bins.size(), 1024);
            if (scale > 0.0) {
                QCOMPARE(dominantBin(bins), int(bins.size() / 2 + bins.size() / kChunk));
            }
            pan.updateSpectrumLinear(last.at(0).toInt(), bins,
                                     last.at(2).toDouble(), last.at(3).toDouble());
            QVERIFY(!pan.renderedPixels().isEmpty());
            const double maxBin = pan.peakDbmInSlicePassband();
            QCOMPARE(meter(target), maxBin);
            const auto& row = pan.wfRenderedPixels();
            const int peakPixel = dominantBin(row);
            QVERIFY(peakPixel >= 0);
            const double waterfall = row.at(peakPixel);
            if (referencePower == 0.0) {
                QVERIFY(maxBin > -100.0);
                QVERIFY(waterfall > -100.0);
                referenceMaxBin = maxBin;
                referenceWaterfall = waterfall;
            }
            if (scale > 0.0) {
                const double deltaDb = 20.0 * std::log10(scale);
                QVERIFY(std::abs(maxBin - referenceMaxBin - deltaDb) < 0.01);
                QVERIFY(std::abs(waterfall - referenceWaterfall - deltaDb) < 0.01);
            } else {
                QVERIFY(maxBin < referenceMaxBin - 90.0);
                QVERIFY(waterfall < referenceWaterfall - 90.0);
            }

            // Flush the engine's queued handoff, including overlap from
            // the preceding step, before comparing the last complete FFT.
            NereusSDR::FFTEngine* engine = source.m_pool->m_engines.values().first();
            QVERIFY(QMetaObject::invokeMethod(engine, [] {}, Qt::BlockingQueuedConnection));
            QVERIFY(source.publishedFrames(key) > frames);
            const auto frame = source.takeLatest(key);
            QVERIFY(frame.has_value());
            const int peak = dominantBin(frame->binsLinear);
            QVERIFY(peak >= 0);
            const double power = frame->binsLinear.at(peak);
            if (referencePower == 0.0) {
                QVERIFY(power > 0.0);
                referencePower = power;
            }
            QVERIFY(std::abs(power / referencePower - scale * scale) < 1e-4);
        };
        check(1.0, 1.0);
        target->setDiversityGainDb(0.0);
        target->setDiversityPhaseDeg(90.0);
        target->setDiversityEnabled(true);
        QVERIFY(model.waitForReceiveLaneForTest());
        QVERIFY(target->diversityEnabled());
        QVERIFY(receivers->isExternalDiversityActive(0));
        QVERIFY(receivers->isExternalDiversityActive(1));
        check(0.5, 0.5);

        // P2RadioConnection.cpp:5400-5406. Both sides of one loss may
        // arrive in the same drain. Put it inside a single WDSP chunk.
        {
            constexpr int kBefore = 37;
            QVector<int> sequence;
            QObject watch;
            connect(hold->feedForStream(0), &SpectrumFeedStream::iqBlock, &watch,
                    [&](const QVector<float>& iq) { sequence.append(int(iq.size() / 2)); });
            connect(hold, &SpectrumFeedHold::mixedIqGap, &watch,
                    [&](int) { sequence.append(-1); });
            QSignalSpy posts(receivers, &ReceiverManager::hardwareIqDataStamped);
            receivers->beginIqBatch();
            receivers->feedIqData(0, primary.first(2 * kBefore));
            receivers->feedIqData(1, secondary.first(2 * kBefore));
            model.forkIqToTapsForTest(0, primary.first(2 * kBefore));
            receivers->noteIqSequenceGap(0);
            hold->flushBeforeGap(0);
            emit model.iqSequenceGapForStream(0);
            // The raw measurement had a gap, the mixed data is pending.
            QVERIFY(!desktop.applyPendingWindowReset());
            receivers->feedIqData(0, primary.mid(2 * kBefore));
            model.forkIqToTapsForTest(0, primary.mid(2 * kBefore));
            receivers->noteIqSequenceGap(1);
            receivers->feedIqData(1, secondary.mid(2 * kBefore));
            QCOMPARE(posts.size(), 0);
            receivers->endIqBatch();
            hold->flushAll();
            QCOMPARE(posts.size(), 2);
            QCOMPARE(posts.first().at(1).value<QVector<float>>(), primary);
            QCOMPARE(posts.last().at(1).value<QVector<float>>(), secondary);
            QCOMPARE(sequence, QVector<int>({kBefore, -1, kChunk - kBefore}));
            QCOMPARE(desktop.windowResets(), quint64(1));
            QCOMPARE(desktop.windowResetsSkipped(), quint64(0));
            QTRY_COMPARE(source.engineWindowResets(key), quint64(1));
            QCOMPARE(source.engineWindowResetsSkipped(key), quint64(0));
        }
        target->setDiversityPhaseDeg(270.0);
        QVERIFY(model.waitForReceiveLaneForTest());
        check(1.5, 0.5);
        target->setDiversityPhaseDeg(90.0);
        target->setDiversityGainDb(20.0 * std::log10(2.0));
        QVERIFY(model.waitForReceiveLaneForTest());
        check(0.0, 1.5);

        // Begin a radio drain before the switch and finish after restart.
        // Both legs carry the retired generation even if the DDCs match.
        QSignalSpy fork(receivers, &ReceiverManager::hardwareIqDataStamped);
        receivers->beginIqBatch();
        receivers->feedIqData(0, primary);
        target->setDiversityEnabled(false);
        target->setDiversityEnabled(true);
        QVERIFY(model.waitForReceiveLaneForTest());
        QVERIFY(receivers->isExternalDiversityActive(0));
        QVERIFY(receivers->isExternalDiversityActive(1));
        receivers->feedIqData(1, secondary);
        receivers->endIqBatch();
        QCOMPARE(fork.size(), 2);
        QCOMPARE(fork.at(0).at(3), fork.at(1).at(3));
        local.clear();
        hold->flushAll();
        QCOMPARE(local.size(), 0);
        check(0.0, 0.0);

        // Leave a partial mixed block queued across the switch.
        receivers->feedIqData(0, primary);
        receivers->feedIqData(1, secondary);
        model.forkIqToTapsForTest(0, primary);
        target->setDiversityEnabled(false);
        QVERIFY(model.waitForReceiveLaneForTest());
        check(1.0, 1.0);
#endif
    }

    void twoStreamsAndTiersProduceIndependentFrames()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey stream0Wide{0, FftTier::Wide};
        const MediaSourceKey stream0Fine{0, FftTier::Fine};
        const MediaSourceKey stream1Wide{1, FftTier::Wide};
        QVERIFY(source.activate(stream0Wide, sourceConfig(1024, 7100000.0, 48000.0)));
        QVERIFY(source.activate(stream0Fine, sourceConfig(2048, 7100000.0, 48000.0)));
        // Double both rate and FFT size so this distinct stream has the
        // same Hz-per-bin mapping as stream 0 Wide.
        QVERIFY(source.activate(stream1Wide, sourceConfig(2048, 14200000.0, 96000.0)));
        QTRY_VERIFY(source.isActive(stream0Wide));
        QTRY_VERIFY(source.isActive(stream0Fine));
        QTRY_VERIFY(source.isActive(stream1Wide));

        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);
        source.submitIq(0, syntheticIq(2050, 0.125));
        source.submitIq(1, syntheticIq(2050, 0.0625));
        QTRY_VERIFY(frames.count() >= 3);

        const auto wide = source.takeLatest(stream0Wide);
        const auto fine = source.takeLatest(stream0Fine);
        const auto stream1 = source.takeLatest(stream1Wide);
        QVERIFY(wide.has_value());
        QVERIFY(fine.has_value());
        QVERIFY(stream1.has_value());
        QCOMPARE(wide->binsLinear.size(), 1024);
        QCOMPARE(fine->binsLinear.size(), 2048);
        QCOMPARE(stream1->binsLinear.size(), 2048);
        QCOMPARE(wide->sampleRateHz, 48000.0);
        QCOMPARE(stream1->sampleRateHz, 96000.0);
        QCOMPARE(wide->centreHz, 7100000.0);
        QCOMPARE(stream1->centreHz, 14200000.0);
        QCOMPARE(48000.0 / wide->binsLinear.size(),
                 96000.0 / stream1->binsLinear.size());
        QVERIFY(wide->producedAtNs > 0);
        QVERIFY(fine->windowEnb > 0.0);
    }

    void updateChangesGenerationAndFrequencyContext()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(source.activate(key, sourceConfig(1024, 7100000.0, 48000.0)));
        QTRY_VERIFY(source.isActive(key));

        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);
        source.submitIq(0, syntheticIq(1026, 0.125));
        QTRY_VERIFY(frames.count() >= 1);
        const auto before = source.takeLatest(key);
        QVERIFY(before.has_value());

        QVERIFY(source.update(key, sourceConfig(2048, 10100000.0, 96000.0)));
        QTRY_VERIFY(source.isActive(key));
        source.submitIq(0, syntheticIq(2050, 0.0625));
        QTRY_VERIFY(frames.count() >= 2);
        const auto after = source.takeLatest(key);
        QVERIFY(after.has_value());
        QCOMPARE(after->binsLinear.size(), 2048);
        QCOMPARE(after->centreHz, 10100000.0);
        QCOMPARE(after->sampleRateHz, 96000.0);
        QVERIFY(after->generation > before->generation);
    }

    // R-DISP-RETUNE. This test was centreRetuneResetsSameSizeRateInputHistory
    // and pinned the opposite: that a center change dropped the engine's
    // input history so the first frame after it held no old samples. The
    // operator's choice is now that the picture carries on through a retune
    // as the local display does, so a center-only update relabels the
    // running source. What it must still guarantee is in the assertions:
    // no frame labeled with the old center is handed out after the move.
    void centerOnlyUpdateRelabelsTheRunningSource()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(source.activate(key, sourceConfig(1024, 7100000.0, 48000.0)));
        QTRY_VERIFY(source.isActive(key));
        // A relabel keeps the engine's frame gap running, so the frame after
        // the move must not depend on how long the test took to reach it.
        QVERIFY(source.setEngineFrameGapClockForTest(key, frameGapAlwaysPassedClock()));

        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);
        // 1024 samples fill the window, sample 1025 runs the transform. At
        // 48 kHz and 60 frames a second the window then advances 800, so
        // the engine holds 224 samples of overlap plus the two that
        // followed: 226 of the old tone.
        source.submitIq(0, syntheticIq(1026, 0.125));
        QTRY_VERIFY(frames.count() >= 1);
        const auto oldFrame = source.takeLatest(key);
        QVERIFY(oldFrame.has_value());
        const int oldPeak = dominantBin(oldFrame->binsLinear);
        QVERIFY(oldPeak >= 0);
        const quint64 droppedBefore = source.droppedInputFrames(key);

        // A frame published before the move and not taken by anybody.
        QVERIFY(source.publishFrameForTest(key, oldFrame->producedAtNs + 1));

        DaemonSpectrumSourceUpdate result;
        QVERIFY(source.update(key, sourceConfig(1024, 10100000.0, 48000.0),
                              DaemonSpectrumCenterMove::Relabel, &result));
        QVERIFY(result.relabeled);
        QCOMPARE(result.fromGeneration, oldFrame->generation);
        QVERIFY(result.toGeneration > result.fromGeneration);
        // No restart: active at once, with no configuration under way.
        QVERIFY(source.isActive(key));
        const DaemonSpectrumSource::InputQueueDiagnostics queue =
            source.inputQueueDiagnostics(key);
        QVERIFY(queue.active);
        QVERIFY(!queue.configurationPending);
        QCOMPARE(queue.generation, result.toGeneration);
        // The old-center frame is gone, so nothing can be configured from it.
        QVERIFY(!source.takeLatest(key).has_value());

        // 798 more samples fill the window again (226 + 798 = 1024). A
        // restarted engine would hold only these 798 and need 1025.
        const int framesBefore = frames.count();
        const quint64 handoffs = source.completedInputHandoffs(key);
        source.submitIq(0, syntheticIq(798, 0.25));
        QTRY_VERIFY(source.completedInputHandoffs(key) > handoffs);
        // One more sample runs the transform: 799 samples are far short of
        // the 1025 a restarted engine would need.
        source.submitIq(0, syntheticIq(1, 0.25));
        QTRY_VERIFY2(frames.count() > framesBefore,
                     "the relabeled source lost its input history");
        QCOMPARE(source.engineMinimumGapSkips(key), quint64(0));
        const auto retuned = source.takeLatest(key);
        QVERIFY(retuned.has_value());
        QCOMPARE(retuned->centreHz, 10100000.0);
        QCOMPARE(retuned->generation, result.toGeneration);
        QCOMPARE(retuned->sampleRateHz, 48000.0);
        QCOMPARE(retuned->binsLinear.size(), 1024);
        QVERIFY(retuned->producedAtNs > oldFrame->producedAtNs);
        QCOMPARE(source.droppedInputFrames(key), droppedBefore);

        // The frame is what the local display would show: mostly the new
        // tone, with the overlap from before the move still in the window.
        const int newPeak = dominantBin(retuned->binsLinear);
        QVERIFY(newPeak >= 0);
        QVERIFY(newPeak != oldPeak);
        QVERIFY2(retuned->binsLinear.at(oldPeak)
                     > retuned->binsLinear.at(newPeak) * 1.0e-4f,
                 "the relabeled source dropped the overlap from before the move");
    }

    // R-DISP-RETUNE: the relabel is the display's choice alone. A caller
    // that does not ask for it (the auto-AGC noise floor source, level
    // calibration) gets what it had before: a center change restarts the
    // source and empties the engine's input history, so the first frame
    // under the new center holds no sample from before the move.
    void centreRetuneResetsSameSizeRateInputHistory()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        const auto firstConfig = sourceConfig(1024, 7100000.0, 48000.0);
        QVERIFY(source.activate(key, firstConfig));
        QTRY_VERIFY(source.isActive(key));

        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);
        source.submitIq(0, syntheticIq(1026, 0.125));
        QTRY_VERIFY(frames.count() >= 1);
        const auto oldFrame = source.takeLatest(key);
        QVERIFY(oldFrame.has_value());
        const int oldPeak = dominantBin(oldFrame->binsLinear);
        QVERIFY(oldPeak >= 0);

        // Same FFT size and rate intentionally exercise the path where
        // setFftSize()/setSampleRate alone would retain FFTEngine overlap.
        DaemonSpectrumSourceUpdate result;
        result.relabeled = true;
        QVERIFY(source.update(key, sourceConfig(1024, 10100000.0, 48000.0),
                              DaemonSpectrumCenterMove::Restart, &result));
        QVERIFY(!result.relabeled);
        QCOMPARE(result.fromGeneration, oldFrame->generation);
        QVERIFY(result.toGeneration > result.fromGeneration);
        QTRY_VERIFY(source.isActive(key));

        // The engine held 226 samples of the old tone. Had it kept them, 798
        // more would fill its window and the next would run a transform. A
        // restarted engine holds nothing and needs 1025, so 998 make no
        // frame. The wait puts them clear of the 5 ms in which the engine
        // refuses a second transform, so a kept history would show.
        const int framesBefore = frames.count();
        QTest::qWait(10);
        const quint64 handoffs = source.completedInputHandoffs(key);
        source.submitIq(0, syntheticIq(998, 0.25));
        QTRY_VERIFY(source.completedInputHandoffs(key) > handoffs);
        QCoreApplication::processEvents();
        QVERIFY2(!source.takeLatest(key).has_value(),
                 "the restarted source kept input from before the retune");
        QCOMPARE(frames.count(), framesBefore);

        source.submitIq(0, syntheticIq(1026, 0.25));
        QTRY_VERIFY(frames.count() > framesBefore);
        const auto retuned = source.takeLatest(key);
        QVERIFY(retuned.has_value());
        QCOMPARE(retuned->centreHz, 10100000.0);
        QVERIFY(retuned->generation > oldFrame->generation);

        const int newPeak = dominantBin(retuned->binsLinear);
        QVERIFY(newPeak >= 0);
        QVERIFY(newPeak != oldPeak);
        QVERIFY2(retuned->binsLinear.at(oldPeak)
                     < retuned->binsLinear.at(newPeak) * 0.01f,
                 "the retuned generation retained energy from the old tone");
    }

    void anyOtherUpdateStillRestartsTheSource_data()
    {
        QTest::addColumn<QString>("change");
        QTest::newRow("sample rate") << QStringLiteral("sampleRate");
        QTest::newRow("FFT size") << QStringLiteral("fftSize");
        QTest::newRow("window") << QStringLiteral("window");
        QTest::newRow("decimation") << QStringLiteral("decimation");
        QTest::newRow("sample rate and center") << QStringLiteral("sampleRateAndCenter");
        // One row for each field DaemonSpectrumSource::onlyCenterDiffers
        // reads: a move of the center that comes with any of them is not a
        // relabel. Dropping a field from that function fails its row here.
        QTest::newRow("frame rate and center") << QStringLiteral("frameRateAndCenter");
        QTest::newRow("FFT size and center") << QStringLiteral("fftSizeAndCenter");
        QTest::newRow("window and center") << QStringLiteral("windowAndCenter");
        QTest::newRow("bin target and center") << QStringLiteral("binTargetAndCenter");
        QTest::newRow("thread count and center") << QStringLiteral("threadCountAndCenter");
        QTest::newRow("queue capacity and center")
            << QStringLiteral("queueCapacityAndCenter");
        QTest::newRow("transforms follow frame rate and center")
            << QStringLiteral("transformsFollowAndCenter");
        QTest::newRow("decimation and center") << QStringLiteral("decimationAndCenter");
    }

    // R-DISP-RETUNE: only the center is a label. Whatever changes what a
    // bin holds restarts the source as before: the first frame after it is
    // made of new input alone.
    void anyOtherUpdateStillRestartsTheSource()
    {
        QFETCH(QString, change);
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(source.activate(key, sourceConfig(1024, 7100000.0, 48000.0)));
        QTRY_VERIFY(source.isActive(key));
        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);
        source.submitIq(0, syntheticIq(1026, 0.125));
        QTRY_VERIFY(frames.count() >= 1);
        const auto oldFrame = source.takeLatest(key);
        QVERIFY(oldFrame.has_value());

        DaemonSpectrumSourceConfig next = sourceConfig(1024, 7100000.0, 48000.0);
        int feed = 1026;
        // A new tone that sits exactly on a bin of the restarted engine.
        double tone = 0.25;
        if (change.endsWith(QLatin1String("AndCenter"))) {
            next.centreHz = 10100000.0;
        }
        if (change == QLatin1String("sampleRate")
            || change == QLatin1String("sampleRateAndCenter")) {
            next.sampleRateHz = 96000.0;
        } else if (change == QLatin1String("frameRateAndCenter")) {
            next.fft.fps = 30;
        } else if (change == QLatin1String("binTargetAndCenter")) {
            // The width of a bin as it is, so the engine keeps its size.
            next.fft.hzPerBinTarget = 48000.0 / 1024.0;
        } else if (change == QLatin1String("threadCountAndCenter")) {
            next.fft.threadCount += 1;
        } else if (change == QLatin1String("queueCapacityAndCenter")) {
            next.maxPendingIqFloats = 16384;
        } else if (change == QLatin1String("transformsFollowAndCenter")) {
            next.transformsFollowFrameRate = true;
        } else if (change == QLatin1String("fftSize")
                   || change == QLatin1String("fftSizeAndCenter")) {
            next.fft.fftSize = 2048;
            feed = 2050;
        } else if (change == QLatin1String("window")
                   || change == QLatin1String("windowAndCenter")) {
            next.fft.windowType = static_cast<int>(WindowFunction::BlackmanHarris4);
        } else {
            next.decimation = 2;
            feed = 2052;
            // Every second sample reaches the FFT: 0.375 cycles a sample
            // there, clear of both the band edge and the old tone.
            tone = 0.1875;
        }
        DaemonSpectrumSourceUpdate result;
        result.relabeled = true;
        QVERIFY(source.update(key, next, DaemonSpectrumCenterMove::Relabel, &result));
        QVERIFY(!result.relabeled);
        QCOMPARE(result.fromGeneration, oldFrame->generation);
        QVERIFY(result.toGeneration > result.fromGeneration);
        QTRY_VERIFY(source.isActive(key));

        const int framesBefore = frames.count();
        source.submitIq(0, syntheticIq(feed, tone));
        QTRY_VERIFY(frames.count() > framesBefore);
        const auto restarted = source.takeLatest(key);
        QVERIFY(restarted.has_value());
        QCOMPARE(restarted->generation, result.toGeneration);
        QCOMPARE(restarted->centreHz, next.centreHz);
        QCOMPARE(restarted->sampleRateHz, next.sampleRateHz);
        QCOMPARE(restarted->binsLinear.size(), next.fft.fftSize);

        // No sample of the old tone is in the window: everything away from
        // the new tone is far below it. One kept overlap would show at
        // about four parts in a thousand of the peak.
        const int peak = dominantBin(restarted->binsLinear);
        QVERIFY(peak >= 0);
        constexpr int kMainLobeBins = 8;
        float elsewhere = 0.0f;
        for (int bin = 0; bin < restarted->binsLinear.size(); ++bin) {
            if (std::abs(bin - peak) > kMainLobeBins) {
                elsewhere = std::max(elsewhere, restarted->binsLinear.at(bin));
            }
        }
        QVERIFY2(elsewhere < restarted->binsLinear.at(peak) * 1.0e-4f,
                 "the restarted source retained energy from the old tone");
    }

    void stopAndRecreateDropsOldFrameAndGetsFreshGeneration()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{1, FftTier::Fine};
        const auto config = sourceConfig(1024, 3500000.0, 48000.0);
        QVERIFY(source.activate(key, config));
        QTRY_VERIFY(source.isActive(key));
        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);
        source.submitIq(1, syntheticIq(1026, 0.125));
        QTRY_VERIFY(frames.count() >= 1);
        const auto first = source.takeLatest(key);
        QVERIFY(first.has_value());

        source.deactivate(key);
        QVERIFY(!source.isActive(key));
        QVERIFY(!source.takeLatest(key).has_value());

        QVERIFY(source.activate(key, config));
        QTRY_VERIFY(source.isActive(key));
        source.submitIq(1, syntheticIq(1026, 0.125));
        QTRY_VERIFY(frames.count() >= 2);
        const auto recreated = source.takeLatest(key);
        QVERIFY(recreated.has_value());
        QVERIFY(recreated->generation > first->generation);
    }

    // Architecture design section 9.4: latest value wins at the producer.
    // Ten frames published while the owning thread cannot run its event
    // loop leave exactly one queued notification and one latest frame.
    void framesProducedWhileOwnerBlockedCoalesceToLatest()
    {
        // fps 1 makes the FFT advance a whole buffer, so each packet below
        // completes exactly one frame of its own tone with no overlap.
        auto config = sourceConfig(1024, 7100000.0, 48000.0);
        config.fft.fps = 1;
        const MediaSourceKey key{0, FftTier::Wide};
        constexpr int kFrames = 10;
        const auto tone = [](int frame) { return 0.03125 * (frame + 1); };

        DaemonSpectrumSource reference;
        QVERIFY(reference.activate(key, config));
        QTRY_VERIFY(reference.isActive(key));
        QSignalSpy referenceFrames(&reference, &DaemonSpectrumSource::frameAvailable);
        reference.submitIq(0, syntheticIq(1025, tone(kFrames - 1)));
        QTRY_VERIFY(referenceFrames.count() >= 1);
        const auto expected = reference.takeLatest(key);
        QVERIFY(expected.has_value());
        const int newestPeak = dominantBin(expected->binsLinear);
        QVERIFY(newestPeak >= 0);

        DaemonSpectrumSource source;
        QVERIFY(source.activate(key, config));
        QTRY_VERIFY(source.isActive(key));
        QVERIFY(source.setEngineFrameGapClockForTest(key, frameGapAlwaysPassedClock()));
        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);

        // From here the test thread runs no events until all ten frames exist.
        for (int frame = 0; frame < kFrames; ++frame) {
            const quint64 before = source.completedInputHandoffs(key);
            // The first packet also fills the empty buffer's leading sample.
            source.submitIq(0, syntheticIq(frame == 0 ? 1025 : 1024, tone(frame)));
            QElapsedTimer waited;
            waited.start();
            while (source.completedInputHandoffs(key) == before) {
                QVERIFY2(waited.elapsed() < 5000, "engine thread did not take the packet");
                QThread::msleep(1);
            }
        }
        QCOMPARE(frames.count(), 0);
        // Every packet really made its own frame; the slot kept only the last.
        QCOMPARE(source.publishedFrames(key), quint64(kFrames));

        QCoreApplication::processEvents();
        QTest::qWait(50);
        QCOMPARE(frames.count(), 1);
        const auto latest = source.takeLatest(key);
        QVERIFY(latest.has_value());
        QCOMPARE(dominantBin(latest->binsLinear), newestPeak);
        // The frame taken says how many were replaced before it.
        QCOMPARE(latest->replacedBefore, quint32(kFrames - 1));
        QVERIFY(!source.takeLatest(key).has_value());
        QTest::qWait(20);
        QCOMPARE(frames.count(), 1);
    }

    // The slot holds one frame. A frame taken from it says how many frames
    // before it were replaced there with nobody having taken them.
    void takenFrameCountsTheFramesReplacedBeforeIt()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(source.activate(key, sourceConfig(1024, 7100000.0, 48000.0)));
        // The engine takes its configuration on its own thread; no I/Q is
        // fed, so every frame below comes from here. Each is published
        // once: a retried publish would itself replace a frame.
        const auto ready = [&source, &key] {
            const DaemonSpectrumSource::InputQueueDiagnostics queue =
                source.inputQueueDiagnostics(key);
            return queue.active && !queue.configurationPending;
        };
        QTRY_VERIFY(ready());
        QVERIFY(source.publishFrameForTest(key, 1'000));
        auto frame = source.takeLatest(key);
        QVERIFY(frame.has_value());
        QCOMPARE(frame->replacedBefore, quint32(0));

        // Three frames with nobody taking: the two older ones are replaced.
        QVERIFY(source.publishFrameForTest(key, 2'000));
        QVERIFY(source.publishFrameForTest(key, 3'000));
        QVERIFY(source.publishFrameForTest(key, 4'000));
        frame = source.takeLatest(key);
        QVERIFY(frame.has_value());
        QCOMPARE(frame->producedAtNs, qint64(4'000));
        QCOMPARE(frame->replacedBefore, quint32(2));

        // The count starts again with each frame taken.
        QVERIFY(source.publishFrameForTest(key, 5'000));
        frame = source.takeLatest(key);
        QVERIFY(frame.has_value());
        QCOMPARE(frame->replacedBefore, quint32(0));

        // Frames a retune discards were not lost to a slow taker: the frame
        // replaced before the move and the one the move discarded are both
        // left out of the next frame's count.
        QVERIFY(source.publishFrameForTest(key, 6'000));
        QVERIFY(source.publishFrameForTest(key, 7'000));
        DaemonSpectrumSourceUpdate result;
        QVERIFY(source.update(key, sourceConfig(1024, 10100000.0, 48000.0),
                              DaemonSpectrumCenterMove::Relabel, &result));
        QVERIFY(result.relabeled);
        QVERIFY(!source.takeLatest(key).has_value());
        QVERIFY(source.publishFrameForTest(key, 8'000));
        frame = source.takeLatest(key);
        QVERIFY(frame.has_value());
        QCOMPARE(frame->replacedBefore, quint32(0));
    }

    // Waterfall row times at the source: frames whose samples are evenly
    // spaced are stamped evenly however late the FFT published them, each
    // frame carries the spacing from the frame before it, and an input
    // reset (a MOX edge, a dropped packet) starts a new anchor.
    void framesAreStampedWithTheTimeOfTheirSamples()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(source.activate(key, sourceConfig(1024, 7100000.0, 48000.0)));
        const auto ready = [&source, &key] {
            const DaemonSpectrumSource::InputQueueDiagnostics queue =
                source.inputQueueDiagnostics(key);
            return queue.active && !queue.configurationPending;
        };
        QTRY_VERIFY(ready());

        // 1600 pairs at 48 kHz: a frame every 33.3 ms, published up to 8 ms
        // after its samples.
        constexpr qint64 kPairsPerFrame = 1600;
        constexpr qint64 kFramePeriodNs = 33'333'333;
        constexpr qint64 kBaseNs = 5'000'000'000;
        constexpr std::array<qint64, 8> kPublishDelayNs{
            0, 7'000'000, 2'000'000, 6'000'000, 1'000'000, 8'000'000, 0, 4'000'000};
        qint64 previousNs = 0;
        qint64 largestPublishGapErrorNs = 0;
        for (int index = 0; index < int(kPublishDelayNs.size()); ++index) {
            const qint64 publishedAtNs =
                kBaseNs + index * kFramePeriodNs + kPublishDelayNs[size_t(index)];
            const std::optional<qint64> stampNs = source.publishSampledFrameForTest(
                key, (index + 1) * kPairsPerFrame, publishedAtNs);
            QVERIFY(stampNs.has_value());
            QVERIFY(*stampNs <= publishedAtNs);
            const auto frame = source.takeLatest(key);
            QVERIFY(frame.has_value());
            QCOMPARE(frame->producedAtNs, *stampNs);
            if (index == 0) {
                QCOMPARE(*stampNs, publishedAtNs);
                QCOMPARE(frame->sourceFrameGapNs, qint64(0));
            } else {
                QCOMPARE(frame->sourceFrameGapNs, *stampNs - previousNs);
                // The sample spacing, but for the clock's creep toward late
                // publishes (at most 50 us a frame), which a frame published
                // at the earliest latency takes back.
                QVERIFY2(std::abs(frame->sourceFrameGapNs - kFramePeriodNs) <= 400'000,
                         qPrintable(QStringLiteral("frame %1 gap %2 ns")
                                        .arg(index).arg(frame->sourceFrameGapNs)));
                largestPublishGapErrorNs = std::max(largestPublishGapErrorNs,
                    std::abs(kPublishDelayNs[size_t(index)]
                             - kPublishDelayNs[size_t(index - 1)]));
            }
            previousNs = *stampNs;
        }
        // The publish times themselves were 8 ms uneven.
        QCOMPARE(largestPublishGapErrorNs, qint64(8'000'000));
        QCOMPARE(source.sampleClockReanchors(key), quint64(0));
        QCOMPARE(source.inputQueueOverflows(key), quint64(0));
        QCOMPARE(source.engineMinimumGapSkips(key), quint64(0));

        // After an input reset the samples are not continuous: the next
        // frame is stamped with its own publish time and has no spacing.
        const quint64 resets = source.inputHistoryResets(key);
        source.resetInputHistoryAll();
        QTRY_VERIFY(source.inputHistoryResets(key) > resets);
        const qint64 afterResetNs = kBaseNs + 20 * kFramePeriodNs + 3'000'000;
        const std::optional<qint64> resetStampNs = source.publishSampledFrameForTest(
            key, 9 * kPairsPerFrame, afterResetNs);
        QVERIFY(resetStampNs.has_value());
        QCOMPARE(*resetStampNs, afterResetNs);
        const auto afterReset = source.takeLatest(key);
        QVERIFY(afterReset.has_value());
        QCOMPARE(afterReset->sourceFrameGapNs, qint64(0));
        QCOMPARE(source.sampleClockReanchors(key), quint64(0));
    }

    void ingressIsBoundedAndReportsDroppedWholeFrames()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        auto config = sourceConfig(1024, 7100000.0, 48000.0);
        config.maxPendingIqFloats = 2048;
        QVERIFY(source.activate(key, config));
        QTRY_VERIFY(source.isActive(key));

        source.submitIq(0, syntheticIq(1025, 0.125));
        source.submitIq(0, syntheticIq(1025, 0.125));
        QTRY_VERIFY(source.droppedInputFrames(key) > 0);
    }

    void validNewPacketSurvivesPendingOverflow()
    {
        const MediaSourceKey key{0, FftTier::Wide};
        auto config = sourceConfig(1024, 7100000.0, 48000.0);
        config.maxPendingIqFloats = 4096; // Core's FFT-size * 4 budget.

        DaemonSpectrumSource reference;
        QVERIFY(reference.activate(key, config));
        QTRY_VERIFY(reference.isActive(key));
        QSignalSpy referenceFrames(&reference, &DaemonSpectrumSource::frameAvailable);
        reference.submitIq(0, syntheticIq(1026, 0.25));
        QTRY_VERIFY(referenceFrames.count() > 0);
        const auto expected = reference.takeLatest(key);
        QVERIFY(expected.has_value());

        DaemonSpectrumSource source;
        QVERIFY(source.activate(key, config));
        QTRY_VERIFY(source.isActive(key));
        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);
        // A partial old-tone history has already reached the FFT ring. The
        // pending overflow must reset that history before the new packet.
        source.submitIq(0, syntheticIq(511, 0.125));
        QTRY_COMPARE(source.completedInputHandoffs(key), quint64(1));
        QCOMPARE(frames.count(), 0);
        NereusSDR::FFTEngine* engine = source.m_pool->engineForSource(key, config.fft);
        QVERIFY(engine);
        auto entered = std::make_shared<QSemaphore>();
        auto release = std::make_shared<QSemaphore>();
        bool releaseNeeded = true;
        const auto unblock = qScopeGuard([release, &releaseNeeded] {
            if (releaseNeeded) { release->release(); }
        });
        QVERIFY(QMetaObject::invokeMethod(engine, [entered, release] {
            entered->release();
            release->acquire();
        }, Qt::QueuedConnection));
        QVERIFY(entered->tryAcquire(1, 5000));

        // Both packets are individually valid. With the worker paused, their
        // combined 4,104 floats exceed the 4,096-float pending budget by 8.
        // The newest whole packet must replace the old pending data after a
        // gap, rather than both packets disappearing.
        source.submitIq(0, syntheticIq(1026, 0.125));
        source.submitIq(0, syntheticIq(1026, 0.25));
        QCOMPARE(source.droppedInputFrames(key), quint64(1));
        QCOMPARE(source.inputQueueOverflows(key), quint64(1));
        const auto blocked = source.inputQueueDiagnostics(key);
        QCOMPARE(blocked.maxPendingIqFloats, 4096);
        QCOMPARE(blocked.pendingIqFloats, 2052);
        QVERIFY(blocked.drainQueued);

        releaseNeeded = false;
        release->release();
        QTRY_VERIFY(source.completedInputHandoffs(key) > 1);
        QTRY_VERIFY(frames.count() > 0);
        const auto actual = source.takeLatest(key);
        QVERIFY(actual.has_value());
        QCOMPARE(dominantBin(actual->binsLinear), dominantBin(expected->binsLinear));
        QCOMPARE(actual->binsLinear, expected->binsLinear);
    }

    void overflowCreatesInputHistoryDiscontinuity()
    {
        DaemonSpectrumSource source;
        const MediaSourceKey key{0, FftTier::Wide};
        auto config = sourceConfig(1024, 7100000.0, 48000.0);
        // The rejected middle packet is one float over this explicit bound.
        // The first and suffix packets both fit, so a source that only counts
        // overflow would concatenate their unrelated tones into one history.
        config.maxPendingIqFloats = 8192;
        QVERIFY(source.activate(key, config));
        QTRY_VERIFY(source.isActive(key));

        // Obtain the old-tone position from an independent, ordinary FFT
        // rather than depending on a bin-layout constant in this test.
        DaemonSpectrumSource reference;
        QVERIFY(reference.activate(key, config));
        QTRY_VERIFY(reference.isActive(key));
        QSignalSpy referenceFrames(&reference, &DaemonSpectrumSource::frameAvailable);
        reference.submitIq(0, syntheticIq(1026, 0.125));
        QTRY_VERIFY(referenceFrames.count() >= 1);
        const auto oldFrame = reference.takeLatest(key);
        QVERIFY(oldFrame.has_value());
        const int oldPeak = dominantBin(oldFrame->binsLinear);
        QVERIFY(oldPeak >= 0);

        QSignalSpy frames(&source, &DaemonSpectrumSource::frameAvailable);
        // A partial pre-gap prefix has entered FFTEngine's ring but cannot
        // publish an FFT. Wait for its completed source handoff rather than
        // sleeping; the first emitted frame below must be the post-gap tone.
        const quint64 handoffs = source.completedInputHandoffs(key);
        source.submitIq(0, syntheticIq(511, 0.125));
        QTRY_VERIFY(source.completedInputHandoffs(key) > handoffs);
        source.submitIq(0, syntheticIq(4097, 0.0625)); // 8194 floats: rejected
        QTRY_VERIFY(source.droppedInputFrames(key) >= 1);
        source.submitIq(0, syntheticIq(1026, 0.25));
        QTRY_VERIFY(frames.count() >= 1);
        const auto postGap = source.takeLatest(key);
        QVERIFY(postGap.has_value());
        const int newPeak = dominantBin(postGap->binsLinear);
        QVERIFY(newPeak >= 0);
        QVERIFY2(postGap->binsLinear.at(oldPeak)
                     < postGap->binsLinear.at(newPeak) * 0.01f,
                 "post-gap FFT retained the dropped packet's preceding tone");
    }

    // The per-bin dBm conversion DaemonAgcSource ran on the main thread now
    // runs in DaemonSpectrumSource; every value, and every rejection, must
    // be the same bits.
    void binsDbmMatchesTheMainThreadConversionBitForBit()
    {
        QVector<float> edges{0.0f,
                             std::numeric_limits<float>::denorm_min(),
                             1.0e-21f,
                             std::nextafter(1.0e-20f, 0.0f),
                             1.0e-20f,
                             std::nextafter(1.0e-20f, 1.0f),
                             1.0e-12f,
                             0.5f,
                             1.0f,
                             3.0f,
                             1.0e10f,
                             std::numeric_limits<float>::max(),
                             -1.0f};
        std::mt19937 rng(20260930u);
        std::uniform_real_distribution<float> exponent(-24.0f, 12.0f);
        QVector<float> random;
        for (int i = 0; i < 4096; ++i) {
            random.append(std::pow(10.0f, exponent(rng)));
        }
        const double offsets[] = {0.0, -3.0103, 47.95, -174.2, 1.0e300};
        for (const QVector<float>* bins : {&edges, &random}) {
            for (const double offset : offsets) {
                QVector<float> expected;
                QVector<float> actual;
                const bool expectedOk = mainThreadAgcDbm(*bins, offset, expected);
                const bool actualOk =
                    DaemonSpectrumSource::binsLinearToDbm(*bins, offset, actual);
                QCOMPARE(actualOk, expectedOk);
                if (expectedOk) {
                    QVERIFY(bitIdentical(actual, expected));
                } else {
                    QVERIFY(actual.isEmpty());
                }
            }
        }
        // A non-finite power rejects the frame, as before.
        for (const float bad : {std::numeric_limits<float>::quiet_NaN(),
                                std::numeric_limits<float>::infinity()}) {
            QVector<float> bins = random;
            bins[17] = bad;
            QVector<float> out;
            QVERIFY(!DaemonSpectrumSource::binsLinearToDbm(bins, 0.0, out));
            QVERIFY(out.isEmpty());
        }
    }

    // Frames from the engine thread: the source that computes dBm carries
    // the same bits the main thread would have made, its linear bins equal
    // those of a source that does not, and a noise-floor tracker fed from
    // either path reads the same value.
    void engineThreadDbmLeavesSpectrumAndAgcValuesUnchanged()
    {
        DaemonSpectrumSource plain;
        DaemonSpectrumSource agc;
        agc.setComputesBinsDbm(true);
        QVERIFY(!plain.computesBinsDbm());
        const MediaSourceKey key{0, FftTier::Wide};
        QVERIFY(plain.activate(key, sourceConfig(1024, 7100000.0, 48000.0)));
        QVERIFY(agc.activate(key, sourceConfig(1024, 7100000.0, 48000.0)));
        QTRY_VERIFY(plain.isActive(key));
        QTRY_VERIFY(agc.isActive(key));
        // Each round feeds one block and waits for its frame, so no block
        // may land inside the 5 ms minimum frame gap after the round before.
        QVERIFY(plain.setEngineFrameGapClockForTest(key, frameGapAlwaysPassedClock()));
        QVERIFY(agc.setEngineFrameGapClockForTest(key, frameGapAlwaysPassedClock()));

        NoiseFloorTracker reference;
        NoiseFloorTracker moved;
        for (int round = 0; round < 3; ++round) {
            QSignalSpy plainFrames(&plain, &DaemonSpectrumSource::frameAvailable);
            QSignalSpy agcFrames(&agc, &DaemonSpectrumSource::frameAvailable);
            const QVector<float> iq = syntheticIq(1026, 0.125 / (round + 1));
            plain.submitIq(0, iq);
            agc.submitIq(0, iq);
            QTRY_VERIFY(plainFrames.count() >= 1);
            QTRY_VERIFY(agcFrames.count() >= 1);
            const auto plainFrame = plain.takeLatest(key);
            const auto agcFrame = agc.takeLatest(key);
            QVERIFY(plainFrame.has_value());
            QVERIFY(agcFrame.has_value());

            // Spectrum: the linear bins and offset are untouched.
            QVERIFY(bitIdentical(agcFrame->binsLinear, plainFrame->binsLinear));
            QCOMPARE(agcFrame->dbmOffset, plainFrame->dbmOffset);
            QVERIFY(plainFrame->binsDbm.isEmpty());
            QVERIFY(!plainFrame->binsDbmValid);

            // AGC: the engine thread's dBm is the main thread's, bit for bit.
            QVector<float> expected;
            QVERIFY(mainThreadAgcDbm(agcFrame->binsLinear, agcFrame->dbmOffset,
                                     expected));
            QVERIFY(agcFrame->binsDbmValid);
            QVERIFY(bitIdentical(agcFrame->binsDbm, expected));

            reference.feed(expected, 33.0f);
            moved.feed(agcFrame->binsDbm, 33.0f);
            const float referenceFloor = reference.noiseFloor();
            const float movedFloor = moved.noiseFloor();
            QVERIFY(std::memcmp(&referenceFloor, &movedFloor, sizeof(float)) == 0);
            QCOMPARE(moved.isGood(), reference.isGood());
        }
        QCOMPARE(plain.engineMinimumGapSkips(key), quint64(0));
        QCOMPARE(agc.engineMinimumGapSkips(key), quint64(0));
    }
};

QTEST_MAIN(TstRemoteFftProduction)
#include "tst_remote_fft_production.moc"
