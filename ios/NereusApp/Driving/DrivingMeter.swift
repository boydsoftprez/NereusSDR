// NereusSDR for iOS: the Driving page's meter: the signal as a wide bar with a held peak, and the power and SWR while transmitting
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import NereusModels
import SwiftUI

/// The road page's meter (R-IOS-63). Receiving, a bar from S1 to 60 over S9
/// with a mark at the peak, which holds a second and then falls, and the
/// reading in the operator's unit, S-units always whole. While this phone transmits, the power the
/// app's keyed meters show, with the SWR under it.
///
/// Its own view, so a reading ten times a second draws only this again.
struct DrivingMeter: View {
    @ObservedObject var readings: BandSlicesModel.Readings
    @ObservedObject var transmit: TransmitModel
    /// The slice in view.
    let entry: BandSlicesModel.Entry?
    /// The level that slice's flag shows, from its reading.
    let level: (BandSlicesModel.Entry, BandSlicesModel.Reading) -> Double?
    let readout: SMeterReadout
    let meter: StationCatalog.Meters.SMeter?
    let linkUp: Bool
    let measures: DrivingRoadLayout.Measures

    /// Whether the page's tab is the one showing (`tabShown`).
    @Environment(\.bandOnScreen) private var onScreen
    @State private var peaks = SMeterPeaks()

    /// A label on the scale, `at` from 0 at its left end to 1 at its right.
    struct Mark: Equatable {
        let label: String
        let at: Double
        /// Past S9.
        var over = false
    }

    var body: some View {
        if linkUp && transmit.transmittingHere {
            transmitting
        } else {
            receiving
        }
    }

    private var receiving: some View {
        let readout = Self.shown(self.readout)
        let dbm = linkUp ? entry.flatMap { level($0, readings[$0.id]) } : nil
        let words = Self.words(dbm.flatMap { Self.atS9(readout.text(dbm: $0, meter: meter)) } ?? (linkUp ? readout.noReadingText : "--"))
        return TimelineView(.animation(minimumInterval: 0.1, paused: !onScreen || dbm == nil || UITestCalm.on)) { _ in
            let peak = dbm == nil ? nil : peaks.hold(at: Self.now)
            row(marks: meter.map(Self.marks) ?? [], fill: dbm.map { Self.fraction($0, meter) } ?? 0,
                peak: peak.map { Self.fraction($0, meter) }, line: meter.map { Self.fraction($0.s9Dbm, $0) },
                colour: ChromeColours.accent, reading: words.value, under: words.unit)
        }
        .onChange(of: dbm, initial: true) { _, now in peaks.update(level: now, at: Self.now) }
        // Another slice's peak is not this one's.
        .onChange(of: entry?.id) {
            peaks = SMeterPeaks()
            peaks.update(level: dbm, at: Self.now)
        }
        .modifier(Spoken(label: "Signal",
                         value: dbm.flatMap { Self.atS9(readout.spoken(dbm: $0, meter: meter)) } ?? "No signal reading"))
    }

    private var transmitting: some View {
        let rule = transmit.meterRule
        let power = MeterReadout.power(rule.forwardW)
        let swr = "SWR " + MeterReadout.swr(rule.swr)
        return row(marks: Self.powerMarks(top: rule.scaleTopW),
                   fill: rule.scaleTopW > 0 ? min((rule.forwardW ?? 0) / rule.scaleTopW, 1) : 0, peak: nil, line: nil,
                   colour: ChromeColours.txRed, reading: power, under: swr)
            .modifier(Spoken(label: "Transmit power", value: power + ", " + swr))
    }

    /// The operator's readout as this page shows it: S-units whole, whatever
    /// "Show decimal point in readouts" says, and the other units as it says.
    static func shown(_ readout: SMeterReadout) -> SMeterReadout {
        readout.unit == .sUnits ? SMeterReadout(unit: .sUnits, showDecimal: false) : readout
    }

    /// A reading that rounds to nothing over S9 is S9.
    static func atS9(_ text: String?) -> String? {
        text == "S9+0" ? "S9" : text
    }

    // MARK: The scales

    private static var now: Double { ProcessInfo.processInfo.systemUptime }

    /// The scale's left end: S1, on the Core's S-meter.
    private static func floor(_ meter: StationCatalog.Meters.SMeter) -> Double {
        meter.sUnits.first { $0.label == "S1" }?.dbm ?? meter.minDbm
    }

    /// Where `dbm` stands on the bar.
    static func fraction(_ dbm: Double, _ meter: StationCatalog.Meters.SMeter?) -> Double {
        guard let meter, meter.maxDbm > floor(meter) else {
            return 0
        }
        return min(max((dbm - floor(meter)) / (meter.maxDbm - floor(meter)), 0), 1)
    }

    /// Every other S-unit from S1, then every 20 dB over S9.
    static func marks(_ meter: StationCatalog.Meters.SMeter) -> [Mark] {
        let units = meter.sUnits.compactMap { unit -> Mark? in
            let label = String(unit.label.dropFirst())
            guard let number = Int(label), number % 2 == 1 else {
                return nil
            }
            return Mark(label: label, at: fraction(unit.dbm, meter))
        }
        let over = meter.overS9.compactMap { mark -> Mark? in
            let above = Int((mark.dbm - meter.s9Dbm).rounded())
            return above > 0 && above % 20 == 0 ? Mark(label: mark.label, at: fraction(mark.dbm, meter), over: true) : nil
        }
        return units + over
    }

    /// The round steps a watt scale may count in. The scale's top is the caller's.
    static let powerSteps: [Double] = [0.5, 1, 2, 5, 10, 25, 50, 100, 250, 500, 1000]

    /// Up to six round numbers of watts from 0, the last with its unit.
    static func powerMarks(top: Double) -> [Mark] {
        guard top > 0, let step = powerSteps.first(where: { top / $0 <= 5 }) else {
            return []
        }
        let count = Int(top / step)
        return (0...count).map { index in
            let watts = Double(index) * step
            let label = watts == watts.rounded() ? String(Int(watts)) : String(format: "%.1f", watts)
            return Mark(label: index == count && top < 1000 ? label + " W" : label, at: watts / top)
        }
    }

    /// A reading's number and its unit, which stands under it.
    static func words(_ text: String) -> (value: String, unit: String?) {
        let parts = text.split(separator: " ", maxSplits: 1)
        guard parts.count == 2 else {
            return (text, nil)
        }
        return (String(parts[0]), String(parts[1]))
    }

    // MARK: Drawing

    private func row(marks: [Mark], fill: Double, peak: Double?, line: Double?, colour: Color, reading: String,
                     under: String?) -> some View {
        HStack(alignment: .bottom, spacing: 12) {
            Canvas { context, size in
                draw(marks: marks, fill: fill, peak: peak, line: line, colour: colour, in: &context, size: size)
            }
            .frame(height: measures.scaleHeight + measures.barHeight)
            VStack(alignment: .trailing, spacing: 0) {
                Text(reading)
                    .font(.system(size: measures.readingPoints, weight: .bold).monospacedDigit())
                    .foregroundStyle(ChromeColours.textBright)
                if let under {
                    Text(under)
                        .font(.system(size: measures.unitPoints, weight: .bold).monospacedDigit())
                        .foregroundStyle(ChromeColours.textDim)
                }
            }
            .lineLimit(1)
            .minimumScaleFactor(0.5)
            .frame(width: measures.readingWidth, alignment: .trailing)
        }
        .frame(maxHeight: .infinity, alignment: sideways ? .center : .bottom)
    }

    private var sideways: Bool { measures.sideways }

    /// The S scale's labels, by place, that go where there is no room for every one.
    static let leftOutWhenNarrow = [1, 3, 6]

    private func draw(marks: [Mark], fill: Double, peak: Double?, line: Double?, colour: Color,
                      in context: inout GraphicsContext, size: CGSize) {
        // Without room for every number, as beside the frequency, 3, 7 and +40 go,
        // and of the power's five the second and fourth.
        let left = size.width >= measures.scalePoints * 18 ? [] : marks.count > 6 ? Self.leftOutWhenNarrow : [1, 3]
        for (index, mark) in marks.enumerated() where !left.contains(index) {
            let anchor: UnitPoint = index == 0 ? .leading : mark.at > 0.97 ? .trailing : .center
            context.draw(Text(mark.label).font(.system(size: measures.scalePoints, weight: .bold).monospacedDigit())
                .foregroundStyle(mark.over ? ChromeColours.textBright : ChromeColours.textDim),
                at: CGPoint(x: size.width * mark.at, y: (measures.scaleHeight - 2) / 2), anchor: anchor)
        }
        let bar = CGRect(x: 0, y: measures.scaleHeight, width: size.width, height: measures.barHeight)
        let shape = RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).path(in: bar)
        context.fill(shape, with: .color(ChromeColours.inset))
        var inside = context
        inside.clip(to: shape)
        inside.fill(Path(CGRect(x: 0, y: bar.minY, width: bar.width * fill, height: bar.height)), with: .color(colour))
        if let line {
            inside.fill(Path(CGRect(x: bar.width * line, y: bar.minY, width: 1, height: bar.height)),
                        with: .color(WorkspacePalette.textInactive))
        }
        if let peak {
            inside.fill(Path(CGRect(x: max(bar.width * peak - 3, 0), y: bar.minY, width: 3, height: bar.height)),
                        with: .color(ChromeColours.textBright))
        }
        context.stroke(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).path(in: bar.insetBy(dx: 0.5, dy: 0.5)),
                       with: .color(ChromeColours.insetBorder), lineWidth: 1)
    }

    private struct Spoken: ViewModifier {
        let label: String
        let value: String

        func body(content: Content) -> some View {
            content
                .accessibilityElement(children: .ignore)
                .accessibilityLabel(label)
                .accessibilityValue(value)
                .accessibilityIdentifier("drivingMeter")
        }
    }
}
