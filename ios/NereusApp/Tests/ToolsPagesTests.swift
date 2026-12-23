// NereusSDR for iOS: the Tools tab's list and the Core's tool pages against a fake Core: order, tags, reads, writes, reasons
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// 2026-10-26: CW transmit, CWX opens its page and sends the Core's CW verbs
//   (R-CW-50). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
@testable import NereusSDR
import Testing

/// R-IOS-18, D41, D42, spec section 5.2 items 3 to 5: the Tools tab lists
/// the Core's tools in the desktop's order, marked where each runs, and
/// follows a new catalogue while it is open; each station tool page reads
/// and writes its owner at the Core (the transmit settings, PureSignal's
/// verbs, slice A's diversity, the station TCI server, the support bundle);
/// an older Core, a Core off the air or no Core leaves each control shown
/// and greyed with its reason; the support bundle writes files for the
/// share sheet and sends nothing anywhere itself.
@Suite("Tools pages", .serialized)
@MainActor
struct ToolsPagesTests {
    private let platform = TestPlatform()

    /// Every tool this app has a page for that the suite's ANAN-G2
    /// catalogue lists, in the desktop's order: all it offers, and TCI
    /// Server, which a Core without its own TCI server does not offer and
    /// the phone shows greyed, and the Rotor last, greyed until a rotor is
    /// set up at the Core.
    static let offeredIds = ["logbook", "spotHub", "freedvReporter", "txEqualizer", "pureSignal", "diversity", "cwx",
                             "catControl", "tciServer", "vaxAudio", "voiceKeyer", "recordings", "networkDiagnostics", "supportBundle",
                             "rotor"]

    /// The phone's list from that catalogue: the same tools. CAT Control
    /// opens from a Core that lets this app set up its CAT, and is greyed
    /// with its reason from one that does not.
    static let listedIds = ["logbook", "spotHub", "freedvReporter", "txEqualizer", "pureSignal", "diversity", "cwx",
                            "catControl", "tciServer", "vaxAudio", "voiceKeyer", "recordings", "networkDiagnostics", "supportBundle",
                            "rotor"]

    // MARK: The list

    @Test("the list is the Core's tools in the desktop's order, each marked Core or Both, greyed where not offered")
    func listFromCatalogue() async throws {
        let (model, station) = try await connected()
        let list = ToolListModel(mirror: model.mirror, catalogFeed: model.main.catalogFeed)
        try await deliverCatalogue(station, revision: 2)
        // The feed takes the new catalogue at once; the list reads it on the
        // main queue's next turn (ToolMirrorWatch.queue). Before that read
        // the list is the one built before any catalogue, with the same ids
        // and every Core tool greyed, so wait for TCI Server's reason, which
        // only this catalogue's read gives it.
        #expect(await settle {
            model.main.catalogFeed.revision == 2 && list.entries.map(\.id) == Self.listedIds
                && list.entries.first { $0.id == "tciServer" }?.reason == StationToolList.noTciServerReason
        })
        #expect(list.entries.map(\.title) == ["Logbook", "Spot Hub", "FreeDV Reporter", "TX Equalizer", "PureSignal",
                                              "Diversity", "CWX", "CAT Control", "TCI Server", "VAX Audio",
                                              "Voice Keyer", "Recordings", "Connection and performance", "Support Bundle",
                                              "Rotor"])
        #expect(list.entries.map(\.tag) == [.both, .both, .core, .core, .core, .core, .core, .core, .core, .core, .core,
                                            .core, .both, .both, .core])
        #expect(list.entries.allSatisfy { $0.page != nil })
        // This Core runs no TCI server of its own: TCI Server is greyed with the reason; the rest open.
        let tci = try #require(list.entries.first { $0.id == "tciServer" })
        #expect(!tci.enabled && tci.reason == StationToolList.noTciServerReason && tci.detail == tci.reason)
        #expect(list.entries.filter { !["tciServer", "catControl", "rotor"].contains($0.id) }.allSatisfy { $0.enabled })
        // CAT Control runs on the Core; this Core does not let this app set up its CAT: greyed with the reason.
        let cat = try #require(list.entries.first { $0.id == "catControl" })
        #expect(cat.page == .catControl && !cat.enabled && cat.reason == StationToolList.noStationCatReason)
        #expect(cat.detail == StationToolList.noStationCatReason)
        // No rotor is set up on this Core: the Rotor stays listed, greyed with that reason.
        let rotor = try #require(list.entries.first { $0.id == "rotor" })
        #expect(!rotor.enabled && rotor.reason == StationToolList.noRotorReason && rotor.page == .rotor)
        // CWX opens its page (R-CW-50); the Memory Manager is not built on the desktop: not listed (D41).
        let cwx = try #require(list.entries.first { $0.id == "cwx" })
        #expect(cwx.title == "CWX" && cwx.tag == .core && cwx.page == .cwx && cwx.enabled)
        #expect(cwx.detail == "Send CW from text and the Core's eight memories")
        #expect(!list.entries.contains { $0.id == "memoryManager" })
        await model.disconnect()
    }

    @Test("CAT Control opens from a Core that lets this app set up its CAT, with its own line")
    func catControlOpens() async throws {
        let (model, station) = try await connected(additions: [.stationCat])
        let list = ToolListModel(mirror: model.mirror, catalogFeed: model.main.catalogFeed)
        try await deliverCatalogue(station, revision: 2)
        #expect(await settle { list.entries.first { $0.id == "catControl" }?.enabled == true })
        let cat = try #require(list.entries.first { $0.id == "catControl" })
        #expect(cat.title == "CAT Control" && cat.tag == .core && cat.page == .catControl)
        #expect(cat.detail == "The Core's CAT channels for logging and digital-mode apps")
        await model.disconnect()
        #expect(await settle { list.entries.first { $0.id == "catControl" }?.reason == StationToolList.notConnectedReason })
    }

    @Test("a new catalogue while the tab is open changes the list; a tool this app lacks is greyed with its reason")
    func listFollowsCatalogue() async throws {
        let (model, station) = try await connected()
        let list = ToolListModel(mirror: model.mirror, catalogFeed: model.main.catalogFeed)
        try await deliverCatalogue(station, revision: 2)
        #expect(await settle { model.main.catalogFeed.revision == 2 && list.entries.map(\.id) == Self.listedIds })
        // The desktop builds the Memory Manager, and the Core stops offering PureSignal.
        try await deliverCatalogue(station, revision: 3) { tools in
            tools.map { tool in
                var tool = tool
                if tool["id"] as? String == "memoryManager" {
                    tool["offered"] = true
                }
                if tool["id"] as? String == "pureSignal" {
                    tool["offered"] = false
                }
                return tool
            }
        }
        #expect(await settle { list.entries.contains { $0.id == "memoryManager" } })
        #expect(list.entries.map(\.id) == ["logbook", "spotHub", "freedvReporter", "txEqualizer", "diversity", "cwx",
                                           "memoryManager", "catControl", "tciServer", "vaxAudio", "voiceKeyer", "recordings",
                                           "networkDiagnostics", "supportBundle", "rotor"])
        let memories = try #require(list.entries.first { $0.id == "memoryManager" })
        #expect(memories.title == "Memory Manager" && memories.tag == .core && memories.page == nil)
        #expect(memories.reason == StationToolList.unknownToolReason && !memories.enabled)
        // The Core goes away: its own tools grey with the reason; this phone's stay.
        await model.disconnect()
        #expect(await settle { list.entries.first { $0.id == "txEqualizer" }?.enabled == false })
        for entry in list.entries {
            if entry.page == nil {
                #expect(entry.reason == StationToolList.unknownToolReason, "\(entry.id)")
            } else if entry.tag == .core {
                #expect(entry.reason == StationToolList.notConnectedReason, "\(entry.id)")
            } else if entry.page != nil {
                #expect(entry.enabled, "\(entry.id)")
            }
        }
    }

    @Test("a tool the Core does not offer: hidden for absent hardware and unbuilt tools, greyed with its reason otherwise")
    func notOfferedTools() async throws {
        let (model, station) = try await connected()
        let list = ToolListModel(mirror: model.mirror, catalogFeed: model.main.catalogFeed)
        // The Hermes Lite 2's catalogue: no diversity receiver, no TCI server of the Core's own.
        try await deliverCatalogue(station, revision: 2, fixture: "catalog-hermes-lite-2")
        #expect(await settle { list.entries.map(\.id) == ["logbook", "spotHub", "freedvReporter", "txEqualizer", "pureSignal",
                                                          "cwx", "catControl", "tciServer", "vaxAudio", "voiceKeyer", "recordings",
                                                          "networkDiagnostics", "supportBundle", "rotor"] })
        #expect(list.entries.first { $0.id == "tciServer" }?.reason == StationToolList.noTciServerReason)
        // A headless Core with its own TCI server: VAX Audio greyed, TCI Server opens; no PureSignal on this radio.
        try await deliverCatalogue(station, revision: 3) { tools in
            tools.map { tool in
                var tool = tool
                switch tool["id"] as? String {
                case "vaxAudio"?, "pureSignal"?: tool["offered"] = false
                case "tciServer"?: tool["offered"] = true
                default: break
                }
                return tool
            }
        }
        #expect(await settle { list.entries.map(\.id) == ["logbook", "spotHub", "freedvReporter", "txEqualizer", "diversity",
                                                          "cwx", "catControl", "tciServer", "vaxAudio", "voiceKeyer", "recordings",
                                                          "networkDiagnostics", "supportBundle", "rotor"] })
        let vax = try #require(list.entries.first { $0.id == "vaxAudio" })
        #expect(!vax.enabled && vax.reason == StationToolList.noVaxReason && vax.page == .vaxAudio)
        #expect(list.entries.first { $0.id == "tciServer" }?.enabled == true)
        // The catalogue offers VAX Audio again while the tab is open: it opens.
        try await deliverCatalogue(station, revision: 4)
        #expect(await settle { list.entries.first { $0.id == "vaxAudio" }?.enabled == true })
        await model.disconnect()
    }

    @Test("a Core that leaves Connection and performance unoffered still gets it: this phone measures it")
    func performanceAlwaysOpens() throws {
        let tools = try JSONDecoder().decode([StationCatalog.Tool].self, from: Data("""
        [{"id":"networkDiagnostics","label":"Network Diagnostics","where":"both","offered":false},
         {"id":"spotHub","label":"Spot Hub","where":"both","offered":false}]
        """.utf8))
        let entries = StationToolList.entries(tools: tools, connected: true, olderCore: false)
        #expect(entries.map(\.id) == ["logbook", "networkDiagnostics", "spotHub", "voiceKeyer", "recordings", "rotor"])
        #expect(entries[0].enabled && entries[1].enabled)
        #expect(entries[2].reason == StationToolList.notOfferedReason)
    }

    @Test("before a Core lists its tools, this app's tools are listed; the Core's are greyed with the reason")
    func listWithoutCatalogue() throws {
        let away = StationToolList.entries(tools: nil, connected: false, olderCore: false)
        #expect(away.map(\.id) == Self.offeredIds)
        #expect(away.filter { $0.tag == .core }.allSatisfy { $0.reason == StationToolList.notConnectedReason })
        #expect(away.filter { $0.tag == .both }.allSatisfy { $0.enabled })
        let waiting = StationToolList.entries(tools: nil, connected: true, olderCore: false)
        #expect(waiting.filter { $0.tag == .core }.allSatisfy { $0.reason == StationToolList.notListedReason })
        let older = StationToolList.entries(tools: nil, connected: true, olderCore: true)
        #expect(older.filter { $0.tag == .core }.allSatisfy { $0.reason == StationToolList.olderCoreReason })
        #expect(older.first { $0.page == .performance }?.enabled == true)
        // A Core that leaves Connection and performance out still gets it: this phone measures it.
        let tools = try JSONDecoder().decode([StationCatalog.Tool].self, from: Data("""
        [{"id":"spotHub","label":"Spot Hub","where":"both","offered":true}]
        """.utf8))
        let bare = StationToolList.entries(tools: tools, connected: true, olderCore: false)
        #expect(bare.map(\.id) == ["logbook", "spotHub", "networkDiagnostics", "voiceKeyer", "recordings", "rotor"])
        // A Core that lists its tools without the rotor is older than it: the Rotor is greyed with that reason.
        #expect(bare.last?.reason == StationToolList.rotorOlderCoreReason && bare.last?.page == .rotor)
    }

    // MARK: TX Equalizer

    @Test("TX Equalizer reads the Core's transmit EQ and writes each change to it")
    func txEqualizer() async throws {
        let (model, station) = try await connected()
        let eq = TxEqualizerModel(mirror: model.mirror, transmit: model.main.transmit, commands: model.commands)
        #expect(await settle { eq.bands != nil && eq.editorReason == nil && eq.switchReason == nil })
        #expect(eq.enabled == false && eq.legacy == true && eq.preamp == 0)
        #expect(eq.bands == [-12, -12, -12, -1, 1, 4, 9, 12, -10, -10])
        #expect(eq.frequencies == [32, 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000])
        #expect(eq.size == 2048 && eq.minimumPhase == false && eq.cutoff == 0 && eq.window == 0 && !eq.hasCurve)
        eq.setEnabled(true)
        #expect(await answer(station, key: "transmit", "txEqEnabled") == .bool(true))
        #expect(await settle { eq.enabled == true })
        // One band's gain: the ten go together, held to the Core's range.
        eq.setBand(2, 40)
        #expect(await answer(station, key: "transmit", "txEqBandsJson") == .utf8("[-12,-12,15,-1,1,4,9,12,-10,-10]"))
        #expect(await settle { eq.bands?[2] == 15 })
        eq.setPreamp(-5)
        #expect(await answer(station, key: "transmit", "txEqPreamp") == .i64(-5))
        eq.setCutoff(1)
        #expect(await answer(station, key: "transmit", "txEqCtfmode") == .i64(1))
        eq.setWindow(1)
        #expect(await answer(station, key: "transmit", "txEqWintype") == .i64(1))
        eq.setMinimumPhase(true)
        #expect(await answer(station, key: "transmit", "txEqMp") == .bool(true))
        eq.setLegacy(false)
        #expect(await answer(station, key: "transmit", "txEqUseLegacy") == .bool(false))
        // A band's centre and the filter size, on the number pad.
        eq.openFrequencyPad(9)
        let pad = try #require(eq.pad)
        type(pad, "15000")
        async let entered = pad.enter()
        #expect(await answer(station, key: "transmit", "txEqFreqsJson")
                    == .utf8("[32,63,125,250,500,1000,2000,4000,8000,15000]"))
        #expect(await entered)
        eq.openSizePad()
        let size = try #require(eq.pad)
        type(size, "4096")
        async let sized = size.enter()
        // The Core refuses it: its words show, and the pad stays open.
        #expect(await answer(station, key: "transmit", "txEqNc", refuse: "Choose a filter size from 32 to 8192.")
                    == .i64(4096))
        #expect(await sized == false)
        #expect(eq.note == "Choose a filter size from 32 to 8192.")
        await model.disconnect()
        #expect(await settle { eq.editorReason == TxEqualizerModel.notConnectedReason })
    }

    @Test("TX Equalizer greys every setting on an older Core, on the air below version 13, and while another device holds transmit")
    func txEqualizerGreyed() async throws {
        let (older, oldStation) = try await connected(without: ["transmitSettingsVersion"])
        let eq = TxEqualizerModel(mirror: older.mirror, transmit: older.main.transmit, commands: older.commands)
        #expect(await settle { eq.bands != nil && eq.editorReason != nil })
        #expect(eq.editorReason == TransmitModel.settingsNotTakenText)
        #expect(eq.switchReason == TransmitModel.settingsNotTakenText)
        eq.setBand(0, 3)
        eq.setEnabled(true)
        #expect(!oldStation.messages.contains { message in
            if case .propertyWrite(let write) = message {
                return write.key == "transmit"
            }
            return false
        })
        await older.disconnect()

        let (model, station) = try await connected()
        let onAir = TxEqualizerModel(mirror: model.mirror, transmit: model.main.transmit, commands: model.commands)
        #expect(await settle { onAir.bands != nil && onAir.editorReason == nil })
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: try ordinal("RadioModel", "transmitting"), name: "transmitting", value: .bool(true)),
        ])))
        // At transmitSettingsVersion 13 and later every TX EQ control stays live on the air, as on the desktop.
        #expect(await settle { onAir.transmitting })
        #expect(onAir.takesOnAir && onAir.editorReason == nil && onAir.switchReason == nil)
        #expect(onAir.profileReason == nil && onAir.saveReason == nil)
        // Below 13 the Core takes none of them on the air: greyed, the profile menu and Save included.
        SetupDescribedPagesTests.withCapabilities(model, ["transmitSettingsVersion": .i64(12)])
        #expect(await settle { onAir.editorReason == TransmitModel.onAirText })
        #expect(!onAir.takesOnAir)
        #expect(onAir.switchReason == TransmitModel.onAirText && onAir.profileReason == TransmitModel.onAirText)
        #expect(onAir.saveReason == TransmitModel.onAirText)
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: try ordinal("RadioModel", "transmitting"), name: "transmitting", value: .bool(false)),
        ])))
        #expect(await settle { onAir.editorReason == nil })
        await model.disconnect()

        // Another device holding transmit: its words, at every version.
        let (heldApp, heldStation) = try await connected(additions: [.remoteTx])
        let held = TxEqualizerModel(mirror: heldApp.mirror, transmit: heldApp.main.transmit,
                                    commands: heldApp.commands)
        #expect(await settle { held.bands != nil && held.editorReason == nil })
        heldApp.main.transmit.thisDeviceId = TransmitScreenTests.thisDeviceId
        await heldStation.deliver(.objectCreate(LinkMessage.ObjectCreate(
            key: "txState", className: "TransmitState",
            properties: TransmitScreenTests.holder("ipad-1", short: "JJ\u{2019}s iPad", keyed: false))))
        let words = TxEqualizerModel.holderReason("JJ\u{2019}s iPad")
        #expect(await settle { held.editorReason == words })
        #expect(held.switchReason == words && held.profileReason == words && held.saveReason == words)
        await heldApp.disconnect()
    }

    @Test("a greyed choice row shows its chosen choice in grey, never in the glass of one that can be pressed")
    func greyedChoiceIsNotBlue() {
        typealias Choices = ToolPageParts.Choices
        let chosen = Choices.look(chosen: true, enabled: true)
        #expect(chosen.face == .glass && chosen.outline == nil && chosen.opacity == 1)
        #expect(chosen.text == workspaceForeground(.glass))
        let other = Choices.look(chosen: false, enabled: true)
        #expect(other.face == .raised && other.outline == nil && other.opacity == 1)
        let greyedChosen = Choices.look(chosen: true, enabled: false)
        let greyedOther = Choices.look(chosen: false, enabled: false)
        let blues = [WorkspacePalette.glassSelBorder, WorkspacePalette.glassSelBorderTop, WorkspacePalette.glassSelText]
        #expect(greyedChosen.face != .glass && !blues.contains(greyedChosen.outline ?? .clear))
        #expect(!blues.contains(greyedChosen.text))
        // Greyed like the rest of the row: raised at 40 percent, as any greyed
        // control, and still told apart from the others.
        #expect(greyedChosen.face == .raised && greyedOther.face == .raised)
        #expect(greyedChosen.opacity == WorkspacePalette.disabledOpacity
                && greyedOther.opacity == WorkspacePalette.disabledOpacity)
        #expect(greyedChosen.outline != greyedOther.outline && greyedChosen.text != greyedOther.text)
    }

    @Test("a greyed accessory choice and a greyed logging category keep their chosen one grey, as the choice rows do")
    func greyedChosenElsewhereIsNotBlue() {
        for enabled in [true, false] {
            for chosen in [true, false] {
                let rows = ToolPageParts.Choices.look(chosen: chosen, enabled: enabled)
                #expect(AccessoryChrome.ChoiceButton.look(lit: chosen, enabled: enabled) == rows)
                #expect(SupportBundlePage.CategoryButton.look(isOn: chosen, enabled: enabled) == rows)
            }
        }
        let greyed = AccessoryChrome.ChoiceButton.look(lit: true, enabled: false)
        #expect(greyed.face != .glass && greyed.text != workspaceForeground(.glass))
        let greyedCategory = SupportBundlePage.CategoryButton.look(isOn: true, enabled: false)
        #expect(greyedCategory.face != .glass)
    }

    // MARK: PureSignal

    @Test("PureSignal turns on and off with the Core's verbs and shows its status; calibration stays at the Core")
    func pureSignal() async throws {
        let (model, station) = try await connected()
        let ps = PureSignalModel(mirror: model.mirror, transmit: model.main.transmit,
                                 catalogFeed: model.main.catalogFeed)
        #expect(await settle { ps.available && ps.onReason == nil })
        #expect(!ps.on && ps.radioHasIt)
        ps.set(on: true)
        #expect(await answerCommand(station, "ps3.automatic")?.args.isEmpty == true)
        await station.deliver(.delta(LinkMessage.Delta(key: "pureSignalSettings", properties: [
            .init(ordinal: 0, name: "autoCalEnabled", value: .bool(true)),
        ])))
        #expect(await settle { ps.on })
        let status = """
        {"schema":1,"psEnabled":true,"mox":true,"engineState":3,"feedbackLevel":180,\
        "successfulCalibrations":4,"attemptedCalibrations":6,"correctionsApplied":true}
        """
        await station.deliver(.delta(LinkMessage.Delta(key: "pureSignal", properties: [
            .init(ordinal: 3, name: "statusJson", value: .utf8(status)),
        ])))
        #expect(await settle { ps.status?.feedbackLevel == 180 })
        #expect(ps.status?.calibrating == true && ps.status?.hearingFeedback == true)
        #expect(ps.stateText == "Calibrating")
        ps.set(on: false)
        #expect(await answerCommand(station, "ps3.off") != nil)
        await station.deliver(.delta(LinkMessage.Delta(key: "pureSignalSettings", properties: [
            .init(ordinal: 0, name: "autoCalEnabled", value: .bool(false)),
        ])))
        #expect(await settle { !ps.on })
        // Nothing here asks for a single calibration, a saved correction or the two-tone test.
        #expect(!station.messages.contains { message in
            guard let invoke = AccessoryPagesTests.invoke(message) else {
                return false
            }
            return ["ps3.single", "ps3.applyCurrent", "ps3.twoTone", "ps3.saveCorrection",
                    "ps3.restoreCorrection"].contains(invoke.verb)
        })
        // The Core's words for a failed action show.
        await station.deliver(.delta(LinkMessage.Delta(key: "pureSignal", properties: [
            .init(ordinal: 4, name: "lastActionError", value: .utf8("PureSignal is unavailable until the radio is ready.")),
        ])))
        #expect(await settle { ps.actionError == "PureSignal is unavailable until the radio is ready." })
        await model.disconnect()
        #expect(await settle { ps.onReason == PureSignalModel.notConnectedReason && ps.status == nil })
    }

    @Test("PureSignal is greyed on an older Core, and a radio without it shows no controls")
    func pureSignalGreyed() async throws {
        let (older, _) = try await connected(without: ["psAlgorithmVersion"])
        let ps = PureSignalModel(mirror: older.mirror, transmit: older.main.transmit,
                                 catalogFeed: older.main.catalogFeed)
        #expect(await settle { ps.onReason == TransmitModel.psaNotOfferedText })
        await older.disconnect()

        let (model, station) = try await connected()
        let none = PureSignalModel(mirror: model.mirror, transmit: model.main.transmit,
                                   catalogFeed: model.main.catalogFeed)
        try await deliverCatalogue(station, revision: 2, board: ["pureSignal": false])
        #expect(await settle { !none.radioHasIt })
        await model.disconnect()
    }

    // MARK: Diversity

    @Test("Diversity writes slice A's diversity, and this phone's memories store and recall its phase and gain")
    func diversity() async throws {
        let defaults = try #require(UserDefaults(suiteName: "ToolsPagesTests-\(UUID().uuidString)"))
        let phone = PhoneSettings(defaults: defaults)
        let (model, station) = try await connected(phone: phone)
        let diversity = DiversityModel(mirror: model.mirror, phone: phone)
        #expect(await settle { diversity.reason == nil && diversity.sliceKey == "slice:0" })
        #expect(diversity.enabled == false && diversity.phaseDeg == 0 && diversity.gainDb == 0 && diversity.band == 5)
        diversity.setEnabled(true)
        #expect(await answer(station, key: "slice:0", "diversityEnabled") == .bool(true))
        diversity.setPhase(123.46)
        #expect(await answer(station, key: "slice:0", "diversityPhaseDeg") == .f64(123.5))
        diversity.setGain(-30)
        #expect(await answer(station, key: "slice:0", "diversityGainDb") == .f64(-20))
        #expect(await settle { diversity.phaseDeg == 123.5 && diversity.gainDb == -20 })
        // Store into M3, then move away and recall it.
        diversity.storing = true
        diversity.tapMemory(2)
        #expect(!diversity.storing)
        #expect(diversity.memories[2] == DiversityModel.Memory(phaseDeg: 123.5, gainDb: -20))
        #expect(phone.string(DiversityModel.memoryKey(band: 5, 2), default: "") == "123.5,-20.0")
        diversity.setPhase(0)
        #expect(await answer(station, key: "slice:0", "diversityPhaseDeg") == .f64(0))
        #expect(await settle { diversity.phaseDeg == 0 })
        diversity.tapMemory(2)
        #expect(await answer(station, key: "slice:0", "diversityPhaseDeg") == .f64(123.5))
        #expect(await answer(station, key: "slice:0", "diversityGainDb") == .f64(-20))
        // PureSignal calibrating on the air: the Core holds diversity, and the page says so.
        await station.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: try ordinal("SliceModel", "psPaused"), name: "psPaused", value: .bool(true)),
        ])))
        #expect(await settle { diversity.paused })
        await model.disconnect()
        #expect(await settle { diversity.reason == DiversityModel.notConnectedReason })
        let before = station.messages.count
        diversity.setEnabled(false)
        #expect(station.messages.count == before)
    }

    // MARK: TCI Server

    @Test("TCI Server shows the Core's switch, port and apps, changes them and closes an app")
    func tciServer() async throws {
        let (model, station) = try await connected(additions: [.spots, .stationTci])
        let tci = TciServerModel(mirror: model.mirror, commands: model.commands, records: model.records)
        #expect(await settle { tci.reason == TciServerModel.noServerReason })
        try await station.deliverStationTci(.board)
        #expect(await settle { tci.reason == nil && tci.enabled == true })
        #expect(tci.port == 50001 && tci.listening && tci.stationAddress == "192.0.2.10")
        #expect(tci.stateText == "Listening on port 50001")
        // The apps are asked for only while the page shows.
        #expect(!station.messages.contains { AccessoryPagesTests.invoke($0)?.verb == "records.subscribe"
                && AccessoryPagesTests.invoke($0)?.args.first?.value == .utf8("tciClients") })
        tci.setOpen(true)
        #expect(await settle { tci.clients.count == 2 })
        #expect(tci.clients.map(\.name) == ["WSJT-X", "RF2K-S"])
        #expect(tci.clients.first?.subscriptions == ["audio", "sensors"])
        tci.setEnabled(false)
        #expect(await settle { tci.enabled == false })
        let set = try #require(await sent(station, "setStationTci"))
        #expect(set == [.init(name: "enabled", value: .bool(false)), .init(name: "port", value: .i64(50001))])
        tci.openPortPad()
        let pad = try #require(tci.pad)
        type(pad, "50555")
        #expect(await pad.enter())
        #expect(await settle { tci.port == 50555 })
        tci.disconnect(try #require(tci.clients.first))
        #expect(await settle { tci.clients.map(\.id) == ["2"] })
        station.refuseNext("disconnectStationTciClient", reason: "The radio is on the air. Try again when it stops.")
        tci.disconnect(try #require(tci.clients.first))
        #expect(await settle { tci.note == "The radio is on the air. Try again when it stops." })
        tci.setOpen(false)
        #expect(await settle { tci.clients.isEmpty })
        await model.disconnect()
        #expect(await settle { tci.reason == TciServerModel.notConnectedReason })
    }

    @Test("TCI Server's port pad keeps the Core's switch as it is now, a wordless refusal still says so, and on the air Disconnect waits")
    func tciServerChangesBehindAPad() async throws {
        let (model, station) = try await connected(additions: [.spots, .stationTci])
        let tci = TciServerModel(mirror: model.mirror, commands: model.commands, records: model.records)
        try await station.deliverStationTci(.board)
        tci.setOpen(true)
        #expect(await settle { tci.enabled == true && tci.clients.count == 2 })
        // The pad opens with the server on; it is turned off before Enter.
        tci.openPortPad()
        let pad = try #require(tci.pad)
        tci.setEnabled(false)
        #expect(await settle { tci.enabled == false && !tci.sending })
        type(pad, "50555")
        #expect(await pad.enter())
        #expect(await settle { tci.port == 50555 })
        let moved = station.messages.compactMap(AccessoryPagesTests.invoke).last { $0.verb == "setStationTci" }
        #expect(moved?.args == [.init(name: "enabled", value: .bool(false)), .init(name: "port", value: .i64(50555))])
        #expect(tci.enabled == false)
        // A refusal the Core gave no words for still shows.
        station.refuseNext("disconnectStationTciClient", reason: "")
        tci.disconnect(try #require(tci.clients.first))
        #expect(await settle { tci.note == BandSlicesModel.refusedText })
        // On the air the Core refuses a disconnect: the page says why and sends nothing.
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: try ordinal("RadioModel", "transmitting"), name: "transmitting", value: .bool(true)),
        ])))
        #expect(await settle { tci.optionsReason == TciServerModel.onAirReason })
        #expect(tci.disconnectReason == TciServerModel.onAirReason)
        tci.disconnect(try #require(tci.clients.first))
        #expect(tci.note == TciServerModel.onAirReason)
        await model.disconnect()
    }

    @Test("TCI Server is greyed with its reason on a Core without a TCI server, and sends nothing")
    func tciServerOlderCore() async throws {
        let (model, station) = try await connected()
        let tci = TciServerModel(mirror: model.mirror, commands: model.commands, records: model.records)
        tci.setOpen(true)
        #expect(await settle { tci.reason == TciServerModel.noServerReason })
        #expect(tci.clientsReason == TciServerModel.noServerReason && tci.enabled == nil)
        tci.setEnabled(true)
        tci.openPortPad()
        #expect(tci.pad == nil)
        #expect(!station.messages.contains { AccessoryPagesTests.invoke($0)?.verb == "setStationTci" })
        await model.disconnect()
    }

    @Test("TCI Server's four options read from the Core, change whole through its verb and grey on the air")
    func tciOptions() async throws {
        let (model, station) = try await connected(additions: [.spots, .stationTci])
        let tci = TciServerModel(mirror: model.mirror, commands: model.commands, records: model.records)
        #expect(await settle { tci.optionsReason == TciServerModel.noServerReason })
        #expect(tci.options == nil)
        try await station.deliverStationTci(.board)
        #expect(await settle { tci.optionsReason == nil && tci.options != nil })
        #expect(tci.options == StationTciOptions(emulateExpertSdr3: true, emulateSunSdr2Pro: true, cwluBecomesCw: false,
                                                 sendInitialState: true))
        #expect(TciServerModel.optionRows.map(\.title) == ["Emulate ExpertSDR3 protocol", "Emulate SunSDR2 PRO device",
                                                            "CWL/CWU becomes CW", "Send initial state on connect"])
        // One option changes; all four go, in the verb's order, and the Core's copy follows.
        tci.setOption(\.cwluBecomesCw, true)
        #expect(tci.options?.cwluBecomesCw == true)
        let sent = try #require(await sent(station, "setStationTciOptions"))
        #expect(sent == [.init(name: "emulateExpertSdr3", value: .bool(true)),
                         .init(name: "emulateSunSdr2Pro", value: .bool(true)),
                         .init(name: "cwluBecomesCw", value: .bool(true)),
                         .init(name: "sendInitialState", value: .bool(true))])
        #expect(await settle { model.mirror.object("stationTci")?["cwluBecomesCw"] == .bool(true) })
        #expect(tci.options?.cwluBecomesCw == true)
        // A refusal shows the Core's words and its options again.
        station.refuseNext("setStationTciOptions", reason: "The radio is on the air. Try again when it stops.")
        tci.setOption(\.sendInitialState, false)
        #expect(await settle { tci.note == "The radio is on the air. Try again when it stops." })
        #expect(await settle { tci.options?.sendInitialState == true })
        // On the air the options grey with the reason, and nothing is sent.
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: try ordinal("RadioModel", "transmitting"), name: "transmitting", value: .bool(true)),
        ])))
        #expect(await settle { tci.optionsReason == TciServerModel.onAirReason })
        let before = station.messages.filter { AccessoryPagesTests.invoke($0)?.verb == "setStationTciOptions" }.count
        tci.setOption(\.emulateExpertSdr3, false)
        #expect(tci.options?.emulateExpertSdr3 == true)
        #expect(station.messages.filter { AccessoryPagesTests.invoke($0)?.verb == "setStationTciOptions" }.count
                    == before)
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: try ordinal("RadioModel", "transmitting"), name: "transmitting", value: .bool(false)),
        ])))
        #expect(await settle { tci.optionsReason == nil })
        await model.disconnect()
        #expect(await settle { tci.optionsReason == TciServerModel.notConnectedReason && tci.options == nil })
    }

    // MARK: CAT Control

    @Test("CAT Control waits for the Core's CAT, greys on an older Core and when the Core goes away")
    func catReasons() async throws {
        let (older, olderModel, olderStation) = try await catModel([])
        #expect(await settle { older.reason == CatControlModel.olderCoreReason })
        #expect(older.logReason == CatControlModel.olderCoreReason && older.global == nil)
        older.change(1) { $0.tcpEnabled = false }
        older.test("FA;")
        #expect(older.tests.isEmpty)
        #expect(catInvokes(olderStation, StationCat.setChannelVerb).isEmpty)
        await olderModel.disconnect()
        #expect(await settle { older.reason == CatControlModel.notConnectedReason })

        let (cat, model, station) = try await catModel()
        #expect(await settle { cat.reason == CatControlModel.waitingReason })
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil && cat.global != nil })
        #expect(cat.channel(1).config.tcpEnabled && cat.channel(2).config.serialEnabled)
        #expect(cat.summary(1) == "Listening · TCP clients: 2 · /dev/ttys004")
        #expect(cat.summary(2) == "Listening · Serial: Listening")
        #expect(cat.summary(4) == "Disabled")
        #expect(cat.tcpStatus(1) == "TCP: Listening · Bound: 127.0.0.1:13013 · Clients: 2")
        #expect(cat.ptyStatus(1) == "/dev/ttys004" && cat.ptyStatus(4) == "PTY: Stopped")
        #expect(cat.ptyDialectLine(1) == "CAT 1 PTY uses Kenwood and ZZ commands on the Core's computer.")
        #expect(cat.pttState == "Disabled")
        await model.disconnect()
        #expect(await settle { cat.reason == CatControlModel.notConnectedReason && cat.global == nil })
        cat.change(4) { $0.tcpEnabled = true }
        #expect(catInvokes(station, StationCat.setChannelVerb).isEmpty)
    }

    @Test("a CAT channel's switch and port go to the Core as the whole channel, and the page follows")
    func catChannelWrites() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil })
        cat.change(4) { $0.tcpEnabled = true }
        // Shown at once, before the Core answers.
        #expect(cat.channel(4).config.tcpEnabled)
        let switched = try #require(await sent(station, StationCat.setChannelVerb))
        #expect(switched.first == .init(name: "channel", value: .i64(4)))
        let config = try #require(Self.catConfig(switched))
        #expect(config["tcpEnabled"] == .bool(true) && config["tcpPort"] == .number(13016))
        #expect(config["primaryRebind"] == .bool(false) && config["secondaryRebind"] == .bool(false))
        #expect(config["tcpBindAddress"] == .string("127.0.0.1") && config["serialBaud"] == .number(115200))
        #expect(await settle { cat.channel(4).status.tcp == "Listening" })
        cat.openPortPad(4, .tcp)
        let pad = try #require(cat.pad)
        type(pad, "13100")
        #expect(await pad.enter())
        #expect(await settle { cat.channel(4).status.tcpBoundPort == 13100 })
        let moved = try #require(Self.catConfig(catInvokes(station, StationCat.setChannelVerb).last))
        #expect(moved["tcpPort"] == .number(13100) && moved["tcpEnabled"] == .bool(true))
        // Two changes in a row: the second carries the first.
        cat.change(4) { $0.serialBaud = 9600 }
        cat.change(4) { $0.serialParity = "Odd" }
        #expect(await settle { catInvokes(station, StationCat.setChannelVerb).count == 4 })
        let last = try #require(Self.catConfig(catInvokes(station, StationCat.setChannelVerb).last))
        #expect(last["serialBaud"] == .number(9600) && last["serialParity"] == .string("Odd"))
        #expect(await settle { cat.channel(4).config.serialParity == "Odd" && cat.channel(4).config.serialBaud == 9600 })
        await model.disconnect()
    }

    @Test("picking a slice for a CAT channel binds it again, and a closed slice says so")
    func catSliceRebind() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil && !cat.sliceIds.isEmpty })
        // CAT 3 was bound to a slice that was closed.
        #expect(cat.sliceProblem(3, .a) == CatControlModel.closedSliceReason)
        #expect(cat.sliceSelected(3, .a) == "closed:5")
        let closed = try #require(cat.sliceChoices(3, .a).first { $0.value == "closed:5" })
        #expect(!closed.enabled && closed.label == "Slice F, closed")
        #expect(cat.sliceChoices(3, .b).first?.label == "None" && cat.sliceSelected(3, .b) == "none")
        #expect(cat.sliceSelected(1, .a) == "slice:0" && cat.sliceProblem(1, .a) == nil)
        let slice = try #require(cat.sliceIds.first)
        cat.pickSlice(3, .a, "slice:\(slice)")
        let config = try #require(Self.catConfig(await sent(station, StationCat.setChannelVerb)))
        #expect(config["primarySliceId"] == .number(Double(slice)))
        #expect(config["primaryRebind"] == .bool(true) && config["secondaryRebind"] == .bool(false))
        #expect(await settle { cat.sliceProblem(3, .a) == nil && cat.sliceSelected(3, .a) == "slice:\(slice)" })
        // None unbinds without the flag; the closed one sends nothing.
        cat.pickSlice(1, .b, "none")
        #expect(await settle { catInvokes(station, StationCat.setChannelVerb).count == 2 })
        let none = try #require(Self.catConfig(catInvokes(station, StationCat.setChannelVerb).last))
        #expect(none["secondarySliceId"] == .number(-1) && none["secondaryRebind"] == .bool(false))
        cat.pickSlice(3, .a, "closed:5")
        #expect(catInvokes(station, StationCat.setChannelVerb).count == 2)
        await model.disconnect()
    }

    @Test("a CAT option goes to the Core with every shared setting; a refusal shows the Core's words and its value")
    func catGlobalAndRefusal() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.global != nil })
        cat.changeGlobal { $0.rigIdentity = "TS-480" }
        #expect(cat.global?.rigIdentity == "TS-480")
        let sent = try #require(await sent(station, StationCat.setGlobalVerb))
        #expect(sent.map(\.name) == ["config"])
        let config = try #require(Self.catConfig(sent))
        #expect(config["rigIdentity"] == .string("TS-480") && config["sendWelcome"] == .bool(true))
        #expect(config["rttyDiguHz"] == .number(2125) && config["pttDeviceSource"] == .string("None"))
        #expect(await settle {
            StationCat(values: model.mirror.object(StationCat.objectKey)?.values ?? [:]).global.config.rigIdentity
                == "TS-480"
        })
        cat.changeGlobal { $0.pttEnabled = true }
        #expect(await settle { cat.pttState == "Armed" })
        cat.openRttyPad(digu: false)
        let pad = try #require(cat.pad)
        type(pad, "1275")
        #expect(await pad.enter())
        #expect(await settle { cat.global?.rttyDiglHz == 1275 })
        // A refused channel change: the Core's words, and its own value again.
        station.refuseNext(StationCat.setChannelVerb, reason: FakeStation.catChannelRefusedReason)
        cat.change(4) { $0.rigctldEnabled = true }
        #expect(cat.channel(4).config.rigctldEnabled)
        #expect(await settle { cat.note(.channel(4)) == FakeStation.catChannelRefusedReason })
        #expect(await settle { !cat.channel(4).config.rigctldEnabled })
        // A refusal without words still says so; an accepted change clears the words.
        station.refuseNext(StationCat.setGlobalVerb, reason: "")
        cat.changeGlobal { $0.sendWelcome = false }
        #expect(await settle { cat.note(.global) == CatControlModel.refusedText })
        #expect(await settle { cat.global?.sendWelcome == true })
        cat.change(4) { $0.rigctldEnabled = true }
        #expect(await settle { cat.note(.channel(4)) == nil && cat.channel(4).status.rigctld == "Listening" })
        await model.disconnect()
    }

    @Test("the CAT tester shows each reply by its own test, and two quick tests both answer")
    func catTester() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil })
        cat.test("FA;")
        cat.testChannel = 2
        cat.test("ID;")
        #expect(cat.tests.map(\.command) == ["ID;", "FA;"])
        #expect(await settle { cat.tests.allSatisfy { $0.answer != nil } })
        #expect(cat.tests.map(\.answer) == ["ID019;", "FA00014074000;"])
        #expect(cat.tests.map(\.channel) == [2, 1])
        #expect(cat.tests.allSatisfy { $0.kind == .reply })
        let sent = catInvokes(station, StationCat.testVerb)
        #expect(sent.count == 2)
        #expect(Array(sent.first?.dropFirst() ?? []) == [.init(name: "channel", value: .i64(1)),
                                                         .init(name: "command", value: .utf8("FA;"))])
        // Request ids rise from this phone's clock, as the desktop seeds its
        // own, so two devices do not name their tests alike in lastTest.
        guard case .i64(let first)? = sent.first?.first?.value, case .i64(let second)? = sent.last?.first?.value else {
            Issue.record("the tests carry no request id")
            return
        }
        #expect(sent.first?.first?.name == "requestId" && second == first + 1)
        #expect(first > Int64(Date().timeIntervalSince1970 - 3600) * 1_000_000)
        // The Core answers a transmit command with "?;".
        cat.test("TX;")
        #expect(await settle { cat.tests.first?.answer == "?;" })
        station.refuseNext(StationCat.testVerb, reason: FakeStation.catNotUnderstoodReason)
        cat.test("FB;")
        #expect(await settle { cat.tests.first?.answer == FakeStation.catNotUnderstoodReason })
        #expect(cat.tests.first?.refused == true && cat.tests.first?.kind == .refused)
        #expect(CatControlModel.escaped("A\r\\") == "A\\x0d\\x5c")
        await model.disconnect()
    }

    @Test("a CAT test the Core does not answer says so as a note, not as the radio's reply")
    func catTesterUnanswered() async throws {
        let (cat, model, station) = try await catModel(timeout: .milliseconds(400))
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil })
        station.answerNextCat(StationCat.testVerb, with: .unanswered)
        cat.test("FA;")
        #expect(await settle { cat.tests.first?.answer == CatControlModel.unansweredText })
        #expect(cat.tests.first?.kind == .note && cat.tests.first?.refused == false)
        await model.disconnect()
    }

    @Test("a CAT change refused while a newer one waits keeps the newer shown; no answer lets it go and says so; a later one settles")
    func catSendPaths() async throws {
        let (cat, model, station) = try await catModel(timeout: .milliseconds(600))
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil })
        station.refuseNext(StationCat.setChannelVerb, reason: FakeStation.catChannelRefusedReason)
        station.answerNextCat(StationCat.setChannelVerb, with: .unanswered)
        cat.change(4) { $0.tcpEnabled = true }
        cat.change(4) { $0.tcpPort = 13100 }
        // The first is refused while the second is on its way: the second stays shown.
        #expect(await settle { cat.note(.channel(4)) == FakeStation.catChannelRefusedReason })
        #expect(cat.channel(4).config.tcpEnabled && cat.channel(4).config.tcpPort == 13100)
        #expect(catInvokes(station, StationCat.setChannelVerb).count == 2)
        // No answer to the second: the Core's value again, and the words say so.
        #expect(await settle { cat.note(.channel(4)) == PropertyWriteOutcome.notConfirmed.reason })
        #expect(!cat.channel(4).config.tcpEnabled && cat.channel(4).config.tcpPort == 13016)
        // A later change the Core keeps settles on its value, and the words go.
        cat.change(4) { $0.tcpEnabled = true }
        #expect(await settle { cat.note(.channel(4)) == nil && cat.channel(4).status.tcp == "Listening" })
        #expect(cat.channel(4).config.tcpEnabled && cat.channel(4).config.tcpPort == 13016)
        await model.disconnect()
    }

    @Test("a CAT change the Core accepts but has not applied stays shown until that channel changes, its status included")
    func catHeldUntilChannelChanges() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil })
        station.answerNextCat(StationCat.setChannelVerb, with: .acceptedUnchanged)
        cat.change(4) { $0.tcpEnabled = true }
        #expect(await settle { catInvokes(station, StationCat.setChannelVerb).count == 1 })
        try await Task.sleep(for: .milliseconds(200))
        #expect(cat.channel(4).config.tcpEnabled && cat.note(.channel(4)) == nil)
        // Another channel's change leaves it shown.
        var scene = FakeStation.SceneCat.board
        if case .object(var status)? = scene.channels[0]["status"] {
            status["tcpClients"] = .number(3)
            scene.channels[0]["status"] = .object(status)
        }
        try await station.deliverStationCat(scene)
        #expect(await settle { cat.channel(1).status.tcpClients == 3 })
        #expect(cat.channel(4).config.tcpEnabled)
        // A change to CAT 4's status alone: the Core's value shows again.
        scene.channels[3] = FakeStation.catChannel(4, config: [:], status: ["state": .string("Error")])
        try await station.deliverStationCat(scene)
        #expect(await settle { cat.channel(4).status.state == "Error" })
        #expect(!cat.channel(4).config.tcpEnabled)
        await model.disconnect()
    }

    @Test("picking the CAT choice already shown sends nothing")
    func catSamePickSendsNothing() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil && !cat.sliceIds.isEmpty })
        #expect(cat.sliceSelected(1, .a) == "slice:0")
        cat.pickSlice(1, .a, "slice:0")
        cat.pickSlice(4, .b, "none")
        cat.change(4) { $0.tcpEnabled = false }
        cat.changeGlobal { $0.sendWelcome = true }
        // A real change after them is the first to reach the Core.
        cat.change(4) { $0.serialBaud = 9600 }
        cat.changeGlobal { $0.rigIdentity = "TS-480" }
        #expect(await settle { catInvokes(station, StationCat.setGlobalVerb).count == 1 })
        let channels = catInvokes(station, StationCat.setChannelVerb)
        #expect(channels.count == 1)
        #expect(Self.catConfig(channels.first)?["serialBaud"] == .number(9600))
        await model.disconnect()
    }

    @Test("losing the Core lets go of CAT changes and their words, and asks it for nothing")
    func catDisconnect() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil })
        station.refuseNext(StationCat.setChannelVerb, reason: FakeStation.catChannelRefusedReason)
        cat.change(1) { $0.serialBaud = 9600 }
        #expect(await settle { cat.note(.channel(1)) == FakeStation.catChannelRefusedReason })
        station.answerNextCat(StationCat.setChannelVerb, with: .unanswered)
        cat.change(4) { $0.tcpEnabled = true }
        #expect(await settle { catInvokes(station, StationCat.setChannelVerb).count == 2 })
        #expect(cat.channel(4).config.tcpEnabled)
        await station.dropLink()
        #expect(await settle { cat.reason == CatControlModel.notConnectedReason })
        #expect(cat.note(.channel(1)) == nil && cat.note(.channel(4)) == nil)
        cat.setOpen(.channel(2), true)
        cat.setOpen(.ptt, true)
        #expect(catInvokes(station, StationCat.refreshDevicesVerb).isEmpty)
        cat.setOpen(.channel(2), false)
        cat.setOpen(.ptt, false)
        // Back: the Core's values, with nothing held from before. The model
        // still says connected for a moment after the mirror has lost the
        // link, so this waits for the new session's whole state as well.
        #expect(await settle(seconds: 60) { model.connection == .connected && model.mirror.isSnapshotComplete })
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil && cat.global != nil })
        #expect(!cat.channel(4).config.tcpEnabled && cat.note(.channel(4)) == nil && cat.note(.channel(1)) == nil)
        await model.disconnect()
        #expect(await settle { cat.reason == CatControlModel.notConnectedReason })
        cat.setOpen(.channel(3), true)
        #expect(catInvokes(station, StationCat.refreshDevicesVerb).isEmpty)
    }

    @Test("the Tools tab makes CAT Control's model once as its pages open, keeps it across them, and lets it go when they close")
    func catHolder() async throws {
        let (model, _) = try await connected(additions: [.stationCat])
        var made = 0
        let make = {
            made += 1
            return CatControlModel(mirror: model.mirror, commands: model.commands, records: model.records)
        }
        let closed = CatControlHolder(make: make)
        #expect(closed.model == nil && made == 0)
        let holder = CatControlHolder(route: [.catControl], make: make)
        #expect(holder.model != nil && made == 1)
        weak var first = holder.model
        holder.follow([.catControl, .catControlPage(.test)])
        holder.follow([.catControl, .catControlPage(.test), .catControlPage(.options)])
        holder.follow([.catControl])
        #expect(holder.model === first && made == 1)
        first?.setOpen(.test, true)
        first?.setOpen(.test, false)
        holder.follow([.performance])
        #expect(holder.model == nil)
        #expect(await settle { first == nil })
        holder.follow([.catControl])
        #expect(holder.model != nil && made == 2)
        await model.disconnect()
    }

    @Test("the CAT log is asked for only while Test and log is open, fills from the Core's lines, filters, pauses and clears")
    func catLog() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil && cat.logReason == nil })
        cat.setOpen(.options, true)
        try await Task.sleep(for: .milliseconds(100))
        #expect(!station.messages.contains { Self.asksFor($0, StationCat.logStream) })
        cat.setOpen(.test, true)
        #expect(await settle { cat.logLines.count == 4 })
        #expect(station.messages.contains { Self.asksFor($0, StationCat.logStream) })
        #expect(CatControlModel.lineText(cat.logLines[0]) == "CAT1 in   FA;")
        #expect(CatControlModel.lineText(cat.logLines[1]) == "CAT1 out  FA00014074000;")
        // The desktop's line, with the byte count and the bytes in hex.
        #expect(CatControlModel.lineText(cat.logLines[0], bytes: true) == "CAT1 in bytes=3  FA;  [hex 46 41 3b]")
        #expect(CatControlModel.lineText(cat.logLines[1], bytes: true)
                    == "CAT1 out bytes=14  FA00014074000;  [hex 46 41 30 30 30 31 34 30 37 34 30 30 30 3b]")
        // Follow newest keeps the newest line in view.
        #expect(cat.followNewest && cat.scrollTarget == cat.logLines.last?.id)
        cat.setLogFilter(.received)
        #expect(cat.logLines.map(\.text) == ["FA;", "ZZFB;"])
        cat.setLogFilter(.sent)
        #expect(cat.logLines.map(\.text) == ["FA00014074000;", "ZZFB00014076000;"])
        cat.setLogFilter(.all)
        // A line with no time shows the time it arrived, as the desktop's window does.
        await station.deliverCatLog([FakeStation.LogLine(channel: 3, inbound: true, text: "IF;", timeMs: 0)])
        #expect(await settle { cat.logLines.last?.text == "IF;" })
        let clock = DateFormatter()
        clock.dateFormat = "HH:mm:ss.SSS"
        #expect(cat.logLines.last?.time != clock.string(from: Date(timeIntervalSince1970: 0)))
        #expect(cat.logLines.last?.time.count == 12)
        // Follow newest off: the view stays where it was.
        cat.followNewest = false
        let kept = cat.scrollTarget
        await station.deliverCatLog([FakeStation.LogLine(channel: 3, inbound: false, text: "IF0;", timeMs: 5)])
        #expect(await settle { cat.logLines.last?.text == "IF0;" })
        #expect(cat.scrollTarget == kept && kept != cat.logLines.last?.id)
        cat.followNewest = true
        #expect(cat.scrollTarget == cat.logLines.last?.id)
        // Paused, new lines are dropped; Resume starts with what comes next.
        cat.setPaused(true)
        await station.deliverCatLog([FakeStation.LogLine(channel: 3, inbound: false, text: "IF00014074000;", timeMs: 6)])
        #expect(await settle { model.records.records(StationCat.logStream).count == 7 })
        #expect(cat.logLines.count == 6)
        cat.setPaused(false)
        #expect(cat.logLines.count == 6)
        await station.deliverCatLog([FakeStation.LogLine(channel: 3, inbound: true, text: "MD;", timeMs: 7)])
        #expect(await settle { cat.logLines.last?.text == "MD;" })
        #expect(cat.logLines.count == 7)
        #expect(!cat.logLines.contains { $0.text == "IF00014074000;" })
        // A channel's change of state is a diagnostic line, as the desktop's window writes it.
        cat.change(4) { $0.tcpEnabled = true }
        #expect(await settle { cat.logLines.contains { $0.text == "CAT4 TCP: Listening" } })
        #expect(cat.logLines.contains { $0.text == "CAT4 state: Listening" })
        cat.setLogFilter(.diagnostics)
        #expect(!cat.logLines.isEmpty && cat.logLines.allSatisfy { $0.kind == .diagnostic })
        #expect(CatControlModel.lineText(cat.logLines[0], bytes: true) == cat.logLines[0].text)
        cat.changeGlobal { $0.pttEnabled = true }
        #expect(await settle { cat.logLines.last?.text == "PTT: Armed" })
        cat.setLogFilter(.all)
        // Clear empties the log; the Core's lines already read do not come back.
        cat.clearLog()
        #expect(cat.logLines.isEmpty && cat.scrollTarget == nil)
        await station.deliverCatLog([FakeStation.LogLine(channel: 1, inbound: true, text: "FB;", timeMs: 8)])
        #expect(await settle { cat.logLines.map(\.text) == ["FB;"] })
        cat.setOpen(.test, false)
        cat.setOpen(.options, false)
        #expect(await settle {
            station.messages.contains { message in
                let invoke = AccessoryPagesTests.invoke(message)
                return invoke?.verb == "records.unsubscribe" && invoke?.args.first?.value == .utf8(StationCat.logStream)
            }
        })
        await model.disconnect()
        #expect(await settle { cat.logReason == CatControlModel.notConnectedReason })
    }

    @Test("the CAT log grows only with its own lines: a burst appends, other changes leave it alone, a full log fills quickly")
    func catLogLoad() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil && cat.logReason == nil })
        cat.setOpen(.test, true)
        #expect(await settle { cat.logLines.count == 4 })
        let rebuilds = cat.logRebuilds
        // A burst of the Core's lines: each batch appends, nothing is made again.
        for number in 0..<20 {
            await station.deliverCatLog([FakeStation.LogLine(channel: 1, inbound: number % 2 == 0, text: "FA;",
                                                             timeMs: 10 + Int64(number))])
        }
        #expect(await settle { cat.logLines.count == 24 })
        #expect(cat.logRebuilds == rebuilds)
        #expect(cat.logLines.map(\.id) == cat.logLines.map(\.id).sorted())
        // Changes that are not the log's: another stream, the radio, the
        // Core's CAT settings. The log is not read and not touched.
        let reads = cat.logReads
        let shown = cat.logLines
        model.records.want("spots", backlog: 10, by: model)
        model.records.apply(LinkMessage.RecordBatch(stream: "spots", generation: 1, reset: true, upserts: [
            LinkMessage.RecordBatch.Record(id: "1", fields: ["callsign": .string("K1ABC")]),
        ], removes: []))
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: try ordinal("RadioModel", "transmitting"), name: "transmitting", value: .bool(false)),
        ])))
        cat.changeGlobal { $0.rigIdentity = "TS-480" }
        #expect(await settle {
            StationCat(values: model.mirror.object(StationCat.objectKey)?.values ?? [:]).global.config.rigIdentity
                == "TS-480"
        })
        try await Task.sleep(for: .milliseconds(100))
        #expect(cat.logReads == reads && cat.logRebuilds == rebuilds && cat.logLines == shown)
        model.records.unwant("spots", by: model)
        // The Core's whole log at once: the desktop's 10000 lines, kept to
        // that many, appended in one read.
        let lines = (0..<StationCat.logCapacity).map { number in
            LinkMessage.RecordBatch.Record(id: "\(100 + number)", fields: [
                "channel": .number(2), "inbound": .bool(number % 2 == 0), "text": .string("ZZFA00014074000;"),
                "time": .number(1_790_000_000_000 + Double(number)),
            ])
        }
        let took = ContinuousClock().measure {
            model.records.apply(LinkMessage.RecordBatch(stream: StationCat.logStream, generation: 1, reset: false,
                                                        upserts: lines, removes: []))
        }
        #expect(cat.logLines.count == StationCat.logCapacity)
        #expect(cat.logLines.last?.text == "ZZFA00014074000;" && cat.logRebuilds == rebuilds)
        #expect(cat.logReads == reads + 1)
        #expect(took < .seconds(2), "\(took)")
        await model.disconnect()
    }

    @Test("the CAT log stops with the link, and is asked for again after a reconnect while Test and log is open")
    func catLogReconnect() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil && cat.logReason == nil })
        cat.setOpen(.test, true)
        #expect(await settle { cat.logLines.count == 4 })
        let asked = station.messages.filter { Self.asksFor($0, StationCat.logStream) }.count
        await station.dropLink()
        #expect(await settle { cat.logReason == CatControlModel.notConnectedReason })
        #expect(!model.records.isWanted(StationCat.logStream, by: cat))
        #expect(model.records.records(StationCat.logStream).isEmpty)
        // The lines already shown stay.
        #expect(cat.logLines.count == 4)
        #expect(await settle(seconds: 60) { model.connection == .connected && cat.logReason == nil })
        try await station.deliverStationCat()
        #expect(await settle { station.messages.filter { Self.asksFor($0, StationCat.logStream) }.count == asked + 1 })
        #expect(model.records.isWanted(StationCat.logStream, by: cat))
        // The Core sends its recent lines again: none shows twice.
        #expect(await settle { model.records.records(StationCat.logStream).count == 4 })
        await station.deliverCatLog([FakeStation.LogLine(channel: 2, inbound: true, text: "IF;", timeMs: 9)])
        #expect(await settle { cat.logLines.last?.text == "IF;" })
        #expect(cat.logLines.count == 5)
        await model.disconnect()
    }

    @Test("an open CAT listener warns, the Core computer's limits grey their choices, and channel and PTT pages read the devices again")
    func catWarningAndLimits() async throws {
        let (cat, model, station) = try await catModel()
        try await station.deliverStationCat()
        #expect(await settle { cat.reason == nil })
        #expect(!cat.opensToNetwork(1, .tcp))
        cat.setAddress(1, .tcp, "0.0.0.0")
        #expect(cat.opensToNetwork(1, .tcp))
        #expect(await settle { cat.channel(1).status.tcpBoundAddress == "0.0.0.0" })
        #expect(cat.opensToNetwork(1, .tcp))
        // A listener switched off opens nothing.
        cat.setAddress(4, .rigctld, "192.168.1.20")
        #expect(!cat.opensToNetwork(4, .rigctld))
        #expect(CatControlModel.opensToNetwork(enabled: true, address: "192.168.1.20"))
        #expect(CatControlModel.opensToNetwork(enabled: true, address: "::"))
        #expect(!CatControlModel.opensToNetwork(enabled: true, address: "::1"))
        #expect(!CatControlModel.opensToNetwork(enabled: true, address: "127.0.0.1"))
        #expect(!CatControlModel.opensToNetwork(enabled: true, address: ""))
        #expect(!CatControlModel.opensToNetwork(enabled: false, address: "192.168.1.20"))
        // This Core's computer has no mark or space parity, nor 1.5 stop bits.
        #expect(cat.parityChoices.filter { !$0.enabled }.map(\.value) == ["Mark", "Space"])
        #expect(cat.parityChoices.first { $0.value == "Mark" }?.reason == CatControlModel.markParityReason)
        #expect(cat.stopBitChoices.filter { !$0.enabled }.map(\.value) == ["1.5"])
        #expect(cat.serialReason == nil && cat.ptyReason == nil && cat.pttReason == nil)
        #expect(cat.deviceChoices(current: "/dev/cu.typed").map(\.value)
                    == ["/dev/cu.usbserial-A10K", "/dev/cu.usbmodem1101", "/dev/cu.typed"])
        #expect(cat.dialectChoices(1).map(\.label) == ["Kenwood and ZZ commands", "Hamlib rigctld"])
        // Opening a channel page or the PTT page asks for the devices again; Options does not.
        cat.setOpen(.options, true)
        cat.setOpen(.channel(2), true)
        #expect(await settle { catInvokes(station, StationCat.refreshDevicesVerb).count == 1 })
        cat.setOpen(.ptt, true)
        #expect(await settle { catInvokes(station, StationCat.refreshDevicesVerb).count == 2 })
        let refreshes = catInvokes(station, StationCat.refreshDevicesVerb)
        #expect(refreshes.allSatisfy { $0.isEmpty })
        // A Core whose computer has no serial ports and no virtual ones, but every format.
        var scene = FakeStation.SceneCat.board
        scene.platform["serial"] = .bool(false)
        scene.platform["pty"] = .bool(false)
        scene.platform["markSpaceParity"] = .bool(true)
        scene.platform["oneAndHalfStop"] = .bool(true)
        try await station.deliverStationCat(scene)
        #expect(await settle { cat.serialReason == CatControlModel.noSerialReason })
        #expect(cat.ptyReason == CatControlModel.noPtyReason && cat.pttReason == CatControlModel.noPttReason)
        #expect(cat.parityChoices.allSatisfy(\.enabled) && cat.stopBitChoices.allSatisfy(\.enabled))
        await model.disconnect()
    }

    @Test("CAT Control's words are plain: nothing promised, no dashes, no build or bench")
    func catWords() {
        // The desktop's data bits: 8, 7 or 6 on a channel, 5 to 8 for the PTT device.
        #expect(CatControlModel.channelDataBits == [8, 7, 6] && CatControlModel.pttDataBits == [5, 6, 7, 8])
        let texts = [StationToolList.noStationCatReason, CatControlModel.waitingReason, CatControlModel.noLogReason,
                     CatControlModel.openToNetworkWarning, CatControlModel.slicesNote,
                     CatControlModel.closedSliceReason, CatControlModel.noSerialReason, CatControlModel.noPtyReason,
                     CatControlModel.markParityReason, CatControlModel.spaceParityReason,
                     CatControlModel.oneAndHalfStopReason, CatControlModel.recenterNote, CatControlModel.pttNote,
                     CatControlModel.noPttReason, CatControlModel.testerNote, CatControlModel.noReplyText,
                     CatControlModel.unansweredText, CatControlModel.pausedNote, CatControlModel.noLinesText,
                     CatControlModel.showBytesTitle, "The Core's CAT channels for logging and digital-mode apps"]
            + [CatControlModel.Route.channel(1), .options, .ptt, .test].map(\.title)
            + CatControlModel.LogFilter.allCases.map(\.label)
            + Self.catSourceTexts()
        #expect(texts.contains("Clear") && texts.contains("Follow newest"))
        for text in texts {
            let words = text.lowercased().split { !$0.isLetter }
            for promise in ["yet", "soon", "later", "coming", "build", "bench", "station"] {
                #expect(!words.contains(Substring(promise)), "\(text)")
            }
            #expect(!text.contains("\u{2014}") && !text.contains("\u{2013}"), "\(text)")
        }
        #expect(CatControlModel.openToNetworkWarning
            == "Open to your network: any device that can reach this port can tune and key the radio. There is no password.")
    }

    // MARK: Support Bundle

    @Test("Support Bundle writes this phone's log and the Core's bundle as files for the share sheet, sending nothing else")
    func supportBundle() async throws {
        let (model, station) = try await connected(additions: [.supportBundle])
        let directory = FileManager.default.temporaryDirectory.appendingPathComponent("ToolsPagesTests-\(UUID())")
        defer { try? FileManager.default.removeItem(at: directory) }
        let bundle = SupportBundleModel(mirror: model.mirror, commands: model.commands,
                                        phoneLog: PhoneLog { ["first line", "second line"] }, directory: directory,
                                        now: { Date(timeIntervalSince1970: 1_790_000_000) })
        #expect(await settle { bundle.coreReason == nil })
        await bundle.collect()
        #expect(bundle.state == .ready && bundle.coreNote == nil)
        #expect(bundle.files.map(\.lastPathComponent) == ["NereusSDR-phone-log-20260921-141320.txt",
                                                          "NereusSDR-Core-support-20260921-141320.zip"])
        let phone = try String(contentsOf: bundle.files[0], encoding: .utf8)
        #expect(phone.hasPrefix("NereusSDR for iPhone and iPad\n"))
        // The header's build number is the one About shows: the Info.plist's CFBundleVersion.
        let info = Bundle.main.infoDictionary
        let version = try #require(info?["CFBundleShortVersionString"] as? String)
        let build = try #require(info?["CFBundleVersion"] as? String)
        #expect(phone.contains("\nVersion \(version) (\(build))\n"))
        #expect(phone.hasSuffix("first line\nsecond line\n"))
        #expect(try Data(contentsOf: bundle.files[1]) == FakeStation.supportBundle)
        #expect(bundle.files.allSatisfy { $0.path.hasPrefix(directory.path) })
        // One request to the Core, with nothing of the files in it.
        let asked = station.messages.compactMap(AccessoryPagesTests.invoke).filter { $0.verb == "support.collect" }
        #expect(asked.count == 1 && asked.first?.args.isEmpty == true)
        // The Core refuses: the phone's log goes alone, with the Core's words.
        station.refuseNext("support.collect", reason: "The Core is already making a support bundle. Try again in a moment.")
        await bundle.collect()
        #expect(bundle.files.count == 1 && bundle.files.first?.lastPathComponent.hasSuffix(".txt") == true)
        #expect(bundle.coreNote == "The Core is already making a support bundle. Try again in a moment.")
        await model.disconnect()
        #expect(await settle { bundle.coreReason == SupportBundleModel.notConnectedReason })
    }

    @Test("Support Bundle on an older Core collects this phone's log alone and says why")
    func supportBundleOlderCore() async throws {
        let (model, station) = try await connected(without: ["supportBundleVersion"])
        let directory = FileManager.default.temporaryDirectory.appendingPathComponent("ToolsPagesTests-\(UUID())")
        defer { try? FileManager.default.removeItem(at: directory) }
        let bundle = SupportBundleModel(mirror: model.mirror, commands: model.commands,
                                        phoneLog: PhoneLog { throw CocoaError(.fileReadUnknown) }, directory: directory)
        #expect(await settle { bundle.coreReason == SupportBundleModel.olderCoreReason })
        await bundle.collect()
        #expect(bundle.files.count == 1 && bundle.coreNote == SupportBundleModel.olderCoreReason)
        #expect(bundle.phoneLogFailed)
        #expect(try String(contentsOf: bundle.files[0], encoding: .utf8).contains(SupportBundleModel.phoneLogUnreadable))
        #expect(!station.messages.contains { AccessoryPagesTests.invoke($0)?.verb == "support.collect" })
        await model.disconnect()
    }

    @Test("Support Bundle shows the Core's recent log while it is open, and copies it as shown")
    func coreLog() async throws {
        let (model, station) = try await connected(additions: [.spots, .supportBundle])
        let log = CoreLogModel(mirror: model.mirror, commands: model.commands, records: model.records)
        #expect(await settle { log.reason == nil })
        // The log is asked for only while the page shows.
        #expect(!station.messages.contains { Self.asksFor($0, "coreLog") })
        log.setOpen(true)
        #expect(await settle { log.lines.count == 3 })
        #expect(log.lines.map(\.line) == FakeStation.coreLogLines)
        let subscribe = try #require(station.messages.compactMap(AccessoryPagesTests.invoke)
            .first { $0.verb == "records.subscribe" && $0.args.first?.value == .utf8("coreLog") })
        #expect(subscribe.args.last == .init(name: "backlog", value: .i64(200)))
        await station.deliverCoreLog(["[18:35:00.000] INF: Slice A tuned"])
        #expect(await settle { log.lines.count == 4 })
        #expect(log.text == (FakeStation.coreLogLines + ["[18:35:00.000] INF: Slice A tuned"]).joined(separator: "\n"))
        // Reload asks again, and the Core's newest lines come back as a reset.
        log.reload()
        #expect(await settle {
            station.messages.filter { Self.asksFor($0, "coreLog") }.count == 2 && log.lines.count == 4
        })
        log.setOpen(false)
        #expect(await settle { log.lines.isEmpty })
        // The stop goes to the Core on its own task, after the copy is dropped.
        #expect(await settle {
            station.messages.contains { message in
                AccessoryPagesTests.invoke(message)?.verb == "records.unsubscribe"
                    && AccessoryPagesTests.invoke(message)?.args.first?.value == .utf8("coreLog")
            }
        })
        await model.disconnect()
        #expect(await settle { log.reason == CoreLogModel.notConnectedReason })
        #expect(log.text == CoreLogModel.notConnectedReason)
    }

    @Test("Support Bundle's refusal of the log goes when the Core sends it again; a wordless refusal still shows")
    func coreLogRefusalClears() async throws {
        let (model, station) = try await connected(additions: [.spots, .supportBundle])
        let log = CoreLogModel(mirror: model.mirror, commands: model.commands, records: model.records)
        #expect(await settle { log.reason == nil })
        // The spots list asks for its stream as the link comes up, on a task
        // of its own; the refusal below is for the log's, so that ask has to
        // reach the Core first, or it takes the refusal and the log's note
        // never shows, as happened once on CI's runner (2026-10-25).
        #expect(await settle { station.messages.contains { Self.asksFor($0, RecordStreamClient.spotsStream) } })
        station.refuseNext("records.subscribe", reason: "The Core is busy. Try again.")
        log.setOpen(true)
        #expect(await settle { log.note == "The Core is busy. Try again." })
        // Reload: the Core sends the log, and its refusal no longer shows.
        log.reload()
        #expect(await settle { log.lines.count == 3 })
        #expect(await settle { log.note == nil })
        station.refuseNext("support.setLogCategories", reason: "")
        log.setCategory("nereus.tci", true)
        #expect(await settle { log.note == BandSlicesModel.refusedText })
        await model.disconnect()
    }

    @Test("Support Bundle turns the Core's logging categories on and off, keeping one this app does not know")
    func coreLogCategories() async throws {
        let (model, station) = try await connected(additions: [.spots, .supportBundle])
        let log = CoreLogModel(mirror: model.mirror, commands: model.commands, records: model.records)
        #expect(await settle { log.reason == nil })
        #expect(log.on.isEmpty && log.categories == CoreLogModel.known)
        #expect(log.categories.map(\.title) == ["Discovery", "Connection", "Protocol", "Receiver", "Audio", "DSP",
                                                "Spectrum", "Container", "Meter", "MMIO", "TCI", "Spots"])
        log.setCategory("nereus.tci", true)
        #expect(log.on == ["nereus.tci"])
        #expect(try #require(await sent(station, "support.setLogCategories"))
                    == [.init(name: "categories", value: .utf8("nereus.tci"))])
        #expect(await settle { station.coreLogCategories == "nereus.tci" })
        #expect(await settle { model.mirror.object("radio")?["logCategories"] == .text("nereus.tci") })
        // All on, in the dialog's order.
        log.setAll(true)
        #expect(await settle { station.coreLogCategories == CoreLogModel.known.map(\.id).joined(separator: ",") })
        #expect(await settle { log.on.count == 12 })
        // The Core has one on that this app does not know: listed by its id, and kept when another changes.
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: try ordinal("RadioModel", "logCategories"), name: "logCategories",
                  value: .utf8("nereus.discovery,nereus.future")),
        ])))
        #expect(await settle { log.on == ["nereus.discovery", "nereus.future"] })
        #expect(log.categories.last == CoreLogModel.Category(id: "nereus.future", title: "nereus.future"))
        log.setCategory("nereus.discovery", false)
        #expect(await settle { station.coreLogCategories == "nereus.future" })
        // A refusal shows the Core's words and its categories again.
        station.refuseNext("support.setLogCategories", reason: "The Core could not read this request.")
        log.setAll(false)
        #expect(await settle { log.note == "The Core could not read this request." })
        #expect(await settle { log.on == ["nereus.future"] })
        await model.disconnect()
    }

    @Test("Support Bundle on an older Core greys the logging and shows the reason in place of the log")
    func coreLogOlderCore() async throws {
        let (model, station) = try await connected(additions: [.spots], without: ["supportBundleVersion"])
        let log = CoreLogModel(mirror: model.mirror, commands: model.commands, records: model.records)
        log.setOpen(true)
        #expect(await settle { log.reason == CoreLogModel.olderCoreReason })
        #expect(log.text == CoreLogModel.olderCoreReason)
        log.setCategory("nereus.tci", true)
        log.setAll(true)
        #expect(log.on.isEmpty)
        #expect(!station.messages.contains { AccessoryPagesTests.invoke($0)?.verb == "support.setLogCategories" })
        #expect(!station.messages.contains { Self.asksFor($0, "coreLog") })
        await model.disconnect()
    }

    @Test("with logCategoryList the Support Bundle's switches carry the Core's own ids and labels, in its order")
    func coreLogCategoryLabelsFromTheCore() async throws {
        let (model, station) = try await connected(additions: [.supportBundle, .logCategoryList])
        let log = model.coreLog
        let suite = try #require(LogCategoryList(json: try FakeStation.suiteLogCategoryList()))
        #expect(await settle { log.reason == nil })
        #expect(log.categories.map(\.id) == suite.categories.map(\.id))
        #expect(log.categories.map(\.title) == suite.categories.map(\.label))
        // A Core with other categories and words: the page lists the Core's,
        // not the phone's. (The Core sends its list in the snapshot only; this
        // delta stands in for a different Core's list.)
        let other = #"{"categories":[{"id":"nereus.tci","label":"TCI server"},{"id":"nereus.rade","label":"RADE"}]}"#
        await station.deliver(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: try ordinal("RadioModel", "logCategoryList"), name: "logCategoryList", value: .utf8(other)),
        ])))
        #expect(await settle { log.categories.map(\.title) == ["TCI server", "RADE"] })
        log.setAll(true)
        #expect(await settle { station.coreLogCategories == "nereus.tci,nereus.rade" })
        await model.disconnect()

        // An older Core: the phone's own list, as before.
        let (older, _) = try await connected(additions: [.supportBundle])
        #expect(await settle { older.coreLog.reason == nil })
        #expect(older.coreLog.categories == PhoneHeldLogCategories.list)
        await older.disconnect()
    }

    @Test("the logging categories list the Core's own labels when it sends them, else the phone's, then other ids on")
    func coreLogCategoryList() {
        let phoneHeld = CoreLogModel.listed(offered: nil, on: ["nereus.tci", "nereus.future"])
        #expect(phoneHeld == CoreLogModel.known + [CoreLogModel.Category(id: "nereus.future", title: "nereus.future")])
        let coreOwn = [CoreLogModel.Category(id: "nereus.tci", title: "TCI server"),
                       CoreLogModel.Category(id: "nereus.future", title: "Future")]
        #expect(CoreLogModel.listed(offered: coreOwn, on: ["nereus.future", "nereus.other"])
            == coreOwn + [CoreLogModel.Category(id: "nereus.other", title: "nereus.other")])
    }

    // MARK: A choice the Core overtakes

    /// The Core's echo of a choice and a newer value land in one turn of the
    /// main queue, so no read ever sees the echo alone. The page shows the
    /// Core's newer value, whether the answer came before the two or after,
    /// and whether the newer value is another device's or the one from
    /// before the choice.
    @Test("the logging switches give way to the Core's value when its echo and a newer one land in one turn",
          arguments: [(true, "nereus.discovery,nereus.future"), (false, ""), (true, ""),
                      (false, "nereus.discovery,nereus.future")])
    func coreLogChoiceOvertaken(answerFirst: Bool, later: String) async throws {
        let (store, commands, outbox) = await handFed(CoreLogLine.capabilityName, version: 1, key: "radio",
                                                      className: "RadioModel",
                                                      values: [.init(ordinal: 0, name: "logCategories",
                                                                     value: .utf8(""))])
        let log = CoreLogModel(mirror: store, commands: commands, records: nil)
        #expect(await settle { log.reason == nil && log.on.isEmpty })
        log.setCategory("nereus.tci", true)
        #expect(log.on == ["nereus.tci"])
        #expect(await settle { outbox.invokes(CoreLogLine.setCategoriesVerb).count == 1 })
        func landTogether() {
            store.apply(.delta(LinkMessage.Delta(key: "radio", properties: [
                .init(ordinal: 0, name: "logCategories", value: .utf8("nereus.tci")),
            ])))
            store.apply(.delta(LinkMessage.Delta(key: "radio", properties: [
                .init(ordinal: 0, name: "logCategories", value: .utf8(later)),
            ])))
        }
        if !answerFirst {
            landTogether()
        }
        #expect(await accept(commands, outbox, CoreLogLine.setCategoriesVerb))
        if answerFirst {
            landTogether()
        }
        let expected = Set(later.split(separator: ",").map(String.init))
        #expect(await settle(seconds: 10) { log.on == expected })
        #expect(outbox.invokes(CoreLogLine.setCategoriesVerb).count == 1)
    }

    /// The same for TCI Server's options: the echo and a newer value in one
    /// turn leave the page on the Core's newer options.
    @Test("TCI Server's options give way to the Core's when its echo and a newer value land in one turn",
          arguments: [(true, false), (false, false), (true, true), (false, true)])
    func tciOptionsOvertaken(answerFirst: Bool, backToBefore: Bool) async throws {
        func flags(_ options: [Bool]) -> [LinkMessage.PropertyEntry] {
            StationTciOptions.names.enumerated().map { index, name in
                .init(ordinal: UInt16(5 + index), name: name, value: .bool(options[index]))
            }
        }
        let before = [true, true, false, true]
        let (store, commands, outbox) = await handFed(
            StationTciClient.capabilityName, version: StationTciOptions.version, key: StationTciClient.objectKey,
            className: FakeStation.tciClass,
            values: [.init(ordinal: 0, name: "enabled", value: .bool(true)),
                     .init(ordinal: 1, name: "port", value: .i64(40001)),
                     .init(ordinal: 2, name: "listening", value: .bool(true)),
                     .init(ordinal: 3, name: "stationAddress", value: .utf8("")),
                     .init(ordinal: 4, name: "error", value: .utf8(""))] + flags(before))
        let tci = TciServerModel(mirror: store, commands: commands, records: nil)
        #expect(await settle { tci.optionsReason == nil && tci.options?.cwluBecomesCw == false })
        tci.setOption(\.cwluBecomesCw, true)
        #expect(tci.options?.cwluBecomesCw == true)
        #expect(await settle { outbox.invokes(StationTciOptions.verb).count == 1 })
        let later = backToBefore ? before : [false, false, true, false]
        func landTogether() {
            store.apply(.delta(LinkMessage.Delta(key: StationTciClient.objectKey,
                                                 properties: flags([true, true, true, true]))))
            store.apply(.delta(LinkMessage.Delta(key: StationTciClient.objectKey, properties: flags(later))))
        }
        if !answerFirst {
            landTogether()
        }
        #expect(await accept(commands, outbox, StationTciOptions.verb))
        if answerFirst {
            landTogether()
        }
        let expected = StationTciOptions(emulateExpertSdr3: later[0], emulateSunSdr2Pro: later[1],
                                         cwluBecomesCw: later[2], sendInitialState: later[3])
        #expect(await settle(seconds: 10) { tci.options == expected })
        #expect(outbox.invokes(StationTciOptions.verb).count == 1)
    }

    // MARK: Coordinated Diversity summary (scoped synthetic v1, not the baseline fixture)

    @Test("Diversity follows the complete live summary even when that slice is unjoined")
    func diversitySummaryUnjoinedLive() throws {
        let store = diversitySummaryStore(live: 1)
        addDiversitySlice(store, id: 0, active: true, enabled: false, phase: 11, gain: 1)
        let defaults = UserDefaults(suiteName: "diversity-summary-unjoined")!
        defer { defaults.removePersistentDomain(forName: "diversity-summary-unjoined") }
        let diversity = DiversityModel(mirror: store, phone: PhoneSettings(defaults: defaults))
        #expect(diversity.sliceKey == "slice:1")
        #expect(diversity.enabled == true)
        #expect(diversity.phaseDeg == 123.4 && diversity.gainDb == -2 && diversity.band == 5)
    }

    @Test("Diversity off with no active candidate never aliases B to missing A")
    func diversitySummaryOffWithoutActive() throws {
        let store = diversitySummaryStore(live: nil)
        addDiversitySlice(store, id: 1, active: false, enabled: false, phase: 31, gain: 3)
        let defaults = UserDefaults(suiteName: "diversity-summary-absent-a")!
        defer { defaults.removePersistentDomain(forName: "diversity-summary-absent-a") }
        let diversity = DiversityModel(mirror: store, phone: PhoneSettings(defaults: defaults))
        #expect(diversity.sliceKey == nil)
        #expect(diversity.phaseDeg == nil && diversity.gainDb == nil)
    }

    @Test("Intermediate slice deltas cannot replace the complete Diversity owner or its blend")
    func diversitySummaryIgnoresIntermediateSliceDeltas() throws {
        let store = diversitySummaryStore(live: 1)
        addDiversitySlice(store, id: 0, active: true, enabled: false, phase: 11, gain: 1)
        addDiversitySlice(store, id: 1, active: false, enabled: true, phase: 77, gain: 7)
        let defaults = UserDefaults(suiteName: "diversity-summary-intermediate")!
        defer { defaults.removePersistentDomain(forName: "diversity-summary-intermediate") }
        let diversity = DiversityModel(mirror: store, phone: PhoneSettings(defaults: defaults))
        #expect(diversity.sliceKey == "slice:1" && diversity.phaseDeg == 123.4)
        store.apply(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 29, name: "diversityEnabled", value: .bool(true)),
            .init(ordinal: 30, name: "diversityPhaseDeg", value: .f64(99)),
        ])))
        store.apply(.delta(LinkMessage.Delta(key: "slice:1", properties: [
            .init(ordinal: 29, name: "diversityEnabled", value: .bool(false)),
        ])))
        diversity.refresh()
        #expect(diversity.sliceKey == "slice:1" && diversity.enabled == true)
        #expect(diversity.phaseDeg == 123.4 && diversity.gainDb == -2)
        store.apply(.delta(LinkMessage.Delta(key: "radio", properties: [
            .init(ordinal: 37, name: "diversityState", value: .utf8(Self.diversitySummaryJSON(live: 0, revision: 2))),
        ])))
        diversity.refresh()
        #expect(diversity.sliceKey == "slice:0" && diversity.phaseDeg == 123.4)
        #expect(store.object("slice:1")?["diversityPhaseDeg"] == .double(77))
    }

    @Test("Legacy Diversity resolves stable id zero and never treats B as A")
    func diversityLegacyMissingA() throws {
        let store = diversitySummaryStore(live: nil, version: 0)
        addDiversitySlice(store, id: 1, active: false, enabled: false, phase: 31, gain: 3)
        let defaults = UserDefaults(suiteName: "diversity-legacy-missing-a")!
        defer { defaults.removePersistentDomain(forName: "diversity-legacy-missing-a") }
        let diversity = DiversityModel(mirror: store, phone: PhoneSettings(defaults: defaults))
        #expect(diversity.sliceKey == nil)
        #expect(diversity.reason == DiversityModel.noSliceReason)
    }

    /// Exact frozen radio property shape. Synthetic input stays local to this suite.
    static func diversitySummaryJSON(live: Int?, revision: Int = 1) -> String {
        let liveText = live.map { id in
            """
            {"sliceId":\(id),"incarnation":\(100 + id),"controlRevision":4,
             "controllerDeviceId":"phone","letter":"\(String(UnicodeScalar(65 + id)!))","band":5,
             "frequencyHz":14200000,"phaseDeg":123.4,"gainDb":-2,"fineNullEnabled":false,"pattern":null}
            """
        } ?? "null"
        return """
        {"version":1,"revision":\(revision),"requested":\(live != nil),"running":\(live != nil),"paused":false,
         "reasonCode":"","reason":"","live":\(liveText),
         "targets":[{"sliceId":0,"incarnation":100,"controlRevision":4,"controllerDeviceId":"phone",
                     "eligible":true,"reasonCode":"","reason":""},
                    {"sliceId":1,"incarnation":101,"controlRevision":4,"controllerDeviceId":"phone",
                     "eligible":true,"reasonCode":"","reason":""}]}
        """
    }

    private func diversitySummaryStore(live: Int?, version: Int64 = 1) -> MirrorStore {
        let store = MirrorStore(send: { _ in })
        store.apply(.hello(LinkMessage.Hello(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
        store.apply(.authResult(LinkMessage.AuthResult(accepted: true, reason: "", retryable: false)))
        store.apply(.capabilities(LinkMessage.Capabilities(properties: [
            .init(name: "diversityControlVersion", value: .i64(version)),
        ])))
        store.apply(.schema(LinkMessage.Schema(className: "RadioModel", fields: [
            .init(ordinal: 37, name: "diversityState", kind: .utf8),
        ])))
        store.apply(.objectCreate(LinkMessage.ObjectCreate(key: "radio", className: "RadioModel", properties: [
            .init(ordinal: 37, name: "diversityState", value: .utf8(Self.diversitySummaryJSON(live: live))),
        ])))
        store.apply(.snapshotComplete)
        return store
    }

    private func addDiversitySlice(_ store: MirrorStore, id: Int, active: Bool, enabled: Bool,
                                   phase: Double, gain: Double) {
        store.apply(.objectCreate(LinkMessage.ObjectCreate(key: "slice:\(id)", className: "SliceModel", properties: [
            .init(ordinal: 11, name: "active", value: .bool(active)),
            .init(ordinal: 13, name: "sliceIndex", value: .i64(Int64(id))),
            .init(ordinal: 14, name: "band", value: .enumeration(5)),
            .init(ordinal: 29, name: "diversityEnabled", value: .bool(enabled)),
            .init(ordinal: 30, name: "diversityPhaseDeg", value: .f64(phase)),
            .init(ordinal: 31, name: "diversityGainDb", value: .f64(gain)),
        ])))
    }

    // MARK: Diversity pattern

    @Test("the sensitivity pattern is greyed with its reason while the Core sends none, and the phase and gain stay shown")
    func diversityPatternNotSent() async throws {
        let (model, _) = try await connected()
        let defaults = try #require(UserDefaults(suiteName: "ToolsPagesTests-\(UUID().uuidString)"))
        let diversity = DiversityModel(mirror: model.mirror, phone: PhoneSettings(defaults: defaults))
        #expect(await settle { diversity.reason == nil && diversity.phaseDeg != nil && diversity.gainDb != nil })
        // The phone does not work the pattern out from the phase and gain (D4).
        #expect(diversity.sensitivity == nil)
        #expect(diversity.patternReason == "This Core does not send the diversity pattern. Updating the Core may help.")
        await model.disconnect()
        #expect(await settle { diversity.reason == DiversityModel.notConnectedReason })
        #expect(diversity.patternReason == DiversityModel.notConnectedReason)
    }

    @Test("slice A's pattern from the Core is drawn as sent, follows each new one, and an unreadable one says why")
    func diversityPatternFromTheCore() async throws {
        let (model, station) = try await connected(additions: [.diversityPattern])
        let defaults = try #require(UserDefaults(suiteName: "ToolsPagesTests-\(UUID().uuidString)"))
        let diversity = DiversityModel(mirror: model.mirror, phone: PhoneSettings(defaults: defaults))
        let suite = try #require(DiversityPattern(json: try FakeStation.suiteDiversityPattern()))
        #expect(await settle { diversity.reason == nil && diversity.sensitivity != nil })
        let drawn = try #require(diversity.sensitivity)
        // Fractions of the peak, as sent, at the Core's 3 degree steps from north.
        #expect(drawn.shares == suite.points && drawn.shares.count == 120 && drawn.stepDeg == 3)
        #expect(diversity.patternReason == nil)
        // A new pattern arrives with the change that moved it.
        var next = Array(repeating: 0.25, count: 120)
        next[30] = 1
        let json = "{\"crossFire\":false,\"points\":[" + next.map { String($0) }.joined(separator: ",")
            + "],\"spacingMeters\":5.5,\"stepDeg\":3}"
        try await station.deliverDiversityPattern(json)
        #expect(await settle { diversity.sensitivity?.strongestBearing == 90 })
        // A value that does not read as a pattern is not drawn, and the page says why.
        try await station.deliverDiversityPattern("{}")
        #expect(await settle { diversity.sensitivity == nil })
        #expect(diversity.patternReason == DiversityModel.patternUnreadableReason)
        // With the Core away the pattern is not shown as current.
        try await station.deliverDiversityPattern(json)
        #expect(await settle { diversity.sensitivity != nil })
        await model.disconnect()
        #expect(await settle { diversity.reason == DiversityModel.notConnectedReason && diversity.sensitivity == nil })
        #expect(diversity.patternReason == DiversityModel.notConnectedReason)
    }

    @Test("a pattern the Core sends is drawn at its own steps; the steering handle sits at the phase")
    func diversityPatternSteps() {
        var shares = Array(repeating: 0.0, count: 120)
        shares[30] = 1
        let pattern = DiversitySensitivity(shares: shares, stepDeg: 3)
        #expect(pattern.strongestBearing == 90)
        let points = pattern.points(centre: CGPoint(x: 100, y: 100), radius: 80)
        #expect(abs(points[30].x - 180) < 1e-9 && abs(points[30].y - 100) < 1e-9)
        let handle = DiversitySensitivity.handle(phaseDeg: 180, centre: CGPoint(x: 100, y: 100), radius: 80)
        #expect(abs(handle.x - 100) < 1e-9 && abs(handle.y - 180) < 1e-9)
    }

    @Test("a pattern the Core sends is drawn as it is: north up, clockwise, clamped to the plot")
    func diversityPatternDrawing() {
        let pattern = DiversitySensitivity(shares: [1, 0.5, 2, -1, .nan, 0.25, 0, 0.75])
        #expect(pattern.shares == [1, 0.5, 1, 0, 0, 0.25, 0, 0.75])
        #expect(pattern.strongestBearing == 0)
        let points = pattern.points(centre: CGPoint(x: 100, y: 100), radius: 80)
        #expect(points.count == 8)
        // North, a full share, sits straight up; east (index 2) straight right.
        #expect(abs(points[0].x - 100) < 1e-9 && abs(points[0].y - 20) < 1e-9)
        #expect(abs(points[2].x - 180) < 1e-9 && abs(points[2].y - 100) < 1e-9)
        #expect(DiversitySensitivity(shares: [0.2, 0.9, 0.1, 0.3]).strongestBearing == 90)
        #expect(DiversitySensitivity(shares: []).strongestBearing == nil)
    }

    // MARK: CWX (R-CW-50)

    @Test("a Core that lists CWX unbuilt leaves it out, as the desktop it runs does not have it")
    func cwxUnbuiltIsLeftOut() throws {
        let tools = try JSONDecoder().decode([StationCatalog.Tool].self, from: Data("""
        [{"id":"cwx","label":"CWX","where":"station","offered":false},
         {"id":"spotHub","label":"Spot Hub","where":"both","offered":true}]
        """.utf8))
        let entries = StationToolList.entries(tools: tools, connected: true, olderCore: false)
        #expect(entries.map(\.id) == ["logbook", "spotHub", "networkDiagnostics", "voiceKeyer", "recordings", "rotor"])
    }

    @Test("CWX sends the text, a memory and Stop as the Core's CW verbs, three copies under one id, and keys nothing")
    func cwxSendsTheVerbs() async throws {
        let (store, commands, outbox) = await handFed(CwxModel.capability, version: 2, key: "transmit",
                                                      className: "TransmitModel", values: [
            .init(ordinal: 0, name: "cwxMemory1", value: .utf8("CQ CQ DE KG4VCF")),
            .init(ordinal: 1, name: "cwxMemory2", value: .utf8("")),
        ])
        let cwx = CwxModel(mirror: store, commands: commands)
        #expect(await settle { cwx.memories[0] == "CQ CQ DE KG4VCF" })
        #expect(cwx.reason == nil)
        #expect(cwx.memories[1] == "" && cwx.memories[2] == nil)
        // Nothing typed: Send is greyed with why, and sends nothing.
        #expect(cwx.sendReason == CwxModel.noTextReason)
        cwx.send()
        cwx.text = "TEST DE KG4VCF"
        #expect(cwx.sendReason == nil)
        cwx.send()
        #expect(await settle { outbox.invokes(CwxModel.sendVerb).count == CwxModel.copies })
        let send = try #require(outbox.invokes(CwxModel.sendVerb).first)
        #expect(send.args == [LinkMessage.PropertyEntry(name: "text", value: .utf8("TEST DE KG4VCF"))])
        #expect(Set(outbox.invokes(CwxModel.sendVerb).map(\.id)).count == 1)
        #expect(await accept(commands, outbox, CwxModel.sendVerb))
        // A memory goes by its number; an empty one is greyed with the Core's words and sends nothing.
        #expect(cwx.memoryReason(2) == "Memory 2 is empty.")
        cwx.sendMemory(2)
        cwx.sendMemory(1)
        #expect(await settle { outbox.invokes(CwxModel.memoryVerb).count == CwxModel.copies })
        #expect(outbox.invokes(CwxModel.memoryVerb).allSatisfy {
            $0.args == [LinkMessage.PropertyEntry(name: "number", value: .i64(1))]
        })
        #expect(await accept(commands, outbox, CwxModel.memoryVerb))
        cwx.stop()
        #expect(await settle { outbox.invokes(CwxModel.stopVerb).count == CwxModel.copies })
        #expect(outbox.invokes(CwxModel.stopVerb).first?.args == [])
        #expect(await accept(commands, outbox, CwxModel.stopVerb))
        // The phone never keys: no tx.key, no cw.key.
        #expect(outbox.invokes("tx.key").isEmpty && outbox.invokes("cw.key").isEmpty)
    }

    @Test("CWX shows the Core's refusal in its words, with its fix")
    func cwxShowsTheRefusal() async throws {
        let (store, commands, outbox) = await handFed(CwxModel.capability, version: 2, key: "transmit",
                                                      className: "TransmitModel", values: [])
        let cwx = CwxModel(mirror: store, commands: commands)
        cwx.text = "CQ"
        cwx.send()
        #expect(await settle { !outbox.invokes(CwxModel.sendVerb).isEmpty })
        let invoke = try #require(outbox.invokes(CwxModel.sendVerb).last)
        await commands.receive(.commandResult(LinkMessage.CommandResult(
            verb: CwxModel.sendVerb, id: invoke.id, accepted: false, reason: "Take transmit on this device first.",
            affected: [], values: [.init(name: "refusalCode", value: .utf8("notHolder")),
                                   .init(name: "refusalFix", value: .utf8("takeTransmit"))])))
        #expect(await settle { cwx.refusal != nil })
        #expect(cwx.refusal == TxRefusalInfo(reason: "Take transmit on this device first.", code: "notHolder",
                                             fix: TxRefusalInfo.takeTransmit))
    }

    @Test("against a Core without remote CW every CWX control is greyed with why, and nothing is sent")
    func cwxOnAnOlderCore() async throws {
        let (store, commands, outbox) = await handFed("transmitSettingsVersion", version: 16, key: "transmit",
                                                      className: "TransmitModel", values: [
            .init(ordinal: 0, name: "cwxMemory1", value: .utf8("CQ")),
        ])
        let cwx = CwxModel(mirror: store, commands: commands)
        #expect(await settle { cwx.reason == CwxModel.olderCoreReason })
        #expect(CwxModel.olderCoreReason == "This Core can't send CW from a phone. Updating the Core may help.")
        cwx.text = "CQ"
        #expect(cwx.sendReason == CwxModel.olderCoreReason && cwx.memoryReason(1) == CwxModel.olderCoreReason)
        cwx.send()
        cwx.sendMemory(1)
        cwx.stop()
        await Task.yield()
        #expect(outbox.invokes(CwxModel.sendVerb).isEmpty && outbox.invokes(CwxModel.memoryVerb).isEmpty
                && outbox.invokes(CwxModel.stopVerb).isEmpty)
    }

    @Test("v1 keeps Stop available while v2 is required for Send and memories")
    func cwxV1CanStopButCannotStart() async throws {
        let (store, commands, outbox) = await handFed(CwxModel.capability, version: 1, key: "transmit",
                                                    className: "TransmitModel", values: [])
        let cwx = CwxModel(mirror: store, commands: commands)
        cwx.text = "CQ"
        #expect(cwx.sendReason == CwxModel.olderCoreReason)
        #expect(cwx.memoryReason(1) == CwxModel.olderCoreReason)
        #expect(cwx.stopReason == nil)
        cwx.send()
        cwx.sendMemory(1)
        cwx.stop()
        #expect(await settle { outbox.invokes(CwxModel.stopVerb).count == CwxModel.copies })
        #expect(outbox.invokes(CwxModel.sendVerb).isEmpty && outbox.invokes(CwxModel.memoryVerb).isEmpty)
        #expect(await accept(commands, outbox, CwxModel.stopVerb))
    }

    @Test("Stop retires a pending CW send before a delayed accepted result can recreate it")
    func cwxStopRetiresDelayedAcceptedSend() async throws {
        let (store, commands, outbox) = await handFed(CwxModel.capability, version: 2, key: "transmit",
                                                    className: "TransmitModel", values: [])
        let lease = RemoteCwLease()
        let cwx = CwxModel(mirror: store, commands: commands, lease: lease)
        cwx.text = "CQ"
        cwx.send()
        #expect(await settle { outbox.invokes(CwxModel.sendVerb).count == CwxModel.copies })
        let send = try #require(outbox.invokes(CwxModel.sendVerb).first)
        cwx.stop()
        #expect(await settle { outbox.invokes(CwxModel.stopVerb).count == CwxModel.copies })
        await commands.receive(.commandResult(LinkMessage.CommandResult(
            verb: CwxModel.sendVerb, id: send.id, accepted: true, reason: "", affected: [], values: [
                .init(name: "cwEpoch", value: .i64(24)), .init(name: "cwActive", value: .bool(true)),
            ])))
        #expect(await accept(commands, outbox, CwxModel.stopVerb))
        await cwx.settleForTesting()
        #expect(lease.epoch == nil)
        lease.observe(.init(deviceId: "aa", epoch: 24, active: true), thisDeviceId: "aa")
        #expect(lease.epoch == nil)
    }

    @Test("accepted CW result establishes the exact epoch on the shared phone lease")
    func cwxAcceptedResultEstablishesLease() async throws {
        let (store, commands, outbox) = await handFed(CwxModel.capability, version: 2, key: "transmit",
                                                    className: "TransmitModel", values: [])
        let lease = RemoteCwLease()
        let cwx = CwxModel(mirror: store, commands: commands, lease: lease)
        cwx.text = "CQ"
        cwx.send()
        #expect(await settle { outbox.invokes(CwxModel.sendVerb).count == CwxModel.copies })
        let send = try #require(outbox.invokes(CwxModel.sendVerb).first)
        await commands.receive(.commandResult(LinkMessage.CommandResult(
            verb: CwxModel.sendVerb, id: send.id, accepted: true, reason: "", affected: [], values: [
                .init(name: "cwEpoch", value: .i64(25)), .init(name: "cwActive", value: .bool(true)),
            ])))
        #expect(await settle { lease.epoch == 25 })
        lease.observe(.init(deviceId: "aa", epoch: 25, active: false), thisDeviceId: "aa")
        #expect(lease.epoch == nil)
    }

    // MARK: Helpers

    private func connected(additions: FakeStation.Additions = [], without: Set<String> = [],
                           phone: PhoneSettings? = nil) async throws -> (AppModel, FakeStation) {
        answered.removeAll()
        commandsAnswered.removeAll()
        let defaults = try #require(UserDefaults(suiteName: "ToolsPagesTests-\(UUID().uuidString)"))
        let model = AppModel(phoneSettings: phone ?? PhoneSettings(defaults: defaults),
                             displaySettings: BandDisplaySettingsStore(defaults: defaults),
                             platform: platform.platform)
        let station = try FakeStation(additions: additions, withoutCapabilities: without)
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        #expect(await settle { model.connection == .connected && model.mirror.isSnapshotComplete })
        return (model, station)
    }

    /// The suite's ANAN-G2 catalogue as a new revision, with its tools and board changed.
    private func deliverCatalogue(_ station: FakeStation, revision: Int64, board edits: [String: Any] = [:],
                                  fixture: String = "catalog-anan-g2",
                                  tools change: ([[String: Any]]) -> [[String: Any]] = { $0 }) async throws {
        var object = try #require(ModesTabBindingTests.catalogueObject(fixture))
        object["tools"] = change(try #require(object["tools"] as? [[String: Any]]))
        var board = try #require(object["board"] as? [String: Any])
        board.merge(edits) { $1 }
        object["board"] = board
        let data = try JSONSerialization.data(withJSONObject: object, options: [.sortedKeys])
        await station.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(String(decoding: data, as: UTF8.self))),
            .init(ordinal: 1, name: "revision", value: .i64(revision)),
        ])))
    }

    private func ordinal(_ className: String, _ property: String) throws -> UInt16 {
        try #require(try FakeStation.schema(ofClass: className).fields.first { $0.name == property }?.ordinal)
    }

    /// The writes and commands already answered, so each answer takes the next one.
    private final class Answered {
        var all: Set<UInt32> = []
        func removeAll() { all.removeAll() }
        func insert(_ id: UInt32) { all.insert(id) }
    }

    private let answered = Answered()
    private let commandsAnswered = Answered()

    /// Waits for the app's next write of `property` to `key`, answers it as
    /// the Core does (kept, or refused with `refuse`) and returns what was sent.
    @discardableResult
    private func answer(_ station: FakeStation, key: String, _ property: String,
                        refuse reason: String? = nil) async -> LinkMessage.PropertyValue? {
        let done = answered.all
        let sent = await station.waitForMessage(within: .seconds(30)) { message in
            if case .propertyWrite(let write) = message {
                return write.key == key && write.properties.first?.name == property
                    && !done.contains(write.writeId ?? 0)
            }
            return false
        }
        guard case .propertyWrite(let write)? = sent, let writeId = write.writeId,
              let entry = write.properties.first else {
            Issue.record("no write of \(key).\(property) reached the Core")
            return nil
        }
        answered.insert(writeId)
        let value = LinkMessage.PropertyEntry(ordinal: entry.ordinal, name: property, value: entry.value)
        await station.deliver(.propertyResult(LinkMessage.PropertyResult(key: key, writeId: writeId, results: [
            .init(property: property, accepted: reason == nil, reason: reason ?? "", value: value),
        ])))
        if reason == nil {
            await station.deliver(.delta(LinkMessage.Delta(key: key, properties: [value])))
        }
        return entry.value
    }

    /// Waits for the app's next `verb`, answers it accepted and returns it.
    @discardableResult
    private func answerCommand(_ station: FakeStation, _ verb: String) async -> LinkMessage.CommandInvoke? {
        let done = commandsAnswered.all
        let sent = await station.waitForMessage(within: .seconds(30)) { message in
            if case .commandInvoke(let invoke) = message {
                return invoke.verb == verb && !done.contains(invoke.id)
            }
            return false
        }
        guard case .commandInvoke(let invoke)? = sent else {
            Issue.record("no \(verb) reached the Core")
            return nil
        }
        commandsAnswered.insert(invoke.id)
        await station.deliver(.commandResult(LinkMessage.CommandResult(verb: verb, id: invoke.id, accepted: true,
                                                                       reason: "", affected: [], values: nil)))
        return invoke
    }

    /// A Core fed by hand at agreed minor 11, with `capability` at
    /// `version` and one object: the mirror and the command client take
    /// only what the test gives them, so two changes can land in one turn.
    private func handFed(_ capability: String, version: Int64, key: String, className: String,
                         values: [LinkMessage.PropertyEntry]) async
        -> (MirrorStore, CommandClient, SliceListTests.Outbox) {
        let outbox = SliceListTests.Outbox()
        let store = MirrorStore(send: { message in outbox.record(message) })
        store.apply(.hello(LinkMessage.Hello(major: 1, minor: 11, settingsSchema: 0, peer: "nereusd")))
        store.apply(.capabilities(LinkMessage.Capabilities(properties: [
            .init(name: capability, value: .i64(version)),
        ])))
        store.apply(.authResult(LinkMessage.AuthResult(accepted: true, reason: "", retryable: false)))
        store.apply(.objectCreate(LinkMessage.ObjectCreate(key: key, className: className, properties: values)))
        store.apply(.snapshotComplete)
        let commands = CommandClient(send: { message in outbox.record(message) })
        await commands.handle(.stateChanged(.ready))
        return (store, commands, outbox)
    }

    /// Answers the app's only `verb` accepted, by hand.
    private func accept(_ commands: CommandClient, _ outbox: SliceListTests.Outbox, _ verb: String) async -> Bool {
        guard let invoke = outbox.invokes(verb).last else {
            return false
        }
        await commands.receive(.commandResult(LinkMessage.CommandResult(
            verb: verb, id: invoke.id, accepted: true, reason: "", affected: [], values: nil)))
        return true
    }

    /// The arguments of the first `verb` the app sent, or nil if none came.
    private func sent(_ station: FakeStation, _ verb: String) async -> [LinkMessage.PropertyEntry]? {
        await station.waitForMessage(within: .seconds(30)) { AccessoryPagesTests.invoke($0)?.verb == verb }
            .flatMap(AccessoryPagesTests.invoke)?.args
    }

    /// A CAT Control model on a fake Core with `additions`.
    private func catModel(_ additions: FakeStation.Additions = [.stationCat],
                          timeout: Duration = CatControlModel.timeout) async throws
        -> (CatControlModel, AppModel, FakeStation) {
        let (model, station) = try await connected(additions: additions)
        let cat = CatControlModel(mirror: model.mirror, commands: model.commands, records: model.records,
                                  timeout: timeout)
        return (cat, model, station)
    }

    /// Every string written in CAT Control's page and model, comments and
    /// log lines aside: what the pages can show.
    private static func catSourceTexts() -> [String] {
        let tools = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
            .appendingPathComponent("Tools")
        var texts: [String] = []
        for name in ["CatControlPages.swift", "CatControlModel.swift"] {
            guard let source = try? String(contentsOf: tools.appendingPathComponent(name), encoding: .utf8) else {
                Issue.record("\(name) could not be read")
                continue
            }
            for line in source.split(separator: "\n") {
                let code = line.trimmingCharacters(in: .whitespaces)
                if code.hasPrefix("//") || code.contains("logger.") || code.contains("Logger(") {
                    continue
                }
                texts += code.matches(of: /"((?:[^"\\]|\\.)*)"/).map { String($0.output.1) }
            }
        }
        return texts
    }

    /// The arguments of every `verb` the app sent, in order.
    private func catInvokes(_ station: FakeStation, _ verb: String) -> [[LinkMessage.PropertyEntry]] {
        station.messages.compactMap(AccessoryPagesTests.invoke).filter { $0.verb == verb }.map(\.args)
    }

    /// The `config` argument of a CAT change, read as the Core reads it.
    private static func catConfig(_ arguments: [LinkMessage.PropertyEntry]?) -> [String: LinkJSON]? {
        guard case .utf8(let text)? = arguments?.first(where: { $0.name == "config" })?.value,
              case .object(let fields)? = try? LinkJSON.parse(text) else {
            return nil
        }
        return fields
    }

    /// The message asks the Core for `stream`.
    static func asksFor(_ message: LinkMessage, _ stream: String) -> Bool {
        let invoke = AccessoryPagesTests.invoke(message)
        return invoke?.verb == "records.subscribe" && invoke?.args.first?.value == .utf8(stream)
    }

    /// Types `digits` on a number pad from an empty entry.
    private func type(_ pad: ValuePadModel, _ digits: String) {
        while !pad.entry.isEmpty {
            pad.press(.delete)
        }
        for digit in digits {
            pad.press(.digit(digit.wholeNumberValue ?? 0))
        }
    }

    private func settle(seconds: Double = 30, _ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(seconds)
        while Date() < deadline {
            if condition() {
                return true
            }
            await Task.yield()
            try? await Task.sleep(for: .milliseconds(20))
        }
        return condition()
    }
}
