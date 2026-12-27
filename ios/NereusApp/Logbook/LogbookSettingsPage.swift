// NereusSDR for iOS: Logbook settings: what this phone does, and the services the Core looks up in and keeps in step
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels
import Observation
import SwiftUI

/// Logbook settings (design section 9.4), reached from Setup and from the
/// gear in the Logbook. What the Core does is read from the Core each time
/// the page opens, and a change is a request the Core may refuse with a
/// reason. A sign-in is typed, sent and forgotten: the Core answers only
/// that it has one.
@MainActor
@Observable
final class LogbookSettingsModel {
    /// A service the Core can keep in step with, by the name the Core gives it.
    enum Service: String, CaseIterable, Identifiable {
        case wavelog, qrzLogbook, eqsl

        var id: String { rawValue }

        var title: String {
            switch self {
            case .wavelog: "Wavelog"
            case .qrzLogbook: "QRZ logbook"
            case .eqsl: "eQSL"
            }
        }

        var detail: String {
            switch self {
            case .wavelog: "The log is the same here and there"
            case .qrzLogbook: "Contacts are sent to QRZ"
            case .eqsl: "Contacts are sent, confirmations come back"
            }
        }
    }

    static let qrz = "qrz"
    private static let places = ["pota", "sota"]
    static let readingText = "Asking the Core\u{2026}"

    let logbook: LogbookModel
    let settings: PhoneSettings
    let place: PhonePlace
    /// The lists of parks and summits, fetched when the switch is turned on.
    @ObservationIgnored private let nearby: NearbyPlaces?

    /// The Core's answers, by service; none for a service not asked about yet.
    private(set) var answers: [String: ServiceStatus] = [:]
    /// Why a change was not made, by service.
    private(set) var refusals: [String: String] = [:]
    /// Changes sent and not answered yet, shown meanwhile.
    private(set) var pending: [String: Bool] = [:]
    var user = ""
    var password = ""
    private(set) var isSigningIn = false
    private(set) var contacts = 0
    private(set) var copyProblem: String?

    init(logbook: LogbookModel, settings: PhoneSettings, place: PhonePlace, nearby: NearbyPlaces? = nil) {
        self.nearby = nearby
        self.logbook = logbook
        self.settings = settings
        self.place = place
    }

    /// What this device is called.
    var here: String { settings.isPad ? "iPad" : "phone" }

    // MARK: Reading

    /// Moves when the Core must be asked again.
    var readKey: String { "\(logbook.reason ?? "ready")|\(logbook.client.status?.book ?? "")" }

    func read() async {
        guard logbook.reason == nil else {
            answers = [:]
            return
        }
        for service in [Self.qrz] + Service.allCases.map(\.rawValue) + Self.places {
            await read(service)
        }
    }

    private func read(_ service: String) async {
        do {
            answers[service] = try await logbook.client.service(ServiceRequest(service: service, action: .state))
        } catch LogbookError.refused {
            // A Core that does not know the service refuses even this.
            answers[service] = ServiceStatus()
        } catch {
            answers[service] = nil
        }
    }

    func count() async {
        contacts = (try? await logbook.client.copy?.page(LogFilter(), offset: 0, limit: 0).total) ?? 0
    }

    /// The Core runs the service. One it does not run answers without its sign-in and switch.
    private func isOffered(_ answer: ServiceStatus) -> Bool {
        answer.signedIn != nil || answer.canSignIn != nil || answer.enabled != nil
    }

    static func notOffered(_ title: String) -> String {
        "This Core does not offer \(title). Updating the Core may help."
    }

    // MARK: The Core's switches

    func isOn(_ service: Service) -> Bool {
        pending[service.rawValue] ?? answers[service.rawValue]?.enabled ?? false
    }

    /// Why a switch cannot be used now, or nil.
    func reason(_ service: Service) -> String? {
        if let reason = logbook.reason {
            return reason
        }
        guard let answer = answers[service.rawValue] else {
            return Self.readingText
        }
        guard isOffered(answer) else {
            return Self.notOffered(service.title)
        }
        // One that is on can always be turned off.
        guard answer.signedIn != false || answer.enabled == true else {
            return "Sign in to \(service.title) on a computer first."
        }
        return nil
    }

    /// What is wrong with a service that is on, in the Core's words.
    func problem(_ service: String) -> String? {
        if let refusal = refusals[service] {
            return refusal
        }
        guard let problem = answers[service]?.problem?.trimmingCharacters(in: .whitespacesAndNewlines), !problem.isEmpty else {
            return nil
        }
        return problem
    }

    func set(_ service: Service, _ on: Bool) async {
        guard reason(service) == nil, pending[service.rawValue] == nil else {
            return
        }
        pending[service.rawValue] = on
        refusals[service.rawValue] = nil
        do {
            _ = try await logbook.client.service(ServiceRequest(service: service.rawValue, action: .set,
                                                                options: ["enabled": .flag(on)]))
        } catch {
            refusals[service.rawValue] = LogbookModel.words(error)
        }
        await read(service.rawValue)
        pending[service.rawValue] = nil
    }

    // MARK: The QRZ sign-in

    var isSignedIn: Bool { answers[Self.qrz]?.signedIn == true }

    /// Why QRZ cannot be signed in to now, or nil.
    var qrzReason: String? {
        if let reason = logbook.reason {
            return reason
        }
        guard let answer = answers[Self.qrz] else {
            return Self.readingText
        }
        guard isOffered(answer) else {
            return Self.notOffered("QRZ lookups")
        }
        return answer.canSignIn == false ? "This \(here) may not change the Core's sign-ins." : nil
    }

    func signIn() async {
        let name = user.trimmingCharacters(in: .whitespacesAndNewlines)
        guard qrzReason == nil, !isSigningIn else {
            return
        }
        guard !name.isEmpty, !password.isEmpty else {
            refusals[Self.qrz] = "Enter your QRZ username and password."
            return
        }
        isSigningIn = true
        refusals[Self.qrz] = nil
        let request = ServiceRequest(service: Self.qrz, action: .signIn,
                                     options: ["user": .text(name), "password": .text(password)])
        // Whatever the answer, the password is not kept.
        password = ""
        do {
            _ = try await logbook.client.service(request)
            user = ""
        } catch {
            refusals[Self.qrz] = LogbookModel.words(error)
        }
        await read(Self.qrz)
        isSigningIn = false
    }

    func signOut() async {
        guard qrzReason == nil, !isSigningIn else {
            return
        }
        isSigningIn = true
        refusals[Self.qrz] = nil
        do {
            _ = try await logbook.client.service(ServiceRequest(service: Self.qrz, action: .signOut))
        } catch {
            refusals[Self.qrz] = LogbookModel.words(error)
        }
        await read(Self.qrz)
        isSigningIn = false
    }

    /// The page closed: nothing typed stays behind.
    func forget() {
        user = ""
        password = ""
        refusals = [:]
        copyProblem = nil
    }

    // MARK: This phone's place

    /// Why nearby parks and summits cannot be suggested, or nil.
    var nearbyReason: String? {
        if settings.logSuggestNearby {
            return nil
        }
        if let reason = logbook.reason {
            return reason
        }
        let known = Self.places.compactMap { answers[$0] }
        // Those two have no sign-in or switch; what they have is a count.
        if known.contains(where: { $0.count != nil }) {
            return nil
        }
        return known.count < Self.places.count ? Self.readingText : Self.notOffered("parks and summits")
    }

    func setFromHere(_ on: Bool) async {
        settings.logFromHere = on
        await placeSwitched(on) { settings.logFromHere = false }
    }

    func setNearby(_ on: Bool) async {
        settings.logSuggestNearby = on
        await placeSwitched(on) { settings.logSuggestNearby = false }
        await nearby?.refresh()
    }

    private func placeSwitched(_ on: Bool, refused: () -> Void) async {
        if on {
            if await !place.turnOn() {
                refused()
            }
        } else if !settings.logFromHere, !settings.logSuggestNearby {
            place.forget()
        }
    }

    // MARK: The log on this phone

    func copyAgain() async {
        copyProblem = nil
        do {
            try await logbook.client.copyAgain()
        } catch {
            copyProblem = LogbookModel.words(error)
        }
        await count()
    }
}

struct LogbookSettingsPage: View {
    static let title = "Logbook settings"
    static let computerNote =
        "These change it for every device. The Wavelog, QRZ logbook, eQSL and LoTW sign-ins are set up on a computer."

    @Bindable var model: LogbookSettingsModel
    @ObservedObject var settings: PhoneSettings

    private var here: String { model.here }

    var body: some View {
        SetupPageContainer {
            if let text = model.logbook.coreProblemText {
                LogbookChrome.Notice(title: LogbookModel.coreProblemTitle, text: text, identifier: "logSettings.coreProblem")
            }
            radioScreen
            logging
            lookups
            services
            phoneCopy
        }
        .logbookSharpTop()
        .environment(\.thisDevice, here)
        .environment(\.colorScheme, .dark)
        .task(id: model.readKey) { await model.read() }
        .task(id: model.logbook.client.revision) { await model.count() }
        .onDisappear { model.forget() }
    }

    // MARK: This phone

    private var radioScreen: some View {
        SetupPanelSection("Radio screen", tag: .thisPhone) {
            row("Show the LOG button", settings.isPad ? "Under ATT. In a narrow window, beside VOICE."
                    : "Upright, beside VOICE. Sideways, under BAND and ATT.", isOn: $settings.logButtonShown, id: "logSettings.button")
            row("Show the Log panel", settings.isPad ? "Under the S-Meter" : "In the iPad's column of panels",
                isOn: $settings.logPanelShown, reason: settings.isPad ? nil : "Only an iPad has it.", id: "logSettings.panel")
        }
    }

    private var logging: some View {
        SetupPanelSection("Logging", tag: .thisPhone,
                          note: "This \(here)'s place stays on this \(here). Only the grid square is saved, in the contact.") {
            row("Stay open after logging", "Ready for the next callsign", isOn: $settings.logStaysOpen, id: "logSettings.staysOpen")
            row("Log from where this \(here) is", fromHereText,
                isOn: Binding { settings.logFromHere } set: { on in Task { await model.setFromHere(on) } },
                problem: model.place.problem, id: "logSettings.fromHere")
            row("Suggest parks and summits nearby", "For a contact made from one, or with one",
                isOn: Binding { settings.logSuggestNearby } set: { on in Task { await model.setNearby(on) } },
                reason: model.nearbyReason, id: "logSettings.nearby")
        }
    }

    private var fromHereText: String {
        guard settings.logFromHere else {
            let home = LogText.grid(model.logbook.stationGrid())
            return home.isEmpty ? "Off, contacts are logged from Home" : "Off, contacts are logged from Home, \(home)"
        }
        return model.place.isFinding ? "Finding the grid\u{2026}" : model.place.grid.map { "On, now in \($0)" } ?? "On"
    }

    private var phoneCopy: some View {
        SetupPanelSection("The log on this \(here)", tag: .thisPhone,
                          note: "Changes that wait to be sent are kept when the log is copied again.") {
            LabeledContent("Contacts", value: model.contacts.formatted(.number.locale(Locale(identifier: "en_US"))))
                .accessibilityIdentifier("logSettings.contacts")
            LabeledContent("Waiting to send", value: "\(model.logbook.client.waiting)")
                .accessibilityIdentifier("logSettings.waiting")
            if let title = model.logbook.onlyHereTitle {
                VStack(alignment: .leading, spacing: 8) {
                    Text(verbatim: title)
                        .font(.body.weight(.semibold))
                        .accessibilityIdentifier("logSettings.onlyHere")
                    LogbookChrome.Reason(text: model.logbook.onlyHereText)
                    LogbookChrome.Side(alignment: .top) {
                        LogbookChrome.Wide(title: "Add to the log", identifier: "logSettings.onlyHere.add") {
                            Task { await model.logbook.addOnlyHere() }
                        }
                        LogbookChrome.Wide(title: "Leave out", identifier: "logSettings.onlyHere.leave") {
                            Task { await model.logbook.leaveOnlyHere() }
                        }
                    }
                    if let problem = model.logbook.onlyHereProblem {
                        wrong(problem, id: "logSettings.onlyHere.problem")
                    }
                }
            }
            VStack(alignment: .leading, spacing: 6) {
                LogbookChrome.Wide(title: model.logbook.client.isCopying ? "Copying the log\u{2026}" : "Copy the log from the Core again",
                                   reason: model.logbook.reason ?? (model.logbook.client.coreHasNoLog ? LogbookModel.coreProblemTitle : nil),
                                   busy: model.logbook.client.isCopying,
                                   identifier: "logSettings.copy") { Task { await model.copyAgain() } }
                if let problem = model.copyProblem {
                    wrong(problem, id: "logSettings.copy.problem")
                }
            }
        }
    }

    // MARK: The Core

    private var lookups: some View {
        SetupPanelSection("QRZ lookups", tag: .core, note: "The Core looks callsigns up for every device.") {
            VStack(alignment: .leading, spacing: 8) {
                Text(model.isSignedIn ? "Signed in" : "Not signed in")
                    .font(.body.weight(.semibold))
                    .foregroundStyle(model.isSignedIn ? WorkspacePalette.litGreenText : WorkspacePalette.textPrimary)
                    .accessibilityIdentifier("logSettings.qrz.state")
                if model.isSignedIn {
                    LogbookChrome.Wide(title: "Sign out on every device", reason: model.qrzReason, busy: model.isSigningIn,
                                       identifier: "logSettings.qrz.signOut") { Task { await model.signOut() } }
                } else {
                    entry("QRZ username") {
                        TextField("", text: $model.user)
                            .textContentType(.username)
                            .accessibilityIdentifier("logSettings.qrz.user")
                    }
                    entry("Password") {
                        SecureField("", text: $model.password)
                            .textContentType(.password)
                            .accessibilityIdentifier("logSettings.qrz.password")
                    }
                    LogbookChrome.Wide(title: model.isSigningIn ? "Signing in\u{2026}" : "Sign in", look: .glass,
                                       reason: model.qrzReason, busy: model.isSigningIn,
                                       identifier: "logSettings.qrz.signIn") { Task { await model.signIn() } }
                }
                if let problem = model.problem(LogbookSettingsModel.qrz) {
                    wrong(problem, id: "logSettings.qrz.problem")
                }
            }
        }
    }

    private func entry(_ name: String, @ViewBuilder _ field: () -> some View) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(name)
                .font(.footnote)
                .foregroundStyle(WorkspacePalette.textSecondary)
                .accessibilityHidden(true)
            field()
                .textInputAutocapitalization(.never)
                .autocorrectionDisabled()
                .padding(.horizontal, 10)
                .frame(minHeight: 44)
                .workspaceInset()
                .disabled(model.qrzReason != nil)
                .accessibilityLabel(name)
        }
    }

    private var services: some View {
        SetupPanelSection("Kept in step by the Core", tag: .core, note: Self.computerNote) {
            ForEach(LogbookSettingsModel.Service.allCases) { service in
                row(service.title, service.detail,
                    isOn: Binding { model.isOn(service) } set: { on in Task { await model.set(service, on) } },
                    reason: model.reason(service), problem: model.problem(service.rawValue),
                    id: "logSettings.\(service.rawValue)")
            }
        }
    }

    // MARK: The parts

    /// A switch, why it cannot be used under it, and what went wrong.
    private func row(_ title: String, _ detail: String, isOn: Binding<Bool>, reason: String? = nil, problem: String? = nil,
                     id: String) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            SetupSwitchRow(title: title, detail: detail, isOn: isOn, enabled: reason == nil, id: id)
            if let reason {
                Text(verbatim: reason)
                    .font(.footnote)
                    .foregroundStyle(WorkspacePalette.textSecondary)
                    .fixedSize(horizontal: false, vertical: true)
                    .accessibilityIdentifier("\(id).reason")
            }
            if let problem {
                wrong(problem, id: "\(id).problem")
            }
        }
    }

    private func wrong(_ text: String, id: String) -> some View {
        Text(verbatim: text)
            .font(.footnote)
            .foregroundStyle(ConnectChrome.warn)
            .fixedSize(horizontal: false, vertical: true)
            .accessibilityIdentifier(id)
    }
}
