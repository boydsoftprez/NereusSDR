// no-port-check: NereusSDR-original.
// =================================================================
// tests/tst_antenna_kept.cpp  (NereusSDR)
// =================================================================
//
// iPhone app plan Task 75 (R-IOS-30; the several-devices design, ruling
// 5.11a, D61): the receive antenna stays put on a band crossing while
// another device listens through it.
//
// Band tracking's per-band antenna switch (RadioModel's frequency handler)
// gives a slice the new band's receive jack only when that does not take the
// antenna relays off a jack another device is listening on. A slice on the
// RX2 jack does not need the relays and holds nothing. Otherwise tuning goes
// ahead, the relay keeps the earlier band's receive antenna, and the person
// tuning is told (notice antennaKept). The new band's transmit antenna
// still applies at key-down, and the kept antenna comes back when the
// transmission ends. Once the other device has gone, the next crossing
// switches as always; nothing switches on its own when it leaves.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27: the transmit slice takes the new band's transmit antenna even
//               when the receive antenna is kept. J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
//   2026-12-27: the receive message sent at a kept crossing carries the new
//               band's transmit antenna. J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-12-22: a device without transverters is sent the 15-band lists. J.J.
//               Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: and when the transmit slice is closed under a key. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: the antenna stays with a listening device when transmit is
//               handed to a slice on another jack, and goes to that slice once
//               the device stops listening. J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
//   2026-12-22: a slice closed by another device's change; which slices are on
//               the kept antenna with "Use TX antenna for RX"; the listening
//               devices in a blocked slice's conflict. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22: the receive message sent at a kept crossing carries the new
//               band's transmit antenna; a slice added or closed keeps the
//               antenna too; which devices a receive pick asks; an Antenna
//               Control edit reaches saved layouts. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22: the transmit slice takes the new band's transmit antenna even
//               when the receive antenna is kept. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): what is kept is a receive jack.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: a receive antenna pick changes only its own slice. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-09-25: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), iPhone app plan Task 75 (R-IOS-30), with
//               AI-assisted implementation via Anthropic Claude Code.
//   2026-10-23: a device's antenna pick on its slice lands in the Core's
//               per-band antenna table for the slice's band, as a desktop
//               pick does (Setup's table is the only antenna store).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "MultiDeviceHarness.h"

#include <QSignalSpy>

#include "core/MoxController.h"
#include "core/DdcAssignment.h"
#include "core/DeviceLayoutStore.h"
#include "core/RadioConnection.h"
#include "core/StepAttenuatorController.h"
#include "core/accessories/AlexAntennaFacade.h"
#include "core/accessories/AlexController.h"
#include "models/Band.h"

namespace {

// Captures the antenna routing the model sends (tst_antenna_routing_model's
// fake): connected, so applyAlexAntennaForBand reaches it.
class RoutingConnection : public RadioConnection {
    Q_OBJECT
public:
    QList<AntennaRouting> calls;

    explicit RoutingConnection(QObject* parent = nullptr)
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
    void setMox(bool) override {}
    void setAntennaRouting(AntennaRouting r) override { calls.append(r); }
    void setWatchdogEnabled(bool enabled) override { m_watchdogEnabled = enabled; }
    void sendTxIq(const float*, int) override {}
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

const QByteArray kA("device-a");
const QByteArray kB("device-b");

// A model with an Alex, two receivers and two slices: A's slice 0 on 20 m
// (receiver 0), B's slice 1 on 15 m (receiver 1). Receive antennas: ANT1
// on 20 m and 15 m, ANT2 on 40 m, ANT3 on 80 m; transmit ANT2 on 40 m.
struct Bench {
    RadioModel model;
    RoutingConnection* connection = new RoutingConnection();

    explicit Bench(int adcs = 1, int streams = 2)
    {
        model.setCapsForTest(true);
        if (adcs > 1) {
            model.setWidebandTopologyForTest(adcs, adcs, adcs);
        }
        model.injectConnectionForTest(connection);
        model.configureStreamPool(streams, 5, 192000);
        AlexController& alex = model.alexControllerMutable();
        alex.setRxAnt(Band::Band40m, 2);
        alex.setRxAnt(Band::Band80m, 3);
        alex.setTxAnt(Band::Band40m, 2);
        model.addSlice(QStringLiteral("pan-0"));
        model.addSlice(QStringLiteral("pan-1"));
        // Placed while both are A's, so nothing is kept on the way; B's
        // last, then A's, so the relay ends on 20 m.
        model.sliceOwnership()->setOwner(0, kA);
        model.sliceOwnership()->setOwner(1, kA);
        // The slices were added to a connected model, so the radio's own band
        // tracking is wired. A second one from enableBandTrackingForTest
        // would run each crossing twice and hide what the first leaves undone.
        model.sliceById(1)->setFrequency(21074000.0);
        model.sliceById(0)->setFrequency(14074000.0);
        model.sliceOwnership()->setOwner(1, kB);
        connection->calls.clear();
    }

    ~Bench()
    {
        model.injectConnectionForTest(nullptr);
        delete connection;
    }

    SliceModel* a() { return model.sliceById(0); }
};

// A Protocol 2 ANAN-7000D with four slices on 20 m, whose Antenna Control row
// is ANT2: A's 0 on ANT2 (it holds the relays), A's 1 on ANT1, B's 2 on ANT2,
// and A's 3, which transmits, on the RX2 jack.
struct SharedRelays {
    RoutingConnection connection;
    RadioModel model;

    SharedRelays()
    {
        model.setBoardForTest(HPSDRHW::OrionMKII);
        RadioInfo info;
        info.protocol = ProtocolVersion::Protocol2;
        model.setLastRadioInfoForTest(info);
        model.injectConnectionForTest(&connection);
        model.configureStreamPool(5, 5, 192000);
        model.alexControllerMutable().setRxAnt(Band::Band20m, 2);
        for (const char* pan : {"pan-0", "pan-1", "pan-2", "pan-3"}) {
            model.addSlice(QString::fromLatin1(pan));
        }
        // Before the owners are set: the handoff is the station's own.
        model.requestTxHandoffToSlice(3);
        for (int id = 0; id < 4; ++id) {
            model.sliceOwnership()->setOwner(id, id == 2 ? kB : kA);
        }
        slice(3)->setRxJack(RxJack::Rx2);
        slice(1)->setRxJack(RxJack::Ant1);
        slice(2)->setRxJack(RxJack::Ant2);
        slice(0)->setRxJack(RxJack::Ant2);
    }
    ~SharedRelays() { model.injectConnectionForTest(nullptr); }

    SliceModel* slice(int id) { return model.sliceById(id); }
};

// Bench with a third slice: A's slice 2 on 40 m (receive and transmit ANT2),
// waiting while A's slice 0 transmits on 20 m and holds the relays on ANT1,
// which B's slice 1 listens on too.
struct HandoffBench : Bench {
    HandoffBench() : Bench(1, /*streams=*/3)
    {
        model.sliceOwnership()->setOwner(1, kA);
        const int id = model.addSlice(QStringLiteral("pan-2"));
        model.sliceOwnership()->setOwner(id, kA);
        c()->setFrequency(7074000.0);
        a()->setFrequency(14076000.0);
        model.sliceOwnership()->setOwner(1, kB);
        connection->calls.clear();
    }
    SliceModel* b() { return model.sliceById(1); }
    SliceModel* c() { return model.sliceById(2); }
    int rxAntOnRelays() const { return connection->calls.last().trxAnt; }
};

} // namespace

class TstAntennaKept : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        AppSettings::setProfileOverride(
            QStringLiteral("antenna-kept-%1").arg(QCoreApplication::applicationPid()));
        AppSettings::instance().clear();
    }

    void cleanupTestCase()
    {
        const QString path = AppSettings::instance().filePath();
        QFile::remove(path);
        QFile::remove(path + QStringLiteral(".bak"));
    }

    void init() { AppSettings::instance().clear(); }

    void theSetupIsTwoDevicesOnTheOneAdc()
    {
        Bench bench;
        QVERIFY(bench.model.sliceById(0)->streamIndex() >= 0);
        QVERIFY(bench.model.sliceById(1)->streamIndex() >= 0);
        QVERIFY(bench.model.sliceById(0)->streamIndex() != bench.model.sliceById(1)->streamIndex());
        QCOMPARE(bench.model.lastBand(), Band::Band20m);
    }

    void aCrossingWhileAnotherDeviceListensKeepsTheAntenna()
    {
        Bench bench;
        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
        bench.a()->setFrequency(7074000.0);
        // Tuning went ahead.
        QCOMPARE(bench.a()->frequency(), 7074000.0);
        QCOMPARE(bench.model.lastBand(), Band::Band40m);
        // The receive antenna was not touched, and the person tuning is told.
        // The transmit slice crossed, so its new transmit antenna goes out.
        QVERIFY(!bench.connection->calls.isEmpty());
        for (const AntennaRouting& r : std::as_const(bench.connection->calls)) {
            QVERIFY(!r.tx);
            QCOMPARE(r.trxAnt, 1);
            QCOMPARE(r.rxOnlyAnt, 0);
        }
        QCOMPARE(bench.connection->calls.last().txAnt, 2);
        QCOMPARE(bench.model.keptReceiveAntennaBandForTest(), std::optional<Band>(Band::Band20m));
        QCOMPARE(kept.size(), 1);
        QCOMPARE(kept.first().at(0).toInt(), 0);
        QCOMPARE(kept.first().at(1).toString(), QStringLiteral("ANT1"));
        QCOMPARE(kept.first().at(2).value<QList<QByteArray>>(), QList<QByteArray>{kB});
        QCOMPARE(bench.a()->rxAntenna(), QStringLiteral("ANT1"));
    }

    // PR 637: a slice tuned onto the station's band while the receive
    // antenna is kept takes only that band's transmit label. Its receive
    // label is left alone, as at a crossing: writing it would store the
    // kept antenna as the band's own.
    void aSliceTunedOntoTheStationsBandWhileKeptTakesOnlyItsTransmitLabel()
    {
        Bench bench;
        bench.a()->setFrequency(7074000.0);
        QCOMPARE(bench.model.keptReceiveAntennaBandForTest(), std::optional<Band>(Band::Band20m));
        SliceModel* const b = bench.model.sliceById(1);
        QCOMPARE(b->rxAntenna(), QStringLiteral("ANT1"));
        QCOMPARE(b->txAntenna(), QStringLiteral("ANT1"));
        b->setFrequency(7100000.0);   // onto 40 m, the station's band
        QCOMPARE(bench.model.lastBand(), Band::Band40m);
        QCOMPARE(b->txAntenna(), QStringLiteral("ANT2"));
        QCOMPARE(b->rxAntenna(), QStringLiteral("ANT1"));
        const AlexController& alex = bench.model.alexControllerMutable();
        QCOMPARE(alex.rxAnt(Band::Band40m), 2);
        QCOMPARE(alex.rxAnt(Band::Band15m), 1);
        QVERIFY(bench.model.keptReceiveAntennaBandForTest().has_value());
    }

    void theTransmitAntennaAppliesAtKeyDownAndTheKeptOneComesBack()
    {
        Bench bench;
        bench.a()->setFrequency(7074000.0);
        QVERIFY(bench.model.keptReceiveAntennaBandForTest().has_value());
        // Key-down: every MOX change re-routes the antennas; the new band's
        // transmit antenna (ANT2 on 40 m) goes on the relay.
        bench.model.applyAlexAntennaForBandForTest(Band::Band40m, true);
        QCOMPARE(bench.connection->calls.last().tx, true);
        QCOMPARE(bench.connection->calls.last().trxAnt, 2);
        QCOMPARE(bench.connection->calls.last().txAnt, 2);
        // Key-up: the kept receive antenna, not 40 m's ANT2.
        bench.model.applyAlexAntennaForBandForTest(Band::Band40m, false);
        QCOMPARE(bench.connection->calls.last().tx, false);
        QCOMPARE(bench.connection->calls.last().trxAnt, 1);
        QVERIFY(bench.model.keptReceiveAntennaBandForTest().has_value());
    }

    // The kept antenna is a receive antenna. Key-down writes the transmit
    // slice's own antenna into the band's Antenna Control row, so a slice
    // still naming the old band's would transmit on it and store it.
    void theTransmitSliceTakesTheNewBandsTransmitAntennaWhileKept()
    {
        Bench bench;
        AlexController& alex = bench.model.alexControllerMutable();
        alex.setTxAnt(Band::Band20m, 2);
        alex.setTxAnt(Band::Band40m, 1);
        QCOMPARE(bench.model.txBoundSlice(), bench.a());
        QCOMPARE(bench.a()->txAntenna(), QStringLiteral("ANT2"));
        bench.a()->setFrequency(7074000.0);
        QVERIFY(bench.model.keptReceiveAntennaBandForTest().has_value());

        bench.model.onMoxHardwareFlipped(true);
        QCOMPARE(bench.connection->calls.last().tx, true);
        QCOMPARE(bench.connection->calls.last().trxAnt, 1);
        QCOMPARE(bench.connection->calls.last().txAnt, 1);
        QCOMPARE(alex.txAnt(Band::Band40m), 1);
        QCOMPARE(alex.txAnt(Band::Band20m), 2);
    }

    void withNobodyElseListeningTheCrossingSwitches()
    {
        Bench bench;
        bench.model.sliceOwnership()->setOwner(1, kA);  // both slices A's own
        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
        bench.a()->setFrequency(7074000.0);
        QCOMPARE(kept.size(), 0);
        QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
        QVERIFY(!bench.connection->calls.isEmpty());
        QCOMPARE(bench.connection->calls.last().trxAnt, 2);
        QCOMPARE(bench.a()->rxAntenna(), QStringLiteral("ANT2"));
    }

    void aSliceNobodyOwnsDoesNotKeepIt()
    {
        Bench bench;
        bench.model.sliceOwnership()->setOwner(1, QByteArray());
        bench.a()->setFrequency(7074000.0);
        QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
        QCOMPARE(bench.connection->calls.last().trxAnt, 2);
    }

    void aCrossingOntoTheSameAntennaChangesNothingAndTellsNobody()
    {
        Bench bench;
        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
        bench.a()->setFrequency(18100000.0);  // 17 m, ANT1 like 20 m
        QCOMPARE(kept.size(), 0);
        QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
    }

    void theOtherDeviceLeavingSwitchesNothingUntilTheNextCrossing()
    {
        Bench bench;
        bench.a()->setFrequency(7074000.0);
        QVERIFY(bench.model.keptReceiveAntennaBandForTest().has_value());
        bench.connection->calls.clear();
        bench.model.removeSlice(1);
        // Nothing switches on its own.
        for (const AntennaRouting& r : std::as_const(bench.connection->calls)) {
            QCOMPARE(r.trxAnt, 1);
        }
        QVERIFY(bench.model.keptReceiveAntennaBandForTest().has_value());
        // The next crossing switches as always: to 80 m's ANT3.
        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
        bench.a()->setFrequency(3573000.0);
        QCOMPARE(kept.size(), 0);
        QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
        QCOMPARE(bench.connection->calls.last().trxAnt, 3);
        QCOMPARE(bench.a()->rxAntenna(), QStringLiteral("ANT3"));
    }

    void choosingTheCurrentBandsAntennaEndsTheKeeping()
    {
        Bench bench;
        bench.a()->setFrequency(7074000.0);
        QVERIFY(bench.model.keptReceiveAntennaBandForTest().has_value());
        bench.model.alexControllerMutable().setRxAnt(Band::Band40m, 3);
        QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
        QCOMPARE(bench.connection->calls.last().trxAnt, 3);
    }

    void onATwoAdcBoardOnlyAdc0sListenersKeepIt()
    {
        {
            // B on ADC1 (an EXT input): the ANT relay does not feed it.
            Bench bench(2);
            DdcAssignment routing{};
            routing.streamDdc[bench.model.sliceById(0)->streamIndex()] = 0;
            routing.streamDdc[bench.model.sliceById(1)->streamIndex()] = 1;
            routing.adcCtrl1 = 1 << 2;  // DDC1 -> ADC1
            bench.model.publishDdcAssignmentForTest(routing);
            QCOMPARE(bench.model.adcForStream(bench.model.sliceById(1)->streamIndex()), 1);
            bench.connection->calls.clear();
            bench.a()->setFrequency(7074000.0);
            QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
            QCOMPARE(bench.connection->calls.last().trxAnt, 2);
        }
        {
            // B on ADC0: kept.
            Bench bench(2);
            QCOMPARE(bench.model.adcForStream(bench.model.sliceById(1)->streamIndex()), 0);
            bench.a()->setFrequency(7074000.0);
            QCOMPARE(bench.model.keptReceiveAntennaBandForTest(),
                     std::optional<Band>(Band::Band20m));
        }
    }

    // The jack decides, not the band or the ADC: a listener on RX2 or waiting
    // for another jack loses nothing.
    void onlyAListenerOnTheHeldJackKeepsIt()
    {
        for (const RxJack jack : {RxJack::Rx2, RxJack::RxOnly1}) {
            Bench bench(2);   // two ADCs, each with its own filters
            bench.model.setBoardForTest(HPSDRHW::OrionMKII);
            RadioInfo info;
            info.protocol = ProtocolVersion::Protocol2;
            bench.model.setLastRadioInfoForTest(info);
            SliceModel* const b = bench.model.sliceById(1);
            b->setRxJack(jack);
            QCOMPARE(b->rxJack(), jack);
            QVERIFY(b->streamIndex() >= 0);
            bench.a()->setFrequency(7074000.0);
            QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
            QCOMPARE(bench.connection->calls.last().trxAnt, 2);
            QCOMPARE(b->receiveConflict().blocked, jack != RxJack::Rx2);
        }
    }

    // While a jack is kept, the slices on it hear it; a slice picked onto
    // another is the operator's choice and ends the keeping.
    void aSliceOnTheKeptJackIsNotBlocked()
    {
        Bench bench;
        bench.a()->setFrequency(7074000.0);
        QCOMPARE(bench.a()->rxJack(), RxJack::Ant1);
        QVERIFY(!bench.a()->receiveConflict().blocked);
        QVERIFY(!bench.model.sliceById(1)->receiveConflict().blocked);
        bench.a()->setRxJack(RxJack::Ant2);
        QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
        QCOMPARE(bench.connection->calls.last().trxAnt, 2);
        QVERIFY(bench.model.sliceById(1)->receiveConflict().blocked);
    }

    // A slice tuned onto the station's band while the antenna is kept is on the
    // kept one, not on its old band's.
    void aSliceOnAnotherJackTakesTheKeptOneOnTheStationsBand()
    {
        Bench bench(1, /*streams=*/3);
        SliceModel* const c = bench.model.sliceById(bench.model.addSlice(QStringLiteral("pan-2")));
        QVERIFY(c);
        bench.model.sliceOwnership()->setOwner(c->sliceIndex(), kA);
        c->setFrequency(3573000.0);
        c->setRxJack(RxJack::Ant3);
        QCOMPARE(c->rxJack(), RxJack::Ant3);
        QVERIFY(c->receiveConflict().blocked);
        bench.a()->setFrequency(14076000.0);
        bench.a()->setFrequency(7074000.0);
        QCOMPARE(bench.model.keptReceiveAntennaBandForTest(), std::optional<Band>(Band::Band20m));
        c->setFrequency(7100000.0);
        QCOMPARE(c->rxJack(), RxJack::Ant1);
        QVERIFY(!c->receiveConflict().blocked);
        QVERIFY(c->streamIndex() >= 0);
        QCOMPARE(bench.model.keptReceiveAntennaBandForTest(), std::optional<Band>(Band::Band20m));
        QCOMPARE(bench.connection->calls.last().trxAnt, 1);
    }

    // Ruling 5.11a for a slice added: it would have first call on the relays,
    // and another device listens on them.
    void addingASliceWhileAnotherDeviceListensKeepsTheAntenna()
    {
        SharedRelays bench;
        QCOMPARE(bench.model.txBoundSlice(), bench.slice(3));
        bench.model.removeSlice(0);
        bench.slice(1)->setRxJack(RxJack::Ant1);
        bench.slice(2)->setRxJack(RxJack::Ant1);
        QCOMPARE(bench.connection.calls.last().trxAnt, 1);
        bench.connection.calls.clear();
        QByteArray told;
        connect(&bench.model, &RadioModel::receiveAntennaKept, &bench.model,
                [&](int id, const QString& antenna, const QList<QByteArray>& listeners) {
                    QCOMPARE(antenna, QStringLiteral("ANT1"));
                    QCOMPARE(listeners, QList<QByteArray>{kB});
                    told = bench.model.sliceOwnership()->mark(id).subject();
                });
        int id = -1;
        {
            const SliceOwnership::CreatorScope creator(bench.model.sliceOwnership(), kA);
            id = bench.model.addSlice(QStringLiteral("pan-0"));  // on 20 m's ANT2
        }
        QCOMPARE(id, 0);
        // The person who added it is told, and the new slice hears ANT1 too.
        QCOMPARE(told, kA);
        QCOMPARE(bench.slice(0)->rxJack(), RxJack::Ant1);
        for (const AntennaRouting& r : std::as_const(bench.connection.calls)) {
            QCOMPARE(r.trxAnt, 1);
        }
        QVERIFY(!bench.slice(2)->receiveConflict().blocked);
        QVERIFY(bench.model.keptReceiveAntennaBandForTest().has_value());
    }

    // And for a slice closed: the one next in line is on another antenna.
    void closingASliceWhileAnotherDeviceListensKeepsTheAntenna()
    {
        SharedRelays bench;
        QCOMPARE(bench.model.txBoundSlice(), bench.slice(3));
        QCOMPARE(bench.connection.calls.last().trxAnt, 2);
        QVERIFY(bench.slice(1)->receiveConflict().blocked);
        bench.connection.calls.clear();
        QByteArray told;
        connect(&bench.model, &RadioModel::receiveAntennaKept, &bench.model,
                [&](int id, const QString& antenna, const QList<QByteArray>& listeners) {
                    QCOMPARE(antenna, QStringLiteral("ANT2"));
                    QCOMPARE(listeners, QList<QByteArray>{kB});
                    told = bench.model.sliceOwnership()->mark(id).subject();
                });
        bench.model.removeSlice(0);
        QCOMPARE(told, kA);
        for (const AntennaRouting& r : std::as_const(bench.connection.calls)) {
            QCOMPARE(r.trxAnt, 2);
        }
        QVERIFY(!bench.slice(2)->receiveConflict().blocked);
        QVERIFY(bench.slice(1)->receiveConflict().blocked);
    }

    // With nobody else on it, closing the slice moves the relays at once.
    void closingASliceWithNobodyElseOnItsAntennaSwitches()
    {
        SharedRelays bench;
        QCOMPARE(bench.model.txBoundSlice(), bench.slice(3));
        bench.slice(2)->setRxJack(RxJack::Ant3);
        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
        bench.model.removeSlice(0);
        QCOMPARE(kept.size(), 0);
        QCOMPARE(bench.connection.calls.last().trxAnt, 1);
    }

    // B's change closes A's slice 0. A's other slice listens on the same
    // antenna, so it stays, and A is the one listening.
    void aSliceClosedByAnotherDeviceKeepsItsOwnersAntenna()
    {
        SharedRelays bench;
        bench.model.sliceOwnership()->setOwner(1, kB);
        bench.model.sliceOwnership()->setOwner(2, kA);
        bench.connection.calls.clear();
        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
        bench.model.removeSlice(0, kB);
        QCOMPARE(kept.size(), 1);
        QCOMPARE(kept.first().at(1).toString(), QStringLiteral("ANT2"));
        QCOMPARE(kept.first().at(2).value<QList<QByteArray>>(), QList<QByteArray>{kA});
        for (const AntennaRouting& r : std::as_const(bench.connection.calls)) {
            QCOMPARE(r.trxAnt, 2);
        }
        QVERIFY(!bench.slice(2)->receiveConflict().blocked);
        QVERIFY(bench.slice(1)->receiveConflict().blocked);
    }

    // The other way: only B's own slice listens on it, so B's change moves it.
    void aSliceClosedByTheOnlyListeningDeviceSwitches()
    {
        SharedRelays bench;
        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
        bench.model.removeSlice(0, kB);
        QCOMPARE(kept.size(), 0);
        QVERIFY(!bench.model.keptReceiveAntennaBandForTest().has_value());
        QCOMPARE(bench.connection.calls.last().trxAnt, 1);
        QVERIFY(bench.slice(2)->receiveConflict().blocked);
    }

    // With "Use TX antenna for RX" a slice on another band can name the kept
    // jack and still need another antenna. Keeping changes nothing for it; a
    // slice tuned while the antenna is kept is on the kept one.
    void onlyASliceTunedOntoTheKeptAntennaIsOnIt()
    {
        SharedRelays bench;
        AlexController& alex = bench.model.alexControllerMutable();
        alex.setTxAnt(Band::Band20m, 2);
        alex.setTxAnt(Band::Band40m, 3);
        alex.setTxAnt(Band::Band80m, 1);
        bench.slice(1)->setFrequency(7074000.0);
        bench.slice(1)->setRxJack(RxJack::Ant2);
        bench.slice(0)->setFrequency(14076000.0);
        alex.setUseTxAntForRx(true);
        QCOMPARE(bench.slice(1)->rxJack(), bench.slice(2)->rxJack());
        const ReceiveConflict before = bench.slice(1)->receiveConflict();
        QVERIFY(before.blocked);
        QCOMPARE(before.wanted, RxJack::Ant3);
        const int keyBefore = bench.model.inputKeyForSlice(*bench.slice(1));

        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
        bench.model.removeSlice(0);
        QCOMPARE(kept.size(), 1);
        QVERIFY(bench.slice(1)->receiveConflict().blocked);
        QCOMPARE(bench.slice(1)->receiveConflict().wanted, RxJack::Ant3);
        QCOMPARE(bench.slice(1)->receiveConflict().held, RxJack::Ant2);
        QVERIFY(bench.slice(1)->receiveConflict().keptForListeners);
        QCOMPARE(bench.model.inputKeyForSlice(*bench.slice(1)), keyBefore);

        bench.slice(1)->setFrequency(3573000.0);
        QCOMPARE(kept.size(), 2);
        QVERIFY(!bench.slice(1)->receiveConflict().blocked);
        QCOMPARE(bench.model.inputKeyForSlice(*bench.slice(1)),
                 bench.model.inputKeyForSlice(*bench.slice(2)));
    }

    // The conflict names the devices the antenna is kept for, except the
    // blocked slice's own, and follows them.
    void aBlockedSliceIsToldWhoTheAntennaIsKeptFor()
    {
        SharedRelays bench;
        bench.model.setListeningDeviceName([](const QByteArray& device) {
            return device == kA ? QStringLiteral("the iPhone") : QStringLiteral("the iPad");
        });
        QVERIFY(bench.slice(1)->receiveConflict().blocked);
        QVERIFY(!bench.slice(1)->receiveConflict().keptForListeners);
        bench.model.removeSlice(0);
        QVERIFY(bench.slice(1)->receiveConflict().keptForListeners);
        QCOMPARE(bench.slice(1)->receiveConflict().listenerNames,
                 QStringList{QStringLiteral("the iPad")});
        bench.model.sliceOwnership()->setOwner(1, kB);
        QVERIFY(bench.slice(1)->receiveConflict().blocked);
        QVERIFY(!bench.slice(1)->receiveConflict().keptForListeners);
        QVERIFY(bench.slice(1)->receiveConflict().listenerNames.isEmpty());
    }

    // JJ, 2026-12-22: the transmit slice wins except over another device that
    // is listening.
    void handingTransmitOverKeepsTheListeningDevicesAntenna()
    {
        HandoffBench bench;
        bench.model.setListeningDeviceName(
            [](const QByteArray&) { return QStringLiteral("the iPad"); });
        QCOMPARE(bench.model.txBoundSlice(), bench.a());
        QCOMPARE(bench.c()->rxJack(), RxJack::Ant2);
        QVERIFY(!bench.b()->receiveConflict().blocked);
        QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);

        QVERIFY(bench.model.txSliceArbiter()->requestHandoff(2));
        QCOMPARE(bench.model.txBoundSlice(), bench.c());
        QVERIFY(!bench.connection->calls.isEmpty());
        for (const AntennaRouting& r : std::as_const(bench.connection->calls)) {
            QCOMPARE(r.trxAnt, 1);
        }
        // Its own band's transmit antenna goes with it.
        QCOMPARE(bench.connection->calls.last().txAnt, 2);
        QCOMPARE(kept.size(), 1);
        QCOMPARE(kept.first().at(0).toInt(), 2);
        QCOMPARE(kept.first().at(1).toString(), QStringLiteral("ANT1"));
        QCOMPARE(kept.first().at(2).value<QList<QByteArray>>(), QList<QByteArray>{kB});
        QVERIFY(!bench.b()->receiveConflict().blocked);
        const ReceiveConflict waiting = bench.c()->receiveConflict();
        QVERIFY(waiting.blocked);
        QCOMPARE(waiting.wanted, RxJack::Ant2);
        QCOMPARE(waiting.held, RxJack::Ant1);
        QCOMPARE(waiting.listenerNames, QStringList{QStringLiteral("the iPad")});
    }

    // Keyed it transmits on its own antenna, and the relays go back to the
    // kept one after, not to the transmit slice's.
    void afterAHandoffATransmissionEndsOnTheKeptAntenna()
    {
        HandoffBench bench;
        QVERIFY(bench.model.txSliceArbiter()->requestHandoff(2));
        bench.model.onMoxHardwareFlipped(true);
        QCOMPARE(bench.connection->calls.last().tx, true);
        QCOMPARE(bench.connection->calls.last().trxAnt, 2);
        QCOMPARE(bench.connection->calls.last().txAnt, 2);
        bench.model.onMoxHardwareFlipped(false);
        QCOMPARE(bench.connection->calls.last().tx, false);
        QCOMPARE(bench.rxAntOnRelays(), 1);
        QVERIFY(bench.c()->receiveConflict().blocked);
        // Its transmit antenna picked on the band the station is on, too.
        bench.c()->setFrequency(7076000.0);
        bench.c()->setTxAntenna(QStringLiteral("ANT3"));
        QCOMPARE(bench.connection->calls.last().txAnt, 3);
        QCOMPARE(bench.rxAntOnRelays(), 1);
    }

    void theTransmitSliceGetsItsAntennaWhenTheDeviceStopsListening()
    {
        for (const QString& how : {QStringLiteral("closes"), QStringLiteral("other jack"),
                                   QStringLiteral("no longer its slice")}) {
            AppSettings::instance().clear();   // the last bench's antennas
            HandoffBench bench;
            QVERIFY(bench.model.txSliceArbiter()->requestHandoff(2));
            QCOMPARE(bench.rxAntOnRelays(), 1);
            if (how == QLatin1String("closes")) {
                bench.model.removeSlice(1);
            } else if (how == QLatin1String("other jack")) {
                bench.b()->setRxJack(RxJack::Ant3);
            } else {
                bench.model.sliceOwnership()->setOwner(1, kA);
            }
            QVERIFY2(!bench.model.keptReceiveAntennaBandForTest().has_value(), qPrintable(how));
            QCOMPARE(bench.rxAntOnRelays(), 2);
            QVERIFY(!bench.c()->receiveConflict().blocked);
        }
    }

    // Tuning to another band on the same antenna is still listening on it.
    void theListeningDeviceMayTuneAfterAHandoff()
    {
        HandoffBench bench;
        QVERIFY(bench.model.txSliceArbiter()->requestHandoff(2));
        bench.b()->setFrequency(18100000.0);
        QCOMPARE(bench.rxAntOnRelays(), 1);
        QVERIFY(!bench.b()->receiveConflict().blocked);
        QVERIFY(bench.c()->receiveConflict().blocked);
        // Onto a band on another antenna it stays on this one, as A's slice 0
        // listens on it as well (ruling 5.11a), and is told.
        bench.b()->setFrequency(7074000.0);
        QCOMPARE(bench.rxAntOnRelays(), 1);
        QVERIFY(!bench.b()->receiveConflict().blocked);
        QVERIFY(bench.c()->receiveConflict().blocked);
        // With nobody else there it leaves, and the transmit slice's antenna
        // is on the relays.
        bench.model.removeSlice(0);
        bench.b()->setFrequency(18100000.0);
        bench.b()->setFrequency(7074000.0);
        QCOMPARE(bench.rxAntOnRelays(), 2);
        QVERIFY(!bench.c()->receiveConflict().blocked);
    }

    // Closing the transmit slice hands transmit over first. The closed slice
    // itself is not listening, and its own device is the one told.
    void closingTheTransmitSliceKeepsTheListeningDevicesAntenna()
    {
        {
            HandoffBench bench;
            bench.model.sliceOwnership()->setTransmitHolder(kA);
            QList<QByteArray> told;
            connect(&bench.model, &RadioModel::receiveAntennaKept, &bench.model,
                    [&](int id, const QString&, const QList<QByteArray>& listeners) {
                        QCOMPARE(listeners, QList<QByteArray>{kB});
                        told.append(bench.model.sliceOwnership()->mark(id).subject());
                    });
            bench.model.removeSlice(0);
            QCOMPARE(bench.model.txBoundSlice(), bench.c());
            QCOMPARE(told, QList<QByteArray>{kA});
            QCOMPARE(bench.rxAntOnRelays(), 1);
            QCOMPARE(bench.connection->calls.last().txAnt, 2);
            QVERIFY(bench.c()->receiveConflict().blocked);
        }
        {
            // Transmit goes to B's slice on ANT3; only the closed one was on
            // ANT1.
            HandoffBench bench;
            bench.b()->setRxJack(RxJack::Ant3);
            QSignalSpy kept(&bench.model, &RadioModel::receiveAntennaKept);
            bench.model.removeSlice(0);
            QCOMPARE(bench.model.txBoundSlice(), bench.b());
            QCOMPARE(kept.size(), 0);
            QCOMPARE(bench.rxAntOnRelays(), 3);
        }
    }

    // Closed under a key, the next slice transmits only once the radio is in
    // receive, and the antenna stays all the same.
    void closingItUnderAKeyKeepsTheListeningDevicesAntenna()
    {
        HandoffBench bench;
        bench.model.sliceOwnership()->setTransmitHolder(kA);
        QList<QByteArray> told;
        connect(&bench.model, &RadioModel::receiveAntennaKept, &bench.model,
                [&](int id, const QString&, const QList<QByteArray>& listeners) {
                    QCOMPARE(listeners, QList<QByteArray>{kB});
                    told.append(bench.model.sliceOwnership()->mark(id).subject());
                });
        MoxController* const mox = bench.model.moxController();
        mox->setTimerIntervals(0, 0, 0, 50, 50, 0);
        mox->setMox(true);
        QTRY_COMPARE(mox->state(), MoxState::Tx);
        QCoreApplication::processEvents();
        bench.connection->calls.clear();
        bench.model.removeSlice(0);
        QVERIFY(!mox->isMox());
        QCOMPARE(bench.connection->calls.size(), 0);
        QTRY_COMPARE(bench.model.txBoundSlice(), bench.c());
        QCOMPARE(mox->state(), MoxState::Rx);
        for (const AntennaRouting& r : std::as_const(bench.connection->calls)) {
            QCOMPARE(r.trxAnt, 1);
        }
        QCOMPARE(told, QList<QByteArray>{kA});
        QCOMPARE(bench.connection->calls.last().txAnt, 2);
        QVERIFY(bench.c()->receiveConflict().blocked);
    }

    // A receive pick reaches another slice only by taking the relays from it.
    void aPickReachesOnlyTheSlicesThatLoseTheRelays()
    {
        Bench bench;
        SliceModel* const b = bench.model.sliceById(1);
        QCOMPARE(bench.model.slicesLosingRelaysTo(*bench.a(), RxJack::Ant2), QList<int>{1});
        QCOMPARE(bench.model.slicesLosingRelaysTo(*bench.a(), RxJack::Ant1), QList<int>{});
        QCOMPARE(bench.model.slicesLosingRelaysTo(*b, RxJack::Ant2), QList<int>{});
        // Every band transmits on ANT1 here, so with "Use TX antenna for RX"
        // the pick changes nothing the relays do.
        bench.model.alexControllerMutable().setUseTxAntForRx(true);
        QCOMPARE(bench.model.slicesLosingRelaysTo(*bench.a(), RxJack::Ant2), QList<int>{});
    }

    // An Antenna Control edit puts the row back for every slice, the ones
    // saved for a device that is away included.
    void anAntennaControlEditReachesTheSavedLayouts()
    {
        Bench bench;
        const QString mac = QStringLiteral("AA:BB:CC:DD:EE:01");
        RadioInfo info;
        info.macAddress = mac;
        bench.model.setLastRadioInfoForTest(info);
        AppSettings& settings = AppSettings::instance();
        SavedSlice saved;
        saved.id = 1;
        saved.frequencyHz = 7074000.0;
        saved.settings.insert(QStringLiteral("Slice/Band40m/RxJack"), QStringLiteral("Ant3"));
        saved.settings.insert(QStringLiteral("Slice/Band20m/RxJack"), QStringLiteral("Ant3"));
        QVERIFY(DeviceLayoutStore::append(settings, mac, kB, saved, 5));
        bench.model.alexControllerMutable().setRxAnt(Band::Band40m, 1);
        const QList<SavedSlice> after = DeviceLayoutStore::load(settings, mac, kB);
        QCOMPARE(after.size(), 1);
        QVERIFY(!after.first().settings.contains(QStringLiteral("Slice/Band40m/RxJack")));
        QVERIFY(after.first().settings.contains(QStringLiteral("Slice/Band20m/RxJack")));
    }

    // Over the link: the other device is asked only when its slice would lose
    // the antenna.
    void aDevicesReceivePickAsksOnlyWhenAnotherWouldLoseTheAntenna()
    {
        Core core;
        core.model->setBoardForTest(HPSDRHW::OrionMKII);
        core.model->setCapsForTest(true);
        core.model->configureStreamPool(5, 5, 192000);
        RoutingConnection connection;
        core.model->injectConnectionForTest(&connection);
        const auto unplug = qScopeGuard([&core] { core.model->injectConnectionForTest(nullptr); });
        core.model->wireSliceSignalsForTest();
        core.model->sliceById(0)->setFrequency(14074000.0);
        Device a;
        Device b(QStringLiteral("Grant's iPad"), QStringLiteral("tablet"), QStringLiteral("Grant's iPad"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a);
        LoopbackTransport* appB = core.signIn(b);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));
        const int bSlice = core.model->sliceOwnership()->ownedBy(b.key.fingerprint()).first();
        core.model->sliceById(bSlice)->setFrequency(21074000.0);
        QVERIFY(core.model->sliceById(bSlice)->streamIndex() >= 0);
        QCOMPARE(core.model->txBoundSlice(), core.model->sliceById(0));

        const auto pick = [](LoopbackTransport* app, int slice, const QString& antenna, quint32 id) {
            app->sendText(SessionMessages::encode(SessionMessages::propertyWrite(
                "slice:" + QByteArray::number(slice), {utf8("rxAntenna", antenna)}, id)));
            const bool answered =
                QTest::qWaitFor([app, id]() { return !propertyResult(app, id).isEmpty(); }, 5000);
            Q_UNUSED(answered);
            return propertyResult(app, id).value(QStringLiteral("results")).toArray().first()
                .toObject().value(QStringLiteral("accepted")).toBool(false);
        };
        // B waits for the relays on ANT2: A's slice keeps ANT1.
        QVERIFY(pick(appB, bSlice, QStringLiteral("ANT2"), 61));
        QVERIFY(pick(appB, bSlice, QStringLiteral("ANT1"), 62));
        QCOMPARE(countOfType(appB->received(), 0, QStringLiteral("confirm.request")), 0);
        // A's slice transmits, so its pick moves the relays off B's.
        QVERIFY(!pick(appA, 0, QStringLiteral("ANT2"), 63));
        QTRY_COMPARE(countOfType(appA->received(), 0, QStringLiteral("confirm.request")), 1);
        QCOMPARE(core.model->sliceById(0)->rxJack(), RxJack::Ant1);
    }

    // ── Over the link: the person tuning gets antennaKept ────────────────

    void thePersonTuningIsToldAndWithTheOtherGoneTheNextCrossingSwitches()
    {
        Core core;
        core.model->setCapsForTest(true);
        core.model->configureStreamPool(2, 5, 192000);
        AlexController& alex = core.model->alexControllerMutable();
        alex.setRxAnt(Band::Band40m, 2);
        alex.setRxAnt(Band::Band80m, 3);
        core.model->sliceById(0)->setFrequency(14074000.0);
        core.model->enableBandTrackingForTest();
        Device a;
        Device b(QStringLiteral("Grant's iPad"), QStringLiteral("tablet"), QStringLiteral("Grant's iPad"));
        core.pair(a);
        core.pair(b);
        LoopbackTransport* appA = core.signIn(a);
        LoopbackTransport* appB = core.signIn(b);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));
        const int bSlice = core.model->sliceOwnership()->ownedBy(b.key.fingerprint()).first();
        core.model->sliceById(bSlice)->setFrequency(21074000.0);  // 15 m, ANT1 like 20 m
        QVERIFY(core.model->sliceById(bSlice)->streamIndex() >= 0);
        QCOMPARE(countOfType(appB->received(), 0, QStringLiteral("notice")), 0);

        appA->sendText(SessionMessages::encode(
            SessionMessages::propertyWrite("slice:0", {f64("frequency", 7074000.0)}, 41)));
        QTRY_VERIFY(!propertyResult(appA, 41).isEmpty());
        QCOMPARE(propertyResult(appA, 41).value(QStringLiteral("results")).toArray().first()
                     .toObject().value(QStringLiteral("accepted")).toBool(false),
                 true);
        QTRY_COMPARE(countOfType(appA->received(), 0, QStringLiteral("notice")), 1);
        const QJsonObject told = ofType(appA->received(), QStringLiteral("notice")).first();
        QCOMPARE(told.value(QStringLiteral("kind")).toString(), QStringLiteral("antennaKept"));
        QCOMPARE(told.value(QStringLiteral("reason")).toString(),
                 QStringLiteral("The antenna stays on ANT1 while Grant's iPad listens on it."));
        QCOMPARE(told.value(QStringLiteral("takeBack")).toBool(true), false);
        QVERIFY(!told.contains(QStringLiteral("byName")));
        QCOMPARE(told.value(QStringLiteral("slices")).toArray().first().toObject()
                     .value(QStringLiteral("sliceId")).toInt(),
                 0);
        // The sentence around the name is plain.
        QVERIFY(OperatorWording::isPlain(told.value(QStringLiteral("reason")).toString()
                                             .remove(QStringLiteral("Grant's iPad"))));
        QCOMPARE(countOfType(appB->received(), 0, QStringLiteral("notice")), 0);

        // B leaves; its slice closes (A holds a place). The next crossing
        // switches, with no notice.
        QCOMPARE(core.invoke(appB, "session.leave").value(QStringLiteral("accepted")).toBool(false),
                 true);
        QTRY_VERIFY(core.model->sliceOwnership()->ownedBy(b.key.fingerprint()).isEmpty());
        QVERIFY(core.model->keptReceiveAntennaBandForTest().has_value());
        appA->sendText(SessionMessages::encode(
            SessionMessages::propertyWrite("slice:0", {f64("frequency", 3573000.0)}, 42)));
        QTRY_VERIFY(!propertyResult(appA, 42).isEmpty());
        QVERIFY(!core.model->keptReceiveAntennaBandForTest().has_value());
        QCOMPARE(core.model->sliceById(0)->rxAntenna(), QStringLiteral("ANT3"));
        QTest::qWait(3 * StationServer::kDefaultDeltaFlushMs);
        QCOMPARE(countOfType(appA->received(), 0, QStringLiteral("notice")), 1);
    }

    // B takes the receiver of A's slice that holds the antenna relays. A's
    // other slice listens on the same antenna, so it stays there; B, who
    // caused it, is told, and so is B's slice waiting for another antenna.
    void takingAReceiverKeepsTheAntennaItsOwnersOtherSliceIsOn()
    {
        Core core;
        core.model->setBoardForTest(HPSDRHW::OrionMKII);
        RadioInfo info;
        info.protocol = ProtocolVersion::Protocol2;
        core.model->setLastRadioInfoForTest(info);
        core.model->configureStreamPool(5, 6, 192000);
        RoutingConnection connection;
        core.model->injectConnectionForTest(&connection);
        const auto unplug = qScopeGuard([&core] { core.model->injectConnectionForTest(nullptr); });
        for (const char* pan : {"pan-1", "pan-2", "pan-3"}) {
            core.model->addSlice(QString::fromLatin1(pan));
        }
        // Before anyone signs in: the handoff is the Core's own.
        QVERIFY(core.model->requestTxHandoffToSlice(3));
        core.model->sliceById(0)->setFrequency(14074000.0);
        core.model->sliceById(1)->setFrequency(21074000.0);
        core.model->sliceById(2)->setFrequency(18100000.0);
        core.model->sliceById(3)->setFrequency(28074000.0);
        core.model->sliceById(3)->setRxJack(RxJack::Rx2);
        core.model->sliceById(2)->setRxJack(RxJack::Ant2);
        core.model->sliceById(0)->setRxJack(RxJack::Ant2);
        Device a;
        Device b(QStringLiteral("iPad"), QStringLiteral("tablet"));
        core.pair(a);
        core.pair(b);
        QVERIFY(admitted(core.signIn(a)));
        LoopbackTransport* const appB = core.signIn(b);
        QVERIFY(admitted(appB));
        SliceOwnership* const ownership = core.model->sliceOwnership();
        const QList<int> own = ownership->ownedBy(b.key.fingerprint());
        QCOMPARE(own.size(), 1);
        core.model->sliceById(own.first())->setFrequency(3573000.0);
        ownership->setOwner(1, b.key.fingerprint());
        ownership->setOwner(3, b.key.fingerprint());
        QCOMPARE(ownership->ownedBy(a.key.fingerprint()), (QList<int>{0, 2}));
        QCOMPARE(connection.calls.last().trxAnt, 2);
        const int taken = core.model->sliceById(0)->streamIndex();

        // Every receiver is in use, so B's new slice asks which to take.
        QVERIFY(!core.invoke(appB, "addSliceOnPan", {utf8("panId", QStringLiteral("pan-b2"))})
                     .value(QStringLiteral("accepted")).toBool(true));
        QTRY_COMPARE(countOfType(appB->received(), 0, QStringLiteral("confirm.request")), 1);
        const QJsonObject ask = ofType(appB->received(), QStringLiteral("confirm.request")).first();
        int choice = -1;
        for (const QJsonValue& value : ask.value(QStringLiteral("choices")).toArray()) {
            if (value.toObject().value(QStringLiteral("streamIndex")).toInt(-1) == taken) {
                choice = value.toObject().value(QStringLiteral("choice")).toInt(-1);
            }
        }
        QVERIFY2(choice >= 0, QJsonDocument(ask).toJson().constData());
        const QJsonObject done = core.invoke(appB, "confirm.proceed",
            {int64("id", ask.value(QStringLiteral("id")).toInteger()), int64("choice", choice)});
        QVERIFY2(done.value(QStringLiteral("accepted")).toBool(false),
                 QJsonDocument(done).toJson().constData());

        QVERIFY(core.model->keptReceiveAntennaBandForTest().has_value());
        QCOMPARE(connection.calls.last().trxAnt, 2);
        QVERIFY(!core.model->sliceById(2)->receiveConflict().blocked);
        const ReceiveConflict waiting = core.model->sliceById(1)->receiveConflict();
        QVERIFY(waiting.blocked);
        QVERIFY(waiting.keptForListeners);
        const auto antennaNotices = [appB] {
            QStringList reasons;
            for (const QJsonObject& notice : ofType(appB->received(), QStringLiteral("notice"))) {
                if (notice.value(QStringLiteral("kind")).toString()
                    == QLatin1String("antennaKept")) {
                    reasons.append(notice.value(QStringLiteral("reason")).toString());
                }
            }
            return reasons;
        };
        QTRY_COMPARE(antennaNotices().size(), 1);
        QCOMPARE(waiting.listenerNames.size(), 1);
        // One name for the device in both sentences.
        QCOMPARE(antennaNotices().first(),
                 QStringLiteral("The antenna stays on ANT2 while %1 listens on it.")
                     .arg(waiting.listenerNames.first()));
        QVERIFY(waiting.listenerNames.first().contains(QStringLiteral("Phone"),
                                                       Qt::CaseInsensitive));
    }

    // Remote parity with the desktop: a device's antenna pick on its slice
    // goes through the same slice setters and RadioModel handlers. The
    // receive pick is that slice's alone and is remembered for its band. The
    // transmit pick lands in Setup's antenna table, in the row for the
    // slice's band, and leaves the other bands' rows alone.
    void aDevicesAntennaPicksLandOnItsSliceAndItsBand()
    {
        // The Core publishes its table (alexAntennas) with a step
        // attenuator, as tst_radio_bound_antenna_rows sets it up.
        StepAttenuatorController step;
        step.setTickTimerEnabled(false);
        Core core;
        core.model->setStepAttController(&step);
        core.model->setBoardForTest(HPSDRHW::OrionMKII);  // Alex ANT1 to ANT3
        core.model->setCapsForTest(true);
        // A Core with a radio: the slice's handlers are wired at connect.
        auto connection = std::make_unique<RoutingConnection>();
        core.model->injectConnectionForTest(connection.get());
        const auto unplug = qScopeGuard([&core] { core.model->injectConnectionForTest(nullptr); });
        core.model->wireSliceSignalsForTest();
        AlexController& alex = core.model->alexControllerMutable();
        alex.setRxAnt(Band::Band40m, 2);
        alex.setTxAnt(Band::Band40m, 2);
        core.model->sliceById(0)->setFrequency(14074000.0);
        Device a;
        Device b(QStringLiteral("Grant's iPad"), QStringLiteral("tablet"), QStringLiteral("Grant's iPad"));
        core.pair(a);
        core.pair(b);
        // Today's phones: they read the Core's per-band rows (2 m included).
        const QHash<QByteArray, int> rows{{"deviceAuth", 1}, {"sessionHolder", 1},
                                          {"radioAntennaRows", 1}, {"band2m", 1}};
        LoopbackTransport* appA = core.signIn(a, rows);
        LoopbackTransport* appB = core.signIn(b, rows);
        QVERIFY(admitted(appA));
        QVERIFY(admitted(appB));

        // A's pick on its own slice; with B signed in the change may wait
        // for A's yes, which A gives.
        // A write held for a question is answered by the question it raised:
        // a confirm.request that arrived after the write, not the wording of
        // its reason. With no new question the result stands, and the
        // caller's QVERIFY2 reports it.
        const auto pick = [&](const char* property, quint32 id) {
            const qsizetype questionsBefore =
                ofType(appA->received(), QStringLiteral("confirm.request")).size();
            appA->sendText(SessionMessages::encode(SessionMessages::propertyWrite(
                "slice:0", {utf8(property, QStringLiteral("ANT3"))}, id)));
            const bool answered =
                QTest::qWaitFor([appA, id]() { return !propertyResult(appA, id).isEmpty(); }, 5000);
            Q_UNUSED(answered);
            const QJsonArray results =
                propertyResult(appA, id).value(QStringLiteral("results")).toArray();
            QJsonObject result = results.isEmpty() ? QJsonObject{} : results.first().toObject();
            const QList<QJsonObject> questions =
                ofType(appA->received(), QStringLiteral("confirm.request"));
            if (!result.value(QStringLiteral("accepted")).toBool(false)
                && questions.size() > questionsBefore) {
                result = core.invoke(appA, "confirm.proceed",
                    {int64("id", questions.last().value(QStringLiteral("id")).toInteger()),
                     int64("choice", -1)});
            }
            return result;
        };
        for (const auto& [property, id] :
             {std::pair<const char*, quint32>{"rxAntenna", 51}, {"txAntenna", 52}}) {
            const QJsonObject result = pick(property, id);
            QVERIFY2(result.value(QStringLiteral("accepted")).toBool(false),
                     qPrintable(result.value(QStringLiteral("reason")).toString()));
        }
        QTRY_COMPARE(core.model->sliceById(0)->rxJack(), RxJack::Ant3);
        QCOMPARE(AppSettings::instance().value(QStringLiteral("Slice0/Band20m/RxJack")).toString(),
                 QStringLiteral("Ant3"));
        QCOMPARE(alex.rxAnt(Band::Band20m), 1);
        QTRY_COMPARE(alex.txAnt(Band::Band20m), 3);
        QCOMPARE(alex.rxAnt(Band::Band40m), 2);
        QCOMPARE(alex.txAnt(Band::Band40m), 2);
        // The other device sees the changed table: the Core's alexAntennas
        // object reaches it with the new row. (A's own changes are withheld
        // from A's view by design, ruling 5.7 in StationServer.) Neither
        // knows the transverters' bands, so the list stops at 2 m.
        const AlexAntennaFacade* table = core.model->alexAntennaFacade();
        QTRY_COMPARE(latest(appB->received(), QStringLiteral("alexAntennas"),
                            QStringLiteral("rxAntennas")).toString(),
                     table->rxAntennas().section(QLatin1Char(','), 0, 14));
        QTRY_COMPARE(latest(appB->received(), QStringLiteral("alexAntennas"),
                            QStringLiteral("txAntennas")).toString(),
                     table->txAntennas().section(QLatin1Char(','), 0, 14));
    }
};

QTEST_GUILESS_MAIN(TstAntennaKept)
#include "tst_antenna_kept.moc"
