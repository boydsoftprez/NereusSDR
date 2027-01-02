// NereusSDR for iOS: the fake Core's connection to the HamDV map: its state, settings, sent list and verbs
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-31: New (R-DV-14). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusLink

/// The fake Core's HamDV map (link document sections 7.1 and 9.1), played
/// with ``Additions/hamdv``: `stationHamdvVersion` 1, the five `hamdv`
/// properties on `spotSources`, and the four `hamdv.*` verbs. Without it the
/// fake is a Core before the map. With ``Additions/hamdvReceiveOnly`` it is at
/// version 2, with `hamdvReceiveOnly` and its verb. Nothing connects anywhere.
extension FakeStation {
    public struct HamDVScene: Sendable, Equatable {
        /// `off`, `waiting`, `connecting`, `connected` or `error`, with the Core's words.
        public var state: String
        public var text: String
        public var autoStart: Bool
        public var message: String
        /// Newest first.
        public var sent: [Sent]
        /// The Core has a callsign and a grid square.
        public var hasIdentity: Bool
        /// Sent only at version 2.
        public var receiveOnly = false

        public struct Sent: Codable, Sendable, Equatable {
            public var utc: String
            public var text: String

            public init(_ utc: String, _ text: String) {
                self.utc = utc
                self.text = text
            }
        }

        public init(state: String = "off", text: String = "Stopped", autoStart: Bool = false, message: String = "",
                    sent: [Sent] = [], hasIdentity: Bool = true, receiveOnly: Bool = false) {
            self.state = state
            self.text = text
            self.autoStart = autoStart
            self.message = message
            self.sent = sent
            self.hasIdentity = hasIdentity
            self.receiveOnly = receiveOnly
        }

        var sentLog: String {
            (try? JSONEncoder().encode(sent)).map { String(decoding: $0, as: UTF8.self) } ?? "[]"
        }
    }

    /// What the fake's HamDV connection is doing now, behind its own lock.
    final class HamDVState: @unchecked Sendable {
        private let lock = NSLock()
        private var scene = HamDVScene()

        func read<Result>(_ body: (inout HamDVScene) -> Result) -> Result {
            lock.withLock { body(&scene) }
        }
    }

    public static let hamdvCapability = "stationHamdvVersion"
    public static let hamdvIdentityReason = "Enter your callsign and grid square in Spot Hub first."

    static func hamdvSnapshotAdditions(_ additions: Additions) -> [SnapshotAddition] {
        guard additions.contains(.hamdv) else {
            return []
        }
        var values: [(String, Any)] = [("hamdvState", "off"), ("hamdvText", "Stopped"), ("hamdvAutoStart", false),
                                       ("hamdvMessage", ""), ("hamdvSentLog", "[]")]
        if additions.contains(.hamdvReceiveOnly) {
            values.append(("hamdvReceiveOnly", false))
        }
        return values.map { SnapshotAddition(className: "SpotSourceHost", name: $0.0, value: $0.1) }
    }

    /// Sets the scene and sends it, as the Core does when any device changes it.
    public func deliverHamdv(_ scene: HamDVScene) async {
        hamdvState.read { $0 = scene }
        await deliver(hamdvDelta(scene))
    }

    /// The fake's answer to a `hamdv.*` verb; nil leaves it to the rest of the fake.
    func hamdvReplies(_ invoke: LinkMessage.CommandInvoke) -> [LinkMessage]? {
        guard additions.contains(.hamdv), invoke.verb.hasPrefix("hamdv.") else {
            return nil
        }
        func result(_ accepted: Bool, _ reason: String = "") -> LinkMessage {
            .commandResult(LinkMessage.CommandResult(verb: invoke.verb, id: invoke.id, accepted: accepted,
                                                     reason: reason, affected: [], values: nil))
        }
        if let reason = takeRefusal(invoke.verb) {
            return [result(false, reason)]
        }
        return hamdvState.read { scene -> [LinkMessage] in
            switch invoke.verb {
            case "hamdv.start":
                guard scene.hasIdentity else {
                    return [result(false, Self.hamdvIdentityReason)]
                }
                scene.state = "connecting"
                scene.text = "Connecting"
            case "hamdv.stop":
                scene.state = "off"
                scene.text = "Stopped"
            case "hamdv.setAutoStart":
                guard case .bool(let on)? = invoke.args.first(where: { $0.name == "on" })?.value else {
                    return [result(false, Self.unreadableRequestReason)]
                }
                scene.autoStart = on
            case "hamdv.setReceiveOnly" where additions.contains(.hamdvReceiveOnly):
                guard case .bool(let on)? = invoke.args.first(where: { $0.name == "on" })?.value else {
                    return [result(false, Self.unreadableRequestReason)]
                }
                scene.receiveOnly = on
            case "hamdv.setMessage":
                guard case .utf8(let text)? = invoke.args.first(where: { $0.name == "text" })?.value else {
                    return [result(false, Self.unreadableRequestReason)]
                }
                scene.message = text
            default:
                return [result(false, Self.unknownVerbReason)]
            }
            return [result(true), hamdvDelta(scene)]
        }
    }

    private func hamdvDelta(_ scene: HamDVScene) -> LinkMessage {
        .delta(LinkMessage.Delta(key: "spotSources", properties: [
            .init(ordinal: 13, name: "hamdvState", value: .utf8(scene.state)),
            .init(ordinal: 14, name: "hamdvText", value: .utf8(scene.text)),
            .init(ordinal: 15, name: "hamdvAutoStart", value: .bool(scene.autoStart)),
            .init(ordinal: 16, name: "hamdvMessage", value: .utf8(scene.message)),
            .init(ordinal: 17, name: "hamdvSentLog", value: .utf8(scene.sentLog)),
        ] + (additions.contains(.hamdvReceiveOnly)
            ? [.init(ordinal: 18, name: "hamdvReceiveOnly", value: .bool(scene.receiveOnly))] : [])))
    }
}

extension FakeStation.Additions {
    /// A Core that reports to the HamDV map: `stationHamdvVersion` 1. Not in ``all``.
    public static let hamdv = FakeStation.Additions(rawValue: 1 << 56)
    /// The same at `stationHamdvVersion` 2, with the receive only choice. Not in ``all``.
    public static let hamdvReceiveOnly: FakeStation.Additions = [.hamdv, .init(rawValue: 1 << 57)]
}
