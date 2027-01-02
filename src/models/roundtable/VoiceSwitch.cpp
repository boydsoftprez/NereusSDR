// no-port-check: NereusSDR-original.
// =================================================================
// src/models/roundtable/VoiceSwitch.cpp  (NereusSDR)
// =================================================================
//
// See VoiceSwitch.h.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-31 - New for NereusSDR by J.J. Boyd (KG4VCF), with AI-assisted
//                implementation via Anthropic Claude Code.
// =================================================================

#include "models/roundtable/VoiceSwitch.h"

#include <optional>

namespace NereusSDR {

namespace {

// In the order lists show them. RADE also has a lower sideband form.
constexpr DSPMode kVoiceModes[] = {DSPMode::NORA2, DSPMode::PACE, DSPMode::MONDRIAN, DSPMode::RADE2_U, DSPMode::RADE_U};

// A receive policy counts versions, then sidebands, in threes: Auto first.
constexpr int kPolicySidebands = 3;
constexpr int kLastPolicy = 9;

std::optional<DSPMode> modeOf(const QString& wireName)
{
    for (const DSPMode mode : kVoiceModes) {
        if (!wireName.isEmpty() && digitalVoiceWireName(mode) == wireName) { return mode; }
    }
    return std::nullopt;
}

DSPMode lowerSidebandOf(DSPMode mode)
{
    return mode == DSPMode::RADE2_U ? DSPMode::RADE2_L : DSPMode::RADE_L;
}

// Whether a slice in this mode decodes `target`, wherever it is tuned.
bool hears(DSPMode sliceMode, int receivePolicy, DSPMode target)
{
    if (sliceMode == target) {
        // RADE can listen for another version or sideband than it sends.
        if (!isRadeDspMode(target) || receivePolicy <= 0) { return true; }
    }
    if (!isRadeDspMode(sliceMode) || !isRadeDspMode(target) || receivePolicy <= 0 || receivePolicy > kLastPolicy) {
        return false;
    }
    const int version = (receivePolicy - 1) / kPolicySidebands;
    const int sideband = (receivePolicy - 1) % kPolicySidebands;
    return (version == 0 || version == (isRade2DspMode(target) ? 2 : 1))
        && (sideband == 0 || sideband == (isRadeUpperDspMode(target) ? 1 : 2));
}

} // namespace

bool isDigitalVoiceFamily(const QString& family)
{
    return family == QLatin1String("fdvu") || family == QLatin1String("fdvl");
}

QString knownVoiceName(const QString& wireName, const QString& family)
{
    const std::optional<DSPMode> mode = modeOf(wireName);
    if (!mode || !isDigitalVoiceFamily(family)
        || (isNeuralVoiceDspMode(*mode) && family != QLatin1String("fdvu"))) {
        return {};
    }
    return wireName;
}

QString voiceDisplayName(const QString& wireName)
{
    const std::optional<DSPMode> mode = modeOf(wireName);
    return mode ? digitalVoiceDisplayName(*mode) : QStringLiteral("FreeDV");
}

const QStringList& voiceDisplayOrder()
{
    static const QStringList names = [] {
        QStringList list;
        for (const DSPMode mode : kVoiceModes) { list.append(digitalVoiceDisplayName(mode)); }
        list.append(voiceDisplayName({}));
        return list;
    }();
    return names;
}

VoiceSwitch voiceSwitchFor(const VoiceSwitchInput& input)
{
    VoiceSwitch result;
    const std::optional<DSPMode> named = modeOf(knownVoiceName(input.voice, input.family));
    if (!input.otherTalking || !input.hasSlice || !named || input.talkerHz <= 0) { return result; }
    const DSPMode target = isRadeDspMode(*named) && input.family == QLatin1String("fdvl") ? lowerSidebandOf(*named)
                                                                                           : *named;
    if (hears(input.sliceMode, input.radeReceivePolicy, target)) { return result; }

    const QString mode = digitalVoiceDisplayName(target);
    result.shown = true;
    result.target = target;
    result.hz = input.talkerHz;
    result.text = QStringLiteral("Switch slice %1 to %2").arg(input.sliceName, mode);
    if (!input.connected) {
        result.tip = QStringLiteral("No radio connected");
    } else if (input.transmitting) {
        result.tip = QStringLiteral("Not while you transmit");
    } else if (input.listenOnly) {
        result.tip = QStringLiteral("You are only listening to slice %1").arg(input.sliceName);
    } else if (input.locked) {
        result.tip = QStringLiteral("Slice %1 is locked").arg(input.sliceName);
    } else if (input.coreOffers && !input.coreOffers(target)) {
        result.tip = isRadeDspMode(target) ? QStringLiteral("This Core does not offer %1.").arg(mode)
                                           : digitalVoiceNeedsCoreUpdate(target);
    } else {
        result.enabled = true;
        const QString onAir = isRadeDspMode(target) && !isRadeUpperDspMode(target) ? mode + QStringLiteral(" LSB") : mode;
        result.tip = QStringLiteral("%1 is on %2. ").arg(input.talker, onAir)
            + (input.sliceHz == input.talkerHz ? QStringLiteral("This keeps your frequency and changes the mode.")
                                               : QStringLiteral("This tunes your slice there and changes the mode."));
    }
    return result;
}

} // namespace NereusSDR
