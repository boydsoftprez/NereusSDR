// NereusSDR for iOS: the parks and summits this phone activates: starting, counting, finishing, and the files to share
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusModels
import Observation
import os

/// The activations of this phone, one a program for each Core's log. They
/// are kept on this phone only and need no connection. The rules are
/// ``LogActivations``'s, which are the desktop's.
@MainActor
@Observable
final class ActivationModel {
    /// An activation with what the log has of it.
    struct Shown: Equatable {
        var activation: LogActivation
        var progress: LogActivations.Progress
        /// Newest first.
        var contacts: [LogContact] = []
    }

    /// The files of a finished activation, for the share sheet.
    struct Shared: Identifiable, Equatable {
        let id = UUID()
        let urls: [URL]
        /// More to know about them, or nil.
        let note: String?
    }

    private struct Kept: Codable {
        var activations: [LogActivation] = []
        /// The station's callsign when the Core last said it, for a file made without the Core.
        var call = ""
    }

    private static let logger = Logger(subsystem: "NereusSDR", category: "logbook")

    let logbook: LogbookModel
    /// The station's callsign from the Core's settings; empty when not known.
    @ObservationIgnored private let stationCall: () -> String
    /// Where this device is, or "" unless the operator lets contacts be logged from there.
    @ObservationIgnored private let phoneGrid: () -> String
    @ObservationIgnored private let now: () -> Date
    private var kept: [String: Kept] = [:]

    var program = LogActivation.Program.pota {
        didSet {
            if program != oldValue {
                problem = nil
            }
        }
    }
    var typed = ""
    /// Nil leaves what this device says of where it is.
    private var typedGrid: String?
    /// The operator's own grid there, and "" where it is not given.
    var grid: String {
        get { typedGrid ?? phoneGrid() }
        set { typedGrid = newValue }
    }
    private(set) var problem: String?
    /// When Start was pressed, for the form that opens with it.
    @ObservationIgnored private var begun: ContinuousClock.Instant?
    private(set) var shown: [LogActivation.Program: Shown] = [:]
    var shared: Shared?
    @ObservationIgnored private var sharing: [URL] = []

    init(logbook: LogbookModel, now: @escaping () -> Date = { Date() }, phoneGrid: @escaping () -> String = { "" },
         call: @escaping () -> String) {
        self.phoneGrid = phoneGrid
        self.logbook = logbook
        self.now = now
        stationCall = call
        if let data = try? Data(contentsOf: file) {
            kept = (try? JSONDecoder().decode([String: Kept].self, from: data)) ?? [:]
        }
    }

    private var file: URL { logbook.folder.appendingPathComponent("activations.json") }
    private var own: Kept { logbook.core.flatMap { kept[$0] } ?? Kept() }

    /// The station's callsign, also without the Core once it was known.
    var call: String {
        let live = stationCall().trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        return live.isEmpty ? own.call : live
    }

    func latest(_ program: LogActivation.Program) -> LogActivation? { own.activations.last { $0.program == program } }

    /// A park and a summit may run at the same time.
    var running: [LogActivation] {
        LogActivation.Program.allCases.compactMap(latest).filter { $0.end == nil }
    }

    /// How far a running activation is, for the LOG buttons.
    struct Tally: Equatable {
        let counted: Int
        let needed: Int
    }

    /// What counts at `now` for the activation that runs, the park's where a
    /// summit runs too; nil without one, and until its contacts were read.
    func tally(at now: Date) -> Tally? {
        guard let one = running.first, let shown = shown[one.program], shown.activation.id == one.id else {
            return nil
        }
        return Tally(counted: shown.progress.on(now).counted, needed: shown.progress.needed)
    }

    /// What a contact logged now is marked with, by ADIF name.
    var fields: [String: String] {
        guard !running.isEmpty else {
            return [:]
        }
        let call = call
        return running.reduce(into: call.isEmpty ? [:] : ["STATION_CALLSIGN": call]) { out, one in
            out.merge(one.fields) { $1 }
        }
    }

    /// Moves when the counts must be read again.
    var readKey: String { "\(logbook.client.revision)|\(logbook.core ?? "")|\(own.activations.map(\.id))|\(running.count)" }

    // MARK: Starting and finishing

    /// Why nothing can be started now, or nil.
    var startReason: String? { logbook.client.copy == nil ? "There is no log on this \(LogbookText.here)." : nil }

    /// Whether what is typed can be a reference.
    var canStart: Bool { !LogActivations.reference(program, typed: typed).isEmpty }

    func start() async {
        let reference = LogActivations.reference(program, typed: typed)
        guard startReason == nil, latest(program)?.end != nil || latest(program) == nil else {
            return
        }
        guard !reference.isEmpty else {
            problem = program == .pota ? "Enter a park such as US-0001. Put a comma between two parks."
                : "Enter a summit such as W1/AM-001."
            return
        }
        let there = LogText.grid(grid)
        guard there.isEmpty || LogPath.Point(grid: there) != nil else {
            problem = "Enter a grid square such as EM85 or EM85aa, or leave it empty."
            return
        }
        problem = nil
        let call = call
        change { own in
            own.activations.removeAll { $0.program == program }
            own.activations.append(LogActivation(program: program, reference: reference, start: now(), grid: there))
            own.call = call
        }
        typed = ""
        typedGrid = nil
        begun = .now
        await read()
    }

    /// Whether the activation started just now, once: the form that opens beside it then takes the typing.
    func takeBegun() -> Bool {
        defer { begun = nil }
        return begun.map { ContinuousClock.now - $0 < .seconds(3) } ?? false
    }

    /// Ends the activation and offers its files.
    func finish(_ program: LogActivation.Program) async {
        let call = call, end = now()
        change { own in
            if let at = own.activations.lastIndex(where: { $0.program == program && $0.end == nil }) {
                own.activations[at].end = end
            }
            own.call = call
        }
        await read()
        await share(program)
    }

    /// Makes the files again and opens the share sheet.
    func share(_ program: LogActivation.Program) async {
        guard let activation = latest(program) else {
            return
        }
        problem = nil
        do {
            let contacts = try await contacts(for: activation), call = call, moment = now()
            let made = await Task.detached(priority: .userInitiated) {
                LogActivations(contacts: contacts, call: call, now: moment).files(activation)
            }.value
            guard made.problem == nil else {
                // Without a contact, the page has that under the button to share again.
                problem = shown[program]?.contacts.isEmpty == true ? nil : made.problem
                return
            }
            var notes = made.files.count > 1 && program == .pota ? ["Each park gets a file of its own."] : []
            if made.leftOut > 0 {
                notes.append("Left out, for want of a band or mode it takes: \(made.leftOut).")
            }
            for file in made.files {
                sharing.append(try LogActivations.file(file))
            }
            shared = Shared(urls: sharing.suffix(made.files.count),
                            note: notes.isEmpty ? nil : notes.joined(separator: " "))
        } catch {
            problem = "The file could not be saved on this \(LogbookText.here)."
        }
    }

    /// The share sheet closed: its files are not kept, as they can be made again.
    func removeShared() {
        LogActivations.remove(sharing)
        sharing = []
    }

    private func change(_ edit: (inout Kept) -> Void) {
        guard let core = logbook.core else {
            return
        }
        edit(&kept[core, default: Kept()])
        do {
            try FileManager.default.createDirectory(at: logbook.folder, withIntermediateDirectories: true)
            try JSONEncoder().encode(kept).write(to: file, options: .atomic)
        } catch {
            Self.logger.error("The activation could not be kept on this phone")
        }
    }

    // MARK: Counting

    /// What to read for an activation: whole UTC days, as the programs count
    /// them, up to the day it ended.
    nonisolated static func filter(for activation: LogActivation) -> LogFilter {
        func dayBegins(_ date: Date) -> TimeInterval { (date.timeIntervalSince1970 / 86_400).rounded(.down) * 86_400 }
        var filter = LogFilter()
        filter.from = Date(timeIntervalSince1970: dayBegins(activation.start))
        filter.to = activation.end.map { Date(timeIntervalSince1970: dayBegins($0) + 86_400 - 1) }
        return filter
    }

    private func contacts(for activation: LogActivation) async throws -> [LogContact] {
        try await logbook.client.copy?.page(Self.filter(for: activation), offset: 0, limit: -1).rows ?? []
    }

    func read() async {
        var out: [LogActivation.Program: Shown] = [:]
        for program in LogActivation.Program.allCases {
            guard let activation = latest(program), let contacts = try? await contacts(for: activation) else {
                continue
            }
            // Beside the screens: an old activation, or a long one, has many contacts to sort and count.
            let call = call, moment = now()
            out[program] = await Task.detached(priority: .userInitiated) { () -> Shown in
                let book = LogActivations(contacts: contacts, call: call, now: moment)
                return Shown(activation: activation, progress: book.progress(activation),
                             contacts: book.made(from: activation).reversed())
            }.value
        }
        if !Task.isCancelled {
            shown = out
        }
    }

    // MARK: Words

    /// "3 more to go" and what it takes, for the day it is now.
    static func words(_ progress: LogActivations.Progress, _ activation: LogActivation, now: Date) -> [String] {
        let today = progress.on(now), missing = progress.needed - today.counted
        var out: [String] = []
        switch (activation.program, missing) {
        case (.pota, ...0):
            out.append(activation.reference.contains(",") ? "The parks are activated for today." : "The park is activated for today.")
        case (.pota, 1): out.append("1 more contact today, by 00:00 UTC, activates it.")
        case (.pota, _): out.append("\(missing) more contacts today, by 00:00 UTC, activate it.")
        case (.sota, ...0): out.append("The points for this summit are earned.")
        case (.sota, 1): out.append("1 more callsign today, by 00:00 UTC, earns the points.")
        case (.sota, _): out.append("\(missing) more callsigns today, by 00:00 UTC, earn the points.")
        }
        if LogActivations.day(activation.start) != today.date, today.counted == 0 {
            out.append("A new UTC day has begun, and a new count with it.")
        }
        let left = Int((86_400 - now.timeIntervalSince1970.truncatingRemainder(dividingBy: 86_400)) / 60)
        if left <= 60, missing > 0 {
            out.append("The UTC day ends in \(left == 1 ? "1 minute" : "\(left) minutes"). Contacts after 00:00 UTC start a new count.")
        }
        for day in progress.days where day.date != today.date {
            out.append("\(day.date): \(day.counted), \(day.counted >= progress.needed ? "complete" : "not complete").")
        }
        if today.duplicates > 0 {
            out.append(today.duplicates == 1 ? "1 duplicate does not count." : "\(today.duplicates) duplicates do not count.")
        }
        if progress.incomplete > 0 {
            out.append("\(progress.incomplete) without a band or mode left out.")
        }
        if progress.bothPlaces > 0 {
            out.append("\(activation.program == .pota ? "Park to park" : "Summit to summit"): \(progress.bothPlaces).")
        }
        return out
    }
}
