// NereusSDR for iOS: the Core's band grid, four across, as the Pan sheet and the band column's BAND menu draw it
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-23: Transverters (VHF0-VHF13): the Transverters row. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import NereusMirror
import SwiftUI

/// The band select grid (R-IOS-27, D73): the Core's catalogue bands in its
/// order, four across, the active slice's band lit, a tap opening that band
/// through the Core (``PanSheetModel/selectBand(_:)``). A Core without bands
/// shows one greyed row; one that cannot open a band for the phone greys
/// the buttons, each with the reason under the grid. The Pan sheet draws
/// it, and so does the band column's BAND menu (R-IOS-58).
///
/// The Core's transverters, where it offers any, have a row of their own
/// under the grid, by the names set up for them, and work as the bands do.
///
/// Where the Core keeps a band stack a tap goes through the stack, and a
/// half-second hold shows that band's list and sends nothing; the visible way
/// to the same list is the stack block's picker.
struct BandSelectGrid: View {
    @ObservedObject var model: PanSheetModel
    /// The pan's band stack; nil draws the grid alone.
    var stack: BandStackModel?
    /// After a band button's tap the stack did not take: the BAND menu closes.
    var selected: () -> Void = {}

    /// A hold that showed a list leaves its finger's lift to the button.
    @State private var liftIsHold = false

    var body: some View {
        VStack(alignment: .leading, spacing: 9) {
            switch model.bandGrid {
            case .needsNewerCore:
                PanelButton(label: CatalogFeed.needsNewerCoreText, lit: false, style: .blue, disabled: true) {}
                    .accessibilityIdentifier("bandGridNeedsNewerCore")
                if model.sliceLetter == nil {
                    SheetNote(model.bandUnavailableReason)
                }
            case .buttons(let buttons, let enabled):
                SheetGrid(columns: 4) {
                    ForEach(buttons) { button in
                        bandButton(button, enabled: enabled)
                            .accessibilityIdentifier("bandGrid.\(button.label)")
                    }
                }
                if !model.transverterButtons.isEmpty {
                    SheetCaption("Transverters:")
                        .accessibilityIdentifier("bandGrid.transverters")
                    SheetGrid(columns: 4) {
                        ForEach(model.transverterButtons) { button in
                            bandButton(button, enabled: enabled)
                                .accessibilityIdentifier("bandGrid.transverter.\(button.label)")
                        }
                    }
                }
                if !enabled {
                    SheetNote(model.bandUnavailableReason)
                }
            }
        }
    }

    private func bandButton(_ button: PanSheetModel.BandButton, enabled: Bool) -> some View {
        PanelButton(label: button.label, lit: button.lit, style: .blue, disabled: !enabled) {
            if liftIsHold {
                liftIsHold = false
            } else if !model.pressBand(button.id, stack: stack) {
                selected()
            }
        }
        .simultaneousGesture(hold(button), including: stack == nil ? .subviews : .all)
        .accessibilityHint(enabled ? "" : model.bandUnavailableReason)
    }

    /// A new touch starts clean, whatever the last hold's finger did, so a
    /// hold that slid off its button never swallows the next tap.
    private func hold(_ button: PanSheetModel.BandButton) -> some Gesture {
        LongPressGesture(minimumDuration: BandStackModel.holdSeconds)
            .onChanged { _ in
                liftIsHold = false
            }
            .onEnded { _ in
                guard let stack, stack.availability == .ready else {
                    return
                }
                liftIsHold = true
                stack.showBand(model.stackKey(button.id))
            }
    }
}
