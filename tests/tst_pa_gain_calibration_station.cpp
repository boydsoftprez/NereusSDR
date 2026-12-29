// no-port-check: test-only. NereusSDR-original.
//
// =================================================================
// tests/tst_pa_gain_calibration_station.cpp  (NereusSDR)
// =================================================================
//
// The PA gain calibration run by the Core for a paired device
// (paGainCalibrationVersion 1): who may start and answer it, what refuses
// it, and every way it ends. The run keys a mock connection through the
// Core's real MOX and TUNE path; no radio, no RF. The remote window's case
// puts FakePaHost in place of the radio.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
// =================================================================

#include "MultiDeviceHarness.h"

#include <QElapsedTimer>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "FakePaGainCalibrationHost.h"
#include "fakes/FakeStationLink.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaGainCalibrationStatus.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/RadioConnection.h"
#include "core/safety/RemoteTxWatchdog.h"
#include "core/security/ClientDeviceIdentity.h"
#include "core/session/StationClient.h"
#include "core/settings/SettingsProxy.h"

using State = PaGainCalibrationRun::State;

namespace {

class MockConnection : public RadioConnection {
public:
    explicit MockConnection(QObject* parent = nullptr)
        : RadioConnection(parent)
    {
        setState(ConnectionState::Connected);
    }

    void init() override {}
    void connectToRadio(const NereusSDR::RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64) override {}
    void setTxFrequency(quint64) override {}
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int) override {}
    void sendTxIq(const float*, int) override {}
    void setWatchdogEnabled(bool) override {}
    void setAntennaRouting(AntennaRouting) override {}
    void setMox(bool on) override { mox.append(on); }
    QList<bool> mox;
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

const QString kUnread = QStringLiteral("The Core could not read this request.");
const QString kOthers = QStringLiteral("Another device is running the PA gain calibration.");

QHash<QByteArray, int> calibrator()
{
    QHash<QByteArray, int> features = kTransmitter;
    features.insert(QByteArrayLiteral("paGainCalibration"), 1);
    return features;
}

bool accepted(const QJsonObject& result)
{
    return result.value(QStringLiteral("accepted")).toBool(false);
}

QString reason(const QJsonObject& result)
{
    return result.value(QStringLiteral("reason")).toString();
}

PaGainCalibrationRun::Timings slowTimings()
{
    // The mock radio sends no telemetry: a keyed step stays keyed until the
    // test ends it.
    PaGainCalibrationRun::Timings t;
    t.pollMs = 5;
    t.capMs = 600000;
    t.pauseMs = 0;
    return t;
}

void makeRadio(Core& core, HPSDRModel hw)
{
    core.model->setHpsdrModelForTest(hw);
    if (PaProfileManager* bank = core.model->paProfileManager()) {
        bank->setMacAddress(QStringLiteral("AA:BB:CC:DD:EE:01"));
        bank->load(hw);
    }
}

// Two devices that may transmit on a Core with an Anvelina PRO III.
struct Bench {
    Core core;
    MockConnection* conn = new MockConnection();
    Device a{QStringLiteral("Shack MacBook"), QStringLiteral("computer")};
    Device b{QStringLiteral("iPad"), QStringLiteral("tablet")};
    LoopbackTransport* appA{nullptr};
    LoopbackTransport* appB{nullptr};
    QString source;
    QString sourceData;

    Bench()
    {
        makeRadio(core, HPSDRModel::ANVELINAPRO3);
        core.model->injectConnectionForTest(conn);
        core.model->setConnectionStateForTest(ConnectionState::Connected);
        core.model->setTuneOffSettleMsForTest(0);
        allowTransmit(core);
        core.model->setLastBandForTest(Band::Band20m);
        core.pair(a);
        core.pair(b);
        appA = core.signIn(a, calibrator());
        appB = core.signIn(b, calibrator());
        service()->setTimingsForTest(slowTimings());
        source = bank()->activeProfileName();
        sourceData = bank()->activeProfile()->dataToString();
    }
    ~Bench()
    {
        core.model->requestPaGainCalibrationStop();
        core.server.reset();
        core.model->injectConnectionForTest(nullptr);
        delete conn;
    }

    PaGainCalibrationService* service() { return core.model->paGainCalibrationService(); }
    PaProfileManager* bank() { return core.model->paProfileManager(); }
    SliceModel* slice() { return core.model->txBoundSlice(); }

    QJsonObject start(LoopbackTransport* app, const QString& bands = QStringLiteral("40m"))
    {
        return core.invoke(app, "startPaGainCalibration", {utf8("bands", bands)});
    }
    QJsonObject act(LoopbackTransport* app, const char* action)
    {
        return core.invoke(app, "paGainCalibration", {utf8("action", QString::fromLatin1(action))});
    }
    bool startAndKey()
    {
        const QJsonObject started = start(appA);
        if (!accepted(started)) {
            qWarning() << "start refused:" << reason(started);
            return false;
        }
        const QJsonObject went = act(appA, "go");
        if (!accepted(went) || !core.model->isTune()) {
            qWarning() << "Go did not key:" << reason(went) << service()->run().message();
            return false;
        }
        return true;
    }
    PaGainCalibrationStatus seenBy(LoopbackTransport* app)
    {
        return PaGainCalibrationStatus::fromJson(
                   latest(app->received(), QStringLiteral("radio"),
                          QStringLiteral("paGainCalibration")).toString())
            .value_or(PaGainCalibrationStatus{});
    }

    // The run is over, the radio is in receive, and the slice, the tune
    // power and the profile are as they were.
    void verifyEndedAndRestored()
    {
        QTRY_VERIFY(!service()->isActive());
        QTRY_VERIFY(!core.model->isTune());
        QTRY_VERIFY(!core.model->moxController()->isMox());
        QVERIFY(conn->mox.isEmpty() || !conn->mox.last());
        // A removed device's slice may already be closed.
        QTRY_VERIFY(core.model->sliceById(0) == nullptr
                    || core.model->sliceById(0)->frequency() == 14200000.0);
        QCOMPARE(core.model->transmitModel().tunePowerForBand(Band::Band40m), 30);
        QCOMPARE(bank()->activeProfileName(), source);
        QCOMPARE(bank()->profileByName(source)->dataToString(), sourceData);
        QVERIFY2(OperatorWording::isPlain(service()->run().message()),
                 qPrintable(service()->run().message()));
        // Nothing keys again by itself.
        QTest::qWait(50);
        QVERIFY(!core.model->isTune());
    }
};

} // namespace

class TstPaGainCalibrationStation : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // The Core keys TUNE as the device that started the run, only after its
    // Go, and every state reaches it.
    void theDeviceStartsAndTheCoreKeysAsIt()
    {
        Bench s;
        QVERIFY(admitted(s.appA));
        QCOMPARE(capability(s.appA->received(), QStringLiteral("paGainCalibrationVersion")), 1);
        const QJsonObject started = s.start(s.appA);
        QVERIFY2(accepted(started), qPrintable(reason(started)));
        QTRY_COMPARE(s.seenBy(s.appA).state, State::AwaitSteps);
        QCOMPARE(s.seenBy(s.appA).band, Band::Band40m);
        QVERIFY(!s.core.model->isTune());
        QVERIFY(!s.conn->mox.contains(true));
        QVERIFY(s.bank()->activeProfileName() != s.source);

        const QJsonObject went = s.act(s.appA, "go");
        QVERIFY2(accepted(went), qPrintable(reason(went)));
        QVERIFY2(s.core.model->isTune(), qPrintable(s.service()->run().message()));
        QCOMPARE(s.core.model->keyedBy().deviceId, s.a.key.fingerprint());
        QVERIFY(s.core.server->transmitHolder()->isHeldBy(s.a.key.fingerprint()));
        QTRY_COMPARE(s.seenBy(s.appA).state, State::StepsKeying);
        QCOMPARE(s.seenBy(s.appA).targetWatts, 10);
        QCOMPARE(s.core.model->sliceById(0)->frequency(), 7150000.0);

        QVERIFY(accepted(s.act(s.appA, "stop")));
        QCOMPARE(s.bank()->activeProfileName(), s.source);
        QTRY_VERIFY(!s.core.model->isTune());
    }

    // Only the session that started the run answers it, and nobody starts a
    // second one.
    void anotherDeviceCannotAnswerOrStart()
    {
        Bench s;
        QVERIFY(s.startAndKey());
        for (const char* action : {"go", "skip", "stop", "keep", "revert"}) {
            const QJsonObject refused = s.act(s.appB, action);
            QVERIFY(!accepted(refused));
            QCOMPARE(reason(refused), kOthers);
        }
        const QJsonObject second = s.start(s.appB);
        QVERIFY(!accepted(second));
        QVERIFY(!reason(second).isEmpty());
        QVERIFY(s.core.model->isTune());
        // The Core's own window may always stop it, but not answer it.
        QVERIFY(!s.core.model->paGainCalibrationMine());
        s.core.model->requestPaGainCalibrationSkip();
        QVERIFY(s.core.model->isTune());
        s.core.model->requestPaGainCalibrationStop();
        QTRY_VERIFY(!s.core.model->isTune());
        const QJsonObject none = s.act(s.appA, "go");
        QVERIFY(!accepted(none));
        QCOMPARE(reason(none), QStringLiteral("No PA gain calibration is running."));
        QVERIFY(!s.core.model->isTune());
    }

    void everyWayItEnds_data()
    {
        QTest::addColumn<QString>("how");
        QTest::addColumn<bool>("keyed");
        QTest::addColumn<QString>("words");
        const struct { const char* how; const char* words; } rows[] = {
            {"window closed", "Shack MacBook"},
            {"window quiet", "Shack MacBook"},
            {"remote transmit turned off", "Stopped"},
            {"device removed", ""},
            {"this desktop takes transmit", "took the transmitter"},
            {"PTT at the radio", "Stopped"},
            {"the device's own MOX", "Stopped"},
            {"Stop All TX", "Bench stop."},
            {"radio disconnected", "disconnected"},
        };
        for (const auto& row : rows) {
            QTest::addRow("%s, keyed", row.how)
                << QString::fromLatin1(row.how) << true << QString::fromLatin1(row.words);
            QTest::addRow("%s, at a prompt", row.how)
                << QString::fromLatin1(row.how) << false << QString::fromLatin1(row.words);
        }
    }

    // Each unkeys, puts the radio back and leaves the source profile as it
    // was. The press that ends a run transmits nothing.
    void everyWayItEnds()
    {
        QFETCH(QString, how);
        QFETCH(bool, keyed);
        QFETCH(QString, words);
        Bench s;
        RadioModel& model = *s.core.model;
        model.transmitModel().setTunePowerForBand(Band::Band40m, 30);
        if (keyed) {
            QVERIFY(s.startAndKey());
        } else {
            QVERIFY(accepted(s.start(s.appA)));
        }
        QVERIFY(s.service()->isActive());
        s.conn->mox.clear();

        if (how == QLatin1String("window closed")) {
            s.appA->closeLink(QStringLiteral("window closed"));
        } else if (how == QLatin1String("window quiet")) {
            // This device never sends a keepalive. The Core's clock is the
            // harness's, moved 50 ms a step.
            const qint64 from = s.core.now;
            while (s.service()->isActive() && s.core.now - from < 5000) {
                s.core.now += 50;
                QTest::qWait(50);
            }
            const qint64 silent = s.core.now - from;
            // Keyed, the run ends as soon as the Core holds the silent
            // device's RF, which leaves nothing to measure. At a prompt
            // there is no RF to hold, and it ends at the cut.
            const int limit = keyed ? RemoteTxWatchdog::kLinkHoldMs : RemoteTxWatchdog::kLinkCutMs;
            QVERIFY2(silent > limit - 100 && silent <= limit + 300,
                     qPrintable(QString::number(silent)));
            if (keyed) {
                words = QStringLiteral("the connection to the device running the calibration");
            }
        } else if (how == QLatin1String("remote transmit turned off")) {
            s.core.server->setRemoteTransmitAllowed(false);
        } else if (how == QLatin1String("device removed")) {
            QVERIFY(s.core.server->deviceStore()->remove(s.a.key.fingerprint()));
        } else if (how == QLatin1String("this desktop takes transmit")) {
            TransmitHolder* const holder = s.core.server->transmitHolder();
            bool taken = false;
            const TransmitHolder::TakeVerdict verdict = s.core.server->takeTransmitForStation(
                holder->epoch(), model.isTune(), [&taken](bool ok) { taken = ok; });
            QCOMPARE(verdict, TransmitHolder::TakeVerdict::AtOnce);
            QTRY_VERIFY(taken);
        } else if (how == QLatin1String("PTT at the radio")) {
            model.moxController()->onMicPttFromRadio(true);
        } else if (how == QLatin1String("the device's own MOX")) {
            const QJsonObject key = s.core.invoke(
                s.appA, "tx.key", {utf8("trigger", QStringLiteral("screen"))});
            QVERIFY(!accepted(key));
        } else if (how == QLatin1String("Stop All TX")) {
            model.stopAllTx(QStringLiteral("Bench stop."));
        } else {
            model.disconnectFromRadio();
        }
        QVERIFY(QTest::qWaitFor([&]() { return !s.service()->isActive(); }, 5000));
        // Not one key edge reached the radio.
        QVERIFY(!s.conn->mox.contains(true));
        const QString said = s.service()->run().message();
        QVERIFY2(said.contains(words), qPrintable(said));
        s.verifyEndedAndRestored();
        QVERIFY(!s.conn->mox.contains(true));
    }

    // The Core closing (or the daemon stopping) ends a device's run.
    void theCoreClosingEndsIt()
    {
        Bench s;
        s.core.model->transmitModel().setTunePowerForBand(Band::Band40m, 30);
        QVERIFY(s.startAndKey());
        s.core.server.reset();
        s.verifyEndedAndRestored();
    }

    // Finished bands: the device's keep answer keeps the new profile, and a
    // device that goes away with the question open gets its old one back.
    void theQuestionAboutFinishedBands()
    {
        for (const bool goes : {false, true}) {
            Bench s;
            PaGainCalTest::FakePaHost fake;
            s.service()->setHostForTest(&fake);
            const auto undo = qScopeGuard([&s]() {
                s.core.model->requestPaGainCalibrationStop();
                s.core.model->paGainCalibrationService()->answerKeep(false);
                s.service()->setHostForTest(nullptr);
            });
            PaGainCalibrationRun::Timings fast;
            fast.pollMs = 1;
            fast.capMs = 40;
            fast.pauseMs = 0;
            fast.agreement = 0.02;
            s.service()->setTimingsForTest(fast);
            fake.trueGain[int(Band::Band20m)] = 48.0;
            QVERIFY(accepted(s.start(s.appA, QStringLiteral("20m,17m"))));
            QVERIFY(accepted(s.act(s.appA, "go")));
            QTRY_COMPARE(s.service()->run().state(), State::AwaitFull);
            QVERIFY(accepted(s.act(s.appA, "go")));
            QTRY_COMPARE(s.service()->run().state(), State::AwaitSteps);
            QVERIFY(accepted(s.act(s.appA, "stop")));
            QCOMPARE(s.service()->run().state(), State::AskKeep);
            if (goes) {
                s.appA->closeLink(QStringLiteral("window closed"));
            } else {
                QVERIFY(accepted(s.act(s.appA, "keep")));
            }
            QTRY_COMPARE(s.service()->run().state(), State::Done);
            QVERIFY(fake.outcome.has_value());
            QCOMPARE(*fake.outcome, goes ? PaGainCalibrationHost::CopyOutcome::Revert
                                         : PaGainCalibrationHost::CopyOutcome::Keep);
        }
    }

    void refusedStartsChangeNothing_data()
    {
        QTest::addColumn<QString>("why");
        QTest::addColumn<QString>("words");
        QTest::newRow("Hermes Lite 2") << "hl2" << "Hermes Lite 2";
        QTest::newRow("ANAN-G2E") << "g2e" << "not available on this radio";
        QTest::newRow("remote transmit off") << "off" << "";
        QTest::newRow("receive-only Core") << "receiveOnly" << "";
        QTest::newRow("no radio") << "noRadio" << "";
        QTest::newRow("on the air") << "onAir" << "";
        QTest::newRow("another device holds transmit") << "holder" << "iPad";
    }

    void refusedStartsChangeNothing()
    {
        QFETCH(QString, why);
        QFETCH(QString, words);
        Bench s;
        RadioModel& model = *s.core.model;
        if (why == QLatin1String("hl2")) {
            makeRadio(s.core, HPSDRModel::HERMESLITE);
        } else if (why == QLatin1String("g2e")) {
            makeRadio(s.core, HPSDRModel::ANAN_G2E);
        } else if (why == QLatin1String("off")) {
            s.core.server->setRemoteTransmitAllowed(false);
        } else if (why == QLatin1String("receiveOnly")) {
            model.setReceiveOnlyStationPolicy(true);
        } else if (why == QLatin1String("noRadio")) {
            model.setConnectionStateForTest(ConnectionState::Disconnected);
        } else if (why == QLatin1String("onAir")) {
            QVERIFY(accepted(s.core.invoke(s.appA, "tx.key",
                                           {utf8("trigger", QStringLiteral("screen"))})));
            QVERIFY(model.moxController()->isMox());
        } else if (why == QLatin1String("holder")) {
            QVERIFY(accepted(s.core.invoke(s.appB, "tx.key",
                                           {utf8("trigger", QStringLiteral("screen"))})));
        }
        const QString active = s.bank()->activeProfileName();
        const QStringList names = s.bank()->profileNames();
        const QJsonObject refused = s.start(s.appA);
        QVERIFY(!accepted(refused));
        QVERIFY(!reason(refused).isEmpty());
        QVERIFY2(reason(refused).contains(words), qPrintable(reason(refused)));
        QVERIFY2(OperatorWording::isPlain(reason(refused)), qPrintable(reason(refused)));
        QVERIFY(!s.service()->isActive());
        QVERIFY(!model.isTune());
        QCOMPARE(s.bank()->activeProfileName(), active);
        QCOMPARE(s.bank()->profileNames(), names);
        QCOMPARE(s.core.model->sliceById(0)->frequency(), 14200000.0);
        model.stopAllTx(QStringLiteral("Test over."));
    }

    void unreadableRequestsAreRefused()
    {
        Bench s;
        for (const QString& bands : {QString(), QStringLiteral("40"), QStringLiteral("40m,40m"),
                                     QStringLiteral("2m"), QStringLiteral("40m,")}) {
            const QJsonObject refused = s.start(s.appA, bands);
            QVERIFY2(!accepted(refused), qPrintable(bands));
            QCOMPARE(reason(refused), kUnread);
        }
        QCOMPARE(reason(s.act(s.appA, "gogo")), kUnread);
        QCOMPARE(reason(s.core.invoke(s.appA, "startPaGainCalibration")), kUnread);
        QVERIFY(!s.service()->isActive());
    }

    // An app that did not ask for the feature is sent nothing of it.
    void onlyADeclaringPeerIsToldOfIt()
    {
        Bench s;
        Device c{QStringLiteral("iPhone"), QStringLiteral("phone")};
        s.core.pair(c);
        LoopbackTransport* plain = s.core.signIn(c, kTransmitter);
        QVERIFY(admitted(plain));
        QVERIFY(accepted(s.start(s.appA)));
        QTRY_COMPARE(s.seenBy(s.appA).state, State::AwaitSteps);
        QVERIFY(!capability(plain->received(), QStringLiteral("paGainCalibrationVersion")));
        for (const QByteArray& wire : plain->received()) {
            QVERIFY2(!wire.contains("paGainCalibration"), wire.constData());
        }
    }

    // A remote window makes the calls a local one does, keeps the run alive
    // while it runs, and is told when the run is its own.
    void aRemoteWindowRunsItOnTheCore()
    {
        Bench s;
        PaGainCalTest::FakePaHost fake;
        s.service()->setHostForTest(&fake);
        fake.frozenSample = true;  // stays keyed
        QElapsedTimer clock;
        clock.start();
        s.core.server->deviceSessions()->setClock([&clock]() { return clock.elapsed(); });
        const auto stopClock = qScopeGuard([&s]() {
            s.core.server->deviceSessions()->setClock([&s]() { return s.core.now; });
        });
        QTemporaryDir keyDir;
        const auto key = std::make_shared<const ClientDeviceIdentity>(
            ClientDeviceIdentity::loadOrCreate(keyDir.path()));
        PairedDevice record;
        record.id = key->fingerprint();
        record.publicKeySpki = key->publicKeySpki();
        record.name = QStringLiteral("Den PC");
        record.kind = QStringLiteral("computer");
        QVERIFY(s.core.server->deviceStore()->add(record));
        RadioModel remote(RadioModel::Role::Remote);
        QVERIFY(remote.paGainCalibrationUnavailableReason().contains(QStringLiteral("Core")));
        SettingsProxy proxy;
        StationClient client(&remote, &proxy);
        client.setDeviceIdentity(key, QStringLiteral("Den PC"), QStringLiteral("Den"));
        auto* stationEnd = new LoopbackTransport(QStringLiteral("station"), this);
        auto* windowEnd = new LoopbackTransport(QStringLiteral("window"), this);
        stationEnd->setPeerAddress(QStringLiteral("192.0.2.30"));
        windowEnd->setPeerCertificateSha256(s.core.certSha256());
        stationEnd->linkTo(windowEnd);
        client.startSession(windowEnd, QString(), QString(),
                            s.core.server->stationIdentity().fingerprint());
        s.core.server->acceptTransport(stationEnd);
        QVERIFY(QTest::qWaitFor([&client]() { return client.stationLinkReady(); }, 5000));
        QTRY_COMPARE(remote.paGainCalibrationUnavailableReason(), QString());

        QCOMPARE(remote.requestStartPaGainCalibration({Band::Band20m}), QString());
        QTRY_VERIFY(remote.paGainCalibrationMine());
        QTRY_COMPARE(remote.paGainCalibrationStatus().state, State::AwaitSteps);
        QVERIFY(!fake.keyed);
        remote.requestPaGainCalibrationGo();
        QTRY_COMPARE(remote.paGainCalibrationStatus().state, State::StepsKeying);
        QVERIFY(fake.keyed);
        // Longer than the Core waits for a quiet window: the window's
        // keepalives hold the run.
        QTest::qWait(RemoteTxWatchdog::kLinkCutMs + 700);
        QVERIFY2(fake.keyed, qPrintable(s.service()->run().message()));
        // Another window sees it and that it is not its own.
        QTRY_COMPARE(s.seenBy(s.appA).state, State::StepsKeying);

        QSignalSpy refused(&remote, &RadioModel::paGainCalibrationRefused);
        remote.requestPaGainCalibrationStop();
        QTRY_VERIFY(!fake.keyed);
        QTRY_COMPARE(remote.paGainCalibrationStatus().state, State::Done);
        QVERIFY(!remote.paGainCalibrationMine());
        QCOMPARE(refused.count(), 0);
        remote.requestPaGainCalibrationGo();
        QTRY_COMPARE(refused.count(), 1);

        // The window goes away in the middle of a step.
        QCOMPARE(remote.requestStartPaGainCalibration({Band::Band20m}), QString());
        QTRY_COMPARE(remote.paGainCalibrationStatus().state, State::AwaitSteps);
        remote.requestPaGainCalibrationGo();
        QTRY_VERIFY(fake.keyed);
        client.disconnectFromStation(QStringLiteral("window closed"));
        QTRY_VERIFY(!fake.keyed);
        QTRY_VERIFY(!s.service()->isActive());
        QVERIFY(remote.paGainCalibrationUnavailableReason().contains(QStringLiteral("Core")));
        s.service()->setHostForTest(nullptr);
    }

    // A Core from before this: the window says to update it.
    void anOlderCoreIsNamedAsTheReason()
    {
        RadioModel remote(RadioModel::Role::Remote);
        remote.setHpsdrModelForTest(HPSDRModel::ANVELINAPRO3);
        remote.setConnectionStateForTest(ConnectionState::Connected);
        Test::FakeStationLink link;
        remote.attachStation(&link);
        remote.setStationPaGainCalibrationVersion(0);
        QCOMPARE(remote.paGainCalibrationUnavailableReason(),
                 IStationLink::paGainCalibrationUnavailableReason());
        QVERIFY(!remote.requestStartPaGainCalibration({Band::Band20m}).isEmpty());
        remote.setHpsdrModelForTest(HPSDRModel::HERMESLITE);
        QVERIFY(remote.paGainCalibrationUnavailableReason().contains(
            QStringLiteral("Hermes Lite 2")));
    }

    void statusTextRoundTrips()
    {
        PaGainCalTest::FakePaHost fake;
        PaGainCalibrationRun run(&fake);
        QCOMPARE(run.start({Band::Band160m, Band::Band6m}), QString());
        const PaGainCalibrationStatus sent = PaGainCalibrationStatus::fromRun(run);
        const auto read = PaGainCalibrationStatus::fromJson(sent.toJson());
        QVERIFY(read.has_value());
        QCOMPARE(read->state, State::AwaitSteps);
        QCOMPARE(read->band, Band::Band160m);
        QCOMPARE(read->results.size(), sent.results.size());
        QCOMPARE(PaGainCalibrationStatus::bandsFromText(
                     PaGainCalibrationStatus::bandsToText({Band::Band160m, Band::Band6m})),
                 std::optional<QVector<Band>>({Band::Band160m, Band::Band6m}));
        QVERIFY(!PaGainCalibrationStatus::fromJson(QStringLiteral("[]")).has_value());
        run.stop();
    }
};

QTEST_GUILESS_MAIN(TstPaGainCalibrationStation)
#include "tst_pa_gain_calibration_station.moc"
