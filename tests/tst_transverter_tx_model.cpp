// =================================================================
// tests/tst_transverter_tx_model.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original test. What the model asks of the radio
// for a transmit slice on a transverter: the relay and PA state, its order
// against the frequency, the drive, the key and the radio's own keyer, the
// transverter's own power, and nothing at all when it is receive only.
// Thetis lines are cited only as the source of an expected value. Nothing
// here keys a radio.
//
// Modification history (NereusSDR):
//   2026-12-22 - Transverters (VHF0-VHF13): created. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QPushButton>
#include <QSignalSpy>

#include <algorithm>
#include <cmath>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/MoxController.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/RadioConnection.h"
#include "core/TwoToneController.h"
#include "core/TxChannel.h"
#include "core/UnbuiltFeatureList.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/TxKeyingSection.h"
#include "gui/applets/TxProcessingSection.h"
#include "gui/applets/TxVoxSection.h"
#include "models/Band.h"
#include "models/CwKeyerController.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "models/TransverterTable.h"

using namespace NereusSDR;

namespace {

const QString kMac = QStringLiteral("00:1c:c0:a2:22:5e");
constexpr int k144H = 0;
constexpr int k144V = 1;
constexpr int k1296 = 2;
constexpr double k20mHz = 14050000.0;
constexpr double k144HHz = 144050000.0;
constexpr float k144HGainDb = 59.0f;   // OZ1CT's PA profile, VHF0
const QString kReceiveOnly = QStringLiteral("144V is receive only");

Transverter transverter(const QString& name, double begin, double lo, TransmitThrough through)
{
    Transverter t;
    t.used = true;
    t.enabled = true;
    t.name = name;
    t.beginMhz = begin;
    t.endMhz = begin + 2.0;
    t.loMhz = lo;
    t.txThrough = through;
    return t;
}

QString through(const TransverterTx& tx)
{
    return QStringLiteral("xvtr %1%2%3").arg(int(tx.onTransverter)).arg(int(tx.relay)).arg(int(tx.paOff));
}

// What reached the radio, in order. The route report is answered by hand.
class LogConnection : public RadioConnection {
    Q_OBJECT
public:
    QStringList log;
    QList<int> drives;
    quint64 asked{0};

    LogConnection() { setState(ConnectionState::Connected); }
    void answer() { emit transmitRouteSent(asked); }

    void init() override {}
    void connectToRadio(const RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64) override {}
    void setTxFrequency(quint64 hz) override { log << QStringLiteral("freq %1").arg(hz); }
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int level) override { log << QStringLiteral("drive"); drives << level; }
    void sendTxIq(const float*, int) override {}
    void setWatchdogEnabled(bool) override {}
    void setAntennaRouting(AntennaRouting) override { log << QStringLiteral("antenna"); }
    void setMox(bool on) override { log << QStringLiteral("mox %1").arg(int(on)); }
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
    void setTransverterTx(TransverterTx tx) override
    {
        log << through(tx);
        RadioConnection::setTransverterTx(tx);
    }
    void setCwWireState(const CwWireState& s) override
    {
        log << QStringLiteral("keyer %1").arg(int(s.enable));
        RadioConnection::setCwWireState(s);
    }
    void reportTransmitRouteSent(quint64 token) override
    {
        log << QStringLiteral("report");
        asked = token;
    }
};

// Two-tone needs a channel to start; this one touches no DSP.
class SilentTxChannel : public TxChannel {
public:
    SilentTxChannel() : TxChannel(1) {}
    void setTxPostGenMode(int) override {}
    void setTxPostGenTTFreq1(double) override {}
    void setTxPostGenTTFreq2(double) override {}
    void setTxPostGenTTMag1(double) override {}
    void setTxPostGenTTMag2(double) override {}
    void setTxPostGenTTPulseToneFreq1(double) override {}
    void setTxPostGenTTPulseToneFreq2(double) override {}
    void setTxPostGenTTPulseMag1(double) override {}
    void setTxPostGenTTPulseMag2(double) override {}
    void setTxPostGenTTPulseFreq(int) override {}
    void setTxPostGenTTPulseDutyCycle(double) override {}
    void setTxPostGenTTPulseTransition(double) override {}
    void setTxPostGenTTPulseIQOut(bool) override {}
    void setTxPostGenRun(bool) override {}
};

void pump()
{
    for (int i = 0; i < 6; ++i) {
        QCoreApplication::processEvents();
    }
}

// A G2 with 144H on XVTR, 144V receive only and 1296 on the antennas, and one
// transmit slice on 20 m USB.
struct Station {
    RadioModel model;
    LogConnection connection;
    SliceModel* slice{nullptr};

    Station()
    {
        model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        RadioInfo info;
        info.macAddress = kMac;
        info.boardType = HPSDRHW::Saturn;
        info.protocol = ProtocolVersion::Protocol2;
        info.firmwareVersion = 27;
        model.setLastRadioInfoForTest(info);
        model.injectConnectionForTest(&connection);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.setTuneOffSettleMsForTest(0);

        PaProfileManager* const profiles = model.paProfileManager();
        profiles->setMacAddress(kMac);
        profiles->load(HPSDRModel::ANAN_G2);
        PaProfile drive = *profiles->activeProfile();
        drive.setGainForBand(Band::VHF0, k144HGainDb);
        profiles->saveProfile(drive.name(), drive);

        model.loadTransverterTable(kMac);
        BoardCapabilities caps = model.boardCapabilities();
        caps.receives2m = true;
        TransverterTable& table = model.transverterTable();
        table.setBoardCapabilities(caps);
        const bool set =
            table.setSlot(k144H, transverter(QStringLiteral("144H"), 144, 116,
                                             TransmitThrough::XvtrOutput))
            && table.setSlot(k144V, transverter(QStringLiteral("144V"), 144, 116,
                                                TransmitThrough::ReceiveOnly))
            && table.setSlot(k1296, transverter(QStringLiteral("1296"), 1296, 1152,
                                                TransmitThrough::AntennaOutput));
        slice = set ? model.sliceById(model.addSlice(QStringLiteral("pan-0"))) : nullptr;
        if (slice != nullptr) {
            slice->setFrequency(k20mHz);
            slice->setDspMode(DSPMode::USB);
        }
        model.wireCwKeyerConnectionForTest();
        pump();
        connection.log.clear();
    }
    ~Station()
    {
        if (model.isTune()) {
            model.setTune(false);
            pump();
        }
        if (model.moxController()->isMox()) {
            model.moxController()->setMox(false);
            pump();
        }
        model.injectConnectionForTest(nullptr);
    }

    void go(Band band, double hz)
    {
        model.onBandButtonClicked(slice, band);
        slice->setFrequency(hz);
        pump();
    }
    // Task 16 lifts the refusal to transmit on a transverter. The routing of
    // a key is tested past it, on this rig only.
    void allowKeys() { model.moxController()->setMoxCheck({}); }
    int at(const QString& entry) const { return int(connection.log.indexOf(entry)); }
    int lastAt(const QString& entry) const { return int(connection.log.lastIndexOf(entry)); }
    bool keyerOn() const { return model.cwKeyerController()->wireState().enable; }
};

// The drive byte for `watts` at `gainDb` (console.cs:46799-46815 and
// NetworkIO.cs:199-212 [v2.10.3.15]).
int driveByte(int watts, double gainDb)
{
    const double dbm = 10.0 * std::log10(watts * 1000.0) - gainDb;
    const double volts = std::sqrt(std::pow(10.0, dbm * 0.1) * 0.05);
    return int(255.0 * std::min(volts / 0.8 * 1.02, 1.0));
}

} // namespace

class TestTransverterTxModel : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    }
    void cleanup()
    {
        UnbuiltFeatures::resetForTest();
        AppSettings::instance().clear();
    }

    // ── The relay and the PA ─────────────────────────────────────────────

    void theKeyCarriesTheTransmitSlicesOutput_data()
    {
        QTest::addColumn<int>("band");
        QTest::addColumn<double>("hz");
        QTest::addColumn<QString>("expected");
        QTest::newRow("144H") << int(Band::VHF0) << k144HHz << QStringLiteral("xvtr 111");
        QTest::newRow("1296") << int(Band::VHF2) << 1296100000.0 << QStringLiteral("xvtr 100");
        QTest::newRow("20 m") << int(Band::Band20m) << k20mHz << QStringLiteral("xvtr 000");
    }
    void theKeyCarriesTheTransmitSlicesOutput()
    {
        QFETCH(int, band);
        QFETCH(double, hz);
        QFETCH(QString, expected);
        Station s;
        QVERIFY(s.slice);
        s.go(Band(band), hz);
        s.connection.log.clear();
        s.model.onMoxHardwareFlipped(true);
        pump();
        QVERIFY2(s.at(expected) >= 0, qPrintable(s.connection.log.join(QStringLiteral(", "))));
        QVERIFY(s.at(expected) < s.at(QStringLiteral("mox 1")));
        s.model.onMoxHardwareFlipped(false);
        pump();
    }

    // At the band change itself, ahead of the frequency and the drive.
    void aBandChangeSendsItFirst()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setFrequency(k144HHz);
        pump();
        const QString log = s.connection.log.join(QStringLiteral(", "));
        QCOMPARE(s.connection.transverterTx(), (TransverterTx{true, true, true}));
        QVERIFY2(s.at(QStringLiteral("xvtr 111")) >= 0, qPrintable(log));
        QVERIFY2(s.at(QStringLiteral("xvtr 111")) < s.at(QStringLiteral("freq 28050000")), qPrintable(log));
        QVERIFY2(s.at(QStringLiteral("xvtr 111")) < s.at(QStringLiteral("drive")), qPrintable(log));
        // Asked last, behind everything the change sent.
        QCOMPARE(s.lastAt(QStringLiteral("report")), int(s.connection.log.size()) - 1);

        // Back on 20 m before any key.
        s.connection.log.clear();
        s.slice->setFrequency(k20mHz);
        pump();
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
        QVERIFY(s.at(QStringLiteral("xvtr 000")) >= 0);
        QVERIFY(s.at(QStringLiteral("xvtr 000")) < s.at(QStringLiteral("freq 14050000")));
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
    }

    // Between ordinary bands nothing new is sent and the keyer never waits.
    void ordinaryBandsSendNothingNew()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setFrequency(7100000.0);
        pump();
        QCOMPARE(s.connection.log.filter(QStringLiteral("xvtr")).size(), 0);
        QCOMPARE(s.at(QStringLiteral("report")), -1);
        QVERIFY(!s.model.transmitRoutePending());
    }

    void editingTheTransverterSendsIt()
    {
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, k144HHz);
        s.connection.log.clear();
        Transverter edited = s.model.transverterTable().slot(k144H);
        edited.txThrough = TransmitThrough::AntennaOutput;
        QVERIFY(s.model.transverterTable().setSlot(k144H, edited));
        pump();
        QCOMPARE(s.connection.transverterTx(), (TransverterTx{true, false, false}));
        // Turned off under the slice: the radio's own frequency, its own PA.
        edited.enabled = false;
        QVERIFY(s.model.transverterTable().setSlot(k144H, edited));
        pump();
        QCOMPARE(s.slice->transverterSlot(), -1);
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
    }

    void handingTransmitToAnotherSliceSendsIt()
    {
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, k144HHz);
        SliceModel* const other = s.model.sliceById(s.model.addSlice(QStringLiteral("pan-1")));
        QVERIFY(other);
        other->setFrequency(k20mHz);
        pump();
        QCOMPARE(s.connection.transverterTx(), (TransverterTx{true, true, true}));
        s.connection.log.clear();
        QVERIFY(s.model.requestTxHandoffToSlice(other->sliceIndex()));
        pump();
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
        QVERIFY(s.at(QStringLiteral("xvtr 000")) < s.at(QStringLiteral("freq 14050000")));
    }

    void aNewConnectionIsToldBeforeItsKeyer()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setDspMode(DSPMode::CWU);
        s.go(Band::VHF0, k144HHz);
        s.connection.answer();
        pump();
        QVERIFY(!s.model.transmitRoutePending());
        s.connection.log.clear();
        s.model.wireCwKeyerConnectionForTest();
        QVERIFY(s.model.transmitRoutePending());
        QVERIFY(s.at(QStringLiteral("xvtr 111")) >= 0);
        QVERIFY(s.at(QStringLiteral("xvtr 111")) < s.at(QStringLiteral("keyer 0")));
    }

    // ── The radio's own keyer (AC24) ─────────────────────────────────────

    void theKeyerClosesFirstAndOpensLast()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setDspMode(DSPMode::CWU);
        pump();
        QVERIFY2(s.keyerOn(), qPrintable(s.model.cwKeyerController()->refusal().text));

        // To 144H: off before the relay, the frequency and the drive.
        s.connection.log.clear();
        s.slice->setFrequency(k144HHz);
        pump();
        QString log = s.connection.log.join(QStringLiteral(", "));
        QCOMPARE(s.connection.log.value(0), QStringLiteral("keyer 0"));
        QVERIFY2(s.at(QStringLiteral("xvtr 111")) > 0, qPrintable(log));
        QVERIFY(!s.keyerOn());
        // Answered or not, a transverter cannot transmit in this version.
        s.connection.answer();
        pump();
        QVERIFY(!s.model.transmitRoutePending());
        QVERIFY(!s.keyerOn());

        // Back to 20 m: on only once the radio has been sent all of it.
        s.connection.log.clear();
        s.slice->setFrequency(k20mHz);
        pump();
        QVERIFY(s.model.transmitRoutePending());
        QVERIFY(!s.keyerOn());
        QCOMPARE(s.model.cwKeyerController()->refusal().text,
                 QString::fromLatin1(safety::kCwGateBandChangeText));
        QCOMPARE(s.at(QStringLiteral("keyer 1")), -1);
        const quint64 current = s.connection.asked;
        // An answer to an earlier change opens nothing.
        s.connection.asked = current - 1;
        s.connection.answer();
        pump();
        QVERIFY(!s.keyerOn());
        s.connection.asked = current;
        s.connection.answer();
        pump();
        QVERIFY(s.keyerOn());
        log = s.connection.log.join(QStringLiteral(", "));
        const int on = s.at(QStringLiteral("keyer 1"));
        for (const char* entry : {"xvtr 000", "freq 14050000", "drive", "report"}) {
            const int sent = s.lastAt(QString::fromLatin1(entry));
            QVERIFY2(sent >= 0 && sent < on, qPrintable(QLatin1String(entry) + QStringLiteral(": ") + log));
        }
    }

    // Two changes in a row: the first one's answer is not the second's.
    void aSecondChangeWaitsForItsOwnAnswer()
    {
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, k144HHz);
        s.slice->setDspMode(DSPMode::CWU);
        s.slice->setFrequency(k20mHz);
        pump();
        const quint64 first = s.connection.asked;
        s.slice->setFrequency(k144HHz);
        s.slice->setFrequency(k20mHz);
        pump();
        const quint64 second = s.connection.asked;
        QVERIFY(second > first);
        s.connection.asked = first;
        s.connection.answer();
        pump();
        QVERIFY(!s.keyerOn());
        s.connection.asked = second;
        s.connection.answer();
        pump();
        QVERIFY(s.keyerOn());
    }

    void qskIsOffOnATransverter()
    {
        Station s;
        QVERIFY(s.slice);
        CwKeyerController* const keyer = s.model.cwKeyerController();
        s.go(Band::Band20m, k20mHz);
        QCOMPARE(keyer->qskUnavailableReason(), QString());
        s.go(Band::VHF0, k144HHz);
        s.slice->setTxAntenna(s.slice->rxAntenna());
        pump();
        QCOMPARE(keyer->qskUnavailableReason(), QString::fromLatin1(kCwQskTransverterReason));
        s.go(Band::Band20m, k20mHz);
        QCOMPARE(keyer->qskUnavailableReason(), QString());
    }

    // ── Receive only ─────────────────────────────────────────────────────

    void everyKeyIsRefusedOnAReceiveOnlyTransverter_data()
    {
        QTest::addColumn<bool>("told");   // PTT sources are skipped quietly
        QTest::newRow("mox") << true;
        QTest::newRow("tune") << true;
        QTest::newRow("two-tone") << true;
        QTest::newRow("vox") << false;
        QTest::newRow("ptt") << false;
    }
    void everyKeyIsRefusedOnAReceiveOnlyTransverter()
    {
        QFETCH(bool, told);
        const QString source = QString::fromLatin1(QTest::currentDataTag());
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF1, 144300000.0);
        QCOMPARE(s.slice->transverterSlot(), k144V);
        QCOMPARE(s.model.transmitRefusalReason().value_or(QString()), kReceiveOnly);

        MoxController* const mox = s.model.moxController();
        SilentTxChannel tones;
        const auto detach = qScopeGuard([&s] { s.model.twoToneController()->setTxChannel(nullptr); });
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        if (source == QLatin1String("mox")) {
            s.model.setMoxFromButton(true);
        } else if (source == QLatin1String("tune")) {
            s.model.setTune(true);
        } else if (source == QLatin1String("two-tone")) {
            TwoToneController* const twoTone = s.model.twoToneController();
            twoTone->setTxChannel(&tones);
            twoTone->setSettleDelaysMs(0, 0);
            twoTone->setPowerOn(true);
            twoTone->setActive(true);
            QTRY_VERIFY(!rejected.isEmpty());
        } else if (source == QLatin1String("vox")) {
            mox->onVoxActive(true);
        } else {
            mox->onMicPttFromRadio(true);
        }
        pump();
        QVERIFY(!mox->isMox());
        QVERIFY(!s.model.isTune());
        QVERIFY(!s.model.twoToneController()->isActive());
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        if (told) {
            QVERIFY(!rejected.isEmpty());
            QCOMPARE(rejected.last().at(0).toString(), kReceiveOnly);
        }
        QVERIFY(OperatorWording::isPlain(kReceiveOnly));
        // The radio's keyer, for the same reason.
        s.slice->setDspMode(DSPMode::CWU);
        pump();
        QVERIFY(!s.model.cwKeyerController()->keyerAllowed());
        QCOMPARE(s.model.cwKeyerController()->refusal().text, kReceiveOnly);
    }

    void onlyAReceiveOnlyTransverterSaysSo()
    {
        Station s;
        QVERIFY(s.slice);
        QSignalSpy changed(&s.model, &RadioModel::transmitRefusalReasonChanged);
        QVERIFY(!s.model.transmitRefusalReason());
        s.go(Band::VHF0, k144HHz);
        QVERIFY(!s.model.transmitRefusalReason());
        QCOMPARE(changed.size(), 0);
        s.go(Band::VHF1, 144300000.0);
        QVERIFY(s.model.transmitRefusalReason());
        QCOMPARE(changed.size(), 1);
        // Its new name at once.
        Transverter renamed = s.model.transverterTable().slot(k144V);
        renamed.name = QStringLiteral("2V");
        QVERIFY(s.model.transverterTable().setSlot(k144V, renamed));
        QCOMPARE(s.model.transmitRefusalReason().value_or(QString()), QStringLiteral("2V is receive only"));
        QCOMPARE(changed.size(), 2);
        s.go(Band::Band20m, k20mHz);
        QVERIFY(!s.model.transmitRefusalReason());
        QCOMPARE(changed.size(), 3);
        QVERIFY(!s.model.moxController()->isRxOnly());
    }

    void theTransmitButtonsAreLockedWithTheReason()
    {
        Station s;
        QVERIFY(s.slice);
        TxApplet applet(&s.model);
        QList<QPushButton*> buttons;
        const auto keying = applet.findChildren<TxKeyingSection*>();
        const auto processing = applet.findChildren<TxProcessingSection*>();
        const auto vox = applet.findChildren<TxVoxSection*>();
        QVERIFY(!keying.isEmpty() && !processing.isEmpty() && !vox.isEmpty());
        buttons << keying.first()->moxButton() << keying.first()->tuneButton()
                << processing.first()->twoToneButton() << vox.first()->button();
        QList<bool> enabledBefore;
        QStringList tipsBefore;
        for (QPushButton* const button : std::as_const(buttons)) {
            QVERIFY(button);
            enabledBefore << button->isEnabled();
            tipsBefore << button->toolTip();
        }
        QVERIFY(enabledBefore.contains(true));
        s.go(Band::VHF1, 144300000.0);
        for (QPushButton* const button : std::as_const(buttons)) {
            QVERIFY(!button->isEnabled());
            QCOMPARE(button->toolTip(), kReceiveOnly);
        }
        s.go(Band::Band20m, k20mHz);
        for (int i = 0; i < buttons.size(); ++i) {
            QCOMPARE(buttons.at(i)->isEnabled(), enabledBefore.at(i));
            QCOMPARE(buttons.at(i)->toolTip(), tipsBefore.at(i));
        }
    }

    // ── Power ────────────────────────────────────────────────────────────

    void rfPowerAndDriveAreTheTransverters()
    {
        Station s;
        QVERIFY(s.slice);
        TransmitModel& tx = s.model.transmitModel();
        tx.setPower(80);
        tx.setPowerForBand(Band::VHF0, 50);
        tx.setPowerForBand(Band::Band10m, 33);
        s.go(Band::VHF0, k144HHz);
        QCOMPARE(tx.power(), 50);
        const float tenMeters = s.model.paProfileManager()->activeProfile()->getGainForBand(Band::Band10m, 50);
        QVERIFY(std::abs(driveByte(50, k144HGainDb) - driveByte(50, tenMeters)) > 5);
        QVERIFY(!s.connection.drives.isEmpty());
        QVERIFY2(std::abs(s.connection.drives.last() - driveByte(50, k144HGainDb)) <= 1,
                 qPrintable(QString::number(s.connection.drives.last())));

        tx.setPower(64);
        pump();
        QCOMPARE(tx.powerForBand(Band::VHF0), 64);
        QCOMPARE(tx.powerForBand(Band::Band10m), 33);
        QVERIFY(std::abs(s.connection.drives.last() - driveByte(64, k144HGainDb)) <= 1);
        s.go(Band::Band20m, k20mHz);
        QCOMPARE(tx.power(), 80);
        QCOMPARE(tx.powerForBand(Band::VHF0), 64);
    }

    void tuneUsesTheTransvertersPowerWhenSet_data()
    {
        QTest::addColumn<bool>("fromTransverter");
        QTest::addColumn<int>("source");
        QTest::newRow("on, tune slider") << true << int(DrivePowerSource::TuneSlider);
        QTest::newRow("on, fixed") << true << int(DrivePowerSource::Fixed);
        QTest::newRow("off, tune slider") << false << int(DrivePowerSource::TuneSlider);
    }
    void tuneUsesTheTransvertersPowerWhenSet()
    {
        QFETCH(bool, fromTransverter);
        QFETCH(int, source);
        Station s;
        QVERIFY(s.slice);
        s.allowKeys();
        TransmitModel& tx = s.model.transmitModel();
        tx.setTuneDrivePowerSource(DrivePowerSource(source));
        tx.setTunePower(5);
        tx.setPowerForBand(Band::VHF0, 50);
        tx.setTunePowerForBand(Band::VHF0, 20);
        s.model.transverterTable().setTunePowerFromTransverter(fromTransverter);
        s.go(Band::VHF0, k144HHz);

        s.connection.log.clear();
        s.connection.drives.clear();
        s.model.setTune(true);
        pump();
        QVERIFY(s.model.isTune());
        const int watts = fromTransverter ? 50 : 20;
        QVERIFY(!s.connection.drives.isEmpty());
        QVERIFY2(std::abs(s.connection.drives.last() - driveByte(watts, k144HGainDb)) <= 1,
                 qPrintable(QStringLiteral("%1, not %2").arg(s.connection.drives.last())
                                .arg(driveByte(watts, k144HGainDb))));
        QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
        QVERIFY(s.at(QStringLiteral("xvtr 111")) >= 0);
        QVERIFY(s.at(QStringLiteral("xvtr 111")) < s.at(QStringLiteral("mox 1")));
        if (fromTransverter) {
            // RF Power moved during TUNE is the transverter's, at once.
            tx.setPower(42);
            pump();
            QCOMPARE(tx.powerForBand(Band::VHF0), 42);
            QVERIFY(std::abs(s.connection.drives.last() - driveByte(42, k144HGainDb)) <= 1);
        }
        s.model.setTune(false);
        QTRY_VERIFY(!s.model.moxController()->isMox());
        QTRY_VERIFY(!s.model.isTune());
        pump();
        QCOMPARE(tx.power(), fromTransverter ? 42 : 50);
        QCOMPARE(tx.tunePowerForBand(Band::VHF0), 20);

        // On 20 m the setting changes nothing.
        s.go(Band::Band20m, k20mHz);
        QCOMPARE(s.model.tuneDrivePowerSourceInUse(), DrivePowerSource(source));
    }
};

QTEST_MAIN(TestTransverterTxModel)
#include "tst_transverter_tx_model.moc"
