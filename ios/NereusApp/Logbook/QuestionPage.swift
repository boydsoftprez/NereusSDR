// NereusSDR for iOS: a question about the log that only the operator can answer, opened by pressing the line that asks
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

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
    let question: LogQuestion
    @State private var sides: [Side] = []
    @State private var isOpen = true
    @State private var isAnswering = false
    @State private var problem: String?
    @Environment(\.dismiss) private var dismiss

    init(model: LogbookModel, question: LogQuestion) {
        self.model = model
        self.question = question
    }

    static let onComputerReason = "This app cannot show the two versions yet. Answer it in the Logbook on a computer."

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
                } else {
                    Text("This question was answered.")
                        .logbookFont(14)
                        .foregroundStyle(ChromeColours.textDim)
                        .accessibilityIdentifier("logbook.answered")
                }
                if let problem {
                    Text(verbatim: problem)
                        .logbookFont(14)
                        .foregroundStyle(ConnectChrome.badText)
                        .fixedSize(horizontal: false, vertical: true)
                        .accessibilityIdentifier("logbook.answer.problem")
                }
            }
            .padding(16)
        }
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
        case .goneFromWavelog: "Deleted in Wavelog"
        }
    }

    private var explanation: String {
        switch question.kind {
        case .sameContact:
            "Two devices logged it within 10 minutes. Keeping one fills its blanks from the other, which moves to Deleted."
        case .bothChanged:
            LogbookText.question(question).title
        case .goneFromWavelog:
            question.contacts.count > 1
                ? "\(question.contacts.count) contacts are gone from Wavelog at once. Check Wavelog first. Nothing is removed here until you answer."
                : "It is still on the Core. Nothing is removed until you answer."
        }
    }

    @ViewBuilder
    private var answers: some View {
        switch question.kind {
        case .sameContact:
            press("Yes, keep one", .keepOne, look: .glass, reason: nil)
            press("No, keep both", .keepBoth, reason: model.reason)
        case .goneFromWavelog:
            press("Keep it, and put it back in Wavelog", .putBack, reason: nil)
            press("Delete it here too", .deleteHere, look: .danger, reason: model.reason)
        case .bothChanged:
            LogbookChrome.Wide(title: "Choose", reason: Self.onComputerReason, identifier: "logbook.answer.choose") {}
        }
    }

    /// Two answers share one reason, written under the second.
    private func press(_ title: String, _ answer: QuestionAnswer, look: WorkspaceLook = .raised, reason: String?) -> some View {
        LogbookChrome.Wide(title: title, look: look, reason: reason, busy: isAnswering || model.reason != nil,
                           identifier: "logbook.answer.\(answer.rawValue)") {
            isAnswering = true
            Task {
                problem = await model.answer(question, answer)
                isAnswering = false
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
        let open = (try? await copy.questions())?.contains { $0.id == question.id } ?? true
        if !Task.isCancelled {
            sides = found
            isOpen = open
        }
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
