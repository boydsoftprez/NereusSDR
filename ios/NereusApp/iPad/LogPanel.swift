// NereusSDR for iOS: the iPad's Log panel under the S-Meter: the entry form, or New contact upright, with the last contacts and the way to all of them
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import SwiftUI

/// What the Log panel needs from the radio screen.
struct LogPanelConfig {
    let model: EntryModel
    let transmit: TransmitModel
    let slices: BandSlicesModel
    let settings: PhoneSettings
    let linkUp: Bool
    /// The Logbook's own pages, for Spot.
    var study: LogStudyModel?
    var holdObserver: ((PttHold.Action) -> Void)?
    /// Each press of LOG while the panel has the form.
    var request = 0
    /// Upright, New contact opens the card over the band.
    var openCard: () -> Void = {}
    /// Tools > Logbook, and a station of it.
    var openLogbook: () -> Void = {}
    var openContact: (LogContact) -> Void = { _ in }
    var openSettings: () -> Void = {}
}

/// The Log panel (logbook design section 9.3), under the S-Meter while this
/// iPad's Logbook settings have it on. In the column on the iPad's side it
/// is the entry form itself. Upright the column is too narrow for that, so
/// it has New contact, which opens the card. It saves contacts and has no
/// part in keying the radio.
struct LogPanel: View {
    let config: LogPanelConfig
    @ObservedObject var settings: PhoneSettings
    /// The form stands in the panel.
    let hasForm: Bool
    var asks = EntrySheet.Asks()
    var footIsApart = false
    var typingIn: ((String?) -> Void)?
    @Environment(\.logOpensKeyboard) private var opensKeyboard
    @State private var latest = LogPage(total: 0)

    static let id = "logPanel"

    init(_ config: LogPanelConfig, hasForm: Bool, asks: EntrySheet.Asks = .init(), footIsApart: Bool = false,
         typingIn: ((String?) -> Void)? = nil) {
        self.config = config
        settings = config.settings
        self.hasForm = hasForm
        self.asks = asks
        self.footIsApart = footIsApart
        self.typingIn = typingIn
    }

    private var rowCount: Int { hasForm ? 2 : 3 }
    private var client: LogbookClient { config.model.logbook.client }

    var body: some View {
        VStack(alignment: .leading, spacing: 0) {
            title
            Group {
                if hasForm {
                    EntrySheet(model: config.model, transmit: config.transmit, slices: config.slices, settings: settings,
                               linkUp: config.linkUp, holdObserver: config.holdObserver, opensKeyboard: opensKeyboard,
                               place: .panel, asks: asks, footIsApart: footIsApart, study: config.study, typingIn: typingIn)
                } else {
                    Button(action: config.openCard) {
                        Text("New contact")
                            .logbookFont(15, .semibold)
                            .frame(maxWidth: .infinity, minHeight: 44)
                    }
                    .buttonStyle(WorkspaceButtonStyle(.litGreen))
                    .accessibilityIdentifier("logPanel.new")
                }
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 8)
            ForEach(latest.rows, id: \.uid) { contact in
                Rectangle().fill(ChromeColours.panelEdge).frame(height: 1)
                row(contact)
            }
            foot
        }
        .background(ChromeColours.panel)
        .task(id: client.revision) { await read() }
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier(Self.id)
    }

    private func read() async {
        guard let copy = client.copy else {
            latest = LogPage(total: 0)
            return
        }
        if let page = try? await copy.page(LogFilter(), offset: 0, limit: rowCount) {
            latest = page
        }
    }

    private var title: some View {
        HStack(spacing: 0) {
            Text("Log")
                .font(.system(size: 11, weight: .bold))
                .foregroundStyle(ChromeColours.icon)
                .accessibilityAddTraits(.isHeader)
            Spacer(minLength: 0)
            Menu {
                Button("Open the Logbook", action: config.openLogbook)
                Button("Logbook settings\u{2026}", action: config.openSettings)
                Divider()
                Button("Hide this panel") {
                    settings.logPanelShown = false
                }
            } label: {
                Image(systemName: "line.3.horizontal")
                    .font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(ChromeColours.icon)
                    .frame(width: 44, height: AnalogSMeter.titleHeight)
                    .contentShape(Rectangle())
            }
            .accessibilityLabel("Log menu")
            .accessibilityIdentifier("logPanel.menu")
        }
        .padding(.leading, 8)
        .frame(maxWidth: .infinity, minHeight: AnalogSMeter.titleHeight, maxHeight: AnalogSMeter.titleHeight)
        .background(LinearGradient(stops: [.init(color: ChromeColours.titleTop, location: 0),
                                           .init(color: ChromeColours.titleMiddle, location: 0.5),
                                           .init(color: ChromeColours.titleBottom, location: 1)],
                                   startPoint: .top, endPoint: .bottom))
        .overlay(alignment: .bottom) {
            Rectangle().fill(ChromeColours.titleBorder).frame(height: 1)
        }
    }

    /// One of the last contacts, on a line of its own; its station opens in the Logbook.
    private func row(_ contact: LogContact) -> some View {
        Button {
            config.openContact(contact)
        } label: {
            HStack(spacing: 7) {
                VStack(alignment: .leading, spacing: 2) {
                    HStack(spacing: 7) {
                        Text(verbatim: contact.call)
                            .logbookFont(14, .bold, .monospaced)
                            .foregroundStyle(ConnectChrome.codeText)
                            .minimumScaleFactor(0.7)
                        if !contact.band.isEmpty {
                            LogbookChrome.BandPill(band: contact.band)
                        }
                        Text(verbatim: LogbookText.mode(contact))
                            .logbookFont(12)
                            .foregroundStyle(ChromeColours.textDim)
                    }
                    let who = [contact.name, contact.place.country].filter { !$0.isEmpty }.joined(separator: " \u{00B7} ")
                    if !who.isEmpty {
                        FlaggedText(text: who, country: contact.place.prefix)
                            .logbookFont(12)
                            .foregroundStyle(ChromeColours.textDim)
                    }
                }
                Spacer(minLength: 0)
                Text(verbatim: Self.when(contact.madeAt, now: Date()))
                    .logbookFont(12)
                    .monospacedDigit()
                    .foregroundStyle(ChromeColours.textDim)
            }
            .lineLimit(1)
            .padding(.horizontal, 10)
            .padding(.vertical, 4)
            .frame(maxWidth: .infinity, minHeight: 44)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel([contact.call, contact.band, LogbookText.mode(contact), "\(LogbookText.when(contact.madeAt)) UTC"]
            .filter { !$0.isEmpty }.joined(separator: ", "))
        .accessibilityHint("Opens the callsign in the Logbook")
        .accessibilityIdentifier("logPanel.contact.\(contact.call)")
    }

    /// The time of a contact made today, UTC as the log keeps it; the day of an earlier one.
    static func when(_ made: Date?, now: Date) -> String {
        let text = LogbookText.when(made)
        guard text.count == 16 else {
            return text
        }
        return text.prefix(10) == LogbookText.when(now).prefix(10) ? String(text.suffix(5)) : String(text.prefix(10).dropFirst(5))
    }

    private var foot: some View {
        HStack(spacing: 6) {
            Text(verbatim: LogbookText.contacts(latest.total))
                .logbookFont(12)
                .foregroundStyle(ChromeColours.textDim)
                .lineLimit(1)
                .minimumScaleFactor(0.8)
                .accessibilityIdentifier("logPanel.count")
            Spacer(minLength: 0)
            Button(action: config.openLogbook) {
                Text("All contacts \u{203A}")
                    .logbookFont(12, .medium)
                    .foregroundStyle(ChromeColours.accentText)
                    .frame(minHeight: 36)
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .accessibilityIdentifier("logPanel.all")
        }
        .padding(.horizontal, 10)
        .overlay(alignment: .top) {
            Rectangle().fill(ChromeColours.panelEdge).frame(height: 1)
        }
        .overlay(alignment: .bottom) {
            Rectangle().fill(ChromeColours.panelEdge).frame(height: 1)
        }
    }
}

/// PTT, press and hold, beside Log contact, which the column keeps over the
/// screen's keyboard: that covers the band's own PTT.
struct LogPanelFoot: View {
    let config: LogPanelConfig
    let log: () -> Void
    let spot: () -> Void

    var body: some View {
        VStack(spacing: 0) {
            HoldPttStop(transmit: config.transmit)
            HStack(spacing: 14) {
                PttButton(transmit: config.transmit, linkUp: config.linkUp, mode: .hold(diameter: EntrySheet.pttDiameter),
                          holdObserver: config.holdObserver)
                if let study = config.study {
                    StationSpotRow(study: study, identifier: "entry.spot", missing: config.model.missing, press: spot) { logButton }
                } else {
                    logButton
                }
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 6)
        }
        .frame(maxWidth: .infinity)
        .background(ChromeColours.panel)
        .overlay(alignment: .top) {
            Rectangle().fill(ChromeColours.panelEdge).frame(height: 1)
        }
    }

    private var logButton: some View { EntryLogButton(isSaving: config.model.isSaving, missing: config.model.missing, action: log) }
}
