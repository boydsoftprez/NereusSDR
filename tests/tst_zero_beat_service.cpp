// no-port-check: test-only. Thetis file names appear only in source-cite
// comments that document which upstream line each assertion verifies.
// No Thetis logic is ported here; this file is NereusSDR-original.
//
// =================================================================
// ZeroBeatService: btnZeroBeat_Click (console.cs:36095-36182
// [v2.10.3.15]) on a RadioModel slice, with a fake capture host.
//
// The fake stream runs at 48 kHz, so the capture is 16384 points and one
// bin is 2.93 Hz. Its centre is 10 kHz below the dial, so every frame
// exercises the filter-origin bin. A carrier is one bin of 1.0 on a floor
// of 1e-6.
// =================================================================

#include <QtTest/QtTest>

#include "FakeZeroBeatHost.h"
#include "core/AppSettings.h"
#include "core/SliceOwnership.h"
#include "core/ZeroBeatService.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

#include <cmath>
#include <functional>
#include <optional>

using namespace NereusSDR;
using namespace NereusSDR::ZeroBeatTest;

class TestZeroBeatService : public QObject {
    Q_OBJECT

private:
    // One slice on stream 0 at `dialHz` in `mode` with filter lo..hi.
    SliceModel* openSlice(RadioModel& model, double dialHz, DSPMode mode, int lo, int hi)
    {
        const int id = model.addSlice(QStringLiteral("pan-0"));
        SliceModel* s = model.sliceById(id);
        if (s == nullptr) {
            return nullptr;
        }
        s->setStreamIndex(0);
        s->setDspMode(mode);
        s->setFilter(lo, hi);
        s->setFrequency(dialHz);
        return s;
    }

private slots:
    void init()
    {
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("CWPitch"), QStringLiteral("600"));
    }
    void cleanup() { AppSettings::instance().clear(); }

    // The smallest display size with bins of at most 3 Hz.
    void captureFftSize_data()
    {
        QTest::addColumn<double>("rate");
        QTest::addColumn<int>("size");
        QTest::newRow("48k") << 48000.0 << 16384;
        QTest::newRow("96k") << 96000.0 << 32768;
        QTest::newRow("192k") << 192000.0 << 65536;
        QTest::newRow("384k") << 384000.0 << 131072;
        QTest::newRow("768k") << 768000.0 << 262144;
        QTest::newRow("1536k capped") << 1536000.0 << 262144;
    }
    void captureFftSize()
    {
        QFETCH(double, rate);
        QFETCH(int, size);
        QCOMPARE(ZeroBeatService::captureFftSize(rate), size);
    }

    // Window fill, kAverageFrames - 1 more frame periods, plus Thetis's
    // (uint)((1000 / (float)_display_fps) * 10) (console.cs:36232).
    void captureTimeout()
    {
        QCOMPARE(ZeroBeatService::kAverageFrames, 4);
        // 65536 / 192000 s = 341.33 ms, rounded up; 3 * 1000/6 = 500;
        // 1000/6*10 = 1666.67 -> 1666.
        QCOMPARE(ZeroBeatService::captureTimeoutMs(65536, 192000.0, 6), 342 + 500 + 1666);
        // 60 fps: 3 * 16.67 = 50; 166.67 -> 166.
        QCOMPARE(ZeroBeatService::captureTimeoutMs(16384, 48000.0, 60), 342 + 50 + 166);
    }

    // Two frames per window, rounded up, within FFTEngine's 1 to 60.
    void captureFps()
    {
        QCOMPARE(ZeroBeatService::kFramesPerWindow, 2);
        // 48000 / 16384 = 2.93 windows a second -> 5.86 -> 6.
        QCOMPARE(ZeroBeatService::captureFps(16384, 48000.0), 6);
        QCOMPARE(ZeroBeatService::captureFps(65536, 192000.0), 6);
        // 1536000 / 262144 = 5.86 -> 11.72 -> 12.
        QCOMPARE(ZeroBeatService::captureFps(262144, 1536000.0), 12);
        QCOMPARE(ZeroBeatService::captureFps(4096, 1536000.0), 60);
        QCOMPARE(ZeroBeatService::captureFps(0, 48000.0), 1);
        QCOMPARE(ZeroBeatService::captureFps(16384, 0.0), 1);
    }

    void refusals()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        QCOMPARE(service.request(-1), QStringLiteral("Open a slice before zero beat."));
        QCOMPARE(service.request(5), QStringLiteral("The slice to zero beat is not open."));

        SliceModel* s = openSlice(model, 14200000.0, DSPMode::USB, 100, 3000);
        QVERIFY(s != nullptr);
        // if (!PowerOn) return;  (console.cs:36097)
        fake.live = false;
        QCOMPARE(service.request(-1),
                 QStringLiteral("The radio is not on, so zero beat did nothing."));
        fake.live = true;
        fake.rateHz = 0.0;
        QCOMPARE(service.request(-1),
                 QStringLiteral("The slice has no receiver stream, so zero beat did nothing."));
        fake.rateHz = kRate;
        fake.canBegin = false;
        QCOMPARE(service.request(-1),
                 QStringLiteral("The slice's spectrum could not be opened, so zero beat did nothing."));
        QVERIFY(!service.busy());
        QCOMPARE(fake.begins, 1);
        QCOMPARE(s->frequency(), 14200000.0);
    }

    void busyWhileWaiting()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        QVERIFY(openSlice(model, 14200000.0, DSPMode::USB, 100, 3000) != nullptr);
        QCOMPARE(service.request(-1), QString());
        QVERIFY(service.busy());
        QCOMPARE(fake.stream, 0);
        QCOMPARE(fake.fftSize, kFft);
        QCOMPARE(fake.fps, 6);
        QCOMPARE(service.request(-1), QStringLiteral("A zero beat is already running."));
        QCOMPARE(fake.begins, 1);
    }

    // USB: the peak goes to the CW pitch (console.cs:36110-36124).
    void usb_movesDialSoPeakIsAtPitch()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 14200000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::USB, 100, 3000);
        QVERIFY(s != nullptr);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(s->sliceIndex()), QString());
        fake.send(frameWithCarrier(dial - kCentreBelowDialHz, dial + 1000.0));

        QCOMPARE(finished.count(), 1);
        const QList<QVariant> args = finished.takeFirst();
        QCOMPARE(args.at(0).toInt(), s->sliceIndex());
        QVERIFY(args.at(1).toBool());
        QVERIFY2(std::abs(args.at(2).toInt() - 400) <= kToleranceHz,
                 qPrintable(QString::number(args.at(2).toInt())));
        QCOMPARE(s->frequency(), dial + args.at(2).toInt());
        QVERIFY(!s->ritEnabled());
        QVERIFY(!service.busy());
        QCOMPARE(fake.ends, 1);
    }

    // CWU: the receiver sits one pitch below the dial (cwShiftHz), so
    // after zero beat the dial is on the carrier.
    void cwu_putsDialOnCarrier()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7030000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::CWU, 350, 850);
        QVERIFY(s != nullptr);
        QCOMPARE(service.request(-1), QString());
        fake.send(frameWithCarrier(dial - kCentreBelowDialHz, dial + 200.0));
        QVERIFY2(std::abs(s->frequency() - (dial + 200.0)) <= kToleranceHz,
                 qPrintable(QString::number(s->frequency(), 'f', 1)));
    }

    // AM/SAM/FM: delta_hz = peak_hz (console.cs:36167-36171).
    void am_putsDialOnCarrier()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        QCOMPARE(service.request(-1), QString());
        fake.send(frameWithCarrier(dial - kCentreBelowDialHz, dial - 130.0));
        QVERIFY2(std::abs(s->frequency() - (dial - 130.0)) <= kToleranceHz,
                 qPrintable(QString::number(s->frequency(), 'f', 1)));
    }

    // zero_beat_rit: udRIT += delta_hz; chkRIT.Checked = true
    // (console.cs:36174-36178). The dial stays.
    void zeroBeatRit_movesRit()
    {
        AppSettings::instance().setValue(QLatin1String(ZeroBeatService::kZeroBeatRitKey),
                                         QStringLiteral("True"));
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        s->setRitHz(50);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        fake.send(frameWithCarrier(dial - kCentreBelowDialHz, dial + 300.0));
        QCOMPARE(finished.count(), 1);
        const int delta = finished.first().at(2).toInt();
        QVERIFY2(std::abs(delta - 300) <= kToleranceHz, qPrintable(QString::number(delta)));
        QCOMPARE(s->frequency(), dial);
        QVERIFY(s->ritEnabled());
        QCOMPARE(s->ritHz(), delta);
        s->setRitHz(50);
        QCOMPARE(service.request(-1), QString());
        fake.send(frameWithCarrier(dial - kCentreBelowDialHz, dial + 300.0));
        QCOMPARE(s->ritHz(), 50 + finished.last().at(2).toInt());
        QVERIFY(std::abs(s->ritHz() - 300) <= kToleranceHz);
    }

    void deliberateRetuneCancelsCapture()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s);
        QSignalSpy done(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        const auto frame = frameWithCarrier(dial - kCentreBelowDialHz, dial + 300.0);
        fake.sendOne(frame);
        s->setFrequency(dial + 200);
        fake.sendOne(frame);
        QCOMPARE(done.count(), 1);
        QVERIFY(!done.first().at(1).toBool());
        QCOMPARE(s->frequency(), dial + 200);
    }

    void captureBelongsToOriginalController_data()
    {
        QTest::addColumn<bool>("useRit");
        QTest::addColumn<bool>("returnControl");
        QTest::addColumn<bool>("otherSlice");
        QTest::newRow("dial transferred") << false << false << false;
        QTest::newRow("dial transferred and returned") << false << true << false;
        QTest::newRow("RIT transferred") << true << false << false;
        QTest::newRow("RIT transferred and returned") << true << true << false;
        QTest::newRow("unrelated transfer") << false << false << true;
    }

    void captureBelongsToOriginalController()
    {
        QFETCH(bool, useRit);
        QFETCH(bool, returnControl);
        QFETCH(bool, otherSlice);
        AppSettings::instance().setValue(QLatin1String(ZeroBeatService::kZeroBeatRitKey),
                                         useRit ? QStringLiteral("True") : QStringLiteral("False"));
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        constexpr double kDial = 7100000.0;
        SliceModel* slice = openSlice(model, kDial, DSPMode::AM, -5000, 5000);
        QVERIFY(slice);
        const int target = slice->sliceIndex();
        const int transferred = otherSlice ? model.addSlice(QStringLiteral("pan-0")) : target;
        SliceOwnership* ownership = model.sliceOwnership();
        QVERIFY(ownership->isLive(transferred));
        ownership->setOwner(target, QByteArrayLiteral("A"));
        if (otherSlice) {
            QVERIFY(transferred != target);
            ownership->setOwner(transferred, QByteArrayLiteral("A"));
        }
        const quint64 revision = ownership->controlRevision(transferred);
        const int ritHz = slice->ritHz();
        QSignalSpy done(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(target), QString());
        const ZeroBeatFrame frame = frameWithCarrier(kDial - kCentreBelowDialHz, kDial + 300.0);
        for (int i = 1; i < ZeroBeatService::kAverageFrames; ++i) {
            fake.sendOne(frame);
        }
        QCOMPARE(done.count(), 0);
        ownership->setOwner(transferred, QByteArrayLiteral("B"));
        if (returnControl) {
            ownership->setOwner(transferred, QByteArrayLiteral("A"));
        }
        QCOMPARE(ownership->controlRevision(transferred), revision + (returnControl ? 2 : 1));
        fake.sendOne(frame);
        QCOMPARE(done.count(), 1);
        QCOMPARE(done.first().at(0).toInt(), target);
        QCOMPARE(done.first().at(1).toBool(), otherSlice);
        const int delta = done.first().at(2).toInt();
        if (otherSlice) {
            QVERIFY(std::abs(delta - 300) <= kToleranceHz);
        } else {
            QCOMPARE(delta, 0);
        }
        QCOMPARE(slice->frequency(), kDial + delta);
        QVERIFY(!slice->ritEnabled());
        QCOMPARE(slice->ritHz(), ritHz);
        QCOMPARE(fake.ends, 1);
        QVERIFY(!service.busy());
    }

    // VFOAFreq's setter returns on a locked VFO A (console.cs:18333);
    // SliceModel::setFrequency does the same.
    void lockedSlice_dialStays()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        s->setLocked(true);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        fake.send(frameWithCarrier(dial - kCentreBelowDialHz, dial + 300.0));
        QCOMPARE(finished.count(), 1);
        QVERIFY(finished.first().at(1).toBool());
        QCOMPARE(s->frequency(), dial);
    }

    // The passband runs off the frame: findPeakHz fails, nothing moves
    // (return; // find peak croaked - bail, console.cs:36102).
    void passbandOffFrame_nothingMoves()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 14200000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::USB, 100, 3000);
        QVERIFY(s != nullptr);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        // The frame covers +-24 kHz around a centre 100 kHz away.
        fake.send(frameWithCarrier(dial - 100000.0, dial + 1000.0));
        QCOMPARE(finished.count(), 1);
        QVERIFY(!finished.first().at(1).toBool());
        QCOMPARE(s->frequency(), dial);
        QVERIFY(!service.busy());
    }

    // An unusable frame is skipped; the next one is used.
    void emptyFrame_waitsForNext()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        fake.send(ZeroBeatFrame{});
        QCOMPARE(finished.count(), 0);
        QVERIFY(service.busy());
        fake.send(frameWithCarrier(dial - kCentreBelowDialHz, dial + 100.0));
        QCOMPARE(finished.count(), 1);
        QVERIFY(finished.first().at(1).toBool());
    }

    // No frame within the timeout: if (flag == 0) return -1;
    // (console.cs:36234). Nothing moves.
    void noFrame_timesOut()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        // 342 + 500 + 1666 ms at 48 kHz and 6 fps.
        QVERIFY(finished.wait(5000));
        QVERIFY(!finished.first().at(1).toBool());
        QCOMPARE(s->frequency(), dial);
        QCOMPARE(fake.ends, 1);
        QVERIFY(!service.busy());
    }

    // A host that delivers inside beginCapture: one finished(), and no
    // timeout left running behind it.
    void frameDuringBegin_finishesOnce()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        fake.frameOnBegin = frameWithCarrier(dial - kCentreBelowDialHz, dial + 100.0);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        QCOMPARE(finished.count(), 1);
        QVERIFY(!service.busy());
        QTest::qWait(3500);  // past the timeout a stale timer would fire at
        QCOMPARE(finished.count(), 1);
    }

    // A frame with a noise bin above the carrier, at another bin in each
    // frame: one frame would pick the noise, the mean of kAverageFrames
    // picks the carrier. Nothing moves before the last frame.
    void averageBeatsNoiseThatMoves()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        const double centre = dial - kCentreBelowDialHz;
        for (int i = 0; i < ZeroBeatService::kAverageFrames; ++i) {
            ZeroBeatFrame f = frameWithCarrier(centre, dial + 100.0);
            // 3x the carrier, 100 bins apart from frame to frame.
            const int noiseBin = kFft / 2 + int(std::lround((dial - 2000.0 - centre) / kHzPerBin)) + 100 * i;
            f.binsLinear[noiseBin] = 3.0f;
            QCOMPARE(finished.count(), 0);
            QCOMPARE(s->frequency(), dial);
            fake.sendOne(f);
        }
        QCOMPARE(finished.count(), 1);
        QVERIFY(finished.first().at(1).toBool());
        // AM: the carrier goes to the dial.
        QVERIFY(std::abs(s->frequency() - (dial + 100.0)) <= kToleranceHz);
    }

    // The centre moves mid-capture (DDC retuned): the frames before it
    // are dropped and kAverageFrames frames at the new centre are needed.
    void centreChangeRestartsAverage()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        for (int i = 0; i < ZeroBeatService::kAverageFrames - 1; ++i) {
            fake.sendOne(frameWithCarrier(dial - kCentreBelowDialHz, dial + 2000.0));
        }
        // Above the dial now, with the AM filter still inside the FFT.
        const double moved = dial + 5000.0;
        for (int i = 0; i < ZeroBeatService::kAverageFrames - 1; ++i) {
            fake.sendOne(frameWithCarrier(moved, dial + 300.0));
        }
        QCOMPARE(finished.count(), 0);
        fake.sendOne(frameWithCarrier(moved, dial + 300.0));
        QCOMPARE(finished.count(), 1);
        QVERIFY(finished.first().at(1).toBool());
        QVERIFY2(std::abs(s->frequency() - (dial + 300.0)) <= kToleranceHz,
                 qPrintable(QStringLiteral("%1 Hz, moved by %2 Hz")
                                .arg(s->frequency(), 0, 'f', 1)
                                .arg(finished.first().at(2).toInt())));
    }

    // Fewer than kAverageFrames frames by the timeout: the frames so far
    // are discarded.
    void timeoutDiscardsPartialMeasurement()
    {
        RadioModel model;
        FakeHost fake;
        ZeroBeatService service(&model);
        service.setHostForTest(&fake);
        const double dial = 7100000.0;
        SliceModel* s = openSlice(model, dial, DSPMode::AM, -5000, 5000);
        QVERIFY(s != nullptr);
        QSignalSpy finished(&service, &ZeroBeatService::finished);
        QCOMPARE(service.request(-1), QString());
        for (int i = 0; i < 3; ++i) {
            fake.sendOne(frameWithCarrier(dial - kCentreBelowDialHz, dial + 150.0));
        }
        QCOMPARE(finished.count(), 0);
        QVERIFY(finished.wait(5000));
        QVERIFY(!finished.first().at(1).toBool());
        QCOMPARE(s->frequency(), dial);
        QCOMPARE(fake.ends, 1);
    }
};

QTEST_MAIN(TestZeroBeatService)
#include "tst_zero_beat_service.moc"
