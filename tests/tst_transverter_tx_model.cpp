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
//   2026-12-22 - Keys go through the real transmit check; the range, the CW
//                gate outside it, the SWR protection and VOICE. J.J. Boyd
//                (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Moves, edits and keys while on the air or being released:
//                the range, the drive, the relay, the PA and the SWR
//                protection. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - The output pins. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
//   2026-12-22 - Ordinary bands: a key after a band change has the new
//                band's drive. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
//   2026-12-22 - Ordinary bands: a band edge passed on the air ends the key.
//                J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QPushButton>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QTemporaryDir>

#include <algorithm>
#include <cmath>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/MoxController.h"
#include "core/OcMatrix.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/RadioConnection.h"
#include "core/TwoToneController.h"
#include "core/TxChannel.h"
#include "core/UnbuiltFeatureList.h"
#include "core/recordings/AudioFileWriter.h"
#include "core/recordings/RecordingService.h"
#include "core/recordings/VoiceKeyer.h"
#include "core/safety/SwrProtectionController.h"
#include "gui/applets/TxApplet.h"
#include "gui/applets/TxKeyingSection.h"
#include "gui/applets/TxProcessingSection.h"
#include "gui/applets/TxVoxSection.h"
#include "gui/recordings/VoiceButton.h"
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
const QString kOutside144H = QStringLiteral("Outside 144H's range");
const QString kNoTwoMeters =
    QStringLiteral("Above 61.44 MHz this radio transmits only through a transverter.");
const QString kStillSetting =
    QStringLiteral("The radio is still being set for this band. Try again.");
constexpr int k144HWatts = 5;
constexpr int k20mWatts = 80;
constexpr int k10mWatts = 20;
constexpr double k10mHz = 28400000.0;
// PA telemetry over the SWR limit, clear of the open-antenna check, as in
// tst_radio_model_drive_path.
constexpr quint16 kHighSwrFwdRaw = 3000;
constexpr quint16 kHighSwrRevRaw = 1600;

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
    bool logPins{false};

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
    void setBandOutputs(BandOutputs outputs) override
    {
        if (logPins) {
            log << QStringLiteral("pins %1/%2").arg(outputs.rx, 2, 16, QLatin1Char('0'))
                                               .arg(outputs.tx, 2, 16, QLatin1Char('0'));
        }
        RadioConnection::setBandOutputs(outputs);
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

// The drive byte for `watts` at `gainDb` (console.cs:46799-46815 and
// NetworkIO.cs:199-212 [v2.10.3.15]).
int driveByte(int watts, double gainDb)
{
    const double dbm = 10.0 * std::log10(watts * 1000.0) - gainDb;
    const double volts = std::sqrt(std::pow(10.0, dbm * 0.1) * 0.05);
    return int(255.0 * std::min(volts / 0.8 * 1.02, 1.0));
}

constexpr int kReleaseMs = 150;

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
        // The radio's own microphone, so no key waits for this computer's.
        model.transmitModel().setMicSource(MicSource::Radio);
        model.installBandPlanMoxCheckForTest();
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
    // MOX as the operator presses it, through the real transmit check.
    bool key()
    {
        model.setMoxFromButton(true);
        return QTest::qWaitFor([this] {
            return model.moxController()->state() == MoxState::Tx && at(QStringLiteral("mox 1")) >= 0;
        });
    }
    bool unkey()
    {
        model.setMoxFromButton(false);
        return QTest::qWaitFor([this] {
            return model.moxController()->state() == MoxState::Rx && at(QStringLiteral("mox 0")) >= 0;
        });
    }
    // Different powers on 20 m and 144H, so a drive tells whose it is.
    void setPowers()
    {
        model.transmitModel().setPower(k20mWatts);
        model.transmitModel().setPowerForBand(Band::VHF0, k144HWatts);
        model.transmitModel().setPowerForBand(Band::Band10m, k10mWatts);
        connection.drives.clear();
    }
    int driveOn(Band band, int watts) const
    {
        return driveByte(watts, model.paProfileManager()->activeProfile()->getGainForBand(band,
                                                                                          watts));
    }
    int drive20m() const { return driveOn(Band::Band20m, k20mWatts); }
    int drive10m() const { return driveOn(Band::Band10m, k10mWatts); }
    bool driveIs(int level) const
    {
        return !connection.drives.isEmpty() && std::abs(connection.drives.last() - level) <= 1;
    }
    // MOX released, with the radio's own MOX off and the walk not yet over.
    bool releaseHalfway()
    {
        model.moxController()->setTimerIntervals(0, 0, 0, 0, kReleaseMs, 0);
        model.setMoxFromButton(false);
        return QTest::qWaitFor([this] {
            return model.moxController()->state() == MoxState::TxToRxFlush
                && at(QStringLiteral("mox 0")) >= 0;
        }) && model.isTransmitting() && !model.moxController()->isMox();
    }
    bool settled()
    {
        const bool done = QTest::qWaitFor([this] { return !model.isTransmitting(); });
        pump();
        return done;
    }
    // Enough samples to trip the SWR protection, were it on.
    void highSwr()
    {
        for (int i = 0; i < 4; ++i) {
            model.handlePaTelemetryForTest(kHighSwrFwdRaw, kHighSwrRevRaw, 0, 0, 0, 0);
        }
        pump();
    }
    void protectSwr()
    {
        model.swrProt().setEnabled(true);
        model.swrProt().setLimit(2.0f);
        model.swrProt().setWindBackEnabled(false);
        model.swrProt().setDisableOnTune(false);
    }
    // 144H: pin 1 on receive, pin 2 on transmit. 144V: pin 3 and pin 4.
    // 20 m: pin 5 and pin 6.
    void setPins()
    {
        OcMatrix& pins = model.ocMatrixMutable();
        pins.setPin(Band::VHF0, 0, /*tx=*/false, true);
        pins.setPin(Band::VHF0, 1, /*tx=*/true, true);
        pins.setPin(Band::VHF1, 2, /*tx=*/false, true);
        pins.setPin(Band::VHF1, 3, /*tx=*/true, true);
        pins.setPin(Band::Band20m, 4, /*tx=*/false, true);
        pins.setPin(Band::Band20m, 5, /*tx=*/true, true);
        pump();
        connection.logPins = true;
        connection.log.clear();
    }
    int rxPins() const { return connection.bandOutputs().rx; }
    int txPins() const { return connection.bandOutputs().tx; }
    int at(const QString& entry) const { return int(connection.log.indexOf(entry)); }
    int lastAt(const QString& entry) const { return int(connection.log.lastIndexOf(entry)); }
    bool keyerOn() const { return model.cwKeyerController()->wireState().enable; }
};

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
        QVERIFY2(s.key(), qPrintable(s.model.moxController()->lastRefusal().text));
        QVERIFY2(s.at(expected) >= 0, qPrintable(s.connection.log.join(QStringLiteral(", "))));
        QVERIFY(s.at(expected) < s.at(QStringLiteral("mox 1")));
        QVERIFY(s.unkey());
    }

    // ── The transverter's range ──────────────────────────────────────────

    void aKeyOutsideTheRangeIsRefused()
    {
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, 145999000.0);
        s.slice->setDspMode(DSPMode::LSB);
        s.connection.log.clear();
        QVERIFY2(s.key(), qPrintable(s.model.moxController()->lastRefusal().text));
        QVERIFY(s.unkey());

        // XIT takes the carrier to 146.001 with the slice still on 144H, and
        // extended transmit does not change that.
        s.slice->setXitHz(2000);
        s.slice->setXitEnabled(true);
        QCOMPARE(s.slice->transverterSlot(), k144H);
        for (const char* extended : {"False", "True"}) {
            AppSettings::instance().setValue(QStringLiteral("ExtendedTransmit"), QString::fromLatin1(extended));
            QSignalSpy rejected(s.model.moxController(), &MoxController::moxRejected);
            s.connection.log.clear();
            s.model.setMoxFromButton(true);
            pump();
            QVERIFY(!s.model.moxController()->isMox());
            QCOMPARE(rejected.size(), 1);
            QCOMPARE(rejected.last().at(0).toString(), kOutside144H);
            QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        }
        QVERIFY(OperatorWording::isPlain(kOutside144H));
    }

    void theKeyerClosesOutsideTheRange()
    {
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, 145999000.0);
        s.slice->setDspMode(DSPMode::CWU);
        s.connection.answer();
        pump();
        QVERIFY2(s.keyerOn(), qPrintable(s.model.cwKeyerController()->refusal().text));

        // The carrier past the end, with the slice still on 144H.
        s.connection.log.clear();
        s.slice->setXitHz(2000);
        s.slice->setXitEnabled(true);
        pump();
        QVERIFY(!s.keyerOn());
        QVERIFY(s.at(QStringLiteral("keyer 0")) >= 0);
        QCOMPARE(s.model.cwKeyerController()->refusal().text, kOutside144H);
        s.slice->setXitEnabled(false);
        pump();
        QVERIFY(s.keyerOn());

        // Tuned past the end the slice is on 2 m itself, where the band plan
        // does not allow it. Off first, and it stays off.
        s.connection.log.clear();
        s.slice->setFrequency(146001000.0);
        pump();
        QCOMPARE(s.slice->transverterSlot(), -1);
        QCOMPARE(s.connection.log.value(0), QStringLiteral("keyer 0"));
        s.connection.answer();
        pump();
        QVERIFY(!s.model.transmitRoutePending());
        QVERIFY(!s.keyerOn());
        QVERIFY(!s.model.bandPlanCheckForTxSlice(true).ok);
        s.go(Band::VHF0, 145999000.0);
        s.connection.answer();
        pump();
        QVERIFY(s.keyerOn());

        // The range itself moved under a carrier still inside the band.
        s.slice->setXitHz(-1000);
        s.slice->setXitEnabled(true);
        pump();
        QVERIFY(s.keyerOn());
        Transverter edited = s.model.transverterTable().slot(k144H);
        edited.beginMhz = 145.9985;
        QVERIFY(s.model.transverterTable().setSlot(k144H, edited));
        pump();
        QCOMPARE(s.slice->transverterSlot(), k144H);
        QVERIFY(!s.keyerOn());
        QCOMPARE(s.model.cwKeyerController()->refusal().text, kOutside144H);
    }

    // ── The SWR protection ───────────────────────────────────────────────

    void swrProtectionIsOffOnlyThroughTheTransverterOutput_data()
    {
        QTest::addColumn<int>("band");
        QTest::addColumn<double>("hz");
        QTest::addColumn<bool>("trips");
        QTest::newRow("144H, XVTR output") << int(Band::VHF0) << k144HHz << false;
        QTest::newRow("1296, antenna output") << int(Band::VHF2) << 1296100000.0 << true;
        QTest::newRow("20 m") << int(Band::Band20m) << k20mHz << true;
    }
    void swrProtectionIsOffOnlyThroughTheTransverterOutput()
    {
        QFETCH(int, band);
        QFETCH(double, hz);
        QFETCH(bool, trips);
        Station s;
        QVERIFY(s.slice);
        s.protectSwr();
        s.go(Band(band), hz);
        QCOMPARE(s.model.swrProt().transverterXvtrOutput(), !trips);
        QVERIFY(s.key());
        QCOMPARE(s.model.swrProt().transverterXvtrOutput(), s.connection.transverterTx().relay);
        s.highSwr();
        QVERIFY(s.model.swrProt().measuredSwr() > 2.0f);
        QCOMPARE(s.model.swrProt().highSwr(), trips);
        QCOMPARE(s.model.transmitModel().swrProtectFactor() < 1.0f, trips);
        QVERIFY(s.unkey());
    }

    // Leaving 144H on the air: protected before the relay or the frequency
    // moves, and with no unkey between.
    void leavingATransverterOnTheAirIsProtectedAtOnce()
    {
        Station s;
        QVERIFY(s.slice);
        s.protectSwr();
        s.go(Band::VHF0, k144HHz);
        QVERIFY(s.key());
        s.highSwr();
        QVERIFY(!s.model.swrProt().highSwr());

        s.connection.log.clear();
        s.slice->setFrequency(k20mHz);
        QVERIFY(!s.model.swrProt().transverterXvtrOutput());
        pump();
        QVERIFY(s.model.moxController()->isMox());
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
        QVERIFY(s.at(QStringLiteral("xvtr 000")) >= 0);
        QVERIFY(s.at(QStringLiteral("xvtr 000")) < s.at(QStringLiteral("freq 14050000")));
        s.highSwr();
        QVERIFY(s.model.swrProt().highSwr());

        // And not back onto one until the unkey.
        s.slice->setFrequency(k144HHz);
        QCOMPARE(s.slice->frequency(), k20mHz);
        QVERIFY(!s.model.swrProt().transverterXvtrOutput());
        QVERIFY(s.unkey());
    }

    void swrProtectionFollowsTheTransverterAndTheSlice()
    {
        Station s;
        QVERIFY(s.slice);
        const auto agree = [&s](bool xvtr) {
            return s.model.swrProt().transverterXvtrOutput() == xvtr
                && s.connection.transverterTx().relay == xvtr;
        };
        s.go(Band::VHF0, k144HHz);
        QVERIFY(agree(true));
        Transverter edited = s.model.transverterTable().slot(k144H);
        edited.txThrough = TransmitThrough::AntennaOutput;
        QVERIFY(s.model.transverterTable().setSlot(k144H, edited));
        pump();
        QVERIFY(agree(false));
        edited.txThrough = TransmitThrough::XvtrOutput;
        QVERIFY(s.model.transverterTable().setSlot(k144H, edited));
        pump();
        QVERIFY(agree(true));

        SliceModel* const other = s.model.sliceById(s.model.addSlice(QStringLiteral("pan-1")));
        QVERIFY(other);
        other->setFrequency(k20mHz);
        pump();
        QVERIFY(agree(true));
        QVERIFY(s.model.requestTxHandoffToSlice(other->sliceIndex()));
        pump();
        QVERIFY(agree(false));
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
        s.go(Band::VHF0, k144HHz);
        s.slice->setDspMode(DSPMode::CWU);
        s.connection.answer();
        pump();
        QVERIFY(!s.model.transmitRoutePending());
        QVERIFY(s.keyerOn());
        s.connection.log.clear();
        s.model.wireCwKeyerConnectionForTest();
        QVERIFY(s.model.transmitRoutePending());
        QVERIFY(s.at(QStringLiteral("xvtr 111")) >= 0);
        // Nothing opens the new radio's keyer until it has been sent the rest.
        QVERIFY(s.at(QStringLiteral("keyer 0")) >= 0);
        QCOMPARE(s.at(QStringLiteral("keyer 1")), -1);
        pump();
        s.connection.answer();
        pump();
        QVERIFY2(s.at(QStringLiteral("xvtr 111")) < s.at(QStringLiteral("keyer 1")),
                 qPrintable(s.connection.log.join(QStringLiteral(", ")) + QStringLiteral("; ")
                            + s.model.cwKeyerController()->refusal().text));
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
        QVERIFY(s.model.transmitRoutePending());
        QCOMPARE(s.at(QStringLiteral("keyer 1")), -1);
        s.connection.answer();
        pump();
        QVERIFY(!s.model.transmitRoutePending());
        QVERIFY(s.keyerOn());
        log = s.connection.log.join(QStringLiteral(", "));
        for (const char* entry : {"xvtr 111", "freq 28050000", "drive", "report"}) {
            const int sent = s.lastAt(QString::fromLatin1(entry));
            QVERIFY2(sent >= 0 && sent < s.at(QStringLiteral("keyer 1")),
                     qPrintable(QLatin1String(entry) + QStringLiteral(": ") + log));
        }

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

    // ── The output pins (AC14) ───────────────────────────────────────────

    // Two transverters on one IF band: the pins are the one's whose receive
    // relays are set, never both.
    void theReceivePinsAreTheRelaysOwners()
    {
        Station s;
        QVERIFY(s.slice);
        Transverter horizontal = s.model.transverterTable().slot(k144H);
        horizontal.input = RxJack::XvtrIn;
        QVERIFY(s.model.transverterTable().setSlot(k144H, horizontal));
        Transverter vertical = s.model.transverterTable().slot(k144V);
        vertical.input = RxJack::Rx2;
        QVERIFY(s.model.transverterTable().setSlot(k144V, vertical));
        s.setPins();
        s.go(Band::VHF0, k144HHz);
        SliceModel* const other = s.model.sliceById(s.model.addSlice(QStringLiteral("pan-1")));
        QVERIFY(other);
        s.model.onBandButtonClicked(other, Band::VHF1);
        pump();
        QCOMPARE(other->transverterSlot(), k144V);
        QCOMPARE(s.model.txBoundSlice(), s.slice);
        QCOMPARE(s.rxPins(), 0x01);
        QCOMPARE(s.txPins(), 0x02);
        // The transverters' own actions count, not HF's.
        s.model.ocMatrixMutable().setPinAction(OcGroup::Hf, 1, OcMatrix::TXPinAction::Tune);
        pump();
        QCOMPARE(s.txPins(), 0x02);
        s.model.ocMatrixMutable().setPinAction(OcGroup::Transverter, 1,
                                               OcMatrix::TXPinAction::Tune);
        pump();
        QCOMPARE(s.txPins(), 0x00);
        s.model.setTune(true);
        QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
        QCOMPARE(s.txPins(), 0x02);
        QVERIFY(s.lastAt(QStringLiteral("pins 01/02")) < s.at(QStringLiteral("mox 1")));
        s.model.setTune(false);
        QVERIFY(s.settled());
        QCOMPARE(s.txPins(), 0x00);
        // Back on 20 m, the pins are 20 m's; 144V has the relays to itself.
        s.go(Band::Band20m, k20mHz);
        QCOMPARE(s.txPins(), 0x20);
    }

    void thePinsGoBehindTheRelayAndAheadOfTheKey()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPins();
        s.go(Band::VHF0, k144HHz);
        const QString log = s.connection.log.join(QStringLiteral(", "));
        const int relay = s.at(QStringLiteral("xvtr 111"));
        QVERIFY2(relay >= 0, qPrintable(log));
        // Never 144H's transmit pin before its relay.
        for (int i = 0; i < relay; ++i) {
            QVERIFY2(!s.connection.log.at(i).endsWith(QStringLiteral("/02")), qPrintable(log));
        }
        QCOMPARE(s.connection.bandOutputs().txBand, int(Band::VHF0));
        s.connection.log.clear();
        QVERIFY(s.key());
        const int pins = s.at(QStringLiteral("pins 01/02"));
        QVERIFY2(pins >= 0 && pins < s.at(QStringLiteral("mox 1")),
                 qPrintable(s.connection.log.join(QStringLiteral(", "))));
        QVERIFY(s.unkey());
        QVERIFY(s.settled());
        QCOMPARE(s.rxPins(), 0x01);
    }

    // The transmit slice is closed under the key: the pins wait for the
    // unkey with the relay.
    void thePinsWaitForTheUnkeyWithTheRelay()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.configureStreamPoolForTest(4, 4, 192000);
        s.setPins();
        SliceModel* const next = s.model.sliceById(s.model.addSlice(QStringLiteral("pan-1")));
        QVERIFY(next);
        next->setFrequency(k144HHz);
        pump();
        QCOMPARE(s.model.txBoundSlice(), s.slice);
        QVERIFY(s.key());
        QCOMPARE(s.txPins(), 0x20);
        s.connection.log.clear();
        s.model.moxController()->setTimerIntervals(0, 0, 0, kReleaseMs, kReleaseMs, 0);
        s.model.removeSlice(s.slice->sliceIndex());
        // An edit while the key goes out moves nothing either.
        s.model.ocMatrixMutable().setPin(Band::VHF0, 6, /*tx=*/true, true);
        pump();
        QVERIFY2(s.connection.log.filter(QStringLiteral("pins")).isEmpty(),
                 qPrintable(s.connection.log.join(QStringLiteral(", "))));
        QVERIFY(s.settled());
        QTRY_COMPARE(s.model.txBoundSlice(), next);
        QTRY_COMPARE(s.txPins(), 0x42);
        const QString log = s.connection.log.join(QStringLiteral(", "));
        const int moved = s.at(QStringLiteral("pins 01/42"));
        QVERIFY2(moved > s.at(QStringLiteral("mox 0")), qPrintable(log));
        QVERIFY2(moved > s.at(QStringLiteral("xvtr 111")), qPrintable(log));
    }

    void removingATransverterClearsItsPins_data()
    {
        QTest::addColumn<bool>("onAir");
        QTest::newRow("receiving") << false;
        QTest::newRow("on the air") << true;
    }
    void removingATransverterClearsItsPins()
    {
        QFETCH(bool, onAir);
        Station s;
        QVERIFY(s.slice);
        s.setPins();
        s.go(Band::VHF0, k144HHz);
        QCOMPARE(s.txPins(), 0x02);
        QVERIFY(!onAir || s.key());
        s.connection.log.clear();
        s.model.transverterTable().removeSlot(k144H);
        pump();
        // On the air its transmit pin stays on until its relay has let go.
        const int pinsOff = s.at(QStringLiteral("pins 00/00"));
        QVERIFY2(pinsOff > s.at(QStringLiteral("xvtr 000")) && s.at(QStringLiteral("xvtr 000")) >= 0,
                 qPrintable(s.connection.log.join(QStringLiteral(", "))));
        const OcMatrix& pins = s.model.ocMatrix();
        QCOMPARE(int(pins.maskFor(Band::VHF0, false)), 0);
        QCOMPARE(int(pins.maskFor(Band::VHF0, true)), 0);
        QCOMPARE(int(pins.maskFor(Band::VHF1, false)), 0x04);
        QCOMPARE(s.slice->transverterSlot(), -1);
        QVERIFY(s.connection.bandOutputs().txBand != int(Band::VHF0));
        QCOMPARE(s.txPins(), 0);
    }

    // ── CW with a transmit pin (JJ's decision, 2026-12-22) ───────────────

    // A key in the radio's jack sends before the app can switch the pins, so
    // the radio's keyer stays off while a key would change them.
    void theKeyerIsOffWhileAKeyWouldSwitchThePins()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setDspMode(DSPMode::CWU);
        s.setPins();
        // An ordinary band with different pins keeps its keyer.
        s.connection.answer();
        pump();
        QVERIFY(s.keyerOn());
        const auto refused = [&s] {
            return !s.keyerOn()
                && s.model.cwKeyerController()->refusal().text
                       == QString::fromLatin1(safety::kCwGateTransmitPinsText);
        };
        const auto answered = [&s] {
            s.connection.answer();
            pump();
        };
        s.slice->setFrequency(k144HHz);
        pump();
        answered();
        QVERIFY2(refused(), qPrintable(s.model.cwKeyerController()->refusal().text));
        QCOMPARE(s.at(QStringLiteral("keyer 1")), -1);

        // The same pins both ways: nothing to switch. On again only after the
        // radio has the pins.
        OcMatrix& pins = s.model.ocMatrixMutable();
        s.connection.log.clear();
        pins.setPin(Band::VHF0, 0, /*tx=*/false, false);
        pins.setPin(Band::VHF0, 1, /*tx=*/false, true);
        pump();
        QVERIFY(!s.keyerOn());
        answered();
        QVERIFY(s.keyerOn());
        QVERIFY2(s.lastAt(QStringLiteral("pins 02/02")) < s.at(QStringLiteral("report"))
                     && s.at(QStringLiteral("report")) < s.at(QStringLiteral("keyer 1")),
                 qPrintable(s.connection.log.join(QStringLiteral(", "))));

        // A pin added: off ahead of it.
        s.connection.log.clear();
        pins.setPin(Band::VHF0, 3, /*tx=*/true, true);
        pump();
        QVERIFY(refused());
        QVERIFY2(s.at(QStringLiteral("keyer 0")) >= 0
                     && s.at(QStringLiteral("keyer 0")) < s.at(QStringLiteral("pins 02/0a")),
                 qPrintable(s.connection.log.join(QStringLiteral(", "))));
        // On for TUNE alone, a CW key does not move it.
        pins.setPinAction(OcGroup::Transverter, 3, OcMatrix::TXPinAction::Tune);
        pump();
        answered();
        QVERIFY(s.keyerOn());
        pins.setPinAction(OcGroup::Transverter, 3, OcMatrix::TXPinAction::Mox);
        pump();
        QVERIFY(refused());

        // The slice moved off the transverter.
        s.slice->setFrequency(k20mHz);
        pump();
        answered();
        QVERIFY2(s.keyerOn(), qPrintable(s.model.cwKeyerController()->refusal().text));
        // The transverter taken away.
        s.slice->setFrequency(k144HHz);
        pump();
        answered();
        QVERIFY(refused());
        s.model.transverterTable().removeSlot(k144H);
        s.slice->setFrequency(k20mHz);
        pump();
        answered();
        QVERIFY2(s.keyerOn(), qPrintable(s.model.cwKeyerController()->refusal().text));
    }

    // ── Moving while a key is on, coming or going ────────────────────────

    // MOX is off and the radio is not yet back in receive: 20 m's drive is
    // still the one a new key would use.
    void aMoveOntoATransverterDuringTheReleaseIsRefused()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        QVERIFY(s.key());
        QVERIFY(s.releaseHalfway());
        s.connection.log.clear();
        QSignalSpy refused(&s.model, &RadioModel::sliceRetuneRejected);
        s.slice->setFrequency(k144HHz);
        QCOMPARE(s.slice->frequency(), k20mHz);
        QCOMPARE(refused.size(), 1);
        QCOMPARE(refused.last().at(1).toString(),
                 QStringLiteral("Slice A stayed on 14.0500\u00A0MHz. Stop transmitting before moving it "
                                "to a transverter."));
        QVERIFY(s.key());
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
        QCOMPARE(s.at(QStringLiteral("freq 28050000")), -1);
        QVERIFY(s.unkey());
        QVERIFY(s.settled());

        // And once it is over it goes, with its own drive.
        s.slice->setFrequency(k144HHz);
        pump();
        QCOMPARE(s.slice->transverterSlot(), k144H);
        QVERIFY(s.driveIs(driveByte(k144HWatts, k144HGainDb)));
        QVERIFY(s.key());
        QCOMPARE(s.connection.transverterTx(), (TransverterTx{true, true, true}));
        QVERIFY(s.driveIs(driveByte(k144HWatts, k144HGainDb)));
        QVERIFY(s.unkey());
    }

    // The key is asked for and has not reached the radio.
    void aMoveOntoATransverterAsTheKeyBeginsIsRefused_data()
    {
        QTest::addColumn<bool>("beforeTheCommit");
        QTest::newRow("as MOX changes") << true;
        QTest::newRow("before the radio is told") << false;
    }
    void aMoveOntoATransverterAsTheKeyBeginsIsRefused()
    {
        QFETCH(bool, beforeTheCommit);
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        const QMetaObject::Connection move = connect(
            s.model.moxController(), &MoxController::moxChanging, this,
            [&s, beforeTheCommit](int, bool, bool on) {
                if (on && beforeTheCommit) { s.slice->setFrequency(k144HHz); }
            });
        s.model.setMoxFromButton(true);
        disconnect(move);
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        if (!beforeTheCommit) { s.slice->setFrequency(k144HHz); }
        QCOMPARE(s.slice->frequency(), k20mHz);
        QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
        QCOMPARE(s.at(QStringLiteral("freq 28050000")), -1);
        QTRY_COMPARE(s.model.moxController()->state(), MoxState::Tx);
        QVERIFY(s.unkey());
    }

    // The transmit slice is closed under the key: nothing of the next one
    // goes to the radio before receive.
    void closingTheTransmitSliceOnTheAirWaitsForReceive_data()
    {
        QTest::addColumn<double>("nextHz");
        QTest::addColumn<QString>("nextFreq");
        QTest::addColumn<QString>("nextRoute");
        QTest::newRow("next on 144H") << k144HHz << QStringLiteral("freq 28050000")
                                      << QStringLiteral("xvtr 111");
        QTest::newRow("next on 40 m") << 7100000.0 << QStringLiteral("freq 7100000")
                                      << QStringLiteral("xvtr 000");
    }
    void closingTheTransmitSliceOnTheAirWaitsForReceive()
    {
        QFETCH(double, nextHz);
        QFETCH(QString, nextFreq);
        QFETCH(QString, nextRoute);
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        s.model.configureStreamPoolForTest(4, 4, 192000);
        SliceModel* const next = s.model.sliceById(s.model.addSlice(QStringLiteral("pan-1")));
        QVERIFY(next);
        next->setFrequency(nextHz);
        pump();
        QCOMPARE(s.model.txBoundSlice(), s.slice);
        QVERIFY(s.key());
        s.connection.log.clear();
        s.connection.drives.clear();
        s.model.moxController()->setTimerIntervals(0, 0, 0, kReleaseMs, kReleaseMs, 0);
        s.model.removeSlice(s.slice->sliceIndex());
        QVERIFY(!s.model.moxController()->isMox());
        const auto quiet = [&s] {
            return s.connection.log.filter(QRegularExpression(
                QStringLiteral("^(xvtr|freq|drive)"))).isEmpty();
        };
        pump();
        QVERIFY2(quiet(), qPrintable(s.connection.log.join(QStringLiteral(", "))));
        QCOMPARE(s.at(QStringLiteral("mox 0")), -1);
        // No key before there is a slice to transmit on.
        s.model.setMoxFromButton(true);
        QVERIFY(!s.model.moxController()->isMox());
        QTRY_VERIFY(s.at(QStringLiteral("mox 0")) >= 0);
        QCOMPARE(s.model.moxController()->state(), MoxState::TxToRxFlush);
        QVERIFY2(quiet(), qPrintable(s.connection.log.join(QStringLiteral(", "))));
        QVERIFY(s.settled());
        QTRY_COMPARE(s.model.txBoundSlice(), next);
        QVERIFY(next->isTxSlice());
        pump();
        QVERIFY(s.at(nextFreq) > s.at(QStringLiteral("mox 0")));
        s.model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        QVERIFY(s.key());
        QCOMPARE(through(s.connection.transverterTx()), nextRoute);
        QVERIFY(s.unkey());
    }

    // Leaving one in the same moment is allowed, but nothing keys until the
    // new band's drive has been read.
    void leavingATransverterDuringTheReleaseWaitsForTheNewDrive()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        s.go(Band::VHF0, k144HHz);
        QVERIFY(s.key());
        QVERIFY(s.releaseHalfway());
        s.slice->setFrequency(k20mHz);
        QCOMPARE(s.slice->frequency(), k20mHz);
        s.connection.log.clear();
        QSignalSpy rejected(s.model.moxController(), &MoxController::moxRejected);
        s.model.setMoxFromButton(true);
        QVERIFY(!s.model.moxController()->isMox());
        QCOMPARE(rejected.size(), 1);
        QCOMPARE(rejected.last().at(0).toString(), kStillSetting);
        QVERIFY(OperatorWording::isPlain(kStillSetting));
        QVERIFY(s.settled());
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        QVERIFY(s.driveIs(s.drive20m()));
        s.model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        QVERIFY(s.key());
        QVERIFY(s.driveIs(s.drive20m()));
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
        QVERIFY(s.unkey());
    }

    void leavingATransverterOnTheAirKeepsItsDriveUntilTheUnkey()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        s.go(Band::VHF0, k144HHz);
        QVERIFY(s.key());
        s.connection.log.clear();
        s.connection.drives.clear();
        s.slice->setFrequency(k20mHz);
        pump();
        QVERIFY(s.model.moxController()->isMox());
        QVERIFY(s.connection.drives.isEmpty());
        QVERIFY(!s.connection.transverterTx().relay);
        QVERIFY(s.unkey());
        QVERIFY(s.settled());
        QVERIFY(s.driveIs(s.drive20m()));
        QCOMPARE(s.connection.log.filter(QStringLiteral("xvtr 1")).size(), 0);
    }

    // Moving off 144H with no receiver free: the slice shows where it is.
    void aRefusedMoveOnTheAirShowsWhereTheSliceIs()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        s.model.configureStreamPoolForTest(1, 4, 192000);
        s.go(Band::VHF0, k144HHz);
        SliceModel* const other = s.model.sliceById(s.model.addSlice(QStringLiteral("pan-0")));
        QVERIFY(other);
        other->setFrequency(k144HHz + 10000.0);
        pump();
        QCOMPARE(other->transverterSlot(), k144H);
        QVERIFY(s.slice->streamIndex() >= 0);
        QCOMPARE(other->streamIndex(), s.slice->streamIndex());
        QVERIFY(s.key());
        QSignalSpy refused(&s.model, &RadioModel::sliceRetuneRejected);
        // 13 MHz is no transmit band either, so MOX drops first.
        for (const double hz : {k20mHz, 13000000.0}) {
            s.connection.drives.clear();
            s.slice->setFrequency(hz);
            QCOMPARE(s.slice->frequency(), k144HHz);
            QCOMPARE(s.slice->transverterSlot(), k144H);
            QVERIFY(refused.last().at(1).toString().startsWith(
                QStringLiteral("Slice A stayed on 144.0500\u00A0MHz. ")));
            pump();
            QCOMPARE(s.model.ifHzForSlice(*s.slice, s.slice->frequency()), 28050000.0);
            QCOMPARE(s.at(QStringLiteral("freq 14050000")), -1);
            QVERIFY(s.connection.transverterTx().relay);
            QVERIFY(s.model.swrProt().transverterXvtrOutput());
            QVERIFY(s.connection.drives.isEmpty()
                    || s.driveIs(driveByte(k144HWatts, k144HGainDb)));
        }
        QVERIFY(s.settled());
        QVERIFY(!s.model.moxController()->isMox());
        // The next key has 144H's drive.
        s.model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        QVERIFY(s.key());
        QVERIFY2(s.driveIs(driveByte(k144HWatts, k144HGainDb)),
                 qPrintable(s.connection.log.join(QStringLiteral(", "))));
        QVERIFY(s.unkey());
    }

    // ── Ordinary bands: the drive after a band change ────────────────────

    // Pressed on another band before the last key is fully released, and
    // still held: told once, then keyed as soon as the new drive is set.
    void aHeldKeyWaitsForTheNewBandsDrive_data()
    {
        QTest::addColumn<bool>("vox");
        QTest::newRow("radio PTT") << false;
        QTest::newRow("VOX") << true;
    }
    void aHeldKeyWaitsForTheNewBandsDrive()
    {
        QFETCH(bool, vox);
        Station s;
        QVERIFY(s.slice);
        MoxController* const mox = s.model.moxController();
        mox->onModeChanged(DSPMode::USB);
        s.setPowers();
        QVERIFY(s.key());
        QVERIFY(s.releaseHalfway());
        s.slice->setFrequency(k10mHz);
        pump();
        s.connection.log.clear();
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        if (vox) { mox->onVoxActive(true); } else { mox->onMicPttFromRadio(true); }
        QVERIFY(!mox->isMox());
        QCOMPARE(rejected.size(), 1);
        QCOMPARE(rejected.last().at(0).toString(), kStillSetting);
        QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
        QVERIFY2(s.driveIs(s.drive10m()), qPrintable(QString::number(s.connection.drives.value(0))));
        QVERIFY(s.at(QStringLiteral("drive")) >= 0);
        QVERIFY(s.at(QStringLiteral("drive")) < s.at(QStringLiteral("mox 1")));
        QCOMPARE(rejected.size(), 1);
        mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
        if (vox) { mox->onVoxActive(false); } else { mox->onMicPttFromRadio(false); }
        QTRY_COMPARE(mox->state(), MoxState::Rx);
    }

    // A key that is asked for once is never lost: the new drive is set and
    // sent ahead of it.
    void aKeyAskedForOnceTakesTheNewBandsDrive_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<bool>("radioStillKeyed");
        for (const char* const source : {"button", "tci", "cat", "space", "device", "tune"}) {
            QTest::newRow(source) << QString::fromLatin1(source) << false;
        }
        QTest::newRow("tci, before the radio is off") << QStringLiteral("tci") << true;
    }
    void aKeyAskedForOnceTakesTheNewBandsDrive()
    {
        QFETCH(QString, source);
        QFETCH(bool, radioStillKeyed);
        Station s;
        QVERIFY(s.slice);
        MoxController* const mox = s.model.moxController();
        s.model.transmitModel().setTuneDrivePowerSource(DrivePowerSource::DriveSlider);
        s.setPowers();
        QVERIFY(s.key());
        if (radioStillKeyed) {
            mox->setTimerIntervals(0, 0, 0, kReleaseMs, kReleaseMs, 0);
            s.model.setMoxFromButton(false);
            QCOMPARE(mox->state(), MoxState::TxToRxInFlight);
        } else {
            QVERIFY(s.releaseHalfway());
        }
        s.slice->setFrequency(k10mHz);
        pump();
        s.connection.log.clear();
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        KeyerIdentity device;
        device.deviceId = QByteArrayLiteral("phone");
        if (source == QLatin1String("button")) {
            s.model.setMoxFromButton(true);
        } else if (source == QLatin1String("tci")) {
            s.model.setMox(true);
        } else if (source == QLatin1String("cat")) {
            mox->onCatPtt(true);
        } else if (source == QLatin1String("space")) {
            s.model.setHoldToTalk(true);
        } else if (source == QLatin1String("device")) {
            mox->setMox(true, device);
        } else {
            s.model.setTune(true);
        }
        QVERIFY(mox->isMox());
        QCOMPARE(rejected.size(), 0);
        QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
        QVERIFY(s.at(QStringLiteral("drive")) >= 0);
        QVERIFY(s.at(QStringLiteral("drive")) < s.at(QStringLiteral("mox 1")));
        QVERIFY2(s.driveIs(s.drive10m()), qPrintable(QString::number(s.connection.drives.last())));
        QCOMPARE(s.model.transmitModel().powerForBand(Band::Band20m), k20mWatts);
        QCOMPARE(s.model.transmitModel().powerForBand(Band::Band10m), k10mWatts);
        mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
        if (source == QLatin1String("tune")) {
            s.model.setTune(false);
        } else {
            mox->setMox(false, mox->currentKeyer());
        }
        QTRY_COMPARE(mox->state(), MoxState::Rx);
        QTRY_VERIFY(!s.model.isTune());
    }

    void aRetuneInsideTheBandIsNeverRefused()
    {
        Station s;
        QVERIFY(s.slice);
        MoxController* const mox = s.model.moxController();
        s.setPowers();
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        for (const bool held : {false, true}) {
            mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
            QVERIFY(s.key());
            QVERIFY(s.releaseHalfway());
            s.slice->setFrequency(s.slice->frequency() + 5000.0);
            pump();
            s.connection.log.clear();
            if (held) { mox->onMicPttFromRadio(true); } else { s.model.setMoxFromButton(true); }
            QVERIFY(mox->isMox());
            QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
            mox->setTimerIntervals(0, 0, 0, 0, 0, 0);
            if (held) { mox->onMicPttFromRadio(false); } else { s.model.setMoxFromButton(false); }
            QTRY_COMPARE(mox->state(), MoxState::Rx);
        }
        QCOMPARE(rejected.size(), 0);
        QVERIFY(s.connection.drives.isEmpty() || s.driveIs(s.drive20m()));
    }

    // Tuned to another band with the key down: the drive holds, and the new
    // band's is set at the unkey, as Thetis does.
    void aBandChangeOnTheAirTakesItsDriveAtTheUnkey()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        QVERIFY(s.key());
        s.connection.drives.clear();
        s.slice->setFrequency(k10mHz);
        pump();
        QVERIFY(s.model.moxController()->isMox());
        QVERIFY(s.connection.drives.isEmpty());
        QCOMPARE(s.model.transmitModel().power(), k20mWatts);
        QVERIFY(s.unkey());
        QVERIFY(s.settled());
        QVERIFY(s.driveIs(s.drive10m()));
        QCOMPARE(s.model.transmitModel().power(), k10mWatts);
        QCOMPARE(s.model.transmitModel().powerForBand(Band::Band20m), k20mWatts);
        s.connection.log.clear();
        QVERIFY(s.key());
        QVERIFY(s.driveIs(s.drive10m()));
        QVERIFY(s.unkey());
    }

    // The radio's own keyer sends without asking, so it is off until then.
    void theKeyerWaitsForTheNewBandsDrive()
    {
        Station s;
        QVERIFY(s.slice);
        s.setPowers();
        s.slice->setDspMode(DSPMode::CWU);
        pump();
        QVERIFY(s.keyerOn());
        QVERIFY(s.key());
        QVERIFY(s.releaseHalfway());
        s.slice->setFrequency(14060000.0);
        pump();
        QVERIFY(s.keyerOn());
        s.connection.log.clear();
        s.slice->setFrequency(28050000.0);
        pump();
        QVERIFY(!s.keyerOn());
        QVERIFY(s.at(QStringLiteral("keyer 0")) < s.at(QStringLiteral("freq 28050000")));
        QVERIFY(s.settled());
        QVERIFY(s.keyerOn());
        QVERIFY(s.driveIs(s.drive10m()));
        QVERIFY(s.at(QStringLiteral("drive")) < s.at(QStringLiteral("keyer 1")));
    }

    // ── Past the end of the range on the air ─────────────────────────────

    void leavingTheRangeOnTheAirDropsMox_data()
    {
        QTest::addColumn<QString>("change");
        QTest::addColumn<QString>("reason");
        QTest::newRow("tuning") << QStringLiteral("tune") << kNoTwoMeters;
        QTest::newRow("xit") << QStringLiteral("xit") << kOutside144H;
        QTest::newRow("filter") << QStringLiteral("filter") << kOutside144H;
        QTest::newRow("mode") << QStringLiteral("mode") << kOutside144H;
        QTest::newRow("range edited") << QStringLiteral("range") << kOutside144H;
        QTest::newRow("xit, TUNE") << QStringLiteral("tuning xit") << kOutside144H;
    }
    void leavingTheRangeOnTheAirDropsMox()
    {
        QFETCH(QString, change);
        QFETCH(QString, reason);
        SilentTxChannel channel;
        Station s;
        QVERIFY(s.slice);
        s.model.wireTransmitChainForTest(&channel);
        const auto detach = qScopeGuard([&s] { s.model.injectTxChannelForTest(nullptr); });
        // The setting that opens everything else does not open this.
        AppSettings::instance().setValue(QStringLiteral("ExtendedTransmit"), QStringLiteral("True"));
        TransmitModel& tx = s.model.transmitModel();
        tx.setFilterLow(100);
        tx.setFilterHigh(2900);
        s.go(Band::VHF0, 145996000.0);
        s.slice->setDspMode(DSPMode::USB);
        if (change == QLatin1String("mode")) {
            s.slice->setDspMode(DSPMode::LSB);
            s.slice->setFrequency(145999000.0);
        }
        s.slice->setXitHz(5000);
        pump();
        const bool tuning = change.startsWith(QLatin1String("tuning"));
        if (tuning) {
            s.model.setTune(true);
            QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
            QTRY_COMPARE(s.model.moxController()->state(), MoxState::Tx);
        } else {
            QVERIFY2(s.key(), qPrintable(s.model.moxController()->lastRefusal().text));
        }
        pump();
        s.connection.log.clear();
        QSignalSpy rejected(s.model.moxController(), &MoxController::moxRejected);
        QSignalSpy filters(&s.model, &RadioModel::txFilterRequest);
        QSignalSpy modes(&s.model, &RadioModel::txModeAndBandpassPushed);
        if (change == QLatin1String("tune")) {
            s.slice->setFrequency(146001000.0);
        } else if (change.endsWith(QLatin1String("xit"))) {
            s.slice->setXitEnabled(true);
        } else if (change == QLatin1String("filter")) {
            tx.setFilterHigh(4500);
        } else if (change == QLatin1String("mode")) {
            s.slice->setDspMode(DSPMode::USB);
        } else {
            Transverter edited = s.model.transverterTable().slot(k144H);
            edited.endMhz = 145.0;
            QVERIFY(s.model.transverterTable().setSlot(k144H, edited));
        }
        QVERIFY(!s.model.moxController()->isMox());
        QCOMPARE(rejected.size(), 1);
        QCOMPARE(rejected.last().at(0).toString(), reason);
        // Nothing of the change goes to the transmitter while it is on.
        QVERIFY(s.model.isTransmitting());
        QCOMPARE(filters.size(), 0);
        QCOMPARE(modes.size(), 0);
        QVERIFY(s.settled());
        const int off = s.at(QStringLiteral("mox 0"));
        QVERIFY(off >= 0);
        const QStringList sent = s.connection.log.filter(QStringLiteral("freq "));
        QVERIFY(!sent.isEmpty());
        QVERIFY2(s.at(sent.first()) > off, qPrintable(s.connection.log.join(QStringLiteral(", "))));
        // And all of it once it is off.
        QVERIFY(!modes.isEmpty());
        QCOMPARE(modes.last().at(2).toInt(), tx.filterHigh());
        QTRY_VERIFY(!s.model.isTune());
        if (change == QLatin1String("range")) {
            // It has left the transverter, for the radio's own frequency.
            QCOMPARE(s.slice->transverterSlot(), -1);
            return;
        }
        s.model.setMoxFromButton(true);
        pump();
        QVERIFY(!s.model.moxController()->isMox());
    }

    // Out of range with RF still up: the relay, the frequency and the SWR
    // protection stay as they are until receive.
    void theRelayAndTheFrequencyWaitForTheUnkey_data()
    {
        QTest::addColumn<bool>("tune");
        QTest::newRow("mox") << false;
        QTest::newRow("TUNE") << true;
    }
    void theRelayAndTheFrequencyWaitForTheUnkey()
    {
        QFETCH(bool, tune);
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, 145900000.0);
        if (tune) {
            s.model.setTune(true);
            QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
            QTRY_COMPARE(s.model.moxController()->state(), MoxState::Tx);
        } else {
            QVERIFY(s.key());
        }
        pump();
        s.model.moxController()->setTimerIntervals(0, 0, 0, kReleaseMs, kReleaseMs, 0);
        s.connection.log.clear();
        s.slice->setFrequency(147000000.0);
        QVERIFY(!s.model.moxController()->isMox());
        bool pressed = false;
        while (s.model.isTransmitting()) {
            QVERIFY2(s.connection.log.filter(QRegularExpression(QStringLiteral("^(xvtr|freq)")))
                         .isEmpty(),
                     qPrintable(s.connection.log.join(QStringLiteral(", "))));
            QVERIFY(s.connection.transverterTx().relay);
            QVERIFY(s.model.swrProt().transverterXvtrOutput());
            if (tune && !pressed && s.at(QStringLiteral("mox 0")) >= 0) {
                pressed = true;
                s.model.setTune(true);
                continue;
            }
            QTest::qWait(5);
        }
        QCOMPARE(pressed, tune);
        pump();
        QTRY_VERIFY(!s.model.isTune());
        QTRY_VERIFY(s.at(QStringLiteral("freq 147000000")) >= 0);
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
        QVERIFY(!s.model.swrProt().transverterXvtrOutput());
        QCOMPARE(s.connection.log.filter(QStringLiteral("freq ")).last(),
                 QStringLiteral("freq 147000000"));
        s.model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
    }

    // The setting that refuses a key on another band than the one listened to
    // does not end a key already on.
    void theDifferentBandSettingDoesNotEndAKey()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.configureStreamPoolForTest(4, 4, 192000);
        SliceModel* const other = s.model.sliceById(s.model.addSlice(QStringLiteral("pan-1")));
        QVERIFY(other);
        other->setFrequency(7100000.0);
        s.go(Band::VHF0, k144HHz);
        QVERIFY(s.key());
        AppSettings::instance().setValue(
            QString::fromLatin1(RadioModel::kPreventTxOnDifferentBandKey), QStringLiteral("True"));
        s.model.setActiveSlice(other->sliceIndex());
        QVERIFY(!s.model.bandPlanCheckForTxSlice(false).ok);
        s.slice->setXitHz(500);
        s.slice->setXitEnabled(true);
        s.model.transmitModel().setFilterHigh(3100);
        pump();
        QVERIFY(s.model.moxController()->isMox());
        // Its range still does.
        s.slice->setFrequency(147000000.0);
        QVERIFY(!s.model.moxController()->isMox());
        QVERIFY(s.settled());
    }

    // An ordinary band's edge on the air: past it the key ends before
    // anything of the change goes to the transmitter.
    void thePassingOfABandEdgeEndsTheKey_data()
    {
        QTest::addColumn<QString>("change");
        QTest::addColumn<DSPMode>("mode");
        QTest::addColumn<bool>("extended");
        QTest::addColumn<bool>("ends");
        for (const bool extended : {false, true}) {
            const auto row = [extended](const char* change, DSPMode mode, bool past) {
                const QString name = QStringLiteral("%1, %2, extended %3")
                    .arg(QString::fromLatin1(change), SliceModel::modeName(mode),
                         extended ? QStringLiteral("on") : QStringLiteral("off"));
                QTest::newRow(qPrintable(name))
                    << QString::fromLatin1(change) << mode << extended << (past && !extended);
            };
            row("tuning", DSPMode::USB, true);
            row("xit", DSPMode::USB, true);
            row("filter", DSPMode::USB, true);
            row("mode", DSPMode::USB, true);
            row("TUNE tuning", DSPMode::USB, true);
            // As at key-down, TUNE is its carrier alone.
            row("TUNE filter", DSPMode::USB, false);
            row("tuning", DSPMode::CWU, true);
            row("xit", DSPMode::CWU, true);
            row("filter", DSPMode::CWU, false);
            row("mode", DSPMode::CWU, true);
        }
    }
    void thePassingOfABandEdgeEndsTheKey()
    {
        QFETCH(QString, change);
        QFETCH(DSPMode, mode);
        QFETCH(bool, extended);
        QFETCH(bool, ends);
        SilentTxChannel channel;
        Station s;
        QVERIFY(s.slice);
        s.model.wireTransmitChainForTest(&channel);
        const auto detach = qScopeGuard([&s] { s.model.injectTxChannelForTest(nullptr); });
        AppSettings::instance().setValue(QStringLiteral("ExtendedTransmit"),
                                         extended ? QStringLiteral("True") : QStringLiteral("False"));
        MoxController* const mox = s.model.moxController();
        TransmitModel& tx = s.model.transmitModel();
        tx.setFilterLow(100);
        tx.setFilterHigh(2900);
        const bool cw = mode == DSPMode::CWU;
        const bool tuning = change.startsWith(QLatin1String("TUNE"));
        const bool modeChange = change == QLatin1String("mode");
        s.slice->setDspMode(modeChange && !cw ? DSPMode::LSB : mode);
        // The edge itself is inside: 14.350 for the CW and TUNE carrier and
        // for the top of the SSB filter.
        const double start = modeChange ? 14349000.0 : cw || tuning ? 14350000.0 : 14347100.0;
        s.slice->setFrequency(start);
        s.slice->setXitHz(10);
        pump();
        if (tuning) {
            s.model.setTune(true);
            QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
            QTRY_COMPARE(mox->state(), MoxState::Tx);
        } else {
            QVERIFY2(s.key(), qPrintable(mox->lastRefusal().text));
        }
        pump();
        s.connection.log.clear();
        QSignalSpy rejected(mox, &MoxController::moxRejected);
        QSignalSpy filters(&s.model, &RadioModel::txFilterRequest);
        QSignalSpy modes(&s.model, &RadioModel::txModeAndBandpassPushed);
        if (change.endsWith(QLatin1String("tuning"))) {
            s.slice->setFrequency(start + 10.0);
        } else if (change == QLatin1String("xit")) {
            s.slice->setXitEnabled(true);
        } else if (change.endsWith(QLatin1String("filter"))) {
            tx.setFilterHigh(3500);
        } else {
            s.slice->setDspMode(DSPMode::USB);
        }
        QCOMPARE(mox->isMox(), !ends);
        if (!ends) {
            pump();
            QCOMPARE(rejected.size(), 0);
            QVERIFY(mox->isMox());
            QVERIFY(s.model.isTransmitting());
        } else {
            // In the words of a key pressed there.
            QCOMPARE(rejected.size(), 1);
            const QString told = rejected.last().at(0).toString();
            QVERIFY2(told.contains(QStringLiteral("outside the transmit bands for your region")),
                     qPrintable(told));
            QCOMPARE(told.contains(QStringLiteral("with the transmit filter")),
                     !tuning && (!cw || modeChange));
            QVERIFY(s.model.isTransmitting());
            QCOMPARE(filters.size(), 0);
            QCOMPARE(modes.size(), 0);
            QVERIFY(s.settled());
            const int off = s.at(QStringLiteral("mox 0"));
            QVERIFY(off >= 0);
            const QStringList sent = s.connection.log.filter(QStringLiteral("freq "));
            QVERIFY(!sent.isEmpty());
            QVERIFY2(s.at(sent.first()) > off,
                     qPrintable(s.connection.log.join(QStringLiteral(", "))));
            QVERIFY(!modes.isEmpty());
            QTRY_VERIFY(!s.model.isTune());
            s.model.setMoxFromButton(true);
            QVERIFY(!mox->isMox());
            // TUNE went by its carrier; this key goes by the filter too.
            if (!tuning) { QCOMPARE(rejected.last().at(0).toString(), told); }
            return;
        }
        if (tuning) {
            s.model.setTune(false);
            QTRY_VERIFY(!s.model.isTune());
        } else {
            QVERIFY(s.unkey());
        }
    }

    // From one band straight to another the key stays on, as in Thetis; the
    // different-band setting and FM are asked about at the next key only.
    void anotherAllowedBandKeepsTheKey()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.configureStreamPoolForTest(4, 4, 192000);
        const int other = s.model.addSlice(QStringLiteral("pan-1"));
        QVERIFY(s.model.sliceById(other));
        AppSettings::instance().setValue(
            QString::fromLatin1(RadioModel::kPreventTxOnDifferentBandKey), QStringLiteral("True"));
        const auto restore = qScopeGuard([] {
            AppSettings::instance().remove(
                QString::fromLatin1(RadioModel::kPreventTxOnDifferentBandKey));
        });
        s.model.sliceById(other)->setFrequency(k20mHz);
        s.model.setActiveSlice(other);
        pump();
        MoxController* const mox = s.model.moxController();
        QVERIFY(s.model.txBoundSlice() == s.slice);
        QVERIFY2(s.key(), qPrintable(mox->lastRefusal().text));
        s.slice->setFrequency(k10mHz);
        pump();
        QVERIFY(mox->isMox());
        QVERIFY(s.at(QStringLiteral("freq 28400000")) >= 0);
        s.slice->setDspMode(DSPMode::FM);
        pump();
        QVERIFY(mox->isMox());
        s.slice->setDspMode(DSPMode::USB);
        QVERIFY(s.unkey());
        QVERIFY(s.settled());
        s.model.setMoxFromButton(true);
        QVERIFY(!mox->isMox());
        QVERIFY(mox->lastRefusal().text.contains(QStringLiteral("different band")));
    }

    // Tuned out of the band for receive as a key is released: nothing waits,
    // and the next key inside the band is taken at once.
    void tuningOutDuringTheReleaseIsNotHeld()
    {
        Station s;
        QVERIFY(s.slice);
        QVERIFY(s.key());
        QVERIFY(s.releaseHalfway());
        s.connection.log.clear();
        s.slice->setFrequency(14400000.0);
        pump();
        QVERIFY(s.model.isTransmitting());
        QVERIFY(s.at(QStringLiteral("freq 14400000")) >= 0);
        s.slice->setFrequency(14200000.0);
        s.model.setMox(true);
        QVERIFY(s.model.moxController()->isMox());
        s.model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        s.model.setMox(false);
        QTRY_COMPARE(s.model.moxController()->state(), MoxState::Rx);
    }

    void insideTheRangeItStaysOnTheAir()
    {
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, k144HHz);
        QVERIFY(s.key());
        s.slice->setFrequency(145000000.0);
        s.slice->setXitHz(500);
        s.slice->setXitEnabled(true);
        pump();
        QVERIFY(s.model.moxController()->isMox());
        QVERIFY(s.at(QStringLiteral("freq 29000500")) >= 0);
        QVERIFY(s.unkey());
    }

    // 2 m itself, off any transverter, with extended transmit on. XIT past
    // either end of the band changes nothing.
    void twoMetersIsNotTransmittedOn_data()
    {
        QTest::addColumn<double>("hz");
        QTest::addColumn<int>("xitHz");
        QTest::newRow("inside") << 146500000.0 << 0;
        QTest::newRow("past the top") << 147996000.0 << 5000;
        QTest::newRow("past the bottom") << 144002000.0 << -5000;
    }
    void twoMetersIsNotTransmittedOn()
    {
        QFETCH(double, hz);
        QFETCH(int, xitHz);
        Station s;
        QVERIFY(s.slice);
        AppSettings::instance().setValue(QStringLiteral("ExtendedTransmit"), QStringLiteral("True"));
        s.slice->setFrequency(146500000.0);
        s.slice->setFrequency(hz);
        s.slice->setXitHz(xitHz);
        s.slice->setXitEnabled(xitHz != 0);
        pump();
        QCOMPARE(s.slice->band(), Band::Band2m);
        QSignalSpy rejected(s.model.moxController(), &MoxController::moxRejected);
        s.model.setMoxFromButton(true);
        pump();
        QVERIFY(!s.model.moxController()->isMox());
        QCOMPARE(rejected.size(), 1);
        QCOMPARE(rejected.last().at(0).toString(), kNoTwoMeters);
        QVERIFY(OperatorWording::isPlain(kNoTwoMeters));
        s.slice->setDspMode(DSPMode::CWU);
        pump();
        QVERIFY(!s.model.cwKeyerController()->keyerAllowed());
        QCOMPARE(s.model.cwKeyerController()->refusal().text, kNoTwoMeters);
    }

    // The transverter itself changed under the key.
    void theTransverterIsTakenAwayOnTheAir_data()
    {
        QTest::addColumn<QString>("change");
        QTest::newRow("removed") << QStringLiteral("removed");
        QTest::newRow("turned off") << QStringLiteral("off");
        QTest::newRow("receive only") << QStringLiteral("receive only");
    }
    void theTransverterIsTakenAwayOnTheAir()
    {
        QFETCH(QString, change);
        Station s;
        QVERIFY(s.slice);
        s.protectSwr();
        s.setPowers();
        s.go(Band::VHF0, k144HHz);
        QVERIFY(s.key());
        QVERIFY(s.model.swrProt().transverterXvtrOutput());
        s.connection.log.clear();
        s.connection.drives.clear();
        Transverter edited = s.model.transverterTable().slot(k144H);
        if (change == QLatin1String("removed")) {
            s.model.transverterTable().removeSlot(k144H);
        } else {
            edited.enabled = change != QLatin1String("off");
            edited.txThrough = TransmitThrough::ReceiveOnly;
            if (!edited.enabled) { edited.txThrough = TransmitThrough::XvtrOutput; }
            QVERIFY(s.model.transverterTable().setSlot(k144H, edited));
        }
        QVERIFY(!s.model.swrProt().transverterXvtrOutput());
        pump();
        const QString log = s.connection.log.join(QStringLiteral(", "));
        QVERIFY2(!s.connection.transverterTx().relay, qPrintable(log));
        const bool receiveOnly = change == QLatin1String("receive only");
        // Receive only stops the key. Otherwise the slice is on the radio's
        // own frequency, and the drive waits for the unkey.
        QCOMPARE(s.model.moxController()->isMox(), !receiveOnly);
        QCOMPARE(s.connection.transverterTx().paOff, receiveOnly);
        QVERIFY2(s.connection.log.filter(QStringLiteral("freq ")).filter(
                     QRegularExpression(QStringLiteral("^freq (?!28050000)"))).isEmpty(),
                 qPrintable(log));
        if (!receiveOnly) {
            QCOMPARE(s.slice->band(), Band::Band10m);
            QVERIFY2(s.connection.drives.isEmpty(), qPrintable(log));
            QVERIFY(s.unkey());
        }
        QVERIFY(s.settled());
        const double gain = receiveOnly
            ? double(k144HGainDb)
            : double(s.model.paProfileManager()->activeProfile()->getGainForBand(
                  Band::Band10m, s.model.transmitModel().power()));
        QVERIFY(receiveOnly || s.driveIs(driveByte(s.model.transmitModel().power(), gain)));
        QVERIFY(!s.connection.transverterTx().relay);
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
        QTest::newRow("cat") << false;
        QTest::newRow("tci") << false;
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
        } else if (source == QLatin1String("cat")) {
            mox->onCatPtt(true);
        } else if (source == QLatin1String("tci")) {
            mox->onTciPtt(true);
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

    // A voice message, as VOICE and the hot keys send it.
    void aVoiceMessageIsRefusedOnAReceiveOnlyTransverter()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        Station s;
        QVERIFY(s.slice);
        VoiceKeyer* const voice = s.model.recordingService()->voiceKeyer();
        voice->setFolder(dir.filePath(QStringLiteral("messages")));
        const QString wav = dir.filePath(QStringLiteral("cq.wav"));
        QString error;
        {
            const auto writer = AudioFileWriter::open(
                wav, AudioFileSpec{AudioFileFormat::Wav, 48000, 1, 0}, &error);
            QVERIFY2(writer, qPrintable(error));
            const std::vector<float> second(48000, 0.25f);
            QVERIFY(writer->write(second.data(), 48000));
            QVERIFY(writer->finish());
        }
        bool imported = false;
        voice->importFile(1, wav, QStringLiteral("CQ"),
                          [&imported](bool ok, const QString&) { imported = ok; }, true);
        QTRY_VERIFY(imported);
        const VoiceKeyer::Requester station{KeyerIdentity::station(PttMode::None),
                                            QString::fromLatin1(VoiceKeyer::kStationName),
                                            QStringLiteral("station")};

        s.go(Band::VHF1, 144300000.0);
        s.connection.log.clear();
        QString refusal;
        QVERIFY(!voice->send(1, station, &refusal));
        pump();
        QCOMPARE(refusal, kReceiveOnly);
        QVERIFY(!s.model.moxController()->isMox());
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        // The same message keys on 144H.
        s.go(Band::VHF0, k144HHz);
        QVERIFY2(voice->send(1, station, &refusal), qPrintable(refusal));
        QVERIFY(s.model.moxController()->isMox());
        voice->stop();
        QTRY_VERIFY(!s.model.moxController()->isMox());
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
                << processing.first()->twoToneButton() << vox.first()->button()
                << keying.first()->voiceButton();
        QList<bool> enabledBefore;
        QStringList tipsBefore;
        for (QPushButton* const button : std::as_const(buttons)) {
            QVERIFY(button);
            enabledBefore << button->isEnabled();
            tipsBefore << button->toolTip();
        }
        QVERIFY(enabledBefore.contains(true));
        QVERIFY(enabledBefore.last());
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

    void twoToneDrivesTheTransvertersGain_data()
    {
        QTest::addColumn<int>("source");
        QTest::addColumn<int>("watts");
        QTest::newRow("RF Power") << int(DrivePowerSource::DriveSlider) << 50;
        QTest::newRow("fixed") << int(DrivePowerSource::Fixed) << 30;
    }
    void twoToneDrivesTheTransvertersGain()
    {
        QFETCH(int, source);
        QFETCH(int, watts);
        Station s;
        QVERIFY(s.slice);
        TransmitModel& tx = s.model.transmitModel();
        tx.setPower(k20mWatts);
        tx.setPowerForBand(Band::VHF0, 50);
        tx.setTwoTonePower(30);
        tx.setTwoToneDrivePowerSource(DrivePowerSource(source));
        s.go(Band::VHF0, k144HHz);
        SilentTxChannel tones;
        TwoToneController* const twoTone = s.model.twoToneController();
        twoTone->setTxChannel(&tones);
        const auto detach = qScopeGuard([twoTone] { twoTone->setTxChannel(nullptr); });
        twoTone->setSettleDelaysMs(0, 0);
        twoTone->setPowerOn(true);
        s.connection.log.clear();
        twoTone->setActive(true);
        QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
        QVERIFY(twoTone->isActive());
        QVERIFY(s.at(QStringLiteral("xvtr 111")) >= 0);
        QVERIFY2(s.driveIs(driveByte(watts, k144HGainDb)),
                 qPrintable(QStringLiteral("%1, not %2")
                                .arg(s.connection.drives.isEmpty() ? -1 : s.connection.drives.last())
                                .arg(driveByte(watts, k144HGainDb))));
        twoTone->setActive(false);
        QVERIFY(s.settled());
        QTRY_VERIFY(!twoTone->isActive());
    }

    void aPaGainEditedOnTheAirMovesTheDrive()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.transmitModel().setPowerForBand(Band::VHF0, 50);
        s.go(Band::VHF0, k144HHz);
        QVERIFY(s.key());
        s.connection.drives.clear();
        RadioModel::PaProfileRequest edit;
        edit.action = RadioModel::PaProfileAction::SetGain;
        edit.band = PaProfile::rowForBand(Band::VHF0);
        edit.value = 62.0;
        edit.requesterHoldsTransmit = true;
        QString reason;
        QVERIFY2(s.model.paProfileActionForStation(edit, &reason), qPrintable(reason));
        pump();
        QVERIFY(s.driveIs(driveByte(50, 62.0)));
        QCOMPARE(s.connection.transverterTx(), (TransverterTx{true, true, true}));
        QVERIFY(s.unkey());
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
