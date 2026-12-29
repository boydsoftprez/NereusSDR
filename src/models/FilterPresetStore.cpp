// no-port-check: NereusSDR-original file; Thetis console.cs references are
//   inline doc comments only — logic delegates to SliceModel::presetsForMode
//   which already carries full Thetis attribution.
// =================================================================
// src/models/FilterPresetStore.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original file. See FilterPresetStore.h for full header.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-05-02 — Original implementation for NereusSDR by J.J. Boyd
//                 (KG4VCF), with AI-assisted authoring via Anthropic
//                 Claude Code (Stage C2 filter preset editor).
//   2026-09-24 - iPhone app Task 19 (R-IOS-06, D40): followStationSetting()
//                 so a remote window's presets follow the Core's. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-10-26: CW transmit, followCwPitch and the CWPitch key in
//                 followStationSetting (R-CW-28). J.J. Boyd (KG4VCF),
//                 AI-assisted via Claude Code.
//   2026-10-26: CW transmit, followCwPitch recenters each overridden CW slot
//                 on the new pitch keeping its width, as Thetis does
//                 (R-CW-28, D8). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include "FilterPresetStore.h"
#include "SliceModel.h"
#include "core/AppSettings.h"

#include <QList>
#include <optional>

namespace NereusSDR {

// ── Construction ──────────────────────────────────────────────────────────────

FilterPresetStore::FilterPresetStore(QObject* parent)
    : QObject(parent)
{
}

// ── Static helpers ────────────────────────────────────────────────────────────

QString FilterPresetStore::slotKey(DSPMode mode, int slot)
{
    // e.g. "filters/USB/3"
    return QStringLiteral("filters/%1/%2").arg(SliceModel::modeName(mode)).arg(slot);
}

QString FilterPresetStore::modePrefix(DSPMode mode)
{
    // e.g. "filters/USB"
    return QStringLiteral("filters/%1").arg(SliceModel::modeName(mode));
}

void FilterPresetStore::persistPreset(DSPMode mode, int slot, const FilterPreset& p)
{
    auto& s = AppSettings::instance();
    const QString prefix = slotKey(mode, slot);
    s.setValue(prefix + QStringLiteral("/name"), p.name);
    s.setValue(prefix + QStringLiteral("/low"),  QString::number(p.low));
    s.setValue(prefix + QStringLiteral("/high"), QString::number(p.high));
}

void FilterPresetStore::clearSlot(DSPMode mode, int slot)
{
    auto& s = AppSettings::instance();
    const QString prefix = slotKey(mode, slot);
    s.remove(prefix + QStringLiteral("/name"));
    s.remove(prefix + QStringLiteral("/low"));
    s.remove(prefix + QStringLiteral("/high"));
}

void FilterPresetStore::clearMode(DSPMode mode)
{
    // Clear all 10 possible slots for this mode.
    // (We always use at most 10 slots, matching Thetis F1..F10.)
    for (int slot = 0; slot < 10; ++slot) {
        clearSlot(mode, slot);
    }
}

std::optional<FilterPreset> FilterPresetStore::loadSlot(DSPMode mode, int slot)
{
    auto& s = AppSettings::instance();
    const QString prefix = slotKey(mode, slot);
    const QString nameKey = prefix + QStringLiteral("/name");
    const QString lowKey  = prefix + QStringLiteral("/low");
    const QString highKey = prefix + QStringLiteral("/high");

    // A slot is considered overridden only if all three keys are present.
    if (!s.contains(nameKey) || !s.contains(lowKey) || !s.contains(highKey)) {
        return std::nullopt;
    }

    FilterPreset p;
    p.name = s.value(nameKey).toString();
    bool lowOk = false, highOk = false;
    p.low  = s.value(lowKey).toString().toInt(&lowOk);
    p.high = s.value(highKey).toString().toInt(&highOk);
    if (!lowOk || !highOk) {
        return std::nullopt;
    }
    return p;
}

// ── defaultPreset ─────────────────────────────────────────────────────────────

// Default preset names — "F1".."F10" — matching Thetis filter slot labels.
// (Thetis uses "F1"–"F10" for the filter bank buttons.)
static QString defaultPresetName(int slot)
{
    // slot is 0-based; label is F1..F10
    return QStringLiteral("F%1").arg(slot + 1);
}

FilterPreset FilterPresetStore::defaultPreset(DSPMode mode, int slot)
{
    // Delegate to SliceModel::presetsForMode — the existing Thetis-verbatim
    // port (console.cs:5180-5575 [v2.10.3.13]).
    const auto pairs = SliceModel::presetsForMode(mode);
    FilterPreset p;
    p.name = defaultPresetName(slot);
    if (slot >= 0 && slot < pairs.size()) {
        p.low  = pairs[slot].first;
        p.high = pairs[slot].second;
    } else {
        // Slot out of range for this mode — return a passthrough.
        p.low  = 100;
        p.high = 3000;
    }
    return p;
}

// ── presetsForMode ────────────────────────────────────────────────────────────

QList<FilterPreset> FilterPresetStore::presetsForMode(DSPMode mode) const
{
    const auto defaults = SliceModel::presetsForMode(mode);
    const int count = qMin(defaults.size(), 10);

    QList<FilterPreset> result;
    result.reserve(count);

    for (int i = 0; i < count; ++i) {
        auto override = loadSlot(mode, i);
        if (override.has_value()) {
            result.append(override.value());
        } else {
            FilterPreset p;
            p.name = defaultPresetName(i);
            p.low  = defaults[i].first;
            p.high = defaults[i].second;
            result.append(p);
        }
    }
    return result;
}

// ── setPreset ─────────────────────────────────────────────────────────────────

void FilterPresetStore::setPreset(DSPMode mode, int slot, const FilterPreset& p)
{
    const auto defaults = SliceModel::presetsForMode(mode);
    if (slot < 0 || slot >= defaults.size()) {
        return;
    }
    persistPreset(mode, slot, p);
    emit presetsChanged(mode);
}

// ── setPresetsForMode ─────────────────────────────────────────────────────────

void FilterPresetStore::setPresetsForMode(DSPMode mode, const QList<FilterPreset>& presets)
{
    // Clear all existing overrides for this mode first, then persist each new preset.
    clearMode(mode);
    const int count = qMin(presets.size(), 10);
    for (int i = 0; i < count; ++i) {
        persistPreset(mode, i, presets[i]);
    }
    emit presetsChanged(mode);
}

// ── resetPreset ───────────────────────────────────────────────────────────────

void FilterPresetStore::resetPreset(DSPMode mode, int slot)
{
    const auto defaults = SliceModel::presetsForMode(mode);
    if (slot < 0 || slot >= defaults.size()) {
        return;
    }
    clearSlot(mode, slot);
    emit presetsChanged(mode);
}

// ── resetMode ─────────────────────────────────────────────────────────────────

void FilterPresetStore::resetMode(DSPMode mode)
{
    clearMode(mode);
    emit presetsChanged(mode);
}

// ── resetAll ──────────────────────────────────────────────────────────────────

void FilterPresetStore::resetAll()
{
    // Iterate every DSPMode value (LSB..DRM = 0..11).
    static constexpr DSPMode kAllModes[] = {
        DSPMode::LSB, DSPMode::USB, DSPMode::DSB,
        DSPMode::CWL, DSPMode::CWU, DSPMode::FM,
        DSPMode::AM,  DSPMode::DIGU, DSPMode::SPEC,
        DSPMode::DIGL, DSPMode::SAM, DSPMode::DRM
    };
    for (DSPMode m : kAllModes) {
        clearMode(m);
        emit presetsChanged(m);
    }
}

// ── followStationSetting ──────────────────────────────────────────────────────

void FilterPresetStore::followStationSetting(const QString& key)
{
    // All declared modes (resetAll() above covers only the 12
    // WDSP modes; a snapshot can carry RADE presets too).
    constexpr int kModeCount = static_cast<int>(DSPMode::RADE2_L) + 1;
    if (key.isEmpty()) {
        for (int id = 0; id < kModeCount; ++id) {
            emit presetsChanged(static_cast<DSPMode>(id));
        }
        return;
    }
    // R-CW-28: the CW default slots are built from the Core's CW pitch.
    if (key.compare(QLatin1String("CWPitch"), Qt::CaseInsensitive) == 0) {
        emit presetsChanged(DSPMode::CWL);
        emit presetsChanged(DSPMode::CWU);
        return;
    }
    // "filters/<mode>/<slot>/<field>"
    const QStringList parts = key.split(QLatin1Char('/'));
    if (parts.size() < 2 || parts.first() != QLatin1String("filters")) {
        return;
    }
    const DSPMode mode = SliceModel::modeFromName(parts.at(1));
    if (SliceModel::modeName(mode) != parts.at(1)) {
        return;  // not a mode this store keeps presets for
    }
    emit presetsChanged(mode);
}

// ── followCwPitch ─────────────────────────────────────────────────────────────

void FilterPresetStore::followCwPitch(int oldPitchHz, int newPitchHz)
{
    if (oldPitchHz == newPitchHz) {
        return;
    }
    for (DSPMode mode : {DSPMode::CWL, DSPMode::CWU}) {
        for (int slot = 0; slot < 10; ++slot) {
            auto override = loadSlot(mode, slot);
            if (!override.has_value()) {
                continue;
            }
            FilterPreset p = override.value();
            SliceModel::recenterCwFilterOnPitch(p.low, p.high, mode, newPitchHz);
            persistPreset(mode, slot, p);
        }
        emit presetsChanged(mode);
    }
}

// ── closestPreset ─────────────────────────────────────────────────────────────

int FilterPresetStore::closestPreset(const QList<FilterPreset>& presets, int low, int high)
{
    int closest = -1;
    int closestOff = 0;
    for (int i = 0; i < presets.size(); ++i) {
        const int lowOff = qAbs(low - presets[i].low);
        const int highOff = qAbs(high - presets[i].high);
        if (lowOff > kPresetMatchHz || highOff > kPresetMatchHz) {
            continue;
        }
        if (closest < 0 || lowOff + highOff < closestOff) {
            closest = i;
            closestOff = lowOff + highOff;
        }
    }
    return closest;
}

} // namespace NereusSDR
