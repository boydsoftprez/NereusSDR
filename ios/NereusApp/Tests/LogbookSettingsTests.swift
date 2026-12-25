// NereusSDR for iOS: Logbook settings, the phone's place, the Core's services, and a Core's logbook from Your Cores
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Station logbook plan Task 32 (design sections 9.4 and 9.5). The Core and
/// its services are stand-ins, and so is the phone's place.
@Suite("Logbook settings", .serialized, .timeLimit(.minutes(5)))
@MainActor
struct LogbookSettingsTests {
    final class FakeLocator: PhoneLocator {
        var permission: PhoneLocatorPermission
        var answer = PhoneLocatorPermission.allowed
        var asked = 0
        var located = 0

        init(permission: PhoneLocatorPermission = .notAsked) {
            self.permission = permission
        }

        func ask() async -> PhoneLocatorPermission {
            asked += 1
            permission = answer
            return answer
        }

        func locate() async -> (latitude: Double, longitude: Double)? {
            located += 1
            return (41.7148, -72.7272)
        }
    }

    private func page(_ shack: LogbookShack, _ locator: FakeLocator = FakeLocator()) -> LogbookSettingsModel {
        LogbookSettingsModel(logbook: shack.logbook, settings: shack.app.phoneSettings, place: PhonePlace(locator: { locator }))
    }

    @Test("this phone's settings start as the design has them and are kept")
    func kept() throws {
        let suite = "LogbookSettings-\(UUID().uuidString)", defaults = try #require(UserDefaults(suiteName: suite))
        defer { defaults.removePersistentDomain(forName: suite) }
        var settings = PhoneSettings(defaults: defaults)
        #expect(settings.logButtonShown && settings.logStaysOpen && settings.logPanelShown)
        #expect(!settings.logFromHere && !settings.logSuggestNearby)
        settings.logButtonShown = false
        settings.logStaysOpen = false
        settings.logPanelShown = false
        settings.logFromHere = true
        settings.logSuggestNearby = true
        settings = PhoneSettings(defaults: defaults)
        #expect(!settings.logButtonShown && !settings.logStaysOpen && !settings.logPanelShown)
        #expect(settings.logFromHere && settings.logSuggestNearby)
    }

    @Test("a switch asks the Core, shows why the Core said no, and one it does not offer stays with its reason")
    func services() async throws {
        let shack = try await LogbookShack(), core = shack.station.coreLog, page = page(shack)
        #expect(page.reason(.wavelog) == "Core offline")
        core.setService("qrz", .init())
        core.setService("wavelog", .init(enabled: true))
        core.setService("qrzLogbook", .init(enabled: false, refusal: "QRZ did not take the key."))
        core.setService("eqsl", nil)
        core.setService("pota", nil)
        core.setService("sota", nil)
        await shack.connect()
        await page.read()
        #expect(page.reason(.wavelog) == nil && page.isOn(.wavelog))
        #expect(page.reason(.eqsl) == "This Core does not offer eQSL. Updating the Core may help.")
        #expect(page.nearbyReason == "This Core does not offer parks and summits. Updating the Core may help.")
        await page.set(.wavelog, false)
        #expect(!page.isOn(.wavelog) && core.service("wavelog")?.enabled == false)
        await page.set(.qrzLogbook, true)
        #expect(!page.isOn(.qrzLogbook) && page.problem("qrzLogbook") == "QRZ did not take the key.")
        await page.set(.eqsl, true)
        #expect(core.serviceRequests == ["wavelog set enabled=false", "qrzLogbook set enabled=true"])
        // Signed in to another account on a computer: it is off until its question is answered there.
        var other = FakeCoreLog.Service(state: "off", enabled: false)
        other.needsStart = true
        core.setService("eqsl", other)
        await page.read()
        #expect(page.reason(.eqsl) == nil && !page.isOn(.eqsl))
        await page.set(.eqsl, true)
        #expect(!page.isOn(.eqsl) && core.service("eqsl")?.enabled == false)
        #expect(page.problem("eqsl")
            == "It is off. In Setup on a computer, choose whether to send contacts from today or the older ones too.")
        // Not signed in yet: that is done on a computer.
        core.setService("eqsl", .init(state: "off", signedIn: false, enabled: false))
        await page.read()
        #expect(page.reason(.eqsl) == "Sign in to eQSL on a computer first.")
        await shack.app.disconnect()
        #expect(page.reason(.wavelog) == "Core offline" && page.qrzReason == "Core offline")
    }

    @Test("the QRZ sign-in is typed once, sent once, and nothing of it stays")
    func signIn() async throws {
        let shack = try await LogbookShack(), core = shack.station.coreLog, page = page(shack)
        core.setService("qrz", .init(state: "off", signedIn: false, enabled: true, refusal: "QRZ did not know this sign-in."))
        await shack.connect()
        await page.read()
        #expect(!page.isSignedIn && page.qrzReason == nil)
        await page.signIn()
        #expect(core.serviceRequests.isEmpty && page.problem("qrz") == "Enter your QRZ username and password.")
        page.user = "invented"
        page.password = "made up words"
        await page.signIn()
        #expect(page.password.isEmpty && page.problem("qrz") == "QRZ did not know this sign-in." && page.user == "invented")
        core.setService("qrz", .init(state: "off", signedIn: false))
        page.password = "made up words"
        await page.signIn()
        #expect(page.isSignedIn && page.password.isEmpty && page.user.isEmpty && page.problem("qrz") == nil)
        #expect(core.serviceRequests == ["qrz signIn password user", "qrz signIn password user"])
        await page.signOut()
        #expect(!page.isSignedIn)
        page.user = "invented"
        page.forget()
        #expect(page.user.isEmpty)
        // One this phone may not change says so.
        core.setService("qrz", .init(signedIn: false, canSignIn: false))
        await page.read()
        #expect(page.qrzReason == "This \(page.here) may not change the Core's sign-ins.")
    }

    @Test("the phone's place is asked for only when a setting that needs it is turned on, and only the grid is kept")
    func place() async throws {
        let shack = try await LogbookShack(), locator = FakeLocator(), page = page(shack, locator)
        await page.read()
        #expect(locator.asked == 0 && locator.located == 0)
        await page.setFromHere(true)
        #expect(locator.asked == 1 && locator.located == 1 && shack.app.phoneSettings.logFromHere)
        #expect(page.place.grid == "FN31pr" && page.place.problem == nil)
        await page.setNearby(true)
        #expect(locator.asked == 1, "asked once")
        await page.setFromHere(false)
        #expect(page.place.grid == "FN31pr")
        await page.setNearby(false)
        #expect(page.place.grid == nil)
        // Refused: the switch goes back and says why.
        let refusing = FakeLocator()
        refusing.answer = .refused
        let other = self.page(shack, refusing)
        await other.setFromHere(true)
        #expect(!shack.app.phoneSettings.logFromHere && other.place.problem == PhonePlace.refusedReason && refusing.located == 0)
    }

    @Test("a place becomes its grid square")
    func grids() {
        for (latitude, longitude, grid) in [(41.7148, -72.7272, "FN31pr"), (-90, -180, "AA00aa"), (90, 180, "RR99xx"), (0, 0, "JJ00aa"),
                                            (7.34, 134.48, "PJ77fi")] {
            #expect(PhonePlace.grid(latitude: latitude, longitude: longitude) == grid)
        }
        #expect(PhonePlace.grid(latitude: .nan, longitude: 0) == nil && PhonePlace.grid(latitude: 91, longitude: 0) == nil)
    }

    @Test("copying the log again keeps what waits, and needs the Core")
    func copyAgain() async throws {
        let shack = try await LogbookShack(), page = page(shack)
        await page.copyAgain()
        #expect(page.copyProblem?.isEmpty == false)
        await shack.connect()
        try shack.log(Array(try LogbookShack.invented().prefix(60)))
        await shack.tell()
        await page.copyAgain()
        #expect(page.copyProblem == nil && page.contacts == 60)
    }

    // MARK: Your Cores

    @Test("a Core's logbook opens from Your Cores after a restart with no Core in reach, and what is logged goes out later")
    func savedLogbook() async throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent("saved-logbook-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: folder) }
        let station = try FakeStation(fixture: "session-device-sign-in", additions: [.logbook])
        let other = try FakeStation(fixture: "session-device-sign-in")
        let stations = PairedStationStore(item: InMemorySecretItem())
        try stations.save(PairedStation(identityKey: other.identity.publicKey, label: "Invented attic", endpoints: [other.endpoint]))
        try stations.save(PairedStation(identityKey: station.identity.publicKey, label: "Invented shack", endpoints: [station.endpoint]))
        let core = Base64URL.encode(station.identity.publicKey)
        // The first run: the shack's log is copied, a contact is logged without it, and the app is closed.
        let first = AppModel(phoneSettings: try Self.settings(), logbookFolder: folder)
        await first.logbook.use(core: Base64URL.encode(other.identity.publicKey))
        await first.logbook.use(core: core)
        #expect(!first.logbook.hasLog(core: core), "one only chosen has no log here yet")
        await first.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await ShotWait.until { first.logbook.hasLog(core: core) }, "copied")
        await first.disconnect()
        first.logEntry.choose(other: true)
        first.logEntry.chooseBand("20m")
        first.logEntry.call = "W1QRA"
        #expect(await first.logEntry.log())

        let app = AppModel(phoneSettings: try Self.settings(), logbookFolder: folder)
        let flow = ConnectionFlow(app: app, dependencies: ConnectionFlow.Dependencies(
            keyStore: KeychainKeyStore(item: InMemorySecretItem()), stations: stations, kind: .phone,
            transportFactory: station.transportFactory, clock: TestLinkClock(),
            microphone: ConnectionFlowTests.FakeMicrophone(), network: ConnectionFlowTests.FakeNetwork(),
            appMajors: [1], now: Date.init, browser: nil))
        let shack = try #require(flow.cores.first { $0.label == "Invented shack" })
        let attic = try #require(flow.cores.first { $0.label == "Invented attic" })
        #expect(flow.hasLogbook(shack) && !flow.hasLogbook(attic), "a Core only connected to has no row")
        flow.openLogbook(of: shack)
        #expect(flow.readingLogbook?.id == shack.id)
        #expect(await ShotWait.until { app.logbook.client.copy != nil })
        await app.logbook.refresh()
        #expect(app.logbook.rows.map(\.call) == ["W1QRA"] && app.logbook.client.waiting == 1)
        // Logged, edited and searched with no Core.
        app.logEntry.choose(other: true)
        app.logEntry.chooseBand("40m")
        app.logEntry.call = "K4QSH"
        #expect(await app.logEntry.log())
        let made = try #require(app.logbook.rows.first)
        #expect(await app.logbook.edit(made, ["NAME": "Alma"], title: "Edited W1QRA") == nil)
        app.logbook.search = "alma"
        await app.logbook.refresh()
        #expect(app.logbook.rows.map(\.call) == ["W1QRA"])
        app.logbook.search = ""
        flow.closeLogbook()
        #expect(flow.readingLogbook == nil && flow.screen == .cores)
        // The Core answers again: both go out.
        await flow.connect(to: shack)
        #expect(await ShotWait.until { station.coreLog.head >= 2 && app.logbook.client.waiting == 0 })
        await flow.disconnect()
    }

    private static func settings() throws -> PhoneSettings {
        PhoneSettings(defaults: try #require(UserDefaults(suiteName: "LogbookSettings-\(UUID().uuidString)")))
    }

    // MARK: Pictures

    @Test("pictures of the settings, with a Core, without one, and at the largest text, and of a Core's logbook row")
    func pictures() async throws {
        let shack = try await LogbookShack(), core = shack.station.coreLog
        shack.logbook.stationGrid = { "EM85aa" }
        let model = page(shack)
        core.setService("qrz", .init())
        core.setService("wavelog", .init(enabled: true))
        core.setService("qrzLogbook", .init(state: "off", signedIn: false, enabled: false))
        core.setService("eqsl", nil)
        core.setService("pota", nil)
        core.setService("sota", nil)
        await shack.connect()
        try shack.log(try LogbookShack.invented())
        await shack.tell()
        let settings = shack.app.phoneSettings
        let long: CGFloat = 1750
        try await shoot("settings", height: long) { LogbookSettingsPage(model: model, settings: settings) }
        core.setService("qrz", .init(state: "off", signedIn: false))
        try await shoot("settings-signed-out", height: long) { LogbookSettingsPage(model: model, settings: settings) }
        try await shoot("settings-largest", height: 2600, type: .accessibility5) { LogbookSettingsPage(model: model, settings: settings) }
        // Your Cores shows the row for a Core whose log was copied.
        let identity = Base64URL.encode(shack.station.identity.publicKey)
        await shack.logbook.use(core: identity)
        #expect(await ShotWait.until { shack.logbook.hasLog(core: identity) })
        await shack.logbook.use(core: "invented core")
        await shack.app.disconnect()
        try await shoot("settings-no-core", height: long) { LogbookSettingsPage(model: model, settings: settings) }

        let stations = PairedStationStore(item: InMemorySecretItem())
        try stations.save(PairedStation(identityKey: shack.station.identity.publicKey, label: "Invented shack",
                                        endpoints: [StationEndpoint(host: "192.0.2.40")]))
        let flow = ConnectionFlow(app: shack.app, dependencies: ConnectionFlow.Dependencies(
            keyStore: KeychainKeyStore(item: InMemorySecretItem()), stations: stations, kind: .phone,
            transportFactory: shack.station.transportFactory, clock: TestLinkClock(),
            microphone: ConnectionFlowTests.FakeMicrophone(), network: ConnectionFlowTests.FakeNetwork(),
            appMajors: [1], now: Date.init, browser: nil))
        try await shoot("your-cores") { YourStationsScreen(flow: flow) }
        await shack.logbook.use(core: "invented core")
        try await shoot("saved-logbook") { SavedLogbook(app: shack.app, core: "Invented shack") {} }
    }

    private static func scrollView(in view: UIView) -> UIScrollView? {
        view as? UIScrollView ?? view.subviews.lazy.compactMap { scrollView(in: $0) }.first
    }

    private func shoot(_ name: String, height: CGFloat? = nil, type: DynamicTypeSize = .large,
                       @ViewBuilder _ content: () -> some View) async throws {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: CGSize(width: scene.screen.bounds.width, height: height ?? scene.screen.bounds.height))
        window.windowLevel = .alert + 1
        window.rootViewController = ShotHosting.host(content().preferredColorScheme(.dark).dynamicTypeSize(type))
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        await ShotWait.laidOut(window)
        try await Task.sleep(for: .milliseconds(700))
        await ShotWait.laidOut(window)
        LogButtonShotTests.write(window, "logbook-\(name)")
        if let scroll = Self.scrollView(in: window), type.isAccessibilitySize {
            // The rest, from the foot.
            scroll.setContentOffset(CGPoint(x: 0, y: max(0, scroll.contentSize.height - scroll.bounds.height)), animated: false)
            await ShotWait.laidOut(window)
            LogButtonShotTests.write(window, "logbook-\(name)-2")
        }
    }
}
