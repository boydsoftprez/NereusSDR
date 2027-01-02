// NereusSDR for iOS: the Core's reports to the HamDV map: its state, settings, status message and requests
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-31: New (R-DV-14). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Combine
import Foundation
import NereusMirror
import os

/// The HamDV map on the phone (R-DV-14). The Core holds the connection, the
/// settings and the list of what it sent, so every device shows the same;
/// this model shows them and asks the Core to start, stop, turn Auto-Start
/// on or off and save the status message. The phone itself never connects
/// to the map: only a tap on Open the map opens its website, in the browser.
@MainActor
final class HamDVReporterModel: ObservableObject {
    // MARK: Words

    static let olderCoreReason = SpotsModel.hamDvReason
    static let notConnectedReason = SpotsModel.notConnectedReason
    static let identityReason = "Enter your callsign and grid square in Spot Hub first."
    static let notice = "The map is public. It shows your callsign, grid, frequency, message and who you hear, "
        + "while a slice is in NORA V2, PACE V1 or MONDRIAN."
    static let receiveOnlyTitle = "Show me as receive only"
    static let receiveOnlyDetail = "The map lists this station as receive only and never shows it transmitting. "
        + "You can still transmit."
    static let server = "hamdv.rfcake.com"
    static let website = URL(string: "https://hamdv.rfcake.com/")!

    // MARK: State

    /// The Core's connection; nil from a Core that does not report to the map.
    @Published private(set) var station: HamDVStation?
    /// The phone is connected to the Core.
    @Published private(set) var connected = false
    /// The callsign and grid square the Core reports with.
    @Published private(set) var callsign = ""
    @Published private(set) var gridSquare = ""
    /// The Core's words for a request it refused.
    @Published var note: String?
    /// The message as typed here and not saved; nil shows the Core's. A
    /// change of the Core's message does not touch it.
    @Published private(set) var draft: String?
    /// The message last sent, until the Core shows it or refuses it.
    private var saving: String?
    /// The message as it was before a line break arrived in it.
    private var beforeBreak: String?

    static let logger = Logger(subsystem: "NereusSDR", category: "hamdv")

    private let commands: CommandClient?
    private var watches: Set<AnyCancellable> = []

    init(mirror: MirrorStore, commands: CommandClient?, spots: SpotsModel) {
        self.commands = commands
        spots.$hamDv.sink { [weak self] station in
            self?.station = station
            self?.settleDraft()
        }.store(in: &watches)
        // The callsign and grid square are the ones FreeDV Reporter uses.
        spots.$stationSettings.sink { [weak self] settings in
            func first(_ keys: [String]) -> String {
                keys.lazy.map { (settings[$0] ?? "").trimmingCharacters(in: .whitespaces) }.first { !$0.isEmpty } ?? ""
            }
            self?.callsign = first(FreeDVReporterModel.callsignKeys)
            self?.gridSquare = first(FreeDVReporterModel.gridKeys)
        }.store(in: &watches)
        mirror.$isSnapshotComplete.combineLatest(mirror.$isStale).sink { [weak self] complete, stale in
            self?.connected = complete && !stale
        }.store(in: &watches)
    }

    // MARK: Reading

    /// Why nothing on the page can reach the Core, or nil.
    var coreReason: String? {
        if !connected {
            return Self.notConnectedReason
        }
        return station == nil ? Self.olderCoreReason : nil
    }

    /// Started at the Core, whatever it is doing now: the button reads Stop.
    var running: Bool {
        (station?.state ?? .off) != .off
    }

    /// Why Start, or Stop while it runs, can't be pressed, or nil.
    var runReason: String? {
        if let coreReason {
            return coreReason
        }
        return !running && (callsign.isEmpty || gridSquare.isEmpty) ? Self.identityReason : nil
    }

    /// Why the receive only choice can't be changed: a Core at version 1 has the rest of the page without it.
    var receiveOnlyReason: String? {
        coreReason ?? (station?.receiveOnly == nil ? Self.olderCoreReason : nil)
    }

    /// The header's words: the state, then the Core's words or the server.
    var headerWords: (title: String, detail: String) {
        if let coreReason {
            return (connected ? "Not running" : "Not connected", coreReason)
        }
        let text = station?.text ?? ""
        switch station?.state ?? .off {
        case .connected:
            return ("Connected", Self.server)
        case .connecting:
            return ("Connecting", text.isEmpty || text == "Connecting" ? Self.server : text)
        case .waiting:
            return ("Waiting", text)
        case .error:
            return ("Error", text.isEmpty ? "The connection stopped with an error." : text)
        case .off:
            if let runReason {
                return ("Stopped", runReason)
            }
            return ("Stopped", text.isEmpty || text == "Stopped" ? "Not connected to \(Self.server)" : text)
        }
    }

    /// "KG4VCF · EM75", or what is not set.
    var identity: String {
        [callsign.isEmpty ? "Callsign not set" : callsign,
         gridSquare.isEmpty ? "grid square not set" : gridSquare].joined(separator: " \u{00B7} ")
    }

    // MARK: The status message

    /// The message as the field shows it: what is typed here, else the Core's.
    var messageText: String {
        draft ?? station?.message ?? ""
    }

    private var messageLength: Int {
        messageText.trimmingCharacters(in: .whitespacesAndNewlines).utf16.count
    }

    var messageTooLong: Bool {
        messageLength > HamDVStation.messageLimit
    }

    /// The line under the field.
    var messageDetail: String {
        let limit = HamDVStation.messageLimit
        if messageTooLong {
            return "Shorten it to \(limit) characters to save it. It has \(messageLength)."
        }
        return draft == nil ? "Up to \(limit) characters" : "Not saved. \(messageLength) of \(limit) characters"
    }

    func typeMessage(_ text: String) {
        guard text != messageText else {
            return
        }
        if text.rangeOfCharacter(from: .newlines) != nil, beforeBreak == nil {
            beforeBreak = messageText
        }
        draft = text == station?.message ? nil : text
    }

    /// Puts the message back on one line after a line break arrived in it. A pasted text's lines are
    /// joined; Return adds a line break and nothing else, and saves. True when it was Return.
    @discardableResult
    func joinLines() -> Bool {
        guard let before = beforeBreak else {
            return false
        }
        let lines = messageText.components(separatedBy: .newlines)
        let pressed = lines.joined() == before
        typeMessage(pressed ? before : lines.joined(separator: " "))
        beforeBreak = nil
        if pressed {
            saveMessage()
        }
        return pressed
    }

    /// Saves the message at the Core (empty clears it). What is typed stays until the Core shows it.
    func saveMessage() {
        if let coreReason {
            note = coreReason
            return
        }
        guard !messageTooLong else {
            return
        }
        let text = HamDVStation.cutMessage(messageText)
        saving = text
        send(HamDVStation.setMessageVerb, [CommandArgument(name: "text", value: .text(text))]) { [weak self] accepted in
            guard let self else {
                return
            }
            if accepted {
                settleDraft()
            } else if saving == text {
                saving = nil
            }
        }
    }

    /// Drops what was typed once the Core has that message, unless more was typed since.
    private func settleDraft() {
        guard let saving, station?.message == saving else {
            return
        }
        if let draft, HamDVStation.cutMessage(draft) == saving {
            self.draft = nil
        }
        self.saving = nil
    }

    // MARK: The Core's requests

    func setRunning(_ on: Bool) {
        if let reason = on ? runReason : coreReason {
            note = reason
            return
        }
        send(on ? HamDVStation.startVerb : HamDVStation.stopVerb, [])
    }

    func setAutoStart(_ on: Bool) {
        if let coreReason {
            note = coreReason
            return
        }
        send(HamDVStation.setAutoStartVerb, [CommandArgument(name: "on", value: .bool(on))])
    }

    func setReceiveOnly(_ on: Bool) {
        if let receiveOnlyReason {
            note = receiveOnlyReason
            return
        }
        send(HamDVStation.setReceiveOnlyVerb, [CommandArgument(name: "on", value: .bool(on))])
    }

    private func send(_ verb: String, _ arguments: [CommandArgument],
                      answered: (@MainActor (_ accepted: Bool) -> Void)? = nil) {
        guard let commands else {
            answered?(false)
            return
        }
        Task { [weak self] in
            do {
                let result = try await commands.invoke(verb, arguments: arguments, timeout: .seconds(5))
                self?.note = result.accepted || result.reason.isEmpty ? nil : result.reason
                answered?(result.accepted)
            } catch {
                self?.note = PropertyWriteOutcome.notConfirmed.reason
                answered?(false)
                Self.logger.info("A \(verb, privacy: .public) request had no answer from the Core")
            }
        }
    }
}
