// =================================================================
// tests/tst_first_receiver_arbiter.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. Which slice the receive antenna relays
// serve (FirstReceiverArbiter), what RadioModel sends for it and when, and
// what the slices that do not hear their own jack are told.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: the transmit antenna a new slice, a receive message and an
//               Antenna Control edit give; antennas shared under "Use TX
//               antenna for RX". J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code.
//   2026-12-22: Transverters (VHF0-VHF13): first version. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <functional>

#include "core/AppSettings.h"
#include "core/RadioConnection.h"
#include "core/RadioDiscovery.h"
#include "core/RxJack.h"
#include "core/accessories/AlexController.h"
#include "models/Band.h"
#include "models/FirstReceiverArbiter.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

constexpr double k80mHz = 3700000.0;
constexpr double k40mHz = 7100000.0;

class RoutingConnection : public RadioConnection {
    Q_OBJECT
public:
    QList<AntennaRouting> calls;

    RoutingConnection() { setState(ConnectionState::Connected); }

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

// A Protocol 2 ANAN-7000D (BYPS, EXT1, XVTR, RX2; two ADCs) with slices A,
// B and C on 80 m, every one on ANT1. A transmits.
struct Bench {
    RoutingConnection connection;
    RadioModel model;
    SliceModel* a{nullptr};
    SliceModel* b{nullptr};
    SliceModel* c{nullptr};

    Bench()
    {
        model.setBoardForTest(HPSDRHW::OrionMKII);
        RadioInfo info;
        info.protocol = ProtocolVersion::Protocol2;
        model.setLastRadioInfoForTest(info);
        for (const char* pan : {"pan-0", "pan-1", "pan-2"}) {
            model.addSlice(QString::fromLatin1(pan));
        }
        model.setActiveSlice(0);
        a = model.sliceById(0);
        b = model.sliceById(1);
        c = model.sliceById(2);
        model.injectConnectionForTest(&connection);
        model.enableBandTrackingForTest();
        c->setFrequency(k80mHz);
        b->setFrequency(k80mHz);
        a->setFrequency(k80mHz);
        connection.calls.clear();
    }
    ~Bench() { model.injectConnectionForTest(nullptr); }

    const AntennaRouting& last() const { return connection.calls.last(); }
    AlexController& alex() { return model.alexControllerMutable(); }
};

ArbiterSlice on(int index, RxJack jack, bool isTx = false, bool bound = true)
{
    return {index, jack, jack != RxJack::Rx2, isTx, bound};
}

} // namespace

class TestFirstReceiverArbiter : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // ── The rule itself ──────────────────────────────────────────────────

    void theTransmitSliceThenTheLowestIndexOwnsTheRelays()
    {
        QCOMPARE(firstReceiverOwner({}, std::nullopt), -1);
        QCOMPARE(firstReceiverOwner({on(1, RxJack::RxOnly2), on(0, RxJack::Ant1)}, std::nullopt), 0);
        QCOMPARE(firstReceiverOwner({on(0, RxJack::Ant1), on(1, RxJack::RxOnly2, true)},
                                    std::nullopt), 1);
        QCOMPARE(firstReceiverOwner({on(0, RxJack::Rx2), on(1, RxJack::Ant2)}, std::nullopt), 1);
        // A transmit slice on RX2 does not need the relays.
        QCOMPARE(firstReceiverOwner({on(0, RxJack::Rx2, true), on(1, RxJack::Ant2)},
                                    std::nullopt), 1);
        QCOMPARE(firstReceiverOwner({on(0, RxJack::Rx2)}, std::nullopt), -1);
        QCOMPARE(firstReceiverOwner({on(0, RxJack::Ant1, true, false), on(1, RxJack::Ant2)},
                                    std::nullopt), 1);
    }

    void aKeptJackWinsOverBoth()
    {
        const QVector<ArbiterSlice> slices{on(0, RxJack::Ant2), on(1, RxJack::Ant3, true),
                                           on(2, RxJack::Ant1)};
        QCOMPARE(firstReceiverOwner(slices, RxJack::Ant1), 2);
        QCOMPARE(firstReceiverOwner(slices, RxJack::RxOnly1), -1);
    }

    // ── What the slices are told ─────────────────────────────────────────

    void theLowestSliceHoldsWhenTheTransmitSliceNeedsNoRelay()
    {
        Bench bench;
        QVERIFY(bench.model.requestTxHandoffToSlice(2));
        bench.c->setRxJack(RxJack::Rx2);
        QCOMPARE(bench.c->rxJack(), RxJack::Rx2);
        QSignalSpy told(bench.b, &SliceModel::receiveConflictChanged);
        bench.b->setRxJack(RxJack::RxOnly2);
        QCOMPARE(told.size(), 1);
        QCOMPARE(bench.b->receiveConflict(),
                 (ReceiveConflict{true, RxJack::RxOnly2, RxJack::Ant1, 0, false}));
        QVERIFY(!bench.a->receiveConflict().blocked);
        QVERIFY(!bench.c->receiveConflict().blocked);
        QCOMPARE(bench.last().trxAnt, 1);
        QCOMPARE(bench.last().rxOnlyAnt, 0);
    }

    void theTransmitSliceTakesTheRelays()
    {
        Bench bench;
        bench.b->setRxJack(RxJack::RxOnly2);
        bench.connection.calls.clear();
        QVERIFY(bench.model.requestTxHandoffToSlice(1));
        QVERIFY(!bench.connection.calls.isEmpty());
        QCOMPARE(bench.last().rxOnlyAnt, 2);
        QVERIFY(bench.last().rxOut);
        QCOMPARE(bench.a->receiveConflict(),
                 (ReceiveConflict{true, RxJack::Ant1, RxJack::RxOnly2, 1, true}));
        QCOMPARE(bench.b->receiveConflict(), ReceiveConflict{});
    }

    void aSliceOnRx2IsNeverBlocked()
    {
        Bench bench;
        bench.model.removeSlice(2);
        bench.a->setRxJack(RxJack::Rx2);
        bench.b->setRxJack(RxJack::Ant2);
        QCOMPARE(bench.last().trxAnt, 2);
        QVERIFY(!bench.a->receiveConflict().blocked);
        QVERIFY(!bench.b->receiveConflict().blocked);
    }

    // EXT1 is on the second ADC in the jack table, and still needs its relay.
    void aLoneSliceOnExt1GetsItsRelay()
    {
        Bench bench;
        bench.model.removeSlice(2);
        bench.model.removeSlice(1);
        bench.connection.calls.clear();
        bench.a->setRxJack(RxJack::RxOnly2);
        QCOMPARE(bench.connection.calls.size(), 1);
        QCOMPARE(bench.last().rxOnlyAnt, 2);
        QCOMPARE(bench.last().trxAnt, 1);
        QVERIFY(bench.last().rxOut);
        QVERIFY(!bench.last().tx);
        QVERIFY(!bench.a->receiveConflict().blocked);
    }

    // ── What makes it run ────────────────────────────────────────────────

    void aBandChangeRoutesOnce()
    {
        Bench bench;
        bench.alex().setRxAnt(Band::Band40m, 3);
        bench.connection.calls.clear();
        bench.a->setFrequency(k40mHz);
        QCOMPARE(bench.connection.calls.size(), 1);
        QCOMPARE(bench.last().trxAnt, 3);
        QVERIFY(bench.b->receiveConflict().blocked);
        // Another slice on its own band leaves A's antenna.
        bench.connection.calls.clear();
        bench.b->setRxJack(RxJack::Ant2);
        bench.b->setFrequency(14200000.0);
        QVERIFY(!bench.connection.calls.isEmpty());
        for (const AntennaRouting& r : std::as_const(bench.connection.calls)) {
            QCOMPARE(r.trxAnt, 3);
        }
    }

    void addingAndRemovingASliceRoutes()
    {
        Bench bench;
        bench.b->setRxJack(RxJack::RxOnly1);
        bench.connection.calls.clear();
        const int id = bench.model.addSlice(QStringLiteral("pan-0"));
        QVERIFY(id > 2);
        QVERIFY(!bench.connection.calls.isEmpty());
        QCOMPARE(bench.last().rxOnlyAnt, 0);
        bench.connection.calls.clear();
        // The transmit slice closes; whoever takes over gets the relays.
        bench.model.removeSlice(0);
        QVERIFY(!bench.connection.calls.isEmpty());
        const SliceModel* tx = bench.model.txBoundSlice();
        QVERIFY(tx);
        QCOMPARE(bench.last().rxOnlyAnt, tx == bench.b ? 1 : 0);
        QVERIFY(!tx->receiveConflict().blocked);
    }

    void theReturnToReceiveRoutesOnceAndKeyedNothingDoes()
    {
        Bench bench;
        bench.model.onMoxHardwareFlipped(true);
        QCOMPARE(bench.connection.calls.size(), 1);
        QVERIFY(bench.last().tx);
        bench.connection.calls.clear();
        bench.a->setRxJack(RxJack::RxOnly1);
        QVERIFY(bench.connection.calls.isEmpty());
        QVERIFY(bench.b->receiveConflict().blocked);
        bench.model.onMoxHardwareFlipped(false);
        QCOMPARE(bench.connection.calls.size(), 1);
        QVERIFY(!bench.last().tx);
        QCOMPARE(bench.last().rxOnlyAnt, 1);
    }

    void connectingRoutes()
    {
        Bench bench;
        bench.a->setRxJack(RxJack::Ant2);
        bench.connection.calls.clear();
        bench.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        QVERIFY(!bench.connection.calls.isEmpty());
        QCOMPARE(bench.last().trxAnt, 2);
    }

    void eachAntennaControlFlagRoutesOnce()
    {
        Bench bench;
        const std::vector<std::function<void(AlexController&)>> flags{
            [](AlexController& alex) { alex.setRxOutOnTx(true); },
            [](AlexController& alex) { alex.setRxOutOverride(true); },
            [](AlexController& alex) { alex.setUseTxAntForRx(true); },
            [](AlexController& alex) { alex.setXvtrActive(true); },
        };
        for (const auto& set : flags) {
            bench.connection.calls.clear();
            set(bench.alex());
            QCOMPARE(bench.connection.calls.size(), 1);
        }
        // Each of these clears the one before it, which is a change too.
        bench.connection.calls.clear();
        bench.alex().setExt1OutOnTx(true);
        QVERIFY(!bench.connection.calls.isEmpty());
        bench.connection.calls.clear();
        bench.alex().setExt2OutOnTx(true);
        QVERIFY(!bench.connection.calls.isEmpty());
    }

    // The flags act on the owner's band, not on the band last tuned.
    void theFlagsApplyToTheOwner()
    {
        Bench bench;
        bench.alex().setTxAnt(Band::Band80m, 2);
        bench.b->setFrequency(k40mHz);
        QCOMPARE(bench.model.lastBand(), Band::Band40m);
        bench.alex().setUseTxAntForRx(true);
        QCOMPARE(bench.last().trxAnt, 2);
        bench.alex().setUseTxAntForRx(false);
        QCOMPARE(bench.last().trxAnt, 1);
        bench.a->setRxJack(RxJack::RxOnly1);
        QVERIFY(bench.last().rxOut);
        bench.alex().setRxOutOverride(true);
        QCOMPARE(bench.last().trxAnt, 4);
        QVERIFY(!bench.last().rxOut);
    }

    // The receive message carries the transmit slice's antenna, not the one of
    // the band last tuned: break-in CW transmits on it with no key-down
    // message of its own.
    void theReceiveMessageCarriesTheTransmitSlicesAntenna()
    {
        Bench bench;
        bench.alex().setTxAnt(Band::Band80m, 2);
        bench.alex().setTxAnt(Band::Band40m, 3);
        bench.b->setFrequency(k40mHz);
        QCOMPARE(bench.model.lastBand(), Band::Band40m);
        QCOMPARE(bench.model.txBoundSlice(), bench.a);
        QCOMPARE(bench.last().txAnt, 2);
        bench.alex().setUseTxAntForRx(true);
        QCOMPARE(bench.last().txAnt, 2);
        bench.alex().setUseTxAntForRx(false);
        QCOMPARE(bench.last().txAnt, 2);
        // The transmit slice off the relays and off the band last tuned: its
        // row still reaches the radio when it is edited.
        bench.c->setFrequency(k40mHz);
        bench.a->setRxJack(RxJack::Rx2);
        bench.connection.calls.clear();
        bench.alex().setTxAnt(Band::Band80m, 3);
        QVERIFY(!bench.connection.calls.isEmpty());
        QVERIFY(!bench.last().tx);
        QCOMPARE(bench.last().txAnt, 3);
        // And transmit handed to a slice on another band takes that band's.
        bench.alex().setTxAnt(Band::Band40m, 1);
        QVERIFY(bench.model.requestTxHandoffToSlice(1));
        QCOMPARE(bench.last().txAnt, 1);
    }

    // A slice is made on 20 m and only then put on its band. Its transmit
    // antenna is its band's, so handing it transmit leaves the row alone.
    void aNewSliceTakesItsOwnBandsTransmitAntenna()
    {
        // The radio's own band tracking, wired as each slice is finished.
        // Bench's test tracking runs from the slice's first frequency and
        // would put the antenna right on the way.
        RoutingConnection connection;
        RadioModel model;
        model.setBoardForTest(HPSDRHW::OrionMKII);
        model.injectConnectionForTest(&connection);
        const auto unplug = qScopeGuard([&model] { model.injectConnectionForTest(nullptr); });
        AlexController& alex = model.alexControllerMutable();
        alex.setTxAnt(Band::Band20m, 2);
        alex.setTxAnt(Band::Band40m, 1);
        model.addSlice(QStringLiteral("pan-0"));
        model.sliceById(0)->setFrequency(k40mHz);
        const int id = model.addSlice(QStringLiteral("pan-0"), /*restoreSavedState=*/false,
                                      /*newReceiver=*/true);
        SliceModel* const added = model.sliceById(id);
        QVERIFY(added);
        QCOMPARE(bandFromFrequency(added->frequency()), Band::Band40m);
        QVERIFY(model.requestTxHandoffToSlice(id));
        QCOMPARE(alex.txAnt(Band::Band40m), 1);
        QCOMPARE(added->txAntenna(), QStringLiteral("ANT1"));
        model.onMoxHardwareFlipped(true);
        QVERIFY(connection.calls.last().tx);
        QCOMPARE(connection.calls.last().txAnt, 1);
        QCOMPARE(connection.calls.last().trxAnt, 1);
    }

    // Antenna Control's transmit row is every slice's on that band, so a
    // slice handed transmit later does not write the old antenna back.
    void aTransmitRowEditReachesEverySliceOnTheBand()
    {
        Bench bench;
        QCOMPARE(bench.model.txBoundSlice(), bench.a);
        bench.c->setFrequency(k40mHz);
        bench.a->setFrequency(k80mHz);
        bench.alex().setTxAnt(Band::Band80m, 2);
        QCOMPARE(bench.a->txAntenna(), QStringLiteral("ANT2"));
        QCOMPARE(bench.b->txAntenna(), QStringLiteral("ANT2"));
        QCOMPARE(bench.c->txAntenna(), QStringLiteral("ANT1"));
        QVERIFY(bench.model.requestTxHandoffToSlice(1));
        QCOMPARE(bench.alex().txAnt(Band::Band80m), 2);
        bench.model.onMoxHardwareFlipped(true);
        QCOMPARE(bench.last().txAnt, 2);
        QCOMPARE(bench.last().trxAnt, 2);
    }

    // A transmit pick on a slice that is not transmitting is its intent: a
    // receive edit, or another slice's own antenna reaching the row, leaves it.
    void aListeningSlicesTransmitPickIsKept()
    {
        Bench bench;
        bench.b->setTxAntenna(QStringLiteral("ANT3"));
        QCOMPARE(bench.alex().txAnt(Band::Band80m), 1);
        bench.alex().setRxAnt(Band::Band80m, 2);
        QCOMPARE(bench.b->txAntenna(), QStringLiteral("ANT3"));
        bench.c->setTxAntenna(QStringLiteral("ANT2"));
        QVERIFY(bench.model.requestTxHandoffToSlice(2));
        QCOMPARE(bench.alex().txAnt(Band::Band80m), 2);
        QCOMPARE(bench.b->txAntenna(), QStringLiteral("ANT3"));
        QVERIFY(bench.model.requestTxHandoffToSlice(1));
        QCOMPARE(bench.alex().txAnt(Band::Band80m), 3);
    }

    // With "Use TX antenna for RX" the relays go to each band's transmit
    // antenna whichever ANT a slice names, so what is compared is that.
    void slicesHearingOneAntennaAreNotInConflict()
    {
        Bench bench;
        bench.alex().setUseTxAntForRx(true);
        bench.b->setRxJack(RxJack::Ant2);
        QVERIFY(!bench.b->receiveConflict().blocked);
        QCOMPARE(bench.model.inputKeyForJackAt(RxJack::Ant2, k80mHz),
                 bench.model.inputKeyForJackAt(RxJack::Ant1, k80mHz));
        // Another band on another transmit antenna is in conflict, though both
        // slices name ANT1.
        bench.alex().setTxAnt(Band::Band40m, 3);
        bench.c->setFrequency(k40mHz);
        QCOMPARE(bench.c->rxJack(), RxJack::Ant1);
        QCOMPARE(bench.c->receiveConflict(),
                 (ReceiveConflict{true, RxJack::Ant3, RxJack::Ant1, 0, true}));
        // The transmit row edited to the same antenna ends it.
        bench.alex().setTxAnt(Band::Band40m, 1);
        QVERIFY(!bench.c->receiveConflict().blocked);
        // Off, each slice's own jack decides again.
        bench.alex().setUseTxAntForRx(false);
        QVERIFY(bench.b->receiveConflict().blocked);
        QVERIFY(!bench.c->receiveConflict().blocked);
    }

    // Antenna Control edited for the owner's band while the station is on
    // another slice's.
    void anEditOnTheOwnersBandReachesTheRadio()
    {
        Bench bench;
        bench.b->setFrequency(k40mHz);
        bench.connection.calls.clear();
        bench.alex().setRxAnt(Band::Band80m, 3);
        QVERIFY(!bench.connection.calls.isEmpty());
        QCOMPARE(bench.last().trxAnt, 3);
        QCOMPARE(bench.a->rxJack(), RxJack::Ant3);
    }

    // A radio with no antenna relays has nothing to share.
    void noRelaysNoConflict()
    {
        Bench bench;
        bench.model.setCapsForTest(/*hasAlex=*/false);
        bench.b->setRxJack(RxJack::Ant2);
        QVERIFY(!bench.b->receiveConflict().blocked);
        QCOMPARE(bench.last().trxAnt, 0);
    }
};

QTEST_MAIN(TestFirstReceiverArbiter)
#include "tst_first_receiver_arbiter.moc"
