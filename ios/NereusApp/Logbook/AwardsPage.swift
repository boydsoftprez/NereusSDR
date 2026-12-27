// NereusSDR for iOS: Logbook, Awards: what the log counts for each award, worked and confirmed, from this phone's copy
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import Observation
import SwiftUI

/// What the Activate, Awards and Map pages have beside the log. Awards and
/// the map are worked out on this phone from its own copy, so they need no
/// connection.
@MainActor
@Observable
final class LogStudyModel {
    let logbook: LogbookModel
    let activations: ActivationModel
    let nearby: NearbyPlaces
    @ObservationIgnored let spots: SpotsModel
    /// The frequency and mode of the Core's radio, or nil.
    @ObservationIgnored private let radio: () -> EntryModel.Radio?

    /// Which of the Logbook's pages is open.
    var segment = LogbookPage.Segment.contacts
    /// What the iPad's page has open beside the list, the awards and the map.
    let desk = LogbookDesk()
    /// The band the iPad's map is cut to; nil shows all.
    var mapBand: String? {
        didSet {
            if mapBand != oldValue {
                desk.place = nil
                cutMap()
            }
        }
    }
    private(set) var awards: [LogAward: LogAwards.Result] = [:]
    private(set) var places = LogMapGeometry.Places()
    /// The places of the whole log, for another band.
    @ObservationIgnored private var everywhere = LogMapGeometry.Places()
    /// The square of the station, or the one the newest contact was logged from.
    private(set) var home: LogMapGeometry.Point?
    @ObservationIgnored private var done = ""

    init(logbook: LogbookModel, activations: ActivationModel, nearby: NearbyPlaces, spots: SpotsModel,
         radio: @escaping () -> EntryModel.Radio?) {
        self.logbook = logbook
        self.activations = activations
        self.nearby = nearby
        self.spots = spots
        self.radio = radio
    }

    /// Moves when the log must be counted again.
    var readKey: String { "\(logbook.core ?? "")|\(logbook.client.revision)|\(logbook.stationGrid())" }

    /// What one walk through the log finds. No contact of it is kept.
    private struct Walk: Sendable {
        var awards: [LogAward: LogAwards.Result] = [:]
        var places = LogMapGeometry.Places()
        /// Where the newest contact that says so was logged from.
        var from: LogMapGeometry.Square?

        /// Nil when the log could not be read, or the walk is not wanted any more.
        static func through(_ copy: LogbookCopy) async -> Walk? {
            var tallies = LogAward.allCases.map { (award: $0, tally: LogAwards.Tally($0)) }
            var places = LogMapGeometry.Gathering(), out = Walk(), newest = Date.distantPast, next: Int64? = 0
            while let place = next {
                guard !Task.isCancelled, let part = try? await copy.part(after: place) else {
                    return nil
                }
                for contact in part.contacts {
                    for index in tallies.indices {
                        tallies[index].tally.add(contact)
                    }
                    places.add(contact)
                    // Of two at the same time, the one that came into the log last.
                    if let made = contact.madeAt, made >= newest,
                       let square = LogMapGeometry.square(LogText.grid(contact.record["MY_GRIDSQUARE"])) {
                        (newest, out.from) = (made, square)
                    }
                }
                next = part.next
            }
            out.awards = Dictionary(uniqueKeysWithValues: tallies.map { ($0.award, $0.tally.result) })
            out.places = places.places
            return out
        }
    }

    /// Counts the whole log, away from the main thread and a part at a time,
    /// so that a contact can be saved meanwhile.
    func read() async {
        let key = readKey, grid = logbook.stationGrid()
        guard key != done else {
            return
        }
        var walk: Walk? = Walk()
        if let copy = logbook.client.copy {
            let walking = Task.detached { await Walk.through(copy) }
            walk = await withTaskCancellationHandler { await walking.value } onCancel: { walking.cancel() }
        }
        guard !Task.isCancelled, let walk, key == readKey else {
            return
        }
        done = key
        awards = walk.awards
        everywhere = walk.places
        cutMap()
        home = (LogMapGeometry.square(LogText.grid(grid)) ?? walk.from)?.middle
    }

    private func cutMap() {
        places = mapBand.map(everywhere.on) ?? everywhere
    }

    /// The newest contacts that count for an entry of an award, at most so many.
    func contacts(for award: LogAward, _ key: String, most: Int) async -> [LogContact] {
        (try? await logbook.client.copy?.contacts(for: award, key, most: most)) ?? []
    }

    /// Shows a contact beside the list, cut to its station so that it is in it.
    func show(_ page: ToolsTab.Page?) {
        guard case .logbookStation(let call, _)? = page else {
            return
        }
        logbook.band = nil
        logbook.state = nil
        logbook.unconfirmed = false
        logbook.search = call
        desk.stopSelecting()
        desk.pick(page, of: logbook)
        segment = .contacts
    }

    /// The iPad's window became a phone's.
    func leaveSplit() {
        logbook.sort = LogSort()
        logbook.unconfirmed = false
        mapBand = nil
        desk.stopSelecting()
    }

    /// Finds this phone's place and what is near it, only when that is turned on.
    func look() async {
        if nearby.settings.logSuggestNearby || nearby.settings.logFromHere {
            await nearby.place.find()
        }
        await nearby.refresh()
    }

    // MARK: Spots

    /// A spot of this station, on the radio's frequency or else the last contact's. Nothing is sent by it.
    func spotMyself(_ activation: LogActivation, _ last: LogContact?) -> SpotModel {
        let radio = radio()
        let mode = radio.flatMap { EntryModel.contactMode($0.mode) } ?? last.map(LogbookText.mode) ?? ""
        return spot(SpotDraft(call: activations.call, hertz: radio?.hertz ?? last.flatMap { LogText.hertz(of: $0.record) },
                              mode: SpotDraft.mode(mode), program: activation.program, reference: activation.reference))
    }

    /// A spot of a station: where it was heard in a contact with it, or where the radio listens without one. Nothing is sent by it.
    func spot(_ call: String, _ contact: LogContact?) -> SpotModel {
        guard let contact else {
            let radio = radio()?.heardOn
            return spot(SpotDraft(call: call, hertz: radio?.hertz,
                                  mode: SpotDraft.mode(radio.flatMap { EntryModel.contactMode($0.mode) } ?? ""), program: nil, reference: ""))
        }
        let place = [contact.record["POTA_REF"], contact.record["SOTA_REF"]].first { !$0.isEmpty } ?? ""
        let heard = LogText.hertz(of: AdifRecord(fields: ["FREQ": contact.record["FREQ_RX"]]))
        return spot(SpotDraft(call: contact.call, hertz: heard ?? LogText.hertz(of: contact.record),
                              mode: SpotDraft.mode(LogbookText.mode(contact)), program: nil, reference: place))
    }

    /// A spot of the station being typed. Nothing is sent by it, and the contact stays as it is.
    func spot(_ entry: EntryModel) -> SpotModel {
        let tuned = entry.tuned, heard = entry.usesOther ? nil : entry.radio()?.heardOn
        return spot(SpotDraft(call: entry.typedCall ?? entry.call, hertz: heard?.hertz ?? tuned.hertz,
                              mode: SpotDraft.mode(heard.flatMap { EntryModel.contactMode($0.mode) } ?? tuned.mode), program: nil,
                              reference: entry.reference.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()))
    }

    private func spot(_ draft: SpotDraft) -> SpotModel {
        SpotModel(draft, logbook: logbook) { [weak self] in self?.clusterReason }
    }

    /// Why no station can be spotted now, or nil.
    var spotReason: String? { logbook.reason ?? clusterReason }

    /// Why the Core's DX cluster takes nothing now, or nil.
    private var clusterReason: String? {
        spots.available && spots.status(.dxCluster).state != .connected ? "The DX cluster is not connected." : nil
    }
}

struct AwardsPage: View {
    let study: LogStudyModel
    /// Shows the contacts of a country or a square, found by its name, or of a state in Contacts.
    let find: (String, LogAwards.Entry?) -> Void
    @State private var opened: LogAward?

    static let workedColor = WorkspacePalette.rgb(0x28587C), confirmedColor = WorkspacePalette.rgb(0x3C9258)
    private static let mostRows = 30

    init(study: LogStudyModel, opened: LogAward? = nil, find: @escaping (String, LogAwards.Entry?) -> Void) {
        self.study = study
        self.find = find
        _opened = State(initialValue: opened)
    }

    var body: some View {
        LazyVStack(alignment: .leading, spacing: 12) {
            ForEach(LogAward.allCases) { award in
                card(award, study.awards[award] ?? LogAwards.result(award, in: []))
            }
            LogbookChrome.Side(spacing: 14) {
                legend("Worked", Self.workedColor)
                legend("Confirmed", Self.confirmedColor)
            }
            .frame(maxWidth: .infinity)
        }
        .task(id: study.readKey) { await study.read() }
    }

    private func legend(_ text: String, _ color: Color) -> some View {
        HStack(spacing: 5) {
            Circle().fill(color).frame(width: 11, height: 11)
            Text(text).logbookFont(13).foregroundStyle(ChromeColours.textDim)
        }
    }

    private func card(_ award: LogAward, _ result: LogAwards.Result) -> some View {
        SpotHubPage.Card {
            VStack(alignment: .leading, spacing: 0) {
                Button { opened = opened == award ? nil : award } label: { summary(award, result.total) }
                    .buttonStyle(.plain)
                    .accessibilityElement(children: .combine)
                    .accessibilityHint(opened == award ? "Closes the details" : "Opens the details")
                    .accessibilityIdentifier("awards.\(award.rawValue)")
                if opened == award {
                    details(award, result)
                        .padding([.horizontal, .bottom], 12)
                }
            }
        }
    }

    private func summary(_ award: LogAward, _ total: LogAwards.Count) -> some View {
        let whole = Double(max(award.goal ?? 0, total.worked, 1))
        return VStack(alignment: .leading, spacing: 8) {
            LogbookChrome.Side(alignment: .firstTextBaseline) {
                Text(award.title)
                    .logbookFont(16, .bold)
                    .foregroundStyle(ChromeColours.textBright)
                    .frame(maxWidth: .infinity, alignment: .leading)
                (Text("\(total.confirmed)").bold().foregroundStyle(WorkspacePalette.litGreenText)
                    + Text(award.goal.map { " of \($0) confirmed" } ?? " confirmed").foregroundStyle(ChromeColours.textDim))
                    .logbookFont(14)
            }
            GeometryReader { area in
                ZStack(alignment: .leading) {
                    Capsule().fill(ChromeColours.inset)
                    Capsule().fill(Self.workedColor)
                        .frame(width: area.size.width * Double(total.worked) / whole)
                    Capsule().fill(Self.confirmedColor)
                        .frame(width: area.size.width * Double(total.confirmed) / whole)
                }
            }
            .frame(height: 8)
            .accessibilityHidden(true)
            HStack(spacing: 8) {
                Text(verbatim: Self.words(award, total))
                    .logbookFont(13)
                    .foregroundStyle(ChromeColours.textDim)
                    .frame(maxWidth: .infinity, alignment: .leading)
                Image(systemName: opened == award ? "chevron.up" : "chevron.down")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(ChromeColours.textFaint)
                    .accessibilityHidden(true)
            }
        }
        .padding(12)
        .contentShape(Rectangle())
    }

    /// "61 worked · 45 more to confirm".
    static func words(_ award: LogAward, _ total: LogAwards.Count) -> String {
        guard let goal = award.goal else {
            return "\(total.worked) worked"
        }
        return "\(total.worked) worked \u{00B7} " + (total.confirmed < goal ? "\(goal - total.confirmed) more to confirm"
            : "enough confirmed for the award")
    }

    static func rule(_ award: LogAward) -> String {
        switch award {
        case .dxcc, .states: "Only LoTW and paper cards count here. eQSL and QRZ do not, nor do contacts on 60m."
        case .cqZones: "Only LoTW and paper cards count here. eQSL and QRZ do not."
        case .continents: "Confirmed by LoTW, a card or eQSL. QRZ does not count here."
        default: "Confirmed by LoTW, a card, eQSL or QRZ."
        }
    }

    @ViewBuilder
    private func details(_ award: LogAward, _ result: LogAwards.Result) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            LogbookChrome.Reason(text: Self.rule(award))
            if award == .states || award == .cqZones {
                grid(award, result)
            } else {
                rows(award, result.rows.filter { !$0.isConfirmed }, worked: result.total.worked)
            }
        }
    }

    /// Every state or zone as a small tile.
    private func grid(_ award: LogAward, _ result: LogAwards.Result) -> some View {
        let rows = Dictionary(uniqueKeysWithValues: result.rows.map { ($0.key, $0) })
        return LazyVGrid(columns: [GridItem(.adaptive(minimum: 40), spacing: 5)], spacing: 5) {
            ForEach(LogAwards.entries(award)) { entry in
                let row = rows[entry.key]
                let tile = Text(verbatim: entry.key)
                    .logbookFont(13, .semibold)
                    .lineLimit(1)
                    .minimumScaleFactor(0.5)
                    .foregroundStyle(row == nil ? ChromeColours.textDim : Color.white)
                    .frame(maxWidth: .infinity, minHeight: 34)
                    .background(row.map { $0.isConfirmed ? Self.confirmedColor : Self.workedColor } ?? ChromeColours.inset,
                                in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                Group {
                    if award == .states, row != nil {
                        Button { find("", entry) } label: { tile }
                            .buttonStyle(.plain)
                            .accessibilityHint("Shows its contacts")
                    } else {
                        tile
                    }
                }
                .accessibilityLabel("\(entry.name), \(row.map { $0.isConfirmed ? "confirmed" : "worked" } ?? "not worked")")
                .accessibilityIdentifier("awards.\(award.rawValue).\(entry.key)")
            }
        }
    }

    @ViewBuilder
    private func rows(_ award: LogAward, _ open: [LogAwards.Row], worked: Int) -> some View {
        LogbookChrome.Heading(text: "Worked, not confirmed")
        if open.isEmpty {
            LogbookChrome.Reason(text: worked == 0 ? "Nothing worked so far." : "Everything here is confirmed.")
        }
        ForEach(open.prefix(Self.mostRows)) { row in
            let country = award == .dxcc ? row.key : ""
            if award == .dxcc || award == .grids {
                Button { find(row.name, nil) } label: { line(row, country, opens: true) }
                    .buttonStyle(.plain)
                    .accessibilityHint("Shows its contacts")
                    .accessibilityIdentifier("awards.\(award.rawValue).\(row.key)")
            } else {
                line(row, country, opens: false)
                    .accessibilityElement(children: .combine)
                    .accessibilityIdentifier("awards.\(award.rawValue).\(row.key)")
            }
        }
        if open.count > Self.mostRows {
            LogbookChrome.Reason(text: "And \(open.count - Self.mostRows) more.")
        }
    }

    private func line(_ row: LogAwards.Row, _ country: String, opens: Bool) -> some View {
        HStack(spacing: 8) {
            LogbookChrome.Side(alignment: .firstTextBaseline) {
                FlaggedText(text: row.name, country: country)
                    .logbookFont(15)
                    .foregroundStyle(ChromeColours.textBright)
                    .multilineTextAlignment(.leading)
                    .frame(maxWidth: .infinity, alignment: .leading)
                Text(verbatim: LogbookModel.bands.filter { row.byBand[$0] != nil }.joined(separator: ", "))
                    .logbookFont(13)
                    .foregroundStyle(ChromeColours.textDim)
                    .multilineTextAlignment(.leading)
            }
            if opens {
                Image(systemName: "chevron.right")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(ChromeColours.textFaint)
            }
        }
        .frame(minHeight: opens ? 40 : 28)
        .contentShape(Rectangle())
    }
}
