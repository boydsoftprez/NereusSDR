// NereusSDR for iOS: the iPad's applet column on its side: the analog S-meter at its head, then Band Stack, RX, then TX with the amp and tuner
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-25: Roundtable plan Task 19, the Roundtable applet second after
// the S-Meter (movable), the column one scroll with the room's box pinned
// at its foot while the applet is in view, and widened to the room list
// plus the room. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable fix wave: the applet's place in the scroll is
// kept only as whether its box is pinned, so a scroll frame no longer
// redraws the column. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 19, the optional Recordings panel under the
//   S-Meter.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 34, the Log panel under the S-Meter, with PTT and
//   Log contact over the keyboard. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Station logbook plan Task 34, Spot beside Log contact.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-27: The Roundtable box that pins no longer lets itself go again without end.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import SwiftUI

/// The applet column (spec section 5.6 item 1, D30, picture 18): with the
/// iPad on its side, one column on the band's right like the desktop's main
/// window. The analog S-meter heads it; under it Roundtable (spec 11.4,
/// second unless moved), Band Stack, then RX and then TX (with the amp and
/// tuner), all in one scroll. RX and TX are the phone's panels, laid in the column
/// instead of sliding over the band. While the Roundtable applet is in
/// view its box is pinned at the column's foot. Widened, the column is
/// Roundtable's room list beside the room. The toolbar's corner button
/// hides the column and brings it back. The Recordings panel, when this
/// iPad turns it on in Setup > Recording settings, sits under the S-meter
/// and pushes the rest down the scroll. So does the Log panel, above it,
/// while Logbook settings have it on.
struct AppletColumn: View {
    @ObservedObject var main: MainScreenModel
    @ObservedObject var rx: RxPanelModel
    @ObservedObject var transmit: TransmitModel
    /// Opens the Radio tab, where an amplifier or tuner is set up.
    var openRadio: () -> Void = {}
    var openSettings: () -> Void = {}
    /// Opens Setup's Band Stack page.
    var openBandStackSetup: () -> Void = {}
    /// Roundtable's applet; nil leaves it out.
    let roundtable: RoundtableAppletConfig?
    /// The Recordings panel, shown while this iPad turns it on; nil leaves it out.
    let recordings: RecordingsAppletConfig?
    /// The Log panel; nil leaves it out.
    let log: LogPanelConfig?

    @State private var roundtablePosition: Int
    @StateObject private var roomScroll = RoundtableRoomScroll()
    @State private var viewportHeight: CGFloat = 0
    /// The applet fills enough of the column for its box to pin. Kept as
    /// a Bool, not the applet's frame: the frame moves on every scroll
    /// frame, and a write of it would redraw the whole column each time.
    @State private var appletInView = false
    /// Where the applet sits in the scroll, held where a write redraws nothing.
    @State private var appletPlace = AppletPlace()
    @State private var footHeight: CGFloat = 0
    /// The panel's field that takes the typing.
    @State private var logField: String?
    /// Each press of Log contact in the foot over the keyboard.
    @State private var logPresses = 0
    @State private var spotPresses = 0
    /// The column's foot on the screen, where the keyboard's top is measured.
    @State private var columnFoot: CGFloat = 0
    @Environment(\.keyboardTop) private var keyboardTop

    init(main: MainScreenModel, openRadio: @escaping () -> Void = {}, openSettings: @escaping () -> Void = {},
         openBandStackSetup: @escaping () -> Void = {}, roundtable: RoundtableAppletConfig? = nil,
         recordings: RecordingsAppletConfig? = nil, log: LogPanelConfig? = nil) {
        self.main = main
        rx = main.rx
        transmit = main.transmit
        self.openRadio = openRadio
        self.openSettings = openSettings
        self.openBandStackSetup = openBandStackSetup
        self.roundtable = roundtable
        self.recordings = recordings
        self.log = log
        _roundtablePosition = State(initialValue: roundtable?.settings.roundtableAppletPosition
                                    ?? AppletOrder.roundtableDefault)
    }

    static let width = IPadLayout.columnWidth
    /// Widened: the room list and the room (the board's).
    static let wideWidth: CGFloat = 640
    /// The column's scroll, for where the applet and its messages are.
    nonisolated static let space = "appletColumn"

    private var wide: Bool { roundtable?.wide.wrappedValue ?? false }

    /// The applets in the scroll. The Recordings panel's place is always
    /// there with a config; the panel draws nothing while it is off.
    private var order: [AppletKind] {
        let kinds = AppletOrder.order(roundtableAt: roundtablePosition, recordings: recordings != nil, log: log != nil)
        return roundtable == nil ? kinds.filter { $0 != .roundtable } : kinds
    }

    private var pinned: Bool {
        guard let roundtable, roundtable.roundtable.room != nil, !roundtable.roundtable.askingFirstRun,
              roundtable.roundtable.coreReason == nil else {
            return false
        }
        return appletInView
    }

    /// How much of the column the keyboard covers while the Log panel is typed in.
    private var covered: CGFloat { log == nil || logField == nil ? 0 : max(0, columnFoot - keyboardTop) }

    var body: some View {
        Group {
            if wide, let roundtable {
                RoundtableWideApplet(roundtable: roundtable.roundtable, transmit: transmit, slices: main.slices,
                                     stationCallsign: roundtable.stationCallsign,
                                     toggleWide: { roundtable.wide.wrappedValue = false },
                                     firstRunNoteSeen: roundtable.firstRunNoteSeen,
                                     askFirstRun: roundtable.askFirstRun,
                                     linkUp: roundtable.linkUp, panLevel: roundtable.panLevel)
            } else {
                column
            }
        }
        .frame(width: wide ? Self.wideWidth : Self.width)
        .frame(maxHeight: .infinity, alignment: .top)
        .background(ChromeColours.panel)
        .overlay(alignment: .leading) {
            Rectangle().fill(ChromeColours.panelEdge).frame(width: 1)
        }
        .onAppear { syncSlice() }
        .onChange(of: main.slices.activeSliceId) { syncSlice() }
        .accessibilityElement(children: .contain)
        .accessibilityLabel("Applets")
        .accessibilityIdentifier("appletColumn")
    }

    private var column: some View {
        ScrollViewReader { reader in
            ScrollView {
                VStack(spacing: 0) {
                    ForEach(order, id: \.self) { kind in
                        applet(kind, reader: reader)
                    }
                }
            }
            .coordinateSpace(name: Self.space)
            .safeAreaInset(edge: .bottom, spacing: 0) {
                if covered > 0, let log {
                    LogPanelFoot(config: log, log: { logPresses += 1 }, spot: { spotPresses += 1 })
                        .padding(.bottom, covered)
                } else if pinned, let roundtable {
                    RoundtableAppletFoot(roundtable: roundtable.roundtable, transmit: transmit, scroll: roomScroll,
                                         stationCallsign: roundtable.stationCallsign,
                                         jump: { id in withAnimation { reader.scrollTo(id, anchor: .center) } },
                                         toEnd: {
                                             withAnimation {
                                                 reader.scrollTo(RoundtableRoomView.endId, anchor: .bottom)
                                             }
                                         })
                        .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { footHeight = $0 }
                        .onDisappear { footHeight = 0 }
                }
            }
            // Outside the foot, so that it is the whole column's height. Inside, a box that
            // pinned took its own room off this, was let go for that and pinned again, in
            // one layout that never ended.
            .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { height in
                viewportHeight = height
                placeApplet()
            }
            .overlay {
                // The column scrolls both panels, so it shows their number pad.
                ValuePadLayer(pad: rx.pad ?? transmit.pad)
            }
            .onGeometryChange(for: CGFloat.self) { $0.frame(in: .global).maxY } action: { columnFoot = $0 }
            .onChange(of: log?.request ?? 0) {
                withAnimation { reader.scrollTo(LogPanel.id, anchor: .top) }
            }
            // The form comes up from under the keyboard, and then each field that is still under it.
            .onChange(of: covered > 0) { _, covers in
                if covers {
                    withAnimation { reader.scrollTo(LogPanel.id, anchor: .top) }
                }
            }
            .onChange(of: logField) { before, field in
                if before != nil, let field, covered > 0 {
                    withAnimation { reader.scrollTo(field) }
                }
            }
            .onChange(of: roundtable?.scrollRequest ?? 0) {
                withAnimation { reader.scrollTo(RoundtableApplet.id, anchor: .top) }
            }
        }
    }

    @ViewBuilder
    private func applet(_ kind: AppletKind, reader: ScrollViewProxy) -> some View {
        switch kind {
        case .sMeter:
            AnalogSMeter(model: main.sMeter)
        case .log:
            if let log {
                LogPanel(log, hasForm: true, asks: EntrySheet.Asks(callsign: log.request, log: logPresses, spot: spotPresses),
                         footIsApart: covered > 0, typingIn: { logField = $0 })
                    .id(LogPanel.id)
            }
        case .recordings:
            if let recordings {
                RecordingsApplet(recordings)
                    .id(RecordingsApplet.id)
            }
        case .roundtable:
            if let roundtable {
                // Counted without the Recordings panel, as the setting keeps it.
                let position = AppletOrder.clamped(roundtablePosition)
                RoundtableApplet(roundtable: roundtable.roundtable, transmit: transmit, slices: main.slices,
                                 stationCallsign: roundtable.stationCallsign, wide: false,
                                 toggleWide: { roundtable.wide.wrappedValue = true },
                                 moveUp: position > 0 ? { move(to: position - 1) } : nil,
                                 moveDown: position < AppletOrder.lastPosition ? { move(to: position + 1) } : nil,
                                 embedding: RoundtableRoomEmbedding(reader: reader, scroll: roomScroll, space: Self.space,
                                                                    visibleHeight: viewportHeight
                                                                        - (covered > 0 ? covered : pinned ? footHeight : 0)),
                                 firstRunNoteSeen: roundtable.firstRunNoteSeen, askFirstRun: roundtable.askFirstRun,
                                 linkUp: roundtable.linkUp, panLevel: roundtable.panLevel)
                    .id(RoundtableApplet.id)
                    .onGeometryChange(for: CGRect.self) { $0.frame(in: .named(Self.space)) } action: { frame in
                        appletPlace.frame = frame
                        placeApplet()
                    }
            }
        case .bandStack:
            BandStackApplet(model: main.controls(for: main.toolbarPan).bandStack, width: Self.width, scrolls: false,
                            openSetup: openBandStackSetup)
        case .rx:
            RxPanel(model: rx, sliceColour: main.sliceColour, width: nil, scrolls: false)
        case .tx:
            TxPanel(transmit: transmit, accessories: main.accessories, micLevel: main.micLevel, modes: main.modes,
                    meters: main.band.catalog?.meters, openRadio: openRadio, width: nil, scrolls: false,
                    modMonitor: main.modMonitor, ssbModMonitor: main.ssbModMonitor, take: main.take, openSettings: openSettings)
        }
    }

    /// Writes whether the box pins only when that changes.
    private func placeApplet() {
        let now = RoundtableAppletFoot.boxPinned(applet: appletPlace.frame, viewportHeight: viewportHeight)
        if now != appletInView {
            appletInView = now
        }
    }

    private func move(to position: Int) {
        let clamped = AppletOrder.clamped(position)
        roundtablePosition = clamped
        roundtable?.settings.roundtableAppletPosition = clamped
    }

    private func syncSlice() {
        if let roundtable {
            roundtable.roundtable.activeSliceId = main.slices.activeSliceId.map(Int64.init)
        }
    }
}

/// The Roundtable applet's frame in the column's scroll: a reference, so
/// the scroll writing it each frame redraws nothing (``AppletColumn``).
final class AppletPlace {
    var frame: CGRect = .zero
}
