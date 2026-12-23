// NereusSDR for iOS: parks and summits near this phone, worked out here from the Core's list of a whole country
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusMirror
import NereusModels
import Observation
import SwiftUI

/// Suggest parks and summits nearby (design sections 7.1 and 9.4). The Core
/// is asked for every park and summit of the operator's country, by the
/// country of the callsign, and the lists are kept on this phone. Which of
/// them are near is worked out here: no request says where the phone is.
@MainActor
@Observable
final class NearbyPlaces {
    struct Near: Equatable, Identifiable, Sendable {
        let program: LogActivation.Program
        let reference: String
        let name: String
        let kilometers: Double

        var id: String { reference }

        /// "about 4 miles". The phone's place is known to a small grid square, so there is nothing finer to say.
        var distanceText: String {
            let miles = max(1, Int((kilometers / 1.609344).rounded()))
            return miles == 1 ? "about 1 mile" : "about \(miles) miles"
        }
    }

    /// A country's whole list, as it is kept.
    private struct Kept: Codable, Sendable {
        var country: String
        var fetched: Date
        var places: [LogPlacesPage.Place]
    }

    static let offText = "Nearby suggestions are off in Logbook settings."
    static let noneText = "None within 60 miles."
    static let noCallText = "The Core has no callsign for this station yet, so its country is not known."
    /// The Core reads the parks anew after as long.
    private static let keptFor: TimeInterval = 30 * 86_400
    private nonisolated static let mostKilometers = 60 * 1.609344
    private nonisolated static let mostShown = 5

    let settings: PhoneSettings
    let place: PhonePlace
    @ObservationIgnored private let logbook: LogbookModel
    /// The operator's own callsign, which says the country.
    @ObservationIgnored private let call: () -> String
    @ObservationIgnored private let now: () -> Date
    @ObservationIgnored private var kept: [LogActivation.Program: Kept]?

    /// The nearest first; empty while the setting is off.
    private(set) var near: [LogActivation.Program: [Near]] = [:]
    /// Why the Core's list is not here, by program.
    private(set) var problems: [LogActivation.Program: String] = [:]
    private(set) var isFetching = false

    init(logbook: LogbookModel, settings: PhoneSettings, place: PhonePlace, now: @escaping () -> Date = { Date() },
         call: @escaping () -> String) {
        self.logbook = logbook
        self.settings = settings
        self.place = place
        self.now = now
        self.call = call
    }

    /// Reads the lists when they are missing or old, and works out what is
    /// near. Nothing happens while the setting is off.
    func refresh() async {
        guard settings.logSuggestNearby else {
            near = [:]
            problems = [:]
            return
        }
        if kept == nil {
            let folder = logbook.folder
            let read = await Task.detached { Self.read(from: folder) }.value
            kept = kept ?? read
        }
        await measure()
        await fetch()
    }

    /// Why nothing is suggested for a program, or nil.
    func reason(_ program: LogActivation.Program) -> String? {
        if !settings.logSuggestNearby {
            return Self.offText
        }
        if let problem = place.problem {
            return problem
        }
        if near[program]?.isEmpty == false {
            return nil
        }
        if place.isFinding || (isFetching && kept?[program] == nil) {
            return "Looking\u{2026}"
        }
        if kept?[program] != nil, place.grid != nil {
            return Self.noneText
        }
        return problems[program] ?? logbook.reason.map { "\($0). The list comes from the Core." }
    }

    private func fetch() async {
        guard logbook.reason == nil, !isFetching else {
            return
        }
        let country = CallsignCountry.bundled.place(for: AdifRecord(fields: ["CALL": call()])).prefix
        guard !country.isEmpty else {
            problems = Dictionary(uniqueKeysWithValues: LogActivation.Program.allCases.map { ($0, Self.noCallText) })
            return
        }
        isFetching = true
        defer { isFetching = false }
        for program in LogActivation.Program.allCases {
            if let one = kept?[program], one.country == country, now().timeIntervalSince(one.fetched) < Self.keptFor {
                problems[program] = nil
                continue
            }
            do {
                var places: [LogPlacesPage.Place] = [], after = ""
                repeat {
                    let page = try await logbook.client.places(program, country: country, after: after)
                    places += page.places
                    guard page.next.isEmpty || page.next > after else {
                        throw LogbookError.badAnswer
                    }
                    after = page.next
                } while !after.isEmpty
                let list = Kept(country: country, fetched: now(), places: places)
                kept?[program] = list
                problems[program] = nil
                // Not kept, it is asked for again next time.
                let folder = logbook.folder
                await Task.detached { Self.keep(list, program, in: folder) }.value
                await measure()
            } catch {
                problems[program] = LogbookModel.words(error)
            }
        }
    }

    private func measure() async {
        guard let kept, let here = place.grid.flatMap(LogMapGeometry.square)?.middle else {
            near = [:]
            return
        }
        let found = await Task.detached { Self.near(here, in: kept) }.value
        if settings.logSuggestNearby {
            near = found
        }
    }

    nonisolated private static func near(_ here: LogMapGeometry.Point, in kept: [LogActivation.Program: Kept])
        -> [LogActivation.Program: [Near]] {
        var out: [LogActivation.Program: [Near]] = [:]
        for (program, list) in kept {
            let all = list.places.map { place in
                Near(program: program, reference: place.reference, name: place.name, kilometers: LogMapGeometry.distance(
                    from: here, to: LogMapGeometry.Point(latitude: place.latitude, longitude: place.longitude)))
            }.filter { $0.kilometers <= mostKilometers }
            out[program] = Array(all.sorted { ($0.kilometers, $0.reference) < ($1.kilometers, $1.reference) }.prefix(mostShown))
        }
        return out
    }

    nonisolated private static func file(_ program: LogActivation.Program, in folder: URL) -> URL {
        folder.appendingPathComponent("places-\(program.rawValue.lowercased()).json")
    }

    nonisolated private static func read(from folder: URL) -> [LogActivation.Program: Kept] {
        var out: [LogActivation.Program: Kept] = [:]
        for program in LogActivation.Program.allCases {
            if let data = try? Data(contentsOf: file(program, in: folder)) {
                out[program] = try? JSONDecoder().decode(Kept.self, from: data)
            }
        }
        return out
    }

    nonisolated private static func keep(_ list: Kept, _ program: LogActivation.Program, in folder: URL) {
        try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        try? JSONEncoder().encode(list).write(to: file(program, in: folder), options: .atomic)
    }
}

/// The nearest parks and summits under the entry form's reference; a press fills it in.
struct NearbyChips: View {
    let nearby: NearbyPlaces
    /// Not offered: where the operator is, which cannot be where the other station is.
    var except: [String] = []
    let choose: (String) -> Void

    private var shown: [NearbyPlaces.Near] {
        Array(LogActivation.Program.allCases.flatMap { nearby.near[$0] ?? [] }.filter { !except.contains($0.reference) }
            .sorted { $0.kilometers < $1.kilometers }.prefix(4))
    }

    var body: some View {
        if !shown.isEmpty {
            VStack(alignment: .leading, spacing: 4) {
                Text("Near you")
                    .logbookFont(12)
                    .foregroundStyle(ChromeColours.textDim)
                ScrollView(.horizontal, showsIndicators: false) {
                    HStack(spacing: 6) {
                        ForEach(shown) { one in
                            Button { choose(one.reference) } label: {
                                Text(verbatim: one.reference)
                                    .logbookFont(14, .semibold, .monospaced)
                                    .padding(.horizontal, 10)
                                    .frame(minHeight: 36)
                            }
                            .buttonStyle(WorkspaceButtonStyle(.raised))
                            .accessibilityLabel("\(one.reference), \(one.name), \(one.distanceText)")
                            .accessibilityHint("Fills in their park or summit")
                            .accessibilityIdentifier("entry.near.\(one.reference)")
                        }
                    }
                }
            }
        }
    }
}
