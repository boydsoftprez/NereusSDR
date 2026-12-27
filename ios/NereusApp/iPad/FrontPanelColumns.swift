// NereusSDR for iOS: the iPad upright: the S-meter and Band Stack, RX and TX in three columns below the band, like a radio's front panel
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-22: Station logbook plan Task 34, the Log panel between the S-Meter and Band Stack.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import SwiftUI

/// The front panel (spec section 5.6 item 2, D31, picture 19): with the
/// iPad upright the band keeps the whole width, so both flags stay full,
/// and the applets sit below it in three equal columns: the analog S-meter
/// with Band Stack under it, RX, and TX with the amp and tuner. Band Stack,
/// RX and TX each scroll on their own, under their title bars. Turned on its side, the screen goes back to the
/// applet column.
struct FrontPanelColumns: View {
    @ObservedObject var main: MainScreenModel
    /// Opens the Radio tab, where an amplifier or tuner is set up.
    var openRadio: () -> Void = {}
    var openSettings: () -> Void = {}
    /// Opens Setup's Band Stack page.
    var openBandStackSetup: () -> Void = {}
    /// The Log panel under the S-Meter, which scrolls with Band Stack; nil leaves it out.
    var log: LogPanelConfig?

    /// The three columns, in the board's order.
    enum Column: CaseIterable {
        case sMeter
        case rx
        case tx
    }

    /// Each column's width in a panel `width` wide: equal thirds, the
    /// dividing lines taken from the columns they follow.
    static func columnWidth(panelWidth width: CGFloat) -> CGFloat {
        (max(width, 0) / CGFloat(Column.allCases.count)).rounded(.down)
    }

    var body: some View {
        GeometryReader { proxy in
            let column = Self.columnWidth(panelWidth: proxy.size.width)
            HStack(spacing: 0) {
                VStack(spacing: 0) {
                    AnalogSMeter(model: main.sMeter)
                    if let log {
                        ScrollView {
                            VStack(spacing: 0) {
                                LogPanel(log, hasForm: false)
                                BandStackApplet(model: main.controls(for: main.toolbarPan).bandStack, width: column,
                                                scrolls: false, openSetup: openBandStackSetup)
                            }
                        }
                        .scrollIndicators(.hidden)
                    } else {
                        BandStackApplet(model: main.controls(for: main.toolbarPan).bandStack, width: column,
                                        openSetup: openBandStackSetup)
                            .frame(maxHeight: .infinity, alignment: .top)
                    }
                }
                .frame(width: column)
                .frame(maxHeight: .infinity, alignment: .top)
                .background(ChromeColours.panel)
                divider
                RxPanel(model: main.rx, sliceColour: main.sliceColour, width: nil)
                    .frame(width: column - 1)
                divider
                TxPanel(transmit: main.transmit, accessories: main.accessories, micLevel: main.micLevel, modes: main.modes,
                        meters: main.band.catalog?.meters, openRadio: openRadio, width: nil,
                        modMonitor: main.modMonitor, ssbModMonitor: main.ssbModMonitor, take: main.take, openSettings: openSettings)
                    .frame(maxWidth: .infinity)
            }
        }
        .background(ChromeColours.panel)
        .overlay(alignment: .top) {
            Rectangle().fill(ChromeColours.panelEdge).frame(height: 1)
        }
        .accessibilityElement(children: .contain)
        .accessibilityLabel("Applets")
        .accessibilityIdentifier("frontPanel")
    }

    private var divider: some View {
        Rectangle().fill(ChromeColours.panelEdge).frame(width: 1)
    }
}
