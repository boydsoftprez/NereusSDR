// =================================================================
// tests/tst_transverter_frequency.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original test. A slice on a transverter reads the
// frequency on the air; the receivers and the radio read the IF.
//
// Modification history (NereusSDR):
//   2026-12-23 - Transverters (VHF0-VHF13): typed kHz and Hz, and the rounded
//                IF. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): the move onto one waits for the
//                release to end. J.J. Boyd (KG4VCF), AI-assisted via Claude
//                Code.
//   2026-12-22 - Transverters (VHF0-VHF13): a slice transmits on one, and
//                tunes within it on the air. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): the receive input, transmit
//                antenna and filters of the IF band. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
//   2026-12-22 - Transverters (VHF0-VHF13): created. J.J. Boyd (KG4VCF),
//                AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QSignalSpy>

#include "core/AppSettings.h"
#include "core/BoardCapabilities.h"
#include "core/MoxController.h"
#include "core/RadioConnection.h"
#include "core/ReceiverManager.h"
#include "core/RxJack.h"
#include "core/UnbuiltFeatureList.h"
#include "core/codec/P2CodecSaturn.h"
#include "gui/instruments/FrequencyInstrument.h"
#include "gui/widgets/VfoWidget.h"
#include "models/Band.h"
#include "models/NotchModel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransverterTable.h"

using namespace NereusSDR;

namespace {

const QString kMac = QStringLiteral("00:1c:c0:a2:22:5e");
constexpr int k144H = 0;
constexpr int k144V = 1;
constexpr int k1296 = 2;

Transverter transverter(const QString& name, double begin, double end, double lo,
                        RxJack input = RxJack::SameAsIfBand)
{
    Transverter t;
    t.used = true;
    t.enabled = true;
    t.name = name;
    t.beginMhz = begin;
    t.endMhz = end;
    t.loMhz = lo;
    t.input = input;
    return t;
}

// What the radio is told to tune, and its antennas and receive filters.
class FakeConnection : public RadioConnection {
public:
    QList<quint64> receiverHz;
    QList<AntennaRouting> antennas;
    QList<AlexRxBpf> filters;

    FakeConnection() { setState(ConnectionState::Connected); }
    void init() override {}
    void connectToRadio(const RadioInfo&) override {}
    void disconnect() override {}
    void setReceiverFrequency(int, quint64 hz) override { receiverHz.append(hz); }
    void setTxFrequency(quint64) override {}
    void setActiveReceiverCount(int) override {}
    void setSampleRate(int) override {}
    void setAttenuator(int) override {}
    void setPreamp(bool) override {}
    void setTxDrive(int) override {}
    void sendTxIq(const float*, int) override {}
    void setWatchdogEnabled(bool) override {}
    void setAntennaRouting(AntennaRouting routing) override { antennas.append(routing); }
    void setAlexRxBpf(AlexRxBpf bpf) override { filters.append(bpf); }
    void setMox(bool) override {}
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

// A G2 with 144H and 144V on 10 m and 1296 on 2 m, and one slice.
struct Station {
    RadioModel model;
    FakeConnection connection;
    SliceModel* slice{nullptr};

    explicit Station(double startHz = 14200000.0)
    {
        static P2CodecSaturn codec;
        model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        model.configureStreamPool(/*userDdcCount*/ 5, /*maxSlices*/ 5, 192000);
        model.receiverManager()->setP2Codec(&codec);
        model.loadTransverterTable(kMac);
        // No radio receives 2 m yet; 1296 needs one that does.
        BoardCapabilities caps = model.boardCapabilities();
        caps.receives2m = true;
        TransverterTable& table = model.transverterTable();
        table.setBoardCapabilities(caps);
        const bool set = table.setSlot(k144H, transverter(QStringLiteral("144H"), 144, 146, 116))
            && table.setSlot(k144V, transverter(QStringLiteral("144V"), 144, 146, 116,
                                                RxJack::Ant2))
            && table.setSlot(k1296, transverter(QStringLiteral("1296"), 1296, 1298, 1152));
        slice = set ? model.sliceById(model.addSlice(QStringLiteral("pan-0"))) : nullptr;
        if (slice != nullptr) {
            slice->setFrequency(startHz);
        }
        QObject::connect(model.receiverManager(), &ReceiverManager::hardwareFrequencyChanged,
                         &connection, [this](int receiver, quint64 hz) {
            connection.setReceiverFrequency(receiver, hz);
        });
        model.enableBandTrackingForTest();
    }

    quint64 tunedHz()
    {
        return model.receiverManager()->receiverConfig(slice->streamIndex()).frequencyHz;
    }
    AlexController& alex() { return model.alexControllerMutable(); }
    void setInput(int slot, RxJack input)
    {
        Transverter edited = model.transverterTable().slot(slot);
        edited.input = input;
        QVERIFY(model.transverterTable().setSlot(slot, edited));
    }
    SliceModel* add(const QString& pan)
    {
        return model.sliceById(model.addSlice(pan));
    }
};

// The radio hears its antennas and filters while this lives.
struct Wired {
    Station& station;
    explicit Wired(Station& s) : station(s)
    {
        station.model.injectConnectionForTest(&station.connection);
    }
    ~Wired() { station.model.injectConnectionForTest(nullptr); }
    const AntennaRouting& antenna() const { return station.connection.antennas.last(); }
};

} // namespace

class TestTransverterFrequency : public QObject {
    Q_OBJECT

private slots:
    void instrumentShowsFullTransverterFrequency()
    {
        FrequencyInstrument instrument;
        instrument.setFrequency(99999999);
        QCOMPARE(instrument.groupedText(), QStringLiteral("99.999.999"));
        instrument.setFrequency(100000000);
        QCOMPARE(instrument.groupedText(), QStringLiteral("100.000.000"));
        instrument.setFrequency(144100500);
        QCOMPARE(instrument.groupedText(), QStringLiteral("144.100.500"));
        instrument.setFrequency(1296200000);
        QCOMPARE(instrument.groupedText(), QStringLiteral("1296.200.000"));
        instrument.setFrequency(3892000);
        QCOMPARE(instrument.groupedText(), QStringLiteral("3.892.000"));
    }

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

    // ── Tuning ───────────────────────────────────────────────────────────

    void typing_a_covered_frequency_selects_the_lowest_transverter()
    {
        Station s;
        QVERIFY(s.slice);
        QSignalSpy slot(s.slice, &SliceModel::transverterSlotChanged);
        QSignalSpy band(s.slice, &SliceModel::bandChanged);
        s.connection.receiverHz.clear();

        s.slice->setFrequency(144120000.0);

        QCOMPARE(s.slice->frequency(), 144120000.0);
        QCOMPARE(s.slice->transverterSlot(), k144H);
        QCOMPARE(s.slice->band(), Band::VHF0);
        QCOMPARE(slot.size(), 1);
        QCOMPARE(band.size(), 1);
        QCOMPARE(s.tunedHz(), quint64(28120000));
        QVERIFY(!s.connection.receiverHz.isEmpty());
        for (const quint64 hz : std::as_const(s.connection.receiverHz)) {
            QVERIFY2(hz < 61440000, qPrintable(QString::number(hz)));
        }
        QCOMPARE(s.model.ifHzForSlice(*s.slice, 144120000.0), 28120000.0);
        QCOMPARE(s.model.skyHzForSlice(*s.slice, 28120000.0), 144120000.0);

        // The frequency and the band are never seen one without the other.
        s.slice->setFrequency(14200000.0);
        QObject::connect(s.slice, &SliceModel::frequencyChanged, s.slice, [&s](double) {
            QCOMPARE(s.slice->band(), Band::VHF0);
        }, Qt::SingleShotConnection);
        s.slice->setFrequency(144200000.0);
    }

    void a_slice_stays_on_the_transverter_it_is_on()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.onBandButtonClicked(s.slice, Band::VHF1);
        QCOMPARE(s.slice->transverterSlot(), k144V);
        s.slice->setFrequency(145000000.0);
        QCOMPARE(s.slice->transverterSlot(), k144V);
        QCOMPARE(s.slice->frequency(), 145000000.0);
        s.slice->setTransverterSlot(k144H);
        QCOMPARE(s.slice->band(), Band::VHF0);
        QCOMPARE(s.slice->frequency(), 145000000.0);
        s.slice->setFrequency(14200000.0);
        QCOMPARE(s.slice->transverterSlot(), -1);
        QCOMPARE(s.slice->band(), Band::Band20m);
        QCOMPARE(s.tunedHz(), quint64(14200000));
    }

    void two_meters_by_name_stays_on_two_meters()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.onBandButtonClicked(s.slice, Band::Band2m);
        QCOMPARE(s.slice->band(), Band::Band2m);
        s.slice->setFrequency(144100000.0);
        s.slice->setFrequency(144200000.0);
        QCOMPARE(s.slice->band(), Band::Band2m);
        QCOMPARE(s.slice->transverterSlot(), -1);

        // Back to 2 m by name, from elsewhere and from a transverter.
        s.model.onBandButtonClicked(s.slice, Band::Band20m);
        QCOMPARE(s.slice->band(), Band::Band20m);
        s.model.onBandButtonClicked(s.slice, Band::Band2m);
        QCOMPARE(s.slice->band(), Band::Band2m);
        QCOMPARE(s.slice->frequency(), 144200000.0);
        s.slice->setTransverterSlot(k144V);
        QCOMPARE(s.slice->band(), Band::VHF1);
        s.model.onBandButtonClicked(s.slice, Band::Band2m);
        QCOMPARE(s.slice->band(), Band::Band2m);
    }

    void above_the_range_needs_a_transverter()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setFrequency(150000000.0);
        QCOMPARE(s.slice->frequency(), 14200000.0);
        QCOMPARE(s.slice->band(), Band::Band20m);
        QCOMPARE(s.slice->maxReceiveFrequencyHz(), SliceModel::kMaxReceiveFrequencyHz);
        QCOMPARE(s.slice->limitReceiveFrequencyHz(150000000.0, 100000.0),
                 SliceModel::kMaxReceiveFrequencyHz);
        // A control that stops at the ends reaches a covered frequency.
        QCOMPARE(s.slice->limitReceiveFrequencyHz(144120000.0, 100000.0), 144120000.0);
        s.slice->setFrequency(144120000.0);
        QCOMPARE(s.slice->maxReceiveFrequencyHz(), 146000000.0);
        QCOMPARE(s.slice->limitReceiveFrequencyHz(150000000.0, 100000.0), 146000000.0);
    }

    void a_locked_slice_does_not_take_a_transverter()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setLocked(true);
        s.slice->setFrequency(144120000.0);
        QCOMPARE(s.slice->band(), Band::Band20m);
        QCOMPARE(s.slice->frequency(), 14200000.0);
    }

    void a_plain_number_in_megahertz_reaches_a_transverter()
    {
        const auto admits = [](double hz) { return hz == 144000000.0; };
        const QString text = QStringLiteral("144");
        QCOMPARE(VfoWidget::parseUserFrequency(text, admits), 144000000.0);
        QCOMPARE(FrequencyInstrument::parseUserFrequency(text, admits), 144000000.0);
        QCOMPARE(VfoWidget::parseUserFrequency(QStringLiteral("7230"), admits), 7230000.0);
        QCOMPARE(VfoWidget::parseUserFrequency(QStringLiteral("145"), admits),
                 VfoWidget::parseUserFrequency(QStringLiteral("145")));
    }

    void a_plain_number_in_kilohertz_or_hertz_reaches_a_transverter()
    {
        // 144H: 144 to 146 MHz.
        const auto admits = [](double hz) { return hz >= 144.0e6 && hz <= 146.0e6; };
        for (const auto& [text, hz] : {std::pair{QStringLiteral("144200"), 144200000.0},
                                       std::pair{QStringLiteral("144200000"), 144200000.0},
                                       std::pair{QStringLiteral("145"), 145000000.0},
                                       // The radio's own bands read as ever.
                                       std::pair{QStringLiteral("14200"), 14200000.0},
                                       std::pair{QStringLiteral("14200000"), 14200000.0},
                                       std::pair{QStringLiteral("14"), 14000000.0},
                                       std::pair{QStringLiteral("150200"), 150200.0}}) {
            QCOMPARE(VfoWidget::parseUserFrequency(text, admits), hz);
            QCOMPARE(FrequencyInstrument::parseUserFrequency(text, admits), hz);
        }
        // No transverter: as before.
        QCOMPARE(VfoWidget::parseUserFrequency(QStringLiteral("144200")), 144200.0);
        QCOMPARE(FrequencyInstrument::parseUserFrequency(QStringLiteral("144200")), 144200.0);
    }

    void the_first_visit_opens_mid_range_in_usb_and_the_next_where_it_was()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setDspMode(DSPMode::LSB);
        s.model.onBandButtonClicked(s.slice, Band::VHF0);
        QCOMPARE(s.slice->frequency(), 145000000.0);
        QCOMPARE(s.slice->dspMode(), DSPMode::USB);
        QCOMPARE(s.slice->band(), Band::VHF0);

        s.slice->setFrequency(144300000.0);
        s.model.onBandButtonClicked(s.slice, Band::Band20m);
        QCOMPARE(s.slice->band(), Band::Band20m);
        s.model.onBandButtonClicked(s.slice, Band::VHF0);
        QCOMPARE(s.slice->frequency(), 144300000.0);
        QCOMPARE(s.slice->band(), Band::VHF0);
    }

    void a_band_button_for_a_transverter_that_is_off_says_so()
    {
        Station s;
        QVERIFY(s.slice);
        Transverter off = s.model.transverterTable().slot(k144H);
        off.enabled = false;
        QVERIFY(s.model.transverterTable().setSlot(k144H, off));
        QSignalSpy ignored(&s.model, &RadioModel::bandClickIgnored);
        s.model.onBandButtonClicked(s.slice, Band::VHF0);
        s.model.onBandButtonClicked(s.slice, Band::VHF5);
        QCOMPARE(ignored.size(), 2);
        QVERIFY(ignored.at(0).at(1).toString().contains(QStringLiteral("144H")));
        QCOMPARE(s.slice->frequency(), 14200000.0);
    }

    // ── Receivers ────────────────────────────────────────────────────────

    void a_receiver_on_a_transverter_reads_the_frequency_on_the_air()
    {
        Station s;
        QVERIFY(s.slice);
        QSignalSpy centre(&s.model, &RadioModel::streamCentreChanged);
        s.slice->setFrequency(144120000.0);
        const int stream = s.slice->streamIndex();
        QCOMPARE(s.model.streamTransverterSlot(stream), k144H);
        // The panadapter's axis and the recorder both read these.
        QCOMPARE(s.model.streamCentreHz(stream), 144120000.0);
        QVERIFY(!centre.isEmpty());
        QCOMPARE(centre.last().at(0).toInt(), stream);
        QCOMPARE(centre.last().at(1).toDouble(), 144120000.0);
        QCOMPARE(s.model.streamCentreHz(stream), double(s.tunedHz()) + 116.0e6);
        QCOMPARE(s.slice->shiftOffsetHz(), 0.0);

        // A panadapter is asked for in the same terms.
        QVERIFY(s.model.requestStreamCentre(s.slice->sliceIndex(), 144150000.0));
        QCOMPARE(s.tunedHz(), quint64(28150000));
        QCOMPARE(s.model.streamCentreHz(stream), 144150000.0);
        QCOMPARE(s.slice->shiftOffsetHz(), -30000.0);
        QCOMPARE(s.slice->frequency(), 144120000.0);
    }

    void two_transverters_at_one_frequency_are_two_receivers()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setFrequency(144120000.0);
        SliceModel* other = s.add(QStringLiteral("pan-0"));
        QVERIFY(other);
        QCOMPARE(other->streamIndex(), s.slice->streamIndex());
        other->setTransverterSlot(k144V);
        QCOMPARE(other->frequency(), 144120000.0);
        QCOMPARE(other->transverterSlot(), k144V);
        QVERIFY(other->streamIndex() >= 0);
        QVERIFY(other->streamIndex() != s.slice->streamIndex());
        const int keyH = s.model.inputKeyForSlice(*s.slice);
        const int keyV = s.model.inputKeyForSlice(*other);
        QCOMPARE(keyH % 100, k144H + 1);
        QCOMPARE(keyV % 100, k144V + 1);
        QVERIFY(keyH / 100 != keyV / 100);  // 144V is on its own jack
        QCOMPARE(other->rxJack(), RxJack::Ant2);
    }

    void ten_meters_and_a_transverter_on_it_are_two_receivers()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setFrequency(28120000.0);
        SliceModel* other = s.add(QStringLiteral("pan-0"));
        QVERIFY(other);
        other->setFrequency(144120000.0);
        QCOMPARE(other->transverterSlot(), k144H);
        QVERIFY(other->streamIndex() != s.slice->streamIndex());
        QCOMPARE(s.model.streamCentreHz(s.slice->streamIndex()), 28120000.0);
        QCOMPARE(s.model.streamCentreHz(other->streamIndex()), 144120000.0);
    }

    void rit_moves_what_is_heard_at_the_if()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setFrequency(144120000.0);
        s.slice->setRitHz(500);
        s.slice->setRitEnabled(true);
        // RIT is a shift in the receiver, so the radio itself stays put.
        QCOMPARE(s.tunedHz(), quint64(28120000));
        const double heardHz = s.slice->demodulatedRxFrequency();
        QCOMPARE(heardHz, 144120500.0);
        QCOMPARE(s.model.ifHzForSlice(*s.slice, heardHz), 28120500.0);
        QCOMPARE(heardHz - s.model.streamCentreHz(s.slice->streamIndex()), 500.0);
        QCOMPARE(s.slice->frequency(), 144120000.0);
    }

    // ── A transverter that goes away ─────────────────────────────────────

    void turning_one_off_leaves_the_slice_on_its_if()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.alexControllerMutable().setRxAnt(Band::Band10m, 3);
        s.slice->setFrequency(144120000.0);
        s.slice->setLocked(true);
        Transverter off = s.model.transverterTable().slot(k144H);
        off.enabled = false;
        QVERIFY(s.model.transverterTable().setSlot(k144H, off));
        // 144V still covers it, but a slice goes to its own IF, not there.
        QCOMPARE(s.slice->frequency(), 28120000.0);
        QCOMPARE(s.slice->band(), Band::Band10m);
        QCOMPARE(s.slice->transverterSlot(), -1);
        QCOMPARE(s.slice->rxJack(), RxJack::Ant3);
        QCOMPARE(s.tunedHz(), quint64(28120000));
        QCOMPARE(s.model.streamCentreHz(s.slice->streamIndex()), 28120000.0);
    }

    void removing_one_leaves_nothing_of_it_behind()
    {
        Station s;
        QVERIFY(s.slice);
        s.model.onBandButtonClicked(s.slice, Band::VHF0);
        s.slice->setFrequency(144120000.0);
        s.slice->saveToSettings(Band::VHF0);
        QVERIFY(s.slice->hasSettingsFor(Band::VHF0));
        s.model.transverterTable().removeSlot(k144H);
        QCOMPARE(s.slice->frequency(), 28120000.0);
        QCOMPARE(s.slice->band(), Band::Band10m);
        s.model.flushPendingSettingsSave();
        const QStringList left = AppSettings::instance().allKeys()
            .filter(QStringLiteral("Band%1/").arg(bandKeyName(Band::VHF0)));
        QVERIFY2(left.isEmpty(), qPrintable(left.join(QLatin1Char(' '))));
    }

    void a_new_lo_moves_the_radio_and_not_the_slice()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setFrequency(144120000.0);
        Transverter moved = s.model.transverterTable().slot(k144H);
        moved.loErrorKhz = 2.0;
        QVERIFY(s.model.transverterTable().setSlot(k144H, moved));
        QCOMPARE(s.slice->frequency(), 144120000.0);
        QCOMPARE(s.slice->transverterSlot(), k144H);
        QCOMPARE(s.model.streamCentreHz(s.slice->streamIndex()), 144120000.0);
        QCOMPARE(double(s.tunedHz()), s.model.ifHzForSlice(*s.slice, 144120000.0));
        QVERIFY(s.tunedHz() != quint64(28120000));
    }

    // ── Whose band it is ─────────────────────────────────────────────────

    void the_transmit_band_is_the_transverters()
    {
        Station s;
        QVERIFY(s.slice);
        s.slice->setFrequency(1296100000.0);
        QCOMPARE(s.slice->band(), Band::VHF2);
        QCOMPARE(s.model.txBoundSlice(), s.slice);
        s.model.applyConnectTransmitBandForTest();
        s.model.transmitModel().setPower(37);
        QCOMPARE(s.model.transmitModel().powerForBand(Band::VHF2), 37);
        QVERIFY(s.model.transmitModel().powerForBand(Band::Band2m) != 37);
        // The radio is on 2 m, whose antennas it uses.
        QCOMPARE(s.model.ifHzForSlice(*s.slice, s.slice->frequency()), 144100000.0);
        QCOMPARE(s.model.antennaBand(Band::VHF2), Band::Band2m);
    }

    void a_slice_transmits_on_a_transverter_inside_its_range()
    {
        Station s;
        QVERIFY(s.slice);
        QVERIFY(s.model.bandPlanCheckForTxSlice(false).ok);
        // Moving to one while transmitting is refused.
        QSignalSpy refused(&s.model, &RadioModel::sliceRetuneRejected);
        s.model.moxController()->setMox(true);
        QVERIFY(s.model.moxController()->isMox());
        s.slice->setFrequency(144120000.0);
        QCOMPARE(s.slice->frequency(), 14200000.0);
        QCOMPARE(refused.size(), 1);
        s.model.moxController()->setMox(false);
        QTRY_VERIFY(!s.model.isTransmitting());

        s.slice->setFrequency(144120000.0);
        QCOMPARE(s.slice->transverterSlot(), k144H);
        QVERIFY(s.model.bandPlanCheckForTxSlice(false).ok);
        QVERIFY(s.model.bandPlanCheckForTxSlice(true).ok);
        // What is sent to the radio is the IF; the check is on the air.
        QCOMPARE(s.model.txNcoFrequencyForSlice(s.slice), quint64(28120000));

        // On the air it tunes within the transverter, but not to another.
        refused.clear();
        s.model.moxController()->setMox(true);
        QVERIFY(s.model.moxController()->isMox());
        s.slice->setFrequency(144130000.0);
        QCOMPARE(s.slice->frequency(), 144130000.0);
        QCOMPARE(refused.size(), 0);
        s.slice->setFrequency(1296100000.0);
        QCOMPARE(s.slice->frequency(), 144130000.0);
        QCOMPARE(refused.size(), 1);
        s.model.moxController()->setMox(false);
    }

    void a_window_takes_the_cores_band_not_the_frequencys()
    {
        RadioModel window(RadioModel::Role::Remote);
        QVERIFY(window.addSliceWithStationId(0) >= 0);
        SliceModel* slice = window.sliceById(0);
        QVERIFY(slice);
        QVERIFY(slice->applyStationFrequency(144120000.0));
        QVERIFY(slice->applyStationBand(Band::VHF1));
        QCOMPARE(slice->band(), Band::VHF1);
        QCOMPARE(slice->transverterSlot(), k144V);
        QVERIFY(slice->applyStationFrequency(144130000.0));
        QCOMPARE(slice->band(), Band::VHF1);
        QVERIFY(slice->applyStationFrequency(14200000.0));
        QVERIFY(slice->applyStationBand(Band::Band20m));
        QCOMPARE(slice->band(), Band::Band20m);
        QCOMPARE(slice->transverterSlot(), -1);
    }

    void a_notch_can_be_on_a_transverter()
    {
        Station s;
        QVERIFY(s.slice);
        QVERIFY(s.model.notchModel()->addNotch(144120000.0) > 0);
        QCOMPARE(s.model.notchModel()->addNotch(1300000000.0), -1);
    }

    // ── The input, the transmit antenna and the filters ──────────────────

    void same_as_the_if_band_is_the_10_m_row()
    {
        Station s;
        QVERIFY(s.slice);
        s.alex().setRxAnt(Band::Band10m, 2);
        s.alex().setRxOnlyAnt(Band::Band10m, 3);
        s.alex().setTxAnt(Band::Band10m, 3);
        const Wired wired(s);

        // On 10 m the row's XVTR box does nothing.
        s.slice->setFrequency(28120000.0);
        QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::Ant2);
        QCOMPARE(s.slice->rxAntenna(), QStringLiteral("ANT2"));
        QCOMPARE(wired.antenna().rxOnlyAnt, 0);
        QCOMPARE(wired.antenna().rxOut, false);
        QCOMPARE(wired.antenna().trxAnt, 2);
        QCOMPARE(wired.antenna().txAnt, 3);
        QVERIFY(!s.connection.filters.isEmpty());
        const AlexRxBpf on10m = s.connection.filters.last();
        QCOMPARE(s.model.alexController().adcState(0).currentBpfBand, Band::Band10m);

        s.slice->setFrequency(144120000.0);
        QCOMPARE(s.slice->transverterSlot(), k144H);
        QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::XvtrIn);
        QCOMPARE(s.slice->rxAntenna(), QStringLiteral("XVTR"));
        QCOMPARE(wired.antenna().rxOnlyAnt, 3);
        QCOMPARE(wired.antenna().rxOut, true);
        QCOMPARE(wired.antenna().trxAnt, 2);
        // The transmit antenna and the filters are those of 28.120 MHz.
        QCOMPARE(wired.antenna().txAnt, 3);
        QCOMPARE(s.slice->txAntenna(), QStringLiteral("ANT3"));
        const AlexRxBpf on144 = s.connection.filters.last();
        QCOMPARE(on144.hpfBitsAdc0, on10m.hpfBitsAdc0);
        QCOMPARE(on144.hpfBitsAdc1, on10m.hpfBitsAdc1);
        QCOMPARE(s.model.alexController().adcState(0).currentBpfBand, Band::Band10m);
        QCOMPARE(s.model.alexController().adcState(0).effective,
                 AlexController::BpfEffective::Filtered);

        s.slice->setFrequency(28120000.0);
        QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::Ant2);
        QCOMPARE(wired.antenna().rxOnlyAnt, 0);
    }

    // Alex.cs: on a transverter the row's other inputs are not used.
    void a_row_without_xvtr_is_the_ant()
    {
        Station s;
        QVERIFY(s.slice);
        s.alex().setRxAnt(Band::Band10m, 2);
        const Wired wired(s);
        s.slice->setFrequency(144120000.0);
        for (const int rxOnlyAnt : {0, 1, 2}) {
            s.alex().setRxOnlyAnt(Band::Band10m, rxOnlyAnt);
            QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::Ant2);
            QCOMPARE(wired.antenna().rxOnlyAnt, 0);
            QCOMPARE(wired.antenna().trxAnt, 2);
        }
        for (const int rxOnlyAnt : {4, 5}) {
            s.alex().setRxOnlyAnt(Band::Band10m, rxOnlyAnt);
            QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::XvtrIn);
            QCOMPARE(wired.antenna().rxOnlyAnt, 3);
        }
    }

    void an_input_of_its_own_is_used_as_it_is()
    {
        Station s;
        QVERIFY(s.slice);
        s.alex().setRxOnlyAnt(Band::Band10m, 3);
        const Wired wired(s);
        s.model.onBandButtonClicked(s.slice, Band::VHF1);
        QCOMPARE(s.slice->transverterSlot(), k144V);
        QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::Ant2);
        QCOMPARE(wired.antenna().rxOnlyAnt, 0);
        QCOMPARE(wired.antenna().trxAnt, 2);

        s.setInput(k144V, RxJack::RxOnly1);
        QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::RxOnly1);
        QCOMPARE(wired.antenna().rxOnlyAnt, 1);
        QCOMPARE(wired.antenna().rxOut, true);

        s.alex().setRxOnlyAnt(Band::Band10m, 0);
        s.setInput(k144V, RxJack::XvtrIn);
        QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::XvtrIn);
        QCOMPARE(wired.antenna().rxOnlyAnt, 3);
    }

    void a_1296_transverter_is_on_the_2_m_row()
    {
        Station s;
        QVERIFY(s.slice);
        s.alex().setRxAnt(Band::Band2m, 3);
        s.alex().setRxAnt(Band::Band10m, 2);
        s.alex().setTxAnt(Band::Band2m, 2);
        s.slice->setFrequency(1296100000.0);
        QCOMPARE(s.slice->transverterSlot(), k1296);
        QCOMPARE(s.model.antennaBand(s.slice->band()), Band::Band2m);
        QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::Ant3);
        QCOMPARE(s.slice->txAntenna(), QStringLiteral("ANT2"));
        s.alex().setRxOnlyAnt(Band::Band2m, 3);
        QCOMPARE(s.model.effectiveJack(*s.slice), RxJack::XvtrIn);
    }

    // EXT1 and XVTR both ticked on a band with no transverter: the relays
    // take EXT1 and the receiver stays on the first ADC, as before.
    void ext1_with_xvtr_keeps_its_receiver_off_a_transverter()
    {
        Station s;
        QVERIFY(s.slice);
        const Wired wired(s);
        s.alex().setRxOnlyAnt(Band::Band20m, 5);
        QCOMPARE(wired.antenna().rxOnlyAnt, 2);
        QCOMPARE(s.model.buildStreamConfigsForCodecForTest()[size_t(s.slice->streamIndex())].adc,
                 0);
    }

    // ── Without transverters ─────────────────────────────────────────────

    void without_transverters_nothing_changes()
    {
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, false);
        RadioModel model;
        model.setHpsdrModelForTest(HPSDRModel::ANAN_G2);
        model.configureStreamPool(5, 5, 192000);
        model.loadTransverterTable(kMac);
        SliceModel* slice = model.sliceById(model.addSlice(QStringLiteral("pan-0")));
        QVERIFY(slice);
        slice->setFrequency(144120000.0);
        QCOMPARE(slice->frequency(), 144120000.0);
        QCOMPARE(slice->band(), Band::Band2m);
        QCOMPARE(slice->transverterSlot(), -1);
        QCOMPARE(model.streamCentreHz(slice->streamIndex()), 144120000.0);
        QCOMPARE(model.inputKeyForSlice(*slice) % 100, 0);
    }
};

QTEST_MAIN(TestTransverterFrequency)
#include "tst_transverter_frequency.moc"
