// NereusSDR for iOS: the Modes tab's noise buttons: NB, the noise reductions, ANF, SNB and APF, NNR's step-back and settings
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// 2026-10-31: Prioritize selected NNR warning choices; J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-11-14: The RXL switch beside APF and the RXL settings below APF tune; J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import SwiftUI

/// The Noise section: the RX panel's noise buttons (``RxPanelModel``), each
/// one the Core cannot run greyed with the Core's reason, and NNR marked in
/// the warning colour with the Core's reason and Try again while the Core
/// holds it back; then APF, in every mode as on the desktop flag, with its
/// tune for CW and its type, bandwidth and gain; then the receive leveler, RXL (``RxLevelerSection``); then
/// the reducers' settings (``NnrSettingsSection``).
struct NoiseSection: View {
    @ObservedObject var model: ModesTabModel
    @ObservedObject var rx: RxPanelModel
    /// Where this is drawn, for FX's sheet.
    var fxSurface = FxModel.Surface.modesTab

    var body: some View {
        ModesChrome.section("Noise") {
            ModesChrome.grid(columns: 4) {
                ForEach(rx.noise) { button in
                    PanelButton(label: button.label, lit: button.lit, style: .dsp, disabled: button.reason != nil,
                                warning: button.warning != nil) {
                        rx.tap(button)
                    }
                    .accessibilityHint(button.reason ?? button.warning ?? "")
                }
                PanelButton(label: "APF", lit: model.apf == true, style: .dsp, disabled: model.apfReason != nil) {
                    model.toggleApf()
                }
                .accessibilityHint(model.apfReason ?? "")
                .accessibilityIdentifier("modesApf")
                PanelButton(label: "RXL", lit: (model.rxlMode ?? .off) != .off, style: .dsp,
                            disabled: model.rxlReason != nil) {
                    model.toggleRxl()
                }
                .accessibilityHint(model.rxlReason ?? "")
                .accessibilityIdentifier("modesRxl")
                FxButton(fx: rx.fx, surface: fxSurface)
            }
            FxLine(fx: rx.fx, surface: fxSurface)
            NnrStepBack(rx: rx, identifier: "modesNnr")
            ForEach(rx.noise.filter { $0.reason != nil && !($0.id == "NNR" && rx.nnrPriorityReason != nil) }) { button in
                ModesChrome.note("\(button.label): \(button.reason ?? "")")
            }
            if let reason = model.apfReason {
                ModesChrome.note("APF: \(reason)")
            }
            PanelSliderRow(label: "APF tune", value: model.apfTuneHz,
                           range: ModesTabModel.apfTuneRange,
                           accessibility: "APF tune", format: { "\(Int($0.rounded())) Hz" },
                           greyed: model.apfTuneReason != nil, notConfirmed: model.isUnconfirmed("apfTuneHz")) {
                model.setApfTune($0)
            }
            .accessibilityIdentifier("modesApfTune")
            if let reason = model.apfTuneReason {
                ModesChrome.note("APF tune: \(reason)")
            }
            ApfShapeRows(model: model)
            RxLevelerSection(model: model)
            NnrSettingsSection(model: model, rx: rx)
        }
    }
}

/// The CW peak filter's type, bandwidth and gain (the desktop's Setup > DSP
/// > CW and its flag), greyed with the reason on a Core without them.
struct ApfShapeRows: View {
    @ObservedObject var model: ModesTabModel

    var body: some View {
        ModesChrome.caption("APF type:")
        ModesChrome.grid(columns: 2) {
            ForEach(ModesTabModel.apfTypeNames.indices, id: \.self) { type in
                let name = ModesTabModel.apfTypeNames[type]
                PanelButton(label: name, lit: model.apfType == Int64(type), style: .blue,
                            disabled: model.apfShapeReason != nil || model.apfType == nil) {
                    model.selectApfType(type)
                }
                .accessibilityLabel("APF type \(name)")
                .accessibilityHint(model.apfShapeReason ?? "")
                .accessibilityIdentifier("modesApfType\(type)")
            }
        }
        PanelSliderRow(label: "Bandwidth", value: model.apfBandwidthHz, range: ModesTabModel.apfBandwidthRange,
                       accessibility: "APF bandwidth", format: { "\(Int($0.rounded())) Hz" },
                       greyed: model.apfShapeReason != nil, notConfirmed: model.isUnconfirmed("apfBandwidthHz")) {
            model.setApfBandwidth($0)
        }
        .accessibilityIdentifier("modesApfBandwidth")
        .spokenAsGreyed(model.apfShapeReason, label: "APF bandwidth",
                        value: model.apfBandwidthHz.map { "\(Int($0.rounded())) Hz" } ?? "", id: "modesApfBandwidth")
        PanelSliderRow(label: "APF gain", value: model.apfGain, range: ModesTabModel.apfGainRange,
                       accessibility: "APF gain", format: { String(format: "%.1f dB", $0 / 10) },
                       greyed: model.apfShapeReason != nil, notConfirmed: model.isUnconfirmed("apfGain")) {
            model.setApfGain($0)
        }
        .accessibilityIdentifier("modesApfGain")
        .spokenAsGreyed(model.apfShapeReason, label: "APF gain",
                        value: model.apfGain.map { String(format: "%.1f dB", $0 / 10) } ?? "", id: "modesApfGain")
        if let reason = model.apfShapeReason {
            ModesChrome.note("APF type, bandwidth and gain: \(reason)")
        }
    }
}
