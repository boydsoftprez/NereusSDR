// NereusSDR for iOS: a question about the log that only the operator can answer, opened by pressing the line that asks
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import SwiftUI

/// The sheet over the Logbook for one question (spec section 9.5). The
/// answer goes to the Core and counts for every device; one given on
/// another device ends the question here too.
struct QuestionPage: View {
    /// A contact of the question, and the device that logged it.
    struct Side: Equatable {
        let contact: LogContact
        let loggedOn: String
    }

    let model: LogbookModel
    /// As it was opened; ``question`` has what the Core says of it now.
    private let opened: LogQuestion
    @State private var newer: LogQuestion?
    /// Whose value is right, by the line's name.
    @State private var picks: [String: LogQuestion.Pick] = [:]
    @State private var sides: [Side] = []
    @State private var isOpen = true
    @State private var isAnswering = false
    /// The answer on its way is one the Core asks Wavelog about.
    @State private var isAskingWavelog = false
    @State private var problem: String?
    @Environment(\.dismiss) private var dismiss

    init(model: LogbookModel, question: LogQuestion, picks: [String: LogQuestion.Pick] = [:]) {
        self.model = model
        opened = question
        _picks = State(initialValue: picks)
    }

    private var question: LogQuestion { newer ?? opened }

    static let askingWavelogText = "The Core is checking with Wavelog. A large log takes minutes."
    static let noLinesReason = "The Core did not say what is different. Answer it in the Logbook on a computer."

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                LogbookChrome.SheetTitle(title: title) { dismiss() }
                Text(verbatim: explanation)
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.text)
                    .fixedSize(horizontal: false, vertical: true)
                if question.kind == .sameContact, sides.count == 2 {
                    Comparison(first: sides[0], second: sides[1])
                } else if question.kind == .bothChanged {
                    if let contact = sides.first?.contact {
                        who(contact)
                    }
                    if isOpen {
                        Lines(lines: question.lines, picks: $picks)
                    }
                } else if question.count > 1 || question.isRefilled {
                    many
                } else {
                    ForEach(sides, id: \.contact.uid) { side in
                        Text(verbatim: side.contact.call)
                            .logbookFont(18, .bold, .monospaced)
                            .foregroundStyle(ConnectChrome.codeText)
                        LogbookChrome.Details(rows: StationPage.rows(of: side.contact)) {}
                    }
                }
                if isOpen {
                    answers
                    if isAskingWavelog {
                        LogbookChrome.Reason(text: Self.askingWavelogText)
                            .accessibilityIdentifier("logbook.answer.working")
                    }
                } else {
                    Text("This question was answered.")
                        .logbookFont(14)
                        .foregroundStyle(ChromeColours.textDim)
                        .accessibilityIdentifier("logbook.answered")
                }
                if let problem {
                    Text(verbatim: problem)
                        .logbookFont(14)
                        .foregroundStyle(LogbookClient.mayBeWorking.contains(problem) ? ChromeColours.text : ConnectChrome.badText)
                        .fixedSize(horizontal: false, vertical: true)
                        .accessibilityIdentifier("logbook.answer.problem")
                }
            }
            .padding(16)
        }
        .logbookSharpTop()
        .background(ConnectChrome.sheetFill.ignoresSafeArea())
        .environment(\.colorScheme, .dark)
        .workspacePresentationRoot()
        .presentationDragIndicator(.visible)
        .task(id: model.client.revision) { await read() }
    }

    private var title: String {
        switch question.kind {
        case .sameContact: "Is this the same contact?"
        case .bothChanged: "Which one is right?"
        case .goneFromWavelog:
            question.isCorrected ? "Different in Wavelog now" : question.isRefilled ? "Is this the same Wavelog?" : question.count > 1 ? "Gone from Wavelog" : "Deleted in Wavelog"
        }
    }

    /// The contact in short.
    private func who(_ contact: LogContact) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            LogbookChrome.Side {
                Text(verbatim: contact.call)
                    .logbookFont(20, .bold, .monospaced)
                    .foregroundStyle(ConnectChrome.codeText)
                if !contact.band.isEmpty {
                    LogbookChrome.BandPill(band: contact.band)
                }
                Text(verbatim: LogbookText.mode(contact))
                    .logbookFont(14)
                    .foregroundStyle(ChromeColours.textDim)
            }
            Text(verbatim: ["\(LogbookText.when(contact.madeAt)) UTC", contact.name].filter { !$0.isEmpty }.joined(separator: " \u{00B7} "))
                .logbookFont(14)
                .foregroundStyle(ChromeColours.textDim)
        }
        .accessibilityElement(children: .combine)
    }

    /// Some of the callsigns of a question about many contacts.
    @ViewBuilder
    private var many: some View {
        let calls = question.calls.isEmpty ? sides.map(\.contact.call) : question.calls
        if !calls.isEmpty {
            Text(verbatim: calls.joined(separator: ", ")
                + (question.count > calls.count ? " and \(question.count - calls.count) more" : ""))
                .logbookFont(14, .regular, .monospaced)
                .foregroundStyle(ConnectChrome.codeText)
                .fixedSize(horizontal: false, vertical: true)
                .accessibilityIdentifier("logbook.question.calls")
        }
    }

    private var explanation: String {
        switch question.kind {
        case .sameContact:
            "Two devices logged it within 10 minutes. Keeping one fills its blanks from the other, which moves to Deleted."
        case .bothChanged:
            "It was changed in both places. Choose the right one on each line."
        case .goneFromWavelog where question.count > 1 || question.isRefilled:
            words
        case .goneFromWavelog:
            "It is still on the Core. Nothing is removed until you answer."
        }
    }

    /// A question about many comes with the Core's own words.
    private var words: String {
        let said = question.details["words"]?.text ?? ""
        if question.isCorrected {
            return LogbookText.question(question).title + " That is a lot at once. You may have corrected them in Wavelog, "
                + "or an older backup of Wavelog was restored. Nothing was changed in either log, and nothing is sent to Wavelog "
                + "until you answer. A backup is made before anything is changed here."
        }
        if question.isRefilled {
            return said.isEmpty ? "Many contacts are different in Wavelog at once. Check Wavelog first. Nothing is sent until you answer." : said
        }
        return (said.isEmpty ? "\(question.count) contacts are gone from Wavelog at once. Check Wavelog first." : said)
            + " Nothing is removed here until you answer."
    }

    @ViewBuilder
    private var answers: some View {
        switch question.kind {
        case .sameContact:
            press("Yes, keep one", .keepOne, look: .glass, reason: nil)
            press("No, keep both", .keepBoth, reason: model.reason)
        case .goneFromWavelog where question.isCorrected:
            press("Use Wavelog's details here", .useWavelog, reason: nil)
            press("Compare both logs again", .firstLook, reason: model.reason)
        case .goneFromWavelog where question.isRefilled:
            // Nothing can be deleted for this one, so there is one answer.
            press("Keep my contacts, and look at both logs again", .firstLook, reason: model.reason)
        case .goneFromWavelog:
            let them = question.count > 1 ? "them" : "it"
            press("Keep \(them), and put \(them) back in Wavelog", .putBack, reason: nil)
            press("Delete \(them) here too", .deleteHere, look: .danger, reason: model.reason)
        case .bothChanged:
            let left = question.lines.count { picks[$0.field] == nil }
            press(left == 0 ? "Save to both logs" : left == 1 ? "1 line left to pick" : "\(left) lines left to pick", .merge,
                  look: .litGreen, ready: left == 0 && !question.lines.isEmpty,
                  reason: model.reason ?? (question.lines.isEmpty ? Self.noLinesReason : nil))
        }
    }

    /// Two answers share one reason, written under the second.
    private func press(_ title: String, _ answer: QuestionAnswer, look: WorkspaceLook = .raised, ready: Bool = true,
                       reason: String?) -> some View {
        LogbookChrome.Wide(title: title, look: look, reason: reason, busy: isAnswering || !ready || model.reason != nil,
                           identifier: "logbook.answer.\(answer.rawValue)") {
            isAnswering = true
            isAskingWavelog = answer.asksWavelog
            problem = nil
            Task {
                problem = await model.answer(question, answer, picks: picks)
                isAnswering = false
                isAskingWavelog = false
                if problem == nil {
                    dismiss()
                }
            }
        }
    }

    private func read() async {
        guard let copy = model.client.copy else {
            return
        }
        var found: [Side] = []
        // A question about very many is about Wavelog, not about each of them.
        for uid in question.contacts.prefix(3) {
            guard let contact = try? await copy.contact(uid) else {
                continue
            }
            let logged = try? await copy.history(of: uid).first { $0.action == .add }
            found.append(Side(contact: contact, loggedOn: logged.map { LogbookText.by(device: $0.device, source: $0.source) } ?? "The Core"))
        }
        let open = try? await copy.questions()
        if !Task.isCancelled {
            sides = found
            isOpen = open?.contains { $0.id == opened.id } ?? true
            if !isOpen {
                problem = nil
            }
            if let now = open?.first(where: { $0.id == opened.id }), now != question {
                // It was changed meanwhile: a line that says something else is picked again.
                let same = question.lines.filter(now.lines.contains).map(\.field)
                picks = picks.filter { same.contains($0.key) }
                newer = now
            }
        }
    }
}

/// What differs here and in Wavelog, each line with its two values to choose from.
private struct Lines: View {
    let lines: [LogQuestion.Line]
    @Binding var picks: [String: LogQuestion.Pick]

    private static let names = [
        "CALL": "Callsign", "QSO_DATE": "Date", "TIME_ON": "Time", "QSO_DATE_OFF": "End date", "TIME_OFF": "End time",
        "BAND": "Band", "FREQ": "Frequency", "MODE": "Mode", "SUBMODE": "Kind of mode", "RST_SENT": "Report sent",
        "RST_RCVD": "Report received", "NAME": "Name", "QTH": "Town", "GRIDSQUARE": "Grid", "VUCC_GRIDS": "Grids", "STATE": "State",
        "CNTY": "County", "COUNTRY": "Country", "CQZ": "CQ zone", "ITUZ": "ITU zone", "IOTA": "Island", "COMMENT": "Note",
        "NOTES": "Notes", "POTA_REF": "Park", "SOTA_REF": "Summit", "MY_POTA_REF": "Your park", "MY_SOTA_REF": "Your summit",
        "MY_GRIDSQUARE": "Your grid", "TX_PWR": "Power", "STATION_CALLSIGN": "Your callsign", "OPERATOR": "Operator",
    ]

    private static func name(_ field: String) -> String {
        names[field] ?? field.replacingOccurrences(of: "_", with: " ").capitalized
    }

    var body: some View {
        ForEach(lines) { line in
            VStack(alignment: .leading, spacing: 4) {
                LogbookChrome.Heading(text: Self.name(line.field))
                LogbookChrome.Side(alignment: .top) {
                    value(line, .ours, line.ours, "Here")
                    value(line, .theirs, line.theirs, "Wavelog")
                }
            }
        }
    }

    private func value(_ line: LogQuestion.Line, _ pick: LogQuestion.Pick, _ text: String, _ place: String) -> some View {
        let chosen = picks[line.field] == pick, said = text.trimmingCharacters(in: .whitespacesAndNewlines)
        return Button { picks[line.field] = pick } label: {
            VStack(alignment: .leading, spacing: 2) {
                HStack(spacing: 4) {
                    Text(place)
                    if chosen {
                        Image(systemName: "checkmark")
                    }
                }
                .logbookFont(12)
                .opacity(0.8)
                Text(verbatim: said.isEmpty ? "Blank" : said)
                    .logbookFont(15, .semibold)
                    .multilineTextAlignment(.leading)
            }
            .fixedSize(horizontal: false, vertical: true)
            .frame(maxWidth: .infinity, minHeight: 48, alignment: .leading)
            .padding(.horizontal, 10)
            .padding(.vertical, 4)
        }
        .buttonStyle(WorkspaceButtonStyle(chosen ? .glass : .raised))
        .accessibilityLabel("\(Self.name(line.field)), \(place): \(said.isEmpty ? "blank" : said)")
        .accessibilityAddTraits(chosen ? .isSelected : [])
        .accessibilityIdentifier("logbook.pick.\(line.field).\(pick.rawValue)")
    }
}

/// The two contacts line by line, what differs brighter.
private struct Comparison: View {
    let first: QuestionPage.Side
    let second: QuestionPage.Side

    var body: some View {
        SpotHubPage.Card {
            VStack(alignment: .leading, spacing: 10) {
                line("Logged on", first.loggedOn, second.loggedOn)
                let left = Self.values(first.contact), right = Self.values(second.contact)
                ForEach(Array(zip(left, right)), id: \.0.name) { one, other in
                    if !one.value.isEmpty || !other.value.isEmpty {
                        line(one.name, one.value, other.value)
                    }
                }
            }
            .padding(12)
        }
    }

    private static func values(_ contact: LogContact) -> [(name: String, value: String)] {
        [("Callsign", contact.call), ("Time (UTC)", LogbookText.when(contact.madeAt)),
         ("Band, mode", [contact.band, LogbookText.mode(contact)].filter { !$0.isEmpty }.joined(separator: " ")),
         ("Reports", LogbookText.reports(contact)), ("Name", contact.name), ("Grid", LogText.grid(contact.record["GRIDSQUARE"])),
         ("Note", contact.record["COMMENT"])]
    }

    private func line(_ name: String, _ one: String, _ other: String) -> some View {
        VStack(alignment: .leading, spacing: 2) {
            Text(name)
                .logbookFont(12)
                .foregroundStyle(ChromeColours.textDim)
            LogbookChrome.Side(spacing: 10, alignment: .top) {
                value(one, differs: one != other)
                value(other, differs: one != other)
            }
        }
        .accessibilityElement(children: .combine)
    }

    private func value(_ text: String, differs: Bool) -> some View {
        Text(verbatim: text.isEmpty ? "-" : text)
            .logbookFont(14, differs ? .semibold : .regular)
            .accessibilityLabel(text.isEmpty ? "Blank" : text)
            .foregroundStyle(differs ? ChromeColours.textBright : ChromeColours.textDim)
            .fixedSize(horizontal: false, vertical: true)
            .frame(maxWidth: .infinity, alignment: .leading)
    }
}
