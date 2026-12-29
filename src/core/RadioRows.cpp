// =================================================================
// src/core/RadioRows.cpp  (NereusSDR)
// =================================================================
//
// NereusSDR-original: no Thetis or AetherSDR upstream.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25 - Radio lists name the model and show a typed-in radio once.
//                 Idea by Joe Torrey (WD5Y). Written for NereusSDR by J.J.
//                 Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// =================================================================

#include "core/RadioRows.h"

#include "core/BoardCapabilities.h"
#include "core/HardwareProfile.h"

namespace NereusSDR {

namespace {

bool sameMac(const QString& a, const QString& b)
{
    const QString left = AppSettings::normalizedRadioMac(a);
    return !left.isEmpty() && left == AppSettings::normalizedRadioMac(b);
}

// Saved without a MAC (AddCustomRadioDialog's key for it).
bool isTypedIn(const SavedRadio& saved)
{
    return saved.info.macAddress.startsWith(QLatin1String("MANUAL:"));
}

bool answersAt(const SavedRadio& entry, const RadioInfo& reported)
{
    return !entry.info.address.isNull() && entry.info.address.isEqual(reported.address)
        && entry.info.port == reported.port;
}

// What the entry already says about its board, when something does.
bool boardAgrees(const SavedRadio& entry, const RadioInfo& reported)
{
    if (entry.info.modelOverride != HPSDRModel::FIRST) {
        return compatibleModels(reported.boardType).contains(entry.info.modelOverride);
    }
    return entry.info.firmwareVersion == 0 || entry.info.boardType == reported.boardType;
}

} // namespace

QString RadioRows::shownName(const RadioInfo& radio, HPSDRModel chosen)
{
    const QString board = QString::fromLatin1(BoardCapsTable::forBoard(radio.boardType).displayName);
    if (!radio.name.isEmpty() && radio.name != board) { return radio.name; }
    if (chosen == HPSDRModel::FIRST) {
        if (radio.boardType == HPSDRHW::Unknown) { return radio.displayName(); }
        chosen = defaultModelForBoard(radio.boardType);
    }
    return QString::fromLatin1(displayName(chosen));
}

QString RadioRows::shownStationName(const QString& name, HPSDRHW board, HPSDRModel model)
{
    if (model == HPSDRModel::FIRST) { return name; }
    RadioInfo radio;
    radio.name = name;
    radio.boardType = board;
    return shownName(radio, model);
}

bool RadioRows::rememberReportedMac(const RadioInfo& reported)
{
    if (AppSettings::normalizedRadioMac(reported.macAddress).isEmpty()) { return false; }
    AppSettings& settings = AppSettings::instance();
    std::optional<SavedRadio> only;
    const QList<SavedRadio> radios = settings.savedRadios();
    for (const SavedRadio& entry : radios) {
        if (!isTypedIn(entry) || !entry.info.address.isEqual(reported.address)) { continue; }
        if (only) { return false; }   // two at one address: not certain which
        only = entry;
    }
    if (!only || !only->reportedMac.isEmpty() || !answersAt(*only, reported)
        || !boardAgrees(*only, reported)) { return false; }
    settings.setRadioReportedMac(only->info.macAddress, reported.macAddress);
    return true;
}

void RadioRows::rememberAnswer(const QString& key, const RadioInfo& reported)
{
    AppSettings& settings = AppSettings::instance();
    const auto entry = settings.savedRadio(key);
    if (!entry || !isTypedIn(*entry) || !entry->reportedMac.isEmpty() || !boardAgrees(*entry, reported)
        || AppSettings::normalizedRadioMac(reported.macAddress).isEmpty()) { return; }
    settings.setRadioReportedMac(key, reported.macAddress);
}

std::optional<SavedRadio> RadioRows::typedInEntryFor(const QList<SavedRadio>& saved,
                                                     const QString& reportedMac)
{
    std::optional<SavedRadio> found;
    for (const SavedRadio& entry : saved) {
        if (sameMac(entry.info.macAddress, reportedMac)) { return std::nullopt; }
        if (!isTypedIn(entry) || !sameMac(entry.reportedMac, reportedMac)) { continue; }
        if (found) { return std::nullopt; }
        found = entry;
    }
    return found;
}

RadioInfo RadioRows::rowFor(const QList<SavedRadio>& saved, const RadioInfo& reported)
{
    RadioInfo row = reported;
    if (const auto entry = typedInEntryFor(saved, reported.macAddress)) {
        row.macAddress = entry->info.macAddress;
        row.name = entry->info.name;
        row.modelOverride = entry->info.modelOverride;
        // A reply never carries the port it was asked on.
        if (entry->info.address.isEqual(reported.address)) { row.port = entry->info.port; }
        return row;
    }
    for (const SavedRadio& entry : saved) {
        if (entry.info.macAddress == reported.macAddress && !entry.info.name.isEmpty()) {
            row.name = entry.info.name;
        }
    }
    return row;
}

bool RadioRows::isAnotherRadioAt(const SavedRadio& entry, const RadioInfo& reported)
{
    return isTypedIn(entry) && !entry.reportedMac.isEmpty() && answersAt(entry, reported)
        && !sameMac(entry.reportedMac, reported.macAddress);
}

} // namespace NereusSDR
