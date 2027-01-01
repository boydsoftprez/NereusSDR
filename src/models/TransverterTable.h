// =================================================================
// src/models/TransverterTable.h  (NereusSDR)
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
//   2026-12-23: Transverters (VHF0-VHF13): bandName, outsideRange and rangeHz,
//               for the band stack and band zoom. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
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

#pragma once

#include "core/BoardCapabilities.h"
#include "core/NereusCoreExport.h"
#include "core/RxJack.h"
#include "models/Band.h"

#include <QObject>
#include <QString>

#include <array>
#include <optional>
#include <utility>

namespace NereusSDR {

/// Where a transverter is driven from.
enum class TransmitThrough {
    XvtrOutput,     ///< The low-level transverter output, the radio's PA off.
    AntennaOutput,  ///< The IF band's transmit antenna, through the PA.
    ReceiveOnly     ///< Never transmits.
};

/// The name used in settings, for example "XvtrOutput".
NEREUS_CORE_EXPORT QString transmitThroughKey(TransmitThrough through);
NEREUS_CORE_EXPORT std::optional<TransmitThrough> transmitThroughFromKey(const QString& key);

/// One transverter. Frequencies in MHz are as the operator types them.
struct Transverter {
    bool used{false};      ///< The slot holds a transverter.
    bool enabled{false};   ///< Off keeps the settings but is never selected.
    QString name;          ///< 1 to 5 characters, upper case.
    double beginMhz{0.0};  ///< Range, inclusive at both ends.
    double endMhz{0.0};
    double loMhz{0.0};
    double loErrorKhz{0.0};  ///< -1000 to 1000, to 3 decimals.
    double rxGainDb{0.0};
    RxJack input{RxJack::SameAsIfBand};
    TransmitThrough txThrough{TransmitThrough::XvtrOutput};

    bool operator==(const Transverter&) const = default;
};

/// The radio's transverters. Main thread only. Values that belong to a band
/// (drive, power, output pins, attenuator, display) are not here: they are
/// in the per-band stores under bandForTransverterSlot(slot).
class NEREUS_CORE_EXPORT TransverterTable : public QObject {
    Q_OBJECT

public:
    static constexpr int kMaxNameLength = 5;
    // From Thetis Console/xvtr.cs:2794-2811 [v2.10.3.15] udLOError0 Maximum,
    // Minimum and DecimalPlaces.
    static constexpr double kMaxLoErrorKhz = 1000.0;
    static constexpr double kMinLoErrorKhz = -1000.0;

    explicit TransverterTable(QObject* parent = nullptr);

    /// An unused transverter for a slot out of range.
    const Transverter& slot(int slot) const;

    /// True when the radio has a transverter, on or off.
    bool anyUsed() const;

    /// Replaces the slot's transverter. The name is trimmed and put in upper
    /// case. Returns false and changes nothing when the slot is out of range,
    /// `value.used` is false (removeSlot frees a slot), the range is empty or
    /// backwards, the name is not 1 to 5 characters, the LO error is outside
    /// its limits, a number is not finite, or it is enabled and the radio
    /// (setBoardCapabilities) cannot tune its IF.
    bool setSlot(int slot, const Transverter& value);

    /// Takes the lowest free slot, disabled, named "VHF<n>", with an empty
    /// range. Returns -1 when all are used.
    int addSlot();

    /// Frees the slot. The others keep theirs. Emits slotRemoved only.
    void removeSlot(int slot);

    /// `band` as the operator reads it: a transverter's own name (XVTR for one
    /// with none), any other band's label.
    QString bandName(Band band) const;

    /// True when the transverter is in use and its range leaves out `skyHz`.
    bool outsideRange(int slot, double skyHz) const;

    /// The range of the transverter whose band this is, low then high; none
    /// for any other band and for one that is not set up.
    std::optional<std::pair<double, double>> rangeHz(Band band) const;

    /// The transverter a frequency belongs to: `currentSlot` while it covers
    /// it, else none if `direct2mHolds` (a slice put on 2 m itself, still in
    /// 2 m), else the lowest enabled one that covers it, else -1.
    int selectFor(double skyHz, int currentSlot, bool direct2mHolds = false) const;

    /// The frequency the radio tunes for `skyHz`, and back. A free slot
    /// returns the frequency unchanged. Works for a disabled transverter.
    double toIfHz(int slot, double skyHz) const;
    double toSkyHz(int slot, double ifHz) const;

    /// What the slot's gain adds to a received level in dB: minus the gain,
    /// 0 for a free slot.
    double rxGainOffsetDb(int slot) const;

    /// True when the radio can receive the transverter's whole IF range.
    bool ifTunable(int slot, const BoardCapabilities& caps) const;

    /// The same for a transverter the table does not hold, one still being
    /// typed in.
    static double toIfHz(const Transverter& transverter, double skyHz);
    static double toSkyHz(const Transverter& transverter, double ifHz);
    static bool ifTunable(const Transverter& transverter, const BoardCapabilities& caps);

    /// The band the transverter's IF starts on: the Antenna Control row a
    /// transverter on the IF band's antenna uses.
    static Band ifBand(const Transverter& transverter);

    /// TUNE uses the transverter's own power.
    bool tunePowerFromTransverter() const { return m_tunePowerFromTransverter; }
    void setTunePowerFromTransverter(bool on);

    /// The radio setSlot and load check the IF against. Set before load.
    void setBoardCapabilities(const BoardCapabilities& caps) { m_caps = caps; }

    /// Replaces the table with the radio's saved one, and deletes the old
    /// Transverter page's rows. A transverter whose IF this radio cannot tune
    /// loads disabled. While Transverters is on the unbuilt list the table is
    /// emptied instead, and nothing is read, written or deleted. Emits
    /// slotChanged for each slot that differs, never slotRemoved.
    void load(const QString& mac);

    /// Writes the table to settings for the radio last loaded.
    void save() const;

    /// A remote window's copy: the Core's table as it sent it, checked there.
    /// Emits slotChanged for each slot that differs, never slotRemoved.
    void showStationTable(const std::array<Transverter, kTransverterCount>& table,
                          bool tunePowerFromTransverter);

    /// The radio last loaded, empty before the first and in a remote window.
    const QString& mac() const { return m_mac; }

signals:
    /// A field of the slot changed, or the slot was taken.
    void slotChanged(int slot);
    /// The operator removed the slot's transverter: its band's stored values
    /// go back to their defaults.
    void slotRemoved(int slot);
    void tunePowerFromTransverterChanged(bool on);

private:
    /// The whole table at once, so a listener never sees two mixed.
    void replaceSlots(std::array<Transverter, kTransverterCount> table);

    std::array<Transverter, kTransverterCount> m_slots{};
    bool m_tunePowerFromTransverter{false};
    BoardCapabilities m_caps;
    QString m_mac;
};

} // namespace NereusSDR
