// NereusSDR for iOS: Setup, Transmit, Power: the Core's pulsed TUNE option, its numbers and the line that says whether the pulse fits
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI

/// The desktop's Pulsed tune rows, at the end of the Tune group.
struct PulsedTuneRows: View {
    /// The page and the Core's section they end.
    static let pageId = PowerLimitsSection.pageId
    static let section = PowerLimitsSection.after

    @ObservedObject var transmit: TransmitModel

    var body: some View {
        let pulse = transmit.pulsedTune
        let reason = transmit.pulsedTuneReason
        let numbersReason = reason ?? (pulse.on ? nil : PulsedTune.turnOnText)
        SetupSwitchRow(title: PulsedTune.title, detail: PulsedTune.detail,
                       isOn: Binding(get: { pulse.on }, set: { transmit.setPulsedTune($0) }),
                       enabled: reason == nil, id: "pulsedTune.on")
            .accessibilityHint(reason ?? "")
        if let reason {
            small(reason).accessibilityIdentifier("pulsedTune.reason")
        }
        ForEach(PulsedTune.Number.allCases, id: \.self) { number in
            let id = "pulsedTune.\(number.property)"
            let value = Double(pulse.value(number))
            SetupNumberRow(title: number.title, value: value, range: number.range, step: 1, unit: number.unit,
                           enabled: numbersReason == nil, id: id) {
                transmit.setPulsedTune(number, Int($0.rounded()))
            }
            .spokenAsGreyed(numbersReason, label: number.title,
                            value: SetupNumberRow.text(value, decimals: 0, unit: number.unit), id: id)
        }
        VStack(alignment: .leading, spacing: 2) {
            small(pulse.figures)
            Text(pulse.fits ? PulsedTune.fitsText : PulsedTune.doesNotFitText)
                .font(.footnote)
                .foregroundStyle(pulse.fits ? ChromeColours.linkUp : ConnectChrome.badText)
                .fixedSize(horizontal: false, vertical: true)
        }
        .opacity(numbersReason == nil ? 1 : SetupNumberRow.greyedOpacity)
        .accessibilityElement(children: .combine)
        .accessibilityIdentifier("pulsedTune.fit")
    }

    private func small(_ text: String) -> some View {
        Text(text)
            .font(.footnote)
            .foregroundStyle(WorkspacePalette.textSecondary)
            .fixedSize(horizontal: false, vertical: true)
    }
}
