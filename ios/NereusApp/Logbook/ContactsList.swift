// NereusSDR for iOS: the Logbook's contacts: one box that searches the log and looks a callsign up, and the list
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusModels
import SwiftUI

/// The log, newest first. What is typed filters it at once; what is shaped
/// like a callsign can also be looked up on QRZ, worked or not (decision 7).
struct ContactsList: View {
    @Bindable var model: LogbookModel
    let open: (ToolsTab.Page) -> Void
    @FocusState private var typing: Bool
    @Environment(\.bandOnScreen) private var tabShown

    static let prompt = "Look up or search\u{2026}"

    var body: some View {
        searchBox
        BandChoice(chosen: $model.band)
        StateLine(model: model)
        LogbookChrome.Side {
            Text(Self.countText(model))
                .logbookFont(13)
                .foregroundStyle(ChromeColours.textDim)
                .frame(maxWidth: .infinity, alignment: .leading)
                .accessibilityIdentifier("logbook.count")
            Button {
                open(.logbookChanges)
            } label: {
                Text("Changes")
                    .logbookFont(14, .semibold)
                    .padding(.horizontal, 12)
                    .frame(minHeight: 36)
            }
            .buttonStyle(WorkspaceButtonStyle(.raised))
            .accessibilityHint("The list of changes, each with its Undo")
            .accessibilityIdentifier("logbook.changes")
        }
        if let entered = model.entered {
            LookUpCard(model: model, call: entered.call, station: entered.station) {
                typing = false
                open(.logbookStation(call: entered.call, contact: nil))
            }
        }
        if model.rows.isEmpty {
            if let empty = Self.empty(model) {
                Text(empty)
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.textDim)
                    .frame(maxWidth: .infinity)
                    .padding(22)
                    .accessibilityIdentifier("logbook.empty")
            }
        } else {
            LazyVStack(spacing: 0) {
                ForEach(model.rows) { contact in
                    if contact.uid != model.rows.first?.uid {
                        SpotHubPage.Line()
                    }
                    ContactRow(contact: contact) {
                        typing = false
                        open(.logbookStation(call: contact.call, contact: contact.uid))
                    }
                    .onAppear {
                        if contact.uid == model.rows.last?.uid {
                            model.showMore()
                        }
                    }
                }
            }
            .background(ConnectChrome.rowFill, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
            .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ConnectChrome.rowBorder, lineWidth: 1))
        }
    }

    static func countText(_ model: LogbookModel) -> String {
        if model.client.isCopying {
            return "Copying the log from the Core\u{2026}"
        }
        return LogbookText.contacts(model.total) + (model.reason == nil ? "" : " \u{00B7} this \(LogbookText.here)'s copy")
    }

    /// What an empty list says; nil when there is no log to be empty.
    static func empty(_ model: LogbookModel) -> String? {
        guard model.client.copy != nil, !model.client.isCopying else {
            return nil
        }
        let isWhole = model.band == nil && model.state == nil && !model.unconfirmed
        if model.entered != nil, isWhole {
            return "Not in your log."
        }
        return model.search.isEmpty && isWhole ? "No contacts." : "Nothing matches."
    }

    private var searchBox: some View {
        HStack(spacing: 8) {
            HStack(spacing: 6) {
                Image(systemName: "magnifyingglass")
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.textFaint)
                    .accessibilityHidden(true)
                TextField(Self.prompt, text: $model.search)
                    .logbookFont(16)
                    .foregroundStyle(ChromeColours.text)
                    .textInputAutocapitalization(.characters)
                    .autocorrectionDisabled()
                    .submitLabel(.search)
                    .focused($typing)
                    .accessibilityLabel("Look up or search")
                    .accessibilityIdentifier("logbook.search")
            }
            .padding(.horizontal, 12)
            .frame(minHeight: 44)
            .workspaceInset()
            .background {
                if tabShown {
                    LogbookKey("Search the log", "f", .command) { typing = true }
                }
            }
            if typing || !model.search.isEmpty {
                Button {
                    model.search = ""
                    typing = false
                } label: {
                    Text("Cancel")
                        .logbookFont(14, .semibold)
                        .padding(.horizontal, 12)
                        .frame(minHeight: 44)
                }
                .buttonStyle(WorkspaceButtonStyle(.raised))
                .accessibilityIdentifier("logbook.search.cancel")
            }
        }
    }
}

/// All, or one band.
struct BandChoice: View {
    @Binding var chosen: String?
    var identifier = "logbook.band"

    var body: some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 6) {
                chip("All", nil)
                ForEach(LogbookModel.bands, id: \.self) { chip($0, $0) }
            }
        }
    }

    private func chip(_ title: String, _ band: String?) -> some View {
        let chosen = self.chosen == band
        return Button {
            self.chosen = band
        } label: {
            Text(title)
                .logbookFont(14, .semibold)
                .padding(.horizontal, 11)
                .frame(minWidth: 40, minHeight: 36)
        }
        .buttonStyle(WorkspaceButtonStyle(chosen ? .glass : .raised))
        .accessibilityLabel(band == nil ? "All bands" : title)
        .accessibilityAddTraits(chosen ? .isSelected : [])
        .accessibilityIdentifier("\(identifier).\(title)")
    }
}

/// The state the list is cut to, and the way out of it.
struct StateLine: View {
    let model: LogbookModel

    var body: some View {
        if let state = model.state {
            LogbookChrome.Side {
                Text(verbatim: "Only \(state.name)")
                    .logbookFont(14, .semibold)
                    .foregroundStyle(ChromeColours.textBright)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .accessibilityIdentifier("logbook.state")
                Button {
                    model.state = nil
                } label: {
                    Text("Show all states")
                        .logbookFont(14, .semibold)
                        .padding(.horizontal, 12)
                        .frame(minHeight: 36)
                }
                .buttonStyle(WorkspaceButtonStyle(.raised))
                .accessibilityIdentifier("logbook.state.all")
            }
        }
    }
}

/// What was typed is a callsign: what the log says of it, and the way to QRZ.
private struct LookUpCard: View {
    let model: LogbookModel
    let call: String
    let station: LogbookModel.Station
    let action: () -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(verbatim: call)
                .logbookFont(18, .bold, .monospaced)
                .foregroundStyle(ConnectChrome.codeText)
            if !station.status.place.country.isEmpty {
                FlaggedText(text: station.status.place.country, country: station.status.place.prefix)
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.text)
            }
            StationTags(station: station)
            LogbookChrome.Wide(title: "Look up \(call) on QRZ", look: .glass, reason: model.reason,
                               identifier: "logbook.lookUp", action: action)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(12)
        .background(ConnectChrome.rowFill, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius)
            .strokeBorder(WorkspacePalette.glassSelBorder, lineWidth: 1))
    }
}

/// How a station stands in the log.
struct StationTags: View {
    let station: LogbookModel.Station

    var body: some View {
        LogbookChrome.Side(spacing: 6) {
            if station.status.newCountry {
                LogbookChrome.Tag(text: "New country", tone: .new)
            }
            LogbookChrome.Tag(text: LogbookText.worked(station.all.count { $0.deletedAt == nil }))
        }
    }
}

/// Contacts under one another in a box.
struct ContactCard: View {
    let contacts: [LogContact]
    let open: (LogContact) -> Void
    /// The last one came on screen.
    var more: () -> Void = {}

    var body: some View {
        SpotHubPage.Card {
            LazyVStack(spacing: 0) {
                ForEach(contacts) { contact in
                    if contact.uid != contacts.first?.uid {
                        SpotHubPage.Line()
                    }
                    ContactRow(contact: contact) { open(contact) }
                        .onAppear {
                            if contact.uid == contacts.last?.uid {
                                more()
                            }
                        }
                }
            }
        }
    }
}

/// One contact of a list.
struct ContactRow: View {
    let contact: LogContact
    /// In a list of one station its callsign says nothing.
    var showsCall = true
    let action: () -> Void
    @Environment(\.dynamicTypeSize) private var type

    var body: some View {
        Button(action: action) {
            HStack(spacing: 8) {
                VStack(alignment: .leading, spacing: 4) {
                    if showsCall, !type.isAccessibilitySize {
                        // A long callsign has the line to itself, so it is never broken.
                        ViewThatFits(in: .horizontal) {
                            HStack(spacing: 7) {
                                call
                                facts
                            }
                            VStack(alignment: .leading, spacing: 4) {
                                call
                                HStack(spacing: 7) { facts }
                            }
                        }
                    } else {
                        LogbookChrome.Side(spacing: 7) {
                            if showsCall {
                                call
                            }
                            facts
                        }
                    }
                    if !who.isEmpty {
                        FlaggedText(text: who, country: showsCall ? contact.place.prefix : "")
                            .logbookFont(13)
                            .foregroundStyle(ChromeColours.textDim)
                            .multilineTextAlignment(.leading)
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                Image(systemName: "chevron.right")
                    .font(.system(size: 13, weight: .semibold))
                    .foregroundStyle(ChromeColours.textFaint)
            }
            .padding(.horizontal, 12)
            .padding(.vertical, 10)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel(spoken)
        .accessibilityIdentifier("logbook.contact.\(contact.call)")
    }

    private var call: some View {
        Text(verbatim: contact.call)
            .logbookFont(16, .bold, .monospaced)
            .foregroundStyle(ConnectChrome.codeText)
    }

    @ViewBuilder private var facts: some View {
        if !contact.band.isEmpty {
            LogbookChrome.BandPill(band: contact.band)
        }
        Text(verbatim: LogbookText.mode(contact))
            .logbookFont(13)
            .foregroundStyle(ChromeColours.textDim)
        if contact.needsYou {
            LogbookChrome.Tag(text: "Needs you", tone: .amber)
        } else if contact.isWaiting {
            LogbookChrome.Tag(text: "Waiting", tone: .amber)
        }
        Spacer(minLength: 0)
        Text(verbatim: LogbookText.day(contact))
            .logbookFont(13)
            .monospacedDigit()
            .foregroundStyle(ChromeColours.textFaint)
            .fixedSize()
    }

    private var who: String {
        let parts = showsCall ? [contact.name, contact.place.country] : [LogbookText.reports(contact), contact.record["COMMENT"]]
        return parts.filter { !$0.isEmpty }.joined(separator: " \u{00B7} ")
    }

    /// What VoiceOver says of it.
    var spoken: String {
        let mark = contact.needsYou ? "needs you" : contact.isWaiting ? "waiting" : ""
        return [contact.call, contact.band, LogbookText.mode(contact), contact.name, contact.place.country, LogbookText.day(contact),
                mark].filter { !$0.isEmpty }.joined(separator: ", ")
    }
}
