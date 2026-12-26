// NereusSDR for iOS: Setup, PA, Watt Meter: the correction for each band, its reset and why it cannot change
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI

/// The eleven bands' numbers below the Core's own Watt Meter rows, each
/// stepped by 0.01 or typed, then Reset to defaults. Greyed with the reason
/// on a Core without them or with no radio.
struct WattMeterCorrectionSection: View {
    @ObservedObject var model: WattMeterCorrectionModel

    var body: some View {
        SetupPanelSection {
            VStack(alignment: .leading, spacing: 8) {
                Text(WattMeterCorrectionModel.note)
                Text(WattMeterCorrectionModel.howTo)
            }
            .font(.footnote)
            .foregroundStyle(WorkspacePalette.textSecondary)
            .fixedSize(horizontal: false, vertical: true)
            if let reason = model.reason {
                small(reason, id: "wattMeterCorrection.reason")
            }
            ForEach(WattMeterCorrectionModel.bands, id: \.self) { band in
                row(band)
            }
            if model.showsDefault {
                small(WattMeterCorrectionModel.defaultNote, id: "wattMeterCorrection.defaultNote")
            }
            VStack(alignment: .leading, spacing: 8) {
                Button(WattMeterCorrectionModel.resetLabel) { model.reset() }
                    .buttonStyle(SetupButtonStyle())
                    .disabled(model.reason != nil)
                    .accessibilityHint(model.reason ?? WattMeterCorrectionModel.resetHint)
                    .accessibilityIdentifier("wattMeterCorrection.reset")
                if let problem = model.problem {
                    Text(problem)
                        .font(.footnote)
                        .foregroundStyle(ConnectChrome.badText)
                        .fixedSize(horizontal: false, vertical: true)
                        .accessibilityIdentifier("wattMeterCorrection.problem")
                }
            }
            .padding(.vertical, 4)
        } header: {
            SetupPanelTitle(title: WattMeterCorrectionModel.title, tag: .core)
        }
    }

    private func row(_ band: String) -> some View {
        let shown = model.shown(band)
        return SetupNumberRow(title: band, value: shown ?? WattMeterCorrectionModel.noCorrection,
                              range: WattMeterCorrectionModel.range, step: WattMeterCorrectionModel.step, unit: "",
                              decimals: WattMeterCorrectionModel.decimals, enabled: model.reason == nil,
                              id: "wattMeterCorrection.\(band)", padTitle: "Watt meter correction, \(band)",
                              enterWithLate: { typed, late in await model.enter(band, typed, onLateOutcome: late) },
                              unsetText: shown == nil ? WattMeterCorrectionModel.defaultText : nil) {
            model.set(band, $0)
        }
        .spokenAsGreyed(model.reason, label: band,
                        value: shown.map { SetupNumberRow.text($0, decimals: WattMeterCorrectionModel.decimals, unit: "") }
                            ?? WattMeterCorrectionModel.defaultText,
                        id: "wattMeterCorrection.\(band)")
    }

    private func small(_ text: String, id: String) -> some View {
        Text(text)
            .font(.footnote)
            .foregroundStyle(WorkspacePalette.textSecondary)
            .fixedSize(horizontal: false, vertical: true)
            .accessibilityIdentifier(id)
    }
}

/// Where PA Gain's calibration sits, as on the desktop: under the profile's
/// table. It keys the transmitter band by band and needs a hand on Stop, and
/// this app does not run it, so Start is greyed with where to run it.
struct PaGainCalibrationSection: View {
    static let pageId = "pa.gain"
    static let title = "PA Gain Calibration"
    static let intro = "Keys TUNE on each band you choose into a dummy load, from low to high power, and sets that band's "
        + "PA gain from the watts it reads. Results go into a new copy of the active PA profile."
    static let startLabel = "Start"
    static let reason = "This app does not run the PA gain calibration. Run it in NereusSDR on a computer: "
        + "Setup > PA > PA Gain."

    var body: some View {
        SetupPanelSection {
            Text(Self.intro)
                .font(.footnote)
                .foregroundStyle(WorkspacePalette.textSecondary)
                .fixedSize(horizontal: false, vertical: true)
            VStack(alignment: .leading, spacing: 8) {
                Button(Self.startLabel) {}
                    .buttonStyle(SetupButtonStyle())
                    .disabled(true)
                    .accessibilityHint(Self.reason)
                    .accessibilityIdentifier("paGainCalibration.start")
                Text(Self.reason)
                    .font(.footnote)
                    .foregroundStyle(WorkspacePalette.textSecondary)
                    .fixedSize(horizontal: false, vertical: true)
                    .accessibilityIdentifier("paGainCalibration.reason")
            }
            .padding(.vertical, 4)
        } header: {
            SetupPanelTitle(title: Self.title, tag: .core)
        }
    }
}
