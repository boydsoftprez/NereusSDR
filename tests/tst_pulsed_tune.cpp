// =================================================================
// tests/tst_pulsed_tune.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original test.
//
// Pulsed TUNE: SWR protection on simulated readings with a good and a bad
// load, the option and its numbers, the one TUNE path, the PA gain
// calibration's steady carrier, the power limits, Setup's rows, the TUNE
// button, a remote window and an older Core. A mock radio and loopback only,
// no RF. Pictures: NEREUS_PULSED_TUNE_CAPTURE_DIR.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written by J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QCheckBox>
#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSpinBox>
#include <QTemporaryDir>

#include "NumberBoxTesting.h"

#include <cmath>
#include <memory>
#include <numbers>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/PaGainCalibrationRun.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaProfileManager.h"
#include "core/PaTelemetryScaling.h"
#include "core/RadioStatus.h"
#include "core/safety/PulsedTuneSampleGate.h"
#include "core/RadioConnection.h"
#include "core/session/StationClient.h"
#include "core/session/StationServer.h"
#include "core/settings/SettingsProxy.h"
#include "fakes/LoopbackTransport.h"
#include "fakes/UpgradedCoreToken.h"
#include "gui/SetupDialog.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/TxPowerSection.h"
#include "gui/setup/TransmitSetupPages.h"
#include "gui/styles/AppTheme.h"
#include "gui/styles/WorkspacePreview.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

using namespace NereusSDR;
using NereusSDR::Test::LoopbackTransport;
using NereusSDR::safety::PulsedTuneSampleGate;
using NereusSDR::safety::SwrProtectionController;

namespace {

constexpr double k20mHz = 14200000.0;
constexpr qint64 kMsNs = 1000 * 1000;

class MockConnection : public RadioConnection {
public:
    MockConnection() { setState(ConnectionState::Connected); }
    QList<int> drive;
    void init() override {}
    void connectToRadio(const NereusSDR::RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64) override {}
    void setTxFrequency(quint64) override {}
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int level) override { drive.append(level); }
    void sendTxIq(const float*, int) override {}
    void setWatchdogEnabled(bool) override {}
    void setAntennaRouting(AntennaRouting) override {}
    void setMox(bool) override {}
    void setTrxRelay(bool) override {}
    void setMicBoost(bool) override {}
    void setLineIn(bool) override {}
    void setMicTipRing(bool) override {}
    void setMicBias(bool) override {}
    void setLineInGain(int) override {}
    void setUserDigOut(quint8) override {}
    void setPuresignalRun(bool) override {}
    void setMicPTTDisabled(bool) override {}
    void setMicXlr(bool) override {}
};

void pump()
{
    QCoreApplication::processEvents();
    QCoreApplication::processEvents();
}

// A radio on 20 m with one slice and its PA profiles.
struct Bench {
    RadioModel model;
    MockConnection conn;

    explicit Bench(HPSDRModel radio = HPSDRModel::ANAN_G2)
    {
        model.setHpsdrModelForTest(radio);
        model.injectConnectionForTest(&conn);
        model.setConnectionStateForTest(ConnectionState::Connected);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.moxController()->setMoxCheck({});
        model.setTuneOffSettleMsForTest(0);
        model.addSlice(QStringLiteral("pan-0"));
        slice()->setFrequency(k20mHz);
        slice()->setDspMode(DSPMode::USB);
        if (PaProfileManager* bank = model.paProfileManager()) {
            bank->setMacAddress(QStringLiteral("AA:BB:CC:DD:EE:01"));
            bank->load(radio);
        }
        model.setLastBandForTest(Band::Band20m);
        pump();
    }
    ~Bench() { model.injectConnectionForTest(nullptr); }
    SliceModel* slice() { return model.activeSlice(); }
    TransmitModel& tx() { return model.transmitModel(); }
};

QByteArray withoutPulsedTune(const QByteArray& wire)
{
    QJsonObject message = QJsonDocument::fromJson(wire).object();
    QJsonObject features = message.value(QStringLiteral("features")).toObject();
    if (!features.contains(QStringLiteral("pulsedTune"))) { return wire; }
    features.remove(QStringLiteral("pulsedTune"));
    message.insert(QStringLiteral("features"), features);
    return QJsonDocument(message).toJson(QJsonDocument::Compact);
}

struct Session {
    Session(const QString& securityDir, QObject* parent)
        : settings(settingsDir.filePath(QStringLiteral("NereusSDR.settings")))
    {
        settings.setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
        server = std::make_unique<StationServer>(
            &core.model, settings, NereusSDR::Test::seedUpgradedCoreToken(securityDir));
        client = std::make_unique<StationClient>(&window, &proxy);
        coreEnd = new LoopbackTransport(QStringLiteral("station-end"), parent);
        windowEnd = new LoopbackTransport(QStringLiteral("client-end"), parent);
        coreEnd->linkTo(windowEnd);
    }
    ~Session()
    {
        client.reset();
        server.reset();
    }
    bool connect()
    {
        QSignalSpy completed(client.get(), &StationClient::handshakeComplete);
        client->startSession(windowEnd, server->token());
        server->acceptTransport(coreEnd);
        return completed.wait(30000) || completed.count() == 1;
    }
    Bench core;
    QTemporaryDir settingsDir;
    AppSettings settings;
    std::unique_ptr<StationServer> server;
    RadioModel window{RadioModel::Role::Remote};
    SettingsProxy proxy;
    std::unique_ptr<StationClient> client;
    LoopbackTransport* coreEnd = nullptr;
    LoopbackTransport* windowEnd = nullptr;
};

// Keeps every window of a capture off the screen, popups included.
class KeepOffScreen final : public QObject {
public:
    KeepOffScreen() { qApp->installEventFilter(this); }
    ~KeepOffScreen() override { qApp->removeEventFilter(this); }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Polish) {
            if (auto* widget = qobject_cast<QWidget*>(watched); widget && widget->isWindow()) {
                widget->setAttribute(Qt::WA_DontShowOnScreen, true);
            }
        }
        return false;
    }
};

// ── The simulated readings ───────────────────────────────────────────────

struct Pulse {
    int perSecond;
    double onPercent;
    double rampMs;
    double periodMs() const { return 1000.0 / perSecond; }
    double onMs() const { return periodMs() * onPercent / 100.0; }
    // Part of full power, `ms` after TUNE went on. The generator starts with
    // the gap and its ramps are raised cosines in amplitude.
    double power(double ms) const
    {
        const double gapMs = periodMs() - onMs() - 2.0 * rampMs;
        double t = std::fmod(ms, periodMs()) - gapMs;
        if (t < 0.0) { return 0.0; }
        double a = 1.0;
        if (t < rampMs) {
            a = 0.5 * (1.0 - std::cos(std::numbers::pi * t / rampMs));
        } else if (t > rampMs + onMs()) {
            a = 0.5 * (1.0 + std::cos(std::numbers::pi * (t - rampMs - onMs()) / rampMs));
        }
        return a * a;
    }
};

struct Load {
    double forwardW;
    double swr;
    double reflectedW() const
    {
        const double rho = (swr - 1.0) / (swr + 1.0);
        return forwardW * rho * rho;
    }
};

struct Train {
    Pulse pulse;
    bool paired = true;       // Protocol 2; else the powers come in turn
    double readingMs = 1.0;   // time between readings
    bool steady = false;      // a steady TUNE instead
    bool gated = true;        // the readings picked as RadioModel picks them
};

struct Outcome {
    double tripMs = -1.0;        // when the protection tripped
    int fullPowerReadings = 0;   // at full power, until then
    double lastSwr = 0.0;
};

// Feeds `train` for `forMs` into the real protection at its own defaults.
// The load changes from `before` to `after` at `changeMs`.
Outcome run(const Train& train, const Load& before, const Load& after, double changeMs,
            double forMs)
{
    SwrProtectionController protection;
    PulsedTuneSampleGate gate;
    if (!train.steady) { gate.start(train.pulse.perSecond, train.paired); }
    // Protocol 1: each power is new only every 4 ms, the reflected one 2 ms
    // after the forward one.
    double heldForward = 0.0;
    double heldReflected = 0.0;
    Outcome out;
    const auto at = [&](double ms) { return ms < changeMs ? before : after; };
    const auto level = [&](double ms) { return train.steady ? 1.0 : train.pulse.power(ms); };
    for (double ms = 0.0; ms < forMs; ms += train.readingMs) {
        if (train.paired) {
            heldForward = level(ms) * at(ms).forwardW;
            heldReflected = level(ms) * at(ms).reflectedW();
        } else {
            const double f = std::floor(ms / 4.0) * 4.0;
            const double r = std::floor((ms - 2.0) / 4.0) * 4.0 + 2.0;
            heldForward = level(f) * at(f).forwardW;
            heldReflected = r < 0.0 ? 0.0 : level(r) * at(r).reflectedW();
        }
        if (ms >= changeMs && level(ms) > 0.99) { ++out.fullPowerReadings; }
        if (train.gated && !gate.accept(heldForward, heldReflected, qint64(ms * double(kMsNs)))) {
            continue;
        }
        protection.ingest(float(heldForward), float(heldReflected), true);
        out.lastSwr = protection.measuredSwr();
        if (protection.highSwr()) {
            out.tripMs = ms;
            return out;
        }
    }
    return out;
}

QPushButton* tuneButton(TxApplet& applet)
{
    for (QPushButton* b : applet.findChildren<QPushButton*>()) {
        if (b->accessibleName() == QStringLiteral("Tune carrier")) { return b; }
    }
    return nullptr;
}

} // namespace

class TstPulsedTune : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(m_securityDir.isValid()); }
    void init()
    {
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
    }

    void swrProtection_data()
    {
        QTest::addColumn<int>("perSecond");
        QTest::addColumn<double>("onPercent");
        QTest::addColumn<double>("rampMs");
        QTest::addColumn<bool>("paired");
        QTest::addColumn<double>("readingMs");
        for (const bool paired : {true, false}) {
            const auto row = [paired](const char* name, int rate, double on, double ramp, double every) {
                QTest::addRow("%s, %s", name, paired ? "Protocol 2" : "Protocol 1")
                    << rate << on << ramp << paired << every;
            };
            row("defaults", 10, 25.0, 9.0, 1.0);
            row("once a second", 1, 25.0, 9.0, 1.0);
            row("slow ramps", 2, 40.0, 100.0, 1.0);
            row("fast", 20, 50.0, 9.0, 1.0);
            row("fastest", 50, 50.0, 4.0, 1.0);
        }
        QTest::newRow("defaults, a reading every 10 ms") << 10 << 25.0 << 9.0 << true << 10.0;
        QTest::newRow("defaults, a reading every 9 ms") << 10 << 25.0 << 9.0 << true << 9.0;
    }

    // A bad load trips on as many full power readings as a steady TUNE's, a
    // load that goes bad during TUNE soon after, and a good one never.
    void swrProtection()
    {
        QFETCH(int, perSecond);
        QFETCH(double, onPercent);
        QFETCH(double, rampMs);
        QFETCH(bool, paired);
        QFETCH(double, readingMs);
        const Load good{50.0, 1.3};
        const Load bad{50.0, 5.0};
        const Train pulsed{{perSecond, onPercent, rampMs}, paired, readingMs};
        QVERIFY(pulsed.pulse.onMs() + 2.0 * rampMs <= pulsed.pulse.periodMs());
        Train steady = pulsed;
        steady.steady = true;

        const Outcome reference = run(steady, bad, bad, 0.0, 1000.0);
        QVERIFY(reference.tripMs >= 0.0);
        const Outcome trip = run(pulsed, bad, bad, 0.0, 5000.0);
        QVERIFY(trip.tripMs >= 0.0);
        qInfo("steady trips after %d readings; pulsed after %d at full power, %.0f ms into TUNE",
              reference.fullPowerReadings, trip.fullPowerReadings, trip.tripMs);
        if (paired) {
            QVERIFY(trip.fullPowerReadings <= reference.fullPowerReadings);
        } else {
            // The powers come in turn, so it takes longer to know that a pair
            // belongs together: within the first pulse, or 125 ms when each
            // pulse is too short for that.
            QVERIFY(trip.tripMs <= std::max(pulsed.pulse.periodMs(), 125.0));
        }

        const Outcome fine = run(pulsed, good, good, 0.0, 10000.0);
        QCOMPARE(fine.tripMs, -1.0);
        // With the powers in turn, one from the ramp can read a little low.
        QVERIFY2(fine.lastSwr < 1.4 && fine.lastSwr > (paired ? 1.2 : 1.1),
                 qPrintable(QString::number(fine.lastSwr)));

        // Goes bad halfway through, with the forward power down by half.
        const double change = 2000.0 + pulsed.pulse.periodMs() * 0.9;
        const Outcome later = run(pulsed, good, Load{25.0, 5.0}, change, change + 10000.0);
        QVERIFY(later.tripMs >= change);
        const double pulses = (later.tripMs - change) / pulsed.pulse.periodMs();
        qInfo("a load that goes bad trips %.1f pulses later", pulses);
        // Readings 10 ms apart give fewer than the four it needs in a pulse.
        const double allowed = paired ? (readingMs > 1.0 ? 3.0 : 1.5) : 4.5;
        QVERIFY2(later.tripMs - change <= std::max(allowed * pulsed.pulse.periodMs(), 200.0),
                 qPrintable(QString::number(pulses)));
    }

    // Why the readings are picked: with every reading, a bad load on pulses
    // shorter than four of them never trips.
    void withoutPickingABadLoadCouldBeMissed()
    {
        const Load bad{50.0, 5.0};
        Train train{{10, 25.0, 9.0}, true, 10.0};
        train.gated = false;
        QCOMPARE(run(train, bad, bad, 0.0, 10000.0).tripMs, -1.0);
        train.gated = true;
        QVERIFY(run(train, bad, bad, 0.0, 10000.0).tripMs >= 0.0);
    }

    // On a model, a reading from the gap leaves the meter where it was and a
    // steady TUNE, or no TUNE, takes every reading.
    void gapReadingsLeaveTheMeters()
    {
        Bench b;
        RadioInfo info;
        info.macAddress = QStringLiteral("AA:BB:CC:DD:EE:01");
        info.protocol = ProtocolVersion::Protocol2;
        b.model.setLastRadioInfoForTest(info);
        const auto reading = [&b](qint64 ms, quint16 forward) {
            b.model.setPaTelemetryNowNsForTest(ms * kMsNs);
            b.model.handlePaTelemetryForTest(forward, quint16(forward / 4), 0, 0, 0, 0);
            return b.model.radioStatus().forwardPowerWatts();
        };
        b.tx().setPulsedTune(true);
        b.model.setTune(true);
        pump();
        QVERIFY(b.tx().tunePulsing());
        const double full = reading(0, 2000);
        QVERIFY(full > 5.0);
        QCOMPARE(reading(1, 0), full);
        QCOMPARE(reading(2, 100), full);
        b.model.setTune(false);
        QTRY_VERIFY(!b.model.isTune());
        QTRY_VERIFY(!b.tx().tunePulsing());
        QVERIFY(reading(3, 0) < 1.0);
        b.tx().setPulsedTune(false);
        b.model.setTune(true);
        pump();
        QCOMPARE(reading(4, 2000), full);
        QVERIFY(reading(5, 0) < 1.0);
    }

    void theNumbersAreKeptAndHeldToThetissRanges()
    {
        const QString mac = QStringLiteral("AA:BB:CC:DD:EE:01");
        {
            TransmitModel tx;
            tx.loadFromSettings(mac);
            QVERIFY(!tx.pulsedTune());
            QCOMPARE(tx.pulsedTuneRate(), 10);
            QCOMPARE(tx.pulsedTuneOnPercent(), 25);
            QCOMPARE(tx.pulsedTuneRampMs(), 9);
            QVERIFY(tx.pulsedTuneTiming().fits());
            tx.setPulsedTune(true);
            tx.setPulsedTuneRate(500);
            tx.setPulsedTuneOnPercent(0);
            tx.setPulsedTuneRampMs(20);
            QCOMPARE(tx.pulsedTuneRate(), 50);
            QCOMPARE(tx.pulsedTuneOnPercent(), 1);
            // 20 ms each, 0.2 ms on and 40 ms of ramps.
            QVERIFY(!tx.pulsedTuneTiming().fits());
            for (const char* name : {"pulsedTuneRate", "pulsedTuneOnPercent", "pulsedTuneRampMs"}) {
                const QString refusal = tx.settingRangeRefusal(name, 0);
                QVERIFY(OperatorWording::isPlain(refusal));
                QVERIFY(tx.settingRangeRefusal(name, 10).isEmpty());
            }
        }
        TransmitModel again;
        again.loadFromSettings(mac);
        QVERIFY(again.pulsedTune());
        QCOMPARE(again.pulsedTuneRate(), 50);
        QCOMPARE(again.pulsedTuneOnPercent(), 1);
        QCOMPARE(again.pulsedTuneRampMs(), 20);
    }

    // The option counts when TUNE goes on; a pulse that does not fit is a
    // steady TUNE; every end clears it.
    void tuneTakesTheOptionWhenItGoesOn()
    {
        Bench b;
        TxApplet applet(&b.model);
        QPushButton* button = tuneButton(applet);
        QVERIFY(button);
        b.model.setTune(true);
        pump();
        QVERIFY(b.model.isTune());
        QVERIFY(!b.tx().tunePulsing());
        b.tx().setPulsedTune(true);
        pump();
        QVERIFY(!b.tx().tunePulsing());
        QTRY_COMPARE(button->text(), QStringLiteral("TUNING..."));
        b.model.setTune(false);
        QTRY_VERIFY(!b.model.isTune());

        b.model.setTune(true);
        pump();
        QVERIFY(b.tx().tunePulsing());
        QTRY_COMPARE(button->text(), QStringLiteral("PULSING..."));
        b.tx().setPulsedTune(false);
        pump();
        QVERIFY(b.tx().tunePulsing());
        b.model.setTune(false);
        QTRY_VERIFY(!b.tx().tunePulsing());
        QTRY_COMPARE(button->text(), QStringLiteral("TUNE"));

        b.tx().setPulsedTune(true);
        b.tx().setPulsedTuneOnPercent(90);
        QVERIFY(!b.tx().pulsedTuneTiming().fits());
        b.model.setTune(true);
        pump();
        QVERIFY(b.model.isTune());
        QVERIFY(!b.tx().tunePulsing());
        b.model.setTune(false);
        QTRY_VERIFY(!b.model.isTune());

        b.tx().setPulsedTuneOnPercent(25);
        b.model.setTune(true);
        pump();
        QVERIFY(b.tx().tunePulsing());
        b.model.stopAllTx();
        QTRY_VERIFY(!b.model.isTune());
        QTRY_VERIFY(!b.tx().tunePulsing());
    }

    // The pulse's peak is the tune power: the drive sent is a steady TUNE's,
    // with and without the band's limit.
    void thePulsesPeakKeepsTheBandsLimit()
    {
        Bench b;
        b.tx().setTuneDrivePowerSource(DrivePowerSource::TuneSlider);
        b.tx().setTunePowerForBand(Band::Band20m, 60);
        const auto drive = [&b](bool pulsed) {
            b.tx().setPulsedTune(pulsed);
            b.model.setTune(true);
            pump();
            const bool asAsked = b.tx().tunePulsing() == pulsed;
            const int level = b.conn.drive.isEmpty() ? -1 : b.conn.drive.last();
            b.model.setTune(false);
            return QTest::qWaitFor([&b] { return !b.model.isTune(); }) && asAsked ? level : -1;
        };
        const int free = drive(false);
        QVERIFY(free > 0);
        QCOMPARE(drive(true), free);
        QCOMPARE(b.model.requestPowerLimit(true, Band::Band20m, 20), QString());
        const int limited = drive(false);
        QVERIFY(limited > 0 && limited < free);
        QCOMPARE(drive(true), limited);
    }

    void aCalibrationNeverPulses()
    {
        Bench b(HPSDRModel::ANVELINAPRO3);
        b.tx().setPulsedTune(true);
        QSignalSpy pulsing(&b.tx(), &TransmitModel::tunePulsingChanged);
        PaGainCalibrationService* run = b.model.paGainCalibrationService();
        PaGainCalibrationRun::Timings timings;
        timings.pollMs = 5;
        timings.capMs = 600000;
        timings.pauseMs = 0;
        run->setTimingsForTest(timings);
        QCOMPARE(run->start({Band::Band40m}), QString());
        run->go();
        pump();
        QVERIFY(b.model.isTune());
        QVERIFY(!b.tx().tunePulsing());
        run->stop();
        QTRY_VERIFY(!b.model.isTune());
        run->answerKeep(false);
        QCOMPARE(pulsing.count(), 0);
        // And the operator's own TUNE pulses again once the tune settings
        // are back.
        QTRY_VERIFY(!run->holdsTuneSettings());
        b.model.setTune(true);
        pump();
        QTRY_VERIFY(b.tx().tunePulsing());
        b.model.setTune(false);
        QTRY_VERIFY(!b.tx().tunePulsing());
    }

    // A finished calibration waiting for "Keep or Revert?" has given the
    // tune settings back: TUNE pulses, and the tune limits can be set.
    void tunePulsesWhileTheCalibrationAsksToKeep()
    {
        Bench b(HPSDRModel::ANAN10);
        b.tx().setPulsedTune(true);
        PaGainCalibrationService* run = b.model.paGainCalibrationService();
        PaGainCalibrationRun::Timings timings;
        timings.pollMs = 5;
        timings.capMs = 600000;
        timings.pauseMs = 0;
        run->setTimingsForTest(timings);
        // A 10 W radio has one step a band, done in one reading.
        QCOMPARE(run->start({Band::Band20m, Band::Band17m}), QString());
        QVERIFY(!b.model.powerLimitUnavailableReason(true).isEmpty());
        run->go();
        pump();
        QVERIFY(b.model.isTune() && !b.tx().tunePulsing());
        quint16 raw = 0;
        while (raw < 4095 && scaleFwdPowerWatts(HPSDRModel::ANAN10, raw) < 10.0) { ++raw; }
        for (int i = 0; i < 6 && run->run().currentBand() == Band::Band20m; ++i) {
            b.model.handlePaTelemetryForTest(raw, 0, 0, 0, 0, 0);
            QTest::qWait(30);
        }
        QCOMPARE(run->run().currentBand(), Band::Band17m);
        run->stop();
        QCOMPARE(run->run().state(), PaGainCalibrationRun::State::AskKeep);
        QTRY_VERIFY(!run->holdsTuneSettings());
        QCOMPARE(b.model.powerLimitUnavailableReason(true), QString());
        b.model.setTune(true);
        QTRY_VERIFY(b.tx().tunePulsing());
        b.model.setTune(false);
        QTRY_VERIFY(!b.tx().tunePulsing());
        QCOMPARE(run->run().state(), PaGainCalibrationRun::State::AskKeep);
        run->answerKeep(false);
    }

    void setupSaysWhetherThePulseFits()
    {
        Bench b;
        PowerPage page(&b.model);
        const Rows r(page);
        QVERIFY(r.complete());
        QVERIFY(r.option->isEnabled() && !r.option->isChecked());
        for (QSpinBox* box : r.numbers()) {
            QVERIFY(!box->isEnabled());
            QVERIFY(OperatorWording::isPlain(box->toolTip()));
        }
        QCOMPARE(r.rate->value(), 10);
        QCOMPARE(r.on->value(), 25);
        QCOMPARE(r.ramp->value(), 9);
        r.option->click();
        QVERIFY(b.tx().pulsedTune());
        for (QSpinBox* box : r.numbers()) { QVERIFY(box->isEnabled()); }
        QVERIFY(OperatorWording::isPlain(r.info->text()));
        QVERIFY(r.info->text().endsWith(QStringLiteral("It fits.")));
        r.rate->setValue(30);
        QCOMPARE(b.tx().pulsedTuneRate(), 30);
        // 8.33 ms on and 18 ms of ramps in 33.33 ms.
        QVERIFY(r.info->text().endsWith(QStringLiteral("It fits.")));
        r.ramp->setValue(13);
        QCOMPARE(b.tx().pulsedTuneRampMs(), 13);
        QVERIFY(r.info->text().endsWith(
            QStringLiteral("It does not fit, so TUNE sends a steady carrier.")));
        b.tx().setPulsedTuneRate(5);
        QCOMPARE(r.rate->value(), 5);
        QVERIFY(r.info->text().endsWith(QStringLiteral("It fits.")));
    }

    void theWheelAndARefreshLeaveTheNumbersAlone()
    {
        Bench b;
        b.tx().setPulsedTune(true);
        PowerPage page(&b.model);
        const Rows r(page);
        QVERIFY(NumberBoxTesting::activate(page));
        page.setFocus();
        for (QSpinBox* box : r.numbers()) {
            const int before = box->value();
            QCOMPARE(box->focusPolicy(), Qt::StrongFocus);
            NumberBoxTesting::wheelOver(box);
            QCOMPARE(box->value(), before);
        }
        NumberBoxTesting::enter(r.on);
        QTest::keyClicks(r.on, QStringLiteral("4"));
        b.tx().setPulsedTuneRate(12);
        QCOMPARE(r.rate->value(), 12);
        QCOMPARE(r.on->cleanText(), QStringLiteral("4"));
        QTest::keyClicks(r.on, QStringLiteral("0"));
        QTest::keyClick(r.on, Qt::Key_Return);
        QCOMPARE(b.tx().pulsedTuneOnPercent(), 40);
    }

    void aRemoteWindowSetsTheCores()
    {
        Session s(m_securityDir.path(), this);
        QVERIFY(OperatorWording::isPlain(s.window.pulsedTuneUnavailableReason()));
        QVERIFY(s.connect());
        QTRY_COMPARE(s.window.pulsedTuneUnavailableReason(), QString());
        PowerPage page(&s.window);
        page.setTransmitSettingsPermittedAt(5, true, QString());
        const Rows r(page);
        QVERIFY(r.option->isEnabled());
        r.option->click();
        QTRY_VERIFY(s.core.tx().pulsedTune());
        r.rate->setValue(5);
        r.on->setValue(40);
        r.ramp->setValue(15);
        QTRY_COMPARE(s.core.tx().pulsedTuneRate(), 5);
        QTRY_COMPARE(s.core.tx().pulsedTuneOnPercent(), 40);
        QTRY_COMPARE(s.core.tx().pulsedTuneRampMs(), 15);
        s.core.tx().setPulsedTuneRate(8);
        QTRY_COMPARE(r.rate->value(), 8);

        TxApplet applet(&s.window);
        s.core.model.setReceiveOnlyStationPolicy(false);
        s.core.model.setTune(true);
        QTRY_VERIFY(s.core.tx().tunePulsing());
        QTRY_VERIFY(s.window.transmitModel().tunePulsing());
        QTRY_COMPARE(tuneButton(applet)->text(), QStringLiteral("PULSING..."));
        s.core.model.setTune(false);
        QTRY_VERIFY(!s.window.transmitModel().tunePulsing());
        QTRY_COMPARE(tuneButton(applet)->text(), QStringLiteral("TUNE"));
    }

    void anOlderCoreLeavesItDisabledWithTheReason()
    {
        Session s(m_securityDir.path(), this);
        s.coreEnd->setRewritesIncoming(withoutPulsedTune);
        QVERIFY(s.connect());
        QCOMPARE(s.client->capabilities().pulsedTuneVersion, 0);
        const QString reason = s.window.pulsedTuneUnavailableReason();
        QVERIFY(OperatorWording::isPlain(reason));
        QVERIFY(reason.contains(QStringLiteral("Update the Core")));
        PowerPage page(&s.window);
        page.setTransmitSettingsPermittedAt(5, true, QString());
        const Rows r(page);
        QVERIFY(!r.option->isEnabled());
        QCOMPARE(r.option->toolTip(), reason);
        for (QSpinBox* box : r.numbers()) {
            QVERIFY(!box->isEnabled());
            QCOMPARE(box->toolTip(), reason);
        }
    }

    // Pictures for a design review, in the black workspace look.
    void captures()
    {
        const QString dir = qEnvironmentVariable("NEREUS_PULSED_TUNE_CAPTURE_DIR");
        if (dir.isEmpty()) { QSKIP("set NEREUS_PULSED_TUNE_CAPTURE_DIR to save pictures"); }
        QVERIFY(QDir().mkpath(dir));
        const KeepOffScreen offScreen;
        WorkspacePreview::setEnabledForTest(true);
        applyWorkspacePalette(*qApp);
        const auto save = [&dir](QWidget& w, const QString& name) {
            QTest::qWait(100);
            return w.grab().save(QDir(dir).filePath(name + QStringLiteral(".png")));
        };
        const auto shootPage = [&](RadioModel& model, const QString& name) {
            SetupDialog dialog(&model);
            dialog.selectPage(QStringLiteral("Power"));
            dialog.show();
            auto* page = dialog.findChild<PowerPage*>();
            QVERIFY(page);
            for (const bool narrow : {false, true}) {
                if (narrow) { dialog.resize(dialog.minimumSize()); }
                QTest::qWait(200);
                if (auto* area = page->findChild<QScrollArea*>()) {
                    area->ensureWidgetVisible(Rows(*page).option, 0, 60);
                    area->ensureWidgetVisible(Rows(*page).info, 0, 30);
                }
                QVERIFY(save(dialog, name + (narrow ? QStringLiteral("--narrow") : QString())));
            }
        };
        Bench b;
        b.tx().setTunePowerForBand(Band::Band20m, 30);
        shootPage(b.model, QStringLiteral("setup-off"));
        b.tx().setPulsedTune(true);
        shootPage(b.model, QStringLiteral("setup-on"));
        b.tx().setPulsedTuneOnPercent(90);
        shootPage(b.model, QStringLiteral("setup-does-not-fit"));
        b.tx().setPulsedTuneOnPercent(25);
        Session older(m_securityDir.path(), this);
        older.coreEnd->setRewritesIncoming(withoutPulsedTune);
        QVERIFY(older.connect());
        shootPage(older.window, QStringLiteral("setup-older-core"));
        for (const int width : {260, 340}) {
            TxApplet applet(&b.model);
            applet.resize(width, 640);
            applet.show();
            b.tx().setPulsedTune(false);
            b.model.setTune(true);
            QTest::qWait(100);
            QVERIFY(save(applet, QStringLiteral("transmit-%1-steady").arg(width)));
            b.model.setTune(false);
            QTRY_VERIFY(!b.model.isTune());
            b.tx().setPulsedTune(true);
            b.model.setTune(true);
            QTest::qWait(100);
            QVERIFY(save(applet, QStringLiteral("transmit-%1-pulsing").arg(width)));
            b.model.setTune(false);
            QTRY_VERIFY(!b.model.isTune());
        }
        WorkspacePreview::setEnabledForTest(false);
    }

private:
    struct Rows {
        explicit Rows(QWidget& page)
            : option(page.findChild<QCheckBox*>(QStringLiteral("chkPulsedTune")))
            , rate(page.findChild<QSpinBox*>(QStringLiteral("nudPulsedTune_window")))
            , on(page.findChild<QSpinBox*>(QStringLiteral("nudPulsedTune_percent")))
            , ramp(page.findChild<QSpinBox*>(QStringLiteral("nudPulsedTune_ramp")))
            , info(page.findChild<QLabel*>(QStringLiteral("lblTunedPulse_info")))
        {
        }
        bool complete() const { return option && rate && on && ramp && info; }
        QList<QSpinBox*> numbers() const { return {rate, on, ramp}; }
        QCheckBox* option;
        QSpinBox* rate;
        QSpinBox* on;
        QSpinBox* ramp;
        QLabel* info;
    };
    QTemporaryDir m_securityDir;
};

QTEST_MAIN(TstPulsedTune)
#include "tst_pulsed_tune.moc"
