// no-port-check: AetherSDR-derived NereusSDR file. The spot mode resolver is
// ported from AetherSDR src/core/SpotModeResolver.{h,cpp} [@1e0718ad].
// Registered in docs/attribution/aethersdr-reconciliation.md.

// SPDX-License-Identifier: GPL-3.0-or-later
//
// =================================================================
// src/models/SpotModeResolver.cpp  (NereusSDR)
// =================================================================
//
// Ported from AetherSDR src/core/SpotModeResolver.cpp [@1e0718ad].
//   Copyright (C) 2024-2026  Jeremy (KK7GWY) / AetherSDR contributors
//       per https://github.com/ten9876/AetherSDR (GPLv3; see LICENSE
//       and About dialog for the live contributor list)
//
// See SpotModeResolver.h for the Modification history (NereusSDR).
// =================================================================

#include "models/SpotModeResolver.h"

#include "models/SpotModel.h"

#include <QMap>
#include <QSet>
#include <QStringList>

namespace NereusSDR::SpotModeResolver {

namespace {

// From AetherSDR src/core/SpotModeResolver.cpp:11-19 [@1e0718ad].
const QSet<QString>& knownSpotModes()
{
    static const QSet<QString> kSet = {
        "CW", "SSB", "USB", "LSB", "AM", "FM", "FT8", "FT4",
        "JS8", "RTTY", "PSK31", "PSK63", "PSK", "OLIVIA",
        "JT65", "JT9", "SAM", "NFM", "DIGU", "DIGL"
    };
    return kSet;
}

// From AetherSDR src/core/SpotModeResolver.cpp:21-34 [@1e0718ad].
const QMap<QString, QString>& spotToRadioModeMap()
{
    static const QMap<QString, QString> kMap = {
        {"CW", "CW"}, {"CWL", "CW"}, {"CWU", "CW"},
        {"USB", "USB"}, {"LSB", "LSB"},
        {"FT8", "DIGU"}, {"FT4", "DIGU"}, {"JS8", "DIGU"},
        {"PSK31", "DIGU"}, {"PSK63", "DIGU"}, {"PSK", "DIGU"},
        {"OLIVIA", "DIGU"}, {"JT65", "DIGU"}, {"JT9", "DIGU"},
        {"RTTY", "DIGL"},
        {"AM", "AM"}, {"SAM", "SAM"},
        {"FM", "FM"}, {"NFM", "NFM"},
    };
    return kMap;
}

} // namespace

// From AetherSDR src/core/SpotModeResolver.cpp:38-47 [@1e0718ad].
QString extractSpotModeFromComment(const QString& comment)
{
    const auto& known = knownSpotModes();
    QStringList words = comment.split(' ', Qt::SkipEmptyParts);
    if (!words.isEmpty() && known.contains(words.first().toUpper())) {
        return words.first().toUpper();
    }
    if (!words.isEmpty() && known.contains(words.last().toUpper())) {
        return words.last().toUpper();
    }
    return {};
}

// From AetherSDR src/core/SpotModeResolver.cpp:49-68 [@1e0718ad].
QString inferSpotModeFromBand(double f)
{
    if ((f >= 1.800 && f < 1.850) || (f >= 3.500 && f < 3.600) ||
        (f >= 7.000 && f < 7.050) || (f >= 10.100 && f < 10.140) ||
        (f >= 14.000 && f < 14.070) || (f >= 18.068 && f < 18.095) ||
        (f >= 21.000 && f < 21.070) || (f >= 24.890 && f < 24.920) ||
        (f >= 28.000 && f < 28.070) || (f >= 50.000 && f < 50.100)) {
        return "CW";
    }
    if ((f >= 1.840 && f < 1.850) || (f >= 3.570 && f < 3.600) ||
        (f >= 7.040 && f < 7.050) || (f >= 10.130 && f < 10.150) ||
        (f >= 14.070 && f < 14.100) || (f >= 18.095 && f < 18.110) ||
        (f >= 21.070 && f < 21.100) || (f >= 24.915 && f < 24.930) ||
        (f >= 28.070 && f < 28.150)) {
        return "DIGU";
    }
    if (f >= 10.0) {
        return "USB";
    }
    if (f >= 1.8) {
        return "LSB";
    }
    return {};
}

// From AetherSDR src/core/SpotModeResolver.cpp:70-78 [@1e0718ad].
QString mapSpotModeToRadioMode(const QString& spotMode, double rxFreqMhz)
{
    const auto& map = spotToRadioModeMap();
    if (map.contains(spotMode)) {
        return map.value(spotMode);
    }
    if (spotMode == "SSB") {
        return (rxFreqMhz >= 10.0) ? "USB" : "LSB";
    }
    return {};
}

// From AetherSDR src/core/SpotModeResolver.cpp:80-92 [@1e0718ad].
QString resolveSpotRadioMode(const QString& explicitMode,
                             const QString& comment,
                             double rxFreqMhz)
{
    QString spotMode = explicitMode.toUpper().trimmed();
    if (spotMode.isEmpty()) {
        spotMode = extractSpotModeFromComment(comment);
    }
    if (spotMode.isEmpty()) {
        spotMode = inferSpotModeFromBand(rxFreqMhz);
    }
    if (spotMode.isEmpty()) {
        return {};
    }
    return mapSpotModeToRadioMode(spotMode, rxFreqMhz);
}

// NereusSDR: AetherSDR's spot click sets a radio mode name on a FlexRadio
// slice; a NereusSDR slice takes a DSPMode. See the header.
std::optional<DSPMode> dspModeForSpot(const SpotData& spot)
{
    // FreeDV uses USB on every band (freedv/freedv-gui USER_MANUAL.md:314
    // [@810f8ae]). Keep explicit sidebands. Unlike AetherSDR's analog
    // band rule, this decision does not depend on the dial frequency.
    const QString mode = spot.mode.trimmed().toUpper();
    const bool freeDv = spot.source == QLatin1String("FreeDV");
    if (freeDv || mode.startsWith(QLatin1String("RADE"))) {
        // Reporter puts its waveform first, then an optional grid
        // (FreeDVReporterClient.cpp:977,1054). Never scan arbitrary prose.
        // RADEV1/RADEV2: freedv/freedv-gui src/freedv_interface.cpp:48-51 [@810f8ae].
        const bool explicitLower = mode == QLatin1String("LSB") || mode == QLatin1String("DIGL");
        const bool explicitUpper = mode == QLatin1String("USB") || mode == QLatin1String("DIGU");
        const QString waveform = freeDv && (mode.isEmpty() || explicitLower || explicitUpper)
            ? spot.comment.section(QLatin1Char(' '), 0, 0, QString::SectionSkipEmpty).toUpper()
            : mode;
        const bool v2 = waveform == QLatin1String("RADE2") || waveform == QLatin1String("RADEV2")
            || waveform == QLatin1String("RADE2-U") || waveform == QLatin1String("RADE2-L");
        const bool reportedLower = waveform == QLatin1String("RADE-L") || waveform == QLatin1String("RADE2-L")
            || waveform == QLatin1String("LSB") || waveform == QLatin1String("DIGL");
        const bool lower = explicitLower || (!explicitUpper && reportedLower);
        if (v2) {
            return lower ? DSPMode::RADE2_L : DSPMode::RADE2_U;
        }
        if (freeDv || waveform == QLatin1String("RADE") || waveform == QLatin1String("RADEV1")
            || waveform == QLatin1String("RADE-U") || waveform == QLatin1String("RADE-L")) {
            return lower ? DSPMode::RADE_L : DSPMode::RADE_U;
        }
    }
    QString radioMode = resolveSpotRadioMode(spot.mode, spot.comment, spot.rxFreqMhz);
    // WSJT-X names modes the table above does not have (Q65, FST4). Those
    // spots go by the band plan, as they did while they carried no mode.
    if (radioMode.isEmpty() && spot.source == QLatin1String("WSJT-X")) {
        radioMode = resolveSpotRadioMode({}, spot.comment, spot.rxFreqMhz);
    }
    const bool upper = spot.rxFreqMhz >= 10.0;
    if (radioMode == QLatin1String("CW"))   { return upper ? DSPMode::CWU : DSPMode::CWL; }
    if (radioMode == QLatin1String("USB"))  { return DSPMode::USB; }
    if (radioMode == QLatin1String("LSB"))  { return DSPMode::LSB; }
    if (radioMode == QLatin1String("DIGU")) { return DSPMode::DIGU; }
    if (radioMode == QLatin1String("DIGL")) { return DSPMode::DIGL; }
    if (radioMode == QLatin1String("AM"))   { return DSPMode::AM; }
    if (radioMode == QLatin1String("SAM"))  { return DSPMode::SAM; }
    if (radioMode == QLatin1String("FM") || radioMode == QLatin1String("NFM")) {
        return DSPMode::FM;
    }
    return std::nullopt;
}

} // namespace NereusSDR::SpotModeResolver
