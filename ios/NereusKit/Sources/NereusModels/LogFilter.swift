// NereusSDR for iOS: which contacts of the log to show, in what order, and what working a station would add
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// Which contacts to show. The values of one list are alternatives;
/// everything else that is set must hold as well.
public struct LogFilter: Codable, Equatable, Sendable {
    /// Words that must all appear, each in the callsign, name, place,
    /// country, grid or comment, in capital or small letters.
    public var text = ""
    public var bands: [String] = []
    /// `CW`, `PHONE` and `DATA`.
    public var modeGroups: [String] = []
    public var countries: [String] = []
    public var continents: [String] = []
    public var states: [String] = []
    /// A grid also finds the squares inside it.
    public var grids: [String] = []
    /// Both ends are included.
    public var from: Date?
    public var to: Date?
    public var contestId = ""
    /// At either station.
    public var park = ""
    public var summit = ""
    /// Confirmed for awards by LoTW or a card, not confirmed, or nil for both.
    public var confirmed: Bool?
    /// Only the contacts in Deleted, which are left out otherwise.
    public var deleted = false
    /// Only contacts with a question that waits for an answer.
    public var needsYou = false

    public init(text: String = "") {
        self.text = text
    }
}

/// The order of a list. Blanks come last, and equal contacts newest first.
public struct LogSort: Codable, Equatable, Sendable {
    public enum Column: String, Codable, CaseIterable, Sendable {
        case time, call, band, frequency, mode, modeGroup, country, continent, state, cqZone, ituZone, grid
        case park, myPark, summit, mySummit, contest, confirmed, deleted
        /// The operator's name in any letters, and the reports as numbers.
        case name, sent, received
    }

    public var column: Column
    public var descending: Bool

    public init(column: Column = .time, descending: Bool = true) {
        self.column = column
        self.descending = descending
    }
}

/// Part of a list, with how many contacts the whole of it has.
public struct LogPage: Equatable, Sendable {
    public var rows: [LogContact]
    public var total: Int

    public init(rows: [LogContact] = [], total: Int = 0) {
        self.rows = rows
        self.total = total
    }
}

/// What a contact with a station would be. Of ``newCountry``, ``newBand``,
/// ``newMode`` and ``needsConfirmation`` at most one is set, the first that
/// holds.
public struct WorkedStatus: Equatable, Sendable {
    /// Where the callsign is; its country is empty when the callsign does not tell.
    public var place = LogPlace()
    public var newCountry = false
    public var newBand = false
    public var newMode = false
    /// The country was worked and never confirmed.
    public var needsConfirmation = false
    /// When this station was worked on this band and in this mode group in the last day.
    public var duplicateAt: Date?

    public init() {}

    public var isDuplicate: Bool { duplicateAt != nil }
}
