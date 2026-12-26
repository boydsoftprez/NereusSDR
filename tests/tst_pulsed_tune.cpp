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
//   2026-12-25 - Readings that do not show the pulses make TUNE steady: short
//                pulses on Protocol 1, slow and averaged readings, no power;
//                a held main thread. J.J. Boyd (KG4VCF), AI-assisted via
//                Anthropic Claude Code.
//   2026-12-25 - From going steady on to the trip; TUNE that goes on pulsing
//                while SWR protection could do nothing; breaks in the readings;
//                Protocol 1's words in the held thread rows. J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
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

#include <chrono>
#include <cmath>
#include <memory>
#include <thread>

#include "OperatorWording.h"
#include "PulsedTuneReadings.h"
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
using PulsedTuneReadings::Load;
using PulsedTuneReadings::Outcome;
using PulsedTuneReadings::Pulse;
using PulsedTuneReadings::Train;
using PulsedTuneReadings::run;

namespace {

constexpr double k20mHz = 14200000.0;
constexpr qint64 kMsNs = 1000 * 1000;

class MockConnection : public RadioConnection {
public:
    MockConnection() { setState(ConnectionState::Connected); }
    QList<int> drive;
    bool newPair = true;    // the connection thread's
    bool paPowersAreNewPair() const override { return newPair; }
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

// The app's choice of readings, as RadioModel uses it.
struct Picker {
    PulsedTuneSampleGate gate;
    void start(const Train& t)
    {
        gate.start({t.pulse.perSecond, t.pulse.onPercent / 100.0, t.pulse.rampMs}, t.paired, 0);
    }
    bool accept(double forwardW, double reflectedW, bool newPair, double ms)
    {
        return gate.accept(forwardW, reflectedW, newPair, qint64(ms * double(kMsNs)));
    }
    bool shouldGoSteady() const { return gate.shouldGoSteady(); }
    void goSteady(double ms) { gate.carrierGoesSteady(qint64(ms * double(kMsNs))); }
};

// Every reading, as before pulsed TUNE.
struct NoPicker {
    void start(const Train&) {}
    bool accept(double, double, bool, double) { return true; }
    bool shouldGoSteady() const { return false; }
    void goSteady(double) {}
};

// `train` with the pulse and the readings lined up in kAlignments ways.
constexpr int kAlignments = 16;
QList<Train> alignments(Train train)
{
    QList<Train> all;
    for (int i = 0; i < kAlignments; ++i) {
        train.startMs = train.pulse.periodMs() * i / kAlignments + 0.13 * i;
        all.append(train);
    }
    return all;
}

// An ANAN-G2's raw counts for a power: forward from the app's own scaling,
// reflected back from RadioModel.cpp's scaleRevPowerWatts.
quint16 forwardRaw(double watts)
{
    quint16 raw = 0;
    while (raw < 4095 && scaleFwdPowerWatts(HPSDRModel::ANAN_G2, raw) < watts) { ++raw; }
    return raw;
}
quint16 reflectedRaw(double watts)
{
    return quint16(28.0 + std::sqrt(watts * 0.15) / 5.0 * 4095.0);
}

RadioInfo radioOn(ProtocolVersion protocol)
{
    RadioInfo info;
    info.macAddress = QStringLiteral("AA:BB:CC:DD:EE:01");
    info.protocol = protocol;
    return info;
}

// What `b`'s radio reads of a TUNE, fed to the model on a clock of its own.
struct Readings {
    Bench& b;
    double watts = 50.0;        // of the pulse
    double swr = 1.0;
    double averageMs = 0.0;
    double readingMs = 1.0;
    Pulse pulse{10, 25.0, 9.0};
    double ms = 0.0;
    double steadyFromMs = -1.0;

    double level(double at) const
    {
        return steadyFromMs >= 0.0 && at >= steadyFromMs ? 1.0 : pulse.level(at);
    }
    // For `forMs`, or until TUNE stops pulsing if `untilSteady`.
    void feed(double forMs, bool untilSteady = false)
    {
        const double rho = (swr - 1.0) / (swr + 1.0);
        for (const double until = ms + forMs; ms < until; ms += readingMs) {
            double volts = level(ms);
            if (averageMs > 0.0) {
                volts = 0.0;
                for (int i = 0; i < int(averageMs); ++i) { volts += level(ms - i) / averageMs; }
            }
            const double w = watts * volts * volts;
            b.model.setPaTelemetryNowNsForTest(qint64(ms * double(kMsNs)));
            b.model.handlePaTelemetryForTest(w > 0.0 ? forwardRaw(w) : quint16(0),
                                             w > 0.0 ? reflectedRaw(w * rho * rho) : quint16(0),
                                             0, 0, 0, 0);
            if (steadyFromMs < 0.0 && !b.tx().tunePulsing()) {
                // The generator holds the next pulse on.
                for (steadyFromMs = ms; pulse.level(steadyFromMs) < 0.9999;) { steadyFromMs += 0.1; }
                if (untilSteady) { return; }
            }
        }
    }
};

qint64 steadyNs()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

QPushButton* tuneButton(TxApplet& applet)
{
    for (QPushButton* b : applet.findChildren<QPushButton*>()) {
        if (b->accessibleName() == QStringLiteral("Tune carrier")) { return b; }
    }
    return nullptr;
}

} // namespace

Q_DECLARE_METATYPE(Train)

class TstPulsedTune : public QObject {
    Q_OBJECT

private slots:
    void initTestCase() { QVERIFY(m_securityDir.isValid()); }
    void init()
    {
        AppSettings::instance().clear();
        AppSettings::instance().setValue(QStringLiteral("SettingsSchemaVersion"), QStringLiteral("7"));
    }

    // SWR protection is on with a limit of 2.0 here (PulsedTuneReadings.h);
    // the app starts with it off. The limits below are close to what each row
    // measures, over sixteen ways the pulses and the readings can line up.
    void swrProtection_data()
    {
        QTest::addColumn<Train>("train");
        QTest::addColumn<bool>("trips");         // a bad load; else TUNE goes steady
        QTest::addColumn<double>("withinMs");
        QTest::addColumn<int>("readings");       // at full power until the trip, 0 any
        QTest::addColumn<bool>("pulsesOn");      // with a good load
        QTest::addColumn<double>("withinPulses");   // of a load going bad
        QTest::addColumn<double>("lowestSwr");   // read of a good 1.3:1 load
        const auto two = [](const char* name, const Pulse& pulse, double withinMs, int readings,
                            double withinPulses) {
            QTest::addRow("%s, Protocol 2", name) << Train{pulse, true}
                << true << withinMs << readings << true << withinPulses << 1.29;
        };
        const auto one = [](const char* name, const Pulse& pulse, double withinMs, int readings,
                            double withinPulses, double lowestSwr) {
            QTest::addRow("%s, Protocol 1", name) << Train{pulse, false}
                << true << withinMs << readings << true << withinPulses << lowestSwr;
        };
        two("defaults", {10, 25.0, 9.0}, 170.0, 4, 0.9);
        two("once a second", {1, 25.0, 9.0}, 950.0, 4, 0.8);
        two("slow ramps", {2, 40.0, 100.0}, 670.0, 4, 0.6);
        two("fast", {20, 50.0, 9.0}, 70.0, 4, 0.8);
        two("fastest", {50, 50.0, 4.0}, 30.0, 4, 1.1);
        two("short pulses", {10, 8.0, 1.0}, 101.0, 4, 1.1);
        two("the shortest pulses", {10, 4.0, 1.0}, 101.0, 4, 3.7);
        one("defaults", {10, 25.0, 9.0}, 195.0, 7, 3.8, 1.26);
        one("once a second", {1, 25.0, 9.0}, 970.0, 8, 0.9, 1.26);
        one("slow ramps", {2, 40.0, 100.0}, 715.0, 6, 0.7, 1.29);
        one("fast", {20, 50.0, 9.0}, 95.0, 8, 3.8, 1.26);
        one("fastest", {50, 50.0, 4.0}, 95.0, 12, 5.3, 1.2);
        one("the shortest pulses", {10, 8.0, 1.0}, 410.0, 10, 4.1, 1.0);
        one("the shortest pulses, fast", {50, 40.0, 1.0}, 100.0, 10, 4.9, 1.0);

        const Pulse defaults{10, 25.0, 9.0};
        for (const bool paired : {true, false}) {
            QTest::addRow("averaged over 20 ms, Protocol %d", paired ? 2 : 1)
                << Train{defaults, paired, 1.0, 20.0} << true << 300.0 << 0 << true << 3.8 << 1.27;
            QTest::addRow("averaged over 100 ms, Protocol %d", paired ? 2 : 1)
                << Train{defaults, paired, 1.0, 100.0} << true << 125.0 << 0 << false << 0.0 << 1.28;
        }
        // The same, with too little power for a trip once it is averaged.
        QTest::newRow("no trip once averaged over 100 ms")
            << Train{defaults, true, 1.0, 100.0, 0.0, false, 40.0}
            << false << 410.0 << 0 << false << 0.0 << 0.0;
        QTest::newRow("a reading every 10 ms")
            << Train{defaults, true, 10.0} << true << 280.0 << 0 << true << 3.6 << 1.29;
        QTest::newRow("a reading every 101 ms")
            << Train{defaults, true, 101.0} << false << 570.0 << 0 << false << 0.0 << 0.0;
        QTest::newRow("a reading every 100 ms")
            << Train{defaults, true, 100.0} << false << 565.0 << 0 << false << 0.0 << 0.0;
        QTest::newRow("no power")
            << Train{defaults, true, 1.0, 0.0, 0.0, false, 0.0}
            << false << 600.0 << 0 << false << 0.0 << 0.0;
    }

    // A bad load that trips a steady TUNE trips a pulsed one within a few
    // pulses, from the start and when it goes bad later, or that TUNE goes
    // steady and trips as a steady one does. A good load never trips.
    void swrProtection()
    {
        QFETCH(Train, train);
        QFETCH(bool, trips);
        QFETCH(double, withinMs);
        QFETCH(int, readings);
        QFETCH(bool, pulsesOn);
        QFETCH(double, withinPulses);
        QFETCH(double, lowestSwr);
        const double w = train.peakW;
        const double periodMs = train.pulse.periodMs();
        const double forMs = std::max(10.0 * periodMs, 3000.0);
        const Load good{w, 1.3};
        const Load bad{w, 5.0};
        int steadyReadings = 0;
        int pulsedReadings = 0;
        double slowest = 0.0;
        double slowestLater = 0.0;
        double low = 99.0;
        double high = 0.0;
        // From going steady to the trip: the next pulse, the time allowed for
        // it to be on the air, and a few readings, new ones on Protocol 1.
        double slowestAfter = 0.0;
        const double afterMs = periodMs + 250.0 + train.averageMs
            + 5.0 * (train.paired ? train.readingMs : 6.5625);
        for (const Train& pulsed : alignments(train)) {
            Train steady = pulsed;
            steady.steady = true;
            const Outcome reference = run<Picker>(steady, bad, bad, 0.0, 1000.0);
            QCOMPARE(reference.tripMs >= 0.0, w > 0.0);
            steadyReadings = std::max(steadyReadings, reference.fullPowerReadings);

            const Outcome start = run<Picker>(pulsed, bad, bad, 0.0, forMs);
            QCOMPARE(start.tripMs >= 0.0, w > 0.0);
            QCOMPARE(start.wentSteadyMs >= 0.0, !trips);
            if (start.wentSteadyMs >= 0.0) {
                slowestAfter = std::max(slowestAfter, start.tripMs - start.wentSteadyMs);
            }
            slowest = std::max(slowest, start.endMs());
            pulsedReadings = std::max(pulsedReadings, start.fullPowerReadings);

            const Outcome fine = run<Picker>(pulsed, good, good, 0.0, forMs);
            QCOMPARE(fine.tripMs, -1.0);
            QCOMPARE(fine.wentSteadyMs < 0.0, pulsesOn);
            low = std::min(low, fine.lowestSwr);
            high = std::max(high, fine.highestSwr);

            if (pulsesOn) {
                // Goes bad at this point of a pulse, its forward power halved.
                const double change = std::max(4.0 * periodMs, 900.0) + pulsed.startMs;
                const Outcome later = run<Picker>(pulsed, good, Load{w / 2.0, 5.0}, change,
                                                  change + forMs);
                QVERIFY(later.endMs() >= change);
                QVERIFY(later.tripMs >= later.endMs());
                if (later.wentSteadyMs >= 0.0) {
                    slowestAfter = std::max(slowestAfter, later.tripMs - later.wentSteadyMs);
                }
                slowestLater = std::max(slowestLater, (later.endMs() - change) / periodMs);
            }
        }
        qInfo("%s in %.0f ms at the most, after %d readings at full power (a steady TUNE %d); a "
              "load going bad within %.2f pulses; from steady to the trip %.0f ms; a good load "
              "reads %.2f to %.2f",
              trips ? "trips" : "goes steady", slowest, pulsedReadings, steadyReadings,
              slowestLater, slowestAfter, low, high);
        QVERIFY(slowestAfter <= afterMs);
        QVERIFY(slowest <= withinMs);
        QVERIFY(readings == 0 || pulsedReadings <= readings);
        QVERIFY(slowestLater <= withinPulses);
        QVERIFY(low >= lowestSwr);
        QVERIFY(high < 1.4);
    }

    // Why the readings are picked: with every reading, a bad load on pulses
    // shorter than four of them never trips.
    void withoutPickingABadLoadCouldBeMissed()
    {
        const Load bad{50.0, 5.0};
        const Train train{{10, 25.0, 9.0}, true, 10.0};
        QCOMPARE(run<NoPicker>(train, bad, bad, 0.0, 10000.0).tripMs, -1.0);
        QVERIFY(run<Picker>(train, bad, bad, 0.0, 10000.0).tripMs >= 0.0);
    }

    // On a model, a reading from the gap leaves the meter where it was and a
    // steady TUNE, or no TUNE, takes every reading.
    void gapReadingsLeaveTheMeters()
    {
        Bench b;
        b.model.setLastRadioInfoForTest(radioOn(ProtocolVersion::Protocol2));
        const auto reading = [&b](qint64 ms, quint16 forward) {
            b.model.setPaTelemetryNowNsForTest(ms * kMsNs);
            b.model.handlePaTelemetryForTest(forward, quint16(forward / 4), 0, 0, 0, 0);
            return b.model.radioStatus().forwardPowerWatts();
        };
        b.model.setPaTelemetryNowNsForTest(0);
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

    // On a model: readings that do not show the pulses make this TUNE steady,
    // still keyed at the same drive, with the button a steady TUNE's; ones
    // that show them do not.
    void readingsThatDoNotShowThePulsesMakeTuneSteady_data()
    {
        QTest::addColumn<double>("averageMs");
        QTest::addColumn<double>("readingMs");
        QTest::addColumn<double>("forwardW");
        QTest::addColumn<bool>("steady");
        QTest::newRow("a good radio") << 0.0 << 1.0 << 50.0 << false;
        QTest::newRow("averaged over 100 ms") << 100.0 << 1.0 << 50.0 << true;
        QTest::newRow("a reading every 100 ms, in the gap") << 0.0 << 100.0 << 50.0 << true;
        QTest::newRow("no power") << 0.0 << 1.0 << 0.0 << true;
    }
    void readingsThatDoNotShowThePulsesMakeTuneSteady()
    {
        QFETCH(double, averageMs);
        QFETCH(double, readingMs);
        QFETCH(double, forwardW);
        QFETCH(bool, steady);
        AppSettings::instance().setValue(QStringLiteral("SwrProtectionEnabled"), QStringLiteral("True"));
        Bench b;
        TxApplet applet(&b.model);
        b.model.setLastRadioInfoForTest(radioOn(ProtocolVersion::Protocol2));
        b.model.setPaTelemetryNowNsForTest(0);
        b.tx().setPulsedTune(true);
        b.model.setTune(true);
        pump();
        QVERIFY(b.tx().tunePulsing());
        QTRY_VERIFY(b.model.moxController()->isMox());
        const int drive = b.conn.drive.isEmpty() ? -1 : b.conn.drive.last();
        const Pulse pulse{10, 25.0, 9.0};
        const quint16 full = forwardW > 0.0 ? forwardRaw(forwardW) : quint16(0);
        const auto feed = [&](double ms) {
            double level = pulse.level(ms);
            if (averageMs > 0.0) {
                level = 0.0;
                for (int i = 0; i < int(averageMs); ++i) { level += pulse.level(ms - i) / averageMs; }
            }
            b.model.setPaTelemetryNowNsForTest(qint64(ms * double(kMsNs)));
            b.model.handlePaTelemetryForTest(quint16(level * full), 0, 0, 0, 0, 0);
        };
        double ms = 0.0;
        for (; ms < 5000.0 && b.tx().tunePulsing(); ms += readingMs) { feed(ms); }
        QCOMPARE(b.tx().tunePulsing(), !steady);
        QVERIFY(b.model.isTune());
        QVERIFY(b.model.moxController()->isMox());
        QCOMPARE(b.conn.drive.isEmpty() ? -1 : b.conn.drive.last(), drive);
        QTRY_COMPARE(tuneButton(applet)->text(),
                     steady ? QStringLiteral("TUNING...") : QStringLiteral("PULSING..."));
        if (steady) {
            qInfo("steady %.0f ms into TUNE", ms);
            QVERIFY(ms - readingMs < 510.0);
            // Once the carrier is steady every reading counts again.
            b.model.setPaTelemetryNowNsForTest(qint64((ms + 400.0) * double(kMsNs)));
            const quint16 raw = forwardRaw(50.0);
            b.model.handlePaTelemetryForTest(raw, 0, 0, 0, 0, 0);
            QVERIFY(b.model.radioStatus().forwardPowerWatts() > 40.0);
            b.model.handlePaTelemetryForTest(0, 0, 0, 0, 0, 0);
            QVERIFY(b.model.radioStatus().forwardPowerWatts() < 1.0);
        }
        // The next TUNE pulses again.
        b.model.setTune(false);
        QTRY_VERIFY(!b.model.isTune());
        b.model.setTune(true);
        pump();
        QVERIFY(b.tx().tunePulsing());
        b.model.setTune(false);
        QTRY_VERIFY(!b.model.isTune());
    }

    // The same as far as the trip, and the wind-back when it is on: a bad load
    // on a radio that averages its readings, too low in power to trip while
    // TUNE pulses.
    void aBadLoadIsFollowedThroughSteadyToTheTrip()
    {
        AppSettings::instance().setValue(QStringLiteral("SwrProtectionEnabled"), QStringLiteral("True"));
        for (const bool windBack : {false, true}) {
            Bench b;
            b.model.setLastRadioInfoForTest(radioOn(ProtocolVersion::Protocol2));
            QVERIFY(b.model.applySwrProtectionSetting(QStringLiteral("WindBackPowerSwr"),
                                                      windBack ? QStringLiteral("True")
                                                               : QStringLiteral("False")));
            b.model.setPaTelemetryNowNsForTest(0);
            b.tx().setPulsedTune(true);
            b.model.setTune(true);
            pump();
            Readings r{b, 30.0, 5.0, 100.0};
            r.feed(5000.0, true);
            QVERIFY(!b.tx().tunePulsing());
            QVERIFY(!b.model.swrProt().highSwr());
            const double steadyMs = r.ms;
            while (!b.model.swrProt().highSwr() && r.ms < steadyMs + 1000.0) { r.feed(1.0); }
            qInfo("steady at %.0f ms, tripped at %.0f ms", steadyMs, r.ms);
            QVERIFY(b.model.swrProt().highSwr());
            QCOMPARE(b.model.swrProt().windBackLatched(), windBack);
            QCOMPARE(b.tx().swrProtectFactor() < 0.02f, windBack);
            QVERIFY(b.model.isTune());
            b.model.setTune(false);
            QTRY_VERIFY(!b.model.isTune());
        }
    }

    // Where a steady TUNE would get nothing from SWR protection either, a
    // pulsing one goes on, whatever its readings look like. It goes steady in
    // the same TUNE once the protection could act.
    void itPulsesWhileTheProtectionCouldDoNothing_data()
    {
        QTest::addColumn<bool>("enabled");
        QTest::addColumn<bool>("ignore");      // "Ignore when Tune Pwr <", 35 W
        QTest::addColumn<bool>("paOff");
        QTest::addColumn<int>("setW");
        QTest::addColumn<double>("sentW");
        QTest::addColumn<bool>("pulses");
        QTest::newRow("protection off") << false << false << false << 50 << 50.0 << true;
        QTest::newRow("ignored at this power") << true << true << false << 30 << 30.0 << true;
        QTest::newRow("above what is ignored") << true << true << false << 40 << 40.0 << false;
        QTest::newRow("sends more than is ignored") << true << true << false << 30 << 45.0 << false;
        QTest::newRow("HF PA off") << true << false << true << 50 << 50.0 << true;
        QTest::newRow("under 5 W") << true << false << false << 4 << 4.0 << true;
        QTest::newRow("set under 5 W, sends more") << true << false << false << 4 << 8.0 << false;
        QTest::newRow("set above 5 W, sends less") << true << false << false << 10 << 3.0 << false;
        QTest::newRow("on") << true << false << false << 50 << 50.0 << false;
    }
    void itPulsesWhileTheProtectionCouldDoNothing()
    {
        QFETCH(bool, enabled);
        QFETCH(bool, ignore);
        QFETCH(bool, paOff);
        QFETCH(int, setW);
        QFETCH(double, sentW);
        QFETCH(bool, pulses);
        const auto text = [](bool on) { return on ? QStringLiteral("True") : QStringLiteral("False"); };
        // Averaged, and one reading in each gap.
        for (const bool averaged : {true, false}) {
            if (!averaged && sentW != double(setW)) { continue; }    // it is never read
            Bench b;
            b.model.setLastRadioInfoForTest(radioOn(ProtocolVersion::Protocol2));
            b.tx().setPower(setW);
            b.model.applySwrProtectionSetting(QStringLiteral("SwrProtectionEnabled"), text(enabled));
            b.model.applySwrProtectionSetting(QStringLiteral("SwrTuneProtectionEnabled"), text(ignore));
            b.model.applySwrProtectionSetting(QStringLiteral("TunePowerSwrIgnore"), QStringLiteral("35"));
            b.model.swrProt().setHfPaDisabled(paOff);
            b.model.setPaTelemetryNowNsForTest(0);
            b.tx().setPulsedTune(true);
            b.model.setTune(true);
            pump();
            QVERIFY(b.tx().tunePulsing());
            Readings r{b, sentW, 1.0, averaged ? 100.0 : 0.0, averaged ? 1.0 : 100.0};
            r.feed(3000.0);
            QCOMPARE(b.tx().tunePulsing(), pulses);
            if (pulses) {
                // Now it could.
                b.model.applySwrProtectionSetting(QStringLiteral("SwrProtectionEnabled"), text(true));
                b.model.applySwrProtectionSetting(QStringLiteral("SwrTuneProtectionEnabled"), text(false));
                b.model.swrProt().setHfPaDisabled(false);
                if (setW < 5) {
                    b.tx().setPower(50);
                    r.watts = 50.0;
                }
                const double from = r.ms;
                r.feed(3000.0, true);
                QVERIFY(!b.tx().tunePulsing());
                qInfo("steady %.0f ms later", r.ms - from);
                QVERIFY(r.ms - from <= 600.0);
            }
            QVERIFY(b.model.isTune());
            b.model.setTune(false);
            QTRY_VERIFY(!b.model.isTune());
        }
    }

    // Almost no power, then the drive comes up on a radio whose readings are
    // good: it goes on pulsing, and a bad load trips.
    void theDriveComingUpDoesNotEndGoodPulses()
    {
        Bench b;
        b.model.setLastRadioInfoForTest(radioOn(ProtocolVersion::Protocol2));
        b.model.applySwrProtectionSetting(QStringLiteral("SwrProtectionEnabled"), QStringLiteral("True"));
        b.tx().setPower(1);
        b.model.setPaTelemetryNowNsForTest(0);
        b.tx().setPulsedTune(true);
        b.model.setTune(true);
        pump();
        Readings r{b, 0.0};
        r.feed(2005.0);
        QVERIFY(b.tx().tunePulsing());
        b.tx().setPower(50);
        r.watts = 50.0;
        r.feed(3000.0);
        QVERIFY(b.tx().tunePulsing());
        QVERIFY(!b.model.swrProt().highSwr());
        r.swr = 5.0;
        r.feed(500.0);
        QVERIFY(b.model.swrProt().highSwr());
        b.model.setTune(false);
        QTRY_VERIFY(!b.model.isTune());
    }

    // Nothing comes from the radio for a while, and then readings with the
    // pulse off: that is no reason to go steady, nor a reading to believe.
    void aBreakInTheReadingsDoesNotEndThePulses()
    {
        for (const Pulse& pulse : {Pulse{10, 25.0, 9.0}, Pulse{1, 25.0, 9.0}, Pulse{1, 3.0, 9.0},
                                   Pulse{50, 50.0, 4.0}}) {
            for (const bool paired : {true, false}) {
                for (const double breakMs : {40.0, 150.0, 600.0, 1500.0}) {
                    const double everyMs = paired ? 1.0 : 6.5625;
                    for (int i = 0; i < 32; ++i) {
                        const double breakAt = 3.0 * std::max(pulse.periodMs(), 300.0)
                            + pulse.periodMs() * i / 32.0;
                        Picker picker;
                        picker.start(Train{pulse, paired});
                        for (double ms = 0.0; ms < breakAt + breakMs + 4.0 * pulse.periodMs() + 400.0;
                             ms += everyMs) {
                            if (ms > breakAt && ms < breakAt + breakMs) { continue; }
                            const double w = 50.0 * pulse.level(ms) * pulse.level(ms);
                            const bool counts = picker.accept(w, 0.4 * w, true, ms);
                            if (ms > breakAt && w < 1.0) {
                                QVERIFY2(!counts, qPrintable(QString::number(ms)));
                            }
                            QVERIFY2(!picker.shouldGoSteady(),
                                     qPrintable(QStringLiteral("%1 a second, break %2 ms at %3, now %4")
                                                    .arg(pulse.perSecond).arg(breakMs).arg(breakAt).arg(ms)));
                        }
                    }
                }
            }
        }
    }

    // A bad load has tripped the protection when the main thread is held.
    // The readings that waited count by when they were taken: the gaps among
    // them do not put the warning out, with some lost or none.
    void aHeldMainThreadDoesNotPutTheWarningOut_data()
    {
        QTest::addColumn<bool>("paired");
        QTest::addColumn<int>("heldMs");
        QTest::newRow("none lost, Protocol 2") << true << 450;
        QTest::newRow("the oldest lost, Protocol 2") << true << 1600;
        // Protocol 1 passes on fewer readings, so it takes longer to lose any.
        QTest::newRow("none lost, Protocol 1") << false << 450;
        QTest::newRow("the oldest lost, Protocol 1") << false << 4000;
    }
    void aHeldMainThreadDoesNotPutTheWarningOut()
    {
        QFETCH(bool, paired);
        QFETCH(int, heldMs);
        AppSettings::instance().setValue(QStringLiteral("SwrProtectionEnabled"), QStringLiteral("True"));
        Bench b;
        b.model.setLastRadioInfoForTest(radioOn(paired ? ProtocolVersion::Protocol2
                                                       : ProtocolVersion::Protocol1));
        b.model.wireRadioStatusForwardsForTest();
        b.tx().setPulsedTune(true);
        b.model.setTune(true);
        pump();
        QTRY_VERIFY(b.model.moxController()->isMox());
        QVERIFY(b.tx().tunePulsing());
        const Load bad{50.0, 5.0};
        const quint16 forward = forwardRaw(bad.forwardW);
        const quint16 reflected = reflectedRaw(bad.forwardW * bad.rho() * bad.rho());
        const qint64 startNs = steadyNs();
        const Pulse pulse{10, 25.0, 9.0};
        quint16 heldForward = 0;
        quint16 heldReflected = 0;
        // From the radio's side: one reading a ms, each as the pulse is then.
        // On Protocol 1 a status word per USB frame, as PulsedTuneReadings.h
        // has it: the powers come in turn and are held between.
        int readings = 0;
        int word = 0;
        bool news = false;
        const auto usbFrames = [&](int forMs) {
            constexpr qint64 kFrameNs = 1312500;
            const qint64 until = steadyNs() + forMs * kMsNs;
            for (qint64 next = steadyNs(); next < until; next += kFrameNs, ++word) {
                while (steadyNs() < next) { std::this_thread::yield(); }
                const double level = pulse.level(double(steadyNs() - startNs) / double(kMsNs));
                if (word % 5 == 1) { heldForward = quint16(level * forward); }
                if (word % 5 == 2) {
                    heldReflected = quint16(level * reflected);
                    b.conn.newPair = true;
                }
                news |= word % 5 >= 1 && word % 5 <= 3;
                if (word % 2 == 0 || !news) { continue; }
                emit b.conn.paTelemetryUpdated(heldForward, heldReflected, 0, 0, 0, 0);
                ++readings;
                b.conn.newPair = false;
                news = false;
            }
        };
        const auto radio = [&](int forMs) {
            if (!paired) {
                usbFrames(forMs);
                return;
            }
            const qint64 until = steadyNs() + forMs * kMsNs;
            for (qint64 next = steadyNs(); next < until; next += kMsNs) {
                while (steadyNs() < next) { std::this_thread::yield(); }
                const double level = pulse.level(double(steadyNs() - startNs) / double(kMsNs));
                emit b.conn.paTelemetryUpdated(quint16(level * forward), quint16(level * reflected),
                                               0, 0, 0, 0);
                ++readings;
            }
        };
        std::thread first(radio, 350);
        QTRY_VERIFY(b.model.swrProt().highSwr());
        first.join();
        QCoreApplication::sendPostedEvents();
        QVERIFY(b.model.swrProt().highSwr());
        QSignalSpy warning(&b.model.swrProt(), &SwrProtectionController::highSwrChanged);
        readings = 0;
        std::thread(radio, heldMs).join();
        QCOMPARE(readings > 1024, heldMs > 1000);    // kStatusFramesHeld
        QCoreApplication::sendPostedEvents();
        QCOMPARE(warning.count(), 0);
        QVERIFY(b.model.swrProt().highSwr());
        QVERIFY(b.tx().tunePulsing());
        b.model.setTune(false);
        QTRY_VERIFY(!b.model.isTune());
    }

    // Protocol 1 needs 8 ms at full power to read the SWR in a pulse and
    // Protocol 2 needs 4; with less TUNE is steady and the line says why.
    void aPulseTooShortForTheRadioIsSteady()
    {
        for (const bool one : {true, false}) {
            Bench b;
            b.model.announceRadioForTest(
                radioOn(one ? ProtocolVersion::Protocol1 : ProtocolVersion::Protocol2));
            QCOMPARE(b.tx().pulsedTuneMinOnMs(), one ? 8 : 4);
            PowerPage page(&b.model);
            const Rows r(page);
            b.tx().setPulsedTune(true);
            r.ramp->setValue(1);
            for (const int percent : {1, 3, 4, 7, 8}) {
                r.on->setValue(percent);
                QCOMPARE(b.tx().pulsedTuneOnPercent(), percent);
                const bool pulses = percent >= (one ? 8 : 4);
                QVERIFY(b.tx().pulsedTuneTiming().fits());
                QCOMPARE(b.tx().pulsedTuneTiming().pulses(), pulses);
                QVERIFY(OperatorWording::isPlain(r.info->text()));
                QVERIFY2(r.info->text().endsWith(pulses ? QStringLiteral("It fits.")
                             : QStringLiteral("The on time is too short. This radio needs %1 ms to "
                                              "read the SWR, so TUNE sends a steady carrier.")
                                   .arg(one ? 8 : 4)),
                         qPrintable(r.info->text()));
                b.model.setTune(true);
                pump();
                QVERIFY(b.model.isTune());
                QCOMPARE(b.tx().tunePulsing(), pulses);
                b.model.setTune(false);
                QTRY_VERIFY(!b.model.isTune());
            }
        }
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

        // What the Core's radio needs decides the window's line too.
        QVERIFY(r.info->text().endsWith(QStringLiteral("It fits.")));
        s.core.model.announceRadioForTest(radioOn(ProtocolVersion::Protocol1));
        r.on->setValue(4);
        QTRY_COMPARE(s.window.transmitModel().pulsedTuneMinOnMs(), 8);
        QTRY_VERIFY(r.info->text().contains(QStringLiteral("This radio needs 8 ms")));
        s.core.model.announceRadioForTest(radioOn(ProtocolVersion::Protocol2));
        QTRY_VERIFY(r.info->text().endsWith(QStringLiteral("It fits.")));
        r.on->setValue(40);
        QTRY_COMPARE(s.core.tx().pulsedTuneOnPercent(), 40);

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
        b.model.announceRadioForTest(radioOn(ProtocolVersion::Protocol1));
        b.tx().setPulsedTuneOnPercent(5);
        shootPage(b.model, QStringLiteral("setup-on-time-too-short"));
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
