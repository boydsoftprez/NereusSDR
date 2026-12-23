// NereusSDR for iOS: one station of the Logbook: a contact with it, what QRZ knows, the beam, earlier contacts and changes
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import SwiftUI
import UIKit

/// A station, and one contact with it when it was opened from the list
/// (spec section 9.1). Everything from this phone's copy shows at once;
/// what QRZ knows follows when there is a Core to ask.
struct StationPage: View {
    let call: String
    var contact: UUID?
    let model: LogbookModel
    let rotor: RotorModel
    var open: (ToolsTab.Page) -> Void = { _ in }
    /// Leaves the page, after its contact was deleted.
    var close: () -> Void = {}

    @State private var station: LogbookModel.Station?
    @State private var asked: LogQuestion?
    @State private var isAskingToDelete = false
    @State private var isBusy = false
    /// Why the last press here changed nothing.
    @State private var refusal: String?
    @Environment(\.openURL) private var openURL

    /// How many changes of a contact are listed; the rest are under Changes.
    private static let mostChanges = 20

    var body: some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 10) {
                if let station {
                    top(station)
                    if let shown = station.contact {
                        contactDetails(shown)
                    }
                    if let refusal {
                        LogbookChrome.Notice(title: nil, text: refusal, identifier: "logbook.refusal")
                    }
                    qrz(station)
                    BeamCard(model: model, rotor: rotor, path: model.path(to: call, station),
                             hasHome: LogPath.Point(grid: station.homeGrid) != nil)
                    earlier(station)
                    if let shown = station.contact {
                        changes(station)
                        LogbookChrome.Wide(title: "Delete contact", look: .danger, busy: isBusy, identifier: "logbook.delete") {
                            isAskingToDelete = true
                        }
                        .confirmationDialog("Delete \(shown.call), \(LogbookText.day(shown))?", isPresented: $isAskingToDelete,
                                            titleVisibility: .visible) {
                            Button("Delete contact", role: .destructive) { delete(shown) }
                        } message: {
                            Text("It moves to Deleted here, on the Core and on every device. Undo brings it back.")
                        }
                    }
                }
            }
            .padding(12)
        }
        .logbookSharpTop()
        .task(id: model.client.revision) {
            await model.readQuestions()
            let read = await model.station(call, contact: contact)
            if !Task.isCancelled {
                station = read
            }
        }
        // Asked again when there is a Core to ask.
        .task(id: model.reason) { await model.lookUp(call) }
        .sheet(item: Bindable(model).editing) { contact in
            ContactEditor(model: model, contact: contact)
        }
        .sheet(item: $asked) { question in
            QuestionPage(model: model, question: question)
        }
        .onDisappear { model.editing = nil }
    }

    // MARK: Who

    private func top(_ station: LogbookModel.Station) -> some View {
        LogbookChrome.Side(spacing: 12, alignment: .top) {
            picture
            VStack(alignment: .leading, spacing: 4) {
                Text(verbatim: call)
                    .logbookFont(23, .bold, .monospaced)
                    .foregroundStyle(ConnectChrome.codeText)
                    .accessibilityIdentifier("logbook.station.call")
                let name = model.record(call)?.name ?? station.all.first { !$0.name.isEmpty }?.name ?? ""
                if !name.isEmpty {
                    Text(verbatim: name)
                        .logbookFont(15, .bold)
                        .foregroundStyle(ChromeColours.textBright)
                }
                let place = place(station)
                if !place.isEmpty {
                    Text(verbatim: place)
                        .logbookFont(14)
                        .foregroundStyle(ChromeColours.textDim)
                }
                StationTags(station: station)
                if let shown = station.contact, shown.deletedAt != nil {
                    LogbookChrome.Tag(text: "Deleted", tone: .amber)
                }
            }
            .fixedSize(horizontal: false, vertical: true)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    private var picture: some View {
        Group {
            if let image = model.photos[call].flatMap(UIImage.init(data:)) {
                Image(uiImage: image)
                    .resizable()
                    .scaledToFill()
                    .accessibilityLabel("Photo of \(call) from QRZ")
            } else {
                Image(systemName: "person.fill")
                    .font(.system(size: 40))
                    .foregroundStyle(ChromeColours.textFaint)
                    .frame(width: 96, height: 96)
                    .background(ChromeColours.inset)
                    .accessibilityHidden(true)
            }
        }
        .frame(width: 96, height: 96)
        .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
    }

    private func place(_ station: LogbookModel.Station) -> String {
        let record = model.record(call), logged = station.contact ?? station.earlier.first
        let country = [logged?.place.country, station.status.place.country, record?.country].compactMap { $0 }.first { !$0.isEmpty }
        let town = [record?.city, logged?.record["QTH"]].compactMap { $0 }.first { !$0.isEmpty }
        let state = [record?.state, logged?.record["STATE"]].compactMap { $0 }.first { !$0.isEmpty }
        return [town, state, country].compactMap { $0 }.joined(separator: ", ")
    }

    // MARK: The contact

    @ViewBuilder
    private func contactDetails(_ contact: LogContact) -> some View {
        if contact.needsYou {
            if let question = model.openQuestions.first(where: { $0.contacts.contains(contact.uid) }) {
                LogbookChrome.Notice(title: "Needs you", text: LogbookText.question(question).title, button: "Look",
                                     identifier: "logbook.needsYou") {
                    asked = question
                }
            }
        }
        LogbookChrome.Details(rows: Self.rows(of: contact)) {
            if contact.isWaiting {
                LogbookChrome.Tag(text: "Waiting", tone: .amber)
            }
        }
    }

    static func rows(of contact: LogContact) -> [(name: String, value: String)] {
        let frequency = LogText.hertz(of: contact.record).map { "\(LogbookText.megahertz($0)) MHz" } ?? ""
        let park = [contact.record["POTA_REF"], contact.record["SIG_INFO"]].first { !$0.isEmpty } ?? ""
        let rows = [
            ("Time (UTC)", LogbookText.when(contact.madeAt)),
            ("Frequency", frequency),
            ("Band", contact.band),
            ("Mode", LogbookText.mode(contact)),
            ("Reports", LogbookText.reports(contact)),
            ("Name", contact.name),
            ("Town", [contact.record["QTH"], contact.record["STATE"]].filter { !$0.isEmpty }.joined(separator: ", ")),
            ("Grid", LogText.grid(contact.record["GRIDSQUARE"])),
            ("Park", park),
            ("Summit", contact.record["SOTA_REF"]),
            ("Logged from", (LogActivation.Program.allCases.flatMap { LogActivations.ownPlaces(contact.record, $0) }
                + [LogText.grid(contact.record["MY_GRIDSQUARE"])]).filter { !$0.isEmpty }.joined(separator: ", ")),
            ("Confirmed", contact.isConfirmed ? "Yes" : "Not yet"),
            ("Note", contact.record["COMMENT"]),
        ]
        return rows.filter { !$0.1.isEmpty }.map { (name: $0.0, value: $0.1) }
    }

    private func delete(_ contact: LogContact) {
        isBusy = true
        Task {
            refusal = await model.delete(contact)
            isBusy = false
            if refusal == nil {
                close()
            }
        }
    }

    // MARK: QRZ

    @ViewBuilder
    private func qrz(_ station: LogbookModel.Station) -> some View {
        LogbookChrome.Heading(text: "QRZ")
        let record = model.record(call)
        LogbookChrome.Details(rows: record.map(Self.rows(of:)) ?? []) {
            if let status = qrzStatus {
                Text(verbatim: status)
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.textDim)
                    .fixedSize(horizontal: false, vertical: true)
                    .accessibilityIdentifier("logbook.qrz.status")
            }
            if record == nil, model.lookups[call] != .asking {
                LogbookChrome.Wide(title: "Look up \(call) on QRZ", reason: model.reason, identifier: "logbook.qrz.lookUp") {
                    Task { await model.lookUp(call) }
                }
            }
            LogbookChrome.Wide(title: "Open on QRZ.com", reason: model.noSignal ? LogbookModel.noSignalReason : nil,
                               identifier: "logbook.qrz.open") {
                if let page = FreeDVReporterModel.qrzURL(call) {
                    openURL(page)
                }
            }
        }
        // The contact of the page, else the newest one that lacks something QRZ has.
        if let record {
            let candidates = station.contact.map { [$0] } ?? station.earlier
            if let blank = candidates.first(where: { $0.deletedAt == nil && !LogbookModel.blanks(of: $0, from: record).isEmpty }) {
                let details = LogbookModel.blanksText(LogbookModel.blanks(of: blank, from: record))
                LogbookChrome.Wide(title: station.contact == nil ? "Fill in \(details) on \(LogbookText.day(blank)) from QRZ"
                                       : "Fill in \(details) from QRZ",
                                   look: .glass, busy: isBusy, identifier: "logbook.fill") {
                    isBusy = true
                    Task {
                        refusal = await model.fill(blank, from: record)
                        isBusy = false
                    }
                }
            }
        }
    }

    private var qrzStatus: String? {
        switch model.lookups[call] {
        case .asking: "Asking QRZ\u{2026}"
        case .found: nil
        case .unknown: "QRZ does not have \(call)."
        case .failed(let reason): reason
        case nil: "Not looked up yet."
        }
    }

    /// Everything QRZ gave, without the blanks.
    static func rows(of record: StationRecord) -> [(name: String, value: String)] {
        func together(_ parts: String?..., by separator: String = ", ") -> String {
            parts.compactMap { $0?.trimmingCharacters(in: .whitespacesAndNewlines) }.filter { !$0.isEmpty }.joined(separator: separator)
        }
        func answer(_ text: String?) -> String { text == "yes" ? "Yes" : text == "no" ? "No" : "" }
        let rows = [
            ("Name", together(record.name)),
            ("Attention", together(record.attn)),
            ("Address", together(record.street)),
            ("Town", together(record.city, together(record.state, record.zip, by: " "))),
            ("County", together(record.county)),
            ("Country", together(record.country)),
            ("Grid", LogText.grid(record.grid ?? "")),
            ("License", together(record.licenseClass)),
            ("Before", together(record.previousCall)),
            ("Born", together(record.born)),
            ("Email", together(record.email)),
            ("Web", together(record.web)),
            ("QSL by", together(record.qslVia)),
            ("Paper cards", answer(record.mailQsl)),
            ("Uses LoTW", answer(record.lotw)),
            ("Uses eQSL", answer(record.eqsl)),
        ]
        return rows.filter { !$0.1.isEmpty }.map { (name: $0.0, value: $0.1) }
    }

    // MARK: Before

    @ViewBuilder
    private func earlier(_ station: LogbookModel.Station) -> some View {
        if !station.earlier.isEmpty {
            LogbookChrome.Heading(text: contact == nil ? "Contacts" : "Other contacts")
            SpotHubPage.Card {
                LazyVStack(spacing: 0) {
                    ForEach(station.earlier) { other in
                        if other.uid != station.earlier.first?.uid {
                            SpotHubPage.Line()
                        }
                        ContactRow(contact: other, showsCall: false) {
                            open(.logbookStation(call: call, contact: other.uid))
                        }
                    }
                }
            }
        }
    }

    @ViewBuilder
    private func changes(_ station: LogbookModel.Station) -> some View {
        if !station.changes.isEmpty {
            LogbookChrome.Heading(text: "Changes")
            SpotHubPage.Card {
                ForEach(Array(station.changes.prefix(Self.mostChanges).enumerated()), id: \.offset) { index, change in
                    if index > 0 {
                        SpotHubPage.Line()
                    }
                    ChangeRow(title: change.title.isEmpty ? Self.title(of: change) : change.title,
                              detail: Self.detail(of: change), madeAt: change.madeAt,
                              by: LogbookText.by(device: change.device, source: change.source),
                              isWaiting: change.isWaiting, isUndone: false,
                              refusal: model.undoRefusal?.group == change.group ? model.undoRefusal?.reason : nil,
                              // A note changed nothing, so there is nothing to undo.
                              undo: change.action == .edit && change.fields.isEmpty ? nil
                                  : { Task { await model.undo(change.group) } })
                }
            }
        }
    }

    private static func title(of change: LogChange) -> String {
        switch change.action {
        case .add: "Logged"
        case .edit: "Edited"
        case .delete: "Deleted"
        case .restore: "Restored"
        }
    }

    /// What an edit changed, each by the name the editor has for it.
    static func detail(of change: LogChange) -> String {
        guard change.action == .edit else {
            return ""
        }
        return ContactDraft.names.compactMap { field, name in
            change.fields[field].map { value in
                "\(name): \(value.before.isEmpty ? "blank" : value.before) \u{2192} \(value.after.isEmpty ? "blank" : value.after)"
            }
        }.joined(separator: "\n")
    }
}

/// The heading to a station, and the button that turns the beam to it.
private struct BeamCard: View {
    let model: LogbookModel
    @ObservedObject var rotor: RotorModel
    let path: LogPath?
    let hasHome: Bool

    var body: some View {
        SpotHubPage.Card {
            LogbookChrome.Side(spacing: 14) {
                compass
                VStack(alignment: .leading, spacing: 6) {
                    if let path {
                        Text("\(path.degrees)\u{00B0}")
                            .logbookFont(20, .bold)
                            .foregroundStyle(ChromeColours.textBright)
                            .accessibilityLabel("Heading \(path.degrees) degrees")
                            .accessibilityIdentifier("logbook.heading")
                        Text(path.distanceText)
                            .logbookFont(14)
                            .foregroundStyle(ChromeColours.textDim)
                    }
                    Button {
                        rotor.turnBeam(toBearing: path.map { Double($0.degrees) })
                    } label: {
                        Text("Turn beam")
                            .logbookFont(14, .semibold)
                            .padding(.horizontal, 12)
                            .frame(minHeight: 40)
                    }
                    .buttonStyle(WorkspaceButtonStyle(.raised))
                    .disabled(reason != nil)
                    .accessibilityHint(reason ?? "")
                    .accessibilityIdentifier("logbook.turnBeam")
                    if let words = reason ?? rotor.note {
                        LogbookChrome.Reason(text: words)
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .padding(12)
        }
    }

    private var reason: String? {
        if model.client.state == .offline, let reason = model.reason {
            return reason
        }
        if path == nil {
            return hasHome ? "No heading: neither the log nor QRZ says where this station is."
                : "No heading: the Core has no grid square for your station."
        }
        return rotor.turnReason
    }

    /// North up, with a line to the station.
    private var compass: some View {
        ZStack {
            Circle().fill(ChromeColours.inset)
            Circle().strokeBorder(WorkspacePalette.border, lineWidth: 1)
            Circle().inset(by: 28).strokeBorder(WorkspacePalette.borderSubtle, lineWidth: 1)
            ForEach(Array(["N", "E", "S", "W"].enumerated()), id: \.offset) { index, letter in
                let angle = Double(index) * .pi / 2
                Text(letter)
                    .font(.system(size: 11, weight: .semibold))
                    .foregroundStyle(ChromeColours.textFaint)
                    .offset(x: 43 * sin(angle), y: -43 * cos(angle))
            }
            if let path {
                Capsule()
                    .fill(RotorColours.target)
                    .frame(width: 3, height: 34)
                    .offset(y: -17)
                    .rotationEffect(.degrees(path.heading))
                Circle().fill(ChromeColours.textBright).frame(width: 6, height: 6)
            }
        }
        .frame(width: 108, height: 108)
        .accessibilityHidden(true)
    }
}
