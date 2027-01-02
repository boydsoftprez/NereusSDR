// NereusSDR for iOS: the Core's connection to the HamDV map, read from the Core's spotSources object
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-31: New (R-DV-14). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation

/// The Core's reports to the HamDV map (link document sections 6.3, 7.1 and
/// 9.1, `stationHamdvVersion` 1 and 2). The Core owns the connection, the settings
/// and the list of what it sent; the phone shows them and asks for changes.
///
/// Part of these words comes from the map's server, so every text is read as
/// one plain line of bounded length, and the list holds no more than the
/// Core keeps.
public struct HamDVStation: Sendable, Equatable {
    public enum State: String, Sendable {
        case off
        /// Started, with no radio connected or no slice in one of the modes.
        case waiting
        case connecting
        case connected
        case error
    }

    /// One thing the Core sent to the map.
    public struct Sent: Sendable, Equatable {
        /// Nil when the Core's time could not be read.
        public var time: Date?
        public var text: String

        public init(time: Date?, text: String) {
            self.time = time
            self.text = text
        }
    }

    public var state: State
    /// The Core's words for its state.
    public var text: String
    public var autoStart: Bool
    /// The map lists this station as receive only; nil from a Core at version 1, which has no such choice.
    public var receiveOnly: Bool?
    /// The status message the Core has saved.
    public var message: String
    /// Newest first.
    public var sent: [Sent]

    /// The capability under which the Core reports to the map, and its verbs.
    public static let capabilityName = "stationHamdvVersion"
    public static let startVerb = "hamdv.start"
    public static let stopVerb = "hamdv.stop"
    public static let setAutoStartVerb = "hamdv.setAutoStart"
    public static let setMessageVerb = "hamdv.setMessage"
    public static let setReceiveOnlyVerb = "hamdv.setReceiveOnly"
    /// The Core's limits: its message in UTF-16 units, and its list.
    public static let messageLimit = 100
    public static let sentLimit = 20
    /// The longest state and sent texts the phone shows.
    static let textLimit = 240
    /// More than twenty entries can take; anything longer is not the Core's list.
    static let sentLogLimit = 64 * 1024

    public init(state: State = .off, text: String = "", autoStart: Bool = false, message: String = "",
                sent: [Sent] = [], receiveOnly: Bool? = nil) {
        self.state = state
        self.text = text
        self.autoStart = autoStart
        self.message = message
        self.sent = sent
        self.receiveOnly = receiveOnly
    }

    /// Reads the `hamdv` properties of `spotSources`; nil when the Core sent none.
    public init?(values: [String: MirrorValue]) {
        guard case .text(let state)? = values["hamdvState"] else {
            return nil
        }
        func text(_ name: String) -> String {
            if case .text(let value)? = values[name] {
                return value
            }
            return ""
        }
        self.init(state: State(rawValue: state) ?? .off, text: Self.plainLine(text("hamdvText"), limit: Self.textLimit),
                  autoStart: values["hamdvAutoStart"] == .bool(true), message: Self.cutMessage(text("hamdvMessage")),
                  sent: Self.sentLog(text("hamdvSentLog")),
                  receiveOnly: values["hamdvReceiveOnly"].map { $0 == .bool(true) })
    }

    /// `text` as the Core saves a message: one plain line, at most ``messageLimit`` long.
    public static func cutMessage(_ text: String) -> String {
        plainLine(text, limit: messageLimit)
    }

    private struct Entry: Decodable {
        var utc: String?
        var text: String?
    }

    static func sentLog(_ json: String) -> [Sent] {
        guard json.utf8.count <= sentLogLimit,
              let entries = try? JSONDecoder().decode([Entry].self, from: Data(json.utf8)) else {
            return []
        }
        return entries.prefix(sentLimit).compactMap { entry in
            let text = plainLine(entry.text ?? "", limit: textLimit)
            return text.isEmpty ? nil : Sent(time: FreeDVStation.time(entry.utc ?? ""), text: text)
        }
    }

    /// One line without control or invisible formatting characters, cut to `limit` UTF-16 units.
    static func plainLine(_ text: String, limit: Int) -> String {
        var line = String.UnicodeScalarView()
        for scalar in text.unicodeScalars.prefix(limit * 4) {
            switch scalar.properties.generalCategory {
            case .control, .format, .lineSeparator, .paragraphSeparator, .privateUse, .unassigned, .surrogate:
                line.append(" ")
            default:
                line.append(scalar)
            }
        }
        var cut = String.UnicodeScalarView()
        var length = 0
        for scalar in String(line).trimmingCharacters(in: .whitespacesAndNewlines).unicodeScalars {
            length += scalar.utf16.count
            if length > limit {
                break
            }
            cut.append(scalar)
        }
        return String(cut)
    }
}
