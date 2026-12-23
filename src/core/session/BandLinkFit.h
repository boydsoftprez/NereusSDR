#pragma once
// no-port-check: NereusSDR-original.
// =================================================================
// src/core/session/BandLinkFit.h  (NereusSDR)
// =================================================================
//
// 2 m on the station link (JJ's ruling 2026-09-28: "Yes 2 meters is its own
// band"; R-IOS-26, R-R3-49).
//
// Band::Band2m is 27 on the link, appended after every band that existed
// before it, so no existing band's number moves. A peer built before it
// knows no band 27 (its enum domain refuses one) and holds per-band lists
// of 14 bands, so the link's rule applies: older peers see exactly the
// wire they were built for (link document, section 17). A client that
// knows 2 m declares the hello feature `band2m` 1; a Core that knows it
// advertises `band2mVersion` 1 (link document, sections 6.1 and 6.3).
//
//   forPeerWithout2m    what the Core sends a peer that did not declare
//                       band2m: every 2 m band number reads GEN (11), as
//                       2 m always has for it; 2 m's entry is left out of
//                       the catalogue's `bands`, out of the per-band watts
//                       maps and off the per-band antenna lists.
//   forStationWithout2m what a window writes to a Core without
//                       band2mVersion: the per-band watts maps and antenna
//                       lists without their 2 m entry, as that Core reads
//                       them. A window never sends band 27 itself to such a
//                       Core; its 2 m controls say why they cannot.
//
// The transverters' bands came after 2 m, so a peer without 2 m knows none
// of them: their list and map entries are left out with 2 m's.
//
// A peer that knows 2 m but not the transverters (no hello feature
// `transverters`) is the same case one step on, and so is every peer while
// the Core does not offer them:
//
//   forPeerWithoutTransverters    band numbers 28..41 read the band the
//                       transverter covers (2 m for 144 MHz, else GEN);
//                       their entries are left out of the antenna lists (15
//                       entries), the watts maps, the PA profile strings
//                       (171 fields), the catalogue's `bands`, the band
//                       stack, the tune memories and the settings.
//   forStationWithoutTransverters a window's lists, maps and PA profile
//                       strings as a Core without transvertersVersion reads
//                       them.
//
// All return the wire unchanged when nothing in it names such a band.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-09-28: original implementation for NereusSDR by J.J. Boyd
//               (KG4VCF), 2 m as its own band (R-IOS-26, R-R3-49), with
//               AI-assisted implementation via Anthropic Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): a peer without 2 m gets no
//               transverter entries either. J.J. Boyd (KG4VCF),
//               AI-assisted via Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): the hello feature, what a peer
//               and a Core without them read, and the PA profile string both
//               ways. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// =================================================================

#include <QByteArray>
#include <QString>

#include <array>

#include "core/NereusCoreExport.h"
#include "models/Band.h"

namespace NereusSDR::BandLinkFit {

/// The hello feature a client declares when it knows the 2 m band.
inline constexpr const char* kFeature = "band2m";
/// 2 m's band number on the link (Band::Band2m).
inline constexpr int k2mNumber = 27;
/// What a peer without 2 m reads in its place (Band::GEN).
inline constexpr int kGenNumber = 11;
/// The number of per-band antenna entries a peer without 2 m reads.
inline constexpr int kListEntriesWithout2m = 14;

/// The Core's encoded message for a peer that did not declare band2m.
QByteArray forPeerWithout2m(const QByteArray& wire);

/// A window's encoded message for a Core without band2mVersion.
QByteArray forStationWithout2m(const QByteArray& wire);

/// The hello feature a client declares when it knows the transverters.
inline constexpr const char* kTransvertersFeature = "transverters";

/// The band number an older peer reads for each transverter slot.
using StandInBands = std::array<int, kTransverterCount>;

/// The Core's encoded message for a peer that did not declare transverters.
/// Run before forPeerWithout2m, which reads a stand-in 2 m as GEN.
NEREUS_CORE_EXPORT QByteArray forPeerWithoutTransverters(const QByteArray& wire,
                                                         const StandInBands& standIns);

/// A window's encoded message for a Core without transvertersVersion.
NEREUS_CORE_EXPORT QByteArray forStationWithoutTransverters(const QByteArray& wire);

/// A setting that belongs to one transverter: the table's own keys and any
/// per-band key of VHF0..VHF13.
NEREUS_CORE_EXPORT bool isTransverterSettingsKey(const QString& key);

/// A PA profile string as it was before the transverter rows (171 fields).
/// Any other string comes back as it is.
NEREUS_CORE_EXPORT QString paProfileWithoutTransverters(const QString& profile);

/// An older peer's 171-field profile with the transverter rows of the one the
/// Core stores. `written` comes back as it is when either is another form.
NEREUS_CORE_EXPORT QString paProfileKeepingTransverters(const QString& stored,
                                                        const QString& written);

} // namespace NereusSDR::BandLinkFit
