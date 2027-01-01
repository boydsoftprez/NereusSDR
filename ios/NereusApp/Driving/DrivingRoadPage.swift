// NereusSDR for iOS: the Driving tab's road page: the frequency, the meter, the small band, six large buttons and PTT
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import NereusModels
import SwiftUI

/// What the Driving tab opens to (R-IOS-63), each part where
/// ``DrivingRoadLayout`` puts it. Nothing scrolls. A control that cannot act
/// stays in its place, grayed; why it cannot stands along the foot of the
/// band view, or on the control itself.
struct DrivingRoadPage: View {
    @ObservedObject var app: AppModel
    @ObservedObject var main: MainScreenModel
    @ObservedObject var flow: ConnectionFlow
    @ObservedObject var model: DrivingModel
    @ObservedObject private var transmit: TransmitModel
    @ObservedObject private var station: DrivingStation
    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    /// The page's own pages that are made. The frequency opens the wheel,
    /// Band the band page, the slice's letter the slice page, its mode the mode
    /// page and the wheel's Step the step page; a control whose page is not here is grayed.
    static let built: Set<DrivingModel.Page> = [.settings, .wheel, .band, .modes, .slices, .steps]

    init(app: AppModel, main: MainScreenModel, flow: ConnectionFlow, model: DrivingModel) {
        self.app = app
        self.main = main
        self.flow = flow
        self.model = model
        transmit = main.transmit
        station = model.station
    }

    var body: some View {
        let linkUp = app.connection == .connected
        GeometryReader { proxy in
            let frames = DrivingRoadLayout.frames(in: proxy.size, insets: EdgeInsets())
            let measures = DrivingRoadLayout.Measures(proxy.size)
            ZStack(alignment: .topLeading) {
                place(.top, frames) {
                    DrivingTopRow(model: model, station: station, transmit: transmit, link: Self.link(app, flow),
                                  core: main.coreName ?? app.coreHost, narrow: proxy.size.width < DrivingTopRow.narrowBelow)
                }
                place(.frequency, frames) {
                    DrivingFrequency(model: model, station: station, linkUp: linkUp, measures: measures)
                }
                place(.meter, frames) {
                    DrivingMeter(readings: station.slices.readings, transmit: transmit, entry: station.inView,
                                 level: { [weak sMeter = main.sMeter] in sMeter?.flagLevel(for: $0, reading: $1) },
                                 readout: main.meterReadout, meter: station.slices.catalog?.meters.sMeter,
                                 linkUp: linkUp, measures: measures)
                }
                place(.bandView, frames) {
                    DrivingBandPart(model: model, tuning: model.tuning, transmit: transmit, linkUp: linkUp)
                }
                place(.buttons, frames) {
                    ZStack {
                        if model.page == .wheel {
                            DrivingWheel(model: model, linkUp: linkUp, measures: measures)
                                .transition(.asymmetric(insertion: .offset(y: 14).combined(with: .opacity),
                                                        removal: .identity))
                        } else {
                            DrivingDeck(app: app, model: model, tuning: model.tuning, slices: station.slices, rx: main.rx,
                                        linkUp: linkUp, measures: measures, height: frames[.buttons]?.height ?? 0)
                                .transition(.identity)
                        }
                    }
                    .animation(reduceMotion ? nil : .easeOut(duration: 0.16), value: model.page == .wheel)
                }
                place(.ptt, frames) {
                    let large = measures.large
                    DrivingPtt(driving: model.transmit, transmit: transmit, station: station,
                               moving: model.transmit.moving, linkUp: linkUp, labelPoints: large ? 88 : 52,
                               subPoints: large ? 28 : 20)
                }
                // Over the band view and never over PTT.
                place(.bandView, frames, alignment: .bottom) {
                    DrivingNotices(main: main, driving: model.transmit, transmit: transmit, slices: station.slices,
                                   rx: main.rx, rowNote: model.note)
                        .padding(6)
                }
            }
            .frame(width: proxy.size.width, height: proxy.size.height, alignment: .topLeading)
        }
    }

    private func place(_ part: DrivingRoadLayout.Part, _ frames: [DrivingRoadLayout.Part: CGRect],
                       alignment: Alignment = .center, @ViewBuilder _ content: () -> some View) -> some View {
        let frame = frames[part] ?? .zero
        return content()
            .frame(width: frame.width, height: frame.height, alignment: alignment)
            .offset(x: frame.minX, y: frame.minY)
    }

    /// The link as the dot shows it: how many milliseconds it takes is left out.
    static func link(_ app: AppModel, _ flow: ConnectionFlow) -> LinkState {
        LinkState(connection: app.connection, roundTripMs: nil, offline: flow.offline, relayed: app.linkRelayed)
    }

    /// Whether a control that opens `page` may act, the page's rules apart.
    static func opens(_ page: DrivingModel.Page) -> Bool {
        built.contains(page)
    }

    /// "40 m"; a band with a name of its own as it is.
    static func bandText(_ label: String) -> String {
        Int(label) == nil ? label : label + " m"
    }
}

// MARK: The top row

/// The slice button, the mode button, the link dot, the lock and Settings. While this phone
/// transmits, by PTT, VOX or CW, the TX pill stands for all but the slice and mode buttons; locked, "Hold
/// to unlock" stands for the lock and Settings; on the Settings page, Done does.
struct DrivingTopRow: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var station: DrivingStation
    @ObservedObject var transmit: TransmitModel
    let link: LinkState
    let core: String?
    /// The Settings page's row: Done in place of the lock and Settings.
    var settings = false
    /// A phone this narrow draws the row's buttons smaller, so the mode's name keeps its room.
    var narrow = false

    static let height: CGFloat = 44
    static let narrowBelow: CGFloat = 360

    var body: some View {
        HStack(spacing: 0) {
            // The mode's name alone gives way: the letter and what stands at the right keep their sizes.
            HStack(spacing: 8) {
                sliceButton
                    .fixedSize()
                    .layoutPriority(1)
                modeButton
            }
            Spacer(minLength: 6)
                .layoutPriority(-1)
            HStack(spacing: narrow ? 6 : 10) {
                if transmit.ptt.transmitting || (link.isUp && transmit.sendingHere) {
                    TxPill(transmit: transmit, large: true) { model.stopTransmitting() }
                } else {
                    LinkChip(link: link, tight: narrow, core: core)
                    if settings {
                        done
                    } else if model.locked {
                        DrivingUnlockButton(model: model, narrow: narrow)
                    } else {
                        lockButton
                        settingsButton
                    }
                }
            }
            .fixedSize()
            .layoutPriority(1)
        }
        .frame(height: Self.height)
    }

    private var sliceButton: some View {
        let entry = station.inView
        return Button {
            model.open(.slices)
        } label: {
            HStack(spacing: 6) {
                if let entry {
                    DrivingSliceBadge(slice: entry.slice, size: 26, points: 16)
                } else {
                    Text("--")
                        .font(.system(size: 20, weight: .bold))
                }
                DrivingOpensArrow()
            }
            .padding(.horizontal, narrow ? 5 : 8)
            .frame(height: Self.height)
            .contentShape(Rectangle())
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .disabled(!(DrivingRoadPage.opens(.slices) && model.enabled(.slice) && link.isUp))
        .pokesWhenLocked(model)
        .accessibilityLabel(entry.map { "Slice \($0.slice.letter)" } ?? "No slice")
        .accessibilityHint(model.locked ? DrivingSpeech.locked : "Opens the slices")
        .accessibilityIdentifier("drivingSlice")
    }

    private var modeButton: some View {
        let entry = station.inView
        let label = entry.map(\.modeLabel).flatMap { $0.isEmpty ? nil : $0 }
        return Button {
            model.open(.modes)
        } label: {
            DrivingModeName(text: label.map(ModePicker.displayLabel) ?? "--")
                .frame(height: Self.height)
                .contentShape(Rectangle())
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .disabled(!(DrivingRoadPage.opens(.modes) && model.enabled(.mode) && link.isUp && entry?.listening == false))
        .pokesWhenLocked(model)
        .accessibilityLabel("Mode, " + (label.map(ModePicker.spokenLabel) ?? "none"))
        .accessibilityHint(model.locked ? DrivingSpeech.locked : entry?.ownerLine ?? "Opens the modes")
        .accessibilityIdentifier("drivingMode")
    }

    private var lockButton: some View {
        Button {
            model.lock()
        } label: {
            Image(systemName: "lock.fill")
                .font(.system(size: 20, weight: .semibold))
                .frame(width: narrow ? 44 : 52, height: Self.height)
                .contentShape(Rectangle())
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .accessibilityLabel("Lock everything but PTT and volume")
        .accessibilityIdentifier("drivingLock")
    }

    private var settingsButton: some View {
        Button {
            model.open(.settings)
        } label: {
            title("Settings")
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .disabled(!model.enabled(.settings))
        .accessibilityIdentifier("drivingSettings")
    }

    private var done: some View {
        Button {
            model.close()
        } label: {
            title("Done")
        }
        .buttonStyle(WorkspaceButtonStyle(.glass))
        .accessibilityIdentifier("drivingDone")
    }

    private func title(_ text: String) -> some View {
        Text(text)
            .font(.system(size: narrow ? 13 : 15, weight: .bold))
            .lineLimit(1)
            .fixedSize()
            .padding(.horizontal, narrow ? 8 : 16)
            .frame(height: Self.height)
            .contentShape(Rectangle())
    }
}

/// The mode's name and its arrow on the mode button, as large as fits the room
/// the row leaves it. Only where even small type does not fit, as "Offline"
/// beside a long name on the narrowest phone, does the arrow give way.
struct DrivingModeName: View {
    /// The type sizes it tries, in points, largest first: with a smaller arrow, then a smaller one still.
    static let middleSizes: [CGFloat] = [17, 15, 13]
    static let smallSizes: [CGFloat] = [12, 11, 10, 9.5]

    let text: String

    var body: some View {
        ViewThatFits(in: .horizontal) {
            name(20, side: 12, gap: 9)
            name(20, side: 9, gap: 6)
            ForEach(Self.middleSizes, id: \.self) { points in
                name(points, side: 8, gap: 4)
            }
            ForEach(Self.smallSizes, id: \.self) { points in
                name(points, side: 6, gap: 3, arrow: 10)
            }
            Text(text)
                .font(.system(size: 13, weight: .bold))
                .lineLimit(1)
                .minimumScaleFactor(0.5)
                .padding(.horizontal, 6)
        }
    }

    private func name(_ points: CGFloat, side: CGFloat, gap: CGFloat, arrow: CGFloat = 13) -> some View {
        HStack(spacing: gap) {
            Text(text)
                .font(.system(size: points, weight: .bold))
                .lineLimit(1)
                .fixedSize()
            DrivingOpensArrow(points: arrow)
        }
        .padding(.horizontal, side)
    }
}

/// The arrow of a button that opens a page.
private struct DrivingOpensArrow: View {
    var points: CGFloat = 13

    var body: some View {
        Image(systemName: "chevron.down")
            .font(.system(size: points, weight: .bold))
            .foregroundStyle(ChromeColours.textDim)
    }
}

/// "Hold to unlock": it fills while a finger holds it, and unlocks once
/// full. A finger that slides off it has let go, and must come down again.
/// A tap on anything the lock blocks shakes it.
struct DrivingUnlockButton: View {
    @ObservedObject var model: DrivingModel
    var narrow = false
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    /// Whether the finger that came down is still on the button; nil without one.
    @GestureState private var stayed: Bool?
    @State private var filled = false
    @State private var size = CGSize.zero

    static let title = "Hold to unlock"
    private static let seconds = Double(DrivingModel.unlockHold.components.seconds)
        + Double(DrivingModel.unlockHold.components.attoseconds) / 1e18

    /// What the shake follows: with Reduce Motion nothing, so it never plays.
    static func shake(_ count: Int, reduceMotion: Bool) -> Int {
        reduceMotion ? 0 : count
    }

    var body: some View {
        let held = stayed == true
        HStack(spacing: narrow ? 5 : 8) {
            Image(systemName: "lock.fill")
                .font(.system(size: narrow ? 16 : 20, weight: .semibold))
            Text(Self.title)
                .font(.system(size: narrow ? 13 : 16, weight: .bold))
                .lineLimit(1)
                .minimumScaleFactor(0.7)
        }
        .foregroundStyle(ChromeColours.buttonOnAmberText)
        .padding(.horizontal, narrow ? 8 : 16)
        .frame(height: DrivingTopRow.height)
        .background {
            WorkspaceFace(.litAmber)
                .overlay {
                    Rectangle()
                        .fill(ChromeColours.buttonOnAmberText.opacity(0.4))
                        .scaleEffect(x: filled ? 1 : 0, anchor: .leading)
                        .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                }
        }
        .contentShape(Rectangle())
        .onGeometryChange(for: CGSize.self) { $0.size } action: { size = $0 }
        .gesture(DragGesture(minimumDistance: 0).updating($stayed) { touch, stayed, _ in
            stayed = stayed != false && CGRect(origin: .zero, size: size).contains(touch.location)
        })
        .onChange(of: held) { _, now in
            withAnimation(.linear(duration: now ? Self.seconds : 0.12)) {
                filled = now
            }
        }
        .task(id: held) {
            guard held, (try? await Task.sleep(for: DrivingModel.unlockHold)) != nil, !Task.isCancelled else {
                return
            }
            model.unlock()
        }
        .keyframeAnimator(initialValue: 0.0, trigger: Self.shake(model.shakes, reduceMotion: reduceMotion)) { button, x in
            button.offset(x: x)
        } keyframes: { _ in
            LinearKeyframe(-5, duration: 0.08)
            LinearKeyframe(5, duration: 0.08)
            LinearKeyframe(-3, duration: 0.08)
            LinearKeyframe(0, duration: 0.08)
        }
        .accessibilityRepresentation {
            // One action in place of the hold.
            Button("Locked") {
                model.unlock()
            }
        }
        .accessibilityHint("Unlocks the page")
        .accessibilityIdentifier("drivingUnlock")
    }
}

// MARK: The frequency

/// The frequency, as large as fits. A tap opens the wheel, and the next one
/// closes it; meanwhile its digits roll.
private struct DrivingFrequency: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var station: DrivingStation
    let linkUp: Bool
    let measures: DrivingRoadLayout.Measures

    var body: some View {
        let slice = station.inView?.slice
        let open = model.page == .wheel
        let reason = model.tuning.reason
        let usable = DrivingRoadPage.opens(.wheel) && linkUp && model.enabled(.wheel) && (open || reason == nil)
        let points = (slice?.frequencyHz ?? 0) >= 10_000_000 ? measures.longFrequencyPoints : measures.frequencyPoints
        Button {
            if open {
                model.close()
            } else {
                model.open(.wheel)
            }
        } label: {
            digits(slice, open: open, points: points)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                // The digits stay bright; only the button's face goes.
                .background {
                    if open {
                        let shape = RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius)
                        shape.fill(ChromeColours.inset)
                            .overlay(shape.strokeBorder(ChromeColours.wheelMark, lineWidth: 1))
                    } else if usable {
                        WorkspaceFace(.raised, radius: WorkspacePalette.panelRadius)
                    }
                }
                .contentShape(Rectangle())
        }
        .buttonStyle(DrivingPlainStyle())
        .disabled(!usable)
        .pokesWhenLocked(model)
        .accessibilityLabel("Frequency")
        .accessibilityValue(slice?.frequencyText ?? "None")
        .accessibilityHint(model.locked ? DrivingSpeech.locked : !usable ? reason ?? "" : open ? "Closes the tuning wheel" : "Opens the tuning wheel")
        .accessibilityIdentifier("drivingFrequency")
    }

    @ViewBuilder
    private func digits(_ slice: BandSlice?, open: Bool, points: CGFloat) -> some View {
        if open, let slice {
            RollingFrequency(hz: slice.frequencyHz,
                             stepHz: station.inView.flatMap { BandDrag.snapStep($0, catalog: station.slices.catalog) },
                             size: points)
        } else {
            Text(slice?.frequencyText ?? "--")
                .font(.system(size: points, weight: .heavy).monospacedDigit())
                .tracking(points * -0.035)
                .foregroundStyle(ChromeColours.textBright)
                .lineLimit(1)
                .minimumScaleFactor(0.5)
                .fixedSize(horizontal: false, vertical: true)
        }
    }
}

/// The label as it is, disabled or not.
private struct DrivingPlainStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
    }
}

// MARK: The band view

/// The band view with what a finger may do to it, and along its foot why the
/// slice in view does not tune.
private struct DrivingBandPart: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var tuning: DrivingTuning
    @ObservedObject var transmit: TransmitModel
    let linkUp: Bool

    var body: some View {
        let reason = tuning.reason
        DrivingBandView(band: model.band, station: model.station, tuning: tuning,
                        tunes: linkUp && model.enabled(.bandView) && reason == nil,
                        dimmed: !linkUp || transmit.transmittingHere)
            .accessibilityHint(model.locked ? DrivingSpeech.locked : reason ?? "")
            .pokesWhenLocked(model)
            .overlay(alignment: .bottom) {
                // A Core without steps says so on the arrows.
                if linkUp, let reason, reason != ConnectionFlow.needsNewerCoreText {
                    Text(reason)
                        .font(.system(size: 15, weight: .semibold))
                        .foregroundStyle(ChromeColours.text)
                        .multilineTextAlignment(.center)
                        .lineLimit(2)
                        .minimumScaleFactor(0.7)
                        .padding(.horizontal, 10)
                        .padding(.vertical, 5)
                        .frame(maxWidth: .infinity)
                        .background(ChromeColours.cover)
                        .clipShape(UnevenRoundedRectangle(bottomLeadingRadius: WorkspacePalette.panelRadius,
                                                          bottomTrailingRadius: WorkspacePalette.panelRadius))
                        .allowsHitTesting(false)
                        .accessibilityIdentifier("drivingReason")
                }
            }
    }
}

// MARK: The six buttons

/// A button that acts as the finger lands and again while it is held:
/// after ``DrivingTuning/repeatDelay``, then every ``DrivingTuning/repeatInterval``.
@MainActor
final class DrivingRepeat: ObservableObject {
    private let clock: any Clock<Duration>
    private var task: Task<Void, Never>?

    init(clock: any Clock<Duration> = ContinuousClock()) {
        self.clock = clock
    }

    func begin(_ act: @escaping @MainActor () -> Void) {
        end()
        act()
        let clock = clock
        task = Task { @MainActor in
            var wait = Duration.seconds(DrivingTuning.repeatDelay)
            while true {
                do {
                    try await clock.sleep(for: wait)
                } catch {
                    return
                }
                guard !Task.isCancelled else {
                    return
                }
                act()
                wait = .seconds(DrivingTuning.repeatInterval)
            }
        }
    }

    func end() {
        task?.cancel()
        task = nil
    }
}

/// The page's volume: the slice in view's own AF gain at the Core, or this
/// phone's level for a slice it only listens to, and this phone's mute.
@MainActor
struct DrivingVolume {
    let app: AppModel
    let station: DrivingStation

    /// How much one press moves it.
    static let press = 5.0

    private var rx: RxPanelModel { station.main.rx }

    /// The slice in view, when this phone only listens to it.
    private var listened: Int? { station.inView.flatMap { $0.listening ? $0.id : nil } }

    var level: Double? {
        guard let listened else {
            return station.inView == nil ? nil : rx.afGain
        }
        return (station.slices.listenLevel(listened).level * 100).rounded()
    }

    private var range: StationCatalog.Range? { listened == nil ? rx.afRange : ListenerAudio.range }

    var available: Bool { level != nil && range != nil }

    /// One press. Up also unmutes; down leaves the mute.
    func press(up: Bool) {
        if up {
            app.setAudioMuted(false)
        }
        guard let level, let range,
              let next = DrivingSteps.pressed(from: level, up: up, press: Self.press, in: range, limit: nil) else {
            return
        }
        if let listened {
            station.slices.setListenLevel(listened, level: next / 100, muted: false)
        } else {
            rx.setAfGain(next)
        }
    }

    /// This phone's sound only; the Core's own goes on.
    func toggleMute() {
        app.setAudioMuted(!app.audioMuted)
    }
}

/// Tune down, band, tune up; volume down, mute, volume up. Two rows upright, one sideways.
private struct DrivingDeck: View {
    @ObservedObject var app: AppModel
    @ObservedObject var model: DrivingModel
    @ObservedObject var tuning: DrivingTuning
    @ObservedObject var slices: BandSlicesModel
    @ObservedObject var rx: RxPanelModel
    let linkUp: Bool
    let measures: DrivingRoadLayout.Measures
    let height: CGFloat

    private var volume: DrivingVolume { DrivingVolume(app: app, station: model.station) }

    var body: some View {
        let gap = measures.buttonGap
        if measures.sideways {
            HStack(spacing: gap) {
                tuningRow
                volumeRow
            }
        } else {
            VStack(spacing: gap) {
                HStack(spacing: gap) { tuningRow }
                HStack(spacing: gap) { volumeRow }
            }
        }
    }

    @ViewBuilder
    private var tuningRow: some View {
        let reason = tuning.reason
        let usable = linkUp && model.enabled(.tune) && reason == nil
        let entry = model.station.inView
        let step = reason == ConnectionFlow.needsNewerCoreText ? ConnectionFlow.needsNewerCoreText
            : BandTuningModel.stepLabel(stepHz: entry?.stepHz, steps: slices.catalog?.tuneSteps ?? []) ?? ""
        arrow(up: false, step: step, usable: usable, hint: reason)
        bandButton(reason)
        arrow(up: true, step: step, usable: usable, hint: reason)
    }

    private func arrow(up: Bool, step: String, usable: Bool, hint: String?) -> some View {
        DrivingHoldButton(label: up ? "Tune up" : "Tune down", value: step,
                          hint: model.locked ? DrivingSpeech.locked : hint ?? "", enabled: usable,
                          act: { tuning.step(up: up) }) {
            face(icon: up ? "chevron.right" : "chevron.left", small: step)
        }
        .pokesWhenLocked(model)
        .accessibilityIdentifier(up ? "drivingTuneUp" : "drivingTuneDown")
    }

    private func bandButton(_ reason: String?) -> some View {
        let bands = slices.catalog?.bands ?? []
        let older = linkUp && slices.catalog != nil && bands.isEmpty
        let entry = model.station.inView
        let label = bands.first { $0.id == entry?.band }.map { DrivingRoadPage.bandText($0.label) } ?? "--"
        return Button {
            model.open(.band)
        } label: {
            face(big: older ? "Band" : label, small: older ? ConnectionFlow.needsNewerCoreText : "Band")
        }
        .buttonStyle(WorkspaceButtonStyle(.raised, radius: WorkspacePalette.panelRadius))
        .disabled(!(DrivingRoadPage.opens(.band) && linkUp && model.enabled(.band) && !bands.isEmpty
                    && entry?.listening == false))
        .pokesWhenLocked(model)
        .accessibilityLabel("Band")
        .accessibilityValue(DrivingSpeech.value(label))
        .accessibilityHint(model.locked ? DrivingSpeech.locked : older ? ConnectionFlow.needsNewerCoreText : entry?.ownerLine ?? "")
        .accessibilityIdentifier("drivingBandButton")
    }

    @ViewBuilder
    private var volumeRow: some View {
        let level = volume.level.map { String(Int($0.rounded())) } ?? "--"
        volumeButton(up: false, level: level)
        muteButton(level: level)
        volumeButton(up: true, level: level)
    }

    private func volumeButton(up: Bool, level: String) -> some View {
        DrivingHoldButton(label: up ? "Volume up" : "Volume down", value: DrivingSpeech.value(level), hint: "",
                          enabled: linkUp && volume.available, act: { [volume] in volume.press(up: up) }) {
            face(icon: up ? "plus" : "minus", small: "Volume")
        }
        .accessibilityIdentifier(up ? "drivingVolumeUp" : "drivingVolumeDown")
    }

    private func muteButton(level: String) -> some View {
        let muted = app.audioMuted
        return Button {
            volume.toggleMute()
        } label: {
            face(big: muted ? "Muted" : "Mute", small: muted ? "Tap to hear" : "Volume " + level)
        }
        .buttonStyle(WorkspaceButtonStyle(muted ? .litAmber : .raised, radius: WorkspacePalette.panelRadius))
        .accessibilityLabel(muted ? "Muted" : "Mute")
        .accessibilityValue("Volume " + DrivingSpeech.value(level))
        .accessibilityHint(muted ? "Tap to hear" : "Silences this phone only")
        .accessibilityAddTraits(muted ? .isSelected : [])
        .accessibilityIdentifier("drivingMute")
    }

    // MARK: The faces

    /// Upright on a small phone the buttons are low, so what is on them is smaller.
    private var low: Bool { !measures.sideways && (height - measures.buttonGap) / 2 < 76 }
    private var iconPoints: CGFloat { measures.large ? 76 : measures.sideways ? 32 : low ? 28 : 42 }
    private var bigPoints: CGFloat { measures.large ? (measures.sideways ? 40 : 52) : measures.sideways ? 20 : low ? 22 : 30 }
    private var smallPoints: CGFloat { measures.large ? (measures.sideways ? 20 : 22) : measures.sideways ? 12 : low ? 13 : 15 }

    private func face(icon: String, small: String) -> some View {
        VStack(spacing: low ? 2 : 4) {
            Image(systemName: icon)
                .font(.system(size: iconPoints, weight: .bold))
                .frame(height: iconPoints)
            smallText(small)
        }
        .modifier(FaceRoom())
    }

    private func face(big: String, small: String) -> some View {
        VStack(spacing: low ? 2 : 4) {
            Text(big)
                .font(.system(size: bigPoints, weight: .bold))
                .lineLimit(1)
                .minimumScaleFactor(0.6)
            smallText(small)
        }
        .modifier(FaceRoom())
    }

    private func smallText(_ text: String) -> some View {
        Text(text)
            .font(.system(size: smallPoints, weight: .semibold).monospacedDigit())
            .lineLimit(1)
            .minimumScaleFactor(0.6)
    }

    private struct FaceRoom: ViewModifier {
        func body(content: Content) -> some View {
            content
                .padding(.horizontal, 6)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .contentShape(Rectangle())
        }
    }
}

/// A large button that acts as the finger lands and repeats while it is held.
struct DrivingHoldButton<Face: View>: View {
    let label: String
    let value: String
    let hint: String
    let enabled: Bool
    let act: @MainActor () -> Void
    @ViewBuilder var face: Face

    @StateObject private var repeating = DrivingRepeat()
    @GestureState private var held = false
    /// Whether the page's tab is the one showing (`tabShown`).
    @Environment(\.bandOnScreen) private var onScreen

    var body: some View {
        face
            .foregroundStyle(workspaceForeground(.raised))
            .background { WorkspaceFace(.raised, radius: WorkspacePalette.panelRadius, pressed: held && enabled) }
            .opacity(enabled ? 1 : WorkspacePalette.disabledOpacity)
            .contentShape(Rectangle())
            .gesture(DragGesture(minimumDistance: 0).updating($held) { _, state, _ in state = true })
            .onChange(of: held) { _, now in
                if now && enabled {
                    repeating.begin(act)
                } else {
                    repeating.end()
                }
            }
            // Nothing goes on under a finger once the button may not act, or is gone.
            .onChange(of: enabled) { repeating.end() }
            .onChange(of: onScreen) { repeating.end() }
            .onDisappear { repeating.end() }
            .accessibilityRepresentation {
                Button(label, action: act).disabled(!enabled)
            }
            .accessibilityValue(value)
            .accessibilityHint(hint)
    }
}

// MARK: What the page says

/// Why PTT did not key, with Take transmit where the Core offers it, and
/// the Core's words for a change it refused. A tap closes them.
struct DrivingNotices: View {
    @ObservedObject var main: MainScreenModel
    @ObservedObject var driving: DrivingTransmit
    @ObservedObject var transmit: TransmitModel
    @ObservedObject var slices: BandSlicesModel
    @ObservedObject var rx: RxPanelModel
    /// The page's own refusal: a Settings row's, or a band's or a new slice's.
    var rowNote: String?
    @State private var closed: String?

    var body: some View {
        let refusal = slices.refusal
        let note = driving.note ?? rowNote ?? rx.note ?? transmit.note
        VStack(spacing: 8) {
            TxNoticeCard(transmit: transmit, take: main.take)
            if let refusal, let devices = main.devices {
                NoticeBanner(devices: devices, refusal: refusal, dismissRefusal: { slices.dismissRefusal() },
                             take: main.take)
            }
            if let note, note != refusal?.text, note != closed {
                DrivingNoteCard(text: note) { closed = note }
            }
        }
        .fixedSize(horizontal: false, vertical: true)
        .onChange(of: note) { closed = nil }
    }
}

/// A few words on a card. With `close`, a tap closes it.
struct DrivingNoteCard: View {
    let text: String
    let close: (() -> Void)?

    var body: some View {
        let card = Text(text)
            .font(.system(size: 15, weight: .semibold))
            .foregroundStyle(ChromeColours.text)
            .fixedSize(horizontal: false, vertical: true)
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding(.vertical, 10)
            .padding(.horizontal, 12)
            .background(ChromeColours.notice, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
            .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius)
                .strokeBorder(ChromeColours.panelEdge, lineWidth: 1))
        Group {
            if let close {
                card
                    .contentShape(Rectangle())
                    .onTapGesture(perform: close)
                    .accessibilityAction(named: "Close", close)
            } else {
                card
            }
        }
        .accessibilityIdentifier("drivingNote")
    }
}

private extension View {
    /// While the page is locked, a tap on this control says so and does nothing else.
    func pokesWhenLocked(_ model: DrivingModel) -> some View {
        overlay {
            if model.locked {
                Color.black.opacity(0.001)
                    .contentShape(Rectangle())
                    .onTapGesture { model.poked() }
                    .accessibilityHidden(true)
            }
        }
    }
}
