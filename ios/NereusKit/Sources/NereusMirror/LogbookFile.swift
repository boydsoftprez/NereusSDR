// NereusSDR for iOS: the SQLite file a logbook copy is kept in
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusModels
import SQLite3

/// Why the log on this phone could not be read or written. Nothing was
/// saved when a save throws one.
public enum LogbookFileError: Error, Equatable, LocalizedError, Sendable {
    case damaged, full, notOpened, newerApp, failed

    public var errorDescription: String? {
        switch self {
        case .damaged: "The copy of the logbook on this device is damaged. Nothing was saved."
        case .full: "There is no room left on this device. Nothing was saved."
        case .notOpened: "The copy of the logbook on this device could not be opened. Nothing was saved."
        case .newerApp: "The copy of the logbook on this device was made by a newer version of the app. Nothing was saved."
        case .failed: "The copy of the logbook on this device could not be written. Nothing was saved."
        }
    }
}

/// A value of a row.
enum LogbookValue {
    case none, int(Int64), text(String), bytes(Data)

    static func int(_ value: Int) -> LogbookValue { .int(Int64(value)) }
    static func uid(_ value: UUID) -> LogbookValue { .text(value.wireText) }
    static func optional(_ value: Int64?) -> LogbookValue { value.map { .int($0) } ?? .none }
    /// Nothing for "", so that blanks sort together.
    static func words(_ value: String) -> LogbookValue { value.isEmpty ? .none : .text(value) }
}

/// One open file, used by one actor at a time.
final class LogbookFile {
    private var handle: OpaquePointer?
    private var statements: [String: OpaquePointer] = [:]
    fileprivate static let transient = unsafeBitCast(-1, to: sqlite3_destructor_type.self)

    /// Opens the file, or makes it. It and the files SQLite keeps beside it
    /// can be read once the phone was unlocked after it started, so that a
    /// contact can be saved and sent while the screen is locked.
    init(url: URL) throws {
        var flags = SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE | SQLITE_OPEN_FULLMUTEX
        #if os(iOS)
        flags |= SQLITE_OPEN_FILEPROTECTION_COMPLETEUNTILFIRSTUSERAUTHENTICATION
        #endif
        guard sqlite3_open_v2(url.path, &handle, flags, nil) == SQLITE_OK else {
            sqlite3_close_v2(handle)
            handle = nil
            throw LogbookFileError.notOpened
        }
        sqlite3_busy_timeout(handle, 2_000)
        do {
            // The first statement reads the file, and finds one that is not a log.
            try run("PRAGMA journal_mode=WAL")
            try run("PRAGMA synchronous=FULL")
            try run("PRAGMA foreign_keys=OFF")
            try addFieldReader()
        } catch {
            close()
            throw error
        }
    }

    /// Opens a file to read it alone, as one that is damaged; nothing in it is changed.
    init(reading url: URL) throws {
        guard sqlite3_open_v2(url.path, &handle, SQLITE_OPEN_READONLY | SQLITE_OPEN_FULLMUTEX, nil) == SQLITE_OK else {
            sqlite3_close_v2(handle)
            handle = nil
            throw LogbookFileError.notOpened
        }
        sqlite3_busy_timeout(handle, 2_000)
    }

    deinit {
        close()
    }

    /// `adif_field(record, 'NAME')`: a detail of a contact as it is sorted,
    /// in small letters, or NULL when the record does not have it.
    private func addFieldReader() throws {
        let flags = SQLITE_UTF8 | SQLITE_DETERMINISTIC | SQLITE_DIRECTONLY
        guard sqlite3_create_function_v2(handle, "adif_field", 2, flags, nil, { context, _, values in
            guard let values, let name = sqlite3_value_text(values[1]), let start = sqlite3_value_blob(values[0]) else {
                return sqlite3_result_null(context)
            }
            let record = AdifRecord(bytes: Data(bytes: start, count: Int(sqlite3_value_bytes(values[0]))))
            let text = LogText.searchable(record[String(cString: name)]).trimmingCharacters(in: .whitespacesAndNewlines)
            guard !text.isEmpty else {
                return sqlite3_result_null(context)
            }
            sqlite3_result_text(context, text, Int32(text.utf8.count), LogbookFile.transient)
        }, nil, nil, nil) == SQLITE_OK else {
            throw error()
        }
    }

    private func close() {
        statements.values.forEach { sqlite3_finalize($0) }
        statements = [:]
        sqlite3_close_v2(handle)
        handle = nil
    }

    /// The three files of a log.
    static func files(of url: URL) -> [URL] {
        ["", "-wal", "-shm"].map { URL(fileURLWithPath: url.path + $0) }
    }

    /// Told of each file that was marked and how, for a test: no simulator says how a file is protected.
    @TaskLocal static var marked: (@Sendable (URL, FileProtectionType) -> Void)?

    /// Marks the files that exist, for ones made without the open flag.
    static func protect(_ url: URL) throws {
        for file in files(of: url) where FileManager.default.fileExists(atPath: file.path) {
            let protection = FileProtectionType.completeUntilFirstUserAuthentication
            try FileManager.default.setAttributes([.protectionKey: protection], ofItemAtPath: file.path)
            marked?(file, protection)
        }
    }

    /// Whether a Core's log was copied into the file, which is read and neither made nor changed.
    static func hasCopy(at url: URL) -> Bool {
        guard FileManager.default.fileExists(atPath: url.path) else {
            return false
        }
        var handle: OpaquePointer?, statement: OpaquePointer?
        defer {
            sqlite3_finalize(statement)
            sqlite3_close_v2(handle)
        }
        return sqlite3_open_v2(url.path, &handle, SQLITE_OPEN_READONLY | SQLITE_OPEN_FULLMUTEX, nil) == SQLITE_OK
            && sqlite3_prepare_v2(handle, "SELECT 1 FROM meta WHERE key='book'", -1, &statement, nil) == SQLITE_OK
            && sqlite3_step(statement) == SQLITE_ROW
    }

    private func error() -> LogbookFileError {
        switch sqlite3_errcode(handle) & 0xff {
        case SQLITE_CORRUPT, SQLITE_NOTADB: .damaged
        case SQLITE_FULL: .full
        case SQLITE_CANTOPEN, SQLITE_AUTH, SQLITE_PERM: .notOpened
        default: .failed
        }
    }

    /// Runs a statement, handing each row to `row`.
    func run(_ sql: String, _ values: [LogbookValue] = [], row: (LogbookRow) throws -> Void = { _ in }) throws {
        guard let handle else {
            throw LogbookFileError.notOpened
        }
        // One that is still being read further up is not handed out again.
        var statement = statements.removeValue(forKey: sql)
        if statement == nil, sqlite3_prepare_v2(handle, sql, -1, &statement, nil) != SQLITE_OK {
            throw error()
        }
        defer {
            sqlite3_reset(statement)
            sqlite3_clear_bindings(statement)
            // Lists are asked for in many ways, so only some are kept ready.
            if statements.count >= 80 {
                sqlite3_finalize(statement)
            } else if let replaced = statements.updateValue(statement!, forKey: sql) {
                sqlite3_finalize(replaced)
            }
        }
        for (index, value) in values.enumerated() {
            let at = Int32(index + 1)
            let bound = switch value {
            case .none: sqlite3_bind_null(statement, at)
            case .int(let value): sqlite3_bind_int64(statement, at, value)
            case .text(let value): sqlite3_bind_text(statement, at, value, Int32(value.utf8.count), Self.transient)
            case .bytes(let value): value.withUnsafeBytes {
                // An empty one would otherwise be bound as nothing.
                $0.isEmpty ? sqlite3_bind_zeroblob(statement, at, 0)
                    : sqlite3_bind_blob(statement, at, $0.baseAddress, Int32($0.count), Self.transient)
            }
            }
            guard bound == SQLITE_OK else {
                throw error()
            }
        }
        while true {
            switch sqlite3_step(statement) {
            case SQLITE_ROW: try row(LogbookRow(statement: statement!))
            case SQLITE_DONE: return
            default: throw error()
            }
        }
    }

    /// The first value of the first row.
    func int(_ sql: String, _ values: [LogbookValue] = []) throws -> Int64? {
        var out: Int64?
        try run(sql, values) { row in out = out ?? row.int(0) }
        return out
    }

    func text(_ sql: String, _ values: [LogbookValue] = []) throws -> String? {
        var out: String?
        try run(sql, values) { row in out = out ?? row.text(0) }
        return out
    }

    var lastRow: Int64 { sqlite3_last_insert_rowid(handle) }

    /// All of `work`, or nothing of it.
    func atOnce<Value>(_ work: () throws -> Value) throws -> Value {
        try run("BEGIN IMMEDIATE")
        do {
            let value = try work()
            try run("COMMIT")
            return value
        } catch {
            // Fails when SQLite has rolled back already, as on a full disk.
            try? run("ROLLBACK")
            throw error
        }
    }

    /// Lets the largest size of the file be set, to see what a full one does (tests).
    func limitToPresentSize() throws {
        let pages = try int("PRAGMA page_count") ?? 1
        try run("PRAGMA max_page_count=\(pages)")
    }
}

/// The row a statement is at.
struct LogbookRow {
    let statement: OpaquePointer

    func isNone(_ column: Int32) -> Bool { sqlite3_column_type(statement, column) == SQLITE_NULL }
    func int(_ column: Int32) -> Int64? { isNone(column) ? nil : sqlite3_column_int64(statement, column) }

    func text(_ column: Int32) -> String? {
        sqlite3_column_text(statement, column).map { String(cString: $0) }
    }

    func bytes(_ column: Int32) -> Data? {
        guard !isNone(column) else {
            return nil
        }
        guard let start = sqlite3_column_blob(statement, column) else {
            return Data()
        }
        return Data(bytes: start, count: Int(sqlite3_column_bytes(statement, column)))
    }

    func uid(_ column: Int32) -> UUID? { text(column).flatMap(UUID.init(uuidString:)) }
    func date(_ column: Int32) -> Date? { int(column).map { Date(timeIntervalSince1970: Double($0)) } }
}
