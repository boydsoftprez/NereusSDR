// no-port-check: NereusSDR-original. Thetis's loss-of-sync power-off
// (console.cs) is cited in RadioModel.cpp beside the code; this test
// translates no C#.
//
// TX safety (whole-branch review 2026-09-30): a lost radio link ends every
// transmission in the model, so the MOX button and the windows read unkeyed
// and nothing is left keyed for the connection's reconnect to resume.
//
//   1. MOX keyed: LinkLost leaves MOX, manual MOX, TUNE and two-tone off,
//      MOX and the relay go off to the connection, transmitStopped fires
//      once, and nothing keys the connection again.
//   2. TUNE keyed: the same.
//   3. Nothing keyed: LinkLost emits no stop.
//   4. The link back (Connected) does not key anything.
//   5. Fix round 1 (I1): while the link is lost, and through the reconnect
//      that follows, every key is refused with "The link to the radio is
//      down." (code interlock), MOX, TUN and 2TONE are locked with that
//      reason (VOX is not), and the model never shows TX; when the link is
//      back the lock lifts and a key reaches the connection.
//   6. Fix round 1 (I2): the link back pushes the PureSignal enable to the
//      connection again, whatever the protocol.
//   7. Follow-up (Minor 1): the operator's disconnect after a lost link
//      clears the lost-link lock, so the window no longer says the link is
//      down on a station disconnected on purpose.
//   8. Fix round 2: automatic recovery's retire (the Core's
//      retire-and-reconnect, the hosted GUI's retry) keeps the lock and its
//      reason through the Disconnected wait and the rebuilt link's
//      Connecting and Probing, refuses a key there, and lifts on Connected.
//   9. Fix round 2: the operator's disconnect made after such a retire, when
//      there is no connection left to tear down, still clears the lock.
//  10. Issue #434 follow-up: keyed, with a StepAttenuatorController wired as
//      MainWindow wires it, a link loss or the operator's disconnect still
//      ends with hardwareFlipped(false) (instant and real walk timers), the
//      controller puts the RX S-ATT back, and the next over saves afresh.
//      The disconnect's save, made while still keyed, stores the RX value;
//      a link loss saves nothing, and a disconnect after its unkey stores
//      the RX value too.
//  11. A link that comes back, rebuilt or in place as on Protocol 1, starts
//      with nothing armed: the radio's own PTT held since before the loss
//      keys only when it is pressed again, and VOX is off until the operator
//      turns it on.
//  12. A stop of the whole program (RadioConnection::noteSending) does the
//      same to whatever is keyed; one while receiving changes nothing.

#include <QtTest/QtTest>
#include <QCoreApplication>
#include <QScopeGuard>
#include <QSignalSpy>

#include "core/AppSettings.h"
#include "core/MoxController.h"
#include "core/RadioConnection.h"
#include "core/StepAttenuatorController.h"
#include "core/safety/TxRefusal.h"
#include "core/TwoToneController.h"
#include "core/TxChannel.h"
#include "core/WdspEngine.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

using namespace NereusSDR;

namespace {

// Records MOX and relay writes in order.
class MockConnection : public RadioConnection {
    Q_OBJECT
public:
    QStringList log;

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
    void setMox(bool on) override
    {
        log.append(on ? QStringLiteral("MOX on") : QStringLiteral("MOX off"));
    }
    void setTrxRelay(bool on) override
    {
        log.append(on ? QStringLiteral("relay on") : QStringLiteral("relay off"));
    }
    void setMicBoost(bool) override {}
    void setLineIn(bool) override {}
    void setMicTipRing(bool) override {}
    void setMicBias(bool) override {}
    void setLineInGain(int) override {}
    void setUserDigOut(quint8) override {}
    void setPuresignalRun(bool on) override
    {
        log.append(on ? QStringLiteral("PS on") : QStringLiteral("PS off"));
    }
    void setMicPTTDisabled(bool) override {}
    void setMicXlr(bool) override {}
    void setStateForTest(ConnectionState s) { setState(s); }
};

void pump(int passes = 8)
{
    for (int i = 0; i < passes; ++i) {
        QCoreApplication::processEvents();
    }
}

// A local model with a connected slice on 20 m USB, a mock connection, a TX
// channel wrapper with no WDSP channel behind it, two-tone ready to run, and
// MoxController's walk driven by processEvents.
struct Rig {
    RadioModel model;
    MockConnection conn;
    TxChannel tx{WdspEngine::kTxChannelId};

    Rig()
    {
        AppSettings::instance().clear();
        model.setCapsForTest(/*hasAlex=*/false);
        model.injectConnectionForTest(&conn);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.setTuneOffSettleMsForTest(0);
        model.addSlice();
        if (SliceModel* slice = model.activeSlice()) {
            slice->setDspMode(DSPMode::USB);
            slice->setFrequency(14'200'000.0);
        }
        model.injectTxChannelForTest(&tx);
        TwoToneController* twoTone = model.twoToneController();
        twoTone->setTxChannel(&tx);
        twoTone->setPowerOn(true);
        twoTone->setSettleDelaysMs(0, 0);
    }
    ~Rig()
    {
        model.twoToneController()->setTxChannel(nullptr);
        model.injectTxChannelForTest(nullptr);
        model.injectConnectionForTest(nullptr);
        AppSettings::instance().clear();
    }

    bool allOff()
    {
        return !model.mox()
            && !model.moxController()->isManualMox()
            && !model.isTune()
            && !model.twoToneController()->isActive()
            && !model.twoToneController()->isActivationInFlight();
    }
};

// The connection's clock for a stop of the whole program.
ProgramStopWatch::Time g_now{std::chrono::hours(1)};
ProgramStopWatch::Time testNow() { return g_now; }

} // namespace

class TestRadioModelLinkLostUnkey : public QObject {
    Q_OBJECT

    static void checkLinkLossUnkeys(Rig& rig)
    {
        QSignalSpy stopped(&rig.model, &RadioModel::transmitStopped);
        rig.conn.log.clear();

        rig.conn.setStateForTest(ConnectionState::LinkLost);
        rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);

        QVERIFY(rig.conn.log.size() >= 2);
        QCOMPARE(rig.conn.log.at(0), QStringLiteral("MOX off"));
        QCOMPARE(rig.conn.log.at(1), QStringLiteral("relay off"));
        QTRY_VERIFY_WITH_TIMEOUT(rig.allOff(), 5000);
        pump();
        QVERIFY(rig.allOff());
        QCOMPARE(rig.model.moxController()->state(), MoxState::Rx);
        QCOMPARE(stopped.count(), 1);
        QVERIFY(!stopped.at(0).at(0).toString().isEmpty());

        // The link comes back: still unkeyed, and nothing keyed the radio.
        rig.conn.setStateForTest(ConnectionState::Connected);
        rig.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        pump();
        QVERIFY(rig.allOff());
        QVERIFY2(!rig.conn.log.contains(QStringLiteral("MOX on")),
                 "nothing keyed the radio again after the link loss");
    }

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void linkLossUnkeysMox()
    {
        Rig rig;
        rig.model.moxController()->setMox(true);
        pump();
        QVERIFY(rig.model.mox());
        checkLinkLossUnkeys(rig);
    }

    void linkLossUnkeysTune()
    {
        Rig rig;
        rig.model.setTune(true);
        pump();
        QVERIFY(rig.model.isTune());
        QVERIFY(rig.model.mox());
        checkLinkLossUnkeys(rig);
    }

    void linkLossUnkeyedEmitsNoStop()
    {
        Rig rig;
        QSignalSpy stopped(&rig.model, &RadioModel::transmitStopped);
        rig.conn.log.clear();
        rig.conn.setStateForTest(ConnectionState::LinkLost);
        rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        pump();
        QCOMPARE(stopped.count(), 0);
        QVERIFY(!rig.conn.log.contains(QStringLiteral("MOX on")));
    }

    void outageRefusesEveryKeyWithItsReason()
    {
        Rig rig;
        MoxController* mox = rig.model.moxController();
        const QString reason = QStringLiteral("The link to the radio is down.");
        QSignalSpy downChanged(&rig.model, &RadioModel::radioLinkDownChanged);
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        QSignalSpy refused(mox, &MoxController::moxRefused);
        QSignalSpy moxState(mox, &MoxController::moxStateChanged);
        rig.conn.log.clear();

        rig.conn.setStateForTest(ConnectionState::LinkLost);
        rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        pump();
        QVERIFY(rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 1);
        QCOMPARE(downChanged.at(0).at(0).toBool(), true);

        // The windows' lock: MOX, TUN and 2TONE with the reason, not VOX.
        QVERIFY(rig.model.transmitButtonsLocked());
        QVERIFY(rig.model.transmitLockCoversMox());
        QVERIFY(!rig.model.transmitLockCoversVox());
        QCOMPARE(rig.model.transmitLockReasonAlongside(QString()), reason);
        // The refusal remote windows and the phone are sent.
        QCOMPARE(mox->transmitBlockReason(), reason);
        QCOMPARE(mox->transmitBlockRefusal().code, QByteArray(TxRefusals::kInterlock));
        QCOMPARE(mox->transmitBlockRefusal().text, reason);

        mox->setMox(true);
        pump();
        QCOMPARE(rejected.count(), 1);
        QCOMPARE(rejected.at(0).at(0).toString(), reason);
        QCOMPARE(refused.count(), 1);
        QVERIFY(!rig.model.mox());

        rig.model.setTune(true);
        pump();
        QVERIFY(!rig.model.isTune());
        QVERIFY(!rig.model.mox());

        // The reconnect under way (Connecting) still refuses.
        rig.conn.setStateForTest(ConnectionState::Connecting);
        rig.model.onConnectionStateChangedForTest(ConnectionState::Connecting);
        pump();
        QVERIFY(rig.model.isRadioLinkDown());
        mox->setMox(true);
        pump();
        QVERIFY(!rig.model.mox());

        for (const QList<QVariant>& args : moxState) {
            QVERIFY2(!args.at(0).toBool(), "the model showed TX during the outage");
        }
        QVERIFY2(!rig.conn.log.contains(QStringLiteral("MOX on")),
                 "a key reached the connection during the outage");

        // The link is back: the lock lifts and the next key goes out.
        rig.conn.setStateForTest(ConnectionState::Connected);
        rig.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        pump();
        QVERIFY(!rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 2);
        QCOMPARE(downChanged.at(1).at(0).toBool(), false);
        QVERIFY(!rig.model.transmitButtonsLocked());
        QVERIFY(mox->transmitBlockReason().isEmpty());

        mox->setMox(true);
        pump();
        QTRY_VERIFY_WITH_TIMEOUT(rig.model.mox(), 5000);
        QVERIFY(rig.conn.log.contains(QStringLiteral("MOX on")));
        mox->setMox(false);
        QTRY_VERIFY_WITH_TIMEOUT(rig.allOff(), 5000);
    }

    void linkBackPutsPureSignalEnableBack()
    {
        Rig rig;
        rig.model.transmitModel().setPureSigEnabled(true);
        pump();
        rig.conn.setStateForTest(ConnectionState::LinkLost);
        rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        pump();
        rig.conn.log.clear();

        rig.conn.setStateForTest(ConnectionState::Connected);
        rig.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        pump();
        QVERIFY2(rig.conn.log.contains(QStringLiteral("PS on")),
                 qPrintable(rig.conn.log.join(QStringLiteral(", "))));
        QVERIFY(!rig.conn.log.contains(QStringLiteral("PS off")));
    }

    void intentionalDisconnectReleasesDiscoveryConnectedMacExemption()
    {
        Rig rig;
        RadioDiscovery* discovery = rig.model.discovery();
        const QString connectedMac = QStringLiteral("AA:BB:CC:DD:EE:01");
        const QString savedMac = QStringLiteral("AA:BB:CC:DD:EE:02");
        RadioInfo connectedRadio;
        connectedRadio.macAddress = connectedMac;
        RadioInfo savedRadio;
        savedRadio.macAddress = savedMac;
        discovery->injectLastSeenForTest(connectedMac, connectedRadio, 0);
        discovery->injectLastSeenForTest(savedMac, savedRadio, 0);
        discovery->setSavedMacs({savedMac});
        discovery->setConnectedMac(connectedMac);
        QSignalSpy lost(discovery, &RadioDiscovery::radioLost);
        discovery->forceStaleCheckForTest();
        QCOMPARE(lost.count(), 0);

        int lostAtDisconnected = -1;
        connect(&rig.model, &RadioModel::connectionStateChanged, &rig.model,
                [&](ConnectionState state) {
                    if (state == ConnectionState::Disconnected) {
                        discovery->forceStaleCheckForTest();
                        lostAtDisconnected = lost.count();
                    }
                }, Qt::DirectConnection);

        rig.model.disconnectFromRadio();

        QCOMPARE(rig.model.connectionState(), ConnectionState::Disconnected);
        QCOMPARE(lostAtDisconnected, 1);
        QCOMPARE(lost.count(), 1);
        QCOMPARE(lost.at(0).at(0).toString(), connectedMac);
        const QList<RadioInfo> remaining = discovery->discoveredRadios();
        QCOMPARE(remaining.size(), 1);
        QCOMPARE(remaining.first().macAddress, savedMac);
    }

    void disconnectAfterLinkLossClearsTheLock()
    {
        Rig rig;
        const QString reason = QStringLiteral("The link to the radio is down.");
        QSignalSpy downChanged(&rig.model, &RadioModel::radioLinkDownChanged);
        rig.conn.setStateForTest(ConnectionState::LinkLost);
        rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        pump();
        QVERIFY(rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 1);

        // The operator's disconnect goes through teardownConnection, which
        // sets Disconnected itself and never reaches onConnectionStateChanged;
        // disconnectFromRadio lifts the lock after it.
        rig.model.disconnectFromRadio();
        pump();
        QCOMPARE(rig.model.connectionState(), ConnectionState::Disconnected);
        QVERIFY(!rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 2);
        QCOMPARE(downChanged.at(1).at(0).toBool(), false);
        QVERIFY(rig.model.transmitLockReasonAlongside(QString()) != reason);
        QVERIFY(rig.model.moxController()->transmitBlockReason() != reason);
        QVERIFY(!rig.model.moxController()->isRadioLinkDown());
    }

    void recoveryRetireKeepsTheLockUntilConnected()
    {
        MockConnection rebuilt;  // outlives the rig, which holds it last
        Rig rig;
        MoxController* mox = rig.model.moxController();
        const QString reason = QStringLiteral("The link to the radio is down.");
        QSignalSpy downChanged(&rig.model, &RadioModel::radioLinkDownChanged);
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        QSignalSpy moxState(mox, &MoxController::moxStateChanged);

        rig.conn.setStateForTest(ConnectionState::LinkLost);
        rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        pump();
        QVERIFY(rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 1);

        // The recovery retire: Disconnected, and the lock holds.
        rig.model.retireConnectionForRecovery();
        pump();
        QCOMPARE(rig.model.connectionState(), ConnectionState::Disconnected);
        QVERIFY(rig.model.connection() == nullptr);
        QVERIFY(rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 1);
        QCOMPARE(rig.model.transmitLockReasonAlongside(QString()), reason);
        QCOMPARE(mox->transmitBlockRefusal().text, reason);

        // The rebuilt link: Connecting then Probing, each still locked with
        // the reason a remote window is sent, and a key is refused.
        rebuilt.log.clear();
        rig.model.injectConnectionForTest(&rebuilt);
        for (const ConnectionState s : {ConnectionState::Connecting,
                                        ConnectionState::Probing}) {
            rebuilt.setStateForTest(s);
            rig.model.onConnectionStateChangedForTest(s);
            pump();
            QVERIFY(rig.model.isRadioLinkDown());
            QVERIFY(rig.model.transmitButtonsLocked());
            QCOMPARE(rig.model.transmitLockReasonAlongside(QString()), reason);
            QCOMPARE(mox->transmitBlockReason(), reason);
            QCOMPARE(mox->transmitBlockRefusal().code,
                     QByteArray(TxRefusals::kInterlock));
            QCOMPARE(mox->transmitBlockRefusal().text, reason);
            const int before = rejected.count();
            mox->setMox(true);
            pump();
            QCOMPARE(rejected.count(), before + 1);
            QCOMPARE(rejected.at(before).at(0).toString(), reason);
            QVERIFY(!rig.model.mox());
        }
        QCOMPARE(downChanged.count(), 1);
        for (const QList<QVariant>& args : moxState) {
            QVERIFY2(!args.at(0).toBool(), "the model showed TX during the recovery");
        }
        QVERIFY2(!rebuilt.log.contains(QStringLiteral("MOX on")),
                 "a key reached the rebuilt link before it was Connected");

        // Connected: the lock lifts and the next key is accepted. (The
        // retire released the slice's TX binding, which only a real
        // connectToRadio restores, so this harness checks the gate, not
        // the wire.)
        rebuilt.setStateForTest(ConnectionState::Connected);
        rig.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        pump();
        QVERIFY(!rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 2);
        QCOMPARE(downChanged.at(1).at(0).toBool(), false);
        QVERIFY(!rig.model.transmitButtonsLocked());
        QVERIFY(mox->transmitBlockReason().isEmpty());
        const int rejectedBefore = rejected.count();
        mox->setMox(true);
        QTRY_VERIFY_WITH_TIMEOUT(rig.model.mox(), 5000);
        QCOMPARE(rejected.count(), rejectedBefore);
        mox->setMox(false);
        QTRY_VERIFY_WITH_TIMEOUT(rig.allOff(), 5000);
    }

    void aRebuiltLinkKeysOnlyOnANewPress_data()
    {
        QTest::addColumn<bool>("held");
        QTest::addColumn<bool>("inPlace");
        QTest::newRow("PTT held through the loss") << true << false;
        QTest::newRow("PTT up") << false << false;
        QTest::newRow("PTT held through the loss, in place") << true << true;
        QTest::newRow("PTT up, in place") << false << true;
        QTest::newRow("PTT pressed during the loss, in place") << false << true;
    }

    void aRebuiltLinkKeysOnlyOnANewPress()
    {
        QFETCH(bool, held);
        QFETCH(bool, inPlace);
        MockConnection rebuilt;  // outlives the rig, which holds it last
        Rig rig;
        MoxController* const mox = rig.model.moxController();
        rig.model.transmitModel().setVoxEnabled(true);
        mox->onMicPttFromRadio(held);
        QTRY_COMPARE_WITH_TIMEOUT(rig.model.mox(), held, 5000);

        rig.conn.setStateForTest(ConnectionState::LinkLost);
        rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        QTRY_VERIFY_WITH_TIMEOUT(rig.allOff(), 5000);
        if (inPlace) {
            // Protocol 1 repeats the last level it read.
            mox->onMicPttFromRadio(held);
        } else {
            rig.model.retireConnectionForRecovery();
            rig.model.injectConnectionForTest(&rebuilt);
        }
        pump();
        QVERIFY(!rig.model.transmitModel().voxEnabled());
        (inPlace ? rig.conn : rebuilt).setStateForTest(ConnectionState::Connected);
        rig.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        if (QLatin1String(QTest::currentDataTag()).contains(QLatin1String("pressed during"))) {
            held = true;
        }

        // The radio repeats its PTT level in every status packet.
        for (int i = 0; i < 3; ++i) {
            mox->onMicPttFromRadio(held);
            pump();
            QVERIFY(!rig.model.mox());
        }
        mox->onMicPttFromRadio(false);
        pump();
        QVERIFY(!rig.model.mox());
        mox->onMicPttFromRadio(true);
        QTRY_VERIFY_WITH_TIMEOUT(rig.model.mox(), 5000);
        mox->onMicPttFromRadio(false);
        QTRY_VERIFY_WITH_TIMEOUT(rig.allOff(), 5000);
    }

    void aStopOfTheWholeProgram_data()
    {
        QTest::addColumn<QString>("key");
        QTest::addColumn<int>("stopMs");
        for (const char* key : {"MOX", "TUNE", "2-tone", "PTT at the radio", "receiving"}) {
            QTest::addRow("%s, 2050 ms", key) << QString(key) << 2050;
            QTest::addRow("%s, 600 ms", key) << QString(key) << 600;
        }
    }

    void aStopOfTheWholeProgram()
    {
        QFETCH(QString, key);
        QFETCH(int, stopMs);
        Rig rig;
        MoxController* const mox = rig.model.moxController();
        const bool keyed = key != QLatin1String("receiving");
        const bool ptt = key == QLatin1String("PTT at the radio");
        const bool ends = keyed && stopMs >= 1000;
        rig.conn.setSendClockForTest(&testNow);
        rig.conn.noteSending();
        rig.model.transmitModel().setVoxEnabled(true);
        if (key == QLatin1String("MOX")) { mox->setMox(true); }
        if (key == QLatin1String("TUNE")) { rig.model.setTune(true); }
        if (key == QLatin1String("2-tone")) { rig.model.twoToneController()->setActive(true); }
        mox->onMicPttFromRadio(ptt);
        QTRY_COMPARE_WITH_TIMEOUT(rig.model.mox(), keyed, 5000);
        QSignalSpy stopped(&rig.model, &RadioModel::transmitStopped);

        g_now += std::chrono::milliseconds(stopMs);
        rig.conn.noteSending();
        // Before anything on the main thread runs.
        QCOMPARE(rig.conn.transmitCut(), stopMs >= 1000);
        QTRY_VERIFY(!rig.conn.transmitCut());
        for (int i = 0; i < 3; ++i) {
            mox->onMicPttFromRadio(ptt);
            QTest::qWait(20);
        }
        QCOMPARE(stopped.count(), ends ? 1 : 0);
        QCOMPARE(rig.model.transmitModel().voxEnabled(), !ends);
        if (!ends) {
            QCOMPARE(rig.model.mox(), keyed);
            return;
        }
        QTRY_VERIFY_WITH_TIMEOUT(rig.allOff(), 5000);
        // A new press keys.
        mox->onMicPttFromRadio(false);
        pump();
        QVERIFY(!rig.model.mox());
        mox->onMicPttFromRadio(true);
        QTRY_VERIFY_WITH_TIMEOUT(rig.model.mox(), 5000);
        mox->onMicPttFromRadio(false);
        QTRY_VERIFY_WITH_TIMEOUT(rig.allOff(), 5000);
    }

    void operatorDisconnectAfterRetireClearsTheLock()
    {
        Rig rig;
        const QString reason = QStringLiteral("The link to the radio is down.");
        QSignalSpy downChanged(&rig.model, &RadioModel::radioLinkDownChanged);
        rig.conn.setStateForTest(ConnectionState::LinkLost);
        rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        pump();
        rig.model.retireConnectionForRecovery();
        pump();
        QVERIFY(rig.model.connection() == nullptr);
        QVERIFY(rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 1);

        // The operator's Disconnect while the Core waits to reconnect: there
        // is no connection for teardown to retire, and the lock still lifts.
        rig.model.disconnectFromRadio();
        pump();
        QCOMPARE(rig.model.connectionState(), ConnectionState::Disconnected);
        QVERIFY(!rig.model.isRadioLinkDown());
        QCOMPARE(downChanged.count(), 2);
        QCOMPARE(downChanged.at(1).at(0).toBool(), false);
        QVERIFY(rig.model.transmitLockReasonAlongside(QString()) != reason);
        QVERIFY(rig.model.moxController()->transmitBlockReason() != reason);
        QVERIFY(!rig.model.moxController()->isRadioLinkDown());
    }

    void keyedLinkLossOrDisconnectRestoresTheRxAttenuation_data()
    {
        QTest::addColumn<bool>("realTimers");
        QTest::addColumn<bool>("operatorDisconnect");
        QTest::newRow("instant timers, link loss") << false << false;
        QTest::newRow("instant timers, disconnect") << false << true;
        QTest::newRow("real timers, link loss") << true << false;
        QTest::newRow("real timers, disconnect") << true << true;
    }

    // Item 10: a StepAttenuatorController wired as MainWindow wires it (the
    // model's controller, hardwareFlipped through a queued connection, its
    // radio connection cleared at the disconnect).
    void keyedLinkLossOrDisconnectRestoresTheRxAttenuation()
    {
        QFETCH(bool, realTimers);
        QFETCH(bool, operatorDisconnect);
        const QString mac = QStringLiteral("aa:bb:cc:00:04:34");
        auto& s = AppSettings::instance();
        const QString bandKey = QStringLiteral("options/stepAtt/rx1Band/")
                                + bandKeyName(Band::Band20m);

        Rig rig;
        MoxController* mox = rig.model.moxController();
        if (realTimers) {
            mox->setTimerIntervals(30, 10, 0, 10, 20, 0);
        }
        StepAttenuatorController ctrl;
        ctrl.setTickTimerEnabled(false);
        ctrl.setBand(Band::Band20m);
        ctrl.loadSettings(mac);
        ctrl.setIsHpsdrBoard(false);
        ctrl.setAttOnTxEnabled(true);
        ctrl.setForceAttWhenPsOff(true);
        ctrl.setPsActive(false);
        ctrl.setCurrentDspMode(DSPMode::USB);
        ctrl.setTxAttenuationForBand(Band::Band20m, 20);
        ctrl.setRadioConnection(&rig.conn);
        ctrl.setAttenuation(5, 0);          // the operator's RX S-ATT
        NereusSDR::RadioInfo info;
        info.macAddress = mac;
        rig.model.setLastRadioInfoForTest(info);
        rig.model.setStepAttController(&ctrl);
        const auto unwire = qScopeGuard([&rig, &ctrl]() {
            rig.model.setStepAttController(nullptr);
            ctrl.setRadioConnection(nullptr);
        });
        QList<bool> flips;
        connect(mox, &MoxController::hardwareFlipped, &ctrl,
                [&flips, &ctrl](bool isTx) {
                    flips.append(isTx);
                    ctrl.onMoxHardwareFlipped(isTx);
                }, Qt::QueuedConnection);

        // Every row shares the MAC: a marker shows which save each row made.
        const QString valueKey = QStringLiteral("options/stepAtt/rx1Value");
        constexpr int kNotSaved = 99;
        s.setHardwareValue(mac, valueKey, QString::number(kNotSaved));
        s.setHardwareValue(mac, bandKey, QString::number(kNotSaved));

        mox->setMox(true);
        QTRY_VERIFY(rig.model.mox());
        QTRY_COMPARE(flips, (QList<bool>{true}));
        QCOMPARE(ctrl.attenuatorDb(), 31);   // force-31 (PS off + flag)

        if (operatorDisconnect) {
            // The teardown saves while keyed (checked below).
            rig.model.disconnectFromRadio();
            ctrl.setRadioConnection(nullptr);   // as MainWindow does
        } else {
            // A lost link saves nothing (no teardown); a later disconnect
            // does, after the unkey below.
            rig.conn.setStateForTest(ConnectionState::LinkLost);
            rig.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
            QCOMPARE(s.hardwareValue(mac, valueKey).toInt(), kNotSaved);
        }
        QTRY_COMPARE_WITH_TIMEOUT(flips.size(), 2, 5000);
        QCOMPARE(flips.last(), false);
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        pump();
        QCOMPARE(flips.size(), 2);
        QCOMPARE(ctrl.attenuatorDb(), 5);    // put back at the unkey
        if (!operatorDisconnect) {
            rig.model.disconnectFromRadio();
            ctrl.setRadioConnection(nullptr);
        }
        // Either save stored the RX value, never 31.
        QCOMPARE(s.hardwareValue(mac, valueKey).toInt(), 5);
        QCOMPARE(s.hardwareValue(mac, bandKey).toInt(), 5);

        // The unkey cleared what the key saved: the next over saves afresh
        // and comes back to the new RX value, not to 5.
        ctrl.setAttenuation(7, 0);
        ctrl.onMoxHardwareFlipped(true);
        QCOMPARE(ctrl.attenuatorDb(), 31);
        ctrl.onMoxHardwareFlipped(false);
        QCOMPARE(ctrl.attenuatorDb(), 7);
    }
};

QTEST_MAIN(TestRadioModelLinkLostUnkey)
#include "tst_radio_model_link_lost_unkey.moc"
