// =================================================================
// src/core/RadioRows.h  (NereusSDR)
// =================================================================
//
// NereusSDR-original: no Thetis or AetherSDR upstream.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Radio lists name the model and show a typed-in radio once.
//                 Idea by Joe Torrey (WD5Y). Written for NereusSDR by J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-26 - shownStationName(), the same for a Core's radio. J.J. Boyd
//                 (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#pragma once

#include "core/AppSettings.h"
#include "core/HpsdrModel.h"
#include "core/NereusCoreExport.h"
#include "core/RadioDiscovery.h"

#include <QList>
#include <QString>

#include <optional>

namespace NereusSDR {

// What a radio list shows for a radio, shared by every list on this computer.
//
// A radio typed in by address is saved without a MAC. Once a radio answers
// from exactly that address and port, the MAC it reports is remembered on
// the entry, and from then on that MAC, and nothing else, ties the entry to
// the radio on the network. This is for showing and connecting only: no
// saved entry is removed, and no settings move from one key to another.
class NEREUS_CORE_EXPORT RadioRows {
public:
    // The operator's name for the radio, or its model when it has none. The
    // name a reply carries is the board's, which several models share.
    static QString shownName(const RadioInfo& radio, HPSDRModel chosen);
    // The same for a Core's radio, from the name, board and model the Core
    // reports. A Core that does not report its model keeps `name`.
    static QString shownStationName(const QString& name, HPSDRHW board, HPSDRModel model);

    // Remembers `reported`'s MAC on the typed-in entry it answers for, when
    // only one can be meant: a scan reply does not say which port was asked,
    // so an entry with a port of its own is left to rememberAnswer(). An
    // entry keeps the first MAC. Returns true when an entry changed; the
    // caller saves the file.
    static bool rememberReportedMac(const RadioInfo& reported);
    // The same for the entry `key`, whose own address and port were asked
    // (RadioIdentityCheck).
    static void rememberAnswer(const QString& key, const RadioInfo& reported);

    // The typed-in entry that is this radio, if exactly one is and the
    // radio has no saved entry of its own.
    static std::optional<SavedRadio> typedInEntryFor(const QList<SavedRadio>& saved,
                                                     const QString& reportedMac);

    // `reported` as its row: the key and name of its saved entry, with the
    // address and state it reports now.
    static RadioInfo rowFor(const QList<SavedRadio>& saved, const RadioInfo& reported);

    // Another radio answers at a typed-in entry's address: its MAC is not
    // the one the entry remembers.
    static bool isAnotherRadioAt(const SavedRadio& entry, const RadioInfo& reported);
};

} // namespace NereusSDR
