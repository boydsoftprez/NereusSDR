// NereusSDR for iOS: the Logbook's list of changes, newest first, each with its Undo
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import SwiftUI

/// Every change since this phone copied the log, by whatever device or
/// service made it. An undo the log refuses says why under its row.
struct ChangesPage: View {
    let model: LogbookModel
    let open: (ToolsTab.Page) -> Void
    @State private var groups: [LogChangeGroup] = []
    @State private var isRead = false
    @State private var shown = ChangesPage.pageRows

    private static let pageRows = 100

    var body: some View {
        ScrollView {
            LazyVStack(alignment: .leading, spacing: 10) {
                if groups.isEmpty, isRead {
                    Text("No changes since this \(LogbookText.here) copied the log.")
                        .logbookFont(14)
                        .foregroundStyle(ChromeColours.textDim)
                        .frame(maxWidth: .infinity)
                        .padding(22)
                        .accessibilityIdentifier("logbook.changes.empty")
                }
                LazyVStack(spacing: 0) {
                    ForEach(groups) { group in
                        if group.id != groups.first?.id {
                            SpotHubPage.Line()
                        }
                        row(group)
                            .onAppear {
                                if group.id == groups.last?.id, groups.count >= shown {
                                    shown += Self.pageRows
                                }
                            }
                    }
                }
                .background(ConnectChrome.rowFill, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
                .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius)
                    .strokeBorder(ConnectChrome.rowBorder, lineWidth: groups.isEmpty ? 0 : 1))
            }
            .padding(12)
        }
        .logbookSharpTop()
        .task(id: "\(model.client.revision)|\(shown)") {
            let read = try? await model.client.copy?.groups(offset: 0, limit: shown)
            if !Task.isCancelled {
                groups = read ?? []
                isRead = true
            }
        }
    }

    private func row(_ group: LogChangeGroup) -> some View {
        let words = LogbookText.change(group)
        return ChangeRow(title: words.title, detail: words.detail, madeAt: group.madeAt,
                         by: LogbookText.by(device: group.device, source: group.source), isWaiting: group.isWaiting,
                         isUndone: group.isUndone,
                         refusal: model.undoRefusal?.group == group.id ? model.undoRefusal?.reason : nil,
                         // A note changed nothing, so there is nothing to undo.
                         undo: group.contacts == 0 ? nil : { Task { await model.undo(group.id) } })
    }
}

/// One change: what, who, when, and its Undo.
struct ChangeRow: View {
    let title: String
    let detail: String
    let madeAt: Date
    let by: String
    let isWaiting: Bool
    let isUndone: Bool
    let refusal: String?
    let undo: (() -> Void)?

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            LogbookChrome.Side(spacing: 10) {
                VStack(alignment: .leading, spacing: 2) {
                    Text(verbatim: title)
                        .logbookFont(14, .semibold)
                        .foregroundStyle(ChromeColours.textBright)
                    if !detail.isEmpty {
                        Text(verbatim: detail)
                            .logbookFont(13)
                            .foregroundStyle(ChromeColours.text)
                    }
                    Text(verbatim: "\(LogbookText.when(madeAt)) UTC \u{00B7} \(by)")
                        .logbookFont(12)
                        .foregroundStyle(ChromeColours.textDim)
                    if isWaiting {
                        LogbookChrome.Tag(text: "Waiting", tone: .amber)
                    }
                }
                .fixedSize(horizontal: false, vertical: true)
                .frame(maxWidth: .infinity, alignment: .leading)
                .accessibilityElement(children: .combine)
                if isUndone {
                    LogbookChrome.Tag(text: "Undone")
                } else if let undo {
                    Button(action: undo) {
                        Text("Undo")
                            .logbookFont(14, .semibold)
                            .padding(.horizontal, 12)
                            .frame(minHeight: 40)
                    }
                    .buttonStyle(WorkspaceButtonStyle(.raised))
                    .accessibilityLabel("Undo: \(title)")
                    .accessibilityIdentifier("logbook.undo")
                }
            }
            if let refusal {
                Text(verbatim: refusal)
                    .logbookFont(13)
                    .foregroundStyle(ConnectChrome.warn)
                    .fixedSize(horizontal: false, vertical: true)
                    .accessibilityIdentifier("logbook.undo.refused")
            }
        }
        .padding(.horizontal, 12)
        .padding(.vertical, 10)
    }
}
