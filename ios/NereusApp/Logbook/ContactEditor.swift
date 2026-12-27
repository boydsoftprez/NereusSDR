// NereusSDR for iOS: the Logbook's edit sheet: what can be corrected in a contact, and what of it is saved
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusModels
import SwiftUI

/// A contact as the edit sheet writes it. Only what was changed is saved,
/// so a detail another device changed meanwhile is left alone.
struct ContactDraft: Equatable {
    var call: String
    var name: String
    var date: String
    var time: String
    var mode: String
    var megahertz: String
    var sent: String
    var received: String
    var grid: String
    var town: String
    var state: String
    var note: String

    struct Problem: Error, Equatable {
        let text: String
    }

    /// The details the sheet has, by ADIF name, as it names them.
    static let names: [(field: String, name: String)] = [
        ("CALL", "Callsign"), ("NAME", "Name"), ("QSO_DATE", "Date"), ("TIME_ON", "Time"), ("FREQ", "MHz"), ("BAND", "Band"),
        ("MODE", "Mode"), ("SUBMODE", "Submode"), ("RST_SENT", "Sent"), ("RST_RCVD", "Received"), ("GRIDSQUARE", "Grid"),
        ("QTH", "Town"), ("STATE", "State"), ("COMMENT", "Note"),
    ]

    init(_ contact: LogContact) {
        let when = LogbookText.when(contact.madeAt).split(separator: " ")
        call = contact.call
        name = contact.name
        date = when.count == 2 ? String(when[0]) : ""
        time = when.count == 2 ? String(when[1]) : ""
        mode = LogbookText.mode(contact)
        megahertz = LogText.hertz(of: contact.record).map(LogbookText.megahertz) ?? ""
        sent = contact.record["RST_SENT"]
        received = contact.record["RST_RCVD"]
        grid = LogText.grid(contact.record["GRIDSQUARE"])
        town = contact.record["QTH"]
        state = contact.record["STATE"]
        note = contact.record["COMMENT"]
    }

    /// What to save, by ADIF name; empty when nothing was changed.
    func changes(from contact: LogContact) throws(Problem) -> [String: String] {
        let before = ContactDraft(contact)
        var out: [String: String] = [:]
        func trimmed(_ text: String) -> String { text.trimmingCharacters(in: .whitespacesAndNewlines) }
        func plain(_ field: String, _ path: KeyPath<ContactDraft, String>, _ spelled: (String) -> String = { $0 }) {
            let new = trimmed(self[keyPath: path])
            if new != trimmed(before[keyPath: path]) {
                out[field] = spelled(new)
            }
        }
        if trimmed(call).uppercased() != before.call {
            guard let new = LogbookModel.callsign(in: call) else {
                throw Problem(text: "Enter a callsign.")
            }
            out["CALL"] = new
        }
        if date != before.date || time != before.time {
            let day = trimmed(date).replacingOccurrences(of: "-", with: "")
            let clock = trimmed(time).replacingOccurrences(of: ":", with: "")
            guard clock.count == 4, LogTime.adif(date: day, time: clock) != nil else {
                throw Problem(text: "Enter the date as 2026-12-20 and the time as 22:33, in UTC.")
            }
            if date != before.date {
                out["QSO_DATE"] = day
            }
            if time != before.time {
                out["TIME_ON"] = clock + "00"
            }
        }
        try frequency(from: contact, before, into: &out)
        if trimmed(mode).uppercased() != before.mode {
            let new = trimmed(mode).uppercased()
            guard !new.isEmpty else {
                throw Problem(text: "Enter a mode.")
            }
            let (mode, submode) = Self.adif(mode: new)
            out["MODE"] = mode
            if submode != contact.record["SUBMODE"] {
                out["SUBMODE"] = submode
            }
        }
        plain("NAME", \.name)
        plain("RST_SENT", \.sent)
        plain("RST_RCVD", \.received)
        plain("GRIDSQUARE", \.grid, LogText.grid)
        plain("QTH", \.town)
        plain("STATE", \.state)
        plain("COMMENT", \.note)
        return out
    }

    private func frequency(from contact: LogContact, _ before: ContactDraft, into out: inout [String: String]) throws(Problem) {
        let new = megahertz.trimmingCharacters(in: .whitespacesAndNewlines).replacingOccurrences(of: ",", with: ".")
        guard new != before.megahertz else {
            return
        }
        // Without a frequency the contact keeps its band.
        guard !new.isEmpty else {
            out["FREQ"] = ""
            if contact.record["BAND"].isEmpty {
                out["BAND"] = contact.band
            }
            return
        }
        guard let hertz = LogText.hertz(of: AdifRecord(fields: ["FREQ": new])) else {
            throw Problem(text: "Enter the frequency in MHz, such as 14.250.")
        }
        let band = LogText.band(hertz: hertz)
        guard !band.isEmpty else {
            throw Problem(text: "\(LogbookText.megahertz(hertz)) MHz is not in an amateur band.")
        }
        out["FREQ"] = LogbookText.megahertz(hertz)
        if band != contact.band {
            out["BAND"] = band
        }
    }

    /// A mode as ADIF writes it: some are a submode of another.
    static func adif(mode: String) -> (mode: String, submode: String) {
        switch mode {
        case "USB", "LSB": ("SSB", mode)
        case "FT4": ("MFSK", mode)
        case "FREEDV": ("DIGITALVOICE", mode)
        default: (mode, "")
        }
    }
}

/// The edit sheet over a contact. It closes only when the change was saved.
struct ContactEditor: View {
    let model: LogbookModel
    let contact: LogContact
    @State private var draft: ContactDraft
    @State private var problem: String?
    @State private var isSaving = false
    @Environment(\.dismiss) private var dismiss

    init(model: LogbookModel, contact: LogContact) {
        self.model = model
        self.contact = contact
        _draft = State(initialValue: ContactDraft(contact))
    }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                LogbookChrome.SheetTitle(title: "Edit \(contact.call)") { dismiss() }
                pair { field("Callsign", \.call, "call", caps: .characters) } _: { field("Name", \.name, "name", caps: .words) }
                pair { field("Date (UTC)", \.date, "date") } _: { field("Time (UTC)", \.time, "time") }
                pair { field("MHz", \.megahertz, "mhz") } _: { field("Mode", \.mode, "mode", caps: .characters) }
                pair { field("Sent", \.sent, "sent") } _: { field("Rcvd", \.received, "received") }
                pair { field("Grid", \.grid, "grid", caps: .characters) } _: { field("State", \.state, "state", caps: .characters) }
                field("Town", \.town, "town", caps: .words)
                field("Note", \.note, "note", caps: .sentences)
                if let problem {
                    Text(verbatim: problem)
                        .logbookFont(14)
                        .foregroundStyle(ConnectChrome.badText)
                        .fixedSize(horizontal: false, vertical: true)
                        .accessibilityIdentifier("logbook.edit.problem")
                }
                LogbookChrome.Wide(title: "Save", look: .litGreen, busy: isSaving, identifier: "logbook.edit.save", action: save)
            }
            .padding(16)
        }
        .scrollDismissesKeyboard(.interactively)
        .logbookSharpTop()
        .background(ConnectChrome.sheetFill.ignoresSafeArea())
        .environment(\.colorScheme, .dark)
        .workspacePresentationRoot()
        .presentationDragIndicator(.visible)
        // Close and Save end an edit; a pull down does not throw away what was typed.
        .interactiveDismissDisabled(draft != ContactDraft(contact))
    }

    private func pair(@ViewBuilder _ first: @escaping () -> some View,
                      @ViewBuilder _ second: @escaping () -> some View) -> some View {
        LogbookChrome.Side(spacing: 10, alignment: .top) {
            first()
            second()
        }
    }

    private func field(_ name: String, _ path: WritableKeyPath<ContactDraft, String>, _ id: String,
                       caps: TextInputAutocapitalization = .never) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(name)
                .logbookFont(13)
                .foregroundStyle(ChromeColours.textDim)
                .accessibilityHidden(true)
            TextField("", text: Binding { draft[keyPath: path] } set: { draft[keyPath: path] = $0 })
                .logbookFont(16)
                .foregroundStyle(ChromeColours.text)
                .textInputAutocapitalization(caps)
                .autocorrectionDisabled()
                .padding(.horizontal, 10)
                .frame(minHeight: 44)
                .workspaceInset()
                .accessibilityLabel(name)
                .accessibilityIdentifier("logbook.edit.\(id)")
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    private func save() {
        do {
            let fields = try draft.changes(from: contact)
            guard !fields.isEmpty else {
                dismiss()
                return
            }
            isSaving = true
            Task {
                problem = await model.edit(contact, fields, title: "Edited \(contact.call)")
                isSaving = false
                if problem == nil {
                    dismiss()
                }
            }
        } catch {
            problem = error.text
        }
    }
}
