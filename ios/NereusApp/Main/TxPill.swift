// NereusSDR for iOS: the red TX pill in a tab's title bar while this phone transmits, with its clock and Stop
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-27: Remote transmit hold then cut: the pill reads "Held" in amber
//   while the Core holds RF off for this phone's key.
//   J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import NereusLink
import SwiftUI

extension EnvironmentValues {
    /// The transmitter ``TxPill`` shows in a sheet's title row, as such a sheet covers PTT, and that a
    /// title bar keeps room for.
    @Entry var sheetTransmit: TransmitModel?
}

/// ``TxPill`` in the title row of a sheet that covers PTT: while this device's key, voice message or typed CW
/// is on the air, Stop is there.
struct SheetStop: View {
    @Environment(\.sheetTransmit) private var transmit

    var body: some View {
        if let transmit {
            TxPill(transmit: transmit)
                .fixedSize()
        }
    }
}

extension View {
    /// ``SheetStop`` in a row of its own under a sheet's title bar, for a bar whose title has no room beside it.
    func stopUnderTitleBar() -> some View {
        safeAreaInset(edge: .top, spacing: 0) {
            SheetStop()
                .padding(.horizontal, 16)
                .padding(.vertical, 6)
                .frame(maxWidth: .infinity, alignment: .trailing)
        }
    }
}

/// ``TxPill`` with a sheet's own press-and-hold PTT. A tap on that PTT ends a key of this device's, and shows
/// it, but not a voice message or typed CW: only for those is Stop here. `row` gives it a line of its own over PTT.
struct HoldPttStop: View {
    @ObservedObject var transmit: TransmitModel
    var row = true
    /// The space under the row, where a line follows it.
    var below: CGFloat = 0

    var body: some View {
        if transmit.stoppable, !transmit.ptt.transmitting {
            if row {
                TxPill(transmit: transmit)
                    .fixedSize()
                    .padding(.horizontal, 12)
                    .padding(.top, 8)
                    .padding(.bottom, below)
                    .frame(maxWidth: .infinity, alignment: .leading)
            } else {
                TxPill(transmit: transmit)
                    .fixedSize()
            }
        }
    }
}

/// While a key of this phone's is on, or its voice message or typed CW is on
/// the air, every tab's title bar carries the TX pill (spec section 5.1 item 12, the
/// board's `.txpill`): a red dot, TX and the transmission's clock, and
/// Stop, which ends it in one tap. It does not show for another device's
/// transmission, nor for this phone's VOX, which only turning VOX off ends
/// (``TransmitModel/stoppable``). While the Core holds RF off for the key
/// (spec section 5.3) it reads "Held" in amber; the clock keeps counting
/// from key-down and Stop still ends everything.
struct TxPill: View {
    @ObservedObject var transmit: TransmitModel
    /// The Driving page's, as tall as the buttons it stands in for.
    var large = false
    /// The Driving page's Stop. With it the pill also stands for a key of
    /// VOX's or CW's, and its clock counts from when this phone went on the air.
    var stop: (() -> Void)?

    var body: some View {
        if transmit.stoppable || (stop != nil && transmit.transmittingHere) {
            TimelineView(.periodic(from: .now, by: 1)) { _ in
                Button {
                    if let stop {
                        stop()
                    } else {
                        transmit.stopAll()
                    }
                } label: {
                    let held = transmit.holdShown
                    HStack(spacing: 6) {
                        Circle().fill(held ? ChromeColours.buttonOnAmberText : ChromeColours.pttEdge)
                            .frame(width: large ? 10 : 8, height: large ? 10 : 8)
                        Text(Self.title(held: held, seconds: seconds))
                            .font(.system(size: large ? 15 : 12, weight: .bold, design: .monospaced))
                            .foregroundStyle(held ? ChromeColours.buttonOnAmberText : ChromeColours.txPillText)
                        Text("Stop")
                            .font(.system(size: large ? 15 : 11, weight: .bold))
                            .foregroundStyle(held ? ChromeColours.buttonOnAmberText : ChromeColours.txPillStop)
                    }
                    .padding(.horizontal, large ? 14 : 10)
                    .frame(height: large ? 44 : 30)
                    .background(held ? ChromeColours.buttonOnAmber : ChromeColours.txPill, in: Capsule())
                    .overlay(Capsule().strokeBorder(held ? ChromeColours.buttonOnAmberBorder : ChromeColours.txPillBorder,
                                                    lineWidth: 1))
                    .contentShape(Capsule())
                }
                .buttonStyle(.plain)
                .accessibilityLabel(Self.spoken(held: transmit.holdShown, reason: transmit.holdShownReason,
                                                seconds: seconds))
                .accessibilityHint("Stops transmitting")
                .accessibilityIdentifier("txPill")
            }
        }
    }

    /// The pill's words: "TX" or "Held", then the clock from key-down.
    static func title(held: Bool, seconds: Int) -> String {
        (held ? "Held " : "TX ") + PttButton.clock(seconds: seconds)
    }

    /// What VoiceOver says. A hold shown after it ended has no reason, so
    /// it names none.
    static func spoken(held: Bool, reason: String, seconds: Int) -> String {
        let clock = PttButton.clock(seconds: seconds)
        guard held else {
            return "Transmitting, " + clock
        }
        switch reason {
        case TransmitStateReport.linkReason:
            return "Transmitting, RF held while the link is quiet, " + clock
        case TransmitStateReport.micReason:
            return "Transmitting, RF held while no microphone audio arrives, " + clock
        default:
            return "Transmitting, RF held for a moment, " + clock
        }
    }

    private var seconds: Int {
        if case .keyed(let since) = transmit.ptt.state {
            return Int((ContinuousClock.now - since).components.seconds)
        }
        if stop != nil {
            return PttButton.keyedSeconds(since: transmit.onAirSince, fallback: Int(transmit.keyedForSeconds))
        }
        return Int(transmit.keyedForSeconds)
    }
}
