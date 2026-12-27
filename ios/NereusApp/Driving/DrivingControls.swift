// NereusSDR for iOS: the Driving tab's large controls: a value between − and +, the wide PTT and the noise reduction list
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusLink
import NereusMirror
import NereusModels
import SwiftUI

/// The Driving tab's measures.
enum DrivingLayout {
    static let rowHeight: CGFloat = 48
    static let buttonWidth: CGFloat = 54
    static let labelWidth: CGFloat = 70
    static let gap: CGFloat = 6
    /// The PTT across the foot, and its width at the side of a phone on its side.
    static let pttHeight: CGFloat = 68
    static let pttSideWidth: CGFloat = 104
    /// From this width the receive and transmit controls sit side by side.
    static let twoColumns: CGFloat = 640
    /// Below this height the PTT sits at the side.
    static let short: CGFloat = 480
}

/// − or +; holding it down repeats.
struct DrivingPressButton: View {
    let up: Bool
    let accessibility: String
    var disabled = false
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Image(systemName: up ? "plus" : "minus")
                .font(.system(size: 20, weight: .bold))
                .frame(width: DrivingLayout.buttonWidth, height: DrivingLayout.rowHeight)
                .contentShape(Rectangle())
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .buttonRepeatBehavior(.enabled)
        .disabled(disabled)
        .accessibilityLabel(accessibility)
    }
}

/// A row's name.
struct DrivingLabel: View {
    let text: String

    var body: some View {
        Text(text)
            .font(.system(size: 14, weight: .semibold))
            .foregroundStyle(ChromeColours.textDim)
            .lineLimit(2)
            .minimumScaleFactor(0.8)
            .frame(width: DrivingLayout.labelWidth, alignment: .leading)
    }
}

/// A value read between its − and +, for the ones picked from a list.
struct DrivingChoiceRow<Trailing: View>: View {
    let label: String
    let value: String
    let accessibility: String
    let identifier: String
    /// Nil where there is nothing further that way.
    let down: (() -> Void)?
    let up: (() -> Void)?
    @ViewBuilder var trailing: Trailing

    var body: some View {
        HStack(spacing: DrivingLayout.gap) {
            DrivingLabel(text: label)
            DrivingPressButton(up: false, accessibility: "\(accessibility) down", disabled: down == nil) { down?() }
                .accessibilityIdentifier(identifier + "Down")
            DrivingValueFace(text: value, fraction: nil)
                .accessibilityElement(children: .ignore)
                .accessibilityLabel(accessibility)
                .accessibilityValue(value)
                .accessibilityIdentifier(identifier)
            DrivingPressButton(up: true, accessibility: "\(accessibility) up", disabled: up == nil) { up?() }
                .accessibilityIdentifier(identifier + "Up")
            trailing
        }
    }
}

/// A value in its box, over a bar filled to `fraction` where it has one,
/// with a red mark at `limit`.
struct DrivingValueFace: View {
    let text: String
    let fraction: Double?
    var limit: Double?

    var body: some View {
        let shape = RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
        Text(text)
            .font(.system(size: 20, weight: .bold).monospacedDigit())
            .foregroundStyle(ChromeColours.text)
            .lineLimit(1)
            .minimumScaleFactor(0.6)
            .padding(.horizontal, 4)
            .frame(maxWidth: .infinity, minHeight: DrivingLayout.rowHeight, maxHeight: DrivingLayout.rowHeight)
            .background {
                GeometryReader { proxy in
                    Rectangle().fill(ChromeColours.buttonOnBlue)
                        .frame(width: proxy.size.width * CGFloat(min(max(fraction ?? 0, 0), 1)))
                    if let limit {
                        Rectangle().fill(ChromeColours.powerLimit)
                            .frame(width: 2)
                            .offset(x: proxy.size.width * CGFloat(min(max(limit, 0), 1)) - 1)
                    }
                }
                .background(ChromeColours.inset)
                .clipShape(shape)
            }
            .overlay(shape.strokeBorder(ChromeColours.insetBorder, lineWidth: 1))
    }
}

/// A level with its − and + and, between them, its bar. A drag along the bar
/// moves the value by as far as the finger goes, never to where it landed,
/// and a tap on the bar does nothing: a hand that brushes the screen in a
/// moving car must not throw the drive power to the far end.
struct DrivingLevelRow<Leading: View, Trailing: View>: View {
    let value: Double?
    let range: StationCatalog.Range?
    /// How much one press changes.
    let press: Double
    let accessibility: String
    let identifier: String
    var format: (Double) -> String
    var greyed = false
    var notConfirmed = false
    /// The most the level sends, as on ``PanelSliderRow``: a red mark on the
    /// bar, and the number and the buttons stop there. The bar may stand past it.
    var limit: Double?
    let onChange: (Double) -> Void
    @ViewBuilder var leading: Leading
    @ViewBuilder var trailing: Trailing

    @State private var draft = SliderGestureDraft()
    @State private var pacer = SliderSendPacer()
    @State private var way = DrivingDrag()
    @GestureState private var held = false

    private var usable: Bool { range != nil && value != nil && !greyed }
    private var shown: Double? { draft.value ?? value }
    /// The number on the bar: where it stands, or the limit below it.
    private var sent: Double? { shown.map { min($0, limit ?? $0) } }

    var body: some View {
        HStack(spacing: DrivingLayout.gap) {
            leading
            HStack(spacing: DrivingLayout.gap) {
                DrivingPressButton(up: false, accessibility: "\(accessibility) down", disabled: !usable) { step(up: false) }
                    .accessibilityIdentifier(identifier + "Down")
                GeometryReader { proxy in
                    DrivingValueFace(text: sent.map(format) ?? "--", fraction: shown.flatMap { fraction($0) },
                                     limit: limit.flatMap { fraction($0) })
                        .contentShape(Rectangle())
                        .gesture(drag(width: proxy.size.width))
                }
                .frame(height: DrivingLayout.rowHeight)
                .accessibilityElement(children: .ignore)
                .accessibilityLabel(accessibility)
                .accessibilityValue((sent.map(format) ?? "") + (limit.map { ", limit " + format($0) } ?? ""))
                .accessibilityAdjustableAction { step(up: $0 == .increment) }
                .accessibilityIdentifier(identifier)
                DrivingPressButton(up: true, accessibility: "\(accessibility) up", disabled: !usable) { step(up: true) }
                    .accessibilityIdentifier(identifier + "Up")
            }
            .opacity(usable ? 1 : 0.45)
            trailing
        }
        .onChange(of: value) { draft.modelChanged(notConfirmed: notConfirmed) }
        .onChange(of: notConfirmed) { draft.modelChanged(notConfirmed: notConfirmed) }
        .onChange(of: greyed) {
            if greyed {
                pacer.retire()
                draft.disable()
            }
        }
        // Taken away by the system: a lift has already ended its drag.
        .onChange(of: held) { _, now in
            if !now {
                finger(width: 0).cancel(model: value)
            }
        }
    }

    private func fraction(_ number: Double) -> Double? {
        guard let range, range.max > range.min else {
            return nil
        }
        return (number - range.min) / (range.max - range.min)
    }

    private func step(up: Bool) {
        guard usable, let range, let value else {
            return
        }
        if let next = DrivingSteps.pressed(from: value, up: up, press: press, in: range, limit: limit) {
            onChange(next)
        }
    }

    private func drag(width: CGFloat) -> some Gesture {
        DragGesture(minimumDistance: 12)
            .updating($held) { _, state, _ in state = true }
            .onChanged { finger(width: width).move(by: $0.translation, model: value) }
            .onEnded { finger(width: width).lift(at: $0.translation, model: value) }
    }

    private func finger(width: CGFloat) -> DrivingFinger {
        DrivingFinger(way: $way, slider: SliderFinger(draft: $draft, pacer: pacer, onChange: onChange),
                      range: usable ? range : nil, width: width)
    }
}

/// The page's PTT, one large rectangle: one tap keys and the next unkeys
/// (``DrivingTransmit``), with the band's PTT's words and looks, and its rule
/// that a swipe never keys. Its second line names the slice a tap keys.
struct DrivingPtt: View {
    let driving: DrivingTransmit
    @ObservedObject var transmit: TransmitModel
    @ObservedObject var station: DrivingStation
    /// The slice transmit is on its way to; the page's view tells it.
    let moving: DrivingTransmit.Moving?
    /// The session is up: PTT can be used.
    let linkUp: Bool
    var labelPoints: CGFloat = 28
    var subPoints: CGFloat = 15
    /// Whether the Driving tab is the one showing (`tabShown`).
    @Environment(\.bandOnScreen) private var onScreen

    static let identifier = "drivingPtt"
    static let noLinkText = "No link"

    /// `letter` is the slice in view's, nil without one.
    static func words(_ ptt: PttController.Snapshot, clock: String, moving: DrivingTransmit.Moving?, letter: String?,
                      linkUp: Bool) -> PttButton.Words {
        guard linkUp else {
            return PttButton.Words(label: "PTT", sub: noLinkText)
        }
        if let moving {
            return PttButton.Words(label: "PTT", sub: "Moving to slice \(moving.letter)")
        }
        let words = PttButton.words(ptt, clock: clock)
        guard words.sub == "Tap", let letter else {
            return words
        }
        return PttButton.Words(label: words.label, sub: "Tap \u{B7} slice \(letter)")
    }

    /// The Core lets this phone transmit, as far as it has said.
    private var allowed: Bool {
        linkUp && transmit.offered && transmit.permission?.code != TransmitTakeModel.receiveOnlyCode
    }

    var body: some View {
        // The page stays alive behind the other tabs, and there this bar would
        // lie over the band's PTT: its accessibility button stays in the tree
        // though the tab is hidden, and takes the place of the one on screen.
        // So the bar exists only while its tab shows; its room stays.
        if onScreen {
            bar
        } else {
            Color.clear.accessibilityHidden(true)
        }
    }

    private var bar: some View {
        let look = linkUp && moving != nil ? .waiting : PttButton.look(transmit.ptt)
        return TimelineView(.periodic(from: .now, by: 1)) { _ in
            let words = words
            VStack(spacing: 0) {
                Text(words.label)
                    .font(.system(size: labelPoints, weight: .heavy))
                    .tracking(labelPoints * 0.03)
                Text(words.sub)
                    .font(.system(size: subPoints, weight: .semibold).monospacedDigit())
            }
            .lineLimit(1)
            .minimumScaleFactor(0.5)
            .padding(.horizontal, 8)
            .foregroundStyle(Self.text(look))
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .background {
                let shape = RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius)
                if look == .keyed {
                    WorkspaceFace(.keyed, radius: WorkspacePalette.panelRadius)
                } else {
                    shape.fill(look == .ready ? ChromeColours.pttGround : ChromeColours.pttElsewhereGround)
                        .overlay(shape.strokeBorder(Self.edge(look), lineWidth: 2))
                }
            }
        }
        .overlay {
            PttTapSurface(enabled: linkUp, round: false) { driving.tap() }
        }
        .disabled(!linkUp)
        .opacity(allowed ? 1 : WorkspacePalette.disabledOpacity)
        .accessibilityRepresentation {
            Button("Push to talk, tap to key and tap again to unkey") {
                driving.tap()
            }
            .disabled(!linkUp)
        }
        .accessibilityValue(words.label + ", " + words.sub)
        .accessibilityAddTraits(look == .keyed ? .isSelected : [])
        .accessibilityIdentifier(Self.identifier)
    }

    private var words: PttButton.Words {
        let seconds = PttButton.keyedSeconds(since: PttButton.keyedSince(transmit.ptt),
                                             fallback: Int(transmit.keyedForSeconds))
        return Self.words(transmit.ptt, clock: PttButton.clock(seconds: seconds), moving: moving,
                          letter: station.inView?.slice.letter, linkUp: linkUp)
    }

    private static func text(_ look: PttButton.Look) -> Color {
        switch look {
        case .ready, .elsewhere(onAir: true):
            return ChromeColours.pttText
        case .keyed:
            return workspaceForeground(.keyed)
        case .elsewhere, .waiting:
            return ChromeColours.pttElsewhereText
        }
    }

    private static func edge(_ look: PttButton.Look) -> Color {
        switch look {
        case .ready, .keyed, .elsewhere(onAir: true):
            return ChromeColours.pttEdge
        case .elsewhere, .waiting:
            return ChromeColours.pttElsewhereEdge
        }
    }
}

/// The noise reductions in a large list over the page: a pick closes it.
/// One the Core cannot run is greyed with the Core's reason.
struct DrivingNrList: View {
    @ObservedObject var rx: RxPanelModel
    let close: () -> Void

    static let identifier = "drivingNrList"

    /// The panel's noise reductions, without the blanker and the switches.
    static func reductions(_ noise: [RxPanelModel.Noise]) -> [RxPanelModel.Noise] {
        noise.filter {
            if case .reduction = $0.kind {
                return true
            }
            return false
        }
    }

    var body: some View {
        let reductions = Self.reductions(rx.noise)
        let running = reductions.first(where: \.lit)
        ZStack {
            Color.black.opacity(0.6)
                .contentShape(Rectangle())
                .onTapGesture(perform: close)
                .accessibilityHidden(true)
            ViewThatFits(in: .vertical) {
                card(reductions, running: running)
                ScrollView { card(reductions, running: running) }
            }
            .padding(12)
        }
    }

    private func card(_ reductions: [RxPanelModel.Noise], running: RxPanelModel.Noise?) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack {
                Text("Noise reduction")
                    .font(.system(size: 17, weight: .bold))
                    .foregroundStyle(ChromeColours.text)
                Spacer()
                PanelButton(label: "Close", lit: false, style: .blue, action: close)
                    .frame(width: 90)
            }
            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 8), count: 2), spacing: 8) {
                PanelButton(label: "Off", lit: running == nil, style: .blue) {
                    if let running {
                        rx.tap(running)
                    }
                    close()
                }
                .accessibilityIdentifier("drivingNrOff")
                ForEach(reductions) { button in
                    PanelButton(label: button.label, lit: button.lit, style: .dsp, disabled: button.reason != nil,
                                warning: button.warning != nil) {
                        if !button.lit {
                            rx.tap(button)
                        }
                        close()
                    }
                    .accessibilityHint(button.reason ?? button.warning ?? "")
                    .accessibilityIdentifier("drivingNr-" + button.id)
                }
            }
            .environment(\.panelButtonHeight, 58)
            .environment(\.panelTextScale, 1.5)
            NnrStepBack(rx: rx, identifier: "drivingNnr")
            ForEach(reductions.filter { $0.reason != nil && !($0.id == "NNR" && rx.nnrPriorityReason != nil) }) { button in
                ModesChrome.note("\(button.label): \(button.reason ?? "")")
            }
        }
        .padding(14)
        .frame(maxWidth: 460)
        .background(ChromeColours.sheet, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.sheetBorder, lineWidth: 1))
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier(Self.identifier)
    }
}
