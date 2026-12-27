// no-port-check: NereusSDR-original.
#pragma once
// =================================================================
// tests/TransmitStation.h  (NereusSDR)
// =================================================================
//
// One transmit slice on 20 m on an ANAN-G2 model whose connection logs what
// would have gone to the radio, in order. For the tests of what a band
// change, a band edge and a closed transmit slice do to a key.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-27: original implementation for NereusSDR by J.J. Boyd (KG4VCF),
//               AI-assisted via Anthropic Claude Code.
// =================================================================

#include <QCoreApplication>
#include <QTest>

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include "core/AppSettings.h"
#include "core/codec/CwWireState.h"
#include "core/MoxController.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/RadioConnection.h"
#include "core/TxChannel.h"
#include "models/Band.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"

namespace NereusSDR::TransmitStationTest {

inline constexpr int k20mWatts = 80;
inline constexpr int k10mWatts = 20;
inline constexpr double k20mHz = 14050000.0;
inline constexpr double k10mHz = 28400000.0;
// How long a release takes in a test that acts during it.
inline constexpr int kReleaseMs = 150;

inline void pump()
{
    for (int i = 0; i < 6; ++i) {
        QCoreApplication::processEvents();
    }
}

// What reached the radio, in order.
class LogConnection : public RadioConnection {
public:
    QStringList log;
    QList<int> drives;

    LogConnection() { setState(ConnectionState::Connected); }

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
    void setCwWireState(const CwWireState& s) override
    {
        log << QStringLiteral("keyer %1").arg(int(s.enable));
        RadioConnection::setCwWireState(s);
    }
};

// The transmit chain needs a channel to push to; this one touches no DSP.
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

// The drive byte for `watts` at `gainDb` (Thetis console.cs:46799-46815 and
// NetworkIO.cs:199-212, v2.10.3.15).
inline int driveByte(int watts, double gainDb)
{
    const double dbm = 10.0 * std::log10(watts * 1000.0) - gainDb;
    const double volts = std::sqrt(std::pow(10.0, dbm * 0.1) * 0.05);
    return int(255.0 * std::min(volts / 0.8 * 1.02, 1.0));
}

struct Station {
    LogConnection connection;
    RadioModel model;
    SliceModel* slice{nullptr};

    Station()
    {
        const QString mac = QStringLiteral("00:1c:c0:a2:22:5e");
        model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        RadioInfo info;
        info.macAddress = mac;
        info.boardType = HPSDRHW::Saturn;
        info.protocol = ProtocolVersion::Protocol2;
        info.firmwareVersion = 27;
        model.setLastRadioInfoForTest(info);
        model.injectConnectionForTest(&connection);
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
        model.setTuneOffSettleMsForTest(0);
        model.paProfileManager()->setMacAddress(mac);
        model.paProfileManager()->load(HPSDRModel::ANAN_G2);
        slice = model.sliceById(model.addSlice(QStringLiteral("pan-0")));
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
        model.moxController()->setTimerIntervals(0, 0, 0, 0, 0, 0);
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

    // MOX as the operator presses it, through the real transmit check.
    bool key()
    {
        connection.log.removeAll(QStringLiteral("mox 1"));
        model.setMoxFromButton(true);
        return QTest::qWaitFor([this] {
            return model.moxController()->state() == MoxState::Tx && at(QStringLiteral("mox 1")) >= 0;
        });
    }
    bool unkey()
    {
        connection.log.removeAll(QStringLiteral("mox 0"));
        model.setMoxFromButton(false);
        return QTest::qWaitFor([this] {
            return model.moxController()->state() == MoxState::Rx && at(QStringLiteral("mox 0")) >= 0;
        });
    }
    // Different powers on 20 m and 10 m, so a drive tells whose it is.
    void setPowers()
    {
        model.transmitModel().setPower(k20mWatts);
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
        connection.log.removeAll(QStringLiteral("mox 0"));
        model.setMoxFromButton(false);
        return QTest::qWaitFor([this] {
            return model.moxController()->state() == MoxState::TxToRxFlush
                && at(QStringLiteral("mox 0")) >= 0;
        }) && model.isTransmitting() && !model.moxController()->isMox();
    }
    // RF down, and what follows it sent.
    bool settled()
    {
        const bool done = QTest::qWaitFor([this] { return !model.isTransmitting(); });
        pump();
        return done;
    }
    int at(const QString& entry) const { return int(connection.log.indexOf(entry)); }
    bool keyerOn() const { return connection.cwWireState().enable; }
    QString sent() const { return connection.log.join(QStringLiteral(", ")); }
};

} // namespace NereusSDR::TransmitStationTest
