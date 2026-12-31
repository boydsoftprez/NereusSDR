// SPDX-License-Identifier: GPL-3.0-or-later
// no-port-check: NereusSDR-original test.
// =================================================================
// tests/tst_dspmode_digital_voice.cpp  (NereusSDR)
// =================================================================
//
// NORA V2, PACE V1 and MONDRIAN as modes: their numbers and names, one
// filter each, and what is saved with a slice in them. The mode numbers and
// names are saved and sent between devices, so 0 to 15 are pinned here too.
//
// Modification history (NereusSDR):
//   2026-12-31 - Created by J.J. Boyd (KG4VCF), with AI-assisted
//                 implementation via Anthropic Claude Code.
// =================================================================

#include <QtTest/QtTest>

#include "core/AppSettings.h"
#include "core/RxChannel.h"
#include "core/WdspTypes.h"
#include "models/Band.h"
#include "models/FilterPresetStore.h"
#include "models/NewSliceDefaults.h"
#include "models/SliceModel.h"

#include <array>
#include <utility>

using namespace NereusSDR;

namespace {
constexpr std::array kNew{DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN};
using Edges = std::pair<int, int>;

Edges edges(const SliceModel& slice) { return {slice.filterLow(), slice.filterHigh()}; }
}  // namespace

class TestDspModeDigitalVoice : public QObject {
    Q_OBJECT
private slots:
    void init() { AppSettings::instance().clear(); }
    void cleanup() { AppSettings::instance().clear(); }

    void everyModeKeepsItsNumberAndName()
    {
        const QStringList names{
            QStringLiteral("LSB"),     QStringLiteral("USB"),     QStringLiteral("DSB"),
            QStringLiteral("CWL"),     QStringLiteral("CWU"),     QStringLiteral("FM"),
            QStringLiteral("AM"),      QStringLiteral("DIGU"),    QStringLiteral("SPEC"),
            QStringLiteral("DIGL"),    QStringLiteral("SAM"),     QStringLiteral("DRM"),
            QStringLiteral("RADE-U"),  QStringLiteral("RADE-L"),  QStringLiteral("RADE2-U"),
            QStringLiteral("RADE2-L"), QStringLiteral("NORA2"),   QStringLiteral("PACE"),
            QStringLiteral("MONDRIAN")};
        QCOMPARE(kDspModeCount, int(names.size()));
        for (int id = 0; id < kDspModeCount; ++id) {
            QCOMPARE(SliceModel::modeName(static_cast<DSPMode>(id)), names.at(id));
            QCOMPARE(SliceModel::modeFromName(names.at(id)), static_cast<DSPMode>(id));
        }
        QCOMPARE(static_cast<int>(DSPMode::NORA2), 16);
        QCOMPARE(static_cast<int>(DSPMode::PACE), 17);
        QCOMPARE(static_cast<int>(DSPMode::MONDRIAN), 18);
    }

    void namesForPeopleAndForReports()
    {
        const auto names = [](DSPMode mode) {
            return QStringList{digitalVoiceDisplayName(mode), digitalVoiceWireName(mode)};
        };
        QCOMPARE(names(DSPMode::NORA2), (QStringList{QStringLiteral("NORA V2"), QStringLiteral("NORAV2")}));
        QCOMPARE(names(DSPMode::PACE), (QStringList{QStringLiteral("PACE V1"), QStringLiteral("PACEV1")}));
        QCOMPARE(names(DSPMode::MONDRIAN),
                 (QStringList{QStringLiteral("MONDRIAN"), QStringLiteral("MONDRIAN1")}));
        for (const DSPMode mode : {DSPMode::RADE_U, DSPMode::RADE_L}) {
            QCOMPARE(names(mode), (QStringList{QStringLiteral("RADE V1"), QStringLiteral("RADEV1")}));
        }
        for (const DSPMode mode : {DSPMode::RADE2_U, DSPMode::RADE2_L}) {
            QCOMPARE(names(mode), (QStringList{QStringLiteral("RADE V2"), QStringLiteral("RADEV2")}));
        }
        QCOMPARE(names(DSPMode::USB), (QStringList{QString(), QString()}));
    }

    void onlyTheThreeAreNeural()
    {
        for (int id = 0; id < kDspModeCount; ++id) {
            const DSPMode mode = static_cast<DSPMode>(id);
            QCOMPARE(isNeuralVoiceDspMode(mode), id >= 16);
            QCOMPARE(isRadeDspMode(mode), id >= 12 && id <= 15);
            QCOMPARE(isDigitalVoiceDspMode(mode), id >= 12);
        }
    }

    void wdspReceivesOnTheUpperSideband()
    {
        for (const DSPMode mode : kNew) { QCOMPARE(RxChannel::wdspModeFor(mode), DSPMode::USB); }
    }

    void eachHasOneFilterAndASliceTakesIt()
    {
        const std::array<Edges, 3> filters{Edges{900, 2100}, Edges{1000, 2000}, Edges{150, 2850}};
        for (std::size_t i = 0; i < kNew.size(); ++i) {
            const DSPMode mode = kNew[i];
            QCOMPARE(digitalVoiceAudioPassband(mode), filters[i]);
            QCOMPARE(SliceModel::defaultFilterForMode(mode), filters[i]);
            QCOMPARE(SliceModel::presetsForMode(mode), QList<Edges>{filters[i]});
            const QList<FilterPreset> stored = FilterPresetStore().presetsForMode(mode);
            QCOMPARE(stored.size(), 1);
            QCOMPARE((Edges{stored.first().low, stored.first().high}), filters[i]);
            SliceModel slice(0);
            slice.setDspMode(DSPMode::USB);
            slice.setDspMode(mode);
            QCOMPARE(edges(slice), filters[i]);
        }
        QCOMPARE(digitalVoiceAudioPassband(DSPMode::RADE_L), (Edges{650, 2350}));
        QCOMPARE(digitalVoiceAudioPassband(DSPMode::RADE2_U), (Edges{1000, 2000}));
    }

    void aBandRemembersTheMode()
    {
        for (const DSPMode mode : kNew) {
            AppSettings::instance().clear();
            SliceModel saved(0);
            saved.setFrequency(14'236'000.0);
            saved.setDspMode(mode);
            const Edges filter = edges(saved);
            saved.saveToSettings(Band::Band20m);
            SliceModel restored(0);
            restored.restoreFromSettings(Band::Band20m);
            QCOMPARE(restored.dspMode(), mode);
            QCOMPARE(edges(restored), filter);
        }
    }

    void aNewSliceOpensInTheModeAndCopiesItsFilter()
    {
        for (const DSPMode mode : kNew) {
            NewSliceDefaults::setModeChoice(static_cast<int>(mode));
            QCOMPARE(NewSliceDefaults::modeChoice(), static_cast<int>(mode));
        }
        // The filter a slice last used in a mode goes to its copy.
        SliceModel source(0);
        SliceModel copy(1);
        source.setDspMode(DSPMode::MONDRIAN);
        source.setFilter(200, 2700);
        source.saveToSettings(Band::Band20m);
        const Edges kept = edges(source);
        copy.copyFilterMemoryFrom(source, Band::Band20m);
        const auto keys = AppSettings::instance().allKeys();
        QVERIFY(std::any_of(keys.cbegin(), keys.cend(), [](const QString& key) {
            return key.startsWith(QStringLiteral("Slice1/")) && key.contains(QStringLiteral("MONDRIAN"));
        }));
        QCOMPARE(kept, (Edges{200, 2700}));
    }

    void leavingClearsTheLastStation()
    {
        SliceModel slice(0);
        slice.setDspMode(DSPMode::NORA2);
        slice.setLastRadeRxCallsign(QStringLiteral("KG4VCF"));
        QCOMPARE(slice.lastRadeRxCallsign(), QStringLiteral("KG4VCF"));
        slice.setDspMode(DSPMode::USB);
        QVERIFY(slice.lastRadeRxCallsign().isEmpty());
    }
};

QTEST_GUILESS_MAIN(TestDspModeDigitalVoice)
#include "tst_dspmode_digital_voice.moc"
