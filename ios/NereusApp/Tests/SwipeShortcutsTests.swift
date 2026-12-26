// NereusSDR for iOS: the Panadapter tab's swipes: their settings, their zones, and the TX panel by swipe that never keys
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-10-25: Roundtable plan Task 18, the swipes on the panadapter and the
// never-key rule for the TX panel opened by one. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.
// 2026-10-25: Roundtable plan Task 19, the phone's defaults asked for as a
// phone's, so the suite reads the same on an iPad. J.J. Boyd (KG4VCF),
// AI-assisted via Claude Code.
// 2026-12-26: An open panel hides the band under it from VoiceOver. J.J. Boyd
// (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Spec 11.3 (Swipes) and S1: three swipes mapped in Setup, saved on this
/// phone, RX panel, TX panel and Roundtable on my frequency by default;
/// 18-point edge zones that end above PTT, a drag that heads in and not
/// along; nothing while a sheet or panel is up or off the Panadapter tab;
/// and the TX panel opened by a swipe never keys. With `NEREUS_MAIN_SHOTS`
/// set, a swipe part way in, the panels opened from either side, and
/// Setup's rows are written there for the board.
@Suite("Swipes on the panadapter", .serialized)
@MainActor
struct SwipeShortcutsTests {
    private let platform = TestPlatform()

    // MARK: Settings

    private static func settings() throws -> (PhoneSettings, UserDefaults) {
        let defaults = try #require(UserDefaults(suiteName: "SwipeShortcutsTests-\(UUID().uuidString)"))
        return (PhoneSettings(defaults: defaults, isPad: false), defaults)
    }

    @Test("the defaults are RX panel, TX panel and Roundtable on my frequency, and nothing is changed")
    func defaults() throws {
        let (settings, _) = try Self.settings()
        #expect(settings.swipeLeftEdge == .rxPanel)
        #expect(settings.swipeRightEdge == .txPanel)
        #expect(settings.swipeUpTabBar == .roundtableMine)
        #expect(!settings.swipesChanged)
        #expect(SwipeTarget.allCases.map(\.rawValue)
                == ["off", "rxPanel", "txPanel", "roundtableMine", "roundtableAll", "spotHub", "tools"])
        #expect(SwipeTarget.allCases.map(\.title)
                == ["Off", "RX panel", "TX panel", "Roundtable, my frequency", "Roundtable, all frequencies",
                    "Spot Hub", "Tools"])
    }

    @Test("a mapping is saved on this phone, lights Reset, and Reset brings back every default")
    func mappingAndReset() throws {
        let (settings, defaults) = try Self.settings()
        settings.swipeLeftEdge = .off
        settings.swipeUpTabBar = .spotHub
        #expect(settings.swipesChanged)
        #expect(defaults.string(forKey: "phone.swipe.leftEdge") == "off")
        #expect(defaults.string(forKey: "phone.swipe.upTabBar") == "spotHub")
        // Kept: a new settings object on the same store reads them back.
        let again = PhoneSettings(defaults: defaults, isPad: false)
        #expect(again.swipeLeftEdge == .off && again.swipeUpTabBar == .spotHub && again.swipeRightEdge == .txPanel)
        // Mapped back by hand, nothing is changed.
        settings.swipeLeftEdge = .rxPanel
        settings.swipeUpTabBar = .roundtableMine
        #expect(!settings.swipesChanged)
        settings.swipeRightEdge = .tools
        #expect(settings.swipesChanged)
        settings.resetSwipes()
        #expect(!settings.swipesChanged)
        #expect(settings.swipeRightEdge == .txPanel)
        #expect(defaults.string(forKey: "phone.swipe.rightEdge") == nil)
        // A value this app does not know reads as the default.
        defaults.set("sideways", forKey: "phone.swipe.leftEdge")
        #expect(settings.swipeLeftEdge == .rxPanel)
    }

    // MARK: Zones and drags

    @Test("the edge zones are 18 points wide, inside a sideways band's insets, and end above PTT")
    func zones() {
        let size = CGSize(width: 402, height: 600)
        let ptt = PttButton.frame(bandSize: size, leadingInset: 0)
        let foot = ptt.minY - SwipeShortcuts.aboveControls
        func origin(_ x: CGFloat, _ y: CGFloat, leading: CGFloat = 0, trailing: CGFloat = 0) -> SwipeOrigin? {
            SwipeShortcuts.edgeOrigin(start: CGPoint(x: x, y: y), bandSize: size, zoneFoot: foot,
                                      leadingInset: leading, trailingInset: trailing)
        }
        #expect(origin(0, 100) == .leftEdge)
        #expect(origin(17.9, 100) == .leftEdge)
        #expect(origin(18, 100) == nil)
        #expect(origin(201, 100) == nil)
        #expect(origin(384.1, 100) == .rightEdge)
        #expect(origin(401, 100) == .rightEdge)
        #expect(origin(384, 100) == nil)
        // Sideways, under the rounded corners: the zone begins inside the inset.
        #expect(origin(50, 100, leading: 44) == .leftEdge)
        #expect(origin(63, 100, leading: 44) == nil)
        #expect(origin(402 - 50, 100, trailing: 44) == .rightEdge)
        // A drag that starts on PTT, or just above it, is never a swipe.
        #expect(origin(ptt.midX, ptt.midY) == nil)
        #expect(origin(ptt.minX + 1, ptt.minY + 1) == nil)
        #expect(origin(2, foot - 1) == .leftEdge)
        #expect(origin(2, foot) == nil)
        #expect(origin(400, foot + 1) == nil)
        #expect(origin(2, -1) == nil)
    }

    @Test("a swipe is a drag in, more in than along; any other drag there is the band's")
    func claims() {
        #expect(SwipeShortcuts.claims(.leftEdge, translation: CGSize(width: 20, height: 5)))
        #expect(!SwipeShortcuts.claims(.leftEdge, translation: CGSize(width: -20, height: 0)))
        #expect(!SwipeShortcuts.claims(.leftEdge, translation: CGSize(width: 6, height: 30)))
        #expect(SwipeShortcuts.claims(.rightEdge, translation: CGSize(width: -20, height: 5)))
        #expect(!SwipeShortcuts.claims(.rightEdge, translation: CGSize(width: 20, height: 0)))
        #expect(SwipeShortcuts.claims(.tabBar, translation: CGSize(width: 3, height: -20)))
        #expect(!SwipeShortcuts.claims(.tabBar, translation: CGSize(width: 30, height: -10)))
        #expect(!SwipeShortcuts.claims(.tabBar, translation: CGSize(width: 0, height: 20)))
        #expect(SwipeShortcuts.inward(.rightEdge, CGSize(width: -90, height: 0)) == 90)
        #expect(SwipeShortcuts.inward(.tabBar, CGSize(width: 0, height: -40)) == 40)
    }

    @Test("let go 72 points in, or flicked to 160, the page opens; shorter, it springs back")
    func opens() {
        #expect(SwipeShortcuts.opens(distance: 72, predicted: 72))
        #expect(!SwipeShortcuts.opens(distance: 71, predicted: 100))
        #expect(SwipeShortcuts.opens(distance: 30, predicted: 160))
        #expect(SwipeTarget.txPanel.detail == "Opening it never keys")
        #expect(SwipeTarget.off.detail == "The edge goes back to dragging the band")
        #expect(SwipeOrigin.leftEdge.edge == .leading && SwipeOrigin.rightEdge.edge == .trailing
                && SwipeOrigin.tabBar.edge == .bottom)
    }

    @Test("a swipe follows the finger, opens what it is mapped to, and a short one springs back")
    func model() throws {
        let (settings, _) = try Self.settings()
        let swipes = SwipeShortcutModel(settings: settings)
        #expect(swipes.begin(.rightEdge))
        #expect(swipes.drag == .init(origin: .rightEdge, target: .txPanel, distance: 0))
        // One at a time.
        #expect(!swipes.begin(.leftEdge))
        swipes.move(120)
        #expect(swipes.drag?.distance == 120)
        swipes.move(-10)
        #expect(swipes.drag?.distance == 0)
        #expect(!swipes.end(distance: 40, predicted: 60, reduceMotion: true))
        #expect(swipes.opened == nil && swipes.drag == nil)
        #expect(swipes.begin(.leftEdge))
        #expect(swipes.end(distance: 200, predicted: 200))
        #expect(swipes.opened == .init(serial: 1, origin: .leftEdge, target: .rxPanel))
        swipes.finish()
        #expect(swipes.drag == nil)
        settings.swipeUpTabBar = .tools
        #expect(swipes.begin(.tabBar))
        #expect(swipes.end(distance: 100, predicted: 100))
        #expect(swipes.opened == .init(serial: 2, origin: .tabBar, target: .tools))
        swipes.finish()
    }

    @Test("nothing swipes while Off, while a sheet or panel is up, or off the Panadapter tab")
    func blocked() throws {
        let (settings, _) = try Self.settings()
        let swipes = SwipeShortcutModel(settings: settings)
        settings.swipeLeftEdge = .off
        #expect(!swipes.begin(.leftEdge))
        #expect(swipes.begin(.rightEdge))
        swipes.cancel(reduceMotion: true)
        #expect(swipes.drag == nil)
        swipes.panelsUp = true
        #expect(!swipes.begin(.rightEdge) && !swipes.begin(.tabBar))
        swipes.panelsUp = false
        swipes.panadapterShown = false
        #expect(!swipes.begin(.rightEdge))
        swipes.panadapterShown = true
        #expect(swipes.begin(.rightEdge))
        swipes.cancel(reduceMotion: true)
    }

    @Test("a flag's menu or the number pad on the band stops a swipe")
    func bandPopoversBlock() async throws {
        let (model, station) = try await connected(additions: [.remoteTx, .roundtable])
        try await MainScreenShotTests.fill(station)
        #expect(await settle { model.main.slices.entries.count == 2 })
        let swipes = model.swipes
        swipes.attach(tuning: model.main.tuning, flagControls: model.main.flagControls)
        #expect(!swipes.blocked)
        model.main.flagControls.toggle(.more(0))
        #expect(model.main.flagControls.open != nil)
        #expect(!swipes.begin(.rightEdge))
        model.main.flagControls.close()
        model.main.tuning.openPad(sliceId: 0)
        #expect(model.main.tuning.pad != nil)
        #expect(!swipes.begin(.leftEdge))
        model.main.tuning.closePad()
        #expect(swipes.begin(.leftEdge))
        swipes.cancel(reduceMotion: true)
        await model.disconnect()
    }

    // MARK: Against a fake Core

    @Test("REGRESSION: the TX panel opened by a swipe never keys: no tx.key, the radio unkeyed")
    func txPanelBySwipeNeverKeys() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        var asks: [String] = []
        transmit.keyObserver = { asks.append($0) }
        defer { transmit.keyObserver = nil }
        let (window, _) = try host(SwipeHost(model: model))
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        await ShotWait.laidOut(window)
        #expect(SetupTypedEntryTests.element("txPanelDrawer", in: window) == nil)
        let swipes = model.swipes
        #expect(await settle { !swipes.blocked })
        #expect(swipes.begin(.rightEdge))
        swipes.move(160)
        #expect(swipes.end(distance: 160, predicted: 240))
        #expect(await settle { SetupTypedEntryTests.element("txPanelDrawer", in: window) != nil })
        #expect(await settle { swipes.drag == nil && swipes.panelsUp })
        // Give anything that would key time to reach the Core.
        try await Task.sleep(for: .seconds(1))
        #expect(asks.isEmpty)
        #expect(Self.verbs(station, "tx.key") == 0)
        #expect(!station.keyed)
        #expect(transmit.ptt.state == .idle)
        // With the panel up, another swipe opens nothing.
        #expect(!swipes.begin(.leftEdge))
        // The control: MOX on the same panel does key, so the count above can see a key.
        transmit.tapPtt()
        #expect(asks == ["tap"])
        #expect(await settle { transmit.ptt.state.isKeyed && station.keyed })
        #expect(Self.verbs(station, "tx.key") >= 1, "tx.key sent \(Self.verbs(station, "tx.key")) times")
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state == .idle && !station.keyed })
        await model.disconnect()
    }

    @Test("the RX and TX panels follow the finger in from the swipe's side, and a short drag springs back")
    func panelsFollowAndSpringBack() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        let (window, _) = try host(SwipeHost(model: model))
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        await ShotWait.laidOut(window)
        let swipes = model.swipes
        #expect(await settle { !swipes.blocked })
        // Part way in: the RX panel shows, its right edge under the finger.
        #expect(swipes.begin(.leftEdge))
        swipes.move(120)
        let drawer = try #require(await element("rxPanelDrawer", in: window))
        let frame = drawer.accessibilityFrame
        #expect(abs(frame.maxX - 120) < 2)
        // Let go short: it springs back and is gone.
        #expect(!swipes.end(distance: 40, predicted: 50))
        #expect(await settle { swipes.drag == nil })
        #expect(await settle { SetupTypedEntryTests.element("rxPanelDrawer", in: window) == nil })
        // Mapped to the left edge, the TX panel comes in from the left.
        model.phoneSettings.swipeLeftEdge = .txPanel
        #expect(swipes.begin(.leftEdge))
        swipes.move(100)
        let tx = try #require(await element("txPanelDrawer", in: window))
        #expect(abs(tx.accessibilityFrame.maxX - 100) < 2)
        #expect(swipes.end(distance: 100, predicted: 100))
        #expect(await settle { swipes.panelsUp && swipes.drag == nil })
        #expect(await settle {
            (SetupTypedEntryTests.element("txPanelDrawer", in: window)?.accessibilityFrame.minX ?? -1) < 1
        })
        #expect(Self.verbs(station, "tx.key") == 0)
        await model.disconnect()
    }

    // MARK: VoiceOver under a panel

    @Test("REGRESSION: an open panel hides the band under it from VoiceOver, and PTT only where it lies over PTT")
    func openPanelHidesTheBandUnderIt() async throws {
        guard UIDevice.current.userInterfaceIdiom == .phone else { return }
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected(additions: [.remoteTx, .roundtable])
        try await MainScreenShotTests.fill(station)
        #expect(await settle { model.main.slices.entries.count == 2 })
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        let (window, _) = try host(SwipeHost(model: model))
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        _ = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        func reads(_ id: String) -> Bool { Self.voiceOverReads(id, in: window) }
        func tap(_ id: String) async throws {
            let button = try #require(await element(id, in: window))
            #expect(button.accessibilityActivate(), "\(id) did not activate")
        }
        #expect(await settle { reads("flagA") && reads("ptt") })
        // What the flag hides for itself stays hidden.
        #expect(!reads("flagLetterA"))
        // The TX panel at the right: slice A's flag is under its keys, PTT beside it.
        try await tap("txPanel")
        #expect(await settle { reads("txTune") && reads("txAmpPins") && !reads("flagA") })
        #expect(reads("ptt"))
        try await tap("txPanel")
        #expect(await settle { !reads("txPanelDrawer") && reads("flagA") && reads("ptt") })
        // The RX panel at the left lies over PTT, which must not key for a control of the panel's.
        try await tap("rxPanel")
        #expect(await settle { reads("rxPanelDrawer") && !reads("flagA") && !reads("ptt") })
        // On the air PTT reads again, to unkey.
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.transmitting && reads("ptt") })
        #expect(!reads("flagA"))
        transmit.tapPtt()
        #expect(await settle { !transmit.ptt.transmitting && !reads("ptt") })
        try await tap("rxPanel")
        #expect(await settle { !reads("rxPanelDrawer") && reads("flagA") && reads("ptt") })
        await model.disconnect()
    }

    /// Asked of the app's own elements, which VoiceOver reads. A UI test
    /// cannot ask: its tree keeps what is hidden, a whole hidden tab too, and
    /// a group's frame there grows with anything drawn in it.
    @Test("REGRESSION: on its side, the band's button column is its buttons alone to VoiceOver, and an open panel hides them")
    func buttonColumnIsItsButtonsAndHidesUnderAPanel() async throws {
        guard UIDevice.current.userInterfaceIdiom == .phone else { return }
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected(additions: [.remoteTx, .roundtable])
        try await MainScreenShotTests.fill(station)
        #expect(await settle { model.main.slices.entries.count == 2 })
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        let (window, _) = try host(SwipeHost(model: model), size: CGSize(width: 874, height: 402))
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        _ = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        func reads(_ id: String) -> Bool { Self.voiceOverReads(id, in: window) }
        func tap(_ id: String) async throws {
            let button = try #require(await element(id, in: window))
            #expect(button.accessibilityActivate(), "\(id) did not activate")
        }
        let ids = ["fold", "rx", "tnf", "band", "antenna", "display", "vax", "attenuator"].map { "bandColumn.\($0)" }
        #expect(await settle { ids.allSatisfy(reads) })
        // +TNF is grayed, so its reason is drawn beside the buttons.
        let notch = try #require(await element("bandColumn.tnf", in: window))
        #expect(notch.accessibilityTraits.contains(.notEnabled))
        let column = try #require(await element("bandColumn", in: window)).accessibilityFrame
        var buttons = CGRect.null
        for id in ids {
            buttons = buttons.union(try #require(await element(id, in: window)).accessibilityFrame)
        }
        #expect(column.insetBy(dx: -1, dy: -1).contains(buttons), "\(column), its buttons \(buttons)")
        #expect(column.width < buttons.width + 10, "\(column), its buttons \(buttons)")
        for panel in ["txPanel", "rxPanel"] {
            try await tap(panel)
            #expect(await settle { reads(panel + "Drawer") && !ids.contains(where: reads) }, "in reach under \(panel)")
            try await tap(panel)
            #expect(await settle { !reads(panel + "Drawer") && ids.allSatisfy(reads) }, "not back after \(panel)")
        }
        await model.disconnect()
    }

    /// Diagnostic branch only.
    @Test("DIAGNOSTIC: what VoiceOver has of the column, each way")
    func columnVariantsForVoiceOver() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        var out = ""
        for variant in ["A", "C", "D", "E", "G", "K"] {
            ColumnVariant.name = variant
            let (model, station) = try await connected(additions: [.remoteTx, .roundtable])
            try await MainScreenShotTests.fill(station)
            _ = await settle { model.main.slices.entries.count == 2 }
            model.main.band.endpointId = 1
            model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
            let (window, _) = try host(SwipeHost(model: model), size: CGSize(width: 874, height: 402))
            _ = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
            let ids = ["fold", "rx", "tnf", "band", "antenna", "display", "vax", "attenuator"].map { "bandColumn.\($0)" }
            func note(_ state: String) async {
                try? await Task.sleep(for: .seconds(1.5))
                let column = SetupTypedEntryTests.element("bandColumn", in: window)
                out += "\(variant) \(state): bandColumn read \(Self.voiceOverReads("bandColumn", in: window)),"
                    + " frame \(column?.accessibilityFrame ?? .null), hides its own \(column?.accessibilityElementsHidden ?? false),"
                    + " buttons read \(ids.filter { Self.voiceOverReads($0, in: window) }.count) of 8\n"
            }
            await note("closed")
            for panel in ["txPanel", "rxPanel"] {
                _ = await element(panel, in: window)?.accessibilityActivate()
                await note(panel)
                _ = await element(panel, in: window)?.accessibilityActivate()
                await note(panel + " closed again")
            }
            window.isHidden = true
            window.rootViewController = nil
            await model.disconnect()
        }
        ColumnVariant.name = "A"
        let folder = try #require(ProcessInfo.processInfo.environment["NEREUS_MODES_SHOTS"])
        try out.write(toFile: folder + "/column-voiceover.txt", atomically: true, encoding: .utf8)
    }

    @Test("PTT at the band's left foot is under a panel from the left and beside one from the right")
    func panelOverPtt() {
        for size in [CGSize(width: 402, height: 700), CGSize(width: 375, height: 600)] {
            let ptt = PttButton.frame(bandSize: size, leadingInset: 0)
            #expect(MainScreen.panelCovers(ptt, side: .leading, inset: 0, bandWidth: size.width))
            #expect(!MainScreen.panelCovers(ptt, side: .trailing, inset: 0, bandWidth: size.width))
        }
        let sideways = CGSize(width: 874, height: 300)
        let ptt = PttButton.frame(bandSize: sideways, leadingInset: 62)
        #expect(MainScreen.panelCovers(ptt, side: .leading, inset: 62, bandWidth: sideways.width))
        #expect(!MainScreen.panelCovers(ptt, side: .trailing, inset: 62, bandWidth: sideways.width))
    }

    // MARK: Shots

    @Test("shots: a swipe part way in, the TX panel from the right and the left, and Setup's rows")
    func shots() async throws {
        let (model, station) = try await connected(additions: [.remoteTx, .roundtable])
        try await MainScreenShotTests.fill(station)
        #expect(await settle { model.main.slices.entries.count == 2 })
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        try await station.deliverRoundtable(RoundtableToolsPageTests.bandScene())
        #expect(await settle { model.roundtable.rooms.count == RoundtableToolsPageTests.bandRooms.count })
        let swipes = model.swipes
        try await shootBand("swipe-rx-part-way", model: model) {
            #expect(await settle { !swipes.blocked })
            #expect(swipes.begin(.leftEdge))
            swipes.move(150)
        }
        swipes.cancel(reduceMotion: true)
        try await shootBand("swipe-tx-open-right", model: model) {
            #expect(await settle { !swipes.blocked })
            #expect(swipes.begin(.rightEdge))
            swipes.move(200)
            #expect(swipes.end(distance: 200, predicted: 200))
            #expect(await settle { swipes.drag == nil })
        }
        model.phoneSettings.swipeLeftEdge = .txPanel
        try await shootBand("swipe-tx-open-left", model: model) {
            #expect(await settle { !swipes.blocked })
            #expect(swipes.begin(.leftEdge))
            swipes.move(200)
            #expect(swipes.end(distance: 200, predicted: 200))
            #expect(await settle { swipes.drag == nil })
        }
        try await shootSetup("swipe-setup-changed", settings: model.phoneSettings)
        model.phoneSettings.resetSwipes()
        try await shootSetup("swipe-setup-defaults", settings: model.phoneSettings)
        #expect(Self.verbs(station, "tx.key") == 0)
        await model.disconnect()
    }

    // MARK: Helpers

    private func connected(additions: FakeStation.Additions = [.remoteTx]) async throws -> (AppModel, FakeStation) {
        let defaults = try #require(UserDefaults(suiteName: "SwipeShortcutsTests-\(UUID().uuidString)"))
        let model = AppModel(phoneSettings: PhoneSettings(defaults: defaults, isPad: false),
                             displaySettings: BandDisplaySettingsStore(defaults: defaults),
                             platform: platform.platform)
        model.main.transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let station = try FakeStation(additions: additions)
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("", short: "", keyed: false)
                + [.init(ordinal: 3, name: "txSliceId", value: .i64(0)),
                   .init(ordinal: 17, name: "stopSerial", value: .i64(0))])))
        #expect(await settle { model.main.transmit.permitted && model.connection == .connected })
        return (model, station)
    }

    /// Whether VoiceOver can reach the element `id`: a view that hides its
    /// elements hides everything in it.
    private static func voiceOverReads(_ id: String, in root: NSObject) -> Bool {
        var queue: [NSObject] = [root]
        var visited = 0
        while !queue.isEmpty, visited < 20_000 {
            let node = queue.removeFirst()
            visited += 1
            if node.accessibilityElementsHidden {
                continue
            }
            if SetupTypedEntryTests.identifier(node) == id {
                return true
            }
            if let elements = node.accessibilityElements as? [NSObject] {
                queue += elements
            } else {
                let count = node.accessibilityElementCount()
                if count != NSNotFound, count > 0 {
                    queue += (0..<count).compactMap { node.accessibilityElement(at: $0) as? NSObject }
                }
            }
            if let view = node as? UIView {
                queue += view.subviews
            }
        }
        return false
    }

    private static func verbs(_ station: FakeStation, _ verb: String) -> Int {
        station.messages.compactMap(TransmitScreenTests.invoke).filter { $0.verb == verb }.count
    }

    private func settle(seconds: Double = 30, _ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(50))
        }
        return condition()
    }

    private func element(_ id: String, in window: UIWindow) async -> NSObject? {
        var found: NSObject?
        _ = await settle(seconds: 10) {
            found = SetupTypedEntryTests.element(id, in: window)
            return found != nil
        }
        return found
    }

    private func host<Content: View>(_ content: Content,
                                     size: CGSize = CGSize(width: 402, height: 874)) throws -> (UIWindow, UIView) {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(content.preferredColorScheme(.dark))
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        return (window, host.view)
    }

    private func write(_ name: String, _ window: UIWindow) throws {
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        if let directory = ProcessInfo.processInfo.environment["NEREUS_MAIN_SHOTS"], !directory.isEmpty,
           let data = image.pngData() {
            let url = URL(fileURLWithPath: directory).appendingPathComponent("\(name).png")
            try data.write(to: url)
            print("Wrote \(url.path)")
        }
    }

    private func shootBand(_ name: String, model: AppModel, then setUp: () async throws -> Void) async throws {
        let size = CGSize(width: 402, height: 874)
        let (window, _) = try host(SwipeHost(model: model), size: size)
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let bandDraw = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        let band = model.main.band
        BandFlagShotTests.feed(band, width: bandDraw.requestedPixels, lines: Int(size.height * 3))
        try await ShotWait.requireBandShown(band, in: window, after: bandDraw)
        try await setUp()
        try await Task.sleep(for: .milliseconds(400))
        try write(name, window)
    }

    private func shootSetup(_ name: String, settings: PhoneSettings) async throws {
        settings.swipeLeftEdge = name.hasSuffix("changed") ? .txPanel : settings.swipeLeftEdge
        let (window, _) = try host(NavigationStack { NavigationPage(settings: settings) }, size: CGSize(width: 402, height: 1100))
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        await ShotWait.laidOut(window)
        try await Task.sleep(for: .milliseconds(300))
        try write(name, window)
    }
}

/// The app's Panadapter tab as `RootView` lays it out, with the swipes on.
private struct SwipeHost: View {
    @ObservedObject var model: AppModel

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, swipes: model.swipes)
                    // As RootView shows it, which decides what VoiceOver reads.
                    .tabShown(true)
                TabBar(selection: .constant(.panadapter), sideways: proxy.size.width > proxy.size.height)
            }
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
