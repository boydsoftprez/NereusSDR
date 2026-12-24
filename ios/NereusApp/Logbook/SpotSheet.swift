// NereusSDR for iOS: Spot myself, or a station: what goes to the DX cluster and what is copied for POTA or SOTA, each only on its own press
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import SwiftUI

/// A spot as it is typed, by the desktop's and the Core's rules.
struct SpotDraft: Equatable {
    static let mostComment = 30

    var call: String
    var megahertz: String
    let mode: String
    /// The program this station is on the air for; nil when another station is spotted.
    let program: LogActivation.Program?
    let reference: String
    var comment: String

    init(call: String, hertz: Int64?, mode: String, program: LogActivation.Program?, reference: String) {
        self.call = call
        megahertz = hertz.map(LogbookText.megahertz) ?? ""
        self.mode = mode
        self.program = program
        self.reference = reference
        // Several parks may not fit; the first is where the station is, too.
        let whole = [mode, reference].filter { !$0.isEmpty }.joined(separator: " ")
        comment = whole.count <= Self.mostComment ? whole
            : [mode, reference.split(separator: ",").first.map(String.init) ?? ""].filter { !$0.isEmpty }.joined(separator: " ")
    }

    var station: String { call.trimmingCharacters(in: .whitespacesAndNewlines).uppercased() }
    var said: String { comment.trimmingCharacters(in: .whitespacesAndNewlines) }
    var hertz: Int64? {
        let text = megahertz.trimmingCharacters(in: .whitespacesAndNewlines).replacingOccurrences(of: ",", with: ".")
        return text.isEmpty ? nil : LogText.hertz(of: AdifRecord(fields: ["FREQ": text]))
    }

    /// Why it cannot go as it stands, or nil.
    var problem: String? {
        if station.isEmpty {
            return "Enter a callsign."
        }
        if station.count > 20 || station.wholeMatch(of: /(?=.*[A-Z])(?=.*[0-9])[A-Z0-9]+(\/[A-Z0-9]+)*/) == nil {
            return "Check the callsign."
        }
        if megahertz.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            return "Enter the frequency in MHz, such as 14.250."
        }
        guard let hertz, !LogText.band(hertz: hertz).isEmpty else {
            return "This frequency is outside the amateur bands."
        }
        if comment.contains(";") {
            return "The comment cannot have a semicolon. The cluster would read a command after it."
        }
        if comment.unicodeScalars.contains(where: { !(0x20...0x7E).contains($0.value) }) {
            return "The cluster only takes plain English letters, numbers and signs in a comment."
        }
        return said.count > Self.mostComment ? "The comment is too long. The cluster takes \(Self.mostComment) characters." : nil
    }

    private static func fixed(_ value: Double, _ digits: Int) -> String {
        String(format: "%.\(digits)f", locale: Locale(identifier: "en_US_POSIX"), value)
    }

    /// `DX 14250.0 W1QRA SSB US-9004`.
    var line: String {
        ["DX", hertz.map { Self.fixed(Double($0) / 1e3, 1) } ?? "", station, said].filter { !$0.isEmpty }.joined(separator: " ")
    }

    /// `SSB` for either sideband, as a spot says it.
    static func mode(_ mode: String) -> String { ["USB", "LSB"].contains(mode) ? "SSB" : mode }

    /// The program's page, and what it is called.
    var page: (title: String, address: URL?) {
        program == .pota ? ("POTA", URL(string: "https://pota.app/#/"))
            : ("SOTAwatch", URL(string: "https://sotawatch.sota.org.uk/en/"))
    }

    /// Each part by name, as each goes in a box of its own on the page.
    var details: String {
        var lines = ["Callsign: \(station)", "\(program == .pota ? "Park" : "Summit"): \(reference)",
                     program == .pota ? "Frequency: \(Self.fixed(Double(hertz ?? 0) / 1e3, 1)) kHz"
                         : "Frequency: \(Self.fixed(Double(hertz ?? 0) / 1e6, 4)) MHz"]
        if !mode.isEmpty {
            lines.append("Mode: \(mode)")
        }
        if !said.isEmpty {
            lines.append("Comment: \(said)")
        }
        return lines.joined(separator: "\n")
    }
}

/// Sends the draft, once a press.
@MainActor
@Observable
final class SpotModel: Identifiable {
    static let sentReason = "This spot has been sent. Change it to send another."

    var draft: SpotDraft
    private(set) var isSending = false
    private(set) var sent: SpotDraft?
    private(set) var words: String?
    private(set) var wentWrong = false
    private(set) var copied: String?
    @ObservationIgnored private let logbook: LogbookModel
    /// Why the Core's DX cluster takes nothing now, or nil.
    @ObservationIgnored private let cluster: () -> String?

    init(_ draft: SpotDraft, logbook: LogbookModel, cluster: @escaping () -> String?) {
        self.draft = draft
        self.logbook = logbook
        self.cluster = cluster
    }

    var title: String { draft.program != nil ? "Spot myself" : draft.station.isEmpty ? "Send a spot" : "Spot \(draft.station)" }

    var reason: String? {
        logbook.reason ?? cluster() ?? draft.problem ?? (sent == draft ? Self.sentReason : nil)
    }

    var pageReason: String? { logbook.noSignal ? LogbookModel.noSignalReason : draft.problem }

    func send() async {
        guard reason == nil, !isSending, let hertz = draft.hertz else {
            return
        }
        let going = draft
        isSending = true
        words = nil
        do {
            try await logbook.client.spot(going.station, hertz: hertz, comment: going.said)
            sent = going
            (words, wentWrong) = ("Spot of \(going.station) sent to the DX cluster.", false)
        } catch {
            (words, wentWrong) = (LogbookModel.words(error), true)
        }
        isSending = false
    }

    func copy(_ put: (String) -> Void, _ open: (URL) -> Void) {
        guard pageReason == nil, let address = draft.page.address else {
            return
        }
        put(draft.details)
        copied = "Copied. Paste it on the \(draft.page.title) page."
        open(address)
    }
}

/// Buttons with Spot after them, and under them why no station can be spotted now.
struct StationSpotRow<Buttons: View>: View {
    let study: LogStudyModel
    let identifier: String
    /// Why there is no station to spot yet.
    let missing: String?
    let press: () -> Void
    let buttons: () -> Buttons
    /// Read again when the Core's DX cluster connects.
    @ObservedObject private var spots: SpotsModel
    @Environment(\.dynamicTypeSize) private var type

    init(study: LogStudyModel, identifier: String, missing: String? = nil, press: @escaping () -> Void,
         @ViewBuilder buttons: @escaping () -> Buttons) {
        self.study = study
        self.identifier = identifier
        self.missing = missing
        self.press = press
        self.buttons = buttons
        spots = study.spots
    }

    var body: some View {
        let reason = study.spotReason
        VStack(alignment: .leading, spacing: 4) {
            LogbookChrome.Side(spacing: 8) {
                buttons()
                Button(action: press) {
                    Text("Spot")
                        .logbookFont(15, .semibold)
                        .lineLimit(1)
                        .minimumScaleFactor(0.7)
                        .padding(.horizontal, 10)
                        .frame(minWidth: 48, maxWidth: type.isAccessibilitySize ? .infinity : 76, minHeight: 44)
                }
                .buttonStyle(WorkspaceButtonStyle(.raised))
                .disabled(reason != nil || missing != nil)
                .accessibilityLabel("Spot this callsign")
                .accessibilityHint(reason ?? missing ?? "Shows what would go to the DX cluster. Nothing is sent by this.")
                .accessibilityIdentifier(identifier)
            }
            if let reason {
                LogbookChrome.Reason(text: "Spot: \(reason)")
                    .accessibilityIdentifier("\(identifier).reason")
            }
        }
    }
}

/// The sheet over Activate, a station or the entry form. Opening it sends nothing.
struct SpotSheet: View {
    @Bindable var model: SpotModel
    /// Read again when the Core's DX cluster connects.
    @ObservedObject var spots: SpotsModel
    var clipboard: (String) -> Void = { UIPasteboard.general.string = $0 }
    @Environment(\.openURL) private var openURL
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                LogbookChrome.SheetTitle(title: model.title) { dismiss() }
                LogbookChrome.Side(alignment: .top) {
                    field("Callsign", $model.draft.call, id: "spot.call", caps: .characters)
                    field("MHz", $model.draft.megahertz, id: "spot.megahertz", keys: .decimalPad)
                }
                field("Comment", $model.draft.comment, id: "spot.comment",
                      note: "\(model.draft.said.count) of \(SpotDraft.mostComment) characters")
                LogbookChrome.Heading(text: "This is what goes out")
                Text(verbatim: model.draft.line)
                    .logbookFont(14, .regular, .monospaced)
                    .foregroundStyle(WorkspacePalette.amberText)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(11)
                    .workspaceInset()
                    .accessibilityIdentifier("spot.line")
                LogbookChrome.Reason(text: "Everyone watching the DX cluster sees it, with your callsign.")
                LogbookChrome.Wide(title: model.isSending ? "Sending\u{2026}" : "Send spot", look: .litGreen, reason: model.reason,
                                   busy: model.isSending, identifier: "spot.send") { Task { await model.send() } }
                if let words = model.words {
                    Text(verbatim: words)
                        .logbookFont(14)
                        .foregroundStyle(model.wentWrong ? ConnectChrome.badText : WorkspacePalette.litGreenText)
                        .fixedSize(horizontal: false, vertical: true)
                        .accessibilityIdentifier("spot.words")
                }
                if model.draft.program != nil {
                    page
                }
            }
            .padding(16)
        }
        .scrollDismissesKeyboard(.interactively)
        .logbookSharpTop()
        .background(ConnectChrome.sheetFill.ignoresSafeArea())
        .environment(\.colorScheme, .dark)
        .workspacePresentationRoot()
        .presentationDragIndicator(.visible)
    }

    /// The program's own page, for this station's activation.
    @ViewBuilder
    private var page: some View {
        SpotHubPage.Line()
        let title = model.draft.page.title
        LogbookChrome.Wide(title: "Copy and open \(title)", reason: model.pageReason, identifier: "spot.page") {
            model.copy(clipboard) { openURL($0) }
        }
        LogbookChrome.Reason(text: model.copied
            ?? "Copies the details and opens the \(title) page. You enter them there.")
            .accessibilityIdentifier("spot.copied")
    }

    private func field(_ name: String, _ text: Binding<String>, id: String, note: String? = nil,
                       caps: TextInputAutocapitalization = .never, keys: UIKeyboardType = .asciiCapable) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            HStack {
                Text(name)
                Spacer(minLength: 0)
                if let note {
                    Text(verbatim: note)
                }
            }
            .logbookFont(12)
            .foregroundStyle(ChromeColours.textDim)
            TextField("", text: text)
                .logbookFont(16)
                .foregroundStyle(ChromeColours.text)
                .textInputAutocapitalization(caps)
                .autocorrectionDisabled()
                .keyboardType(keys)
                .padding(.horizontal, 10)
                .frame(minHeight: 44)
                .workspaceInset()
                .accessibilityLabel(name)
                .accessibilityIdentifier(id)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}
