// NereusSDR for iOS: a Core's logbook opened from Your Cores, read and written on this phone while the Core cannot be reached
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI

/// Under a Core in Your Cores: its log on this phone. It needs no
/// connection, so it stays usable when Connect gets nowhere.
struct CoreLogbookRow: View {
    @ObservedObject var flow: ConnectionFlow
    let row: ConnectionFlow.CoreRow

    var body: some View {
        let reason = flow.logbookDisabledReason(row)
        Button { flow.openLogbook(of: row) } label: {
            HStack(spacing: 10) {
                Image(systemName: "book.closed")
                    .font(.system(size: 15, weight: .semibold))
                    .accessibilityHidden(true)
                VStack(alignment: .leading, spacing: 2) {
                    Text("Open its logbook")
                        .font(.system(size: 14, weight: .semibold))
                    if let reason {
                        Text(reason)
                            .font(.system(size: 12))
                            .fixedSize(horizontal: false, vertical: true)
                    }
                }
                Spacer(minLength: 0)
                Image(systemName: "chevron.right")
                    .font(.system(size: 13, weight: .semibold))
                    .accessibilityHidden(true)
            }
            .foregroundStyle(reason == nil ? ChromeColours.accentText : ChromeColours.textDim)
            .padding(.horizontal, 12)
            .frame(minHeight: 44)
            .background(ConnectChrome.rowFill, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
            .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).strokeBorder(ConnectChrome.rowBorder, lineWidth: 1))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .disabled(reason != nil)
        .accessibilityLabel("Open the logbook of \(row.label)")
        .accessibilityHint(reason ?? "Works without the Core")
        .accessibilityIdentifier("coreLogbook-\(row.label)")
    }
}

/// The Logbook over Your Cores: the pages Tools has, on this phone's copy.
/// What is logged waits here and goes out when the Core answers.
struct SavedLogbook: View {
    @ObservedObject var app: AppModel
    /// The Core's name.
    let core: String
    let close: () -> Void
    @State private var route: [ToolsTab.Page] = [.logbook]
    @State private var logsContact = false
    @Environment(\.horizontalSizeClass) private var widthClass

    var body: some View {
        GeometryReader { proxy in
            pages
                // This screen lies over the app's root, which says it to the other pages.
                .environment(\.iPadLayout, IPadLayout.arrangement(
                    horizontal: widthClass, size: proxy.size,
                    keyboardRoom: IPadLayout.keyboardRoom(bottomInset: proxy.safeAreaInsets.bottom)))
        }
        .background(ChromeColours.page.ignoresSafeArea())
        .environment(\.colorScheme, .dark)
        .workspacePresentationRoot()
        .sheet(isPresented: $logsContact) { LogEntryHost(app: app) }
    }

    private var pages: some View {
        let page = route.last ?? .logbook
        return VStack(spacing: 0) {
            ConnectChrome.NavBar(title: route.count > 1 ? page.title : core,
                                 back: route.dropLast().last?.title ?? "Cores",
                                 onBack: { if route.count > 1 { route.removeLast() } else { close() } }) {
                switch page {
                case .logbook: LogbookScreen.Gear { route.append($0) }
                case .logbookStation(_, let contact?): LogbookScreen.Edit(model: app.logbook, contact: contact)
                default: EmptyView()
                }
            }
            if page == .logbookSettings {
                LogbookSettingsPage(model: app.logbookSettings, settings: app.phoneSettings)
            } else {
                LogbookScreen(model: app.logbook, study: app.logStudy, rotor: app.main.rotor, page: page, open: { route.append($0) },
                              logContact: { logsContact = true },
                              logAgain: { call in
                                  app.logEntry.start(with: call)
                                  logsContact = true
                              },
                              form: LogPanelConfig(model: app.logEntry, transmit: app.main.transmit, slices: app.main.slices,
                                                   settings: app.phoneSettings, linkUp: app.connection == .connected,
                                                   study: app.logStudy)) {
                    if route.last == page, route.count > 1 {
                        route.removeLast()
                    }
                }
            }
        }
    }
}

