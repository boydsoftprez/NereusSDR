// NereusSDR for iOS: the HamDV page against a fake Core that reports to the map: states, requests, message, pictures
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-31: New (R-DV-14). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// R-DV-14 and R-DV-11: the real app against a fake Core that reports to the
/// HamDV map (FakeStation+HamDV.swift) and connects nowhere. The page's web
/// address is caught, never opened. With `NEREUS_HAMDV_SHOTS` set to a
/// directory, the pages are written there as `hamdv-<shape>-<scene>.png`.
@Suite("HamDV", .serialized)
@MainActor
struct HamDVReporterTests {
    private typealias Shape = DigitalVoiceShotTests.Shape
    private typealias Scene = FakeStation.HamDVScene
    private static let waiting = "Waiting for a slice in NORA V2, PACE V1 or MONDRIAN"
    private let platform = TestPlatform()

    // MARK: The state and its requests

    @Test("the page and Spot Hub's row show the Core's state, also when another device changes it")
    func states() async throws {
        let (model, station) = try await connected()
        let hamdv = model.hamdv
        #expect(hamdv.coreReason == nil && !hamdv.running)
        #expect(hamdv.headerWords == ("Stopped", "Not connected to hamdv.rfcake.com"))
        #expect(model.spots.sourceLine(.hamDv) == "Stopped")
        #expect(SpotHubPage.dot(model.spots, .hamDv) == ConnectChrome.pillUnknown)
        let long = "The HamDV map refused the connection: too many stations. Trying again in 5 s."
        let cases: [(state: String, text: String, title: String, detail: String, dot: Color)] = [
            ("waiting", Self.waiting, "Waiting", Self.waiting, ConnectChrome.pillStale),
            ("connecting", "Connecting", "Connecting", "hamdv.rfcake.com", ConnectChrome.pillStale),
            ("connecting", "Lost the connection. Trying again in 5 s.", "Connecting",
             "Lost the connection. Trying again in 5 s.", ConnectChrome.pillStale),
            ("connected", "Connected", "Connected", "hamdv.rfcake.com", ConnectChrome.pillOn),
            ("error", long, "Error", long, ConnectChrome.pillOff),
        ]
        for entry in cases {
            await station.deliverHamdv(Scene(state: entry.state, text: entry.text))
            #expect(await settle { hamdv.station?.text == entry.text })
            #expect(hamdv.headerWords == (entry.title, entry.detail))
            #expect(hamdv.running && hamdv.runReason == nil)
            #expect(model.spots.sourceLine(.hamDv) == entry.text)
            #expect(SpotHubPage.dot(model.spots, .hamDv) == entry.dot)
        }
        // The Core's Auto-Start was skipped.
        await station.deliverHamdv(Scene(state: "off", text: HamDVReporterModel.identityReason, autoStart: true))
        #expect(await settle { hamdv.station?.autoStart == true })
        #expect(hamdv.headerWords == ("Stopped", HamDVReporterModel.identityReason))
        #expect(SpotHubPage.dot(model.spots, .hamDv) == ConnectChrome.pillStale)
        await model.disconnect()
        #expect(await settle { hamdv.coreReason == HamDVReporterModel.notConnectedReason })
        #expect(model.spots.sourceLine(.hamDv) == HamDVReporterModel.notConnectedReason)
    }

    @Test("Start, Stop and Auto-Start ask the Core, and its refusal shows in its words")
    func requests() async throws {
        let (model, station) = try await connected()
        let hamdv = model.hamdv
        hamdv.setRunning(true)
        #expect(await sent(station, "hamdv.start") == [])
        #expect(await settle { hamdv.station?.state == .connecting && hamdv.running })
        hamdv.setRunning(false)
        #expect(await sent(station, "hamdv.stop") == [])
        #expect(await settle { !hamdv.running })
        hamdv.setAutoStart(true)
        #expect(await sent(station, "hamdv.setAutoStart") == [.init(name: "on", value: .bool(true))])
        #expect(await settle { hamdv.station?.autoStart == true })
        station.refuseNext("hamdv.start", reason: "The Core does not run the HamDV map.")
        hamdv.setRunning(true)
        #expect(await settle { hamdv.note == "The Core does not run the HamDV map." })
        #expect(!hamdv.running)
        hamdv.setRunning(true)
        #expect(await settle { hamdv.running && hamdv.note == nil })
        await model.disconnect()
    }

    @Test("without a callsign or grid square Start is disabled and says so; Stop is not")
    func identity() async throws {
        let (model, station) = try await connected(identity: false)
        let hamdv = model.hamdv
        #expect(hamdv.identity == "Callsign not set \u{00B7} grid square not set")
        #expect(hamdv.runReason == HamDVReporterModel.identityReason && hamdv.coreReason == nil)
        #expect(hamdv.headerWords == ("Stopped", HamDVReporterModel.identityReason))
        hamdv.setRunning(true)
        #expect(hamdv.note == HamDVReporterModel.identityReason)
        await station.deliver(setting("User/Callsign", "W1AW"))
        #expect(await settle { hamdv.identity == "W1AW \u{00B7} grid square not set" })
        #expect(hamdv.runReason == HamDVReporterModel.identityReason)
        await station.deliverHamdv(Scene(state: "waiting", text: Self.waiting))
        #expect(await settle { hamdv.running && hamdv.runReason == nil })
        await station.deliverHamdv(Scene())
        await station.deliver(setting("User/GridSquare", "FN31"))
        #expect(await settle { hamdv.identity == "W1AW \u{00B7} FN31" && hamdv.runReason == nil })
        #expect(!station.messages.contains { AccessoryPagesTests.invoke($0)?.verb == "hamdv.start" })
        await model.disconnect()
    }

    // MARK: Receive only

    @Test("Show me as receive only asks the Core, follows it, and alone is disabled on a Core at version 1")
    func receiveOnly() async throws {
        let (model, station) = try await connected(additions: [.spots, .hamdvReceiveOnly])
        let hamdv = model.hamdv
        #expect(HamDVReporterModel.receiveOnlyTitle == "Show me as receive only")
        #expect(HamDVReporterModel.receiveOnlyDetail
            == "The map lists this station as receive only and never shows it transmitting. You can still transmit.")
        #expect(hamdv.receiveOnlyReason == nil && hamdv.station?.receiveOnly == false)
        let window = try makeWindow(tools(model, Self.page), .phone)
        defer { close(window) }
        let button = try await element("hamdv.receiveOnly", window)
        #expect(await settle { button.accessibilityFrame.height >= 43.9 && button.accessibilityFrame.width >= 43.9 },
                "\(button.accessibilityFrame)")
        #expect(button.accessibilityActivate())
        #expect(await sent(station, "hamdv.setReceiveOnly") == [.init(name: "on", value: .bool(true))])
        #expect(await settle { hamdv.station?.receiveOnly == true })
        // Another device turns it off.
        await station.deliverHamdv(Scene())
        #expect(await settle { hamdv.station?.receiveOnly == false })
        await model.disconnect()
        #expect(await settle { hamdv.receiveOnlyReason == HamDVReporterModel.notConnectedReason })

        let (older, olderStation) = try await connected()
        #expect(older.hamdv.coreReason == nil && older.hamdv.receiveOnlyReason == "Update the Core to use HamDV.")
        let page = try makeWindow(tools(older, Self.page), .phone)
        defer { close(page) }
        #expect(try await !isEnabled("hamdv.receiveOnly", page))
        #expect(try await isEnabled("hamdv.autoStart", page))
        older.hamdv.setReceiveOnly(true)
        #expect(older.hamdv.note == "Update the Core to use HamDV.")
        #expect(!olderStation.messages.contains { AccessoryPagesTests.invoke($0)?.verb == "hamdv.setReceiveOnly" })
        await older.disconnect()
    }

    // MARK: The message

    @Test("typing is kept when the Core's message changes, and Save hands it to the Core")
    func message() async throws {
        let (model, station) = try await connected()
        let hamdv = model.hamdv
        await station.deliverHamdv(Scene(message: "Testing NORA V2"))
        #expect(await settle { hamdv.messageText == "Testing NORA V2" })
        #expect(hamdv.messageDetail == "Up to 100 characters")
        hamdv.typeMessage("QRV on 20 ")
        #expect(hamdv.messageDetail == "Not saved. 9 of 100 characters")
        // Another device saves its own, and the state moves: the typing stays.
        await station.deliverHamdv(Scene(state: "connected", text: "Connected", message: "From the desktop"))
        #expect(await settle { hamdv.station?.message == "From the desktop" })
        #expect(hamdv.messageText == "QRV on 20 ")
        // Refused: the Core's words, and the typing stays.
        station.refuseNext("hamdv.setMessage", reason: "The Core could not read this request.")
        hamdv.saveMessage()
        #expect(await settle { hamdv.note == "The Core could not read this request." })
        #expect(hamdv.messageText == "QRV on 20 ")
        hamdv.saveMessage()
        #expect(await settle { hamdv.station?.message == "QRV on 20" && hamdv.draft == nil && hamdv.note == nil })
        #expect(hamdv.messageText == "QRV on 20" && hamdv.messageDetail == "Up to 100 characters")
        // Empty clears it.
        hamdv.typeMessage("")
        hamdv.saveMessage()
        #expect(await settle { hamdv.station?.message == "" && hamdv.draft == nil })
        // Too long says so and is not sent.
        hamdv.typeMessage(String(repeating: "x", count: 104))
        #expect(hamdv.messageTooLong)
        #expect(hamdv.messageDetail == "Shorten it to 100 characters to save it. It has 104.")
        hamdv.saveMessage()
        let texts = station.messages.compactMap(AccessoryPagesTests.invoke).filter { $0.verb == "hamdv.setMessage" }
            .map { $0.args.first?.value }
        #expect(texts == [.utf8("QRV on 20"), .utf8("QRV on 20"), .utf8("")])
        await model.disconnect()
    }

    @Test("Return in the field saves the message and adds no line")
    func returnSaves() async throws {
        let (model, station) = try await connected()
        let hamdv = model.hamdv
        let window = try makeWindow(tools(model, Self.page), .phone)
        defer { close(window) }
        window.makeKey()
        var field: UITextView?
        #expect(await settle { field = Self.textView(in: window); return field != nil })
        let view = try #require(field)
        #expect(view.becomeFirstResponder())
        view.insertText("QRV on 20")
        #expect(await settle { hamdv.messageText == "QRV on 20" })
        view.insertText("\n")
        #expect(await sent(station, "hamdv.setMessage") == [.init(name: "text", value: .utf8("QRV on 20"))])
        #expect(await settle { hamdv.station?.message == "QRV on 20" && hamdv.draft == nil })
        #expect(await settle { view.text == "QRV on 20" }, "the field reads \(view.text ?? "")")
        #expect(await settle { !view.isFirstResponder }, "the keyboard stays up")
        // A pasted text of several lines becomes one, and is not saved by itself.
        hamdv.typeMessage("QRV\non 40")
        #expect(await settle { view.text == "QRV on 40" }, "the field reads \(view.text ?? "")")
        #expect(hamdv.messageText == "QRV on 40" && hamdv.draft != nil)
        view.resignFirstResponder()
        await model.disconnect()
    }

    @Test("Spot Hub's row, then Start, Stop, Auto-Start, Save and the callsign row, pressed on the page")
    func presses() async throws {
        let (model, station) = try await connected()
        let hamdv = model.hamdv
        let window = try makeWindow(tools(model, [.spotHub]), .phone)
        defer { close(window) }
        func press(_ id: String) async throws {
            #expect(try await element(id, window).accessibilityActivate(), "\(id)")
        }
        try await press("spotHub.hamDv")
        try await press("hamdv.run")
        #expect(await sent(station, "hamdv.start") == [])
        #expect(await settle { hamdv.running })
        var stop: NSObject?
        for _ in 0..<100 where stop?.accessibilityLabel != "Stop" {
            stop = try await element("hamdv.run", window)
            try await Task.sleep(for: .milliseconds(20))
        }
        #expect(stop?.accessibilityLabel == "Stop")
        try await press("hamdv.run")
        #expect(await sent(station, "hamdv.stop") == [])
        #expect(await settle { !hamdv.running })
        try await press("hamdv.autoStart")
        #expect(await sent(station, "hamdv.setAutoStart") == [.init(name: "on", value: .bool(true))])
        #expect(await settle { hamdv.station?.autoStart == true })
        hamdv.typeMessage("QRV on 20")
        try await press("hamdv.save")
        #expect(await sent(station, "hamdv.setMessage") == [.init(name: "text", value: .utf8("QRV on 20"))])
        #expect(await settle { hamdv.station?.message == "QRV on 20" && hamdv.draft == nil })
        // A refusal shows in the Core's words, and a press clears it.
        station.refuseNext("hamdv.start", reason: "The Core does not run the HamDV map.")
        try await press("hamdv.run")
        #expect(try await element("accessoryRefusal", window).accessibilityLabel == "The Core does not run the HamDV map.")
        try await press("accessoryRefusal")
        #expect(hamdv.note == nil)
        try await press("hamdv.identity")
        _ = try await element("spotIdentity.callsign", window)
        await model.disconnect()
    }

    private static func textView(in view: UIView) -> UITextView? {
        (view as? UITextView) ?? view.subviews.lazy.compactMap(textView(in:)).first
    }

    // MARK: An older Core, and Spot Hub

    @Test("on an older Core the page is there, disabled, with the reason, and nothing is sent")
    func olderCore() async throws {
        let (model, station) = try await connected(additions: [.spots])
        let hamdv = model.hamdv
        let reason = "Update the Core to use HamDV."
        #expect(hamdv.coreReason == reason && hamdv.runReason == reason)
        #expect(hamdv.headerWords == ("Not running", reason))
        #expect(model.spots.sourceLine(.hamDv) == reason)
        #expect(SpotHubPage.dot(model.spots, .hamDv) == ConnectChrome.pillUnknown)
        let window = try makeWindow(tools(model, [.spotHub]), .phone)
        defer { close(window) }
        #expect(try await isEnabled("spotHub.hamDv", window))
        let page = try makeWindow(tools(model, Self.page), .phone)
        defer { close(page) }
        for id in ["hamdv.run", "hamdv.autoStart", "hamdv.save"] {
            #expect(try await !isEnabled(id, page), "\(id)")
        }
        #expect(try await isEnabled("hamdv.identity", page))
        hamdv.setRunning(true)
        hamdv.setAutoStart(true)
        hamdv.saveMessage()
        #expect(hamdv.note == reason)
        #expect(!station.messages.contains { AccessoryPagesTests.invoke($0)?.verb.hasPrefix("hamdv.") == true })
        await model.disconnect()
    }

    @Test("HamDV follows FreeDV in Spot Hub and has no spot pill")
    func inSpotHub() {
        #expect(SpotsModel.Source.allCases.map(\.title)
            == ["Cluster", "RBN", "WSJT-X", "SpotCollector", "POTA", "FreeDV", "HamDV", "PSK Reporter"])
        #expect(!SpotsModel.Source.withSpots.contains(.hamDv) && SpotsModel.Source.withSpots.count == 7)
    }

    @Test("Open the map hands the browser the map's address, only on a tap")
    func openTheMap() async throws {
        let (model, _) = try await connected()
        var opened: [URL] = []
        let window = try makeWindow(tools(model, Self.page).environment(\.openURL, OpenURLAction { url in
            opened.append(url)
            return .handled
        }), .phone)
        defer { close(window) }
        let button = try await element("hamdv.openMap", window)
        #expect(opened.isEmpty)
        #expect(button.accessibilityActivate())
        #expect(await settle { !opened.isEmpty })
        #expect(opened.map(\.absoluteString) == ["https://hamdv.rfcake.com/"])
        await model.disconnect()
    }

    @Test("the words are plain")
    func plainWords() {
        #expect(HamDVReporterModel.notice == "The map is public. It shows your callsign, grid, frequency, message and who you hear, while a slice is in NORA V2, PACE V1 or MONDRIAN.")
        #expect(HamDVReporterModel.identityReason == FakeStation.hamdvIdentityReason)
        #expect(HamDVReporterModel.olderCoreReason == "Update the Core to use HamDV.")
    }

    // MARK: Pictures

    @Test("the page with Show me as receive only on, and on a Core at version 1", .timeLimit(.minutes(10)))
    func receiveOnlyShots() async throws {
        let (model, station) = try await connected(additions: [.spots, .hamdvReceiveOnly])
        await station.deliverHamdv(Scene(state: "connected", text: "Connected", receiveOnly: true))
        try #require(await settle { model.hamdv.station?.receiveOnly == true })
        try await shoot("receive-only", model, Self.page)
        await model.disconnect()
        let (older, _) = try await connected()
        try await shoot("receive-only-older-core", older, Self.page)
        await older.disconnect()
    }

    @Test("Spot Hub and the page in each state", .timeLimit(.minutes(10)))
    func shots() async throws {
        let (model, station) = try await connected(identity: false)
        let hamdv = model.hamdv
        await station.deliverSpots()
        let log: [Scene.Sent] = [
            .init("2026-12-31T22:41:07Z", "Heard VE3WOW in MONDRIAN, SNR 11 dB"),
            .init("2026-12-31T22:40:52Z", "Heard MONDRIAN, no callsign, SNR 9 dB"),
            .init("2026-12-31T22:40:20Z", "MONDRIAN, receiving"),
            .init("2026-12-31T22:39:58Z", "MONDRIAN, transmitting"),
            .init("2026-12-31T22:39:33Z", "Message: Testing MONDRIAN on 20, 100 W and a vertical. Reports welcome."),
            .init("2026-12-31T22:39:32Z", "MONDRIAN, receiving"),
            .init("2026-12-31T22:39:32Z", "Frequency 14.236000 MHz, USB"),
        ]
        let message = "Testing MONDRIAN on 20, 100 W and a vertical. Reports welcome."
        func scene(_ name: String, _ scene: Scene, route: [ToolsTab.Page] = Self.page) async throws {
            await station.deliverHamdv(scene)
            try #require(await settle { hamdv.station?.text == scene.text && hamdv.station?.message == scene.message
                    && hamdv.station?.autoStart == scene.autoStart && hamdv.station?.sent.count == scene.sent.count })
            try await shoot(name, model, route)
        }
        try await scene("no-identity", Scene(text: HamDVReporterModel.identityReason))
        await station.deliver(setting("User/Callsign", "W1AW"))
        await station.deliver(setting("User/GridSquare", "FN31"))
        try #require(await settle { hamdv.runReason == nil })
        try await scene("hub-stopped", Scene(), route: [.spotHub])
        try await scene("stopped", Scene())
        try await scene("auto-start", Scene(autoStart: true, message: message))
        try await scene("waiting", Scene(state: "waiting", text: Self.waiting, message: message))
        try await scene("connecting", Scene(state: "connecting", text: "Connecting", message: message))
        let connected = Scene(state: "connected", text: "Connected", autoStart: true, message: message, sent: log)
        try await scene("connected", connected)
        try await scene("hub-connected", connected, route: [.spotHub])
        hamdv.typeMessage("QRV PACE V1 after 2300")
        try await scene("typing", connected)
        hamdv.typeMessage(message)
        try await scene("error", Scene(state: "error", text: "The HamDV map refused the connection: this callsign is already connected from another program, close that one first and wait a minute. Trying again in 60 s.",
                                       autoStart: true, message: message, sent: log))
        hamdv.note = "The Core has not confirmed this change."
        try await scene("refused", Scene(message: message))
        await model.disconnect()

        let (older, olderStation) = try await self.connected(additions: [.spots])
        await olderStation.deliverSpots()
        try #require(await settle { older.spots.status(.dxCluster).state == .connected })
        try await shoot("older-core", older, Self.page)
        try await shoot("hub-older-core", older, [.spotHub])
        await older.disconnect()
    }

    // MARK: Inside

    private static let page: [ToolsTab.Page] = [.spotHub, .spotHubPage(.source(.hamDv))]

    private func connected(additions: FakeStation.Additions = [.spots, .hamdv],
                           identity: Bool = true) async throws -> (AppModel, FakeStation) {
        let defaults = try #require(UserDefaults(suiteName: "HamDVReporterTests-\(UUID().uuidString)"))
        let model = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                             displaySettings: BandDisplaySettingsStore(defaults: defaults), platform: platform.platform)
        let station = try FakeStation(additions: additions)
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        #expect(await settle { model.connection == .connected && model.hamdv.connected })
        if identity {
            await station.deliver(setting("User/Callsign", "W1AW"))
            await station.deliver(setting("User/GridSquare", "FN31"))
            #expect(await settle { model.hamdv.identity == "W1AW \u{00B7} FN31" })
        }
        #expect(await settle { (model.hamdv.station != nil) == additions.contains(.hamdv) })
        return (model, station)
    }

    private func setting(_ key: String, _ value: String) -> LinkMessage {
        .settingsValue(LinkMessage.SettingsValue(key: key, origin: "", properties: [.init(name: key, value: .utf8(value))]))
    }

    private func sent(_ station: FakeStation, _ verb: String) async -> [LinkMessage.PropertyEntry]? {
        await station.waitForMessage(within: .seconds(30)) { AccessoryPagesTests.invoke($0)?.verb == verb }
            .flatMap(AccessoryPagesTests.invoke)?.args
    }

    private func settle(_ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(30)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(20))
        }
        return condition()
    }

    private func tools(_ model: AppModel, _ route: [ToolsTab.Page], iPad: Bool = false, sideways: Bool = false) -> some View {
        VStack(spacing: 0) {
            ToolsTab(app: model, flow: ConnectionFlow.live(app: model, kind: iPad ? .tablet : .phone),
                     spots: model.spots, route: route)
            TabBar(selection: .constant(.tools), sideways: sideways, iPad: iPad)
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }

    private func makeWindow(_ content: some View, _ shape: Shape) throws -> UIWindow {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: shape.size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(content
            .environment(\.horizontalSizeClass, shape.iPad ? .regular : .compact)
            .environment(\.iPadLayout, IPadLayout.arrangement(horizontal: shape.iPad ? .regular : .compact, size: shape.size))
            .dynamicTypeSize(shape.type)
            .preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        window.layoutIfNeeded()
        let own = host.view.safeAreaInsets
        host.additionalSafeAreaInsets = UIEdgeInsets(top: shape.safeArea.top - own.top, left: -own.left,
                                                     bottom: shape.safeArea.bottom - own.bottom, right: -own.right)
        return window
    }

    private func close(_ window: UIWindow) {
        window.isHidden = true
        window.rootViewController = nil
    }

    private func element(_ id: String, _ window: UIWindow) async throws -> NSObject {
        // Typing in a field turns the test app's accessibility off again.
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        var found: NSObject?
        _ = await settle { found = SetupTypedEntryTests.element(id, in: window); return found != nil }
        return try #require(found, "no \(id)")
    }

    private func isEnabled(_ id: String, _ window: UIWindow) async throws -> Bool {
        try await !element(id, window).accessibilityTraits.contains(.notEnabled)
    }

    /// The page as the device shows it, then scrolled to its end when it is longer than the screen.
    private func shoot(_ name: String, _ model: AppModel, _ route: [ToolsTab.Page]) async throws {
        let phone = UIDevice.current.userInterfaceIdiom == .phone
        for shape in Shape.all + (phone ? [.zoomed.at(.accessibility5, "largest-text")] : []) {
            let sideways = shape.size.width > shape.size.height
            let window = try makeWindow(tools(model, route, iPad: shape.iPad, sideways: sideways), shape)
            defer { close(window) }
            await ShotWait.laidOut(window)
            try write(window, "hamdv-\(shape.name)-\(name)")
            guard let scroll = Self.pageScroll(in: window) else {
                continue
            }
            let end = scroll.contentSize.height + scroll.adjustedContentInset.bottom - scroll.bounds.height
            guard end > 1 else {
                continue
            }
            scroll.setContentOffset(CGPoint(x: 0, y: end), animated: false)
            await ShotWait.laidOut(window)
            try write(window, "hamdv-\(shape.name)-\(name)-end")
        }
    }

    /// The tallest scroll view in the window: the page's.
    private static func pageScroll(in view: UIView) -> UIScrollView? {
        let below = view.subviews.compactMap(pageScroll(in:))
        return (below + [view as? UIScrollView].compactMap { $0 }).max { $0.bounds.height < $1.bounds.height }
    }

    private func write(_ window: UIWindow, _ name: String) throws {
        guard let directory = ProcessInfo.processInfo.environment["NEREUS_HAMDV_SHOTS"], !directory.isEmpty else { return }
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        try #require(image.pngData()).write(to: URL(fileURLWithPath: directory).appendingPathComponent("\(name).png"))
    }
}
