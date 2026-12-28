// NereusSDR for iOS: the Driving page's small band on screen: spectrum over waterfall, the slice on a fixed center line
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import CoreGraphics
import Foundation
import NereusBand
import SwiftUI

/// What a finger on the band view does, through ``DrivingTuning``. Nothing
/// while the view does not tune, even for a drag begun before.
@MainActor
struct DrivingBandFinger {
    /// How far the drag had come at its last move; nil while there is none.
    @Binding var dragged: CGFloat?
    let band: DrivingBand
    let tuning: DrivingTuning?
    /// A finger may tune here.
    let tunes: Bool
    /// The view's.
    let width: CGFloat

    /// The finger is `x` points right of where it came down.
    func move(to x: CGFloat) {
        guard tunes else {
            return
        }
        if dragged == nil {
            tuning?.dragBegan()
        }
        tuning?.drag(byPoints: x - (dragged ?? 0), width: width)
        dragged = x
    }

    func lift() {
        if dragged != nil {
            dragged = nil
            tuning?.dragEnded()
        }
    }

    /// A tap goes to what is under it, so without a picture it does nothing.
    func tap(atX x: CGFloat) {
        guard tunes, band.hasPicture else {
            return
        }
        tuning?.tap(atX: x, width: width)
    }
}

/// ``DrivingBand`` drawn: the spectrum in the top two fifths, the waterfall
/// under it, the slice's passband shaded, and the slice's frequency on a line
/// that stays in the middle, in the slice's color. ``DrivingModel`` tells the
/// band when the page comes and goes.
///
/// A drag moves the band with the finger and a tap on the picture goes to the
/// finger (``DrivingBandFinger``); VoiceOver moves it a step at a time.
struct DrivingBandView: View {
    @ObservedObject private var band: DrivingBand
    @ObservedObject private var station: DrivingStation
    /// What a finger tunes; nil on a band that is only looked at.
    private let tuning: DrivingTuning?
    /// A finger may tune here.
    private let tunes: Bool
    /// The picture is grayed: this phone transmits, or the link is lost.
    private let dimmed: Bool
    /// How far the drag had come at its last call; nil while there is none.
    @State private var dragged: CGFloat?
    @GestureState private var held = false
    /// Whether the page's tab is the one showing (`tabShown`).
    @Environment(\.bandOnScreen) private var onScreen
    @Environment(\.displayScale) private var displayScale

    static let spectrumShare: CGFloat = 0.4
    /// A finger that moves less than this taps.
    static let dragSlop: CGFloat = 8
    /// The most columns and rows made: enough for a phone's width, and no
    /// more work than that on a wide iPad.
    private static let mostColumns: CGFloat = 800
    private static let mostRows: CGFloat = 240

    init(band: DrivingBand, station: DrivingStation, tuning: DrivingTuning? = nil, tunes: Bool = false,
         dimmed: Bool = false) {
        self.band = band
        self.station = station
        self.tuning = tuning
        self.tunes = tunes
        self.dimmed = dimmed
    }

    var body: some View {
        let slice = station.inView?.slice
        let empty = band.emptyText
        // Behind another tab no picture is made.
        let picture = onScreen ? band.picture : nil
        let scale = band.scaleRange
        GeometryReader { proxy in
            Canvas { context, size in
                if let picture {
                    Self.draw(picture, slice: slice, scale: scale, in: &context, size: size)
                }
            }
            .onChange(of: proxy.size, initial: true) { _, size in
                let across = min(size.width * min(displayScale, 2), Self.mostColumns)
                let down = min(size.height * (1 - Self.spectrumShare), Self.mostRows)
                band.resize(columns: Int(across.rounded()), rows: Int(down.rounded()))
            }
            .opacity(dimmed ? 0.35 : 1)
            .contentShape(Rectangle())
            .gesture(drag(finger(proxy.size.width)).exclusively(before: tap(finger(proxy.size.width))),
                     including: tunes ? .all : .none)
        }
        // A finger taken away by the system, and a band that stops tuning under it.
        .onChange(of: held) { _, now in
            if !now {
                finger(0).lift()
            }
        }
        .onChange(of: tunes) { _, now in
            if !now {
                finger(0).lift()
            }
        }
        .background(ChromeColours.inset)
        .overlay {
            if let empty {
                Text(empty)
                    .font(.system(size: 15, weight: .semibold))
                    .foregroundStyle(ChromeColours.text)
                    .multilineTextAlignment(.center)
                    .padding(.horizontal, 12)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                    .background(ChromeColours.cover)
                    // A drag still tunes under the words, as the arrows do.
                    .allowsHitTesting(false)
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay {
            RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).stroke(ChromeColours.insetBorder)
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("Band view")
        .accessibilityValue([slice?.frequencyText ?? "No slice", empty].compactMap(\.self).joined(separator: ". "))
        .accessibilityAdjustableAction { way in
            if tunes {
                tuning?.step(up: way == .increment)
            }
        }
        .disabled(!tunes)
        .accessibilityIdentifier("drivingBand")
    }

    private func finger(_ width: CGFloat) -> DrivingBandFinger {
        DrivingBandFinger(dragged: $dragged, band: band, tuning: tuning, tunes: tunes, width: width)
    }

    private func drag(_ finger: DrivingBandFinger) -> some Gesture {
        DragGesture(minimumDistance: Self.dragSlop)
            .updating($held) { _, state, _ in state = true }
            .onChanged { finger.move(to: $0.translation.width) }
            .onEnded {
                finger.move(to: $0.translation.width)
                finger.lift()
            }
    }

    private func tap(_ finger: DrivingBandFinger) -> some Gesture {
        SpatialTapGesture().onEnded { finger.tap(atX: $0.location.x) }
    }

    private static func draw(_ picture: DrivingBandPicture, slice: BandSlice?, scale: ClosedRange<Double>,
                             in context: inout GraphicsContext, size: CGSize) {
        let split = (size.height * spectrumShare).rounded()
        let waterfall = CGRect(x: 0, y: split, width: size.width, height: size.height - split)
        if let image = image(picture) {
            context.draw(Image(decorative: image, scale: 1).interpolation(.none), in: waterfall)
        }
        for run in runs(picture.trace, scale: scale, size: CGSize(width: size.width, height: split)) {
            var line = Path()
            line.addLines(run)
            var fill = line
            if let first = run.first, let last = run.last {
                fill.addLine(to: CGPoint(x: last.x, y: split))
                fill.addLine(to: CGPoint(x: first.x, y: split))
                fill.closeSubpath()
            }
            context.fill(fill, with: .color(ChromeColours.accentText.opacity(0.25)))
            context.stroke(line, with: .color(ChromeColours.accentText), lineWidth: 1)
        }
        // On the spectrum's last point: over the waterfall it would hide the newest line.
        context.fill(Path(CGRect(x: 0, y: split - 1, width: size.width, height: 1)),
                     with: .color(ChromeColours.barBorder))
        guard let slice else {
            return
        }
        let colour = BandColours.slice(slice.colour)
        let perHz = size.width / DrivingBand.spanHz
        let low = size.width / 2 + (slice.passbandHz.lowerBound - slice.frequencyHz) * perHz
        let high = size.width / 2 + (slice.passbandHz.upperBound - slice.frequencyHz) * perHz
        context.fill(Path(CGRect(x: low, y: 0, width: max(high - low, 0), height: size.height)),
                     with: .color(colour.opacity(0.22)))
        context.fill(Path(CGRect(x: size.width / 2 - 1, y: 0, width: 2, height: size.height)), with: .color(colour))
    }

    /// The trace as points, one run for each stretch the frame reaches.
    private static func runs(_ trace: [Float?], scale: ClosedRange<Double>, size: CGSize) -> [[CGPoint]] {
        let range = max(scale.upperBound - scale.lowerBound, 1)
        var runs: [[CGPoint]] = []
        var run: [CGPoint] = []
        for (column, dbm) in trace.enumerated() {
            guard let dbm else {
                if !run.isEmpty {
                    runs.append(run)
                    run = []
                }
                continue
            }
            let level = min(max((Double(dbm) - scale.lowerBound) / range, 0), 1)
            run.append(CGPoint(x: (CGFloat(column) + 0.5) / CGFloat(trace.count) * size.width,
                               y: (1 - level) * size.height))
        }
        if !run.isEmpty {
            runs.append(run)
        }
        return runs
    }

    /// The waterfall's colors as an image, one pixel a column and row.
    private static func image(_ picture: DrivingBandPicture) -> CGImage? {
        guard picture.columns > 0, picture.rows > 0,
              let provider = CGDataProvider(data: Data(picture.pixels) as CFData) else {
            return nil
        }
        return CGImage(width: picture.columns, height: picture.rows, bitsPerComponent: 8, bitsPerPixel: 32,
                       bytesPerRow: picture.columns * 4, space: CGColorSpaceCreateDeviceRGB(),
                       bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.last.rawValue), provider: provider,
                       decode: nil, shouldInterpolate: false, intent: .defaultIntent)
    }
}
