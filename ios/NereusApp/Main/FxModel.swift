// NereusSDR for iOS: FX, the active slice's receive plugin: the Core's state in, the operator's changes out
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusBand
import NereusMirror
import os

/// The active slice's receive plugin (FX). The plugin runs on the Core: this
/// model reads the mirrored ``RxPlugins``, sends the `rxPlugins.*` verbs and
/// shows the Core's answer (``note``). The button's state is always the
/// Core's, so a change it refuses leaves nothing to put back. A control
/// shows the operator's value from the touch until the Core's agrees.
///
/// The plugin's own window opens only on the computer running the Core.
@MainActor
final class FxModel: ObservableObject {
    static let needsNewerCoreText = "This Core cannot run plugins for this app. Updating the Core may help."
    static let notConnectedText = "Connect to a Core to use FX."
    static let noPluginsText = "This Core was built without plugins."
    static let minimumMinor: UInt16 = 11
    static let commandTimeout: Duration = .seconds(5)
    /// How long a moved control keeps the operator's value without the Core's agreeing.
    static let holdSeconds = 1.5
    /// A continuous control's places on its slider.
    static let continuousSteps = 1_000

    /// Why FX cannot be used here; nil when it can.
    @Published private(set) var reason: String?
    /// The active slice's plugin as the Core last said; nil without a slice.
    @Published private(set) var slice: RxPlugins.Slice?
    @Published private(set) var sliceLetter: String?
    @Published private(set) var plugins: [RxPlugins.Plugin] = []
    @Published private(set) var scanning = false
    /// An app too old to wait for a starting plugin is connected to the Core.
    @Published private(set) var olderAppConnected = false
    @Published private(set) var failures: [String] = []
    /// The Core's words for what it last refused, until it takes the next change.
    @Published private(set) var note: String?
    /// The Core is starting a plugin on some slice: it cannot answer for a
    /// while, and a key would reach the radio only when it is done.
    @Published private(set) var coreLoading = false
    /// The values just set here and not yet agreed by the Core.
    @Published private(set) var held: [UInt32: Double] = [:]
    /// Where the sheet is open. FX is drawn in more than one place at once
    /// on this one model, and only the one it was opened from shows it.
    @Published var sheet: Surface?

    enum Surface {
        case rxPanel, modesTab, flag
    }

    /// This device's transmit: the sheet covers PTT, so it carries the TX
    /// pill, whose Stop unkeys. Set once, when the band's models are made.
    weak var transmit: TransmitModel?

    private let store: MirrorStore
    private var slices: BandSlicesModel
    private let commands: CommandClient?
    private var watches: Set<AnyCancellable> = []
    private var activeWatch: AnyCancellable?
    private var documentWatch: AnyCancellable?
    private var watchedDocument: MirrorObject?
    private var refreshQueued = false
    private var releases: [UInt32: Task<Void, Never>] = [:]
    private var touches: UInt64 = 0
    /// The Core has been asked to look for plugins once in this session.
    private var scanned = false
    private static let logger = Logger(subsystem: "NereusSDR", category: "rx.fx")

    init(store: MirrorStore, slices: BandSlicesModel, commands: CommandClient?) {
        self.store = store
        self.slices = slices
        self.commands = commands
        store.$objectKeys.dropFirst().sink { [weak self] _ in self?.queueRefresh() }.store(in: &watches)
        store.$capabilities.dropFirst().sink { [weak self] _ in self?.queueRefresh() }.store(in: &watches)
        store.$isStale.dropFirst().sink { [weak self] _ in self?.queueRefresh() }.store(in: &watches)
        store.$isSnapshotComplete.dropFirst().sink { [weak self] complete in
            if !complete {
                MainActor.assumeIsolated { self?.scanned = false }
            }
            self?.queueRefresh()
        }.store(in: &watches)
        watchActive()
        refresh()
    }

    /// Follow `slices`' active slice from now on (``RxPanelModel/follow(_:)``).
    func follow(_ slices: BandSlicesModel) {
        guard slices !== self.slices else {
            return
        }
        self.slices = slices
        watchActive()
        refresh()
    }

    private func watchActive() {
        activeWatch = slices.$activeSliceId.dropFirst().sink { [weak self] _ in self?.queueRefresh() }
    }

    // MARK: What the button and the sheet show

    /// A plugin that can be turned on and off: any other choice opens the sheet.
    var canToggle: Bool {
        switch slice?.status {
        case .off, .on, .bypassed, .loading: true
        default: false
        }
    }

    var lit: Bool {
        switch slice?.status {
        case .on, .bypassed: true
        case .loading: slice?.on == true
        default: false
        }
    }

    var warning: Bool {
        switch slice?.status {
        case .bypassed, .notInstalled, .unavailable, .skipped: true
        default: false
        }
    }

    var buttonLabel: String {
        slice?.status == .loading ? "FX\u{2026}" : "FX"
    }

    /// The plugin's name, or that there is none.
    var pluginName: String {
        guard let slice, slice.status != .none, !slice.pluginId.isEmpty else {
            return "No plugin chosen"
        }
        return slice.name.isEmpty ? "A plugin" : slice.name
    }

    /// Why the plugin is not simply on or off; nil when it is.
    var statusText: String? {
        switch slice?.status {
        case .loading:
            "Starting on the Core, which may not answer until it has. Transmit waits."
        case .bypassed where slice?.reason.isEmpty == false:
            slice?.reason
        case .bypassed:
            "Bypassed: the plugin was too slow, so the other receivers could keep up. Turn FX off and on to try again."
        case .notInstalled:
            "This plugin is not installed on the computer running the Core."
        case .unavailable:
            "This plugin does not run on receive audio."
        case .skipped:
            "Skipped: the Core stopped while this plugin was starting. Choose it again to try it once more."
        case .none?, .off, .on, nil:
            nil
        }
    }

    /// A control's value to show: the operator's until the Core agrees.
    func value(_ control: RxPlugins.Control) -> Double {
        held[control.id] ?? control.value
    }

    static func places(_ control: RxPlugins.Control) -> Int {
        control.steps > 1 ? control.steps : continuousSteps
    }

    /// The plugin's own words when they are for `value`, else a percentage
    /// until the Core has said them.
    func text(_ control: RxPlugins.Control, at value: Double) -> String {
        if abs(value - control.value) < 0.6 / Double(Self.places(control)), !control.text.isEmpty {
            return control.text
        }
        return "\(Int((value * 100).rounded()))%"
    }

    // MARK: Changes

    /// The FX button: on and off, or the sheet when there is nothing to turn on.
    func tap(from surface: Surface = .rxPanel) {
        guard reason == nil, let slice else {
            return
        }
        guard canToggle else {
            openSheet(from: surface)
            return
        }
        setOn(!slice.on)
    }

    func openSheet(from surface: Surface = .rxPanel) {
        guard reason == nil else {
            return
        }
        note = nil
        sheet = surface
        if !scanned, !scanning {
            scanned = true
            scan(force: false)
        }
    }

    func setOn(_ on: Bool) {
        sendForSlice("rxPlugins.setOn", [CommandArgument(name: "on", value: .bool(on))])
    }

    func choose(_ plugin: RxPlugins.Plugin) {
        sendForSlice("rxPlugins.choose", [CommandArgument(name: "identifier", value: .text(plugin.id))])
    }

    func remove() {
        sendForSlice("rxPlugins.clear", [])
    }

    func scan(force: Bool) {
        send("rxPlugins.scan", [CommandArgument(name: "force", value: .bool(force))])
    }

    func set(_ control: RxPlugins.Control, to value: Double) {
        let next = min(max(value, 0), 1)
        held[control.id] = next
        releases[control.id]?.cancel()
        releases[control.id] = Task { @MainActor [weak self] in
            try? await Task.sleep(for: .seconds(Self.holdSeconds))
            if !Task.isCancelled {
                self?.held[control.id] = nil
            }
        }
        sendForSlice("rxPlugins.setParameter", [
            CommandArgument(name: "parameterId", value: .int(Int64(control.id))),
            CommandArgument(name: "value", value: .double(next)),
        ])
    }

    private func sendForSlice(_ verb: String, _ arguments: [CommandArgument]) {
        guard let id = slices.activeSliceId else {
            return
        }
        send(verb, [CommandArgument(name: "sliceId", value: .int(Int64(id)))] + arguments)
    }

    private func send(_ verb: String, _ arguments: [CommandArgument]) {
        guard reason == nil, let commands else {
            note = reason
            return
        }
        touches &+= 1
        let touch = touches
        Task { @MainActor [weak self] in
            do {
                let result = try await commands.invoke(verb, arguments: arguments, timeout: Self.commandTimeout)
                guard let self, self.touches == touch else {
                    return
                }
                self.note = result.accepted ? nil
                    : (result.reason.isEmpty ? BandSlicesModel.refusedText : result.reason)
                if !result.accepted {
                    self.dropHeld()
                }
            } catch {
                Self.logger.info("\(verb, privacy: .public) had no answer: \(String(describing: error), privacy: .public)")
                // A Core starting a plugin answers late, and its state says so.
                if let self, self.touches == touch, !self.coreLoading {
                    self.note = SeveralDevicesClient.noAnswerText
                }
            }
        }
    }

    private func dropHeld() {
        for task in releases.values {
            task.cancel()
        }
        releases = [:]
        held = [:]
    }

    // MARK: Reading the Core

    private func queueRefresh() {
        guard !refreshQueued else {
            return
        }
        refreshQueued = true
        Task { @MainActor [weak self] in
            self?.refreshQueued = false
            self?.refresh()
        }
    }

    private func refresh() {
        watchDocument()
        let document = store.rxPlugins
        let nextReason = readReason(document)
        let next = nextReason == nil ? document?.slice(slices.activeSliceId) : nil
        if next?.slice != slice?.slice || next?.pluginId != slice?.pluginId {
            dropHeld()
        }
        for control in next?.controls ?? [] {
            if let mine = held[control.id], abs(mine - control.value) < 0.6 / Double(Self.places(control)) {
                releases[control.id]?.cancel()
                held[control.id] = nil
            }
        }
        set(\.reason, nextReason)
        set(\.slice, next)
        set(\.sliceLetter, slices.activeSliceId.map { BandSlice.letter(forIndex: $0) })
        set(\.plugins, document?.plugins ?? [])
        set(\.scanning, document?.scanning ?? false)
        set(\.olderAppConnected, document?.olderAppConnected ?? false)
        set(\.failures, document?.failures ?? [])
        set(\.coreLoading, store.isSnapshotComplete && document?.isLoading == true)
        if nextReason != nil, sheet != nil {
            sheet = nil
        }
    }

    private func set<Value: Equatable>(_ path: ReferenceWritableKeyPath<FxModel, Value>, _ next: Value) {
        if self[keyPath: path] != next {
            self[keyPath: path] = next
        }
    }

    private func readReason(_ document: RxPlugins?) -> String? {
        guard commands != nil, store.isSnapshotComplete, !store.isStale else {
            return Self.notConnectedText
        }
        guard (store.agreedMinor ?? 0) >= Self.minimumMinor, store.capabilityVersion(RxPlugins.capability) >= 1,
              let document else {
            return Self.needsNewerCoreText
        }
        return document.available ? nil : Self.noPluginsText
    }

    private func watchDocument() {
        let object = store.object(RxPlugins.objectKey)
        guard object !== watchedDocument else {
            return
        }
        watchedDocument = object
        documentWatch = object?.$values.dropFirst().sink { [weak self] _ in self?.queueRefresh() }
    }
}
