// NereusSDR for iOS: what sits over the band: the flags and tags, the touches that pan, tune and zoom, the zoom buttons
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-22: Station logbook plan Task 32, tags and the recorder keep off the button block with its LOG row.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-19: iPhone Roundtable ruler and listener reports. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: Roundtable plan Task 17, each flag's Roundtable line and the
// dial's strip under the Roundtable sheet. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable plan Task 18, Roundtable's tags along the foot of
// the spectrum and the swipes' edge zones. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 34, where every flag is, for the iPad's entry card to keep off.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

// 2026-10-30: Read exact-frequency cochannel reports without tuning, through
// the existing Roundtable sheet. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-11-03: Overlay redesign D17, D18 and D20: the card and tags keep off the flags,
// the side buttons and the dBm scale, and a frequency another flag speaks for has no tag.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-16: Recording plan Task 16, each flag's Record and Play, the playing
// bar and the Kept notice. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 28, the Digital Spectrum Recorder on Pan 1:
// the time strip, the hours map, LIVE, SAVE, the past picture and a tap that
// rewinds. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Rewind plays on release: a tap in the recorder's past tunes as
// live. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: A tap in the recorder's past plays at the frequency the tap
// tunes to (on the step), not the raw tapped one. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.
// 2026-11-16: A drag in from the right edge over the recorder's time strip
// is the edge's swipe again (or moves the band with the edge Off).
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-15: a tap on a flag's letter folds it to its tag, and a tap on
// that tag opens it again, kept per receiver on this phone. J.J. Boyd
// (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-17: The recorder strip's LIVE is red while the band's own waterfall
// looks back. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: Screen walk for PR 808, SAVE's panel stops left of the time
//   strip, so its handles stay free. J.J. Boyd (KG4VCF), AI-assisted via
//   Claude Code.
// 2026-11-17: PR 808 design calls, zoom left of the time strip on a
//   sideways phone; the PAST tag keeps clear of the flags. J.J. Boyd
//   (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: PR 808 sheet overlap: the time strip draws under the flags'
//   menus and panels and the step menu; on the main screen SAVE's panel
//   is drawn over PTT and VOICE (savePanelHere); the dial and its step box
//   wait while a flag's menu or panel or a sheet is open (sheetOver).
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: PR 808 part 2: PAST on every flag and folded tag (the tag on
//   the spectrum only where no flag shows it, clear of the edge markers);
//   Roundtable's tags keep off other devices' slice labels; a sideways
//   flag panel with no room above PTT takes the whole band.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: PR 808 final overlaps: a folded tag keeps off the frequency
//   scale and, in the past, the play label; the play label drops below a
//   flag over it. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-19: Fixes after JJ's phone run of PR 808: a folded tag carries
//   PAST only where the chip keeps it on its own side of its dial line, so
//   the tag no longer jumps sides when the past starts or ends (the PAST tag
//   on the spectrum shows where no flag or tag carries it).
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-19: Round B of those fixes: a full flag ends left of the dBm
//   scale's arrows, so its slice letter is never under them; the Kept notice
//   sits at the waterfall's top, clear of the talker cards and the tags at
//   the spectrum's foot; SAVE's panel names the active slice it saves.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-18: The Roundtable sheet's top edge goes to the tag layer and the
// recorder's strip, which hide whole what it would cut. J.J. Boyd (KG4VCF),
// AI-assisted via Anthropic Claude Code.
// 2026-11-18: A full flag and its round buttons hide whole while the sheet's edge
// runs through either. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-18: A hidden flag takes no touch: a drag or hold where it stands is the
// band's there. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import Combine
import NereusBand
import NereusLink
import SwiftUI
import UIKit

/// Everything over one band's Metal view (R-IOS-11, R-IOS-12, D9, D10,
/// D74, spec section 5.1 items 3, 4, 9 and 17), sized to the band:
///
/// - each slice's flag, or its one-line tag where the full flag would land
///   on another (``FlagLayout``); a tap on another slice's flag or tag
///   makes it active; the flag's step opens the step menu
///   (``TuneStepMenu``) and its frequency the number pad (``FrequencyPad``);
/// - the slices' markers, handed to the band's renderer with each triangle
///   hanging from its flag (``SliceMarkers``);
/// - the touches, as on the desktop: a drag that starts on empty band moves
///   the band (the slices keep their frequencies, and their flags move with
///   the band), within the span limits, and past the receiver's window asks
///   the Core to move the window, as the desktop's remote window does; a
///   drag that starts on a flag or its passband tunes that slice in its
///   step (with drag to tune on); a tap tunes the active slice, pinch
///   zooms, and the double tap does Tune, Center or None; a half-second
///   hold on empty band, still within the drag threshold, opens the band
///   menu at the finger after a light tap (``BandMenuHit``, DC6);
/// - zoom minus and plus at the bottom right of the waterfall. The bottom
///   left stays clear for PTT;
/// - the tuning dial Setup picked for this phone, if any (``DialLayer``):
///   the knob on the waterfall (zoom moves up above it), the thumbwheel,
///   or the knob in a sheet, which a tap on a flag's frequency then raises
///   in place of the number pad. The dial sits outside the band's drag, so
///   turning it never moves the band. So do the flags' open menus and
///   panels and the step menu: a drag on a slider or a scroll in them
///   never moves the band.
///
/// Zooming and panning ask for a new view (``BandModel/requestView(_:)``);
/// the band shows it when the Core's context does. A pan's view stays where
/// it was dropped.
struct BandGestureLayer: View {
    @ObservedObject var band: BandModel
    @ObservedObject var slices: BandSlicesModel
    @ObservedObject var settings: PhoneSettings
    /// The flag's step menu and number pad; nil leaves the step and the
    /// frequency without their taps (the flag pictures).
    var tuning: BandTuningModel?
    /// While keyed the passband shading gives way to the TX filter.
    var keyed = false
    /// The orange TX filter while keyed, in hertz on the band.
    var txFilterHz: ClosedRange<Double>?
    /// The slice the radio's own PTT is on the air on, if one of this band's.
    var onAirSliceId: Int?
    /// The slice the TX zero line marks while the radio is on the air,
    /// whatever keyed it: the transmit slice, if one of this band's
    /// (``TransmitModel/txZeroLineSliceId``).
    var txZeroLineSliceId: Int?
    /// Other devices' slices, drawn read-only with a label at the foot of
    /// the spectrum.
    @ObservedObject var foreign: ForeignSlicesModel
    /// The band is turned sideways: the knob is smaller, with zoom to its left.
    var sideways = false
    /// Sideways, the phone's rounded edge on the right, which the knob keeps inside.
    var trailingInset: CGFloat = 0
    /// Sideways, the phone's other rounded edge on the left, which PTT keeps inside.
    var leadingInset: CGFloat = 0
    /// The button column over this band, and whether it is folded; nil when there is none.
    var buttonColumnFolded: Bool?
    /// Where the button column puts PTT, before it moves for a flag; nil is its own corner.
    var pttBesideColumn: CGRect?
    @Environment(\.logInColumn) private var logInColumn
    @Environment(\.logIsWide) private var logIsWide
    /// A phone held sideways: zoom sits left of the recorder's time strip
    /// (``DialLayer/zoomOrigin(kind:waterfall:sideways:trailingInset:uprightWidth:besideStrip:)``).
    var zoomBesideStrip = false
    /// The pan's display, which a drag up or down on the frequency-scale
    /// row (the split) or on the dBm scale moves; nil leaves those places to
    /// pan the band, as everywhere else.
    var display: DisplaySheetModel?
    /// The Core's spots, drawn under the flags (``SpotLayer``); nil draws none.
    var spots: SpotsModel?
    /// How the flags print the signal level (the Multimeter page's units
    /// and decimal point).
    var readout: SMeterReadout = .desktopDefaults
    /// Each flag's level, from the S-meter's RX Mode (``FlagMeterChoice``);
    /// nil shows the Core's `signalStrengthDbm` (the flag pictures).
    var flagLevel: (@MainActor (BandSlicesModel.Entry, BandSlicesModel.Reading) -> Double?)?
    /// The S-meter's RX Mode, which `flagLevel` follows: the flags' tag.
    var meterRxMode: SMeterRxMode = SMeterSettings.desktopDefaults.rxMode
    /// The Core refused this phone's key until a taken slice's TX button
    /// is pressed: the button on each slice it took is ringed (R-IOS-42).
    var firstKeyRefused = false
    /// What the flags' buttons open and run; nil leaves the antenna
    /// button, the tabs and more without menus (the flag pictures).
    var flagControls: FlagControls?
    /// Why this phone may not transmit (a listen-only session): each
    /// flag's TX is greyed as PTT is, and says why when tapped.
    var transmitReason: String?
    /// The TX badges' take (JJ's ruling of 2026-09-30); nil draws each TX
    /// button as the transmit choice alone (the flag pictures).
    var take: TransmitTakeModel?
    /// The open band menu's anchor, which a hold on empty band sets; nil
    /// leaves the band without the hold (the flag pictures). While the menu
    /// is open the band's taps and drags do nothing.
    var bandMenu: Binding<BandMenuAnchor?>?
    /// Each slice's Roundtable line, by slice id (spec 11.3); a slice not
    /// here draws none.
    var roundtableLines: [Int: RoundtableFlagLine] = [:]
    /// A Roundtable line's tap, with its slice.
    var openRoundtable: ((Int) -> Void)?
    /// Views a frequency without tuning there (overlay design D21).
    var viewRoundtable: ((String) -> Void)?
    /// A flag's Roundtable line: that slice's frequency, and the same line closes it (D26).
    var toggleRoundtableLine: ((Int) -> Void)?
    /// The Roundtable sheet is up over a dial: the dial sits in the 92-point
    /// strip under it, the knob drawn smaller (spec 11.3).
    var dialStrip = false
    /// Roundtable, whose rooms are tags along the foot of the spectrum
    /// (spec 11.3); nil draws none.
    var roundtable: RoundtableModel?
    /// The Panadapter tab's swipes: a drag that starts in an edge zone and
    /// heads in is the swipe, not the band's; nil leaves the edges to the band.
    var swipes: SwipeShortcutModel?
    /// The pan's band stack, whose saved entries the phone's switch marks at
    /// the foot of the spectrum; nil marks none.
    var bandStack: BandStackModel?
    /// The radio is on the air, whatever keyed it: the marks wait.
    var radioOnAir = false
    /// Each full flag's Record and Play, the playing bar and the Kept
    /// notice (the recording design of 2026-11-15); nil leaves Record and
    /// Play idle and inert (the flag pictures).
    var recordings: RecordingFlagModel?
    /// The playing bar's All recordings… and Recording settings…; nil greys them.
    var openAllRecordings: (() -> Void)?
    var openRecordingSettings: (() -> Void)?
    /// The Digital Spectrum Recorder's strip, map and past picture (Pan 1
    /// only; the recording design's sections 6.7 and 6.8); nil shows none.
    var dsr: DsrPanModel?
    /// SAVE's panel is drawn here, at the band's foot; false when the
    /// screen draws it over its own floating buttons instead (MainScreen,
    /// PR 808: nothing floats over the save banner).
    var savePanelHere = true
    /// A sheet is open over the band (the screen's drop sheets): the dial
    /// and its step box wait under it, as under a flag's menu or panel (JJ, PR 808).
    var sheetOver = false
    /// The open Roundtable sheet's top edge, in this band's points: the tags,
    /// the talker card, a flag, LIVE and SAVE it would cut are hidden whole. Nil: no sheet.
    var roundtableEdge: RoundtablePanelEdge?
    var reportObstacles: [CGRect] = []
    @State private var tuningStart = 0
    @Environment(\.uprightBandWidth) private var uprightWidth
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.dynamicTypeSize) private var typeSize

    /// The drag under way, if any (what it moves is settled where it began).
    @State private var dragger = BandDrag()
    /// What the drag under way is: not yet known, a swipe, or the band's.
    @State private var dragKind = DragKind.undecided
    /// A drag is under way; a cancelled one ends here without its onEnded.
    @GestureState private var dragging = false
    @State private var pinching = false
    /// The band when the pinch began.
    @State private var pinchStart: BandGeometry?
    /// Each full flag's measured height, by slice: the RADE row makes a flag taller.
    @State private var flagHeights: [Int: CGFloat] = [:]
    /// Moves on whenever the take changes, so each badge redraws.
    @State private var badgeTick = 0
    /// Moves on whenever the band stack changes, so what keeps clear of its chips moves too.
    @State private var markerTick = 0

    var body: some View {
        GeometryReader { proxy in
            if let axes = band.pointGeometry(size: proxy.size) {
                observingControls {
                    content(layout: axes.layout, geometry: axes.geometry)
                }
            } else {
                Color.clear
                    .task { band.markers = [] }
            }
        }
        .overlay {
            if let tuning, settings.dialKind != .off, !sheetOver, dsr?.saving != true {
                // While a flag's menu or panel is open the dial and its step box
                // wait, so they never cover its controls (JJ, PR 808); PTT stays.
                // They wait under the Save banner too, which would cover part of them.
                DialGate(controls: flagControls) {
                    GeometryReader { proxy in
                        if let axes = band.pointGeometry(size: proxy.size) {
                            DialLayer(tuning: tuning, slices: slices, settings: settings, layout: axes.layout,
                                      sideways: sideways, trailingInset: trailingInset, strip: dialStrip)
                        }
                    }
                }
            }
        }
        .overlay(alignment: .bottom) {
            if let tuning {
                PadLayer(tuning: tuning)
            }
        }
        .overlay(alignment: .bottom) {
            if savePanelHere, let dsr, dsr.saving {
                // SAVE's panel, left of the strip and the hours map, so the
                // handles on the strip stay free beside it: on a short pan
                // (a small phone, or sideways) the panel stood over them.
                // Sound only saves the active slice (JJ's phone run, PR 808).
                DsrSavePanel(model: dsr, sliceLetter: slices.active?.slice.letter ?? "A",
                             sliceFrequencyHz: slices.active?.slice.frequencyHz)
                    .padding(.trailing, trailingInset + DsrStripPlace.stripWidth + DsrStripPlace.mapWidth)
            }
        }
        .sheet(isPresented: Binding(get: { dsr?.timeSheetOpen ?? false },
                                    set: { dsr?.timeSheetOpen = $0 })) {
            if let dsr {
                DsrTimeSheet(model: dsr)
                    .presentationDetents([.height(DsrTimeSheet.height)])
            }
        }
    }

    // MARK: Layout

    /// Large type: the flags' taller rows and larger round buttons.
    private var large: Bool { typeSize.isAccessibilitySize }

    /// The layer redraws when what the flags have open changes.
    @ViewBuilder
    private func observingControls<Content: View>(@ViewBuilder _ content: @escaping () -> Content) -> some View {
        if let flagControls {
            ObservingControls(controls: flagControls, content: content)
        } else {
            content()
        }
    }

    private func content(layout: BandLayout, geometry: BandGeometry) -> some View {
        let shown = slices.bandEntries(viewHz: geometry.lowHz...max(geometry.lowHz, geometry.highHz))
        let entries = shown.flags
        let large = large
        let jumped = slices.jumped
        let lines = roundtableLines
        // Under its flag, room for the line that names a digital voice mode heard.
        let heardRoom = Dictionary(entries.map { ($0.id, HeardVoiceLine.extraHeight($0)) },
                                   uniquingKeysWith: { first, _ in first })
        let expected = Dictionary(entries.map { ($0.id, VfoFlagView.expectedHeight(for: $0, large: large,
                                                                                  roundtable: lines[$0.id] != nil)) },
                                  uniquingKeysWith: { first, _ in first })
        let measured = flagHeights
        let column = FlagLayout.sideColumnSize(button: FlagSideButtons.diameter(large: large))
        let olderRade = Set(entries.filter { $0.rade?.wraps == true }.map(\.id))
        // The flags folded by their letter, read once for this layout.
        let foldedFlags = settings.foldedFlags
        // In the past each folded tag ends with PAST (PR 808).
        let pastShows = dsr?.inPast == true
        // A folded tag never sits on the frequency scale's numbers, nor on
        // the play label ("▶ time Slice A") at the waterfall's top while it
        // shows: one that would drops below them (PR 808 final overlaps).
        let scaleRow = CGRect(x: 0, y: layout.frequencyScale.minY, width: layout.size.width,
                              height: layout.frequencyScale.height)
        let tagKeepOut = [scaleRow]
            + (pastShows && dsr?.followsSound == true ? [DsrPictureLayer.playLabelRoom(waterfall: layout.waterfall)] : [])
        // The dBm scale's arrows at the band's top right sit over the flags:
        // a full flag beside them ends at their left (JJ's phone run, PR 808,
        // the slice letter was half under them).
        let arrowsRect = layout.dbmArrows.offsetBy(dx: -trailingInset, dy: 0)
        func place(top: CGFloat) -> [FlagPlacement] {
            FlagLayout.layout(slices: entries.map(\.slice), activeSliceId: slices.activeSliceId,
                              geometry: geometry,
                              foldedSize: { slice in
                                  guard let entry = entries.first(where: { $0.id == slice.id }) else {
                                      return FlagLayout.foldedSize(frequencyText: slice.frequencyText)
                                  }
                                  // PAST grows the tag only where it stays on its own side of its line.
                                  let usual = FoldedTagView.size(for: entry)
                                  guard pastShows else {
                                      return usual
                                  }
                                  let grown = FoldedTagView.size(for: entry, past: true)
                                  return FlagLayout.keepsSide(lineX: geometry.x(forHz: slice.frequencyHz),
                                                              width: Double(usual.width), wider: Double(grown.width),
                                                              bandWidth: Double(geometry.size.width),
                                                              lowerSideband: slice.lowerSideband) ? grown : usual
                              },
                              flagHeight: { slice in
                                  let room = heardRoom[slice.id] ?? 0
                                  let fixed = (expected[slice.id] ?? FlagLayout.flagSize.height) + room
                                  // Every flag is its own fixed size but one with an
                                  // older Core's RADE reason or the Core's reason for
                                  // no RADE decoder, which is as measured.
                                  guard olderRade.contains(slice.id) else {
                                      return fixed
                                  }
                                  return measured[slice.id].map { $0 + room } ?? fixed
                              },
                              sideColumn: column, top: top,
                              folded: { foldedFlags.contains($0.letter) },
                              keepOut: tagKeepOut,
                              fullRight: arrowsRect.width > 0 && top < arrowsRect.maxY
                                  ? Double(arrowsRect.minX) - Double(FlagLayout.sideGap) : nil)
        }
        // While another slice's band shows, the flags start under Back to
        // your band; sideways, where the band is short, they stay at the top
        // when they hang beside it (the board's sideways jump).
        var placements = place(top: 0)
        var underBar = false
        if jumped {
            let bar = JumpBar.rect(sideways: sideways, large: large)
            let reach = column.width + FlagLayout.sideGap
            let clear = sideways && placements.allSatisfy { placement in
                !placement.rect.insetBy(dx: -reach, dy: 0).intersects(bar)
            }
            if !clear {
                placements = place(top: JumpBar.clearance)
                underBar = true
            }
        }
        let others = foreign.entries
        _ = markerTick
        let showsMarkers = BandStackMarkerLayout.shows(switchOn: settings.showBandStackMarkers,
                                                       availability: bandStack?.availability ?? .notConnected,
                                                       onAir: keyed || radioOnAir || band.transmitOverlay)
        let markerModel = showsMarkers ? bandStack : nil
        let markerRects = markerModel?.markerChips(geometry: geometry, layout: layout).map(\.rect) ?? []
        // Other devices' markers first, so this phone's own draw over them.
        let markers = ForeignSliceMarkers.markers(others.map(\.slice))
            + SliceMarkers.markers(slices: entries.map(\.slice), activeSliceId: slices.activeSliceId,
                                   placements: placements, spectrumHeightPoints: geometry.size.height,
                                   keyed: keyed)
        let flags = Array(zip(entries, placements))
        let columns = Self.sideColumns(flags, geometry: geometry, column: column)
        // The flags themselves, without the line under them: a flag's panel hangs from the flag.
        let fullFlags = Dictionary(flags.compactMap { entry, placement -> (Int, CGRect)? in
                                       var rect = placement.rect
                                       rect.size.height -= HeardVoiceLine.extraHeight(entry)
                                       return placement.isFolded ? nil : (entry.id, rect)
                                   },
                                   uniquingKeysWith: { first, _ in first })
        // Each with its round buttons. PTT and the split follow these, so a mode heard moves neither.
        let flagBodies = flags.compactMap { entry, _ in
            fullFlags[entry.id].map { flag in columns[entry.id].map(flag.union) ?? flag }
        }
        let heardLines = heardLineFrames(flags, fullFlags: fullFlags, flagBodies: flagBodies, columns: columns,
                                         layout: layout, jumped: jumped)
        let heardRects = heardLines.values.sorted { $0.minX < $1.minX }
        let rects = Self.flagRects(flags, columns: columns) + heardRects
        // Upright under Back to your band, the split moves down just enough
        // for the flags to end above the frequency scale; never kept, and
        // cleared on Back. Sideways stays as the board has it.
        let splitFloor = underBar && !sideways
            ? flagBodies.map(\.maxY).max().flatMap { foot in
                JumpBar.spectrumFloor(flagFoot: foot, bandHeight: layout.size.height,
                                      savedShare: band.settings.spectrumShare)
            }
            : nil
        // The WIDE chip keeps clear of every flag and folded tag, the Back to
        // your band bar, the markers at the band's edge and the frames a second.
        // The dBm scale's arrows where DbmScaleArrows draws them: sideways, in from the rounded edge.
        let arrows = layout.dbmArrows.offsetBy(dx: -trailingInset, dy: 0)
        let dialKind = tuning == nil ? DialKind.off : settings.dialKind
        let besideStrip = zoomBesideStrip && dsr != nil
        let zoomAt = DialLayer.zoomOrigin(kind: dialKind, waterfall: layout.waterfall, sideways: sideways,
                                          trailingInset: trailingInset, uprightWidth: uprightWidth,
                                          besideStrip: besideStrip)
        // The band's own controls, which the edge markers keep clear of:
        // zoom and the dial as DialLayer places them (the one list the keyed
        // meters keep clear of too), and PTT.
        let controls = DialLayer.controlFrames(kind: dialKind, waterfall: layout.waterfall, sideways: sideways,
                                               trailingInset: trailingInset, uprightWidth: uprightWidth,
                                               besideStrip: besideStrip)
            + [PttButton.frame(bandSize: layout.size, leadingInset: leadingInset)]
        let edgeRects = EdgeMarkers.rects(shown.edges, spectrumFoot: layout.spectrum.maxY,
                                          bandWidth: geometry.size.width, avoid: rects, sideways: sideways,
                                          large: large, dbmArrows: arrows, controls: controls)
        let chipAvoid = rects + placements.filter(\.isFolded).map(\.rect) + edgeRects + markerRects
            + (jumped && slices.shownEntry != nil ? [JumpBar.rect(sideways: sideways, large: large)] : [])
            + (band.settings.showFps && band.framesPerSecond != nil ? [BandReadouts.fpsRect(layout: layout)] : [])
        let chipRect = WideChip.rect(layout: layout, avoid: chipAvoid, sideways: sideways,
                                     trailingInset: trailingInset, large: large)
        // The active slice's flag on top of the others.
        let ordered = flags.sorted { ($0.0.id == slices.activeSliceId ? 1 : 0) < ($1.0.id == slices.activeSliceId ? 1 : 0) }
        // Where a hold opens the band menu: clear of every flag and folded
        // tag, the spots, other devices' labels and the dBm scale, as they
        // stand when the hold fires.
        // A flag hidden under the Roundtable sheet's edge takes no touch: a
        // hold or drag where it stands acts on the band there, as with no flag.
        let hiddenFlags = Self.hiddenFlags(flags.map { ($0.0.id, $0.1) }, columns: columns, under: roundtableEdge)
        let touchPlacements = Self.touchPlacements(flags.map { ($0.0.id, $0.1) }, hidden: hiddenFlags)
        let flagAndTagRects = Self.flagRects(flags.filter { !hiddenFlags.contains($0.0.id) }, columns: columns)
            + placements.filter(\.isFolded).map(\.rect)
        let spotsModel = spots
        let emptyBand: (CGPoint) -> Bool = { point in
            let spotRects = (spotsModel.map { model in
                BandMenuHit.spotRects(SpotLayout.layout(spots: model.bandSpots, flags: placements, geometry: geometry,
                                                        settings: model.display))
            } ?? []) + (markerModel?.markerChips(geometry: geometry, layout: layout).map(\.rect) ?? [])
            let stations = others.compactMap { BandMenuHit.stationRect($0.slice, geometry: geometry, layout: layout) }
            return BandMenuHit.isEmptyBand(at: point, flags: flagAndTagRects, spots: spotRects, stations: stations,
                                           layout: layout)
        }
        // The recorder's strip ends above the band's own controls at the waterfall's foot.
        let dsrPlace = DsrStripPlace(waterfall: layout.waterfall, trailingInset: trailingInset, avoid: controls)
        return ZStack(alignment: .topLeading) {
            touchSurface(layout: layout, geometry: geometry, emptyBand: emptyBand)
            if let dsr {
                // The past over the waterfall, under everything that takes a touch.
                DsrPictureLayer(model: dsr, band: band, layout: layout, geometry: geometry, place: dsrPlace,
                                sliceLetter: slices.active?.slice.letter ?? "A",
                                // Every flag and folded tag shows PAST; the tag only where none does.
                                // (A slice placed off the band's edge shows no flag.)
                                pastOnFlag: flags.contains { entry, placement in
                                    placement.rect.intersects(CGRect(origin: .zero, size: layout.size))
                                        && (!placement.isFolded || Self.tagCarriesPast(entry, rect: placement.rect))
                                },
                                flags: flagAndTagRects,
                                avoid: flagAndTagRects + markerRects + edgeRects
                                    + (buttonColumnFolded.map { [BandColumnLayout.frame(bandHeight: layout.size.height,
                                                                                         leadingInset: leadingInset,
                                                                                         folded: $0, log: logInColumn, wide: logIsWide)] } ?? []))
            }
            if let txFilterHz {
                txFilter(txFilterHz, layout: layout, geometry: geometry)
            }
            // At the transmit slice's dial frequency, as the desktop draws it.
            if let transmitting = entries.first(where: { $0.id == txZeroLineSliceId }) {
                txZeroLine(transmitting.slice.frequencyHz, layout: layout, geometry: geometry)
            }
            ForeignLabels(foreign: foreign, layout: layout, geometry: geometry)
            if let spots {
                // Spots start under the flags, which draw over them (D13).
                SpotLayer(spots: spots, geometry: geometry, placements: placements)
            }
            if let markerModel {
                BandStackMarkerLayer(model: markerModel, geometry: geometry, layout: layout, leadingInset: leadingInset)
            }
            if let bandStack {
                BandStackExpiryNoteLayer(model: bandStack, layout: layout, leadingInset: leadingInset)
            }
            if let roundtable, UIDevice.current.userInterfaceIdiom == .phone {
                PhoneRoundtableLayer(model: roundtable, geometry: geometry, layout: layout,
                                     entries: slices.entries, active: slices.activeSliceId,
                                     keyed: keyed, txSlice: txZeroLineSliceId, tuningStart: tuningStart,
                                     leading: leadingInset, trailing: trailingInset, edge: roundtableEdge,
                                     flags: flagAndTagRects,
                                     avoid: controls + reportObstacles + (dsr == nil ? [] : [dsrPlace.map, dsrPlace.strip]),
                                     viewFrequency: viewRoundtable)
            } else if let roundtable {
                // Just above the band plan, clear of every flag and folded tag.
                RoundtableTagLayer(roundtable: roundtable, sliceIds: entries.map { Int64($0.id) },
                                   geometryWidth: geometry.size.width, lowHz: geometry.lowHz,
                                   hzPerPoint: geometry.spanHz / Double(max(1, geometry.size.width)),
                                   top: layout.strip.minY - RoundtableTagLayout.footGap - RoundtableTagLayout.height,
                                   tickFoot: layout.strip.minY,
                                   flagRects: placements.map(\.rect) + columns.values.sorted { $0.minX < $1.minX },
                                   keyed: keyed || radioOnAir,
                                   sliceLetter: slices.active?.slice.letter ?? "A",
                                   // Other devices' slice labels share the tag row's height (PR 808: tags piled on them).
                                   panKeepOut: [arrows] + markerRects
                                    + others.compactMap { BandMenuHit.stationRect($0.slice, geometry: geometry, layout: layout) }
                                    + (buttonColumnFolded.map { [BandColumnLayout.frame(bandHeight: layout.size.height,
                                                                                         leadingInset: leadingInset, folded: $0, log: logInColumn, wide: logIsWide)] } ?? []),
                                   usableWidth: arrows.minX,
                                   panelEdge: roundtableEdge,
                                   otherFlagHz: Set(flags.filter { !$0.1.isFolded && $0.0.id != slices.activeSliceId }
                                    .map { Int64($0.0.slice.frequencyHz.rounded()) }),
                                   readReports: { context in
                    if roundtable.frequencyAvailable {
                        // Your own frequency's reports are your own room, with nothing to read.
                        openRoundtable?(slices.activeSliceId ?? entries.first?.id ?? 0)
                    } else {
                        Task {
                            await roundtable.read(context)
                            openRoundtable?(slices.activeSliceId ?? entries.first?.id ?? 0)
                        }
                    }
                }, viewFrequency: viewRoundtable) { room in
                    // As the sheet's Tune here: the active slice to the room, then back to its own room.
                    slices.tune(toHz: room.hz, family: room.family)
                    Task { await roundtable.backToSlice() }
                }
            }
            if let flagControls {
                // Behind the flags: a tap outside them closes an open menu or panel.
                FlagPopoverCatcher(controls: flagControls)
            }
            ForEach(ordered, id: \.0.id) { pair in
                flag(pair.0, pair.1, column: columns[pair.0.id], heardLine: heardLines[pair.0.id])
            }
            if let recordings {
                // Under each full flag: the playing bar and the Kept notice, over the other flags.
                RecordingFlagLayer(model: recordings,
                                   flags: ordered.compactMap { entry, placement in
                                       placement.isFolded ? nil
                                           : RecordingFlagLayer.Item(slice: entry.id, letter: entry.slice.letter,
                                                                     flag: placement.rect)
                                   },
                                   bandWidth: geometry.size.width, waterfallTop: layout.waterfall.minY,
                                   waterfallRight: dsr == nil ? nil : dsrPlace.map.minX,
                                   openAll: openAllRecordings, openSettings: openRecordingSettings)
            }
            EdgeMarkers(slices: slices, edges: shown.edges, spectrumFoot: layout.spectrum.maxY,
                        bandWidth: geometry.size.width, avoid: rects, sideways: sideways, large: large,
                        dbmArrows: arrows, controls: controls)
            if jumped, let entry = slices.shownEntry {
                JumpBar(entry: entry, sideways: sideways) { slices.back() }
            }
            if let flagControls, let store = flagControls.store {
                WideChipLayer(store: store, controls: flagControls, rect: chipRect, large: large)
            }
            if !dialStrip, !sheetOver, dsr?.saving != true {
                // Under the Roundtable sheet zoom waits with the band; the strip keeps PTT and the dial only.
                // Like the dial, zoom waits while a flag's menu or panel, a sheet or the
                // Save banner is open, so it is never half covered (JJ, PR 808).
                DialGate(controls: flagControls) {
                    ZoomButtons(zoomOut: { zoom(by: 1 / TuneGestures.buttonZoomFactor, geometry: geometry) },
                                zoomIn: { zoom(by: TuneGestures.buttonZoomFactor, geometry: geometry) })
                        .offset(x: zoomAt.x, y: zoomAt.y)
                }
            }
            if let tuning {
                // Over the flags: a tap outside the step menu closes it, and a drag there moves the band.
                StepMenuLayer(tuning: tuning, flags: flags, bandWidth: geometry.size.width, large: large,
                              part: .catcher)
            }
        }
        .simultaneousGesture(drag(layout: layout, geometry: geometry, entries: entries, placements: touchPlacements))
        .onChange(of: dragging) { _, now in
            // A drag cancelled before it ended: its swipe springs back.
            if !now {
                dragCancelled()
            }
        }
        .overlay(alignment: .topLeading) {
            // Over the band's drag, not inside it: a drag that starts in an
            // open menu or panel (a slider, a scroll) is that control's
            // alone and never moves, tunes or zooms the band behind it.
            ZStack(alignment: .topLeading) {
                if let dsr {
                    // Over the band's drag: a drag on the strip moves time, never the band.
                    // A drag in from the right edge stays the band's swipe (spec 11.3).
                    // Under the flags' menus and panels and the step menu: they cover it
                    // as they cover the band (PR 808, the strip was drawn over them).
                    DsrStripLayer(model: dsr, place: dsrPlace,
                                  secondsPerPoint: Double(band.settings.waterfallPeriodMs) / 1000,
                                  edge: stripEdge(layout: layout, geometry: geometry, entries: entries,
                                                  placements: touchPlacements),
                                  bandLooksBack: band.lookBackLines > 0, panelEdge: roundtableEdge)
                }
                if let flagControls {
                    FlagPopoverLayer(controls: flagControls, slices: slices, flags: fullFlags, columns: columns,
                                     // The whole band, waterfall included: menus and panels hang over it.
                                     bandSize: layout.size, sideways: sideways, large: large,
                                     transmitReason: transmitReason, wideChip: chipRect,
                                     ptt: PttButton.frame(bandSize: layout.size, leadingInset: leadingInset))
                }
                if let tuning {
                    StepMenuLayer(tuning: tuning, flags: flags, bandWidth: geometry.size.width, large: large,
                                  part: .menu)
                }
            }
        }
        .task(id: markers) {
            band.markers = markers
        }
        .task(id: flagBodies) {
            slices.flagRects = flagBodies
        }
        .task(id: heardRects) {
            slices.heardLineRects = heardRects
        }
        .onChange(of: flags.map { entry, placement in
            BandSlicesModel.FlagPlace(id: entry.id, rect: columns[entry.id].map { placement.rect.union($0) } ?? placement.rect)
        }, initial: true) { _, places in
            slices.flagPlaces.send(places)
        }
        .onReceive(take?.objectWillChange.eraseToAnyPublisher() ?? Empty().eraseToAnyPublisher()) { _ in
            badgeTick &+= 1
        }
        .onReceive(bandStack?.objectWillChange.eraseToAnyPublisher() ?? Empty().eraseToAnyPublisher()) { _ in
            markerTick &+= 1
        }
        // In the same update as the jump, not on a later turn of the main
        // queue: the first frame drawn after the jump already holds the
        // split at the floor.
        .onChange(of: splitFloor, initial: true) { _, floor in
            band.setJumpedShareFloor(floor)
        }
    }

    /// What a flag's TX button and its VoiceOver action run: the band's
    /// guarded transmit choice, which sends nothing for a slice another
    /// device controls; nil when the Core takes no choice from this phone.
    static func selectForTransmit(_ slices: BandSlicesModel, sliceId: Int) -> (() -> Void)? {
        guard slices.canSelectTransmitSlice else {
            return nil
        }
        return { [weak slices] in slices?.selectForTransmit(sliceId) }
    }

    /// Why this phone may not transmit, as PTT and the TX panel say it: the
    /// Core's reason, or that it takes no transmit from a phone; nil while
    /// it lets this phone transmit, and while only the holder's refusal
    /// stands in the way and the Core takes transmit from here (`take`,
    /// ``TransmitTakeModel/takesTransmit``), when the TX button takes
    /// transmit instead.
    static func transmitReason(_ transmit: TransmitModel, take: TransmitTakeModel? = nil) -> String? {
        guard !transmit.permitted else {
            return nil
        }
        if let take, take.takesTransmit {
            return nil
        }
        guard transmit.offered else {
            return TransmitModel.noRemoteTransmitText
        }
        return transmit.permission?.reason ?? TransmitModel.noRemoteTransmitText
    }

    /// Each full flag's column of round buttons, by slice, on its line's
    /// side (``FlagLayout/sideColumnRect(flag:lineX:bandWidth:column:)``).
    static func sideColumns(_ flags: [(BandSlicesModel.Entry, FlagPlacement)], geometry: BandGeometry,
                            column: CGSize) -> [Int: CGRect] {
        var columns: [Int: CGRect] = [:]
        for (entry, placement) in flags where !placement.isFolded {
            columns[entry.id] = FlagLayout.sideColumnRect(flag: placement.rect,
                                                          lineX: geometry.x(forHz: entry.slice.frequencyHz),
                                                          bandWidth: Double(geometry.size.width), column: column)
        }
        return columns
    }

    /// A full flag and its round buttons are hidden whole while the open
    /// Roundtable sheet's top edge runs through either (``RoundtablePanelEdge``);
    /// each flag is judged on its own. Wholly under the sheet, it is covered.
    static func flagHidden(flag: CGRect, column: CGRect?, under edge: RoundtablePanelEdge?) -> Bool {
        RoundtablePanelEdge.hides(flag, under: edge)
            || (column.map { RoundtablePanelEdge.hides($0, under: edge) } ?? false)
    }

    /// The slices whose full flag ``flagHidden(flag:column:under:)`` hides under the sheet's edge.
    static func hiddenFlags(_ flags: [(id: Int, placement: FlagPlacement)], columns: [Int: CGRect],
                            under edge: RoundtablePanelEdge?) -> Set<Int> {
        Set(flags.compactMap { id, placement in
            !placement.isFolded && flagHidden(flag: placement.rect, column: columns[id], under: edge) ? id : nil
        })
    }

    /// The flags as a drag finds them: a hidden flag has no rect, so a drag
    /// that starts where it stands is the band's there (or the passband's,
    /// which stays in sight), never that flag's. In the order given.
    static func touchPlacements(_ flags: [(id: Int, placement: FlagPlacement)], hidden: Set<Int>) -> [FlagPlacement] {
        flags.map { id, placement in
            hidden.contains(id) ? .full(.null) : placement
        }
    }

    /// Where each full flag's line for a digital voice mode heard sits, clear
    /// of PTT, VOICE, the band's buttons, the other flags and each other.
    private func heardLineFrames(_ flags: [(BandSlicesModel.Entry, FlagPlacement)], fullFlags: [Int: CGRect],
                                 flagBodies: [CGRect], columns: [Int: CGRect], layout: BandLayout,
                                 jumped: Bool) -> [Int: CGRect] {
        guard flags.contains(where: { $0.0.heard != nil }) else {
            return [:]
        }
        // PTT and VOICE where the main screen puts them: with the button
        // column they keep off it and the flags.
        let buttons = buttonColumnFolded.map {
            [BandColumnLayout.frame(bandHeight: layout.size.height, leadingInset: leadingInset, folded: $0,
                                    log: logInColumn, wide: logIsWide)]
        } ?? []
        let home = pttBesideColumn ?? PttButton.frame(bandSize: layout.size, leadingInset: leadingInset)
        let ptt = buttonColumnFolded == nil ? home : BandColumnLayout.pttFrame(
            home: home, avoid: [], flags: flagBodies,
            maxX: layout.size.width - trailingInset - PttButton.inset)
        // Held sideways a phone puts VOICE above PTT or beside it, by what else is there: both stay clear.
        let above = VoiceButton.frame(abovePtt: ptt)
        let beside = VoiceButton.frame(besidePtt: ptt)
        let voice = sideways && UIDevice.current.userInterfaceIdiom == .phone ? [above, beside]
            : settings.dialKind == .thumbwheel ? [above] : [beside]
        let controls = DialLayer.controlFrames(kind: tuning == nil ? .off : settings.dialKind,
                                               waterfall: layout.waterfall, sideways: sideways,
                                               trailingInset: trailingInset, uprightWidth: uprightWidth,
                                               besideStrip: zoomBesideStrip && dsr != nil)
            + buttons + (settings.voiceButtonShown ? voice : [])
            + [ptt, layout.dbmArrows.offsetBy(dx: -trailingInset, dy: 0)]
            + (jumped ? [JumpBar.rect(sideways: sideways, large: large)] : [])
            + flags.filter(\.1.isFolded).map(\.1.rect)
        var lines: [Int: CGRect] = [:]
        for (entry, _) in flags {
            guard let heard = entry.heard, let flag = fullFlags[entry.id] else {
                continue
            }
            let others = (Array(fullFlags) + Array(columns)).filter { $0.key != entry.id }.map(\.value)
            lines[entry.id] = HeardVoiceLine.frame(flag: flag, column: columns[entry.id],
                                                   height: HeardVoiceLine.height(heard), band: layout.size,
                                                   avoid: controls + others + lines.values)
        }
        return lines
    }

    /// Every full flag with its round buttons: what the band's notices keep clear of.
    static func flagRects(_ flags: [(BandSlicesModel.Entry, FlagPlacement)], columns: [Int: CGRect]) -> [CGRect] {
        flags.compactMap { entry, placement in
            guard !placement.isFolded else {
                return nil
            }
            return columns[entry.id].map { placement.rect.union($0) } ?? placement.rect
        }
    }

    /// What the flag's TX badge offers, read again at every redraw.
    private func badgeOffer(_ entry: BandSlicesModel.Entry) -> TransmitTakeModel.BadgeOffer? {
        _ = badgeTick
        return take?.badgeOffer(entry)
    }

    @ViewBuilder
    private func flag(_ entry: BandSlicesModel.Entry, _ placement: FlagPlacement, column: CGRect?,
                      heardLine: CGRect?) -> some View {
        let rect = placement.rect
        let controls = flagControls
        let id = entry.id
        // The Roundtable sheet's top edge across this flag or its round buttons:
        // both hidden whole, out of reach of a tap and VoiceOver. Out of the tree,
        // as the tags and LIVE/SAVE are: a kept view stayed in VoiceOver's list.
        let underEdge = Self.flagHidden(flag: rect, column: column, under: roundtableEdge)
        switch placement {
        case .full where underEdge:
            EmptyView()
        case .full:
            VfoFlagView(entry: entry, readings: slices.readings, meter: band.catalog?.meters.sMeter, readout: readout,
                        level: flagLevel, meterSource: FlagMeterChoice(meterRxMode),
                        openPad: tuning.map { tuning in {
                            controls?.close()
                            openFrequency(id, tuning: tuning)
                        } },
                        onAir: id == onAirSliceId,
                        heightChanged: { height in
                            if flagHeights[id] != height {
                                flagHeights[id] = height
                            }
                        },
                        taking: slices.taking.contains(id),
                        takeControl: entry.access == nil ? nil : { slices.takeControl(id) },
                        takeRefusal: entry.takeRefusal,
                        selectForTransmit: Self.selectForTransmit(slices, sliceId: id),
                        txBadge: badgeOffer(entry),
                        takeBadge: take.map { take in { take.badgeTapped(id) } },
                        txHint: firstKeyRefused && slices.takenHere.contains(id),
                        transmitReason: transmitReason,
                        showReason: { [weak slices] in slices?.showReason($0) },
                        openAntennas: controls.map { controls in { controls.toggle(.antennas(id)) } },
                        toggleTab: controls.map { controls in { controls.toggle(.panel(id, $0)) } },
                        antennasOpen: controls?.isOpen(.antennas(id)) ?? false,
                        openTab: controls?.openTab(id),
                        bypassOn: controls?.bypassOn ?? false,
                        openDiversity: controls.map { controls in { controls.openDiversity(entry) } },
                        roundtable: roundtableLines[id],
                        openRoundtable: toggleRoundtableLine.map { toggle in {
                            controls?.close()
                            toggle(id)
                        } },
                        rxlReadings: slices.rxlLifts,
                        fold: {
                            controls?.close()
                            settings.setFlagFolded(true, letter: entry.slice.letter)
                        },
                        past: dsr)
                .onTapGesture(coordinateSpace: .local) { point in
                    // Even if an ancestor recognises the tap, the DIV target never selects its band slice.
                    guard !entry.diversityOn || !FlagMetrics(large: large).diversity.contains(point) else { return }
                    controls?.close()
                    slices.activate(id)
                }
                .offset(x: rect.minX, y: rect.minY)
            if let column {
                let recordings = recordings
                FlagSideButtons(letter: entry.slice.letter, colour: BandColours.slice(entry.slice.colour),
                                locked: entry.locked, dimmedWords: entry.ownerLine,
                                showReason: { [weak slices] in slices?.showReason($0) },
                                moreOpen: (controls?.isOpen(.more(id)) ?? false) && controls?.moreFromWideChip != true,
                                recording: recordings?.look(slice: id) ?? .idle,
                                blinks: recordings?.blinks ?? true,
                                close: {
                                    if let controls {
                                        controls.closeSlice(id)
                                    } else if id != 0 {
                                        slices.close(id)
                                    }
                                },
                                toggleLock: {
                                    if let controls {
                                        controls.toggleLock(entry)
                                    } else {
                                        slices.setLocked(!entry.locked, sliceId: id)
                                    }
                                },
                                record: {
                                    controls?.close()
                                    Task { await recordings?.tapRecord(slice: id) }
                                },
                                play: {
                                    controls?.close()
                                    Task { await recordings?.tapPlay(slice: id) }
                                },
                                more: { controls?.toggle(.more(id)) })
                    .offset(x: column.minX, y: column.minY)
            }
            if let heard = entry.heard, let heardLine {
                HeardVoiceLine(heard: heard, letter: entry.slice.letter, large: large) {
                    controls?.close()
                    slices.switchToHeard(heard.name, sliceId: id)
                }
                .onTapGesture {
                    controls?.close()
                    slices.activate(id)
                }
                .offset(x: heardLine.minX, y: heardLine.minY)
            }
        case .folded:
            let letterFolded = settings.flagFolded(entry.slice.letter)
            FoldedTagView(entry: entry, activate: {
                controls?.close()
                // A flag folded by its letter opens again; either way the slice becomes active.
                if letterFolded {
                    settings.setFlagFolded(false, letter: entry.slice.letter)
                }
                slices.activate(id)
            }, openDiversity: { controls?.openDiversity(entry) }, opensFlag: letterFolded,
               past: Self.tagCarriesPast(entry, rect: rect) ? dsr : nil)
                .offset(x: rect.minX, y: rect.minY)
        }
    }

    /// The folded tag was laid out with room for PAST at its end: the chip
    /// kept it on its own side of its line (``FlagLayout/keepsSide``).
    static func tagCarriesPast(_ entry: BandSlicesModel.Entry, rect: CGRect) -> Bool {
        rect.width >= FoldedTagView.size(for: entry, past: true).width - 0.5
    }

    /// The TX filter while keyed (the board's `.pan__tx`): a wash in the
    /// pan's TX passband colour with 2-point edges over the spectrum, and
    /// over the waterfall too when the pan's settings ask (the desktop's
    /// Show TX filter on RX waterfall).
    private func txFilter(_ span: ClosedRange<Double>, layout: BandLayout, geometry: BandGeometry) -> some View {
        let lowX = CGFloat(geometry.x(forHz: span.lowerBound))
        let highX = CGFloat(geometry.x(forHz: span.upperBound))
        let width = max(highX - lowX, 2)
        let settings = band.settings
        return Rectangle()
            .fill(BandColours.withAlpha(settings.txPassbandColour))
            .overlay(alignment: .leading) { Rectangle().fill(ChromeColours.txFilterEdge).frame(width: 2) }
            .overlay(alignment: .trailing) { Rectangle().fill(ChromeColours.txFilterEdge).frame(width: 2) }
            .frame(width: width, height: settings.showTxFilterOnWaterfall ? layout.waterfall.maxY : layout.spectrum.maxY)
            .offset(x: lowX)
            .allowsHitTesting(false)
            .accessibilityHidden(true)
    }

    /// The TX zero line while the radio is on the air: down the spectrum at
    /// the transmit slice's dial frequency, and down the waterfall too when
    /// the pan's settings ask.
    private func txZeroLine(_ hz: Double, layout: BandLayout, geometry: BandGeometry) -> some View {
        let x = CGFloat(geometry.x(forHz: hz))
        let settings = band.settings
        let colour = BandColours.withAlpha(settings.txZeroLineColour)
        // Dashed down the spectrum, solid down the waterfall, as the desktop draws it.
        return ZStack(alignment: .topLeading) {
            Path { path in
                path.move(to: CGPoint(x: 0.5, y: 0))
                path.addLine(to: CGPoint(x: 0.5, y: layout.spectrum.maxY))
            }
            .stroke(colour, style: StrokeStyle(lineWidth: 1, dash: BandColours.txZeroLineDash))
            .frame(width: 1, height: layout.spectrum.maxY)
            if settings.showTxZeroLineOnWaterfall {
                Rectangle()
                    .fill(colour)
                    .frame(width: 1, height: max(0, layout.waterfall.maxY - layout.waterfall.minY))
                    .offset(y: layout.waterfall.minY)
            }
        }
        .offset(x: x)
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }

    // MARK: Touches

    /// The band's own surface: the taps and the pinch, and under them the
    /// hold (``BandHoldSurface``), which opens the band menu.
    private func touchSurface(layout: BandLayout, geometry: BandGeometry,
                              emptyBand: @escaping (CGPoint) -> Bool) -> some View {
        BandHoldSurface(enabled: bandMenu != nil) { point in
            held(at: point, geometry: geometry, emptyBand: emptyBand)
        }
            .contentShape(Rectangle())
            .gesture(taps(layout: layout, geometry: geometry))
            .simultaneousGesture(pinch(geometry: geometry), including: settings.pinchToZoom ? .all : .none)
            .accessibilityElement()
            .accessibilityIdentifier("bandSurface")
            .accessibilityLabel("Band")
            .accessibilityHint(settings.tapToTune ? "Tap to tune the active slice, drag to move the band"
                                                  : "Drag to move the band")
    }

    /// A tap on a flag's frequency: the number pad, or with the knob in a
    /// sheet chosen, the sheet for that slice.
    private func openFrequency(_ sliceId: Int, tuning: BandTuningModel) {
        if settings.dialKind == .sheetKnob {
            guard let entry = slices.entries.first(where: { $0.id == sliceId }), slices.isTunable(entry) else {
                return
            }
            tuning.openDialSheet(sliceId: sliceId)
        } else {
            tuning.openPad(sliceId: sliceId)
        }
    }

    /// One drag: what it moves is settled where the finger came down (a
    /// flag or passband of a slice this phone may change, with drag to
    /// tune on, else the band) and stays so until it lifts.
    private func drag(layout: BandLayout, geometry: BandGeometry, entries: [BandSlicesModel.Entry],
                      placements: [FlagPlacement]) -> some Gesture {
        DragGesture(minimumDistance: TuneGestures.dragThresholdPoints)
            .updating($dragging) { _, state, _ in
                state = true
            }
            .onChanged { value in
                dragChanged(start: value.startLocation, translation: value.translation, location: value.location,
                            layout: layout, geometry: geometry, entries: entries, placements: placements)
            }
            .onEnded { value in
                dragEnded(translation: value.translation, predicted: value.predictedEndTranslation)
            }
    }

    /// The drag so far, from wherever it was seen: the band's own drag, or
    /// the recorder's strip handing over one that begins at the right edge.
    private func dragChanged(start: CGPoint, translation: CGSize, location: CGPoint, layout: BandLayout,
                             geometry: BandGeometry, entries: [BandSlicesModel.Entry], placements: [FlagPlacement]) {
        // While the band menu is open the finger that opened it moves nothing.
        guard !pinching, !menuOpen || dragger.target != nil else {
            return
        }
        if dragKind == .undecided {
            dragKind = swipeBegins(start: start, translation: translation, layout: layout) ? .swipe : .band
        }
        if dragKind == .swipe {
            if let origin = swipes?.drag?.origin {
                swipes?.move(SwipeShortcuts.inward(origin, translation))
            }
            return
        }
        if dragger.target == nil { tuningStart &+= 1 }
        dragger.changed(from: start, translation: translation.width,
                        rise: translation.height, geometry: geometry, entries: entries,
                        placements: placements, band: band, slices: slices, dragToTune: settings.dragToTune,
                        layout: layout, display: display)
        // The frequency under the finger, for the cursor readout.
        band.cursorHz = geometry.hz(forX: Double(location.x))
    }

    private func dragEnded(translation: CGSize, predicted: CGSize) {
        let kind = dragKind
        dragKind = .undecided
        if kind == .swipe {
            if let swipes, let origin = swipes.drag?.origin {
                swipes.end(distance: SwipeShortcuts.inward(origin, translation),
                           predicted: SwipeShortcuts.inward(origin, predicted),
                           reduceMotion: reduceMotion)
            }
            return
        }
        dragger.ended(slices: slices)
        band.cursorHz = nil
    }

    /// A drag cancelled before it ended: its swipe springs back.
    private func dragCancelled() {
        if dragKind != .undecided {
            if dragKind == .swipe {
                swipes?.cancel(reduceMotion: reduceMotion)
            }
            dragKind = .undecided
        }
    }

    /// The edge zone under the recorder's strip (spec 11.3): a drag that
    /// starts there and heads in is the band's, as it would be with no strip
    /// over it, so the edge opens what it is set to, or with the edge Off
    /// moves the band. Every other drag on the strip moves time.
    private func stripEdge(layout: BandLayout, geometry: BandGeometry, entries: [BandSlicesModel.Entry],
                           placements: [FlagPlacement]) -> DsrStripEdge {
        let foot = PttButton.frame(bandSize: layout.size, leadingInset: leadingInset).minY
            - SwipeShortcuts.aboveControls
        let origin: (CGPoint) -> SwipeOrigin? = { [leadingInset, trailingInset] start in
            SwipeShortcuts.edgeOrigin(start: start, bandSize: layout.size, zoneFoot: foot,
                                      leadingInset: leadingInset, trailingInset: trailingInset)
        }
        return DsrStripEdge(
            inZone: { origin($0) != nil },
            claims: { start, translation in
                origin(start).map { SwipeShortcuts.claims($0, translation: translation) } ?? false
            },
            changed: { start, translation, location in
                dragChanged(start: start, translation: translation, location: location, layout: layout,
                            geometry: geometry, entries: entries, placements: placements)
            },
            ended: { translation, predicted in
                dragEnded(translation: translation, predicted: predicted)
            },
            cancelled: { dragCancelled() })
    }

    /// The band menu is open.
    private var menuOpen: Bool { bandMenu?.wrappedValue != nil }

    /// The hold has fired: a finger down for ``BandMenuHit/holdSeconds``
    /// that stayed within the drag threshold. On empty band, with no
    /// pinch, drag or menu under way, it opens the band menu where the
    /// finger came down, after a light tap; elsewhere the touch is left
    /// to the flag, spot or label under it, the drag, the tap or the pinch,
    /// as before.
    private func held(at point: CGPoint, geometry: BandGeometry, emptyBand: (CGPoint) -> Bool) -> Bool {
        guard !pinching, !menuOpen, dragger.target == nil, emptyBand(point) else {
            return false
        }
        bandMenu?.wrappedValue = BandMenuAnchor(point: point, frequencyHz: geometry.hz(forX: Double(point.x)))
        return true
    }

    /// What a drag is, settled as it first moves.
    private enum DragKind {
        case undecided
        case swipe
        case band
    }

    /// A drag that starts in a live edge zone and heads in begins its
    /// swipe; any other is the band's (spec 11.3: 18 points at each edge,
    /// ending above PTT; Off gives the edge back to the band).
    private func swipeBegins(start: CGPoint, translation: CGSize, layout: BandLayout) -> Bool {
        guard let swipes else {
            return false
        }
        let foot = PttButton.frame(bandSize: layout.size, leadingInset: leadingInset).minY
            - SwipeShortcuts.aboveControls
        guard let origin = SwipeShortcuts.edgeOrigin(start: start, bandSize: layout.size,
                                                     zoneFoot: foot, leadingInset: leadingInset,
                                                     trailingInset: trailingInset),
              SwipeShortcuts.claims(origin, translation: translation), swipes.begin(origin) else {
            return false
        }
        swipes.move(SwipeShortcuts.inward(origin, translation))
        return true
    }

    /// A tap tunes at once whenever a double tap would do the same thing;
    /// it waits to rule out a double tap only when the two differ.
    private func taps(layout: BandLayout, geometry: BandGeometry) -> AnyGesture<Void> {
        let action = settings.doubleTapAction
        let single = SpatialTapGesture(count: 1).onEnded { value in
            // In the recorder's past a tap tunes as live, and plays the
            // active slice from the picture's top when it is not playing
            // yet, at the frequency the tap tuned it to.
            let tuned = tap(atX: value.location.x, geometry: geometry)
            if let dsr, let tuned, layout.waterfall.contains(value.location) {
                dsr.tapWaterfall(pointsDown: Double(value.location.y - layout.waterfall.minY), hz: tuned)
            }
        }
        let double = SpatialTapGesture(count: 2).onEnded { value in
            doubleTap(action, atX: value.location.x, geometry: geometry)
        }
        switch settings.tapHandling {
        case .none, .singleAtOnce:
            return AnyGesture(single.map { _ in () })
        case .doubleOnly:
            return AnyGesture(double.map { _ in () })
        case .doubleThenSingle:
            return AnyGesture(double.exclusively(before: single).map { _ in () })
        }
    }

    /// The band zooms with the fingers as they spread or close, at once,
    /// from the band as it was when the pinch began (D74).
    private func pinch(geometry: BandGeometry) -> some Gesture {
        MagnifyGesture()
            .onChanged { value in
                // Two fingers are a pinch, never a hold (``held(at:geometry:emptyBand:)``).
                if !pinching { tuningStart &+= 1 }
                let start = pinchStart ?? geometry
                pinchStart = start
                pinching = true
                pinched(value, from: start)
            }
            .onEnded { value in
                pinching = false
                pinched(value, from: pinchStart ?? geometry, ended: true)
                pinchStart = nil
            }
    }

    /// The span is kept for the next launch once the fingers lift, not at
    /// each step of the pinch.
    private func pinched(_ value: MagnifyGesture.Value, from start: BandGeometry, ended: Bool = false) {
        guard value.magnification > 0 else {
            return
        }
        // Fingers spreading close in: the span shrinks by their spread.
        let about = start.hz(forX: Double(value.startLocation.x))
        band.requestView(TuneGestures.zoomed(start, by: 1 / Double(value.magnification), aboutHz: about,
                                             spanLimits: spanLimits), byHand: ended)
    }

    /// The frequency the tap tuned the active slice to, nil when it tuned nothing.
    @discardableResult
    private func tap(atX x: CGFloat, geometry: BandGeometry) -> Double? {
        // The lift that ends the hold opening the band menu tunes nothing.
        guard !menuOpen else {
            return nil
        }
        if foreign.openNote != nil {
            // A touch on the band closes an open note, and tunes nothing.
            foreign.openNote = nil
            return nil
        }
        guard settings.tapToTune, let active = slices.active else {
            return nil
        }
        let hz = TuneGestures.tapped(atX: x, geometry: geometry, snap: settings.snapTapToStep,
                                     stepHz: snapStep(active))
        if slices.isTunable(active) { tuningStart &+= 1 }
        slices.tap(to: hz)
        return slices.isTunable(active) ? hz : nil
    }

    /// Tune writes to the active slice, even with tap-to-tune off; Center
    /// asks for a new view, as zoom does, and retunes nothing.
    private func doubleTap(_ action: TuneGestures.DoubleTapAction, atX x: CGFloat, geometry: BandGeometry) {
        guard !menuOpen else {
            return
        }
        let step = slices.active.flatMap { snapStep($0) }
        switch TuneGestures.doubleTapped(action, atX: x, geometry: geometry, snap: settings.snapTapToStep,
                                         stepHz: step) {
        case .tune(let hz):
            tuningStart &+= 1
            slices.tap(to: hz)
        case .view(let view):
            tuningStart &+= 1
            band.requestView(view, byHand: true)
        case nil:
            break
        }
    }

    private func snapStep(_ active: BandSlicesModel.Entry) -> Double? {
        BandDrag.snapStep(active, catalog: band.catalog)
    }

    private func zoom(by factor: Double, geometry: BandGeometry) {
        tuningStart &+= 1
        let about = slices.active?.slice.frequencyHz ?? geometry.centerHz
        band.requestView(TuneGestures.zoomed(geometry, by: factor, aboutHz: about, spanLimits: spanLimits),
                         byHand: true)
    }

    private var spanLimits: ClosedRange<Double> {
        band.spanLimits(sampleRateHz: slices.active?.sampleRateHz)
    }
}

/// The band's touch surface, which times the hold that opens the band
/// menu (R-IOS-57, DC6) with UIKit's long press: a finger down for
/// ``BandMenuHit/holdSeconds`` that moves less than
/// ``BandMenuHit/moveLimitPoints``. A SwiftUI drag cannot time it: a drag
/// reports nothing while the finger is still, so on the iPad a still
/// finger's hold was first seen as it lifted, too late to open anything
/// (no menu on any iPad pan). The long press fires at the half second
/// whether the finger moves or not, alongside the band's taps, pinch and
/// drags, and never takes their touches.
private struct BandHoldSurface: UIViewRepresentable {
    /// Off while the band has no band menu (the flag pictures).
    var enabled: Bool
    /// The hold fired at this point on the band; true when it opened the
    /// band menu, which then gets the light tap.
    let held: (CGPoint) -> Bool

    func makeCoordinator() -> Coordinator {
        Coordinator()
    }

    func makeUIView(context: Context) -> UIView {
        let view = UIView()
        view.backgroundColor = .clear
        let hold = UILongPressGestureRecognizer(target: context.coordinator, action: #selector(Coordinator.fired(_:)))
        hold.minimumPressDuration = BandMenuHit.holdSeconds
        hold.allowableMovement = BandMenuHit.moveLimitPoints
        // The band's own taps, pinch and drags keep every touch.
        hold.cancelsTouchesInView = false
        hold.delaysTouchesBegan = false
        hold.delaysTouchesEnded = false
        hold.delegate = context.coordinator
        view.addGestureRecognizer(hold)
        context.coordinator.hold = hold
        return view
    }

    func updateUIView(_ view: UIView, context: Context) {
        context.coordinator.held = held
        context.coordinator.hold?.isEnabled = enabled
    }

    @MainActor
    final class Coordinator: NSObject, UIGestureRecognizerDelegate {
        var held: ((CGPoint) -> Bool)?
        weak var hold: UILongPressGestureRecognizer?
        /// As DialHaptics' detent: a light impact, woken at the touch so it is not late.
        private let haptic = UIImpactFeedbackGenerator(style: .light)

        @objc func fired(_ recognizer: UILongPressGestureRecognizer) {
            guard recognizer.state == .began, let view = recognizer.view else {
                return
            }
            if held?(recognizer.location(in: view)) == true {
                haptic.impactOccurred()
            }
        }

        func gestureRecognizer(_ recognizer: UIGestureRecognizer, shouldReceive touch: UITouch) -> Bool {
            haptic.prepare()
            return true
        }

        func gestureRecognizer(_ recognizer: UIGestureRecognizer,
                               shouldRecognizeSimultaneouslyWith other: UIGestureRecognizer) -> Bool {
            true
        }
    }
}

/// Other devices' slices' labels at the foot of the spectrum, each centred
/// on its line and kept inside the band, with the open one's note above it.
private struct ForeignLabels: View {
    @ObservedObject var foreign: ForeignSlicesModel
    let layout: BandLayout
    let geometry: BandGeometry

    var body: some View {
        ForEach(foreign.entries) { other in
            let lineX = geometry.x(forHz: other.slice.frequencyHz)
            if lineX >= 0, lineX <= Double(geometry.size.width) {
                let top = layout.strip.minY - ForeignSliceLabel.aboveFoot
                ForeignLabelPlacement(centreX: CGFloat(lineX), bandWidth: geometry.size.width, y: top) {
                    ForeignSliceLabel(entry: other, open: foreign.openNote == other.id) {
                        foreign.openNote = foreign.openNote == other.id ? nil : other.id
                    }
                }
                if foreign.openNote == other.id {
                    let x = ForeignSliceMarkers.labelX(centreX: CGFloat(lineX), labelWidth: ForeignSliceLabel.noteWidth,
                                                       bandWidth: geometry.size.width)
                    // Hung above the label: a frame of no height, its
                    // content standing up from its foot.
                    ForeignSliceLabel.Note(entry: other)
                        .fixedSize()
                        .frame(width: ForeignSliceLabel.noteWidth, height: 0, alignment: .bottom)
                        .offset(x: x, y: top - 6)
                        .allowsHitTesting(false)
                }
            }
        }
    }
}

/// Places a label centred on `centreX` and kept inside the band, once its
/// own width is known (``ForeignSliceMarkers/labelX(centreX:labelWidth:bandWidth:)``).
private struct ForeignLabelPlacement<Label: View>: View {
    let centreX: CGFloat
    let bandWidth: CGFloat
    let y: CGFloat
    @ViewBuilder let label: () -> Label

    @State private var width: CGFloat = 0

    var body: some View {
        label()
            .background(GeometryReader { proxy in
                Color.clear
                    .onAppear { width = proxy.size.width }
                    .onChange(of: proxy.size.width) { _, next in width = next }
            })
            .offset(x: ForeignSliceMarkers.labelX(centreX: centreX, labelWidth: width, bandWidth: bandWidth), y: y)
            .opacity(width > 0 ? 1 : 0)
    }
}

/// Redraws its content whenever what the flags have open changes.
private struct ObservingControls<Content: View>: View {
    @ObservedObject var controls: FlagControls
    @ViewBuilder let content: () -> Content

    var body: some View {
        content()
    }
}

/// The open step menu, under its flag's step, over a clear layer whose tap
/// closes it.
struct StepMenuLayer: View {
    /// The layer's two parts, drawn apart: the clear layer under the
    /// band's drag, the menu over it, so a drag on the menu never moves
    /// the band.
    enum Part {
        case catcher
        case menu
    }

    @ObservedObject var tuning: BandTuningModel
    let flags: [(BandSlicesModel.Entry, FlagPlacement)]
    let bandWidth: CGFloat
    var large = false
    var part: Part

    /// Where the menu hangs from the flag: under its frequency, its right
    /// edge on the frequency's (the redrawn flag has its step in the X/RIT
    /// panel, so the menu opens from the dial alone).
    static func origin(flag rect: CGRect, bandWidth: CGFloat, large: Bool) -> CGPoint {
        let step = FlagMetrics(large: large).frequency().offsetBy(dx: rect.minX, dy: rect.minY)
        let x = step.maxX - TuneStepMenu.width
        return CGPoint(x: min(max(x, 4), max(4, bandWidth - TuneStepMenu.width - 4)),
                       y: step.maxY + FlagPopoverLayer.belowButton)
    }

    var body: some View {
        if !tuning.stepMenuFromDial, let id = tuning.stepMenuSliceId, let rect = flags.first(where: { $0.0.id == id })?.1.rect {
            switch part {
            case .catcher:
                Color.black.opacity(0.001)
                    .contentShape(Rectangle())
                    .onTapGesture { tuning.closeStepMenu() }
                    .accessibilityLabel("Close the step menu")
                    .accessibilityAddTraits(.isButton)
            case .menu:
                let origin = Self.origin(flag: rect, bandWidth: bandWidth, large: large)
                TuneStepMenu(tuning: tuning, sliceId: id)
                    .offset(x: origin.x, y: origin.y)
            }
        }
    }
}

/// The open number pad at the foot of the band, over a clear layer whose
/// tap closes it.
/// Draws the dial only while no flag has a menu or panel open.
private struct DialGate<Content: View>: View {
    let controls: FlagControls?
    @ViewBuilder let content: () -> Content

    var body: some View {
        if let controls {
            Observing(controls: controls, content: content)
        } else {
            content()
        }
    }

    private struct Observing: View {
        @ObservedObject var controls: FlagControls
        @ViewBuilder let content: () -> Content

        var body: some View {
            if controls.open == nil {
                content()
            }
        }
    }
}

private struct PadLayer: View {
    @ObservedObject var tuning: BandTuningModel

    var body: some View {
        if let pad = tuning.pad {
            ZStack(alignment: .bottom) {
                Color.black.opacity(0.001)
                    .contentShape(Rectangle())
                    .onTapGesture { tuning.closePad() }
                    .accessibilityLabel("Close the number pad")
                    .accessibilityAddTraits(.isButton)
                FrequencyPad(model: pad)
                    .padding(8)
            }
        }
    }
}
