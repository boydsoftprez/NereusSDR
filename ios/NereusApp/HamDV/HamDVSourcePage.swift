// NereusSDR for iOS: HamDV in Spot Hub: the Core's connection to the map, your status message, and what was sent
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-31: New (R-DV-14). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import NereusMirror
import SwiftUI

/// The HamDV page under Spot Hub (R-DV-14): the desktop's HamDV tab, laid
/// out as the phone's FreeDV page. The state with Start or Stop, the
/// callsign and grid square it reports with, Auto-Start, the status message
/// with the notice that the map is public, and what was sent. All of it is
/// the Core's, so any device shows and changes the same.
/// Everything that can't act says why.
struct HamDVSourcePage: View {
    @ObservedObject var hamdv: HamDVReporterModel
    @ObservedObject var spots: SpotsModel
    /// Opens Spot Hub's Settings, where the callsign and grid square are set.
    let openIdentity: () -> Void

    @Environment(\.openURL) private var openURL

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            header
            if let note = hamdv.note {
                AccessoryChrome.Refusal(text: note) { hamdv.note = nil }
            }
            SpotHubPage.Heading(text: "At the Core", tag: .core).padding(.top, 8)
            SpotHubPage.Card {
                SpotHubPage.Row(title: hamdv.identity, detail: "Set in Spot Hub's Settings",
                                identifier: "hamdv.identity", action: openIdentity)
                SpotHubPage.Line()
                let autoStart = hamdv.station?.autoStart ?? false
                SpotHubPage.SettingRow(title: "Auto-Start", detail: "When the Core starts") {
                    SpotHubPage.OnOff(isOn: autoStart, enabled: hamdv.coreReason == nil, identifier: "hamdv.autoStart") {
                        hamdv.setAutoStart(!autoStart)
                    }
                    .accessibilityLabel("Auto-Start")
                }
            }
            SpotHubPage.Heading(text: "Your station on the map", tag: .core).padding(.top, 8)
            SpotHubPage.Card {
                message
                SpotHubPage.Line()
                receiveOnly
                SpotHubPage.Line()
                Text(HamDVReporterModel.notice)
                    .font(.system(size: 12))
                    .foregroundStyle(ChromeColours.text)
                    .fixedSize(horizontal: false, vertical: true)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(10)
                    .accessibilityIdentifier("hamdv.notice")
            }
            HStack(spacing: 8) {
                SpotHubPage.Heading(text: "Sent to the map")
                PageButton(title: "Open the map", identifier: "hamdv.openMap") {
                    openURL(HamDVReporterModel.website)
                }
            }
            .padding(.top, 8)
            sent
        }
        // The page's words keep one size, so its tags grow only so far.
        .dynamicTypeSize(...DynamicTypeSize.xxxLarge)
    }

    // MARK: The state

    private var header: some View {
        let words = hamdv.headerWords
        let running = hamdv.running
        return HStack(spacing: 10) {
            Circle().fill(SpotHubPage.dot(spots, .hamDv)).frame(width: 12, height: 12)
            VStack(alignment: .leading, spacing: 2) {
                Text(words.title)
                    .font(.system(size: 16, weight: .bold))
                    .foregroundStyle(ChromeColours.textBright)
                Text(words.detail)
                    .font(.system(size: 11))
                    .foregroundStyle(ChromeColours.textDim)
                    .fixedSize(horizontal: false, vertical: true)
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .accessibilityElement(children: .combine)
            .accessibilityIdentifier("hamdv.state")
            PageButton(title: running ? "Stop" : "Start", primary: !running, enabled: hamdv.runReason == nil,
                       minWidth: 88, identifier: "hamdv.run") {
                hamdv.setRunning(!running)
            }
        }
        .padding(12)
        .background(ConnectChrome.rowFill, in: RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius).strokeBorder(ChromeColours.stationBorder, lineWidth: 1))
    }

    // MARK: The status message

    private var message: some View {
        let enabled = hamdv.coreReason == nil
        let text = Binding(get: { hamdv.messageText }, set: { hamdv.typeMessage($0) })
        return VStack(alignment: .leading, spacing: 6) {
            Text("Message")
                .font(.system(size: 14))
                .foregroundStyle(ChromeColours.text)
            HStack(spacing: 8) {
                TextField("Status message", text: text, axis: .vertical)
                    .lineLimit(1...4)
                    .font(.system(size: 14))
                    .foregroundStyle(enabled ? ChromeColours.textBright : ChromeColours.textDim)
                    .submitLabel(.done)
                    .padding(.horizontal, 8)
                    .padding(.vertical, 8)
                    .frame(minHeight: 40)
                    .background(ChromeColours.inset, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                    .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).strokeBorder(ChromeColours.panelEdge, lineWidth: 1))
                    .disabled(!enabled)
                    .accessibilityIdentifier("hamdv.message")
                PageButton(title: "Save", enabled: enabled && !hamdv.messageTooLong, minWidth: 64,
                           identifier: "hamdv.save") {
                    hamdv.saveMessage()
                }
            }
            Text(hamdv.messageDetail)
                .font(.system(size: 11))
                .foregroundStyle(ChromeColours.textDim)
                .fixedSize(horizontal: false, vertical: true)
        }
        .padding(10)
        // The field grows to show the whole message, so Return arrives as a line break: it saves.
        .onChange(of: hamdv.messageText) {
            if hamdv.joinLines() {
                UIApplication.shared.sendAction(#selector(UIResponder.resignFirstResponder), to: nil, from: nil, for: nil)
            }
        }
    }

    // MARK: Receive only

    private var receiveOnly: some View {
        let on = hamdv.station?.receiveOnly ?? false
        let reason = hamdv.receiveOnlyReason
        // The page's header already says why when nothing on it can act.
        let own = hamdv.coreReason == nil ? reason : nil
        return SpotHubPage.SettingRow(title: HamDVReporterModel.receiveOnlyTitle,
                                      detail: HamDVReporterModel.receiveOnlyDetail + (own.map { "\n" + $0 } ?? "")) {
            SpotHubPage.OnOff(isOn: on, enabled: reason == nil, identifier: "hamdv.receiveOnly", height: 44) {
                hamdv.setReceiveOnly(!on)
            }
            .accessibilityLabel(HamDVReporterModel.receiveOnlyTitle)
            .accessibilityHint(reason ?? HamDVReporterModel.receiveOnlyDetail)
        }
    }

    // MARK: What was sent

    private var sent: some View {
        let lines = hamdv.station?.sent ?? []
        return VStack(alignment: .leading, spacing: 5) {
            if lines.isEmpty {
                Text("Nothing sent.")
                    .foregroundStyle(ChromeColours.textFaint)
            }
            ForEach(Array(lines.enumerated()), id: \.offset) { _, line in
                let time = line.time.map(SpotsModel.longTime)
                HStack(alignment: .firstTextBaseline, spacing: 8) {
                    Text((time ?? "--:--:--") + " UTC")
                        .foregroundStyle(ChromeColours.textDim)
                        .fixedSize()
                    Text(verbatim: line.text)
                        .foregroundStyle(SpotColours.consoleText)
                        .fixedSize(horizontal: false, vertical: true)
                }
                .accessibilityElement(children: .ignore)
                .accessibilityLabel((time.map { $0 + " UTC, " } ?? "") + line.text)
            }
        }
        .font(.system(size: 11, design: .monospaced))
        .padding(10)
        .frame(maxWidth: .infinity, minHeight: 60, alignment: .topLeading)
        .background(SpotColours.console, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
        .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius).strokeBorder(SpotColours.consoleBorder, lineWidth: 1))
        .accessibilityElement(children: .contain)
        .accessibilityIdentifier("hamdv.sent")
    }

    /// A button as the FreeDV page's: blue for Start, gray for the rest, grayed while it cannot act.
    private struct PageButton: View {
        let title: String
        var primary = false
        var enabled = true
        var minWidth: CGFloat = 0
        let identifier: String
        let action: () -> Void

        var body: some View {
            Button(action: action) {
                Text(title)
                    .font(.system(size: 13, weight: .bold))
                    .foregroundStyle(!enabled ? ChromeColours.buttonOffText : (primary ? .white : ChromeColours.text))
                    .lineLimit(1)
                    .fixedSize()
                    .padding(.horizontal, 12)
                    .frame(minWidth: minWidth, minHeight: 40)
                    .background(!enabled ? ChromeColours.buttonOff
                                : (primary ? ChromeColours.buttonOnBlue : ChromeColours.button),
                                in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                    .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
                        .strokeBorder(!enabled ? ChromeColours.buttonOffBorder
                                      : (primary ? ChromeColours.buttonOnBlueBorder : ChromeColours.buttonBorder),
                                      lineWidth: 1))
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .disabled(!enabled)
            .accessibilityIdentifier(identifier)
        }
    }
}
