// NereusSDR for iOS: the fake Core's transverters, for the tests: the table, the bands it adds and a slice on one
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-23: Transverters (VHF0-VHF13): the fake Core's transverters.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusLink

extension FakeStation.Additions {
    /// A Core whose build has transverters (link document section 6.1,
    /// `transverters` 1): `transvertersVersion` 1, the enabled ones of
    /// ``FakeStation/transverterSample`` at the end of the catalogue's
    /// bands, `slice.selectBand` taking them, and antenna lists with their
    /// entries. ``FakeStation/deliverTransverters(_:)`` sends the
    /// `transverters` object. Not in ``all``.
    public static let transverters = FakeStation.Additions(rawValue: 1 << 55)
}

extension FakeStation {
    /// The Core's band numbers for its fourteen transverters.
    static let transverterBands = 28...41

    /// One transverter of the fake's, in the fields a test sets.
    public struct SampleTransverter: Equatable, Sendable {
        public var slot: Int
        public var name: String
        public var enabled = true
        public var beginMhz: Double
        public var endMhz: Double
        public var loMhz: Double
        public var input: String
        public var transmitThrough: String

        public init(slot: Int, name: String, enabled: Bool = true, beginMhz: Double, endMhz: Double, loMhz: Double,
                    input: String, transmitThrough: String) {
            self.slot = slot
            self.name = name
            self.enabled = enabled
            self.beginMhz = beginMhz
            self.endMhz = endMhz
            self.loMhz = loMhz
            self.input = input
            self.transmitThrough = transmitThrough
        }

        var bandId: Int { FakeStation.transverterBands.lowerBound + slot }
    }

    /// The mockup's transverters (docs/architecture/2026-10-25-transverter-mockups):
    /// two polarizations of 2 m, the second receive only, one whose name is
    /// a number, and one turned off.
    public static let transverterSample: [SampleTransverter] = [
        .init(slot: 0, name: "144H", beginMhz: 144, endMhz: 146, loMhz: 116, input: "XvtrIn",
              transmitThrough: "XvtrOutput"),
        .init(slot: 1, name: "144V", beginMhz: 144, endMhz: 146, loMhz: 116, input: "Rx2",
              transmitThrough: "ReceiveOnly"),
        .init(slot: 2, name: "1296", beginMhz: 1_296, endMhz: 1_298, loMhz: 1_268, input: "SameAsIfBand",
              transmitThrough: "XvtrOutput"),
        .init(slot: 3, name: "432", enabled: false, beginMhz: 432, endMhz: 434, loMhz: 404, input: "XvtrIn",
              transmitThrough: "XvtrOutput"),
    ]

    /// The catalogue's buttons for the enabled ones, in slot order.
    static var transverterButtons: [(id: Int, label: String)] {
        transverterSample.filter(\.enabled).map { ($0.bandId, $0.name) }
    }

    /// The `transverters` object's `json`, as the Core writes it.
    public static func transvertersJSON(_ transverters: [SampleTransverter] = transverterSample) throws -> String {
        let object: [String: Any] = [
            "ready": true, "tunePowerFromTransverter": false,
            "transverters": transverters.map { transverter -> [String: Any] in
                ["slot": transverter.slot, "name": transverter.name, "enabled": transverter.enabled,
                 "beginMhz": transverter.beginMhz, "endMhz": transverter.endMhz, "loMhz": transverter.loMhz,
                 "loErrorKhz": 0, "rxGainDb": 0, "input": transverter.input,
                 "transmitThrough": transverter.transmitThrough]
            },
        ]
        return String(decoding: try JSONSerialization.data(withJSONObject: object, options: [.sortedKeys]), as: UTF8.self)
    }

    /// Sends the `transverters` object.
    public func deliverTransverters(_ transverters: [SampleTransverter] = transverterSample) async throws {
        await deliver(.objectCreate(LinkMessage.ObjectCreate(key: "transverters", className: "TransverterFacade",
                                                             properties: [
            .init(ordinal: 0, name: "json", value: .utf8(try Self.transvertersJSON(transverters))),
            .init(ordinal: 1, name: "revision", value: .i64(1)),
        ])))
    }

    /// Puts a slice where the Core would have it on a band: its band, its
    /// transverter's slot, and its frequency when `hz` is given.
    public func deliverSlice(_ sliceId: Int, onBand band: Int, hz: Double? = nil, conflictJson: String = "") async {
        var properties = Self.bandProperties(Int64(band), transverters: true)
        properties.append(.init(name: "receiveConflictJson", value: .utf8(conflictJson)))
        if let hz {
            properties.append(.init(name: "frequency", value: .f64(hz)))
        }
        await deliver(.delta(LinkMessage.Delta(key: "slice:\(sliceId)", properties: properties)))
    }

    /// What a slice sends for the band it is on.
    static func bandProperties(_ band: Int64, transverters: Bool) -> [LinkMessage.PropertyEntry] {
        let first = transverterBands.lowerBound
        return [.init(ordinal: bandOrdinal, name: "band", value: .enumeration(band))]
            + (transverters ? [.init(name: "transverterSlot",
                                     value: .i64(max(-1, band - Int64(first))))] : [])
    }
}
