// NereusSDR for iOS: the watt meter's correction for each band, kept at the Core for the connected radio
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import Foundation
import NereusLink
import NereusMirror
import NereusModels
import os

/// Setup > PA > Watt Meter's "Watt Meter Correction by Band" (link document
/// section 8, `wattMeterCorrectionVersion` 1): the watts shown on a band are
/// multiplied by its number, 0.50 to 2.00, which the Core keeps under
/// `hardware/<mac>/paCalibration/bandCorrection/<band>`. A band with no
/// number of its own has the radio's starting one, from the Core's catalogue
/// (`board.wattMeterStartingValues`), while its `StartingValues` is not
/// `False`; then it is 1.00.
@MainActor
final class WattMeterCorrectionModel: ObservableObject {
    /// One band: the name of its key, as the Core writes it and the page shows it.
    static let bands = ["160m", "80m", "60m", "40m", "30m", "20m", "17m", "15m", "12m", "10m", "6m"]
    static let range: ClosedRange<Double> = 0.5...2.0
    static let step = 0.01
    static let decimals = 2
    static let noCorrection = 1.0

    static let capability = "wattMeterCorrectionVersion"
    static let startingValuesName = "StartingValues"

    // The page's words, the desktop's where it has them.
    static let pageId = "pa.wattMeter"
    static let title = "Watt Meter Correction by Band"
    static let note = "The watts shown on a band are multiplied by its number, so they can match a wattmeter you trust. "
        + "Below 1.00 lowers the reading. Forward and reflected power change together, so SWR stays the same, "
        + "and so does the power you transmit."
    static let howTo = "To set a band, put 1.00 in its box and transmit into a dummy load. Divide your wattmeter's watts "
        + "by the watts shown in NereusSDR and enter the result."
    static let resetLabel = "Reset to defaults"
    static let resetHint = "Puts back the numbers this radio starts with."
    static let olderCoreText =
        "This Core does not have a watt meter correction for each band. Update the Core to use it."
    static let noRadioText = "Connect to a radio to change this."

    /// Each band's own number, by its key's name; a band left out has none.
    @Published private(set) var numbers: [String: Double] = [:]
    /// What a band without a number of its own has; empty is 1.00 on each.
    @Published private(set) var starting: [String: Double] = [:]
    /// Why the numbers cannot change; nil when they can.
    @Published private(set) var reason: String?
    /// The Core's words for a number it did not take.
    @Published private(set) var problem: String?

    private let store: MirrorStore
    private let settings: SettingsProxyClient
    private let catalogFeed: CatalogFeed
    private let outcomeOwner = ControlOutcomeOwner()
    private var radio: String?
    private var rebuildQueued = false
    private var watches: Set<AnyCancellable> = []
    private static let logger = Logger(subsystem: "NereusSDR", category: "setup.wattmeter")

    init(store: MirrorStore, settings: SettingsProxyClient, catalogFeed: CatalogFeed) {
        self.store = store
        self.settings = settings
        self.catalogFeed = catalogFeed
        store.$capabilities.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        store.$isSnapshotComplete.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        store.$isStale.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        catalogFeed.$catalog.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        settings.$values.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        settings.$currentSnapshotIdentity.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        rebuild()
    }

    // MARK: Shown

    /// The number in use on the band. An older Core corrects nothing, so its
    /// bands read 1.00.
    func shown(_ band: String) -> Double {
        numbers[band] ?? starting[band] ?? Self.noCorrection
    }

    // MARK: Changing

    func set(_ band: String, _ number: Double) {
        Task { _ = await enter(band, number) { _ in } }
    }

    /// A number typed on the pad: the Core's answer is the pad's.
    func enter(_ band: String, _ number: Double,
               onLateOutcome: @escaping @MainActor (PropertyWriteOutcome) -> Void) async -> PropertyWriteOutcome {
        guard reason == nil, Self.bands.contains(band), number.isFinite, let key = self.key(band) else {
            return .notSent
        }
        let held = min(max(number, Self.range.lowerBound), Self.range.upperBound)
        problem = nil
        let edit = outcomeOwner.begin(band)
        let outcome = await settings.write(key, Self.text(held)) { [weak self] late in
            self?.receive(late, band: band, edit: edit)
            onLateOutcome(late.propertyOutcome)
        }
        receive(outcome, band: band, edit: edit)
        return outcome.propertyOutcome
    }

    /// Reset to defaults: no band keeps a number of its own, and each has
    /// the one the radio starts with. A number the Core keeps shows its words.
    func reset() {
        guard reason == nil, let starting = self.key(Self.startingValuesName) else {
            return
        }
        problem = nil
        let taken = Self.bands.filter { numbers[$0] != nil }.compactMap { self.key($0) }
        let settings = settings
        guard let snapshot = settings.currentSnapshotIdentity else {
            return
        }
        let edit = outcomeOwner.begin(Self.startingValuesName)
        Task { [weak self] in
            // All of them, so one refusal keeps only its own band's number.
            for key in taken {
                let outcome = await settings.removeBound(key, expectedSnapshotIdentity: snapshot,
                                                         authority: CommandSendPermit())
                self?.receive(outcome, band: Self.startingValuesName, edit: edit)
            }
            guard settings.isCurrent(snapshot), settings.value(starting) != "True" else {
                return
            }
            let outcome = await settings.write(starting, "True")
            self?.receive(outcome, band: Self.startingValuesName, edit: edit)
        }
    }

    private func receive(_ outcome: SettingsWriteOutcome, band: String, edit: UInt64) {
        guard outcomeOwner.isCurrent(edit, band) else {
            return
        }
        let answer = outcome.propertyOutcome
        guard !answer.accepted, !answer.heldForQuestion else {
            return
        }
        problem = answer.reason.isEmpty ? SetupControlDispatcher.refusedReason : answer.reason
        Self.logger.info("A watt meter correction was not taken")
    }

    // MARK: Reading

    static func text(_ number: Double) -> String {
        String(format: "%.\(decimals)f", number)
    }

    private func key(_ name: String) -> String? {
        radio.map { "hardware/\($0)/paCalibration/bandCorrection/\(name)" }
    }

    private func queueRebuild() {
        guard !rebuildQueued else {
            return
        }
        rebuildQueued = true
        Task { @MainActor [weak self] in
            self?.rebuildQueued = false
            self?.rebuild()
        }
    }

    private func rebuild() {
        var mac: String?
        if store.capabilities["radioConnected"] != .bool(false), case .text(let text)? = store.capabilities["macAddress"],
           SetupSpecializedWire.canonicalMac(text) {
            mac = text
        }
        if mac != radio {
            radio = mac
            set(\.problem, nil)
        }
        let offered = store.capabilityVersion(Self.capability) >= 1
        var numbers: [String: Double] = [:]
        if offered {
            for band in Self.bands {
                if let key = self.key(band), let text = settings.value(key), let number = Double(text),
                   Self.range.contains(number) {
                    numbers[band] = number
                }
            }
        }
        set(\.numbers, numbers)
        let board = catalogFeed.catalog?.board
        let starts = offered && key(Self.startingValuesName).flatMap { settings.value($0) } != "False"
        set(\.starting, starts ? board?.wattMeterStartingValues ?? [:] : [:])
        if !store.isSnapshotComplete || store.isStale || settings.currentSnapshotIdentity == nil {
            set(\.reason, SetupControlDispatcher.notConnectedReason)
        } else if !offered {
            set(\.reason, Self.olderCoreText)
        } else if mac == nil {
            set(\.reason, Self.noRadioText)
        } else if starts, board?.wattMeterStartingValues == nil {
            // The numbers in use come with the catalogue.
            set(\.reason, board == nil ? SetupControlDispatcher.notConnectedReason : Self.olderCoreText)
        } else {
            set(\.reason, nil)
        }
    }

    private func set<Value: Equatable>(_ path: ReferenceWritableKeyPath<WattMeterCorrectionModel, Value>, _ value: Value) {
        if self[keyPath: path] != value {
            self[keyPath: path] = value
        }
    }
}
