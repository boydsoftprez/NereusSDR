// NereusSDR for iOS: the digital voice modes' names, and the three a Core may be too old for
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

/// The digital voice modes by the names messages, VoiceOver and Roundtable
/// use, as the desktop has them (WdspTypes.h `digitalVoiceDisplayName`). The
/// flag and the mode buttons use the catalogue's short labels instead.
public enum VoiceModeNames {
    /// NORA V2, PACE V1 and MONDRIAN by their short labels, as a Core that
    /// has them lists them. The app lists them on an older Core too, greyed.
    public static let neural = [
        StationCatalog.Mode(id: 16, label: "NORA2", sideband: .upper),
        StationCatalog.Mode(id: 17, label: "PACE", sideband: .upper),
        StationCatalog.Mode(id: 18, label: "MONDRIAN", sideband: .upper),
    ]

    /// A digital voice mode's name, by its `dspMode`; nil for any other mode.
    public static func display(modeId: Int) -> String? {
        switch modeId {
        case 12, 13: "RADE V1"
        case 14, 15: "RADE V2"
        case 16: "NORA V2"
        case 17: "PACE V1"
        case 18: "MONDRIAN"
        default: nil
        }
    }

    /// The name of one of ``neural`` by its short label; nil for any other.
    public static func display(label: String) -> String? {
        neural.first { $0.label == label }.flatMap { display(modeId: $0.id) }
    }

    /// The names Roundtable's server sends, each with its mode, in the order
    /// lists show them. RADE's are the upper sideband modes; the lower
    /// sideband's come one after.
    private static let wire: [(name: String, modeId: Int)] = [
        ("NORAV2", 16), ("PACEV1", 17), ("MONDRIAN1", 18), ("RADEV2", 14), ("RADEV1", 12),
    ]

    /// The one mode the Core can name that NereusSDR does not have.
    public static let noraV1 = "NORA V1"

    /// Whether `name` is one the Core gives a mode it hears on a slice.
    public static func isHeardName(_ name: String) -> Bool {
        name == noraV1 || modeId(displayName: name, lowerSideband: false) != nil
    }

    /// The `dspMode` of a mode by the name ``display(modeId:)`` gives it, on
    /// one sideband; nil for a name this app does not know there. Only RADE
    /// has a lower sideband form.
    public static func modeId(displayName: String, lowerSideband: Bool) -> Int? {
        guard let id = wire.first(where: { display(modeId: $0.modeId) == displayName })?.modeId else {
            return nil
        }
        guard lowerSideband else { return id }
        return id < 16 ? id + 1 : nil
    }

    /// What a station in digital voice reads as when its exact mode is not known.
    public static let unknownVoice = "FreeDV"

    /// Whether a Roundtable mode family is digital voice.
    public static func isDigital(family: String) -> Bool {
        family == "fdvu" || family == "fdvl"
    }

    /// The `dspMode` a Roundtable mode name stands for in `family`; nil for a
    /// name this app does not know there. Only RADE has a lower sideband form.
    public static func modeId(wireName: String?, family: String) -> Int? {
        guard isDigital(family: family), let id = wire.first(where: { $0.name == wireName })?.modeId else {
            return nil
        }
        guard family == "fdvl" else { return id }
        return id < 16 ? id + 1 : nil
    }

    /// `wireName` when this app knows it in `family`, else nil: a name from the
    /// air that is not one of ours goes no further.
    public static func known(wireName: String?, family: String) -> String? {
        modeId(wireName: wireName, family: family) == nil ? nil : wireName
    }

    /// The words for a Roundtable mode name, "FreeDV" when missing or unknown.
    public static func display(wireName: String?) -> String {
        wire.first { $0.name == wireName }.flatMap { display(modeId: $0.modeId) } ?? unknownVoice
    }

    /// The words above in the order lists show them, the unknown one last.
    public static let displayOrder = wire.map { display(wireName: $0.name) } + [unknownVoice]

    /// Why a mode of ``neural`` cannot be chosen on a Core from before it.
    public static func needsCoreUpdate(modeId: Int) -> String? {
        neural.contains { $0.id == modeId } ? display(modeId: modeId).map { "Update the Core to use \($0)." } : nil
    }
}
