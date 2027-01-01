// NereusSDR for iOS: the Tools tab and the pages it opens, in the desktop's order from the Core's tool list
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-25: Roundtable plan Task 18, Roundtable's page and room page, and
// the swipes' ways onto Roundtable and Spot Hub. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.
// 2026-10-26: CW transmit, the cwx tool opens the CWX page (R-CW-50).
//             J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 17, the recordings tool opens Recordings,
//             with Select beside the Core chip. J.J. Boyd (KG4VCF),
//             AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 18, the voiceKeyer tool opens Voice
//             Keyer; VOICE's All settings opens it too. J.J. Boyd
//             (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: Voice Keyer is given this device's settings for its VOICE
//             switch. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Station logbook plan Task 34, a contact opened from the iPad's radio screen shows
//   beside the Logbook's list, and Log again. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Station logbook plan Task 33, the Logbook's Activate, Awards and Map pages.
// 2026-12-22: Station logbook plan Task 32, the Logbook's settings behind its gear, and Log a contact.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 31, the Logbook and its pages, "1 question" on its
//   row, and Edit beside a contact.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 34, the iPad's Log panel opens the Logbook or a page of it.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Station logbook plan Task 34, the iPad's Activate page is given the logging form.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Transverters (VHF0-VHF13): CWX hears about a receive-only
//   transverter. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusMirror
import SwiftUI

@MainActor
final class ToolsRouter: ObservableObject {
    @Published private(set) var performanceRequest: UInt64 = 0
    func openPerformance() { performanceRequest &+= 1 }
    @Published private(set) var txEqualizerRequest: UInt64 = 0
    /// Opens the TX Equalizer page, as Setup's Speech Processor buttons do.
    func openTxEqualizer() { txEqualizerRequest &+= 1 }
    @Published private(set) var roundtableRequest: UInt64 = 0
    /// Opens Roundtable's page, all frequencies (a swipe mapped to it).
    func openRoundtable() { roundtableRequest &+= 1 }
    @Published private(set) var spotHubRequest: UInt64 = 0
    /// Opens Spot Hub's page (a swipe mapped to it).
    func openSpotHub() { spotHubRequest &+= 1 }
    @Published private(set) var recordingsRequest: UInt64 = 0
    /// Opens Recordings (the flag's All recordings…, Recording settings' Recordings).
    func openRecordings() { recordingsRequest &+= 1 }
    @Published private(set) var voiceKeyerRequest: UInt64 = 0
    /// Opens Voice Keyer (VOICE's All settings ›, an empty message over the pan).
    func openVoiceKeyer() { voiceKeyerRequest &+= 1 }
    @Published private(set) var logbookRequest: UInt64 = 0
    /// The page the Logbook opens on; nil opens its list.
    private(set) var logbookPage: ToolsTab.Page?
    /// Opens the Logbook, or a page of it (the iPad's Log panel).
    func openLogbook(_ page: ToolsTab.Page? = nil) {
        logbookPage = page
        logbookRequest &+= 1
    }
    @Published private(set) var listRequest: UInt64 = 0
    /// Shows the Tools list itself, every page closed (a swipe mapped to Tools).
    func openList() { listRequest &+= 1 }
    /// Told each change of the open pages, for them to be kept on this phone.
    var keep: (@MainActor ([ToolsTab.Page]) -> Void)?
    /// The place kept from last time, until the Core's list says whether it
    /// exists here, or the operator goes somewhere first.
    @Published private(set) var pendingRestore: [ToolsTab.Page]?

    /// A session reached ready: `saved` is shown once the tab finds it on the Core's list.
    func restore(_ saved: [ToolsTab.Page]) {
        pendingRestore = saved.isEmpty ? nil : saved
    }

    func restoreDone() {
        pendingRestore = nil
    }

    func routeChanged(_ route: [ToolsTab.Page]) {
        pendingRestore = nil
        keep?(route)
    }
}

/// The Tools tab (spec section 5.2 items 3 to 5, R-IOS-18, D41, D42): the
/// desktop's Tools menu from the Core's own list (``StationToolList``), in
/// its order, each tool marked with where it runs, following the Core's
/// catalogue while the tab is open. Spot Hub opens its page and the pages
/// under it, each with its way back (R-IOS-25, D32); FreeDV Reporter opens
/// its station list (R-IOS-26), and Spot Hub's FreeDV row opens the Core's
/// reporter connection. TX Equalizer, PureSignal, Diversity, CWX, TCI Server,
/// VAX Audio and Support Bundle open their own pages. CAT Control opens its
/// page and the pages under it (a channel, CAT Options, CAT PTT, Test and
/// log), all sharing one model while any of them is open. An older Core's
/// notice sits at the top.
struct ToolsTab: View {
    @ObservedObject var app: AppModel
    @ObservedObject var flow: ConnectionFlow
    @ObservedObject var spots: SpotsModel
    @ObservedObject private var freedv: FreeDVReporterModel
    @ObservedObject private var performance: ConnectionPerformanceModel
    /// The rotor, for its row's heading and its page (shared with the Radio tab's accessories).
    @ObservedObject private var rotor: RotorModel
    /// Roundtable, for its row's state.
    @ObservedObject private var roundtable: RoundtableModel
    @ObservedObject var router: ToolsRouter
    @StateObject private var list: ToolListModel
    var isActive: Bool
    /// The pages open over the tab: Spot Hub, then one under it.
    @State private var route: [Page]
    @State private var askingToClear = false
    /// The entry sheet, from the Logbook.
    @State private var logsContact = false
    @Environment(\.iPadLayout) private var iPadLayout
    /// CAT Control's model, shared by its pages while one is open.
    @StateObject private var cat: CatControlHolder

    enum Page: Hashable {
        case spotHub
        case spotHubPage(SpotHubPage.Route)
        case performance
        case freedvReporter
        case txEqualizer
        case pureSignal
        case diversity
        case cwx
        case catControl
        case catControlPage(CatControlModel.Route)
        case tciServer
        case vaxAudio
        case supportBundle
        case rotor
        case roundtable
        /// One room read from Roundtable's page, with its title (`7.236.400 LSB`).
        case roundtableRoom(id: String, title: String)
        case recordings
        case voiceKeyer
        case logbook
        /// A station of the Logbook, with one contact when it was opened from the list.
        case logbookStation(call: String, contact: UUID?)
        case logbookChanges
        case logbookSettings

        var title: String {
            switch self {
            case .spotHub: return "Spot Hub"
            case .spotHubPage(let page): return page.title
            case .performance: return "Connection and performance"
            case .freedvReporter: return "FreeDV Reporter"
            case .txEqualizer: return "TX Equalizer"
            case .pureSignal: return "PureSignal"
            case .diversity: return "Diversity"
            case .cwx: return "CWX"
            case .catControl: return "CAT Control"
            case .catControlPage(let page): return page.title
            case .tciServer: return "TCI Server"
            case .vaxAudio: return "VAX Audio"
            case .supportBundle: return "Support Bundle"
            case .rotor: return "Rotor"
            case .roundtable: return "Roundtable"
            case .roundtableRoom(_, let title): return title
            case .recordings: return "Recordings"
            case .voiceKeyer: return "Voice Keyer"
            case .logbook: return "Logbook"
            case .logbookStation(let call, _): return call
            case .logbookChanges: return "Changes"
            case .logbookSettings: return LogbookSettingsPage.title
            }
        }

        /// The page a row of the list opens.
        init(_ page: StationToolList.Page) {
            switch page {
            case .spotHub: self = .spotHub
            case .freedvReporter: self = .freedvReporter
            case .txEqualizer: self = .txEqualizer
            case .pureSignal: self = .pureSignal
            case .diversity: self = .diversity
            case .cwx: self = .cwx
            case .catControl: self = .catControl
            case .tciServer: self = .tciServer
            case .vaxAudio: self = .vaxAudio
            case .performance: self = .performance
            case .supportBundle: self = .supportBundle
            case .rotor: self = .rotor
            case .roundtable: self = .roundtable
            case .recordings: self = .recordings
            case .voiceKeyer: self = .voiceKeyer
            case .logbook: self = .logbook
            }
        }

        /// The Logbook or a page under it.
        var isLogbook: Bool {
            switch self {
            case .logbook, .logbookStation, .logbookChanges, .logbookSettings: return true
            default: return false
            }
        }

        /// CAT Control's page or one under it.
        var isCat: Bool {
            switch self {
            case .catControl, .catControlPage: return true
            default: return false
            }
        }
    }

    init(app: AppModel, flow: ConnectionFlow, spots: SpotsModel,
         router: ToolsRouter = ToolsRouter(), isActive: Bool = true, route: [Page] = []) {
        self.app = app
        self.flow = flow
        self.spots = spots
        freedv = app.freedv
        performance = app.connectionPerformance
        rotor = app.main.rotor
        roundtable = app.roundtable
        self.router = router
        _list = StateObject(wrappedValue: ToolListModel(mirror: app.mirror, catalogFeed: app.main.catalogFeed))
        self.isActive = isActive
        _route = State(initialValue: route)
        // Made once for the tab, however often SwiftUI makes the view
        // again: a StateObject's value is built only when first installed.
        _cat = StateObject(wrappedValue: CatControlHolder(route: route) {
            CatControlModel(mirror: app.mirror, commands: app.commands, records: app.records)
        })
    }

    /// `saved` when the tool it opens is on the list and can open here; the
    /// list itself otherwise. CAT channels are the Core's fixed four.
    static func restored(_ saved: [Page], entries: [StationToolList.Entry]) -> [Page] {
        guard let top = saved.first,
              entries.contains(where: { $0.enabled && $0.page.map(Page.init) == top }) else {
            return []
        }
        return Array(saved.prefix { page in
            if case .catControlPage(.channel(let number)) = page {
                return StationCat.channels.contains(number)
            }
            return true
        })
    }

    private func restorePlace() {
        guard let saved = router.pendingRestore, app.mirror.isSnapshotComplete, !app.mirror.isStale,
              app.main.catalogFeed.catalog != nil || app.main.catalogFeed.needsNewerCore else {
            return
        }
        router.restoreDone()
        let found = Self.restored(saved, entries: list.entries)
        guard route.isEmpty, !found.isEmpty else { return }
        cat.follow(found)
        route = found
    }

    /// Opens a page; CAT Control's model is made as its first page opens.
    private func open(_ page: Page) {
        cat.follow(route + [page])
        route.append(page)
    }

    var body: some View {
        let link = LinkState(connection: app.connection, roundTripMs: app.roundTripMs, offline: flow.offline,
                             relayed: app.linkRelayed)
        let core = RadioCoreCard.name(coreName: app.main.coreName, coreHost: app.coreHost)
        VStack(spacing: 0) {
            if let page = route.last {
                ConnectChrome.NavBar(title: page.title, back: route.dropLast().last?.title ?? "Tools",
                                     onBack: { route.removeLast() }) {
                    trailing(page, link: link, core: core)
                }
            } else {
                ConnectChrome.NavBar(title: "Tools") {
                    LinkChip(link: link, core: core)
                }
            }
            if route.last == .performance {
                ConnectionPerformanceView(input: performance.input,
                    onSelectRange: { performance.selectRange($0) },
                    onResetSessionStats: { performance.resetSessionStats() })
                    .onAppear { if isActive { performance.open(attempt: flow.attempt) } }
                    .onDisappear { performance.close() }
            } else if case .roundtableRoom(let id, _)? = route.last {
                RoundtableToolsRoomPage(roundtable: app.roundtable, slices: app.main.slices,
                                        transmit: app.main.transmit, roomId: id,
                                        stationCallsign: app.freedv.callsign)
            } else if route.last == .recordings {
                RecordingsListPage(model: app.recordingsList)
            } else if route.last == .voiceKeyer {
                VoiceKeyerPage(model: app.voiceKeyer, take: app.main.take, settings: app.phoneSettings)
            } else if route.last == .freedvReporter {
                // The list scrolls under its filters, with your status below it.
                FreeDVReporterPage(freedv: freedv)
            } else if route.last == .logbookSettings {
                LogbookSettingsPage(model: app.logbookSettings, settings: app.phoneSettings)
            } else if let page = route.last, page.isLogbook {
                LogbookScreen(model: app.logbook, study: app.logStudy, rotor: rotor, page: page, open: { open($0) },
                              logContact: { logsContact = true },
                              logAgain: { call in
                                  app.logEntry.start(with: call)
                                  logsContact = true
                              },
                              form: LogPanelConfig(model: app.logEntry, transmit: app.main.transmit, slices: app.main.slices,
                                                   settings: app.phoneSettings, linkUp: app.connection == .connected,
                                                   study: app.logStudy)) {
                    if route.last == page {
                        route.removeLast()
                    }
                }
            } else if let page = route.last, Self.stationPages.contains(page) {
                stationPage(page)
            } else if let page = route.last, page.isCat, let model = cat.model {
                CatControlScreen(model: model, page: page) { open(.catControlPage($0)) }
            } else {
                ScrollView {
                    content
                        .padding(12)
                        .padding(.bottom, 8)
                }
            }
        }
        .background(ChromeColours.page.ignoresSafeArea(edges: [.top, .horizontal]))
        .onChange(of: router.txEqualizerRequest) { _, _ in
            route = [.txEqualizer]
        }
        .onChange(of: router.roundtableRequest) { _, _ in
            route = [.roundtable]
        }
        .onChange(of: router.spotHubRequest) { _, _ in
            route = [.spotHub]
        }
        .onChange(of: router.recordingsRequest) { _, _ in
            route = [.recordings]
        }
        .onChange(of: router.voiceKeyerRequest) { _, _ in
            route = [.voiceKeyer]
        }
        .onChange(of: router.logbookRequest) { _, _ in
            if iPadLayout.isIPad, case .logbookStation? = router.logbookPage {
                // Beside the list, which then has the station's contacts.
                app.logStudy.show(router.logbookPage)
                route = [.logbook]
            } else {
                route = [.logbook] + (router.logbookPage.map { [$0] } ?? [])
            }
        }
        .onChange(of: router.listRequest) { _, _ in
            route = []
        }
        .onChange(of: router.performanceRequest) { _, _ in
            route = [.performance]
            if isActive { performance.open(attempt: flow.attempt) }
        }
        .onChange(of: isActive) { _, shown in
            if route.last == .performance {
                if shown { performance.open(attempt: flow.attempt) } else { performance.close() }
            }
            // Another tab in front ends a nudge held on the rotor page.
            if !shown, route.last == .rotor {
                rotor.sceneLeft()
            }
        }
        .onChange(of: flow.attempt) { _, next in performance.setAttempt(next) }
        .onChange(of: route) { _, next in
            cat.follow(next)
            router.routeChanged(next)
        }
        // The place kept from last time, once the Core's list says it exists.
        .onChange(of: router.pendingRestore, initial: true) { _, _ in restorePlace() }
        .onChange(of: list.entries) { _, _ in restorePlace() }
        .sheet(isPresented: $logsContact) { LogEntryHost(app: app) }
        .confirmationDialog("Clear all spots?", isPresented: $askingToClear, titleVisibility: .visible) {
            Button("Clear all spots", role: .destructive) {
                spots.clearAll()
            }
        } message: {
            Text("This clears the Core's spots for every device.")
        }
    }

    @ViewBuilder
    private var content: some View {
        switch route.last {
        case nil:
            VStack(alignment: .leading, spacing: 10) {
                if let older = flow.olderCore {
                    // An older Core (D23): what it can't do is greyed where it sits.
                    OlderCoreNotice(core: older)
                }
                SpotHubPage.Card {
                    ForEach(Array(entries.enumerated()), id: \.element.id) { index, entry in
                        if index > 0 {
                            SpotHubPage.Line()
                        }
                        row(entry)
                    }
                }
                // This phone's auto-turn choice, off by default: with it off, tuning never moves the rotor.
                SpotHubPage.Heading(text: "Rotor setting", tag: .thisPhone)
                    .padding(.top, 12)
                SpotHubPage.Card {
                    SpotHubPage.SettingRow(title: SpotsModel.turnBeamOnTuneTitle,
                                           detail: spots.turnBeamOnTune ? SpotsModel.turnBeamOnTuneOnDetail
                                               : SpotsModel.turnBeamOnTuneOffDetail) {
                        SpotHubPage.OnOff(isOn: spots.turnBeamOnTune, identifier: "tools.rotorTurnOnTune") {
                            spots.setTurnBeamOnTune(!spots.turnBeamOnTune)
                        }
                    }
                }
            }
        case .spotHub?:
            SpotHubPage(spots: spots) { route.append(.spotHubPage($0)) }
        case .roundtable?:
            RoundtableToolsPage(roundtable: app.roundtable, slices: app.main.slices,
                                stationCallsign: app.freedv.callsign, stationGrid: app.freedv.gridSquare) { room in
                // A row reads the room; no slice moves.
                open(.roundtableRoom(id: room.id, title: RoundtableText.headerFrequency(room.hz) + " "
                                         + RoundtableText.modeLabel(room.family)))
            }
        case .spotHubPage(.list)?:
            SpotListPage(spots: spots)
        case .spotHubPage(.display)?:
            SpotDisplayPage(spots: spots)
        case .spotHubPage(.source(.freeDv))?:
            FreeDVSourcePage(freedv: freedv, spots: spots)
        case .spotHubPage(.source(.hamDv))?:
            HamDVSourcePage(hamdv: app.hamdv, spots: spots) { route.append(.spotHubPage(.identity)) }
        case .spotHubPage(.source(let source))?:
            SpotSourcePage(spots: spots, source: source)
        case .spotHubPage(.identity)?:
            SpotIdentityPage(spots: spots)
        case .performance?, .freedvReporter?, .txEqualizer?, .pureSignal?, .diversity?, .cwx, .catControl?,
             .catControlPage?, .tciServer?, .vaxAudio?, .supportBundle?, .rotor?, .roundtableRoom?, .recordings?,
             .voiceKeyer?, .logbook?, .logbookStation?, .logbookChanges?, .logbookSettings?:
            EmptyView()
        }
    }

    /// The pages of the Core's tools, each with its own scrolling and number pad.
    private static let stationPages: Set<Page> = [.txEqualizer, .pureSignal, .diversity, .cwx, .tciServer, .vaxAudio,
                                                  .supportBundle, .rotor]

    @ViewBuilder
    private func stationPage(_ page: Page) -> some View {
        switch page {
        case .txEqualizer:
            TxEqualizerScreen(model: TxEqualizerModel(mirror: app.mirror, transmit: app.main.transmit,
                                                       commands: app.commands))
        case .pureSignal:
            ToolScreen(model: PureSignalModel(mirror: app.mirror, transmit: app.main.transmit,
                                              catalogFeed: app.main.catalogFeed)) {
                PureSignalPage(model: $0)
            }
        case .diversity:
            ToolScreen(model: app.diversity) {
                DiversityPage(model: $0)
            }
        case .cwx:
            ToolScreen(model: CwxModel(mirror: app.mirror, commands: app.commands, lease: app.main.transmit.remoteCwLease,
                                       transmit: app.main.transmit)) {
                CwxPage(model: $0, take: app.main.take)
            }
        case .tciServer:
            ToolScreen(model: TciServerModel(mirror: app.mirror, commands: app.commands, records: app.records),
                       pad: { $0.pad }) {
                TciServerPage(model: $0)
            }
        case .vaxAudio:
            ToolScreen(model: VaxAudioModel(mirror: app.mirror, records: app.records)) {
                VaxAudioPage(model: $0)
            }
        case .supportBundle:
            ToolScreen(model: app.supportBundle) {
                SupportBundlePage(model: $0, log: app.coreLog)
            }
        case .rotor:
            ToolScreen(model: app.main.rotor) {
                RotorPage(model: $0)
            }
        default:
            EmptyView()
        }
    }

    /// The list, with Roundtable's row after FreeDV Reporter.
    private var entries: [StationToolList.Entry] {
        StationToolList.withRoundtable(list.entries, reason: roundtable.coreReason)
    }

    /// One tool on the list: its line, where it runs, and why it is greyed.
    private func row(_ entry: StationToolList.Entry) -> some View {
        var detail = entry.detail
        var enabled = entry.enabled && entry.page != nil
        if entry.page == .freedvReporter, entry.enabled {
            // FreeDV Reporter opens once the Core runs it.
            detail = freedvDetail
            enabled = freedv.runsReporter
        }
        if entry.page == .rotor, entry.enabled {
            // The heading, and where it is turning.
            detail = rotor.toolLine
        }
        if entry.page == .recordings, entry.enabled,
           let reason = app.recordings.unavailableReason(needs: RecordingsClient.recordingsVersion) {
            // A Core that lists Recordings but does not offer this app their verbs (V9).
            detail = reason
            enabled = false
        }
        if entry.page == .voiceKeyer, entry.enabled,
           let reason = app.recordings.unavailableReason(needs: RecordingsClient.voiceKeyerVersion) {
            // A Core that lists the voice keyer but offers this app no voice keyer verbs (V9).
            detail = reason
            enabled = false
        }
        let identifier = entry.page == .performance ? "tools.connectionPerformance" : "tools.\(entry.id)"
        let badge = entry.page == .logbook ? LogbookModel.questionsText(app.logbook.questions) : nil
        return SpotHubPage.Row(title: entry.title, detail: detail, tag: entry.tag, badge: badge, enabled: enabled,
                               identifier: identifier) {
            if let page = entry.page {
                open(Page(page))
            }
        }
    }

    /// FreeDV Reporter's line on Tools: what it lists, or why it can't open.
    private var freedvDetail: String {
        freedv.runsReporter ? "Stations on the air, as the Core hears them" : FreeDVReporterModel.olderCoreReason
    }

    @ViewBuilder
    private func trailing(_ page: Page, link: LinkState, core: String) -> some View {
        switch page {
        case .spotHubPage(.list):
            // Clear all spots, as the Display page's Clear, asked first.
            Button("Clear") {
                askingToClear = true
            }
            .font(.system(size: 15, weight: .semibold))
            .foregroundStyle(spots.clearReason == nil ? ChromeColours.accentText : ChromeColours.buttonOffText)
            .disabled(spots.clearReason != nil)
            .accessibilityLabel("Clear all spots")
            .accessibilityIdentifier("spotList.clear")
        case .spotHubPage(.source), .spotHubPage(.identity):
            // The bar's words keep one size, so the tag grows only so far.
            SetupTagBadge(tag: .core)
                .dynamicTypeSize(...DynamicTypeSize.xxxLarge)
        case .freedvReporter:
            // The desktop's Open Website, in Safari.
            Link("Website", destination: FreeDVReporterModel.website)
                .font(.system(size: 15, weight: .semibold))
                .foregroundStyle(ChromeColours.accentText)
                .accessibilityIdentifier("freedv.website")
        case .recordings:
            // The Core chip, and Select for deleting or sharing several.
            RecordingsListPage.Trailing(model: app.recordingsList)
        case .voiceKeyer:
            SetupTagBadge(tag: .core)
        case .logbookStation(_, let contact?):
            LogbookScreen.Edit(model: app.logbook, contact: contact)
        case .logbook:
            HStack(spacing: 6) {
                LogbookScreen.Gear { open($0) }
                LinkChip(link: link, core: core)
            }
        case .logbookStation, .logbookChanges, .logbookSettings:
            LinkChip(link: link, core: core)
        case .spotHub, .spotHubPage(.display), .performance, .txEqualizer, .pureSignal, .diversity, .cwx, .catControl,
             .catControlPage, .tciServer, .vaxAudio, .supportBundle, .rotor, .roundtable, .roundtableRoom:
            LinkChip(link: link, core: core)
        }
    }
}

/// CAT Control's model while one of its pages is open: made as the first
/// opens, once, and let go when the last of them closes.
@MainActor
final class CatControlHolder: ObservableObject {
    @Published private(set) var model: CatControlModel?
    private let make: () -> CatControlModel

    init(route: [ToolsTab.Page] = [], make: @escaping () -> CatControlModel) {
        self.make = make
        follow(route)
    }

    /// Follows the pages open over the tab.
    func follow(_ route: [ToolsTab.Page]) {
        if !route.contains(where: \.isCat) {
            if model != nil {
                model = nil
            }
        } else if model == nil {
            model = make()
        }
    }
}

/// CAT Control's page, or one under it, over the number pad they share.
private struct CatControlScreen: View {
    @ObservedObject var model: CatControlModel
    let page: ToolsTab.Page
    let open: (CatControlModel.Route) -> Void

    var body: some View {
        ZStack(alignment: .bottom) {
            ScrollView {
                content
                    .padding(12)
                    .padding(.bottom, 8)
            }
            ValuePadLayer(pad: model.pad)
        }
    }

    @ViewBuilder
    private var content: some View {
        switch page {
        case .catControlPage(.channel(let number)):
            CatChannelPage(model: model, number: number)
        case .catControlPage(.options):
            CatOptionsPage(model: model)
        case .catControlPage(.ptt):
            CatPttPage(model: model)
        case .catControlPage(.test):
            CatTestPage(model: model)
        default:
            CatControlPage(model: model, open: open)
        }
    }
}
