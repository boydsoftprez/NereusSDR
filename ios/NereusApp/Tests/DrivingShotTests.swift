// NereusSDR for iOS: pictures of the Driving tab's road page in each state, on each screen it is drawn on
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusLink
import NereusMedia
import NereusModels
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

        var ids = ["drivingSlice", "drivingMode", "drivingFrequency", "drivingMeter", "drivingBand", "drivingTuneDown",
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

    enum WheelState: String, CaseIterable, Sendable {
        case still, turning
    }

    /// The wheel takes the six buttons' place and moves nothing else.
    @Test("the wheel on each screen", arguments: WheelState.allCases, DrivingScreen.all)
    func wheel(_ state: WheelState, _ screen: DrivingScreen) async throws {
        let rig = try await DrivingTransmitTests.Rig()
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 1, name: "frequency", value: .f64(7_236_400)), .init(ordinal: 6, name: "stepHz", value: .i64(1_000)),
        ])))
        #expect(await Eventually.holds { rig.station.inView?.slice.frequencyHz == 7_236_400 && rig.station.inView?.stepHz == 1_000 })
        let window = try await DrivingWindow(rig, screen: screen)
        window.feed()
        await window.drawn()
        let kept = ["drivingPtt", "drivingMeter", "drivingBand", "drivingFrequency", "drivingSlice", "drivingMode"]
        func frames() throws -> [CGRect] {
            try kept.map { try #require(window.element($0), "\($0)").accessibilityFrame }
        }
        let before = try frames()
        #expect(try #require(window.element("drivingFrequency")).accessibilityActivate())
        // Its rise and the digits' roll are over.
        #expect(await Eventually.holds { window.element("drivingWheelDone") != nil })
        if state == .turning {
            rig.page.tuning.wheelTouched()
            rig.page.tuning.wheel(byPoints: -24 * 3.4)
            #expect(await Eventually.holds { rig.station.inView?.slice.frequencyHz == 7_239_000 })
        }
        try await Task.sleep(for: .milliseconds(300))
        await window.drawn()
        #expect(rig.page.page == .wheel)
        #expect(try frames() == before, "something else moved")
        try window.write("wheel-\(state.rawValue)-\(screen)", folder: "wheel")

        let safe = window.safeFrame
        let track = try #require(window.element("drivingWheel")).accessibilityFrame
        #expect(safe.contains(track) && track.width >= 180 && track.height >= 44, "the wheel is \(track)")
        for id in ["drivingWheelStep", "drivingWheelDone"] {
            let frame = try #require(window.element(id), "\(id)").accessibilityFrame
            #expect(safe.insetBy(dx: -0.5, dy: -0.5).contains(frame), "\(id) at \(frame) leaves \(safe)")
            #expect(frame.height >= 44 && frame.width >= 44 && !frame.intersects(track), "\(id) is \(frame)")
        }
        #expect(window.scrollViews.isEmpty)
        rig.page.close()
        await window.close()
        await rig.end()
    }

    enum Picker: String, CaseIterable, Sendable {
        /// `modes` with RADE2 off, `moreModes` with it on, `olderModes` on a Core from before NORA V2, PACE V1 and MONDRIAN.
        case bands, modes, moreModes, olderModes, steps, one, four, eight
    }

    /// The band, mode, step and slice pages: every button large enough, and what does not fit is reached by scrolling.
    @Test("the band, mode, slice and step pages on each screen", arguments: Picker.allCases, DrivingScreen.all)
    func pickers(_ picker: Picker, _ screen: DrivingScreen) async throws {
        let rig = try await DrivingTransmitTests.Rig()
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 6, name: "stepHz", value: .i64(1_000)), .init(ordinal: 14, name: "band", value: .enumeration(3)),
        ])))
        let more: [(hz: Double, band: Int64, mode: Int64)] = [
            (14_250_000, 5, 1), (21_300_000, 7, 1), (3_850_000, 1, 0), (50_125_000, 10, 1), (28_400_000, 9, 1),
            (10_120_000, 4, 3), (1_900_000, 0, 0),
        ]
        let count = switch picker {
        case .one: 1
        case .eight: 8
        case .bands, .modes, .moreModes, .olderModes, .steps, .four: 4
        }
        if count == 1 {
            await rig.fake.deliver(.objectDestroy(LinkMessage.ObjectDestroy(key: "slice:1", className: "SliceModel")))
        }
        for (index, slice) in more.prefix(count - 1).enumerated() {
            await rig.fake.deliver(DrivingTabTests.slice(index + 1, hz: slice.hz, band: slice.band, mode: slice.mode))
        }
        if count == 8 {
            await rig.setCapabilities(["effectiveMaxSlices": .i64(8)])
        }
        #expect(await Eventually.holds {
            rig.station.controlled.count == count && rig.station.inView?.stepHz == 1_000 && rig.station.inView?.band == 3
                && rig.model.main.pan.sliceLimitReached == (count == 8)
        })
        if picker == .modes {
            try await DrivingTabTests.catalogue(rig) { $0["radeV2Enabled"] = false }
        }
        if picker == .olderModes {
            try await DrivingTabTests.catalogue(rig) { object in
                object["modes"] = (object["modes"] as? [[String: Any]])?.filter { ($0["id"] as? Int ?? 0) < 16 }
            }
        }
        let offered = picker == .modes ? 17 : picker == .olderModes ? 16 : 19
        #expect(await Eventually.holds { rig.station.slices.catalog?.offeredModes.count == offered })
        let modes = [.modes, .moreModes, .olderModes].contains(picker)
        rig.page.open(modes ? .modes : picker == .bands ? .band : picker == .steps ? .steps : .slices)
        let window = try await DrivingWindow(rig, screen: screen)
        await window.drawn()
        try window.write("\(picker.rawValue)-\(screen)", folder: modes ? "modes" : "pickers")

        let safe = window.safeFrame
        let scroll = try #require(window.scrollViews.first)
        var ids: [String]
        switch picker {
        case .bands:
            ids = try #require(rig.station.slices.catalog?.bands).map { "drivingBandPick.\($0.label)" }
        case .modes, .moreModes, .olderModes:
            let catalog = try #require(rig.station.slices.catalog)
            ids = (catalog.offeredModes + catalog.missingVoiceModes).map { "drivingModePick.\($0.label)" }
            for mode in catalog.missingVoiceModes {
                let pick = try #require(window.element("drivingModePick.\(mode.label)"))
                #expect(pick.accessibilityTraits.contains(.notEnabled))
                #expect(pick.accessibilityHint == VoiceModeNames.needsCoreUpdate(modeId: mode.id))
            }
        case .steps:
            ids = try #require(rig.station.slices.catalog?.tuneSteps).map { "drivingStepPick.\(Int($0.hz))" }
        case .one, .four, .eight:
            ids = rig.station.controlled.map { "drivingSlicePick.\($0.slice.letter)" } + ["drivingNewSlice"]
        }
        for id in ids {
            let frame = try #require(window.element(id), "\(id) is not on the page").accessibilityFrame
            #expect(frame.height >= (screen.sideways ? 50 : 60) - 0.5 && frame.width >= 60, "\(id) is \(frame.size)")
            #expect(frame.minX >= safe.minX && frame.maxX <= safe.maxX + 0.5, "\(id) at \(frame) leaves \(safe)")
        }
        let close = try #require(window.element("drivingPageClose")).accessibilityFrame
        #expect(safe.contains(close) && close.height >= 44)
        // The bands, the modes and a few slices need no scrolling; an older Core's words under the modes may take a small screen's last row.
        let scrolls = scroll.contentSize.height > scroll.bounds.height + 1
        if picker == .bands || (modes && picker != .olderModes) || picker == .one || (picker == .four && !screen.sideways) {
            #expect(!scrolls, "\(picker) scrolls")
        }
        if screen.description == "small-upright-default", picker == .eight {
            #expect(scrolls)
        }
        // The last button can be brought onto the page.
        scroll.setContentOffset(CGPoint(x: 0, y: max(scroll.contentSize.height - scroll.bounds.height, 0)), animated: false)
        await window.drawn()
        let last = try #require(window.element(ids.last ?? "")).accessibilityFrame
        #expect(safe.insetBy(dx: -0.5, dy: -0.5).contains(last), "the last button at \(last) cannot be reached")
        if scrolls {
            try window.write("\(picker.rawValue)-end-\(screen)", folder: "pickers")
        }
        await window.close()
        await rig.end()
    }

    /// Whatever the mode is called, the row fits, and only the mode's name gives way.
    @Test("the top row with short and long modes, locked, on the air and with the link lost, on each screen",
          arguments: DrivingScreen.all)
    func topRow(_ screen: DrivingScreen) async throws {
        let rig = try await DrivingTransmitTests.Rig()
        let window = try await DrivingWindow(rig, screen: screen)
        window.feed()
        let looked = ["402-upright", "small-upright-default"].contains(screen.description)
        var kept: [String: CGFloat] = [:]
        func check(_ state: String, _ name: String, _ right: [String]) throws {
            let safe = window.safeFrame.insetBy(dx: -0.5, dy: -0.5)
            var edge = safe.minX
            for id in ["drivingSlice", "drivingMode"] + right {
                let frame = try #require(window.element(id), "\(id) is not on the page").accessibilityFrame
                #expect(safe.contains(frame), "\(state) \(name): \(id) at \(frame) leaves \(safe)")
                #expect(abs(frame.height - 44) < 0.5, "\(id) is \(frame.height) high")
                #expect(frame.minX >= edge, "\(state) \(name): \(id) lies over the one before it")
                edge = frame.maxX + 5
                if id == "drivingMode" {
                    #expect(frame.width >= 44, "\(state) \(name): \(frame.width) wide")
                } else {
                    #expect(abs(frame.width - kept[id, default: frame.width]) < 0.5, "\(state) \(name): \(id) changed its size")
                    kept[id] = frame.width
                }
            }
            if state == "ready" && name == "LSB" || looked || state == "lost" && screen.description == "small-sideways-default" {
                try window.write("road-\(state)-\(name)-\(screen)", folder: "modes")
            }
        }
        let modes: [(id: Int64, name: String)] = [(0, "LSB"), (12, "RADE-U"), (14, "RADE2-U"), (18, "MONDRIAN")]
        func set(_ mode: (id: Int64, name: String)) async {
            await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
                .init(ordinal: 2, name: "dspMode", value: .enumeration(mode.id)),
            ])))
            #expect(await Eventually.holds { rig.station.inView?.modeLabel == mode.name })
        }
        for mode in modes {
            await set(mode)
            await window.drawn()
            try check("ready", mode.name, ["drivingLock", "drivingSettings"])
            rig.page.lock()
            await window.drawn()
            try check("locked", mode.name, ["drivingUnlock"])
            rig.page.unlock()
            await rig.onAir(true)
            #expect(await Eventually.holds { rig.transmit.transmittingHere })
            await window.drawn()
            try check("onair", mode.name, ["txPill"])
            await rig.onAir(false)
            #expect(await Eventually.holds { !rig.transmit.transmittingHere })
        }
        await rig.loseLink()
        await window.drawn()
        #expect(await Eventually.holds { rig.linkLost })
        try check("lost", "MONDRIAN", ["drivingLock", "drivingSettings"])
        await window.close()
        await rig.end()
    }

    /// Display Zoom's 320 points, and the smallest phone, each also at the largest text.
    @Test("on the narrowest phones, also with the largest text, nothing leaves the screen's sides",
          arguments: [320.0, 375], [DynamicTypeSize.large, .accessibility5])
    func narrow(_ width: Double, _ type: DynamicTypeSize) async throws {
        let screen = DrivingScreen(description: "\(Int(width))-\(type == .large ? "default" : "largest-text")",
                                   size: CGSize(width: width, height: width == 320 ? 568 : 667),
                                   safeArea: UIEdgeInsets(top: 20, left: 0, bottom: 0, right: 0), type: type)
        let rig = try await DrivingTransmitTests.Rig()
        await DrivingTabTests.live(rig)
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 2, name: "dspMode", value: .enumeration(18)),
        ])))
        #expect(await Eventually.holds { rig.station.inView?.modeLabel == "MONDRIAN" })
        let window = try await DrivingWindow(rig, screen: screen)
        window.feed()
        let road = ["drivingSlice", "drivingMode", "drivingLock", "drivingSettings", "drivingFrequency", "drivingMeter",
                    "drivingTuneDown", "drivingTuneUp", "drivingVolumeUp", "drivingPtt"]
        let modes = VoiceModeNames.neural.map { "drivingModePick.\($0.label)" } + ["drivingModePick.USB", "drivingPageClose"]
        for (page, ids) in [(DrivingModel.Page.road, road), (.modes, modes),
                            (.settings, DrivingTabTests.settingsRows + ["drivingDone", "drivingMode"])] {
            if page != .road { rig.page.open(page) }
            await window.drawn()
            try window.write("\(page)-\(screen)", folder: "narrow")
            for id in ids {
                let frame = try #require(window.element(id), "no \(id)").accessibilityFrame
                #expect(frame.minX >= -0.5 && frame.maxX <= width + 0.5, "\(id) at \(frame) leaves \(screen)")
            }
            if page != .road { rig.page.close() }
        }
        // The mode's whole name keeps its room beside the lock and Settings, "Hold to unlock" and the TX pill.
        for state in ["ready", "locked", "onair"] {
            if state == "locked" { rig.page.lock() }
            if state == "onair" {
                rig.page.unlock()
                await rig.onAir(true)
                #expect(await Eventually.holds { rig.transmit.transmittingHere })
            }
            await window.drawn()
            try window.write("top-\(state)-\(screen)", folder: "narrow")
            let mode = try #require(window.element("drivingMode")).accessibilityFrame
            #expect(mode.width >= 60, "\(state): the mode button is \(mode.width) wide")
            for id in state == "ready" ? ["drivingLock", "drivingSettings"] : state == "locked" ? ["drivingUnlock"] : ["txPill"] {
                let frame = try #require(window.element(id), "no \(id)").accessibilityFrame
                #expect(frame.minX >= mode.maxX && frame.maxX <= width + 0.5, "\(id) at \(frame)")
            }
        }
        await rig.onAir(false)
        await window.close()
        await rig.end()
    }

    @Test("the digits halfway from 7.239 to 7.240, as wide as at rest")
    func rollingDigits() throws {
        func image(_ rolled: Double) throws -> UIImage {
            let renderer = ImageRenderer(content: DrivingDrums(hz: 7_239_000, unit: 1_000, size: 70, rolled: rolled)
                .padding(10).background(ChromeColours.inset))
            renderer.scale = 2
            return try #require(renderer.uiImage)
        }
        let halfway = try image(7_239_500)
        #expect(try halfway.size == image(7_239_000).size)
        guard let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty else {
            return
        }
        let folder = URL(fileURLWithPath: directory).appendingPathComponent("wheel")
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        try halfway.pngData()?.write(to: folder.appendingPathComponent("wheel-digits-halfway.png"))
    }

    enum SettingsState: String, CaseIterable, Sendable {
        /// Everything in use; a Core without noise and AGC-T, its tune power elsewhere; on the air.
        case live, older, transmitting
    }

    /// Every row can be reached and none is cut off; PTT, the slice and Done always show.
    @Test("the Settings page on each screen", arguments: SettingsState.allCases, DrivingScreen.all)
    func settings(_ state: SettingsState, _ screen: DrivingScreen) async throws {
        let rig = try await DrivingTransmitTests.Rig(inView: state == .older ? 1 : 0)
        if state == .older {
            await rig.fake.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [
                .init(name: "tuneDrivePowerSource", value: .i64(0)),
            ])))
            #expect(await Eventually.holds { rig.transmit.tunePowerSourceReason != nil })
        } else {
            await DrivingTabTests.live(rig)
        }
        if state == .transmitting {
            try await rig.tapAndKey()
        }
        rig.page.open(.settings)
        let window = try await DrivingWindow(rig, screen: screen)
        await window.drawn()
        try window.write("settings-\(state.rawValue)-\(screen)", folder: "settings")

        let safe = window.safeFrame.insetBy(dx: -0.5, dy: -0.5)
        for id in ["drivingPtt", "drivingSlice", "drivingMode", state == .transmitting ? "txPill" : "drivingDone"] {
            let frame = try #require(window.element(id), "\(id)").accessibilityFrame
            #expect(safe.contains(frame), "\(id) at \(frame) leaves \(safe)")
        }
        let rows = DrivingTabTests.settingsRows
        for id in rows + ["drivingRxWidthDown", "drivingAntiVox", "drivingAutoAgc", "drivingMatchRx", "drivingSNB"] {
            let frame = try #require(window.element(id), "\(id)").accessibilityFrame
            #expect(frame.minX >= safe.minX && frame.maxX <= safe.maxX, "\(id) at \(frame) leaves \(safe)")
            #expect(frame.height >= 43.5 && frame.width >= 40, "\(id) is \(frame.size)")
        }
        let scroll = try #require(window.scrollViews.first)
        let scrolls = scroll.contentSize.height > scroll.bounds.height + 0.5
        if state == .live, screen.sideways || screen.iPad || screen.size.height >= 874 {
            #expect(!scrolls, "\(scroll.contentSize.height) in \(scroll.bounds.height)")
        }
        scroll.setContentOffset(CGPoint(x: 0, y: max(scroll.contentSize.height - scroll.bounds.height, 0)), animated: false)
        await window.drawn()
        let page = scroll.convert(scroll.bounds, to: nil).insetBy(dx: -0.5, dy: -0.5)
        let last = try #require(window.element(rows.last ?? "")).accessibilityFrame
        #expect(page.contains(last), "Anti-VOX at \(last) is cut off by \(page)")
        if scrolls {
            try window.write("settings-\(state.rawValue)-end-\(screen)", folder: "settings")
        }
        await window.close()
        await rig.end()
    }

    @Test("the slice page with four slices: each letter stands out on its color")
    func fourSlices() async throws {
        let rig = try await DrivingTransmitTests.Rig()
        for (index, hz) in [14_250_000, 21_300_000, 3_850_000].enumerated() {
            await rig.fake.deliver(DrivingTabTests.slice(index + 1, hz: Double(hz)))
        }
        #expect(await Eventually.holds { rig.station.controlled.count == 4 })
        rig.page.open(.slices)
        let window = try await DrivingWindow(rig, screen: #require(DrivingScreen.all.first { $0.description == "402-upright" }))
        await window.drawn()
        try window.write("slices-four-402-upright", folder: "settings")
        await window.close()
        await rig.end()
    }

    @Test("the road page in S-units with the decimal point on: the reading is whole")
    func sUnits() async throws {
        let upright = try #require(DrivingScreen.all.first { $0.description == "402-upright" })
        let rig = try await DrivingTransmitTests.Rig()
        rig.model.main.sMeter.chooseUnit(.sUnits)
        rig.model.main.sMeter.setShowDecimal(true)
        #expect(await Eventually.holds { rig.model.main.meterReadout == SMeterReadout(unit: .sUnits, showDecimal: true) })
        let window = try await DrivingWindow(rig, screen: upright)
        window.feed()
        await window.drawn()
        let value = try #require(window.element("drivingMeter")?.accessibilityValue)
        #expect(value.hasPrefix("S") && !value.contains("."), "\(value)")
        try window.write("road-sunits-402-upright", folder: "modes")
        await window.close()
        await rig.end()
    }

    @Test("the road page's words for a slice it cannot tune")
    func others() async throws {
        let upright = try #require(DrivingScreen.all.first { $0.description == "402-upright" })
        let rig = try await DrivingTransmitTests.Rig()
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

/// R-IOS-63 and R-IOS-67: on the air with no key of the PTT's.
@Suite("Driving page pictures by VOX", .serialized, .timeLimit(.minutes(5)))
@MainActor
struct DrivingVoxShotTests {
    @Test("the road and Settings pages on the air by VOX", arguments: [DrivingModel.Page.road, .settings],
          ["402-upright", "402-sideways"])
    func onTheAir(_ page: DrivingModel.Page, _ name: String) async throws {
        let screen = try #require(DrivingScreen.all.first { $0.description == name })
        let rig = try await DrivingTransmitTests.Rig()
        await DrivingTabTests.live(rig)
        rig.page.open(page)
        let window = try await DrivingWindow(rig, screen: screen)
        window.feed()
        await rig.fake.deliver(TransmitScreenTests.txStateDelta([
            .init(ordinal: 0, name: "keyed", value: .bool(true)), .init(ordinal: 27, name: "keyedForSeconds", value: .i64(12)),
            .init(ordinal: 9, name: "forwardPowerWatts", value: .f64(82)), .init(name: "swr", value: .f64(1.3)),
        ]))
        #expect(await Eventually.holds { rig.transmit.transmittingHere && rig.transmit.meterRule.forwardW == 82 })
        await window.drawn()
        try window.write("\(page)-vox-\(name)", folder: "fixes")
        let safe = window.safeFrame.insetBy(dx: -0.5, dy: -0.5)
        for id in ["drivingPtt", "drivingSlice", "drivingMode", "txPill"] {
            let frame = try #require(window.element(id), "\(id)").accessibilityFrame
            #expect(safe.contains(frame), "\(id) at \(frame) leaves \(safe)")
        }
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

    /// The window as it is drawn now.
    func image() -> UIImage {
        let format = UIGraphicsImageRendererFormat()
        format.scale = screen.iPad ? 1 : 2
        return UIGraphicsImageRenderer(bounds: window.bounds, format: format).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
    }

    func write(_ name: String, folder: String = "road") throws {
        guard let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty else {
            return
        }
        let folder = URL(fileURLWithPath: directory).appendingPathComponent(folder)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        try image().pngData()?.write(to: folder.appendingPathComponent("\(name).png"))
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
