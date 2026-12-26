// NereusSDR for iOS: Setup, Transmit, Power: each band's RF Power and Tune limit and why they cannot change
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusModels
import SwiftUI

/// The desktop's Power Limits group, below Tune: a row for each band with
/// its two limits. A limit is picked from the list or typed; the Core keeps it.
struct PowerLimitsSection: View {
    static let pageId = "transmit.power"
    /// The Core's section it follows, as on the desktop.
    static let after = "Tune"

    @ObservedObject var transmit: TransmitModel
    @Environment(\.valuePadHost) private var pads
    @Environment(\.dynamicTypeSize) private var textSize

    var body: some View {
        SetupPanelSection {
            small(PowerLimits.note, id: "powerLimits.note")
            if let reason = transmit.powerLimitsReason {
                small(reason, id: "powerLimits.reason")
            } else if let reason = transmit.powerLimitsReason(.tune) {
                small(reason, id: "powerLimits.tuneReason")
            }
            if !textSize.isAccessibilitySize {
                HStack(spacing: 8) {
                    heading("Band").frame(width: Self.bandWidth, alignment: .leading)
                    ForEach(PowerLimits.Slider.allCases, id: \.self) { slider in
                        heading(slider.title).frame(maxWidth: .infinity, alignment: .leading)
                    }
                }
                .accessibilityHidden(true)
            }
            ForEach(PowerLimits.bands, id: \.self) { band in
                row(band)
                if let problem = transmit.powerLimitProblem, transmit.powerLimitProblemBand == band {
                    Text(problem)
                        .font(.footnote)
                        .foregroundStyle(ConnectChrome.badText)
                        .fixedSize(horizontal: false, vertical: true)
                        .accessibilityIdentifier("powerLimits.problem")
                }
            }
        } header: {
            SetupPanelTitle(title: PowerLimits.title, tag: .core)
        }
    }

    private static let bandWidth: CGFloat = 52

    @ViewBuilder
    private func row(_ band: String) -> some View {
        if textSize.isAccessibilitySize {
            // Under the band's name, each with its slider's.
            VStack(alignment: .leading, spacing: 6) {
                Text(band)
                ForEach(PowerLimits.Slider.allCases, id: \.self) { menu($0, band, prefix: $0.title) }
            }
        } else {
            HStack(spacing: 8) {
                Text(band)
                    .lineLimit(1)
                    .minimumScaleFactor(0.8)
                    .frame(width: Self.bandWidth, alignment: .leading)
                ForEach(PowerLimits.Slider.allCases, id: \.self) { menu($0, band, prefix: nil) }
            }
        }
    }

    private func menu(_ slider: PowerLimits.Slider, _ band: String, prefix: String?) -> some View {
        let control = transmit.control(of: slider)
        return PowerLimitMenu(slider: slider, band: band, limit: transmit.powerLimits.limit(slider, band),
                              control: control, reason: transmit.powerLimitsReason(slider), prefix: prefix,
                              identifier: "powerLimits.\(slider.rawValue).\(band)",
                              enter: pads == nil ? nil : { openPad(slider, band, control) }) {
            transmit.setPowerLimit(slider, band: band, $0)
        }
    }

    /// The pad in the slider's own units: a number on most radios, dB on a
    /// Hermes Lite 2. Its top is Off.
    private func openPad(_ slider: PowerLimits.Slider, _ band: String, _ control: StationCatalog.TransmitRange) {
        let current = min(Double(transmit.powerLimits.limit(slider, band)), control.max)
        let low = control.shownValue(control.min) ?? control.min
        let high = control.shownValue(control.max) ?? control.max
        pads?.open { close in
            SetupNumberRow.pad(title: "\(slider.title) limit, \(band)", value: control.shownValue(current) ?? current,
                               range: min(low, high)...max(low, high), unit: control.shown?.unit ?? "",
                               decimals: control.shown?.decimals ?? 0, send: { typed in
                transmit.setPowerLimit(slider, band: band, PowerLimits.value(typed: typed, on: control))
                return SetupNumberRow.kept
            }, close: close)
        }
    }

    private func heading(_ text: String) -> some View {
        Text(text).font(.footnote).foregroundStyle(WorkspacePalette.textSecondary)
    }

    private func small(_ text: String, id: String) -> some View {
        Text(text)
            .font(.footnote)
            .foregroundStyle(WorkspacePalette.textSecondary)
            .fixedSize(horizontal: false, vertical: true)
            .accessibilityIdentifier(id)
    }
}
