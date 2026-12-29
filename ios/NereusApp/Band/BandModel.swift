// NereusSDR for iOS: one pan's band as the screens see it: the Core's display events in, what to draw out
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// 2026-10-28: J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex:
//   carry the accepted waterfall frame divider for capture-row continuity.
// 2026-11-03: J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code:
//   panLevel, the level Roundtable's frequency view shows as Your pan (overlay design D23).
// 2026-11-17: J.J. Boyd (KG4VCF), AI-assisted via Claude Code:
//   liveSpectrumHidden, so the recorder's past spectrum replaces the live one.
// 2026-11-17: J.J. Boyd (KG4VCF), AI-assisted via Claude Code:
//   pastTrace, the recorder's past spectrum drawn as the live trace is, and
//   continuousLookBackSeconds, the band's own reach back to its newest gap (PR 808).
// 2026-11-17: J.J. Boyd (KG4VCF), AI-assisted via Claude Code:
//   viewHeld, the band's view holds where it was while the recorder shows
//   the past, so a rewind's retune never moves the scale (PR 808 part 2).
// 2026-11-19: J.J. Boyd (KG4VCF), AI-assisted via Claude Code:
//   heldLiveTrace, the last live trace held while the past's first spectrum
//   is on its way, so the spectrum is never empty on entering the past.

import Combine
import Foundation
import CoreGraphics
import NereusBand
import NereusMedia
import NereusModels
import QuartzCore

/// What drives a band's waterfall lines in on the row clock: the band's
/// view, which reads the clock on every frame of the screen while lines flow
/// (``BandModel/advanceLines(at:frameSeconds:)``).
@MainActor
protocol BandLineDriver: AnyObject {
    /// The view is on screen and its display link can put lines in.
    var drivesLines: Bool { get }
}

/// One pan's band (R-IOS-11): it takes the Core's display events for the
/// pan's endpoint and holds what ``BandView`` draws: the latest frame and
/// its extras, the waterfall, the context's centre and span, the pan's
/// display settings and the Core's catalogue. It also reports the width
/// the band asks the Core for, its width in pixels.
@MainActor
final class BandModel: ObservableObject {
    var binDiagnostic: (DisplayBinDiagnostic) -> Void = DisplayBinDiagnostic.log
    private var lastBinGrant: DisplayBinDiagnostic?

    /// The endpoint this band draws.
    var endpointId: UInt32? {
        didSet {
            if endpointId != oldValue {
                if oldValue != nil { freezeWaterfall() }
                flushLines()
                lastBinGrant = nil
                gridTracker.retireClarityFloor()
                state.forgetWaterfallLevels()
                state.discardPending()
                contextRevisions.removeAll()
                contextOrder.removeAll()
                retiredFrameSerial = state.committedSerial
                applyToState()
            }
        }
    }
    /// The accepted context revision for each frame generation on this endpoint.
    private var contextRevisions: [UInt32: UInt32] = [:]
    private var contextOrder: [UInt32] = []
    /// The visible waterfall may remain after a connection ends. A frame
    /// committed no later than this serial belongs to the former media.
    private var retiredFrameSerial: UInt64 = 0
    /// Matches BandState's eight remembered frame contexts.
    private static let rememberedContexts = 8
    /// The revision that produced the latest committed frame, nil when
    /// that frame belongs to an old endpoint or an ended media session.
    var frameRevision: UInt32? {
        guard state.committedSerial > retiredFrameSerial,
              let frame = state.frame, frame.endpointId == endpointId else {
            return nil
        }
        return contextRevisions[frame.contextGeneration]
    }
    @Published var settings: BandDisplaySettings {
        didSet {
            state.expectsExtras = (settings.extrasRequest(gates: gates)?.sections ?? 0) != 0
            if settings.waterfallLevelMode != oldValue.waterfallLevelMode
                || settings.scaleBand != oldValue.scaleBand {
                gridTracker.retireClarityFloor()
                state.forgetWaterfallLevels()
            }
            if settings.gridFollowsNoiseFloor != oldValue.gridFollowsNoiseFloor
                || settings.scaleBand != oldValue.scaleBand || settings.scaleTopDbm != oldValue.scaleTopDbm
                || settings.scaleBottomDbm != oldValue.scaleBottomDbm {
                // A new band or a scale set by hand: the tracking starts again from it.
                gridTracker.reset()
            }
            if settings.displayDuplex != oldValue.displayDuplex {
                duplexChanged()
            }
            if settings.spectrumView != oldValue.spectrumView {
                // 3D chosen or given up: measured afresh, its notice shown again.
                stackChanged()
            }
            applyToState()
            if settings != oldValue {
                // A real change asks for its own draw; the band's view no
                // longer draws on every update of the screen (``BandView``).
                redraw()
            }
        }
    }

    // MARK: The scale the Core keeps for each band

    /// The Core's dB Max and dB Min for the band shown on the pan
    /// (`DisplayGridMax_<band>` / `DisplayGridMin_<band>`), set by
    /// ``CoreBandScale`` on a Core that shares the scale; nil otherwise, when
    /// the pan's own Top and Bottom are drawn. It is never saved.
    @Published var sharedScale: BandDisplaySettings.BandScale? {
        didSet {
            guard sharedScale != oldValue else { return }
            // A scale set elsewhere: the tracking starts again from it.
            gridTracker.reset()
            applyToState()
            changed()
        }
    }

    /// ``settings`` with the Core's scale for the band in place of the
    /// pan's own Top and Bottom when the Core shares it. For drawing only;
    /// never kept.
    var scaledSettings: BandDisplaySettings {
        guard let shared = sharedScale else {
            return settings
        }
        var scaled = settings
        scaled.scaleTopDbm = shared.topDbm
        scaled.scaleBottomDbm = shared.bottomDbm
        return scaled
    }

    // MARK: The split while another slice's band shows

    /// While the band shows another slice's band upright, the least share of
    /// the band the spectrum takes, so the flag under Back to your band ends
    /// above the frequency scale (JJ, 2026-09-30; ``JumpBar/spectrumFloor(flagFoot:bandHeight:savedShare:)``);
    /// nil otherwise. It is never saved: ``settings`` keep the pan's own
    /// split, which comes back as soon as the floor is cleared. A drag on
    /// the split still moves and saves it as usual; this floor only holds
    /// the jumped view's spectrum down.
    @Published private(set) var jumpedShareFloor: CGFloat? {
        didSet {
            if jumpedShareFloor != oldValue {
                changed()
            }
        }
    }

    /// Sets or clears (nil) the jumped view's floor under the split.
    func setJumpedShareFloor(_ floor: CGFloat?) {
        let kept = floor.flatMap { $0.isFinite && $0 > 0 ? $0 : nil }
        if kept != jumpedShareFloor {
            jumpedShareFloor = kept
        }
    }

    /// The spectrum's share as shown: the pan's own, or the jumped view's
    /// floor when that is lower down.
    var shownSpectrumShare: CGFloat {
        Self.raised(settings, floor: jumpedShareFloor).spectrumShare
    }

    /// The pan's settings as the band is laid out now: ``settings`` with the
    /// split held at the jumped view's floor. For drawing and placing only;
    /// never kept.
    var shownSettings: BandDisplaySettings {
        Self.raised(scaledSettings, floor: jumpedShareFloor)
    }

    /// `settings` with the split at least at `floor`, within the split's limits.
    static func raised(_ settings: BandDisplaySettings, floor: CGFloat?) -> BandDisplaySettings {
        guard let floor, floor > settings.spectrumShare else {
            return settings
        }
        var raised = settings
        raised.currentSpectrumSharePercent = min(Double(floor) * 100, BandDisplaySettings.spectrumShareRange.upperBound)
        return raised
    }

    // MARK: The 3D view (Display V12's 3D View page)

    /// The Core offers the 3D view: its Setup description reaches version
    /// 12 and its media control carries the 3D choice's gate
    /// (`remoteMediaVersion` 1). An older Core greys the choice with
    /// ``StackedTraceHold/coreOlderText``.
    @Published var stackOffered = false {
        didSet {
            if stackOffered != oldValue {
                stackChanged()
            }
        }
    }
    /// The phone's circumstances the 3D view follows (JJ's board,
    /// recommendations 4 and 5): Low Power Mode, a hot phone (the session's
    /// heat rule), and a band saving data (Saver, or cellular without Full).
    struct StackConditions: Equatable {
        var lowPower = false
        var hot = false
        var savesData = false
    }
    @Published var stackConditions = StackConditions() {
        didSet {
            if stackConditions != oldValue {
                if stackConditions.lowPower != oldValue.lowPower || stackConditions.hot != oldValue.hot {
                    stackNoticeDismissed = false
                }
                applyToState()
                changed()
            }
        }
    }
    /// Keeps the stack within what this phone can draw (recommendation 3).
    private(set) var pacer = StackedTracePacer() {
        didSet {
            if pacer.stage != stackStage {
                stackStage = pacer.stage
            }
        }
    }
    /// The pacer's stage, published when it changes.
    @Published private(set) var stackStage: StackedTracePacer.Stage = .full
    /// The band's notice for why it shows 2D has been put away with OK.
    @Published private(set) var stackNoticeDismissed = false
    /// The Core's last display noise floor for this band, with the pan's
    /// NF shift taken off, the floor the 3D surface stands on.
    private(set) var stackFloorDbm: Double?
    /// What the Core's latest context's wide row covers, in the pan's widths.
    private(set) var wideSpanFactorNow = 1.0
    /// The frames a second the Core's latest context sends.
    private(set) var contextFps = 0
    /// The frames to a waterfall line in the Core's latest context.
    private(set) var contextFramesPerLine = 0
    /// The display frames received, for drawing every second one at half rate.
    private var stackFrameCount: UInt64 = 0

    /// Why this pan shows 2D while 3D is its choice; nil while it draws 3D
    /// or has 2D chosen.
    var stackHold: StackedTraceHold? {
        StackedTraceHold.reason(chosen: settings.spectrumView == .stacked, offered: stackOffered,
                                lowPower: stackConditions.lowPower, hot: stackConditions.hot, stage: pacer.stage)
    }

    /// The band draws the 3D view now.
    var drawsStack: Bool { settings.spectrumView == .stacked && stackHold == nil }

    /// The notice the band shows over the waterfall while it holds 3D back
    /// for a reason of this phone's (not the Core's: the sheet says that).
    var stackNotice: StackedTraceHold? {
        guard let hold = stackHold, hold != .coreOlder, !stackNoticeDismissed else {
            return nil
        }
        return hold
    }

    /// The 3D view is held still while this phone transmits (Stop on TX):
    /// the band says so.
    var stackPausedWhileTransmitting: Bool { drawsStack && state.waterfallHeld }

    /// The least time between two 3D draws: no faster than the frames the
    /// Core sends this band, never over 60 a second, half as often at half rate.
    var stackDrawInterval: Double { pacer.leastInterval(askedFps: Double(contextFps)) }

    /// One 3D frame drawn, taking `seconds` from the start of its drawing
    /// to the graphics finishing it.
    func noteStackFrame(drawSeconds seconds: Double) {
        guard drawsStack else {
            return
        }
        if pacer.noteFrame(drawSeconds: seconds, at: clock()) {
            if pacer.stage == .fellBack {
                stackNoticeDismissed = false
            }
            applyToState()
            changed()
        }
    }

    /// Try 3D again: every frame, measured afresh.
    func tryStackAgain() {
        pacer.tryAgain()
        stackNoticeDismissed = false
        applyToState()
        changed()
    }

    /// OK on the band's notice: it goes; 2D stays until the reason passes.
    func dismissStackNotice() {
        stackNoticeDismissed = true
        changed()
    }

    private func stackChanged() {
        pacer.tryAgain()
        stackNoticeDismissed = false
        applyToState()
        changed()
    }

    /// How far the stack has glided toward the next line: the time since
    /// the newest row over the line period, 0 while held still.
    /// While the lines go in by the row clock, the glide is the clock's
    /// (``BandState/pacedStackGlide``), not the time since the newest row.
    func stackGlide(at now: Double) -> Double {
        guard !state.waterfallHeld, let newest = state.stack.newestTime else {
            return 0
        }
        if let paced = state.pacedStackGlide {
            return paced
        }
        return StackedTrace.glide(since: now - newest, rowPeriod: secondsPerLine,
                                  divider: state.effectiveStackRowDivider)
    }

    // MARK: The row clock (the desktop's remote pans' steady rows)

    /// The band's view while it can put lines in by the row clock; nil
    /// while no view drives the band (lines then go in as they come).
    weak var lineDriver: BandLineDriver? {
        didSet { notePacing() }
    }
    /// Now on the steady clock the display link keeps, in seconds; the
    /// tests set their own.
    var lineClock: () -> Double = { CACurrentMediaTime() }
    #if DEBUG
    /// The phone's timing trace of each line, when asked for
    /// (``WaterfallLineTrace``); nil otherwise.
    let lineTrace = WaterfallLineTrace.fromEnvironment()
    #endif

    /// Lines wait for the row clock now.
    var pacingLines: Bool { state.pacingLines }

    /// Lines are flowing: some wait, or the last is still gliding in.
    var linesFlowing: Bool {
        state.pacingLines && (state.linesWaiting > 0 || (state.rowClock.anchored && !state.rowClock.starved))
    }

    /// The driver's state changed: lines go in by the clock only while a
    /// view on screen drives them.
    func notePacing() {
        let paces = lineDriver?.drivesLines ?? false
        guard paces != state.pacesLines else {
            return
        }
        if !paces {
            flushLines()
        }
        state.pacesLines = paces
    }

    /// The row clock read on the screen frame at `now` (steady seconds) of
    /// `frameSeconds` length: the lines it says go in. Returns how many.
    @discardableResult
    func advanceLines(at now: Double, frameSeconds: Double) -> Int {
        notePacing()
        let lines = state.history.linesAppended
        let put = state.advanceLines(at: now, frameSeconds: frameSeconds)
        if put > 0 {
            keepLookingBack(since: lines)
            moveMarks()
            redraw()
        }
        noteTrace()
        return put
    }

    /// Every line waiting for the clock goes in now, as each would have
    /// gone in when it came: before a key edge, a hold, a new endpoint or
    /// a mark, so they all keep their place.
    private func flushLines() {
        guard state.linesWaiting > 0 else {
            return
        }
        let lines = state.history.linesAppended
        state.flushLines(at: lineClock())
        keepLookingBack(since: lines)
        moveMarks()
        noteTrace()
        redraw()
    }

    /// Hands the lines put in to the timing trace, when it runs.
    private func noteTrace() {
        #if DEBUG
        if let lineTrace {
            lineTrace.note(state.takePutLines(), clock: state.rowClock, lock: state.frameLock,
                           waiting: state.linesWaiting)
        }
        #endif
    }

    /// The grid's minimum following the noise floor (``GridFloorTracker``):
    /// what it sets is drawn, never kept.
    private(set) var gridTracker = GridFloorTracker()

    /// Runs the tracking rule now; a change is drawn.
    private func trackGrid() {
        if gridTracker.run(scaledSettings, transmitting: transmitOverlay, at: clock()) {
            changed()
        }
    }

    /// Keeps the pan's settings on this phone when the band changes them
    /// itself (a keyed zoom remembered); the main screen points it at the
    /// settings store.
    var keepSettings: (BandDisplaySettings) -> Void = { _ in }

    // MARK: The transmit display (Task 54f, desktop PR #317)

    /// The Core's transmitter as it touches this band: keyed on one of its
    /// slices, the carrier, and the high-SWR state.
    @Published var transmit = TransmitDisplay() {
        didSet {
            if transmit != oldValue {
                transmitChanged(from: oldValue)
            }
        }
    }
    /// The Core's latest context for this band is its transmit display
    /// (`transmit` true).
    @Published private(set) var showsTransmit = false
    /// The transmit display's view is set by another device watching it
    /// (the context's `limit` is `shared`).
    @Published private(set) var transmitViewShared = false
    /// The receive view to go back to at the unkey: the one asked for when
    /// the key came, or nil when none was.
    private var receiveView: TuneGestures.View?
    /// Contexts this band holds, by generation, that are the transmit display.
    private var transmitGenerations: Set<UInt32> = []
    /// This phone is transmitting: with Stop on TX the waterfall stands still.
    var keyed = false {
        didSet {
            if keyed != oldValue {
                // The 3D view's paused note reads it.
                objectWillChange.send()
                applyToState()
                redraw()
            }
        }
    }
    /// How many lines back the waterfall is looked at: 0 is live. While
    /// looking back the view stays on the same lines as new ones arrive.
    @Published private(set) var lookBackLines = 0
    /// The live spectrum is left out of the band (the recorder shows the
    /// past one in its place); read on each draw.
    var liveSpectrumHidden: () -> Bool = { false }
    /// While the live spectrum is left out: the recorder's past spectrum
    /// and the frequencies it spans, drawn in the live trace's place by the
    /// same path (its colour, fill and width); read on each draw.
    var pastTrace: () -> (trace: [Float], coverage: BandCoverage)? = { nil }
    /// The recorder shows the past on this band: the view holds where it
    /// was when the past began, and moves only when asked (a zoom, a pan,
    /// a band stack recall), never by the slice the rewind retunes; read on
    /// each draw (PR 808 part 2).
    var viewHeld: () -> Bool = { false }
    /// The view held while ``viewHeld``; nil live.
    private var heldView: TuneGestures.View?
    /// The last live trace when the live spectrum was left out, and the
    /// frequencies it spans: drawn until the recorder's first past spectrum
    /// comes, so entering the past never shows an empty spectrum (JJ's phone
    /// run, PR 808). Nil while the live one shows.
    private var heldLiveTrace: (trace: [Float], coverage: BandCoverage?)?
    /// Where the finger is on the band while it drags it, for the cursor
    /// frequency readout; nil when no finger is down.
    @Published var cursorHz: Double?
    /// The Core's waterfall levels to the nearest 5 dB: changes only when
    /// they move that far, so the band's subscription looks at its
    /// quantisation window again only then.
    @Published private(set) var coarseCoreLevels: [Double]?
    /// The Core's bin width in hertz, from its granted FFT size; nil
    /// while it has said none.
    @Published private(set) var binWidthHz: Double?
    /// The frames the Core sent in the last whole second, for the FPS readout.
    @Published private(set) var framesPerSecond: Double?
    private var frameCount = 0
    private var frameCountStart: Double?
    /// Now, in seconds since 1970; the tests set their own.
    var clock: () -> Double = { Date().timeIntervalSince1970 }
    @Published var catalog: StationCatalog? {
        didSet {
            if catalog != oldValue {
                // The band plan strip is drawn from it.
                redraw()
            }
        }
    }
    /// The Core's band plan by its `BandPlanName` setting, as this app
    /// last knew it (nil when the Core has none): the plan the strip shows
    /// when the catalogue marks none `active` (D79).
    @Published var stationPlanName: String? {
        didSet {
            if stationPlanName != oldValue {
                changed()
            }
        }
    }
    @Published var gates: MediaFeatureGates = .none {
        didSet {
            state.expectsExtras = (settings.extrasRequest(gates: gates)?.sections ?? 0) != 0
            if gates != oldValue {
                redraw()
            }
        }
    }
    /// The display is suspended for want of room: the frozen band shows paused.
    @Published var paused = false {
        didSet {
            if paused { freezeWaterfall() }
            else if !state.waterfallHeld { frozenWaterfallTop = nil }
            if paused != oldValue {
                redraw()
            }
        }
    }
    private var frozenWaterfallTop: Double?
    private var lastWaterfallTop: Double?
    /// The endpoint width to ask for: the view's width in pixels.
    @Published private(set) var requestedPixels = 1
    /// The endpoint context's centre and span: what the Core's frames cover.
    @Published private(set) var centerHz: Double = 0
    @Published private(set) var spanHz: Double = 0
    /// The widest span the Core's accepted context allows while it offers
    /// the extended view (``MediaControlEvent/DisplayContext/maxSpanHz``);
    /// nil when its latest context does not.
    @Published private(set) var extendedSpanCeilingHz: Double?
    /// The receiver the context reads: its centre and sample rate
    /// (`sourceCentreHz`, `sampleRateHz`); 0 before the first context.
    private(set) var sourceCentreHz: Double = 0
    private(set) var sourceRateHz: Double = 0

    /// The slices' markers, drawn over the band (D10); see ``SliceMarkers``.
    @Published var markers: [SliceMarkers.Marker] = [] {
        didSet {
            if markers != oldValue {
                changed()
            }
        }
    }
    /// The centre and span a zoom or a double tap asks for. Whoever sends
    /// the band's subscription asks the Core for it; the band shows it once
    /// the Core's context says so.
    @Published private(set) var requestedView: TuneGestures.View?

    /// A stretch the band was not sent (sound only while locked or in
    /// another app), marked across the waterfall where it fell (spec
    /// section 5.5 item 12): its words, and how many lines have come since.
    struct AwayMark: Equatable {
        let text: String
        var linesSince: Int
        var pending = true
    }

    /// The marks still on the waterfall, kept apart from the band so that
    /// a mark moving down with each line redraws only the marks' layer.
    final class AwayMarks: ObservableObject {
        /// Newest first.
        @Published fileprivate(set) var marks: [AwayMark] = []
        /// What else places the marks (``AwayPlacement``), published when
        /// it moves while there are marks: the layer watches this and the
        /// marks, not the whole band.
        @Published fileprivate(set) var placement = AwayPlacement()
    }

    /// What places the marks on the band besides the marks themselves: the
    /// band's parts (``BandLayout``'s settings), the look back, the
    /// waterfall held still or let go, and the Update period the
    /// waterfall's time axis spaces its rows by. A new line moves the marks
    /// themselves, so the waterfall's top is not here.
    struct AwayPlacement: Equatable {
        var hasGeometry = false
        var bandPlanSize: BandPlanSize = .small
        var spectrumShare: CGFloat = 0
        var showsDbmScale = true
        var lookBackLines = 0
        var frozen = false
        var waterfallPeriodMs = 0
    }

    /// Brings ``AwayMarks/placement`` up to date while there are marks.
    private func noteAwayPlacement() {
        guard !away.marks.isEmpty else {
            return
        }
        // As ``pointGeometry(size:)`` and ``awayMarkY(_:scale:)`` read them.
        let laid = Self.raised(drawnSettings, floor: jumpedShareFloor)
        let view = view
        let next = AwayPlacement(hasGeometry: spanHz > 0 && view.spanHz > 0, bandPlanSize: laid.bandPlanSize,
                                 spectrumShare: laid.spectrumShare, showsDbmScale: laid.showDbmScale,
                                 lookBackLines: lookBackLines, frozen: frozenWaterfallTop != nil,
                                 waterfallPeriodMs: settings.waterfallPeriodMs)
        if next != away.placement {
            away.placement = next
        }
    }
    let away = AwayMarks()
    /// The marks still on the waterfall, newest first.
    var awayMarks: [AwayMark] { away.marks }
    /// The waterfall's line count when the marks were last moved.
    private var markedLines: UInt64 = 0

    private(set) var state = BandState(waterfallLines: 1)
    /// The waterfall's rows on screen at the last draw.
    private(set) var visibleLines = 1
    /// Counts changes worth a new draw. Not published: a display frame
    /// redraws the band's Metal view (``draws``) and nothing else, so the
    /// flags, spots and readouts over the band are not built again thirty
    /// times a second. A change those show goes through ``changed()``.
    private(set) var revision: UInt64 = 0
    /// Sends each change worth a new draw of the band's Metal view.
    let draws = PassthroughSubject<Void, Never>()

    /// The numbers the Display page shows live (the effective waterfall
    /// levels and the scale), to the tenth of a dB it prints: published
    /// apart from the band, and only when one of them moves.
    final class EffectiveReadouts: ObservableObject {
        @Published fileprivate(set) var shown: [Double?] = []
    }
    let effectiveReadouts = EffectiveReadouts()
    #if DEBUG
    /// Screenshot evidence only: one drawable generation of one view.
    struct DrawKey: Hashable {
        let viewID: UUID
        let generation: UUID
        let width: Int
        let height: Int
    }

    private var currentDrawByView: [UUID: DrawKey] = [:]
    private(set) var presentedDraws: [DrawKey: UInt64] = [:]

    func drawingStarted(_ key: DrawKey) {
        if let previous = currentDrawByView[key.viewID], previous != key {
            presentedDraws.removeValue(forKey: previous)
        }
        currentDrawByView[key.viewID] = key
    }

    func stoppedDrawing(in viewID: UUID) {
        if let previous = currentDrawByView.removeValue(forKey: viewID) {
            presentedDraws.removeValue(forKey: previous)
        }
    }

    /// A late completion from a retired view or drawable size is ignored.
    func notePresented(_ key: DrawKey, revision: UInt64) {
        guard currentDrawByView[key.viewID] == key else { return }
        presentedDraws[key] = max(presentedDraws[key] ?? 0, revision)
    }

    /// What the band's view cost the main thread, summed since the view
    /// was made, in seconds: for the tests that time a drag while the band
    /// draws.
    struct DrawCost: Equatable {
        /// Display link frames, and their whole time on the main thread.
        var linkFrames = 0
        var linkSeconds = 0.0
        /// The row clock's work on those frames: the lines it put in.
        var advanceSeconds = 0.0
        /// Draws, and how many the display link made.
        var draws = 0
        var linkDraws = 0
        /// The display link's draws' time, inside ``linkSeconds``.
        var linkDrawSeconds = 0.0
        /// Draws left for a later frame because no drawable was free.
        var skipped = 0
        /// Waiting for the view's drawable.
        var drawableWaitSeconds = 0.0
        /// Preparing the band's state for a draw, and building its overlays.
        var prepareSeconds = 0.0
        var overlaysSeconds = 0.0
        /// The renderer waiting for a frame in flight, and encoding.
        var frameWaitSeconds = 0.0
        var encodeSeconds = 0.0
        /// Every draw's whole time on the main thread.
        var drawSeconds = 0.0
    }

    var drawCost = DrawCost()
    #endif

    init(settings: BandDisplaySettings = .desktopDefaults) {
        self.settings = settings
        applyToState()
        #if DEBUG
        state.tracesLines = lineTrace != nil
        #endif
    }

    /// Effective RX/TX drawing numbers in this current endpoint's context.
    /// Pending Clarity is explicitly unavailable despite its painted fallback.
    var effectiveWaterfallLevels: WaterfallHistory.Levels? {
        if transmitOverlay {
            return WaterfallHistory.Levels(lowDbm: Float(settings.txWaterfallLowDbm),
                highDbm: Float(max(settings.txWaterfallHighDbm, settings.txWaterfallLowDbm + 1)))
        }
        let drawn = drawnSettings
        if drawn.waterfallLevelMode == .clarity && gridTracker.clarityFloorDbm == nil { return nil }
        let base = drawn.waterfallLevelMode == .manual || drawn.waterfallLevelMode == .scale
            ? drawn.phoneLevels : (state.history.heldLevels ?? drawn.manualLevels)
        var adjustment = drawn.waterfallAdjustment
        adjustment.clarityFloorDbm = gridTracker.clarityFloorDbm.map(Float.init)
        return base.adjusted(by: adjustment)
    }

    /// The settings the band's state follows between frames.
    private func applyToState() {
        if keyed && settings.waterfallStopOnTx && !state.waterfallHeld {
            freezeWaterfall()
            // The lines from before the hold go in before it.
            flushLines()
        }
        let drawn = drawnSettings
        state.levelAdjustment = transmitOverlay ? .none : drawn.waterfallAdjustment
        state.levelAdjustment.clarityFloorDbm = gridTracker.clarityFloorDbm.map(Float.init)
        // Manual/Scale and TX use local values, never a stale prior Core pair.
        state.phoneSetsLevels = drawn.waterfallLevelMode == .scale
            || drawn.waterfallLevelMode == .manual || transmitOverlay
        let held = keyed && settings.waterfallStopOnTx
        if state.waterfallHeld && !held && !paused { frozenWaterfallTop = nil }
        state.waterfallHeld = held
        state.peakHoldDelayMs = settings.peakHold ? settings.peakHoldDelayMs : nil
        // The rows are kept while 3D is chosen on a Core that offers it.
        state.waterfallBlanking = settings.waterfallBlanking
        state.waterfallBlankingThresholdDb = settings.waterfallBlankingThresholdDb
        state.transmittingWaterfall = transmitOverlay
        state.stackRowDivider = settings.threeDSpeed
        state.stacksRows = settings.spectrumView == .stacked && stackOffered
    }

    /// Marks an explicit missing stretch. The notice waits for the first
    /// resumed waterfall observation, then follows its capture coordinate.
    func markAway(_ text: String) {
        // A frame still waiting for extras belongs before the interruption.
        let lines = state.history.linesAppended
        state.commit(manualLevels: drawnSettings.phoneLevels, at: lineClock())
        keepLookingBack(since: lines)
        moveMarks()
        flushLines()
        state.noteInterruption()
        markedLines = state.history.linesAppended
        away.marks.insert(AwayMark(text: text, linesSince: 0), at: 0)
        changed()
    }

    /// Moves the marks down by the lines added since they last moved, and
    /// drops those gone past the waterfall's oldest line. A history laid
    /// out again (a new width) keeps its lines, so it moves nothing.
    private func moveMarks() {
        let lines = state.history.linesAppended
        defer { markedLines = lines }
        guard !awayMarks.isEmpty else { return }
        let added = lines >= markedLines ? lines - markedLines : 0
        var moved = away.marks
        moved.removeAll { mark in
            if mark.pending {
                guard added > 0 else { return false }
                // The first resumed row must still exist. Never reanchor a
                // notice to a different retained row after a large batch.
                return added > UInt64(state.history.count)
            }
            return mark.linesSince >= state.history.count
                || added >= UInt64(state.history.count - mark.linesSince)
        }
        for index in moved.indices {
            if moved[index].pending, added > 0 {
                moved[index].linesSince = Int(added - 1)
                moved[index].pending = false
            } else if !moved[index].pending {
                moved[index].linesSince += Int(added)
            }
        }
        if moved != away.marks { away.marks = moved }

    }

    /// Shared by the real strip and its model checks. Pending notices stay
    /// at the held picture's top until an actual waterfall row binds them.
    func awayMarkY(_ mark: AwayMark, scale: CGFloat) -> CGFloat {
        if mark.pending { return 0 }
        if let axis = waterfallTimeAxis,
           let y = axis.yPoints(age: mark.linesSince, history: state.history) {
            return CGFloat(y)
        }
        return CGFloat(mark.linesSince - lookBackLines) / max(scale, 1)
    }

    /// Looks back `lines` lines at the waterfall (0 goes back to live),
    /// within what it holds less one screen.
    func lookBack(lines: Int, visibleLines: Int) {
        let most: Int
        if state.history.hasPresentationTimeline,
           let oldest = state.history.presentationTime(age: state.history.count - 1),
           let newest = state.history.presentationTime(age: 0) {
            let axis = WaterfallTimeAxis(topTime: newest, periodMs: settings.waterfallPeriodMs)
            most = axis.nearestAge(at: min(newest, oldest + visibleWaterfallSeconds), history: state.history) ?? 0
        } else {
            most = max(0, state.history.count - visibleLines)
        }
        let next = min(max(0, lines), most)
        if next != lookBackLines {
            lookBackLines = next
            changed()
        }
    }

    /// Back to the live waterfall.
    func goLive() {
        lookBack(lines: 0, visibleLines: 0)
    }

    /// The seconds a line stands for: the Core's row period, or the pan's
    /// Update period before the Core has said (``StackedTrace/rowPeriodSeconds(fps:framesPerLine:fallbackMs:)``).
    var secondsPerLine: Double {
        StackedTrace.rowPeriodSeconds(fps: contextFps, framesPerLine: contextFramesPerLine,
                                      fallbackMs: settings.waterfallPeriodMs)
    }

    /// When the waterfall's top line arrived (the newest while live).
    var topLineTime: Double? {
        let age = waterfallTimeAxis.flatMap { $0.age(at: $0.topTime, history: state.history) } ?? lookBackLines
        return state.history.time(age: age)
    }

    /// Requested milliseconds per logical point, separately from the Core's actual RF row period.
    var waterfallTimeAxis: WaterfallTimeAxis? {
        let history = state.history
        guard history.hasPresentationTimeline else { return nil }
        let top: Double?
        if lookBackLines > 0 { top = history.presentationTime(age: lookBackLines) }
        else if let frozenWaterfallTop { top = frozenWaterfallTop }
        else {
            let phase = state.pacingLines && state.rowClock.anchored ? state.rowClock.progress : 1
            let proposed = WaterfallTimeAxis.liveTop(history: history, progress: phase)
            if let proposed {
                let next = max(lastWaterfallTop ?? proposed, proposed)
                lastWaterfallTop = next
                top = next
            } else { top = nil }
        }
        return top.map { WaterfallTimeAxis(topTime: $0, periodMs: settings.waterfallPeriodMs) }
    }

    private func freezeWaterfall() {
        if frozenWaterfallTop == nil { frozenWaterfallTop = waterfallTimeAxis?.topTime }
    }

    var lookBackElapsedSeconds: Double {
        guard state.history.hasPresentationTimeline, let newest = state.history.presentationTime(age: 0),
              let anchor = state.history.presentationTime(age: lookBackLines) else {
            return Double(lookBackLines) * secondsPerLine
        }
        return max(0, newest - anchor)
    }

    private var visibleWaterfallSeconds = 0.0
    var mostLookBackSeconds: Double {
        guard state.history.hasPresentationTimeline, let newest = state.history.presentationTime(age: 0),
              let oldest = state.history.presentationTime(age: state.history.count - 1) else {
            return Double(max(0, state.history.count - visibleLines)) * secondsPerLine
        }
        return max(0, newest - oldest - visibleWaterfallSeconds)
    }

    /// How far back the band's own waterfall runs whole: back to the
    /// newest stretch it was not sent (sound only while locked or in
    /// another app), where its rows jump by more than
    /// ``continuousGapSeconds``, or to the newest row drawn over other
    /// frequencies than the newest (the view moved since);
    /// ``mostLookBackSeconds`` when there is neither. The recorder draws
    /// the past from the Core past this (PR 808: the band's own picture
    /// left those stretches black, and a moved view's rows short of the
    /// pan's edge).
    var continuousLookBackSeconds: Double {
        let most = mostLookBackSeconds
        let history = state.history
        guard history.hasPresentationTimeline, let newest = history.presentationTime(age: 0) else {
            return most
        }
        let key = ContinuityKey(lines: history.linesAppended, count: history.count)
        if continuity?.key != key {
            let gap = max(Self.continuousGapSeconds, 4 * secondsPerLine)
            let newestCoverage = history.coverage(storageRow: history.storageRow(age: 0))
            var oldest = newest
            var age = 1
            while age < history.count, let time = history.presentationTime(age: age), oldest - time <= gap {
                if let newestCoverage, let coverage = history.coverage(storageRow: history.storageRow(age: age)),
                   coverage != newestCoverage {
                    break
                }
                oldest = time
                age += 1
            }
            continuity = (key, newest - oldest)
        }
        return min(most, max(0, (continuity?.span ?? 0) - visibleWaterfallSeconds))
    }

    /// Rows further apart than this mark a stretch the band was not sent.
    nonisolated static let continuousGapSeconds = 1.0

    private struct ContinuityKey: Equatable {
        let lines: UInt64
        let count: Int
    }

    /// The last ``continuousLookBackSeconds`` walk: for which rows, and the span it found.
    private var continuity: (key: ContinuityKey, span: Double)?

    /// The recorder's past spectrum changed: the band draws it.
    func pastTraceChanged() {
        redraw()
    }

    func lookBack(seconds: Double) {
        guard state.history.hasPresentationTimeline, let newest = state.history.presentationTime(age: 0) else {
            lookBack(lines: Int((seconds / secondsPerLine).rounded()), visibleLines: visibleLines)
            return
        }
        let target = newest - min(max(seconds, 0), mostLookBackSeconds)
        let axis = WaterfallTimeAxis(topTime: newest, periodMs: settings.waterfallPeriodMs)
        lookBack(lines: axis.nearestAge(at: target, history: state.history) ?? 0, visibleLines: visibleLines)
    }

    private func countFrame() {
        let now = clock()
        frameCount += 1
        guard let start = frameCountStart else {
            frameCountStart = now
            frameCount = 0
            return
        }
        if now - start >= 1 {
            framesPerSecond = Double(frameCount) / (now - start)
            frameCount = 0
            frameCountStart = now
        }
    }

    /// One of the Core's media control events; anything not for this band is ignored.
    func receive(_ event: MediaControlEvent) {
        switch event {
        case .context(let context) where context.endpointId == endpointId:
            if contextRevisions[context.contextGeneration] == nil {
                contextOrder.append(context.contextGeneration)
            }
            contextRevisions[context.contextGeneration] = context.revision
            while contextOrder.count > Self.rememberedContexts {
                contextRevisions[contextOrder.removeFirst()] = nil
            }
            noteTransmit(context)
            if context.centreHz != centerHz || context.spanHz != spanHz {
                centerHz = context.centreHz
                spanHz = context.spanHz
            }
            state.note(context: context.contextGeneration,
                       coverage: BandCoverage(centerHz: context.centreHz, spanHz: context.spanHz),
                       wide: BandCoverage(centerHz: context.wideCentreHz, spanHz: context.wideSpanHz))
            wideSpanFactorNow = context.spanHz > 0 ? max(1, context.wideSpanHz / context.spanHz) : 1
            contextFps = context.fps
            contextFramesPerLine = context.framesPerLine
            // The row clock runs at the Core's line period, and only once it has said.
            let linePeriod = context.fps > 0 && context.framesPerLine > 0
                ? Double(context.framesPerLine) / Double(context.fps) : 0
            if linePeriod == 0 {
                // The waiting lines go in here, where looking back follows
                // them, before the clock stops.
                flushLines()
            }
            state.linePeriodSeconds = linePeriod
            sourceCentreHz = context.sourceCentreHz
            sourceRateHz = context.sampleRateHz
            // The bin width the Core's engine runs at, when it says its FFT size.
            let bin = context.grant.flatMap { $0.grantedFftSize > 0 ? context.sampleRateHz / Double($0.grantedFftSize) : nil }
            if bin != binWidthHz {
                binWidthHz = bin
            }
            let record = DisplayBinDiagnostic(stage: .grant, fftSize: context.grant?.grantedFftSize,
                                              rateHz: context.sampleRateHz, revision: context.revision,
                                              widthHz: bin, limit: context.grant?.limit)
            if record != lastBinGrant {
                lastBinGrant = record
                binDiagnostic(record)
            }
            let ceiling = context.wideband?.available == true ? context.maxSpanHz : nil
            if ceiling != extendedSpanCeilingHz {
                extendedSpanCeilingHz = ceiling
            }
            changed()
        case .mediaState(.closed), .mediaState(.failed):
            freezeWaterfall()
            flushLines()
            state.discardPending()
            if binWidthHz != nil {
                binWidthHz = nil
            }
            if lastBinGrant != nil {
                lastBinGrant = nil
                binDiagnostic(.init(stage: .reset))
            }
            contextRevisions.removeAll()
            contextOrder.removeAll()
            retiredFrameSerial = state.committedSerial
            if extendedSpanCeilingHz != nil {
                extendedSpanCeilingHz = nil
            }
            transmitGenerations.removeAll()
            if showsTransmit || transmitViewShared {
                showsTransmit = false
                transmitViewShared = false
                applyToState()
            }
            // The band drawn as the media left it: the receive settings
            // back, the waterfall held where it stopped.
            redraw()
        case .displayFrame(let frame) where frame.endpointId == endpointId:
            guard !holdsReceiveFrame(frame) else {
                // The receiver hearing its own transmitter while the band
                // waits for the transmit display, or on a Core that sends
                // none: never drawn, so the band holds its last picture.
                return
            }
            if !paused && !state.waterfallHeld { frozenWaterfallTop = nil }
            notePacing()
            let lines = state.history.linesAppended
            state.receive(frame: frame, manualLevels: drawnSettings.phoneLevels, at: lineClock())
            keepLookingBack(since: lines)
            moveMarks()
            noteTrace()
            countFrame()
            trackGrid()
            noteEffectiveReadouts()
            stackFrameCount &+= 1
            if drawsStack, !pacer.draws(frame: stackFrameCount), state.linesWaiting == 0 {
                // Half rate: this frame is kept but not drawn. A line
                // waiting for the row clock still asks, since only that
                // wakes a resting display link: the link's cadence keeps
                // the half rate.
                return
            }
            redraw()
        case .noiseFloor(let floor) where floor.endpointId == endpointId:
            // The Core's full-source floor, Clarity's estimate, for the grid.
            guard floor.floorDbm.isFinite,
                  contextRevisions[floor.contextGeneration] == floor.revision else { return }
            gridTracker.noteClarityFloor(floor.floorDbm, at: clock())
            applyToState()
            trackGrid()
            noteEffectiveReadouts()
            redraw()
        case .displayExtras(let extras) where extras.endpointId == endpointId:
            if let floor = extras.noiseFloorDbm, floor.isFinite {
                // The 3D surface stands on the floor without the NF shift.
                stackFloorDbm = Double(floor) - settings.noiseFloorShiftDb
            }
            if let floor = extras.noiseFloorDbm {
                gridTracker.noteDisplayFloor(floor, fastAttack: extras.noiseFloorFastAttack)
                trackGrid()
            }
            let lines = state.history.linesAppended
            state.receive(extras: extras, manualLevels: drawnSettings.phoneLevels, at: lineClock())
            keepLookingBack(since: lines)
            moveMarks()
            noteTrace()
            if let levels = state.history.heldLevels {
                let coarse = [levels.lowDbm, levels.highDbm].map { (Double($0) / 5).rounded() * 5 }
                if coarse != coarseCoreLevels {
                    coarseCoreLevels = coarse
                }
            }
            noteEffectiveReadouts()
            redraw()
        default:
            break
        }
    }

    /// The spans a zoom may reach: down to the finest, and out to the DDC's
    /// sample rate, or with Extended view on to the ceiling the Core's
    /// accepted context allows.
    func spanLimits(sampleRateHz: Double?) -> ClosedRange<Double> {
        if keyedView {
            // The keyed view: what the transmit display can fill.
            return TransmitDisplay.spanRange
        }
        let base = TuneGestures.spanLimits(sampleRateHz: sampleRateHz)
        guard settings.extendedView, let ceiling = extendedSpanCeilingHz, ceiling > base.upperBound else {
            return base
        }
        return base.lowerBound...ceiling
    }

    /// The frequencies the band can show without moving the receiver: its
    /// window about the receiver's centre, as wide as the widest span a
    /// zoom may reach (the sample rate, or with Extended view the Core's
    /// ceiling); nil before the Core's first context.
    func receiverWindow() -> ClosedRange<Double>? {
        guard sourceRateHz > 0, sourceCentreHz > 0 else {
            return nil
        }
        let span = max(spanLimits(sampleRateHz: sourceRateHz).upperBound, sourceRateHz)
        return TuneGestures.receiverWindow(centreHz: sourceCentreHz, spanHz: span)
    }

    /// The view on screen: the one asked for (a pan, zoom or double tap
    /// shows at once, frame by frame, before the Core answers, as the
    /// desktop's does), else the Core's context. The Core's frames are drawn
    /// where their own frequencies fall in it (D74).
    var view: TuneGestures.View {
        let shown = askedOrContextView
        guard viewHeld() else {
            heldView = nil
            return shown
        }
        if let heldView {
            return heldView
        }
        heldView = shown.spanHz > 0 ? shown : nil
        return shown
    }

    /// The view asked for, else the Core's context.
    private var askedOrContextView: TuneGestures.View {
        if let requestedView, requestedView.spanHz > 0 {
            return requestedView
        }
        return TuneGestures.View(centerHz: centerHz, spanHz: spanHz)
    }

    /// While looking back, the lines added since `lines` push the view
    /// further back, so it stays on the same lines.
    private func keepLookingBack(since lines: UInt64) {
        guard lookBackLines > 0 else {
            return
        }
        let added = Int(min(state.history.linesAppended &- lines, UInt64(state.history.capacity)))
        if added > 0 {
            lookBackLines = min(lookBackLines + added, max(0, state.history.count - 1))
        }
    }

    /// What the renderer draws around the frame.
    func overlays(scale: CGFloat) -> BandOverlays {
        let view = view
        var overlays = BandOverlays(centerHz: view.centerHz, spanHz: view.spanHz, scale: scale,
                                    settings: Self.raised(drawnSettings, floor: jumpedShareFloor),
                                    catalog: catalog, stationPlanName: stationPlanName, paused: paused,
                                    markers: markers, frameCoverage: state.frameCoverage)
        overlays.peakHold = state.peakHold
        overlays.lookBackLines = lookBackLines
        overlays.liveSpectrumHidden = liveSpectrumHidden()
        if overlays.liveSpectrumHidden {
            if heldLiveTrace == nil, let frame = state.frame, frame.traceDbm.count > 1 {
                heldLiveTrace = (frame.traceDbm, state.frameCoverage)
            }
            if let past = pastTrace() {
                overlays.pastTrace = past.trace
                overlays.pastTraceCoverage = past.coverage
            } else if let held = heldLiveTrace {
                overlays.pastTrace = held.trace
                overlays.pastTraceCoverage = held.coverage
            }
        } else {
            heldLiveTrace = nil
        }
        overlays.waterfallTimeAxis = waterfallTimeAxis
        if drawsStack {
            overlays.stacked = StackedTraceOverlay(noiseFloorDbm: stackFloorDbm, glide: stackGlide(at: clock()),
                                                   availableSpanFactor: wideSpanFactorNow)
        }
        return overlays
    }

    /// The band plan the strip shows: the Core's (D79); nil without a
    /// catalogue or plans.
    var shownPlan: StationCatalog.BandPlan? {
        catalog.flatMap { BandPlanStrip.plan(in: $0.bandPlans, stationPlanName: stationPlanName) }
    }

    /// The band's parts and its spectrum's axes in points, for a band of
    /// `size` points; nil before the Core's first context.
    func pointGeometry(size: CGSize) -> (layout: BandLayout, geometry: BandGeometry)? {
        let view = view
        guard spanHz > 0, view.spanHz > 0, size.width > 0, size.height > 0 else {
            return nil
        }
        let drawn = drawnSettings
        let layout = BandLayout(size: size, scale: 1, settings: Self.raised(drawn, floor: jumpedShareFloor))
        return (layout, layout.spectrumGeometry(centerHz: view.centerHz, spanHz: view.spanHz,
                                                dbmRange: drawn.scaleRange))
    }

    /// Asks for a new centre and span: a zoom, a double tap or a pan. One
    /// made by hand while the band shows the receiver keeps its span for the
    /// next launch (``BandDisplaySettings/rxViewSpanHz``). The band's own
    /// asks (the first view, a span held to the sample rate) keep nothing, so
    /// a limit that holds only while the app starts never replaces the zoom.
    func requestView(_ view: TuneGestures.View, byHand: Bool = false) {
        if byHand, !keyedView, view.spanHz > 0, view.spanHz != settings.rxViewSpanHz {
            var kept = settings
            kept.rxViewSpanHz = view.spanHz
            settings = kept
            keepSettings(kept)
        }
        if heldView != nil, view.spanHz > 0 {
            // Asked while the past holds the view: the past follows the ask.
            heldView = view
        }
        guard view != requestedView else {
            return
        }
        requestedView = view
        changed()
    }

    /// The pan's own view while the Driving page has the band at its own 50 kHz (``DrivingBand``).
    struct Loan: Equatable {
        /// What the pan gets back; nil when it had no view yet.
        var view: TuneGestures.View?
    }

    /// Set while the Driving page has the band's view, or still owes it.
    var loan: Loan?

    /// The view the pan has once a loan ends: its own while its slice, at
    /// `sliceHz`, is in it, else the slice in the middle at that width, as
    /// the band does when a slice leaves its view, or with CTUN off when it
    /// tunes. A pan that had no view yet opens at the width it would have
    /// without the page. With no loan, the view it has.
    func ownView(sliceHz: Double?, sampleRateHz: Double?) -> TuneGestures.View? {
        guard let loan else {
            return view
        }
        if let own = loan.view {
            guard let sliceHz, !settings.ctun || abs(sliceHz - own.centerHz) > own.spanHz / 2 else {
                return own
            }
            return TuneGestures.View(centerHz: sliceHz, spanHz: own.spanHz)
        }
        guard let sliceHz, let span = settings.rxViewSpanHz ?? sampleRateHz else {
            return nil
        }
        return TuneGestures.View(centerHz: sliceHz, spanHz: span)
    }

    /// Moves the pan's own view: while it is lent, the view it gets back.
    func requestOwnView(_ view: TuneGestures.View) {
        if loan == nil {
            requestView(view)
        } else {
            loan?.view = view
        }
    }

    /// Called by the view before each draw: sizes the waterfall to the
    /// band's pixel rows, notes the width to ask for, and commits a frame
    /// still waiting for its datagram.
    func prepareToDraw(size: CGSize, scale: CGFloat) -> BandState {
        let layout = BandLayout(size: size, scale: scale, settings: shownSettings)
        state.resizeWaterfall(lines: Self.waterfallCapacity(size: size, scale: scale, settings: shownSettings))
        visibleWaterfallSeconds = Double(layout.waterfallPoints) * Double(settings.waterfallPeriodMs) / 1000
        if let axis = waterfallTimeAxis,
           let bottom = axis.nearestAge(at: axis.topTime - visibleWaterfallSeconds, history: state.history) {
            visibleLines = max(1, bottom - lookBackLines + 1)
        } else { visibleLines = layout.waterfallLines }
        state.noteVisibleWaterfall(layout)
        state.commit(manualLevels: drawnSettings.phoneLevels, at: lineClock())
        moveMarks()
        noteTrace()
        let pixels = BandGeometry.requestedPixels(forWidthPixels: Double(size.width))
        if pixels != requestedPixels {
            requestedPixels = pixels
        }
        return state
    }

    /// The waterfall's lines kept for a band of `size` pixels: the tallest
    /// screen of lines the split allows (the spectrum at its least share),
    /// and the lines kept for looking back. The split does not change it,
    /// so a drag of the split keeps the history and the renderer's texture
    /// and moves only the lines on screen.
    static func waterfallCapacity(size: CGSize, scale: CGFloat, settings: BandDisplaySettings) -> Int {
        var tallest = settings
        tallest.currentSpectrumSharePercent = BandDisplaySettings.spectrumShareRange.lowerBound
        let lines = BandLayout(size: size, scale: scale, settings: tallest).waterfallLines
        return min(lines + settings.rewindLines, BandDisplaySettings.waterfallRowsLimit)
    }

    // MARK: Keyed

    /// The Core's radio is keyed on this band, or the Core is sending it the
    /// transmit display: the band is drawn with the transmit grid, levels
    /// and palette (``BandDisplaySettings/keyedOverlay``).
    var transmitOverlay: Bool { transmit.keyedHere || showsTransmit }

    /// D23: Your pan's window, as wide as a sideband's passband.
    static let panLevelWindowHz = 2_700.0

    /// The frequencies Your pan looks at for a frequency in `family`: on its
    /// sideband's side, or centred where the family has no side (the desktop's
    /// roundtablePanLevel).
    static func panLevelWindow(hz: Double, family: String) -> ClosedRange<Double> {
        switch family {
        case "lsb", "digl", "fdvl": (hz - panLevelWindowHz)...hz
        case "usb", "digu", "fdvu": hz...(hz + panLevelWindowHz)
        default: (hz - panLevelWindowHz / 2)...(hz + panLevelWindowHz / 2)
        }
    }

    /// D23: the peak this pan drew in the family's sideband window at `hz`, read
    /// from the trace as it is drawn. Nil off this pan, before a frame of this
    /// session, or while the band is showing or holding for transmit.
    func panLevel(hz: Int64, family: String) -> Double? {
        guard !transmitOverlay, frameRevision != nil, let frame = state.frame, let coverage = state.frameCoverage else {
            return nil
        }
        let samples = frame.traceDbm.count
        let dial = Double(hz)
        guard coverage.sample(forHz: dial, samples: samples) != nil else {
            return nil
        }
        let window = Self.panLevelWindow(hz: dial, family: family)
        guard let low = coverage.sample(forHz: max(window.lowerBound, coverage.lowHz), samples: samples),
              let high = coverage.sample(forHz: min(window.upperBound, coverage.highHz), samples: samples) else {
            return nil
        }
        return frame.traceDbm[low...high].filter(\.isFinite).max().map(Double.init)
    }

    /// The settings the band is drawn with now: the pan's own, or while
    /// keyed on it their transmit overlay.
    var drawnSettings: BandDisplaySettings {
        // The keyed overlay follows no floor; otherwise the tracked grid shows.
        transmitOverlay ? settings.keyedOverlay : gridTracker.applied(to: scaledSettings)
    }

    /// Display duplex is on and the Core takes it (`txDisplayVersion` 3):
    /// the band keeps the receiver while keyed.
    var duplexActive: Bool { settings.displayDuplex && gates.displayDuplex }

    /// The band shows the keyed view: keyed on it, the Core sends its
    /// transmit display, and display duplex is off.
    var keyedView: Bool { transmit.keyedHere && gates.txDisplay && !duplexActive }

    /// Keyed on this band on a Core that sends no transmit display: the band
    /// holds its last picture and says why.
    var transmitDisplayMissing: Bool { transmit.keyedHere && !gates.txDisplay }

    /// The transmit window the band's subscription sends (`txMinDbm`,
    /// `txMaxDbm`) where the Core takes it.
    var txWindow: ClosedRange<Double>? { gates.txDisplay ? settings.txDbmWindow : nil }

    /// A receive frame the band does not draw: keyed on this band without
    /// display duplex, until the unkey.
    private func holdsReceiveFrame(_ frame: DisplayFrame) -> Bool {
        transmit.keyedHere && !duplexActive && !transmitGenerations.contains(frame.contextGeneration)
    }

    /// A zoom or pan while the keyed view shows: held to what the transmit
    /// display can fill about the carrier, and its span kept for the next key.
    func keyedViewAsked(_ view: TuneGestures.View) -> TuneGestures.View {
        let clamped = TransmitDisplay.clamped(view, carrierHz: transmit.carrierHz)
        if clamped.spanHz != settings.txViewSpanHz {
            var kept = settings
            kept.txViewSpanHz = clamped.spanHz
            settings = kept
            keepSettings(kept)
        }
        return clamped
    }

    private func noteTransmit(_ context: MediaControlEvent.DisplayContext) {
        let transmitting = context.transmit == true
        if transmitting {
            transmitGenerations.insert(context.contextGeneration)
        }
        let shared = transmitting && context.grant?.limit == .shared
        if shared != transmitViewShared {
            transmitViewShared = shared
        }
        guard transmitting != showsTransmit else {
            return
        }
        showsTransmit = transmitting
        if !transmitting {
            transmitGenerations.removeAll()
        }
        // The transmit display, or the receiver back: nothing blends across.
        flushLines()
        state.resetSmoothing()
        applyToState()
    }

    /// The rise and fall of a key on this band, and the carrier moving while keyed.
    private func transmitChanged(from old: TransmitDisplay) {
        let wasKeyedView = old.keyedHere && gates.txDisplay && !duplexActive
        if transmit.keyedHere != old.keyedHere {
            if transmit.keyedHere {
                // The rise: the receive view is kept for the unkey, and the
                // keyed view takes the band at this phone's own span.
                receiveView = requestedView
                if keyedView {
                    requestView(TransmitDisplay.firstView(carrierHz: transmit.carrierHz,
                                                          spanHz: settings.txViewSpanHz))
                }
            } else {
                // The fall: back to the receive view the band had.
                if wasKeyedView {
                    requestedView = receiveView
                }
                receiveView = nil
                transmitGenerations.removeAll()
            }
            flushLines()
            state.resetSmoothing()
        } else if keyedView, transmit.carrierHz != old.carrierHz, old.carrierHz > 0, let current = requestedView {
            // XIT or the frequency moved while keyed: the view follows the carrier.
            requestView(TransmitDisplay.followed(current, from: old.carrierHz, to: transmit.carrierHz))
        }
        applyToState()
        changed()
    }

    /// Display duplex changed: while keyed the band swaps at once, to the
    /// receiver (its receive view back) or to the keyed view.
    private func duplexChanged() {
        guard transmit.keyedHere, gates.txDisplay, gates.displayDuplex else {
            return
        }
        if settings.displayDuplex {
            requestedView = receiveView
        } else {
            requestedView = TransmitDisplay.firstView(carrierHz: transmit.carrierHz, spanHz: settings.txViewSpanHz)
        }
        flushLines()
        state.resetSmoothing()
        changed()
    }

    /// Starts over: a new session or a new endpoint.
    func reset() {
        frozenWaterfallTop = nil
        lastWaterfallTop = nil
        state.clear()
        away.marks.removeAll()
        markedLines = 0
        stackFloorDbm = nil
        contextRevisions.removeAll()
        contextOrder.removeAll()
        retiredFrameSerial = state.committedSerial
        lookBackLines = 0
        changed()
    }

    /// A change the screens over the band show as well as the band itself.
    private func changed() {
        objectWillChange.send()
        redraw()
    }

    /// A change only the band's Metal view draws.
    private func redraw() {
        revision &+= 1
        draws.send()
        noteAwayPlacement()
    }

    /// Publishes the Display page's live numbers when one it prints moved.
    private func noteEffectiveReadouts() {
        let tenth = { (value: Double) in (value * 10).rounded() / 10 }
        let levels = effectiveWaterfallLevels
        let range = drawnSettings.scaleRange
        let shown: [Double?] = [levels.map { tenth(Double($0.lowDbm)) }, levels.map { tenth(Double($0.highDbm)) },
                                tenth(range.lowerBound), tenth(range.upperBound),
                                gridTracker.clarityFloorDbm == nil ? 0 : 1]
        if shown != effectiveReadouts.shown {
            effectiveReadouts.shown = shown
        }
    }
}
