// NereusSDR for iOS: transverters against a fake Core: the band row, the flag, band stacks, antennas, and transmit on a receive-only one
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-23: Transverters (VHF0-VHF13): the tuner's TUNE and the extended
//   view on one. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-23: Transverters (VHF0-VHF13): first version. J.J. Boyd (KG4VCF),
//   AI-assisted via Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Transverters design section 5.11. The fake Core has the mockup's
/// transverters (`FakeStation.transverterSample`): 144H, 144V (receive
/// only, on RX2), 1296, and 432 turned off. With `NEREUS_MAIN_SHOTS` set on
/// a phone, or `NEREUS_IPAD_SHOTS` on an iPad (through `TEST_RUNNER_`), each
/// screen is written there as a PNG.
@Suite("Transverters", .serialized, .timeLimit(.minutes(10)))
@MainActor
struct TransverterScreenTests {
    private let platform = TestPlatform()

    /// The desktop flag's words for a slice whose jack another slice's first receiver has.
    static let conflictJson = """
    {"wanted":"XvtrIn","held":"Rx2","holderSlice":1,"holderIsTx":false,"keptForListeners":false,"listenerNames":[]}
    """
    static let conflictText =
        "Not receiving: the first receiver is listening on RX2 for slice B. This slice needs XVTR IN."

    private struct Rig {
        let model: AppModel
        let station: FakeStation
        let settings: PhoneSettings
        let suite: String

        @MainActor var main: MainScreenModel { model.main }

        @MainActor func close() async {
            await model.disconnect()
            UserDefaults.standard.removePersistentDomain(forName: suite)
        }
    }

    private func connected(_ additions: FakeStation.Additions = [.bands, .bandSelect, .notchAtSlice, .bandStack,
                                                                 .remoteTx, .transverters]) async throws -> Rig {
        let suite = "TransverterScreenTests-\(UUID().uuidString)"
        let defaults = try #require(UserDefaults(suiteName: suite))
        let settings = PhoneSettings(defaults: defaults)
        let model = AppModel(phoneSettings: settings, displaySettings: BandDisplaySettingsStore(defaults: defaults),
                             platform: platform.platform)
        model.main.transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        let station = try FakeStation(additions: additions)
        _ = model.main.controls(for: .first)
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        try await MainScreenShotTests.fill(station)
        await station.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("", short: "", keyed: false)
                + [.init(ordinal: 3, name: "txSliceId", value: .i64(0)),
                   .init(ordinal: 17, name: "stopSerial", value: .i64(0))])))
        await TransmitScreenTests.fillTransmit(station)
        if additions.contains(.transverters) {
            try await station.deliverTransverters()
            #expect(await Eventually.holds { model.main.slices.transverters != nil })
        }
        #expect(await Eventually.holds {
            model.main.slices.entries.count == 2 && model.main.coreName != nil && model.main.slices.activeSliceId == 0
        })
        return Rig(model: model, station: station, settings: settings, suite: suite)
    }

    private func entry(_ rig: Rig) -> BandSlicesModel.Entry? {
        rig.main.slices.entries.first { $0.id == 0 }
    }

    private func invokes(_ rig: Rig, _ verb: String) -> [LinkMessage.CommandInvoke] {
        rig.station.messages.compactMap(TransmitScreenTests.invoke).filter { $0.verb == verb }
    }

    // MARK: The band row

    @Test("the enabled transverters have a row of their own by name, a tap opens the band through the Core")
    func bandRow() async throws {
        let rig = try await connected([.bands, .bandSelect, .transverters])
        let pan = rig.main.pan
        #expect(await Eventually.holds { pan.transverterButtons.map(\.label) == ["144H", "144V", "1296"] })
        #expect(pan.transverterButtons.map(\.id) == [28, 29, 30])
        guard case .buttons(let grid, let enabled) = pan.bandGrid else {
            Issue.record("no grid"); return
        }
        #expect(enabled && grid.map(\.id) == FakeStation.bands.map(\.id))
        pan.selectBand(29)
        #expect(await Eventually.holds { pan.transverterButtons.filter(\.lit).map(\.label) == ["144V"] })
        #expect(invokes(rig, PanSheetModel.selectBandVerb).last?.args
                == [.init(name: "sliceId", value: .i64(0)), .init(name: "band", value: .i64(29))])
        let refusal = "Band 144H ignored: the slice is locked. Unlock it to change bands."
        rig.station.refuseNext(PanSheetModel.selectBandVerb, reason: refusal)
        pan.selectBand(28)
        #expect(await Eventually.holds { pan.note == refusal })
        await rig.close()
    }

    @Test("a Core that offers no transverters looks as it did: no row, no tag, no line")
    func olderCore() async throws {
        let rig = try await connected([.bands, .bandSelect, .bandStack, .remoteTx])
        // Even one that sent the object and the slice's properties without the offer.
        try await rig.station.deliverTransverters()
        await rig.station.deliverSlice(0, onBand: 28, hz: 7_236_500, conflictJson: Self.conflictJson)
        #expect(await Eventually.holds { self.entry(rig)?.slice.frequencyHz == 7_236_500 })
        #expect(rig.main.pan.transverterButtons.isEmpty)
        #expect(rig.main.slices.transverters == nil)
        let entry = try #require(entry(rig))
        #expect(entry.transverter == nil && entry.notReceiving == nil && !entry.hasHeaderLine)
        #expect(rig.main.transmit.receiveOnlyReason == nil)
        await rig.close()
    }

    // MARK: The flag

    @Test("a slice on a transverter has its name, its jack and why it does not hear it; the flag grows by the lines")
    func flag() async throws {
        let rig = try await connected()
        let plain = VfoFlagView.expectedHeight(for: try #require(entry(rig)))
        await rig.station.deliverSlice(0, onBand: 28, hz: 144_120_000)
        #expect(await Eventually.holds { self.entry(rig)?.transverter?.name == "144H" })
        var shown = try #require(entry(rig))
        #expect(shown.transverter == .init(name: "144H", receiveOnly: false, jack: "XVTR IN"))
        #expect(shown.notReceiving == nil)
        #expect(VfoFlagView.expectedHeight(for: shown) == plain + FlagMetrics.rxlLine)
        #expect(await Eventually.holds { rig.main.modes.rxAntennaReason == "Set by 144H in Setup" })

        await rig.station.deliverSlice(0, onBand: 28, conflictJson: Self.conflictJson)
        #expect(await Eventually.holds { self.entry(rig)?.notReceiving == Self.conflictText })
        shown = try #require(entry(rig))
        let tall = VfoFlagView.expectedHeight(for: shown)
        #expect(tall > plain + FlagMetrics.rxlLine)
        // On a band too short for it, a phone on its side, the line takes the level bar's place.
        #expect(VfoFlagView.expectedHeight(for: shown, room: tall) == tall)
        #expect(VfoFlagView.expectedHeight(for: shown, room: tall - 1) < tall - FlagMetrics.levelHeight)

        await rig.station.deliverSlice(0, onBand: 3, hz: 7_236_400)
        #expect(await Eventually.holds { self.entry(rig)?.transverter == nil })
        #expect(VfoFlagView.expectedHeight(for: try #require(entry(rig))) == plain)
        #expect(await Eventually.holds { rig.main.modes.rxAntennaReason != "Set by 144H in Setup" })
        await rig.close()
    }

    @Test("a TX antenna on a transverter is written on the slice, whose IF band has it, and not on the transverter's band")
    func transmitAntenna() async throws {
        let rig = try await connected()
        rig.model.mirror.apply(.capabilities(LinkMessage.Capabilities(properties:
            rig.model.mirror.capabilities.keys.sorted().compactMap { name in
                name == ModesTabModel.txAntennaCapability ? nil
                    : rig.model.mirror.capabilities[name].map { .init(name: name, value: $0.wireValue) }
            } + [.init(name: ModesTabModel.txAntennaCapability, value: .i64(ModesTabModel.txAntennaVersion))])))
        await rig.station.deliverSlice(0, onBand: 28, hz: 144_120_000)
        let modes = rig.main.modes
        #expect(await Eventually.holds { modes.rxAntennaReason == "Set by 144H in Setup" })
        #expect(modes.txAntennaByBand)
        modes.selectTxAntenna(try #require(modes.txAntennas.first { !$0.lit }))
        #expect(await rig.station.waitForMessage {
            if case .propertyWrite(let write) = $0 {
                return write.key == "slice:0" && write.properties.contains { $0.name == "txAntenna" }
            }
            return false
        } != nil)
        #expect(invokes(rig, ModesTabModel.txAntennaVerb).isEmpty)
        await rig.close()
    }

    @Test("144.120 typed on the keypad is 144.120 MHz")
    func typedFrequency() {
        #expect(FrequencyPadModel.hertz("144.120", unit: .megahertz) == 144_120_000)
    }

    // MARK: The band stack

    @Test("a transverter's stack is asked for by its own key and shown by its name; an entry outside the range is greyed")
    func bandStack() async throws {
        let rig = try await connected()
        let stack = rig.main.controls(for: .first).bandStack
        #expect(await Eventually.holds { stack.availability == .ready })
        #expect(BandStackModel.bandKey(.init(id: 30, label: "1296")) == "VHF2")
        #expect(BandStackModel.bandKey(.init(id: 3, label: "40")) == "40m")
        #expect(stack.title("VHF2") == "1296")
        #expect(stack.title("40m") == "40m")
        func entry(_ hz: Int64) throws -> BandStack.Entry {
            try JSONDecoder().decode(BandStack.Entry.self, from: Data("""
            {"id":"x","band":"VHF0","frequencyHz":\(hz),"mode":"USB","filterLowHz":100,"filterHighHz":2900,"centerHz":0,\
            "spanHz":0,"locked":false,"seeded":false,"name":"","lastUsedMs":0}
            """.utf8))
        }
        #expect(stack.outOfRangeReason(try entry(144_200_000)) == nil)
        #expect(stack.outOfRangeReason(try entry(28_200_000)) == "Outside 144H's range")
        await rig.close()
    }

    // MARK: Transmit

    @Test("on a receive-only transverter nothing keys and each key says why; back on one that transmits, PTT keys")
    func receiveOnly() async throws {
        let rig = try await connected()
        let transmit = rig.main.transmit
        #expect(await Eventually.holds { transmit.permitted && rig.model.connection == .connected })
        #expect(transmit.receiveOnlyReason == nil)
        await rig.station.deliverSlice(0, onBand: 29, hz: 144_120_000)
        let reason = "144V is receive only"
        #expect(await Eventually.holds { transmit.receiveOnlyReason == reason })
        transmit.tapPtt()
        #expect(transmit.heldNote == reason)
        transmit.toggleTune()
        transmit.toggleTwoTone()
        transmit.toggleVox()
        #expect(!transmit.vox)
        #expect(transmit.twoToneReason == reason)
        #expect(TxPanel.voxReason(transmit) == reason)
        await TransmitScreenTests.barrier(rig.model, rig.station)
        #expect(!rig.station.keyed)
        for verb in ["tx.key", "tx.tune", "tx.twoTone"] {
            #expect(invokes(rig, verb).isEmpty, "\(verb)")
        }

        await rig.station.deliverSlice(0, onBand: 28)
        #expect(await Eventually.holds { transmit.receiveOnlyReason == nil })
        transmit.tapPtt()
        #expect(await Eventually.holds { transmit.ptt.state.isKeyed })
        // A key that is on is always let go.
        await rig.station.deliverSlice(0, onBand: 29)
        #expect(await Eventually.holds { transmit.receiveOnlyReason == reason })
        transmit.tapPtt()
        #expect(await Eventually.holds { transmit.ptt.state == .idle })
        #expect(!rig.station.keyed)
        await rig.close()
    }

    @Test("on a transverter the tuner's TUNE and the extended view are off and say why; back on a band of the radio's they are not",
          .timeLimit(.minutes(1)))
    func tunerAndExtendedView() async throws {
        let rig = try await connected([.bands, .bandSelect, .notchAtSlice, .bandStack, .remoteTx, .transverters,
                                       .tunerTune, .wideband])
        let transmit = rig.main.transmit
        let pan = rig.main.pan
        #expect(await Eventually.holds { transmit.tunerTuneOffered && transmit.permitted && pan.extendedViewAvailable })
        #expect(await Eventually.holds { transmit.tunerTuneReason == nil })
        if !pan.extendedViewOn {
            pan.toggleExtendedView()
        }
        #expect(await Eventually.holds { pan.extendedViewOn })

        await rig.station.deliverSlice(0, onBand: 28)
        #expect(await Eventually.holds {
            transmit.tunerTuneReason == "The tuner is not used on a transverter."
        })
        #expect(transmit.receiveOnlyReason == nil)
        #expect(await Eventually.holds { !pan.extendedViewAvailable && !pan.extendedViewOn })
        #expect(pan.extendedViewNote ==
            "Extended view is not available on 144H. It shows only what the radio receives directly.")
        transmit.toggleTunerTune()
        pan.toggleExtendedView()
        await TransmitScreenTests.barrier(rig.model, rig.station)
        #expect(invokes(rig, "tx.tunerTune").isEmpty)
        #expect(!rig.station.keyed)

        await rig.station.deliverSlice(0, onBand: 5, hz: 14_200_000)
        #expect(await Eventually.holds { transmit.tunerTuneReason == nil })
        // The operator's own choice was kept.
        #expect(await Eventually.holds { pan.extendedViewAvailable && pan.extendedViewOn })
        #expect(pan.extendedViewNote == nil)
        await rig.close()
    }

    /// A Core that also offers its voice keyer (M1, M2 and M4 recorded, one
    /// going out when `sending`) and its CWX sender with one memory.
    private func offerVoiceAndCwx(_ rig: Rig) async {
        let mirror = rig.model.mirror
        let added = [RecordingsClient.capabilityName: RecordingsClient.voiceKeyerVersion, CwxModel.capability: CwxModel.version]
        mirror.apply(.capabilities(LinkMessage.Capabilities(properties:
            mirror.capabilities.keys.sorted().compactMap { name in
                added[name] == nil ? mirror.capabilities[name].map { .init(name: name, value: $0.wireValue) } : nil
            } + added.sorted { $0.key < $1.key }.map { .init(name: $0.key, value: .i64($0.value)) })))
        rig.model.recordings.handle(.stateChanged(.ready))
        publishVoice(rig, revision: 1)
        await rig.station.deliver(.delta(LinkMessage.Delta(key: "transmit", properties: [
            .init(ordinal: 111, name: "cwxMemory1", value: .utf8("CQ CQ DE KG4VCF")),
        ])))
    }

    private func publishVoice(_ rig: Rig, sending: [String: Any]? = nil, revision: Int64) {
        var document = VoiceKeyerTests.document(sending: sending)
        document["slices"] = [[String: Any]]()
        RecordingFlagTests.publish(document, mirror: rig.model.mirror, client: rig.model.recordings, revision: revision)
    }

    @Test("on a receive-only transverter VOICE and CWX send nothing and say why, their stops still go, and leaving it frees them")
    func receiveOnlyVoiceAndCwx() async throws {
        let rig = try await connected()
        let transmit = rig.main.transmit
        let voice = rig.model.voiceKeyer
        let cwx = CwxModel(mirror: rig.model.mirror, commands: rig.model.commands, lease: transmit.remoteCwLease,
                           transmit: transmit)
        await offerVoiceAndCwx(rig)
        cwx.text = "TEST"
        #expect(await Eventually.holds {
            transmit.permitted && voice.sendReason == nil && cwx.sendReason == nil && cwx.memoryReason(1) == nil
        })

        await rig.station.deliverSlice(0, onBand: 29, hz: 144_120_000)
        let reason = "144V is receive only"
        #expect(await Eventually.holds { voice.sendReason == reason && cwx.sendReason == reason })
        // VOICE says so where PTT does, and does not open its messages.
        #expect(await voice.voiceTapped())
        #expect(transmit.heldNote == reason)
        // So do the messages, from the page or the panel, by a tap or by the menu.
        #expect(await voice.tapMessage(2) == .refused)
        #expect(voice.note == .init(text: reason, refusal: true))
        #expect(await voice.send(1) == false)
        #expect(!voice.offersTake)
        // Recording into an empty one stays.
        #expect(await voice.tapMessage(3) == .empty)
        #expect(cwx.blockedReason == reason && cwx.memoryReason(1) == reason && cwx.stopReason == nil)
        cwx.send()
        cwx.sendMemory(1)
        await TransmitScreenTests.barrier(rig.model, rig.station)
        for verb in ["voiceKeyer.send", CwxModel.sendVerb, CwxModel.memoryVerb] {
            #expect(invokes(rig, verb).isEmpty, "\(verb)")
        }

        // What is already going out stops from each of its controls.
        cwx.stop()
        #expect(await Eventually.holds { !self.invokes(rig, CwxModel.stopVerb).isEmpty })
        publishVoice(rig, sending: VoiceKeyerTests.sending(2, deviceId: TransmitScreenTests.thisDeviceId), revision: 2)
        #expect(voice.progress()?.n == 2)
        let stops: [@MainActor () async -> Void] = [{ _ = await voice.voiceTapped() }, { _ = await voice.tapMessage(2) },
                                                    { await voice.stopTapped() }, { transmit.tapPtt() }]
        var tasks: [Task<Void, Never>] = []
        for (index, stop) in stops.enumerated() {
            tasks.append(Task { await stop() })
            #expect(await Eventually.holds { self.invokes(rig, "voiceKeyer.stop").count == index + 1 })
        }
        publishVoice(rig, revision: 3)
        #expect(!rig.station.keyed)

        await rig.station.deliverSlice(0, onBand: 28)
        #expect(await Eventually.holds { voice.sendReason == nil && cwx.sendReason == nil && cwx.memoryReason(1) == nil })
        #expect(await voice.voiceTapped() == false)
        cwx.send()
        tasks.append(Task { await voice.send(2) })
        #expect(await Eventually.holds {
            !self.invokes(rig, CwxModel.sendVerb).isEmpty && !self.invokes(rig, "voiceKeyer.send").isEmpty
        })
        tasks.forEach { $0.cancel() }
        await rig.close()
    }

    // MARK: On screen

    private struct Screen {
        let name: String
        var sideways = false
        var sheet: OpenSheet? = nil
        var columnMenu: BandColumnMenu? = nil
        var txPanelOpen = false
        var centreHz = 144_120_000.0
        /// Elements that must be on the screen before it is drawn.
        var shows: [String] = []
    }

    @Test("the band row, the flag, Not receiving and a receive-only transverter's transmit, on this device")
    func shots() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let iPad = UIDevice.current.userInterfaceIdiom == .pad
        let tag = iPad ? "ipad" : "iphone"
        let rig = try await connected()
        // Slice B is on 40 m, off this pan's picture.
        await rig.station.deliverSlice(0, onBand: 28, hz: 144_120_000)
        #expect(await Eventually.holds { self.entry(rig)?.transverter?.name == "144H" })
        try await shoot(Screen(name: "\(tag)-flag-144H", shows: ["flagTransverterA"]), rig: rig)
        try await shoot(Screen(name: "\(tag)-pan-sheet", sheet: .pan, shows: ["bandGrid.transverter.144H"]), rig: rig)
        try await shoot(Screen(name: "\(tag)-band-menu-sideways", sideways: true, columnMenu: .band,
                               shows: ["bandGrid.transverter.144H"]), rig: rig)

        await rig.station.deliverSlice(0, onBand: 28, conflictJson: Self.conflictJson)
        #expect(await Eventually.holds { self.entry(rig)?.notReceiving == Self.conflictText })
        for sideways in [false, true] {
            try await shoot(Screen(name: "\(tag)-not-receiving\(sideways ? "-sideways" : "")", sideways: sideways,
                                   shows: ["flagNotReceivingA"]), rig: rig)
        }

        // VOICE is lit on this Core until the transverter dims it.
        await offerVoiceAndCwx(rig)
        #expect(await Eventually.holds { rig.model.voiceKeyer.sendReason == nil })
        await rig.station.deliverSlice(0, onBand: 29)
        #expect(await Eventually.holds { rig.model.voiceKeyer.sendReason == "144V is receive only" })
        let cwx = CwxModel(mirror: rig.model.mirror, commands: rig.model.commands, transmit: rig.main.transmit)
        cwx.text = "CQ TEST DE KG4VCF"
        #expect(await Eventually.holds { cwx.memoryReason(1) == "144V is receive only" })
        try await shootCwx("\(tag)-receive-only-cwx", cwx)
        try await shoot(Screen(name: "\(tag)-receive-only", shows: ["flagTransverterA"]), rig: rig)
        for sideways in [false, true] {
            try await shoot(Screen(name: "\(tag)-receive-only-tx-panel\(sideways ? "-sideways" : "")", sideways: sideways,
                                   txPanelOpen: true, shows: ["txReceiveOnlyReason"]), rig: rig)
        }
        rig.main.transmit.tapPtt()
        try await shoot(Screen(name: "\(tag)-receive-only-ptt-tapped"), rig: rig)
        await rig.close()

        let older = try await connected([.bands, .bandSelect, .notchAtSlice, .bandStack, .remoteTx])
        await older.station.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 14, name: "band", value: .enumeration(3)),
        ])))
        try await shoot(Screen(name: "\(tag)-older-core-pan-sheet", sheet: .pan, centreHz: 7_236_400,
                               shows: ["bandGrid.40"]), rig: older)
        await older.close()
    }

    /// Waits for `id`, for no longer than a miss should cost the rest of the screens.
    private func shown(_ id: String, in window: UIWindow) async -> Bool {
        let deadline = Date().addingTimeInterval(15)
        while Date() < deadline {
            if IPadShotTests.element(id, in: window) != nil {
                return true
            }
            try? await Task.sleep(for: .milliseconds(50))
        }
        return false
    }

    /// Tools > CWX, as the Tools tab shows it.
    private func shootCwx(_ name: String, _ model: CwxModel) async throws {
        let size = Self.upright
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        let iPad = UIDevice.current.userInterfaceIdiom == .pad
        let host = ShotHosting.host(VStack(spacing: 0) {
            ConnectChrome.NavBar(title: "CWX", back: "Tools") { SetupTagBadge(tag: .core) }
            ToolScreen(model: model) { CwxPage(model: $0) }
            TabBar(selection: .constant(.tools), sideways: false, iPad: iPad)
        }
        .background(ChromeColours.page)
        .environment(\.horizontalSizeClass, iPad ? .regular : .compact)
        .preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let found = await shown("cwx.reason", in: window)
        #expect(found, "\(name) does not show why")
        await ShotWait.laidOut(window)
        try write(window, name)
    }

    private static var upright: CGSize {
        UIDevice.current.userInterfaceIdiom == .pad ? CGSize(width: 834, height: 1210) : CGSize(width: 402, height: 874)
    }

    private func write(_ window: UIWindow, _ name: String) throws {
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        let variable = UIDevice.current.userInterfaceIdiom == .pad ? "NEREUS_IPAD_SHOTS" : "NEREUS_MAIN_SHOTS"
        if let directory = ProcessInfo.processInfo.environment[variable], !directory.isEmpty, let data = image.pngData() {
            let url = URL(fileURLWithPath: directory).appendingPathComponent("\(name).png")
            try data.write(to: url)
            print("Wrote \(url.path)")
        }
    }

    private func shoot(_ screen: Screen, rig: Rig) async throws {
        let iPad = UIDevice.current.userInterfaceIdiom == .pad
        let upright = Self.upright
        let size = screen.sideways ? CGSize(width: upright.height, height: upright.width) : upright
        let band = rig.main.band
        band.endpointId = 1
        band.receive(.context(try #require(BandFlagShotTests.context(centreHz: screen.centreHz))))
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: CGPoint(x: 0, y: screen.sideways ? 120 : 0), size: size)
        window.windowLevel = .alert + 1
        let root = TransverterShotRoot(model: rig.model, iPad: iPad, sheet: screen.sheet, columnMenu: screen.columnMenu,
                                       txPanelOpen: screen.txPanelOpen)
            .environment(\.horizontalSizeClass, iPad ? .regular : .compact)
            .preferredColorScheme(.dark)
        let host = ShotHosting.host(root)
        if screen.sideways {
            host.additionalSafeAreaInsets = iPad ? UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0)
                                                 : UIEdgeInsets(top: 0, left: 62, bottom: 21, right: 62)
        }
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let bandDraw = try await ShotWait.requireBandLaidOut(band, in: window)
        band.reset()
        BandFlagShotTests.feed(band, width: bandDraw.requestedPixels, lines: Int(size.height * 3))
        try await ShotWait.requireBandShown(band, in: window, after: bandDraw)
        for id in screen.shows {
            let found = await shown(id, in: window)
            #expect(found, "\(screen.name) does not show \(id)")
        }
        await ShotWait.laidOut(window)
        try write(window, screen.name)
    }
}

/// The app's root as `RootView` lays it out, with a sheet, a menu or the TX panel open.
private struct TransverterShotRoot: View {
    @ObservedObject var model: AppModel
    let iPad: Bool
    let sheet: OpenSheet?
    let columnMenu: BandColumnMenu?
    let txPanelOpen: Bool

    var body: some View {
        GeometryReader { proxy in
            VStack(spacing: 0) {
                MainScreen(app: model, main: model.main, txPanelOpen: txPanelOpen, sheet: sheet, columnMenu: columnMenu)
                TabBar(selection: .constant(.panadapter), sideways: proxy.size.width > proxy.size.height, iPad: iPad)
            }
        }
        .background(ChromeColours.bar.ignoresSafeArea())
    }
}
