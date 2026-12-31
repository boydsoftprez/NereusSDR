// NereusSDR for iOS: the entry form, in a sheet or on the iPad's radio screen: a contact as it is typed, what QRZ and the log add to it, and PTT in reach
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import Observation
import SwiftUI
import UIKit

/// The contact being typed (design section 9.2). Kept by the app, so what
/// was typed is still there when the sheet is closed and opened again. It
/// saves through ``LogbookModel/save(_:detailsLater:)`` and has no way to the transmitter.
@MainActor
@Observable
final class EntryModel {
    /// What the radio says a contact made now is on.
    struct Radio: Equatable {
        /// What it transmits on, XIT included.
        var hertz: Int64
        /// The Core's name for the mode, `LSB`.
        var mode: String
        /// Where the slice it listens to is, RIT left out, when that is another frequency.
        var receives: Int64?
        /// What it listens on, RIT included, when that is another frequency.
        var heard: Int64?
        /// The mode it listens in, when that is another one.
        var heardMode: String?

        /// What a station that is heard now is on.
        var heardOn: Radio { Radio(hertz: heard ?? hertz, mode: heardMode ?? mode) }

        /// Of the slice that transmits and the one that is listened to.
        init(sending: BandSlicesModel.Entry, listening: BandSlicesModel.Entry) {
            hertz = Int64((sending.slice.frequencyHz + sending.xitHz).rounded())
            mode = sending.modeLabel
            let receives = Int64(listening.slice.frequencyHz.rounded())
            self.receives = receives == hertz ? nil : receives
            let heard = Int64((listening.slice.frequencyHz + listening.ritHz).rounded())
            self.heard = heard == hertz ? nil : heard
            heardMode = listening.modeLabel == mode ? nil : listening.modeLabel
        }

        init(hertz: Int64, mode: String) {
            (self.hertz, self.mode) = (hertz, mode)
        }
    }

    /// What a contact is saved with.
    struct Tuned: Equatable {
        var hertz: Int64?
        var band: String
        /// As it is written on the sheet, `LSB` or `FT8`.
        var mode: String
    }

    struct Problem: Error, Equatable {
        let text: String
    }

    static let otherModes = ["USB", "LSB", "CW", "FM", "AM", "FT8", "FT4", "RTTY"]
    static let dataModes = ["FT8", "FT4", "RTTY", "PSK31"]
    static let noRadioReason = "There is no radio to read now."

    let logbook: LogbookModel
    let settings: PhoneSettings
    let place: PhonePlace
    let nearby: NearbyPlaces?
    private let activations: ActivationModel?
    @ObservationIgnored let radio: () -> Radio?
    @ObservationIgnored private let now: () -> Date
    /// How long the typing rests before QRZ is asked.
    @ObservationIgnored private let rest: Duration

    var call = ""
    /// Nil leaves the usual report for the mode.
    private var typedSent: String?
    private var typedReceived: String?
    /// Nil leaves what QRZ has.
    private var typedName: String?
    private var typedGrid: String?
    var reference = ""
    /// Nil leaves the mode's name where the log has none for the mode (``modeNote``).
    private var typedNote: String?

    /// The contact was made on a radio the Core does not run.
    private(set) var usesOther = false
    /// It is another radio only because there was none to read, not by choice.
    /// What is typed about the other radio makes it one by choice.
    @ObservationIgnored private var hadNoRadio = false
    var otherBand = "" { didSet { hadNoRadio = false } }
    var otherMegahertz = "" {
        didSet {
            hadNoRadio = false
            if let hertz = Self.hertz(otherMegahertz) {
                let band = LogText.band(hertz: hertz)
                if !band.isEmpty {
                    otherBand = band
                }
            }
        }
    }
    var otherMode = "USB" { didSet { hadNoRadio = false } }
    /// Which data mode a contact is in, for a radio that only says DIGU.
    var dataMode = ""
    /// Logged from this phone's own grid; nil follows the setting.
    var chosenFromPhone: Bool?

    private(set) var station: LogbookModel.Station?
    private(set) var problem: String?
    /// The contact just logged, with its Undo, for a few seconds (``LogMessageBar``).
    var message: LogMessage? { said.flatMap { $0.core == logbook.core ? $0 : nil } }
    private var said: LogMessage?
    @ObservationIgnored private var fading: Task<Void, Never>?
    /// How long the message stays; longer while VoiceOver reads the screen.
    @ObservationIgnored var messageTime: Duration = .seconds(5)
    /// The radio screen has no room for the message while the transmit meters
    /// are there; its time starts once it is seen again.
    @ObservationIgnored var messageIsOutOfSight = false
    /// What ``station`` was read for.
    @ObservationIgnored private var readFor = ""
    private(set) var isSaving = false
    /// A field of the iPad's Log panel or card has the typing: the radio
    /// screen then stays where it is under the keyboard.
    private(set) var isTyping = false

    init(logbook: LogbookModel, settings: PhoneSettings, place: PhonePlace, nearby: NearbyPlaces? = nil,
         activations: ActivationModel? = nil, rest: Duration = .milliseconds(450),
         now: @escaping () -> Date = { Date() }, radio: @escaping () -> Radio?) {
        self.nearby = nearby
        self.activations = activations
        self.logbook = logbook
        self.settings = settings
        self.place = place
        self.rest = rest
        self.now = now
        self.radio = radio
    }

    // MARK: Log again

    /// The station Log again was pressed for while another contact was half typed, which stayed.
    private(set) var passedOver: String?
    /// The callsign Log again put in; alone it is nothing typed.
    @ObservationIgnored private var started: String?

    /// A new contact with a station that is known. What is half typed stays, as it does when the form closes and opens.
    func start(with callsign: String) {
        let station = Self.plain(callsign)
        if Self.plain(call) == station, !station.isEmpty {
            passedOver = nil
        } else if hasDetails || (!call.isEmpty && call != started) {
            passedOver = station
        } else {
            use(station)
        }
    }

    /// Clears what is typed for a station.
    func use(_ callsign: String) {
        clear()
        (call, started) = (callsign, callsign)
    }

    private static func plain(_ call: String) -> String { call.trimmingCharacters(in: .whitespacesAndNewlines).uppercased() }

    // MARK: On what

    /// The radio's mode as a contact has it; nil where the radio does not say, as in DIGU.
    nonisolated static func contactMode(_ radio: String) -> String? {
        switch radio.uppercased() {
        case "USB", "LSB": radio.uppercased()
        case "CW", "CWL", "CWU": "CW"
        case "FM", "NFM", "WFM": "FM"
        case "AM", "SAM": "AM"
        case "DSB": "SSB"
        case "RADE-U", "RADE-L", "RADE2-U", "RADE2-L": "FREEDV"
        // ADIF has no name for any of them: the note says which (``modeNote``).
        case "NORA2", "PACE", "MONDRIAN": "DIGITALVOICE"
        default: nil
        }
    }

    /// The note of a contact in a mode ADIF has no name for, as the desktop
    /// writes it (ContactInProgress.cpp); empty in the others and on another radio.
    private var modeNote: String {
        switch usesOther ? nil : radio()?.mode.uppercased() {
        case "NORA2": "NORA V2"
        case "PACE": "PACE V1"
        case "MONDRIAN": "MONDRIAN 1"
        default: ""
        }
    }

    private static func hertz(_ megahertz: String) -> Int64? {
        let text = megahertz.trimmingCharacters(in: .whitespacesAndNewlines).replacingOccurrences(of: ",", with: ".")
        return text.isEmpty ? nil : LogText.hertz(of: AdifRecord(fields: ["FREQ": text]))
    }

    /// The contact's frequency, band and mode as they stand; a mode or band not known yet is empty.
    var tuned: Tuned {
        if usesOther {
            return Tuned(hertz: Self.hertz(otherMegahertz), band: otherBand, mode: otherMode)
        }
        guard let radio = radio() else {
            return Tuned(hertz: nil, band: "", mode: "")
        }
        return Tuned(hertz: radio.hertz, band: LogText.band(hertz: radio.hertz), mode: Self.contactMode(radio.mode) ?? dataMode)
    }

    /// The radio is in a data mode it cannot name.
    var asksDataMode: Bool {
        !usesOther && radio().map { Self.contactMode($0.mode) == nil } ?? false
    }

    /// "7.236.400 LSB", for the button that changes it.
    var tunedText: String {
        if usesOther {
            let place = Self.hertz(otherMegahertz).map { LogbookText.megahertz($0) } ?? otherBand
            return place.isEmpty ? "Set the band" : "\(place) \(otherMode)"
        }
        guard let radio = radio() else {
            return "Set the band"
        }
        let digits = String(1_000_000_000 + radio.hertz % 1_000_000_000).suffix(6)
        return "\(radio.hertz / 1_000_000).\(digits.prefix(3)).\(digits.suffix(3)) \(radio.mode)"
    }

    func choose(other: Bool) {
        usesOther = other
        hadNoRadio = false
    }

    /// Sets the band by hand; a frequency in another one goes.
    func chooseBand(_ band: String) {
        otherBand = band
        if let hertz = Self.hertz(otherMegahertz), LogText.band(hertz: hertz) != band {
            otherMegahertz = ""
        }
    }

    // MARK: From where

    /// What this device is called.
    var here: String { settings.isPad ? "iPad" : "phone" }

    var fromPhone: Bool { settings.logFromHere && (chosenFromPhone ?? true) }

    /// The own grid of the park or summit that is activated, or "" where none
    /// was given; nil without an activation.
    private var activationGrid: String? {
        activations.flatMap { $0.running.isEmpty ? nil : LogText.grid($0.fields["MY_GRIDSQUARE"] ?? "") }
    }

    /// "From Home · FN31".
    var fromText: String {
        if let there = activationGrid, !fromPhone || !there.isEmpty {
            return "From \(activating.first ?? "") \u{00B7} \(there.isEmpty ? "no grid" : there)"
        }
        guard fromPhone else {
            let home = LogText.grid(logbook.stationGrid())
            return home.isEmpty ? "From Home" : "From Home \u{00B7} \(home)"
        }
        return "From this \(here) \u{00B7} \(place.grid ?? (place.isFinding ? "finding the grid" : "no grid"))"
    }

    /// The parks and summits being activated, which the contact is marked with.
    var activating: [String] { activations?.running.flatMap { LogActivations.places(in: $0.reference) } ?? [] }

    /// Reads where the phone is, only when a setting that needs it is on.
    func findPlace() async {
        guard settings.logFromHere || settings.logSuggestNearby else {
            return
        }
        await place.find()
        await nearby?.refresh()
    }

    // MARK: Who

    var typedCall: String? { LogbookModel.callsign(in: call) }
    /// Why nothing can be logged or spotted yet, or nil: there is no callsign.
    var missing: String? { typedCall == nil ? "Enter a callsign." : nil }
    private var record: StationRecord? { typedCall.flatMap(logbook.record) }
    private func known(_ text: String?) -> String { text?.trimmingCharacters(in: .whitespacesAndNewlines) ?? "" }

    var name: String {
        get { typedName ?? known(record?.name) }
        set { typedName = newValue }
    }

    var grid: String {
        get { typedGrid ?? LogText.grid(known(record?.grid)) }
        set { typedGrid = newValue }
    }

    var note: String {
        get { typedNote ?? modeNote }
        set {
            // A field writes back what it shows; only a change is typed.
            if newValue != note {
                typedNote = newValue
            }
        }
    }

    /// What is shown came from QRZ and was not typed.
    var nameIsFromQrz: Bool { typedName == nil && !name.isEmpty }
    var gridIsFromQrz: Bool { typedGrid == nil && !grid.isEmpty }

    var usualReport: String {
        switch LogText.modeGroup(tuned.mode) {
        case "CW": "599"
        case "PHONE": "59"
        default: ""
        }
    }

    var sent: String {
        get { typedSent ?? usualReport }
        set { typedSent = newValue }
    }

    var received: String {
        get { typedReceived ?? usualReport }
        set { typedReceived = newValue }
    }

    /// Moves when what is known of the callsign must be read again.
    var lookKey: String {
        let tuned = tuned
        return "\(typedCall ?? "")|\(tuned.band)|\(LogText.modeGroup(tuned.mode))|\(logbook.client.revision)|\(logbook.reason ?? "")"
    }

    /// Reads what the log says of the callsign at once, and asks QRZ when the typing rests.
    func look() async {
        guard let call = typedCall else {
            station = nil
            return
        }
        let tuned = tuned, asked = "\(call)|\(tuned.band)|\(LogText.modeGroup(tuned.mode))"
        let read = await logbook.station(call, contact: nil, band: tuned.band, modeGroup: LogText.modeGroup(tuned.mode))
        guard !Task.isCancelled else {
            return
        }
        station = read
        readFor = asked
        if logbook.reason == nil, logbook.record(call) == nil {
            try? await Task.sleep(for: rest)
            guard !Task.isCancelled else {
                return
            }
            // In a task of its own: the next letter must not cut the answer off.
            await Task { await logbook.lookUp(call) }.value
        }
    }

    /// The main prefix of the country in ``placeText``, for its flag.
    var placeCountry: String { station?.status.place.prefix ?? "" }

    /// Town, state and country, as far as they are known.
    var placeText: String {
        let earlier = station?.earlier.first?.record
        let country = known(station?.status.place.country).isEmpty ? known(record?.country) : known(station?.status.place.country)
        let town = known(record?.city).isEmpty ? known(earlier?["QTH"]) : known(record?.city)
        return [town, known(record?.state), country].filter { !$0.isEmpty }.joined(separator: ", ")
    }

    var path: LogPath? {
        guard let call = typedCall, let station else {
            return nil
        }
        return logbook.path(to: call, station)
    }

    /// Why nothing comes from QRZ; nil when it does or nothing is typed yet.
    var lookupNote: String? {
        guard let call = typedCall else {
            return nil
        }
        if let reason = logbook.reason {
            return "\(reason)\(reason.hasSuffix(".") ? "" : ".") The contact is saved on this \(here), and QRZ fills in the rest later."
        }
        return switch logbook.lookups[call] {
        case .asking: "Asking QRZ\u{2026}"
        case .unknown: "QRZ does not have \(call)."
        case .failed(let reason): reason
        case .found, nil: nil
        }
    }

    // MARK: Logging

    /// The contact as it would be saved now.
    func fields() throws(Problem) -> [String: String] {
        guard let call = typedCall else {
            throw Problem(text: "Enter a callsign.")
        }
        let tuned = tuned
        if usesOther, !otherMegahertz.trimmingCharacters(in: .whitespaces).isEmpty, tuned.hertz == nil {
            throw Problem(text: "Enter the frequency in MHz, such as 14.250.")
        }
        if let hertz = tuned.hertz, LogText.band(hertz: hertz).isEmpty {
            throw Problem(text: "\(LogbookText.megahertz(hertz)) MHz is not in an amateur band.")
        }
        guard !tuned.band.isEmpty else {
            throw Problem(text: "Set the band and mode first.")
        }
        guard !tuned.mode.isEmpty else {
            throw Problem(text: "Choose the mode of this contact.")
        }
        let grid = LogText.grid(grid)
        guard grid.isEmpty || LogPath.Point(grid: grid) != nil else {
            throw Problem(text: "Enter their grid as FN31 or FN31pr.")
        }
        // An activation is somewhere else than Home, also where its grid was not given.
        let there = activationGrid
        let here = fromPhone ? place.grid ?? "" : there == nil ? LogText.grid(logbook.stationGrid()) : ""
        if fromPhone, here.isEmpty, there ?? "" == "" {
            throw Problem(text: "This \(self.here)'s grid is not known. Choose Home, or try again.")
        }
        // A slice on another band is one the operator also listens to, and not where this station is; RIT alone is no split.
        let receives = usesOther ? nil : radio()?.receives.flatMap { LogText.band(hertz: $0) == tuned.band ? $0 : nil }
        let stamp = LogTime.text(now()), clock = stamp.dropFirst(11).prefix(8)
        let (mode, submode) = ContactDraft.adif(mode: tuned.mode)
        var out = ["CALL": call, "QSO_DATE": stamp.prefix(10).replacingOccurrences(of: "-", with: ""),
                   "TIME_ON": clock.replacingOccurrences(of: ":", with: ""), "BAND": tuned.band, "MODE": mode,
                   "SUBMODE": submode, "FREQ": tuned.hertz.map(LogbookText.megahertz) ?? "",
                   "FREQ_RX": receives.map(LogbookText.megahertz) ?? "", "STATION_CALLSIGN": activations?.call ?? "", "RST_SENT": sent,
                   "RST_RCVD": received, "NAME": name, "GRIDSQUARE": grid, "QTH": known(record?.city),
                   "STATE": known(record?.state), "COMMENT": note, "MY_GRIDSQUARE": here]
        out.merge(try Self.reference(reference)) { _, new in new }
        out.merge(activations?.fields ?? [:]) { _, new in new }
        return out.mapValues { $0.trimmingCharacters(in: .whitespacesAndNewlines) }.filter { !$0.value.isEmpty }
    }

    /// Their park or summit, by its ADIF name.
    nonisolated static func reference(_ text: String) throws(Problem) -> [String: String] {
        let code = text.trimmingCharacters(in: .whitespacesAndNewlines).uppercased()
        if code.isEmpty {
            return [:]
        }
        if code.wholeMatch(of: /[A-Z0-9]{1,4}-[0-9]{4,5}/) != nil {
            return ["POTA_REF": code]
        }
        if code.wholeMatch(of: /[A-Z0-9]{1,3}\/[A-Z]{2}-[0-9]{3}/) != nil {
            return ["SOTA_REF": code]
        }
        throw Problem(text: "Enter a park such as US-1234, or a summit such as W4C/EM-001.")
    }

    /// Saves the contact; true when it was saved.
    func log() async -> Bool {
        guard !isSaving else {
            return false
        }
        isSaving = true
        defer { isSaving = false }
        if fromPhone {
            // It may have moved since the form opened.
            await place.freshen()
        }
        do {
            let fields = try fields()
            let call = fields["CALL"] ?? ""
            problem = nil
            // QRZ may still be answering: what it knows then follows.
            let uid = UUID(), set = ChangeSet(title: "Logged \(call)", ContactChange(uid: uid, action: .add, fields: fields))
            let band = fields["BAND"] ?? "", new = readFor == "\(call)|\(band)|\(LogText.modeGroup(tuned.mode))" ? newText : nil
            try await logbook.save(set, detailsLater: logbook.reason == nil && record == nil && logbook.lookups[call] != .unknown,
                                   held: true)
            clear()
            let waits = logbook.reason.map { "\($0), it waits on this \(here)" }
            show(LogMessage(group: set.group, contact: uid, call: call, core: logbook.core,
                            text: ["Logged \(call) on \(band)", new, waits].compactMap { $0 }.joined(separator: " \u{00B7} ")))
            return true
        } catch let failure as Problem {
            problem = failure.text
        } catch {
            problem = LogbookModel.words(error)
        }
        return false
    }

    /// What is new about the station that is typed, or nil.
    var newText: String? {
        guard let status = station?.status else {
            return nil
        }
        return status.newCountry ? "New country" : status.newBand ? "New on this band" : status.newMode ? "New in this mode" : nil
    }

    // MARK: The message, and its Undo

    private func show(_ message: LogMessage) {
        fading?.cancel()
        if let before = said, before.contact != message.contact {
            logbook.letGo(before.contact)
        }
        said = message
        AccessibilityNotification.Announcement(message.text).post()
        guard message.kind != .refused else {
            return
        }
        let time = UIAccessibility.isVoiceOverRunning ? messageTime * 4 : messageTime
        fading = Task { [weak self] in
            try? await Task.sleep(for: time)
            while !Task.isCancelled, self?.messageIsOutOfSight == true {
                try? await Task.sleep(for: time)
            }
            if !Task.isCancelled, let self, said?.isUndoing != true {
                dismissMessage()
            }
        }
    }

    func dismissMessage() {
        fading?.cancel()
        if let said {
            logbook.letGo(said.contact)
        }
        said = nil
    }

    /// Takes the contact just logged out of the log again. One that still
    /// waits for the Core is out here at once, and the Core gets both changes
    /// in their order, so it is neither lost nor there twice.
    func undo() async {
        guard var now = message, now.kind == .logged, !now.isUndoing else {
            return
        }
        said?.isUndoing = true
        await logbook.undo(now.group)
        guard said?.group == now.group else {
            // Another one was logged meanwhile; its message stands.
            return
        }
        if let refusal = logbook.undoRefusal, refusal.group == now.group {
            now.kind = .refused
            now.text = refusal.reason
        } else {
            now.kind = .undone
            now.text = logbook.reason == nil ? "Undone. \(now.call) is out of the log."
                : "Undone. \(now.call) is out of the log on this \(here), and the Core follows when it can be reached."
        }
        show(now)
    }

    /// Ready for the next contact: the radio, and where it is logged from, stay.
    func clear() {
        call = ""
        (typedSent, typedReceived, typedName, typedGrid, typedNote) = (nil, nil, nil, nil, nil)
        reference = ""
        station = nil
        problem = nil
        (passedOver, started) = (nil, nil)
    }

    /// Something is typed that Escape would clear.
    var hasTyped: Bool { !call.isEmpty || hasDetails }

    /// Something is typed beside the callsign.
    private var hasDetails: Bool {
        ![reference, typedNote ?? "", typedSent ?? "", typedReceived ?? "", typedName ?? "", typedGrid ?? ""].allSatisfy(\.isEmpty)
    }

    func typing(_ on: Bool) {
        if on != isTyping {
            isTyping = on
        }
    }

    /// The callsign was typed: why the last press did not log goes.
    func typed() {
        if !call.isEmpty {
            problem = nil
        }
    }

    /// The sheet opened. It reads where the phone is only when that is on.
    func opened() async {
        if radio() == nil, !usesOther {
            (usesOther, hadNoRadio) = (true, true)
        } else if radio() != nil, hadNoRadio {
            choose(other: false)
        }
        await findPlace()
    }
}

/// The entry sheet with what it needs from the app.
struct LogEntryHost: View {
    @ObservedObject var app: AppModel
    var holdObserver: ((PttHold.Action) -> Void)?

    var body: some View {
        EntrySheet(model: app.logEntry, transmit: app.main.transmit, slices: app.main.slices, settings: app.phoneSettings,
                   linkUp: app.connection == .connected || holdObserver != nil, holdObserver: holdObserver)
            .background(ConnectChrome.sheetFill.ignoresSafeArea())
            .environment(\.colorScheme, .dark)
            .workspacePresentationRoot()
            .presentationDetents([.large])
            .presentationDragIndicator(.visible)
    }
}

/// New contact, the app's one entry form: the phone's sheet, the iPad's Log
/// panel and its card over the band. PTT is the radio's own, press and hold as
/// in the Roundtable sheet, beside Log contact at the foot, or at the side
/// sideways, where the keyboard does not cover it.
///
/// In the panel and the card a keyboard's Return logs, Escape clears and Tab
/// goes through the fields, round to the first. Those keys end here, so none
/// of them reaches the radio's controls beside the form.
struct EntrySheet: View {
    enum Place {
        case sheet, panel, card
    }

    /// What the radio screen asks of the panel's form; each press adds one.
    struct Asks: Equatable {
        /// LOG: the callsign takes the typing.
        var callsign = 0
        /// Log contact, from the foot the column keeps over the keyboard.
        var log = 0
        /// Spot, from the same foot.
        var spot = 0
    }

    @Bindable var model: EntryModel
    let transmit: TransmitModel
    @ObservedObject var slices: BandSlicesModel
    @ObservedObject var settings: PhoneSettings
    let linkUp: Bool
    var holdObserver: ((PttHold.Action) -> Void)?
    /// Pictures and tests leave the keyboard down.
    var opensKeyboard = true
    var place = Place.sheet
    var asks = Asks()
    /// The radio screen stays where it is under the keyboard while a field has the typing.
    var holdsScreen = true
    /// The column shows PTT and Log contact over the keyboard, so the panel does not.
    var footIsApart = false
    /// Has Spot beside Log contact, on the iPad.
    var study: LogStudyModel?
    /// Closes the card.
    var close: (() -> Void)?
    /// The panel's field that takes the typing, by its identifier.
    var typingIn: ((String?) -> Void)?
    @State private var choosesRadio = false
    @State private var spot: SpotModel?
    @FocusState private var focus: Field?
    @Environment(\.dismiss) private var dismiss
    @Environment(\.dynamicTypeSize) private var type

    enum Field: Hashable {
        case call, sent, received, name, grid, reference, note, megahertz
    }

    static let pttDiameter: CGFloat = 62
    private static let radioChoiceID = "entry.radioChoice"
    private static let messageID = "entry.messagePlace"
    /// A card this wide has its fields on two lines.
    static let wideCard: CGFloat = 520

    var body: some View {
        Group {
            switch place {
            case .sheet:
                GeometryReader { proxy in
                    if proxy.size.width > max(500, proxy.size.height) {
                        sideways
                    } else {
                        upright()
                    }
                }
            case .card:
                GeometryReader { proxy in
                    upright(from: proxy.size.width >= Self.wideCard)
                }
            case .panel:
                panel
            }
        }
        .onChange(of: model.usesOther, initial: true) { _, other in
            // A radio still to be described is asked for at once. The panel is always there, and asks when it logs.
            choosesRadio = choosesRadio || (place != .panel && other && model.tuned.band.isEmpty)
        }
        .task {
            guard place != .panel else {
                return
            }
            if opensKeyboard {
                focus = .call
            }
            await model.opened()
        }
        // The panel opens with the screen, and again whenever there is a radio to read, or none any more.
        // The sheet and the card only then: they have opened already.
        .onChange(of: model.radio() == nil, initial: true) { before, now in
            if place == .panel || before != now {
                Task { await model.opened() }
            }
        }
        .task(id: model.lookKey) { await model.look() }
        .onChange(of: model.call) { _, _ in model.typed() }
        .onChange(of: focus) { before, now in moved(from: before, to: now) }
        .onChange(of: asks.callsign) { focus = .call }
        .onChange(of: asks.log) { submit() }
        .onChange(of: asks.spot) { spotStation() }
        .background {
            if let study {
                Color.clear.sheet(item: $spot) { SpotSheet(model: $0, spots: study.spots) }
            }
        }
        .onDisappear {
            if place != .sheet, holdsScreen {
                model.typing(false)
            }
        }
    }

    // MARK: A keyboard's keys, in the panel and the card

    /// The fields in the order Tab takes them.
    private var tabOrder: [Field] {
        (choosesRadio && model.usesOther ? [.megahertz] : []) + [.call, .sent, .received, .name, .grid, .reference, .note]
    }

    /// The field Tab goes to from `field`; it stays in the form, last to first.
    static func next(after field: Field, in order: [Field], back: Bool) -> Field {
        guard let at = order.firstIndex(of: field) else {
            return .call
        }
        return order[(at + (back ? order.count - 1 : 1)) % order.count]
    }

    /// What Shift and Tab send on some keyboards.
    private static let backTab = KeyEquivalent("\u{19}")

    private func pressed(_ press: KeyPress, in field: Field) -> KeyPress.Result {
        guard place != .sheet else {
            return .ignored
        }
        switch press.key {
        case .escape:
            escape()
        case .tab, Self.backTab:
            focus = Self.next(after: field, in: tabOrder, back: press.key == Self.backTab || press.modifiers.contains(.shift))
        default:
            return .ignored
        }
        return .handled
    }

    /// Escape clears what is typed; with nothing typed it closes the card, or puts the panel's keyboard away.
    private func escape() {
        if model.hasTyped {
            model.clear()
            focus = .call
        } else {
            shut()
        }
    }

    private func moved(from before: Field?, to now: Field?) {
        guard place != .sheet else {
            return
        }
        if holdsScreen {
            model.typing(now != nil)
        }
        typingIn?(now.map(Self.identifier))
        if place == .panel, before == nil, now != nil {
            // The panel is always open: where the iPad is, is read as a contact is begun.
            Task { await model.findPlace() }
        }
    }

    private func shut() {
        switch place {
        case .sheet: dismiss()
        case .card: close?()
        case .panel: focus = nil
        }
    }

    /// Opens or closes the choice of radio. The phone's sheet puts its
    /// keyboard away for it; the panel and the card leave the typing where it
    /// is, and give it back to the callsign when the choice's own field goes.
    private func chooseRadio(_ open: Bool) {
        if place == .sheet {
            focus = nil
        } else if !open, focus == .megahertz {
            focus = .call
        }
        choosesRadio = open
    }

    /// Opens the spot of the station that is typed. The keys then belong to that sheet, so Return there logs nothing.
    private func spotStation() {
        focus = nil
        spot = study?.spot(model)
    }

    private func submit() {
        Task {
            guard await model.log() else {
                choosesRadio = choosesRadio || model.tuned.band.isEmpty
                return
            }
            if settings.logStaysOpen {
                focus = opensKeyboard ? .call : nil
            } else {
                shut()
            }
        }
    }

    // MARK: The two arrangements

    /// The form as it stands in the iPad's column.
    private var panel: some View {
        VStack(alignment: .leading, spacing: 8) {
            LogbookChrome.Side(spacing: 8) {
                radioButton
                Spacer(minLength: 0)
                fromMenu
            }
            form
            if !footIsApart {
                logRow
            }
        }
    }

    /// `from` puts where the contact is logged from in the top line.
    private func upright(from: Bool = false) -> some View {
        VStack(spacing: 0) {
            // The top line stays put, so the radio and Close are always there.
            VStack(alignment: .leading, spacing: 8) {
                HStack(alignment: .center, spacing: 8) {
                    if from, let message = model.message {
                        // The low card has no room to keep for it but here, beside the frequency.
                        LogMessageBar(model: model, message: message, room: 40)
                    } else {
                        title
                        if from {
                            fromMenu
                        }
                        Spacer(minLength: 4)
                    }
                    if !type.isAccessibilitySize {
                        radioButton
                    }
                    closeButton
                }
                if type.isAccessibilitySize {
                    radioButton
                }
            }
            .padding(.horizontal, 14)
            .padding(.top, place == .card ? 8 : 14)
            .padding(.bottom, 8)
            ScrollViewReader { reader in
                ScrollView {
                    form(wide: from)
                        .padding(.horizontal, 14)
                        .padding(.bottom, 10)
                }
                .scrollBounceBehavior(.basedOnSize)
                .safeAreaInset(edge: .bottom, spacing: 0) { sheetMessage }
                .onChange(of: choosesRadio) { _, chooses in
                    // The typing keeps the callsign in sight; a low card shows the choice first.
                    if chooses, place == .card {
                        withAnimation { reader.scrollTo(Self.radioChoiceID, anchor: .top) }
                    }
                }
                .onChange(of: model.message) { _, message in
                    // A low card may be scrolled past it.
                    if message != nil, place == .card, !from {
                        reader.scrollTo(Self.messageID, anchor: .top)
                    }
                }
            }
            Rectangle().fill(ChromeColours.panelEdge).frame(height: 1)
            HoldPttStop(transmit: transmit)
            HStack(spacing: 14) {
                ptt(Self.pttDiameter)
                logRow
            }
            .padding(.horizontal, 14)
            .padding(.vertical, 8)
        }
    }

    private var sideways: some View {
        HStack(spacing: 0) {
            VStack(alignment: .leading, spacing: 8) {
                HStack(spacing: 8) {
                    title
                    radioButton
                    fromMenu
                    Spacer(minLength: 0)
                    HoldPttStop(transmit: transmit, row: false)
                }
                .padding(.top, 10)
                ScrollView {
                    form(wide: false, from: false)
                        .padding(.bottom, 10)
                }
                .scrollBounceBehavior(.basedOnSize)
                .safeAreaInset(edge: .bottom, spacing: 0) { sheetMessage }
            }
            .padding(.leading, 14)
            .padding(.trailing, 10)
            Rectangle().fill(ChromeColours.panelEdge).frame(width: 1)
            VStack(spacing: 6) {
                HStack {
                    Spacer(minLength: 0)
                    closeButton
                }
                Spacer(minLength: 0)
                logButton
                ptt(PttButton.holdDiameter)
            }
            .frame(width: 124)
            .padding(.horizontal, 10)
            .padding(.vertical, 8)
        }
    }

    /// In the sheet the message is over the form's end, just above its foot.
    @ViewBuilder
    private var sheetMessage: some View {
        if place == .sheet, let message = model.message {
            LogMessageBar(model: model, message: message)
                .padding(.horizontal, 10)
                .padding(.vertical, 6)
        }
    }

    private var form: some View { form(wide: false) }

    /// `wide` is the card's: its fields on two lines. `from` is off where the line over the form has it.
    private func form(wide twoLines: Bool, from: Bool = true) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            if let station = model.passedOver {
                LogbookChrome.Notice(title: nil, text: "This contact is not logged, so it was kept.",
                                     button: "Clear it and log \(station)", identifier: "entry.kept") { model.use(station) }
            }
            if !model.activating.isEmpty {
                LogbookChrome.Tag(text: "Activating \(model.activating.joined(separator: ", "))", tone: .amber)
                    .accessibilityIdentifier("entry.activating")
            }
            if choosesRadio {
                radioChoice.id(Self.radioChoiceID)
            } else if model.asksDataMode {
                chips("Mode", EntryModel.dataModes, chosen: model.dataMode, id: "entry.dataMode") { model.dataMode = $0 }
            }
            switch place {
            case .panel:
                narrow(from: false)
            case .card:
                if !twoLines {
                    // The message takes the line over the callsign: under it a low card would hide it.
                    Group {
                        if let message = model.message {
                            LogMessageBar(model: model, message: message, room: 40)
                        } else {
                            fromMenu
                        }
                    }
                    .frame(minHeight: 40)
                    .id(Self.messageID)
                }
                cardFields(wide: twoLines)
            case .sheet:
                ViewThatFits(in: .horizontal) {
                    VStack(alignment: .leading, spacing: 10) {
                        wide
                        said()
                    }
                    .frame(minWidth: 500)
                    VStack(alignment: .leading, spacing: 10) {
                        narrow(from: from)
                        said()
                    }
                }
            }
        }
    }

    /// The card's fields are the same ones in either arrangement: it changes
    /// from one to the other as the screen's keyboard comes up, and a field
    /// made anew would drop the typing and put the keyboard away again.
    private func cardFields(wide: Bool) -> some View {
        EntryRows(rows: wide ? EntryRows.wide : type.isAccessibilitySize ? EntryRows.single : EntryRows.narrow) {
            callField
            // Its room is kept, so nothing jumps as the answer comes. In two lines it is in sight over the keyboard.
            VStack(alignment: .leading, spacing: 4) { said(beside: wide) }
                .frame(maxWidth: .infinity, minHeight: wide ? 24 : 46, alignment: .topLeading)
            sentField
            receivedField
            nameField
            gridField
            referenceField
            noteField
            if !wide, !type.isAccessibilitySize {
                // As high as the callsign with its caption, and on the same foot.
                photo(52).padding(.top, 10)
            }
        }
    }

    /// The photo the lookup already brought, beside the callsign. Its place is always there.
    private func photo(_ side: CGFloat) -> some View {
        let call = model.typedCall ?? ""
        return StationPhoto(call: call, photo: model.logbook.photos[call], side: side)
            .accessibilityIdentifier("entry.photo")
    }

    /// Everything on one line, on a phone held sideways.
    private var wide: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .top, spacing: 8) {
                callField.frame(minWidth: 130)
                sentField.frame(width: 62)
                receivedField.frame(width: 62)
                nameField
                gridField.frame(width: 92)
            }
            HStack(alignment: .top, spacing: 8) {
                referenceField.frame(width: 170)
                noteField
            }
            near
        }
    }

    @ViewBuilder
    private var near: some View {
        if let nearby = model.nearby, model.reference.isEmpty {
            NearbyChips(nearby: nearby, except: model.activating) { model.reference = $0 }
        }
    }

    private func narrow(from: Bool) -> some View {
        VStack(alignment: .leading, spacing: place == .sheet ? 10 : 8) {
            if from {
                fromMenu
            }
            if type.isAccessibilitySize {
                callField
            } else {
                HStack(alignment: .bottom, spacing: 8) {
                    callField
                    photo(place == .sheet ? 56 : 52)
                }
            }
            if place != .sheet {
                // Its room is kept, so the fields under it stay put as the answer comes.
                VStack(alignment: .leading, spacing: 4) { said() }
                    .frame(minHeight: 46, alignment: .top)
            }
            LogbookChrome.Side(spacing: 8, alignment: .top) {
                sentField.frame(maxWidth: type.isAccessibilitySize ? .infinity : 74)
                receivedField.frame(maxWidth: type.isAccessibilitySize ? .infinity : 74)
                nameField
            }
            LogbookChrome.Side(spacing: 8, alignment: .top) {
                gridField.frame(maxWidth: type.isAccessibilitySize ? .infinity : 130)
                referenceField
            }
            near
            noteField
        }
    }

    // MARK: The parts

    private var title: some View {
        Text("New contact")
            .logbookFont(18, .bold)
            .foregroundStyle(ChromeColours.textBright)
            .lineLimit(1)
            .minimumScaleFactor(0.7)
            .accessibilityAddTraits(.isHeader)
    }

    private var radioButton: some View {
        // Read from the slices, so the button follows the radio as it is tuned.
        let text = model.tunedText
        return Button {
            chooseRadio(!choosesRadio)
        } label: {
            HStack(spacing: 5) {
                Text(verbatim: text)
                    .logbookFont(13, .semibold, .monospaced)
                    .lineLimit(1)
                    .minimumScaleFactor(0.7)
                Image(systemName: choosesRadio ? "chevron.up" : "chevron.down")
                    .font(.system(size: 10, weight: .bold))
            }
            .padding(.horizontal, 10)
            .frame(minHeight: 40)
        }
        .buttonStyle(WorkspaceButtonStyle(model.usesOther ? .glass : .raised))
        .accessibilityLabel("Radio: \(text)")
        .accessibilityHint("Chooses the Core's radio or another one")
        .accessibilityIdentifier("entry.radio")
    }

    private var closeButton: some View {
        Button { shut() } label: {
            Image(systemName: "xmark")
                .font(.system(size: 14, weight: .bold))
                .frame(width: 40, height: 40)
        }
        .buttonStyle(WorkspaceButtonStyle(.raised))
        .accessibilityLabel("Close")
        .accessibilityIdentifier("entry.close")
    }

    private var fromMenu: some View {
        Menu {
            Button {
                model.chosenFromPhone = false
            } label: {
                Label("Home", systemImage: model.fromPhone ? "house" : "checkmark")
            }
            Button {
                model.chosenFromPhone = true
                Task { await model.place.find() }
            } label: {
                Text("Where this \(model.here) is")
                if !settings.logFromHere {
                    Text("Turn it on in Logbook settings.")
                }
                Image(systemName: model.fromPhone ? "checkmark" : "location")
            }
            .disabled(!settings.logFromHere)
        } label: {
            HStack(spacing: 4) {
                Text(verbatim: model.fromText)
                    .logbookFont(13)
                Image(systemName: "chevron.down")
                    .font(.system(size: 10, weight: .bold))
            }
            .foregroundStyle(ChromeColours.accentText)
            .frame(minHeight: 32)
            .contentShape(Rectangle())
        }
        .accessibilityLabel("Logged \(model.fromText)")
        .accessibilityIdentifier("entry.from")
    }

    /// Which radio, in the sheet itself, so PTT stays in reach.
    private var radioChoice: some View {
        VStack(alignment: .leading, spacing: 8) {
            LogbookChrome.Side {
                choice("The Core's radio", chosen: !model.usesOther, enabled: model.radio() != nil, id: "entry.coreRadio") {
                    model.choose(other: false)
                    if place == .sheet {
                        choosesRadio = false
                    } else {
                        chooseRadio(false)
                    }
                }
                choice("Another radio", chosen: model.usesOther, enabled: true, id: "entry.otherRadio") { model.choose(other: true) }
            }
            if model.radio() == nil {
                LogbookChrome.Reason(text: EntryModel.noRadioReason)
            }
            if model.usesOther {
                chips("Band", LogbookModel.bands, chosen: model.otherBand, id: "entry.band") { model.chooseBand($0) }
                field("MHz", $model.otherMegahertz, .megahertz, id: "entry.megahertz", prompt: "14.250", keys: .decimalPad)
                chips("Mode", EntryModel.otherModes, chosen: model.otherMode, id: "entry.mode") { model.otherMode = $0 }
                Button {
                    chooseRadio(false)
                } label: {
                    Text("Done")
                        .logbookFont(14, .semibold)
                        .frame(maxWidth: .infinity, minHeight: 40)
                }
                .buttonStyle(WorkspaceButtonStyle(.raised))
                .disabled(model.tuned.band.isEmpty)
                .accessibilityIdentifier("entry.radioDone")
            } else {
                LogbookChrome.Reason(text: "Frequency and mode follow the radio by themselves.")
            }
        }
        .padding(10)
        .workspacePanel()
        .accessibilityElement(children: .contain)
    }

    private func choice(_ text: String, chosen: Bool, enabled: Bool, id: String, _ action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(text)
                .logbookFont(14, .semibold)
                .frame(maxWidth: .infinity, minHeight: 40)
        }
        .buttonStyle(WorkspaceButtonStyle(chosen ? .glass : .raised))
        .disabled(!enabled)
        .accessibilityAddTraits(chosen ? .isSelected : [])
        .accessibilityIdentifier(id)
    }

    private func chips(_ name: String, _ options: [String], chosen: String, id: String,
                       _ choose: @escaping (String) -> Void) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            caption(name)
            ScrollView(.horizontal, showsIndicators: false) {
                HStack(spacing: 6) {
                    ForEach(options, id: \.self) { option in
                        Button { choose(option) } label: {
                            Text(option)
                                .logbookFont(14, .semibold)
                                .padding(.horizontal, 10)
                                .frame(minWidth: 40, minHeight: 36)
                        }
                        .buttonStyle(WorkspaceButtonStyle(option == chosen ? .glass : .raised))
                        .accessibilityLabel("\(name) \(option)")
                        .accessibilityAddTraits(option == chosen ? .isSelected : [])
                        .accessibilityIdentifier("\(id).\(option)")
                    }
                }
            }
        }
    }

    // MARK: The fields

    private var callField: some View {
        field("Callsign", $model.call, .call, id: "entry.call", size: 24, caps: .characters)
    }

    private var sentField: some View {
        field("Sent", $model.sent, .sent, id: "entry.sent", keys: .numbersAndPunctuation)
    }

    private var receivedField: some View {
        field("Rcvd", $model.received, .received, id: "entry.received", keys: .numbersAndPunctuation)
    }

    private var nameField: some View {
        field("Name", $model.name, .name, id: "entry.name", mark: model.nameIsFromQrz ? "QRZ" : nil, caps: .words)
    }

    private var gridField: some View {
        field("Grid", $model.grid, .grid, id: "entry.grid", mark: model.gridIsFromQrz ? "QRZ" : nil)
    }

    private var referenceField: some View {
        field("Their park or summit", $model.reference, .reference, id: "entry.reference", caps: .characters)
    }

    private var noteField: some View {
        field("Note", $model.note, .note, id: "entry.note", caps: .sentences)
    }

    private func caption(_ name: String, mark: String? = nil) -> some View {
        HStack(spacing: 5) {
            Text(name)
                .logbookFont(12)
                .foregroundStyle(ChromeColours.textDim)
                .lineLimit(1)
                .minimumScaleFactor(0.8)
            if let mark {
                Text(mark)
                    .logbookFont(10, .bold)
                    .foregroundStyle(ChromeColours.accentText)
            }
        }
        .accessibilityHidden(true)
    }

    private func field(_ name: String, _ text: Binding<String>, _ which: Field, id: String, prompt: String = "",
                       mark: String? = nil, size: CGFloat = 16, caps: TextInputAutocapitalization = .never,
                       keys: UIKeyboardType = .asciiCapable) -> some View {
        VStack(alignment: .leading, spacing: 3) {
            caption(name, mark: mark)
            TextField(prompt, text: text)
                .logbookFont(size, which == .call ? .bold : .regular, which == .call ? .monospaced : .default)
                .foregroundStyle(which == .call ? ConnectChrome.codeText : ChromeColours.text)
                .textInputAutocapitalization(caps)
                .autocorrectionDisabled()
                // A name or a note may have any letter.
                .keyboardType(which == .name || which == .note ? .default : keys)
                .submitLabel(.done)
                .focused($focus, equals: which)
                .onKeyPress(keys: [.escape, .tab, Self.backTab], phases: .down) { pressed($0, in: which) }
                .onSubmit {
                    // Return, on the screen's keyboard or one of its own. The field keeps the typing until the contact is saved.
                    if place != .sheet {
                        focus = which
                        submit()
                    }
                }
                .padding(.horizontal, 10)
                .frame(minHeight: 44)
                .workspaceInset()
                .accessibilityLabel(mark == nil ? name : "\(name), from QRZ")
                .accessibilityIdentifier(id)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .id(id)
    }

    /// A field's identifier, which the column scrolls to.
    static func identifier(_ field: Field) -> String { "entry.\(field)" }

    // MARK: What is known, and what was done

    @ViewBuilder
    private func said(beside: Bool = false) -> some View {
        // The card has the message above its fields.
        let message = place == .card ? nil : messageHere
        if let problem = model.problem {
            line(problem, ConnectChrome.warn, id: "entry.problem")
        } else if let message {
            LogMessageBar(model: model, message: message, room: 46)
        }
        if model.typedCall != nil, let station = model.station {
            let town = model.placeText
            if beside {
                // The low card says who and which way in one line, in sight over its foot.
                let way = model.path.map { "\($0.degrees)\u{00B0}, \($0.distanceText)" } ?? ""
                LogbookChrome.Side(spacing: 8) {
                    tags(station).fixedSize(horizontal: !type.isAccessibilitySize, vertical: false)
                    line([town, way].filter { !$0.isEmpty }.joined(separator: " \u{00B7} "), ChromeColours.text, id: "entry.place",
                         country: town.isEmpty ? "" : model.placeCountry)
                }
            } else {
                tags(station)
            }
            if !beside, !town.isEmpty {
                line(town, ChromeColours.text, id: "entry.place", country: model.placeCountry)
            }
            if !beside, let path = model.path {
                line("\(path.degrees)\u{00B0}, \(path.distanceText)", ChromeColours.textDim, id: "entry.path")
            }
            if let note = model.lookupNote {
                line(note, ChromeColours.textDim, id: "entry.lookup")
            }
        } else if message == nil, model.problem == nil {
            line((model.typedCall == nil ? "Enter a callsign. " : "") + "QRZ and your log fill in the rest.", ChromeColours.textDim, id: "entry.hint")
        }
    }

    /// The message where the room under the callsign is kept for it, until the next station is known there.
    private var messageHere: LogMessage? {
        place == .sheet || (model.typedCall != nil && model.station != nil) ? nil : model.message
    }

    private func tags(_ station: LogbookModel.Station) -> some View {
        LogbookChrome.Side(spacing: 6) {
            let status = station.status, count = station.all.count { $0.deletedAt == nil }
            if let at = status.duplicateAt {
                LogbookChrome.Tag(text: "Logged at \(LogbookText.when(at).suffix(5)) on this band and mode", tone: .amber)
            }
            if let new = model.newText {
                LogbookChrome.Tag(text: new, tone: .new)
            }
            LogbookChrome.Tag(text: count == 0 ? "First contact" : LogbookText.worked(count))
        }
    }

    private func line(_ text: String, _ color: Color, id: String, country: String = "") -> some View {
        FlaggedText(text: text, country: country)
            .logbookFont(14)
            .foregroundStyle(color)
            .fixedSize(horizontal: false, vertical: true)
            .frame(maxWidth: .infinity, alignment: .leading)
            .accessibilityIdentifier(id)
    }

    // MARK: The foot

    /// The radio's own PTT, press and hold: a tap beside the keys must not key it.
    private func ptt(_ diameter: CGFloat) -> some View {
        PttButton(transmit: transmit, linkUp: linkUp, mode: .hold(diameter: diameter), holdObserver: holdObserver)
    }

    @ViewBuilder
    private var logRow: some View {
        if let study {
            StationSpotRow(study: study, identifier: "entry.spot", missing: model.missing, press: spotStation) { logButton }
        } else {
            logButton
        }
    }

    private var logButton: some View {
        EntryLogButton(isSaving: model.isSaving, missing: model.missing, action: submit)
    }
}

struct EntryLogButton: View {
    let isSaving: Bool
    /// Why there is nothing to log yet.
    let missing: String?
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            Text("Log contact")
                .logbookFont(16, .bold)
                .lineLimit(1)
                .minimumScaleFactor(0.6)
                .padding(.horizontal, 8)
                .frame(maxWidth: .infinity, minHeight: 48)
        }
        .buttonStyle(WorkspaceButtonStyle(.litGreen))
        .disabled(isSaving || missing != nil)
        .accessibilityHint(missing ?? "")
        .accessibilityIdentifier("entry.log")
    }
}

/// The card's fields in rows: which stand side by side, and how wide each
/// is; one without a width shares what is left.
private struct EntryRows: Layout {
    typealias Cell = (field: Int, width: CGFloat?)

    /// Callsign, what is known, Sent, Rcvd, Name, Grid, Their park or summit, Note, and the photo where there is room.
    static let wide: [[Cell]] = [[(0, nil), (2, 62), (3, 62), (4, nil), (5, 92)], [(1, nil)], [(6, 170), (7, nil)]]
    static let narrow: [[Cell]] = [[(0, nil), (8, 52)], [(1, nil)], [(2, 74), (3, 74), (4, nil)], [(5, 130), (6, nil)], [(7, nil)]]
    static let single: [[Cell]] = (0..<8).map { [($0, nil)] }

    let rows: [[Cell]]
    private let spacing: CGFloat = 8

    init(rows: [[Cell]]) {
        self.rows = rows
    }

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let width = proposal.replacingUnspecifiedDimensions(by: CGSize(width: 320, height: 0)).width
        let heights = rows.map { height(of: $0, in: width, subviews) }
        return CGSize(width: width, height: heights.reduce(0, +) + spacing * CGFloat(max(0, rows.count - 1)))
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        var y = bounds.minY
        for row in rows {
            var x = bounds.minX
            for (cell, width) in zip(row, widths(of: row, in: bounds.width)) {
                subviews[cell.field].place(at: CGPoint(x: x, y: y), proposal: ProposedViewSize(width: width, height: nil))
                x += width + spacing
            }
            y += height(of: row, in: bounds.width, subviews) + spacing
        }
    }

    private func widths(of row: [Cell], in width: CGFloat) -> [CGFloat] {
        let fixed = row.compactMap(\.width).reduce(0, +) + spacing * CGFloat(row.count - 1)
        let shared = max(0, width - fixed) / CGFloat(max(1, row.count { $0.width == nil }))
        return row.map { $0.width ?? shared }
    }

    private func height(of row: [Cell], in width: CGFloat, _ subviews: Subviews) -> CGFloat {
        zip(row, widths(of: row, in: width)).map { cell, width in
            subviews[cell.field].sizeThatFits(ProposedViewSize(width: width, height: nil)).height
        }.max() ?? 0
    }
}
