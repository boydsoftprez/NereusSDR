// no-port-check: test-only. NereusSDR-original.
//
// =================================================================
// tests/tst_pa_calibration_amp_pins.cpp  (NereusSDR)
// =================================================================
//
// A PA gain calibration keeps the output pins ticked under Amp pins off,
// read from every packet a stand-in radio gets on Protocol 1 and Protocol 2:
// from the run's first prompt until it is over and the radio is unkeyed, on
// every way it can end. The operator's AMP choice is never written.
// Loopback only, no RF.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-26 - Written for NereusSDR by J.J. Boyd (KG4VCF), AI-assisted
//                via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QMutex>
#include <QSemaphore>
#include <QThread>

#include <memory>

#include "core/AppSettings.h"
#include "core/HardwareProfile.h"
#include "core/MoxController.h"
#include "core/OcMatrix.h"
#include "core/P1RadioConnection.h"
#include "core/P2RadioConnection.h"
#include "core/PaGainCalibrationService.h"
#include "core/PaProfileManager.h"
#include "core/PaTelemetryScaling.h"
#include "core/TwoToneController.h"
#include "core/TxChannel.h"
#include "fakes/P1FakeRadio.h"
#include "fakes/P2FakeRadio.h"
#include "fakes/QuietRadioConnection.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"

using namespace NereusSDR;
using NereusSDR::Test::P1FakeRadio;
using NereusSDR::Test::P2FakeRadio;
using State = PaGainCalibrationRun::State;

namespace {

const QString kMac = QStringLiteral("AA:BB:CC:11:22:33");
// Pin 1 is a plain pin and pin 2 an amp pin; DX OUT 7 is an amp pin and
// DX OUT 8 a plain one. On the wire: pin 1 in bit 0, DX OUT 7 in bit 1.
constexpr int kPlain = 0b01;
constexpr int kWithAmp = 0b11;
constexpr int kDxPlain = 0x04;
constexpr int kDxWithAmp = 0x06;

// What one packet told the radio; -1 where it does not carry it.
struct Sent {
    bool keyed;
    int pins;
    int dx;
};

struct Rig {
    TxChannel channel{1};
    P1FakeRadio p1Radio;
    P2FakeRadio p2Radio;
    RadioModel model;
    std::unique_ptr<RadioConnection> conn;
    QMutex mutex;
    QVector<Sent> sent;

    Rig(bool p2, bool ampOn, HPSDRModel paModel = HPSDRModel::ANVELINAPRO3)
    {
        AppSettings::instance().clear();
        RadioInfo info;
        if (p2) {
            QVERIFY(p2Radio.start());
            info = p2Radio.radioInfo();
            p2Radio.setDatagramObserver([this](int offset, const QByteArray& d) {
                if (offset == 3 && d.size() == 1444) {
                    add({(d.at(4) & 0x02) != 0, quint8(d.at(1401)) >> 1, quint8(d.at(1397))});
                }
            });
        } else {
            p1Radio.setEp2Observer([this](const QByteArray& d) {
                for (const int at : {11, 523}) {
                    if (d.size() < at + 5) { continue; }
                    const int c0 = quint8(d.at(at));
                    const bool keyed = (c0 & 0x01) != 0;
                    add({keyed, (c0 >> 1) == 0 ? quint8(d.at(at + 2)) >> 1 : -1,
                         (c0 & 0xFE) == 0x26 ? int(quint8(d.at(at + 1))) : -1});
                }
            });
            p1Radio.start();
            info.address = p1Radio.localAddress();
            info.port = p1Radio.localPort();
            info.protocol = ProtocolVersion::Protocol1;
            info.firmwareVersion = 72;
        }
        info.boardType = HPSDRHW::OrionMKII;
        info.macAddress = kMac;

        const HardwareProfile profile = profileForModel(HPSDRModel::ANVELINAPRO3);
        model.setBoardForTest(HPSDRHW::OrionMKII);
        model.setHpsdrModelForTest(paModel);
        model.setLastRadioInfoForTest(info);
        OcMatrix& oc = model.ocMatrixMutable();
        oc.setMacAddress(kMac);
        oc.setDxFollowsBand(true);
        for (const Band band : {Band::Band20m, Band::Band40m}) {
            for (const int pin : {0, 1, OcMatrix::kPinCount, OcMatrix::kPinCount + 1}) {
                oc.setPin(band, pin, false, true);
                oc.setPin(band, pin, true, true);
            }
        }
        for (const bool tx : {false, true}) {
            oc.setAmpPin(OcMatrix::PinGroup::Hf, 1, tx, true);
            oc.setAmpPin(OcMatrix::PinGroup::Hf, OcMatrix::kPinCount, tx, true);
        }
        if (ampOn) { oc.setAmpOn(true); }

        if (p2) {
            auto p = std::make_unique<P2RadioConnection>();
            p->setPortBasesForTest(p2Radio.outboundPortBase(), p2Radio.inputRolePortBase());
            // The stand-in sends one receive packet and then only listens.
            p->setSilenceTimeoutsForTest(10000, 600000);
            p->setOcMatrix(&oc);
            conn = std::move(p);
        } else {
            auto p = std::make_unique<P1RadioConnection>();
            p->setOcMatrix(&oc);
            conn = std::move(p);
        }
        conn->init();
        conn->setHardwareProfile(profile);
        conn->connectToRadio(info);
        if (p2) {
            QVERIFY(QTest::qWaitFor([this] { return p2Radio.hasClient(); }));
            p2Radio.sendDdc(2);
        }
        QVERIFY(QTest::qWaitFor([this] {
            return conn->state() == ConnectionState::Connected; }));
        for (int slot = 0; slot < 5; ++slot) { conn->setReceiverFrequency(slot, 14'200'000); }
        conn->setTxFrequency(14'200'000);

        model.injectConnectionForTest(conn.get());
        model.wireBandOutputsReportForTest();
        MoxController* const mox = model.moxController();
        mox->setTimerIntervals(5, 5, 5, 5, 5, 5);
        mox->setMoxCheck({});
        model.setTuneOffSettleMsForTest(60);
        model.addSlice();
        model.activeSlice()->setFrequency(14'200'000.0);
        model.activeSlice()->setDspMode(DSPMode::USB);
        model.setLastBandForTest(Band::Band20m);
        model.paProfileManager()->setMacAddress(kMac);
        model.paProfileManager()->load(paModel);
        model.injectTxChannelForTest(&channel);
        model.twoToneController()->setTxChannel(&channel);
        model.twoToneController()->setPowerOn(true);
        PaGainCalibrationRun::Timings slow;
        slow.pollMs = 5;
        slow.capMs = 600000;
        slow.pauseMs = 0;
        service()->setTimingsForTest(slow);
        QVERIFY(QTest::qWaitFor([&] { return pins() == (ampOn ? kWithAmp : kPlain); }));
        QVERIFY(QTest::qWaitFor([&] { return dx() == (ampOn ? kDxWithAmp : kDxPlain); }));
    }

    ~Rig()
    {
        model.requestPaGainCalibrationStop();
        model.answerPaGainCalibrationKeep(false);
        model.injectTxChannelForTest(nullptr);
        model.twoToneController()->setTxChannel(nullptr);
        model.injectConnectionForTest(nullptr);
        conn->disconnect();
        p1Radio.stop();
        p2Radio.stop();
        AppSettings::instance().clear();
    }

    void add(const Sent& s)
    {
        QMutexLocker lock(&mutex);
        sent.append(s);
    }
    QVector<Sent> all()
    {
        QMutexLocker lock(&mutex);
        return sent;
    }
    void forget()
    {
        QMutexLocker lock(&mutex);
        sent.clear();
    }
    int last(int Sent::*field)
    {
        QMutexLocker lock(&mutex);
        for (auto it = sent.crbegin(); it != sent.crend(); ++it) {
            if ((*it).*field >= 0) { return (*it).*field; }
        }
        return -1;
    }
    int pins() { return last(&Sent::pins); }
    int dx() { return last(&Sent::dx); }
    bool keyed()
    {
        QMutexLocker lock(&mutex);
        return !sent.isEmpty() && sent.last().keyed;
    }

    PaGainCalibrationService* service() { return model.paGainCalibrationService(); }
    static QString savedAmp()
    {
        return AppSettings::instance()
            .value(QStringLiteral("hardware/%1/oc/amp/on").arg(kMac)).toString();
    }
    // Every packet since forget() left the amp pins off and the plain on.
    bool ampStayedOff()
    {
        for (const Sent& s : all()) {
            if ((s.pins >= 0 && s.pins != kPlain) || (s.dx >= 0 && s.dx != kDxPlain)) {
                qWarning() << "keyed" << s.keyed << "pins" << s.pins << "DX" << s.dx;
                return false;
            }
        }
        return true;
    }
    // No packet carried an amp pin with the key, or was keyed after one did.
    bool ampCameBackUnkeyed()
    {
        bool back = false;
        for (const Sent& s : all()) {
            back = back || s.pins == kWithAmp || s.dx == kDxWithAmp;
            if (back && s.keyed) { return false; }
        }
        return true;
    }
    bool start(const QVector<Band>& bands = {Band::Band40m})
    {
        const QString refused = service()->start(bands);
        if (!refused.isEmpty()) { qWarning() << refused; }
        return refused.isEmpty();
    }
    bool go()
    {
        service()->go();
        return QTest::qWaitFor([this] { return model.isTune() && keyed(); }, 3000);
    }
    static quint16 rawFor(HPSDRModel radio, double watts)
    {
        quint16 raw = 0;
        while (raw < 4095 && scaleFwdPowerWatts(radio, raw) < watts) { ++raw; }
        return raw;
    }
};

} // namespace

class TstPaCalibrationAmpPins : public QObject {
    Q_OBJECT

private slots:
    void initTestCase()
    {
        AppSettings::setProfileOverride(QStringLiteral("pa-calibration-amp-pins-%1")
                                            .arg(QCoreApplication::applicationPid()));
        AppSettings::instance().clear();
    }
    void cleanupTestCase()
    {
        const QString path = AppSettings::instance().filePath();
        QFile::remove(path);
        QFile::remove(path + QStringLiteral(".bak"));
    }

    void everyWayItEnds_data()
    {
        QTest::addColumn<QString>("how");
        QTest::addColumn<bool>("p2");
        QTest::addColumn<bool>("keyed");
        QTest::addColumn<bool>("ampOn");
        for (const char* how : {"Stop", "Stop All TX", "MOX", "radio PTT", "2-Tone",
                                "device gone", "another device takes transmit"}) {
            for (const bool p2 : {false, true}) {
                for (const bool keyed : {true, false}) {
                    QTest::addRow("%s, Protocol %d, %s", how, p2 ? 2 : 1,
                                  keyed ? "keyed" : "at a prompt")
                        << QString::fromLatin1(how) << p2 << keyed << true;
                }
            }
        }
        for (const char* how : {"TUNE turned off", "high SWR", "finished"}) {
            for (const bool p2 : {false, true}) {
                QTest::addRow("%s, Protocol %d, keyed", how, p2 ? 2 : 1)
                    << QString::fromLatin1(how) << p2 << true << true;
            }
        }
        QTest::newRow("Stop, Protocol 1, AMP off before") << "Stop" << false << true << false;
        QTest::newRow("Stop, Protocol 2, AMP off before") << "Stop" << true << true << false;
    }
    void everyWayItEnds()
    {
        QFETCH(QString, how);
        QFETCH(bool, p2);
        QFETCH(bool, keyed);
        QFETCH(bool, ampOn);
        const bool finishes = how == QLatin1String("finished");
        // On a 10 W radio a band is one reading, so the run can finish here.
        const HPSDRModel pa = finishes ? HPSDRModel::ANAN10 : HPSDRModel::ANVELINAPRO3;
        Rig r(p2, ampOn, pa);
        const QString saved = Rig::savedAmp();
        QCOMPARE(saved, ampOn ? QStringLiteral("True") : QString());
        const int pinsAfter = ampOn ? kWithAmp : kPlain;
        const int dxAfter = ampOn ? kDxWithAmp : kDxPlain;

        // At the first prompt, before any key and on the same band.
        QVERIFY(r.start(finishes ? QVector<Band>{Band::Band20m} : QVector<Band>{Band::Band40m}));
        QTRY_COMPARE(r.pins(), kPlain);
        QTRY_COMPARE(r.dx(), kDxPlain);
        QVERIFY(!r.model.isTune());
        QVERIFY(!r.model.outputAmpOn());
        QTest::qWait(30);
        r.forget();
        if (keyed) {
            QVERIFY(r.go());
            QTest::qWait(60);
            QVERIFY(r.ampStayedOff());
        }
        QCOMPARE(Rig::savedAmp(), saved);

        if (how == QLatin1String("Stop")) {
            r.model.requestPaGainCalibrationStop();
        } else if (how == QLatin1String("Stop All TX")) {
            r.model.stopAllTx(QStringLiteral("Bench stop."));
        } else if (how == QLatin1String("MOX")) {
            r.model.moxController()->onMoxButton(true);
        } else if (how == QLatin1String("radio PTT")) {
            r.model.moxController()->onMicPttFromRadio(true);
        } else if (how == QLatin1String("2-Tone")) {
            r.model.setTwoTone(true);
        } else if (how == QLatin1String("device gone")) {
            r.service()->abandon(QStringLiteral("Stopped: the window closed."));
        } else if (how == QLatin1String("another device takes transmit")) {
            r.service()->stopFor(QStringLiteral("Stopped: iPad took the transmitter."));
        } else if (how == QLatin1String("TUNE turned off")) {
            r.model.setTune(false);
        } else {
            const quint16 forward = Rig::rawFor(pa, 10.0);
            const quint16 back = finishes ? 0 : forward;
            for (int i = 0; i < 100 && r.service()->isActive(); ++i) {
                r.model.handlePaTelemetryForTest(forward, back, 0, 0, 0, 0);
                QTest::qWait(20);
            }
        }
        QTRY_VERIFY(!r.service()->isActive());
        if (finishes) {
            QCOMPARE(r.service()->run().results().at(0).status,
                     PaGainCalibrationRun::BandStatus::Complete);
        }
        QTRY_COMPARE(r.pins(), pinsAfter);
        QTRY_COMPARE(r.dx(), dxAfter);
        QTRY_VERIFY(!r.model.ocMatrix().ampHeldOff());
        QVERIFY(!r.model.stationOnAirRefusal(nullptr));
        QVERIFY(!r.service()->holdsTuneSettings());
        QTest::qWait(100);
        QVERIFY(ampOn ? r.ampCameBackUnkeyed() : r.ampStayedOff());
        QCOMPARE(r.model.outputAmpOn(), ampOn);
        QCOMPARE(Rig::savedAmp(), saved);
        // AMP is the operator's again.
        if (how != QLatin1String("radio PTT") && how != QLatin1String("MOX")) {
            QTRY_COMPARE(r.model.outputAmpUnavailableReason(), QString());
        }
    }

    // Unkeyed between two steps, the pins do not come back for a moment.
    void betweenStepsTheyStayOff_data()
    {
        QTest::addColumn<bool>("p2");
        QTest::newRow("Protocol 1") << false;
        QTest::newRow("Protocol 2") << true;
    }
    void betweenStepsTheyStayOff()
    {
        QFETCH(bool, p2);
        Rig r(p2, true);
        PaGainCalibrationRun::Timings pause;
        pause.pollMs = 5;
        pause.capMs = 600000;
        pause.pauseMs = 600000;
        r.service()->setTimingsForTest(pause);
        QVERIFY(r.start());
        QTRY_COMPARE(r.pins(), kPlain);
        QTRY_COMPARE(r.dx(), kDxPlain);
        r.forget();
        QVERIFY(r.go());
        const quint16 raw = Rig::rawFor(HPSDRModel::ANVELINAPRO3, 10.0);
        for (int i = 0; i < 60 && r.model.isTune(); ++i) {
            r.model.handlePaTelemetryForTest(raw, 0, 0, 0, 0, 0);
            QTest::qWait(20);
        }
        QTRY_VERIFY(!r.model.isTune() && !r.keyed());
        QCOMPARE(r.service()->run().state(), State::StepsKeying);
        QTest::qWait(300);
        QVERIFY(r.ampStayedOff());
        // The Core reads its settings again after a remote page's change:
        // the choice comes back in, the hold stays.
        r.model.ocMatrixMutable().load();
        QTest::qWait(100);
        QVERIFY(r.ampStayedOff());
        QVERIFY(r.model.ocMatrix().ampOn());
    }

    // A press while the pins are held changes nothing and says why.
    void aPressChangesNothing()
    {
        for (const bool ampOn : {false, true}) {
            Rig r(true, ampOn);
            QSignalSpy changed(&r.model, &RadioModel::outputAmpChanged);
            QVERIFY(r.start());
            QVERIFY(!changed.isEmpty());   // the button grays, AMP on or off
            const QString words = QStringLiteral(
                "PA gain calibration keeps the amplifier pins off. AMP comes back when it ends.");
            QCOMPARE(r.model.requestOutputAmp(true), words);
            QCOMPARE(r.model.requestOutputAmp(false), words);
            QVERIFY(r.go());
            QCOMPARE(r.model.requestOutputAmp(true), words);
            QCOMPARE(r.model.ocMatrix().ampOn(), ampOn);
            r.model.requestPaGainCalibrationStop();
            QTRY_COMPARE(r.model.outputAmpUnavailableReason(), QString());
            QCOMPARE(r.model.outputAmpOn(), ampOn);
        }
    }

    // At a prompt no way of losing a tick turns an amp pin into an ordinary
    // one: the operator's change, a reset, and a table read again without it.
    void noTickIsLostWhileHeld_data() { betweenStepsTheyStayOff_data(); }
    void noTickIsLostWhileHeld()
    {
        QFETCH(bool, p2);
        Rig r(p2, true);
        QVERIFY(r.start());
        QTRY_COMPARE(r.pins(), kPlain);
        QTRY_COMPARE(r.dx(), kDxPlain);
        r.forget();
        OcMatrix& oc = r.model.ocMatrixMutable();
        for (const bool tx : {false, true}) {
            oc.setAmpPin(OcMatrix::PinGroup::Hf, 1, tx, false);
            oc.setAmpPin(OcMatrix::PinGroup::Hf, OcMatrix::kPinCount, tx, false);
            QVERIFY(oc.ampPin(OcMatrix::PinGroup::Hf, 1, tx));
            QVERIFY(oc.ampPin(OcMatrix::PinGroup::Hf, OcMatrix::kPinCount, tx));
        }
        oc.resetDefaults();
        QVERIFY(oc.ampPin(OcMatrix::PinGroup::Hf, 1, true));
        QVERIFY(oc.pinEnabled(Band::Band20m, 0, true));
        // Pin 2 and DX OUT 7, untied from the amplifier in the saved table.
        for (const char* key : {"rx/hf/pin2", "tx/hf/pin2", "rx/hf/out7", "tx/hf/out7"}) {
            AppSettings::instance().setValue(
                QStringLiteral("hardware/%1/oc/amp/%2").arg(kMac, QLatin1String(key)),
                QStringLiteral("False"));
        }
        oc.load();
        QTest::qWait(100);
        QVERIFY(r.ampStayedOff());
        QVERIFY(r.go());
        QTest::qWait(60);
        QVERIFY(r.ampStayedOff());
        // Over, the table as it was read counts.
        r.model.requestPaGainCalibrationStop();
        QTRY_COMPARE(r.pins(), kWithAmp);
        QVERIFY(r.ampCameBackUnkeyed());
        oc.setAmpPin(OcMatrix::PinGroup::Hf, 1, true, true);
        QVERIFY(oc.ampPin(OcMatrix::PinGroup::Hf, 1, true));
    }

    // Nor does the DX output choice, which would hand DX OUT 7 to a switch
    // that is on: refused, and a table read again without it waits.
    void theDxChoiceWaitsWhileHeld_data() { betweenStepsTheyStayOff_data(); }
    void theDxChoiceWaitsWhileHeld()
    {
        QFETCH(bool, p2);
        Rig r(p2, true);
        AnvelinaDxOutputs& dx = r.model.anvelinaDxOutputsMutable();
        dx.setMacAddress(kMac);
        dx.setAll(true);
        QVERIFY(r.start());
        QTRY_COMPARE(r.pins(), kPlain);
        QTRY_COMPARE(r.dx(), kDxPlain);
        r.forget();
        OcMatrix& oc = r.model.ocMatrixMutable();
        oc.setDxFollowsBand(false);
        QVERIFY(oc.dxFollowsBand());
        const QString key = QStringLiteral("hardware/%1/oc/dx/followBand").arg(kMac);
        QCOMPARE(AppSettings::instance().value(key).toString(), QStringLiteral("True"));
        AppSettings::instance().setValue(key, QStringLiteral("False"));
        oc.load();
        QTest::qWait(100);
        QVERIFY(r.ampStayedOff());
        QVERIFY(r.go());
        QTest::qWait(60);
        QVERIFY(r.ampStayedOff());
        // Over, the table as it was read counts.
        r.model.requestPaGainCalibrationStop();
        QTRY_VERIFY(!oc.dxFollowsBand());
        QTRY_COMPARE(r.dx(), int(kDxWireMask));
        oc.setDxFollowsBand(true);
        QVERIFY(oc.dxFollowsBand());
    }

    // Switched by hand, no output comes on while the pins are held.
    void noDxOutputComesOnByHandWhileHeld_data() { betweenStepsTheyStayOff_data(); }
    void noDxOutputComesOnByHandWhileHeld()
    {
        QFETCH(bool, p2);
        Rig r(p2, true);
        AnvelinaDxOutputs& dx = r.model.anvelinaDxOutputsMutable();
        dx.setMacAddress(kMac);
        dx.setOutputOn(8, true);
        r.model.ocMatrixMutable().setDxFollowsBand(false);
        QTRY_COMPARE(r.dx(), kDxPlain);
        QVERIFY(r.start());
        QTRY_COMPARE(r.pins(), kPlain);
        r.forget();
        dx.setOutputOn(7, true);
        QVERIFY(!dx.outputOn(7));
        dx.setAll(true);
        QVERIFY(!dx.outputOn(7));
        dx.setOutputOn(8, false);
        QVERIFY(dx.outputOn(8));
        dx.setLabel(7, QStringLiteral("Linear"));   // a name switches nothing
        QCOMPARE(dx.label(7), QStringLiteral("Linear"));
        AppSettings::instance().setValue(
            QStringLiteral("hardware/%1/oc/dx/out7/enabled").arg(kMac), QStringLiteral("True"));
        dx.load();
        QTest::qWait(100);
        QVERIFY(r.ampStayedOff());
        QVERIFY(r.go());
        QTest::qWait(60);
        QVERIFY(r.ampStayedOff());
        r.model.requestPaGainCalibrationStop();
        QTRY_COMPARE(r.dx(), kDxWithAmp);
        QVERIFY(r.ampCameBackUnkeyed());
        dx.setOutputOn(7, false);
        QTRY_COMPARE(r.dx(), kDxPlain);
    }

    // One with an amp tick, on any band, receive or transmit, that is already
    // on goes off for the hold, through tables read again and a lost link,
    // and is back when it ends. One without a tick stays on, and the saved
    // choices do not change.
    void aTickedDxOutputOnByHandGoesOff_data()
    {
        QTest::addColumn<bool>("p2");
        QTest::addColumn<bool>("shortwaveReceiveTick");
        for (const bool p2 : {false, true}) {
            for (const bool shortwave : {false, true}) {
                QTest::addRow("Protocol %d, %s tick", p2 ? 2 : 1,
                              shortwave ? "shortwave receive" : "ham band") << p2 << shortwave;
            }
        }
    }
    void aTickedDxOutputOnByHandGoesOff()
    {
        QFETCH(bool, p2);
        QFETCH(bool, shortwaveReceiveTick);
        Rig r(p2, true);
        OcMatrix& oc = r.model.ocMatrixMutable();
        if (shortwaveReceiveTick) {
            for (const bool tx : {false, true}) {
                oc.setAmpPin(OcMatrix::PinGroup::Hf, OcMatrix::kPinCount, tx, false);
            }
            oc.setAmpPin(OcMatrix::PinGroup::Swl, OcMatrix::kPinCount, false, true);
        }
        AnvelinaDxOutputs& dx = r.model.anvelinaDxOutputsMutable();
        dx.setMacAddress(kMac);
        dx.setOutputOn(7, true);
        dx.setOutputOn(8, true);
        oc.setDxFollowsBand(false);
        QTRY_COMPARE(r.dx(), kDxWithAmp);
        QVERIFY(r.start());
        QTRY_COMPARE(r.dx(), kDxPlain);
        QTRY_COMPARE(r.pins(), kPlain);
        QVERIFY(dx.outputOn(7));
        r.forget();
        oc.load();
        dx.load();
        QTest::qWait(100);
        QVERIFY(r.ampStayedOff());
        QVERIFY(r.go());
        QTest::qWait(60);
        QVERIFY(r.ampStayedOff());
        // The link drops keyed. The radio is reached again: its tables are
        // read, and the new connection starts from wireByte().
        r.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        QTRY_VERIFY(!r.service()->isActive() && !r.service()->holdsTuneSettings());
        QTRY_VERIFY(!r.model.stationOnAirRefusal(nullptr));
        r.model.injectConnectionForTest(nullptr);
        oc.load();
        QCOMPARE(int(dx.wireByte()), kDxPlain);
        dx.load();
        QCOMPARE(int(dx.wireByte()), kDxPlain);
        r.model.injectConnectionForTest(r.conn.get());
        QTest::qWait(200);
        QVERIFY(oc.ampHeldOff());
        QVERIFY(r.ampStayedOff());
        r.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        QTRY_COMPARE(r.dx(), kDxWithAmp);
        QVERIFY(r.ampCameBackUnkeyed());
        QVERIFY(dx.outputOn(7) && dx.outputOn(8) && !oc.dxFollowsBand());
        QCOMPARE(AppSettings::instance().value(
                     QStringLiteral("hardware/%1/oc/dx/out7/enabled").arg(kMac)).toString(),
                 QStringLiteral("True"));
    }

    // A tick that first arrives with a table read during the hold counts.
    void aTickReadDuringTheHoldSwitchesItOff_data() { betweenStepsTheyStayOff_data(); }
    void aTickReadDuringTheHoldSwitchesItOff()
    {
        QFETCH(bool, p2);
        Rig r(p2, true);
        AnvelinaDxOutputs& dx = r.model.anvelinaDxOutputsMutable();
        dx.setMacAddress(kMac);
        dx.setOutputOn(8, true);
        OcMatrix& oc = r.model.ocMatrixMutable();
        oc.setDxFollowsBand(false);
        QTRY_COMPARE(r.dx(), kDxPlain);
        QVERIFY(r.start());
        QTRY_COMPARE(r.pins(), kPlain);
        OcMatrix saved;
        saved.setMacAddress(kMac);
        saved.load();
        saved.setAmpPin(OcMatrix::PinGroup::Hf, OcMatrix::kPinCount + 1, true, true);
        oc.load();
        QCOMPARE(int(dx.wireByte()), 0);
        QTRY_COMPARE(r.dx(), 0);
        r.model.requestPaGainCalibrationStop();
        QTRY_COMPARE(r.dx(), kDxPlain);
    }

    // TUNE takes longer to end than the calibration waits before it puts the
    // radio back: the pins wait for TUNE all the same. That wait is 100
    // steps of 20 ms, 2 s on an idle machine and longer on a busy one, so
    // TUNE takes four times as long here.
    void aRadioSlowToUnkeyKeepsThemOff()
    {
        Rig r(true, true);
        r.model.setTuneOffSettleMsForTest(8000);
        QVERIFY(r.start());
        QTRY_COMPARE(r.pins(), kPlain);
        r.forget();
        QVERIFY(r.go());
        r.model.requestPaGainCalibrationStop();
        QTRY_VERIFY_WITH_TIMEOUT(!r.service()->holdsTuneSettings(), 8000);
        QVERIFY(r.model.isTune());
        QVERIFY(r.model.ocMatrix().ampHeldOff());
        while (r.model.isTune()) {
            QVERIFY(r.ampStayedOff());
            QTest::qWait(10);
        }
        QTRY_VERIFY(!r.model.ocMatrix().ampHeldOff());
        QTRY_COMPARE(r.pins(), kWithAmp);
        QVERIFY(r.ampCameBackUnkeyed());
    }

    // The link drops with the carrier on. Nobody can tell whether the radio
    // still transmits, so the pins wait until it answers again.
    void aLostLinkKeepsThemOff_data() { betweenStepsTheyStayOff_data(); }
    void aLostLinkKeepsThemOff()
    {
        QFETCH(bool, p2);
        Rig r(p2, true);
        QVERIFY(r.start());
        QTRY_COMPARE(r.pins(), kPlain);
        QTRY_COMPARE(r.dx(), kDxPlain);
        r.forget();
        QVERIFY(r.go());
        r.model.onConnectionStateChangedForTest(ConnectionState::LinkLost);
        QTRY_VERIFY(!r.service()->isActive() && !r.service()->holdsTuneSettings());
        QTRY_VERIFY(!r.model.stationOnAirRefusal(nullptr));
        QTest::qWait(300);
        QVERIFY(r.model.ocMatrix().ampHeldOff());
        QVERIFY(r.ampStayedOff());
        QCOMPARE(Rig::savedAmp(), QStringLiteral("True"));
        // A new connection is made to reach it: still held until it answers.
        r.model.injectConnectionForTest(nullptr);
        QTest::qWait(200);
        QVERIFY(r.model.ocMatrix().ampHeldOff());
        r.model.injectConnectionForTest(r.conn.get());
        QTest::qWait(200);
        QVERIFY(r.model.ocMatrix().ampHeldOff());
        QVERIFY(r.ampStayedOff());
        r.model.onConnectionStateChangedForTest(ConnectionState::Connected);
        QTRY_COMPARE(r.pins(), kWithAmp);
        QVERIFY(r.ampCameBackUnkeyed());
    }

    // The operator disconnects, or the program closes, with the carrier on:
    // nothing sent before the end carries an amp pin. The next connection
    // starts with the operator's choice.
    void disconnectingKeepsThemOffToTheEnd_data()
    {
        QTest::addColumn<bool>("p2");
        QTest::addColumn<bool>("closing");
        for (const bool p2 : {false, true}) {
            for (const bool closing : {false, true}) {
                QTest::addRow("Protocol %d, %s", p2 ? 2 : 1, closing ? "closing" : "disconnect")
                    << p2 << closing;
            }
        }
    }
    void disconnectingKeepsThemOffToTheEnd()
    {
        QFETCH(bool, p2);
        QFETCH(bool, closing);
        Rig r(p2, true);
        QVERIFY(r.start());
        QTRY_COMPARE(r.pins(), kPlain);
        QTRY_COMPARE(r.dx(), kDxPlain);
        r.forget();
        QVERIFY(r.go());
        if (closing) {
            r.model.closePaGainCalibrationForTest();
            QVERIFY(r.model.ocMatrix().ampHeldOff());
            while (r.model.stationOnAirRefusal(nullptr)) {
                QVERIFY(r.ampStayedOff());
                QTest::qWait(5);
            }
            QTRY_COMPARE(r.pins(), kWithAmp);
            QVERIFY(r.ampCameBackUnkeyed());
        } else {
            r.model.disconnectFromRadio();
            // Held until the disconnect is through; the packets up to there
            // are all off.
            QVERIFY(r.model.ocMatrix().ampHeldOff());
            QVERIFY(r.ampStayedOff());
            QTRY_VERIFY(!r.model.ocMatrix().ampHeldOff());
        }
        QCOMPARE(Rig::savedAmp(), QStringLiteral("True"));
        QVERIFY(r.model.ocMatrix().ampOn());
    }

    // The connection's own thread is busy, so the unkey is still waiting
    // there. The pins wait behind it.
    void aBusyConnectionUnkeysFirst()
    {
        AppSettings::instance().clear();
        QThread thread;
        auto* const conn = new NereusSDR::Test::QuietRadioConnection;
        conn->moveToThread(&thread);
        thread.start();
        {
            RadioModel model;
            model.setHpsdrModelForTest(HPSDRModel::ANVELINAPRO3);
            model.injectConnectionForTest(conn);
            model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
            model.moxController()->setMoxCheck({});
            model.setTuneOffSettleMsForTest(0);
            model.addSlice();
            model.activeSlice()->setFrequency(14'200'000.0);
            model.activeSlice()->setDspMode(DSPMode::USB);
            model.setLastBandForTest(Band::Band20m);
            model.paProfileManager()->setMacAddress(kMac);
            model.paProfileManager()->load(HPSDRModel::ANVELINAPRO3);
            const OcMatrix& oc = model.ocMatrix();
            QCOMPARE(model.paGainCalibrationService()->start({Band::Band40m}), QString());
            QVERIFY(oc.ampHeldOff());
            model.requestPaGainCalibrationGo();
            QVERIFY(model.isTune());
            QSemaphore busy;
            QMetaObject::invokeMethod(conn, [&busy]() { busy.acquire(); }, Qt::QueuedConnection);
            model.requestPaGainCalibrationStop();
            QTRY_VERIFY(!model.stationOnAirRefusal(nullptr)
                        && !model.paGainCalibrationService()->holdsTuneSettings());
            QTest::qWait(200);
            QVERIFY(oc.ampHeldOff());
            busy.release();
            QTRY_VERIFY(!oc.ampHeldOff());
            model.injectConnectionForTest(nullptr);
        }
        conn->deleteLater();
        thread.quit();
        QVERIFY(thread.wait(5000));
    }
};

QTEST_MAIN(TstPaCalibrationAmpPins)
#include "tst_pa_calibration_amp_pins.moc"
