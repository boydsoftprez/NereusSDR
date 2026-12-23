// NereusSDR for iOS: the Core's transverters, read from its mirrored transverters object and each slice
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-23: Transverters (VHF0-VHF13): the Core's transverters and a
//   slice's "Not receiving" facts, as the link sends them. J.J. Boyd
//   (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusModels

/// The Core's transverters (link document section 7, feature `transverters`
/// 1), read only: they are set up on the desktop. A transverter has a band of
/// its own, `VHF0` to `VHF13` (28 to 41 on the link), one for each slot. A
/// Core that did not offer the feature has none, whatever else it sends.
public struct StationTransverters: Equatable, Sendable {
    public static let objectKey = "transverters"
    public static let capability = "transvertersVersion"
    /// The band numbers of slots 0 to 13.
    public static let bands = StationCatalog.Band.transverterIds
    /// The retired XVTR band's number, whose rows the desktop no longer shows.
    public static let retiredBand = 13

    public struct Transverter: Equatable, Sendable {
        public let slot: Int
        public let name: String
        public let enabled: Bool
        public let beginMhz: Double
        public let endMhz: Double
        /// The receive jack set up for it, by the Core's key ("XvtrIn").
        public let input: String
        /// It never transmits.
        public let receiveOnly: Bool

        public init(slot: Int, name: String, enabled: Bool, beginMhz: Double, endMhz: Double, input: String,
                    receiveOnly: Bool) {
            self.slot = slot
            self.name = name
            self.enabled = enabled
            self.beginMhz = beginMhz
            self.endMhz = endMhz
            self.input = input
            self.receiveOnly = receiveOnly
        }

        /// Both ends of the range belong to it.
        public func covers(hz: Double) -> Bool {
            hz >= (beginMhz * 1.0e6).rounded() && hz <= (endMhz * 1.0e6).rounded()
        }
    }

    /// Every transverter set up, a disabled one too, by slot.
    public let transverters: [Transverter]

    public init(transverters: [Transverter]) {
        self.transverters = transverters.sorted { $0.slot < $1.slot }
    }

    /// Nil for a document whose known keys have the wrong shape. A slot out
    /// of range is left out.
    public init?(json: String) {
        guard let document = try? JSONDecoder().decode(Document.self, from: Data(json.utf8)) else {
            return nil
        }
        self.init(transverters: document.transverters.compactMap { wire in
            guard Self.band(slot: wire.slot) != nil else {
                return nil
            }
            return Transverter(slot: wire.slot, name: wire.name, enabled: wire.enabled, beginMhz: wire.beginMhz,
                               endMhz: wire.endMhz, input: wire.input,
                               receiveOnly: wire.transmitThrough == "ReceiveOnly")
        })
    }

    /// The transverter in a slot; nil for a free one, and for -1, which a
    /// slice on none names.
    public func transverter(slot: Int) -> Transverter? {
        transverters.first { $0.slot == slot }
    }

    /// The transverter whose band is `band`.
    public func transverter(band: Int) -> Transverter? {
        Self.isTransverter(band: band) ? transverter(slot: band - Self.bands.lowerBound) : nil
    }

    /// The transverter whose band the Core's settings and band stacks call `key` ("VHF0").
    public func transverter(key: String) -> Transverter? {
        transverters.first { Self.key(slot: $0.slot) == key }
    }

    public static func isTransverter(band: Int) -> Bool {
        bands.contains(band)
    }

    static func band(slot: Int) -> Int? {
        let band = bands.lowerBound + slot
        return slot >= 0 && bands.contains(band) ? band : nil
    }

    /// The Core's own word for a slot's band, in its settings and its band
    /// stacks, whatever the transverter is called.
    public static func key(slot: Int) -> String {
        "VHF\(slot)"
    }

    private struct Document: Decodable {
        struct Wire: Decodable {
            let slot: Int
            let name: String
            let enabled: Bool
            let beginMhz: Double
            let endMhz: Double
            let input: String
            let transmitThrough: String
        }
        let transverters: [Wire]
    }
}

extension MirrorStore {
    /// The Core offers its transverters to this phone. It does so only once
    /// they are part of its build, so until then the phone shows none.
    public var transvertersOffered: Bool {
        capabilityVersion(StationTransverters.capability) >= 1
    }

    /// The Core's transverters; nil on a Core that offers none.
    public var transverters: StationTransverters? {
        guard transvertersOffered, case .text(let json)? = object(StationTransverters.objectKey)?["json"] else {
            return nil
        }
        return StationTransverters(json: json)
    }

    /// The highest frequency a notch may have, in Hz: the radio's own top, or
    /// the end of the highest transverter, since a notch on one is kept at
    /// its frequency on the air.
    public func notchCeilingHz(radio: Double) -> Double {
        (transverters?.transverters ?? []).reduce(radio) { max($0, ($1.endMhz * 1.0e6).rounded()) }
    }
}

/// Why a slice does not hear its own jack (`receiveConflictJson`): the first
/// receiver is on another one. The jacks are the Core's keys.
public struct ReceiveConflict: Equatable, Sendable, Decodable {
    public let wanted: String
    public let held: String
    /// The slice that has the first receiver, or -1 for none.
    public let holderSlice: Int
    public let holderIsTx: Bool
    /// The jack is kept for other devices listening on it.
    public let keptForListeners: Bool
    public let listenerNames: [String]

    /// Nil while the slice hears its jack (an empty text), and for one this
    /// phone cannot read.
    public init?(json: String?) {
        guard let json, !json.isEmpty,
              let read = try? JSONDecoder().decode(Self.self, from: Data(json.utf8)) else {
            return nil
        }
        self = read
    }

    /// The desktop flag's sentence.
    // From src/gui/SliceFlagPresentationBinding.cpp:80-107 (receiveConflictText)
    public func text(rxOnlyInputs: [String]) -> String {
        let has = Self.jackLabel(held, rxOnlyInputs: rxOnlyInputs) ?? held
        let needs = Self.jackLabel(wanted, rxOnlyInputs: rxOnlyInputs) ?? wanted
        let end = "This slice needs \(needs)."
        if !listenerNames.isEmpty {
            let listens = listenerNames.count == 1 ? "listens" : "listen"
            return "Not receiving: the first receiver is staying on \(has) while \(Self.join(listenerNames)) \(listens) on it. \(end)"
        }
        if keptForListeners || (!holderIsTx && holderSlice < 0) {
            return "Not receiving: the first receiver is staying on \(has). \(end)"
        }
        let holder = holderIsTx ? "the transmit slice"
            : "slice \(UnicodeScalar(UInt8(ascii: "A") + UInt8(clamping: min(holderSlice, 25))))"
        return "Not receiving: the first receiver is listening on \(has) for \(holder). \(end)"
    }

    /// A jack's name on this radio, whose receive-only inputs the Core's
    /// catalog names; nil for "the same as the IF band", which is no jack.
    // From src/core/RxJack.cpp:121-135 (jackLabel)
    public static func jackLabel(_ key: String, rxOnlyInputs: [String]) -> String? {
        switch key {
        case "Ant1": return "ANT1"
        case "Ant2": return "ANT2"
        case "Ant3": return "ANT3"
        case "RxOnly1": return rxOnlyInputs.first
        case "RxOnly2": return rxOnlyInputs.dropFirst().first
        case "XvtrIn": return "XVTR IN"
        case "Rx2": return "RX2"
        case "Hl2AltRx": return "Alt RX"
        default: return nil
        }
    }

    // From src/core/session/ReceiverPlanner.cpp:657 (joinWords)
    private static func join(_ words: [String]) -> String {
        words.count < 2 ? words.joined() : words.dropLast().joined(separator: ", ") + " and " + (words.last ?? "")
    }
}
