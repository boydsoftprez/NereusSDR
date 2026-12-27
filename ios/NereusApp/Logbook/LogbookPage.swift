// NereusSDR for iOS: Tools > Logbook: its pages, and the parts they are drawn with
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import SwiftUI

/// Tools > Logbook (spec section 9.1).
struct LogbookPage: View {
    enum Segment: Int64, CaseIterable {
        case contacts, activate, awards, map

        var title: String {
            switch self {
            case .contacts: "Contacts"
            case .activate: "Activate"
            case .awards: "Awards"
            case .map: "Map"
            }
        }
    }

    let model: LogbookModel
    let study: LogStudyModel
    let open: (ToolsTab.Page) -> Void
    /// Opens the entry sheet.
    var logContact: (() -> Void)?
    /// Opens it with a callsign in it.
    var logAgain: ((String) -> Void)?
    /// What the entry form beside an activation needs, on an iPad.
    var form: LogPanelConfig?
    /// For the station beside the list on an iPad.
    var rotor: RotorModel?
    @State private var asked: LogQuestion?
    @Environment(\.iPadLayout) private var layout
    @Environment(\.dynamicTypeSize) private var type
    // Kept by the app, so that the page is still there when a contact opened from it closes.
    private var segment: Segment { study.segment }

    /// The iPad's page has things side by side. A narrow window has no room
    /// for that, nor have the accessibility text sizes: they take the phone's.
    private var isSplit: Bool { layout.isIPad && !type.isAccessibilitySize && rotor != nil }

    var body: some View {
        Group {
            if isSplit, let rotor {
                LogbookSplit(model: model, study: study, rotor: rotor, layout: layout, open: open, logContact: logContact,
                             logAgain: logAgain, form: form) { notices }
            } else if segment == .map {
                // Fills the page and does not scroll: a drag moves the map.
                VStack(alignment: .leading, spacing: 10) {
                    Choice(study: study)
                    LogMapPage(study: study, open: open)
                }
                .padding(12)
            } else {
                pages
            }
        }
        .task(id: model.listKey) { await model.refresh() }
        .onChange(of: isSplit, initial: true) { _, split in
            if !split {
                // The phone's page has no way to turn these off again.
                study.leaveSplit()
            }
        }
        // Opened only by a press on the line that asks.
        .sheet(item: $asked) { question in
            QuestionPage(model: model, question: question)
        }
    }

    /// Contacts, Activate, Awards or Map.
    struct Choice: View {
        let study: LogStudyModel

        var body: some View {
            ToolPageParts.Choices(options: Segment.allCases.map { (id: $0.rawValue, label: $0.title) },
                                  selected: study.segment.rawValue, enabled: true, identifier: "logbook.segment") {
                study.segment = Segment(rawValue: $0) ?? .contacts
            }
        }
    }

    private var pages: some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 10) {
                notices
                Choice(study: study)
                if segment == .contacts, let logContact {
                    LogbookChrome.Wide(title: "Log a contact", look: .litGreen,
                                       reason: model.client.copy == nil ? "There is no log on this \(LogbookText.here)." : nil,
                                       identifier: "logbook.logContact", action: logContact)
                }
                switch segment {
                case .contacts, .map: ContactsList(model: model, open: open)
                case .activate: ActivatePage(study: study, open: open, logContact: logContact)
                case .awards:
                    AwardsPage(study: study) { words, state in
                        model.band = nil
                        model.search = words
                        model.state = state
                        study.segment = .contacts
                    }
                }
            }
            .padding(12)
        }
        .scrollDismissesKeyboard(.interactively)
        .logbookSharpTop()
    }

    @ViewBuilder
    private var notices: some View {
        if let text = model.coreProblemText {
            LogbookChrome.Notice(title: LogbookModel.coreProblemTitle, text: text, identifier: "logbook.coreProblem")
        } else if let problem = model.client.problem {
            LogbookChrome.Notice(title: "The logbook on this \(LogbookText.here) cannot be opened.", text: problem,
                                 button: model.client.isDamaged ? "Copy the log again" : "Try again",
                                 reason: model.client.isDamaged ? model.reason : nil, identifier: "logbook.problem") {
                // Only a damaged copy is put aside for a new one.
                Task {
                    if model.client.isDamaged {
                        try? await model.client.copyAgain()
                    } else {
                        await model.client.openAgain()
                    }
                }
            }
        } else if model.client.copy == nil {
            LogbookChrome.Notice(title: nil, text: "Connect to a Core to see its logbook.", identifier: "logbook.noCore")
        }
        if let first = model.openQuestions.first {
            let words = LogbookText.question(first)
            let more = model.openQuestions.count - 1
            LogbookChrome.Notice(title: words.title, text: words.ask + (more > 0 ? " And \(more) more." : ""), button: "Look",
                                 identifier: "logbook.question") { asked = first }
        }
        if let title = model.onlyHereTitle {
            LogbookChrome.Notice(title: title, text: [model.onlyHereText, model.onlyHereProblem].compactMap { $0 }.joined(separator: " "),
                                 button: "Add to the log", second: "Leave out", identifier: "logbook.onlyHere",
                                 action: { Task { await model.addOnlyHere() } }, onSecond: { Task { await model.leaveOnlyHere() } })
        }
        if let reason = model.reason, model.client.waiting > 0 || model.client.state == .needsCoreUpdate {
            LogbookChrome.Notice(title: reason, text: waitingText, identifier: "logbook.waiting")
        }
        ForEach(Array(model.notices.enumerated()), id: \.offset) { index, text in
            LogbookChrome.Notice(title: nil, text: text, button: index == model.notices.count - 1 ? "OK" : nil,
                                 identifier: "logbook.notice") { model.dismissNotices() }
        }
        if let done = model.done {
            LogbookChrome.Notice(title: done.text, text: model.undoRefusal?.reason, button: "Undo", second: "OK",
                                 identifier: "logbook.done",
                                 action: { Task { await model.undo(done.group) } },
                                 onSecond: { model.dismissDone() })
        }
    }

    private var waitingText: String {
        let count = model.client.waiting
        guard count > 0 else {
            return "Contacts you log are saved on this \(LogbookText.here)."
        }
        let changes = count == 1 ? "Changes to 1 contact are" : "Changes to \(count) contacts are"
        return model.client.state == .needsCoreUpdate
            ? "\(changes) saved on this \(LogbookText.here) and wait for the Core's update."
            : "\(changes) saved on this \(LogbookText.here). They go to the Core when it can be reached."
    }
}

/// The page of the Logbook that is open over the Tools tab.
struct LogbookScreen: View {
    let model: LogbookModel
    let study: LogStudyModel
    let rotor: RotorModel
    let page: ToolsTab.Page
    let open: (ToolsTab.Page) -> Void
    var logContact: (() -> Void)?
    var logAgain: ((String) -> Void)?
    var form: LogPanelConfig?
    let close: () -> Void
    @Environment(\.iPadLayout) private var layout
    @Environment(\.dynamicTypeSize) private var type

    var body: some View {
        pages
            .overlay(alignment: .bottom) {
                // The entry sheet has closed over this page. The form beside an activation has the message itself.
                if let entry = form?.model, let message = entry.message, !hasForm {
                    LogMessageBar(model: entry, message: message)
                        .frame(maxWidth: LogMessagePlace.widths[0])
                        .shadow(color: .black.opacity(0.5), radius: 8, y: 4)
                        .padding(12)
                }
            }
            // Here and not on the contact's page: on an iPad a new contact puts
            // another page beside the list, and what was typed would go with it.
            // Each on a view of its own: one view holds one sheet.
            .background {
                Color.clear.sheet(item: Bindable(model).editing) { ContactEditor(model: model, contact: $0) }
            }
            .background {
                Color.clear.sheet(item: Bindable(model).asking) { QuestionPage(model: model, question: $0) }
            }
            .onDisappear {
                model.editing = nil
                model.asking = nil
            }
    }

    private var hasForm: Bool {
        let activations = study.activations
        return page == .logbook && layout.isIPad && !type.isAccessibilitySize && study.segment == .activate
            && activations.latest(activations.program)?.end == nil && activations.latest(activations.program) != nil
    }

    @ViewBuilder
    private var pages: some View {
        switch page {
        case .logbookStation(let call, let contact):
            StationPage(call: call, contact: contact, model: model, rotor: rotor, open: open, close: close)
                .id(page)
        case .logbookChanges:
            ChangesPage(model: model, open: open)
        default:
            LogbookPage(model: model, study: study, open: open, logContact: logContact, logAgain: logAgain, form: form, rotor: rotor)
        }
    }

    /// The nav bar's gear over the Logbook.
    struct Gear: View {
        let open: (ToolsTab.Page) -> Void

        var body: some View {
            Button { open(.logbookSettings) } label: {
                Image(systemName: "gearshape")
                    .font(.system(size: 17, weight: .semibold))
                    .foregroundStyle(ChromeColours.accentText)
                    .frame(width: 40, height: 40)
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityLabel(LogbookSettingsPage.title)
            .accessibilityIdentifier("logbook.gear")
        }
    }

    /// The nav bar's Edit over a contact.
    struct Edit: View {
        let model: LogbookModel
        let contact: UUID
        @State private var found: LogContact?

        var body: some View {
            Button("Edit") { model.editing = found }
                .font(.system(size: 15, weight: .semibold))
                .foregroundStyle(canEdit ? ChromeColours.accentText : ChromeColours.buttonOffText)
                .frame(minWidth: 44, minHeight: 40)
                .disabled(!canEdit)
                .accessibilityIdentifier("logbook.edit")
                .task(id: model.client.revision) { found = try? await model.client.copy?.contact(contact) }
        }

        private var canEdit: Bool { found.map { $0.deletedAt == nil } ?? false }
    }

    /// Edit over a contact beside the iPad's list.
    struct EditWide: View {
        let model: LogbookModel
        let contact: UUID
        @State private var found: LogContact?

        var body: some View {
            LogbookChrome.Wide(title: "Edit", busy: found.map { $0.deletedAt != nil } ?? true, identifier: "logbook.edit") {
                model.editing = found
            }
            .task(id: model.client.revision) { found = try? await model.client.copy?.contact(contact) }
        }
    }
}

// MARK: - The parts

/// Text that grows with the phone's text size, from the size the mockup has it at.
private struct LogbookFont: ViewModifier {
    @ScaledMetric private var size: CGFloat
    private let weight: Font.Weight
    private let design: Font.Design

    init(_ size: CGFloat, _ weight: Font.Weight, _ design: Font.Design) {
        _size = ScaledMetric(wrappedValue: size, relativeTo: .body)
        self.weight = weight
        self.design = design
    }

    func body(content: Content) -> some View {
        content.font(.system(size: size, weight: weight, design: design))
    }
}

extension View {
    /// Keeps the top of a page or a sheet sharp. The system's soft scroll
    /// edge blurs it even at rest, where the title or the first buttons are.
    @ViewBuilder
    func logbookSharpTop() -> some View {
        if #available(iOS 26.0, *) {
            scrollEdgeEffectHidden(true, for: .top)
        } else {
            self
        }
    }

    func logbookFont(_ size: CGFloat, _ weight: Font.Weight = .regular, _ design: Font.Design = .default) -> some View {
        modifier(LogbookFont(size, weight, design))
    }
}

enum LogbookChrome {
    /// Side by side, or one under the other at the accessibility text sizes.
    struct Side<Content: View>: View {
        var spacing: CGFloat = 8
        var alignment: VerticalAlignment = .center
        @ViewBuilder var content: () -> Content
        @Environment(\.dynamicTypeSize) private var type

        var body: some View {
            let layout = type.isAccessibilitySize ? AnyLayout(VStackLayout(alignment: .leading, spacing: 4))
                : AnyLayout(HStackLayout(alignment: alignment, spacing: spacing))
            layout { content() }
        }
    }

    struct Heading: View {
        let text: String

        var body: some View {
            Text(text)
                .logbookFont(13)
                .foregroundStyle(ChromeColours.textDim)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(.horizontal, 2)
                .accessibilityAddTraits(.isHeader)
        }
    }

    /// A band in its own color, the same as the desktop logbook's.
    struct BandPill: View {
        let band: String

        var body: some View {
            Text(verbatim: band)
                .logbookFont(12, .bold)
                .foregroundStyle(WorkspacePalette.insetBg)
                .padding(.horizontal, 6)
                .padding(.vertical, 1)
                .background(Self.color(band), in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
        }

        private static let colors: [String: UInt32] = [
            "160m": 0xB48CFF, "80m": 0x8C9BFF, "60m": 0x6FB3FF, "40m": 0x4FC3F7, "30m": 0x4DD0C0, "20m": 0x7DDC7A,
            "17m": 0xC2DD5B, "15m": 0xF2CF4A, "12m": 0xF7AB45, "10m": 0xF78154, "6m": 0xF2708F, "2m": 0xE58AD0,
        ]

        static func color(_ band: String) -> Color { WorkspacePalette.rgb(colors[band] ?? 0xB9B8C0) }
    }

    /// A few words in a small box: what stands out about a contact or a station.
    struct Tag: View {
        enum Tone {
            case plain, amber, new
        }

        let text: String
        var tone = Tone.plain

        var body: some View {
            let (words, fill, edge) = switch tone {
            case .plain: (ChromeColours.textDim, Color.clear, WorkspacePalette.border)
            case .amber: (WorkspacePalette.amberText, WorkspacePalette.amberBg, WorkspacePalette.amberBorder)
            case .new: (WorkspacePalette.redText, WorkspacePalette.badgeTxBg, WorkspacePalette.redBorder)
            }
            Text(text)
                .logbookFont(12, .semibold)
                .foregroundStyle(words)
                .padding(.horizontal, 6)
                .padding(.vertical, 2)
                .background(fill, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).strokeBorder(edge, lineWidth: 1))
        }
    }

    /// A button as wide as the page, with the reason under it when it cannot be used.
    struct Wide: View {
        let title: String
        var look = WorkspaceLook.raised
        var reason: String?
        var busy = false
        let identifier: String
        let action: () -> Void

        var body: some View {
            VStack(alignment: .leading, spacing: 4) {
                Button(action: action) {
                    Text(verbatim: title)
                        .logbookFont(15, .semibold)
                        .multilineTextAlignment(.center)
                        .padding(.horizontal, 10)
                        .padding(.vertical, 6)
                        .frame(maxWidth: .infinity, minHeight: 44)
                }
                .buttonStyle(WorkspaceButtonStyle(look))
                .disabled(reason != nil || busy)
                .accessibilityHint(reason ?? "")
                .accessibilityIdentifier(identifier)
                if let reason {
                    Reason(text: reason)
                }
            }
        }
    }

    /// Why the control above it cannot be used.
    struct Reason: View {
        let text: String

        var body: some View {
            Text(verbatim: text)
                .logbookFont(12)
                .foregroundStyle(ChromeColours.textDim)
                .fixedSize(horizontal: false, vertical: true)
                .padding(.horizontal, 2)
        }
    }

    /// Something to know or to answer, in amber, with what can be done about it.
    struct Notice: View {
        let title: String?
        let text: String?
        var button: String?
        var reason: String?
        var second: String?
        let identifier: String
        var action: () -> Void = {}
        var onSecond: () -> Void = {}

        var body: some View {
            VStack(alignment: .leading, spacing: 8) {
                VStack(alignment: .leading, spacing: 2) {
                    if let title {
                        Text(verbatim: title)
                            .logbookFont(14, .bold)
                            .foregroundStyle(ConnectChrome.warn)
                    }
                    if let text {
                        Text(verbatim: text)
                            .logbookFont(13)
                            .foregroundStyle(ChromeColours.text)
                    }
                }
                .fixedSize(horizontal: false, vertical: true)
                .accessibilityElement(children: .combine)
                .accessibilityIdentifier(identifier)
                if let button {
                    Side {
                        press(button, enabled: reason == nil, "\(identifier).button", action)
                        if let second {
                            press(second, enabled: true, "\(identifier).second", onSecond)
                        }
                    }
                    if let reason {
                        Reason(text: reason)
                    }
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding(12)
            .background(ConnectChrome.warn.opacity(0.08), in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
            .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius)
                .strokeBorder(ConnectChrome.warn.opacity(0.35), lineWidth: 1))
        }

        private func press(_ title: String, enabled: Bool, _ identifier: String, _ action: @escaping () -> Void) -> some View {
            Button(action: action) {
                Text(title)
                    .logbookFont(14, .semibold)
                    .padding(.horizontal, 14)
                    .padding(.vertical, 6)
                    .frame(minWidth: 72, minHeight: 40)
            }
            .buttonStyle(WorkspaceButtonStyle(.raised))
            .disabled(!enabled)
            .accessibilityIdentifier(identifier)
        }
    }

    /// Names and values, as the mockup's details have them. A value from outside is shown as it is.
    struct Details<Foot: View>: View {
        let rows: [(name: String, value: String)]
        @ViewBuilder var foot: () -> Foot

        var body: some View {
            SpotHubPage.Card {
                VStack(alignment: .leading, spacing: 8) {
                    ForEach(rows, id: \.name) { row in
                        DetailRow(name: row.name, value: row.value)
                    }
                    foot()
                }
                .padding(12)
            }
        }
    }

    struct DetailRow: View {
        let name: String
        let value: String
        @ScaledMetric(relativeTo: .body) private var nameWidth: CGFloat = 112
        @Environment(\.dynamicTypeSize) private var type

        var body: some View {
            Side(spacing: 8, alignment: .firstTextBaseline) {
                Text(name)
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.textDim)
                    .frame(width: type.isAccessibilitySize ? nil : nameWidth, alignment: .leading)
                Text(verbatim: value)
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.textBright)
                    .textSelection(.enabled)
                    .fixedSize(horizontal: false, vertical: true)
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .accessibilityElement(children: .combine)
        }
    }

    /// The top of a sheet: its title and the button that closes it.
    struct SheetTitle: View {
        let title: String
        let close: () -> Void
        @Environment(\.sheetTransmit) private var transmit

        var body: some View {
            HStack(alignment: .top) {
                Text(verbatim: title)
                    .logbookFont(18, .bold)
                    .foregroundStyle(ChromeColours.textBright)
                    .fixedSize(horizontal: false, vertical: true)
                    .accessibilityAddTraits(.isHeader)
                Spacer(minLength: 8)
                // The sheet covers PTT: while this device transmits, Stop is here.
                if let transmit {
                    TxPill(transmit: transmit)
                        .fixedSize()
                        .frame(height: 40)
                }
                Button(action: close) {
                    Image(systemName: "xmark")
                        .font(.system(size: 14, weight: .bold))
                        .frame(width: 40, height: 40)
                }
                .buttonStyle(WorkspaceButtonStyle(.raised))
                .accessibilityLabel("Close")
                .accessibilityIdentifier("logbook.sheet.close")
            }
        }
    }
}
