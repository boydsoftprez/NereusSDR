// NereusSDR for iOS: the digital voice mode heard on a slice that is not in it, and its line under the slice's flag
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2027-01-01: New (R-DV-18). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusModels
import SwiftUI

/// The digital voice mode the Core hears on a slice that is not in it
/// (R-DV-18, the slice's `digitalVoiceHeard`): `NORA V2|on` while it is
/// heard and `NORA V2|ended` for the half minute after. Nothing switches by
/// itself: the line under the flag shows it, and its Switch changes the
/// slice's mode.
struct HeardVoice: Equatable {
    /// The mode's full name, `NORA V2`.
    let name: String
    /// When this device first saw that it ended; nil while it is heard.
    let endedAt: Date?
    /// What Switch sets (`dspMode`), on the slice's own sideband.
    let mode: Int?
    /// Why it can't be chosen; nil while Switch can be pressed.
    let reason: String?

    /// `NAME|on` or `NAME|ended`, read; nil for nothing heard or a name this app does not know.
    static func parse(_ value: String) -> (name: String, ended: Bool)? {
        for (state, ended) in [("|on", false), ("|ended", true)] where value.hasSuffix(state) {
            let name = String(value.dropLast(state.count))
            return VoiceModeNames.isHeardName(name) ? (name, ended) : nil
        }
        return nil
    }

    /// The mode Switch sets for `name` on `entry`, or why it can't, in the
    /// desktop's order (`heardVoiceTarget`, src/models/DigitalVoiceHeard.cpp).
    static func choice(_ name: String, entry: BandSlicesModel.Entry,
                       catalog: StationCatalog?) -> (mode: Int?, reason: String?) {
        if name == VoiceModeNames.noraV1 {
            return (nil, "NereusSDR does not have NORA V1 yet.")
        }
        guard let mode = VoiceModeNames.modeId(displayName: name, lowerSideband: entry.slice.lowerSideband) else {
            return (nil, "NereusSDR receives \(name) on USB only.")
        }
        // From here on, what choosing the mode from the list meets.
        if let owner = entry.ownerLine {
            return (mode, owner)
        }
        if catalog?.offeredModes.contains(where: { $0.id == mode }) != true {
            return (mode, VoiceModeNames.needsCoreUpdate(modeId: mode) ?? "This Core does not offer \(name).")
        }
        // The lock holds the dial. Only leaving RADE Auto waits for it.
        if entry.locked, entry.radeReceivePolicy > 0 {
            return (mode, "Unlock this slice before changing RADE reception.")
        }
        return (mode, nil)
    }

    /// `NORA V2 heard`, then `NORA V2 12 s ago`.
    func words(at now: Date) -> String {
        guard let endedAt else {
            return "\(name) heard"
        }
        return "\(name) \(max(0, Int(now.timeIntervalSince(endedAt)))) s ago"
    }
}

/// The line under a slice's flag (R-DV-18): what is heard and its Switch
/// button, or the reason while it can't be chosen.
struct HeardVoiceLine: View {
    let heard: HeardVoice
    let letter: String
    let large: Bool
    let choose: () -> Void

    /// The gap between the flag and the line.
    static let gap: CGFloat = 2
    /// What the line keeps from PTT and the band's other controls.
    static let clearance: CGFloat = 6
    static let buttonWidth: CGFloat = 62

    /// 44 points, a finger's height, and 58 with a reason under the name.
    static func height(_ heard: HeardVoice) -> CGFloat {
        heard.reason == nil ? 44 : 58
    }

    /// What the line adds under `entry`'s flag.
    static func extraHeight(_ entry: BandSlicesModel.Entry) -> CGFloat {
        entry.heard.map { gap + height($0) } ?? 0
    }

    /// Where the line of a flag at `flag` sits: under it, unless one of
    /// `avoid` (PTT, the band's buttons, other flags) is there or the band
    /// ends first, as on a short band held sideways. It then moves to the
    /// nearest free place, never onto the flag or its round buttons at `column`.
    static func frame(flag: CGRect, column: CGRect?, height: CGFloat, band: CGSize, avoid: [CGRect]) -> CGRect {
        let under = CGRect(x: flag.minX, y: flag.maxY + gap, width: flag.width, height: height)
        let bounds = CGRect(origin: .zero, size: band)
        guard flag.intersects(bounds) else {
            return under
        }
        func clear(_ rect: CGRect, _ others: [CGRect]) -> Bool {
            !others.contains { $0.intersects(rect) }
        }
        if under.maxY <= band.height, clear(under, avoid) {
            return under
        }
        let own = column.map(flag.union) ?? flag
        let taken = avoid + [flag] + (column.map { [$0] } ?? [])
        let across = [under.minX, own.maxX + gap, own.minX - gap - flag.width]
            + avoid.flatMap { [$0.maxX + clearance, $0.minX - clearance - flag.width] }
        let down = [under.minY, band.height - height, flag.minY] + avoid.flatMap { [$0.maxY + clearance, $0.minY - clearance - height] }
        func moved(_ rect: CGRect) -> CGFloat {
            abs(rect.minX - under.minX) + abs(rect.minY - under.minY)
        }
        // The nearest free place.
        return across.flatMap { x in down.map { CGRect(x: x, y: $0, width: flag.width, height: height) } }
            .filter { bounds.contains($0) && clear($0, taken) }
            .min { moved($0) < moved($1) } ?? under
    }

    private var scale: CGFloat { large ? 1.25 : 1 }
    private var lit: Bool { heard.endedAt == nil && heard.reason == nil }

    var body: some View {
        HStack(spacing: 0) {
            VStack(alignment: .leading, spacing: 1) {
                if let endedAt = heard.endedAt {
                    TimelineView(.periodic(from: endedAt, by: 1)) { words(at: $0.date) }
                } else {
                    words(at: .now)
                }
                if let reason = heard.reason {
                    Text(reason)
                        .font(.system(size: 10 * scale))
                        .foregroundStyle(BandColours.tab)
                        .lineLimit(3)
                        .minimumScaleFactor(0.7)
                        .accessibilityHidden(true)
                }
            }
            .padding(.leading, 8)
            .frame(maxWidth: .infinity, alignment: .leading)
            Button(action: choose) {
                Text("Switch")
                    .font(.system(size: min(12 * scale, 14), weight: .semibold))
                    .foregroundStyle(lit ? BandColours.heardButtonText : BandColours.heardPastButtonText)
                    .lineLimit(1)
                    .minimumScaleFactor(0.7)
                    .frame(width: Self.buttonWidth - 6, height: 26)
                    .background(lit ? BandColours.heardButton : BandColours.heardPastButton,
                                in: RoundedRectangle(cornerRadius: 5)) // kept-radius: flag
                    .overlay {
                        RoundedRectangle(cornerRadius: 5) // kept-radius: flag
                            .strokeBorder(lit ? BandColours.radeMode : BandColours.heardPastButtonBorder, lineWidth: 1)
                    }
                    .opacity(heard.reason == nil ? 1 : 0.6)
                    .frame(width: Self.buttonWidth, height: Self.height(heard))
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .disabled(heard.reason != nil)
            .accessibilityLabel("Switch slice \(letter) to \(heard.name)")
            .accessibilityHint(heard.reason ?? "")
            .accessibilityIdentifier("heardSwitch\(letter)")
        }
        .frame(width: FlagMetrics(large: large).width, height: Self.height(heard))
        .background(BandColours.flagBackground, in: RoundedRectangle(cornerRadius: 4)) // kept-radius: flag
        .overlay {
            RoundedRectangle(cornerRadius: 4).strokeBorder(BandColours.flagBorder, lineWidth: 1) // kept-radius: flag
        }
        .contentShape(Rectangle())
        .accessibilityElement(children: .contain)
    }

    private func words(at now: Date) -> some View {
        let words = heard.words(at: now)
        return Text(words)
            .font(.system(size: 12 * scale, weight: .semibold).monospacedDigit())
            .foregroundStyle(lit ? BandColours.radeMode : BandColours.heardPast)
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            .accessibilityLabel("Slice \(letter), \(words)" + (heard.reason.map { ". \($0)" } ?? ""))
            .accessibilityIdentifier("heard\(letter)")
    }
}
