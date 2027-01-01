// =================================================================
// tests/tst_vfo_widget_receive_conflict.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. The flag's amber "Not receiving" line:
// its words for each holder of the first receiver, and that it shows, hides
// and folds with the flag.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: slice A is on BYPS; XVTR IN needs a transverter. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: the words for an antenna kept for listening devices. J.J.
//               Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): first version. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>
#include <QLabel>

#include "core/AppSettings.h"
#include "core/HpsdrModel.h"
#include "core/RadioConnection.h"
#include "core/RadioDiscovery.h"
#include "core/RxJack.h"
#include "core/SkuUiProfile.h"
#include "gui/SliceFlagPresentationBinding.h"
#include "gui/widgets/VfoWidget.h"
#include "models/FirstReceiverArbiter.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;

namespace {

const QString kForTransmitSlice = QStringLiteral(
    "Not receiving: the first receiver is listening on BYPS for the transmit slice. "
    "This slice needs ANT2.");
const QString kForSliceA = QStringLiteral(
    "Not receiving: the first receiver is listening on BYPS for slice A. "
    "This slice needs ANT2.");

class QuietConnection : public RadioConnection {
    Q_OBJECT
public:
    QuietConnection() { setState(ConnectionState::Connected); }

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
    void setAntennaRouting(AntennaRouting) override {}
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

// A Protocol 2 ANAN-7000D with slices A, B and C on 80 m. A transmits.
struct Bench {
    QuietConnection connection;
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
        for (SliceModel* slice : {c, b, a}) {
            slice->setFrequency(3700000.0);
        }
    }
    ~Bench() { model.injectConnectionForTest(nullptr); }
};

QLabel* line(const VfoWidget& flag)
{
    return flag.findChild<QLabel*>(QStringLiteral("receiveConflictLine"));
}

} // namespace

class TestVfoWidgetReceiveConflict : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void theTransmitSliceHoldsTheReceiverAndTheLineClears()
    {
        Bench bench;
        VfoWidget flag;
        wireSliceFlagStatePresentation(bench.b, &flag, {});
        QVERIFY(line(flag)->isHidden());

        bench.a->setRxJack(RxJack::RxOnly1);
        bench.b->setRxJack(RxJack::Ant2);
        QCOMPARE(line(flag)->text(), kForTransmitSlice);
        QVERIFY(!line(flag)->isHidden());

        // A flag made while the slice is blocked says so at once.
        VfoWidget later;
        wireSliceFlagStatePresentation(bench.b, &later, {});
        QCOMPARE(line(later)->text(), kForTransmitSlice);

        // Both on one antenna: nothing is blocked.
        bench.a->setRxJack(RxJack::Ant2);
        QVERIFY(line(flag)->text().isEmpty());
        QVERIFY(line(flag)->isHidden());
        QVERIFY(line(later)->isHidden());
    }

    void anotherSliceHoldsTheReceiver()
    {
        Bench bench;
        VfoWidget flag;
        wireSliceFlagStatePresentation(bench.b, &flag, {});
        bench.a->setRxJack(RxJack::RxOnly1);
        bench.b->setRxJack(RxJack::Ant2);
        // C transmits and listens on RX2, off the relays.
        bench.c->setRxJack(RxJack::Rx2);
        QVERIFY(bench.model.requestTxHandoffToSlice(2));
        QCOMPARE(line(flag)->text(), kForSliceA);
    }

    void anAntennaNoSliceHoldsNamesNoSlice()
    {
        const SkuUiProfile sku = skuUiProfileFor(HPSDRModel::ANAN7000D);
        QCOMPARE(receiveConflictText({true, RxJack::RxOnly2, RxJack::Ant1, -1, false}, sku),
                 QStringLiteral("Not receiving: the first receiver is staying on ANT1. "
                                "This slice needs EXT1."));
        QVERIFY(receiveConflictText({}, sku).isEmpty());
    }

    void anAntennaKeptForListenersNamesTheirDevices()
    {
        const SkuUiProfile sku = skuUiProfileFor(HPSDRModel::ANAN7000D);
        ReceiveConflict kept{true, RxJack::RxOnly2, RxJack::Ant1, 0, true, true,
                             {QStringLiteral("the iPad")}};
        QCOMPARE(receiveConflictText(kept, sku),
                 QStringLiteral("Not receiving: the first receiver is staying on ANT1 while "
                                "the iPad listens on it. This slice needs EXT1."));
        kept.listenerNames = {QStringLiteral("the iPad"), QStringLiteral("JJ's iPhone"),
                              QStringLiteral("the Core")};
        QCOMPARE(receiveConflictText(kept, sku),
                 QStringLiteral("Not receiving: the first receiver is staying on ANT1 while "
                                "the iPad, JJ's iPhone and the Core listen on it. "
                                "This slice needs EXT1."));
        kept.listenerNames.clear();
        QCOMPARE(receiveConflictText(kept, sku),
                 QStringLiteral("Not receiving: the first receiver is staying on ANT1. "
                                "This slice needs EXT1."));
    }

    void theFlagGrowsByTheWholeLineAndBack()
    {
        VfoWidget flag;
        const int before = flag.height();
        flag.setReceiveConflict(kForTransmitSlice);
        const QLabel* const notice = line(flag);
        QVERIFY(flag.height() >= before + notice->heightForWidth(notice->sizeHint().width()));
        flag.setReceiveConflict(QString());
        QCOMPARE(flag.height(), before);
    }

    void aFoldedFlagKeepsTheLineForTheUnfold()
    {
        VfoWidget flag;
        flag.setCollapsed(true);
        const int folded = flag.height();
        flag.setReceiveConflict(kForTransmitSlice);
        QVERIFY(line(flag)->isHidden());
        QCOMPARE(flag.height(), folded);
        flag.setCollapsed(false);
        QVERIFY(!line(flag)->isHidden());

        flag.setCollapsed(true);
        flag.setReceiveConflict(QString());
        flag.setCollapsed(false);
        QVERIFY(line(flag)->isHidden());
    }
};

QTEST_MAIN(TestVfoWidgetReceiveConflict)
#include "tst_vfo_widget_receive_conflict.moc"
