// NereusSDR for iOS: what a key must still meet when it leaves the phone
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

/// One key's conditions, held by whoever asked for it (the Driving page's
/// PTT, R-IOS-66). ``PttController/key(trigger:guardedBy:)`` asks
/// `stillWanted` after the microphone has started, right before `tx.key`
/// is handed to the link, and ``cancel()`` closes the way to the link at
/// once, up to that hand-over itself. A key that does not go leaves the
/// PTT idle. A key without a guard has neither.
public final class PttKeyGuard: Sendable {
    let stillWanted: @Sendable () async -> Bool
    let permit: CommandSendPermit
    private let receipt: CommandHandoffReceipt

    public init(stillWanted: @escaping @Sendable () async -> Bool) {
        self.stillWanted = stillWanted
        receipt = CommandHandoffReceipt()
        permit = CommandSendPermit(handoffReceipt: receipt)
    }

    /// `tx.key` was handed to the link.
    public var wasSent: Bool { receipt.wasSent }

    /// No `tx.key` goes to the link from here on: true, unless it has
    /// already gone, which this does not change (a release ends that key).
    @discardableResult
    public func cancel() -> Bool { permit.revokeUnlessSent() }
}
