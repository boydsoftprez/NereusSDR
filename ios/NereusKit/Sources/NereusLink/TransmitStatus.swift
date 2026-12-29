// NereusSDR for iOS: the Core's transmit status, as it arrives on the media connection's "tx" channel
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// What the Core says of its transmitter to this phone when the control
/// connection may be stalled (the media control document, "The transmit
/// status"): 23 bytes, integers big-endian, on a channel that never resends,
/// so a newer one replaces a lost one. It reports; nothing in it keys.
public struct TransmitStatus: Equatable, Sendable {
    /// Byte 0.
    public static let kind: UInt8 = 3
    /// Byte 1.
    public static let layoutVersion: UInt8 = 1
    public static let bytes = 23

    /// From 1, one more for each message on its media connection.
    public var serial: UInt64 = 0
    /// The radio is on the air, whoever keyed it, an end-of-over tail included.
    public var keyed = false
    public var endOfOverTail = false
    /// Somebody holds transmit; this phone does.
    public var held = false
    public var heldHere = false
    public var rfHeld = false
    /// Of ``commandId``: it was accepted (only with ``commandAnswered``), and
    /// the Core has sent its answer, whether or not it has arrived.
    public var commandAccepted = false
    public var commandAnswered = false
    /// The low 32 bits of the Core's count of holder changes; 0 with no holder.
    public var holderEpoch: UInt32 = 0
    /// The epoch of this phone's key while it is on, else 0.
    public var keyEpoch: UInt32 = 0
    /// The last `tx.key`, `tx.unkey`, `tx.tune` or `tx.twoTone` the Core read
    /// from this phone in this control session; 0 before the first.
    public var commandId: UInt32 = 0

    public init() {}

    /// Nil for another kind, layout version or length.
    public init?(decoding message: Data) {
        let raw = [UInt8](message)
        guard raw.count == Self.bytes, raw[0] == Self.kind, raw[1] == Self.layoutVersion else {
            return nil
        }
        func integer(_ range: Range<Int>) -> UInt64 {
            raw[range].reduce(0) { $0 << 8 | UInt64($1) }
        }
        let flags = raw[10]
        serial = integer(2..<10)
        keyed = flags & 0x01 != 0
        endOfOverTail = flags & 0x02 != 0
        held = flags & 0x04 != 0
        heldHere = flags & 0x08 != 0
        rfHeld = flags & 0x10 != 0
        commandAccepted = flags & 0x20 != 0
        commandAnswered = flags & 0x40 != 0
        holderEpoch = UInt32(integer(11..<15))
        keyEpoch = UInt32(integer(15..<19))
        commandId = UInt32(integer(19..<23))
    }

    /// Whether command `id` is `other` or a later one of the same session.
    /// Ids wrap past 4294967295, and 0 is no command.
    static func isCommand(_ id: UInt32, atOrAfter other: UInt32) -> Bool {
        id != 0 && other != 0 && Int32(bitPattern: id &- other) >= 0
    }
}

/// A status with the media connection it came on.
public struct TransmitStatusReport: Equatable, Sendable {
    /// Which of this app's media connections, counted from 1 as each one
    /// comes into use: a later connection always has a higher number.
    public var connection: UInt64
    public var status: TransmitStatus

    public init(connection: UInt64, status: TransmitStatus) {
        self.connection = connection
        self.status = status
    }
}
