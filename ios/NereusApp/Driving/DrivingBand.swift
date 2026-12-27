// NereusSDR for iOS: the Driving page's small band: its picture, and the pan's view it borrows and gives back
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import NereusLink

/// The Driving page's band view (R-IOS-63): about 50 kHz around the slice in
/// view, drawn from the display the slice's pan already has.
///
/// It only reads the pan's band. The band's own view stays alive behind the
/// page and keeps the waterfall's length and the width asked for, so this
/// never sizes the band, drives its lines or asks for a display of its own.
///
/// While the page shows, the pan's view is borrowed: the band is asked for
/// 50 kHz centered on the slice, never as a zoom made by hand, so the
/// Panadapter's saved zoom stays. When the page goes, or a slice on another
/// pan comes into view, the pan gets back the view it had. A slice that has
/// left that view meanwhile is centered at that view's width, as the band
/// itself does when a slice leaves its view.
///
/// Nothing is asked for while the band is keyed or the recorder shows the
/// past: a view owed then goes back as soon as that ends.
@MainActor
final class DrivingBand: ObservableObject {
    static let spanHz = 50_000.0
    /// At most 20 pictures a second.
    static let redrawMs: Int64 = 50
    /// How long the page goes without a frame, the first one or any later
    /// one, before it says that none come.
    static let frameWait: Duration = .seconds(3)
    static let pausedText = "The band picture is paused to save data."
    static let noPictureText = "No band picture from the Core."

    let station: DrivingStation
    /// Called while the page is hidden, whenever no pan is owed its view.
    var viewsReturned: (() -> Void)?
    /// The picture's size, set by the view that draws it.
    private(set) var columns = 201
    private(set) var rows = 60

    /// A pan's view while the page has it: `earlier` is what the pan had,
    /// nil when it had none yet.
    private struct Loan {
        let pan: PanBand
        let earlier: TuneGestures.View?
    }

    private let clock: any LinkClock
    private var shown = false
    private var loans: [ObjectIdentifier: Loan] = [:]
    private var watches: Set<AnyCancellable> = []
    private var bandWatches: [ObjectIdentifier: AnyCancellable] = [:]
    private var syncQueued = false
    private var redrawTimer: (any LinkTimer)?
    private var lastRedrawMs: Int64?
    /// The band whose next frame the page waits for, its count of frames
    /// when the last one came, and when that was (or the wait's start).
    private weak var awaited: BandModel?
    private var framesSeen: UInt64 = 0
    private var lastFrameMs: Int64 = 0
    private var waitedOut = false
    /// The band draws no frames as they come: it is paused, or this phone transmits.
    private var resting = false
    private var waitTimer: (any LinkTimer)?

    init(station: DrivingStation, clock: any LinkClock = SystemLinkClock()) {
        self.station = station
        self.clock = clock
        station.looked.sink { [weak self] in self?.sync() }.store(in: &watches)
        station.beforeJump = { [weak self] in self?.giveBack(keeping: nil) }
    }

    // MARK: The page comes and goes

    /// The page is on screen.
    func appeared() {
        guard !shown else {
            return
        }
        shown = true
        // Looks at the slices now, and syncs.
        station.refresh()
    }

    /// The page is gone: another tab, or the app left its tabs.
    func disappeared() {
        guard shown else {
            return
        }
        shown = false
        redrawTimer?.cancel()
        redrawTimer = nil
        waitTimer?.cancel()
        waitTimer = nil
        awaited = nil
        sync()
    }

    /// A pan still waits for its own view: this phone transmits, or the
    /// recorder shows the past.
    var owesView: Bool { !loans.isEmpty }

    // MARK: What the view draws

    private var band: BandModel { station.pan.band }

    /// The band as it is now, centered on the slice in view.
    var picture: DrivingBandPicture {
        DrivingBandPicture.make(state: band.state, centerHz: station.inView?.slice.frequencyHz ?? band.centerHz,
                                spanHz: Self.spanHz, columns: columns, rows: rows,
                                palette: DsrPastPicture.table(settings: band.drawnSettings, catalog: band.catalog))
    }

    /// The spectrum's scale, in dBm: the pan's own.
    var scaleRange: ClosedRange<Double> { band.drawnSettings.scaleRange }

    /// Why there is no picture, in place of it; nil while frames come.
    var emptyText: String? {
        if band.paused {
            return Self.pausedText
        }
        guard waitedOut, awaited === band, band.state.committedSerial == framesSeen else {
            return nil
        }
        return Self.noPictureText
    }

    /// The view's size in picture columns and rows.
    func resize(columns: Int, rows: Int) {
        guard columns > 0, rows > 0, columns != self.columns || rows != self.rows else {
            return
        }
        objectWillChange.send()
        self.columns = columns
        self.rows = rows
    }

    // MARK: Borrowing the pan's view

    /// Asks for the view the page needs now, and gives back each one it no
    /// longer does. Doing it again changes nothing.
    private func sync() {
        let target = shown && station.inView != nil ? station.pan : nil
        giveBack(keeping: target?.band)
        if let target, let entry = station.inView, !isBusy(target.band) {
            let band = target.band
            let key = ObjectIdentifier(band)
            if loans[key] == nil {
                let had = band.view
                loans[key] = Loan(pan: target, earlier: had.spanHz > 0 ? had : nil)
            }
            // Within what the slice's receiver can show, as the band's own asks are.
            let limits = band.spanLimits(sampleRateHz: entry.sampleRateHz)
            let span = min(max(Self.spanHz, limits.lowerBound), limits.upperBound)
            band.requestView(TuneGestures.View(centerHz: entry.slice.frequencyHz, spanHz: span))
        }
        if shown, awaited !== band {
            awaitFrames()
        }
        watchBands()
        if !shown, loans.isEmpty {
            viewsReturned?()
        }
    }

    /// Gives back every borrowed view but `kept`'s; a band that is keyed or
    /// showing the past keeps its loan until that ends.
    private func giveBack(keeping kept: BandModel?) {
        for (key, loan) in loans where loan.pan.band !== kept {
            guard main.panStack.band(for: loan.pan.pan).band === loan.pan.band else {
                // The pan closed.
                loans[key] = nil
                continue
            }
            guard !isBusy(loan.pan.band) else {
                continue
            }
            loans[key] = nil
            if let view = Self.returned(loan) {
                loan.pan.band.requestView(view)
            }
        }
    }

    private var main: MainScreenModel { station.main }

    /// The view the pan goes back to: the one it had while its slice is
    /// still in it, else the slice in the middle at that width (or at the
    /// width the band would open at when it had no view yet).
    private static func returned(_ loan: Loan) -> TuneGestures.View? {
        let slice = loan.pan.slices.active
        if let earlier = loan.earlier {
            guard let hz = slice?.slice.frequencyHz, abs(hz - earlier.centerHz) > earlier.spanHz / 2 else {
                return earlier
            }
            return TuneGestures.View(centerHz: hz, spanHz: earlier.spanHz)
        }
        guard let slice, let span = loan.pan.band.settings.rxViewSpanHz ?? slice.sampleRateHz else {
            return nil
        }
        return TuneGestures.View(centerHz: slice.slice.frequencyHz, spanHz: span)
    }

    /// The band's view is not the page's to move: this phone transmits, the
    /// band shows its transmit display, or the recorder shows the past.
    private func isBusy(_ band: BandModel) -> Bool {
        band.keyed || band.transmitOverlay || band.viewHeld()
    }

    // MARK: Following the band

    /// Follows the band shown and every band still owed its view. A band
    /// sends ``BandModel/draws`` after each change, a frame or a key alike.
    private func watchBands() {
        var bands = loans.values.map(\.pan.band)
        if shown {
            bands.append(band)
        }
        let keys = Set(bands.map { ObjectIdentifier($0) })
        bandWatches = bandWatches.filter { keys.contains($0.key) }
        for band in bands where bandWatches[ObjectIdentifier(band)] == nil {
            bandWatches[ObjectIdentifier(band)] = band.draws.sink { [weak self, weak band] in
                guard let self else { return }
                if self.shown, band === self.band {
                    self.noteFrame()
                    self.queueRedraw()
                }
                self.queueSync()
            }
        }
    }

    private func queueSync() {
        guard !syncQueued else {
            return
        }
        syncQueued = true
        Task { @MainActor [weak self] in
            self?.syncQueued = false
            self?.sync()
        }
    }

    /// The next picture, no sooner than ``redrawMs`` after the last.
    private func queueRedraw() {
        guard redrawTimer == nil else {
            return
        }
        let since = lastRedrawMs.map { clock.nowMilliseconds - $0 } ?? Self.redrawMs
        let wait = min(max(Self.redrawMs - since, 0), Self.redrawMs)
        redrawTimer = clock.schedule(after: .milliseconds(wait)) { [weak self] in
            await self?.redraw()
        }
    }

    private func redraw() {
        redrawTimer = nil
        guard shown else {
            return
        }
        lastRedrawMs = clock.nowMilliseconds
        objectWillChange.send()
    }

    /// Starts to watch the band shown for frames that do not come.
    private func awaitFrames() {
        awaited = band
        framesSeen = band.state.committedSerial
        waitedOut = false
        restartWait()
    }

    private func restartWait() {
        lastFrameMs = clock.nowMilliseconds
        scheduleWait(after: Self.frameWait)
    }

    private func scheduleWait(after wait: Duration) {
        waitTimer?.cancel()
        waitTimer = clock.schedule(after: wait) { [weak self] in
            await self?.waitEnded()
        }
    }

    /// The band shown changed: a frame, when its count moved. The wait
    /// begins again once the band is no longer resting.
    private func noteFrame() {
        let rests = band.paused || band.keyed
        if rests || resting {
            lastFrameMs = clock.nowMilliseconds
        }
        resting = rests
        guard awaited === band, band.state.committedSerial != framesSeen else {
            return
        }
        framesSeen = band.state.committedSerial
        if waitedOut {
            // The redraw that follows takes the words away.
            waitedOut = false
            restartWait()
        } else {
            lastFrameMs = clock.nowMilliseconds
        }
    }

    private func waitEnded() {
        guard shown else {
            return
        }
        if band.paused || band.keyed {
            // No frame is due.
            resting = true
            restartWait()
            return
        }
        let left = Self.frameWait - .milliseconds(clock.nowMilliseconds - lastFrameMs)
        guard left <= .zero else {
            scheduleWait(after: left)
            return
        }
        objectWillChange.send()
        waitedOut = true
    }
}

/// One picture of the small band: the spectrum's level in each column and
/// the waterfall's colors. Each sample stands where its own frequency falls
/// in the picture, by the coverage its frame or line came with, so a picture
/// of a slice that has just tuned is centered before the Core's new view comes.
struct DrivingBandPicture: Equatable, Sendable {
    let columns: Int
    let rows: Int
    /// dBm for each column, nil where the frame does not reach.
    let trace: [Float?]
    /// RGBA, `columns * rows * 4` bytes, the newest row first.
    let pixels: [UInt8]

    /// `palette` is 256 RGBA colors, as ``NereusBand/BandPalette`` makes
    /// them. A column shows the strongest of the samples in it.
    static func make(state: BandState, centerHz: Double, spanHz: Double, columns: Int, rows: Int,
                     palette: [UInt8]) -> DrivingBandPicture {
        let columns = max(columns, 0)
        let rows = max(rows, 0)
        let colours = palette.count == BandPalette.entries * 4 ? palette : BandPalette.table(for: nil)
        let view = BandCoverage(centerHz: centerHz, spanHz: spanHz)

        var trace = [Float?](repeating: nil, count: columns)
        if let frame = state.frame, let coverage = state.frameCoverage {
            let samples = Self.samples(of: frame.traceDbm.count, covering: coverage, in: view, columns: columns)
            for column in 0..<columns {
                trace[column] = frame.traceDbm[samples[column]].filter(\.isFinite).max()
            }
        }

        let dark = darkest(colours)
        var pixels = [UInt8]()
        pixels.reserveCapacity(columns * rows * 4)
        for _ in 0..<(columns * rows) {
            pixels.append(contentsOf: colours[dark..<(dark + 4)])
        }
        let history = state.history
        var mapped: (coverage: BandCoverage, samples: [Range<Int>])?
        for row in 0..<min(rows, history.count) {
            guard let line = history.line(age: row),
                  let coverage = history.coverage(storageRow: history.storageRow(age: row)) else {
                continue
            }
            let samples: [Range<Int>]
            if let mapped, mapped.coverage == coverage {
                samples = mapped.samples
            } else {
                samples = Self.samples(of: line.count, covering: coverage, in: view, columns: columns)
                mapped = (coverage, samples)
            }
            for column in 0..<columns where !samples[column].isEmpty {
                var strongest: UInt8 = 0
                for index in samples[column] {
                    strongest = max(strongest, line[line.startIndex + index])
                }
                let from = Int(strongest) * 4
                let to = (row * columns + column) * 4
                for channel in 0..<4 {
                    pixels[to + channel] = colours[from + channel]
                }
            }
        }
        return DrivingBandPicture(columns: columns, rows: rows, trace: trace, pixels: pixels)
    }

    /// For each column of `view`, which of `count` samples over `coverage`
    /// fall in it, in part or whole; empty where the coverage does not reach.
    private static func samples(of count: Int, covering coverage: BandCoverage, in view: BandCoverage,
                                columns: Int) -> [Range<Int>] {
        let none = [Range<Int>](repeating: 0..<0, count: columns)
        guard count > 0, columns > 0, coverage.spanHz > 0, view.spanHz > 0,
              coverage.lowHz.isFinite, coverage.spanHz.isFinite, view.lowHz.isFinite, view.spanHz.isFinite else {
            return none
        }
        func place(_ column: Int) -> Double {
            let hz = view.lowHz + Double(column) / Double(columns) * view.spanHz
            return min(max((hz - coverage.lowHz) / coverage.spanHz * Double(count), 0), Double(count))
        }
        return (0..<columns).map { column in
            let low = place(column)
            let high = place(column + 1)
            return low < high ? Int(low.rounded(.down))..<Int(high.rounded(.up)) : 0..<0
        }
    }

    /// Where the palette's darkest color begins, the first of equals.
    private static func darkest(_ colours: [UInt8]) -> Int {
        func light(_ entry: Int) -> Int {
            Int(colours[entry * 4]) * 299 + Int(colours[entry * 4 + 1]) * 587 + Int(colours[entry * 4 + 2]) * 114
        }
        return ((0..<BandPalette.entries).min { light($0) < light($1) } ?? 0) * 4
    }
}
