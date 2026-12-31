// NereusSDR for iOS: which setting keys the Core keeps and which each app keeps itself
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-12: Mirror ZeroBeatRIT and the Core's identity, Roundtable and slice
//   sample-rate ownership. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-25: the Roundtable/ prefix and its four device-own keys, as the Core's table.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-26: the NewSlice/ prefix (Setup > General > New Slice, Brian Sutton W4KZO's page),
//   as the Core's table. J.J. Boyd (KG4VCF), AI tooling Claude Code / Opus 5.5.
// 2026-12-14: Roundtable/ChatWindowGeometry (the desktop chat window's size) is
//   each device's own, as the Core's table. Brian Sutton (W4KZO), AI-assisted via Claude Code.
// 2026-12-16: Roundtable/MessagesAlertColor and Roundtable/ChatWindowTextScale are
//   each device's own, as the Core's table. Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
// 2026-12-18: Roundtable/ChatReadMarks (how far the desktop chat is read and cleared)
//   is each device's own, as the Core's table. Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.5.
// 2026-12-22: Roundtable/InspectorHeight (how tall the desktop inspector is) is each
//   device's own, as the Core's table. Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.6.
// 2026-12-23: the RxPluginState/ prefix (a receive plugin's saved state) stays on the
//   Core, as the Core's table. Brian Sutton (W4KZO), AI-assisted via Claude Code / Opus 5.6.

/// Whether a setting key is kept by the Core (station-scoped, proxied to
/// the app) or by each app itself (operator-local, never sent), by the
/// rules of link document section 8: keys the Core owns by code first, then
/// with a trailing `_<digits>` ignored, exact exception keys, prefixes and
/// whole keys, the first match winning. A key that matches nothing is kept
/// by each app. The conformance tests hold these tables to `surface.json`.
public enum SettingsScope: Sendable, Equatable {
    case station
    case operatorLocal

    /// The scope of `key`.
    public static func of(_ key: String) -> SettingsScope {
        if ownedByCoreCode(key) {
            return .station
        }
        let stripped = strippingPanSuffix(key)
        if let rule = exceptions.first(where: { $0.text == stripped }) {
            return rule.scope
        }
        if let rule = prefixes.first(where: { stripped.hasPrefix($0.text) }) {
            return rule.scope
        }
        if let rule = wholeKeys.first(where: { $0.text == stripped }) {
            return rule.scope
        }
        return .operatorLocal
    }

    struct Rule: Sendable {
        let text: String
        let scope: SettingsScope
    }

    // Link document section 8, the settings scope table: tier 1.
    static let exceptions: [Rule] = [
        Rule(text: "TciLogWindowGeometry", scope: .operatorLocal),
        Rule(text: "TciLogWindowAutoScroll", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/ColumnWidths", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/SortColumn", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/SortAscending", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/VisibleColumns", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/ColumnFilters", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/BandFilter", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/DistanceMiles", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/DirectionAsCardinal", scope: .operatorLocal),
        Rule(text: "FreeDvReporter/FrequencyAsKhz", scope: .operatorLocal),
        Rule(text: "FreeDvSpotsOnPanadapter", scope: .operatorLocal),
        // Roundtable: how many earlier turns a panel shows, what it opens
        // on, whether this device asked the first-run question and where
        // its window sits, and its signal format are each device's own.
        // Every other Roundtable/ key is the Core's (the prefix rule below).
        Rule(text: "Roundtable/EarlierTurnsShown", scope: .operatorLocal),
        Rule(text: "Roundtable/PanelOpensOn", scope: .operatorLocal),
        Rule(text: "Roundtable/FirstRunSeen", scope: .operatorLocal),
        Rule(text: "Roundtable/WindowGeometry", scope: .operatorLocal),
        Rule(text: "Roundtable/InspectorScale", scope: .operatorLocal),
        Rule(text: "Roundtable/InspectorHeight", scope: .operatorLocal),
        Rule(text: "Roundtable/ChatWindowGeometry", scope: .operatorLocal),
        Rule(text: "Roundtable/MessagesAlertColor", scope: .operatorLocal),
        Rule(text: "Roundtable/ChatWindowTextScale", scope: .operatorLocal),
        Rule(text: "Roundtable/ChatReadMarks", scope: .operatorLocal),
        Rule(text: "Roundtable/SignalFormat", scope: .operatorLocal),
    ]

    // Tier 2, in the order the Core checks them.
    static let prefixes: [Rule] = [
        Rule(text: "hardware/", scope: .station),
        Rule(text: "Tci", scope: .operatorLocal),
        Rule(text: "Slice", scope: .station),
        // A receive plugin's saved state: only the computer running it reads it.
        Rule(text: "RxPluginState/", scope: .operatorLocal),
        Rule(text: "Vfo", scope: .station),
        Rule(text: "radios/", scope: .operatorLocal),
        Rule(text: "ConnectionTargets/", scope: .operatorLocal),
        Rule(text: "RemoteVax/", scope: .operatorLocal),
        Rule(text: "RemoteRigctld/", scope: .operatorLocal),
        Rule(text: "PGXL_", scope: .station),
        Rule(text: "TGXL_", scope: .station),
        Rule(text: "RfKit_", scope: .station),
        Rule(text: "StationTci_", scope: .station),
        Rule(text: "DxCluster", scope: .station),
        Rule(text: "Rbn", scope: .station),
        Rule(text: "Pota", scope: .station),
        Rule(text: "PskReporter", scope: .station),
        Rule(text: "FreeDv", scope: .station),
        // The Core reports to the HamDV map.
        Rule(text: "HamDv", scope: .station),
        // The Core runs Roundtable, so its answers are the Core's.
        Rule(text: "Roundtable/InspectorScale/", scope: .operatorLocal),
        Rule(text: "Roundtable/InspectorHeight/", scope: .operatorLocal),
        Rule(text: "Roundtable", scope: .station),
        // WSJT-X and SpotCollector listen on the computer they run on, so
        // each device keeps its own (link 8; parity Task 19).
        Rule(text: "SpotCollector", scope: .operatorLocal),
        Rule(text: "Wsjtx", scope: .operatorLocal),
        Rule(text: "User/", scope: .station),
        Rule(text: "Notch", scope: .station),
        Rule(text: "DspOptions", scope: .station),
        Rule(text: "Nb", scope: .station),
        Rule(text: "Snb", scope: .station),
        Rule(text: "Rade", scope: .station),
        // The Core's filter presets (`filters/<mode>/<slot>/...`), which its
        // catalogue carries.
        Rule(text: "filters/", scope: .station),
        // Setup > General > New Slice: the Core's choices for a slice an
        // operator opens.
        Rule(text: "NewSlice/", scope: .station),
        Rule(text: "AudioTools/", scope: .station),
        // Setup > Display > Grid & Scales' dB Max and dB Min per band: the
        // Core's per-band values win (link 8.2, parity ruling C12).
        Rule(text: "DisplayGridMax_", scope: .station),
        Rule(text: "DisplayGridMin_", scope: .station),
    ]

    // Tier 3.
    static let wholeKeys: [Rule] = [
        Rule(text: "DisplayFftSize", scope: .station),
        Rule(text: "DisplayFftSizingMode", scope: .station),
        Rule(text: "DisplayFftWindow", scope: .station),
        Rule(text: "DisplayHzPerBinLastTarget", scope: .station),
        Rule(text: "DisplayHzPerBinTarget", scope: .station),
        Rule(text: "DisplaySpectrumFps", scope: .station),
        Rule(text: "DisplayTxFftSize", scope: .station),
        Rule(text: "DisplayTxWindowType", scope: .station),
        Rule(text: "DisplayTxPanDetector", scope: .station),
        Rule(text: "DisplayTxPanAveraging", scope: .station),
        Rule(text: "DisplayTxPanAvTimeMs", scope: .station),
        Rule(text: "DisplayTxPanNormalize", scope: .station),
        Rule(text: "DisplayTxWfDetector", scope: .station),
        Rule(text: "DisplayTxWfAveraging", scope: .station),
        Rule(text: "DisplayTxWfAvTimeMs", scope: .station),
        Rule(text: "audio/DspRate", scope: .station),
        Rule(text: "audio/DspBlockSize", scope: .station),
        Rule(text: "BandPlanName", scope: .station),
        Rule(text: "BandPlanRegion", scope: .station),
        Rule(text: "ExtendedTransmit", scope: .station),
        Rule(text: "Region", scope: .station),
        Rule(text: "CWPitch", scope: .station),
        Rule(text: "Nr3ModelPath", scope: .station),
        Rule(text: "StationCallsign", scope: .station),
        Rule(text: "RX1_MeterCalOffsetDb", scope: .station),
        Rule(text: "RX1_DisplayCalOffsetDb", scope: .station),
        Rule(text: "RxMeterCalOffsetDbByRadio", scope: .station),
        Rule(text: "RxDisplayCalOffsetDbByRadio", scope: .station),
        Rule(text: "RX1_PreampOffsetsDb", scope: .station),
        Rule(text: "PeripheralsMigrationDone", scope: .station),
        Rule(text: "SwrProtectionEnabled", scope: .station),
        Rule(text: "SwrProtectionLimit", scope: .station),
        Rule(text: "SwrTuneProtectionEnabled", scope: .station),
        Rule(text: "TunePowerSwrIgnore", scope: .station),
        Rule(text: "TxInhibitMonitorEnabled", scope: .station),
        Rule(text: "TxInhibitMonitorReversed", scope: .station),
        Rule(text: "WindBackPowerSwr", scope: .station),
        Rule(text: "MultimeterDelayMs", scope: .station),
        Rule(text: "NetworkWatchdogEnabled", scope: .station),
        // "Limit filter edges to sidebands" is the Core's: a slice's filter
        // is constrained where the slice lives.
        Rule(text: "LimitFiltersToSidebands", scope: .station),
        // The Core uses this when zero beat chooses between RIT and the dial.
        Rule(text: "ZeroBeatRIT", scope: .station),
        // Remote transmit's time-outs are the Core's: they end any device's
        // key, and the station's own.
        Rule(text: "MoxTimeOutEnabled", scope: .station),
        Rule(text: "MoxTimeOutSeconds", scope: .station),
        Rule(text: "PingTimeOutEnabled", scope: .station),
        Rule(text: "PingTimeOutSeconds", scope: .station),
        Rule(text: "PingTimeOutHost", scope: .station),
        Rule(text: "RemoteMoxTimeOutEnabled", scope: .station),
        Rule(text: "RemoteMoxTimeOutSeconds", scope: .station),
        // Receive only is the Core's setting: it stops every key on the
        // station, whichever device asks.
        Rule(text: "RxOnly", scope: .station),
        Rule(text: "ModMon/FbStream", scope: .station),
        // Disable HF PA switches the Core's radio's PA off (link 6.3,
        // transmitSettingsVersion 11): the Core's setting.
        Rule(text: "DisableHfPa", scope: .station),
        // Rendering > Decimation: each device has its own, so two windows on
        // one Core do not move each other.
        Rule(text: "DisplayDecimation", scope: .operatorLocal),
        // Each window's own paint rate; the Core's is DisplaySpectrumFps.
        Rule(text: "DisplayPaintFps", scope: .operatorLocal),
        Rule(text: "ExtendedTxAllowed", scope: .operatorLocal),
        // Prevent transmitting on a different band is the Core's General
        // row (transmitSettingsVersion 14): the Core refuses the key, so it
        // is the station's setting.
        Rule(text: "PreventTxOnDifferentBandToRx", scope: .station),
    ]

    /// Link document section 8.2: families the Core changes only through
    /// their objects and commands. They are station-scoped (a write of one
    /// reaches the Core, which refuses it with its own value). Matched
    /// without regard to case.
    static func ownedByCoreCode(_ key: String) -> Bool {
        let lower = key.lowercased()
        // MondrianModel: which MONDRIAN model the Core's computer can run, measured there.
        if lower.hasPrefix("dspassets/") || lower == "nr3modelpath"
            || lower == "mondrianmodel" || lower == "mondrianmodelversion" {
            return true
        }
        // Exact keys from isCoreOwnedIdentitySettingsKey and
        // isCoreOwnedRoundtableSettingsKey in SettingsScope.cpp.
        switch lower {
        case "stationlabel", "stationkeybackupacknowledged",
             "roundtable/firstrunanswer", "roundtable/hidden",
             "roundtable/mutelist", "roundtable/mentionsseenms":
            return true
        default:
            break
        }
        if isNotchListKey(lower) {
            return true
        }
        guard lower.hasPrefix("hardware/") else {
            return false
        }
        let parts = lower.split(separator: "/", omittingEmptySubsequences: false)
        if parts.count >= 5, parts[2] == "options", ["stepatt", "autoatt", "preamp"].contains(parts[3]) {
            return true
        }
        if parts.count >= 5, parts[2] == "alex", parts[3] == "antenna" {
            return true
        }
        if parts.count >= 4, parts[2] == "puresignal" {
            return true
        }
        if parts.count == 5 && parts[2] == "slices" && parts[4] == "samplerate" {
            return true
        }
        return parts.count >= 6 && parts[2] == "slices" && parts[4] == "nnr"
    }

    /// `NotchCount`, `NotchGlobalEnabled`, `NotchAutoIncrease` and
    /// `Notch<N>Center|Width|Active`, N without leading zeros.
    private static func isNotchListKey(_ lower: String) -> Bool {
        guard lower.hasPrefix("notch") else {
            return false
        }
        let rest = lower.dropFirst("notch".count)
        if rest == "count" || rest == "globalenabled" || rest == "autoincrease" {
            return true
        }
        for suffix in ["center", "width", "active"] where rest.hasSuffix(suffix) {
            let number = rest.dropLast(suffix.count)
            guard !number.isEmpty, number.allSatisfy({ $0.isASCII && $0.isNumber }) else {
                return false
            }
            return number == "0" || number.first != "0"
        }
        return false
    }

    /// The key without a trailing `_<digits>` (a panadapter index).
    static func strippingPanSuffix(_ key: String) -> String {
        guard let underscore = key.lastIndex(of: "_") else {
            return key
        }
        let suffix = key[key.index(after: underscore)...]
        // Match stripPanSuffix in SettingsScope.cpp, which tests each QChar.
        guard !suffix.isEmpty, suffix.utf16.allSatisfy({
            Unicode.Scalar($0)?.properties.generalCategory == .decimalNumber
        }) else {
            return key
        }
        return String(key[..<underscore])
    }
}
