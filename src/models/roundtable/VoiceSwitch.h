#pragma once
// no-port-check: NereusSDR-original.
// =================================================================
// src/models/roundtable/VoiceSwitch.h  (NereusSDR)
// =================================================================
//
// Roundtable's digital voice names, and the rule behind the button that moves
// a slice to the talker's mode (digital voice design 8.2 and 8.3, R-DV-12 and
// R-DV-13). No screen code: the window asks, draws the answer and acts on it.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - New for NereusSDR by J.J. Boyd (KG4VCF), with AI-assisted
//                implementation via Anthropic Claude Code.
// =================================================================

#include "core/NereusCoreExport.h"
#include "core/WdspTypes.h"

#include <QString>
#include <QStringList>

#include <functional>

namespace NereusSDR {

/// The digital voice families: every digital voice mode on one frequency and
/// sideband is in one group.
NEREUS_CORE_EXPORT bool isDigitalVoiceFamily(const QString& family);

/// `wireName` when it is one of the five this version knows and it can be sent
/// on `family`'s sideband, else empty. Names come from other stations: anything
/// not known here is treated as not sent, and is never shown.
NEREUS_CORE_EXPORT QString knownVoiceName(const QString& wireName, const QString& family);

/// "NORA V2" for "NORAV2". "FreeDV" for an empty or unknown name.
NEREUS_CORE_EXPORT QString voiceDisplayName(const QString& wireName);

/// The six names in the order lists show them, FreeDV last.
NEREUS_CORE_EXPORT const QStringList& voiceDisplayOrder();

/// What the button needs to know.
struct VoiceSwitchInput {
    // The one other station talking at the frequency shown.
    bool otherTalking = false;  // false for nobody, you, a double, an unknown signal, or a dropped link
    QString talker;
    QString voice;   // as the wire names it; may be empty or unknown
    QString family;  // "fdvu" or "fdvl"
    qint64 talkerHz = 0;
    // The operator's slice in this window.
    bool hasSlice = false;
    QString sliceName;
    DSPMode sliceMode = DSPMode::USB;
    int radeReceivePolicy = 0;  // SliceModel::radeReceivePolicy()
    qint64 sliceHz = 0;
    bool transmitting = false;
    bool locked = false;
    bool listenOnly = false;    // someone else controls the slice
    bool connected = true;
    std::function<bool(DSPMode)> coreOffers;  // RadioModel::coreOffersMode; unset offers all
};

/// The button. Not shown: the usual "Tune slice A here" keeps its place.
struct VoiceSwitch {
    bool shown = false;
    bool enabled = false;
    QString text;
    QString tip;  // what it does, or why it cannot
    DSPMode target = DSPMode::USB;
    qint64 hz = 0;  // where the talker is
};

/// Shown when one other station is talking in a known digital voice mode the
/// slice would not hear. The answer changes a mode and a frequency, never who
/// transmits.
NEREUS_CORE_EXPORT VoiceSwitch voiceSwitchFor(const VoiceSwitchInput& input);

} // namespace NereusSDR
