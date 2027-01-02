// NereusSDR for iOS: the digital voice mode heard: what the flag's line says, its Switch, where it sits, and its setting
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2027-01-01: New (R-DV-18). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// What the line says, from the slice's `digitalVoiceHeard` (R-DV-18).
@Suite("Digital voice mode heard")
@MainActor
struct HeardVoiceTests {
    private typealias Mirror = RadeRowMirrorTests

    private func settle(_ condition: () -> Bool) async -> Bool {
        for _ in 0..<50_000 where !condition() {
            await Task.yield()
        }
        return condition()
    }

    /// A slice in `mode` on a Core at `radeStatusVersion` `version`, and its band model.
    private func slice(_ mode: Int64, version: Int64 = 5, modes fixture: String? = nil) throws -> (BandSlicesModel, MirrorStore) {
        let json = try #require(fixture ?? ModesTabBindingTests.catalogueJSON(ModesTabBindingTests.anan))
        let store = MirrorStore(send: { _ in })
        Mirror.core(store, radeStatus: version)
        store.apply(.objectCreate(.init(key: "radio", className: "RadioModel", properties: [
            .init(ordinal: 53, name: "showDigitalVoiceHeard", value: .bool(true)),
        ])))
        store.apply(Mirror.slice(0, mode: mode, snr: nil, callsign: nil))
        return (BandSlicesModel(store: store, commands: nil, catalog: try #require(StationCatalog.parse(json: json))), store)
    }

    private func hear(_ value: String, _ store: MirrorStore) {
        store.apply(Mirror.delta(0, [.init(ordinal: 179, name: "digitalVoiceHeard", value: .utf8(value))]))
    }

    @Test("it names the mode, counts from when it ended, and goes when nothing is heard")
    func words() async throws {
        let (model, store) = try slice(1)
        var now = Date(timeIntervalSince1970: 1_000)
        model.heardClock = { now }
        hear("NORA V2|on", store)
        #expect(await settle { model.entries.first?.heard == HeardVoice(name: "NORA V2", endedAt: nil, mode: 16, reason: nil) })
        #expect(model.entries.first?.heard?.words(at: now) == "NORA V2 heard")
        hear("NORA V2|ended", store)
        #expect(await settle { model.entries.first?.heard?.endedAt == now })
        // Another change of the slice does not start the count again.
        now += 12
        store.apply(Mirror.delta(0, [.init(ordinal: 35, name: "locked", value: .bool(true))]))
        #expect(await settle { model.entries.first?.locked == true })
        #expect(model.entries.first?.heard?.words(at: now) == "NORA V2 12 s ago")
        // Heard again, then ended again: a new count.
        hear("NORA V2|on", store)
        #expect(await settle { model.entries.first?.heard?.words(at: now) == "NORA V2 heard" })
        hear("NORA V2|ended", store)
        #expect(await settle { model.entries.first?.heard?.words(at: now) == "NORA V2 0 s ago" })
        hear("", store)
        #expect(await settle { model.entries.first?.heard == nil })
    }

    @Test("it is not there for the slice's own mode, an unknown name, an older Core, the setting off or a lost link")
    func hidden() async throws {
        let (model, store) = try slice(1)
        hear("PACE V1|on", store)
        #expect(await settle { model.entries.first?.heard != nil })
        store.apply(Mirror.delta(0, [.init(ordinal: 2, name: "dspMode", value: .enumeration(17))]))
        #expect(await settle { model.entries.first?.mode == 17 && model.entries.first?.heard == nil })
        for value in ["FUTURE V9|on", "NORA V2", "|on", "NORA V2|later"] {
            hear(value, store)
            #expect(await settle { store.object("slice:0")?["digitalVoiceHeard"] == .text(value) })
            #expect(HeardVoice.parse(value) == nil, "\(value)")
        }
        hear("NORA V2|on", store)
        #expect(await settle { model.entries.first?.heard != nil })
        store.apply(.delta(.init(key: "radio", properties: [.init(ordinal: 53, name: "showDigitalVoiceHeard", value: .bool(false))])))
        #expect(await settle { model.entries.first?.heard == nil })
        store.apply(.delta(.init(key: "radio", properties: [.init(ordinal: 53, name: "showDigitalVoiceHeard", value: .bool(true))])))
        #expect(await settle { model.entries.first?.heard != nil })
        store.handle(.stateChanged(.ready))
        store.handle(.stateChanged(.waitingToRetry(seconds: 1)))
        #expect(await settle { model.entries.first?.heard == nil })

        let (older, olderStore) = try slice(1, version: 4)
        hear("NORA V2|on", olderStore)
        #expect(await settle { olderStore.object("slice:0")?["digitalVoiceHeard"] != nil && older.entries.count == 1 })
        for _ in 0..<100 { await Task.yield() }
        #expect(older.entries.first?.heard == nil)
    }

    @Test("the mode Switch sets, and why it can't", arguments: [
        (1, "RADE V1", 12, nil), (0, "RADE V1", 13, nil), (1, "RADE V2", 14, nil), (0, "RADE V2", 15, nil),
        (13, "RADE V2", 15, nil), (16, "PACE V1", 17, nil), (1, "MONDRIAN", 18, nil),
        (1, "NORA V1", nil, "NereusSDR does not have NORA V1 yet."),
        (0, "NORA V1", nil, "NereusSDR does not have NORA V1 yet."),
        (0, "NORA V2", nil, "NereusSDR receives NORA V2 on USB only."),
        (0, "PACE V1", nil, "NereusSDR receives PACE V1 on USB only."),
        (15, "MONDRIAN", nil, "NereusSDR receives MONDRIAN on USB only."),
    ] as [(Int64, String, Int?, String?)])
    func choices(mode: Int64, name: String, target: Int?, reason: String?) async throws {
        let (model, store) = try slice(mode)
        hear("\(name)|on", store)
        #expect(await settle { model.entries.first?.heard != nil })
        #expect(model.entries.first?.heard == HeardVoice(name: name, endedAt: nil, mode: target, reason: reason))
    }

    @Test("another device's slice, a locked RADE Auto slice and a mode not offered give the mode list's reason")
    func otherReasons() async throws {
        let (model, store) = try slice(12)
        hear("NORA V2|on", store)
        store.apply(Mirror.delta(0, [.init(name: "locked", value: .bool(true))]))
        // A lock alone holds the dial, not the mode.
        #expect(await settle { model.entries.first?.locked == true && model.entries.first?.heard != nil })
        #expect(model.entries.first?.heard?.reason == nil)
        store.apply(Mirror.delta(0, [.init(name: "radeReceivePolicy", value: .i64(1))]))
        #expect(await settle { model.entries.first?.heard?.reason == "Unlock this slice before changing RADE reception." })
        store.apply(.capabilities(.init(properties: [
            .init(name: "radeStatusVersion", value: .i64(5)), .init(name: SliceAccess.capability, value: .i64(2)),
        ])))
        store.apply(FlagButtonsShotTests.access(0, controller: "shack-desktop", revision: 2))
        model.thisDeviceId = "me"
        #expect(await settle { model.entries.first?.listening == true })
        let owner = try #require(model.entries.first?.ownerLine)
        #expect(model.entries.first?.heard?.reason == owner)

        let without = try #require(ModesTabBindingTests.withoutVoiceModes(ModesTabBindingTests.anan))
        let (older, olderStore) = try slice(1, modes: without)
        hear("NORA V2|on", olderStore)
        #expect(await settle { older.entries.first?.heard?.reason == "Update the Core to use NORA V2." })
    }

    @Test("under the flag, or clear of PTT and the band's end where it would not fit there")
    func place() {
        let flag = CGRect(x: 0, y: 0, width: 200, height: 158)
        let column = CGRect(x: 202, y: 0, width: 44, height: 158)
        let tall = CGSize(width: 402, height: 640)
        #expect(HeardVoiceLine.frame(flag: flag, column: column, height: 44, band: tall, avoid: [])
            == CGRect(x: 0, y: 160, width: 200, height: 44))
        // The smallest iPhone sideways: PTT is under the flag.
        let short = CGSize(width: 667, height: 252)
        let ptt = PttButton.frame(bandSize: short, leadingInset: 0)
        let along = HeardVoiceLine.frame(flag: flag, column: column, height: 44, band: short, avoid: [ptt])
        #expect(along == CGRect(x: ptt.maxX + 6, y: 160, width: 200, height: 44))
        // Under Back to your band the flag reaches the band's end: beside it.
        let low = flag.offsetBy(dx: 0, dy: 52)
        let beside = HeardVoiceLine.frame(flag: low, column: column.offsetBy(dx: 0, dy: 52), height: 44, band: short, avoid: [ptt])
        #expect(beside == CGRect(x: 248, y: 208, width: 200, height: 44))
    }
}

/// The line, its Switch and its setting in the real app on a stand-in Core.
/// With `NEREUS_MODES_SHOTS` set, pictures are written there as `heard-*.png`.
@Suite("Digital voice mode heard on screen", .serialized)
@MainActor
struct HeardVoiceScreenTests {
    private typealias Shape = DigitalVoiceShotTests.Shape
    private let tools = DigitalVoiceShotTests()

    private static var iPad: Bool { UIDevice.current.userInterfaceIdiom == .pad }

    private func set(_ station: FakeStation, _ index: Int = 0, hz: Double? = nil, mode: Int64? = nil, heard: String? = nil) async {
        var entries: [LinkMessage.PropertyEntry] = []
        if let hz {
            entries.append(.init(ordinal: 1, name: "frequency", value: .f64(hz)))
        }
        if let mode {
            let lower = [0, 13, 15].contains(mode)
            entries += [.init(ordinal: 2, name: "dspMode", value: .enumeration(mode)),
                        .init(ordinal: 3, name: "filterLow", value: .i64(lower ? -3_000 : 100)),
                        .init(ordinal: 4, name: "filterHigh", value: .i64(lower ? -100 : 3_000))]
        }
        if let heard {
            entries.append(.init(ordinal: 179, name: "digitalVoiceHeard", value: .utf8(heard)))
        }
        await station.deliver(.delta(.init(key: "slice:\(index)", properties: entries)))
    }

    private func frame(_ id: String, _ window: UIWindow) -> CGRect? {
        SetupTypedEntryTests.element(id, in: window)?.accessibilityFrame
    }

    @Test("Switch sets the mode heard on the same dial, and nothing changes without it")
    func presses() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await tools.connected(radeStatus: 5)
        await set(station, hz: 7_236_400, mode: 1, heard: "NORA V2|on")
        let window = try tools.makeWindow(.panadapter, Self.iPad ? .sideways : .phone, model)
        defer { tools.close(window, model) }
        _ = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        #expect(await ShotWait.until { frame("heardSwitchA", window) != nil })
        #expect(ModesTabBindingTests.modesWritten(station).isEmpty)
        let button = try #require(SetupTypedEntryTests.element("heardSwitchA", in: window))
        #expect(button.accessibilityLabel == "Switch slice A to NORA V2")
        #expect(button.accessibilityFrame.width >= 44 && button.accessibilityFrame.height >= 44)
        #expect(button.accessibilityActivate())
        #expect(await ShotWait.until { ModesTabBindingTests.modesWritten(station) == [16] })
        #expect(model.main.slices.entries.first?.slice.frequencyHz == 7_236_400)
        await set(station, mode: 16, heard: "")
        #expect(await ShotWait.until { frame("heardSwitchA", window) == nil })
        // After it ended, Switch still works; NORA V1 cannot be chosen and says why.
        await set(station, heard: "RADE V1|ended")
        #expect(await ShotWait.until { SetupTypedEntryTests.element("heardSwitchA", in: window)?.accessibilityLabel == "Switch slice A to RADE V1" })
        #expect(try #require(SetupTypedEntryTests.element("heardSwitchA", in: window)).accessibilityActivate())
        #expect(await ShotWait.until { ModesTabBindingTests.modesWritten(station) == [16, 12] })
        await set(station, mode: 1, heard: "NORA V1|on")
        #expect(await ShotWait.until { SetupTypedEntryTests.element("heardSwitchA", in: window)?.accessibilityTraits.contains(.notEnabled) == true })
        #expect(SetupTypedEntryTests.element("heardSwitchA", in: window)?.accessibilityHint == "NereusSDR does not have NORA V1 yet.")
        #expect(SetupTypedEntryTests.element("heardA", in: window)?.accessibilityLabel
            == "Slice A, NORA V1 heard. NereusSDR does not have NORA V1 yet.")
        #expect(!model.main.transmit.ptt.transmitting)
        await model.disconnect()
    }

    @Test("the line covers no control, wherever the slice is on the band", .timeLimit(.minutes(10)))
    func clear() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let (model, station) = try await tools.connected(radeStatus: 5)
        let shapes: [Shape] = Self.iPad ? [.upright, .sideways]
            : [.phone, .zoomed, .phoneSideways, .smallSideways, .zoomed.at(.accessibility5, "largest-text")]
        let controls = ["ptt", "voiceKeyer.voice", "bandColumn.log", "dbmRaise", "dbmLower", "flagAntennasA", "flagTxA", "flagFrequencyA", "flagCloseA", "flagLockA",
                        "flagRecordA", "flagPlayA", "flagMoreA"] + FlagTab.allCases.map { "flagTab\($0.title)A" }
        for shape in shapes {
            let window = try tools.makeWindow(.panadapter, shape, model)
            defer { tools.close(window, model) }
            _ = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
            // A plain slice and a reason, then the taller digital voice flag.
            for (mode, heard) in [(Int64(1), "NORA V1|on"), (16, "PACE V1|on")] {
                for hz in stride(from: 7_214_400.0, through: 7_260_400, by: 4_600) {
                    await set(station, hz: hz, mode: mode, heard: "")
                    #expect(await ShotWait.until {
                        let entry = model.main.slices.entries.first { $0.id == 0 }
                        return entry?.slice.frequencyHz == hz && entry?.heard == nil
                    })
                    await ShotWait.laidOut(window)
                    let ptt = frame("ptt", window)
                    await set(station, hz: hz, mode: mode, heard: heard)
                    #expect(await ShotWait.until {
                        let entry = model.main.slices.entries.first { $0.id == 0 }
                        return entry?.slice.frequencyHz == hz && entry.flatMap(\.heard)?.name == String(heard.prefix(7))
                    })
                    await ShotWait.laidOut(window)
                    let place = "\(shape.name) at \(hz) in \(mode)"
                    guard let flag = frame("flagFrequencyA", window), window.bounds.contains(flag) else {
                        continue
                    }
                    let words = try #require(frame("heardA", window), "no line, \(place)")
                    let button = try #require(frame("heardSwitchA", window), "no Switch, \(place)")
                    let line = words.union(button)
                    #expect(window.bounds.contains(line), "\(line) leaves the screen, \(place)")
                    #expect(button.height >= 44 && button.width >= 44, "\(button), \(place)")
                    #expect(line.width <= 200.5, "\(line), \(place)")
                    #expect(frame("ptt", window) == ptt, "PTT moved from \(String(describing: ptt)), \(place)")
                    for id in controls {
                        // LOG is in the button column sideways and on an iPad only.
                        if id == "bandColumn.log", frame(id, window) == nil { continue }
                        let control = try #require(frame(id, window), "no \(id), \(place)")
                        #expect(!control.insetBy(dx: 0.5, dy: 0.5).intersects(line), "the line at \(line) covers \(id) at \(control), \(place)")
                    }
                }
            }
        }
        await model.disconnect()
    }

    @Test("the Modes page's switch writes the Core's setting, and is disabled with the reason on an older Core")
    func setting() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        func radio(_ on: Bool) -> LinkMessage {
            .delta(.init(key: "radio", properties: [.init(ordinal: 53, name: "showDigitalVoiceHeard", value: .bool(on))]))
        }
        func written(_ station: FakeStation) -> [LinkMessage.PropertyValue] {
            station.messages.flatMap { message -> [LinkMessage.PropertyValue] in
                guard case .propertyWrite(let write) = message, write.key == "radio" else { return [] }
                return write.properties.filter { $0.name == "showDigitalVoiceHeard" }.map(\.value)
            }
        }
        let (model, station) = try await tools.connected(radeStatus: 5)
        await station.deliver(radio(true))
        #expect(await ShotWait.until { model.main.modes.showsVoiceHeard && model.main.modes.voiceHeardReason == nil })
        let window = try tools.makeWindow(.modes, Self.iPad ? .sideways : .phone, model)
        defer { tools.close(window, model) }
        #expect(await ShotWait.until { frame("modesVoiceHeard", window) != nil })
        let button = try #require(SetupTypedEntryTests.element("modesVoiceHeard", in: window))
        #expect(button.accessibilityLabel == "Show Digital Voice Modes Heard" && button.accessibilityValue == "On")
        #expect(button.accessibilityFrame.width >= 44 && button.accessibilityFrame.height >= 44)
        #expect(button.accessibilityActivate())
        #expect(await ShotWait.until { written(station) == [.bool(false)] })
        await station.deliver(radio(false))
        #expect(await ShotWait.until { SetupTypedEntryTests.element("modesVoiceHeard", in: window)?.accessibilityValue == "Off" })
        await ModesTabBindingTests.deliverCapabilities(station, model: model, ["radeStatusVersion": .int(4)])
        #expect(await ShotWait.until { model.main.modes.voiceHeardReason == "Update the Core to use this." })
        #expect(await ShotWait.until {
            SetupTypedEntryTests.element("modesVoiceHeard", in: window)?.accessibilityTraits.contains(.notEnabled) == true
        })
        model.main.modes.toggleVoiceHeard()
        await model.disconnect()
        #expect(await ShotWait.until { model.main.modes.voiceHeardReason == "Connect to the Core to use this." })
        #expect(written(station) == [.bool(false)])
    }

    @Test("pictures: heard, ended, not choosable, in another digital voice mode, several flags, the Modes page", .timeLimit(.minutes(10)))
    func shots() async throws {
        let (model, station) = try await tools.connected(radeStatus: 5)
        await station.deliver(.delta(.init(key: "radio", properties: [
            .init(ordinal: 53, name: "showDigitalVoiceHeard", value: .bool(true)),
        ])))
        let shapes: [Shape] = Self.iPad ? Shape.all
            : Shape.all + [.zoomed.at(.accessibility5, "largest-text"), .phoneSideways, .smallSideways]
        let scenes: [(name: String, mode: Int64, heard: String)] = [
            ("heard", 1, "NORA V2|on"), ("ended", 1, "NORA V2|ended"), ("nora-v1", 1, "NORA V1|on"),
            ("lsb", 0, "MONDRIAN|on"), ("in-nora-v2", 16, "PACE V1|on"),
        ]
        for scene in scenes {
            await set(station, hz: 7_236_400, mode: scene.mode, heard: "")
            #expect(await ShotWait.until { model.main.slices.entries.first { $0.id == 0 }?.heard == nil })
            model.main.slices.heardClock = scene.name == "ended" ? { Date(timeIntervalSinceNow: -12) } : { Date() }
            await set(station, heard: scene.heard)
            try #require(await ShotWait.until { model.main.slices.entries.first { $0.id == 0 }?.heard != nil })
            for shape in shapes {
                try await shoot("heard-\(shape.name)-\(scene.name)", shape, model)
            }
        }
        // At the band's left end, where PTT is under the flag on a short band.
        await set(station, hz: 7_220_400, mode: 1, heard: "NORA V2|on")
        for shape in shapes {
            try await shoot("heard-\(shape.name)-left", shape, model)
        }
        // Several flags, each with its own line.
        await set(station, hz: 7_222_400)
        for (index, hz, heard) in [(1, 7_238_400.0, "NORA V1|on"), (2, 7_254_400, "RADE V2|ended")] {
            await station.deliver(RadeRowMirrorTests.slice(index, mode: 1, snr: nil, callsign: nil))
            await set(station, index, hz: hz, mode: 1, heard: heard)
        }
        try #require(await ShotWait.until { model.main.slices.entries.filter { $0.heard != nil }.count == 3 })
        for shape in shapes {
            try await shoot("heard-\(shape.name)-several", shape, model)
        }
        for (name, version) in [("on", Int64(5)), ("older-core", 4)] {
            await ModesTabBindingTests.deliverCapabilities(station, model: model, ["radeStatusVersion": .int(version)])
            try #require(await ShotWait.until { (model.main.modes.voiceHeardReason == nil) == (version == 5) })
            for shape in shapes {
                let window = try tools.makeWindow(.modes, shape, model)
                defer { tools.close(window, model) }
                await ShotWait.laidOut(window)
                try tools.write(window, "heard-\(shape.name)-modes-\(name)")
            }
        }
        await model.disconnect()
    }

    private func shoot(_ name: String, _ shape: Shape, _ model: AppModel) async throws {
        let window = try tools.makeWindow(.panadapter, shape, model)
        defer { tools.close(window, model) }
        let draw = try await ShotWait.requireBandLaidOut(model.main.band, in: window)
        model.main.band.reset()
        BandFlagShotTests.feed(model.main.band, width: draw.requestedPixels, lines: Int(shape.size.height * 3))
        try await ShotWait.requireBandShown(model.main.band, in: window, after: draw)
        try tools.write(window, name)
    }
}
