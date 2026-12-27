// NereusSDR for iOS: the iPad's Logbook page: the list beside the station, awards drawn large, a map with its contact beside it, and an external keyboard
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import Observation
import SwiftUI
import UIKit

/// What the iPad's Logbook page has open. It lasts while the page is away.
@MainActor
@Observable
final class LogbookDesk {
    /// The file of the chosen contacts, for the share sheet.
    struct Shared: Identifiable {
        let id = UUID()
        let url: URL
    }

    /// What was picked in the list, and what the list was cut to then.
    private var picked: (page: ToolsTab.Page?, filter: String)?
    /// The pick moved by a key or by typing. The station waits until it rests, so QRZ is not asked about each one passed.
    private(set) var isMoving = false

    private(set) var isSelecting = false
    private(set) var ticked: Set<UUID> = []
    var shared: Shared?
    @ObservationIgnored private var sharing: URL?
    /// The spot being looked over, before anything is sent.
    var spot: SpotModel?
    /// Contacts deleted here are deleted from Wavelog too; the question says so.
    private(set) var deletesInWavelog = false
    /// Why the last delete or share did nothing.
    private(set) var problem: String?

    var award = LogAward.states {
        didSet {
            if award != oldValue {
                entry = nil
            }
        }
    }
    /// The state, zone or country whose contacts are shown under the award.
    var entry: String?

    /// The chosen dot of the map.
    var place: LogMapGeometry.Point? {
        didSet {
            if place != oldValue {
                placePage = nil
            }
        }
    }
    /// The contact beside the map when it is not the newest of the dot.
    var placePage: ToolsTab.Page?

    // MARK: The list

    static func page(_ contact: LogContact) -> ToolsTab.Page { .logbookStation(call: contact.call, contact: contact.uid) }
    static func page(_ mark: LogMapGeometry.Mark) -> ToolsTab.Page { .logbookStation(call: mark.call, contact: mark.uid) }

    /// What is beside the list: what was picked, else the callsign in the box, worked or not, else the first contact.
    func page(of logbook: LogbookModel) -> ToolsTab.Page? {
        if let picked, picked.filter == logbook.filterKey, let page = picked.page {
            return page
        }
        if let entered = logbook.entered {
            return .logbookStation(call: entered.call, contact: nil)
        }
        return logbook.rows.first.map(Self.page)
    }

    /// The contact beside the list, when it is of one contact.
    func contact(of logbook: LogbookModel) -> UUID? {
        if case .logbookStation(_, let uid)? = page(of: logbook) {
            return uid
        }
        return nil
    }

    func pick(_ page: ToolsTab.Page?, of logbook: LogbookModel) {
        picked = (page, logbook.filterKey)
        isMoving = false
    }

    /// The box was typed in: what is beside the list waits.
    func typed() { isMoving = true }

    /// To the next contact of the list, or the one before; nil at its ends.
    @discardableResult
    func move(_ by: Int, in logbook: LogbookModel) -> UUID? {
        let rows = logbook.rows, at = contact(of: logbook).flatMap { uid in rows.firstIndex { $0.uid == uid } }
        let next = at.map { $0 + by } ?? 0
        guard rows.indices.contains(next) else {
            return nil
        }
        pick(Self.page(rows[next]), of: logbook)
        isMoving = true
        if next >= rows.count - 10 {
            logbook.showMore()
        }
        return rows[next].uid
    }

    // MARK: Several at once

    func select() {
        isSelecting = true
        problem = nil
    }

    /// Asks the Core as the selecting starts, so the question has it by the time it is put.
    func learnOfWavelog(from client: LogbookClient) async {
        deletesInWavelog = client.hasWavelog
        if let known = await client.deletesInWavelog() {
            deletesInWavelog = known
        }
    }

    /// Under the question before contacts are deleted.
    static func deleteText(_ count: Int, wavelog: Bool) -> String {
        let one = count == 1
        return (one ? "It moves to Deleted here, on the Core and on every device. Undo brings it back."
            : "They move to Deleted here, on the Core and on every device. Undo brings them back.")
            + (wavelog ? one ? " It is deleted from Wavelog too." : " They are deleted from Wavelog too." : "")
    }

    func stopSelecting() {
        isSelecting = false
        ticked = []
        problem = nil
    }

    func tick(_ uid: UUID) {
        if ticked.remove(uid) == nil {
            ticked.insert(uid)
        }
    }

    func tickAll(of logbook: LogbookModel) async {
        let all = await logbook.everything()
        if isSelecting {
            ticked.formUnion(all)
        }
    }

    /// Moves the ticked contacts to Deleted, also those a search has since left out, with one Undo for all of them.
    func delete(in logbook: LogbookModel) async {
        problem = await logbook.delete(all: ticked)
        if problem == nil {
            stopSelecting()
            // What was beside the list may be gone.
            picked = nil
        }
    }

    /// Makes one file of the ticked contacts and opens the share sheet.
    func share(from logbook: LogbookModel, now: Date = Date()) async {
        problem = nil
        do {
            guard let copy = logbook.client.copy else {
                return
            }
            // One contact at a time, oldest first: only the file's text is held.
            var bytes = Self.head, count = 0
            for one in try await copy.revisions(of: ticked).reversed() {
                if let contact = try await copy.contact(one.uid) {
                    bytes += contact.record.bytes + Data("\n".utf8)
                    count += 1
                }
            }
            guard count > 0 else {
                return
            }
            // An ADIF file, which every logging program reads: each contact with everything the log has of it.
            let url = try LogActivations.file(LogActivations.File(name: "NereusSDR-logbook-\(LogActivations.day(now)).adi", bytes: bytes,
                                                                  contacts: count))
            (shared, sharing) = (Shared(url: url), url)
        } catch {
            problem = "The file could not be saved on this \(LogbookText.here)."
        }
    }

    private static let head = Data("NereusSDR logbook\n<ADIF_VER:5>3.1.4 <PROGRAMID:9>NereusSDR <EOH>\n".utf8)

    /// The share sheet closed: its file is not kept, as it can be made again.
    func removeShared() {
        LogActivations.remove([sharing].compactMap { $0 })
        sharing = nil
    }
}

/// A column of the iPad's list. Those that do not fit are left out, the last of ``byWorth`` first.
enum LogbookColumn: CaseIterable {
    /// The date alone stands for the time where that leaves room for the name.
    case date, time, call, frequency, band, mode, sent, received, name, country, confirmed

    static let byWorth: [LogbookColumn] = [.call, .time, .band, .mode, .confirmed, .name, .country, .frequency, .sent, .received]
    static let spacing: CGFloat = 8

    var title: String {
        switch self {
        case .date: "Date"
        case .time: "Date, time (UTC)"
        case .call: "Callsign"
        case .frequency: "MHz"
        case .band: "Band"
        case .mode: "Mode"
        case .sent: "Sent"
        case .received: "Rcvd"
        case .name: "Name"
        case .country: "Country"
        case .confirmed: "OK"
        }
    }

    /// How wide it is, or the least it may be when ``isWide``.
    var width: CGFloat {
        switch self {
        case .date: 86
        case .time: 130
        case .call: 98
        case .frequency: 66
        case .band: 48
        case .mode: 54
        case .sent, .received: 42
        case .name: 76
        // "United States" after its flag.
        case .country: 112
        case .confirmed: 28
        }
    }

    /// It takes what the others leave.
    var isWide: Bool { self == .name || self == .country }

    /// What its heading puts the list in order by.
    var sort: LogSort.Column {
        switch self {
        case .date, .time: .time
        case .call: .call
        case .frequency: .frequency
        case .band: .band
        case .mode: .mode
        case .country: .country
        case .confirmed: .confirmed
        case .sent: .sent
        case .received: .received
        case .name: .name
        }
    }

    /// The order after a press of the heading: turned round when it is already by this column.
    func next(after now: LogSort) -> LogSort {
        LogSort(column: sort, descending: now.column == sort ? !now.descending : [.date, .time, .frequency, .confirmed].contains(self))
    }

    /// The columns of a list so wide, in the order they stand.
    static func fitting(_ width: CGFloat, scale: CGFloat) -> [LogbookColumn] {
        let whole = fitting(byWorth, width, scale), short = fitting(byWorth.map { $0 == .time ? .date : $0 }, width, scale)
        return whole.contains(.name) || !short.contains(.name) ? whole : short
    }

    private static func fitting(_ byWorth: [LogbookColumn], _ width: CGFloat, _ scale: CGFloat) -> [LogbookColumn] {
        var left = width + spacing, out: Set<LogbookColumn> = []
        for column in byWorth {
            let takes = column.width * scale + spacing
            guard takes <= left || column == .call else {
                break
            }
            out.insert(column)
            left -= takes
        }
        if !out.contains(.received) {
            // One report without the other says little.
            out.remove(.sent)
        }
        return allCases.filter(out.contains)
    }
}

/// Tools > Logbook on an iPad (design section 9.3).
struct LogbookSplit<Notices: View>: View {
    @Bindable var model: LogbookModel
    @Bindable var study: LogStudyModel
    let rotor: RotorModel
    let layout: IPadLayout
    let open: (ToolsTab.Page) -> Void
    var logContact: (() -> Void)?
    var logAgain: ((String) -> Void)?
    /// What the entry form beside an activation needs.
    var form: LogPanelConfig?
    @ViewBuilder let notices: () -> Notices

    @FocusState private var typing: Bool
    @State private var isAskingToDelete = false
    /// What is drawn beside the list, a moment behind while the pick moves.
    @State private var beside: ToolsTab.Page?
    @State private var cover = LogbookCover()
    @Environment(\.bandOnScreen) private var tabShown

    private var desk: LogbookDesk { study.desk }
    private var sideways: Bool { layout == .column }

    var body: some View {
        GeometryReader { area in
            VStack(spacing: 0) {
                VStack(alignment: .leading, spacing: 8) {
                    top
                    if study.segment == .contacts {
                        cut
                        StateLine(model: model)
                    } else if study.segment == .map {
                        BandChoice(chosen: $study.mapBand, identifier: "logMap.band")
                    }
                    notices()
                    if let problem = desk.problem {
                        LogbookChrome.Notice(title: nil, text: problem, identifier: "logbook.select.problem")
                    }
                }
                .padding(.horizontal, 12)
                .padding(.vertical, 10)
                line
                page(area.size.width)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }
        .background { keys }
        .background {
            LogbookListKeys(cover: cover, isOn: tabShown && study.segment == .contacts && !typing, move: { by in act { move(by) } },
                            enter: { act(enter) })
        }
        .onChange(of: model.search) { desk.typed() }
        .sheet(item: Bindable(desk).shared, onDismiss: desk.removeShared) { shared in
            ShareSheet(urls: [shared.url]).presentationDetents([.medium, .large])
        }
        .background {
            // On a view of its own: one view holds one sheet.
            Color.clear.sheet(item: Bindable(desk).spot) { SpotSheet(model: $0, spots: study.spots) }
        }
    }

    private var line: some View { Rectangle().fill(ChromeColours.barBorder).frame(height: 1) }
    private var upright: some View { Rectangle().fill(ChromeColours.barBorder).frame(width: 1) }

    @ViewBuilder
    private func page(_ width: CGFloat) -> some View {
        switch study.segment {
        case .contacts:
            let pane = Self.paneWidth(width)
            HStack(spacing: 0) {
                VStack(spacing: 0) {
                    list(width - pane - 1)
                    line
                    foot
                }
                upright
                station(beside)
                    .frame(width: pane)
            }
            .task(id: desk.page(of: model)) {
                let next = desk.page(of: model)
                if desk.isMoving {
                    try? await Task.sleep(for: .milliseconds(typing ? 700 : 300))
                }
                if !Task.isCancelled {
                    beside = next
                }
            }
        case .activate: activate(width)
        case .awards:
            AwardsSplit(study: study, listWidth: sideways ? min(340, width * 0.3) : min(292, width * 0.36))
        case .map:
            HStack(spacing: 0) {
                LogMapPage(study: study, open: { desk.placePage = $0 }, beside: Bindable(desk).place)
                if let contacts = study.places.all.first(where: { $0.point == desk.place })?.contacts, let newest = contacts.first {
                    upright
                    mapStation(contacts, desk.placePage ?? LogbookDesk.page(newest))
                        .frame(width: Self.paneWidth(width))
                }
            }
        }
    }

    /// How much of the page the station takes.
    static func paneWidth(_ width: CGFloat) -> CGFloat { width >= 1300 ? 420 : max(280, min(384, (width * 0.42).rounded())) }

    // MARK: The top

    private var top: some View {
        HStack(spacing: 8) {
            LogbookPage.Choice(study: study)
                .frame(minWidth: 290, maxWidth: 360)
            if study.segment == .contacts {
                searchBox
                    .frame(minWidth: 130)
                if typing || !model.search.isEmpty {
                    small("Clear", id: "logbook.search.cancel") {
                        model.search = ""
                        typing = false
                    }
                }
                if let logContact {
                    small("+ Log", look: .litGreen, enabled: model.client.copy != nil, id: "logbook.logContact", logContact)
                        .accessibilityLabel("Log a contact")
                }
            } else {
                Spacer(minLength: 0)
            }
        }
    }

    private func small(_ title: String, look: WorkspaceLook = .raised, enabled: Bool = true, id: String,
                       _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(verbatim: title)
                .logbookFont(14, .semibold)
                .lineLimit(1)
                .padding(.horizontal, 12)
                .frame(minHeight: 44)
        }
        .buttonStyle(WorkspaceButtonStyle(look))
        .disabled(!enabled)
        .fixedSize(horizontal: true, vertical: false)
        .accessibilityIdentifier(id)
    }

    private var searchBox: some View {
        HStack(spacing: 6) {
            Image(systemName: "magnifyingglass")
                .logbookFont(14)
                .foregroundStyle(ChromeColours.textFaint)
                .accessibilityHidden(true)
            TextField(ContactsList.prompt, text: $model.search)
                .logbookFont(16)
                .foregroundStyle(ChromeColours.text)
                .textInputAutocapitalization(.characters)
                .autocorrectionDisabled()
                .submitLabel(.search)
                .focused($typing)
                .onKeyPress(keys: [.upArrow, .downArrow], phases: [.down, .repeat]) { press in
                    move(press.key == .upArrow ? -1 : 1)
                    return .handled
                }
                .onKeyPress(.escape) {
                    escape()
                    return .handled
                }
                .accessibilityLabel("Look up or search")
                .accessibilityIdentifier("logbook.search")
        }
        .padding(.horizontal, 12)
        .frame(minHeight: 44)
        .workspaceInset()
    }

    /// What the list is cut to, and choosing several.
    private var cut: some View {
        HStack(spacing: 8) {
            BandChoice(chosen: $model.band)
            chip("Not confirmed", on: model.unconfirmed, id: "logbook.unconfirmed") { model.unconfirmed.toggle() }
            chip(desk.isSelecting ? "Done" : "Select", on: desk.isSelecting, id: "logbook.select") {
                if desk.isSelecting {
                    desk.stopSelecting()
                } else {
                    desk.select()
                    Task { await desk.learnOfWavelog(from: model.client) }
                }
            }
        }
    }

    private func chip(_ title: String, on: Bool, id: String, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title)
                .logbookFont(14, .semibold)
                .lineLimit(1)
                .padding(.horizontal, 11)
                .frame(minHeight: 36)
        }
        .buttonStyle(WorkspaceButtonStyle(on ? .glass : .raised))
        .fixedSize(horizontal: true, vertical: false)
        .accessibilityAddTraits(on ? .isSelected : [])
        .accessibilityIdentifier(id)
    }

    // MARK: The list

    private func list(_ width: CGFloat) -> some View {
        LogbookTable(model: model, desk: desk, width: width) { contact in
            typing = false
            if desk.isSelecting {
                desk.tick(contact.uid)
            }
            desk.pick(LogbookDesk.page(contact), of: model)
        }
    }

    private var foot: some View {
        HStack(spacing: 8) {
            if desk.isSelecting {
                Text(desk.ticked.isEmpty ? "Tap the contacts to select." : "\(desk.ticked.count) selected")
                    .logbookFont(14, .bold)
                    .foregroundStyle(ChromeColours.textBright)
                    .minimumScaleFactor(0.7)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .accessibilityIdentifier("logbook.select.count")
                chip("Select all \(model.total.formatted(.number.locale(Locale(identifier: "en_US"))))", on: false,
                     id: "logbook.select.all") { Task { await desk.tickAll(of: model) } }
                    .disabled(model.total == 0)
                chip("Share", on: false, id: "logbook.select.share") { Task { await desk.share(from: model) } }
                    .disabled(desk.ticked.isEmpty)
                Button { isAskingToDelete = true } label: {
                    Text("Delete")
                        .logbookFont(14, .semibold)
                        .padding(.horizontal, 11)
                        .frame(minHeight: 36)
                }
                .buttonStyle(WorkspaceButtonStyle(.danger))
                .disabled(desk.ticked.isEmpty)
                .fixedSize(horizontal: true, vertical: false)
                .accessibilityIdentifier("logbook.select.delete")
                .confirmationDialog("Delete \(LogbookText.contacts(desk.ticked.count))?", isPresented: $isAskingToDelete,
                                    titleVisibility: .visible) {
                    Button("Delete \(LogbookText.contacts(desk.ticked.count))", role: .destructive) {
                        Task { await desk.delete(in: model) }
                    }
                } message: {
                    Text(LogbookDesk.deleteText(desk.ticked.count, wavelog: desk.deletesInWavelog))
                }
            } else {
                Text(ContactsList.countText(model))
                    .logbookFont(13)
                    .foregroundStyle(ChromeColours.textDim)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .accessibilityIdentifier("logbook.count")
                chip("Changes", on: false, id: "logbook.changes") { open(.logbookChanges) }
                    .accessibilityHint("The list of changes, each with its Undo")
            }
        }
        .padding(.horizontal, 12)
        .frame(minHeight: 50)
    }

    // MARK: The station

    @ViewBuilder
    private func station(_ page: ToolsTab.Page?) -> some View {
        if case .logbookStation(let call, let contact)? = page {
            details(call, contact, show: { desk.pick($0, of: model) }) { desk.pick(nil, of: model) }
                .id(page)
        } else {
            Text(model.client.copy == nil ? "There is no log on this \(LogbookText.here)." : "Pick a contact.")
                .logbookFont(14)
                .foregroundStyle(ChromeColours.textDim)
                .padding(24)
                .frame(maxHeight: .infinity, alignment: .top)
                .padding(.top, 50)
        }
    }

    /// The station of a dot, and the way to the other contacts of the same place.
    @ViewBuilder
    private func mapStation(_ contacts: [LogMapGeometry.Mark], _ page: ToolsTab.Page) -> some View {
        if case .logbookStation(let call, let uid) = page {
            VStack(spacing: 0) {
                if contacts.count > 1 {
                    let at = contacts.firstIndex { $0.uid == uid }
                    HStack(spacing: 8) {
                        Text(at.map { "\($0 + 1) of \(LogbookText.contacts(contacts.count)) here" }
                            ?? "\(LogbookText.contacts(contacts.count)) here")
                            .logbookFont(14, .semibold)
                            .foregroundStyle(ChromeColours.textBright)
                            .frame(maxWidth: .infinity, alignment: .leading)
                            .accessibilityIdentifier("logMap.here")
                        step("chevron.left", "Newer contact here", contacts, (at ?? 1) - 1, id: "logMap.newer")
                        step("chevron.right", "Older contact here", contacts, (at ?? -1) + 1, id: "logMap.older")
                    }
                    .padding([.horizontal, .top], 12)
                }
                details(call, uid, show: { desk.placePage = $0 }) { desk.place = nil }
                    .id(page)
            }
        }
    }

    private func step(_ image: String, _ name: String, _ contacts: [LogMapGeometry.Mark], _ to: Int, id: String) -> some View {
        Button { desk.placePage = LogbookDesk.page(contacts[to]) } label: {
            Image(systemName: image)
                .font(.system(size: 15, weight: .semibold))
                .frame(width: 44, height: 36)
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .disabled(!contacts.indices.contains(to))
        .accessibilityLabel(name)
        .accessibilityIdentifier(id)
    }

    private func details(_ call: String, _ contact: UUID?, show: @escaping (ToolsTab.Page) -> Void,
                         close: @escaping () -> Void) -> some View {
        VStack(spacing: 0) {
            StationSpotRow(study: study, identifier: "logbook.spot") {
                Task {
                    var found: LogContact?
                    if let contact {
                        found = try? await model.client.copy?.contact(contact)
                    }
                    desk.spot = study.spot(call, found)
                }
            } buttons: {
                if let contact {
                    LogbookScreen.EditWide(model: model, contact: contact)
                }
                LogbookChrome.Wide(title: contact == nil ? "Log a contact" : "Log again", busy: logAgain == nil || model.client.copy == nil,
                                   identifier: "logbook.logAgain") { logAgain?(call) }
            }
            .padding([.horizontal, .top], 12)
            StationPage(call: call, contact: contact, model: model, rotor: rotor, open: show, close: close)
        }
    }

    // MARK: Activate

    /// While an activation runs, the entry form is open beside its count and its contacts.
    @ViewBuilder
    private func activate(_ width: CGFloat) -> some View {
        let model = study.activations, latest = model.latest(model.program)
        if let latest, latest.end == nil {
            let contacts = model.shown[model.program].flatMap { $0.activation.id == latest.id ? $0.contacts : nil } ?? []
            HStack(spacing: 0) {
                if let form {
                    ScrollView {
                        ActivationForm(form: form, open: study.show,
                                       takesTyping: { model.takeBegun() && tabShown && !cover.isCovered })
                            .padding(12)
                    }
                    .scrollDismissesKeyboard(.interactively)
                    .logbookSharpTop()
                    .frame(width: Self.formWidth(width, sideways: sideways))
                    upright
                }
                ScrollView {
                    VStack(alignment: .leading, spacing: 12) {
                        ActivatePage(study: study, open: study.show, logContact: form == nil ? logContact : nil, listsContacts: false)
                        HStack(spacing: 8) {
                            LogbookChrome.Heading(text: "In this activation")
                            Text(verbatim: LogbookText.contacts(contacts.count))
                                .logbookFont(13)
                                .foregroundStyle(ChromeColours.textDim)
                                .fixedSize()
                        }
                        .accessibilityElement(children: .combine)
                        .accessibilityIdentifier("activate.contacts")
                        if contacts.isEmpty {
                            Text("Contacts show here as you log them.")
                                .logbookFont(14)
                                .foregroundStyle(ChromeColours.textDim)
                                .frame(maxWidth: .infinity)
                                .padding(.vertical, 60)
                        } else {
                            ContactCard(contacts: contacts) { study.show(LogbookDesk.page($0)) }
                        }
                    }
                    .padding(12)
                }
                .logbookSharpTop()
            }
        } else {
            ScrollView {
                ActivatePage(study: study, open: study.show, logContact: logContact)
                    .frame(maxWidth: 640)
                    .padding(.vertical, 24)
                    .padding(.horizontal, 12)
                    .frame(maxWidth: .infinity)
            }
            .scrollDismissesKeyboard(.interactively)
            .logbookSharpTop()
        }
    }

    /// How much of the page the entry form takes beside an activation.
    static func formWidth(_ width: CGFloat, sideways: Bool) -> CGFloat { min(sideways ? 480 : 410, (width / 2).rounded()) }

    // MARK: The keyboard

    /// Command-F searches, the arrows go through the list, Return opens the
    /// contact to edit it, or ticks it, and Escape goes one step back. They
    /// are there while this tab is, do nothing under a sheet, and touch the
    /// log's pages only.
    @ViewBuilder
    private var keys: some View {
        if tabShown {
            LogbookKey("Search the log", "f", .command) {
                act {
                    study.segment = .contacts
                    // The box is there only once Contacts is.
                    Task { typing = true }
                }
            }
            // Activate has nowhere to go back to, and Escape clears its form.
            if !typing, study.segment != .activate {
                LogbookKey("Back", .escape) { act(escape) }
            }
        }
    }

    private func act(_ action: () -> Void) {
        if !cover.isCovered {
            action()
        }
    }

    private func move(_ by: Int) { desk.move(by, in: model) }

    private func enter() {
        guard let uid = desk.contact(of: model), let contact = model.rows.first(where: { $0.uid == uid }) else {
            return
        }
        if desk.isSelecting {
            desk.tick(uid)
        } else if beside == desk.page(of: model) {
            model.editing = contact
        }
    }

    private func escape() {
        switch study.segment {
        case .contacts:
            if typing {
                if model.search.isEmpty {
                    typing = false
                }
                model.search = ""
            } else if desk.isSelecting {
                desk.stopSelecting()
            } else {
                model.search = ""
                model.state = nil
            }
        case .activate: break
        case .awards: desk.entry = nil
        case .map: desk.place = nil
        }
    }
}

/// The entry form beside a running activation, with the last contacts with
/// the station that is typed. It is the same contact the panel and the sheet
/// have. The radio's PTT stays on the Panadapter.
private struct ActivationForm: View {
    let form: LogPanelConfig
    let open: (ToolsTab.Page) -> Void
    /// The activation started just now, on this page, with nothing over it.
    let takesTyping: () -> Bool
    @State private var asks = EntrySheet.Asks()
    @Environment(\.logOpensKeyboard) private var opensKeyboard

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            EntrySheet(model: form.model, transmit: form.transmit, slices: form.slices, settings: form.settings, linkUp: form.linkUp,
                       opensKeyboard: opensKeyboard, place: .panel, asks: asks, holdsScreen: false, study: form.study)
                .padding(12)
                .workspacePanel()
                .accessibilityElement(children: .contain)
                .accessibilityIdentifier("activate.form")
            let earlier = Array((form.model.station?.earlier ?? []).filter { $0.deletedAt == nil }.prefix(3))
            if form.model.typedCall != nil, !earlier.isEmpty {
                LogbookChrome.Heading(text: "Worked before")
                ContactCard(contacts: earlier) { open(LogbookDesk.page($0)) }
            }
        }
        .task {
            if takesTyping(), opensKeyboard {
                asks.callsign += 1
            }
        }
    }
}

/// A key of the Logbook's page: a button nobody sees, named where iPadOS lists the keys.
struct LogbookKey: View {
    let name: String
    let key: KeyEquivalent
    let modifiers: EventModifiers
    let action: () -> Void

    init(_ name: String, _ key: KeyEquivalent, _ modifiers: EventModifiers = [], action: @escaping () -> Void) {
        self.name = name
        self.key = key
        self.modifiers = modifiers
        self.action = action
    }

    var body: some View {
        Button(name, action: action)
            .keyboardShortcut(key, modifiers: modifiers)
            .opacity(0)
            .accessibilityHidden(true)
    }
}

/// Whether a sheet or a question lies over the page, whose keys are then not the page's.
@MainActor
final class LogbookCover {
    fileprivate weak var view: UIView?

    var isCovered: Bool {
        var next = view?.next
        while let responder = next {
            if let controller = responder as? UIViewController {
                return controller.presentedViewController != nil
            }
            next = responder.next
        }
        return false
    }
}

/// The arrows and Return for the list. A SwiftUI shortcut never sees Return
/// here (seen on iPadOS 27.2), so a view that has the keys while no field
/// has the typing takes them itself.
private struct LogbookListKeys: UIViewRepresentable {
    let cover: LogbookCover
    let isOn: Bool
    let move: (Int) -> Void
    let enter: () -> Void

    func makeUIView(context: Context) -> Keys {
        let view = Keys()
        view.isAccessibilityElement = false
        cover.view = view
        return view
    }

    func updateUIView(_ view: Keys, context: Context) {
        cover.view = view
        view.move = move
        view.enter = enter
        view.isOn = isOn
    }

    final class Keys: UIView {
        var move: (Int) -> Void = { _ in }
        var enter: () -> Void = {}
        var isOn = false {
            didSet {
                if isOn {
                    Task { listen() }
                } else if isFirstResponder {
                    resignFirstResponder()
                }
            }
        }

        override var canBecomeFirstResponder: Bool { isOn }

        override func didMoveToWindow() {
            super.didMoveToWindow()
            Task { listen() }
        }

        /// Never takes the typing from a field, here or in a sheet.
        private func listen() {
            guard isOn, !isFirstResponder, let window, window.isKeyWindow, !Self.hasField(window) else {
                return
            }
            becomeFirstResponder()
        }

        private static func hasField(_ view: UIView) -> Bool {
            (view.isFirstResponder && view is any UITextInput) || view.subviews.contains(where: hasField)
        }

        override var keyCommands: [UIKeyCommand]? {
            [(UIKeyCommand.inputUpArrow, "Contact above", #selector(above)),
             (UIKeyCommand.inputDownArrow, "Contact below", #selector(below))].map { input, title, action in
                let command = UIKeyCommand(title: title, action: action, input: input)
                command.wantsPriorityOverSystemBehavior = true
                return command
            }
        }

        @objc private func above() { move(-1) }
        @objc private func below() { move(1) }

        override func pressesBegan(_ presses: Set<UIPress>, with event: UIPressesEvent?) {
            if presses.contains(where: { $0.key?.keyCode == .keyboardReturnOrEnter && $0.key?.modifierFlags.isEmpty == true }) {
                enter()
            } else {
                super.pressesBegan(presses, with: event)
            }
        }
    }
}

/// The list: a heading over each column, which puts the list in its order.
private struct LogbookTable: View {
    let model: LogbookModel
    let desk: LogbookDesk
    let width: CGFloat
    let tap: (LogContact) -> Void
    /// A point of the design at this text size.
    @ScaledMetric(relativeTo: .body) private var scale: CGFloat = 1

    private static let edge: CGFloat = 12
    private static let tickWidth: CGFloat = 24

    var body: some View {
        let ticks = desk.isSelecting ? Self.tickWidth + LogbookColumn.spacing : 0
        let columns = LogbookColumn.fitting(width - 2 * Self.edge - ticks, scale: scale)
        VStack(spacing: 0) {
            heading(columns)
            Rectangle().fill(ChromeColours.barBorder).frame(height: 1)
            if model.rows.isEmpty {
                Text(ContactsList.empty(model).map { model.entered == nil ? $0 : "\($0) The callsign is on the right." } ?? "")
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.textDim)
                    .padding(30)
                    .frame(maxHeight: .infinity, alignment: .top)
                    .accessibilityIdentifier("logbook.empty")
            } else {
                rows(columns)
            }
        }
        .frame(width: max(0, width))
    }

    private func heading(_ columns: [LogbookColumn]) -> some View {
        HStack(spacing: LogbookColumn.spacing) {
            if desk.isSelecting {
                Color.clear.frame(width: Self.tickWidth, height: 1)
            }
            ForEach(columns, id: \.self) { column in
                let chosen = column.sort == model.sort.column
                Button {
                    model.sort = column.next(after: model.sort)
                } label: {
                    HStack(spacing: 2) {
                        Text(column.title)
                        if chosen {
                            Image(systemName: model.sort.descending ? "arrowtriangle.down.fill" : "arrowtriangle.up.fill")
                                .font(.system(size: 7))
                        }
                    }
                    .logbookFont(12, .semibold)
                    .lineLimit(1)
                    .minimumScaleFactor(0.7)
                    .foregroundStyle(chosen ? WorkspacePalette.tabChosen : ChromeColours.textDim)
                    .modifier(Cell(column: column, scale: scale))
                    .frame(minHeight: 36)
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityLabel(column == .confirmed ? "Confirmed" : column.title)
                .accessibilityValue(chosen ? (model.sort.descending ? "Last first" : "First first") : "")
                .accessibilityHint(chosen ? "Turns the order round" : "Puts the list in this order")
                .accessibilityIdentifier("logbook.sort.\(column)")
            }
        }
        .padding(.horizontal, Self.edge)
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    private func rows(_ columns: [LogbookColumn]) -> some View {
        let shown = desk.contact(of: model)
        return ScrollViewReader { reader in
            ScrollView {
                LazyVStack(spacing: 0) {
                    ForEach(model.rows) { contact in
                        row(contact, columns, isShown: contact.uid == shown)
                            .id(contact.uid)
                            .onAppear {
                                if contact.uid == model.rows.last?.uid {
                                    model.showMore()
                                }
                            }
                    }
                }
            }
            .scrollDismissesKeyboard(.immediately)
            .logbookSharpTop()
            .onChange(of: shown) { _, uid in
                if desk.isMoving, let uid {
                    reader.scrollTo(uid)
                }
            }
            .onChange(of: model.sort) {
                if let first = model.rows.first?.uid {
                    reader.scrollTo(first, anchor: .top)
                }
            }
        }
    }

    private func row(_ contact: LogContact, _ columns: [LogbookColumn], isShown: Bool) -> some View {
        let isTicked = desk.ticked.contains(contact.uid), lit = desk.isSelecting ? isTicked : isShown
        return Button { tap(contact) } label: {
            HStack(spacing: LogbookColumn.spacing) {
                if desk.isSelecting {
                    Image(systemName: isTicked ? "checkmark.circle.fill" : "circle")
                        .font(.system(size: 20))
                        .foregroundStyle(isTicked ? WorkspacePalette.tabChosen : ChromeColours.textFaint)
                        .frame(width: Self.tickWidth)
                }
                ForEach(columns, id: \.self) { column in
                    cell(column, contact)
                        .lineLimit(1)
                        .modifier(Cell(column: column, scale: scale))
                }
            }
            .padding(.horizontal, Self.edge)
            .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
            .background(lit ? WorkspacePalette.glassSelBot : .clear)
            .overlay {
                // While several are chosen, the one beside the list and under the keys has a rim.
                if desk.isSelecting, isShown {
                    Rectangle().strokeBorder(WorkspacePalette.glassSelBorder, lineWidth: 1)
                }
            }
            .overlay(alignment: .bottom) { Rectangle().fill(ChromeColours.barBorder).frame(height: 1) }
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel(ContactRow(contact: contact) {}.spoken)
        .accessibilityAddTraits(lit ? .isSelected : [])
        .accessibilityIdentifier("logbook.contact.\(contact.call)")
    }

    @ViewBuilder
    private func cell(_ column: LogbookColumn, _ contact: LogContact) -> some View {
        switch column {
        case .date: words(LogbookText.day(contact)).monospacedDigit().minimumScaleFactor(0.8)
        case .time:
            words(LogbookText.when(contact.madeAt)).monospacedDigit()
        case .call:
            Text(verbatim: contact.call)
                .logbookFont(14, .bold, .monospaced)
                .foregroundStyle(ConnectChrome.codeText)
                .minimumScaleFactor(0.7)
        case .frequency:
            words(LogText.hertz(of: contact.record).map(LogbookText.megahertz) ?? "").monospacedDigit()
                .minimumScaleFactor(0.7)
        case .band:
            if contact.band.isEmpty {
                Text(verbatim: "")
            } else {
                LogbookChrome.BandPill(band: contact.band)
            }
        case .mode: words(LogbookText.mode(contact)).minimumScaleFactor(0.7)
        case .sent: words(contact.record["RST_SENT"])
        case .received: words(contact.record["RST_RCVD"])
        case .name: words(contact.name)
        case .country:
            FlaggedText(text: contact.place.country, country: contact.place.prefix)
                .logbookFont(14)
                .foregroundStyle(ChromeColours.text)
        case .confirmed:
            if contact.needsYou {
                Image(systemName: "questionmark.circle.fill").foregroundStyle(WorkspacePalette.amberText)
            } else if contact.isWaiting {
                Image(systemName: "clock").foregroundStyle(WorkspacePalette.amberText)
            } else if contact.isConfirmed {
                Image(systemName: "checkmark").foregroundStyle(WorkspacePalette.liveGreen)
            } else {
                Text(verbatim: "")
            }
        }
    }

    private func words(_ text: String) -> some View {
        Text(verbatim: text)
            .logbookFont(14)
            .foregroundStyle(ChromeColours.text)
    }

    /// A column's width, the same in its heading and in every row.
    private struct Cell: ViewModifier {
        let column: LogbookColumn
        let scale: CGFloat

        func body(content: Content) -> some View {
            if column.isWide {
                // The country takes what it needs first, and the name the rest.
                content.frame(minWidth: column.width * scale, maxWidth: column == .country ? 160 * scale : .infinity, alignment: .leading)
                    .layoutPriority(column == .country ? 1 : 0)
            } else {
                content.frame(width: column.width * scale, alignment: .leading)
            }
        }
    }
}
