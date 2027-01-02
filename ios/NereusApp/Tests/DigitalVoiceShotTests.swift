// NereusSDR for iOS: NORA V2, PACE V1 and MONDRIAN on the Modes page and the flag, for comparing with the mockup
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// R-DV-11: the real Modes tab and the real radio screen with the flag's
/// Mode panel, on a stand-in Core, in each of the three modes: waiting,
/// receiving with a callsign, and with the Core's notice; then on a Core
/// from before them. Run on an iPhone simulator it draws the phone's shapes,
/// on an iPad's the iPad's. With `NEREUS_MODES_SHOTS` set to a directory
/// (through `TEST_RUNNER_NEREUS_MODES_SHOTS`), each is written there as
/// `dv-<shape>-<screen>.png`.
@Suite("NORA V2, PACE V1 and MONDRIAN on screen", .serialized)
@MainActor
struct DigitalVoiceShotTests {
    struct Shape: Sendable {
        let name: String
        let size: CGSize
        let safeArea: UIEdgeInsets
        var iPad = false
        var type: DynamicTypeSize = .large

        static let phone = Shape(name: "iphone", size: CGSize(width: 402, height: 874),
                                 safeArea: UIEdgeInsets(top: 62, left: 0, bottom: 34, right: 0))
        /// The narrowest iPhone the app runs on, as it is and with Display Zoom.
        static let small = Shape(name: "iphone-375", size: CGSize(width: 375, height: 667),
                                 safeArea: UIEdgeInsets(top: 20, left: 0, bottom: 0, right: 0))
        static let zoomed = Shape(name: "iphone-320", size: CGSize(width: 320, height: 568),
                                  safeArea: UIEdgeInsets(top: 20, left: 0, bottom: 0, right: 0))
        static let phoneSideways = Shape(name: "iphone-sideways", size: CGSize(width: 874, height: 402),
                                         safeArea: UIEdgeInsets(top: 0, left: 62, bottom: 21, right: 62))
        static let smallSideways = Shape(name: "iphone-375-sideways", size: CGSize(width: 667, height: 375),
                                         safeArea: .zero)
        static let upright = Shape(name: "ipad-upright", size: CGSize(width: 834, height: 1210),
                                   safeArea: UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0), iPad: true)
        static let sideways = Shape(name: "ipad-sideways", size: CGSize(width: 1210, height: 834),
                                    safeArea: UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0), iPad: true)

        func at(_ type: DynamicTypeSize, _ name: String) -> Shape {
            Shape(name: "\(self.name)-\(name)", size: size, safeArea: safeArea, iPad: iPad, type: type)
        }

        @MainActor static var all: [Shape] {
            UIDevice.current.userInterfaceIdiom == .pad ? [upright, sideways]
                : [phone, small, zoomed, small.at(.accessibility5, "largest-text"), phone.at(.accessibility5, "largest-text")]
        }
    }

    /// A model on a stand-in Core with the three modes, and the band's picture.
    func connected(radeStatus: Int64 = 4) async throws -> (AppModel, FakeStation) {
        let defaults = try #require(UserDefaults(suiteName: "DigitalVoiceShotTests"))
        let model = AppModel(displaySettings: BandDisplaySettingsStore(defaults: defaults))
        let station = try FakeStation(additions: [.remoteTx])
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory, clock: HeartbeatSoonLinkClock())
        #expect(await station.waitUntilLive())
        await station.deliver(.schema(try FakeStation.schema(ofClass: "SliceModel")))
        let json = try #require(ModesTabBindingTests.catalogueJSON(ModesTabBindingTests.anan))
        await catalogue(json, revision: 2, station)
        try await ModesTabBindingTests.addFrontEnd(station, model: model, catalogue: ModesTabBindingTests.anan,
                                                   radioHardwareVersion: 7)
        await ModesTabBindingTests.deliverCapabilities(station, model: model, [
            "radeStatusVersion": .int(radeStatus), "radeReasonVersion": .int(1),
        ])
        #expect(await ShotWait.until { model.main.modes.modes.count == 19 })
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
        return (model, station)
    }

    @Test("pressing a mode on the Modes page and in the flag's Mode panel asks the Core for it")
    func presses() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        let shape: Shape = UIDevice.current.userInterfaceIdiom == .pad ? .sideways : .phone
        var asked: [Int64] = []
        for tab in [AppTab.modes, .panadapter] {
            let window = try makeWindow(tab, shape, model)
            defer { close(window, model) }
            if tab == .panadapter {
                _ = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
                #expect(await ShotWait.until { model.main.slices.entries.contains { $0.id == 0 } })
                model.main.flagControls.toggle(.panel(0, .mode))
            }
            for mode in VoiceModeNames.neural {
                var button: NSObject?
                #expect(await ShotWait.until {
                    button = SetupTypedEntryTests.element("modesMode\(mode.label)", in: window)
                    return button != nil
                })
                #expect(try #require(button, "\(mode.label) on \(tab)").accessibilityActivate())
                asked.append(Int64(mode.id))
                #expect(await ShotWait.until { ModesTabBindingTests.modesWritten(station) == asked }, "\(mode.label) on \(tab)")
                await station.deliver(.delta(.init(key: "slice:0", properties: [
                    .init(ordinal: 2, name: "dspMode", value: .enumeration(Int64(mode.id))),
                ])))
                #expect(await ShotWait.until {
                    model.main.modes.modeLabel == mode.label
                        && SetupTypedEntryTests.element("modesMode\(mode.label)", in: window)?.accessibilityTraits.contains(.selected) == true
                }, "\(mode.label) on \(tab) does not light")
            }
        }
        #expect(!model.main.transmit.ptt.transmitting)
        await model.disconnect()
    }

    @Test("the Modes page and the toolbar fit every iPhone width, whatever the mode, the text size and the link",
          .enabled(if: UIDevice.current.userInterfaceIdiom == .phone))
    func fits() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await connected()
        // In voice, then in CW, whose rows are the page's widest.
        for mode in [16, 4] {
            await station.deliver(.delta(.init(key: "slice:0", properties: [
                .init(ordinal: 2, name: "dspMode", value: .enumeration(Int64(mode))),
            ])))
            #expect(await ShotWait.until { model.main.modes.modes.first { $0.lit }?.id == mode })
            for width in [320.0, 375, 390, 402] {
                for type in [DynamicTypeSize.large, .accessibility5] {
                    let page = UIHostingController(rootView: ModesPage(model: model.main.modes, micLevel: model.main.micLevel)
                        .environment(\.horizontalSizeClass, .compact).dynamicTypeSize(type))
                    let wide = page.sizeThatFits(in: CGSize(width: width, height: 10_000)).width
                    #expect(wide <= width + 0.5, "the Modes page is \(wide) wide in \(width), mode \(mode), \(type)")
                }
            }
        }
        for width in [320.0, 375, 390, 402, 440] {
            let shape = Shape(name: "toolbar", size: CGSize(width: width, height: 700), safeArea: .zero)
            let window = try makeWindow(.panadapter, shape, model)
            defer { close(window, model) }
            _ = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
            var others = 0.0
            for item in Toolbar.Item.allCases {
                let frame = try #require(SetupTypedEntryTests.element(item.rawValue, in: window), "no \(item)").accessibilityFrame
                if item != .link {
                    others += frame.width
                    #expect(frame.minX >= 0 && frame.maxX <= width, "\(item) at \(frame) leaves \(width)")
                }
            }
            // Beside them, the widest the link chip gets.
            for link in [LinkState(connection: .connected, roundTripMs: 999), LinkState(connection: .connected, roundTripMs: nil, offline: true),
                         LinkState(connection: .connected, roundTripMs: 999, relayed: true)] {
                let chip = UIHostingController(rootView: LinkChip(link: link, showsPath: link.relayed,
                                                                  stacked: width < Toolbar.stackedBelow,
                                                                  tight: width < Toolbar.tightBelow, core: nil).fixedSize())
                    .sizeThatFits(in: CGSize(width: 1_000, height: 100)).width
                let edges = link.relayed && width >= Toolbar.stackedBelow ? 4.0 : 8
                #expect(others + chip + edges <= width + 0.5, "\(link.spoken(core: nil)): \(others) + \(chip) in \(width)")
            }
        }
        await model.disconnect()
    }

    @Test("both screens in each mode, and on an older Core", .timeLimit(.minutes(10)))
    func shots() async throws {
        let (model, station) = try await connected()
        let catalog = try #require(model.main.catalogFeed.catalog)
        let shapes = Shape.all
        for mode in VoiceModeNames.neural {
            let name = try #require(VoiceModeNames.display(modeId: mode.id))
            let filter = try #require(catalog.filterPresets[mode.label]?.first)
            await station.deliver(.delta(.init(key: "slice:0", properties: [
                .init(ordinal: 1, name: "frequency", value: .f64(7_236_400)),
                .init(ordinal: 2, name: "dspMode", value: .enumeration(Int64(mode.id))),
                .init(ordinal: 3, name: "filterLow", value: .i64(Int64(filter.lowHz))),
                .init(ordinal: 4, name: "filterHigh", value: .i64(Int64(filter.highHz))),
            ])))
            for (state, synced, call, notice) in [("waiting", false, "", ""), ("receiving", true, "W1TLK", ""),
                                                  ("notice", false, "", "\(name) cannot send your callsign.")] {
                await station.deliver(.delta(.init(key: "slice:0", properties: [
                    .init(ordinal: 142, name: "snrDb", value: .f64(synced ? 6 : .nan)),
                    .init(ordinal: 143, name: "lastRadeRxCallsign", value: .utf8(call)),
                    .init(ordinal: 151, name: "radeSynced", value: .bool(synced)),
                    .init(ordinal: 152, name: "radeFreqOffsetHz", value: .f64(synced ? 12 : 0)),
                    .init(ordinal: 177, name: "digitalVoiceNotice", value: .utf8(notice)),
                ])))
                try #require(await ShotWait.until {
                    let rade = model.main.slices.entries.first { $0.id == 0 }?.rade
                    return rade?.prefix == (call.isEmpty ? name : call) && rade?.synced == synced
                        && rade?.noticeShown == (notice.isEmpty ? nil : notice)
                }, "\(mode.label) \(state)")
                for shape in shapes where state == "waiting" || !shape.name.contains("320") {
                    try await shoot(.panadapter, "flag-\(mode.label)-\(state)", shape, model)
                }
                if state == "waiting" {
                    for shape in shapes {
                        try await shoot(.modes, "modes-\(mode.label)", shape, model)
                    }
                }
            }
        }
        // A Core from before them has the slice in USB.
        await station.deliver(.delta(.init(key: "slice:0", properties: [
            .init(ordinal: 2, name: "dspMode", value: .enumeration(1)),
            .init(ordinal: 3, name: "filterLow", value: .i64(100)), .init(ordinal: 4, name: "filterHigh", value: .i64(3000)),
        ])))
        await catalogue(try #require(ModesTabBindingTests.withoutVoiceModes(ModesTabBindingTests.anan)), revision: 3, station)
        try #require(await ShotWait.until { model.main.modes.modes.filter { $0.reason != nil }.count == 3 })
        for shape in shapes {
            try await shoot(.modes, "modes-older-core", shape, model)
            try await shoot(.panadapter, "flag-older-core", shape, model)
        }
        await model.disconnect()
    }

    // MARK: Inside

    private func catalogue(_ json: String, revision: Int64, _ station: FakeStation) async {
        await station.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(json)),
            .init(ordinal: 1, name: "revision", value: .i64(revision)),
        ])))
    }

    func makeWindow(_ tab: AppTab, _ shape: Shape, _ model: AppModel) throws -> UIWindow {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: shape.size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(DigitalVoiceRoot(model: model, tab: tab, iPad: shape.iPad)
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

    func close(_ window: UIWindow, _ model: AppModel) {
        model.main.flagControls.close()
        window.isHidden = true
        window.rootViewController = nil
    }

    /// The radio screen is drawn with the flag alone, then with its Mode panel open.
    private func shoot(_ tab: AppTab, _ name: String, _ shape: Shape, _ model: AppModel) async throws {
        let window = try makeWindow(tab, shape, model)
        defer { close(window, model) }
        guard tab == .panadapter else {
            await ShotWait.laidOut(window)
            if name == "modes-NORA2", let scroll = Self.scrolls(in: window).max(by: { $0.contentSize.height < $1.contentSize.height }) {
                try write(window, "dv-\(shape.name)-\(name)")
                // The page's end, where Transmit is.
                scroll.setContentOffset(CGPoint(x: 0, y: max(scroll.contentSize.height - scroll.bounds.height - 640, 0)), animated: false)
                await ShotWait.laidOut(window)
                return try write(window, "dv-\(shape.name)-\(name)-transmit")
            }
            return try write(window, "dv-\(shape.name)-\(name)")
        }
        let draw = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        model.main.band.reset()
        BandFlagShotTests.feed(model.main.band, width: draw.requestedPixels, lines: Int(shape.size.height * 3))
        try await ShotWait.requireBandShown(model.main.band, in: window, after: draw)
        try write(window, "dv-\(shape.name)-\(name)")
        guard name.hasSuffix("waiting") || name.hasSuffix("older-core") else {
            return
        }
        model.main.flagControls.toggle(.panel(0, .mode))
        try await Task.sleep(for: .milliseconds(500))
        await ShotWait.laidOut(window)
        try write(window, "dv-\(shape.name)-\(name)-panel")
    }

    private static func scrolls(in view: UIView) -> [UIScrollView] {
        [view as? UIScrollView].compactMap { $0 } + view.subviews.flatMap(scrolls(in:))
    }

    func write(_ window: UIWindow, _ name: String) throws {
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        if let directory = ProcessInfo.processInfo.environment["NEREUS_MODES_SHOTS"], !directory.isEmpty,
           let data = image.pngData() {
            let url = URL(fileURLWithPath: directory).appendingPathComponent("\(name).png")
            try data.write(to: url)
            print("Wrote \(url.path)")
        }
    }
}

/// The app's root as `RootView` lays it out, on the tab drawn.
private struct DigitalVoiceRoot: View {
    @ObservedObject var model: AppModel
    let tab: AppTab
    let iPad: Bool

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                if tab == .modes {
                    ModesTab(app: model, main: model.main, flow: ConnectionFlow.live(app: model, kind: iPad ? .tablet : .phone))
                } else {
                    MainScreen(app: model, main: model.main)
                }
                TabBar(selection: .constant(tab), sideways: proxy.size.width > proxy.size.height, iPad: iPad)
            }
            .environment(\.uprightBandWidth, proxy.uprightBandWidth)
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
