// NereusSDR for iOS: the settings this phone keeps for itself, in UserDefaults
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-24: Roundtable plan Task 17, the first-run note shown once on
// this phone. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable plan Task 18, the Panadapter tab's three swipes and
// their reset. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-25: Roundtable plan Task 19, the iPad's swipe defaults (both edges
// Off) and where the Roundtable applet sits in its column. J.J. Boyd
// (KG4VCF), AI-assisted via Claude Code.
// 2026-11-15: the flags folded by a tap on their letter, per receiver, as
// the desktop keeps ReceiverFlag_<n>_Collapsed. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.
// 2026-11-16: Recording plan Task 19, the iPad's Recordings panel, off by default.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-17: The switch that takes VOICE off the main screen, on by default.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 32, the Logbook settings this phone keeps.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-27: Driving Mode plan Task 3, the switch for the Driving tab, off by default.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Combine
import Foundation
import NereusBand
import NereusMedia
import UIKit

enum RoundtableSignalFormat: String, CaseIterable {
    case dbm, sUnits, both

    var title: String {
        switch self {
        case .dbm: "dBm"
        case .sUnits: "S-units"
        case .both: "Both"
        }
    }

    var next: Self {
        switch self {
        case .dbm: .sUnits
        case .sUnits: .both
        case .both: .dbm
        }
    }
}

/// The settings Setup marks This phone: kept on the phone in `UserDefaults`,
/// never sent to the Core. Each screen task adds its own settings here as
/// named properties over these accessors. Keys are stored under
/// ``keyPrefix`` so they never meet a system or library key.
@MainActor
final class PhoneSettings: ObservableObject {
    static let keyPrefix = "phone."

    private let defaults: UserDefaults
    /// This device is an iPad: some defaults differ (the swipes' edges).
    /// Each device keeps its own store, so its choices stay its own.
    let isPad: Bool

    init(defaults: UserDefaults = .standard, isPad: Bool? = nil) {
        self.defaults = defaults
        self.isPad = isPad ?? (UIDevice.current.userInterfaceIdiom == .pad)
    }

    func bool(_ key: String, default fallback: Bool) -> Bool {
        defaults.object(forKey: Self.keyPrefix + key) as? Bool ?? fallback
    }

    func setBool(_ value: Bool, for key: String) {
        store(value, for: key)
    }

    func integer(_ key: String, default fallback: Int) -> Int {
        defaults.object(forKey: Self.keyPrefix + key) as? Int ?? fallback
    }

    func setInteger(_ value: Int, for key: String) {
        store(value, for: key)
    }

    func double(_ key: String, default fallback: Double) -> Double {
        defaults.object(forKey: Self.keyPrefix + key) as? Double ?? fallback
    }

    func setDouble(_ value: Double, for key: String) {
        store(value, for: key)
    }

    func string(_ key: String, default fallback: String) -> String {
        defaults.string(forKey: Self.keyPrefix + key) ?? fallback
    }

    func setString(_ value: String, for key: String) {
        store(value, for: key)
    }

    // MARK: Driving (Setup, General, Navigation; Driving Mode design, section 9)

    /// Driving Mode: the Driving tab is on the tab bar. Off until someone
    /// turns it on. Read with `bool(forKey:)`, which also takes the words a
    /// UI test's launch argument carries (`-phone.driving.enabled YES`).
    var drivingMode: Bool {
        get { defaults.bool(forKey: Self.keyPrefix + Self.drivingModeKey) }
        set { setBool(newValue, for: Self.drivingModeKey) }
    }

    static let drivingModeKey = "driving.enabled"

    // MARK: Touch (Setup, General, Navigation; spec section 5.1 item 9)

    /// Drag the band to tune the active slice.
    var dragToTune: Bool {
        get { bool(Self.dragToTuneKey, default: true) }
        set { setBool(newValue, for: Self.dragToTuneKey) }
    }

    /// Tap the band to tune the active slice.
    var tapToTune: Bool {
        get { bool(Self.tapToTuneKey, default: true) }
        set { setBool(newValue, for: Self.tapToTuneKey) }
    }

    /// A tap lands on the nearest step rather than the frequency under the finger.
    var snapTapToStep: Bool {
        get { bool(Self.snapTapToStepKey, default: false) }
        set { setBool(newValue, for: Self.snapTapToStepKey) }
    }

    /// Pinch the band to zoom.
    var pinchToZoom: Bool {
        get { bool(Self.pinchToZoomKey, default: true) }
        set { setBool(newValue, for: Self.pinchToZoomKey) }
    }

    /// What a double tap on the band does: Tune (the default), Center or
    /// None. A value this build does not know reads as the default.
    var doubleTapAction: TuneGestures.DoubleTapAction {
        get {
            TuneGestures.DoubleTapAction(rawValue: string(Self.doubleTapActionKey, default: ""))
                ?? TuneGestures.DoubleTapAction.standard
        }
        set { setString(newValue.rawValue, for: Self.doubleTapActionKey) }
    }

    /// How the band handles taps: at once unless a double tap would do
    /// something else.
    var tapHandling: TuneGestures.TapHandling {
        TuneGestures.tapHandling(tapToTune: tapToTune, doubleTap: doubleTapAction)
    }

    static let dragToTuneKey = "touch.dragToTune"
    static let tapToTuneKey = "touch.tapToTune"
    static let snapTapToStepKey = "touch.snapTapToStep"
    static let pinchToZoomKey = "touch.pinchToZoom"
    static let doubleTapActionKey = "touch.doubleTapAction"

    // MARK: Tuning dial (Setup, General, Navigation; D12, spec section 5.1 item 8)

    /// The tuning dial this phone shows: Off until someone picks one. A
    /// value this build does not know reads as Off.
    var dialKind: DialKind {
        get { DialKind(rawValue: string(Self.dialKindKey, default: "")) ?? DialKind.standard }
        set { setString(newValue.rawValue, for: Self.dialKindKey) }
    }

    /// The dial turns the other way: clockwise tunes down.
    var dialReversed: Bool {
        get { bool(Self.dialReversedKey, default: false) }
        set { setBool(newValue, for: Self.dialReversedKey) }
    }

    /// A light haptic tick on each of the dial's detents.
    var dialDetentTicks: Bool {
        get { bool(Self.dialDetentTicksKey, default: true) }
        set { setBool(newValue, for: Self.dialDetentTicksKey) }
    }

    /// A firmer haptic bump on each whole kilohertz the dial passes.
    var dialKilohertzBumps: Bool {
        get { bool(Self.dialKilohertzBumpsKey, default: true) }
        set { setBool(newValue, for: Self.dialKilohertzBumpsKey) }
    }

    static let dialKindKey = "dial.kind"
    static let dialReversedKey = "dial.reversed"
    static let dialDetentTicksKey = "dial.detentTicks"
    static let dialKilohertzBumpsKey = "dial.kilohertzBumps"

    // MARK: Audio on this phone (spec section 5.4 items 6 to 9; MON plays in headphones only, D80)

    /// The microphone the operator talks into: the iPhone's by default. A
    /// value this build does not know reads as the default.
    var microphone: MicrophoneChoice {
        get { MicrophoneChoice(rawValue: string(Self.microphoneKey, default: "")) ?? MicrophoneChoice.standard }
        set { setString(newValue.rawValue, for: Self.microphoneKey) }
    }

    /// The band is silenced while this phone transmits, so the speaker
    /// can't feed back into the microphone.
    var muteBandWhileTalking: Bool {
        get { bool(Self.muteBandWhileTalkingKey, default: true) }
        set { setBool(newValue, for: Self.muteBandWhileTalkingKey) }
    }

    /// The band's sound is muted on this phone: kept across launches, so a
    /// mute set in a quiet room still holds when the app opens again.
    var audioMuted: Bool {
        get { bool(Self.audioMutedKey, default: false) }
        set { setBool(newValue, for: Self.audioMutedKey) }
    }

    static let audioMutedKey = "audio.muted"

    /// The audio quality this phone asks for: High unless chosen. A value
    /// this build does not know reads as High.
    var audioQuality: AudioQualityChoice {
        get { AudioQualityChoice(rawValue: string(Self.audioQualityKey, default: "")) ?? AudioQualityChoice.standard }
        set { setString(newValue.rawValue, for: Self.audioQualityKey) }
    }

    /// Play the band through, as ``AudioRoute/storedForm`` keeps it: nil
    /// until the operator chooses, which leaves it to iOS.
    var audioRoute: String? {
        get { defaults.string(forKey: Self.keyPrefix + Self.audioRouteKey) }
        set {
            if let newValue {
                setString(newValue, for: Self.audioRouteKey)
            } else {
                reset(Self.audioRouteKey)
            }
        }
    }

    static let audioRouteKey = "audio.route"

    static let microphoneKey = "audio.microphone"
    static let audioQualityKey = "audio.quality"
    static let muteBandWhileTalkingKey = "audio.muteBandWhileTalking"

    // MARK: Connecting (spec section 5.3)

    /// This phone's name on the Cores it pairs with (D65), as the operator
    /// last confirmed it; nil until the first pairing.
    var deviceName: String? {
        get { defaults.string(forKey: Self.keyPrefix + Self.deviceNameKey) }
        set {
            if let newValue {
                setString(newValue, for: Self.deviceNameKey)
            } else {
                reset(Self.deviceNameKey)
            }
        }
    }

    /// The Cores this phone must pair with again before it can sign in,
    /// by their identity keys in base64url (D70, D72). Public keys only.
    var coresNeedingPairing: Set<String> {
        get { Set(defaults.stringArray(forKey: Self.keyPrefix + Self.coresNeedingPairingKey) ?? []) }
        set { store(newValue.sorted(), for: Self.coresNeedingPairingKey) }
    }

    /// The Cores this phone last found too old to be renamed (without
    /// `deviceAdminVersion` 1, D76, D23), by their identity keys in
    /// base64url: Rename is greyed on their rows until one says otherwise.
    var coresWithoutRename: Set<String> {
        get { Set(defaults.stringArray(forKey: Self.keyPrefix + Self.coresWithoutRenameKey) ?? []) }
        set { store(newValue.sorted(), for: Self.coresWithoutRenameKey) }
    }

    /// This phone made a new key (D72), and some Core still lists the old
    /// one: the note under Your Cores says so until every Core is paired again.
    var madeNewKey: Bool {
        get { bool(Self.madeNewKeyKey, default: false) }
        set { setBool(newValue, for: Self.madeNewKeyKey) }
    }

    /// What Reconnect automatically starts as until the operator sets it: off,
    /// JJ's ruling of 2026-11-05. A phone left alone opens on Your Cores.
    static let autoReconnectDefault = false

    /// Opening the app connects to the last Core again, unless the operator
    /// left it with Disconnect or removed it.
    var autoReconnect: Bool {
        get { bool(Self.autoReconnectKey, default: Self.autoReconnectDefault) }
        set { setBool(newValue, for: Self.autoReconnectKey) }
    }

    /// The Core a session last reached ready on, by its identity key in
    /// base64url (a public key); nil after Disconnect or Remove Core.
    var lastCore: String? {
        get { defaults.string(forKey: Self.keyPrefix + Self.lastCoreKey) }
        set {
            if let newValue {
                setString(newValue, for: Self.lastCoreKey)
            } else {
                reset(Self.lastCoreKey)
            }
        }
    }

    /// The Core a session last reached ready on, by its identity key in
    /// base64url, for the top of Your Cores. It is not ``lastCore``: leaving
    /// with Disconnect keeps this, and only Remove Core clears it. Nothing
    /// dials because of it.
    var lastUsedCore: String? {
        get { defaults.string(forKey: Self.keyPrefix + Self.lastUsedCoreKey) }
        set {
            if let newValue {
                setString(newValue, for: Self.lastUsedCoreKey)
            } else {
                reset(Self.lastUsedCoreKey)
            }
        }
    }

    static let autoReconnectKey = "connect.autoReconnect"
    static let lastCoreKey = "connect.lastCore"
    static let lastUsedCoreKey = "connect.lastUsedCore"

    static let deviceNameKey = "connect.deviceName"
    static let coresNeedingPairingKey = "connect.coresNeedingPairing"
    static let madeNewKeyKey = "connect.madeNewKey"
    static let coresWithoutRenameKey = "connect.coresWithoutRename"

    // MARK: Battery and sessions (Setup, General; spec section 5.5 items 9 to 11, D27)

    /// Locked or in another app, the Core stops sending the band; the
    /// sound carries on.
    var soundOnlyWhenAway: Bool {
        get { bool(Self.soundOnlyWhenAwayKey, default: true) }
        set { setBool(newValue, for: Self.soundOnlyWhenAwayKey) }
    }

    /// When the screen stays on: Always by default (D27). A value this
    /// build does not know reads as the default.
    var keepScreenOn: KeepScreenOn {
        get { KeepScreenOn(rawValue: string(Self.keepScreenOnKey, default: "")) ?? KeepScreenOn.standard }
        set { setString(newValue.rawValue, for: Self.keepScreenOnKey) }
    }

    /// The sleep timer: off, or disconnect after 30, 60 or 120 minutes. A
    /// value this build does not offer reads as off.
    var sleepTimer: SleepTimer.Choice {
        get { SleepTimer.Choice(rawValue: integer(Self.sleepTimerKey, default: 0)) ?? .off }
        set {
            if newValue != sleepTimer { sleepTimerWillChange?(newValue) }
            setInteger(newValue.rawValue, for: Self.sleepTimerKey)
        }
    }

    /// The session retires an in-flight expiry before this phone stores a new choice.
    var sleepTimerWillChange: (@MainActor (SleepTimer.Choice) -> Void)?

    /// In Low Power Mode the band drops to Saver.
    var lowPowerDropsToSaver: Bool {
        get { bool(Self.lowPowerDropsToSaverKey, default: true) }
        set { setBool(newValue, for: Self.lowPowerDropsToSaverKey) }
    }

    /// A hot phone slows the band until it cools.
    var hotPhoneSlows: Bool {
        get { bool(Self.hotPhoneSlowsKey, default: true) }
        set { setBool(newValue, for: Self.hotPhoneSlowsKey) }
    }

    static let soundOnlyWhenAwayKey = "session.soundOnlyWhenAway"
    static let keepScreenOnKey = "session.keepScreenOn"
    static let sleepTimerKey = "session.sleepTimer"
    static let lowPowerDropsToSaverKey = "session.lowPowerDropsToSaver"
    static let hotPhoneSlowsKey = "session.hotPhoneSlows"

    // MARK: Where the operator was (restored when a session reaches ready)

    /// The tab last shown; nil before any.
    var navTab: AppTab? {
        get { AppTab(rawValue: string(Self.navTabKey, default: "")) }
        set { storeQuietly(newValue?.rawValue ?? "", for: Self.navTabKey) }
    }

    /// Setup's open pages, in ``SavedPlaces``' stable form.
    var navSetup: [String] {
        get { defaults.stringArray(forKey: Self.keyPrefix + Self.navSetupKey) ?? [] }
        set { storeQuietly(newValue, for: Self.navSetupKey) }
    }

    /// The Tools tab's open pages, in ``SavedPlaces``' stable form.
    var navTools: [String] {
        get { defaults.stringArray(forKey: Self.keyPrefix + Self.navToolsKey) ?? [] }
        set { storeQuietly(newValue, for: Self.navToolsKey) }
    }

    /// The Radio tab's open pages, in ``SavedPlaces``' stable form.
    var navRadio: [String] {
        get { defaults.stringArray(forKey: Self.keyPrefix + Self.navRadioKey) ?? [] }
        set { storeQuietly(newValue, for: Self.navRadioKey) }
    }

    static let navTabKey = "nav.tab"
    static let navSetupKey = "nav.setup"
    static let navToolsKey = "nav.tools"
    static let navRadioKey = "nav.radio"

    // MARK: Data use (Setup, CAT & Network; spec section 5.4 items 11 to 13, D28)

    /// The data mode on Wi-Fi: Full or Balanced, Full by default. Anything
    /// else reads as the default.
    var wifiMode: SessionPolicy.Mode {
        get {
            let mode = SessionPolicy.Mode(rawValue: string(Self.wifiModeKey, default: ""))
            return mode.flatMap { SessionPolicy.Mode.wifiModes.contains($0) ? $0 : nil } ?? SessionPolicy.Mode.wifiDefault
        }
        set { setString(newValue.rawValue, for: Self.wifiModeKey) }
    }

    /// The data mode on cellular: Balanced by default.
    var cellularMode: SessionPolicy.Mode {
        get { SessionPolicy.Mode(rawValue: string(Self.cellularModeKey, default: "")) ?? SessionPolicy.Mode.cellularDefault }
        set { setString(newValue.rawValue, for: Self.cellularModeKey) }
    }

    /// Warn once past 5 GB a month on cellular.
    var cellularWarning: Bool {
        get { bool(Self.cellularWarningKey, default: true) }
        set { setBool(newValue, for: Self.cellularWarningKey) }
    }

    /// The first time on cellular has been noted on the band.
    var cellularNoteShown: Bool {
        get { bool(Self.cellularNoteShownKey, default: false) }
        set { setBool(newValue, for: Self.cellularNoteShownKey) }
    }

    static let wifiModeKey = "data.wifiMode"
    static let cellularModeKey = "data.cellularMode"
    static let cellularWarningKey = "data.cellularWarning"
    static let cellularNoteShownKey = "data.cellularNoteShown"

    // MARK: Roundtable (spec 11.2)

    static let roundtableSignalFormatKey = "roundtable.signalFormat"

    var roundtableSignalFormat: RoundtableSignalFormat {
        get { RoundtableSignalFormat(rawValue: string(Self.roundtableSignalFormatKey, default: "")) ?? .dbm }
        set { setString(newValue.rawValue, for: Self.roundtableSignalFormatKey) }
    }

    /// The note that the station answered Roundtable's first question on
    /// another device was shown on this phone.
    var roundtableFirstRunNoteSeen: Bool {
        get { bool(Self.roundtableFirstRunNoteSeenKey, default: false) }
        set { setBool(newValue, for: Self.roundtableFirstRunNoteSeenKey) }
    }

    static let roundtableFirstRunNoteSeenKey = "roundtable.firstRunNoteSeen"

    /// Where the Roundtable applet sits among the iPad column's applets,
    /// counted from the top: second, under the S-meter, unless the grip
    /// moved it (spec 11.4). Out of range reads as the nearest end.
    var roundtableAppletPosition: Int {
        get { AppletOrder.clamped(integer(Self.roundtableAppletPositionKey, default: AppletOrder.roundtableDefault)) }
        set { setInteger(AppletOrder.clamped(newValue), for: Self.roundtableAppletPositionKey) }
    }

    static let roundtableAppletPositionKey = "applets.roundtablePosition"

    /// The iPad's column holds the Recordings panel (recording design
    /// section 3 and 6.8). Off until turned on in Setup > Recording settings.
    var recordingsAppletShown: Bool {
        get { bool(Self.recordingsAppletShownKey, default: false) }
        set { setBool(newValue, for: Self.recordingsAppletShownKey) }
    }

    static let recordingsAppletShownKey = "applets.recordingsShown"

    /// The round VOICE beside PTT on the main screen. On until turned off
    /// on Tools > Voice Keyer; off, the voice keyer still works from that page.
    var voiceButtonShown: Bool {
        get { bool(Self.voiceButtonShownKey, default: true) }
        set { setBool(newValue, for: Self.voiceButtonShownKey) }
    }

    static let voiceButtonShownKey = "voiceKeyer.buttonShown"

    // MARK: The logbook

    /// LOG on the radio screen, beside VOICE or in the button block sideways.
    var logButtonShown: Bool {
        get { bool(Self.logButtonShownKey, default: true) }
        set { setBool(newValue, for: Self.logButtonShownKey) }
    }

    /// The entry sheet stays open after a contact is logged, for the next one.
    var logStaysOpen: Bool {
        get { bool(Self.logStaysOpenKey, default: true) }
        set { setBool(newValue, for: Self.logStaysOpenKey) }
    }

    /// Contacts are logged from the grid square this phone is in, not the station's.
    var logFromHere: Bool {
        get { bool(Self.logFromHereKey, default: false) }
        set { setBool(newValue, for: Self.logFromHereKey) }
    }

    /// Parks and summits near this phone are offered for a contact.
    var logSuggestNearby: Bool {
        get { bool(Self.logSuggestNearbyKey, default: false) }
        set { setBool(newValue, for: Self.logSuggestNearbyKey) }
    }

    /// The Log panel in the iPad's column.
    var logPanelShown: Bool {
        get { bool(Self.logPanelShownKey, default: true) }
        set { setBool(newValue, for: Self.logPanelShownKey) }
    }

    static let logButtonShownKey = "logbook.logButtonShown"
    static let logStaysOpenKey = "logbook.logStaysOpen"
    static let logFromHereKey = "logbook.logFromHere"
    static let logSuggestNearbyKey = "logbook.logSuggestNearby"
    static let logPanelShownKey = "logbook.logPanelShown"

    // MARK: The iPad's pans

    /// The pans below Pan 1 the operator left open, by number: the ones
    /// with no slice on them come back from this list.
    var openPans: [Int] {
        get { defaults.array(forKey: Self.keyPrefix + Self.openPansKey) as? [Int] ?? [] }
        set { storeQuietly(newValue, for: Self.openPansKey) }
    }

    static let openPansKey = "layout.openPans"

    // MARK: Band stack (spec section 8, V6, V18)

    /// Marks this device's band with chips for the saved entries in view. Off
    /// until someone turns it on; each device keeps its own.
    var showBandStackMarkers: Bool {
        get { bool(Self.showBandStackMarkersKey, default: false) }
        set { setBool(newValue, for: Self.showBandStackMarkersKey) }
    }

    static let showBandStackMarkersKey = "bandStack.showMarkers"

    // MARK: Swipes on the panadapter (Setup, General, Navigation; spec 11.3, S1)

    /// What a swipe in from the band's left edge opens: the RX panel unless
    /// changed (Off on an iPad).
    var swipeLeftEdge: SwipeTarget {
        get { swipeTarget(.leftEdge) }
        set { setSwipeTarget(newValue, for: .leftEdge) }
    }

    /// What a swipe in from the band's right edge opens: the TX panel unless
    /// changed (Off on an iPad).
    var swipeRightEdge: SwipeTarget {
        get { swipeTarget(.rightEdge) }
        set { setSwipeTarget(newValue, for: .rightEdge) }
    }

    /// What a swipe up from the tab bar opens: Roundtable on my frequency unless changed.
    var swipeUpTabBar: SwipeTarget {
        get { swipeTarget(.tabBar) }
        set { setSwipeTarget(newValue, for: .tabBar) }
    }

    func swipeTarget(_ origin: SwipeOrigin) -> SwipeTarget {
        SwipeTarget(rawValue: string(Self.swipeKey(origin), default: ""))
            ?? SwipeShortcuts.defaultTarget(origin, iPad: isPad)
    }

    func setSwipeTarget(_ target: SwipeTarget, for origin: SwipeOrigin) {
        setString(target.rawValue, for: Self.swipeKey(origin))
    }

    /// A swipe maps to something other than its default.
    var swipesChanged: Bool {
        SwipeOrigin.allCases.contains { swipeTarget($0) != SwipeShortcuts.defaultTarget($0, iPad: isPad) }
    }

    /// The defaults Reset brings back, in Setup's words and order.
    var swipeDefaultsText: String {
        SwipeOrigin.allCases.map { SwipeShortcuts.defaultTarget($0, iPad: isPad).title }.joined(separator: ", ")
    }

    /// Back to this device's defaults: RX panel, TX panel and Roundtable on
    /// my frequency on a phone; Off, Off and Roundtable on an iPad.
    func resetSwipes() {
        for origin in SwipeOrigin.allCases {
            reset(Self.swipeKey(origin))
        }
    }

    static let swipeLeftEdgeKey = "swipe.leftEdge"
    static let swipeRightEdgeKey = "swipe.rightEdge"
    static let swipeUpTabBarKey = "swipe.upTabBar"

    static func swipeKey(_ origin: SwipeOrigin) -> String {
        switch origin {
        case .leftEdge:
            return swipeLeftEdgeKey
        case .rightEdge:
            return swipeRightEdgeKey
        case .tabBar:
            return swipeUpTabBarKey
        }
    }

    // MARK: The band screen's layout (whether a panel is open is never kept)

    /// The Display pill's tab last shown. A value this build does not know
    /// reads as Spectrum.
    var displayPillTab: DisplayPillTab {
        get { DisplayPillTab(rawValue: string(Self.displayPillTabKey, default: "")) ?? .spectrum }
        set { storeQuietly(newValue.rawValue, for: Self.displayPillTabKey) }
    }

    /// On an iPad on its side, the applet column shows.
    var appletColumnShown: Bool {
        get { bool(Self.appletColumnShownKey, default: true) }
        set { storeQuietly(newValue, for: Self.appletColumnShownKey) }
    }

    /// Pan 1's button column is folded to its one button.
    var buttonColumnFolded: Bool {
        get { bool(Self.buttonColumnFoldedKey, default: false) }
        set { storeQuietly(newValue, for: Self.buttonColumnFoldedKey) }
    }

    /// The pans below Pan 1 whose button column is folded, by number.
    var foldedPanColumns: Set<Int> {
        get { Set(defaults.array(forKey: Self.keyPrefix + Self.foldedPanColumnsKey) as? [Int] ?? []) }
        set { storeQuietly(newValue.sorted(), for: Self.foldedPanColumnsKey) }
    }

    /// The Display pill's FPS: this phone's own rate, unset until it is
    /// moved. The Core's one rate is Setup's (`DisplaySpectrumFps`).
    var displayPaintFps: Int? {
        get { defaults.object(forKey: Self.keyPrefix + Self.displayPaintFpsKey) as? Int }
        set {
            if let newValue {
                storeQuietly(newValue, for: Self.displayPaintFpsKey)
            } else {
                reset(Self.displayPaintFpsKey)
            }
        }
    }

    /// The receivers whose flag was folded by a tap on its letter, by
    /// letter (A to D), as the desktop keeps each receiver's own fold. On
    /// this phone only; nothing goes to the Core.
    var foldedFlags: Set<String> {
        get {
            if let foldedFlagsCache {
                return foldedFlagsCache
            }
            let letters = Set(defaults.stringArray(forKey: Self.keyPrefix + Self.foldedFlagsKey) ?? [])
            foldedFlagsCache = letters
            return letters
        }
        set {
            foldedFlagsCache = newValue
            store(newValue.sorted(), for: Self.foldedFlagsKey)
        }
    }

    /// The folded flags, read from the store once: the band lays its flags
    /// out with them many times a second.
    private var foldedFlagsCache: Set<String>?

    func flagFolded(_ letter: String) -> Bool {
        foldedFlags.contains(letter)
    }

    func setFlagFolded(_ folded: Bool, letter: String) {
        var letters = foldedFlags
        if folded {
            letters.insert(letter)
        } else {
            letters.remove(letter)
        }
        if letters != foldedFlags {
            foldedFlags = letters
        }
    }

    static let foldedFlagsKey = "layout.foldedFlags"
    static let displayPaintFpsKey = "display.paintFps"
    static let displayPillTabKey = "layout.displayPillTab"
    static let appletColumnShownKey = "layout.appletColumnShown"
    static let buttonColumnFoldedKey = "layout.buttonColumnFolded"
    static let foldedPanColumnsKey = "layout.foldedPanColumns"

    /// Keeps a value without telling the screens: for counters that change
    /// every few seconds and that only their owner reads.
    func storeQuietly(_ value: Any, for key: String) {
        defaults.set(value, forKey: Self.keyPrefix + key)
    }

    /// Forgets a setting, so its default applies again.
    func reset(_ key: String) {
        objectWillChange.send()
        defaults.removeObject(forKey: Self.keyPrefix + key)
    }

    private func store(_ value: Any, for key: String) {
        objectWillChange.send()
        defaults.set(value, forKey: Self.keyPrefix + key)
    }
}
