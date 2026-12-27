// NereusSDR for iOS: pictures of the Driving tab's road page in each state, on each screen it is drawn on
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusLink
import NereusMedia
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// R-IOS-63. With `NEREUS_DRIVING_SHOTS` set to a directory each picture is
/// written there, for comparing with the mockup. Each is also checked:
/// nothing scrolls, and every control is on the screen, inside its safe area.
@Suite("Driving page pictures", .serialized, .timeLimit(.minutes(10)))
@MainActor
struct DrivingShotTests {
    enum State: String, CaseIterable, Sendable {
        case ready, transmitting, moving, locked, muted, lost, nodisplay
    }

    @Test("the road page in each state on each screen", arguments: State.allCases, DrivingScreen.all)
    func road(_ state: State, _ screen: DrivingScreen) async throws {
        let rig = try await DrivingTransmitTests.Rig(inView: state == .moving ? 1 : 0)
        let window = try await DrivingWindow(rig, screen: screen)
        switch state {
        case .ready, .locked, .muted:
            window.feed()
        case .transmitting:
            window.feed()
            try await rig.tapAndKey()
            await rig.fake.deliver(TransmitScreenTests.txStateDelta([
                .init(ordinal: 9, name: "forwardPowerWatts", value: .f64(82)), .init(name: "swr", value: .f64(1.3)),
            ]))
            #expect(await Eventually.holds { rig.transmit.meterRule.forwardW == 82 })
            await window.drawn()
        case .moving:
            window.feed()
            rig.driving.tap()
            #expect(rig.driving.moving?.letter == "B")
        case .lost:
            window.feed()
            await rig.loseLink()
        case .nodisplay:
            #expect(await Eventually.holds { rig.page.band.emptyText != nil })
        }
        if state == .locked {
            rig.page.lock()
        }
        if state == .muted {
            rig.model.setAudioMuted(true)
        }
        // A frame just now, so the words for none do not come while the picture is taken.
        await window.drawn()
        #expect(window.scrollViews.isEmpty, "the page scrolls")
        if state == .lost {
            // Between two tries the chip shows no word.
            #expect(await Eventually.holds { rig.linkLost })
        }
        try window.write("road-\(state.rawValue)-\(screen)")

        var ids = ["drivingSlice", "drivingFrequency", "drivingMeter", "drivingBand", "drivingTuneDown",
                   "drivingBandButton", "drivingTuneUp", "drivingVolumeDown", "drivingMute", "drivingVolumeUp", "drivingPtt"]
        ids += state == .transmitting ? ["txPill"] : state == .locked ? ["drivingUnlock"] : ["drivingLock", "drivingSettings"]
        let safe = window.safeFrame
        for id in ids {
            let element = try #require(window.element(id), "\(id) is not on the page")
            let frame = element.accessibilityFrame
            #expect(safe.insetBy(dx: -0.5, dy: -0.5).contains(frame), "\(id) at \(frame) leaves \(safe)")
            if id.hasPrefix("drivingTune") || id.hasPrefix("drivingVolume") || ["drivingMute", "drivingBandButton"].contains(id) {
                #expect(frame.height >= (screen.sideways ? 50 : 60) - 0.5, "\(id) is \(frame.height) high")
            }
        }
        await window.close()
        await rig.end()
    }

    @Test("the Settings page, and the road page's words for a slice it cannot tune")
    func others() async throws {
        let upright = try #require(DrivingScreen.all.first { $0.description == "402-upright" })
        let sideways = try #require(DrivingScreen.all.first { $0.description == "402-sideways" })
        let rig = try await DrivingTransmitTests.Rig()
        for screen in [upright, sideways] {
            let window = try await DrivingWindow(rig, screen: screen)
            rig.page.open(.settings)
            await window.drawn()
            #expect(window.element("drivingDone") != nil && window.element("drivingRfPower") != nil)
            try window.write("settings-\(screen)")
            rig.page.close()
            await window.close()
        }
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 35, name: "locked", value: .bool(true)), .init(ordinal: 1, name: "frequency", value: .f64(14_255_000)),
        ])))
        #expect(await Eventually.holds { rig.page.tuning.reason == "Slice A is locked." })
        let window = try await DrivingWindow(rig, screen: upright)
        window.feed()
        await window.drawn()
        try window.write("road-slicelocked-402-upright")
        await window.close()
        await rig.end()
    }
}

/// The Driving tab over the tab bar in a window of one screen's size and safe area.
@MainActor
final class DrivingWindow {
    let rig: DrivingTransmitTests.Rig
    let screen: DrivingScreen
    private let window: UIWindow
    private let accessibility = SetupTypedEntryTests.applicationAccessibility()

    init(_ rig: DrivingTransmitTests.Rig, screen: DrivingScreen, onScreen: Bool = true) async throws {
        self.rig = rig
        self.screen = screen
        SetupTypedEntryTests.setApplicationAccessibility(true)
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: screen.size)
        window.windowLevel = .alert + 1
        // The connect flow names this phone by its own key; the rig's name stays.
        let transmitName = rig.transmit.thisDeviceId
        let slicesName = rig.model.main.slices.thisDeviceId
        let flow = ConnectionFlow.live(app: rig.model, kind: .phone)
        rig.transmit.thisDeviceId = transmitName
        rig.model.main.slices.thisDeviceId = slicesName
        let host = ShotHosting.host(DrivingWindowRoot(model: rig.model, flow: flow, driving: rig.page, screen: screen,
                                                      onScreen: onScreen)
            .environment(\.dynamicTypeSize, screen.type).preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        // The simulator's own safe area out, the screen's in.
        let own = window.safeAreaInsets
        let wanted = screen.safeArea
        host.additionalSafeAreaInsets = UIEdgeInsets(top: wanted.top - own.top, left: wanted.left - own.left,
                                                     bottom: wanted.bottom - own.bottom, right: wanted.right - own.right)
        rig.model.main.band.endpointId = 1
        await ShotWait.laidOut(window)
    }

    var safeFrame: CGRect { window.bounds.inset(by: screen.safeArea) }

    /// The band's picture: four stations and noise across the 48 kHz around slice A.
    func feed() {
        let band = rig.model.main.band
        let centre = 7_236_400.0
        if let context = BandFlagShotTests.context(centreHz: centre) {
            band.receive(.context(context))
        }
        // As the Panadapter behind this tab draws, which sets how many lines the waterfall keeps.
        _ = band.prepareToDraw(size: CGSize(width: 1_206, height: 1_500), scale: 3)
        let traces = BandFlagShotTests.traces(width: 1_206, lines: 200, low: centre - BandFlagShotTests.span / 2, stations: [
            (7_219_500, -90, 2_600), (7_234_900, -72, 2_600), (7_247_500, -84, 2_600), (7_257_000, -96, 2_400),
        ])
        for (index, trace) in traces.prefix(200).enumerated() {
            band.receive(.displayFrame(DisplayFrame(endpointId: 1, contextGeneration: 1, encoderSequence: UInt32(index + 1),
                                                    producerTimestamp: UInt64(index + 1) * 33_000_000, isKeyframe: index == 0,
                                                    waterfallAdvance: true, minDbm: -160, maxDbm: 0, traceDbm: trace,
                                                    waterfallDbm: trace, wideDbm: [])))
        }
    }

    /// The page as it stands now is drawn.
    func drawn() async {
        var redrawn = false
        let watch = rig.page.band.objectWillChange.sink { redrawn = true }
        defer { watch.cancel() }
        rig.page.band.objectWillChange.send()
        _ = await Eventually.holds { redrawn }
        for _ in 0..<3 {
            await ShotWait.laidOut(window)
        }
    }

    func element(_ id: String) -> NSObject? {
        IPadShotTests.element(id, in: window)
    }

    /// Views of `type` under the window.
    func views<View: UIView>(_ type: View.Type) -> [View] {
        var found: [View] = []
        var queue: [UIView] = [window]
        while let view = queue.popLast() {
            if let match = view as? View {
                found.append(match)
            }
            queue += view.subviews
        }
        return found
    }

    var scrollViews: [UIScrollView] { views(UIScrollView.self) }

    func write(_ name: String) throws {
        guard let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty else {
            return
        }
        let format = UIGraphicsImageRendererFormat()
        format.scale = screen.iPad ? 1 : 2
        let image = UIGraphicsImageRenderer(bounds: window.bounds, format: format).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        let folder = URL(fileURLWithPath: directory).appendingPathComponent("road")
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        try image.pngData()?.write(to: folder.appendingPathComponent("\(name).png"))
    }

    func close() async {
        window.isHidden = true
        window.rootViewController = nil
        SetupTypedEntryTests.setApplicationAccessibility(accessibility)
        await MainQueue.drained()
    }
}

/// The page over the tab bar, as the app sets them.
private struct DrivingWindowRoot: View {
    @ObservedObject var model: AppModel
    let flow: ConnectionFlow
    @ObservedObject var driving: DrivingModel
    let screen: DrivingScreen
    let onScreen: Bool

    var body: some View {
        VStack(spacing: 0) {
            DrivingTab(app: model, main: model.main, flow: flow, driving: driving)
                .environment(\.bandOnScreen, onScreen)
            TabBar(selection: .constant(.driving), sideways: screen.sideways, iPad: screen.iPad, drivingMode: true,
                   locked: driving.locked, poke: { driving.poked() })
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
