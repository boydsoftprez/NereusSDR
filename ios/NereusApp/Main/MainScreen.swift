// NereusSDR for iOS: the main screen for listening: the toolbar, the band edge to edge, the RX panel and the sound notice
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-19: iPhone Roundtable ruler and listener reports. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: Roundtable plan Task 17, the Roundtable line on each flag and
// the Roundtable sheet over the band, with the hold PTT and the dial strip.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable plan Task 18, Roundtable's tags on the band and the
// swipes from its edges, the panels following the finger from the swipe's
// side. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable plan Task 19, the iPad's Roundtable applet in the
// column: the flag line scrolls to it, the tab bar's swipe widens it, the
// phone's sheet with the column hidden, and the first run as a form sheet.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable fix wave: the swipes' model is a @StateObject, made
// once when the screen makes its own. J.J. Boyd (KG4VCF), AI-assisted via
// Claude Code.
// 2026-11-03: Overlay redesign D21 to D27: a tag or another slice's flag line views a
// frequency without tuning; the sheet, the applet or a panel over the pan shows it.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-03: Overlay redesign D18: the band's Roundtable card and tags keep off
// the button column. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-05: The Roundtable sheet is told its full height on this band.
// J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-16: Recording plan Task 16, each flag's Record and Play on the band.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 17, the playing bar's All recordings… and
// Recording settings… open their pages. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 18, the round VOICE beside PTT and the voice
// keyer's messages over the pan. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 19, the iPad column's Recordings panel.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: VOICE goes above PTT while the thumbwheel's step box is beside it.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: Pan 1 shows only the recorder strip's LIVE, not the band's own
// look-back LIVE over it. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: Tools > Voice Keyer's switch takes VOICE off the main screen.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: PR 808 design calls, on a sideways phone VOICE sits above
//   PTT and zoom left of the time strip. J.J. Boyd (KG4VCF), AI-assisted
//   via Claude Code.
// 2026-11-17: PR 808 sheet overlap: VOICE gives way to what the band has
//   open (a flag's menu or panel, the number pad, a step menu, the dial's
//   sheet, SAVE's panel, a drop sheet), and SAVE's panel is drawn over PTT
//   and VOICE. JJ's call: while a sheet, flag menu or panel is open the dial
//   and its step box wait and PTT stays over it and keys; sheets end above
//   PTT (pttClearance); the band's button column gives way to a flag's
//   panel. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: PR 808 part 2: sideways, the dBm scale's arrows give way to
//   a flag's panel, which takes the whole band there. J.J. Boyd (KG4VCF),
//   AI-assisted via Claude Code.
// 2026-11-19: SAVE's panel names the active slice, whose sound it saves
//   (JJ's phone run of PR 808). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-18: The Roundtable sheet sits where its handle was let go, never under its
// smallest height, and opens again there. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-11-18: The sheet's top edge goes to the band, which hides whole what the edge
// would cut. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-12-26: An open RX or TX panel hides the band under it from VoiceOver.
// J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 32, LOG beside VOICE, or in the button block sideways, and the entry sheet it opens.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 34, LOG and logging on an iPad: the Log panel, or the entry card over the band.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Station logbook plan Task 34, the transmit gauges beside the logging card, and its Spot.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import NereusBand
import NereusMirror
import SwiftUI

/// The Panadapter tab (R-IOS-11, spec section 5.1, D7, D11): the toolbar,
/// then the band edge to edge with its flags, markers, touches and zoom.
/// The RX panel slides in over the band from the left, with a dimmed band
/// behind it that closes it on a tap. The speaker's tap opens the Sound
/// panel from its button (D77); the link dot opens connection diagnostics.
/// When headphones go away the sound
/// pauses and the band shows the notice (D68); the whole notice is the tap
/// that plays the band on the speaker.
///
/// The toolbar's Pan 1 and Display drop their sheets under the toolbar
/// over the band (D73); a tap outside the open sheet closes it, and so
/// does a cover coming up over the band (link lost, radio off, offline),
/// so the cover's words never sit under a sheet. Under a cover the band
/// fades almost away, so nothing from it reads behind the cover's words.
///
/// Sideways it is the same layout turned: the toolbar with the Core's name
/// in the middle, the band across the whole width, the panel inside the
/// camera's side.
///
/// On an iPad and on the phone held sideways the desktop's button column
/// sits at the band's top-left (R-IOS-58, DC7, DC8, ``BandButtonColumn``):
/// its menus and the Display pill open beside it, and the PTT and the keyed
/// meters keep just right of what it has out.
///
/// On an iPad (spec section 5.6, D30, D31) the RX and TX panels don't slide
/// in: on its side they sit in the applet column on the band's right, under
/// the analog S-meter, and upright in three columns below the band
/// (``IPadLayout``). The toolbar, flags, band plan, PTT and tabs are the
/// phone's.
///
/// With more than one pan open on the iPad the band's place is the
/// ``PanStack`` (R-IOS-59, DC9): each pan with its own band, column, pill
/// and band menu, the toolbar following the pan last touched. The PTT,
/// the keyed meters, the panels and the sheets stay over the whole stack.
///
/// A flag's Roundtable line opens the Roundtable sheet over the band (spec
/// 11.3): half height, full height, below the keyed gauges while keyed,
/// and above a 92-point strip with PTT and the dial when a dial is on.
/// While it is open PTT is press and hold, and closing it lets go.
///
/// On a phone, a swipe in from the band's left or right edge, or up from
/// the tab bar, opens what Setup maps it to (spec 11.3, S1): the RX or TX
/// panel follow the finger in from the swipe's side and spring back from a
/// short drag; the Roundtable sheet opens as the flag line opens it. A
/// swipe back on the dimmed band, or a tap there, closes a panel. Nothing
/// swipes while a sheet or panel is up, and the TX panel opened by a swipe
/// never keys: opening it sends nothing.
struct MainScreen: View {
    @ObservedObject var app: AppModel
    @ObservedObject var main: MainScreenModel
    /// Transmit: the PTT, the TX panel and the keyed view.
    @ObservedObject private var transmit: TransmitModel
    /// The iPad's open pans.
    @ObservedObject private var panStack: PanStackModel
    @ObservedObject private var roundtable: RoundtableModel
    @Environment(\.bandOnScreen) private var bandOnScreen
    /// The connection's covers over the band: the link lost, the radio off,
    /// the phone offline, and back on the air. Nil where no flow runs (tests).
    let flow: ConnectionFlow?
    /// The phone has no network: the link chip says Offline.
    let offline: Bool
    /// Switches to the Setup tab.
    let openSetup: () -> Void
    /// Switches to the Radio tab.
    let openRadio: () -> Void
    /// The toolbar's link dot opens the same destination as Tools.
    let openPerformance: () -> Void
    let openTransmitSettings: () -> Void
    /// The playing bar's All recordings… (Tools > Recordings) and Recording
    /// settings… (Setup > Recording settings).
    let openAllRecordings: () -> Void
    let openRecordingSettings: () -> Void
    /// VOICE's All settings › and an empty message: Tools > Voice Keyer.
    let openVoiceKeyer: () -> Void

    @State private var rxPanelOpen: Bool
    @State private var txPanelOpen: Bool
    @State private var soundPanelOpen = false
    /// VOICE's M1 to M8 over the pan.
    @State private var voicePanelOpen = false
    @Environment(\.uprightBandWidth) private var uprightBandWidth
    /// LOG's entry sheet, or on an iPad the entry card over the band.
    @State private var logOpen = false
    /// Where the iPad's entry card is on the band.
    @State private var logCard = CGRect.null
    /// The card's layer that said so: only that one takes it back.
    @State private var logCardLayer: UUID?
    /// This phone shows LOG (Logbook settings).
    @State private var logShown: Bool
    /// This iPad shows the Log panel (Logbook settings).
    @State private var logPanelShown: Bool
    /// Each press of LOG that goes to the Log panel in the column.
    @State private var logRequest = 0
    @State private var sheet: OpenSheet?
    /// The Display pill's open tab, kept while the sheet closes and opens.
    @State private var displayTab: DisplayPillTab = .spectrum
    /// The Display pill's row a finger holds: only it draws while held (spec DC4).
    @State private var displayPeek: String?
    /// The band menu a hold on empty band opened, where it opened (DC6).
    @State private var bandMenu: BandMenuAnchor?
    /// On an iPad on its side, the applet column shows (its corner button).
    @State private var columnShown: Bool
    /// What the band's button column has open beside it, on the iPad and
    /// sideways (R-IOS-58, DC7, DC8).
    @State private var columnMenu: BandColumnMenu?
    /// The button column is folded to its one button.
    @State private var columnFolded = false
    /// With more than one pan, the pan whose column has `columnMenu` open.
    @State private var columnPan: PanIdentity
    /// With more than one pan, the pans below Pan 1 whose column is folded.
    @State private var foldedPans: Set<PanIdentity> = []
    /// The pan the band menu opened on.
    @State private var bandMenuPan: PanIdentity = .first
    /// The column's frames on the band, the PTT and keyed meters keep clear of.
    @State private var columnBoxes: [CGRect] = []
    /// The band's size, for the PTT's place.
    @State private var bandSize: CGSize = .zero
    /// Where the PTT was when transmitting began, held until unkey
    /// (``PttLatch``). Held, not watched: only the views that place the PTT
    /// redraw as it changes.
    @State private var pttHold = PttLatchHold()
    /// The Roundtable sheet, open at this height, or closed.
    @State private var roundtableSheet: RoundtableSheet.Detent?
    /// The sheet's smallest height as it last laid out (one station row showing).
    @State private var roundtableSmallest: CGFloat = 0
    /// The sheet is up on a viewed frequency: a lost read closes it (D27).
    @State private var viewingInSheet = false
    /// An iPad with the column hidden shows your own frequency in the panel (D24).
    @State private var roundtablePanelOwn = false
    /// Where the keyed gauges end on the band, while keyed.
    @State private var gaugesFoot: CGFloat?
    @State private var reportObstacles: [CGRect] = []
    @State private var firstRunNoteSeen: Bool
    /// The arrangement the screen took last (an iPad's column, or not).
    @State private var layoutNow: IPadLayout = .phone
    /// The applet column widened to Roundtable's room list plus the room.
    @State private var roundtableWide = false
    /// Bumped to scroll the column to the Roundtable applet.
    @State private var appletScrollRequest = 0
    /// The first-run question in a form sheet (an iPad).
    @State private var firstRunForm = false
    /// Told each press and release of the hold PTT (the UI tests' record).
    private let holdObserver: ((PttHold.Action) -> Void)?
    /// The Panadapter tab's swipes, shared with the root's tab bar.
    @StateObject private var swipes: SwipeShortcutModel
    /// The swipes act here (the phone's root); off in pictures and tests that host the screen alone.
    private let swipesOn: Bool
    /// Where each panel sits and the side it slid in from: the toolbar's
    /// sides unless a swipe opened it from the other.
    @State private var rxPanelSide = HorizontalEdge.leading
    @State private var rxPanelEntry = Edge.leading
    @State private var txPanelSide = HorizontalEdge.trailing
    @State private var txPanelEntry = Edge.trailing
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.horizontalSizeClass) private var widthClass
    @Environment(\.keyboardRoom) private var keyboardRoom

    /// `rxPanelOpen` and `txPanelOpen` open the screen with that panel out,
    /// `sheet` with that sheet open.
    init(app: AppModel, main: MainScreenModel, flow: ConnectionFlow? = nil, rxPanelOpen: Bool = false,
         txPanelOpen: Bool = false, sheet: OpenSheet? = nil, displayTab: DisplayPillTab? = nil,
         columnShown: Bool? = nil, columnMenu: BandColumnMenu? = nil, columnPan: PanIdentity = .first,
         roundtableSheet: RoundtableSheet.Detent? = nil, holdObserver: ((PttHold.Action) -> Void)? = nil,
         swipes: SwipeShortcutModel? = nil, roundtableWide: Bool = false,
         openSetup: @escaping () -> Void = {}, openRadio: @escaping () -> Void = {},
         openPerformance: @escaping () -> Void = {}, openTransmitSettings: @escaping () -> Void = {},
         openAllRecordings: @escaping () -> Void = {}, openRecordingSettings: @escaping () -> Void = {},
         openVoiceKeyer: @escaping () -> Void = {}) {
        self.app = app
        self.main = main
        transmit = main.transmit
        panStack = main.panStack
        _columnPan = State(initialValue: columnPan)
        roundtable = app.roundtable
        _roundtableSheet = State(initialValue: roundtableSheet)
        _roundtableWide = State(initialValue: roundtableWide)
        _firstRunNoteSeen = State(initialValue: app.phoneSettings.roundtableFirstRunNoteSeen)
        self.holdObserver = holdObserver
        // Made once for this screen when the root shares none (pictures, tests).
        _swipes = StateObject(wrappedValue: swipes ?? SwipeShortcutModel(settings: app.phoneSettings))
        swipesOn = swipes != nil
        _txPanelOpen = State(initialValue: txPanelOpen)
        self.flow = flow
        self.openSetup = openSetup
        self.openRadio = openRadio
        self.openPerformance = openPerformance
        self.openTransmitSettings = openTransmitSettings
        self.openAllRecordings = openAllRecordings
        self.openRecordingSettings = openRecordingSettings
        self.openVoiceKeyer = openVoiceKeyer
        offline = flow?.offline ?? false
        _rxPanelOpen = State(initialValue: rxPanelOpen)
        _sheet = State(initialValue: sheet)
        // The layout comes back as it was left; a test's picture may name its own.
        let kept = app.phoneSettings
        _displayTab = State(initialValue: displayTab ?? kept.displayPillTab)
        _logShown = State(initialValue: kept.logButtonShown)
        _logPanelShown = State(initialValue: kept.logPanelShown)
        _columnShown = State(initialValue: columnShown ?? kept.appletColumnShown)
        _columnFolded = State(initialValue: kept.buttonColumnFolded)
        _foldedPans = State(initialValue: Set(kept.foldedPanColumns.map(PanIdentity.init(number:))))
        _columnMenu = State(initialValue: columnMenu)
    }

    var body: some View {
        GeometryReader { proxy in
            let layout = IPadLayout.arrangement(horizontal: widthClass, size: proxy.size, keyboardRoom: keyboardRoom)
            let sideways = proxy.size.width > proxy.size.height + keyboardRoom
            Group {
                switch layout {
                case .phone:
                    VStack(spacing: 0) {
                        toolbar(sideways: sideways, layout: layout)
                        ConnectionSummaryRow(app: app)
                        band(sideways: sideways, leadingInset: proxy.safeAreaInsets.leading,
                             trailingInset: proxy.safeAreaInsets.trailing, column: sideways, phone: true)
                    }
                case .column:
                    // The iPad on its side (D30): the band on the left, the applet column on the right.
                    VStack(spacing: 0) {
                        toolbar(sideways: true, layout: layout)
                        ConnectionSummaryRow(app: app)
                        HStack(spacing: 0) {
                            band(sideways: true, leadingInset: 0, trailingInset: 0, column: true)
                            if columnShown {
                                AppletColumn(main: main, openRadio: openRadio, openSettings: openTransmitSettings,
                                             openBandStackSetup: { app.phoneNavigation?.openPage(.bandStack) },
                                             roundtable: roundtable.available ? appletConfig : nil,
                                             recordings: RecordingsAppletConfig(model: app.recordingsApplet,
                                                                                settings: app.phoneSettings,
                                                                                openAll: openAllRecordings,
                                                                                openSettings: openRecordingSettings),
                                             log: logPanelShown ? logConfig : nil)
                                    .transition(.move(edge: .trailing))
                            }
                        }
                    }
                case .frontPanel:
                    // The iPad upright (D31): the band the whole width, the applets below it.
                    VStack(spacing: 0) {
                        toolbar(sideways: false, layout: layout)
                        ConnectionSummaryRow(app: app)
                        band(sideways: false, leadingInset: 0, trailingInset: 0, column: true)
                        FrontPanelColumns(main: main, openRadio: openRadio, openSettings: openTransmitSettings,
                                          openBandStackSetup: { app.phoneNavigation?.openPage(.bandStack) },
                                          log: logPanelShown ? logConfig : nil)
                            .frame(height: IPadLayout.frontPanelHeight(underToolbar: proxy.size.height - Toolbar.height))
                    }
                }
            }
            .onAppear { main.setBandSideways(sideways) }
            .onChange(of: sideways) { main.setBandSideways(sideways) }
            .onChange(of: layout, initial: true) { _, now in layoutNow = now }
        }
        .environment(\.roundtableInColumn, appletInColumn)
        .onChange(of: appletInColumn) { _, inColumn in
            if inColumn {
                // The applet shows the room: the phone's sheet gives way to it.
                roundtableSheet = nil
                viewingInSheet = false
                roundtablePanelOwn = false
            } else {
                roundtableWide = false
            }
        }
        .onChange(of: roundtable.askingFirstRun) { _, asking in
            if !asking {
                firstRunForm = false
            }
        }
        .sheet(isPresented: $firstRunForm) {
            // On an iPad the first-run question is a form sheet in the middle of the screen (spec 11.4).
            RoundtableFirstRunSheet(roundtable: roundtable, callsign: app.freedv.callsign,
                                    grid: app.freedv.gridSquare, coversPtt: true) {
                firstRunForm = false
                setFirstRunNoteSeen(true)
            }
            .background(RoundtableColours.ground)
        }
        .background(ChromeColours.bar.ignoresSafeArea())
        .background {
            // On a view of its own: one view holds one sheet.
            Color.clear.sheet(isPresented: Binding { logOpen && !layoutNow.isIPad } set: { logOpen = $0 }) { LogEntryHost(app: app, holdObserver: holdObserver) }
        }
        .onReceive(app.phoneSettings.objectWillChange.receive(on: RunLoop.main)) { _ in
            logShown = app.phoneSettings.logButtonShown
            logPanelShown = app.phoneSettings.logPanelShown
        }
        // The panel in the column has the form: what was typed in the card is in it.
        .onChange(of: logInPanel) { _, inPanel in
            if inPanel {
                logOpen = false
            }
        }
        // One thing open over the band at a time: the card gives way, and keeps what was typed.
        .onChange(of: overBand) { _, over in
            if over, layoutNow.isIPad {
                logOpen = false
            }
        }
        // Diversity..., from a flag's more menu.
        .modifier(FlagDiversitySheet(controls: main.flagControls, app: app))
        .animation(reduceMotion ? nil : .easeOut(duration: 0.22), value: rxPanelOpen)
        .animation(reduceMotion ? nil : .easeOut(duration: 0.22), value: txPanelOpen)
        .animation(reduceMotion ? nil : .easeOut(duration: 0.22), value: columnShown)
        .onAppear {
            swipes.attach(tuning: main.tuning, flagControls: main.flagControls)
        }
        .onChange(of: panelsUp, initial: true) { _, up in
            if swipesOn {
                swipes.panelsUp = up
            }
        }
        .onChange(of: swipes.opened) { _, opened in
            if swipesOn, let opened {
                open(opened)
            }
        }
        .onChange(of: rxPanelOpen) { _, open in
            if !open {
                // Closed, the panel goes back to the toolbar's side.
                rxPanelSide = .leading
                rxPanelEntry = .leading
            }
        }
        .onChange(of: txPanelOpen) { _, open in
            if !open {
                txPanelSide = .trailing
                txPanelEntry = .trailing
            }
        }
    }

    private func toolbar(sideways: Bool, layout: IPadLayout) -> some View {
        Toolbar(app: app, main: main, sideways: sideways, rxPanelOpen: $rxPanelOpen,
                txPanelOpen: $txPanelOpen, soundPanelOpen: $soundPanelOpen, sheet: $sheet, offline: offline,
                openRadio: openRadio, openPerformance: openPerformance,
                layout: layout, columnShown: $columnShown)
    }

    /// The keyed gauges and transmit's notices. Under a cover (LINK LOST
    /// and the others) they fade with the band, so the cover's words, which
    /// already say the Core stops transmitting on its own, read alone.
    @ViewBuilder
    private func keyedOverlay(sideways: Bool, avoid: [CGRect], movedPtt: CGRect?, heldPtt: Bool = false,
                              leadingInset: CGFloat = 0, trailingInset: CGFloat = 0) -> some View {
        // Every pan's band has its tuning, so the dial is the one Setup chose.
        let dialKind = app.phoneSettings.dialKind
        let overlay = KeyedOverlay(transmit: transmit, accessories: main.accessories, keyedMeters: main.keyedMeters,
                                   take: main.take, meters: main.band.catalog?.meters,
                                   showsStrip: main.band.settings.bandPlanStrip,
                                   spectrumShare: main.band.shownSpectrumShare, sideways: sideways,
                                   avoid: avoid, movedPtt: movedPtt, heldPtt: heldPtt,
                                   leadingInset: leadingInset, trailingInset: trailingInset, dialKind: dialKind,
                                   zoomBesideStrip: sideways && !layoutNow.isIPad, card: logCard,
                                   gaugesFoot: { foot in gaugesFoot = foot },
                                   reportObstacles: layoutNow.isIPad ? nil : { frames in reportObstacles = frames })
        if let flow {
            overlay.modifier(BandUnderCover(flow: flow) {})
        } else {
            overlay
        }
    }

    /// The band and everything over it. `column` puts the desktop's button
    /// column at its top-left (the iPad, and the phone held sideways); the
    /// PTT and the keyed meters then keep just right of what it has out.
    /// `phone` says the phone's own arrangement, which has LOG as a round button upright.
    private func band(sideways: Bool, leadingInset: CGFloat, trailingInset: CGFloat, column: Bool,
                      phone: Bool = false) -> some View {
        // With the column LOG is a row of the button block, but for while a menu of it needs the room.
        // With the iPad's pans stacked it is in Pan 1's block, whose height is its pan's.
        let stacked = column && panStack.open.count > 1
        let blockHeight = stacked
            ? (bandSize.height - CGFloat(panStack.open.count - 1)) / CGFloat(panStack.open.count) : bandSize.height
        // Zoom may stand at the left of a low pan's foot: the block is then wider with LOG, not longer.
        let logWide = stacked && BandColumnLayout.logMeets(
            DialLayer.controlFrames(kind: app.phoneSettings.dialKind,
                                    waterfall: BandLayout(size: CGSize(width: bandSize.width, height: blockHeight), scale: 1,
                                                          showsStrip: main.band.settings.bandPlanStrip,
                                                          spectrumShare: main.band.shownSpectrumShare).waterfall,
                                    sideways: sideways, trailingInset: sideways ? trailingInset : 0, uprightWidth: uprightBandWidth),
            bandHeight: blockHeight, leadingInset: sideways ? leadingInset : 0)
        let logRow = column && logShown
            && !BandColumnLayout.logWaits(bandHeight: blockHeight, menuOpen: columnMenu != nil && (!stacked || columnPan == .first), wide: logWide)
        let rxDrag = panelDrag(.rxPanel)
        let txDrag = panelDrag(.txPanel)
        let rxSide = rxDrag.map { Self.side($0.origin) } ?? rxPanelSide
        let txSide = txDrag.map { Self.side($0.origin) } ?? txPanelSide
        let pttHome = PttButton.frame(bandSize: bandSize, leadingInset: sideways ? leadingInset : 0)
        let boxes = column ? columnBoxes : []
        // LOG never moves PTT: it keeps the place it has without LOG.
        let pttBoxes = logRow ? BandColumnLayout.withoutLog(boxes, bandHeight: blockHeight) : boxes
        let logBlock = logRow ? BandColumnLayout.frame(bandHeight: blockHeight, leadingInset: leadingInset,
                                                       folded: columnFolded, log: true, wide: logWide) : .null
        let pttAt = BandColumnLayout.pttFrame(home: pttHome, avoid: pttBoxes)
        let pttMoved = pttAt != pttHome
        // With the column, the PTT also keeps off a flag's words (R-IOS-58):
        // Pan 1's alone, or with the iPad's pans stacked those of the pan at
        // the foot, where the PTT sits, moved down by that pan's top.
        let footPan = panStack.open.last ?? .first
        let pttFlags = column ? (stacked ? main.controls(for: footPan).band.slices : main.slices) : nil
        let pttFlagsTop = stacked
            ? BandColumnLayout.panTop(index: panStack.open.count - 1, count: panStack.open.count,
                                      bandHeight: bandSize.height)
            : 0
        // While keyed the PTT stays where it was when transmitting began,
        // whatever the flags do, so the tap that unkeys lands on it (DC15 as
        // amended, the manager's ruling 2026-10-25 for JJ's veto; PttLatch);
        // the keyed meters keep clear of it there.
        // It never moves past the band's right edge.
        let keyed = transmit.ptt.transmitting
        let pttMaxX = bandSize.width - (sideways ? trailingInset : 0) - PttButton.inset
        // Two columns of four where one does not fit (DC14); the chip keeps right of them.
        // A drop sheet is open over the band (with the column, Display is the pill instead).
        let sheetOver = sheet.map { !(column && $0 == .display) } ?? false
        let columnWidth = BandColumnLayout.columnWidth(
            columns: columnFolded || (stacked && !logRow) ? 1 : BandColumnLayout.columns(bandHeight: blockHeight, log: logRow, wide: logWide))
        // An open RX or TX panel dims the band, and a tap there only closes
        // the panel. What is under it is hidden from VoiceOver with it: slice
        // A's flag answered in place of TUNE and AMP over it. The link lost
        // cover still reads.
        let panelUp = rxPanelOpen || txPanelOpen
        let panelSide = txPanelOpen ? txSide : rxSide
        let panelInset: CGFloat = !sideways ? 0 : panelSide == .leading ? leadingInset : trailingInset
        return ZStack(alignment: .topLeading) {
            // The swipes act on every layout; on an iPad both edges start Off (spec 11.4, S2).
            if stacked {
                PanStack(stack: panStack) { pan in
                    stackedPan(pan, sideways: sideways, leadingInset: sideways ? leadingInset : 0,
                               trailingInset: sideways ? trailingInset : 0, foot: pan == footPan, sheetOver: sheetOver,
                               log: logRow && pan == .first,
                               ptt: pan == footPan ? pttAt.offsetBy(dx: 0, dy: -pttFlagsTop) : nil)
                }
                .hiddenUnderPanel(panelUp)
            } else {
                bandLayers(main.controls(for: .first), sideways: sideways, leadingInset: sideways ? leadingInset : 0,
                           trailingInset: sideways ? trailingInset : 0, swipesHere: swipesOn,
                           buttonColumnFolded: column ? columnFolded : nil, savePanelHere: false, sheetOver: sheetOver,
                           roundtableEdge: roundtableEdge(sideways: sideways, leadingInset: sideways ? leadingInset : 0,
                                                          trailingInset: sideways ? trailingInset : 0),
                           ptt: pttAt)
                .hiddenUnderPanel(panelUp)
            }
            GeometryReader { proxy in
                if let audio = app.audio {
                    SoundNotice(audio: audio, sideways: sideways, bandSize: proxy.size,
                                showsStrip: main.band.settings.bandPlanStrip,
                                spectrumShare: main.band.shownSpectrumShare)
                }
            }
            .hiddenUnderPanel(panelUp)
            if let devices = main.devices {
                SeveralDevicesLayers(devices: devices, slices: main.slices, take: main.take,
                                     showsStrip: main.band.settings.bandPlanStrip,
                                     spectrumShare: main.band.shownSpectrumShare, sideways: sideways,
                                     leadingInset: sideways ? leadingInset : 0)
                .hiddenUnderPanel(panelUp)
            }
            PttPlace(flags: pttFlags, flagsTop: pttFlagsTop, home: pttHome, boxes: pttBoxes, keyed: keyed,
                     maxX: pttMaxX, hold: pttHold) { placed, held in
                let moved = placed != pttHome
                keyedOverlay(sideways: sideways, avoid: boxes + (moved ? [placed] : []), movedPtt: moved ? placed : nil,
                             heldPtt: held, leadingInset: sideways ? leadingInset : 0,
                             trailingInset: sideways ? trailingInset : 0)
                    .hiddenUnderPanel(panelUp)
            }
            SharingChip(subscriber: main.subscriber, transmit: transmit)
            .padding(.top, 6)
            .padding(.leading, 8 + (sideways ? leadingInset : 0)
                     + (column ? BandColumnLayout.origin + columnWidth : 0))
            .hiddenUnderPanel(panelUp)
            GeometryReader { proxy in
                SessionNoteCard(session: app.longSession, sideways: sideways, bandSize: proxy.size,
                                showsStrip: main.band.settings.bandPlanStrip,
                                spectrumShare: main.band.shownSpectrumShare)
            }
            .allowsHitTesting(false)
            .hiddenUnderPanel(panelUp)
            if column && !stacked {
                // A flag's panel spans the band: the column gives way while it is open (PR 808).
                ColumnGate(flags: main.controls(for: .first).flagControls) {
                BandButtonColumn(pan: .first, open: $columnMenu, folded: $columnFolded, main: main,
                                 displayTab: $displayTab, leadingInset: sideways ? leadingInset : 0,
                                 trailingInset: sideways ? trailingInset : 0,
                                 openSetup: {
                                     columnMenu = nil
                                     openSetup()
                                 }, onSetupDefaults: { tab, pan in
                                     columnMenu = nil
                                     openDescribedPage(tab.setupPageId, scope: .pan(pan))
                                 }, onOpenPage: { pageId in
                                     columnMenu = nil
                                     openDescribedPage(pageId)
                                 }, onOpen: { pan in
                                     app.phoneNavigation?.followDisplayPan(pan)
                                 }, pttHold: pttHold, underPanel: panelUp, openLog: logRow ? { openLog() } : nil)
                    .environment(\.displayPeek, $displayPeek)
                }
            }
            // With the column, Display is its pill, never the drop sheet. Under PTT,
            // which stays and keys while a sheet is open (JJ, PR 808).
            if let sheet, !(column && sheet == .display) {
                Color.black.opacity(0.001)
                    .contentShape(Rectangle())
                    .onTapGesture { self.sheet = nil }
                    .accessibilityLabel("Close the sheet")
                    .accessibilityAddTraits(.isButton)
                    .hiddenUnderPanel(panelUp)
                dropped(sheet)
                    .environment(\.displayPeek, $displayPeek)
                    .frame(maxWidth: sideways ? DropSheet<EmptyView, EmptyView>.sidewaysWidth : .infinity)
                    .padding(.top, 4)
                    // It ends above PTT, which stays and keys while it is open (JJ, PR 808).
                    .padding(.bottom, PttButton.sheetClearance)
                    .padding(.horizontal, 8)
                    .padding(.leading, sideways ? leadingInset : 0)
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                    .hiddenUnderPanel(panelUp)
                    .transition(.opacity)
            }
            if roundtableSheet == nil || dialStrip {
                // With the Roundtable sheet open and a dial on, PTT stays here, in the strip, press and hold.
                // This one holds the PTT's place while keyed; the one above reads it.
                PttPlace(flags: pttFlags, flagsTop: pttFlagsTop, home: pttHome, boxes: pttBoxes, keyed: keyed,
                         maxX: pttMaxX, hold: pttHold, updatesHold: true) { placed, _ in
                    let underPanel = panelUp && !keyed
                        && Self.panelCovers(placed, side: panelSide, inset: panelInset, bandWidth: bandSize.width)
                    // Moved by an offset, not by its leading padding: padding
                    // past the safe area's width made the band wider than it was
                    // offered, which narrowed the band, moved the flags and so
                    // moved the PTT back, without end (DialShotTests on a Pro Max
                    // sideways with the thumbwheel). An offset leaves the band's
                    // size alone.
                    PttButton(transmit: transmit, linkUp: pttLinkUp,
                              mode: roundtableSheet == nil ? .tap : .hold(diameter: PttButton.diameter),
                              holdObserver: holdObserver)
                        .offset(x: placed.minX - pttHome.minX)
                        .padding(.leading, PttButton.inset + (sideways ? leadingInset : 0))
                        .padding(.bottom, roundtableSheet == nil ? PttButton.bottomInset
                                 : (DialLayer.stripHeight - PttButton.diameter) / 2)
                        .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottomLeading)
                        // Beside an open panel PTT stays; under one it would key
                        // for a control over it. While keyed it stays anywhere,
                        // to unkey.
                        .hiddenUnderPanel(underPanel)
                    if roundtableSheet == nil {
                        // VOICE beside PTT, centred on it (recording design 6.6). With the
                        // thumbwheel on, its step box sits beside PTT, so VOICE goes above PTT.
                        // Switched off on Tools > Voice Keyer, it is not drawn and PTT and
                        // the step box keep their places, as before VOICE.
                        VoiceButtonGate(settings: app.phoneSettings) { wheelOn in
                            let above = voiceAbove(ptt: placed, wheelOn: wheelOn, sideways: sideways, logBlock: logBlock,
                                                   flags: pttFlags, flagsTop: pttFlagsTop)
                            // VOICE came with PR 797 and floats with PTT: it gives way to
                            // what the band has open, so it never covers a panel or menu.
                            let footControls = main.controls(for: footPan)
                            BandOpenGate(flags: footControls.flagControls, tuning: footControls.tuning,
                                         dsr: footPan == .first ? app.dsr : nil, covered: sheetOver) {
                                VoiceButton(model: app.voiceKeyer) { voicePanelOpen = true }
                                    .offset(x: placed.minX - pttHome.minX)
                                    .padding(.leading, PttButton.inset + (sideways ? leadingInset : 0)
                                             + (above ? (PttButton.diameter - VoiceButton.diameter) / 2
                                                : PttButton.diameter + VoiceButton.gap))
                                    .padding(.bottom, PttButton.bottomInset
                                             + (above ? PttButton.diameter + VoiceButton.gap
                                                : (PttButton.diameter - VoiceButton.diameter) / 2))
                                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottomLeading)
                                    .hiddenUnderPanel(panelUp)
                            }
                        }
                    }
                }
            }
            if phone && !sideways {
                // LOG just past VOICE, or in the row above the thumbwheel (logbook design
                // 9.2). As VOICE, it gives way to what the band has open.
                let controls = main.controls(for: .first)
                BandOpenGate(flags: controls.flagControls, tuning: controls.tuning, dsr: app.dsr, covered: sheetOver) {
                    LogButtonLayer(settings: app.phoneSettings, inputs: logInputs(ptt: pttHome), action: openLog)
                        .hiddenUnderPanel(panelUp)
                }
            }
            if !stacked {
                // SAVE's panel at the band's foot, over PTT and VOICE: nothing floats
                // over it (PR 808). With the iPad's pans stacked it stays on Pan 1's band.
                DsrSaveLayer(model: app.dsr, slices: main.slices, trailingInset: sideways ? trailingInset : 0)
                    .hiddenUnderPanel(panelUp)
            }
            // A spot's details or a badge's list, over PTT and under the covers.
            SpotLayer.Popups(spots: app.spots, sideways: sideways)
                .padding(.trailing, sideways ? trailingInset : 0)
                .hiddenUnderPanel(panelUp)
            if let anchor = bandMenu, !stacked {
                // Over PTT, as a spot's details are; a tap off it closes it.
                BandMenuLayer(anchor: anchor, display: main.display, scale: main.bandScale, pan: main.pan,
                              sideways: sideways, leadingInset: sideways ? leadingInset : 0,
                              trailingInset: sideways ? trailingInset : 0, ptt: pttMoved ? pttAt : nil,
                              close: { bandMenu = nil },
                              openDisplay: {
                                  bandMenu = nil
                                  sheet = .display
                              })
                    .hiddenUnderPanel(panelUp)
            }
            if let detent = roundtableSheet {
                GeometryReader { proxy in
                    let place = Self.roundtablePlace(bandHeight: proxy.size.height, detent: detent,
                                                     gaugesFoot: transmit.ptt.transmitting ? gaugesFoot : nil,
                                                     dialStrip: dialStrip, smallest: roundtableSmallest)
                    RoundtableSheet(roundtable: roundtable, transmit: transmit, slices: main.slices,
                                    detent: Binding(get: { roundtableSheet ?? .half },
                                                    set: { roundtableSheet = $0 }),
                                    bandHeight: proxy.size.height,
                                    dialOn: dialStrip, linkUp: pttLinkUp,
                                    fullHeight: Self.roundtablePlace(bandHeight: proxy.size.height, detent: .full,
                                                                     gaugesFoot: nil, dialStrip: dialStrip).height,
                                    stationCallsign: app.freedv.callsign, stationGrid: app.freedv.gridSquare,
                                    firstRunNoteSeen: firstRunNoteSeenBinding,
                                    close: closeRoundtable, back: { toggleRoundtable(target: .own) },
                                    holdObserver: holdObserver,
                                    askFirstRun: layoutNow.isIPad ? { firstRunForm = true } : nil,
                                    panLevel: panLevel,
                                    lastDragged: Binding(get: { app.roundtableSheetDragged },
                                                         set: { app.roundtableSheetDragged = $0 }),
                                    smallestChanged: { roundtableSmallest = $0 })
                        .frame(maxWidth: sideways ? Self.roundtableSidewaysWidth : .infinity)
                        .frame(height: place.height)
                        .padding(.leading, sideways ? leadingInset : 0)
                        .offset(y: place.top)
                        .frame(maxWidth: .infinity, alignment: sideways ? .trailing : .center)
                }
                .padding(.trailing, sideways ? trailingInset : 0)
                .hiddenUnderPanel(panelUp)
                .transition(.move(edge: .bottom))
            }
            if showsRoundtablePopover {
                RoundtableFrequencyPopover(roundtable: roundtable, slices: main.slices, transmit: transmit,
                                           stationCallsign: app.freedv.callsign, linkUp: pttLinkUp, panLevel: panLevel,
                                           firstRunNoteSeen: firstRunNoteSeenBinding,
                                           askFirstRun: { firstRunForm = true },
                                           onTune: { hz, family in
                                               guard !transmit.onAirAnywhere else { return }
                                               main.slices.tune(toHz: hz, family: family)
                                               closeRoundtable()
                                           }, onSwitch: { offer in
                                               main.slices.switchVoice(offer, transmitting: transmit.onAirAnywhere) {
                                                   if roundtable.isViewing { returnToOwn() }
                                               }
                                           }, onBack: { toggleRoundtable(target: .own) }, onClose: closeRoundtable)
                    .padding(.vertical, Self.roundtablePopoverInset)
                    .padding(.trailing, Self.roundtablePopoverTrailing)
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .trailing)
                    .hiddenUnderPanel(panelUp)
            }
            if let flow {
                LinkLostBanner(flow: flow, mirror: app.mirror, devices: main.devices)
            }
            if logOpen, layoutNow.isIPad, !phone, bandSize.width > 0 {
                // LOG's card, over what covers the band too: a contact is logged with the link lost.
                PttPlace(flags: pttFlags, flagsTop: pttFlagsTop, home: pttHome, boxes: pttBoxes, keyed: keyed,
                         maxX: pttMaxX, hold: pttHold) { placed, _ in
                    LogCardLayer(app: app, pans: logPans, band: bandSize, ptt: placed, boxes: boxes,
                                 voice: logVoice(ptt: placed, sideways: sideways, logBlock: logBlock, flags: pttFlags, flagsTop: pttFlagsTop),
                                 rather: DialLayer.controlFrames(kind: app.phoneSettings.dialKind, waterfall: logWaterfall,
                                                                 sideways: sideways, uprightWidth: uprightBandWidth),
                                 meters: logMeters(boxes, movedPtt: placed != pttHome ? placed : nil, sideways: sideways),
                                 keyed: keyed, linkUp: pttLinkUp, holdObserver: holdObserver,
                                 placed: { layer, frame in
                                     if !frame.isNull || layer == logCardLayer {
                                         logCard = frame
                                         logCardLayer = layer
                                     }
                                 }) {
                        logOpen = false
                    }
                }
            }
            if !logOpen, !logInPanel, !overBand, bandSize.width > 0 {
                // What was logged, with its Undo, once the form is gone.
                PttPlace(flags: pttFlags, flagsTop: pttFlagsTop, home: pttHome, boxes: pttBoxes, keyed: keyed,
                         maxX: pttMaxX, hold: pttHold) { placed, _ in
                    let controls = DialLayer.controlFrames(kind: app.phoneSettings.dialKind, waterfall: logWaterfall, sideways: sideways,
                                                           trailingInset: sideways ? trailingInset : 0, uprightWidth: uprightBandWidth)
                    let recorder = DsrStripPlace(waterfall: logWaterfall, trailingInset: sideways ? trailingInset : 0, avoid: controls)
                    let meters = logMeters(boxes, movedPtt: placed != pttHome ? placed : nil, sideways: sideways)
                    LogMessageLayer(model: app.logEntry, pans: logPans, band: bandSize,
                                    never: boxes + reportObstacles + [logBlock, placed, logVoice(ptt: placed, sideways: sideways, logBlock: logBlock, flags: pttFlags, flagsTop: pttFlagsTop)],
                                    meters: meters, keyed: keyed,
                                    rather: controls + [recorder.strip, recorder.map, logScale]
                                        + (phone && !sideways ? [logRound(ptt: placed)] : []),
                                    leadingInset: sideways ? leadingInset : 0, trailingInset: sideways ? trailingInset : 0)
                }
            }
            if voicePanelOpen {
                // VOICE's messages over the pan; a tap off them closes them.
                ChromeColours.scrim
                    .contentShape(Rectangle())
                    .onTapGesture { voicePanelOpen = false }
                    .transition(.opacity)
                    .accessibilityLabel("Close the voice keyer")
                    .accessibilityAddTraits(.isButton)
                    .hiddenUnderPanel(panelUp)
                VoiceKeyerPanel(model: app.voiceKeyer, take: main.take, close: { voicePanelOpen = false },
                                openPage: openVoiceKeyer)
                    .frame(maxWidth: sideways ? DropSheet<EmptyView, EmptyView>.sidewaysWidth : .infinity)
                    .padding(.leading, sideways ? leadingInset : 0)
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottom)
                    .hiddenUnderPanel(panelUp)
                    .transition(.move(edge: .bottom))
            }
            if rxPanelOpen || txPanelOpen || rxDrag != nil || txDrag != nil {
                let drag = rxDrag ?? txDrag
                let closeSide = txPanelOpen || txDrag != nil ? txSide : rxSide
                ChromeColours.scrim
                    .contentShape(Rectangle())
                    .onTapGesture {
                        rxPanelOpen = false
                        txPanelOpen = false
                    }
                    // A swipe back toward the panel's side closes it too.
                    .simultaneousGesture(DragGesture(minimumDistance: TuneGestures.dragThresholdPoints)
                        .onEnded { value in
                            if Self.swipesBack(value.translation, panelSide: closeSide) {
                                rxPanelOpen = false
                                txPanelOpen = false
                            }
                        })
                    .opacity(drag.map { min(1, $0.distance / TxPanel.width) } ?? 1)
                    .transition(.opacity)
                    .accessibilityLabel(txPanelOpen ? "Close the TX panel" : "Close the RX panel")
                    .accessibilityAddTraits(.isButton)
            }
            if txPanelOpen || txDrag != nil {
                // Opening this panel, by its button or a swipe, sends nothing: it never keys.
                HStack(spacing: 0) {
                    if txSide == .trailing {
                        Spacer(minLength: 0)
                    }
                    TxPanel(transmit: transmit, accessories: main.accessories, micLevel: main.micLevel, modes: main.modes, meters: main.band.catalog?.meters, openRadio: {
                        txPanelOpen = false
                        openRadio()
                    }, modMonitor: main.modMonitor, ssbModMonitor: main.ssbModMonitor, take: main.take, openSettings: openTransmitSettings)
                        .padding(txSide == .trailing ? .trailing : .leading,
                                 sideways ? (txSide == .trailing ? trailingInset : leadingInset) : 0)
                        .background(ChromeColours.panel)
                        .overlay(alignment: txSide == .trailing ? .leading : .trailing) {
                            Rectangle().fill(ChromeColours.panelEdge).frame(width: 1)
                        }
                        .shadow(color: .black.opacity(0.6), radius: 14)
                    if txSide == .leading {
                        Spacer(minLength: 0)
                    }
                }
                // Keep the pinned keys and scroll body in the same moving drawer geometry.
                .geometryGroup()
                .offset(x: Self.followOffset(txDrag, side: txSide,
                                             width: TxPanel.width + (sideways ? max(leadingInset, trailingInset) : 0)))
                .transition(.move(edge: txPanelEntry))
            }
            if rxPanelOpen || rxDrag != nil {
                HStack(spacing: 0) {
                    if rxSide == .trailing {
                        Spacer(minLength: 0)
                    }
                    RxPanel(model: main.rx, sliceColour: main.sliceColour)
                        .padding(rxSide == .leading ? .leading : .trailing,
                                 sideways ? (rxSide == .leading ? leadingInset : trailingInset) : 0)
                        .background(ChromeColours.panel)
                        .overlay(alignment: rxSide == .leading ? .trailing : .leading) {
                            Rectangle().fill(ChromeColours.panelEdge).frame(width: 1)
                        }
                        .shadow(color: .black.opacity(0.6), radius: 14)
                    if rxSide == .leading {
                        Spacer(minLength: 0)
                    }
                }
                .offset(x: Self.followOffset(rxDrag, side: rxSide,
                                             width: RxPanel.width + (sideways ? max(leadingInset, trailingInset) : 0)))
                .transition(.move(edge: rxPanelEntry))
            }
        }
        .coordinateSpace(name: BandColumnLayout.space)
        .environment(\.logInColumn, logRow)
        .environment(\.logActivations, app.logStudy.activations)
        .environment(\.logIsWide, logWide)
        // Sheets and panels over the band end above PTT (JJ, PR 808).
        .environment(\.pttClearance, PttButton.sheetClearance)
        .onGeometryChange(for: CGSize.self) { $0.size } action: { bandSize = $0 }
        .onPreferenceChange(BandColumnFrameKey.self) { columnBoxes = $0 }
        .clipped()
        .ignoresSafeArea(edges: sideways ? .horizontal : [])
        // A sheet or a panel opening closes the band menu and the column's menu
        // (the Roundtable sheet is one of the sheets).
        .onChange(of: sheet != nil || rxPanelOpen || txPanelOpen || roundtableSheet != nil) { _, covered in
            if covered {
                bandMenu = nil
                columnMenu = nil
            }
        }
        // One open thing at a time (DC6, DC7): the band menu, a column menu, a flag's menu.
        .onChange(of: bandMenu != nil) { _, opened in
            if opened {
                columnMenu = nil
            }
        }
        .onChange(of: columnMenu) { _, menu in
            if menu != nil {
                bandMenu = nil
                main.flagControls.close()
            }
        }
        .onReceive(main.flagControls.$open) { flag in
            if flag != nil {
                columnMenu = nil
                if layoutNow.isIPad {
                    logOpen = false
                }
            }
        }
        // With the column, the toolbar's Display and the band menu's Display
        // settings... open the pill beside it (DC7, DC8).
        .onChange(of: sheet) { _, opened in
            if column, opened == .display {
                openPillInColumn()
            }
        }
        .onChange(of: column) { _, shown in
            if shown {
                if sheet == .display {
                    openPillInColumn()
                }
            } else {
                if columnMenu == .display {
                    sheet = .display
                }
                columnMenu = nil
            }
        }
        .onAppear {
            if column, sheet == .display {
                openPillInColumn()
            }
        }
        // A pan closing takes its open menu and band menu with it.
        .onChange(of: panStack.open) { closedFrom, open in
            if !open.contains(columnPan) || open.count < 2 && columnPan != .first {
                columnMenu = nil
                columnPan = .first
            }
            if !open.contains(bandMenuPan) || open.count < 2 && bandMenuPan != .first {
                bandMenu = nil
                bandMenuPan = .first
            }
            // Only a pan closing forgets its fold: a kept one waits for its pan to open.
            foldedPans.subtract(Set(closedFrom).subtracting(open))
        }
        .onChange(of: displayTab) { _, tab in app.phoneSettings.displayPillTab = tab }
        .onChange(of: columnShown) { _, shown in app.phoneSettings.appletColumnShown = shown }
        .onChange(of: columnFolded) { _, folded in app.phoneSettings.buttonColumnFolded = folded }
        .onChange(of: foldedPans) { _, pans in app.phoneSettings.foldedPanColumns = Set(pans.map(\.number)) }
        .animation(reduceMotion ? nil : .easeOut(duration: 0.22), value: roundtableSheet)
        .onChange(of: roundtableSheet == nil) { _, closed in
            if closed {
                // Closing the sheet lets go of a held PTT.
                transmit.releaseHeldPtt()
            }
        }
        // D27: a read lost closes the view and says so. The panel goes with the read.
        .onChange(of: roundtable.lostReads) { _, _ in
            if viewingInSheet {
                closeRoundtable()
            }
            if let reason = roundtable.lostReadReason {
                main.slices.showReason(reason)
            }
        }
        // D27, D38: a band drag tunes and the view stays on what it shows. Only when
        // your slice lands on the viewed frequency does it become your own, in place.
        .onChange(of: roundtable.activeContext?.id) { _, context in
            if let context, roundtable.isViewing, context == roundtable.readingRoomId {
                returnToOwn()
            }
        }
        .onChange(of: roundtable.frequencyAvailable) { _, available in
            if !available {
                roundtablePanelOwn = false
            }
        }
    }

    /// How the screen stands for LOG upright, with PTT at `ptt`.
    private func logInputs(ptt: CGRect) -> LogButtonInputs {
        // PTT sits in the middle of the strip under the Roundtable sheet.
        let drop = dialStrip ? PttButton.bottomInset - (DialLayer.stripHeight - PttButton.diameter) / 2 : 0
        return LogButtonInputs(band: bandSize,
                               waterfall: BandLayout(size: bandSize, scale: 1, showsStrip: main.band.settings.bandPlanStrip,
                                                     spectrumShare: main.band.shownSpectrumShare).waterfall,
                               ptt: ptt.offsetBy(dx: 0, dy: drop),
                               roundtable: roundtableSheet == nil ? .closed : dialStrip ? .strip : .open,
                               meters: reportObstacles)
    }

    /// Where LOG is as a round button; null while it is not shown.
    private func logRound(ptt: CGRect) -> CGRect {
        var inputs = logInputs(ptt: ptt)
        inputs.dial = app.phoneSettings.dialKind
        inputs.voiceShown = app.phoneSettings.voiceButtonShown
        return logShown ? LogButtonPlace.frame(for: inputs) : .null
    }

    /// LOG was pressed. What is open over the band closes, and the entry
    /// sheet opens. On an iPad the Log panel in the column takes the typing,
    /// or without it the card opens over the band; LOG again closes that.
    private func openLog() {
        bandMenu = nil
        columnMenu = nil
        if roundtableSheet != nil || showsRoundtablePopover {
            closeRoundtable()
        }
        guard layoutNow.isIPad else {
            logOpen = true
            return
        }
        sheet = nil
        voicePanelOpen = false
        main.flagControls.close()
        guard logInPanel else {
            logOpen.toggle()
            return
        }
        if roundtableWide {
            // The panel is back in the column first.
            roundtableWide = false
            Task {
                try? await Task.sleep(for: .milliseconds(350))
                logRequest += 1
            }
        } else {
            logRequest += 1
        }
    }

    /// The entry form is in the column's Log panel.
    private var logInPanel: Bool { layoutNow == .column && columnShown && logPanelShown }

    /// A menu, a sheet or a panel is open over the iPad's band.
    private var overBand: Bool {
        bandMenu != nil || columnMenu != nil || sheet != nil || voicePanelOpen || rxPanelOpen || txPanelOpen
            || roundtableSheet != nil || showsRoundtablePopover
    }

    private var logConfig: LogPanelConfig {
        LogPanelConfig(model: app.logEntry, transmit: transmit, slices: main.slices, settings: app.phoneSettings,
                       linkUp: pttLinkUp, study: app.logStudy, holdObserver: holdObserver, request: logRequest,
                       openCard: { openLog() },
                       openLogbook: { app.phoneNavigation?.openLogbook(nil) },
                       openContact: { contact in
                           app.phoneNavigation?.openLogbook(.logbookStation(call: contact.call, contact: contact.uid))
                       },
                       openSettings: { app.phoneNavigation?.openPage(.logbook) })
    }

    /// Each pan's flags, for the card to keep off.
    private var logPans: [LogCardLayer.Pan] {
        panStack.open.enumerated().map { index, pan in
            LogCardLayer.Pan(slices: main.controls(for: pan).band.slices,
                             top: BandColumnLayout.panTop(index: index, count: panStack.open.count, bandHeight: bandSize.height))
        }
    }

    private var logWaterfall: CGRect { logLayout.waterfall }

    /// The line of frequencies under the spectrum.
    private var logScale: CGRect { logLayout.frequencyScale }

    private var logLayout: BandLayout {
        BandLayout(size: bandSize, scale: 1, showsStrip: main.band.settings.bandPlanStrip,
                   spectrumShare: main.band.shownSpectrumShare)
    }

    /// Whether VOICE goes above PTT, not beside it.
    private func voiceAbove(ptt: CGRect, wheelOn: Bool, sideways: Bool, logBlock: CGRect,
                            flags: BandSlicesModel?, flagsTop: CGFloat) -> Bool {
        // A phone held sideways: above PTT too, as with the thumbwheel, so
        // nothing sits on zoom or the recorder's strip (PR 808 screen walk),
        // unless a flag hangs there (a small phone, whose band is short):
        // then beside PTT, where zoom no longer sits.
        let aboveRect = VoiceButton.frame(abovePtt: ptt)
        let flagAbove = (flags?.flagRects ?? []).contains {
            $0.offsetBy(dx: 0, dy: flagsTop).intersects(aboveRect)
        }
        // Where the button block's LOG row reaches that place, VOICE goes beside
        // PTT, which is free on every phone sideways, with the thumbwheel too.
        return (wheelOn || (sideways && !layoutNow.isIPad && !flagAbove)) && !logBlock.intersects(aboveRect)
    }

    /// Where VOICE is, for the card and the message to keep off; null while it is not shown.
    private func logVoice(ptt: CGRect, sideways: Bool, logBlock: CGRect,
                          flags: BandSlicesModel?, flagsTop: CGFloat) -> CGRect {
        !app.phoneSettings.voiceButtonShown ? .null
            : voiceAbove(ptt: ptt, wheelOn: app.phoneSettings.dialKind == .thumbwheel, sideways: sideways, logBlock: logBlock,
                         flags: flags, flagsTop: flagsTop) ? VoiceButton.frame(abovePtt: ptt) : VoiceButton.frame(besidePtt: ptt)
    }

    /// Where the transmit meters come with no card open.
    private func logMeters(_ boxes: [CGRect], movedPtt: CGRect?, sideways: Bool) -> CGRect {
        KeyedOverlay.usualFrame(bandSize: bandSize, waterfallTop: logWaterfall.minY, sideways: sideways,
                                avoid: boxes + (movedPtt.map { [$0] } ?? []), movedPtt: movedPtt)
    }

    /// The pill beside the column in place of the drop sheet: on the iPad
    /// with more than one pan, beside the column of the pan last touched.
    private func openPillInColumn() {
        sheet = nil
        let pan = panStack.open.count > 1 ? main.toolbarPan : .first
        columnPan = pan
        if pan == .first {
            columnFolded = false
        } else {
            foldedPans.remove(pan)
        }
        columnMenu = .display
    }

    /// One pan in the stack: its band, its column with its menus and pill,
    /// and the band menu a hold on its empty band opens.
    private func stackedPan(_ pan: PanIdentity, sideways: Bool, leadingInset: CGFloat,
                            trailingInset: CGFloat, foot: Bool, sheetOver: Bool, log: Bool,
                            ptt: CGRect?) -> some View {
        let controls = main.controls(for: pan)
        let open = Binding<BandColumnMenu?>(get: { columnPan == pan ? columnMenu : nil }, set: { menu in
            if menu != nil {
                columnPan = pan
                panStack.lastTouched = pan
            } else if columnPan != pan {
                return
            }
            columnMenu = menu
        })
        let folded = Binding<Bool>(get: { pan == .first ? columnFolded : foldedPans.contains(pan) }, set: { fold in
            if pan == .first {
                columnFolded = fold
            } else if fold {
                foldedPans.insert(pan)
            } else {
                foldedPans.remove(pan)
            }
        })
        let menu = Binding<BandMenuAnchor?>(get: { bandMenuPan == pan ? bandMenu : nil }, set: { anchor in
            if anchor != nil {
                bandMenuPan = pan
                panStack.lastTouched = pan
            } else if bandMenuPan != pan {
                return
            }
            bandMenu = anchor
        })
        return ZStack(alignment: .topLeading) {
            bandLayers(controls, sideways: sideways, leadingInset: leadingInset, trailingInset: trailingInset,
                       swipesHere: swipesOn, foot: foot, buttonColumnFolded: folded.wrappedValue, menuBinding: menu,
                       sheetOver: sheetOver, ptt: ptt)
            ColumnGate(flags: controls.flagControls) {
            BandButtonColumn(pan: pan, open: open, folded: folded, main: main, displayTab: $displayTab,
                             leadingInset: leadingInset, trailingInset: trailingInset,
                             openSetup: {
                                 columnMenu = nil
                                 openSetup()
                             }, onSetupDefaults: { tab, pan in
                                 columnMenu = nil
                                 openDescribedPage(tab.setupPageId, scope: .pan(pan))
                             }, onOpenPage: { pageId in
                                 columnMenu = nil
                                 openDescribedPage(pageId)
                             }, onOpen: { pan in
                                 panStack.lastTouched = pan
                                 app.phoneNavigation?.followDisplayPan(pan)
                             },
                             // The PTT sits on the pan at the foot: that pan's note keeps clear of it where it is held.
                             pttHold: pan == panStack.open.last ? pttHold : nil, openLog: log ? { openLog() } : nil)
                .environment(\.displayPeek, $displayPeek)
            }
            if let anchor = menu.wrappedValue {
                BandMenuLayer(anchor: anchor, display: controls.display, scale: controls.bandScale,
                              pan: controls.sheet, sideways: sideways, leadingInset: leadingInset,
                              trailingInset: trailingInset, ptt: nil,
                              close: { bandMenu = nil },
                              openDisplay: {
                                  bandMenu = nil
                                  panStack.lastTouched = pan
                                  sheet = .display
                              })
            }
        }
        .environment(\.logInColumn, log)
        // Diversity..., from this pan's flag: Pan 1's sheet sits on the screen.
        .modifier(PanDiversitySheet(pan: pan, controls: controls.flagControls, app: app))
    }

    // MARK: Roundtable

    /// The sheet's widest sideways, as the drop sheets'.
    static let roundtableSidewaysWidth: CGFloat = 546
    /// Half height: the sheet's top this far down the band (the board's).
    nonisolated static let roundtableHalfTop: CGFloat = 0.48
    /// Its gap below the keyed gauges.
    static let roundtableBelowGauges: CGFloat = 8

    /// Where the sheet sits on a band `bandHeight` tall: at its height
    /// (half, full or where its handle was let go), never under `smallest`,
    /// below the keyed gauges while keyed, and above the dial's strip.
    static func roundtablePlace(bandHeight: CGFloat, detent: RoundtableSheet.Detent, gaugesFoot: CGFloat?,
                                dialStrip: Bool, smallest: CGFloat = 0) -> (top: CGFloat, height: CGFloat) {
        let bottom = bandHeight - (dialStrip ? DialLayer.stripHeight : 0)
        var top = RoundtableSheet.top(detent, bandHeight: bandHeight, fullHeight: bottom, smallest: smallest)
        if let gaugesFoot {
            // Keyed: the gauges stay, and the sheet drops below them.
            top = max(top, gaugesFoot + roundtableBelowGauges)
        }
        return (top, max(0, bottom - top))
    }

    /// The open sheet's top edge on the band, where ``roundtablePlace`` puts it
    /// (live while its handle is dragged), for what on the band it would cut;
    /// nil while the sheet is closed. Pan 1 alone, unstacked: a stacked pan's
    /// points start lower down the band.
    private func roundtableEdge(sideways: Bool, leadingInset: CGFloat, trailingInset: CGFloat) -> RoundtablePanelEdge? {
        guard let detent = roundtableSheet, bandSize.height > 0 else {
            return nil
        }
        let place = Self.roundtablePlace(bandHeight: bandSize.height, detent: detent,
                                         gaugesFoot: transmit.ptt.transmitting ? gaugesFoot : nil,
                                         dialStrip: dialStrip, smallest: roundtableSmallest)
        return RoundtableSheet.edge(top: place.top, bandWidth: bandSize.width, sideways: sideways,
                                    leadingInset: leadingInset, trailingInset: trailingInset,
                                    sidewaysWidth: Self.roundtableSidewaysWidth)
    }

    /// A dial is on that keeps the strip under the open sheet: the
    /// waterfall knob or the thumbwheel (the sheet knob rises over the band).
    private var dialStrip: Bool {
        guard roundtableSheet != nil else {
            return false
        }
        return Self.keepsStrip(app.phoneSettings.dialKind)
    }

    static func keepsStrip(_ kind: DialKind) -> Bool {
        kind == .waterfallKnob || kind == .thumbwheel
    }

    private var pttLinkUp: Bool {
        app.connection == .connected || holdObserver != nil
    }

    /// Each slice's Roundtable line, by its flag.
    private var roundtableLines: [Int: RoundtableFlagLine] {
        var lines: [Int: RoundtableFlagLine] = [:]
        for entry in main.slices.entries {
            if let line = RoundtableFlagLine.line(roundtable, sliceId: Int64(entry.id), compact: !layoutNow.isIPad) {
                lines[entry.id] = line
            }
        }
        return lines
    }

    /// What the one inspector shows: your own frequency or a viewed one (D34, D38).
    enum RoundtableTarget: Equatable {
        case own
        case viewed(String)
    }

    /// What asking for a target does.
    enum RoundtableStep: Equatable {
        case close
        case show(RoundtableTarget)
    }

    /// D38: the same thing again closes, another swaps in place. The iPad's column
    /// has nothing to close: the same tag returns it to your own (overlay.js toggleIns).
    static func roundtableStep(target: RoundtableTarget, shown: RoundtableTarget?, inColumn: Bool) -> RoundtableStep {
        guard target == shown else {
            return .show(target)
        }
        return inColumn ? .show(.own) : .close
    }

    /// What the inspector shows now, or nil when it is closed.
    private var roundtableShown: RoundtableTarget? {
        guard appletInColumn || roundtableSheet != nil || showsRoundtablePopover else {
            return nil
        }
        if roundtable.isViewing, let reading = roundtable.readingRoomId {
            return .viewed(reading)
        }
        return .own
    }

    /// The card, a tag, a fold's row, a flag's line and Back all come here. Nothing
    /// here tunes: only a band drag and the Tune button do (D21).
    func toggleRoundtable(target: RoundtableTarget) {
        roundtable.activeSliceId = main.slices.activeSliceId.map(Int64.init)
        switch Self.roundtableStep(target: target, shown: roundtableShown, inColumn: appletInColumn) {
        case .close:
            closeRoundtable()
        case .show(.own):
            openRoundtable(main.slices.activeSliceId ?? main.slices.entries.first?.id ?? 0)
        case .show(.viewed(let context)):
            viewRoundtable(context)
        }
    }

    /// A context on the band: your own frequency, or one to view.
    private func roundtableTarget(_ context: String) -> RoundtableTarget {
        context == roundtable.activeContext?.id ? .own : .viewed(context)
    }

    /// D26: a slice's flag line, on that slice's frequency, leaving the active slice
    /// alone. A legacy server has no such view: its line opens your room, as ever.
    private func toggleRoundtableLine(_ sliceId: Int) {
        guard roundtable.frequencyAvailable else {
            openRoundtable(sliceId)
            return
        }
        let context = sliceId == main.slices.activeSliceId ? nil : roundtable.sliceContexts[Int64(sliceId)]?.id
        toggleRoundtable(target: context.map(roundtableTarget) ?? .own)
    }

    /// Back to your own frequency in place: the inspector stays up.
    private func returnToOwn() {
        viewingInSheet = false
        if showsRoundtablePopover {
            roundtablePanelOwn = true
        }
        Task { await roundtable.backToSlice() }
    }

    /// Your own frequency in the inspector, swapped in at the height it has.
    private func openRoundtable(_ sliceId: Int) {
        if roundtable.isViewing {
            returnToOwn()
        }
        sheet = nil
        rxPanelOpen = false
        txPanelOpen = false
        main.slices.activate(sliceId)
        roundtable.activeSliceId = Int64(sliceId)
        if appletInColumn {
            // On an iPad with the column showing, the line scrolls the column to the applet (spec 11.4).
            appletScrollRequest += 1
            return
        }
        if layoutNow.isIPad, roundtable.frequencyAvailable {
            // D24: the panel over the pan, for your own frequency as well.
            roundtableSheet = nil
            roundtablePanelOwn = true
            return
        }
        if roundtableSheet == nil {
            roundtableSheet = RoundtableSheet.opening(lastDragged: app.roundtableSheetDragged)
        }
    }

    /// D21, D24: a frequency in view, tuned nowhere. iPhone: the sheet. iPad with
    /// the column showing: the applet. iPad without it: the panel over the pan.
    private func viewRoundtable(_ context: String) {
        Task {
            if let reason = await roundtable.read(context) {
                // D27: the view closes with the usual status line, and no slice moves.
                main.slices.showReason(reason)
                if roundtable.isViewing {
                    closeRoundtable()
                }
                return
            }
            sheet = nil
            rxPanelOpen = false
            txPanelOpen = false
            if appletInColumn {
                appletScrollRequest += 1
            } else if layoutNow.isIPad {
                roundtableSheet = nil
                roundtablePanelOwn = false
            } else {
                viewingInSheet = true
                // A swap keeps the height the sheet has (D38).
                if roundtableSheet == nil {
                    roundtableSheet = RoundtableSheet.opening(lastDragged: app.roundtableSheetDragged)
                }
            }
        }
    }

    /// The iPad's panel over the pan: the inspector with no column to show it (D24).
    private var showsRoundtablePopover: Bool {
        layoutNow.isIPad && !appletInColumn && (roundtable.isViewing || roundtablePanelOwn) && bandOnScreen
    }

    /// The panel's margins in the band (overlay.css .scr--ipad .rc-psheet).
    static let roundtablePopoverInset: CGFloat = 8
    static let roundtablePopoverTrailing: CGFloat = 14

    /// This client's pan, for a frequency view's Your pan row.
    private var panLevel: (Int64, String) -> Double? {
        { [weak band = main.band] hz, family in band?.panLevel(hz: hz, family: family) }
    }

    /// The Roundtable applet shows in the iPad's applet column.
    private var appletInColumn: Bool {
        layoutNow == .column && columnShown && roundtable.available
    }

    private var firstRunNoteSeenBinding: Binding<Bool> {
        Binding(get: { firstRunNoteSeen }, set: { seen in setFirstRunNoteSeen(seen) })
    }

    private func setFirstRunNoteSeen(_ seen: Bool) {
        firstRunNoteSeen = seen
        app.phoneSettings.roundtableFirstRunNoteSeen = seen
    }

    private var appletConfig: RoundtableAppletConfig {
        RoundtableAppletConfig(roundtable: roundtable, settings: app.phoneSettings,
                               stationCallsign: app.freedv.callsign,
                               wide: Binding(get: { roundtableWide }, set: { wide in
                                   withAnimation(reduceMotion ? nil : .easeOut(duration: 0.22)) {
                                       roundtableWide = wide
                                   }
                               }),
                               scrollRequest: appletScrollRequest,
                               firstRunNoteSeen: firstRunNoteSeenBinding,
                               askFirstRun: { firstRunForm = true },
                               linkUp: pttLinkUp, panLevel: panLevel)
    }

    private func closeRoundtable() {
        roundtableSheet = nil
        viewingInSheet = false
        roundtablePanelOwn = false
        transmit.releaseHeldPtt()
        // Closing a frequency's view lets go of its read (D24).
        if roundtable.isViewing {
            Task { await roundtable.backToSlice() }
        }
    }

    // MARK: Swipes

    /// A sheet or panel is up: no swipe opens anything.
    private var panelsUp: Bool {
        sheet != nil || rxPanelOpen || txPanelOpen || soundPanelOpen || roundtableSheet != nil
            || showsRoundtablePopover
    }

    /// The swipe under the finger, when it brings in `target` from a band edge.
    private func panelDrag(_ target: SwipeTarget) -> SwipeShortcutModel.Drag? {
        guard swipesOn, let drag = swipes.drag, drag.target == target, drag.origin != .tabBar else {
            return nil
        }
        return drag
    }

    static func side(_ origin: SwipeOrigin) -> HorizontalEdge {
        origin == .rightEdge ? .trailing : .leading
    }

    /// A panel following a swipe: its hidden part off the side it comes
    /// from, `width` across in all, as far in as the finger.
    static func followOffset(_ drag: SwipeShortcutModel.Drag?, side: HorizontalEdge, width: CGFloat) -> CGFloat {
        guard let drag else {
            return 0
        }
        let hidden = max(0, width - drag.distance)
        return side == .leading ? -hidden : hidden
    }

    /// Whether the open panel on `side` lies over the middle of `frame`, a
    /// place on the band. The RX and TX panels are as wide as each other.
    /// `inset` keeps it off a sideways phone's rounded edge.
    static func panelCovers(_ frame: CGRect, side: HorizontalEdge, inset: CGFloat, bandWidth: CGFloat) -> Bool {
        let reach = TxPanel.width + inset
        return side == .leading ? frame.midX < reach : frame.midX > bandWidth - reach
    }

    /// A drag on the dimmed band that heads back toward the panel's side.
    static func swipesBack(_ translation: CGSize, panelSide: HorizontalEdge) -> Bool {
        let toward = panelSide == .leading ? -translation.width : translation.width
        return toward >= SwipeShortcuts.openDistance / 2 && toward > abs(translation.height)
    }

    /// A swipe let go far enough: its page opens, from the swipe's side.
    /// The TX panel only shows; nothing is sent, so it never keys.
    private func open(_ opened: SwipeShortcutModel.Opened) {
        guard !opened.target.opensTools else {
            return
        }
        withAnimation(reduceMotion ? nil : .easeOut(duration: 0.22)) {
            switch opened.target {
            case .rxPanel:
                rxPanelSide = Self.side(opened.origin)
                rxPanelEntry = opened.origin.edge == .bottom ? .bottom
                    : rxPanelSide == .leading ? .leading : .trailing
                txPanelOpen = false
                rxPanelOpen = true
            case .txPanel:
                txPanelSide = opened.origin == .leftEdge ? .leading : .trailing
                txPanelEntry = opened.origin.edge == .bottom ? .bottom
                    : txPanelSide == .leading ? .leading : .trailing
                rxPanelOpen = false
                txPanelOpen = true
            case .roundtableMine:
                if appletInColumn {
                    // On an iPad the same swipe widens the applet and puts it back (spec 11.4, S2).
                    roundtableWide.toggle()
                } else {
                    // As the flag line opens it: half height, for the active slice.
                    openRoundtable(main.slices.activeSliceId ?? main.slices.entries.first?.id ?? 0)
                }
            case .off, .roundtableAll, .spotHub, .tools:
                break
            }
            swipes.finish()
        }
    }

    /// The band itself: the trace, waterfall, scales, band-plan strip,
    /// flags, markers, zoom and the tuning dial, if one is chosen. Under a
    /// cover it fades almost away, and a cover coming up closes an open
    /// drop sheet. `foot` is the pan at the foot of the band (the only one
    /// but for the iPad's stacked pans): the Roundtable sheet's dial strip
    /// is its.
    @ViewBuilder
    private func bandLayers(_ controls: PanControls, sideways: Bool, leadingInset: CGFloat, trailingInset: CGFloat,
                            swipesHere: Bool, foot: Bool = true, buttonColumnFolded: Bool? = nil,
                            menuBinding: Binding<BandMenuAnchor?>? = nil, savePanelHere: Bool = true,
                            sheetOver: Bool = false, roundtableEdge: RoundtablePanelEdge? = nil,
                            ptt: CGRect? = nil) -> some View {
        let band = controls.band.band
        let slices = controls.band.slices
        let first = controls.pan == .first
        let strip = dialStrip && foot
        let layers = ZStack(alignment: .topLeading) {
            BandView(model: band)
            // The sound-only marks sit over the band and beneath every
            // control on it, so one scrolling down passes under the dial.
            BandAwayMarks(band: band)
                // In the past the recorder's picture and its time label stand
                // there: the marks for stretches the band was not sent wait (PR 808).
                .opacity(first && app.dsr.inPast ? 0 : 1)
            if strip {
                // The strip under the Roundtable sheet that keeps PTT and the dial.
                RoundtableColours.ground
                    .frame(height: DialLayer.stripHeight)
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottom)
                    .allowsHitTesting(false)
            }
            BandGestureLayer(band: band, slices: slices, settings: app.phoneSettings, tuning: controls.tuning,
                             keyed: transmit.ptt.transmitting, txFilterHz: transmit.txFilterHz,
                             onAirSliceId: transmit.radioOnAirSliceId, txZeroLineSliceId: transmit.txZeroLineSliceId,
                             foreign: main.foreign, sideways: sideways,
                             trailingInset: trailingInset, leadingInset: leadingInset,
                             buttonColumnFolded: buttonColumnFolded, pttBesideColumn: ptt,
                             zoomBesideStrip: sideways && !layoutNow.isIPad,
                             display: controls.display,
                             spots: app.spots,
                             readout: main.meterReadout,
                             flagLevel: { [weak sMeter = main.sMeter] in sMeter?.flagLevel(for: $0, reading: $1) },
                             meterRxMode: main.meterRxMode,
                             firstKeyRefused: BandSlicesModel.refusedForTransmitChoice(transmit.ptt),
                             flagControls: controls.flagControls,
                             transmitReason: BandGestureLayer.transmitReason(transmit, take: main.take),
                             take: main.take, bandMenu: menuBinding ?? $bandMenu,
                             // Roundtable reads Pan 1's slices, as its sheet does.
                             roundtableLines: first ? roundtableLines : [:],
                             openRoundtable: first ? { id in openRoundtable(id) } : nil,
                             viewRoundtable: first ? { context in toggleRoundtable(target: roundtableTarget(context)) } : nil,
                             toggleRoundtableLine: first ? { id in toggleRoundtableLine(id) } : nil,
                             dialStrip: strip, roundtable: first ? roundtable : nil,
                             swipes: swipesHere ? swipes : nil,
                             bandStack: controls.bandStack, radioOnAir: transmit.coreOnAir,
                             recordings: app.recordingFlag, openAllRecordings: openAllRecordings,
                             openRecordingSettings: openRecordingSettings, dsr: first ? app.dsr : nil,
                             savePanelHere: savePanelHere, sheetOver: sheetOver, roundtableEdge: roundtableEdge,
                             reportObstacles: reportObstacles)
            if sideways {
                // A flag's panel takes the whole band sideways: the arrows give way to it.
                ColumnGate(flags: controls.flagControls) {
                    DbmScaleArrows(display: controls.display, band: band, trailingInset: trailingInset,
                                   panelEdge: roundtableEdge)
                }
            } else {
                DbmScaleArrows(display: controls.display, band: band, trailingInset: trailingInset,
                               panelEdge: roundtableEdge)
            }
            // Pan 1's LIVE is the recorder strip's: the band's own would sit over it.
            BandReadouts(band: band, trailingInset: trailingInset, lookBackLive: !first)
            TransmitDisplayBanner(band: band)
            StackNotice(band: band, sideways: sideways)
            PanDisplayRefusalNotice(stack: panStack, band: band, pan: controls.pan, sideways: sideways,
                                    leadingInset: leadingInset, trailingInset: trailingInset)
            if first {
                // Level calibration reads Pan 1's slices.
                LevelCalBandLine(band: band, levelCal: app.levelCal, sideways: sideways)
            }
        }
        let faded = Group {
            if let devices = main.devices {
                layers.modifier(BandUnderReceiverTaken(devices: devices, slices: slices))
            } else {
                layers
            }
        }
        if let flow {
            faded.modifier(BandUnderCover(flow: flow) {
                sheet = nil
                bandMenu = nil
                columnMenu = nil
            })
        } else {
            faded
        }
    }

    /// Closes the sheet and opens a described Setup page; a Display page
    /// with `scope` chosen on its strip when one is given.
    private func openDescribedPage(_ pageId: String, scope: MainScreenModel.DisplayEditScope? = nil) {
        sheet = nil
        openSetup()
        if let scope, app.phoneNavigation?.openDisplayPage(pageId, scope) == true {
            return
        }
        _ = app.phoneNavigation?.openSetupPage(pageId)
    }

    @ViewBuilder
    private func dropped(_ kind: OpenSheet) -> some View {
        switch kind {
        case .pan:
            // The pan last touched's sheet, with Add a pan and Close this pan.
            let controls = main.controls(for: main.toolbarPan)
            PanSheet(model: controls.sheet, sliceColour: main.sliceColour, pan: controls.pan, stack: main.panStack,
                     slices: controls.band.slices, bandStack: controls.bandStack, openBandStackSetup: {
                sheet = nil
                app.phoneNavigation?.openPage(.bandStack)
            })
        case .display:
            if let source = main.displayPillSource {
                DisplayDropSheet(pages: source.pages, source: source, main: main, tab: $displayTab,
                                 device: DisplayDropSheet.deviceWord, openSetup: {
                    sheet = nil
                    openSetup()
                }, onSetupDefaults: { tab, pan in
                    openDescribedPage(tab.setupPageId, scope: .pan(pan))
                }, onOpenPage: { pageId in
                    openDescribedPage(pageId)
                }, onOpen: { pan in
                    app.phoneNavigation?.followDisplayPan(pan)
                })
            } else {
                DisplaySheet(model: main.display, core: main.coreDisplay, bandStack: main.controls(for: .first).bandStack,
                             settings: main.phoneSettings) {
                    sheet = nil
                    openSetup()
                }
            }
        case .slices:
            SliceListSheet(model: main.sliceList, slices: main.slices) {
                sheet = nil
            }
        }
    }
}

/// The PTT's place on the band (``BandColumnLayout/pttFrame(home:avoid:flags:keyed:maxX:)``):
/// right of the column's frames that reach its row and, with `flags`, of a
/// full flag it would cover, never past `maxX`. While `keyed`, where it was
/// when transmitting began (``PttLatch``, in `hold`), which the one view with
/// `updatesHold` keeps; `content` is also told whether it is held away from
/// DC15's keyed place. Only this view follows the flags as they move, not
/// the whole screen.
private struct PttPlace<Content: View>: View {
    let flags: BandSlicesModel?
    /// Where the flags' pan starts down the band: 0 but for a stacked pan.
    var flagsTop: CGFloat = 0
    let home: CGRect
    let boxes: [CGRect]
    var keyed = false
    var maxX: CGFloat = .infinity
    @ObservedObject var hold: PttLatchHold
    var updatesHold = false
    /// The PTT's frame, and whether it is held away from DC15's keyed place.
    @ViewBuilder let content: (CGRect, Bool) -> Content

    var body: some View {
        if let flags {
            Following(slices: flags, top: flagsTop, home: home, boxes: boxes, maxX: maxX) { receive, keyedRule in
                placed(receive: receive, keyedRule: keyedRule)
            }
        } else {
            placed(receive: BandColumnLayout.pttFrame(home: home, avoid: boxes, maxX: maxX),
                   keyedRule: BandColumnLayout.pttFrame(home: home, avoid: boxes, keyed: true, maxX: maxX))
        }
    }

    @ViewBuilder
    private func placed(receive: CGRect, keyedRule: CGRect) -> some View {
        let inputs = PttLatch.Inputs(keyed: keyed, home: home, maxX: maxX, receive: receive, keyedRule: keyedRule,
                                     column: PttLatch.columnFrames(boxes))
        let shown = PttLatch.shown(hold.latch, inputs)
        if updatesHold {
            content(shown, keyed && shown != keyedRule)
                .onChange(of: inputs, initial: true) { _, now in hold.update(now) }
        } else {
            content(shown, keyed && shown != keyedRule)
        }
    }

    private struct Following<Placed: View>: View {
        @ObservedObject var slices: BandSlicesModel
        let top: CGFloat
        let home: CGRect
        let boxes: [CGRect]
        let maxX: CGFloat
        let content: (CGRect, CGRect) -> Placed

        var body: some View {
            let flags = slices.flagRects.map { $0.offsetBy(dx: 0, dy: top) }
            content(BandColumnLayout.pttFrame(home: home, avoid: boxes, flags: flags, maxX: maxX),
                    BandColumnLayout.pttFrame(home: home, avoid: boxes, flags: flags, keyed: true, maxX: maxX))
        }
    }
}

/// What sharing the Core puts over the band (spec sections 5.8 and 5.9):
/// RECEIVER TAKEN while this band's slices are gone to another device's
/// take, and the Core's newest notice. Its open question is asked over
/// every screen, from the root (``ConfirmationWindowAnchor``).
struct SeveralDevicesLayers: View {
    @ObservedObject var devices: SeveralDevicesClient
    @ObservedObject var slices: BandSlicesModel
    /// Take transmit, for a TX button's refusal that offers it.
    var take: TransmitTakeModel? = nil
    let showsStrip: Bool
    let spectrumShare: CGFloat
    let sideways: Bool
    var leadingInset: CGFloat = 0

    var body: some View {
        let taken = takenCover
        GeometryReader { proxy in
            let layout = BandLayout(size: proxy.size, scale: 1, showsStrip: showsStrip, spectrumShare: spectrumShare)
            let place = Self.noticePlace(bandWidth: proxy.size.width, waterfallTop: layout.waterfall.minY,
                                         sideways: sideways, leadingInset: leadingInset,
                                         avoid: slices.flagRects + slices.heardLineRects)
            ZStack(alignment: .top) {
                if let taken {
                    ReceiverTakenOverlay(devices: devices, notice: taken)
                }
                NoticeBanner(devices: devices, excluded: taken.map { [$0.id] } ?? [], refusal: slices.refusal,
                             dismissRefusal: { slices.dismissRefusal() }, take: take)
                    .frame(width: place.width)
                    .offset(x: place.x, y: place.y)
                    .frame(width: proxy.size.width, alignment: .topLeading)
            }
            .frame(width: proxy.size.width, height: proxy.size.height, alignment: .top)
        }
    }

    /// Where the Core's notice sits on the band: across the top of the
    /// waterfall, and sideways no wider than 546 points, centred. Over a
    /// full flag or its round buttons (`avoid`, R-IOS-42, R-IOS-11) it
    /// keeps clear of them, Take control on a listened slice's flag
    /// included, as the board draws it: sideways in the widest gap between
    /// the flags that reach down to it (clear of PTT on the left), hugging
    /// the flag beside it; otherwise below the flags it would cover.
    static func noticePlace(bandWidth: CGFloat, waterfallTop: CGFloat, sideways: Bool, leadingInset: CGFloat,
                            avoid: [CGRect]) -> (x: CGFloat, y: CGFloat, width: CGFloat) {
        let margin: CGFloat = 10
        let width = max(0, sideways ? min(noticeMaxWidthSideways, bandWidth - 2 * margin) : bandWidth - 2 * margin)
        let y = waterfallTop + (sideways ? 14 : 8)
        let x = (bandWidth - width) / 2
        let reaching = avoid.filter { $0.maxY > y }
        let covered = reaching.filter { $0.minX < x + width && $0.maxX > x }
        guard !covered.isEmpty else {
            return (x, y, width)
        }
        if sideways {
            let leftEdge = leadingInset + PttButton.inset + PttButton.diameter + margin
            let rightEdge = bandWidth - margin
            var gaps: [(start: CGFloat, end: CGFloat)] = []
            var cursor = leftEdge
            for blocker in reaching.sorted(by: { $0.minX < $1.minX }) {
                let end = blocker.minX - margin
                if end > cursor {
                    gaps.append((cursor, end))
                }
                cursor = max(cursor, blocker.maxX + margin)
            }
            if rightEdge > cursor {
                gaps.append((cursor, rightEdge))
            }
            if let widest = gaps.indices.max(by: { gaps[$0].end - gaps[$0].start < gaps[$1].end - gaps[$1].start }),
               gaps[widest].end - gaps[widest].start >= noticeMinWidthBeside {
                let gap = gaps[widest]
                let besideWidth = min(noticeMaxWidthSideways, gap.end - gap.start)
                // Left of every flag it sits against the first; otherwise against the flag on its left.
                let besideX = widest == 0 && gap.start == leftEdge ? gap.end - besideWidth : gap.start
                return (besideX, y, besideWidth)
            }
        }
        return (x, (covered.map(\.maxY).max() ?? y) + 8, width)
    }

    /// The notice's place with at most one rectangle to keep clear of.
    static func noticePlace(bandWidth: CGFloat, waterfallTop: CGFloat, sideways: Bool, leadingInset: CGFloat,
                            avoid: CGRect?) -> (x: CGFloat, y: CGFloat, width: CGFloat) {
        noticePlace(bandWidth: bandWidth, waterfallTop: waterfallTop, sideways: sideways, leadingInset: leadingInset,
                    avoid: avoid.map { [$0] } ?? [])
    }

    static let noticeMaxWidthSideways: CGFloat = 546
    /// The narrowest a notice goes beside a flag before it moves below it instead.
    static let noticeMinWidthBeside: CGFloat = 260

    private var takenCover: SeveralDevicesClient.ReceivedNotice? {
        Self.takenCover(devices: devices, slices: slices)
    }

    /// The receiver-taken notice the band stops under: while none of this
    /// phone's slices is left on it.
    static func takenCover(devices: SeveralDevicesClient,
                           slices: BandSlicesModel) -> SeveralDevicesClient.ReceivedNotice? {
        guard slices.entries.isEmpty else {
            return nil
        }
        return devices.notices.last { $0.notice.kind == .receiverTaken }
    }
}

/// Under RECEIVER TAKEN the band fades almost away, as under the link's
/// covers, so nothing from it reads behind the cover's words.
private struct BandUnderReceiverTaken: ViewModifier {
    @ObservedObject var devices: SeveralDevicesClient
    @ObservedObject var slices: BandSlicesModel

    func body(content: Content) -> some View {
        content.opacity(SeveralDevicesLayers.takenCover(devices: devices, slices: slices) == nil
                        ? 1 : LinkLostBanner.bandOpacityUnderCover)
    }
}

/// The paused-sound notice on the band, as picture 12 draws it (D68): the
/// whole notice is the tap target, and after the tap it says for a moment
/// where the band plays (on the speaker, or again after an interruption).
private struct SoundNotice: View {
    @ObservedObject var audio: AudioSessionController
    let sideways: Bool
    let bandSize: CGSize
    let showsStrip: Bool
    let spectrumShare: CGFloat

    /// The words shown for a moment after the tap, while shown.
    @State private var confirming: String?

    /// How long the words after the tap stay (the board's).
    static let confirmation: Duration = .milliseconds(1800)

    var body: some View {
        let layout = BandLayout(size: bandSize, scale: 1, showsStrip: showsStrip, spectrumShare: spectrumShare)
        Group {
            if let notice = audio.notice {
                Button {
                    audio.resumeFromNotice()
                    confirming = notice.resumedText
                    Task { @MainActor in
                        try? await Task.sleep(for: Self.confirmation)
                        confirming = nil
                    }
                } label: {
                    card(dot: ChromeColours.noticeWarn, glow: true, text: Self.styled(notice.text))
                }
                .buttonStyle(.plain)
                .accessibilityLabel(notice.text)
                .accessibilityIdentifier("soundNotice")
            } else if let confirming {
                card(dot: ChromeColours.noticeInfo, glow: false, text: Self.styled(confirming))
            }
        }
        .frame(maxWidth: sideways ? 546 : .infinity)
        .padding(.horizontal, 10)
        .frame(maxWidth: .infinity)
        .offset(y: layout.waterfall.minY + (sideways ? 14 : 8))
    }

    private func card(dot: Color, glow: Bool, text: Text) -> some View {
        HStack(alignment: .top, spacing: 10) {
            Circle()
                .fill(dot)
                .frame(width: 10, height: 10)
                .shadow(color: glow ? dot.opacity(0.6) : .clear, radius: 3)
                .padding(.top, 4)
            text
                .font(.system(size: 13))
                .foregroundStyle(ChromeColours.text)
                .lineSpacing(2)
                .fixedSize(horizontal: false, vertical: true)
            Spacer(minLength: 0)
        }
        .padding(.vertical, 10)
        .padding(.horizontal, 12)
        .background(ChromeColours.notice, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.panelEdge, lineWidth: 1))
        .contentShape(Rectangle())
    }

    /// The notice's first sentence in bold, as the board sets it.
    static func styled(_ text: String) -> Text {
        var styled = AttributedString(text)
        let first = text.range(of: ". ").map { String(text[..<$0.lowerBound]) + "." } ?? text
        if let range = styled.range(of: first) {
            styled[range].font = .system(size: 13, weight: .bold)
            styled[range].foregroundColor = ChromeColours.textBright
        }
        return Text(styled)
    }
}

/// Draws `content` only while the band has nothing open over it: no drop
/// sheet, flag's menu or panel, number pad, step menu or dial sheet, and no
/// SAVE panel (PR 808: VOICE, which floats with PTT, covered them; JJ:
/// VOICE hides while a sheet is open, PTT stays).
private struct BandOpenGate<Content: View>: View {
    @ObservedObject var flags: FlagControls
    @ObservedObject var tuning: BandTuningModel
    let dsr: DsrPanModel?
    /// A drop sheet is open over the band.
    var covered = false
    @ViewBuilder let content: () -> Content

    var body: some View {
        let open = covered || flags.open != nil || tuning.pad != nil || tuning.stepMenuSliceId != nil || tuning.dialSheetOpen
            || dsr?.saving == true
        if !open {
            content()
        }
    }
}

/// The band's button column, hidden while a flag's panel spans the band
/// over it (PR 808: nothing on the band draws over an open panel).
private struct ColumnGate<Content: View>: View {
    @ObservedObject var flags: FlagControls
    @ViewBuilder let content: () -> Content

    var body: some View {
        if case .panel = flags.open {
            EmptyView()
        } else {
            content()
        }
    }
}

/// SAVE's panel at the band's foot, left of the time strip and its map so
/// the handles stay free, drawn over the band's floating buttons.
private struct DsrSaveLayer: View {
    let model: DsrPanModel
    @ObservedObject var slices: BandSlicesModel
    let trailingInset: CGFloat

    var body: some View {
        if model.saving {
            // Sound only saves the active slice (JJ's phone run, PR 808).
            DsrSavePanel(model: model, sliceLetter: slices.active?.slice.letter ?? "A",
                         sliceFrequencyHz: slices.active?.slice.frequencyHz)
                .padding(.trailing, trailingInset + DsrStripPlace.stripWidth + DsrStripPlace.mapWidth)
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottom)
        }
    }
}

extension View {
    /// Hidden from VoiceOver while `hidden`, and otherwise just as it was.
    /// Plain `accessibilityHidden(false)` would bring back what a view inside
    /// hides for itself, such as the button column's reason label. On iOS 17,
    /// which cannot leave it as it was, the band stays in reach.
    @ViewBuilder
    func hiddenUnderPanel(_ hidden: Bool) -> some View {
        if #available(iOS 18.0, *) {
            accessibilityHidden(true, isEnabled: hidden)
        } else {
            self
        }
    }
}
