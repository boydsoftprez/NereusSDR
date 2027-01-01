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
//   2026-12-24 - Transverters (VHF0-VHF13): a CW key held through a refusal.
//                J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-23 - Transverters (VHF0-VHF13): a wait the radio never answers,
//                and a CW key during TUNE. J.J. Boyd (KG4VCF), AI-assisted via
//                Claude Code.
//   2026-12-23 - CW where the output pins switch: the order around a key, each
//                source of CW, and every stop. J.J. Boyd (KG4VCF), AI-assisted
//                via Claude Code.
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
#include <condition_variable>
#include <memory>
#include <mutex>

#include "OperatorWording.h"
#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/CwKeyLine.h"
#include "core/CwSerialKeyInput.h"
#include "core/CwSoftPaddle.h"
#include "core/CwTypes.h"
#include "core/CwxSender.h"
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

    LogConnection()
    {
        setState(ConnectionState::Connected);
        clock.start();
    }
    void answer() { emit transmitRouteSent(asked); }
    // CW where the pins switch: the steps are answered at once, or kept.
    bool answerSteps{true};
    quint64 stepAsked{0};
    QElapsedTimer clock;
    QHash<QString, qint64> lastMs;
    void note(const QString& entry)
    {
        log << entry;
        lastMs.insert(entry, clock.elapsed());
    }
    // The key bits as the radio would be sent them, looked at every
    // millisecond.
    void watchKey()
    {
        auto* const look = new QTimer(this);
        look->setTimerType(Qt::PreciseTimer);
        connect(look, &QTimer::timeout, this, [this]() {
            const int bits = cwKeyLine()->p1Bits(false);
            if (bits != m_keyBits) {
                m_keyBits = bits;
                note(QStringLiteral("key %1").arg(bits));
            }
        });
        look->start(1);
    }
    void press(bool dot) { publishRadioKeyStatus(dot, false, false); }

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
    void setMox(bool on) override { note(QStringLiteral("mox %1").arg(int(on))); }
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
        note(QStringLiteral("keyer %1").arg(int(s.enable)));
        RadioConnection::setCwWireState(s);
    }
    void reportTransmitRouteSent(quint64 token) override
    {
        log << QStringLiteral("report");
        asked = token;
    }
    void reportCwKeyerStep(CwKeyerWire what, quint64 token) override
    {
        note(what == CwKeyerWire::Pins ? QStringLiteral("step pins") : QStringLiteral("step keyer"));
        stepAsked = token;
        if (answerSteps) { emit cwKeyerStepSent(token); }
    }

private:
    int m_keyBits{0};
};

// The serial key's port, pressed by the test.
struct SerialPins {
    std::mutex mutex;
    std::condition_variable cv;
    bool dsr{false};
    bool cts{false};
    bool changed{false};
    bool waiting{false};
    bool stopped{false};
};
class SerialPinSource : public CwSerialKeyInput::LineSource {
public:
    explicit SerialPinSource(std::shared_ptr<SerialPins> pins) : m_pins(std::move(pins)) {}
    bool open(const QString&, QString*) override
    {
        const std::lock_guard<std::mutex> lock(m_pins->mutex);
        m_pins->stopped = false;
        return true;
    }
    bool waitForChange(bool* dsr, bool* cts) override
    {
        std::unique_lock<std::mutex> lock(m_pins->mutex);
        m_pins->waiting = true;
        m_pins->cv.notify_all();
        m_pins->cv.wait(lock, [this] { return m_pins->stopped || m_pins->changed; });
        m_pins->waiting = false;
        m_pins->changed = false;
        *dsr = m_pins->dsr;
        *cts = m_pins->cts;
        return !m_pins->stopped;
    }
    void stop() override
    {
        const std::lock_guard<std::mutex> lock(m_pins->mutex);
        m_pins->stopped = true;
        m_pins->cv.notify_all();
    }

private:
    std::shared_ptr<SerialPins> m_pins;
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
    std::shared_ptr<SerialPins> serial = std::make_shared<SerialPins>();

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
    QString logged() const { return connection.log.join(QStringLiteral(", ")); }
    CwKeyLine& line() { return *connection.cwKeyLine(); }
    MoxController::CwKeyerStep step() const { return model.moxController()->cwKeyerStep(); }
    bool reaches(MoxController::CwKeyerStep wanted)
    {
        return QTest::qWaitFor([this, wanted] { return step() == wanted; });
    }
    // In CW on 144H, whose key switches pin 1 for pin 2, with break-in on or
    // off, and everything the band needs sent.
    void goCw(CwBreakInMode breakIn = CwBreakInMode::Semi)
    {
        slice->setDspMode(DSPMode::CWU);
        model.transmitModel().setCwBreakInMode(int(breakIn));
        model.transmitModel().setCwBreakInDelayMs(60);
        model.transmitModel().setCwxSpeed(40);
        setPins();
        slice->setFrequency(k144HHz);
        pump();
        connection.answer();
        pump();
        connection.watchKey();
        connection.log.clear();
    }
    // A key held or let go through the app's own way in for `source`, and what
    // the radio is then sent.
    void openSerialKey(bool paddles)
    {
        model.replaceCwSerialKeyInputForTest(
            std::make_unique<CwSerialKeyInput>(std::make_unique<SerialPinSource>(serial)));
        TransmitModel& tm = model.transmitModel();
        tm.setCwSerialPaddles(paddles);
        tm.setCwSerialKeyLine(int(paddles ? CwSerialLine::None : CwSerialLine::Dsr));
        tm.setCwSerialPttLine(int(CwSerialLine::None));
        tm.setCwSerialPort(QStringLiteral("fake0"));
        pump();
        QVERIFY(model.cwSerialKeyInput()->isReading());
    }
    // Without `heard` the model has not yet run what the key line posted.
    void press(const QString& source, bool down, bool heard = true)
    {
        CwxSender* const cwx = model.cwxSender();
        if (source.startsWith(QLatin1String("a serial"))) {
            std::unique_lock<std::mutex> lock(serial->mutex);
            serial->dsr = down;
            serial->changed = true;
            serial->cv.notify_all();
            QVERIFY(serial->cv.wait_for(lock, std::chrono::seconds(2),
                                        [this] { return serial->waiting && !serial->changed; }));
        } else if (source == QLatin1String("the Key button")) {
            cwx->setKeyHeld(down);
        } else if (source == QLatin1String("a hot key's paddle")) {
            model.cwSoftPaddle()->setDash(down);
        } else if (!down) {
            source == QLatin1String("another device's key") ? cwx->setKeyHeld(false)
                                                            : cwx->setPaddleHeld(false, false);
        } else {
            const bool paddle = source == QLatin1String("another device's paddle");
            model.requestRemoteCwxFor("phone", true,
                [paddle](CwxSender& sender, quint32 epoch, const std::function<bool()>& admit) {
                    return paddle ? sender.holdRemotePaddle(epoch, {false, true}, {false, true}, admit)
                                  : sender.holdRemoteKey(epoch, admit);
                });
        }
        if (heard) { pump(); }
    }
    static QStringList heldSources()
    {
        return {QStringLiteral("a serial straight key"), QStringLiteral("a serial paddle"),
                QStringLiteral("the Key button"), QStringLiteral("a hot key's paddle"),
                QStringLiteral("another device's key"), QStringLiteral("another device's paddle")};
    }
    static QString sentAs(const QString& source)
    {
        return source == QLatin1String("a serial paddle") ? QStringLiteral("key 4")
            : source.endsWith(QLatin1String("paddle")) ? QStringLiteral("key 2")
                                                       : QStringLiteral("key 1");
    }
    // Neither MOX, the pins nor a key.
    bool quiet() const
    {
        return !model.moxController()->isMox() && at(QStringLiteral("mox 1")) < 0
            && at(QStringLiteral("step pins")) < 0
            && connection.log.filter(QStringLiteral("key ")).isEmpty();
    }
    // Nothing is on the air, nothing is on its way there, and the last thing
    // the radio heard of each is off, the keyer first.
    QString leftOff()
    {
        QTest::qWaitFor([this] { return step() == MoxController::CwKeyerStep::Off
                                     && !model.isTransmitting(); }, 1000);
        QTest::qWait(60);   // and nothing after it
        if (keyerOn()) { return QStringLiteral("the keyer is on"); }
        if (step() != MoxController::CwKeyerStep::Off) { return QStringLiteral("a step is left"); }
        if (model.moxController()->isMox() || model.isTransmitting()) {
            return QStringLiteral("MOX is on");
        }
        if (lastAt(QStringLiteral("mox 1")) > lastAt(QStringLiteral("mox 0"))) {
            return QStringLiteral("the radio still has MOX");
        }
        const int on = lastAt(QStringLiteral("keyer 1"));
        const int off = lastAt(QStringLiteral("keyer 0"));
        if (on > off) { return QStringLiteral("the radio still has the keyer"); }
        if (on >= 0 && int(connection.log.indexOf(QStringLiteral("mox 0"), on)) < off) {
            return QStringLiteral("MOX went off ahead of the keyer");
        }
        return {};
    }
};

} // namespace

class TestTransverterTxModel : public QObject {
    Q_OBJECT

private slots:
    void init()
    {
        AppSettings::instance().clear();
        setCwSerialPortNamesForTest(QStringList{QStringLiteral("fake0")});
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
    }
    void cleanup()
    {
        UnbuiltFeatures::resetForTest();
        setCwSerialPortNamesForTest(std::nullopt);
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

    void leavingATransverterDropsTheKeyBeforeChangingTheRelay()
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
        QVERIFY(!s.model.moxController()->isMox());
        QVERIFY(s.settled());
        const int off = s.at(QStringLiteral("mox 0"));
        const int relay = s.at(QStringLiteral("xvtr 000"));
        QVERIFY2(off >= 0 && relay > off, qPrintable(s.logged()));
        QVERIFY2(s.at(QStringLiteral("freq 14050000")) > relay, qPrintable(s.logged()));
        QVERIFY(!s.model.swrProt().transverterXvtrOutput());
        QCOMPARE(s.connection.transverterTx(), TransverterTx{});
        QVERIFY(s.key());
        s.highSwr();
        QVERIFY(s.model.swrProt().highSwr());
        QVERIFY(s.unkey());
    }

    void aHeldPttCannotCarryAcrossARouteChange()
    {
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, k144HHz);
        MoxController* const mox = s.model.moxController();
        mox->onMicPttFromRadio(true);
        QTRY_COMPARE(mox->state(), MoxState::Tx);
        s.connection.log.clear();
        s.slice->setFrequency(k20mHz);
        QVERIFY(s.settled());
        mox->retryHeldSources();
        pump();
        QVERIFY(!mox->isMox());
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        mox->onMicPttFromRadio(false);
        mox->onMicPttFromRadio(true);
        QTRY_COMPARE(mox->state(), MoxState::Tx);
        mox->onMicPttFromRadio(false);
        QVERIFY(s.settled());
    }

    void aRouteChangeEndsTheDigitalVoiceTail()
    {
        Station s;
        QVERIFY(s.slice);
        s.go(Band::VHF0, k144HHz);
        MoxController* const mox = s.model.moxController();
        mox->setEndOfOverTail([] { return true; });
        mox->setEndOfOverTailMaxMsForTest(5000);
        QVERIFY(s.key());
        s.model.setMoxFromButton(false);
        QVERIFY(s.model.endOfOverTailActive());
        s.connection.log.clear();
        s.slice->setFrequency(k20mHz);
        QVERIFY(!s.model.endOfOverTailActive());
        QVERIFY(s.settled());
        const int off = s.at(QStringLiteral("mox 0"));
        QVERIFY2(off >= 0 && s.at(QStringLiteral("xvtr 000")) > off, qPrintable(s.logged()));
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
        QVERIFY(s.settled());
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
    // the radio's keyer stays off in receive while a key would change them.
    void theKeyerIsOffInReceiveWhileAKeyWouldSwitchThePins()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setDspMode(DSPMode::CWU);
        s.setPins();
        CwKeyerController* const keyer = s.model.cwKeyerController();
        // An ordinary band with different pins keeps its keyer.
        s.connection.answer();
        pump();
        QVERIFY(s.keyerOn());
        QVERIFY(keyer->wireState().breakIn);
        QCOMPARE(keyer->jackUnavailableReason(), QString());
        const auto waits = [&] {
            return !s.keyerOn() && !keyer->wireState().breakIn && keyer->keyerAllowed()
                && keyer->wireState().pinsFirst
                && keyer->jackUnavailableReason() == QString::fromLatin1(kCwJackNeedsMoxReason);
        };
        const auto answered = [&s] {
            s.connection.answer();
            pump();
        };
        s.slice->setFrequency(k144HHz);
        pump();
        answered();
        QVERIFY2(waits(), qPrintable(keyer->refusal().text));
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
        QCOMPARE(keyer->jackUnavailableReason(), QString());
        QVERIFY2(s.lastAt(QStringLiteral("pins 02/02")) < s.at(QStringLiteral("report"))
                     && s.at(QStringLiteral("report")) < s.at(QStringLiteral("keyer 1")),
                 qPrintable(s.logged()));

        // A pin added: off ahead of it.
        s.connection.log.clear();
        pins.setPin(Band::VHF0, 3, /*tx=*/true, true);
        pump();
        QVERIFY(waits());
        QVERIFY2(s.at(QStringLiteral("keyer 0")) >= 0
                     && s.at(QStringLiteral("keyer 0")) < s.at(QStringLiteral("pins 02/0a")),
                 qPrintable(s.logged()));
        // On for TUNE alone, a CW key does not move it.
        pins.setPinAction(OcGroup::Transverter, 3, OcMatrix::TXPinAction::Tune);
        pump();
        answered();
        QVERIFY(s.keyerOn());
        pins.setPinAction(OcGroup::Transverter, 3, OcMatrix::TXPinAction::Mox);
        pump();
        QVERIFY(waits());

        // The slice moved off the transverter.
        s.slice->setFrequency(k20mHz);
        pump();
        answered();
        QVERIFY2(s.keyerOn(), qPrintable(keyer->refusal().text));
        // The transverter taken away.
        s.slice->setFrequency(k144HHz);
        pump();
        answered();
        QVERIFY(waits());
        s.model.transverterTable().removeSlot(k144H);
        s.slice->setFrequency(k20mHz);
        pump();
        answered();
        QVERIFY2(s.keyerOn(), qPrintable(keyer->refusal().text));
    }

    // A radio that sends from its jack whatever the app says, or that nobody
    // has checked, keeps CW off there.
    void cwStaysOffOnARadioThatCannotWait_data()
    {
        QTest::addColumn<int>("board");
        QTest::addColumn<int>("model");
        QTest::addColumn<bool>("waits");
        const auto row = [](const char* name, HPSDRHW board, HPSDRModel model, bool waits) {
            QTest::newRow(name) << int(board) << int(model) << waits;
        };
        row("Hermes Lite 2", HPSDRHW::HermesLite, HPSDRModel::HERMESLITE, false);
        row("HPSDR kit", HPSDRHW::Atlas, HPSDRModel::HPSDR, false);
        row("Red Pitaya", HPSDRHW::OrionMKII, HPSDRModel::REDPITAYA, false);
        row("ANAN-100", HPSDRHW::Hermes, HPSDRModel::ANAN100, true);
        row("ANAN-7000DLE", HPSDRHW::OrionMKII, HPSDRModel::ANAN7000D, true);
        row("ANAN-G2E", HPSDRHW::HermesC10, HPSDRModel::ANAN_G2E, true);
    }
    void cwStaysOffOnARadioThatCannotWait()
    {
        QFETCH(int, board);
        QFETCH(int, model);
        QFETCH(bool, waits);
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        s.model.setHpsdrModelForTest(HPSDRModel(model));
        RadioInfo info = s.model.currentRadioInfo();
        info.boardType = HPSDRHW(board);
        s.model.setLastRadioInfoForTest(info);
        s.model.cwKeyerController()->reevaluate();
        CwKeyerController* const keyer = s.model.cwKeyerController();
        QCOMPARE(keyer->radioWaitsForPins(), waits);
        QVERIFY(!s.keyerOn());
        QCOMPARE(keyer->keyerAllowed(), waits);
        if (!waits) {
            QCOMPARE(keyer->refusal().text, QString::fromLatin1(safety::kCwGateTransmitPinsText));
            QCOMPARE(keyer->jackUnavailableReason(), QString());
            QVERIFY(!s.model.cwxSender()->sendText(QStringLiteral("E")));
        }
    }

    // MOX by hand: the pins and MOX, 30 ms, the keyer; and back, the keyer,
    // the radio's last element, MOX and the pins.
    void thePinsSettleAroundTheKeyer()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw(CwBreakInMode::Off);
        s.model.moxController()->setTimerIntervals(MoxController::kRfDelayMs, 0, 0, 0, 0, 0);
        QVERIFY(s.key());
        const auto order = [&s](std::initializer_list<const char*> entries) {
            int last = -1;
            for (const char* entry : entries) {
                const int found = int(s.connection.log.indexOf(QLatin1String(entry), last + 1));
                if (found <= last) { return false; }
                last = found;
            }
            return true;
        };
        QVERIFY2(order({"pins 01/02", "mox 1", "step pins", "keyer 1", "step keyer"}),
                 qPrintable(s.logged()));
        const auto& ms = s.connection.lastMs;
        const qint64 settled = ms.value(QStringLiteral("keyer 1")) - ms.value(QStringLiteral("step pins"));
        QVERIFY2(settled >= MoxController::kRfDelayMs - 1, qPrintable(QString::number(settled)));
        QVERIFY(!s.model.cwKeyerController()->wireState().breakIn);

        s.connection.log.clear();
        QVERIFY(s.unkey());
        QVERIFY2(order({"keyer 0", "step keyer", "mox 0"}), qPrintable(s.logged()));
        const qint64 tail = ms.value(QStringLiteral("mox 0")) - ms.value(QStringLiteral("step keyer"));
        QVERIFY2(tail >= cwKeyerTailMs(s.model.cwKeyerController()->wireState()) - 1,
                 qPrintable(QString::number(tail)));
        QCOMPARE(s.leftOff(), QString());
    }

    // Without a pin to switch, a CW key keeps its own walk and packets.
    void ordinaryBandsKeepTheirCwKey()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        for (const double hz : {k20mHz, 1296100000.0}) {
            s.go(hz == k20mHz ? Band::Band20m : Band::VHF2, hz);
            s.slice->setDspMode(DSPMode::CWU);
            pump();
            s.connection.answer();
            pump();
            QVERIFY2(s.keyerOn(), qPrintable(s.model.cwKeyerController()->refusal().text));
            QVERIFY(!s.model.cwKeyerController()->wireState().pinsFirst);
            s.connection.log.clear();
            QVERIFY(s.key());
            s.line().setCwx(true);
            QVERIFY(s.line().cwx());
            s.line().setCwx(false);
            QVERIFY(s.unkey());
            QCOMPARE(s.at(QStringLiteral("step pins")), -1);
            QCOMPARE(s.at(QStringLiteral("step keyer")), -1);
            QCOMPARE(s.connection.log.filter(QStringLiteral("keyer")).size(), 0);
            QVERIFY(s.settled());
            // Nor does the app raise MOX for its own CW.
            QVERIFY(s.model.cwxSender()->sendText(QStringLiteral("E")));
            QTRY_VERIFY(!s.model.cwxSender()->isSending());
            QCOMPARE(s.connection.log.filter(QStringLiteral("mox 1")).size(), 1);
        }
    }

    // Whatever the app sends by itself in receive raises MOX, waits, goes out
    // whole and once, and goes back to receive by its hang time.
    void theAppsOwnCwRaisesMoxFirst_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<QStringList>("keys");
        const QStringList two{QStringLiteral("key 1"), QStringLiteral("key 0"),
                              QStringLiteral("key 1"), QStringLiteral("key 0")};
        const QStringList one = two.mid(0, 2);
        QTest::newRow("typed text") << QStringLiteral("text") << two;
        QTest::newRow("the Key button") << QStringLiteral("key") << one;
        QTest::newRow("a serial straight key") << QStringLiteral("hand") << one;
        QTest::newRow("serial paddles") << QStringLiteral("paddle")
                                        << QStringList{QStringLiteral("key 4"), QStringLiteral("key 0")};
        QTest::newRow("a hot key's paddle") << QStringLiteral("soft")
                                        << QStringList{QStringLiteral("key 2"), QStringLiteral("key 0")};
        QTest::newRow("the TCI key") << QStringLiteral("tci") << one;
        QTest::newRow("another device's text") << QStringLiteral("remote") << two;
    }
    void theAppsOwnCwRaisesMoxFirst()
    {
        QFETCH(QString, source);
        QFETCH(QStringList, keys);
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        s.model.transmitModel().setCwKeyerSpeed(40);
        CwxSender* const cwx = s.model.cwxSender();
        const auto wait = [] { QTest::qWait(25); };
        if (source == QLatin1String("text")) {
            QVERIFY(cwx->sendText(QStringLiteral("I")));
        } else if (source == QLatin1String("key")) {
            cwx->setKeyHeld(true);
            wait();
            cwx->setKeyHeld(false);
        } else if (source == QLatin1String("hand")) {
            QVERIFY(cwx->setHandKey(true));
            wait();
            cwx->setHandKey(false);
        } else if (source == QLatin1String("paddle")) {
            s.line().setDot(true);
            wait();
            s.line().setDot(false);
        } else if (source == QLatin1String("soft")) {
            s.line().setSoftDash(true);
            wait();
            s.line().setSoftDash(false);
        } else if (source == QLatin1String("tci")) {
            // As TciProtocol's keyer command does: the key, then TCI's PTT,
            // both let go together.
            cwx->setKeyHeld(true);
            s.model.setMox(true);
            wait();
            cwx->setKeyHeld(false);
            s.model.setMox(false);
        } else {
            QVERIFY(s.model.requestRemoteCwxFor("phone", false,
                [](CwxSender& sender, quint32 epoch, const std::function<bool()>& admit) {
                    return sender.sendRemoteText(epoch, QStringLiteral("I"), admit);
                }).isEmpty());
        }
        QVERIFY2(QTest::qWaitFor([&] { return s.lastAt(QStringLiteral("mox 0")) >= 0; }),
                 qPrintable(s.logged()));
        const QString log = s.logged();
        QCOMPARE(s.connection.log.filter(QStringLiteral("mox 1")).size(), 1);
        QCOMPARE(s.connection.log.filter(QRegularExpression(QStringLiteral("^key "))), keys);
        const int first = s.at(keys.first());
        QVERIFY2(s.at(QStringLiteral("step pins")) < s.at(QStringLiteral("keyer 1")), qPrintable(log));
        QVERIFY2(first > s.at(QStringLiteral("step keyer")), qPrintable(log));
        QVERIFY2(s.lastAt(QStringLiteral("key 0")) < s.lastAt(QStringLiteral("keyer 0")), qPrintable(log));
        QVERIFY2(s.lastAt(QStringLiteral("keyer 0")) < s.at(QStringLiteral("mox 0")), qPrintable(log));
        // Its hang time (the break-in delay set above) after the last element.
        const auto& ms = s.connection.lastMs;
        QVERIFY(ms.value(QStringLiteral("keyer 0")) - ms.value(QStringLiteral("key 0")) >= 55);
        QCOMPARE(s.leftOff(), QString());
        QCOMPARE(s.connection.log.filter(QStringLiteral("mox 1")).size(), 1);
    }

    // The station's own check of who may key refuses it: nothing goes out,
    // then or later.
    void aRefusedKeyLeavesNothingWaiting()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        s.model.moxController()->setKeyingGate([](PttMode, const KeyerIdentity&) {
            return KeyingAnswer{KeyingVerdict::Refuse, TxRefusals::notReady()};
        });
        s.line().setDot(true);
        pump();
        QVERIFY(!s.model.moxController()->isMox());
        QVERIFY(!s.line().busy());
        s.model.moxController()->setKeyingGate({});
        QTest::qWait(30);
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        // Let go and pressed again, it keys.
        s.line().setDot(false);
        s.line().setDot(true);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::On));
        s.line().setDot(false);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::Off));
        QCOMPARE(s.leftOff(), QString());
    }

    // A paddle still down on the key line, past the gates its own input has,
    // sends nothing when the refusal ends or break-in comes on, on the
    // transverter or on the band moved to, until pressed again.
    void aKeyHeldThroughARefusalWaitsForANewPress_data()
    {
        QTest::addColumn<QString>("refusal");
        QTest::addColumn<int>("key");
        const QStringList refusals{
            QStringLiteral("receive only, then transmits"),
            QStringLiteral("outside the range, then inside"),
            QStringLiteral("receive only, then 20 m"),
            QStringLiteral("receive only, then no pins to switch"),
            QStringLiteral("break-in off, then 20 m"),
            QStringLiteral("break-in off, then on"),
        };
        for (const QString& refusal : refusals) {
            QTest::addRow("%s: a serial dot", qPrintable(refusal)) << refusal << 4;
            QTest::addRow("%s: a hot key's dash", qPrintable(refusal)) << refusal << 2;
        }
    }
    void aKeyHeldThroughARefusalWaitsForANewPress()
    {
        QFETCH(QString, refusal);
        QFETCH(int, key);
        Station s;
        QVERIFY(s.slice);
        const bool breakInOff = refusal.startsWith(QLatin1String("break-in off"));
        s.goCw(breakInOff ? CwBreakInMode::Off : CwBreakInMode::Semi);
        const auto press = [&s, key](bool down) {
            key == 4 ? s.line().setDot(down)
                : s.line().setSoftDash(down);
        };
        const auto arrive = [&s] {
            pump();
            s.connection.answer();
            pump();
        };
        if (refusal.startsWith(QLatin1String("receive only"))) {
            s.go(Band::VHF1, 144300000.0);
            s.slice->setDspMode(DSPMode::CWU);
        } else if (!breakInOff) {
            // XIT takes the carrier past the end, the slice still on 144H.
            s.slice->setFrequency(145999000.0);
            s.slice->setXitHz(2000);
            s.slice->setXitEnabled(true);
        }
        arrive();
        QCOMPARE(s.model.cwKeyerController()->keyerAllowed(), breakInOff);
        s.connection.log.clear();
        press(true);
        QCOMPARE(int(s.line().p1Bits(true)), 0);
        pump();

        const bool direct = refusal.endsWith(QLatin1String("20 m"))
            || refusal.endsWith(QLatin1String("no pins to switch"));
        if (refusal.endsWith(QLatin1String("then transmits"))) {
            Transverter t = s.model.transverterTable().slot(k144V);
            t.txThrough = TransmitThrough::XvtrOutput;
            QVERIFY(s.model.transverterTable().setSlot(k144V, t));
        } else if (refusal.endsWith(QLatin1String("inside"))) {
            s.slice->setFrequency(k144HHz);
        } else if (refusal.endsWith(QLatin1String("20 m"))) {
            s.go(Band::Band20m, k20mHz);
            s.slice->setDspMode(DSPMode::CWU);
        } else if (refusal.endsWith(QLatin1String("no pins to switch"))) {
            s.go(Band::VHF2, 1296100000.0);
            s.slice->setDspMode(DSPMode::CWU);
        } else {
            s.model.transmitModel().setCwBreakInMode(int(CwBreakInMode::Semi));
        }
        arrive();
        QTest::qWait(60);
        QVERIFY2(s.model.cwKeyerController()->keyerAllowed(),
                 qPrintable(s.model.cwKeyerController()->refusal().text));
        QCOMPARE(s.line().flow() == CwKeyLine::Flow::Direct, direct);
        const QString log = s.logged();
        QVERIFY2(s.connection.log.filter(QStringLiteral("key ")).isEmpty(), qPrintable(log));
        QCOMPARE(int(s.line().p1Bits(true)), 0);
        QVERIFY2(s.quiet(), qPrintable(log));

        // Pressed again, it sends.
        press(false);
        press(true);
        const QString sent = QStringLiteral("key %1").arg(key);
        QTRY_VERIFY2(s.at(sent) >= 0, qPrintable(s.logged()));
        press(false);
        QTRY_COMPARE(int(s.line().p1Bits(true)), 0);
        if (!direct) {
            QCOMPARE(s.leftOff(), QString());
        }
    }

    // Break-in coming on does not start a key already held, whatever holds it:
    // no MOX, no pins and no key until it is pressed again.
    void breakInComingOnDoesNotStartAHeldKey_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<int>("mode");
        for (const QString& source : Station::heldSources()) {
            QTest::addRow("%s, Semi", qPrintable(source)) << source << int(CwBreakInMode::Semi);
        }
        QTest::newRow("the Key button, Full") << QStringLiteral("the Key button")
                                              << int(CwBreakInMode::Qsk);
    }
    void breakInComingOnDoesNotStartAHeldKey()
    {
        QFETCH(QString, source);
        QFETCH(int, mode);
        Station s;
        QVERIFY(s.slice);
        s.goCw(CwBreakInMode::Off);
        s.openSerialKey(source == QLatin1String("a serial paddle"));
        s.press(source, true);
        s.model.transmitModel().setCwBreakInMode(mode);
        QTest::qWait(60);
        QVERIFY2(s.quiet(), qPrintable(s.logged()));
        // Nor does letting it go.
        s.press(source, false);
        QTest::qWait(60);
        QVERIFY2(s.quiet(), qPrintable(s.logged()));

        s.press(source, true);
        QTRY_VERIFY2(s.at(Station::sentAs(source)) >= 0, qPrintable(s.logged()));
        s.press(source, false);
        QTRY_VERIFY2(s.lastAt(QStringLiteral("mox 0")) >= 0, qPrintable(s.logged()));
        QCOMPARE(s.leftOff(), QString());
    }

    // Text is no held key: typed with break-in off it is on its way unheard,
    // and what is left of it goes out as break-in comes on.
    void breakInComingOnSendsTheRestOfTheText()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw(CwBreakInMode::Off);
        QVERIFY(s.model.cwxSender()->sendText(QStringLiteral("55555")));
        QTest::qWait(30);
        QVERIFY2(s.quiet(), qPrintable(s.logged()));
        s.model.transmitModel().setCwBreakInMode(int(CwBreakInMode::Semi));
        QTRY_VERIFY2(s.at(QStringLiteral("key 1")) >= 0, qPrintable(s.logged()));
        QTRY_VERIFY2(s.lastAt(QStringLiteral("mox 0")) >= 0, qPrintable(s.logged()));
        QCOMPARE(s.leftOff(), QString());
    }

    // With break-in off, MOX starts a key already held once the pins have
    // settled, but not one that was refused before.
    void moxStartsAHeldKeyWithBreakInOff_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<bool>("refused");
        for (const QString& source : Station::heldSources()) {
            QTest::addRow("%s", qPrintable(source)) << source << false;
            QTest::addRow("%s, refused first", qPrintable(source)) << source << true;
        }
    }
    void moxStartsAHeldKeyWithBreakInOff()
    {
        QFETCH(QString, source);
        QFETCH(bool, refused);
        Station s;
        QVERIFY(s.slice);
        s.goCw(CwBreakInMode::Off);
        s.openSerialKey(source == QLatin1String("a serial paddle"));
        const QString sent = Station::sentAs(source);
        if (refused) {
            s.slice->setFrequency(145999000.0);
            s.slice->setXitHz(2000);
            s.slice->setXitEnabled(true);
            pump();
            QVERIFY(!s.model.cwKeyerController()->keyerAllowed());
        }
        s.press(source, true);
        if (refused) {
            s.slice->setFrequency(k144HHz);
            pump();
            s.connection.answer();
            pump();
            QVERIFY(s.model.cwKeyerController()->keyerAllowed());
        }
        QTest::qWait(30);
        QVERIFY2(s.quiet(), qPrintable(s.logged()));
        s.connection.log.clear();

        QVERIFY(s.key());
        QVERIFY(s.reaches(MoxController::CwKeyerStep::On));
        if (refused) {
            QTest::qWait(60);
            QVERIFY2(s.at(sent) < 0, qPrintable(s.logged()));
            s.press(source, false);
            s.press(source, true);
        }
        QTRY_VERIFY2(s.at(sent) >= 0, qPrintable(s.logged()));
        const QString log = s.logged();
        QVERIFY2(s.at(QStringLiteral("mox 1")) < s.at(QStringLiteral("step pins")), qPrintable(log));
        QVERIFY2(s.at(QStringLiteral("step pins")) < s.at(QStringLiteral("keyer 1")), qPrintable(log));
        QVERIFY2(s.at(QStringLiteral("step keyer")) < s.at(sent), qPrintable(log));
        s.press(source, false);
        QVERIFY(s.unkey());
        QCOMPARE(s.leftOff(), QString());
        QCOMPARE(s.connection.log.filter(QStringLiteral("mox 1")).size(), 1);
    }

    // Typed text and another device's key are refused with the keyer and are
    // not stuck after it.
    void textAndARemoteKeySendOnceTheRefusalEnds_data()
    {
        QTest::addColumn<bool>("remote");
        QTest::newRow("typed text") << false;
        QTest::newRow("another device's key") << true;
    }
    void textAndARemoteKeySendOnceTheRefusalEnds()
    {
        QFETCH(bool, remote);
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        CwxSender* const cwx = s.model.cwxSender();
        const auto send = [&] {
            if (!remote) {
                return cwx->sendText(QStringLiteral("E"));
            }
            return s.model.requestRemoteCwxFor("phone", true,
                [](CwxSender& sender, quint32 epoch, const std::function<bool()>& admit) {
                    return sender.holdRemoteKey(epoch, admit);
                }).isEmpty();
        };
        s.slice->setFrequency(145999000.0);
        s.slice->setXitHz(2000);
        s.slice->setXitEnabled(true);
        pump();
        QVERIFY(s.line().flow() == CwKeyLine::Flow::Block);
        s.connection.log.clear();
        QVERIFY(!send());
        s.slice->setFrequency(k144HHz);
        pump();
        s.connection.answer();
        QTest::qWait(60);
        QVERIFY2(s.at(QStringLiteral("mox 1")) < 0, qPrintable(s.logged()));
        QVERIFY(send());
        QTRY_VERIFY2(s.at(QStringLiteral("key 1")) >= 0, qPrintable(s.logged()));
        if (remote) {
            s.model.stopCwxFor("phone");
        }
        QTRY_VERIFY2(s.lastAt(QStringLiteral("mox 0")) >= 0, qPrintable(s.logged()));
        QCOMPARE(s.leftOff(), QString());
    }

    // The key in the radio's jack: told why in receive, once a press; with a
    // footswitch or MOX first, the keyer is on for it.
    void theRadiosOwnKeyWorksUnderMox()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw(CwBreakInMode::Off);
        MoxController* const mox = s.model.moxController();
        QSignalSpy told(mox, &MoxController::moxRejected);
        s.connection.press(true);
        pump();
        QCOMPARE(told.size(), 1);
        QCOMPARE(told.first().at(0).toString(), QString::fromLatin1(kCwJackNeedsMoxReason));
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        s.connection.press(false);
        pump();
        QVERIFY(OperatorWording::isPlain(QString::fromLatin1(kCwJackNeedsMoxReason)));

        mox->onMicPttFromRadio(true);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::On));
        QVERIFY(s.keyerOn());
        s.connection.press(true);
        pump();
        QCOMPARE(told.size(), 1);
        // A Saturn reports its own keyer as PTT. The footswitch let go with
        // the key still down ends the key once the radio's PTT is up, and that
        // PTT never starts another.
        s.connection.press(false);
        mox->onMicPttFromRadio(false);
        pump();
        QVERIFY(!mox->isMox());
        mox->onMicPttFromRadio(true);
        QVERIFY(!mox->isMox());
        mox->onMicPttFromRadio(false);
        QCOMPARE(s.leftOff(), QString());
        QCOMPARE(s.connection.log.filter(QStringLiteral("mox 1")).size(), 1);
        // Held on, it is the operator's.
        mox->onMicPttFromRadio(true);
        QVERIFY(mox->isMox());
        mox->onMicPttFromRadio(false);
        QCOMPARE(s.leftOff(), QString());
    }

    // MOX is on for voice when the slice enters CW, and again out of it.
    void enteringCwUnderMoxSettlesFirst()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw(CwBreakInMode::Off);
        s.slice->setDspMode(DSPMode::USB);
        pump();
        s.model.moxController()->setTimerIntervals(MoxController::kRfDelayMs, 0, 0, 0, 0, 0);
        QVERIFY(s.key());
        QCOMPARE(s.at(QStringLiteral("keyer 1")), -1);
        s.connection.log.clear();
        s.slice->setDspMode(DSPMode::CWU);
        QVERIFY(!s.keyerOn());
        QVERIFY(s.reaches(MoxController::CwKeyerStep::On));
        QVERIFY2(s.at(QStringLiteral("step pins")) < s.at(QStringLiteral("keyer 1")),
                 qPrintable(s.logged()));
        QVERIFY(s.connection.lastMs.value(QStringLiteral("keyer 1"))
                    - s.connection.lastMs.value(QStringLiteral("step pins"))
                >= MoxController::kRfDelayMs - 1);
        // Out of CW the keyer goes off and MOX stays; an unkey right after it
        // waits for the radio's last element.
        s.slice->setDspMode(DSPMode::USB);
        QVERIFY(!s.keyerOn());
        QVERIFY(s.model.moxController()->isMox());
        s.connection.log.clear();
        s.model.setMoxFromButton(false);
        pump();
        QCOMPARE(s.step(), MoxController::CwKeyerStep::Tail);
        QCOMPARE(s.at(QStringLiteral("mox 0")), -1);
        QCOMPARE(s.leftOff(), QString());
    }

    void tuneNeverTurnsTheKeyerOn()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        s.model.setTune(true);
        QTRY_VERIFY(s.at(QStringLiteral("mox 1")) >= 0);
        QTest::qWait(60);
        QCOMPARE(s.at(QStringLiteral("keyer 1")), -1);
        // A CW key pressed and let go during TUNE goes nowhere, then or after.
        s.line().setCwx(true);
        QTest::qWait(20);
        s.line().setCwx(false);
        s.connection.press(true);
        QTest::qWait(20);
        s.connection.press(false);
        QTest::qWait(60);
        QCOMPARE(s.at(QStringLiteral("key 1")), -1);
        QCOMPARE(s.at(QStringLiteral("keyer 1")), -1);
        s.model.setTune(false);
        QVERIFY(s.settled());
        QTest::qWait(200);
        QCOMPARE(s.at(QStringLiteral("key 1")), -1);
        QCOMPARE(s.connection.log.count(QStringLiteral("mox 1")), 1);
        QCOMPARE(s.at(QStringLiteral("keyer 1")), -1);
        QCOMPARE(s.leftOff(), QString());
    }

    // The connection never answers for the pins, or for the keyer: the key
    // ends by itself, and one still held does not come back.
    void aSilentConnectionEndsTheKey_data()
    {
        QTest::addColumn<bool>("pinsAnswered");
        QTest::addColumn<bool>("app");
        QTest::newRow("pins, MOX") << false << false;
        QTest::newRow("keyer, MOX") << true << false;
        QTest::newRow("pins, the app's CW") << false << true;
        QTest::newRow("keyer, the app's CW") << true << true;
    }
    void aSilentConnectionEndsTheKey()
    {
        QFETCH(bool, pinsAnswered);
        QFETCH(bool, app);
        Station s;
        QVERIFY(s.slice);
        s.goCw(app ? CwBreakInMode::Semi : CwBreakInMode::Off);
        s.connection.answerSteps = false;
        if (app) {
            s.line().setCwx(true);
        } else {
            s.model.setMoxFromButton(true);
        }
        QVERIFY(s.reaches(MoxController::CwKeyerStep::Pins));
        QTRY_VERIFY(s.connection.stepAsked != 0);
        if (pinsAnswered) {
            emit s.connection.cwKeyerStepSent(s.connection.stepAsked);
            QVERIFY(s.reaches(MoxController::CwKeyerStep::Enabling));
        }
        QVERIFY(s.model.moxController()->isMox());
        QTRY_VERIFY_WITH_TIMEOUT(!s.model.moxController()->isMox(), 3000);
        QCOMPARE(s.leftOff(), QString());
        QTest::qWait(300);
        QCOMPARE(s.connection.log.count(QStringLiteral("mox 1")), 1);
        QCOMPARE(s.at(QStringLiteral("key 1")), -1);
        QCOMPARE(s.rxPins(), 0x01);
        // Let go and pressed again, answered this time, it works.
        s.line().setCwx(false);
        s.connection.answerSteps = true;
        s.connection.log.clear();
        if (app) {
            s.line().setCwx(true);
            QTRY_VERIFY(s.at(QStringLiteral("key 1")) >= 0);
            s.line().setCwx(false);
        } else {
            QVERIFY(s.key());
            s.model.setMoxFromButton(false);
        }
        QCOMPARE(s.leftOff(), QString());
    }

    // A key while the last one still ends goes through all of it again, with
    // the pins still on.
    void aKeyInTheTailWaitsAgain()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        s.line().setCwx(true);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::On));
        s.line().setCwx(false);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::Tail));
        s.connection.log.clear();
        s.line().setCwx(true);
        QTest::qWait(20);
        s.line().setCwx(false);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::On));
        QCOMPARE(s.at(QStringLiteral("mox 0")), -1);
        QTRY_VERIFY(s.at(QStringLiteral("key 1")) >= 0);
        QVERIFY2(s.at(QStringLiteral("step pins")) < s.at(QStringLiteral("keyer 1"))
                     && s.at(QStringLiteral("keyer 1")) < s.at(QStringLiteral("key 1")),
                 qPrintable(s.logged()));
        QVERIFY(s.reaches(MoxController::CwKeyerStep::Off));
        QCOMPARE(s.leftOff(), QString());
    }

    // MOX off before a key's first element could go out: it never does, and
    // the key needs a new press. The keyer has been on by then, or the last
    // key's tail still runs, so it ends through the tail.
    void aKeyCutOffBeforeItGoesOutIsNotSent_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<bool>("keyerOn");
        for (const QString& source : Station::heldSources()) {
            QTest::addRow("%s, behind a tail", qPrintable(source)) << source << false;
            QTest::addRow("%s, keyer coming on", qPrintable(source)) << source << true;
        }
    }
    void aKeyCutOffBeforeItGoesOutIsNotSent()
    {
        using Step = MoxController::CwKeyerStep;
        QFETCH(QString, source);
        QFETCH(bool, keyerOn);
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        s.openSerialKey(source == QLatin1String("a serial paddle"));
        MoxController* const mox = s.model.moxController();
        if (!keyerOn) {
            s.press(source, true);
            QVERIFY(s.reaches(Step::On));
            s.press(source, false);
            QVERIFY(s.reaches(Step::Tail));
        }
        s.connection.answerSteps = false;
        s.connection.stepAsked = 0;
        s.connection.log.clear();
        s.press(source, true);
        QVERIFY(s.reaches(Step::Pins));
        if (keyerOn) {
            QTRY_VERIFY(s.connection.stepAsked != 0);
            emit s.connection.cwKeyerStepSent(s.connection.stepAsked);
            QVERIFY(s.reaches(Step::Enabling));
        }
        QVERIFY(s.line().busy());
        mox->setMox(false);
        QVERIFY(!mox->isMox());
        QCOMPARE(int(mox->cwKeyerStep()), int(keyerOn ? Step::Stopping : Step::Tail));
        s.connection.answerSteps = true;
        QVERIFY(s.reaches(Step::Off));
        s.connection.log.clear();
        s.press(source, false);
        QTest::qWait(60);
        QVERIFY2(s.quiet(), qPrintable(s.logged()));

        s.press(source, true);
        QTRY_VERIFY2(s.at(Station::sentAs(source)) >= 0, qPrintable(s.logged()));
        s.press(source, false);
        QTRY_VERIFY2(s.lastAt(QStringLiteral("mox 0")) >= 0, qPrintable(s.logged()));
        QCOMPARE(s.leftOff(), QString());
    }

    // Another device's key, held through its own MOX's release and a pause of
    // its link, does not start again as the link comes back. Without that
    // release it does, also when the hang time has ended the key meanwhile.
    void aRemoteKeyStoppedByMoxDoesNotComeBackWithTheLink_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<QString>("moxOff");
        for (const char* source : {"another device's key", "another device's paddle"}) {
            for (const char* when : {"before the pause", "during the pause", "never"}) {
                QTest::addRow("%s, MOX off %s", source, when)
                    << QString::fromLatin1(source) << QString::fromLatin1(when);
            }
        }
    }
    void aRemoteKeyStoppedByMoxDoesNotComeBackWithTheLink()
    {
        using Step = MoxController::CwKeyerStep;
        QFETCH(QString, source);
        QFETCH(QString, moxOff);
        const bool stopped = moxOff != QLatin1String("never");
        // As RemoteKeying keys and unkeys for a device.
        KeyerIdentity phone;
        phone.deviceId = "phone";
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        MoxController* const mox = s.model.moxController();
        const QString sent = Station::sentAs(source);
        if (stopped) {
            mox->setMox(true, phone);
            QVERIFY(s.reaches(Step::On));
        }
        s.press(source, true);
        QTRY_VERIFY2(s.at(sent) >= 0, qPrintable(s.logged()));
        const quint32 epoch = s.model.remoteCwActivity().epoch;
        QVERIFY(epoch != 0);
        const auto unkey = [&] {
            mox->setMox(false, phone);
            QVERIFY(!mox->isMox());
        };
        if (moxOff == QLatin1String("before the pause")) {
            unkey();
        }
        QVERIFY(s.model.pauseRemoteCw(epoch));
        QTRY_COMPARE(int(s.line().p1Bits(false)), 0);
        if (moxOff == QLatin1String("during the pause")) {
            unkey();
        }
        QVERIFY(s.reaches(Step::Off));
        pump();
        QCOMPARE(s.model.remoteCwActivity().epoch, epoch);   // it survives that
        s.connection.log.clear();
        QVERIFY(s.model.resumeRemoteCw(epoch));
        if (stopped) {
            QTest::qWait(60);
            QVERIFY2(s.quiet(), qPrintable(s.logged()));
            s.press(source, false);
            QTest::qWait(30);
            QVERIFY2(s.quiet(), qPrintable(s.logged()));
            s.press(source, true);
        }
        QTRY_VERIFY2(s.at(sent) >= 0, qPrintable(s.logged()));
        s.press(source, false);
        QTRY_VERIFY2(s.lastAt(QStringLiteral("mox 0")) >= 0, qPrintable(s.logged()));
        QCOMPARE(s.leftOff(), QString());
    }

    // MOX let go while the line runs late, with a key pressed that has not gone
    // out: what was due goes out, and nothing but a press after that raises
    // MOX and the pins again.
    void aKeyWaitingAsMoxEndsDoesNotRaiseIt_data()
    {
        QTest::addColumn<QString>("source");
        QTest::addColumn<QString>("then");
        for (const QString& source : Station::heldSources()) {
            for (const char* then : {"held", "held, not yet heard of", "let go", "pressed again"}) {
                QTest::addRow("%s, %s", qPrintable(source), then) << source << QString::fromLatin1(then);
            }
        }
    }
    void aKeyWaitingAsMoxEndsDoesNotRaiseIt()
    {
        using Step = MoxController::CwKeyerStep;
        constexpr int kPinWaitMs = 150;
        QFETCH(QString, source);
        QFETCH(QString, then);
        const bool again = then == QLatin1String("pressed again");
        KeyerIdentity phone;
        phone.deviceId = "phone";
        const bool remote = source.startsWith(QLatin1String("another device"));
        const KeyerIdentity keyer = remote ? phone : KeyerIdentity{};
        const QString sent = Station::sentAs(source);
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        s.openSerialKey(source == QLatin1String("a serial paddle"));
        MoxController* const mox = s.model.moxController();
        mox->setTimerIntervals(kPinWaitMs, 0, 0, 0, 0, 0);
        const auto count = [&s](const char* entry) {
            return int(s.connection.log.count(QString::fromLatin1(entry)));
        };

        mox->setMox(true, keyer);
        s.press(source, true);                       // in the pin wait
        QElapsedTimer down;
        down.start();
        QVERIFY(s.reaches(Step::On));
        QTRY_VERIFY2(s.at(sent) >= 0, qPrintable(s.logged()));
        const qint64 outAt = s.connection.lastMs.value(sent);
        s.press(source, false);
        const qint64 heldMs = down.elapsed();
        QTest::qWait(30);
        s.press(source, true, then != QLatin1String("held, not yet heard of"));
        mox->setMox(false, keyer);
        QVERIFY(!mox->isMox());
        QCOMPARE(int(mox->cwKeyerStep()), int(Step::Finishing));
        QCOMPARE(int(s.line().flow()), int(CwKeyLine::Flow::Pass));
        if (then == QLatin1String("let go") || again) {
            s.press(source, false);
        }
        if (again) {
            s.press(source, true);
        }
        QTRY_VERIFY2(s.at(QStringLiteral("key 0")) >= 0, qPrintable(s.logged()));
        // The first press in its full length.
        const qint64 sentMs = s.connection.lastMs.value(QStringLiteral("key 0")) - outAt;
        QVERIFY2(sentMs >= heldMs - 15,
                 qPrintable(QStringLiteral("%1 of %2 ms: %3").arg(sentMs).arg(heldMs).arg(s.logged())));

        if (again) {
            QTRY_COMPARE(count("mox 1"), 2);
            const int raised = s.lastAt(QStringLiteral("mox 1"));
            QTRY_VERIFY2(s.lastAt(sent) > raised, qPrintable(s.logged()));
            QCOMPARE(count("step pins"), 2);
            s.press(source, false);
            QTRY_VERIFY2(s.lastAt(QStringLiteral("mox 0")) > raised, qPrintable(s.logged()));
            QCOMPARE(s.leftOff(), QString());
            QCOMPARE(count("mox 1"), 2);
            return;
        }
        QCOMPARE(s.leftOff(), QString());
        QVERIFY2(count("mox 1") == 1 && count("step pins") == 1, qPrintable(s.logged()));
        s.connection.log.clear();
        s.press(source, false);
        QTest::qWait(60);
        QVERIFY2(s.quiet(), qPrintable(s.logged()));
        s.press(source, true);
        QTRY_VERIFY2(s.at(sent) >= 0, qPrintable(s.logged()));
        s.press(source, false);
        QTRY_VERIFY2(s.lastAt(QStringLiteral("mox 0")) >= 0, qPrintable(s.logged()));
        QCOMPARE(s.leftOff(), QString());
    }

    // Another device's key ended by MOX while its link is paused, and text from
    // it before the link comes back: the text is sent from its first element.
    void textAfterAStoppedRemoteKeyIsSentWhole()
    {
        KeyerIdentity phone;
        phone.deviceId = "phone";
        const QString source = QStringLiteral("another device's key");
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        MoxController* const mox = s.model.moxController();
        mox->setMox(true, phone);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::On));
        s.press(source, true);
        QTRY_VERIFY(s.at(QStringLiteral("key 1")) >= 0);
        const quint32 epoch = s.model.remoteCwActivity().epoch;
        QVERIFY(s.model.pauseRemoteCw(epoch));
        QTRY_COMPARE(int(s.line().p1Bits(false)), 0);
        mox->setMox(false, phone);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::Off));
        QTRY_VERIFY(s.at(QStringLiteral("mox 0")) >= 0);
        QVERIFY(s.model.requestRemoteCwxFor("phone", false,
            [](CwxSender& sender, quint32 text, const std::function<bool()>& admit) {
                return sender.sendRemoteText(text, QStringLiteral("I"), admit);
            }).isEmpty());
        QCOMPARE(s.model.remoteCwActivity().epoch, epoch);
        s.connection.log.clear();
        QVERIFY(s.model.resumeRemoteCw(epoch));
        QTRY_VERIFY2(s.lastAt(QStringLiteral("mox 0")) >= 0, qPrintable(s.logged()));
        const QStringList two{QStringLiteral("key 1"), QStringLiteral("key 0"),
                              QStringLiteral("key 1"), QStringLiteral("key 0")};
        QCOMPARE(s.connection.log.filter(QRegularExpression(QStringLiteral("^key "))), two);
        QCOMPARE(s.leftOff(), QString());
    }

    // The MOX button let go while the app is still sending: its hang time
    // ends the key, not the button.
    void theAppKeepsItsKeyWhenMoxIsLetGo()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw();
        QVERIFY(s.key());
        s.line().setCwx(true);
        QTRY_VERIFY(s.at(QStringLiteral("key 1")) >= 0);
        s.model.setMoxFromButton(false);
        QTest::qWait(80);
        QVERIFY(s.model.moxController()->isMox());
        QCOMPARE(s.at(QStringLiteral("mox 0")), -1);
        s.line().setCwx(false);
        QVERIFY(s.reaches(MoxController::CwKeyerStep::Off));
        QCOMPARE(s.leftOff(), QString());
        QCOMPARE(s.connection.log.filter(QStringLiteral("mox 1")).size(), 1);
    }

    // Break-in off: a key before MOX waits for nothing and raises nothing.
    void breakInOffStillNeedsMox()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw(CwBreakInMode::Off);
        s.line().setDot(true);
        s.line().setDot(false);
        QTest::qWait(60);
        QCOMPARE(s.at(QStringLiteral("mox 1")), -1);
        QVERIFY(s.key());
        QVERIFY(!s.line().busy());
        QCOMPARE(s.at(QStringLiteral("key 4")), -1);
        s.line().setDot(true);
        QTRY_VERIFY(s.at(QStringLiteral("key 4")) >= 0);
        s.line().setDot(false);
        QVERIFY(s.unkey());
        QCOMPARE(s.leftOff(), QString());
    }

    // Under a CW key the transmit pins do not move: an edit waits for the
    // unkey, and a slice that leaves ends the key in its own order.
    void thePinsDoNotMoveUnderACwKey()
    {
        Station s;
        QVERIFY(s.slice);
        s.goCw(CwBreakInMode::Off);
        QVERIFY(s.key());
        s.connection.log.clear();
        OcMatrix& pins = s.model.ocMatrixMutable();
        pins.setPin(Band::VHF0, 1, /*tx=*/true, false);
        pins.setPin(Band::VHF0, 0, /*tx=*/true, true);   // now the receive pins
        pump();
        QVERIFY(s.keyerOn());
        QVERIFY2(s.connection.log.filter(QStringLiteral("pins")).isEmpty(), qPrintable(s.logged()));
        QVERIFY(s.unkey());
        QVERIFY(s.settled());
        // After the radio's last element, and the keyer not on again before.
        QVERIFY2(s.at(QStringLiteral("pins 01/01")) > s.at(QStringLiteral("step keyer"))
                     && s.at(QStringLiteral("keyer 1")) < 0,
                 qPrintable(s.logged()));
        s.connection.answer();
        pump();
        QVERIFY(s.keyerOn());   // nothing left to switch

        // Added under a key that needed none: the same wait.
        QVERIFY(s.key());
        s.connection.log.clear();
        pins.setPin(Band::VHF0, 1, /*tx=*/true, true);
        pump();
        QVERIFY(s.keyerOn());
        QVERIFY2(s.connection.log.isEmpty(), qPrintable(s.logged()));
        s.model.setMoxFromButton(false);
        QVERIFY(s.settled());
        QVERIFY(!s.keyerOn());
        QVERIFY2(s.at(QStringLiteral("keyer 0")) >= 0
                     && s.at(QStringLiteral("keyer 0")) < s.at(QStringLiteral("pins 01/03")),
                 qPrintable(s.logged()));

        // The slice leaves for 20 m under the key.
        s.connection.answer();
        pump();
        QVERIFY(s.key());
        s.connection.log.clear();
        s.slice->setFrequency(k20mHz);
        QVERIFY(!s.model.moxController()->isMox());
        QVERIFY(s.settled());
        const QString log = s.logged();
        const int off = s.at(QStringLiteral("mox 0"));
        QVERIFY2(s.at(QStringLiteral("keyer 0")) >= 0 && s.at(QStringLiteral("keyer 0")) < off,
                 qPrintable(log));
        QVERIFY2(s.at(QStringLiteral("xvtr 000")) > off, qPrintable(log));
        QVERIFY2(s.at(QStringLiteral("freq 14050000")) > off, qPrintable(log));
        QCOMPARE(s.txPins(), 0x20);
    }

    // Every stop, in every step: the keyer off first, no pins without MOX, and
    // nothing that comes later.
    void everyStopTurnsTheKeyerOffFirst_data()
    {
        QTest::addColumn<int>("step");
        QTest::addColumn<QString>("stop");
        using Step = MoxController::CwKeyerStep;
        const std::pair<const char*, Step> steps[] = {
            {"pins", Step::Pins}, {"settling", Step::Settling}, {"enabling", Step::Enabling},
            {"on", Step::On}, {"finishing", Step::Finishing}, {"stopping", Step::Stopping},
            {"tail", Step::Tail}};
        for (const auto& [name, step] : steps) {
            for (const char* stop : {"stop all", "time-out", "inhibit", "PA trip", "SWR", "range",
                                     "cut", "slice closed", "disconnect", "exit", "receive only"}) {
                QTest::addRow("%s: %s", name, stop) << int(step) << QString::fromLatin1(stop);
            }
        }
    }
    void everyStopTurnsTheKeyerOffFirst()
    {
        QFETCH(int, step);
        QFETCH(QString, stop);
        using Step = MoxController::CwKeyerStep;
        const Step wanted = Step(step);
        auto held = std::make_unique<Station>();
        Station& s = *held;
        QVERIFY(s.slice);
        if (stop == QLatin1String("slice closed")) {
            // The last slice does not close.
            QVERIFY(s.model.addSlice(QStringLiteral("pan-0")) >= 0);
        }
        s.goCw();
        MoxController* const mox = s.model.moxController();
        const bool late = wanted == Step::Settling || wanted == Step::Finishing;
        mox->setTimerIntervals(late ? 60 : 5, 0, 0, 0, 0, 0);
        const auto answerStep = [&s] {
            emit s.connection.cwKeyerStepSent(s.connection.stepAsked);
        };
        // Up to the step, each answer given by hand.
        s.connection.answerSteps = false;
        s.line().setCwx(true);
        QTRY_VERIFY(s.at(QStringLiteral("step pins")) >= 0);
        if (wanted != Step::Pins) { answerStep(); }
        if (wanted != Step::Pins && wanted != Step::Settling) {
            QTRY_VERIFY(s.at(QStringLiteral("step keyer")) >= 0);
        }
        if (int(wanted) >= int(Step::On)) {
            answerStep();
            QVERIFY(s.reaches(Step::On));
            QTRY_VERIFY(s.at(QStringLiteral("key 1")) >= 0);
        }
        if (int(wanted) >= int(Step::Finishing)) {
            s.connection.stepAsked = 0;
            s.line().setCwx(false);
            pump();
            if (wanted == Step::Finishing) {
                // What still waits when MOX goes off goes out first.
                mox->onAppCwKey(false);
            }
        }
        if (wanted == Step::Stopping || wanted == Step::Tail) {
            QVERIFY(s.reaches(Step::Stopping));
            if (wanted == Step::Tail) {
                QTRY_VERIFY(s.connection.stepAsked != 0);
                answerStep();
            }
        }
        QTRY_VERIFY2(s.step() == wanted, qPrintable(QString::number(int(s.step()))));
        s.connection.answerSteps = true;
        const QString before = s.logged();

        if (stop == QLatin1String("stop all") || stop == QLatin1String("time-out")) {
            s.model.stopAllTx(stop == QLatin1String("time-out") ? QStringLiteral("Time-out") : QString());
        } else if (stop == QLatin1String("inhibit")) {
            mox->setTxInhibited(true);
        } else if (stop == QLatin1String("PA trip")) {
            mox->setPaTripped(true);
        } else if (stop == QLatin1String("SWR")) {
            mox->latchStopAllTx();
            mox->cutCwKeyer();
            mox->setMox(false);
        } else if (stop == QLatin1String("range")) {
            s.slice->setFrequency(146000500.0);
        } else if (stop == QLatin1String("cut")) {
            s.connection.cutTransmit();
            s.model.catchUpTransmitCut(QString());
        } else if (stop == QLatin1String("slice closed")) {
            s.model.removeSlice(s.slice->sliceIndex());
        } else if (stop == QLatin1String("disconnect")) {
            s.model.disconnectFromRadio();
        } else if (stop == QLatin1String("exit")) {
            s.line().setCwx(false);
            held.reset();   // nothing left behind to fire
            QTest::qWait(60);
            return;
        } else {
            s.model.setCapsRxOnlyForTest(true);
        }
        pump();
        const bool atOnce = stop != QLatin1String("slice closed") && stop != QLatin1String("range");
        if (atOnce) {
            // No wait for the radio's last element.
            QVERIFY2(s.step() == Step::Off, qPrintable(before + QStringLiteral(" | ") + s.logged()));
        }
        const QString left = s.leftOff();
        QVERIFY2(left.isEmpty(), qPrintable(left + QStringLiteral(": ") + before
                                            + QStringLiteral(" | ") + s.logged()));
        // Left for elsewhere the line is direct, and the key is still down.
        QVERIFY(s.line().flow() == CwKeyLine::Flow::Direct || s.line().p1Bits(false) == 0);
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
        QVERIFY(!s.model.moxController()->isMox());
        QVERIFY(s.settled());
        const int off = s.at(QStringLiteral("mox 0"));
        QVERIFY2(off >= 0 && s.at(QStringLiteral("drive")) > off, qPrintable(s.logged()));
        QVERIFY(!s.connection.transverterTx().relay);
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
        QVERIFY(!s.model.moxController()->isMox());
        QVERIFY(s.settled());
        QVERIFY(!s.model.swrProt().transverterXvtrOutput());
        const QString log = s.connection.log.join(QStringLiteral(", "));
        QVERIFY2(!s.connection.transverterTx().relay, qPrintable(log));
        const bool receiveOnly = change == QLatin1String("receive only");
        QVERIFY(s.at(QStringLiteral("mox 0")) >= 0);
        QCOMPARE(s.connection.transverterTx().paOff, receiveOnly);
        QVERIFY2(s.connection.log.filter(QStringLiteral("freq ")).filter(
                     QRegularExpression(QStringLiteral("^freq (?!28050000)"))).isEmpty(),
                 qPrintable(log));
        if (!receiveOnly) {
            QCOMPARE(s.slice->band(), Band::Band10m);
            QVERIFY2(s.at(QStringLiteral("drive")) > s.at(QStringLiteral("mox 0")), qPrintable(log));
        }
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
