// NereusSDR for iOS: Driving Mode's switch: off, no Driving tab or page is made; on, the tab stands second and Setup's dial rows work
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

@Suite("DrivingModeSwitch", .serialized)
@MainActor
struct DrivingModeSwitchTests {
    // MARK: The root

    @Test("off, the root makes no Driving page or model, and a saved Driving tab opens Panadapter",
          .timeLimit(.minutes(2)))
    func offMakesNoDriving() async throws {
        let rig = try await Rig.connected()
        rig.settings.navTab = .driving
        let window = rig.showRoot()
        defer { rig.close(window) }
        #expect(await settle { rig.app.swipes.panadapterShown && rig.app.longSession.bandShowing })
        await ShotWait.laidOut(window)
        #expect(tabIds(in: window) == ["panadapter", "modes", "tools", "radio", "setup"])
        #expect(selected(in: window) == ["panadapter"])
        #expect(rig.app.drivingPagesMadeForTesting == 0 && rig.app.driving == nil)
        await rig.app.disconnect()
    }

    @Test("turned on, the tab appears at once; turned off while it shows, Panadapter takes its place",
          .timeLimit(.minutes(2)))
    func followsTheSwitch() async throws {
        let rig = try await Rig.connected()
        rig.settings.navTab = .setup
        let window = rig.showRoot()
        defer { rig.close(window) }
        #expect(await settle { selected(in: window) == ["setup"] })
        #expect(rig.app.drivingPagesMadeForTesting == 0)

        rig.settings.drivingMode = true
        #expect(await settle {
            tabIds(in: window) == ["panadapter", "driving", "modes", "tools", "radio", "setup"]
        })
        #expect(selected(in: window) == ["setup"], "the switch left Setup")
        #expect(rig.app.drivingPagesMadeForTesting > 0)
        let driving = try #require(IPadShotTests.element("tab.driving", in: window))
        #expect(driving.accessibilityActivate())
        #expect(await settle { rig.settings.navTab == .driving && rig.app.longSession.bandShowing })
        #expect(!rig.app.swipes.panadapterShown)

        // Its state hears the tab go and come back, and is the same one after.
        let page = try #require(rig.app.driving)
        #expect(await settle { page.band.owesView })
        // Locked, the bar's other tabs open nothing.
        page.lock()
        await ShotWait.laidOut(window)
        _ = try #require(IPadShotTests.element("tab.setup", in: window)).accessibilityActivate()
        #expect(await settle { page.shakes == 1 })
        #expect(selected(in: window) == ["driving"])
        page.unlock()
        await ShotWait.laidOut(window)
        page.open(.band)
        let setup = try #require(IPadShotTests.element("tab.setup", in: window))
        #expect(setup.accessibilityActivate())
        #expect(await settle { page.page == .road && !page.band.owesView })
        let back = try #require(IPadShotTests.element("tab.driving", in: window))
        #expect(back.accessibilityActivate())
        #expect(await settle { page.band.owesView })
        #expect(rig.app.driving === page)

        rig.settings.drivingMode = false
        #expect(await settle { selected(in: window) == ["panadapter"] })
        #expect(tabIds(in: window) == ["panadapter", "modes", "tools", "radio", "setup"])
        #expect(rig.settings.navTab == .panadapter)
        #expect(await settle { rig.app.driving == nil })
        #expect(rig.app.swipes.panadapterShown)
        await rig.app.disconnect()
    }

    @Test("Keep the screen on is told the band shows on Panadapter and Driving, and not on the other four",
          .timeLimit(.minutes(2)))
    func keepScreenOn() async throws {
        let rig = try await Rig.connected()
        rig.settings.drivingMode = true
        for tab in AppTab.allCases {
            rig.settings.navTab = tab
            let window = rig.showRoot()
            #expect(await settle { selected(in: window) == [tab.rawValue] }, "\(tab.title) did not open")
            #expect(await settle { rig.app.longSession.bandShowing == (tab == .panadapter || tab == .driving) },
                    "\(tab.title)")
            rig.close(window)
        }
        await rig.app.disconnect()
    }

    // MARK: The bar

    @Test("an iPad's tabs are 132 points wide, and 116 when there are six, which fit the iPad mini upright")
    func itemWidth() {
        #expect(TabBar.itemWidth(tabs: 5) == 132)
        #expect(TabBar.itemWidth(tabs: 6) == 116)
        #expect(TabBar.itemWidth(tabs: 6) * 6 <= 744)
    }

    // MARK: Setup, General, Navigation

    @Test("the dial's three rows work with a dial picked or with Driving Mode on, and their line says so")
    func dialRows() {
        let bump = "On the Driving page the firmer bump is on every tenth step."
        #expect(!NavigationPage.dialRowsLive(dial: .off, drivingMode: false))
        #expect(NavigationPage.dialRowsLive(dial: .off, drivingMode: true))
        #expect(NavigationPage.dialNote(dial: .off, drivingMode: false) == NavigationPage.dialOffNote)
        // The rows work, so nothing says to pick a dial first.
        #expect(NavigationPage.dialNote(dial: .off, drivingMode: true) == bump)
        for dial in DialKind.allCases where dial != .off {
            #expect(NavigationPage.dialRowsLive(dial: dial, drivingMode: false))
            #expect(NavigationPage.dialRowsLive(dial: dial, drivingMode: true))
            #expect(NavigationPage.dialNote(dial: dial, drivingMode: false) == NavigationPage.stepNote)
            #expect(NavigationPage.dialNote(dial: dial, drivingMode: true).hasSuffix(bump))
        }
    }

    @Test("the Navigation page starts with Driving Mode, and grays the dial's rows only with both off",
          .timeLimit(.minutes(2)))
    func navigationPage() async throws {
        #expect(NavigationPage.drivingTitle == "Driving Mode")
        #expect(NavigationPage.drivingDetail
            == "Adds a Driving tab with a few large controls and PTT, for use on the road")
        let settings = try Self.freshSettings()
        #expect(settings.dialKind == .off)
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        for on in [false, true] {
            settings.drivingMode = on
            let size = CGSize(width: 402, height: 1300)
            let window = try show(NavigationStack { NavigationPage(settings: settings) }, size: size)
            defer { hide(window) }
            await ShotWait.laidOut(window)
            let first = try #require(IPadShotTests.element("drivingMode", in: window))
            let dial = try #require(IPadShotTests.element("dialKind.off", in: window))
            #expect(first.accessibilityFrame.maxY < dial.accessibilityFrame.minY)
            for id in ["dialDetentTicks", "dialKilohertzBumps", "dialReversed"] {
                let row = try #require(IPadShotTests.element(id, in: window), "\(id)")
                #expect(row.accessibilityTraits.contains(.notEnabled) == !on, "\(id)")
            }
            try write("navigation-driving-\(on ? "on" : "off")", window)
        }
    }

    // MARK: Pictures

    @Test("with the switch off the tab bar has its five tabs in order, named and placed as without Driving Mode; pictures of it off and on")
    func bars() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        // Each tab in the window, in points: its left and right edges, and the row's top and bottom.
        let places: [String: (tabs: [ClosedRange<CGFloat>], row: ClosedRange<CGFloat>)] = [
            "upright": ([11.3...69, 103.7...137.3, 185...217, 265.3...297.3, 345.7...377.7], 113...154),
            "sideways": ([183...284, 318...390.7, 424.7...489, 522.7...589, 623...691.3], 96...122),
            "ipad": ([71.7...144.3, 219...261.3, 355.3...389, 486.3...522, 617.3...654.7], 74.3...120),
        ]
        for on in [false, true] {
            for (name, width, sideways, iPad) in [("upright", 402.0, false, false), ("sideways", 874.0, true, false),
                                                  ("ipad", 744.0, false, true)] {
                let bar = VStack(spacing: 0) {
                    Spacer(minLength: 0)
                    TabBar(selection: .constant(.panadapter), sideways: sideways, iPad: iPad, drivingMode: on)
                }
                .background(ChromeColours.page)
                let window = try show(bar, size: CGSize(width: width, height: 160))
                defer { hide(window) }
                await ShotWait.laidOut(window)
                try write("tabbar-\(name)-\(on ? "on" : "off")", window)
                let items = tabs(in: window).map(\.element)
                guard !on else {
                    #expect(items.count == 6)
                    continue
                }
                #expect(items.map(\.accessibilityLabel) == ["Panadapter", "Modes", "Tools", "Radio", "Setup"], "\(name)")
                let place = try #require(places[name])
                for (item, across) in zip(items, place.tabs) {
                    let frame = item.accessibilityFrame
                    let wanted = CGRect(x: across.lowerBound, y: place.row.lowerBound,
                                        width: across.upperBound - across.lowerBound,
                                        height: place.row.upperBound - place.row.lowerBound)
                    #expect(frame.insetBy(dx: -0.5, dy: -0.5).contains(wanted)
                        && wanted.insetBy(dx: -0.5, dy: -0.5).contains(frame), "\(name): \(frame), not \(wanted)")
                }
            }
        }
    }

    // MARK: Inside

    private static func freshSettings() throws -> PhoneSettings {
        PhoneSettings(defaults: try #require(UserDefaults(suiteName: "DrivingModeSwitchTests-\(UUID().uuidString)")))
    }

    /// The app on the band, connected to a fake Core through Your Cores.
    @MainActor
    private struct Rig {
        let settings: PhoneSettings
        let app: AppModel
        let flow: ConnectionFlow
        let station: FakeStation
        /// As the test found it, put back as each root closes.
        let accessibility = SetupTypedEntryTests.applicationAccessibility()

        static func connected() async throws -> Rig {
            let settings = try DrivingModeSwitchTests.freshSettings()
            let app = AppModel(phoneSettings: settings)
            let station = try FakeStation()
            let stations = PairedStationStore(item: InMemorySecretItem())
            try stations.save(PairedStation(identityKey: station.identity.publicKey, label: "Rock",
                                            endpoints: [station.endpoint]))
            let flow = ConnectionFlow(app: app, dependencies: ConnectionFlow.Dependencies(
                keyStore: KeychainKeyStore(item: InMemorySecretItem()), stations: stations, kind: .phone,
                transportFactory: station.transportFactory, clock: TestLinkClock(),
                microphone: ConnectionFlowTests.FakeMicrophone(), network: ConnectionFlowTests.FakeNetwork(),
                appMajors: [1], now: Date.init, browser: nil))
            await flow.connect(to: try #require(flow.cores.first))
            // The flow follows the link on its own turns, after `connect` returns.
            try #require(await ShotWait.until { flow.screen == .band && app.connection == .connected })
            return Rig(settings: settings, app: app, flow: flow, station: station)
        }

        /// The app's root in a window of its own, read by accessibility.
        func showRoot() -> UIWindow {
            SetupTypedEntryTests.setApplicationAccessibility(true)
            let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 402, height: 874))
            window.rootViewController = ShotHosting.host(RootView().environmentObject(app).environmentObject(flow))
            window.makeKeyAndVisible()
            window.layoutIfNeeded()
            return window
        }

        func close(_ window: UIWindow) {
            window.isHidden = true
            window.rootViewController = nil
            SetupTypedEntryTests.setApplicationAccessibility(accessibility)
        }
    }

    private func tabs(in window: UIWindow) -> [(id: String, element: NSObject)] {
        AppTab.allCases.compactMap { tab in
            IPadShotTests.element("tab." + tab.rawValue, in: window).map { (tab.rawValue, $0) }
        }
        .sorted { $0.element.accessibilityFrame.minX < $1.element.accessibilityFrame.minX }
    }

    /// The tab bar's tabs, left to right.
    private func tabIds(in window: UIWindow) -> [String] {
        tabs(in: window).map(\.id)
    }

    /// The tabs drawn as chosen: one, always.
    private func selected(in window: UIWindow) -> [String] {
        tabs(in: window).filter { $0.element.accessibilityTraits.contains(.selected) }.map(\.id)
    }

    private func settle(_ condition: () -> Bool) async -> Bool {
        await ShotWait.until(condition)
    }

    private func show(_ view: some View, size: CGSize) throws -> UIWindow {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(view.preferredColorScheme(.dark))
        host.view.frame = window.frame
        window.rootViewController = host
        window.isHidden = false
        return window
    }

    private func hide(_ window: UIWindow) {
        window.isHidden = true
        window.rootViewController = nil
    }

    /// Writes the window with `NEREUS_DRIVING_SHOTS` set.
    private func write(_ name: String, _ window: UIWindow) throws {
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        if let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty,
           let data = image.pngData() {
            try data.write(to: URL(fileURLWithPath: directory).appendingPathComponent("\(name).png"))
        }
    }
}
