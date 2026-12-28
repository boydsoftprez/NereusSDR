// NereusSDR for iOS: the Driving page's tuning wheel, marked with frequencies, and the frequency's rolling digits
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import NereusMirror
import SwiftUI

/// The big wheel in place of the road page's six buttons (R-IOS-64), with
/// Step and Done. ``DrivingTuning`` owns its turn, its coast and its ticks,
/// and ``DrivingModel`` when it opens and closes; this draws it and hands
/// over the finger. Upright, the two buttons stand under the wheel; on a
/// small phone and sideways they stand beside it.
struct DrivingWheel: View {
    @ObservedObject var model: DrivingModel
    var linkUp = true
    var measures = DrivingRoadLayout.Measures(CGSize(width: 402, height: 720))

    /// The wheel's share of the room beside its two buttons' 1.
    private static let shareAbove = 1.7
    private static let shareBesideSideways = 1.9
    private static let shareBesideLow = 2.2

    var body: some View {
        let gap = measures.buttonGap
        GeometryReader { proxy in
            let size = proxy.size
            let low = !measures.sideways && (size.height - gap) / 2 < 76
            if measures.sideways {
                HStack(spacing: gap) {
                    track.frame(width: Self.part(Self.shareBesideSideways, of: size.width - gap))
                    HStack(spacing: gap) { buttons(low: false) }
                }
            } else if low {
                HStack(spacing: gap) {
                    track.frame(width: Self.part(Self.shareBesideLow, of: size.width - gap))
                    VStack(spacing: gap) { buttons(low: true) }
                }
            } else {
                VStack(spacing: gap) {
                    track.frame(height: Self.part(Self.shareAbove, of: size.height - gap))
                    HStack(spacing: gap) { buttons(low: false) }
                }
            }
        }
    }

    private static func part(_ share: CGFloat, of room: CGFloat) -> CGFloat {
        max((room * share / (share + 1)).rounded(.down), 0)
    }

    private var track: some View {
        DrivingWheelTrack(model: model, station: model.station, tuning: model.tuning, spinner: model.tuning.spinner,
                          linkUp: linkUp, large: measures.large)
    }

    // MARK: Step and Done

    @ViewBuilder
    private func buttons(low: Bool) -> some View {
        DrivingWheelStep(model: model, station: model.station, slices: model.station.slices, linkUp: linkUp,
                         points: points(low: low), smallPoints: smallPoints(low: low))
        Button {
            model.close()
        } label: {
            Text("Done")
                .font(.system(size: points(low: low), weight: .bold))
                .lineLimit(1)
                .minimumScaleFactor(0.6)
                .padding(.horizontal, 6)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .contentShape(Rectangle())
        }
        .buttonStyle(WorkspaceButtonStyle(.glass, radius: WorkspacePalette.panelRadius))
        .accessibilityHint("Closes the tuning wheel")
        .accessibilityIdentifier("drivingWheelDone")
    }

    private func points(low: Bool) -> CGFloat {
        measures.large ? (measures.sideways ? 30 : 40) : low ? 16 : measures.sideways ? 18 : 22
    }

    private func smallPoints(low: Bool) -> CGFloat {
        measures.large ? (measures.sideways ? 20 : 22) : low ? 13 : measures.sideways ? 12 : 14
    }
}

/// The slice's step; a tap opens the step page. It says so where the Core lists no steps.
private struct DrivingWheelStep: View {
    @ObservedObject var model: DrivingModel
    @ObservedObject var station: DrivingStation
    @ObservedObject var slices: BandSlicesModel
    let linkUp: Bool
    let points: CGFloat
    let smallPoints: CGFloat

    var body: some View {
        let steps = slices.catalog?.tuneSteps ?? []
        let older = linkUp && slices.catalog != nil && steps.isEmpty
        let entry = station.inView
        let label = BandTuningModel.stepLabel(stepHz: entry?.stepHz, steps: steps) ?? "--"
        Button {
            model.open(.steps)
        } label: {
            VStack(spacing: 2) {
                Text(older ? "Step" : label)
                    .font(.system(size: points, weight: .bold).monospacedDigit())
                    .lineLimit(1)
                    .minimumScaleFactor(0.6)
                Text(older ? ConnectionFlow.needsNewerCoreText : "Step")
                    .font(.system(size: smallPoints, weight: .semibold))
                    .foregroundStyle(ChromeColours.textDim)
                    .multilineTextAlignment(.center)
                    .lineLimit(older ? 2 : 1)
                    .minimumScaleFactor(0.6)
            }
            .padding(.horizontal, 6)
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .contentShape(Rectangle())
        }
        .buttonStyle(WorkspaceButtonStyle(.raised, radius: WorkspacePalette.panelRadius))
        .disabled(!(DrivingRoadPage.opens(.steps) && linkUp && model.enabled(.step) && !steps.isEmpty
                    && entry?.listening == false))
        .accessibilityLabel("Step")
        .accessibilityValue(DrivingSpeech.value(label))
        .accessibilityHint(older ? ConnectionFlow.needsNewerCoreText : entry?.ownerLine ?? "")
        .accessibilityIdentifier("drivingWheelStep")
    }
}

// MARK: The wheel

/// The wheel under a finger. It redraws on every turn, and nothing else does.
private struct DrivingWheelTrack: View {
    let model: DrivingModel
    @ObservedObject var station: DrivingStation
    @ObservedObject var tuning: DrivingTuning
    @ObservedObject var spinner: DialSpinner
    let linkUp: Bool
    let large: Bool

    /// The finger's last place along the wheel, while it is on it.
    @State private var lastX: CGFloat?
    @GestureState private var held = false
    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    var body: some View {
        let usable = linkUp && model.enabled(.wheel) && tuning.reason == nil
        // The slices' own word: the station's comes a moment after a turn.
        let entry = station.inView.flatMap { shown in station.slices.entries.first { $0.id == shown.id } }
        let turning = lastX != nil || spinner.isCoasting
        ZStack {
            LinearGradient(stops: [
                .init(color: ChromeColours.wheelEdge, location: 0),
                .init(color: ChromeColours.wheelMiddle, location: 0.5),
                .init(color: ChromeColours.wheelEdge, location: 1),
            ], startPoint: .top, endPoint: .bottom)
            if let entry, let stepHz = BandDrag.snapStep(entry, catalog: station.slices.catalog) {
                DrivingWheelRuler(hz: entry.slice.frequencyHz, stepHz: stepHz, reversed: tuning.wheelReversed,
                                  large: large, lit: spinner.flash, part: tuning.wheelPart)
                    // A turn that stops between two notches eases back to the slice.
                    .animation(turning || reduceMotion ? nil : .easeOut(duration: 0.18), value: tuning.wheelPart)
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay {
            RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.insetBorder, lineWidth: 1)
        }
        .opacity(usable ? 1 : WorkspacePalette.disabledOpacity)
        .contentShape(Rectangle())
        .gesture(rolling, including: usable ? .all : .none)
        // Taken away by the system, or the wheel closed: a lift has already ended its turn.
        .onChange(of: held) { _, now in
            if !now {
                lift()
            }
        }
        .onChange(of: usable) { _, now in
            if !now {
                lift()
            }
        }
        .onDisappear { lift() }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("Tuning wheel")
        .accessibilityValue(entry?.slice.frequencyText ?? "No slice")
        .accessibilityHint(tuning.reason ?? "")
        .accessibilityAdjustableAction { way in
            guard usable else {
                return
            }
            model.touchedWheel()
            tuning.step(up: way == .increment)
        }
        .disabled(!usable)
        .accessibilityIdentifier("drivingWheel")
    }

    private var rolling: some Gesture {
        DragGesture(minimumDistance: 0, coordinateSpace: .local)
            .updating($held) { _, state, _ in state = true }
            .onChanged { roll(to: $0.location.x, from: $0.startLocation.x) }
            .onEnded {
                // A busy phone can hand over the touch and its lift with no move between.
                roll(to: $0.location.x, from: $0.startLocation.x)
                lift()
            }
    }

    private func roll(to x: CGFloat, from start: CGFloat) {
        if lastX == nil {
            tuning.wheelTouched()
            model.touchedWheel()
        }
        tuning.wheel(byPoints: Double(x - (lastX ?? start)))
        lastX = x
    }

    private func lift() {
        guard lastX != nil else {
            return
        }
        lastX = nil
        tuning.wheelReleased()
        model.touchedWheel()
    }
}

/// Where the wheel's marks stand: the slice's frequency always under the
/// fixed mark in the middle, moved toward the next whole step by the part of
/// a notch the wheel has turned past the last one, so each notch ends with
/// its step exactly under the mark.
enum DrivingWheelMarks {
    struct Mark: Equatable {
        enum Kind { case step, fifth, tenth }

        /// Points from the wheel's left edge.
        let x: Double
        let hz: Double
        let kind: Kind
        /// Its frequency in megahertz, on each fifth step.
        let label: String?
    }

    /// Marks past each edge, so a label slides in whole.
    private static let past = 3

    /// The frequency under the fixed mark, in steps. `part` is the turn since
    /// the last notch, in notches, upward positive (``DrivingTuning/wheelPart``).
    static func position(hz: Double, stepHz: Double, part: Double) -> Double {
        let at = hz / stepHz
        guard part != 0 else {
            return at
        }
        let next = max(0, DialModel.wholeStep(from: hz, stepHz: stepHz, up: part > 0)) / stepHz
        return at + (next - at) * min(abs(part), 1)
    }

    /// The marks on a wheel `width` points wide. Higher frequencies stand to
    /// the right, so rolling left brings them to the mark; a reversed wheel
    /// is marked the other way, so it still moves with the finger.
    static func marks(width: Double, position: Double, stepHz: Double, reversed: Bool) -> [Mark] {
        guard width > 0, stepHz > 0, position.isFinite, abs(position) < 1e15 else {
            return []
        }
        let notch = DrivingTuning.pointsPerNotch
        let reach = Int((width / 2 / notch).rounded(.up)) + past
        let middle = Int(position.rounded())
        return (max(middle - reach, 0)...max(middle + reach, 0)).map { index in
            let away = (Double(index) - position) * notch
            let hz = Double(index) * stepHz
            let kind: Mark.Kind = index.isMultiple(of: 10) ? .tenth : index.isMultiple(of: 5) ? .fifth : .step
            return Mark(x: width / 2 + (reversed ? -away : away), hz: hz, kind: kind,
                        label: kind == .step ? nil : label(hz: hz, stepHz: stepHz))
        }
    }

    /// In megahertz, with as many places as every fifth step needs, three at least.
    static func label(hz: Double, stepHz: Double) -> String {
        let fifth = Int64((stepHz * 5).rounded())
        let places = [(1_000, 3), (100, 4), (10, 5)].first { fifth.isMultiple(of: Int64($0.0)) }?.1 ?? 6
        return String(format: "%.\(places)f", hz / 1e6)
    }

    /// The labels' size: `points`, or fewer where two side by side would touch.
    static func labelPoints(_ points: CGFloat, _ marks: [Mark]) -> CGFloat {
        DrivingPickerLayout.points(points, weight: .bold, fitting: marks.compactMap(\.label),
                                   in: 5 * DrivingTuning.pointsPerNotch - labelGap)
    }

    /// The least room between two labels.
    static let labelGap: CGFloat = 12
}

/// The wheel's marks, its darker ends and the fixed mark, drawn.
private struct DrivingWheelRuler: View, Animatable {
    let hz: Double
    let stepHz: Double
    let reversed: Bool
    let large: Bool
    /// A step just passed.
    let lit: Bool
    var part: Double

    nonisolated var animatableData: Double {
        get { part }
        set { part = newValue }
    }

    var body: some View {
        let position = DrivingWheelMarks.position(hz: hz, stepHz: stepHz, part: part)
        Canvas { context, size in
            let points: CGFloat = large ? 22 : size.height > 64 ? 15 : 12
            let top = points + 14
            let marks = DrivingWheelMarks.marks(width: size.width, position: position, stepHz: stepHz, reversed: reversed)
            let labelPoints = DrivingWheelMarks.labelPoints(points, marks)
            for mark in marks {
                let y = mark.kind == .step ? top + (size.height - top) * 0.22 : top
                let wide: CGFloat = mark.kind == .tenth ? 3 : 2
                context.fill(Path(CGRect(x: mark.x - wide / 2, y: y, width: wide, height: max(size.height - 9 - y, 0))),
                             with: .color(Self.colour(mark.kind)))
                if let label = mark.label {
                    context.draw(Text(label).font(.system(size: labelPoints, weight: .bold).monospacedDigit())
                        .foregroundStyle(ChromeColours.textDim), at: CGPoint(x: mark.x, y: 4 + points / 2))
                }
            }
        }
        .overlay {
            LinearGradient(stops: [
                .init(color: ChromeColours.wheelFade, location: 0),
                .init(color: .clear, location: 0.24),
                .init(color: .clear, location: 0.76),
                .init(color: ChromeColours.wheelFade, location: 1),
            ], startPoint: .leading, endPoint: .trailing)
        }
        .overlay {
            GeometryReader { proxy in
                let top: CGFloat = (large ? 22 : proxy.size.height > 64 ? 15 : 12) + 10
                Rectangle()
                    .fill(lit ? ChromeColours.wheelMarkLit : ChromeColours.wheelMark)
                    .shadow(color: lit ? ChromeColours.wheelMarkGlow : .clear, radius: 6)
                    .frame(width: 4, height: max(proxy.size.height - top, 0))
                    .position(x: proxy.size.width / 2, y: (proxy.size.height + top) / 2)
            }
        }
    }

    private static func colour(_ kind: DrivingWheelMarks.Mark.Kind) -> Color {
        switch kind {
        case .tenth: ChromeColours.text
        case .fifth: ChromeColours.caption
        case .step: ChromeColours.wheelTick
        }
    }
}

// MARK: The rolling digits

/// The frequency while the wheel is open: each digit from the step's up on a
/// drum that rolls to its next value, in cyan, and the digits below the step
/// dimmed. With Reduce Motion the digits change without rolling.
struct RollingFrequency: View {
    let hz: Double
    let stepHz: Double?
    let size: CGFloat

    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    var body: some View {
        let hz = Self.whole(hz)
        let unit = Self.unit(stepHz)
        let rolled = (hz / unit).rounded(.down) * unit
        DrivingDrums(hz: hz, unit: unit, size: size, rolled: rolled)
            .animation(Self.roll(reduceMotion: reduceMotion), value: rolled)
            .accessibilityElement(children: .ignore)
            .accessibilityLabel(BandSlice.frequencyText(hz: hz))
    }

    static func roll(reduceMotion: Bool) -> Animation? {
        reduceMotion ? nil : .linear(duration: 0.12)
    }

    static func whole(_ hz: Double) -> Double {
        hz.isFinite ? min(max(0, hz.rounded()), 1e12) : 0
    }

    /// The place, in hertz, of the last digit a step changes: 1,000 for
    /// 1 kHz, 100 for 500 Hz and for 2.5 kHz.
    static func unit(_ stepHz: Double?) -> Double {
        guard let stepHz, stepHz >= 1, stepHz.isFinite, stepHz < 1e9 else {
            return 1
        }
        let step = Int64(stepHz.rounded())
        var unit: Int64 = 1
        while step.isMultiple(of: unit * 10) {
            unit *= 10
        }
        return Double(unit)
    }

    /// One digit as it shows.
    struct Digit: Equatable {
        /// Its place in hertz: 1,000,000 for whole megahertz.
        let place: Double
        let value: Int
        /// How far its drum has rolled to the next value, 0 to 1.
        let rolled: Double
        /// Below the step.
        let dimmed: Bool
    }

    /// The digits of `hz` from the left, its drums standing at `rolled` hertz.
    static func digits(hz: Double, rolled: Double, unit: Double) -> [Digit] {
        // Counted in the lowest drum's digit, so no rounding shows a wrong one.
        let turns = rolled / unit + 1e-6
        let count = Int64(turns.rounded(.down))
        let part = turns - turns.rounded(.down)
        var place = 1e6
        while place * 10 <= hz {
            place *= 10
        }
        var digits: [Digit] = []
        while place >= 1 {
            if place < unit {
                let value = Int((hz / place).rounded(.down).truncatingRemainder(dividingBy: 10))
                digits.append(Digit(place: place, value: value, rolled: 0, dimmed: true))
            } else {
                let each = Int64((place / unit).rounded())
                // A digit rolls only while every one after it goes from 9 to 0.
                let rolls = part >= 1e-4 && count % each == each - 1
                digits.append(Digit(place: place, value: Int(count / each % 10), rolled: rolls ? part : 0, dimmed: false))
            }
            place /= 10
        }
        return digits
    }
}

/// The digits on their drums, wherever they have rolled to.
struct DrivingDrums: View, Animatable {
    let hz: Double
    let unit: Double
    let size: CGFloat
    var rolled: Double

    nonisolated var animatableData: Double {
        get { rolled }
        set { rolled = newValue }
    }

    /// The most digits `size` has room for: a longer frequency is set smaller.
    private static let most = 8

    var body: some View {
        let digits = RollingFrequency.digits(hz: hz, rolled: rolled, unit: unit)
        let points = size * min(1, CGFloat(Self.most) / CGFloat(max(digits.count, 1)))
        HStack(spacing: points * -0.035) {
            ForEach(digits, id: \.place) { digit in
                drum(digit, points: points)
                if digit.place == 1e6 || digit.place == 1e3 {
                    Text(".")
                        .opacity(digit.place <= unit ? 0.32 : 1)
                }
            }
        }
        .font(.system(size: points, weight: .heavy).monospacedDigit())
        .foregroundStyle(ChromeColours.rollingDigits)
        .lineLimit(1)
        .fixedSize()
    }

    private func drum(_ digit: RollingFrequency.Digit, points: CGFloat) -> some View {
        Text(String(digit.value))
            .frame(height: points)
            .overlay(alignment: .top) {
                if digit.rolled > 0 {
                    Text(String((digit.value + 1) % 10))
                        .frame(height: points)
                        .offset(y: points)
                }
            }
            .offset(y: -digit.rolled * points)
            .frame(height: points)
            .mask {
                LinearGradient(stops: [
                    .init(color: .clear, location: 0),
                    .init(color: .black, location: 0.14),
                    .init(color: .black, location: 0.86),
                    .init(color: .clear, location: 1),
                ], startPoint: .top, endPoint: .bottom)
            }
            .opacity(digit.dimmed ? 0.32 : 1)
            .background {
                // The digit the wheel turns.
                if digit.place == unit {
                    RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
                        .fill(LinearGradient(stops: [
                            .init(color: .clear, location: 0),
                            .init(color: ChromeColours.wheelMark.opacity(0.3), location: 0.3),
                            .init(color: ChromeColours.wheelMark.opacity(0.3), location: 0.7),
                            .init(color: .clear, location: 1),
                        ], startPoint: .top, endPoint: .bottom))
                }
            }
    }
}
