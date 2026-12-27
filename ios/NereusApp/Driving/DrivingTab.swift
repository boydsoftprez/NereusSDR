// NereusSDR for iOS: the Driving tab: the page it shows, and the Settings page's large controls with PTT at their foot
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import NereusMirror
import NereusModels
import SwiftUI

/// The Driving tab: the page ``DrivingModel`` says shows. It opens to the
/// road page (``DrivingRoadPage``); Settings holds the receive and transmit rows.
struct DrivingTab: View {
    private let app: AppModel
    private let main: MainScreenModel
    private let flow: ConnectionFlow
    /// The page's own state, which the app keeps. It says nothing when the
    /// band draws: only the band's own view redraws with the band.
    @ObservedObject private var driving: DrivingModel
    /// Whether this tab is the one showing (`tabShown`).
    @Environment(\.bandOnScreen) private var onScreen

    init(app: AppModel, main: MainScreenModel, flow: ConnectionFlow, driving: DrivingModel) {
        self.app = app
        self.main = main
        self.flow = flow
        self.driving = driving
        #if DEBUG
        app.drivingPagesMadeForTesting += 1
        #endif
    }

    var body: some View {
        Group {
            switch driving.page {
            case .settings:
                DrivingSettingsPage(app: app, main: main, flow: flow, driving: driving)
            case .road, .wheel:
                // The wheel stands on the road page, in place of its six buttons.
                DrivingRoadPage(app: app, main: main, flow: flow, model: driving)
            case .band, .slices, .steps:
                DrivingPicker(app: app, main: main, model: driving)
            }
        }
        .background(ChromeColours.panel.ignoresSafeArea(edges: [.top, .horizontal]))
        .onChange(of: onScreen, initial: true) { _, shown in
            if shown {
                driving.appeared()
            } else {
                driving.disappeared()
            }
        }
        .onDisappear { driving.disappeared() }
    }
}

/// The page of large buttons that is open: the bands, the slices or the steps.
private struct DrivingPicker: View {
    @ObservedObject var app: AppModel
    let main: MainScreenModel
    @ObservedObject var model: DrivingModel

    var body: some View {
        let linkUp = app.connection == .connected
        switch model.page {
        case .band: DrivingBandPage(main: main, model: model, linkUp: linkUp)
        case .slices: DrivingSlicePage(main: main, model: model, linkUp: linkUp)
        case .steps: DrivingStepPage(main: main, model: model, linkUp: linkUp)
        case .road, .wheel, .settings: EmptyView()
        }
    }
}

/// The controls set less often: the slice's step, RX width, AGC-T and noise,
/// then mic gain, drive, tune power, TX width, VOX and anti-VOX, each a
/// large − and + around its value, with PTT pinned at the foot. Every control
/// is the Modes tab's or the TX panel's own, on the same models, so a change
/// here shows there and one refused there is refused here. Wide screens set
/// receive and transmit side by side; a phone on its side has PTT at the right.
private struct DrivingSettingsPage: View {
    @ObservedObject var app: AppModel
    @ObservedObject var main: MainScreenModel
    @ObservedObject var flow: ConnectionFlow
    @ObservedObject var driving: DrivingModel
    @ObservedObject private var transmit: TransmitModel
    @ObservedObject private var model: ModesTabModel
    @ObservedObject private var rx: RxPanelModel
    @State private var nrListOpen = false

    init(app: AppModel, main: MainScreenModel, flow: ConnectionFlow, driving: DrivingModel) {
        self.app = app
        self.main = main
        self.flow = flow
        self.driving = driving
        transmit = main.transmit
        model = main.modes
        rx = main.rx
    }

    var body: some View {
        GeometryReader { proxy in
            let columns = proxy.size.width >= DrivingLayout.twoColumns
            let side = proxy.size.height < DrivingLayout.short && proxy.size.width > proxy.size.height
            VStack(spacing: 0) {
                DrivingTopRow(model: driving, station: driving.station, transmit: transmit,
                              link: DrivingRoadPage.link(app, flow), core: main.coreName ?? app.coreHost, settings: true)
                    .padding(.horizontal, 10)
                    .frame(height: 60)
                    .background(ChromeColours.bar)
                    .overlay(alignment: .bottom) {
                        Rectangle().fill(ChromeColours.barBorder).frame(height: 1)
                    }
                HStack(spacing: 0) {
                    ScrollView {
                        DrivingControls(model: model, slices: model.slices, rx: rx, transmit: transmit,
                                        columns: columns, openNr: { nrListOpen = true })
                            .padding(.horizontal, 10)
                            .padding(.vertical, 8)
                    }
                    .scrollBounceBehavior(.basedOnSize)
                    .accessibilityIdentifier("drivingPage")
                    if side {
                        ptt
                            .frame(width: DrivingLayout.pttSideWidth)
                            .padding(.vertical, 8)
                            .padding(.trailing, 10)
                    }
                }
                VStack(spacing: 8) {
                    // Why PTT did not key, and Take transmit where the Core offers it.
                    DrivingNotices(main: main, driving: driving.transmit, transmit: transmit,
                                   slices: driving.station.slices, rx: rx, rowNote: model.note)
                    if !side {
                        ptt
                            .frame(height: DrivingLayout.pttHeight)
                            .padding(.bottom, 8)
                    }
                }
                .padding(.horizontal, 10)
                .padding(.top, side ? 0 : 8)
            }
            .overlay {
                if nrListOpen {
                    DrivingNrList(rx: rx) { nrListOpen = false }
                }
            }
        }
        .environment(\.panelButtonHeight, DrivingLayout.rowHeight)
        .environment(\.panelTextScale, 1.25)
    }

    private var ptt: some View {
        DrivingPtt(driving: driving.transmit, transmit: transmit, station: driving.station,
                   moving: driving.transmit.moving, linkUp: app.connection == .connected)
    }
}

/// The rows, in one column or two.
private struct DrivingControls: View {
    @ObservedObject var model: ModesTabModel
    @ObservedObject var slices: BandSlicesModel
    @ObservedObject var rx: RxPanelModel
    @ObservedObject var transmit: TransmitModel
    let columns: Bool
    let openNr: () -> Void

    private var chainEditable: Bool { transmit.settingsEditable(ModesTabModel.chainVersion) }
    private var filterEditable: Bool { transmit.settingsEditable(1) && !transmit.inCw }

    var body: some View {
        let layout = columns ? AnyLayout(HStackLayout(alignment: .top, spacing: 16))
            : AnyLayout(VStackLayout(alignment: .leading, spacing: 14))
        layout {
            receive
            transmitRows
        }
    }

    // MARK: Receive

    private var receive: some View {
        let listened = slices.active.flatMap { $0.listening ? $0 : nil }
        return VStack(alignment: .leading, spacing: DrivingLayout.gap) {
            if let listened {
                ModesOwnerBlock(slices: slices, entry: listened, nudged: false)
            }
            Group {
                stepRow
                rxWidthRow
                agcRow
                noiseRow
            }
            // Another device controls this slice: nothing here may change it.
            .disabled(listened != nil)
            .opacity(listened == nil ? 1 : VfoFlagView.dimmed)
        }
    }

    private var stepRow: some View {
        let active = slices.active
        let steps = slices.catalog?.tuneSteps ?? []
        func pick(up: Bool) -> (() -> Void)? {
            guard let active, let step = DrivingSteps.tuneStep(from: active.stepHz, up: up, in: steps) else {
                return nil
            }
            return { slices.setStep(step.hz, sliceId: active.id) }
        }
        return DrivingChoiceRow(label: "Step",
                                value: BandTuningModel.stepLabel(stepHz: active?.stepHz, steps: steps) ?? "--",
                                accessibility: "Tuning step", identifier: "drivingStep",
                                down: pick(up: false), up: pick(up: true)) {}
    }

    private var rxWidthRow: some View {
        let width: Int64? = model.filterLowHz.flatMap { low in model.filterHighHz.map { $0 - low } }
        func pick(wider: Bool) -> (() -> Void)? {
            DrivingSteps.preset(from: width, wider: wider, in: rx.presets).map { preset in
                { rx.selectPreset(preset) }
            }
        }
        return DrivingChoiceRow(label: "RX width", value: width.map { BandSlice.widthText(hz: Double($0)) } ?? "--",
                                accessibility: "Receive filter width", identifier: "drivingRxWidth",
                                down: pick(wider: false), up: pick(wider: true)) {}
    }

    private var agcRow: some View {
        DrivingLevelRow(value: model.agcThreshold, range: model.agcThresholdRange, press: 5,
                        accessibility: "AGC threshold", identifier: "drivingAgc", format: Self.whole,
                        notConfirmed: model.isUnconfirmed("agcThreshold"), onChange: { model.setAgcThreshold($0) }) {
            DrivingLabel(text: "AGC-T")
        } trailing: {
            PanelButton(label: "AUTO", lit: model.autoAgc == true, style: .dsp, disabled: model.autoAgc == nil) {
                model.toggleAutoAgc()
            }
            .frame(width: 58)
            .accessibilityLabel("Automatic AGC threshold")
            .accessibilityIdentifier("drivingAutoAgc")
        }
    }

    private var noiseRow: some View {
        let running = DrivingNrList.reductions(rx.noise).first(where: \.lit)
        return HStack(spacing: DrivingLayout.gap) {
            DrivingLabel(text: "Noise")
            noiseSwitch("NB")
            PanelButton(label: (running?.label ?? "NR") + " \u{25BE}", lit: running != nil, style: .dsp,
                        disabled: rx.noise.isEmpty, warning: running?.warning != nil, action: openNr)
                .accessibilityLabel("Noise reduction")
                .accessibilityValue(running?.label ?? "Off")
                .accessibilityHint(running?.warning ?? "")
                .accessibilityIdentifier("drivingNr")
            noiseSwitch("ANF")
            noiseSwitch("SNB")
        }
    }

    @ViewBuilder
    private func noiseSwitch(_ id: String) -> some View {
        if let button = rx.noise.first(where: { $0.id == id }) {
            PanelButton(label: button.label, lit: button.lit, style: .dsp, disabled: button.reason != nil) {
                rx.tap(button)
            }
            .accessibilityHint(button.reason ?? "")
            .accessibilityIdentifier("driving" + id)
        }
    }

    // MARK: Transmit

    private var transmitRows: some View {
        VStack(alignment: .leading, spacing: DrivingLayout.gap) {
            DrivingLevelRow(value: MicGainRow.shown(model), range: model.micGainRange, press: 1,
                            accessibility: "Microphone gain", identifier: "drivingMicGain", format: Self.decibels,
                            greyed: MicGainRow.range(model, transmit) == nil,
                            notConfirmed: model.isUnconfirmed(ModesTabModel.Transmit.micGainDb, transmit: true),
                            onChange: { model.setMicGain($0) }) {
                DrivingLabel(text: "Mic gain")
            } trailing: {}
            DrivingLevelRow(value: transmit.rfPower, range: transmit.powerControl.range,
                            press: DrivingSteps.powerPress(transmit.powerControl.range),
                            accessibility: "Drive power", identifier: "drivingRfPower", format: transmit.powerControl.text,
                            greyed: !transmit.settingsEditable(1) || transmit.rfPowerSourceReason != nil,
                            notConfirmed: transmit.isUnconfirmed("power"), limit: transmit.limitInForce(.rfPower),
                            onChange: { transmit.setRfPower($0) }) {
                DrivingLabel(text: "Drive")
            } trailing: {}
            DrivingLevelRow(value: transmit.tunePower, range: transmit.tuneControl.range,
                            press: DrivingSteps.powerPress(transmit.tuneControl.range),
                            accessibility: "Tune power", identifier: "drivingTunePower", format: transmit.tuneControl.text,
                            greyed: !(transmit.settingsEditable(2) && transmit.tunePowerAvailable)
                                || transmit.tunePowerSourceReason != nil,
                            notConfirmed: transmit.isUnconfirmed("tunePowerForTxBand"), limit: transmit.limitInForce(.tune),
                            onChange: { transmit.setTunePower($0) }) {
                DrivingLabel(text: "Tune pwr")
            } trailing: {}
            txWidthRow
            voxRow
            antiVoxRow
            ForEach(Self.reasons(transmit), id: \.self) { reason in
                Text(reason)
                    .font(.system(size: 13))
                    .foregroundStyle(ChromeColours.textDim)
                    .fixedSize(horizontal: false, vertical: true)
            }
        }
    }

    private var txWidthRow: some View {
        let low = model.txFilterLowHz
        let high = model.txFilterHighHz
        func press(up: Bool) -> (() -> Void)? {
            guard filterEditable, let low, let high,
                  DrivingSteps.txHighEdge(from: high, lowHz: low, up: up) != high else {
                return nil
            }
            return { transmit.stepTxFilterHigh(up: up) }
        }
        let width: Int64? = low.flatMap { low in high.map { $0 - low } }
        return DrivingChoiceRow(label: "TX width", value: width.map { BandSlice.widthText(hz: Double($0)) } ?? "--",
                                accessibility: "Transmit filter width", identifier: "drivingTxWidth",
                                down: press(up: false), up: press(up: true)) {
            PanelButton(label: "= RX", lit: false, style: .dsp, disabled: !filterEditable) {
                model.matchRx()
            }
            .frame(width: 58)
            .accessibilityLabel("Match RX")
            .accessibilityHint("Sets the TX filter to the receive filter")
            .accessibilityIdentifier("drivingMatchRx")
        }
    }

    private var voxRow: some View {
        DrivingLevelRow(value: transmit.voxThresholdDb, range: TransmitModel.voxThresholdRange, press: 2,
                        accessibility: "VOX level", identifier: "drivingVoxLevel", format: Self.decibels,
                        greyed: !chainEditable || transmit.inCw, notConfirmed: transmit.isUnconfirmed("voxThresholdDb"),
                        onChange: { transmit.setVoxThreshold($0) }) {
            // VOX that is on can always be switched off, as on the TX panel.
            PanelButton(label: "VOX", lit: transmit.vox, style: .dsp,
                        disabled: (TxPanel.voxReason(transmit) != nil && !transmit.vox) || transmit.inCw) {
                transmit.toggleVox()
            }
            .frame(width: DrivingLayout.labelWidth)
            .accessibilityHint(TxPanel.voxReason(transmit) ?? "")
            .accessibilityIdentifier("drivingVox")
        } trailing: {}
    }

    private var antiVoxRow: some View {
        DrivingLevelRow(value: transmit.antiVoxGainDb, range: TransmitModel.antiVoxGainRange, press: 2,
                        accessibility: "Anti-VOX gain", identifier: "drivingAntiVoxGain", format: Self.decibels,
                        greyed: !transmit.settingsEditable(5), notConfirmed: transmit.isUnconfirmed("antiVoxGainDb"),
                        onChange: { transmit.setAntiVoxGain($0) }) {
            PanelButton(label: "Anti-VOX", lit: transmit.antiVoxRun == true, style: .dsp,
                        disabled: !transmit.settingsEditable(1) || transmit.antiVoxRun == nil) {
                transmit.toggleAntiVox()
            }
            .frame(width: DrivingLayout.labelWidth)
            .accessibilityIdentifier("drivingAntiVox")
        } trailing: {}
    }

    /// Why a transmit row is greyed, each reason once.
    static func reasons(_ transmit: TransmitModel) -> [String] {
        if let reason = transmit.settingsReason(1) {
            return ["Transmit settings: " + reason]
        }
        var reasons: [String] = []
        if transmit.micMuted {
            reasons.append("Mic gain: " + TransmitModel.micMutedText)
        }
        if let reason = transmit.rfPowerSourceReason {
            reasons.append("Drive: " + reason)
        }
        if !transmit.tunePowerAvailable {
            reasons.append("Tune pwr: " + TransmitModel.tunePowerOlderCoreText)
        } else if let reason = transmit.tunePowerSourceReason {
            reasons.append("Tune pwr: " + reason)
        }
        if let reason = TxPanel.voxReason(transmit) {
            reasons.append((transmit.inCw ? "TX width and VOX: " : "VOX: ") + reason)
        }
        if let reason = transmit.antiVoxRunReason ?? transmit.antiVoxGainReason {
            reasons.append("Anti-VOX: " + reason)
        }
        return reasons
    }

    private static func whole(_ value: Double) -> String {
        String(Int(value.rounded()))
    }

    private static func decibels(_ value: Double) -> String {
        "\(Int(value.rounded())) dB"
    }
}
