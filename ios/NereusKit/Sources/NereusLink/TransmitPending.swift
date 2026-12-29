// NereusSDR for iOS: a keying verb that has gone to the Core and waits for its answer
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

/// A keying verb whose copies have gone to the Core, in order after every
/// one sent before it; ``answer()`` waits for the Core's answer.
public struct TransmitPending: Sendable {
    /// The command's id on the link, which the Core's transmit status names;
    /// nil where the sender has none.
    public let commandId: UInt32?
    private let wait: @Sendable () async -> TransmitAnswer

    public init(commandId: UInt32? = nil, _ wait: @escaping @Sendable () async -> TransmitAnswer) {
        self.commandId = commandId
        self.wait = wait
    }

    /// The Core's answer, or `.noAnswer` when none came.
    public func answer() async -> TransmitAnswer {
        await wait()
    }
}
