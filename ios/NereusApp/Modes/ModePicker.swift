// NereusSDR for iOS: the Modes tab's mode buttons: the Core's modes, the slice's lit
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// 2026-12-31: NORA V2, PACE V1 and MONDRIAN, grayed with the reason on a
//   Core without them. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import NereusMirror
import NereusModels
import SwiftUI

/// The Mode section: every mode the Core's catalogue lists, in its order,
/// the active slice's lit. A tap writes the slice's `dspMode`. NORA V2,
/// PACE V1 and MONDRIAN are always there, after the Core's own, greyed with
/// the reason on a Core from before them.
struct ModePicker: View {
    @ObservedObject var model: ModesTabModel

    static func displayLabel(_ label: String) -> String {
        isRade2(label) || VoiceModeNames.display(label: label) != nil ? "\(label)*" : label
    }

    static func spokenLabel(_ label: String) -> String {
        if isRade2(label) {
            return "\(label) (Experimental)"
        }
        return VoiceModeNames.display(label: label).map { "\($0), experimental" } ?? label
    }

    /// What the asterisks mean; a Core with RADE V2 off lists no RADE2.
    static func experimentalNote(_ labels: [String]) -> String {
        "* \(labels.contains(where: isRade2) ? "RADE2, " : "")NORA2, PACE and MONDRIAN are experimental."
    }

    private static func isRade2(_ label: String) -> Bool {
        label == "RADE2-U" || label == "RADE2-L"
    }

    var body: some View {
        ModesChrome.section("Mode") {
            if model.modes.isEmpty {
                ModesChrome.note(CatalogFeed.needsNewerCoreText)
            } else {
                ModesChrome.grid(columns: 5) {
                    ForEach(model.modes) { mode in
                        PanelButton(label: Self.displayLabel(mode.label), lit: mode.lit, style: .blue,
                                    disabled: mode.reason != nil) {
                            model.selectMode(mode.id)
                        }
                        .accessibilityLabel(Self.spokenLabel(mode.label))
                        .accessibilityHint(mode.reason ?? "")
                        .accessibilityIdentifier("modesMode\(mode.label)")
                    }
                }
                ModesChrome.note(Self.experimentalNote(model.modes.map(\.label)))
                ForEach(model.modes.filter { $0.reason != nil }) { mode in
                    ModesChrome.note(mode.reason ?? "")
                }
            }
        }
    }
}
