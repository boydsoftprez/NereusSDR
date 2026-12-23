// =================================================================
// src/models/TransverterTable.cpp  (NereusSDR)
// =================================================================
//
// Ported from Thetis source:
//   Project Files/Source/Console/xvtr.cs, original licence from Thetis source is included below
//
// The radio's transverters: 14 fixed slots, slot n on band VHFn. The
// frequency lookup and the translation to the IF are Thetis's; the slots,
// the checks and the storage are NereusSDR's own.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-23: Transverters (VHF0-VHF13): bandName and outsideRange, for the
//               band stack. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-23: Transverters (VHF0-VHF13): anyUsed, for CAT and TCI. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): showStationTable, a remote window's
//               copy. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): ported GetRXGain. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): toSkyHz for one the table no longer
//               holds. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): the IF, its band and whether it
//               can be tuned, for one still being typed in. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): ported XVTRFreq and TranslateFreq
//               into the table of transverters. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
// =================================================================

// --- From xvtr.cs ---
//=================================================================
// xvtr.cs
//=================================================================
// PowerSDR is a C# implementation of a Software Defined Radio.
// Copyright (C) 2004-2009  FlexRadio Systems
// Copyright (C) 2010-2013  Doug Wigley
// This program is free software; you can redistribute it and/or
// modify it under the terms of the GNU General Public License
// as published by the Free Software Foundation; either version 2
// of the License, or (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program; if not, write to the Free Software
// Foundation, Inc., 59 Temple Place - Suite 330, Boston, MA  02111-1307, USA.
//
// You may contact us via email at: sales@flex-radio.com.
// Paper mail may be sent to: 
//    FlexRadio Systems
//    8900 Marybank Dr.
//    Austin, TX 78750
//    USA
//=================================================================
//
//============================================================================================//
// Dual-Licensing Statement (Applies Only to Author's Contributions, Richard Samphire MW0LGE) //
// ------------------------------------------------------------------------------------------ //
// For any code originally written by Richard Samphire MW0LGE, or for any modifications       //
// made by him, the copyright holder for those portions (Richard Samphire) reserves the       //
// right to use, license, and distribute such code under different terms, including           //
// closed-source and proprietary licences, in addition to the GNU General Public License      //
// granted above. Nothing in this statement restricts any rights granted to recipients under  //
// the GNU GPL. Code contributed by others (not Richard Samphire) remains licensed under      //
// its original terms and is not affected by this dual-licensing statement in any way.        //
// Richard Samphire can be reached by email at :  mw0lge@grange-lane.co.uk                    //
//============================================================================================//

#include "models/TransverterTable.h"

#include "core/AppSettings.h"
#include "core/UnbuiltFeatureList.h"
#include "models/SliceModel.h"

#include <QLocale>
#include <QRegularExpression>

#include <algorithm>
#include <cmath>
#include <utility>

namespace NereusSDR {

namespace {

constexpr double kHzPerMhz = 1.0e6;
constexpr double kHzPerKhz = 1.0e3;
constexpr double kLoErrorSteps = 1.0e3;  // 3 decimals

struct ThroughName {
    TransmitThrough through;
    const char*     key;
};
constexpr std::array<ThroughName, 3> kThroughNames{{
    {TransmitThrough::XvtrOutput,    "XvtrOutput"},
    {TransmitThrough::AntennaOutput, "AntennaOutput"},
    {TransmitThrough::ReceiveOnly,   "ReceiveOnly"},
}};

constexpr std::array<const char*, 10> kSlotFields{
    "Used", "Enabled", "Name", "BeginMhz", "EndMhz",
    "LoMhz", "LoErrorKhz", "RxGainDb", "Input", "TransmitThrough",
};

bool validSlot(int slot) { return slot >= 0 && slot < kTransverterCount; }

QString defaultName(int slot) { return bandLabel(bandForTransverterSlot(slot)); }

QString normalizedName(const QString& name) { return name.trimmed().toUpper(); }

bool validName(const QString& name)
{
    return !name.isEmpty() && name.size() <= TransverterTable::kMaxNameLength;
}

bool validLoError(double khz)
{
    return khz >= TransverterTable::kMinLoErrorKhz && khz <= TransverterTable::kMaxLoErrorKhz;
}

double roundedLoError(double khz) { return std::round(khz * kLoErrorSteps) / kLoErrorSteps; }

bool validRange(const Transverter& t) { return t.beginMhz < t.endMhz; }

bool allFinite(const Transverter& t)
{
    return std::isfinite(t.beginMhz) && std::isfinite(t.endMhz) && std::isfinite(t.loMhz)
        && std::isfinite(t.loErrorKhz) && std::isfinite(t.rxGainDb);
}

// Sky minus IF, in Hz.
double offsetHz(const Transverter& t)
{
    // From Thetis Console/xvtr.cs:5343-5345 [v2.10.3.15] TranslateFreq:
    //   return (double)(freq -
    //       (double)lo_offset[i].Value +
    //       ((double)lo_error[i].Value / 1000.0));
    return t.loMhz * kHzPerMhz - t.loErrorKhz * kHzPerKhz;
}

// Compared in MHz, as Thetis does: a whole number of Hz divided down is then
// the very number the operator typed, so both ends are inside.
// From Thetis Console/xvtr.cs:5320 [v2.10.3.15] XVTRFreq:
//   if(freq >= (double)begin[i].Value && freq <= (double)end[i].Value)
bool inRange(const Transverter& t, double skyHz)
{
    const double skyMhz = skyHz / kHzPerMhz;
    return skyMhz >= t.beginMhz && skyMhz <= t.endMhz;
}

bool covers(const Transverter& t, double skyHz)
{
    return t.used && t.enabled && inRange(t, skyHz);
}

bool ifRangeTunable(const Transverter& t, const BoardCapabilities& caps)
{
    if (!t.used || !validRange(t)) {
        return false;
    }
    const double lowHz  = std::round(t.beginMhz * kHzPerMhz - offsetHz(t));
    const double highHz = std::round(t.endMhz * kHzPerMhz - offsetHz(t));
    if (lowHz >= 0.0 && highHz <= SliceModel::kMaxReceiveFrequencyHz) {
        return true;
    }
    const std::optional<std::pair<double, double>> twoMeters = hamBandRangeHz(Band::Band2m);
    return caps.receives2m && twoMeters && lowHz >= twoMeters->first
        && highHz <= twoMeters->second;
}

QString tableKey(const QString& mac, const QString& field)
{
    return QStringLiteral("hardware/%1/Transverters/%2").arg(mac, field);
}

QString slotKey(const QString& mac, int slot, const char* field)
{
    return tableKey(mac, QStringLiteral("Slot%1/%2").arg(slot).arg(QLatin1String(field)));
}

QString boolText(bool on) { return on ? QStringLiteral("True") : QStringLiteral("False"); }

QString numberText(double value)
{
    return QString::number(value, 'g', QLocale::FloatingPointShortest);
}

Transverter readSlot(const QString& mac, int slot, const BoardCapabilities& caps)
{
    const AppSettings& settings = AppSettings::instance();
    const auto text = [&](const char* field) {
        return settings.value(slotKey(mac, slot, field)).toString();
    };
    const auto number = [&](const char* field) {
        const double value = text(field).toDouble();
        return std::isfinite(value) ? value : 0.0;
    };
    Transverter t;
    if (text("Used") != QLatin1String("True")) {
        return t;
    }
    t.used = true;
    t.name = normalizedName(text("Name"));
    if (!validName(t.name)) {
        t.name = defaultName(slot);
    }
    t.beginMhz   = number("BeginMhz");
    t.endMhz     = number("EndMhz");
    t.loMhz      = number("LoMhz");
    t.loErrorKhz = roundedLoError(number("LoErrorKhz"));
    if (!validLoError(t.loErrorKhz)) {
        t.loErrorKhz = 0.0;
    }
    t.rxGainDb  = number("RxGainDb");
    t.input     = jackFromKey(text("Input")).value_or(RxJack::SameAsIfBand);
    t.txThrough = transmitThroughFromKey(text("TransmitThrough"))
                      .value_or(TransmitThrough::XvtrOutput);
    t.enabled = text("Enabled") == QLatin1String("True") && ifRangeTunable(t, caps);
    return t;
}

// The rows of the page this table replaces. Nothing ever read them.
void deleteOldRows(const QString& mac)
{
    static const QRegularExpression oldRow(QStringLiteral("^xvtr/row\\d+/"));
    AppSettings& settings = AppSettings::instance();
    const QStringList keys = settings.hardwareValues(mac).keys();
    for (const QString& key : keys) {
        if (oldRow.match(key).hasMatch()) {
            settings.remove(QStringLiteral("hardware/%1/%2").arg(mac, key));
        }
    }
}

} // namespace

QString transmitThroughKey(TransmitThrough through)
{
    for (const ThroughName& entry : kThroughNames) {
        if (entry.through == through) {
            return QLatin1String(entry.key);
        }
    }
    return {};
}

std::optional<TransmitThrough> transmitThroughFromKey(const QString& key)
{
    for (const ThroughName& entry : kThroughNames) {
        if (key == QLatin1String(entry.key)) {
            return entry.through;
        }
    }
    return std::nullopt;
}

TransverterTable::TransverterTable(QObject* parent)
    : QObject(parent)
    , m_caps(BoardCapsTable::forBoard(HPSDRHW::Unknown))
{
}

const Transverter& TransverterTable::slot(int slot) const
{
    static const Transverter kUnused;
    return validSlot(slot) ? m_slots[static_cast<std::size_t>(slot)] : kUnused;
}

bool TransverterTable::anyUsed() const
{
    return std::any_of(m_slots.begin(), m_slots.end(),
                       [](const Transverter& transverter) { return transverter.used; });
}

bool TransverterTable::setSlot(int slot, const Transverter& value)
{
    if (!validSlot(slot) || !value.used || !allFinite(value) || !validRange(value)
        || !validLoError(value.loErrorKhz)) {
        return false;
    }
    Transverter next = value;
    next.name = normalizedName(value.name);
    next.loErrorKhz = roundedLoError(value.loErrorKhz);
    if (!validName(next.name) || (next.enabled && !ifRangeTunable(next, m_caps))) {
        return false;
    }
    Transverter& current = m_slots[static_cast<std::size_t>(slot)];
    if (current != next) {
        current = next;
        emit slotChanged(slot);
    }
    return true;
}

int TransverterTable::addSlot()
{
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        Transverter& entry = m_slots[static_cast<std::size_t>(slot)];
        if (!entry.used) {
            entry = Transverter{};
            entry.used = true;
            entry.name = defaultName(slot);
            emit slotChanged(slot);
            return slot;
        }
    }
    return -1;
}

void TransverterTable::removeSlot(int slot)
{
    if (!validSlot(slot) || !m_slots[static_cast<std::size_t>(slot)].used) {
        return;
    }
    m_slots[static_cast<std::size_t>(slot)] = Transverter{};
    emit slotRemoved(slot);
}

QString TransverterTable::bandName(Band band) const
{
    const int number = transverterSlotForBand(band);
    if (number < 0) {
        return bandLabel(band);
    }
    const QString& name = slot(number).name;
    return name.isEmpty() ? QStringLiteral("XVTR") : name;
}

std::optional<std::pair<double, double>> TransverterTable::rangeHz(Band band) const
{
    constexpr double kHzPerMhz = 1.0e6;
    const Transverter& transverter = slot(transverterSlotForBand(band));
    if (!transverter.used) {
        return std::nullopt;
    }
    return std::pair{std::round(transverter.beginMhz * kHzPerMhz),
                     std::round(transverter.endMhz * kHzPerMhz)};
}

bool TransverterTable::outsideRange(int slot, double skyHz) const
{
    const Transverter& transverter = this->slot(slot);
    return transverter.used && !inRange(transverter, skyHz);
}

int TransverterTable::selectFor(double skyHz, int currentSlot, bool direct2mHolds) const
{
    // NereusSDR's own: Thetis always takes the first row that covers the
    // frequency, so a second one with the same range could never be used.
    if (covers(slot(currentSlot), skyHz)) {
        return currentSlot;
    }
    if (direct2mHolds) {
        return -1;
    }
    // From Thetis Console/xvtr.cs:5314-5325 [v2.10.3.15] XVTRFreq. Thetis
    // walks 16 rows; only the first 14 have a band.
    for (int i = 0; i < kTransverterCount; ++i) {
        if (covers(slot(i), skyHz)) {
            return i;
        }
    }
    return -1;
}

// From Thetis Console/xvtr.cs:5336-5350 [v2.10.3.15] TranslateFreq. The
// caller names the transverter; Thetis finds it by frequency again.
double TransverterTable::toIfHz(int slot, double skyHz) const
{
    return toIfHz(this->slot(slot), skyHz);
}

double TransverterTable::toIfHz(const Transverter& transverter, double skyHz)
{
    return transverter.used ? skyHz - offsetHz(transverter) : skyHz;
}

Band TransverterTable::ifBand(const Transverter& transverter)
{
    return bandFromFrequency(std::round(toIfHz(transverter, transverter.beginMhz * kHzPerMhz)));
}

double TransverterTable::toSkyHz(int slot, double ifHz) const
{
    return toSkyHz(this->slot(slot), ifHz);
}

double TransverterTable::toSkyHz(const Transverter& transverter, double ifHz)
{
    return transverter.used ? ifHz + offsetHz(transverter) : ifHz;
}

double TransverterTable::rxGainOffsetDb(int slot) const
{
    // From Thetis xvtr.cs:5602-5607 [v2.10.3.15] (GetRXGain):
    //   ret_val = -(float)rx_gain[index].Value;
    // Subtracted from 0 so that no gain is 0, not -0, in TCI's text.
    const Transverter& transverter = this->slot(slot);
    return transverter.used ? 0.0 - transverter.rxGainDb : 0.0;
}

bool TransverterTable::ifTunable(int slot, const BoardCapabilities& caps) const
{
    return ifRangeTunable(this->slot(slot), caps);
}

bool TransverterTable::ifTunable(const Transverter& transverter, const BoardCapabilities& caps)
{
    return ifRangeTunable(transverter, caps);
}

void TransverterTable::setTunePowerFromTransverter(bool on)
{
    if (m_tunePowerFromTransverter == on) {
        return;
    }
    m_tunePowerFromTransverter = on;
    emit tunePowerFromTransverterChanged(on);
}

void TransverterTable::load(const QString& mac)
{
    std::array<Transverter, kTransverterCount> loaded{};
    bool tunePower = false;
    m_mac.clear();
    if (!mac.isEmpty() && UnbuiltFeatures::isBuilt(UnbuiltFeature::Transverters)) {
        m_mac = mac;
        deleteOldRows(mac);
        for (int slot = 0; slot < kTransverterCount; ++slot) {
            loaded[static_cast<std::size_t>(slot)] = readSlot(mac, slot, m_caps);
        }
        tunePower = AppSettings::instance()
                        .value(tableKey(mac, QStringLiteral("TunePowerFromTransverter")))
                        .toString() == QLatin1String("True");
    }
    replaceSlots(std::move(loaded));
    setTunePowerFromTransverter(tunePower);
}

void TransverterTable::replaceSlots(std::array<Transverter, kTransverterCount> table)
{
    std::swap(m_slots, table);
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        const auto index = static_cast<std::size_t>(slot);
        if (m_slots[index] != table[index]) {
            emit slotChanged(slot);
        }
    }
}

void TransverterTable::showStationTable(
    const std::array<Transverter, kTransverterCount>& table, bool tunePowerFromTransverter)
{
    replaceSlots(table);
    setTunePowerFromTransverter(tunePowerFromTransverter);
}

void TransverterTable::save() const
{
    if (m_mac.isEmpty() || !UnbuiltFeatures::isBuilt(UnbuiltFeature::Transverters)) {
        return;
    }
    AppSettings& settings = AppSettings::instance();
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        const Transverter& t = m_slots[static_cast<std::size_t>(slot)];
        if (!t.used) {
            for (const char* field : kSlotFields) {
                const QString key = slotKey(m_mac, slot, field);
                if (settings.contains(key)) {
                    settings.remove(key);
                }
            }
            continue;
        }
        const std::array<QString, kSlotFields.size()> values{
            boolText(true),
            boolText(t.enabled),
            t.name,
            numberText(t.beginMhz),
            numberText(t.endMhz),
            numberText(t.loMhz),
            numberText(t.loErrorKhz),
            numberText(t.rxGainDb),
            jackKey(t.input),
            transmitThroughKey(t.txThrough),
        };
        for (std::size_t i = 0; i < kSlotFields.size(); ++i) {
            settings.setValue(slotKey(m_mac, slot, kSlotFields[i]), values[i]);
        }
    }
    const QString tuneKey = tableKey(m_mac, QStringLiteral("TunePowerFromTransverter"));
    if (m_tunePowerFromTransverter || settings.contains(tuneKey)) {
        settings.setValue(tuneKey, boolText(m_tunePowerFromTransverter));
    }
}

} // namespace NereusSDR
