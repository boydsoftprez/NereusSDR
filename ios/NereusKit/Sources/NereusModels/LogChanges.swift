// NereusSDR for iOS: changes to the station log, their history, and the messages a device and its Core exchange
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

public enum LogAction: String, Codable, Sendable {
    case add, edit, delete, restore
}

/// Who made a change. A device may only send ``operator`` and ``import``.
public enum LogSource: String, Codable, Sendable {
    case `operator`, oldDevice = "old-device", wavelog, qrz, eqsl, lotw, wsjtx, `import`, backup
}

/// What is asked of one contact.
public struct ContactChange: Equatable, Sendable {
    public var uid: UUID
    public var action: LogAction
    /// The revision this was based on. 0 when that is not known, which
    /// counts as older than every change already made.
    public var base: Int64
    /// By ADIF name, only what changes. An empty value removes the detail.
    public var fields: [String: String]

    public init(uid: UUID, action: LogAction, base: Int64 = 0, fields: [String: String] = [:]) {
        self.uid = uid
        self.action = action
        self.base = base
        self.fields = fields
    }
}

/// Changes that are saved together or not at all.
public struct ChangeSet: Equatable, Sendable {
    /// Saved once, however often it arrives.
    public var id: UUID
    /// What Undo reverses as one; the set's own id when it is a group by itself.
    public var group: UUID
    /// The group this set reverses. The log works out the changes, so ``changes`` is not read.
    public var undoes: UUID?
    public var title: String
    public var source: LogSource
    /// When it was made; the time it is saved when nil.
    public var madeAt: Date?
    public var changes: [ContactChange]

    public init(id: UUID = UUID(), group: UUID? = nil, undoes: UUID? = nil, title: String = "",
                source: LogSource = .operator, madeAt: Date? = nil, changes: [ContactChange] = []) {
        self.id = id
        self.group = group ?? id
        self.undoes = undoes
        self.title = title
        self.source = source
        self.madeAt = madeAt
        self.changes = changes
    }

    /// One change by the operator.
    public init(title: String, _ change: ContactChange) {
        self.init(title: title, changes: [change])
    }
}

/// What came of saving a change on this device. A file that cannot be read
/// or written is thrown instead: nothing was saved then.
public struct ApplyResult: Equatable, Sendable {
    public enum Status: Equatable, Sendable {
        case applied, alreadyApplied
        /// Nothing was saved, and asking again will not help until something else changes.
        case refused
    }

    public var status: Status
    /// For the operator, when refused.
    public var reason: String
    /// The contacts it was refused for.
    public var blocking: [UUID]

    public init(_ status: Status, reason: String = "", blocking: [UUID] = []) {
        self.status = status
        self.reason = reason
        self.blocking = blocking
    }
}

/// One entry in a contact's history. An edit without fields is a note, such
/// as why a delete was not made; ``title`` says so.
public struct LogChange: Equatable, Sendable {
    public struct Value: Equatable, Sendable {
        public var before: String
        public var after: String

        public init(before: String, after: String) {
            self.before = before
            self.after = after
        }
    }

    public var uid: UUID
    public var revision: Int64
    public var action: LogAction
    public var fields: [String: Value]
    public var madeAt: Date
    /// The device that made it; empty for one made here that the Core does not have yet.
    public var device: String
    public var source: LogSource
    public var group: UUID
    public var undoes: UUID?
    public var title: String
    /// The Core does not have it yet.
    public var isWaiting: Bool

    public init(uid: UUID, revision: Int64, action: LogAction, fields: [String: Value], madeAt: Date, device: String,
                source: LogSource, group: UUID, undoes: UUID?, title: String, isWaiting: Bool) {
        self.uid = uid
        self.revision = revision
        self.action = action
        self.fields = fields
        self.madeAt = madeAt
        self.device = device
        self.source = source
        self.group = group
        self.undoes = undoes
        self.title = title
        self.isWaiting = isWaiting
    }
}

/// Changes that were saved as one, as the list of changes shows them.
public struct LogChangeGroup: Identifiable, Equatable, Sendable {
    /// What Undo is asked for.
    public let id: UUID
    public let title: String
    public let madeAt: Date
    /// The device that made it; empty for one made here that the Core does not have yet.
    public let device: String
    public let source: LogSource
    /// How many contacts it changed.
    public let contacts: Int
    /// The first of them.
    public let contact: UUID?
    /// Its callsign, also when it was deleted since; nil when this phone does not have the contact any more.
    public let call: String?
    /// What was done to it.
    public let action: LogAction
    public let isUndone: Bool
    /// The Core does not have it yet.
    public let isWaiting: Bool

    public init(id: UUID, title: String, madeAt: Date, device: String, source: LogSource, contacts: Int, contact: UUID?,
                call: String?, action: LogAction, isUndone: Bool, isWaiting: Bool) {
        self.id = id
        self.title = title
        self.madeAt = madeAt
        self.device = device
        self.source = source
        self.contacts = contacts
        self.contact = contact
        self.call = call
        self.action = action
        self.isUndone = isUndone
        self.isWaiting = isWaiting
    }
}

/// Something only the operator can decide.
public struct LogQuestion: Identifiable, Equatable, Sendable {
    public enum Kind: String, Sendable {
        /// Two devices logged what may be one contact. The first contact is the one Keep one keeps.
        case sameContact = "same-contact"
        case bothChanged = "both-changed"
        case goneFromWavelog = "gone-from-wavelog"
    }

    public let id: UUID
    public let kind: Kind
    public let contacts: [UUID]
    /// More about it, by name: the callsign under `call`.
    public let details: [String: LogValue]
    public let askedAt: Date?

    public init(id: UUID, kind: Kind, contacts: [UUID], details: [String: LogValue], askedAt: Date?) {
        self.id = id
        self.kind = kind
        self.contacts = contacts
        self.details = details
        self.askedAt = askedAt
    }
}

public enum QuestionAnswer: String, Sendable {
    /// Keep the first contact, fill its blanks from the second, and move the second to Deleted.
    case keepOne
    case keepBoth
    /// Gone from Wavelog: keep the contact and send it to Wavelog again.
    case putBack
    /// Gone from Wavelog: move the contact to Deleted here too.
    case deleteHere
    /// Changed here and in Wavelog: each line as it was picked.
    case merge
    /// Wavelog may have been filled again: every contact stays, and both logs are looked at anew.
    case firstLook
    /// Many corrected in Wavelog at once: what Wavelog has is right for all of them.
    case useWavelog

    /// The Core asks Wavelog before it does this, which for a large log takes minutes.
    public var asksWavelog: Bool { ![.keepOne, .keepBoth].contains(self) }
}

extension LogQuestion {
    /// One detail that was changed here and in Wavelog.
    public struct Line: Equatable, Identifiable, Sendable {
        /// Its ADIF name.
        public let field: String
        public let ours: String
        public let theirs: String

        public var id: String { field }
    }

    /// Whose value of a line is right.
    public enum Pick: String, Sendable {
        case ours, theirs
    }

    public var lines: [Line] {
        guard case .list(let lines)? = details["lines"] else {
            return []
        }
        return lines.compactMap { line in
            guard case .object(let line) = line, let field = line["field"]?.text, !field.isEmpty else {
                return nil
            }
            return Line(field: field, ours: line["ours"]?.text ?? "", theirs: line["theirs"]?.text ?? "")
        }
    }

    /// Wavelog has other contacts under many of the numbers at once, so it may have been filled again.
    public var isRefilled: Bool { kind == .goneFromWavelog && details["refilled"] == .flag(true) }

    /// Many contacts have other details in Wavelog at once: corrected there, or an older Wavelog put back.
    public var isCorrected: Bool { isRefilled && details["corrected"] == .flag(true) }

    /// How many contacts it is about; `contacts` has 20 of them at most.
    public var count: Int {
        if case .number(let count)? = details["count"], count >= 1, count < 1e9 {
            return Int(count)
        }
        return contacts.count
    }

    /// Some of the callsigns it is about.
    public var calls: [String] {
        guard case .list(let calls)? = details["calls"] else {
            return []
        }
        return calls.map(\.text).filter { !$0.isEmpty }
    }
}

/// Any JSON value, for the parts of an answer that differ by kind.
public enum LogValue: Codable, Equatable, Sendable {
    case text(String), number(Double), flag(Bool), list([LogValue]), object([String: LogValue]), none

    public init(from decoder: Decoder) throws {
        let value = try decoder.singleValueContainer()
        if let flag = try? value.decode(Bool.self) {
            self = .flag(flag)
        } else if let number = try? value.decode(Double.self) {
            self = .number(number)
        } else if let text = try? value.decode(String.self) {
            self = .text(text)
        } else if let list = try? value.decode([LogValue].self) {
            self = .list(list)
        } else if let object = try? value.decode([String: LogValue].self) {
            self = .object(object)
        } else {
            self = .none
        }
    }

    public func encode(to encoder: Encoder) throws {
        var value = encoder.singleValueContainer()
        switch self {
        case .text(let text): try value.encode(text)
        case .number(let number): try value.encode(number)
        case .flag(let flag): try value.encode(flag)
        case .list(let list): try value.encode(list)
        case .object(let object): try value.encode(object)
        case .none: try value.encodeNil()
        }
    }

    /// The words, or "" for anything else.
    public var text: String {
        if case .text(let text) = self {
            return text
        }
        return ""
    }
}

// MARK: - The messages

/// The text of `logbook.exchange.v2` (link document, the station log): what
/// a device asks for new changes with, sending its own.
public enum LogWire {
    public static let version = 2
    /// Limits of one message. The Core refuses one that is over them.
    public static let mostContacts = 64
    public static let mostBytes = 256 * 1024

    public struct Contact: Codable, Equatable, Sendable {
        public var uid: String
        public var action: String
        public var base: Int64
        public var fields: [String: String]
    }

    public struct Change: Codable, Equatable, Sendable {
        public var op: String
        public var group: String
        public var undoes: String
        public var title: String
        public var at: String
        public var source: String
        public var contacts: [Contact]
        public var offline: Bool?

        /// What is sent for a set. `at` is when it was made.
        public init(_ set: ChangeSet, id: UUID, changes: [ContactChange], at: Date) {
            op = id.wireText
            group = set.group.wireText
            undoes = set.undoes?.wireText ?? ""
            title = LogWire.shortened(set.title)
            self.at = LogTime.text(set.madeAt ?? at)
            source = set.source.rawValue
            contacts = changes.map {
                Contact(uid: $0.uid.wireText, action: $0.action.rawValue, base: $0.base, fields: $0.fields)
            }
        }

        /// The set it stands for, or nil when it cannot be read.
        public var set: ChangeSet? {
            guard let id = UUID(uuidString: op), let source = LogSource(rawValue: source) else {
                return nil
            }
            var changes: [ContactChange] = []
            for contact in contacts {
                guard let uid = UUID(uuidString: contact.uid), let action = LogAction(rawValue: contact.action) else {
                    return nil
                }
                changes.append(ContactChange(uid: uid, action: action, base: contact.base, fields: contact.fields))
            }
            return ChangeSet(id: id, group: UUID(uuidString: group), undoes: UUID(uuidString: undoes), title: title,
                             source: source, madeAt: LogTime.date(at), changes: changes)
        }
    }

    public struct ExchangeRequest: Codable, Equatable, Sendable {
        public var v = LogWire.version
        public var type = "exchange"
        public var book: String
        public var after: Int64
        /// The Core's own name for its change number `after`, or nil when it is
        /// not known for certain. A Core with another one there has an older log
        /// now, and makes every device copy it again.
        public var last: String?
        public var changes: [Change]

        public init(book: String, after: Int64, last: String? = nil, changes: [Change]) {
            self.book = book
            self.after = after
            self.last = last
            self.changes = changes
        }
    }

    public struct Result: Codable, Equatable, Sendable {
        public var op: String
        public var status: String
        public var reason: String?
    }

    /// One entry of the Core's history.
    public struct Entry: Codable, Equatable, Sendable {
        public var seq: Int64
        public var uid: String
        public var rev: Int64
        public var action: String
        public var fields: [String: [String]]
        public var at: String?
        public var received: String?
        public var device: String?
        public var source: String?
        public var group: String?
        public var op: String?
        public var undoes: String?
        public var title: String?
    }

    public struct Question: Codable, Equatable, Sendable {
        public var id: String
        public var kind: String
        public var contacts: [String]
        public var details: [String: LogValue]?
        public var at: String?

        /// Nil for a kind this app does not know.
        public var question: LogQuestion? {
            guard let id = UUID(uuidString: id), let kind = LogQuestion.Kind(rawValue: kind) else {
                return nil
            }
            return LogQuestion(id: id, kind: kind, contacts: contacts.compactMap { UUID(uuidString: $0) },
                               details: details ?? [:], askedAt: at.flatMap(LogTime.date))
        }
    }

    public struct ExchangeReply: Codable, Equatable, Sendable {
        public var book: String
        public var head: Int64
        public var more: Bool
        public var results: [Result]
        public var changes: [Entry]
        public var questions: [Question]?
    }

    public struct SnapshotRequest: Codable, Equatable, Sendable {
        public var v = LogWire.version
        public var type = "snapshot"
        public var after: Int64

        public init(after: Int64) {
            self.after = after
        }
    }

    public struct Row: Codable, Equatable, Sendable {
        public var n: Int64
        public var uid: String
        public var rev: Int64
        public var deleted: String
        public var adif: String

        public init(n: Int64, uid: String, rev: Int64, deleted: String, adif: String) {
            self.n = n
            self.uid = uid
            self.rev = rev
            self.deleted = deleted
            self.adif = adif
        }
    }

    /// A page of the whole log. `next` is where the next one starts, 0 after the last.
    public struct SnapshotReply: Codable, Equatable, Sendable {
        public var book: String
        public var head: Int64
        public var rows: [Row]
        public var next: Int64

        public init(book: String, head: Int64, rows: [Row], next: Int64) {
            self.book = book
            self.head = head
            self.rows = rows
            self.next = next
        }
    }

    /// What a request that was not done is answered with.
    public struct Refusal: Codable, Error, Equatable, Sendable {
        public var error: String
        /// This device's copy is not one the Core can add to: copy the log again.
        public var resync: Bool?
        /// Send less at once.
        public var tooLarge: Bool?

        public init(error: String, resync: Bool? = nil, tooLarge: Bool? = nil) {
            self.error = error
            self.resync = resync
            self.tooLarge = tooLarge
        }
    }

    /// The history keeps a title of this many UTF-16 characters.
    private static let mostTitle = 200

    private static func shortened(_ title: String) -> String {
        var out = "", length = 0
        for character in title {
            length += character.utf16.count
            if length > mostTitle {
                break
            }
            out.append(character)
        }
        return out
    }

    public static func encode(_ message: some Encodable) throws -> String {
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.sortedKeys, .withoutEscapingSlashes]
        return String(decoding: try encoder.encode(message), as: UTF8.self)
    }

    /// Reads a reply, or throws the ``Refusal`` it is.
    public static func decode<Message: Decodable>(_ type: Message.Type, from text: String) throws -> Message {
        let data = Data(text.utf8)
        if let refusal = try? JSONDecoder().decode(Refusal.self, from: data) {
            throw refusal
        }
        return try JSONDecoder().decode(type, from: data)
    }
}

extension UUID {
    /// As the log's messages write an identity: small letters, no braces.
    public var wireText: String { uuidString.lowercased() }
}
