// =================================================================
// tests/tst_band_transverter_slots.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. The transverters' bands VHF0 to VHF13:
// their numbers, names and per-band state slots, and that every per-band
// store keeps a value of its own for them that never lands on GEN's.
//
// The bands are written by number where the number is the contract (the link
// and the stores rely on it).
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-22: Transverters (VHF0-VHF13): the jack on one is Setup's. J.J.
//               Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): a removed one's stores go back to
//               their defaults. J.J. Boyd (KG4VCF), AI-assisted via Claude
//               Code.
//   2026-12-22: Transverters (VHF0-VHF13): original test. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include <QSet>

#include "core/AppSettings.h"
#include "core/DeviceLayoutStore.h"
#include "core/OcMatrix.h"
#include "core/PaProfile.h"
#include "core/PaProfileManager.h"
#include "core/RxJack.h"
#include "core/StepAttenuatorController.h"
#include "core/TuneMemoryStore.h"
#include "core/UnbuiltFeatureList.h"
#include "core/accessories/AlexController.h"
#include "gui/meters/BandButtonItem.h"
#include "models/Band.h"
#include "models/BandDefaults.h"
#include "models/PanadapterModel.h"
#include "models/RadioModel.h"
#include "models/SliceModel.h"
#include "models/TransmitModel.h"
#include "models/TransverterTable.h"

using namespace NereusSDR;

namespace {
const QString kMac = QStringLiteral("00:1c:c0:a2:22:5e");
const QByteArray kDevice("a-phone");

// The band's keys, whichever store wrote them.
QStringList keysNaming(Band band)
{
    const QString name = bandKeyName(band);
    const QRegularExpression names(QStringLiteral("(^|[/_]|Band)%1(/|$)").arg(name));
    QStringList out;
    const QStringList keys = AppSettings::instance().allKeys();
    for (const QString& key : keys) {
        if (names.match(key).hasMatch()) {
            out.append(key);
        }
    }
    return out;
}

// A radio with every per-band store loaded, and one transverter in each of
// slots 0 to 2 whose stores hold nothing at its default.
struct FilledRadio {
    StepAttenuatorController attenuators;
    RadioModel model;
    PanadapterModel pan;

    FilledRadio()
    {
        attenuators.setTickTimerEnabled(false);
        attenuators.setMaxAttenuation(31);
        attenuators.loadSettings(kMac);
        model.setStepAttController(&attenuators);
        model.setHpsdrModelForTest(HPSDRModel::ANAN7000D);
        model.transmitModel().setMacAddress(kMac);
        model.transmitModel().loadFromSettings(kMac);
        model.ocMatrixMutable().setMacAddress(kMac);
        model.alexControllerMutable().setMacAddress(kMac);
        model.paProfileManager()->setMacAddress(kMac);
        model.paProfileManager()->load(HPSDRModel::ANAN7000D);
        PaProfile copy(QStringLiteral("Mine"), HPSDRModel::FIRST, false);
        copy.copySettings(*model.paProfileManager()->activeProfile());
        model.paProfileManager()->saveProfile(QStringLiteral("Mine"), copy);
        model.loadTransverterTable(kMac);
        for (int slot = 0; slot < 3; ++slot) {
            model.transverterTable().addSlot();
            fill(bandForTransverterSlot(slot));
        }
        SavedSlice closed;
        closed.id = 2;
        closed.frequencyHz = 14200000.0;
        for (int slot = 0; slot < 3; ++slot) {
            closed.settings.insert(DeviceLayoutStore::relativeKey(SliceModel::rxJackSettingsKey(
                                       0, bandForTransverterSlot(slot))),
                                   jackKey(RxJack::XvtrIn));
        }
        DeviceLayoutStore::append(AppSettings::instance(), AppSettings::normalizedRadioMac(kMac),
                                  kDevice, closed, 4);
        attenuators.saveSettings(kMac);
        model.alexControllerMutable().save();
    }

    void fill(Band band)
    {
        TransmitModel& tx = model.transmitModel();
        tx.setPowerForBand(band, 37);
        tx.setTunePowerForBand(band, 23);
        tx.setLimitPowerForBand(band, 61);
        tx.setLimitTunePowerForBand(band, 42);
        tx.setFmTxOffsetForBandMhz(band, 1.6);
        attenuators.setTxAttenuationForBand(band, 9);
        attenuators.setBand(band);
        attenuators.setAttenuation(12, 0);
        attenuators.setBand(Band::Band20m);
        attenuators.setAdcRouting(0, 1, band, false);
        attenuators.setRx2Attenuation(14);
        attenuators.setAdcRouting(0, 1, Band::Band20m, false);
        model.ocMatrixMutable().setPin(band, 2, false, true);
        model.ocMatrixMutable().setPin(band, 4, true, true);
        model.alexControllerMutable().setTxAnt(band, 2);
        model.alexControllerMutable().setRxAnt(band, 3);
        model.alexControllerMutable().setRxOnlyAnt(band, 1);
        for (const QString& name : {model.paProfileManager()->activeProfileName(),
                                    QStringLiteral("Mine")}) {
            PaProfile profile = *model.paProfileManager()->profileByName(name);
            profile.setGainForBand(band, 44.4f);
            profile.setAdjust(band, 3, 1.5f);
            profile.setMaxPower(band, 7.0f);
            model.paProfileManager()->saveProfile(name, profile);
        }
        pan.setPerBandDbRange(band, -55, -155);
        pan.setClarityFloor(band, -101.0f);
        pan.setBandNFEstimate(band, -111.0f);
        pan.setDss3DFloorDepthForBand(band, 9);
        model.tuneMemoryStore()->store({2, band, 10, 20, 30, 1});
        AppSettings& settings = AppSettings::instance();
        settings.setValue(SliceModel::rxJackSettingsKey(0, band), jackKey(RxJack::XvtrIn));
        settings.setValue(QStringLiteral("Slice5/Band%1/DspMode").arg(bandKeyName(band)), 3);
    }

    // Everything fill() set, as one comparable text.
    QStringList values(Band band)
    {
        const TransmitModel& tx = model.transmitModel();
        QStringList out{QString::number(tx.powerForBand(band)),
                        QString::number(tx.tunePowerForBand(band)),
                        QString::number(tx.limitPowerForBand(band)),
                        QString::number(tx.limitTunePowerForBand(band)),
                        QString::number(tx.fmTxOffsetForBandMhz(band)),
                        QString::number(attenuators.txAttenuationForBand(band))};
        for (int pin = 0; pin < 7; ++pin) {
            out << QString::number(model.ocMatrix().pinEnabled(band, pin, false))
                << QString::number(model.ocMatrix().pinEnabled(band, pin, true));
        }
        out << QString::number(model.alexController().txAnt(band))
            << QString::number(model.alexController().rxAnt(band))
            << QString::number(model.alexController().rxOnlyAnt(band));
        for (const QString& name : {model.paProfileManager()->activeProfileName(),
                                    QStringLiteral("Mine")}) {
            const PaProfile* const profile = model.paProfileManager()->profileByName(name);
            out << QString::number(profile->getGainForBand(band))
                << QString::number(profile->getAdjust(band, 3))
                << QString::number(profile->getMaxPower(band));
        }
        const BandGridSettings grid = pan.perBandGrid(band);
        out << QString::number(grid.dbMax) << QString::number(grid.dbMin)
            << QString::number(pan.clarityFloor(band)) << QString::number(pan.bandNFEstimate(band))
            << QString::number(pan.dss3DFloorDepthForBand(band))
            << QString::number(model.tuneMemoryStore()->recall(2, band).has_value());
        const QList<SavedSlice> closed = DeviceLayoutStore::load(
            AppSettings::instance(), AppSettings::normalizedRadioMac(kMac), kDevice);
        out << QString::number(closed.size());
        for (const SavedSlice& slice : closed) {
            out << slice.settings.value(
                DeviceLayoutStore::relativeKey(SliceModel::rxJackSettingsKey(0, band)));
        }
        return out;
    }
};

}  // namespace

class TestBandTransverterSlots : public QObject {
    Q_OBJECT

private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    // ── The bands ────────────────────────────────────────────────────────

    void numbers()
    {
        QCOMPARE(static_cast<int>(Band::Count), 42);
        QCOMPARE(static_cast<int>(Band::VHF0), 28);
        QCOMPARE(static_cast<int>(Band::VHF13), 41);
        // The older bands keep theirs.
        QCOMPARE(static_cast<int>(Band::Band160m), 0);
        QCOMPARE(static_cast<int>(Band::GEN), 11);
        QCOMPARE(static_cast<int>(Band::XVTR), 13);
        QCOMPARE(static_cast<int>(Band::SwlFirst), 14);
        QCOMPARE(static_cast<int>(Band::SwlLast), 26);
        QCOMPARE(static_cast<int>(Band::Band2m), 27);
    }

    void labels_keys_and_names()
    {
        for (int slot = 0; slot < 14; ++slot) {
            const Band band = static_cast<Band>(28 + slot);
            const QString name = QStringLiteral("VHF%1").arg(slot);
            QCOMPARE(bandLabel(band), name);
            QCOMPARE(bandKeyName(band), name);
            QCOMPARE(bandFromName(name), band);
        }
        QCOMPARE(bandKeyName(Band::VHF5), QStringLiteral("VHF5"));
    }

    void every_band_has_a_key_of_its_own()
    {
        QSet<QString> keys;
        for (int i = 0; i < static_cast<int>(Band::Count); ++i) {
            const Band band = static_cast<Band>(i);
            const QString key = bandKeyName(band);
            QCOMPARE(key == QStringLiteral("GEN"), band == Band::GEN);
            QVERIFY2(!keys.contains(key), qPrintable(key));
            keys.insert(key);
        }
    }

    void transverter_helpers()
    {
        QCOMPARE(kTransverterCount, 14);
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            const Band band = bandForTransverterSlot(slot);
            QCOMPARE(static_cast<int>(band), 28 + slot);
            QCOMPARE(transverterSlotForBand(band), slot);
            QVERIFY(isTransverterBand(band));
        }
        QCOMPARE(bandForTransverterSlot(-1), Band::Count);
        QCOMPARE(bandForTransverterSlot(14), Band::Count);
        for (int i = 0; i < 28; ++i) {
            QCOMPARE(transverterSlotForBand(static_cast<Band>(i)), -1);
            QVERIFY(!isTransverterBand(static_cast<Band>(i)));
        }
        QVERIFY(!isTransverterBand(Band::Count));
    }

    void per_band_state_slots()
    {
        QCOMPARE(kPerBandStateCount, 29);
        QCOMPARE(perBandStateSlot(Band::Band2m), 14);
        QCOMPARE(perBandStateSlot(Band::VHF0), 15);
        QCOMPARE(bandFromPerBandStateSlot(28), Band::VHF13);
        QVERIFY(hasPerBandState(Band::VHF7));
        for (int slot = 0; slot < kPerBandStateCount; ++slot) {
            QCOMPARE(perBandStateSlot(bandFromPerBandStateSlot(slot)), slot);
        }
        QVERIFY(!hasPerBandState(Band::Band49m));
        QVERIFY(!hasPerBandState(Band::Count));
    }

    void no_frequency_is_a_transverter_band()
    {
        for (const double mhz : {0.1, 7.1, 28.4, 50.1, 70.2, 144.2, 222.1, 432.1, 902.1,
                                 1296.1, 2304.1, 10368.1}) {
            QVERIFY(!isTransverterBand(bandFromFrequency(mhz * 1e6)));
        }
        // Nothing to start on either: the range is the operator's.
        QVERIFY(!BandDefaults::seedFor(Band::VHF3).valid);
        QCOMPARE(BandDefaults::seedFor(Band::VHF3).band, Band::VHF3);
    }

    // The band button grid's saved visibility is one bit per button in a
    // 32-bit number, so the SWL and jump bits must not move.
    void band_button_grid_keeps_its_places()
    {
        QCOMPARE(uiIndexFromBand(Band::Band2m), 14);
        QCOMPARE(uiIndexFromBand(Band::VHF0), -1);
        QCOMPARE(bandFromUiIndex(15), Band::GEN);
        const auto bitOf = [](Band band) {
            BandGroupSlot slot;
            slot.kind = BandGroupSlot::Band;
            slot.band = band;
            return BandButtonItem::visibleBitFor(slot);
        };
        QCOMPARE(bitOf(Band::Band2m), 14);
        QCOMPARE(bitOf(Band::SwlFirst), 15);
        QCOMPARE(bitOf(Band::SwlLast), 27);
        QCOMPARE(bitOf(Band::VHF0), -1);
    }

    // ── The stores ───────────────────────────────────────────────────────

    void transmit_store_round_trip()
    {
        const TransmitModel fresh;
        const int limit = fresh.limitPowerForBand(Band::GEN);
        const int tuneLimit = fresh.limitTunePowerForBand(Band::GEN);
        const double offset = fresh.fmTxOffsetForBandMhz(Band::GEN);
        QVERIFY(limit != 61);
        QVERIFY(tuneLimit != 42);
        QVERIFY(offset != 1.6);
        {
            TransmitModel t;
            t.loadFromSettings(kMac);
            t.setMacAddress(kMac);
            t.setPowerForBand(Band::VHF3, 37);
            t.setTunePowerForBand(Band::VHF3, 23);
            t.setLimitPowerForBand(Band::VHF3, 61);
            t.setLimitTunePowerForBand(Band::VHF3, 42);
            t.setFmTxOffsetForBandMhz(Band::VHF3, 1.6);
            t.save();
        }
        TransmitModel t;
        t.loadFromSettings(kMac);
        t.setMacAddress(kMac);
        t.load();
        QCOMPARE(t.powerForBand(Band::VHF3), 37);
        QCOMPARE(t.tunePowerForBand(Band::VHF3), 23);
        QCOMPARE(t.limitPowerForBand(Band::VHF3), 61);
        QCOMPARE(t.limitTunePowerForBand(Band::VHF3), 42);
        QCOMPARE(t.fmTxOffsetForBandMhz(Band::VHF3), 1.6);
        for (const Band other : {Band::GEN, Band::XVTR, Band::Band2m, Band::VHF2, Band::VHF4}) {
            QCOMPARE(t.powerForBand(other), 50);
            QCOMPARE(t.tunePowerForBand(other), 50);
            QVERIFY(t.fmTxOffsetForBandMhz(other) != 1.6);
        }
        QCOMPARE(t.limitPowerForBand(Band::GEN), limit);
        QCOMPARE(t.limitTunePowerForBand(Band::GEN), tuneLimit);
        QCOMPARE(t.fmTxOffsetForBandMhz(Band::GEN), offset);
    }

    // The link's per-band map: 29 bands from this build, 15 from one built
    // before the transverters, 14 from one built before 2 m.
    void transmit_map_from_an_older_peer_still_reads()
    {
        const auto map = [](int bands, int watts) {
            QStringList parts;
            for (int slot = 0; slot < bands; ++slot) {
                parts << QStringLiteral("\"%1\":%2")
                             .arg(bandKeyName(bandFromPerBandStateSlot(slot))).arg(watts);
            }
            return QStringLiteral("{%1}").arg(parts.join(QLatin1Char(',')));
        };
        TransmitModel t;
        t.setPowerByBandJson(map(29, 31));
        QCOMPARE(t.powerForBand(Band::Band20m), 31);
        QCOMPARE(t.powerForBand(Band::VHF13), 31);
        t.setPowerByBandJson(map(15, 22));
        QCOMPARE(t.powerForBand(Band::Band2m), 22);
        QCOMPARE(t.powerForBand(Band::VHF0), 31);
        t.setPowerByBandJson(map(14, 13));
        QCOMPARE(t.powerForBand(Band::XVTR), 13);
        QCOMPARE(t.powerForBand(Band::Band2m), 22);
        QCOMPARE(t.powerForBand(Band::VHF0), 31);
        // Anything else is refused whole.
        t.setPowerByBandJson(map(20, 5));
        QCOMPARE(t.powerForBand(Band::Band20m), 13);
        QString swapped = map(15, 5);
        swapped.replace(QStringLiteral("\"2m\""), QStringLiteral("\"VHF0\""));
        t.setPowerByBandJson(swapped);
        QCOMPARE(t.powerForBand(Band::Band20m), 13);
        QCOMPARE(t.powerForBand(Band::VHF0), 31);
    }

    void step_attenuator_round_trip()
    {
        {
            StepAttenuatorController ctrl;
            ctrl.setTickTimerEnabled(false);
            ctrl.setMaxAttenuation(31);
            ctrl.loadSettings(kMac);
            ctrl.setTxAttenuationForBand(Band::VHF3, 9);
            ctrl.setTxAttenuationForBand(Band::GEN, 4);
            ctrl.setBand(Band::VHF3);
            ctrl.setAttenuation(12, 0);
            ctrl.setBand(Band::GEN);
            ctrl.setAttenuation(3, 0);
            // The other ADC, on RX2's slice's band.
            ctrl.setAdcRouting(0, 1, Band::VHF3, false);
            ctrl.setRx2Attenuation(14);
            ctrl.setAdcRouting(0, 1, Band::Band2m, false);
            ctrl.setRx2Attenuation(8);
            ctrl.setAdcRouting(0, 1, Band::GEN, false);
            ctrl.setRx2Attenuation(6);
            ctrl.saveSettings(kMac);
        }
        StepAttenuatorController ctrl;
        ctrl.setTickTimerEnabled(false);
        ctrl.setMaxAttenuation(31);
        ctrl.loadSettings(kMac);
        QCOMPARE(ctrl.txAttenuationForBand(Band::VHF3), 9);
        QCOMPARE(ctrl.txAttenuationForBand(Band::GEN), 4);
        ctrl.setBand(Band::VHF3);
        QCOMPARE(ctrl.attenuatorDb(), 12);
        ctrl.setBand(Band::GEN);
        QCOMPARE(ctrl.attenuatorDb(), 3);
        ctrl.setAdcRouting(0, 1, Band::VHF3, false);
        QCOMPARE(ctrl.rx2AttenuatorDb(), 14);
        ctrl.setAdcRouting(0, 1, Band::Band2m, false);
        QCOMPARE(ctrl.rx2AttenuatorDb(), 8);
        ctrl.setAdcRouting(0, 1, Band::GEN, false);
        QCOMPARE(ctrl.rx2AttenuatorDb(), 6);
    }

    void alex_antennas_round_trip()
    {
        {
            AlexController a;
            a.setMacAddress(kMac);
            a.setTxAnt(Band::VHF3, 2);
            a.setRxAnt(Band::VHF3, 3);
            a.save();
        }
        AlexController a;
        a.setMacAddress(kMac);
        a.load();
        QCOMPARE(a.txAnt(Band::VHF3), 2);
        QCOMPARE(a.rxAnt(Band::VHF3), 3);
        QCOMPARE(a.txAnt(Band::GEN), 1);
        QCOMPARE(a.rxAnt(Band::GEN), 1);
        QCOMPARE(a.txAnt(Band::VHF4), 1);
    }

    void display_grid_round_trip()
    {
        {
            PanadapterModel pan;
            pan.setPerBandDbMax(Band::GEN, -30);
            pan.setPerBandDbMin(Band::GEN, -120);
            pan.setPerBandDbMax(Band::VHF3, -55);
            pan.setPerBandDbMin(Band::VHF3, -155);
        }
        PanadapterModel pan;
        QCOMPARE(pan.perBandGrid(Band::VHF3).dbMax, -55);
        QCOMPARE(pan.perBandGrid(Band::VHF3).dbMin, -155);
        QCOMPARE(pan.perBandGrid(Band::GEN).dbMax, -30);
        QCOMPARE(pan.perBandGrid(Band::GEN).dbMin, -120);
        // XVTR's slot, which 2 m shows, is another one.
        QCOMPARE(pan.perBandGrid(Band::XVTR).dbMax, -40);
        QCOMPARE(pan.perBandGrid(Band::Band2m).dbMax, -40);
    }

    void slice_band_memory_round_trip()
    {
        {
            SliceModel slice(0);
            slice.setDspMode(DSPMode::LSB);
            slice.saveToSettings(Band::GEN);
            slice.setDspMode(DSPMode::FM);
            slice.saveToSettings(Band::VHF3);
        }
        QVERIFY(AppSettings::instance().contains(QStringLiteral("Slice0/BandVHF3/DspMode")));
        QCOMPARE(SliceModel::loadLastBandFromSettings(0), std::optional<Band>(Band::VHF3));
        SliceModel slice(0);
        QVERIFY(slice.hasSettingsFor(Band::VHF3));
        QVERIFY(!slice.hasSettingsFor(Band::VHF4));
        slice.restoreFromSettings(Band::VHF3);
        QCOMPARE(slice.dspMode(), DSPMode::FM);
        slice.restoreFromSettings(Band::GEN);
        QCOMPARE(slice.dspMode(), DSPMode::LSB);
    }

    // ── A removed transverter ────────────────────────────────────────────

    void removing_a_transverter_puts_its_stores_back()
    {
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto reset = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        FilledRadio radio;
        const QStringList first = radio.values(Band::VHF0);
        const QStringList third = radio.values(Band::VHF2);
        // A transverter slot nothing was ever stored for.
        const QStringList fresh = radio.values(Band::VHF7);
        QCOMPARE(radio.values(Band::VHF1).size(), fresh.size());
        QVERIFY(radio.values(Band::VHF1) != fresh);
        const QStringList firstKeys = keysNaming(Band::VHF0);
        const QStringList thirdKeys = keysNaming(Band::VHF2);
        QHash<QString, QVariant> kept;
        for (const QString& key : firstKeys + thirdKeys) {
            kept.insert(key, AppSettings::instance().value(key));
        }

        radio.model.transverterTable().removeSlot(1);

        QCOMPARE(radio.values(Band::VHF1), fresh);
        QCOMPARE(radio.values(Band::VHF0), first);
        QCOMPARE(radio.values(Band::VHF2), third);
        QCOMPARE(keysNaming(Band::VHF0), firstKeys);
        QCOMPARE(keysNaming(Band::VHF2), thirdKeys);
        for (auto it = kept.cbegin(); it != kept.cend(); ++it) {
            QCOMPARE(AppSettings::instance().value(it.key()), it.value());
        }
        // The attenuators and preamps come back as on a band never used.
        const QStringList left = keysNaming(Band::VHF1);
        for (const QString& key : left) {
            QVERIFY2(!key.contains(QStringLiteral("/options/")), qPrintable(key));
            QVERIFY2(!key.startsWith(QStringLiteral("Slice")), qPrintable(key));
            QVERIFY2(!key.startsWith(QStringLiteral("Display")), qPrintable(key));
        }
        radio.attenuators.setAttenuation(5, 0);
        radio.attenuators.setBand(Band::VHF1);
        QCOMPARE(radio.attenuators.attenuatorDb(), 5);
        radio.attenuators.setBand(Band::VHF0);
        QCOMPARE(radio.attenuators.attenuatorDb(), 12);
        radio.attenuators.setAdcRouting(0, 1, Band::VHF2, false);
        QCOMPARE(radio.attenuators.rx2AttenuatorDb(), 14);
    }

    // The same after a disconnect, which unloads the attenuators and the PA
    // profiles' radio but leaves the table.
    void removing_a_transverter_offline_puts_its_stores_back()
    {
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto reset = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        FilledRadio radio;
        radio.attenuators.markSettingsUnloaded();
        radio.model.paProfileManager()->setMacAddress(QString());
        radio.model.transverterTable().removeSlot(1);

        radio.attenuators.loadSettings(kMac);
        QCOMPARE(radio.attenuators.txAttenuationForBand(Band::VHF1), 0);
        QCOMPARE(radio.attenuators.txAttenuationForBand(Band::VHF2), 9);
        PaProfileManager* const profiles = radio.model.paProfileManager();
        QVERIFY(profiles->macAddress().isEmpty());
        profiles->setMacAddress(kMac);
        profiles->load(HPSDRModel::ANAN7000D);
        QCOMPARE(profiles->activeProfile()->getGainForBand(Band::VHF1),
                 profiles->activeProfile()->getGainForBand(Band::VHF7));
        QCOMPARE(profiles->activeProfile()->getGainForBand(Band::VHF2), 44.4f);
    }

    // Another radio's table takes the slots away without anyone removing
    // anything.
    void loading_a_table_leaves_the_stores()
    {
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto reset = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        FilledRadio radio;
        const QStringList before = radio.values(Band::VHF1);
        radio.model.loadTransverterTable(QStringLiteral("00:1c:c0:a2:22:5f"));
        QVERIFY(!radio.model.transverterTable().slot(1).used);
        QCOMPARE(radio.values(Band::VHF1), before);
    }

    // A transverter's jack is the one Setup gives it, for every slice on it;
    // what a slice remembers for the band does not count.
    void slice_jack_on_a_transverter_is_setups()
    {
        const QString key = SliceModel::rxJackSettingsKey(0, Band::VHF3);
        QCOMPARE(key, QStringLiteral("Slice0/BandVHF3/RxJack"));
        AppSettings::instance().setValue(key, jackKey(RxJack::Ant3));
        UnbuiltFeatures::setBuiltForTest(UnbuiltFeature::Transverters, true);
        const auto reset = qScopeGuard([] { UnbuiltFeatures::resetForTest(); });
        FilledRadio radio;
        SliceModel slice(0, &radio.model);
        QCOMPARE(slice.storedRxJack(Band::VHF3), std::optional<RxJack>());
        Transverter wired;
        wired.used = true;
        wired.name = QStringLiteral("222");
        wired.beginMhz = 222.0;
        wired.endMhz = 225.0;
        wired.loMhz = 194.0;
        wired.input = RxJack::Ant2;
        QVERIFY(radio.model.transverterTable().setSlot(3, wired));
        QCOMPARE(slice.storedRxJack(Band::VHF3), std::optional<RxJack>(RxJack::Ant2));
        QCOMPARE(slice.storedRxJack(Band::GEN), std::optional<RxJack>());
    }
};

QTEST_MAIN(TestBandTransverterSlots)
#include "tst_band_transverter_slots.moc"
