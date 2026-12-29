// NereusSDR for iOS: the Driving tab's large controls: a value between − and +, the wide PTT and the noise reduction list
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import NereusLink
import NereusMirror
import NereusModels
import SwiftUI

/// The Settings rows' heights on a phone held upright.
enum DrivingLayout {
    /// The rows used most: noise, RX width and RF Power.
    static let largeRow: CGFloat = 71
    static let smallRow: CGFloat = 44
}

/// One Settings row's measures (``DrivingSettingsLayout``).
struct DrivingRow: Equatable {
    var large = false
    var height = DrivingLayout.smallRow
    var buttonWidth: CGFloat = 54
    var labelWidth: CGFloat = 74
    /// AUTO's and = RX's.
    var trailingWidth: CGFloat = 58
    var gap: CGFloat = 6
    /// The − and +, the value, and the row's name.
    var iconPoints: CGFloat = 20
    var valuePoints: CGFloat = 20
    var labelPoints: CGFloat = 14
    /// The words on its buttons (NB, AUTO, VOX).
    var wordPoints: CGFloat = 14
}

private struct DrivingRowKey: EnvironmentKey {
    static let defaultValue = DrivingRow()
}

extension EnvironmentValues {
    /// The measures of the Settings row a control stands in.
    var drivingRow: DrivingRow {
        get { self[DrivingRowKey.self] }
        set { self[DrivingRowKey.self] = newValue }
    }
}

extension View {
    /// Draws a Settings row, and the panel buttons in it, in `row`'s measures.
    func drivingRow(_ row: DrivingRow) -> some View {
        environment(\.drivingRow, row)
            .environment(\.panelButtonHeight, row.height)
            .environment(\.panelTextScale, row.wordPoints / 12)
    }
}

/// What VoiceOver says where the page draws less.
enum DrivingSpeech {
    /// Why a control the page's lock blocks does not act.
    static let locked = "Locked"

    /// A value in words: the two dashes stand for none.
    static func value(_ text: String) -> String {
        text == "--" ? "None" : text
    }
}

/// A slice's letter on the Driving pages: dark on a light color and white on
/// a dark one, whichever stands out more.
struct DrivingSliceBadge: View {
    let slice: BandSlice
    let size: CGFloat
    let points: CGFloat

    var body: some View {
        SliceLetterBadge(letter: slice.letter, colour: BandColours.slice(slice.colour), size: size, points: points,
                         letterColour: Self.isLight(slice.colour) ? ChromeColours.bar : .white)
    }

    /// Whether black stands out more than white on the Core's `#RRGGBB`: its
    /// relative luminance, as WCAG 2 works out contrast, is over 0.179.
    static func isLight(_ hex: String) -> Bool {
        guard let rgba = BandPalette.rgba(hex) ?? BandPalette.rgba(BandSlice.colourUnknown) else {
            return false
        }
        func linear(_ part: Float) -> Double {
            let part = Double(part)
            return part <= 0.04045 ? part / 12.92 : pow((part + 0.055) / 1.055, 2.4)
        }
        return 0.2126 * linear(rgba.x) + 0.7152 * linear(rgba.y) + 0.0722 * linear(rgba.z) > 0.179
    }
}

/// − or +; holding it down repeats.
struct DrivingPressButton: View {
    let up: Bool
    let accessibility: String
    var disabled = false
    let action: () -> Void
    @Environment(\.drivingRow) private var row

    var body: some View {
        Button(action: action) {
            Image(systemName: up ? "plus" : "minus")
                .font(.system(size: row.iconPoints, weight: .bold))
                .frame(width: row.buttonWidth, height: row.height)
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
    @Environment(\.drivingRow) private var row

    var body: some View {
        Text(text)
            .font(.system(size: row.labelPoints, weight: row.large ? .bold : .semibold))
            .foregroundStyle(row.large ? ChromeColours.text : ChromeColours.textDim)
            .lineLimit(2)
            .minimumScaleFactor(0.8)
            .frame(width: row.labelWidth, alignment: .leading)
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
    @Environment(\.drivingRow) private var row

    var body: some View {
        HStack(spacing: row.gap) {
            DrivingLabel(text: label)
            DrivingPressButton(up: false, accessibility: "\(accessibility) down", disabled: down == nil) { down?() }
                .accessibilityIdentifier(identifier + "Down")
            DrivingValueFace(text: value, fraction: nil)
                .opacity(down == nil && up == nil ? WorkspacePalette.disabledOpacity : 1)
                .accessibilityElement(children: .ignore)
                .accessibilityLabel(accessibility)
                .accessibilityValue(DrivingSpeech.value(value))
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
    @Environment(\.drivingRow) private var row

    var body: some View {
        let shape = RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
        Text(text)
            .font(.system(size: row.valuePoints, weight: .bold).monospacedDigit())
            .foregroundStyle(ChromeColours.text)
            .lineLimit(1)
            .minimumScaleFactor(0.6)
            .padding(.horizontal, 4)
            .frame(maxWidth: .infinity, minHeight: row.height, maxHeight: row.height)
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
    @Environment(\.drivingRow) private var row

    private var usable: Bool { range != nil && value != nil && !greyed }
    private var shown: Double? { draft.value ?? value }
    /// The number on the bar: where it stands, or the limit below it.
    private var sent: Double? { shown.map { min($0, limit ?? $0) } }

    var body: some View {
        HStack(spacing: row.gap) {
            leading
            DrivingPressButton(up: false, accessibility: "\(accessibility) down", disabled: !usable) { step(up: false) }
                .accessibilityIdentifier(identifier + "Down")
            GeometryReader { proxy in
                DrivingValueFace(text: sent.map(format) ?? "--", fraction: shown.flatMap { fraction($0) },
                                 limit: limit.flatMap { fraction($0) })
                    .contentShape(Rectangle())
                    .gesture(drag(width: proxy.size.width))
            }
            .frame(height: row.height)
            .opacity(usable ? 1 : WorkspacePalette.disabledOpacity)
            .accessibilityElement(children: .ignore)
            .accessibilityLabel(accessibility)
            .accessibilityValue((sent.map(format) ?? "None") + (limit.map { ", limit " + format($0) } ?? ""))
            .accessibilityAdjustableAction { step(up: $0 == .increment) }
            .disabled(!usable)
            .accessibilityIdentifier(identifier)
            DrivingPressButton(up: true, accessibility: "\(accessibility) up", disabled: !usable) { step(up: true) }
                .accessibilityIdentifier(identifier + "Up")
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
/// that a swipe never keys. Its second line names the slice a tap keys. It
/// also looks keyed while VOX or CW has this phone on the air, as a tap ends that.
///
/// Held for ``DrivingModel/pttHold`` it becomes VOX's button, one tap on and
/// the next off, and held again PTT. It fills while it is held, as "Hold to
/// unlock" does.
struct DrivingPtt: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var transmit: TransmitModel
    @ObservedObject var station: DrivingStation
    /// The session is up: PTT can be used.
    let linkUp: Bool
    var labelPoints: CGFloat = 28
    var subPoints: CGFloat = 15
    /// Whether the Driving tab is the one showing (`tabShown`).
    @Environment(\.bandOnScreen) private var onScreen
    /// A finger holds the button to switch it.
    @State private var holding = false

    static let identifier = "drivingPtt"
    static let noLinkText = "No link"
    private static let holdSeconds = Double(DrivingModel.pttHold.components.seconds)
        + Double(DrivingModel.pttHold.components.attoseconds) / 1e18
    /// The fill starts this late, so a tap shows none of it.
    private static let fillDelay = 0.15

    private var driving: DrivingTransmit { model.transmit }
    private var moving: DrivingTransmit.Moving? { driving.moving }

    /// What a hold does, in small type under the words.
    static func holdText(voxButton: Bool) -> String {
        voxButton ? "Hold for PTT" : "Hold for VOX"
    }

    /// VOX's button. `slice` is the one VOX keys, nil while the Core has not said.
    static func voxWords(_ ptt: PttController.Snapshot, clock: String, moving: DrivingTransmit.Moving?, slice: String?,
                         linkUp: Bool, onAir: Bool = false, on: Bool, arming: Bool) -> PttButton.Words {
        let words = words(ptt, clock: clock, moving: moving, letter: nil, linkUp: linkUp, onAir: onAir)
        guard words.label == "PTT" else {
            // On the air, here or on another device.
            return words
        }
        guard words.sub == "Tap" else {
            return PttButton.Words(label: "VOX", sub: words.sub)
        }
        if arming {
            return PttButton.Words(label: "VOX", sub: "Wait")
        }
        guard on else {
            return PttButton.Words(label: "VOX", sub: "Off \u{B7} tap")
        }
        return PttButton.Words(label: "VOX", sub: slice.map { "On \u{B7} slice \($0)" } ?? "On")
    }

    /// `letter` is the slice in view's, nil without one. `onAir`: on the air with no key of the PTT's.
    static func words(_ ptt: PttController.Snapshot, clock: String, moving: DrivingTransmit.Moving?, letter: String?,
                      linkUp: Bool, onAir: Bool = false) -> PttButton.Words {
        guard linkUp else {
            return PttButton.Words(label: "PTT", sub: noLinkText)
        }
        if onAir {
            return PttButton.Words(label: "TX", sub: clock)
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

    /// VOX or CW has this phone on the air, and the PTT has no key of its own.
    private var onAir: Bool { linkUp && transmit.sendingHere && !transmit.ptt.transmitting }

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
        let look: PttButton.Look = onAir ? .keyed : linkUp && moving != nil ? .waiting : PttButton.look(transmit.ptt)
        let face: Face = look != .ready || !driving.voxButton ? .ptt(look) : driving.voxOn ? .voxOn : .voxOff
        let hold = linkUp && model.maySwitchPtt
            ? PttTapView.Hold(seconds: Self.holdSeconds, pressing: { now in
                // It can end while SwiftUI updates the surface, where no state may change.
                Task { @MainActor in holding = now }
            }, held: { model.switchPtt() }) : nil
        return TimelineView(.periodic(from: .now, by: 1)) { _ in
            let words = words
            // The hold's line has a row of its own where the button is tall enough.
            ViewThatFits(in: .vertical) {
                lines(words, label: labelPoints, holds: hold != nil)
                lines(words, label: labelPoints * 0.8, holds: hold != nil)
                shortLines(words, holds: hold != nil)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.5)
            .padding(.horizontal, 8)
            .foregroundStyle(Self.text(face))
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .background {
                let shape = RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius)
                ZStack {
                    switch face {
                    case .ptt(.keyed):
                        WorkspaceFace(.keyed, radius: WorkspacePalette.panelRadius)
                    case .ptt(let look):
                        shape.fill(look == .ready ? ChromeColours.pttGround : ChromeColours.pttElsewhereGround)
                            .overlay(shape.strokeBorder(Self.edge(look), lineWidth: 2))
                    case .voxOn:
                        WorkspaceFace(.litAmber, radius: WorkspacePalette.panelRadius)
                    case .voxOff:
                        WorkspaceFace(.raised, radius: WorkspacePalette.panelRadius)
                    }
                    Rectangle()
                        .fill(Self.text(face).opacity(0.3))
                        .scaleEffect(x: holding ? 1 : 0, anchor: .leading)
                        .animation(holding ? .linear(duration: Self.holdSeconds - Self.fillDelay).delay(Self.fillDelay)
                            : .linear(duration: 0.12), value: holding)
                        .clipShape(shape)
                }
            }
        }
        .overlay {
            PttTapSurface(enabled: linkUp, round: false, hold: hold) { driving.tap() }
        }
        .disabled(!linkUp)
        .opacity(allowed ? 1 : WorkspacePalette.disabledOpacity)
        .accessibilityRepresentation {
            Button(driving.voxButton ? "VOX, tap to turn it on and tap again to turn it off"
                : "Push to talk, tap to key and tap again to unkey") {
                driving.tap()
            }
            .disabled(!linkUp)
            // One action in place of the hold, and of the line that tells of it.
            .accessibilityActions {
                if hold != nil {
                    Button(driving.voxButton ? "Change to PTT" : "Change to VOX") {
                        model.switchPtt()
                    }
                }
            }
        }
        .accessibilityValue(words.label + ", " + words.sub)
        .accessibilityAddTraits(look == .keyed || face == .voxOn ? .isSelected : [])
        .accessibilityIdentifier(Self.identifier)
    }

    private var holdText: String { Self.holdText(voxButton: driving.voxButton) }

    private func lines(_ words: PttButton.Words, label points: CGFloat, holds: Bool) -> some View {
        VStack(spacing: 0) {
            labelText(words, points)
            subText(words.sub)
            // Its room stays when a hold does nothing, so the words above never move.
            Text(holdText)
                .font(.system(size: max(12, subPoints * 0.8), weight: .medium))
                .padding(.top, 2)
                .opacity(holds ? 0.85 : 0)
        }
        .padding(.vertical, 5)
    }

    private func shortLines(_ words: PttButton.Words, holds: Bool) -> some View {
        VStack(spacing: 0) {
            labelText(words, labelPoints)
            subText(holds ? words.sub + " \u{B7} " + holdText : words.sub)
        }
    }

    private func labelText(_ words: PttButton.Words, _ points: CGFloat) -> some View {
        Text(words.label)
            .font(.system(size: points, weight: .heavy))
            .tracking(points * 0.03)
    }

    private func subText(_ text: String) -> some View {
        Text(text)
            .font(.system(size: subPoints, weight: .semibold).monospacedDigit())
    }

    /// How the button looks: PTT's own looks, which VOX's button has too
    /// whenever it is not simply on or off.
    private enum Face: Equatable {
        case ptt(PttButton.Look)
        case voxOn, voxOff
    }

    private var words: PttButton.Words {
        let seconds = PttButton.keyedSeconds(since: onAir ? transmit.onAirSince : PttButton.keyedSince(transmit.ptt),
                                             fallback: Int(transmit.keyedForSeconds))
        if driving.voxButton {
            return Self.voxWords(transmit.ptt, clock: PttButton.clock(seconds: seconds), moving: moving,
                                 slice: transmit.txSliceId.flatMap { $0 >= 0 ? BandSlice.letter(forIndex: $0) : nil },
                                 linkUp: linkUp, onAir: onAir, on: driving.voxOn, arming: transmit.voxArming)
        }
        return Self.words(transmit.ptt, clock: PttButton.clock(seconds: seconds), moving: moving,
                          letter: station.inView?.slice.letter, linkUp: linkUp, onAir: onAir)
    }

    private static func text(_ face: Face) -> Color {
        switch face {
        case .ptt(.ready), .ptt(.elsewhere(onAir: true)):
            return ChromeColours.pttText
        case .ptt(.keyed):
            return workspaceForeground(.keyed)
        case .ptt(.elsewhere), .ptt(.waiting):
            return ChromeColours.pttElsewhereText
        case .voxOn:
            return workspaceForeground(.litAmber)
        case .voxOff:
            return ChromeColours.text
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

/// The noise reductions in a large list over the rows: a pick closes it.
/// One the Core cannot run is greyed with the Core's reason.
struct DrivingNrList: View {
    @ObservedObject var rx: RxPanelModel
    var columns = 2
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
            LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: 8), count: columns), spacing: 8) {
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
        .frame(maxWidth: columns > 2 ? 620 : 460)
        .environment(\.panelButtonHeight, 48)
        .environment(\.panelTextScale, 1.25)
        .background(ChromeColours.sheet, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.sheetBorder, lineWidth: 1))
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier(Self.identifier)
    }
}
