// NereusSDR for iOS: the Driving tab's Settings page: ten rows of large controls, noise, RX width and RF Power largest, with PTT
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import NereusMirror
import NereusModels
import SwiftUI

/// The controls set less often than the road page's (R-IOS-67): noise, RX
/// width and RF Power, large; then step, AGC-T, mic gain, tune power, TX
/// width, VOX and anti-VOX, each a large − and + around its value. Every
/// control is the Modes tab's or the TX panel's own, on the same models, so a
/// change here shows there and one refused there is refused here. PTT stays
/// at the foot, or at the right of a page held sideways.
struct DrivingSettingsPage: View {
    @ObservedObject var app: AppModel
    @ObservedObject var main: MainScreenModel
    @ObservedObject var flow: ConnectionFlow
    @ObservedObject var model: DrivingModel
    @ObservedObject private var transmit: TransmitModel
    @ObservedObject private var modes: ModesTabModel
    @ObservedObject private var rx: RxPanelModel
    @State private var nrListOpen = false

    init(app: AppModel, main: MainScreenModel, flow: ConnectionFlow, model: DrivingModel) {
        self.app = app
        self.main = main
        self.flow = flow
        self.model = model
        transmit = main.transmit
        modes = main.modes
        rx = main.rx
    }

    var body: some View {
        GeometryReader { proxy in
            let layout = DrivingSettingsLayout(proxy.size)
            VStack(spacing: 0) {
                DrivingTopRow(model: model, station: model.station, transmit: transmit,
                              link: DrivingRoadPage.link(app, flow), core: main.coreName ?? app.coreHost, settings: true,
                              narrow: proxy.size.width < DrivingTopRow.narrowBelow)
                    .padding(.horizontal, DrivingSettingsLayout.margin)
                    .frame(height: layout.topHeight)
                    .background(ChromeColours.bar)
                    .overlay(alignment: .bottom) {
                        Rectangle().fill(ChromeColours.barBorder).frame(height: 1)
                    }
                HStack(spacing: 0) {
                    rows(layout)
                    if layout.side {
                        ptt(layout)
                            .frame(width: layout.pttWidth)
                            .padding(.vertical, 8)
                            .padding(.trailing, DrivingSettingsLayout.margin)
                    }
                }
                VStack(spacing: 8) {
                    // With nothing to say, the space above PTT.
                    // Why PTT did not key, and Take transmit where the Core offers it.
                    DrivingNotices(main: main, driving: model.transmit, transmit: transmit,
                                   slices: model.station.slices, rx: rx, rowNote: modes.note)
                    if !layout.side {
                        ptt(layout)
                            .frame(height: layout.pttHeight)
                            .padding(.bottom, 8)
                    }
                }
                .padding(.horizontal, DrivingSettingsLayout.margin)
            }
        }
    }

    /// The rows, and the noise reduction list over them: never over PTT.
    private func rows(_ layout: DrivingSettingsLayout) -> some View {
        ScrollView {
            DrivingControls(model: modes, slices: modes.slices, rx: rx, transmit: transmit,
                            linkUp: app.connection == .connected, layout: layout, openNr: { nrListOpen = true })
                .padding(.horizontal, DrivingSettingsLayout.margin)
                .padding(.top, 8)
        }
        .scrollBounceBehavior(.basedOnSize)
        .logbookSharpTop()
        // Says that there is more below, when there is.
        .scrollIndicatorsFlash(onAppear: true)
        .accessibilityIdentifier("drivingPage")
        .overlay {
            if nrListOpen {
                DrivingNrList(rx: rx, columns: layout.columns ? 4 : 2) { nrListOpen = false }
            }
        }
    }

    private func ptt(_ layout: DrivingSettingsLayout) -> some View {
        DrivingPtt(driving: model.transmit, transmit: transmit, station: model.station, moving: model.transmit.moving,
                   linkUp: app.connection == .connected, labelPoints: layout.pttPoints, subPoints: layout.pttSubPoints)
    }
}

/// How large each part of the Settings page is, from the room it has.
struct DrivingSettingsLayout: Equatable {
    static let margin: CGFloat = 10
    /// Between the two columns.
    static let columnGap: CGFloat = 16
    /// From this width the rows stand in two columns.
    private static let twoColumns: CGFloat = 640

    /// PTT stands at the right, from top to bottom.
    let side: Bool
    let columns: Bool
    let topHeight: CGFloat
    /// Noise, RX width and RF Power.
    let large: DrivingRow
    let small: DrivingRow
    /// Between the rows.
    let gap: CGFloat
    /// Across the foot, and at the side.
    let pttHeight: CGFloat
    let pttWidth: CGFloat
    let pttPoints: CGFloat
    let pttSubPoints: CGFloat
    /// The words for why a row is grayed.
    let reasonPoints: CGFloat

    init(_ size: CGSize) {
        let iPad = DrivingRoadLayout.Measures(size).large
        side = size.width > size.height
        columns = size.width >= Self.twoColumns
        topHeight = side && !iPad ? 50 : 60
        gap = iPad ? 8 : 5
        pttHeight = iPad ? 180 : 68
        pttWidth = iPad ? 180 : 104
        pttPoints = iPad ? 60 : 28
        pttSubPoints = iPad ? 22 : 15
        reasonPoints = iPad ? 17 : 13
        let room = size.width - 2 * Self.margin - (side ? pttWidth + Self.margin : 0)
        let column = columns ? (room - Self.columnGap) / 2 : room
        if iPad {
            large = DrivingRow(large: true, height: 124, buttonWidth: min((column * 0.21).rounded(.down), 96),
                               labelWidth: 84, iconPoints: 34, valuePoints: 44, labelPoints: 18, wordPoints: 20)
            small = DrivingRow(height: 76, buttonWidth: min((column * 0.16).rounded(.down), 72), labelWidth: 84,
                               trailingWidth: 62, iconPoints: 24, valuePoints: 24, labelPoints: 16, wordPoints: 16)
        } else if side {
            // Low enough that five rows fit under each other.
            let narrow = column < 280
            let label: CGFloat = narrow ? 58 : 64
            large = DrivingRow(large: true, height: 56, buttonWidth: narrow ? 50 : 58, labelWidth: label, gap: 5,
                               iconPoints: 24, valuePoints: 26, labelPoints: 14, wordPoints: 14)
            small = DrivingRow(buttonWidth: narrow ? 44 : 46, labelWidth: label, trailingWidth: narrow ? 44 : 46, gap: 5,
                               iconPoints: 18, valuePoints: 18, labelPoints: 13, wordPoints: 12)
        } else {
            large = DrivingRow(large: true, height: DrivingLayout.largeRow, buttonWidth: 74, iconPoints: 28,
                               valuePoints: 32, labelPoints: 16, wordPoints: 18)
            small = DrivingRow()
        }
    }
}

/// The rows, in one column or two, and under them why any of them is grayed.
private struct DrivingControls: View {
    @ObservedObject var model: ModesTabModel
    @ObservedObject var slices: BandSlicesModel
    @ObservedObject var rx: RxPanelModel
    @ObservedObject var transmit: TransmitModel
    let linkUp: Bool
    let layout: DrivingSettingsLayout
    let openNr: () -> Void

    private var chainEditable: Bool { transmit.settingsEditable(ModesTabModel.chainVersion) }
    private var filterEditable: Bool { transmit.settingsEditable(1) && !transmit.inCw }
    /// The slice in view, when another device controls it: no receive row may change it.
    private var listened: BandSlicesModel.Entry? { slices.active.flatMap { $0.listening ? $0 : nil } }

    var body: some View {
        let stack = layout.columns ? AnyLayout(HStackLayout(alignment: .top, spacing: DrivingSettingsLayout.columnGap))
            : AnyLayout(VStackLayout(alignment: .leading, spacing: layout.gap))
        stack {
            VStack(alignment: .leading, spacing: layout.gap) {
                if let listened {
                    ModesOwnerBlock(slices: slices, entry: listened, nudged: false)
                }
                Group {
                    noiseRow.modifier(receive)
                    rxWidthRow.modifier(receive)
                    rfPowerRow
                }
                .drivingRow(layout.large)
                Group {
                    stepRow.modifier(receive)
                    agcRow.modifier(receive)
                }
                .drivingRow(layout.small)
            }
            VStack(alignment: .leading, spacing: layout.gap) {
                Group {
                    micGainRow
                    tunePowerRow
                    txWidthRow
                    voxRow
                    antiVoxRow
                }
                .drivingRow(layout.small)
                if linkUp {
                    reasons
                }
            }
        }
        // With the link lost PTT says so, and nothing here acts.
        .modifier(Grayed(on: !linkUp))
    }

    private var receive: Grayed { Grayed(on: listened != nil) }

    private struct Grayed: ViewModifier {
        let on: Bool

        func body(content: Content) -> some View {
            content.disabled(on).opacity(on ? VfoFlagView.dimmed : 1)
        }
    }

    @ViewBuilder
    private var reasons: some View {
        let reasons = DrivingReasons.lines(DrivingReasons.receive(slices: slices, rx: rx, model: model)
            + DrivingReasons.transmit(transmit))
        if !reasons.isEmpty {
            VStack(alignment: .leading, spacing: 4) {
                ForEach(Array(reasons.enumerated()), id: \.element) { index, reason in
                    Text(reason)
                        .font(.system(size: layout.reasonPoints))
                        .foregroundStyle(ChromeColours.textDim)
                        .fixedSize(horizontal: false, vertical: true)
                        .accessibilityIdentifier("drivingRowReason\(index)")
                }
            }
            .padding(.top, 2)
            .padding(.bottom, 4)
        }
    }

    // MARK: Noise, RX width and RF Power

    private var noiseRow: some View {
        let reductions = DrivingNrList.reductions(rx.noise)
        let running = reductions.first(where: \.lit)
        return HStack(spacing: layout.large.gap) {
            DrivingLabel(text: "Noise")
            noiseSwitch("NB")
            PanelButton(label: (running?.label ?? "NR") + " \u{25BE}", lit: running != nil, style: .dsp,
                        disabled: reductions.allSatisfy { $0.reason != nil }, warning: running?.warning != nil, action: openNr)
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

    private var rfPowerRow: some View {
        DrivingLevelRow(value: transmit.rfPower, range: transmit.powerControl.range,
                        press: DrivingSteps.powerPress(transmit.powerControl.range),
                        accessibility: "RF power", identifier: "drivingRfPower", format: transmit.powerControl.text,
                        greyed: !transmit.settingsEditable(1) || transmit.rfPowerSourceReason != nil,
                        notConfirmed: transmit.isUnconfirmed("power"), limit: transmit.limitInForce(.rfPower),
                        onChange: { transmit.setRfPower($0) }) {
            DrivingLabel(text: DrivingReasons.rfPower)
        } trailing: {}
    }

    // MARK: Step and AGC-T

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

    private var agcRow: some View {
        DrivingLevelRow(value: model.agcThreshold, range: model.agcThresholdRange, press: 5,
                        accessibility: "AGC threshold", identifier: "drivingAgc", format: Self.whole,
                        notConfirmed: model.isUnconfirmed("agcThreshold"), onChange: { model.setAgcThreshold($0) }) {
            DrivingLabel(text: "AGC-T")
        } trailing: {
            PanelButton(label: "AUTO", lit: model.autoAgc == true, style: .dsp, disabled: model.autoAgc == nil) {
                model.toggleAutoAgc()
            }
            .frame(width: layout.small.trailingWidth)
            .accessibilityLabel("Automatic AGC threshold")
            .accessibilityIdentifier("drivingAutoAgc")
        }
    }

    // MARK: Transmit

    private var micGainRow: some View {
        DrivingLevelRow(value: MicGainRow.shown(model), range: model.micGainRange, press: 1,
                        accessibility: "Microphone gain", identifier: "drivingMicGain", format: Self.decibels,
                        greyed: MicGainRow.range(model, transmit) == nil,
                        notConfirmed: model.isUnconfirmed(ModesTabModel.Transmit.micGainDb, transmit: true),
                        onChange: { model.setMicGain($0) }) {
            DrivingLabel(text: DrivingReasons.micGain)
        } trailing: {}
    }

    private var tunePowerRow: some View {
        DrivingLevelRow(value: transmit.tunePower, range: transmit.tuneControl.range,
                        press: DrivingSteps.powerPress(transmit.tuneControl.range),
                        accessibility: "Tune power", identifier: "drivingTunePower", format: transmit.tuneControl.text,
                        greyed: !(transmit.settingsEditable(2) && transmit.tunePowerAvailable)
                            || transmit.tunePowerSourceReason != nil,
                        notConfirmed: transmit.isUnconfirmed("tunePowerForTxBand"), limit: transmit.limitInForce(.tune),
                        onChange: { transmit.setTunePower($0) }) {
            DrivingLabel(text: DrivingReasons.tunePower)
        } trailing: {}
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
        return DrivingChoiceRow(label: DrivingReasons.txWidth,
                                value: width.map { BandSlice.widthText(hz: Double($0)) } ?? "--",
                                accessibility: "Transmit filter width", identifier: "drivingTxWidth",
                                down: press(up: false), up: press(up: true)) {
            PanelButton(label: "= RX", lit: false, style: .dsp, disabled: !filterEditable) {
                model.matchRx()
            }
            .frame(width: layout.small.trailingWidth)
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
            PanelButton(label: DrivingReasons.vox, lit: transmit.vox, style: .dsp,
                        disabled: (TxPanel.voxReason(transmit) != nil && !transmit.vox) || transmit.inCw) {
                transmit.toggleVox()
            }
            .frame(width: layout.small.labelWidth)
            .accessibilityHint(TxPanel.voxReason(transmit) ?? "")
            .accessibilityIdentifier("drivingVox")
        } trailing: {}
    }

    private var antiVoxRow: some View {
        DrivingLevelRow(value: transmit.antiVoxGainDb, range: TransmitModel.antiVoxGainRange, press: 2,
                        accessibility: "Anti-VOX gain", identifier: "drivingAntiVoxGain", format: Self.decibels,
                        greyed: !transmit.settingsEditable(5), notConfirmed: transmit.isUnconfirmed("antiVoxGainDb"),
                        onChange: { transmit.setAntiVoxGain($0) }) {
            PanelButton(label: DrivingReasons.antiVox, lit: transmit.antiVoxRun == true, style: .dsp,
                        disabled: !transmit.settingsEditable(1) || transmit.antiVoxRun == nil) {
                transmit.toggleAntiVox()
            }
            .frame(width: layout.small.labelWidth)
            .accessibilityIdentifier("drivingAntiVox")
        } trailing: {}
    }

    private static func whole(_ value: Double) -> String {
        String(Int(value.rounded()))
    }

    private static func decibels(_ value: Double) -> String {
        "\(Int(value.rounded())) dB"
    }
}

/// Why rows of the Settings page are grayed, with the rows' own names.
@MainActor
enum DrivingReasons {
    struct Reason: Equatable {
        let row: String
        let words: String
    }

    static let rfPower = "RF Power"
    static let micGain = "Mic gain"
    static let tunePower = "Tune Power"
    static let txWidth = "TX width"
    static let vox = "VOX"
    static let antiVox = "Anti-VOX"
    static let onePresetText = "This mode has one filter width."

    /// One line for each reason, with every row it holds for: "TX width and VOX: ...".
    static func lines(_ reasons: [Reason]) -> [String] {
        var order: [String] = []
        var rows: [String: [String]] = [:]
        for reason in reasons {
            if rows[reason.words] == nil {
                order.append(reason.words)
            }
            if rows[reason.words]?.contains(reason.row) != true {
                rows[reason.words, default: []].append(reason.row)
            }
        }
        return order.map { words in
            let names = rows[words] ?? []
            let named = names.count < 2 ? names.joined()
                : names.dropLast().joined(separator: ", ") + " and " + (names.last ?? "")
            return named + ": " + words
        }
    }

    /// The receive rows', while a slice this phone controls is in view.
    static func receive(slices: BandSlicesModel, rx: RxPanelModel, model: ModesTabModel) -> [Reason] {
        guard let active = slices.active, !active.listening, let catalog = slices.catalog else {
            return []
        }
        let older = ConnectionFlow.needsNewerCoreText
        var reasons = ["NB", "ANF", "SNB"].compactMap { id in
            rx.noise.first { $0.id == id }?.reason.map { Reason(row: id, words: $0) }
        }
        let reductions = DrivingNrList.reductions(rx.noise)
        if let words = reductions.first?.reason, reductions.allSatisfy({ $0.reason != nil }) {
            reasons.append(Reason(row: "NR", words: words))
        }
        if catalog.filterPresets.isEmpty {
            reasons.append(Reason(row: "RX width", words: older))
        } else if rx.presets.count < 2 {
            reasons.append(Reason(row: "RX width", words: onePresetText))
        }
        if catalog.tuneSteps.isEmpty || active.stepHz == nil {
            reasons.append(Reason(row: "Step", words: older))
        }
        if model.agcThreshold == nil || model.agcThresholdRange == nil {
            reasons.append(Reason(row: "AGC-T", words: older))
        }
        if model.autoAgc == nil {
            reasons.append(Reason(row: "AUTO", words: older))
        }
        return reasons
    }

    /// The transmit rows'. What holds for all of them is said once.
    static func transmit(_ transmit: TransmitModel) -> [Reason] {
        if let reason = transmit.settingsReason(1) {
            return [Reason(row: "Transmit settings", words: reason)]
        }
        let chain = transmit.settingsReason(ModesTabModel.chainVersion)
        let all: [(String, String?)] = [
            (rfPower, transmit.rfPowerSourceReason),
            (micGain, transmit.micMuted ? TransmitModel.micMutedText : chain),
            (tunePower, transmit.tunePowerAvailable ? transmit.tunePowerSourceReason : TransmitModel.tunePowerOlderCoreText),
            (txWidth, transmit.cwNotUsedReason),
            (vox, TxPanel.voxReason(transmit)),
            (vox, chain),
            (antiVox, transmit.antiVoxRunReason),
            (antiVox, transmit.antiVoxGainReason),
        ]
        return all.compactMap { row, words in words.map { Reason(row: row, words: $0) } }
    }
}
