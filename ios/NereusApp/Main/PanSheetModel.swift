// NereusSDR for iOS: the Pan 1 sheet's state: the Core's band grid, a slice or a notch added here, and the extended view
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-23: Transverters (VHF0-VHF13): the extended view is off on one, with
//   the reason. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Transverters (VHF0-VHF13): the Transverters row under the band grid.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Combine
import Foundation
import NereusBand
import NereusMedia
import NereusMirror
import NereusModels
import os

/// What the Pan 1 sheet shows and sends (R-IOS-11, R-IOS-27, D73; spec
/// section 5.1 items 14 and 15).
///
/// The band grid is the Core's catalogue `bands`, in its order, with its
/// labels; the lit button is the one whose id is the active slice's `band`
/// as the Core reports it. A tap asks the Core to open the band
/// (`slice.selectBand`, which restores the slice's last frequency, mode and
/// filter there). The Core's transverters follow its bands in the catalogue
/// and have a row of their own under the grid (``transverterButtons``). Add a slice here asks for a slice on this pan
/// (`addSliceOnPan`); Add a notch asks the Core to place one at the active
/// slice (`notch.addAtSlice`), so the phone computes no notch itself (D4).
/// The band menu's "Add notch here" asks for one at the frequency under the
/// finger, at the desktop's width (`notch.add`, ``addNotch(atHz:)``).
/// The extended view is this phone's own setting for the pan, sent in the
/// pan's display subscription.
///
/// A control this Core cannot run stays on the sheet, greyed, with "Needs a
/// newer Core" (D23). A request the Core refuses shows its words as sent
/// (``note``).
@MainActor
final class PanSheetModel: ObservableObject {
    /// The band grid's state.
    enum BandGrid: Equatable {
        /// The Core's catalogue has no `bands`: one greyed row.
        case needsNewerCore
        /// The Core's buttons; greyed when it cannot open a band for the phone.
        case buttons([BandButton], enabled: Bool)
    }

    /// One band button.
    struct BandButton: Identifiable, Equatable {
        let id: Int
        let label: String
        let lit: Bool
    }

    /// The verbs, as the Core names them.
    static let selectBandVerb = "slice.selectBand"
    static let addSliceVerb = "addSliceOnPan"
    static let addNotchVerb = "notch.addAtSlice"
    /// The capabilities that gate them.
    static let bandSelectCapability = "bandSelectVersion"
    static let notchControlCapability = "notchControlVersion"
    /// `notch.addAtSlice` came with `notchControlVersion` 2.
    static let notchAtSliceVersion: Int64 = 2
    /// The band menu's notch at a frequency, which the Core takes from `notchControlVersion` 1.
    // From src/core/session/SessionCommandDispatcher.cpp:1094-1095 (notch.add {sliceId, centreHz, widthHz}, notchControlVersion 1)
    static let addNotchAtVerb = "notch.add"
    static let notchAtFrequencyVersion: Int64 = 1
    /// The width the desktop's "Add notch here" places.
    // From src/models/NotchModel.h:213 (kDefaultNotchWidthHz 200.0)
    static let notchAtFrequencyWidthHz = 200.0
    static let commandTimeout: Duration = .seconds(5)
    static let noSliceReason = "Add a slice to use this control."

    @Published private(set) var sliceLetter: String?
    @Published private(set) var bandGrid: BandGrid = .needsNewerCore
    /// The enabled transverters, by the names set up for them; empty with
    /// none, and on a Core that offers none.
    @Published private(set) var transverterButtons: [BandButton] = []
    /// This phone's exact Core key while its pan has a slice, or the
    /// Core's first-pan key when no owned slice has supplied one.
    @Published private(set) var panKey = "pan-0"
    @Published private(set) var canAddNotch = false
    /// The band menu's "Add notch here" can ask the Core (``addNotch(atHz:)``).
    @Published private(set) var canAddNotchAtFrequency = false
    @Published private(set) var canAddSlice = false
    /// The slices the radio runs, as the Core's `effectiveMaxSlices` says;
    /// nil while it says nothing.
    @Published private(set) var sliceLimit: Int?
    /// Every slice on the Core, this device's and the others', fills the
    /// radio's slices: the band column's +RX greys (spec DC10).
    @Published private(set) var sliceLimitReached = false
    @Published private(set) var extendedViewOn = false
    @Published private(set) var extendedViewAvailable = false
    /// Why the extended view cannot be switched, as its controls say it; nil when it can.
    @Published private(set) var extendedViewNote: String?
    /// The Core's words for the last request it refused; cleared by the next one it takes.
    @Published private(set) var note: String?

    private let store: MirrorStore
    private let slices: BandSlicesModel
    private let catalogFeed: CatalogFeed
    private let commands: CommandClient?
    private let band: BandModel
    private let changeDisplay: (_ change: (inout BandDisplaySettings) -> Void) -> Void
    private var watches: Set<AnyCancellable> = []
    private var sliceWatch: AnyCancellable?
    private var watchedKey: String?
    private var rebuildQueued = false
    private var requestGeneration = 0
    private static let logger = Logger(subsystem: "NereusSDR", category: "pan.sheet")

    init(store: MirrorStore, slices: BandSlicesModel, catalogFeed: CatalogFeed, commands: CommandClient?,
         band: BandModel, changeDisplay: @escaping (_ change: (inout BandDisplaySettings) -> Void) -> Void) {
        self.store = store
        self.slices = slices
        self.catalogFeed = catalogFeed
        self.commands = commands
        self.band = band
        self.changeDisplay = changeDisplay
        slices.$activeSliceId.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        store.$isSnapshotComplete.dropFirst().sink { [weak self] complete in
            guard let self else { return }
            if !complete {
                self.requestGeneration &+= 1
                self.set(\.panKey, "pan-0")
                self.set(\.note, nil)
            }
            self.queueRebuild()
        }.store(in: &watches)
        store.$objectKeys.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        store.$capabilities.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        catalogFeed.$catalog.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        band.$settings.sink { [weak self] _ in self?.queueRebuild() }.store(in: &watches)
        rebuild()
    }

    /// The media gates the Core and the agreed minor allow.
    private var gates: MediaFeatureGates {
        MediaFeatureGates(agreedMinor: store.agreedMinor ?? 0) { [store] in store.capabilityVersion($0) }
    }

    /// The Core opens a band for the phone: `bandSelectVersion` 1 or more.
    var canSelectBand: Bool {
        store.isSnapshotComplete && slices.activeSliceId != nil &&
            store.capabilityVersion(Self.bandSelectCapability) >= 1
    }

    var bandUnavailableReason: String {
        slices.activeSliceId == nil || !store.isSnapshotComplete ? Self.noSliceReason : CatalogFeed.needsNewerCoreText
    }

    var notchUnavailableReason: String {
        slices.activeSliceId == nil || !store.isSnapshotComplete ? Self.noSliceReason : CatalogFeed.needsNewerCoreText
    }

    var addSliceUnavailableReason: String { "Wait for the Core to connect." }

    /// Why the band column's +RX cannot add a slice now, or nil when it can:
    /// the link first, then the radio's slice limit in the spec's words,
    /// naming the radio as the Core reports it (``MainScreenModel/radioName``).
    func addSliceOnPanReason(radio: String?) -> String? {
        if !canAddSlice {
            return addSliceUnavailableReason
        }
        if sliceLimitReached, let limit = sliceLimit {
            return Self.sliceLimitReason(radio: radio, limit: limit)
        }
        return nil
    }

    /// "The <radio> runs <n> slices." (spec sections 6.2 and 9), the
    /// number a word as the board writes it (``RadioWords``).
    static func sliceLimitReason(radio: String?, limit: Int) -> String {
        RadioWords.sliceLimit(radio: radio, limit: limit)
    }

    /// The Core's band stack key for a button's band.
    func stackKey(_ id: Int) -> String? {
        catalogFeed.catalog?.bands?.first { $0.id == id }.map(BandStackModel.bandKey(_:))
    }

    // MARK: Asking the Core

    /// A band button: the Core opens the band on the active slice. The lit
    /// button changes only when the Core reports the slice's new band.
    func selectBand(_ id: Int) {
        // Only a band the Core's grid lists: a Core without 2 m (no
        // `band2mVersion`) lists none numbered 27, so it is never sent one.
        guard canSelectBand, let sliceId = slices.activeSliceId,
              catalogFeed.catalog?.bands?.contains(where: { $0.id == id }) == true else {
            return
        }
        invoke(Self.selectBandVerb, [CommandArgument(name: "sliceId", value: .int(Int64(sliceId))),
                                     CommandArgument(name: "band", value: .int(Int64(id)))])
    }

    /// A band button where this Core keeps a stack: the Core steps on the lit
    /// band, and on another goes where that band's return mode says. Anywhere
    /// else the band opens as ``selectBand(_:)`` opens it. True when the stack
    /// took the press, so a menu showing the stack stays open on it.
    func pressBand(_ id: Int, stack: BandStackModel?) -> Bool {
        guard let stack, stack.availability == .ready else {
            selectBand(id)
            return false
        }
        if canSelectBand, let band = catalogFeed.catalog?.bands?.first(where: { $0.id == id }) {
            stack.press(bandKey: BandStackModel.bandKey(band), .next)
        }
        return true
    }

    /// Add a slice here: a slice on this pan.
    func addSlice() {
        guard canAddSlice else {
            return
        }
        invoke(Self.addSliceVerb, [CommandArgument(name: "panId", value: .text(panKey))])
    }

    /// The band column's +RX: a slice on `pan`, named by its Core key
    /// (``PanIdentity/corePanKey``), while the radio has a slice free.
    func addSlice(on pan: PanIdentity) {
        guard canAddSlice, !sliceLimitReached else {
            return
        }
        invoke(Self.addSliceVerb, [CommandArgument(name: "panId", value: .text(pan.corePanKey))])
    }

    /// Add a notch at the active slice, where the Core places it.
    func addNotch() {
        guard canAddNotch, let sliceId = slices.activeSliceId else {
            return
        }
        invoke(Self.addNotchVerb, [CommandArgument(name: "sliceId", value: .int(Int64(sliceId)))])
    }

    /// Add notch here: a notch on the active slice at `hz`, the absolute
    /// frequency under the finger, the desktop's width wide, as the desktop's
    /// band menu adds one (SpectrumWidget's notchAddRequested).
    func addNotch(atHz hz: Double) {
        guard canAddNotchAtFrequency, hz.isFinite, hz > 0, let sliceId = slices.activeSliceId else {
            return
        }
        invoke(Self.addNotchAtVerb, [CommandArgument(name: "sliceId", value: .int(Int64(sliceId))),
                                     CommandArgument(name: "centreHz", value: .double(hz)),
                                     CommandArgument(name: "widthHz", value: .double(Self.notchAtFrequencyWidthHz))])
    }

    /// The extended view's On and Off, kept for this pan on this phone.
    func toggleExtendedView() {
        guard extendedViewAvailable else {
            return
        }
        changeDisplay { $0.extendedView.toggle() }
    }

    private func invoke(_ verb: String, _ arguments: [CommandArgument]) {
        guard let commands else {
            return
        }
        let generation = requestGeneration
        Task {
            guard generation == self.requestGeneration else { return }
            do {
                let result = try await commands.invoke(verb, arguments: arguments, timeout: Self.commandTimeout)
                guard generation == self.requestGeneration else { return }
                if result.accepted {
                    if self.note != nil {
                        self.note = nil
                    }
                } else {
                    self.note = result.reason.isEmpty ? "The Core refused this request." : result.reason
                }
            } catch {
                guard generation == self.requestGeneration else { return }
                Self.logger.info("\(verb, privacy: .public) did not reach the Core: \(String(describing: error), privacy: .public)")
                switch error as? CommandError {
                case .notSent: self.note = "The request could not be sent to the Core."
                case .linkLost: self.note = "The connection to the Core was lost."
                case .timedOut: self.note = "The Core did not answer this request."
                case nil: self.note = "The request failed: \(error.localizedDescription)"
                }
            }
        }
    }

    // MARK: Reading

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

    /// The active slice's mirrored object.
    private var slice: MirrorObject? {
        guard let id = slices.activeSliceId else {
            return nil
        }
        return store.objects(ofClass: BandSlicesModel.sliceClass).first { object in
            if case .int(let index)? = object["sliceIndex"] {
                return index == Int64(id)
            }
            return object.key == "slice:\(id)"
        }
    }

    private func rebuild() {
        let object = store.isSnapshotComplete ? slice : nil
        if object?.key != watchedKey {
            watchedKey = object?.key
            sliceWatch = object?.$values.dropFirst().sink { [weak self] _ in self?.queueRebuild() }
        }
        set(\.sliceLetter, store.isSnapshotComplete ? slices.activeSliceId.map(BandSlice.letter(forIndex:)) : nil)

        let current = RxPanelModel.whole(object?["band"])
        if let bands = catalogFeed.catalog?.bands {
            func buttons(_ shown: [StationCatalog.Band]) -> [BandButton] {
                shown.map { BandButton(id: $0.id, label: $0.label, lit: current == Int64($0.id)) }
            }
            set(\.bandGrid, .buttons(buttons(bands.filter { !$0.isTransverter }), enabled: canSelectBand))
            set(\.transverterButtons, store.transvertersOffered ? buttons(bands.filter(\.isTransverter)) : [])
        } else {
            set(\.transverterButtons, [])
            set(\.bandGrid, .needsNewerCore)
        }

        if store.isSnapshotComplete, case .text(let key)? = object?["panKey"], !key.isEmpty {
            set(\.panKey, key)
        }
        set(\.canAddNotch, store.isSnapshotComplete && slices.activeSliceId != nil &&
            store.capabilityVersion(Self.notchControlCapability) >= Self.notchAtSliceVersion)
        set(\.canAddNotchAtFrequency, store.isSnapshotComplete && slices.activeSliceId != nil &&
            store.capabilityVersion(Self.notchControlCapability) >= Self.notchAtFrequencyVersion)
        set(\.canAddSlice, commands != nil && store.isSnapshotComplete)
        let limit = PanLimits.sliceCount(capabilities: store.capabilities)
        set(\.sliceLimit, limit)
        set(\.sliceLimitReached, store.isSnapshotComplete && limit.map {
            store.objects(ofClass: BandSlicesModel.sliceClass).count >= $0
        } ?? false)
        let wideband = gates.wideband
        // On a transverter there is none: it is the radio's own inputs.
        // From src/gui/MainWindow.cpp (wireWidebandExtensionForTest)
        let transverter = slices.active?.transverter?.name
        let available = wideband && transverter == nil
        set(\.extendedViewAvailable, available)
        set(\.extendedViewOn, available && band.settings.extendedView)
        set(\.extendedViewNote, !wideband ? "Extended view: \(CatalogFeed.needsNewerCoreText)" : transverter.map {
            "Extended view is not available on \($0). It shows only what the radio receives directly."
        })
    }

    private func set<Value: Equatable>(_ path: ReferenceWritableKeyPath<PanSheetModel, Value>, _ value: Value) {
        if self[keyPath: path] != value {
            self[keyPath: path] = value
        }
    }
}
