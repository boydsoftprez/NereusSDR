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

    @Test("both screens in each mode, and on an older Core", .timeLimit(.minutes(10)))
    func shots() async throws {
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
            "radeStatusVersion": .int(4), "radeReasonVersion": .int(1),
        ])
        #expect(await ShotWait.until { model.main.modes.modes.count == 19 })
        model.main.band.endpointId = 1
        model.main.band.receive(.context(try #require(BandFlagShotTests.context())))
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

    /// The radio screen is drawn with the flag alone, then with its Mode panel open.
    private func shoot(_ tab: AppTab, _ name: String, _ shape: Shape, _ model: AppModel) async throws {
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
        defer {
            model.main.flagControls.close()
            window.isHidden = true
            window.rootViewController = nil
        }
        window.layoutIfNeeded()
        let own = host.view.safeAreaInsets
        host.additionalSafeAreaInsets = UIEdgeInsets(top: shape.safeArea.top - own.top, left: -own.left,
                                                     bottom: shape.safeArea.bottom - own.bottom, right: -own.right)
        guard tab == .panadapter else {
            await ShotWait.laidOut(window)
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

    private func write(_ window: UIWindow, _ name: String) throws {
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
