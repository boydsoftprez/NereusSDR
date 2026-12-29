// NereusSDR for iOS: the app's model of its Core: the session and everything fed from it
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-30: Share Roundtable path preferences through the station settings proxy. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: Roundtable plan Task 17, the Roundtable model the screens
// read, tied to this app's session. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable plan Task 18, the Panadapter tab's swipes, shared
// by the tab bar and the band. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 16, the recordings client wired to this phone's
//   device id and PTT, fed the session's events. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 17, Tools > Recordings and Setup > Recording
//   settings, kept while the tabs are rebuilt. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 18, the voice keyer: Tools > Voice Keyer, VOICE,
//   and PTT stopping this phone's message. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 19, the iPad's Recordings panel, kept while the
//   screens are rebuilt. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 28, the Digital Spectrum Recorder on Pan 1
//   and its Setup page. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Rewind plays on release at the active slice's frequency
//   (DsrPanModel.activeSliceHz). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: Every tune of the active slice reaches the recorder
//   (DsrPanModel.sliceTuned). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: The band leaves its live spectrum out while the recorder
//   shows the past (DsrPanModel.hidesLiveSpectrum). J.J. Boyd (KG4VCF),
//   AI-assisted via Claude Code.
// 2026-11-17: PR 808: the past spectrum is the band's own trace drawing, and
//   the band draws the past itself only as far as its picture runs whole.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: PR 808 part 2: the band's view holds while the recorder shows
//   the past (BandModel.viewHeld). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-18: The Roundtable sheet's dragged height, kept until the app quits.
//   J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
// 2026-12-23: Station logbook plan Task 33, the Logbook's Activate, Awards and Map pages, and nearby parks and summits.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 32, the contact being typed, Logbook settings and this phone's grid.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 31, the station logbook, fed the session's events.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-27: Driving Mode plan Task 6, the Driving page's state, made and kept only with its switch on.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Combine
import Foundation
import NereusBand
import NereusLink
import NereusMedia
import NereusMirror
import NereusModels

/// Everything the screens read about the connected Core, and the way to
/// connect to one. It owns the session and feeds each of its events, in
/// order, to the mirror, the settings proxy, the command client and media
/// control, then to ``connection``. One off-main reader admits every event
/// into a lossless FIFO; the main actor handles ready prefixes of at most
/// 32, without waiting for a batch to fill. The mirror takes each message
/// synchronously; the command client and media control take theirs
/// through their own ordered lanes (``SessionEventLanes``), so a write's
/// answer never waits behind the hops for the readings before it. The
/// messages that move the session or the transmit state wait for both
/// lanes and then for every consumer in turn, as they always did. The
/// clients live as long as the app:
/// they send through whichever session is current, so a screen holds them
/// across reconnects and a change of Core.
///
/// Finding Cores on the network, pairing and remote access arrive in their
/// own tasks; each adds its own member here and a way into ``connect(to:trust:authenticator:transportFactory:clock:)``.
@MainActor
final class AppModel: ObservableObject {
    /// The session to the current Core, or nil when none is chosen.
    @Published private(set) var session: StationSession? {
        didSet { eventLanesFollowSession() }
    }
    /// Where the connection has got to.
    @Published private(set) var connection: ConnectionState = .notConnected
    /// The link's latest round-trip time in milliseconds, once a ping has
    /// been answered in this session.
    @Published private(set) var roundTripMs: Int?
    /// The address of the Core this session reaches.
    @Published private(set) var coreHost: String?
    /// The band's sound is muted on this phone: the Core is asked for none.
    @Published private(set) var audioMuted = false
    /// The Core's `hello` in the current session, once it has sent one:
    /// the link versions it speaks.
    @Published private(set) var stationHello: LinkMessage.Hello?
    /// The session is up through the remote access service's relay: the
    /// link chip says Relay, and back on the air says so.
    @Published private(set) var linkRelayed = false

    /// The Core's objects, capabilities and telemetry.
    /// Setup, Audio, On this phone, Audio quality (R-IOS-09).
    let audioQuality: AudioQualityModel
    let mirror: MirrorStore
    /// The settings the Core keeps.
    let settings: SettingsProxyClient
    /// Commands to the Core.
    let commands: CommandClient
    /// The media connection: audio and the band's display.
    let media: MediaControlClient
    /// The settings this phone keeps for itself.
    let phoneSettings: PhoneSettings
    /// The band's sound on this phone: playing while connected, and where it
    /// plays. Nil where there is no sound (the tests).
    let audio: AudioSessionController?
    /// The same feed object MediaControlClient plays from, observed asynchronously.
    private let diagnosticsPlayback: AudioPlaybackCore?
    lazy var connectionPerformance = ConnectionPerformanceModel(app: self, playback: diagnosticsPlayback)
    /// The main screen: the band, its display subscription and the RX panel.
    let main: MainScreenModel
    /// The Core's questions and notices about the other devices on it.
    let devices: SeveralDevicesClient
    /// The long session: what the band asks for, the data counters, the
    /// sleep timer and the screen.
    let longSession: SessionController
    /// The Core's record streams: its spots and its spot sources' consoles.
    let records: RecordStreamClient
    /// The Core's recordings and voice keyer (the recording design of
    /// 2026-11-15). Its voice messages keep this phone's PTT keepalives
    /// going while the Core sends this phone's message.
    let recordings: RecordingsClient
    /// The station logbook on this phone, one for the app, showing the log of the Core it is on.
    let logbook: LogbookModel
    /// This phone's grid square, found only when the operator turned that on.
    lazy var phonePlace = PhonePlace()
    /// The contact being typed; kept here, so closing the sheet loses nothing.
    lazy var logEntry: EntryModel = EntryModel(logbook: logbook, settings: phoneSettings, place: phonePlace, nearby: nearbyPlaces,
                                   activations: logStudy.activations) { [weak self] in
        guard let self, mirror.isSnapshotComplete, !mirror.isStale,
              let sending = main.slices.entries.first(where: { $0.slice.txSlice }) ?? main.slices.active else {
            return nil
        }
        return EntryModel.Radio(sending: sending, listening: main.slices.active ?? sending)
    }
    /// Logbook settings, in Setup and behind the Logbook's gear.
    lazy var logbookSettings = LogbookSettingsModel(logbook: logbook, settings: phoneSettings, place: phonePlace,
                                                    nearby: nearbyPlaces)
    /// Parks and summits near this phone, worked out on it.
    lazy var nearbyPlaces = NearbyPlaces(logbook: logbook, settings: phoneSettings, place: phonePlace) { [weak self] in
        self?.freedv.callsign ?? ""
    }
    /// The Logbook's Activate, Awards and Map pages.
    lazy var logStudy: LogStudyModel = LogStudyModel(
        logbook: logbook, activations: ActivationModel(logbook: logbook, phoneGrid: { [weak self] in
            self.flatMap { $0.phoneSettings.logFromHere ? $0.phonePlace.grid : nil } ?? ""
        }) { [weak self] in self?.freedv.callsign ?? "" },
        nearby: nearbyPlaces, spots: spots) { [weak self] in self?.logEntry.radio() }
    /// Each flag's Record and Play, the playing bar and the Kept notice.
    lazy var recordingFlag: RecordingFlagModel = {
        let model = RecordingFlagModel(client: recordings)
        model.showRefusal = { [weak slices = main.slices] text in slices?.showReason(text) }
        return model
    }()
    /// Tools > Recordings; kept here, since the Tools tab is rebuilt on every tab switch.
    lazy var recordingsList = RecordingsListModel(client: recordings)
    /// The iPad's Recordings panel in the applet column; kept here, as the list is.
    lazy var recordingsApplet = RecordingsAppletModel(client: recordings)
    /// Setup > Recording settings.
    lazy var recordingSettings = RecordingSettingsModel(client: recordings)
    /// The Digital Spectrum Recorder on Pan 1: its time strip, hours map,
    /// LIVE, SAVE and the past picture, on Pan 1's display and active slice.
    lazy var dsr: DsrPanModel = {
        let model = DsrPanModel(client: recordings)
        Self.wireDsr(model, subscriber: main.subscriber, slices: main.slices, band: main.band)
        return model
    }()
    /// Setup > Digital Spectrum Recorder.
    lazy var dsrSettings = DsrSetupModel(client: recordings)
    /// The voice keyer: Tools > Voice Keyer and VOICE beside PTT, with this
    /// phone's microphone for recording a message.
    lazy var voiceKeyer: VoiceKeyerModel = {
        let model = VoiceKeyerModel(client: recordings,
                                    recorder: PhoneMicClipRecorder(access: SystemMicrophoneAccess()))
        model.showRefusal = { [weak slices = main.slices] text in slices?.showReason(text) }
        Self.wireVoiceKeyer(model, transmit: main.transmit)
        return model
    }()
    /// The Core's spots on the band and Spot Hub.
    let spots: SpotsModel
    /// FreeDV Reporter as the Core runs it; kept here, since the Tools tab is rebuilt on every tab switch.
    let freedv: FreeDVReporterModel
    /// The support bundle this phone collects; kept here, since the Tools tab is rebuilt on every tab switch
    /// and the Core takes a moment to make its bundle.
    lazy var supportBundle = SupportBundleModel(mirror: mirror, commands: commands,
                                                measurements: longSession.measurements)
    /// The Core's log and its logging categories: one for the Support Bundle
    /// page and Setup's Logs page, so the log is asked for while either shows
    /// and one page leaving never stops the other's (D95).
    /// One authoritative Diversity context shared by Tools and the band’s DIV route.
    lazy var diversity = DiversityModel(mirror: mirror, phone: phoneSettings, commands: commands,
        slices: main.slices, captureSender: { [route] in route.captureCommandSender() })
    lazy var coreLog = CoreLogModel(mirror: mirror, commands: commands, records: records)
    /// Roundtable as the Core runs it (spec 11.3): one for the flag lines
    /// and the sheet, tied to this app, so it stops reading as connected
    /// once the app and its session are gone.
    lazy var roundtable = RoundtableModel(mirror: mirror, commands: commands, records: records, settings: settings, catalogFeed: main.catalogFeed, phoneSettings: phoneSettings, owner: self)
    /// Fractional height survives relaunch and changes in screen size.
    var roundtableSheetDragged: RoundtableSheet.Detent? {
        get {
            let top = phoneSettings.double("roundtable.sheetTop", default: -1)
            guard top.isFinite, (0...1).contains(top) else { return nil }
            return .init(top: CGFloat(top))
        }
        set {
            phoneSettings.setDouble(newValue.map { Double($0.top) } ?? -1, for: "roundtable.sheetTop")
        }
    }
    /// The Panadapter tab's swipes (spec 11.3, S1): the band reads its edges, the root its tab bar.
    lazy var swipes = SwipeShortcutModel(settings: phoneSettings)
    /// The speaker at the radio, as the Sound panel shows it: one level and
    /// mute the Core keeps for every window and phone (R-SPK-20).
    lazy var radioSpeaker = RadioSpeakerModel(mirror: mirror)
    /// The speaker at the Core, as the Sound panel shows it: its level and
    /// mute, kept by the Core for every window and phone (R-AUD-29).
    lazy var coreSpeaker = CoreSpeakerModel(mirror: mirror)
    /// The Setup pages the Core describes (R-IOS-18), for as long as it
    /// sends them in the current session.
    let setupFeed: SetupDescriptionFeed
    /// The six PA Values readings and their extrema, on this viewer only.
    let paValues: PaValuesModel
    /// Those pages as the Setup tree shows them, kept while the Core is away.
    lazy var setupPages = SetupDescribedPages(feed: setupFeed, store: mirror,
                                              hello: $stationHello.eraseToAnyPublisher())
    /// Each described control's owner: the settings proxy, the mirror, the
    /// command client or this phone's own stores.
    /// Setup > Hardware > Calibration's Level Cal run and the band's line
    /// while one goes (Level Cal 2).
    lazy var levelCal = LevelCalModel(store: mirror, commands: commands, slices: main.slices)
    /// Setup > PA > Watt Meter's correction for each band.
    lazy var wattMeter = WattMeterCorrectionModel(store: mirror, settings: settings, catalogFeed: main.catalogFeed)
    lazy var setupControls: SetupControlDispatcher = {
        let dispatcher = SetupControlDispatcher(
            store: mirror, feed: setupFeed, settings: settings, commands: commands,
            captureSender: { [route] in route.captureCommandSender() },
            selectedSlice: { [weak slices = main.slices] in slices?.activeSliceId },
            selectionChanges: main.slices.$activeSliceId.eraseToAnyPublisher(), phone: phoneSetupKeys,
            signedInWithDeviceKey: { [weak self] in self?.session?.signsWithDeviceKey ?? false })
        // Enable VOX waits for this phone's microphone line (V15's `gate.micLine`).
        dispatcher.microphoneLineOpen = { [weak transmit = main.transmit] in transmit?.microphoneLine ?? false }
        // Limits a row takes from the radio's transmit ranges (V15's `rangeFrom`).
        dispatcher.catalogueTransmitRange = { [weak catalogFeed = main.catalogFeed] name in
            guard let transmit = catalogFeed?.catalog?.board.transmit else { return nil }
            let range: StationCatalog.Range?
            switch name {
            case "power": range = transmit.power?.range
            case "tunePowerForTxBand": range = transmit.tunePowerForTxBand?.range
            case "tunePower": range = transmit.tunePower?.range
            case "micGainDb": range = transmit.micGainDb
            default: range = nil
            }
            return range.map { SetupDescription.Range(minimum: $0.min, maximum: $0.max, step: $0.step) }
        }
        // NR1's and ANF's Gain and Leak, in the desktop's units.
        dispatcher.catalogueScale = { [weak catalogFeed = main.catalogFeed] property in
            let slots = catalogFeed?.catalog?.noiseReduction?.slots ?? [:]
            for controls in slots.values {
                for control in controls where control.property == property {
                    if case .slider(let slider) = control.kind { return slider.scale }
                }
            }
            return nil
        }
        // What Spectrum Defaults' Size and Hz/bin Target show while Sizing
        // has another control in charge (description 28).
        dispatcher.runningFftSize = { [weak core = main.coreDisplay] in core?.runningFftSize }
        dispatcher.runningBinWidthHz = { [weak core = main.coreDisplay] in core?.runningBinWidthHz }
        paValues.configure(dispatcher)
        return dispatcher
    }()
    /// The toolbar's Display pill: the Core's version 29 Display rows with
    /// their own dispatcher, whose phone rows keep working while the link
    /// is lost (spec section 9).
    lazy var displayPill = DisplayPillSource(
        pages: setupPages, store: mirror, feed: setupFeed, settings: settings, commands: commands,
        captureSender: { [route] in route.captureCommandSender() },
        selectedSlice: { [weak slices = main.slices] in slices?.activeSliceId },
        selectionChanges: main.slices.$activeSliceId.eraseToAnyPublisher(),
        main: main, inner: phoneSetupKeys)
    /// The Driving page's state, while Driving Mode is on (``drivingModel()``).
    private(set) var driving: DrivingModel?
    private var sceneActive = false
    /// The clock the mirror stamps the Core's telemetry with, for its age.
    let mirrorClock: any LinkClock
    /// This phone's settings behind the described controls' phone keys.
    private lazy var phoneSetupKeys = PhoneSetupKeys(main: main, paValues: paValues)
    /// Where Setup's buttons that open another page lead; set by the root
    /// view, which owns the tabs.
    var phoneNavigation: PhoneNavigation? {
        get { phoneSetupKeys.navigation }
        set { phoneSetupKeys.navigation = newValue }
    }

    private let route: SessionRoute
    private var pump: Task<Void, Never>?
    private var eventIntake: SessionEventIntake?
    private var roundTripPump: Task<Void, Never>?
    private var mediaPump: Task<Void, Never>?
    private var transmitStatusPump: Task<Void, Never>?
    private var watches: Set<AnyCancellable> = []
    /// The last request for the band's sound, so each goes in order.
    private var audioRequest: Task<Void, Never>?
    /// The last refusal in the current session, shown with the state that follows it.
    private var refusal: Refusal?
    /// The media peers of a session reached directly: host candidates only.
    private let directPeerFactory: MediaControlClient.PeerFactory
    private let liveDirectPeers: Bool
    /// The media peers of a session that came through the remote access
    /// service, from that connection's ICE settings.
    private let remotePeerFactory: RemotePeerFactory
    private let liveRemotePeers: Bool
    /// The current session's way through the remote access service, when
    /// it came that way.
    private var serviceRoute: (any CoreServiceRoute)?
    var diagnosticsRendezvousRole: String {
        serviceRoute == nil ? "Dialled by address"
            : "Found through the remote access service"
    }
    private var serviceContext: ServiceRouteContext?
    /// The selected route belongs to this logical session, including after
    /// its transport is replaced by an authenticated control move.
    private var selectedRank: PathRacer.Rank?
    private var lastServiceIce: IceSettings?
    /// The Core's own STUN servers (`mediaStunUrls`) for this session, the
    /// first choice for a session dialled by address. Held for the session
    /// only, never written to settings.
    private(set) var coreStunUrls: [String]?
    /// The current session's media route, so a later STUN list reaches it.
    private var currentMediaRoute: MediaRoute?
    private var mediaTunnel: MediaTunnelContext?
    private var nextMediaOwner: UInt64 = 0
    private var mediaOwner: UInt64? {
        didSet { eventLanesFollowSession() }
    }
    /// The current session's lanes to the command client and media control.
    private var eventLanes: SessionEventLanes?
    private var connectIntent: UInt64 = 0
    private var listeningIntent: UInt64?
    var snapshotCompleted: ((StationSession) -> Void)?
    var heldQuestionReceived: ((StationSession, LinkMessage.SessionHeld) -> Void)?
    var heldQuestionEnded: ((StationSession) -> Void)?
    var sessionEnded: ((StationSession, LinkMessage.SessionEnd) -> Void)?
    var safetyMirrorChanged: ((StationSession) -> Void)?

    #if DEBUG
    /// Holds teardown after stopping its session to test overlapping owners.
    var disconnectAfterSessionStopForTesting: (@MainActor () async -> Void)?
    /// Runs as teardown starts, before the session it ends is stopped.
    var disconnectBeforeSessionStopForTesting: (@MainActor () -> Void)?
    var ownsPublishedSessionForTesting: Bool {
        guard let session else { return false }
        return pump != nil && route.session === session
    }
    var retryAvailabilityCheckedForTesting: (@MainActor () async -> Void)?
    var pathRefreshAfterHeartbeatForTesting: (@MainActor () async -> Void)?
    var startBeforeMediaActivationForTesting: (@MainActor () async -> Void)?
    var startAfterMediaActivationForTesting: (@MainActor () async -> Void)?
    var mediaOwnerForTesting: UInt64? { mediaOwner }
    var eventLanesForTesting: SessionEventLanes? { eventLanes }
    var eventIntakeForTesting: SessionEventIntake? { eventIntake }
    /// Counts each Driving page and each set of its models made: none with Driving Mode off.
    var drivingPagesMadeForTesting = 0
    var commandRouteForTesting: SessionRoute { route }
    var winnerAvailabilityCheckedForTesting: (@MainActor () async -> Void)?
    var beforeMediaEventForTesting: (@MainActor (MediaControlEvent) async -> Void)?
    var afterMediaEventForTesting: (@MainActor (MediaControlEvent) async -> Void)?
    #endif

    /// Makes a media peer for a session through the remote access service,
    /// from its control connection's ICE settings.
    typealias RemotePeerFactory = @Sendable (IceSettings?) -> any MediaPeerConnection

    /// `platform` is what transmit reaches in iOS itself (the lock, background
    /// time, the idle timer); the app uses iOS's own, and each test its own.
    #if DEBUG
    /// Only the command-line band fixture supplies this stand-in; a real
    /// session and all command/ordered keying senders keep their own route.
    func useBandFixturePropertySender(_ sender: @escaping @Sendable (LinkMessage.PropertyWrite) async throws -> Void) {
        route.useBandFixturePropertySender(sender)
    }

    /// Only the command-line band fixture supplies this stand-in for the
    /// Core's answers to commands and settings writes, while there is no
    /// session; a real session keeps its own route.
    func useBandFixtureCommandSender(_ sender: @escaping @Sendable (LinkMessage) async throws -> Void) {
        route.useBandFixtureCommandSender(sender)
    }

    /// Only the command-line band fixture's keyed Core
    /// (``UITestBand/keyedArgument``): the link reads as up, so PTT can be
    /// used and its key and release go to the fixture's command sender.
    func useBandFixtureLinkUpForTransmit() {
        connection = .connected
        let transmit = main.transmit
        Task { await transmit.sessionChanged(.ready, owner: 1) }
    }
    #endif

    init(phoneSettings: PhoneSettings = PhoneSettings(),
         mediaPeerFactory: MediaControlClient.PeerFactory? = nil,
         remoteMediaPeerFactory: RemotePeerFactory? = nil,
         playback: AudioPlaybackCore? = nil,
         audio: AudioSessionController? = nil,
         microphone: (@Sendable (MediaUplink) -> any MicrophoneSource)? = nil,
         displaySettings: BandDisplaySettingsStore = BandDisplaySettingsStore(),
         meterSettings: SMeterSettingsStore = SMeterSettingsStore(),
         platform: TransmitModel.Platform = TransmitModel.Platform(),
         sessionSources: SessionController.Sources = .steady(),
         mirrorClock: any LinkClock = SystemLinkClock(),
         logbookFolder: URL? = nil,
         logbookLongAnswer: Duration = LogbookClient.longAnswer) {
        let route = SessionRoute()
        self.route = route
        self.phoneSettings = phoneSettings
        self.audio = audio
        diagnosticsPlayback = playback
        let direct = mediaPeerFactory ?? { MediaPeer() }
        directPeerFactory = direct
        liveDirectPeers = mediaPeerFactory == nil
        remotePeerFactory = remoteMediaPeerFactory ?? AppModel.remoteMediaPeer
        liveRemotePeers = remoteMediaPeerFactory == nil
        self.mirrorClock = mirrorClock
        mirror = MirrorStore(send: { message in try await route.send(message) }, clock: mirrorClock)
        settings = SettingsProxyClient(send: { message in try await route.send(message) },
                                       captureSender: { route.captureCommandSender() }, clock: mirrorClock)
        commands = CommandClient(send: { message in try await route.send(message) },
                                 captureSender: { route.captureCommandSender() },
                                 captureGuardedSender: { route.captureHeartbeatSender() })
        media = MediaControlClient(send: { message in try await route.send(message) },
                                   peerFactory: direct, playback: playback,
                                   onMediaConnected: { await route.mediaConnectionUp() })
        let media = media
        devices = SeveralDevicesClient(store: mirror, settings: settings, commands: commands)
        main = MainScreenModel(mirror: mirror, settings: settings, commands: commands,
                               operations: BandSubscriber.Operations(
                                   subscribe: { subscription in try await media.subscribe(subscription) },
                                   unsubscribe: { endpointId in try await media.unsubscribe(endpointId: endpointId) },
                                   retuneClarity: { endpointId in try await media.retuneClarity(endpointId: endpointId) }),
                               displaySettings: displaySettings, meterSettings: meterSettings, devices: devices,
                               microphone: microphone?(media.uplink), uplink: media.uplink,
                               captureVoxSender: { route.captureVoxSender() },
                               captureTakeSender: { route.captureCommandSender() }, platform: platform,
                               phoneSettings: phoneSettings)
        // MON's route on the media connection (D80, `monitor-audio`).
        main.transmit.monitorRouteSender = { route in await media.setMonitorRoute(route) }
        main.panStack.keptPans = phoneSettings
        main.panStack.paintFps = phoneSettings.displayPaintFps
        longSession = SessionController(settings: phoneSettings, subscriber: main.subscriber, band: main.band,
                                        transmit: main.transmit, sources: sessionSources)
        records = RecordStreamClient(mirror: mirror, commands: commands)
        recordings = Self.recordingsClient(mirror: mirror, commands: commands, transmit: main.transmit)
        // Only the app itself names the folder it keeps its logs in; a test's or a fixture's log is thrown away.
        let logs = logbookFolder ?? FileManager.default.temporaryDirectory
            .appendingPathComponent("logbook-\(UUID().uuidString)", isDirectory: true)
        logbook = LogbookModel(client: LogbookClient(mirror: mirror, commands: commands, folder: logs,
                                                     longTimeout: logbookLongAnswer), folder: logs)
        // The TX panel's AM Mod Monitor (D102), on the Core's record streams.
        main.modMonitor = ModMonitorModel(mirror: mirror, commands: commands, records: records, settings: settings,
                                          slices: main.slices, phone: phoneSettings)
        // The TX panel's SSB Mod Monitor, the same way.
        main.ssbModMonitor = SsbModMonitorModel(mirror: mirror, commands: commands, records: records,
                                                slices: main.slices, phone: phoneSettings)
        spots = SpotsModel(records: records, mirror: mirror, commands: commands, settings: settings,
                           slices: main.slices, catalogFeed: main.catalogFeed, phone: phoneSettings,
                           rotor: main.rotor)
        freedv = FreeDVReporterModel(records: records, mirror: mirror, commands: commands, settings: settings,
                                     spots: spots, slices: main.slices, catalogFeed: main.catalogFeed,
                                     phone: phoneSettings)
        logbook.stationGrid = { [weak freedv] in freedv?.gridSquare ?? "" }
        setupFeed = SetupDescriptionFeed(store: mirror)
        paValues = PaValuesModel(store: mirror, feed: setupFeed, now: { mirrorClock.nowMilliseconds })
        // The audio quality this phone asks for, and the microphone's (R-IOS-09).
        audioQuality = AudioQualityModel(settings: phoneSettings, mirror: mirror, catalogFeed: main.catalogFeed,
                                         media: media, cellular: longSession.$cellular.eraseToAnyPublisher())
        logbook.whenReady = { [weak self] in
            Task { await self?.nearbyPlaces.refresh() }
        }
        // The band's display events, in order, for as long as the client lives.
        let events = media.events
        mediaPump = Task { [weak self] in
            for await event in events {
                guard let self else { return }
                let microphone: MediaControlEvent.MicrophoneLifecycle?
                if case .microphoneLifecycle(let lifecycle) = event {
                    microphone = lifecycle
                } else {
                    microphone = nil
                }
                let delivered = microphone?.event ?? event
                #if DEBUG
                await self.beforeMediaEventForTesting?(delivered)
                #endif
                if let microphone {
                    if self.mediaOwner == microphone.owner, !microphone.authority.isRevoked {
                        switch microphone.change {
                        case .line:
                            self.main.receive(delivered)
                        case .trackClosed:
                            self.main.transmit.microphoneTrackClosed(owner: microphone.owner,
                                                                     sourceAuthority: microphone.authority)
                        }
                    }
                } else {
                    self.main.receive(delivered)
                }
                self.audioQuality.receive(delivered)
                #if DEBUG
                await self.afterMediaEventForTesting?(delivered)
                #endif
                if case .mediaState = delivered, let session = self.session {
                    await self.refreshCurrentPath(on: session)
                }
            }
        }
        // The Core's transmit status goes straight to the PTT, past the
        // events above, which may wait on the screens.
        let statuses = media.transmitStatuses
        let ptt = main.transmit.controller
        transmitStatusPump = Task {
            for await status in statuses {
                await ptt.update(status)
            }
        }
        // The band plays unless muted; the wish carries across connections and launches.
        audioMuted = phoneSettings.audioMuted
        requestAudio(!audioMuted)
        $connection
            .sink { [weak self] state in
                self?.longSession.connectionChanged(state)
            }
            .store(in: &watches)
        // FX: a Core starting a plugin answers nothing for a while. The link
        // waits for it, and no key is sent that would wait there.
        main.rx.fx.$coreLoading.removeDuplicates().dropFirst().sink { [weak self] loading in
            guard let self else { return }
            self.main.transmit.setCoreLoading(loading)
            guard let session = self.session else { return }
            Task { await session.setCoreBusy(loading) }
        }
        .store(in: &watches)
        audio?.$state
            .sink { [weak self] newState in
                self?.connectionPerformance.playbackStateWillChange(newState)
            }
            .store(in: &watches)
        main.transmit.bindProfileFlow(setupControls.txProfiles)
        main.displayPillSource = displayPill
        wireTransmitAudio()
        wireDialHaptics()
        wireDrivingMode()
        // PTT stops this phone's voice message (recording design 6.6); the voice keyer is made on first use.
        main.transmit.voiceMessageStop = { [weak self] in self?.voiceKeyer.pttTapped() ?? false }
    }

    // MARK: Driving Mode

    /// The Driving page's state: made as the page first is, and the same one
    /// until Driving Mode is turned off. Nil while it is off.
    func drivingModel() -> DrivingModel? {
        guard phoneSettings.drivingMode else {
            return nil
        }
        if let driving {
            return driving
        }
        let made = DrivingModel(main: main, settings: phoneSettings, haptics: DialHaptics(feel: .driving))
        made.sceneChanged(active: sceneActive)
        driving = made
        #if DEBUG
        drivingPagesMadeForTesting += 1
        #endif
        return made
    }

    /// The app became active, or stopped being so.
    func sceneChanged(active: Bool) {
        sceneActive = active
        driving?.sceneChanged(active: active)
    }

    private func wireDrivingMode() {
        phoneSettings.objectWillChange
            .sink { [weak self] _ in
                // Sent before the change: look once it has landed.
                Task { @MainActor [weak self] in
                    self?.endDrivingIfOff()
                }
            }
            .store(in: &watches)
    }

    /// Lets the Driving page's state go once Driving Mode is off. One that
    /// still owes the band its view, which waits for this phone to stop
    /// transmitting, goes when it has given it back.
    private func endDrivingIfOff() {
        guard !phoneSettings.drivingMode, let ending = driving else {
            return
        }
        ending.turnedOff()
        guard ending.band.owesView else {
            driving = nil
            return
        }
        ending.band.viewsReturned = { [weak self] in
            guard let self, !self.phoneSettings.drivingMode else {
                return
            }
            self.driving = nil
        }
    }

    /// The dial's haptics follow Setup, Navigation's two switches, now and
    /// whenever this phone's settings change.
    private func wireDialHaptics() {
        applyDialHaptics()
        phoneSettings.objectWillChange
            .sink { [weak self] _ in
                // Sent before the change: apply once it has landed.
                Task { @MainActor [weak self] in
                    self?.applyDialHaptics()
                }
            }
            .store(in: &watches)
    }

    private func applyDialHaptics() {
        main.setDialHaptics(ticksOnDetents: phoneSettings.dialDetentTicks,
                            bumpsOnKilohertz: phoneSettings.dialKilohertzBumps)
    }

    /// Transmit and the phone's sound (Task 55): a call or Siri unkeys and
    /// stops the microphone; while this phone transmits the band follows
    /// the While you transmit settings, which, with the microphone choice,
    /// come from this phone's settings.
    private func wireTransmitAudio() {
        guard let audio else {
            return
        }
        let transmit = main.transmit
        let micLevel = main.micLevel
        audio.onInterruptionBegan = { [weak transmit, weak micLevel] in
            transmit?.interrupted()
            micLevel?.interrupted()
        }
        audio.onMediaServicesReset = { [weak transmit, weak micLevel] in
            transmit?.mediaServicesReset()
            micLevel?.interrupted()
        }
        audio.setMicrophone(phoneSettings.microphone)
        // Play the band through, as last chosen on this phone.
        if let saved = phoneSettings.audioRoute.flatMap(AudioRoute.init(storedForm:)) {
            audio.restoreChoice(saved)
        }
        audio.choiceMade = { [weak phoneSettings] route in phoneSettings?.audioRoute = route.storedForm }
        // MON plays in headphones only: the rule, not a choice (D80).
        audio.setWhileTransmitting(muteBand: phoneSettings.muteBandWhileTalking, monInHeadphonesOnly: true)
        transmit.$transmittingHere.combineLatest(transmit.$mon)
            .sink { [weak audio] transmitting, mon in
                audio?.setTransmitting(transmitting, monitorOn: mon)
            }
            .store(in: &watches)
        // MON needs headphones (D80): the route follows the phone's output.
        audio.$onHeadphones
            .sink { [weak transmit] headphones in
                transmit?.headphonesChanged(headphones)
            }
            .store(in: &watches)
    }

    // MARK: Sound

    /// Mutes or unmutes the band on this phone. Muted, the Core sends no
    /// sound at all; the band keeps showing.
    func setAudioMuted(_ muted: Bool) {
        guard muted != audioMuted else {
            return
        }
        audioMuted = muted
        phoneSettings.audioMuted = muted
        requestAudio(!muted)
    }

    private func requestAudio(_ enabled: Bool) {
        let previous = audioRequest
        let media = media
        audioRequest = Task {
            await previous?.value
            await media.setAudioEnabled(enabled)
        }
    }

    /// The app's model: the Core's audio plays through the phone's audio
    /// session. Without memory for the playback path there is no sound, and
    /// everything else still works.
    static func live() -> AppModel {
        guard let playback = try? AudioPlaybackCore() else {
            return AppModel(sessionSources: .system(), logbookFolder: LogbookModel.appFolder)
        }
        let audio = AudioSessionController(session: SystemAudioSession(),
                                           output: EnginePlaybackOutput(core: playback))
        return AppModel(playback: playback, audio: audio, microphone: { uplink in MicCapture(uplink: uplink) },
                        sessionSources: .system(), logbookFolder: LogbookModel.appFolder)
    }

    // MARK: Connecting

    /// Connects to a Core, ending any session to another first. Returns once
    /// the connection has opened or failed to; ``connection`` follows it
    /// from there.
    func connect(to endpoint: StationEndpoint, trust: StationTrust, authenticator: any StationAuthenticator,
                 transportFactory: @escaping LinkTransportFactory = WebSocketLinkTransport.factory,
                 clock: any LinkClock = SystemLinkClock()) async {
        longSession.cancelSleepExpiry()
        connectIntent &+= 1
        let intent = connectIntent
        await disconnectCurrent(ifIntent: intent)
        guard connectIntent == intent else { return }
        let next = StationSession(endpoint: endpoint, trust: trust, authenticator: authenticator, clock: clock,
                                  transportFactory: transportFactory,
                                  diagnosticEndpointRank: PathRacer.Rank.otherWebSocket.rawValue)
        serviceRoute = nil
        serviceContext = nil
        selectedRank = .otherWebSocket
        await start(next, host: endpoint.host, mediaRoute: .address, connectIntent: intent)
    }

    /// Connects to a paired Core through the remote access service
    /// (R-IOS-16, link document section 20), ending any session to another
    /// first: each attempt dials through `service` and runs the session over
    /// the control connection it opens, and the media connection uses that
    /// connection's ICE settings, with the longer deadline its gathering
    /// needs. `name` stands in for the address the band shows until the
    /// Core names itself. Returns once the connection has opened or failed
    /// to.
    func connect(through service: any CoreServiceRoute, name: String?, trust: StationTrust,
                 authenticator: any StationAuthenticator, clock: any LinkClock = SystemLinkClock()) async {
        longSession.cancelSleepExpiry()
        connectIntent &+= 1
        let intent = connectIntent
        await disconnectCurrent(ifIntent: intent)
        guard connectIntent == intent else { return }
        let next = StationSession(trust: trust, authenticator: authenticator, clock: clock,
                                  transport: { service.makeTransport() })
        serviceRoute = service
        serviceContext = nil
        let rank = service.selectedPathRank.flatMap(PathRacer.Rank.init(rawValue:)) ?? .directIce
        selectedRank = rank
        await start(next, host: name, mediaRoute: .service(service, ice: nil, rank: rank),
                    connectIntent: intent)
    }

    /// Starts one session on the race's already open, identity-verified
    /// transport. The lease can be retired while any setup await is in
    /// progress; every suspension is followed by a liveness check.
    func connect(winner: PathRacer.Winner, name: String?, trust: StationTrust,
                 authenticator: any StationAuthenticator, clock: any LinkClock,
                 transportFactory: @escaping LinkTransportFactory,
                 serviceRetryRoute: (@Sendable () -> any CoreServiceRoute)? = nil,
                 raceAgain: (@Sendable () async throws -> PathRacer.Winner)? = nil) async -> Bool {
        longSession.cancelSleepExpiry()
        connectIntent &+= 1
        let intent = connectIntent
        await disconnectCurrent(ifIntent: intent)
        guard connectIntent == intent, await winner.transport.isAvailable(),
              connectIntent == intent else { return false }
        let context = ServiceRouteContext(ice: winner.mediaIce, path: winner.path)
        let fallback: @Sendable () -> any SessionTransport = {
            switch winner.route {
            case .address(let endpoint): return transportFactory(endpoint, trust)
            case .service:
                guard let route = serviceRetryRoute?() else { return UnavailableServiceRetryTransport() }
                return ContextualServiceTransport(inner: route.makeTransport(), route: route, context: context,
                                                  generation: context.beginRetry())
            }
        }
        let first = InitialSessionTransport(lease: winner.transport, fallback: fallback)
        let next: StationSession
        if let raceAgain {
            let reference = AutomaticSessionReference()
            // Selection runs in StationSession's owned task. The session's
            // normal retry timer and online hold still decide when it runs.
            next = StationSession(trust: trust, authenticator: authenticator, clock: clock,
                                  asyncTransport: { [weak self] in
                if let lease = first.takeFirst() { return lease }
                let chosen = try await raceAgain()
                guard let expected = reference.session, !Task.isCancelled,
                      await self?.adoptRetry(chosen, on: expected) == true else {
                    chosen.transport.close()
                    throw LinkTransportError.failed("retired automatic route")
                }
                return chosen.transport
            })
            reference.session = next
        } else {
            next = StationSession(trust: trust, authenticator: authenticator, clock: clock,
                                  transport: { first.make() })
        }
        selectedRank = winner.rank
        let mediaRoute: MediaRoute
        let host: String?
        switch winner.route {
        case .address(let endpoint):
            serviceRoute = nil
            serviceContext = nil
            mediaRoute = .address
            host = endpoint.host
        case .service(let service):
            serviceRoute = service
            serviceContext = context
            lastServiceIce = winner.mediaIce
            mediaRoute = .service(service, ice: context.ice, rank: winner.rank)
            host = name
        }
        #if DEBUG
        await winnerAvailabilityCheckedForTesting?()
        #endif
        let stillAvailable = await winner.transport.isAvailable()
        guard connectIntent == intent, stillAvailable else {
            if connectIntent == intent { await disconnectCurrent(ifIntent: intent) }
            return false
        }
        let adopted = await start(next, host: host, lease: winner.transport, mediaRoute: mediaRoute,
                                  connectIntent: intent)
        if !adopted, connectIntent == intent { await disconnectCurrent(ifIntent: intent) }
        return adopted
    }

    /// A retry's winner is its own inspected lease. Capture that exact
    /// service route before the session can release its buffered hello.
    private func adoptRetry(_ winner: PathRacer.Winner, on expected: StationSession) async -> Bool {
        guard session === expected, let owner = mediaOwner, let tunnel = mediaTunnel else { return false }
        guard await winner.transport.isAvailable() else { return false }
        #if DEBUG
        await retryAvailabilityCheckedForTesting?()
        #endif
        guard session === expected, mediaOwner == owner, !Task.isCancelled else { return false }
        selectedRank = winner.rank
        let mediaRoute: MediaRoute
        switch winner.route {
        case .address(let endpoint):
            serviceRoute = nil
            serviceContext = nil
            coreHost = endpoint.host
            mediaRoute = .address
        case .service(let route):
            serviceRoute = route
            serviceContext = ServiceRouteContext(ice: winner.mediaIce, path: winner.path)
            lastServiceIce = winner.mediaIce
            mediaRoute = .service(route, ice: winner.mediaIce, rank: winner.rank)
        }
        currentMediaRoute = mediaRoute
        let choice = mediaChoice(for: mediaRoute, tunnel: tunnel)
        guard await media.usePeers(choice.factory, connectDeadline: choice.deadline, owner: owner),
              session === expected, mediaOwner == owner, !Task.isCancelled else { return false }
        guard await media.useDirectLadder(directLadder(for: mediaRoute, tunnel: tunnel), owner: owner),
              session === expected, mediaOwner == owner, !Task.isCancelled else { return false }
        let available = await winner.transport.isAvailable()
        return available && session === expected && mediaOwner == owner && !Task.isCancelled
    }

    var currentPathRank: PathRacer.Rank? {
        if let live = serviceRoute?.selectedPathRank, let rank = PathRacer.Rank(rawValue: live) {
            return rank
        }
        return selectedRank
    }

    func refreshCurrentPath(on expected: StationSession) async {
        guard session === expected, let owner = mediaOwner else { return }
        selectedRank = currentPathRank
        linkRelayed = (selectedRank ?? .otherWebSocket) >= .turn
        let selectedTunnel = await media.selectedTunnel(owner: owner)
        guard session === expected, mediaOwner == owner else { return }
        await expected.setAcceleratedHeartbeat(linkRelayed || selectedTunnel)
        #if DEBUG
        await pathRefreshAfterHeartbeatForTesting?()
        #endif
    }

    func supportsControlMove(on expected: StationSession) -> Bool {
        session === expected && mirror.isSnapshotComplete &&
            (mirror.agreedMinor ?? 0) >= 11 &&
            mirror.capabilityVersion("controlSwitchVersion") >= 1
    }

    /// Read after every suspension in the upgrade path. Local state keeps
    /// the phone from asking for a move during TX; the Core has final say on
    /// MOX delay timers not represented in the mirror.
    func safeToMoveControl(_ expected: StationSession) -> Bool {
        guard supportsControlMove(on: expected), connection == .connected else { return false }
        return mediaLadderState().quiet
    }

    /// This phone's transmit, VOX and the Core's air as the direct media
    /// ladder reads them before each step, fallback and recovery; the same
    /// reading a control move makes. Nothing known reads as keyed.
    func mediaLadderState() -> MediaLadderState {
        guard session != nil, mirror.isSnapshotComplete else { return .unknown }
        // MirrorStore is updated synchronously by the event pump. The band's
        // TransmitModel refreshes on a later MainActor turn, so it cannot be
        // the only source for a move preflight immediately after a TX delta.
        guard !mirror.isStale else { return .unknown }
        var coreOnAir = false
        if mirror.capabilityVersion("txStateVersion") >= 1 {
            guard let state = mirror.object("txState") else { return .unknown }
            for name in ["keyed", "tuning", "twoTone", "txEnding", "holderTransferring"] {
                if state[name] == .bool(true) { coreOnAir = true }
            }
        }
        var voxArmed = mirror.object("transmit")?["voxEnabled"] == .bool(true)
        if mirror.object("transmit")?["tune"] == .bool(true) ||
            mirror.object("radio")?["transmitting"] == .bool(true) ||
            mirror.object("pureSignal")?["twoToneOn"] == .bool(true) { coreOnAir = true }
        let tx = main.transmit
        var keyed = tx.ptt.transmitting
        if tx.ptt.voxArmed || tx.vox { voxArmed = true }
        if tx.coreOnAir || tx.report.keyed || tx.report.txEnding || tx.report.holderTransferring {
            coreOnAir = true
        }
        switch tx.ptt.state {
        case .keying, .keyed, .ending, .unkeying, .waiting, .linkLost, .stillOnAir:
            keyed = true
        case .idle, .refused, .heldElsewhere, .checkingOff:
            break
        }
        return MediaLadderState(keyed: keyed, voxArmed: voxArmed, coreOnAir: coreOnAir,
                                controlRelayed: linkRelayed)
    }

    enum RouteMoveError: Error { case ticketRefused, invalidTicket }
    enum RouteMoveOutcome { case moved, deferredSafety, deferredTicket, failed }

    private final class MoveDeferral: @unchecked Sendable {
        private let lock = NSLock()
        private var reason: RouteMoveOutcome?
        func mark(_ value: RouteMoveOutcome) { lock.withLock { reason = value } }
        var value: RouteMoveOutcome? { lock.withLock { reason } }
    }

    nonisolated static func pathTicket(from answer: CommandResult) throws -> PathTicket {
        guard answer.accepted else { throw RouteMoveError.ticketRefused }
        guard answer.valueEntries.count == 2,
              answer.valueEntries[0].ordinal == 0,
              answer.valueEntries[0].name == "ticket",
              case .utf8(let secret) = answer.valueEntries[0].value,
              answer.valueEntries[1].ordinal == 1,
              answer.valueEntries[1].name == "expiresInMs",
              case .i64(let expiry) = answer.valueEntries[1].value,
              let ticket = PathTicket(secret: secret, expiresInMs: expiry) else {
            throw RouteMoveError.invalidTicket
        }
        return ticket
    }

    /// Called from a separate owned task, never from the serial session
    /// event pump that feeds CommandClient its ticket answer.
    func moveControl(to winner: PathRacer.Winner, on expected: StationSession) async -> RouteMoveOutcome {
        guard safeToMoveControl(expected) else {
            winner.transport.close()
            return .deferredSafety
        }
        guard let current = currentPathRank, winner.rank < current else {
            winner.transport.close()
            return .failed
        }
        let commands = commands
        let deferral = MoveDeferral()
        let moved = await expected.moveControl(to: winner.transport,
            safetyCheck: { [weak self, weak expected] in
                guard let self, let expected else { return false }
                let safe = await self.safeToMoveControl(expected)
                if !safe { deferral.mark(.deferredSafety) }
                return safe
            },
            requestTicket: {
                do {
                    let answer = try await commands.invokeBound("session.pathTicket", arguments: [],
                        timeout: .seconds(10),
                        sender: { [weak expected] message, permit in
                            guard let expected else { throw LinkSendError.notConnected }
                            try await expected.send(message, permit: permit)
                        },
                        stillAllowed: { [weak self, weak expected] in
                            guard let self, let expected else { return false }
                            let safe = await self.safeToMoveControl(expected)
                            if !safe { deferral.mark(.deferredSafety) }
                            return safe
                        })
                    return try Self.pathTicket(from: answer)
                } catch RouteMoveError.ticketRefused {
                    deferral.mark(.deferredTicket)
                    throw RouteMoveError.ticketRefused
                }
            },
            onRouteCommit: { [weak self, weak expected] in
                guard let self, let expected else { return }
                await self.routeDidMove(to: winner, on: expected)
            })
        return moved ? .moved : (deferral.value ?? .failed)
    }

    private func routeDidMove(to winner: PathRacer.Winner, on expected: StationSession) async {
        guard session === expected, let owner = mediaOwner, let tunnel = mediaTunnel else { return }
        selectedRank = winner.rank
        linkRelayed = winner.rank >= .turn
        let mediaRoute: MediaRoute
        switch winner.route {
        case .address(let endpoint):
            serviceRoute = nil
            serviceContext = nil
            coreHost = endpoint.host
            mediaRoute = .address
        case .service(let service):
            serviceRoute = service
            serviceContext = ServiceRouteContext(ice: winner.mediaIce, path: winner.path)
            lastServiceIce = winner.mediaIce
            mediaRoute = .service(service, ice: winner.mediaIce, rank: winner.rank)
        }
        currentMediaRoute = mediaRoute
        let choice = mediaChoice(for: mediaRoute, tunnel: tunnel)
        await expected.setAcceleratedHeartbeat(linkRelayed)
        guard session === expected, mediaOwner == owner else { return }
        _ = await media.useDirectLadder(directLadder(for: mediaRoute, tunnel: tunnel), owner: owner)
        guard session === expected, mediaOwner == owner else { return }
        _ = await media.controlRouteDidMove(peerFactory: choice.factory, connectDeadline: choice.deadline,
            safeToReplace: { [weak self, weak expected] in
                guard let self, let expected else { return false }
                return await self.safeToMoveControl(expected)
            }, owner: owner)
        guard session === expected, mediaOwner == owner else { return }
        await refreshCurrentPath(on: expected)
    }

    private enum MediaRoute {
        case address
        case service(any CoreServiceRoute, ice: IceSettings?, rank: PathRacer.Rank)
    }

    struct MediaChoice {
        let factory: MediaControlClient.PeerFactory
        let deadline: Duration
    }

    /// Makes a direct-address media peer from its configuration, carried
    /// by the Core's tunnel as the ladder's last rung.
    typealias DirectAddressPeerMaker = @Sendable (MediaPeer.Configuration, MediaTunnelContext)
        -> any MediaPeerConnection

    /// The media peer for a session to a Core dialled by address, the
    /// media ladder (R-IOS-16): IPv6 direct, then an IPv4 hole punch
    /// through STUN, then the Core's tunnel, which every peer carries.
    /// The Core's own STUN server (`stunServers`, from `mediaStunUrls`) when
    /// it sent a usable one (``MediaPeer/Configuration/directAddress(stunServers:)``);
    /// else, after a service session in this connection (`serviceIce`), its
    /// STUN server and no relay of this end's own (``IceSettings/forMedia(controlPathRelayed:)``);
    /// and with neither, host candidates and the tunnel. Either way every
    /// candidate type the Core sends but relay is kept, and no relay server
    /// is passed.
    nonisolated static func directAddressMedia(
        serviceIce: IceSettings?, stunServers: [String], tunnel: MediaTunnelContext,
        makePeer: @escaping DirectAddressPeerMaker = { MediaPeer(configuration: $0, route: .tunnel($1)) }
    ) -> MediaChoice {
        let coresOwn = MediaPeer.Configuration.directAddress(stunServers: stunServers)
        let throughService = coresOwn.iceServers.isEmpty ? serviceIce.flatMap {
            try? MediaPeer.Configuration.throughRendezvous($0.forMedia(controlPathRelayed: false))
        } : nil
        let configuration = throughService ?? coresOwn
        // ICE's own deadline whenever a STUN server may be gathered from.
        let deadline = throughService != nil || !configuration.iceServers.isEmpty
            ? IceSettings.connectDeadline : MediaControlClient.connectDeadline
        return MediaChoice(factory: { makePeer(configuration, tunnel) }, deadline: deadline)
    }

    private func mediaChoice(for route: MediaRoute, tunnel: MediaTunnelContext) -> MediaChoice {
        switch route {
        case .address:
            guard liveDirectPeers else {
                return MediaChoice(factory: directPeerFactory, deadline: MediaControlClient.connectDeadline)
            }
            return Self.directAddressMedia(serviceIce: lastServiceIce, stunServers: coreStunUrls ?? [],
                                           tunnel: tunnel)
        case .service(let service, let ice, let rank):
            guard liveRemotePeers else {
                let remote = remotePeerFactory
                return MediaChoice(factory: { remote(ice ?? service.mediaIceSettings()) },
                                   deadline: IceSettings.connectDeadline)
            }
            return MediaChoice(factory: {
                let selectedRank = service.selectedPathRank.flatMap(PathRacer.Rank.init(rawValue:)) ?? rank
                let relay = selectedRank == .webRelay ? service.mediaRelayContext() : nil
                let mediaIce = (ice ?? service.mediaIceSettings())?.forMedia(
                    controlPathRelayed: selectedRank >= .turn)
                let configuration = mediaIce.flatMap { try? MediaPeer.Configuration.throughRendezvous($0) }
                    ?? MediaPeer.Configuration(hostCandidatesOnly: false, refusesRelayCandidates: false)
                return MediaPeer(configuration: configuration,
                                 route: relay.map(MediaPeer.Route.relay) ?? .direct)
            }, deadline: IceSettings.connectDeadline)
        }
    }

    /// The direct media ladder's peers (``MediaDirectLadder``) for a session
    /// dialled by address, whose media can ride the Core's tunnel: a
    /// direct-only peer with the Core's STUN server, else the last service
    /// session's, and the fallback's peer on the tunnel alone. None through
    /// the remote access service, where media has no tunnel.
    private func directLadder(for route: MediaRoute, tunnel: MediaTunnelContext) -> DirectLadderPeers? {
        guard case .address = route else { return nil }
        let state: @Sendable () async -> MediaLadderState = { [weak self] in
            await self?.mediaLadderState() ?? .unknown
        }
        guard liveDirectPeers else {
            return DirectLadderPeers(direct: directPeerFactory, tunnelAlone: nil, state: state)
        }
        let stun = Self.directStunServers(core: coreStunUrls, serviceIce: lastServiceIce)
        return DirectLadderPeers(
            direct: { MediaPeer(configuration: .directAddress(stunServers: stun), route: .direct) },
            tunnelAlone: { MediaPeer(configuration: .tunnelAlone, route: .tunnel(tunnel)) },
            state: state)
    }

    /// The STUN servers a direct-only peer gathers with: the Core's own list
    /// when it holds a usable `stun:` server, else the last service
    /// session's STUN server, else none (host candidates alone).
    nonisolated static func directStunServers(core: [String]?, serviceIce: IceSettings?) -> [String] {
        if let core, !MediaPeer.Configuration.directAddress(stunServers: core).iceServers.isEmpty {
            return core
        }
        guard let server = serviceIce?.stun else { return [] }
        let host = server.host.contains(":") ? "[\(server.host)]" : server.host
        return ["stun:\(host):\(server.port)"]
    }

    /// The Core's `mediaStunUrls` from its capabilities: nil when absent or
    /// not a JSON array of strings.
    nonisolated static func coreStunUrls(in capabilities: [String: MirrorValue]) -> [String]? {
        guard case .text(let text)? = capabilities[MediaDirectLadder.stunUrlsCapability] else { return nil }
        return MediaDirectLadder.stunUrls(fromCapability: text)
    }

    /// A new capabilities message may carry a new STUN list: the next media
    /// peers use it.
    private func coreCapabilitiesChanged(on expected: StationSession, owner: UInt64) async {
        let list = Self.coreStunUrls(in: mirror.capabilities)
        guard list != coreStunUrls else { return }
        coreStunUrls = list
        guard let route = currentMediaRoute, let tunnel = mediaTunnel else { return }
        let choice = mediaChoice(for: route, tunnel: tunnel)
        guard await media.usePeers(choice.factory, connectDeadline: choice.deadline, owner: owner),
              session === expected, mediaOwner == owner else { return }
        _ = await media.useDirectLadder(directLadder(for: route, tunnel: tunnel), owner: owner)
    }

    /// The media peer for a session through the remote access service:
    /// its control connection's ICE settings (``MediaPeer/Configuration/throughRendezvous(_:)``).
    /// Settings that are not complete, which a connection that opened
    /// always has, leave a peer of every candidate type with no servers.
    nonisolated static func remoteMediaPeer(_ ice: IceSettings?) -> any MediaPeerConnection {
        if let ice, let configuration = try? MediaPeer.Configuration.throughRendezvous(ice) {
            return MediaPeer(configuration: configuration)
        }
        return MediaPeer(configuration: MediaPeer.Configuration(hostCandidatesOnly: false,
                                                                refusesRelayCandidates: false))
    }

    /// Starts `next`, the session to the chosen Core, and feeds its events.
    @discardableResult
    private func start(_ next: StationSession, host: String?, lease: PreauthenticatedTransport? = nil,
                       mediaRoute: MediaRoute, connectIntent intent: UInt64) async -> Bool {
        guard connectIntent == intent else { return false }
        nextMediaOwner &+= 1
        let owner = nextMediaOwner
        mediaOwner = owner
        // A session that carries media counts as up only once media is up.
        await next.setWaitsForMedia(true)
        // An over the Core's transmit status still shows on the air finishes
        // before a silent control connection is given up.
        let ptt = main.transmit.controller
        await next.setOwnKeyCheck { [weak ptt] in await ptt?.ownKeyShownOn ?? false }
        #if DEBUG
        await startBeforeMediaActivationForTesting?()
        #endif
        guard mediaOwner == owner, connectIntent == intent else { return false }
        if let lease, !(await lease.isAvailable()) { return false }
        guard mediaOwner == owner, connectIntent == intent else { return false }
        let tunnel = MediaTunnelContext(session: next)
        let activated = await media.activateLogicalSession(next, owner: owner)
        #if DEBUG
        await startAfterMediaActivationForTesting?()
        #endif
        guard activated, mediaOwner == owner, connectIntent == intent else {
            _ = await media.retireLogicalSession(owner: owner)
            await tunnel.close()
            return false
        }
        // A new session's STUN list comes with its own capabilities.
        coreStunUrls = nil
        let choice = mediaChoice(for: mediaRoute, tunnel: tunnel)
        guard await media.usePeers(choice.factory, connectDeadline: choice.deadline, owner: owner),
              await media.useDirectLadder(directLadder(for: mediaRoute, tunnel: tunnel), owner: owner),
              mediaOwner == owner, connectIntent == intent else {
            _ = await media.retireLogicalSession(owner: owner)
            await tunnel.close()
            return false
        }
        currentMediaRoute = mediaRoute
        mediaTunnel = tunnel
        route.use(next)
        session = next
        listeningIntent = intent
        connectionPerformance.attach(session: next, owner: intent, mediaOwner: owner)
        longSession.sessionStarted(owner: intent)
        refusal = nil
        roundTripMs = nil
        stationHello = nil
        linkRelayed = false
        coreHost = host
        let times = next.roundTrips
        roundTripPump = Task { [weak self] in
            for await time in times {
                guard let self, self.session === next, self.mediaOwner == owner,
                      self.listeningIntent == intent else { return }
                self.roundTripMs = Self.shownMilliseconds(time)
            }
        }
        let intake = SessionEventIntake(events: next.events)
        let lanes = SessionEventLanes(session: next, owner: owner, commands: commands, media: media)
        eventIntake = intake
        eventLanes = lanes
        pump = Task { [weak self] in
            eventLoop: while let batch = await intake.nextBatch() {
                for event in batch {
                    guard let self, !Task.isCancelled,
                          self.session === next, self.mediaOwner == owner else {
                        break eventLoop
                    }
                    if case .message(let message) = event, !Self.waitsOnEveryConsumer(message) {
                        if lanes.commands.pendingCount >= Self.eventLaneHighWaterMark
                            || lanes.media.pendingCount >= Self.eventLaneHighWaterMark {
                            await lanes.drain()
                        }
                        self.handleAtOnce(message, event: event, from: next, owner: owner, lanes: lanes)
                    } else {
                        // Everything before it has reached the command client
                        // and media control, as when the pump waited on each.
                        await lanes.drain()
                        await self.handle(event, from: next, owner: owner, lanes: lanes)
                    }
                    if case .stateChanged(.stopped) = event {
                        break eventLoop
                    }
                }
                // Bound consecutive ordinary main-actor work, even when
                // the next prefix is already ready. Never wait to fill it.
                await Task.yield()
            }
            // Close and wake before joining the reader, including one held
            // at capacity. No reader or consumer outlives its session pump.
            await intake.closeAndJoin()
            await lanes.finish()
        }
        await next.connect()
        return session === next && mediaOwner == owner && connectIntent == intent
    }

    /// The phone's network came back or changed. Waiting sessions redial
    /// immediately; a ready session checks its current control path. A
    /// route commit or a media failure decides whether media must move.
    func retryNow() async {
        guard let session else {
            return
        }
        await session.redialNow()
    }

    /// The phone has no network: the session spends no tries until
    /// ``retryNow()``, since none could succeed.
    func holdRetries() async {
        await session?.holdRetries()
    }

    /// A measured round trip in whole milliseconds, rounded up, and never
    /// less than 1: the link chip shows a number only once one is measured,
    /// so a round trip under a millisecond reads "1 ms", never "0 ms".
    nonisolated static func shownMilliseconds(_ time: Duration) -> Int {
        let parts = time.components
        let ms = Double(parts.seconds) * 1000 + Double(parts.attoseconds) / 1e15
        return max(1, Int(ms.rounded(.up)))
    }

    /// Ends the session to the current Core, if any. The mirror keeps the
    /// Core's last values, marked stale.
    func disconnect() async {
        longSession.cancelSleepExpiry()
        connectIntent &+= 1
        await disconnectCurrent(ifIntent: connectIntent)
    }

    /// Captured by an expiring timer before any transmit or leave await.
    var sleepSessionOwner: (listening: UInt64, media: UInt64, session: StationSession)? {
        guard let listeningIntent, let mediaOwner, let session else { return nil }
        return (listeningIntent, mediaOwner, session)
    }

    /// Captures the old control route before sleep crosses command admission.
    /// The route and the caller's permit both remain checked at handoff.
    func captureSleepLeaveSender(ifCurrent expected: StationSession) -> CommandClient.CommandSender? {
        guard session === expected else { return nil }
        return route.captureCommandSender()
    }

    private func disconnectCurrent(ifIntent intent: UInt64) async {
        guard connectIntent == intent else { return }
        // A take belongs to the session ending: nothing it asked or sent
        // carries to the next Core.
        main.take.sessionChanged(.stopped)
        guard let current = session else {
            let pendingOwner = mediaOwner
            let pendingTunnel = mediaTunnel
            nextMediaOwner &+= 1
            mediaOwner = nil
            serviceRoute = nil
            serviceContext = nil
            selectedRank = nil
            lastServiceIce = nil
            coreStunUrls = nil
            currentMediaRoute = nil
            mediaTunnel = nil
            coreHost = nil
            linkRelayed = false
            if let pendingOwner { _ = await media.retireLogicalSession(owner: pendingOwner) }
            await pendingTunnel?.close()
            return
        }
        let endingPump = pump
        let endingTunnel = mediaTunnel
        let endingOwner = mediaOwner
        let endingListeningIntent = listeningIntent
        connectionPerformance.retire()
        #if DEBUG
        disconnectBeforeSessionStopForTesting?()
        #endif
        await current.disconnect()
        #if DEBUG
        await disconnectAfterSessionStopForTesting?()
        #endif
        // The pump ends after handling the session's stop.
        await endingPump?.value
        if let endingOwner { _ = await media.retireLogicalSession(owner: endingOwner) }
        await endingTunnel?.close()
        // A newer teardown may have finished and published another session
        // while this one was suspended. Only its owner clears model state.
        guard session === current else { return }
        if let endingListeningIntent { longSession.sessionEnded(owner: endingListeningIntent) }
        listeningIntent = nil
        pump = nil
        eventIntake = nil
        roundTripPump?.cancel()
        roundTripPump = nil
        roundTripMs = nil
        coreHost = nil
        route.use(nil)
        session = nil
        serviceRoute = nil
        serviceContext = nil
        selectedRank = nil
        lastServiceIce = nil
        coreStunUrls = nil
        currentMediaRoute = nil
        mediaTunnel = nil
        mediaOwner = nil
        linkRelayed = false
        refusal = nil
        connection = .notConnected
    }

    // MARK: Events

    /// The pump is the only lane producer. Below this mark one message
    /// adds at most one command item and two media items (silence and the
    /// event), so the pending counts stay at most 64 and 65 respectively.
    /// Readings below the mark need no suspension to check admission.
    private static let eventLaneHighWaterMark = 64

    /// The lanes stop handing over a session's messages once it is no
    /// longer the app's, as ``handle(_:from:owner:lanes:)`` skips them.
    private func eventLanesFollowSession() {
        guard let lanes = eventLanes, session !== lanes.session || mediaOwner != lanes.owner else { return }
        lanes.stopDelivering()
        eventLanes = nil
    }

    /// Whether the pump waits for both lanes and then for every consumer in
    /// turn before the next message, as it did for every message before the
    /// lanes: a message that moves the session (its `hello`, capabilities,
    /// the snapshot's end, a held or ended session) or the transmit state,
    /// whose silence media control must hold before the mirror goes on, and
    /// whose handling here runs on after the clients. Session state changes
    /// and refusals always wait.
    nonisolated static func waitsOnEveryConsumer(_ message: LinkMessage) -> Bool {
        switch message {
        case .hello, .capabilities, .snapshotComplete, .sessionHeld, .sessionEnd:
            return true
        case .delta(let delta):
            return delta.key == transmitStateKey
        case .objectCreate(let created):
            return created.key == transmitStateKey
        case .objectDestroy(let destroyed):
            return destroyed.key == transmitStateKey
        default:
            return false
        }
    }

    /// The recordings client as the app wires it: the voice keyer's
    /// sender is this phone by the device id the transmit model knows,
    /// and while the Core sends this phone's voice message the PTT keeps
    /// its keepalives going, so the Core's watchdog does not cut the
    /// message (the Task 15 kit's rule). The TX pill asks it whether the
    /// message is on the air.
    static func recordingsClient(mirror: MirrorStore, commands: CommandClient,
                                 transmit: TransmitModel) -> RecordingsClient {
        let ptt = transmit.controller
        let client = RecordingsClient(mirror: mirror, commands: commands,
                                      thisDeviceId: { [weak transmit] in transmit?.thisDeviceId },
                                      voiceMessageSending: { sending in await ptt.setVoiceMessageSending(sending) },
                                      voiceMessageStopping: { await ptt.voiceMessageStopping() })
        transmit.voiceMessageOnAir = { [weak client] in client?.voiceMessageOnAir ?? false }
        return client
    }

    /// The voice keyer as the app wires it: its messages dim while this
    /// phone may not transmit, with the Core's words and fix, and PTT
    /// stops this phone's message instead of keying.
    static func wireVoiceKeyer(_ model: VoiceKeyerModel, transmit: TransmitModel) {
        model.heldFeed = transmit.$permitted.combineLatest(transmit.$permission)
            .sink { [weak model] permitted, permission in
                model?.held = permitted ? nil
                    : (permission ?? TxRefusalInfo(reason: TransmitModel.noRemoteTransmitText))
            }
        transmit.voiceMessageStop = { [weak model] in model?.pttTapped() ?? false }
    }

    /// The recorder on a pan as the app wires it: the past is drawn with
    /// the display the Core accepted for the pan, the active slice is the
    /// one that rewinds, and the band's own minutes come first.
    static func wireDsr(_ model: DsrPanModel, subscriber: BandSubscriber, slices: BandSlicesModel, band: BandModel) {
        model.panView = { [weak subscriber] in
            guard let shown = subscriber?.acceptedDisplay?.subscription else {
                return nil
            }
            return DsrPanView(fftSize: shown.fftSize, windowType: shown.windowType,
                              centreHz: Int64(shown.centreHz.rounded()), spanHz: Int64(shown.spanHz.rounded()),
                              pixels: shown.pixels)
        }
        model.activeSlice = { [weak slices] in slices?.activeSliceId }
        model.activeSliceHz = { [weak slices] in slices?.active?.slice.frequencyHz }
        // Every tune of the active slice, however made: in the past it plays
        // from the picture's top. The publishers send the new values before
        // the model holds them, so the values are passed on.
        model.tunedFeed = slices.$entries.combineLatest(slices.$activeSliceId)
            .compactMap { entries, id -> (Int, Double)? in
                guard let id, let entry = entries.first(where: { $0.id == id }) else {
                    return nil
                }
                return (id, entry.slice.frequencyHz)
            }
            .sink { [weak model] tuned in
                model?.sliceTuned(slice: tuned.0, hz: tuned.1)
            }
        // The band's own picture only as far back as it runs whole: past a
        // gap it was not sent, or a moved view, the Core draws (PR 808).
        model.ownSeconds = { [weak band] in band?.continuousLookBackSeconds ?? 0 }
        model.lookBack = { [weak band] seconds in band?.lookBack(seconds: seconds) }
        // While the past shows, only the past spectrum is drawn.
        band.liveSpectrumHidden = { [weak model] in model?.hidesLiveSpectrum ?? false }
        // The past spectrum is drawn by the band's renderer, as the live trace is.
        band.pastTrace = { [weak model] in model?.pastTrace }
        // While the past shows, the band's view holds (PR 808 part 2).
        band.viewHeld = { [weak model] in model?.inPast ?? false }
        model.pastSpectrumChanged = { [weak band] in band?.pastTraceChanged() }
    }

    /// The Core's transmit state, which ``expectedTransmitSilence()`` reads.
    nonisolated static let transmitStateKey = "txState"

    /// One of the Core's messages that moves neither the session nor the
    /// transmit state: the mirror, the settings and the records take it now,
    /// and the command client and media control get it through their lanes
    /// when they read it. Same order as ``handle(_:from:owner:lanes:)``,
    /// with no wait between messages below the lanes' high-water mark.
    private func handleAtOnce(_ message: LinkMessage, event: StationSession.Event, from expected: StationSession,
                              owner: UInt64, lanes: SessionEventLanes) {
        guard session === expected, mediaOwner == owner else { return }
        mirror.handle(event)
        paValues.handle(event)
        if Self.changesMoveSafety(message) {
            safetyMirrorChanged?(expected)
        }
        settings.handle(event)
        if CommandClient.reads(message) {
            lanes.commands.send(event)
        }
        // After the mirror, which holds the capabilities the streams need.
        records.handle(event)
        devices.handle(event)
        recordings.handle(event)
        logbook.handle(event)
        // Media control already holds an unchanged value; it acts only on a change.
        let silence = expectedTransmitSilence()
        if silence != lanes.sentTransmitSilence {
            lanes.sentTransmitSilence = silence
            lanes.media.send(.transmitSilence(silence))
        }
        if MediaControlClient.reads(message) {
            lanes.media.send(.event(event))
        }
    }

    private func handle(_ event: StationSession.Event, from expected: StationSession,
                        owner: UInt64, lanes: SessionEventLanes) async {
        guard session === expected, mediaOwner == owner else { return }
        if case .stateChanged(let state) = event {
            // Before the command client fails what was waiting: a take
            // from the session that was answers nothing on this one.
            main.take.sessionChanged(state)
        }
        mirror.handle(event)
        paValues.handle(event)
        if case .message(let message) = event, Self.changesMoveSafety(message) {
            safetyMirrorChanged?(expected)
        }
        settings.handle(event)
        await commands.handle(event)
        guard session === expected, mediaOwner == owner else { return }
        // After the mirror, which holds the capabilities the streams need.
        records.handle(event)
        devices.handle(event)
        recordings.handle(event)
        logbook.handle(event)
        let silence = expectedTransmitSilence()
        lanes.sentTransmitSilence = silence
        _ = await media.setExpectedAudioSilenceDuringTransmit(silence, owner: owner)
        #if DEBUG
        lanes.handedForTesting.note(.media(.transmitSilence(silence)))
        #endif
        if case .message(.capabilities) = event {
            await coreCapabilitiesChanged(on: expected, owner: owner)
            guard session === expected, mediaOwner == owner else { return }
        }
        await media.handle(event, owner: owner)
        guard session === expected, mediaOwner == owner else { return }
        switch event {
        case .refused(let reason):
            refusal = reason
        case .stateChanged(let state):
            if state == .ready {
                // How this connection went, read before the screens hear it is up.
                await refreshCurrentPath(on: expected)
                guard session === expected, mediaOwner == owner else { return }
            }
            connection = connectionState(for: state)
            if state == .stopped, let listeningIntent {
                longSession.sessionEnded(owner: listeningIntent)
                self.listeningIntent = nil
                connectionPerformance.retire()
            }
            await main.transmit.sessionChanged(state, owner: owner)
            if state != .ready {
                // A new connection times its own round trip.
                roundTripMs = nil
            }
            // The band plays from the moment the Core is up (media included)
            // until the session ends; through a wait to retry it keeps
            // playing silence, so the app stays alive in the background.
            switch state {
            case .ready:
                audio?.start()
            case .stopped:
                audio?.stop()
            case .idle, .connecting, .authenticating, .receivingSnapshot, .waitingToRetry:
                break
            }
        case .message(.hello(let hello)):
            stationHello = hello
        case .message(.sessionHeld(let held)):
            heldQuestionReceived?(expected, held)
        case .message(.capabilities):
            heldQuestionEnded?(expected)
        case .message(.sessionEnd(let end)):
            sessionEnded?(expected, end)
        case .message(.snapshotComplete):
            snapshotCompleted?(expected)
        case .message:
            break
        }
    }

    func expectedTransmitSilence() -> Bool {
        guard mirror.isSnapshotComplete, !mirror.isStale,
              mirror.capabilityVersion("txStateVersion") >= 1,
              let state = mirror.object("txState") else { return false }
        return ["keyed", "tuning", "txEnding"].contains { state[$0] == .bool(true) }
    }

    nonisolated private static func changesMoveSafety(_ message: LinkMessage) -> Bool {
        switch message {
        case .capabilities, .snapshotComplete:
            return true
        case .delta(let delta):
            return ["txState", "transmit", "radio", "pureSignal"].contains(delta.key)
        case .objectCreate(let created):
            return ["txState", "transmit", "radio", "pureSignal"].contains(created.key)
        case .objectDestroy(let destroyed):
            return ["txState", "transmit", "radio", "pureSignal"].contains(destroyed.key)
        default:
            return false
        }
    }

    private func connectionState(for state: StationSession.State) -> ConnectionState {
        switch state {
        case .idle:
            return .notConnected
        case .connecting:
            return .connecting
        case .authenticating:
            return .signingIn
        case .receivingSnapshot:
            return .loading
        case .ready:
            refusal = nil
            return .connected
        case .waitingToRetry(let seconds):
            return .waitingToRetry(seconds: seconds, reason: refusal)
        case .stopped:
            return refusal.map(ConnectionState.refused) ?? .notConnected
        }
    }
}

/// Consumes the verified lease once. A later session retry makes a fresh
/// transport for the same route and cannot replay the original hello.
private final class InitialSessionTransport: @unchecked Sendable {
    private let lock = NSLock()
    private var lease: PreauthenticatedTransport?
    private let fallback: @Sendable () -> any SessionTransport

    init(lease: PreauthenticatedTransport, fallback: @escaping @Sendable () -> any SessionTransport) {
        self.lease = lease
        self.fallback = fallback
    }

    func make() -> any SessionTransport {
        if let first = takeFirst() { return first }
        return fallback()
    }

    func takeFirst() -> PreauthenticatedTransport? {
        lock.withLock {
            let first = lease
            lease = nil
            return first
        }
    }
}

private final class AutomaticSessionReference: @unchecked Sendable {
    private let lock = NSLock()
    private weak var saved: StationSession?
    var session: StationSession? {
        get { lock.withLock { saved } }
        set { lock.withLock { saved = newValue } }
    }
}

/// One selected service dial's media route. The initial winner supplies the
/// first value; each later same-service retry replaces it before that retry
/// releases its hello to StationSession.
final class ServiceRouteContext: @unchecked Sendable {
    private let lock = NSLock()
    private var savedIce: IceSettings?
    private var savedPath: ConnectionAttempt.Path
    private var generation = 0
    private var retired = false

    init(ice: IceSettings?, path: ConnectionAttempt.Path) {
        savedIce = ice
        savedPath = path
    }

    var ice: IceSettings? { lock.withLock { savedIce } }
    var path: ConnectionAttempt.Path { lock.withLock { savedPath } }

    func beginRetry() -> Int {
        lock.withLock {
            generation += 1
            retired = false
            return generation
        }
    }

    func replace(ice: IceSettings?, path: ConnectionAttempt.Path, generation expected: Int) {
        lock.withLock {
            guard generation == expected, !retired else { return }
            savedIce = ice
            savedPath = path
        }
    }

    func retire(generation expected: Int) {
        lock.withLock {
            if generation == expected { retired = true }
        }
    }
}

/// Captures a service retry's selected pair before the session can process
/// its buffered hello and eventually start media on that connection.
struct ContextualServiceTransport: LinkTransport {
    let inner: any SessionTransport
    let route: any CoreServiceRoute
    let context: ServiceRouteContext
    let generation: Int

    var boundsItsOwnOpening: Bool { inner.boundsItsOwnOpening }
    var selectedRouteObservation: SelectedRouteObservation { inner.selectedRouteObservation }
    var trafficObservation: LinkTrafficObservation? { inner.trafficObservation }
    func setBinaryReceiver(_ receiver: (@Sendable (Data) -> Void)?) { inner.setBinaryReceiver(receiver) }
    @discardableResult func sendBinary(_ frame: Data) -> Bool { inner.sendBinary(frame) }
    @discardableResult func sendBinary(_ frame: Data, ownership: BinaryMediaOwnership) -> Bool {
        inner.sendBinary(frame, ownership: ownership)
    }
    func discardBinary(ownership: BinaryMediaOwnership) { inner.discardBinary(ownership: ownership) }

    func open(onEvent: @escaping @Sendable (LinkTransportEvent) async -> Void) async throws -> Data {
        let digest = try await inner.open(onEvent: onEvent)
        context.replace(ice: route.mediaIceSettings(), path: route.lastTry?.path ?? .direct,
                        generation: generation)
        return digest
    }

    @discardableResult func send(_ text: String) -> Bool { inner.send(text) }
    func ping() { inner.ping() }
    func close() {
        context.retire(generation: generation)
        inner.close()
    }
}

/// A service winner without a factory for later attempts is an integration
/// error. Fail that retry locally instead of reusing a prior dialer's mutable
/// metadata or authenticating on an unowned route.
private struct UnavailableServiceRetryTransport: LinkTransport {
    func open(onEvent: @escaping @Sendable (LinkTransportEvent) async -> Void) async throws -> Data {
        throw LinkTransportError.failed("no service route for retry")
    }
    @discardableResult func send(_ text: String) -> Bool { false }
    func ping() {}
    func close() {}
}
