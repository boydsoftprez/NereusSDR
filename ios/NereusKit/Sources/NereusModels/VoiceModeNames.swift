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

    /// Why a mode of ``neural`` cannot be chosen on a Core from before it.
    public static func needsCoreUpdate(modeId: Int) -> String? {
        neural.contains { $0.id == modeId } ? display(modeId: modeId).map { "Update the Core to use \($0)." } : nil
    }
}
