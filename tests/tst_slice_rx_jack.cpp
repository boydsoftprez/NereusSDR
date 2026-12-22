// =================================================================
// tests/tst_slice_rx_jack.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. A slice's own receive jack
// (SliceModel::rxJack): a pick changes one slice, is remembered for the
// band, and Setup's Antenna Control is the default.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: Transverters (VHF0-VHF13): XVTR on a band with no
//               transverter is the band's ANT. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): the RX2 jack on both protocols,
//               and the ADC each jack gives its receiver. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): the relays serve the transmit
//               slice, not the last pick. J.J. Boyd (KG4VCF), AI-assisted
//               via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): each slice's receive jack and
//               its memory. J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/RadioConnection.h"
#include "core/RxJack.h"
#include "core/accessories/AlexController.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

constexpr double k80mHz = 3700000.0;
constexpr double k40mHz = 7100000.0;
constexpr double k20mHz = 14200000.0;

const QString kSlice0On80 = QStringLiteral("Slice0/Band80m/RxJack");
const QString kSlice1On80 = QStringLiteral("Slice1/Band80m/RxJack");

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

// An ANAN-7000D (BYPS, EXT1, XVTR) with slices A and B, both on 80 m.
struct Bench {
    RoutingConnection connection;
    RadioModel model;
    SliceModel* a{nullptr};
    SliceModel* b{nullptr};

    Bench()
    {
        model.setBoardForTest(HPSDRHW::OrionMKII);
        model.addSlice(QStringLiteral("pan-0"));
        model.addSlice(QStringLiteral("pan-1"));
        model.setActiveSlice(0);
        a = model.sliceById(0);
        b = model.sliceById(1);
        model.injectConnectionForTest(&connection);
        model.enableBandTrackingForTest();
        b->setFrequency(k80mHz);
        a->setFrequency(k80mHz);
        connection.calls.clear();
    }
    ~Bench() { model.injectConnectionForTest(nullptr); }

    AlexController& alex() { return model.alexControllerMutable(); }
};

QString stored(const QString& key)
{
    return AppSettings::instance().value(key).toString();
}

} // namespace

class TestSliceRxJack : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void aPickChangesOnlyItsOwnSlice()
    {
        Bench bench;
        QCOMPARE(bench.a->rxJack(), RxJack::Ant1);
        QSignalSpy bChanged(bench.b, &SliceModel::rxJackChanged);
        bench.b->setRxAntenna(QStringLiteral("EXT1"));
        QCOMPARE(bChanged.size(), 1);
        QCOMPARE(bench.b->rxJack(), RxJack::RxOnly2);
        QCOMPARE(bench.a->rxAntenna(), QStringLiteral("ANT1"));
        QCOMPARE(bench.alex().rxOnlyAnt(Band::Band80m), 0);

        bench.a->setRxAntenna(QStringLiteral("ANT1"));
        QCOMPARE(bench.b->rxAntenna(), QStringLiteral("EXT1"));
        QCOMPARE(bench.alex().rxOnlyAnt(Band::Band80m), 0);
        QCOMPARE(stored(kSlice1On80), QStringLiteral("RxOnly2"));
        QVERIFY(!AppSettings::instance().contains(kSlice0On80));
    }

    // The relays serve the transmit slice (A here), not the last pick.
    void aPickOnAnotherSliceLeavesTheRelaysAlone()
    {
        Bench bench;
        bench.b->setRxJack(RxJack::RxOnly2);
        QCOMPARE(bench.b->rxJack(), RxJack::RxOnly2);
        QCOMPARE(bench.connection.calls.last().rxOnlyAnt, 0);
        QCOMPARE(bench.connection.calls.last().trxAnt, 1);

        // A pick on a band the station is not on reaches the radio too.
        bench.b->setFrequency(k40mHz);
        bench.a->setRxJack(RxJack::Ant3);
        QCOMPARE(bench.model.lastBand(), Band::Band40m);
        QCOMPARE(bench.connection.calls.last().trxAnt, 3);
        // Keying and unkeying brings it back.
        bench.model.onMoxHardwareFlipped(true);
        bench.model.onMoxHardwareFlipped(false);
        QCOMPARE(bench.connection.calls.last().trxAnt, 3);
        // With A closed the relays go to B.
        bench.model.removeSlice(0);
        QCOMPARE(bench.connection.calls.last().trxAnt, 1);
    }

    void anAntennaControlEditResetsEverySliceOnTheBand()
    {
        Bench bench;
        bench.a->setRxJack(RxJack::Ant3);
        bench.b->setRxJack(RxJack::RxOnly1);
        AppSettings::instance().setValue(QStringLiteral("Slice4/Band80m/RxJack"),
                                         QStringLiteral("Ant3"));
        AppSettings::instance().setValue(QStringLiteral("Slice1/Band40m/RxJack"),
                                         QStringLiteral("Ant3"));

        // A transmit edit is not a receive edit.
        bench.alex().setTxAnt(Band::Band80m, 2);
        QCOMPARE(bench.a->rxAntenna(), QStringLiteral("ANT3"));
        QCOMPARE(bench.b->rxAntenna(), QStringLiteral("BYPS"));
        QCOMPARE(stored(kSlice0On80), QStringLiteral("Ant3"));

        bench.alex().setRxAnt(Band::Band80m, 2);
        QCOMPARE(bench.a->rxAntenna(), QStringLiteral("ANT2"));
        QCOMPARE(bench.b->rxAntenna(), QStringLiteral("ANT2"));
        const AppSettings& s = AppSettings::instance();
        QVERIFY(!s.contains(kSlice0On80));
        QVERIFY(!s.contains(kSlice1On80));
        QVERIFY(!s.contains(QStringLiteral("Slice4/Band80m/RxJack")));
        QCOMPARE(stored(QStringLiteral("Slice1/Band40m/RxJack")), QStringLiteral("Ant3"));
        QCOMPARE(bench.connection.calls.last().trxAnt, 2);
        QCOMPARE(bench.connection.calls.last().rxOnlyAnt, 0);
    }

    void loadingARadiosTableIsNotAnEdit()
    {
        const QString mac = QStringLiteral("00:11:22:33:44:0C");
        AppSettings::instance().setValue(
            QStringLiteral("hardware/%1/alex/antenna/80m/rx").arg(mac), QStringLiteral("2"));
        Bench bench;
        bench.b->setRxJack(RxJack::RxOnly2);
        bench.alex().setMacAddress(mac);
        bench.alex().load();
        bench.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        QCOMPARE(bench.a->rxAntenna(), QStringLiteral("ANT2"));
        QCOMPARE(bench.b->rxAntenna(), QStringLiteral("EXT1"));
        QCOMPARE(stored(kSlice1On80), QStringLiteral("RxOnly2"));
    }

    void aSliceWithNoMemoryTakesTheBandsRow()
    {
        Bench bench;
        bench.alex().setRxAnt(Band::Band40m, 3);
        bench.alex().setRxOnlyAnt(Band::Band20m, 1);
        bench.a->setFrequency(k40mHz);
        QCOMPARE(bench.a->rxJack(), jackFromAlexBand(3, 0));
        bench.a->setFrequency(k20mHz);
        QCOMPARE(bench.a->rxJack(), jackFromAlexBand(1, 1));
        QCOMPARE(bench.connection.calls.last().rxOnlyAnt, 1);
        QVERIFY(!AppSettings::instance().contains(QStringLiteral("Slice0/Band20m/RxJack")));
    }

    void aPickComesBackWithItsBand()
    {
        Bench bench;
        bench.a->setRxJack(RxJack::RxOnly2);
        bench.a->setFrequency(k40mHz);
        QCOMPARE(bench.a->rxJack(), RxJack::Ant1);
        QCOMPARE(bench.connection.calls.last().rxOnlyAnt, 0);
        bench.a->setFrequency(k80mHz);
        QCOMPARE(bench.a->rxJack(), RxJack::RxOnly2);
        QCOMPARE(bench.connection.calls.last().rxOnlyAnt, 2);
        QVERIFY(!AppSettings::instance().contains(QStringLiteral("Slice0/Band40m/RxJack")));
    }

    // A new receiver is a copy of the slice it was opened from, whatever its
    // letter remembers.
    void aNewReceiverTakesTheJackOfTheSliceItCopies()
    {
        Bench bench;
        bench.a->setRxJack(RxJack::RxOnly1);
        const QString key = QStringLiteral("Slice2/Band80m/RxJack");
        AppSettings::instance().setValue(key, QStringLiteral("Ant3"));
        const int id = bench.model.addSlice(QStringLiteral("pan-0"),
                                             /*restoreSavedState=*/false, /*newReceiver=*/true);
        QCOMPARE(id, 2);
        QCOMPARE(bench.model.sliceById(id)->rxJack(), RxJack::RxOnly1);
        QCOMPARE(stored(key), QStringLiteral("RxOnly1"));
    }

    void anOlderReceiveOnlyLabelBecomesTheBandsMemory()
    {
        auto& s = AppSettings::instance();
        s.setValue(QStringLiteral("Slice0/LastBand"), QStringLiteral("20m"));
        s.setValue(QStringLiteral("Slice0/Band20m/Frequency"), k20mHz);
        s.setValue(QStringLiteral("Slice0/RxAntenna"), QStringLiteral("EXT1"));
        RadioModel model;
        model.setBoardForTest(HPSDRHW::OrionMKII);
        model.addSlice();
        model.setActiveSlice(0);
        SliceModel* slice = model.sliceById(0);
        QVERIFY(slice);
        model.loadSliceStateForTest(slice);
        QCOMPARE(stored(QStringLiteral("Slice0/Band20m/RxJack")), QStringLiteral("RxOnly2"));
        QVERIFY(!s.contains(QStringLiteral("Slice0/RxAntenna")));
        QCOMPARE(slice->rxAntenna(), QStringLiteral("EXT1"));
    }

    void aRememberedJackTheRadioLacksLoadsAsTheDefault()
    {
        const QString key = QStringLiteral("Slice0/Band20m/RxJack");
        AppSettings::instance().setValue(key, QStringLiteral("Rx2"));
        QTest::failOnWarning(QRegularExpression(QStringLiteral(".*(jack|antenna).*"),
                                                QRegularExpression::CaseInsensitiveOption));
        RadioModel model;
        model.setBoardForTest(HPSDRHW::Hermes);
        model.alexControllerMutable().setRxAnt(Band::Band40m, 2);
        model.addSlice();
        SliceModel* slice = model.sliceById(0);
        QVERIFY(slice);
        QCOMPARE(slice->rxJack(), RxJack::Ant1);
        // Hermes names its second receive-only input RX2.
        slice->setRxAntenna(QStringLiteral("RX2"));
        QCOMPARE(slice->rxJack(), RxJack::RxOnly2);
    }

    // The 7000D's RX2 jack is on the second ADC, on either protocol.
    void theRx2JackIsOfferedOnBothProtocols()
    {
        for (const ProtocolVersion protocol : {ProtocolVersion::Protocol1,
                                               ProtocolVersion::Protocol2}) {
            AppSettings::instance().clear();
            Bench bench;
            RadioInfo info;
            info.protocol = protocol;
            info.macAddress = QStringLiteral("00:11:22:33:44:0D");
            bench.model.setLastRadioInfoForTest(info);
            QVERIFY(bench.model.sliceRxJacks().contains(RxJack::Rx2));
            bench.a->setRxAntenna(QStringLiteral("RX2"));
            QCOMPARE(bench.a->rxJack(), RxJack::Rx2);
        }
    }

    // A routing word stored for a Protocol 1 radio is sent unchanged, so the
    // pick could not do anything.
    void theRx2JackIsRefusedOverAStoredRoutingWord()
    {
        Bench bench;
        RadioInfo info;
        info.protocol = ProtocolVersion::Protocol1;
        info.macAddress = QStringLiteral("00:11:22:33:44:0E");
        bench.model.setLastRadioInfoForTest(info);
        AppSettings::instance().setHardwareValue(info.macAddress, QStringLiteral("p1AdcCntrl"),
                                                 QStringLiteral("0x10"));
        bench.a->setRxJack(RxJack::Rx2);
        QCOMPARE(bench.a->rxJack(), RxJack::Ant1);
    }

    void aReceiverIsGivenTheAdcOfItsSlicesJack()
    {
        Bench bench;
        bench.model.configureStreamPool(/*userDdcCount*/ 5, /*maxSlices*/ 5, 192000);
        bench.b->setFrequency(k20mHz);
        bench.a->setFrequency(k40mHz);
        const int stream = bench.a->streamIndex();
        QVERIFY(stream >= 0);
        for (const auto& [jack, adc] : {std::pair{RxJack::Ant2, 0}, std::pair{RxJack::RxOnly1, 0},
                                        std::pair{RxJack::RxOnly2, 1}, std::pair{RxJack::Rx2, 1}}) {
            bench.a->setRxJack(jack);
            QCOMPARE(bench.a->rxJack(), jack);
            const SliceConfig config =
                bench.model.buildStreamConfigsForCodecForTest()[size_t(bench.a->streamIndex())];
            QCOMPARE(config.adc, adc);
            QCOMPARE(config.onRx2Jack, jack == RxJack::Rx2);
        }
    }

    // The relays never use XVTR IN without a transverter, so the slice names
    // the band's ANT, which it hears.
    void xvtrWithoutATransverterIsTheBandsAnt()
    {
        Bench bench;
        bench.alex().setRxAnt(Band::Band80m, 2);
        QCOMPARE(bench.a->rxAntenna(), QStringLiteral("ANT2"));
        QSignalSpy label(bench.a, &SliceModel::rxAntennaChanged);
        bench.a->setRxAntenna(QStringLiteral("XVTR"));
        QCOMPARE(bench.a->rxJack(), RxJack::Ant2);
        QCOMPARE(bench.a->rxAntenna(), QStringLiteral("ANT2"));
        // The button that asked goes back.
        QCOMPARE(label.size(), 1);
        QCOMPARE(label.first().first().toString(), QStringLiteral("ANT2"));

        bench.a->setRxAntenna(QStringLiteral("BYPS"));
        bench.a->setRxAntenna(QStringLiteral("XVTR"));
        QCOMPARE(bench.a->rxAntenna(), QStringLiteral("ANT2"));
        QCOMPARE(bench.connection.calls.last().rxOnlyAnt, 0);
        QCOMPARE(bench.connection.calls.last().trxAnt, 2);

        // One picked before this, and the row's own XVTR box.
        AppSettings::instance().setValue(kSlice1On80, QStringLiteral("XvtrIn"));
        bench.alex().setRxOnlyAnt(Band::Band80m, 3);
        for (const SliceModel* slice : {bench.a, bench.b}) {
            QCOMPARE(slice->rxAntenna(), QStringLiteral("ANT2"));
            QCOMPARE(bench.model.effectiveJack(*slice), RxJack::Ant2);
        }
        QCOMPARE(bench.connection.calls.last().rxOnlyAnt, 0);
        QCOMPARE(bench.connection.calls.last().trxAnt, 2);
    }

    void aNameThatIsNoJackGivesTheControlTheRealOneBack()
    {
        Bench bench;
        QSignalSpy label(bench.a, &SliceModel::rxAntennaChanged);
        bench.a->setRxAntenna(QStringLiteral("RX out on TX"));
        QCOMPARE(bench.a->rxJack(), RxJack::Ant1);
        QCOMPARE(label.size(), 1);
        QCOMPARE(label.first().first().toString(), QStringLiteral("ANT1"));
        QVERIFY(bench.connection.calls.isEmpty());
    }
};

QTEST_MAIN(TestSliceRxJack)
#include "tst_slice_rx_jack.moc"
