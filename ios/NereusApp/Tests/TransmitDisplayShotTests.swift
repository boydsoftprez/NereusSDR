// NereusSDR for iOS: pictures of the transmit panadapter while keyed, high SWR, DUP and Setup's transmit display
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-27: Remote transmit hold then cut: the TX pill reading "Held" in
//   amber, in light and dark. J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMedia
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Task 54f's pictures (R-IOS-11, R-IOS-13): the real app keyed on a fake
/// Core that offers the transmit display with DUP, the band fed the Core's
/// transmit context and synthetic transmit rows (D4: no radio's data). With
/// `NEREUS_54F_SHOTS` set to a directory (through
/// `TEST_RUNNER_NEREUS_54F_SHOTS`), each is written there.
@Suite("Transmit display pictures", .serialized)
@MainActor
struct TransmitDisplayShotTests {
    static let dial = 7_236_400.0

    @Test("keyed upright and sideways, high SWR, a Core without it, the Display sheet's DUP and Setup")
    func transmitDisplayShots() async throws {
        let (model, station) = try await connected()
        let main = model.main
        let transmit = main.transmit
        try await MainScreenShotTests.fill(station)
        await TransmitScreenTests.fillTransmit(station)
        #expect(await settle { main.slices.entries.count == 2 && transmit.amp != nil })
        let band = main.band
        band.endpointId = 1
        band.gates = MediaFeatureGates(agreedMinor: 11) { name in
            ["remoteMediaVersion": 1, "spectrumGrantVersion": 1, "txDisplayVersion": 3][name] ?? 0
        }
        band.receive(.context(try #require(BandFlagShotTests.context())))

        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state.isKeyed })
        await station.deliver(TransmitScreenTests.txStateDelta([
            .init(ordinal: 0, name: "keyed", value: .bool(true)),
            .init(ordinal: 3, name: "txSliceId", value: .i64(0)),
            .init(ordinal: 9, name: "forwardPowerWatts", value: .f64(92)),
            .init(ordinal: 11, name: "swr", value: .f64(1.2)),
            .init(ordinal: 13, name: "micLevelDb", value: .f64(-12)),
        ]))
        #expect(await settle { band.transmit.keyedHere && band.keyedView })
        let view = band.view
        #expect(view.centerHz == Self.dial && view.spanHz == 8_000)
        // The transmit model reads the keyed view again on the main queue's next turn.
        #expect(await settle { transmit.txFilterHz != nil })
        let passband = try #require(transmit.txFilterHz)
        try await shoot("54f-keyed-upright", sideways: false, model: model) {
            feedTransmit(band, generation: 7, limit: .none, passband: passband)
        }
        try await shoot("54f-keyed-sideways", sideways: true, model: model) {
            feedTransmit(band, generation: 7, limit: .none, passband: passband)
        }

        // Another device sets the shared transmit view.
        try await shoot("54f-keyed-shared-upright", sideways: false, model: model) {
            feedTransmit(band, generation: 8, limit: .shared, passband: passband)
        }

        await station.deliver(TransmitScreenTests.txStateDelta([
            .init(ordinal: 29, name: "highSwr", value: .bool(true)),
            .init(ordinal: 30, name: "swrWindBackLatched", value: .bool(true)),
            .init(ordinal: 11, name: "swr", value: .f64(3.4)),
        ]))
        #expect(await settle { band.transmit.windBackLatched })
        try await shoot("54f-keyed-high-swr-upright", sideways: false, model: model) {
            feedTransmit(band, generation: 9, limit: .none, passband: passband)
        }
        await station.deliver(TransmitScreenTests.txStateDelta([
            .init(ordinal: 29, name: "highSwr", value: .bool(false)),
            .init(ordinal: 30, name: "swrWindBackLatched", value: .bool(false)),
        ]))

        // The Display sheet: DUP on this Core, then greyed on one below 3.
        try await shoot("54f-display-sheet-dup-upright", sideways: false, sheet: .display, model: model)

        // A Core that sends no transmit display: the picture held and the line.
        band.gates = MediaFeatureGates(agreedMinor: 11) { name in
            ["remoteMediaVersion": 1, "spectrumGrantVersion": 1][name] ?? 0
        }
        #expect(band.transmitDisplayMissing)
        try await shoot("54f-no-transmit-display-upright", sideways: false, model: model)

        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state == .idle })
        await model.disconnect()
    }

    @Test("Setup's transmit display, on a Core that takes the settings and one that does not")
    func setupTransmitDisplayShots() async throws {
        for (version, name) in [(Int64(3), "54f-setup-transmit-display"), (Int64(1), "54f-setup-transmit-display-older-core")] {
            let rig = try TransmitDisplayTests.Rig(txDisplay: version)
            let page = DisplayOnThisPhonePage(main: rig.main)
            let root = NavigationStack {
                List {
                    page.transmitDisplay
                    page.coreTransmitDisplay
                }
                .navigationTitle("Display")
            }
            .preferredColorScheme(.dark)
            try await render(root, name: name, size: CGSize(width: 402, height: 1300))
        }
    }

    /// Setup's two sheets, which cover the tab's own TX pill and PTT.
    @Test("the key backup and the gradient have Stop while keyed, and it unkeys")
    func setupSheetsHaveStop() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        let devices = DevicesModel(mirror: model.mirror, commands: model.commands, catalogFeed: model.main.catalogFeed,
                                   thisDeviceId: { TransmitScreenTests.thisDeviceId })
        let sheets: [(String, AnyView)] = [
            ("sheet-stop-key-backup", AnyView(KeyBackupSheet(model: devices) {})),
            ("sheet-stop-gradient", AnyView(DisplayGradientEditor(main: model.main, band: model.main.band, editor: .transmit))),
        ]
        for (name, sheet) in sheets {
            transmit.tapPtt()
            #expect(await settle { transmit.ptt.state.isKeyed })
            await station.deliver(TransmitScreenTests.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(true))]))
            let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
            let window = UIWindow(windowScene: scene)
            window.frame = CGRect(x: 0, y: 0, width: 402, height: 720)
            window.windowLevel = .alert + 1
            window.rootViewController = ShotHosting.host(sheet.environment(\.sheetTransmit, transmit).preferredColorScheme(.dark))
            window.isHidden = false
            defer {
                window.isHidden = true
                window.rootViewController = nil
            }
            await ShotWait.laidOut(window)
            let pill = try #require(IPadShotTests.element("txPill", in: window), "\(name): no TX pill")
            try Self.keep(window, name)
            #expect(pill.accessibilityActivate(), "\(name): Stop cannot be pressed")
            #expect(await settle { transmit.ptt.state == .idle }, "\(name): Stop did not unkey")
            #expect(await settle { IPadShotTests.element("txPill", in: window) == nil }, "\(name): the pill stays")
            await station.deliver(TransmitScreenTests.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(false))]))
        }
        await model.disconnect()
    }

    @Test("Stop shows for this phone's voice message and ends it, not for another device's message, a wait to repeat or VOX")
    func stopForAVoiceMessage() async throws {
        let app = AppModel()
        let transmit = app.main.transmit
        transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let sent = RecordingFlagTests.Sent()
        app.useBandFixtureCommandSender { sent.add($0) }
        app.mirror.apply(.hello(LinkMessage.Hello(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
        app.mirror.apply(.capabilities(LinkMessage.Capabilities(properties: [
            .init(ordinal: 0, name: "remoteTxVersion", value: .i64(1)),
            .init(ordinal: 1, name: "txPermitted", value: .bool(true)),
            .init(ordinal: 2, name: RecordingsClient.capabilityName, value: .i64(RecordingsClient.voiceKeyerVersion)),
        ])))
        app.mirror.apply(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("", short: "", keyed: false))))
        for state in [StationSession.State.receivingSnapshot, .ready] {
            await app.commands.handle(.stateChanged(state))
            app.recordings.handle(.stateChanged(state))
        }
        var revision: Int64 = 0
        /// The Core keyed for `holder`, or not, with the message `device` has out, if any.
        func core(holder: String, keyed: Bool, message device: String?, waitingMs: Int = 0) {
            revision += 1
            let sending: [String: Any]? = device.map {
                ["n": 1, "positionMs": 500, "lengthMs": 4_000, "waitingMs": waitingMs, "by": "Shack", "deviceId": $0]
            }
            RecordingFlagTests.publish(RecordingFlagTests.document(sending: sending), mirror: app.mirror,
                                       client: app.recordings, revision: revision)
            app.mirror.apply(TransmitScreenTests.txStateDelta(
                TransmitScreenTests.holder(holder, short: holder.isEmpty ? "" : "Shack", keyed: keyed)))
        }
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(x: 0, y: 0, width: 300, height: 200)
        window.windowLevel = .alert + 1
        window.rootViewController = ShotHosting.host(SheetStop().environment(\.sheetTransmit, transmit))
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        func pill() -> NSObject? { IPadShotTests.element("txPill", in: window) }
        let mine = TransmitScreenTests.thisDeviceId

        // This phone's message on the air, with nothing of the PTT's keyed: Stop ends it.
        core(holder: mine, keyed: true, message: mine)
        #expect(await settle { transmit.transmittingHere && pill() != nil })
        #expect(transmit.ptt.state == .idle)
        #expect(try #require(pill(), "no TX pill").accessibilityActivate())
        #expect(await settle { sent.invokes.map(\.verb) == ["voiceKeyer.stop"] })
        // Between repeats the radio is not keyed.
        core(holder: "", keyed: false, message: mine, waitingMs: 3_000)
        #expect(await settle { !transmit.transmittingHere && pill() == nil })
        // Sent again, and over: Stop then sends nothing.
        core(holder: mine, keyed: true, message: mine)
        #expect(await settle { pill() != nil })
        core(holder: "", keyed: false, message: nil)
        #expect(await settle { !transmit.transmittingHere && pill() == nil })
        transmit.stopAll()

        // Another device's message.
        core(holder: "shack-desktop", keyed: true, message: "shack-desktop")
        #expect(await settle { transmit.onAirElsewhere != nil })
        await ShotWait.laidOut(window)
        #expect(!transmit.stoppable && pill() == nil)
        transmit.stopAll()
        // This phone's VOX, which Stop does not end, with no message or one waiting to repeat.
        for message in [nil, mine] {
            core(holder: mine, keyed: true, message: message, waitingMs: 3_000)
            #expect(await settle { transmit.transmittingHere })
            await ShotWait.laidOut(window)
            #expect(!transmit.stoppable && pill() == nil)
        }
        await transmit.controller.settle()
        #expect(sent.invokes.map(\.verb) == ["voiceKeyer.stop"], "Stop sent something else")
    }

    @Test("Stop shows for this phone's typed CW and ends it as the CW page's Stop does, and not for another device's")
    func stopForTypedCw() async throws {
        let app = AppModel()
        let transmit = app.main.transmit
        transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let sent = RecordingFlagTests.Sent()
        app.useBandFixtureCommandSender { sent.add($0) }
        app.mirror.handle(.stateChanged(.receivingSnapshot))
        app.mirror.apply(.authResult(.init(accepted: true, reason: "", retryable: false)))
        app.mirror.apply(.hello(LinkMessage.Hello(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
        app.mirror.apply(.capabilities(LinkMessage.Capabilities(properties: [
            .init(ordinal: 0, name: "remoteTxVersion", value: .i64(1)),
            .init(ordinal: 1, name: "txPermitted", value: .bool(true)),
            .init(ordinal: 2, name: CwxModel.capability, value: .i64(CwxModel.version)),
        ])))
        app.mirror.apply(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("", short: "", keyed: false))))
        app.mirror.apply(.snapshotComplete)
        app.mirror.handle(.stateChanged(.ready))
        await app.commands.handle(.stateChanged(.ready))
        /// The Core sends CW for `device`, or has ended it. Between characters it need not be keyed.
        func core(_ device: (id: String, hex: String), epoch: Int64, active: Bool, keyed: Bool) {
            app.mirror.apply(TransmitScreenTests.txStateDelta(
                TransmitScreenTests.holder(device.id, short: "Shack", keyed: keyed) + [
                    .init(ordinal: 54, name: "remoteCwDeviceId", value: .utf8(device.hex)),
                    .init(ordinal: 55, name: "remoteCwEpoch", value: .i64(epoch)),
                    .init(ordinal: 56, name: "remoteCwActive", value: .bool(active)),
                ]))
        }
        func stops() -> Int { sent.invokes.filter { $0.verb == CwxModel.stopVerb }.count }
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(x: 0, y: 0, width: 300, height: 200)
        window.windowLevel = .alert + 1
        window.rootViewController = ShotHosting.host(SheetStop().environment(\.sheetTransmit, transmit))
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        func pill() -> NSObject? { IPadShotTests.element("txPill", in: window) }
        let mine = (id: TransmitScreenTests.thisDeviceId, hex: TransmitScreenTests.thisFingerprintHex)
        let desktop = (id: TransmitScreenTests.desktopId, hex: TransmitScreenTests.desktopFingerprintHex)

        // Another device's CW: no pill, and Stop sends nothing.
        core(desktop, epoch: 71, active: true, keyed: true)
        #expect(await settle { transmit.onAirElsewhere != nil })
        await ShotWait.laidOut(window)
        #expect(!transmit.stoppable && pill() == nil)
        transmit.stopAll()

        // Typed on this phone's CW page: the pill stays between characters, and Stop ends it.
        let cwx = CwxModel(mirror: app.mirror, commands: app.commands, lease: transmit.remoteCwLease)
        #expect(await settle { cwx.reason == nil })
        cwx.text = "CQ"
        cwx.send()
        #expect(await settle { sent.invokes.filter { $0.verb == CwxModel.sendVerb }.count == CwxModel.copies })
        core(mine, epoch: 72, active: true, keyed: true)
        #expect(await settle { transmit.transmittingHere && pill() != nil })
        core(mine, epoch: 72, active: true, keyed: false)
        #expect(await settle { !transmit.transmittingHere })
        await ShotWait.laidOut(window)
        #expect(stops() == 0, "Stop ended another device's CW")
        #expect(try #require(pill(), "no TX pill between characters").accessibilityActivate())
        #expect(await settle { stops() == CwxModel.copies })
        #expect(!transmit.remoteCwLease.hasActivity)
        core(mine, epoch: 72, active: false, keyed: false)
        #expect(await settle { pill() == nil })

        // Started before the app was opened again: Stop still ends it.
        core(mine, epoch: 73, active: true, keyed: true)
        #expect(await settle { pill() != nil })
        #expect(!transmit.remoteCwLease.hasActivity)
        transmit.stopAll()
        #expect(await settle { stops() == 2 * CwxModel.copies })
        core(mine, epoch: 73, active: false, keyed: false)
        #expect(await settle { pill() == nil })

        // A memory waiting to repeat: the pill stays for as long as the Core reports the CW.
        core(mine, epoch: 74, active: true, keyed: true)
        #expect(await settle { transmit.transmittingHere && pill() != nil })
        core(mine, epoch: 74, active: true, keyed: false)
        #expect(await settle { !transmit.transmittingHere })
        await ShotWait.laidOut(window)
        #expect(transmit.stoppable && pill() != nil)
        core(mine, epoch: 74, active: false, keyed: false)
        #expect(await settle { !transmit.stoppable && pill() == nil })
        transmit.stopAll()
        // An id that is no fingerprint is never this phone's, its own id's text included.
        core((id: mine.id, hex: mine.id), epoch: 75, active: true, keyed: false)
        #expect(await settle { transmit.report.remoteCw?.epoch == 75 })
        await ShotWait.laidOut(window)
        #expect(!transmit.stoppable && pill() == nil)
        transmit.stopAll()
        await transmit.controller.settle()
        #expect(stops() == 2 * CwxModel.copies)
        #expect(sent.invokes.allSatisfy { [CwxModel.sendVerb, CwxModel.stopVerb].contains($0.verb) }, "Stop keyed")
    }

    /// The sheets with a press-and-hold PTT of their own, drawn with this phone's voice message on the air.
    @Test("New contact upright, sideways and over the iPad's keyboard, and the Roundtable sheet, have Stop clear of PTT")
    func sheetsWithTheirOwnPttHaveStop() async throws {
        let defaults = try #require(UserDefaults(suiteName: "SheetStop-\(UUID().uuidString)"))
        let model = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                             displaySettings: BandDisplaySettingsStore(defaults: defaults))
        let transmit = model.main.transmit
        transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let station = try FakeStation(additions: [.remoteTx, .roundtable])
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder(TransmitScreenTests.thisDeviceId, short: "iPhone", keyed: true))))
        try await MainScreenShotTests.fill(station)
        try await station.deliverRoundtable(RoundtableSheetTests.boardScene())
        transmit.voiceMessageOnAir = { true }
        #expect(await settle { transmit.stoppable && model.roundtable.room != nil })
        #expect(!transmit.ptt.transmitting)
        model.logEntry.call = "T8XX"

        let entry = AnyView(EntrySheet(model: model.logEntry, transmit: transmit, slices: model.main.slices,
                                       settings: model.phoneSettings, linkUp: true, opensKeyboard: false)
            .background(ConnectChrome.sheetFill.ignoresSafeArea()))
        let foot = AnyView(LogPanelFoot(config: LogPanelConfig(model: model.logEntry, transmit: transmit, slices: model.main.slices,
                                                               settings: model.phoneSettings, linkUp: true),
                                        log: {}, spot: {}))
        let roundtable = AnyView(RoundtableSheet(roundtable: model.roundtable, transmit: transmit, slices: model.main.slices,
                                                 detent: .constant(.full), bandHeight: 640, dialOn: false, linkUp: true,
                                                 fullHeight: 640, stationCallsign: "", stationGrid: "",
                                                 firstRunNoteSeen: .constant(true), close: {}, back: {}))
        let sheets: [(name: String, view: AnyView, size: CGSize, others: [String])] = [
            ("new-contact", entry, CGSize(width: 402, height: 802), ["ptt", "entry.log"]),
            ("new-contact-sideways", entry, CGSize(width: 750, height: 380), ["ptt", "entry.log", "entry.close"]),
            ("new-contact-sideways-se", entry, CGSize(width: 667, height: 375), ["ptt", "entry.log", "entry.close"]),
            ("new-contact-ipad-foot", foot, CGSize(width: AppletColumn.width, height: 190), ["ptt"]),
            ("roundtable", roundtable, CGSize(width: 402, height: 640), ["ptt"]),
        ]
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        for sheet in sheets {
            let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
            let window = UIWindow(windowScene: scene)
            window.frame = CGRect(origin: CGPoint(x: 0, y: 72), size: sheet.size)
            window.windowLevel = .alert + 1
            window.rootViewController = ShotHosting.host(sheet.view.preferredColorScheme(.dark))
            window.isHidden = false
            defer {
                window.isHidden = true
                window.rootViewController = nil
            }
            func frame(_ id: String) -> CGRect? {
                IPadShotTests.element(id, in: window).map { window.convert($0.accessibilityFrame, from: window.screen.coordinateSpace) }
            }
            #expect(await settle { frame("txPill") != nil }, "\(sheet.name): no TX pill")
            try await Task.sleep(for: .milliseconds(300))
            await ShotWait.laidOut(window)
            try Self.keep(window, "sheet-stop-\(sheet.name)")
            let pill = try #require(frame("txPill"), "\(sheet.name): no TX pill")
            #expect(window.bounds.contains(pill), "\(sheet.name): the pill at \(pill) is cut off")
            for id in sheet.others {
                let other = try #require(frame(id), "\(sheet.name): no \(id)")
                #expect(!pill.intersects(other), "\(sheet.name): the pill at \(pill) is over \(id) at \(other)")
            }
        }
        await model.disconnect()
    }

    /// Writes the window's picture where `NEREUS_MAIN_SHOTS` says, or else `NEREUS_MODES_SHOTS`, which ios.yml sets.
    private static func keep(_ window: UIWindow, _ name: String) throws {
        let environment = ProcessInfo.processInfo.environment
        guard let directory = [environment["NEREUS_MAIN_SHOTS"], environment["NEREUS_MODES_SHOTS"]]
            .compactMap({ $0 }).first(where: { !$0.isEmpty }) else {
            return
        }
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        try image.pngData()?.write(to: URL(fileURLWithPath: directory).appendingPathComponent("\(name).png"))
    }

    @Test("the TX pill held reads Held in amber, light and dark")
    func heldPillShots() async throws {
        let (model, station) = try await connected()
        let transmit = model.main.transmit
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state.isKeyed })
        await station.deliver(TransmitScreenTests.txStateDelta([.init(ordinal: 0, name: "keyed", value: .bool(true))]
            + TransmitScreenTests.hold(held: true, reason: "link", serial: 0, lastMs: 0)))
        #expect(await settle { transmit.holdShown })
        for scheme in [ColorScheme.light, ColorScheme.dark] {
            // Centred below the window's safe area, on the title bar's colour.
            let root = ZStack {
                ChromeColours.bar.ignoresSafeArea()
                TxPill(transmit: transmit)
            }
            .preferredColorScheme(scheme)
            let image = try await render(root, name: "tx-pill-held-\(scheme == .light ? "light" : "dark")",
                                         size: CGSize(width: 240, height: 200))
            let colours = Self.colourCounts(image)
            // The amber text (#D8A55F) and none of the red pill's text (#C25A5C).
            #expect(colours.amber > 20, "\(scheme): \(colours)")
            #expect(colours.red == 0, "\(scheme): \(colours)")
        }
        transmit.tapPtt()
        #expect(await settle { transmit.ptt.state == .idle })
        await model.disconnect()
    }

    /// Pixels near the amber text and near the red pill's text.
    static func colourCounts(_ image: UIImage) -> (amber: Int, red: Int) {
        guard let cgImage = image.cgImage else {
            return (0, 0)
        }
        let width = cgImage.width
        let height = cgImage.height
        var pixels = [UInt8](repeating: 0, count: width * height * 4)
        let drawn = pixels.withUnsafeMutableBytes { buffer -> Bool in
            guard let context = CGContext(data: buffer.baseAddress, width: width, height: height,
                                          bitsPerComponent: 8, bytesPerRow: width * 4,
                                          space: CGColorSpaceCreateDeviceRGB(),
                                          bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else {
                return false
            }
            context.draw(cgImage, in: CGRect(x: 0, y: 0, width: width, height: height))
            return true
        }
        guard drawn else {
            return (0, 0)
        }
        func near(_ index: Int, _ red: Int, _ green: Int, _ blue: Int) -> Bool {
            abs(Int(pixels[index]) - red) <= 24 && abs(Int(pixels[index + 1]) - green) <= 24
                && abs(Int(pixels[index + 2]) - blue) <= 24
        }
        var amber = 0
        var red = 0
        for index in stride(from: 0, to: pixels.count, by: 4) {
            if near(index, 0xD8, 0xA5, 0x5F) {
                amber += 1
            } else if near(index, 0xC2, 0x5A, 0x5C) {
                red += 1
            }
        }
        return (amber, red)
    }

    // MARK: Inside

    /// The app connected to a fake Core that lets it transmit and sends its
    /// transmit display with DUP, with an empty transmit state.
    private func connected() async throws -> (AppModel, FakeStation) {
        let suite = "TransmitDisplayShotTests-\(UUID().uuidString)"
        let defaults = try #require(UserDefaults(suiteName: suite))
        UIApplication.shared.isIdleTimerDisabled = false
        let model = AppModel(displaySettings: BandDisplaySettingsStore(defaults: defaults))
        model.main.transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let station = try FakeStation(additions: [.remoteTx, .txDisplay])
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("", short: "", keyed: false)
                + [.init(ordinal: 17, name: "stopSerial", value: .i64(0)),
                   .init(ordinal: 3, name: "txSliceId", value: .i64(0))])))
        #expect(await settle { model.main.transmit.permitted && model.connection == .connected })
        return (model, station)
    }

    /// The Core's transmit context for the keyed view and a screen of
    /// synthetic transmit rows: a voice filling the transmit filter
    /// (`passband`, on the slice's side of the carrier), some 50 dB over the
    /// transmitter's own floor.
    private func feedTransmit(_ band: BandModel, generation: UInt32, limit: MediaControlEvent.Grant.Limit,
                              passband: ClosedRange<Double>) {
        let view = band.view
        let pixels = max(band.requestedPixels, 64)
        let payload: [String: LinkJSON] = [
            "op": .string("context"), "connectionId": .string("shots"), "endpointId": .number(1),
            "revision": .number(3), "contextGeneration": .number(Double(generation)), "sourceStream": .number(0),
            "sourceCentreHz": .number(view.centerHz), "sampleRateHz": .number(96_000),
            "centreHz": .number(view.centerHz), "spanHz": .number(view.spanHz), "wideCentreHz": .number(0),
            "wideSpanHz": .number(0), "traceSamples": .number(Double(pixels)),
            "waterfallSamples": .number(Double(pixels)), "wideSamples": .number(0), "minDbm": .number(-80),
            "maxDbm": .number(30), "fps": .number(15), "framesPerLine": .number(1),
            "grantedFftSize": .number(32_768), "grantedTier": .string("wide"),
            "requestedPixels": .number(Double(pixels)), "grantedPixels": .number(Double(pixels)),
            "limit": .string(limit.rawValue), "transmit": .bool(true),
        ]
        guard let context = MediaControlDecoder.context(payload, wideband: false, grant: true, transmit: true) else {
            Issue.record("the transmit context did not decode")
            return
        }
        band.receive(.context(context))
        let low = view.centerHz - view.spanHz / 2
        let binHz = view.spanHz / Double(pixels)
        for sequence in 0..<600 {
            let trace = (0..<pixels).map { index -> Float in
                let hz = low + (Double(index) + 0.5) * binHz
                let wobble = Float(sin(Double(index) * 0.37 + Double(sequence) * 0.21)) * 3
                if passband.contains(hz) {
                    let syllable = Float(sin(hz / 420 + Double(sequence) * 0.09)) * 9
                    return -18 + syllable + wobble
                }
                let skirt = hz > passband.upperBound ? hz - passband.upperBound : passband.lowerBound - hz
                return max(-66 + wobble, -30 - Float(skirt / 60))
            }
            band.receive(.displayFrame(DisplayFrame(endpointId: 1, contextGeneration: generation,
                                                    encoderSequence: UInt32(sequence),
                                                    producerTimestamp: UInt64(sequence) * 66_000_000,
                                                    isKeyframe: sequence == 0, waterfallAdvance: true,
                                                    minDbm: -80, maxDbm: 30, traceDbm: trace, waterfallDbm: trace,
                                                    wideDbm: [])))
        }
    }

    private func settle(seconds: Double = 5, _ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(50))
        }
        return condition()
    }

    /// `feed` runs once the band has sized its waterfall on screen.
    private func shoot(_ name: String, sideways: Bool, sheet: OpenSheet? = nil, model: AppModel,
                       feed: () -> Void = {}) async throws {
        let size = sideways ? CGSize(width: 874, height: 402) : CGSize(width: 402, height: 874)
        let root = TransmitDisplayShotRoot(model: model, sheet: sheet).preferredColorScheme(.dark)
        try await render(root, name: name, size: size, sideways: sideways, band: model.main.band, feed: feed)
    }

    @discardableResult
    private func render(_ view: some View, name: String, size: CGSize, sideways: Bool = false,
                        band: BandModel? = nil, feed: () -> Void = {}) async throws -> UIImage {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: CGPoint(x: 0, y: sideways ? 120 : 0), size: size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(view)
        if sideways {
            host.additionalSafeAreaInsets = UIEdgeInsets(top: 0, left: 62, bottom: 21, right: 62)
        }
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        // Drawn, fed once the band has sized itself, then drawn again.
        if let band {
            let draw = try await ShotWait.requireBandLaidOut(band, in: window)
            feed()
            try await ShotWait.requireBandShown(band, in: window, after: draw)
        } else {
            await ShotWait.laidOut(window)
            feed()
        }
        await ShotWait.laidOut(window)
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        if let directory = ProcessInfo.processInfo.environment["NEREUS_54F_SHOTS"], !directory.isEmpty,
           let data = image.pngData() {
            let url = URL(fileURLWithPath: directory).appendingPathComponent("\(name).png")
            try data.write(to: url)
            print("Wrote \(url.path)")
        }
        return image
    }
}

/// The app's root as `RootView` lays it out, with one sheet open or none.
private struct TransmitDisplayShotRoot: View {
    @ObservedObject var model: AppModel
    let sheet: OpenSheet?

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, sheet: sheet)
                TabBar(selection: .constant(.panadapter), sideways: proxy.size.width > proxy.size.height)
            }
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
