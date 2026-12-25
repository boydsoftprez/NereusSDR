// NereusSDR for iOS: the iPad's Awards page: the awards beside the chosen one, drawn large, with the contacts of what is tapped
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusModels
import SwiftUI

/// Awards on an iPad (design section 9.3). The counts are ``LogAwards``', as on the phone's page.
struct AwardsSplit: View {
    let study: LogStudyModel
    let listWidth: CGFloat

    /// Where each state stands on the tile map, row by row from the north.
    static let stateMap: [[String?]] = [
        ["AK", nil, nil, nil, nil, nil, nil, nil, nil, nil, "ME"],
        [nil, nil, nil, nil, nil, nil, nil, nil, nil, "VT", "NH"],
        ["WA", "ID", "MT", "ND", "MN", "IL", "WI", "MI", "NY", "RI", "MA"],
        ["OR", "NV", "WY", "SD", "IA", "IN", "OH", "PA", "NJ", "CT", nil],
        ["CA", "UT", "CO", "NE", "MO", "KY", "WV", "VA", "MD", "DE", nil],
        [nil, "AZ", "NM", "KS", "AR", "TN", "NC", "SC", nil, nil, nil],
        [nil, nil, nil, "OK", "LA", "MS", "AL", "GA", nil, nil, nil],
        ["HI", nil, nil, "TX", nil, nil, nil, nil, "FL", nil, nil],
    ]
    private static let zonesInRow = 8
    private static let gap: CGFloat = 5
    private static let contactsId = "contacts"

    /// The contacts of the chosen entry that are on screen, newest first, read from the log.
    @State private var listed: [LogContact] = []
    /// What they are the contacts of, and of what else more of them are read.
    @State private var listedOf = ""
    @State private var most = Self.part
    private static let part = 100

    private var desk: LogbookDesk { study.desk }
    private var award: LogAward { desk.award }
    private var result: LogAwards.Result { study.awards[award] ?? LogAwards.result(award, in: []) }

    var body: some View {
        HStack(spacing: 0) {
            ScrollView {
                VStack(alignment: .leading, spacing: 12) {
                    awards
                    toConfirm
                    legend
                }
                .padding(12)
            }
            .logbookSharpTop()
            .frame(width: listWidth)
            Rectangle().fill(ChromeColours.barBorder).frame(width: 1)
            ScrollViewReader { reader in
                ScrollView {
                    chosen
                        .padding(12)
                }
                .logbookSharpTop()
                .onChange(of: desk.entry) { _, entry in
                    if entry != nil {
                        withAnimation { reader.scrollTo(Self.contactsId) }
                    }
                }
            }
            .id(award)
        }
        .task(id: study.readKey) { await study.read() }
        .task(id: "\(listKey)|\(study.logbook.client.revision)|\(most)") {
            let key = listKey
            guard let entry = desk.entry else {
                (listed, listedOf, most) = ([], "", Self.part)
                return
            }
            if key != listedOf {
                most = Self.part
            }
            let found = await study.contacts(for: award, entry, most: most)
            if !Task.isCancelled {
                (listed, listedOf) = (found, key)
            }
        }
    }

    private var listKey: String { "\(award.rawValue)|\(desk.entry ?? "")" }

    // MARK: The awards

    private var awards: some View {
        SpotHubPage.Card {
            VStack(spacing: 0) {
                ForEach(LogAward.allCases) { award in
                    if award != LogAward.allCases.first {
                        SpotHubPage.Line()
                    }
                    line(award, study.awards[award]?.total ?? LogAwards.Count())
                }
            }
            .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        }
    }

    private func line(_ award: LogAward, _ total: LogAwards.Count) -> some View {
        Button { desk.award = award } label: {
            HStack(spacing: 10) {
                ring(total, of: award.goal)
                VStack(alignment: .leading, spacing: 2) {
                    Text(award.title)
                        .logbookFont(14, .bold)
                        .foregroundStyle(ChromeColours.textBright)
                    Text(award.goal.map { "\(total.confirmed) of \($0) confirmed" } ?? "\(total.confirmed) confirmed")
                        .logbookFont(12)
                    Text("\(total.worked) worked")
                        .logbookFont(12)
                }
                .foregroundStyle(ChromeColours.textDim)
                .multilineTextAlignment(.leading)
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .padding(10)
            .background(award == self.award ? WorkspacePalette.glassSelBot : .clear)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityElement(children: .combine)
        .accessibilityAddTraits(award == self.award ? .isSelected : [])
        .accessibilityIdentifier("awards.\(award.rawValue)")
    }

    private func ring(_ total: LogAwards.Count, of goal: Int?) -> some View {
        let whole = Double(max(goal ?? total.worked, 1))
        func arc(_ count: Int, _ color: Color) -> some View {
            Circle()
                .trim(from: 0, to: min(1, Double(count) / whole))
                .stroke(color, lineWidth: 5)
                .rotationEffect(.degrees(-90))
        }
        return ZStack {
            Circle().stroke(ChromeColours.inset, lineWidth: 5)
            arc(total.worked, AwardsPage.workedColor)
            arc(total.confirmed, AwardsPage.confirmedColor)
            Text("\(total.confirmed)")
                .font(.system(size: 14, weight: .bold))
                .minimumScaleFactor(0.6)
                .lineLimit(1)
                .foregroundStyle(ChromeColours.textBright)
                .padding(7)
        }
        .frame(width: 44, height: 44)
        .accessibilityHidden(true)
    }

    /// The states that are missing, by name: they are few enough to list.
    @ViewBuilder
    private var toConfirm: some View {
        if award == .states {
            let needed = LogAwards.needed(result)
            SpotHubPage.Card {
                VStack(alignment: .leading, spacing: 4) {
                    Text("Still to confirm")
                        .logbookFont(14, .bold)
                        .foregroundStyle(ChromeColours.textBright)
                    Text(verbatim: needed.isEmpty ? "All 50 are confirmed." : needed.map(\.key).sorted().joined(separator: ", "))
                        .logbookFont(13)
                        .foregroundStyle(ChromeColours.textDim)
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(12)
            }
            .accessibilityElement(children: .combine)
            .accessibilityIdentifier("awards.needed")
        }
    }

    private var legend: some View {
        VStack(alignment: .leading, spacing: 6) {
            key("Worked", AwardsPage.workedColor)
            key("Confirmed", AwardsPage.confirmedColor)
            LogbookChrome.Reason(text: "The small number is how many contacts.")
        }
    }

    private func key(_ text: String, _ color: Color) -> some View {
        HStack(spacing: 6) {
            Circle().fill(color).frame(width: 11, height: 11)
            Text(text).logbookFont(13).foregroundStyle(ChromeColours.textDim)
        }
    }

    // MARK: The chosen one

    private var chosen: some View {
        let result = result
        let rows = Dictionary(uniqueKeysWithValues: result.rows.map { ($0.key, $0) })
        return VStack(alignment: .leading, spacing: 10) {
            Text(award.title)
                .logbookFont(17, .bold)
                .foregroundStyle(ChromeColours.textBright)
                .accessibilityAddTraits(.isHeader)
            LogbookChrome.Reason(text: AwardsPage.rule(award))
            switch award {
            case .states: map(rows)
            case .cqZones: zones(rows)
            default: names(result.rows)
            }
            contacts(rows)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    private func map(_ rows: [String: LogAwards.Row]) -> some View {
        let names = Dictionary(uniqueKeysWithValues: LogAwards.entries(.states).map { ($0.key, $0.name) })
        return VStack(spacing: Self.gap) {
            ForEach(Self.stateMap.indices, id: \.self) { row in
                HStack(spacing: Self.gap) {
                    ForEach(Self.stateMap[row].indices, id: \.self) { column in
                        if let key = Self.stateMap[row][column] {
                            tile(key, names[key] ?? key, rows[key])
                        } else {
                            Color.clear.frame(maxWidth: .infinity, maxHeight: 1)
                        }
                    }
                }
            }
        }
    }

    private func zones(_ rows: [String: LogAwards.Row]) -> some View {
        LazyVGrid(columns: Array(repeating: GridItem(.flexible(), spacing: Self.gap), count: Self.zonesInRow), spacing: Self.gap) {
            ForEach(LogAwards.entries(.cqZones)) { tile($0.key, $0.name, rows[$0.key]) }
        }
    }

    private func tile(_ key: String, _ name: String, _ row: LogAwards.Row?) -> some View {
        Button { desk.entry = key } label: {
            VStack(spacing: 1) {
                Text(verbatim: key)
                    .logbookFont(14, .bold)
                Text(row.map { "\($0.contacts.worked)" } ?? "\u{2013}")
                    .logbookFont(11)
            }
            .lineLimit(1)
            .minimumScaleFactor(0.5)
            .foregroundStyle(row == nil ? ChromeColours.textDim : .white)
            .frame(maxWidth: .infinity, minHeight: 48)
            .background(row.map { $0.isConfirmed ? AwardsPage.confirmedColor : AwardsPage.workedColor } ?? ChromeColours.inset,
                        in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
            .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
                .strokeBorder(desk.entry == key ? Color.white : row == nil ? ChromeColours.panelEdge : .clear,
                              lineWidth: desk.entry == key ? 2 : 1))
        }
        .buttonStyle(.plain)
        .accessibilityLabel(Self.spoken(name, row))
        .accessibilityAddTraits(desk.entry == key ? .isSelected : [])
        .accessibilityIdentifier("awards.\(award.rawValue).\(key)")
    }

    private static func spoken(_ name: String, _ row: LogAwards.Row?) -> String {
        guard let row else {
            return "\(name), not worked"
        }
        return "\(name), \(row.isConfirmed ? "confirmed" : "worked"), \(LogbookText.contacts(row.contacts.worked))"
    }

    /// Everything worked, for an award without a small fixed set.
    @ViewBuilder
    private func names(_ rows: [LogAwards.Row]) -> some View {
        if rows.isEmpty {
            LogbookChrome.Reason(text: "Nothing worked so far.")
        } else {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 170), spacing: Self.gap)], spacing: Self.gap) {
                ForEach(rows.sorted { $0.name.localizedStandardCompare($1.name) == .orderedAscending }) { row in
                    Button { desk.entry = row.key } label: {
                        HStack(spacing: 7) {
                            Circle()
                                .fill(row.isConfirmed ? AwardsPage.confirmedColor : AwardsPage.workedColor)
                                .frame(width: 10, height: 10)
                            FlaggedText(text: row.name, country: award == .dxcc ? row.key : "")
                                .foregroundStyle(ChromeColours.text)
                                .frame(maxWidth: .infinity, alignment: .leading)
                            Text("\(row.contacts.worked)")
                                .foregroundStyle(ChromeColours.textDim)
                        }
                        .logbookFont(14)
                        .lineLimit(1)
                        .padding(.horizontal, 10)
                        .frame(minHeight: 44)
                        .background(desk.entry == row.key ? WorkspacePalette.glassSelBot : ChromeColours.inset,
                                    in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityLabel(Self.spoken(row.name, row))
                    .accessibilityAddTraits(desk.entry == row.key ? .isSelected : [])
                    .accessibilityIdentifier("awards.\(award.rawValue).\(row.key)")
                }
            }
        }
    }

    // MARK: Its contacts

    @ViewBuilder
    private func contacts(_ rows: [String: LogAwards.Row]) -> some View {
        if let key = desk.entry {
            let row = rows[key]
            let name = row?.name ?? LogAwards.entries(award).first { $0.key == key }?.name ?? key
            let contacts = listedOf == listKey ? listed : []
            VStack(alignment: .leading, spacing: 8) {
                HStack(spacing: 8) {
                    VStack(alignment: .leading, spacing: 2) {
                        FlaggedText(text: name, country: award == .dxcc ? key : "")
                            .logbookFont(16, .bold)
                            .foregroundStyle(ChromeColours.textBright)
                        Text(row.map { "\(LogbookText.contacts($0.contacts.worked)), \($0.isConfirmed ? "confirmed" : "not confirmed")" }
                            ?? "Not worked.")
                            .logbookFont(13)
                            .foregroundStyle(ChromeColours.textDim)
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .accessibilityElement(children: .combine)
                    .accessibilityIdentifier("awards.entry")
                    if row != nil, [.states, .dxcc, .grids].contains(award) {
                        button("Show in Contacts", id: "awards.entry.contacts") { showInContacts(key, name) }
                    }
                    button("Close", id: "awards.entry.close") { desk.entry = nil }
                }
                if !contacts.isEmpty {
                    ContactCard(contacts: contacts) { study.show(LogbookDesk.page($0)) } more: {
                        if contacts.count == most {
                            most += Self.part
                        }
                    }
                }
            }
            .padding(.top, 6)
            .id(Self.contactsId)
        } else if !rows.isEmpty {
            Text("Tap one to see its contacts.")
                .logbookFont(14)
                .foregroundStyle(ChromeColours.textDim)
                .frame(maxWidth: .infinity)
                .padding(.vertical, 8)
        }
    }

    private func button(_ title: String, id: String, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title)
                .logbookFont(14, .semibold)
                .padding(.horizontal, 12)
                .frame(minHeight: 40)
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .fixedSize()
        .accessibilityIdentifier(id)
    }

    private func showInContacts(_ key: String, _ name: String) {
        let model = study.logbook
        model.band = nil
        model.unconfirmed = false
        model.search = award == .states ? "" : name
        model.state = award == .states ? LogAwards.entries(.states).first { $0.key == key } : nil
        study.segment = .contacts
    }
}
