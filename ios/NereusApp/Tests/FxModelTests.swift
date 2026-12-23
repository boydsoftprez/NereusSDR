// NereusSDR for iOS: FX against a stand-in Core: what the button and sheet show, the verbs sent, and the Core's answers
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMirror
@testable import NereusSDR
import Testing

@Suite("FX", .serialized, .timeLimit(.minutes(2)))
@MainActor
struct FxModelTests {
    /// The band fixture's app with ``UITestFx`` behind it.
    @MainActor
    private struct Rig {
        let app: AppModel
        var fx: FxModel { app.main.rx.fx }
        let core: UITestFx?
        let suite: String

        init(arguments: [String] = [UITestBand.argument, UITestBand.bandMenuArgument, UITestFx.argument]) throws {
            suite = "FxModelTests-\(UUID().uuidString)"
            app = AppModel(displaySettings: BandDisplaySettingsStore(defaults: try #require(UserDefaults(suiteName: suite))))
            UITestBand.show(app, arguments: arguments, environment: [:])
            core = UITestBand.fx
        }

        func close() {
            UserDefaults.standard.removePersistentDomain(forName: suite)
        }
    }

    private func args(_ invoke: LinkMessage.CommandInvoke?) -> [String: LinkMessage.PropertyValue] {
        Dictionary(uniqueKeysWithValues: (invoke?.args ?? []).map { ($0.name, $0.value) })
    }

    @Test("with nothing chosen the button opens the sheet, and the Core looks for plugins once")
    func opensTheSheet() async throws {
        let rig = try Rig()
        defer { rig.close() }
        let core = try #require(rig.core)
        #expect(await Eventually.holds { rig.fx.reason == nil && rig.fx.slice?.status == RxPlugins.Status.none })
        #expect(rig.fx.buttonLabel == "FX")
        #expect(!rig.fx.lit)
        #expect(rig.fx.plugins.map(\.name) == ["Voice Clean", "Slow Starter"])
        rig.fx.tap()
        #expect(rig.fx.sheet == .rxPanel)
        #expect(await Eventually.holds { core.log.map(\.verb) == ["rxPlugins.scan"] })
        rig.fx.sheet = nil
        rig.fx.openSheet(from: .flag)
        #expect(rig.fx.sheet == .flag)
        try await Task.sleep(for: .milliseconds(100))
        #expect(core.log.count == 1)
    }

    @Test("choosing, off and on, and a control, each with the verb's own arguments")
    func changes() async throws {
        let rig = try Rig()
        defer { rig.close() }
        let core = try #require(rig.core)
        #expect(await Eventually.holds { rig.fx.reason == nil && rig.fx.slice != nil })
        rig.fx.choose(try #require(rig.fx.plugins.first))
        #expect(await Eventually.holds { rig.fx.lit && rig.fx.pluginName == "Voice Clean" })
        #expect(args(core.log.last) == ["sliceId": .i64(0), "identifier": .utf8("vst3:11")])

        rig.fx.tap()
        #expect(await Eventually.holds { rig.fx.slice?.status == .off })
        #expect(core.log.last?.verb == "rxPlugins.setOn")
        #expect(args(core.log.last) == ["sliceId": .i64(0), "on": .bool(false)])
        rig.fx.tap()
        #expect(await Eventually.holds { rig.fx.lit })

        let gain = try #require(rig.fx.slice?.controls.first)
        #expect(gain.text == "0.0 dB")
        rig.fx.set(gain, to: 0.75)
        // Shown at once, in a percentage until the plugin's words arrive.
        #expect(rig.fx.value(gain) == 0.75)
        #expect(rig.fx.text(gain, at: 0.75) == "75%")
        #expect(await Eventually.holds { rig.fx.held.isEmpty && rig.fx.slice?.controls.first?.text == "12.0 dB" })
        #expect(args(core.log.last) == ["sliceId": .i64(0), "parameterId": .i64(1), "value": .f64(0.75)])

        // Moved on the Core, in the plugin's own window: the phone follows.
        core.setGain(0.25)
        #expect(await Eventually.holds { rig.fx.slice.map { rig.fx.value($0.controls[0]) } == 0.25 })
        let eco = try #require(rig.fx.slice?.controls.last)
        #expect(eco.isSwitch)

        rig.fx.remove()
        #expect(await Eventually.holds { rig.fx.pluginName == "No plugin chosen" && !rig.fx.lit })
        #expect(core.log.last?.verb == "rxPlugins.clear")
    }

    @Test("a refusal shows the Core's words and moves nothing")
    func refusal() async throws {
        let rig = try Rig()
        defer { rig.close() }
        let core = try #require(rig.core)
        #expect(await Eventually.holds { rig.fx.reason == nil && rig.fx.slice != nil })
        core.refusal = "The radio is transmitting. Choose the plugin when it stops."
        rig.fx.choose(try #require(rig.fx.plugins.first))
        #expect(await Eventually.holds { rig.fx.note == "The radio is transmitting. Choose the plugin when it stops." })
        #expect(rig.fx.slice?.pluginId == "")
        rig.fx.choose(try #require(rig.fx.plugins.first))
        #expect(await Eventually.holds { rig.fx.note == nil && rig.fx.lit })
    }

    @Test("while a plugin starts the button says so, and a press is refused here")
    func loading() async throws {
        let rig = try Rig(arguments: [UITestBand.argument, UITestBand.bandMenuArgument, UITestBand.keyedArgument,
                                      UITestFx.argument])
        defer { rig.close() }
        let core = try #require(rig.core)
        #expect(await Eventually.holds { rig.fx.reason == nil && rig.fx.slice != nil })
        rig.fx.choose(try #require(rig.fx.plugins.last))
        #expect(await Eventually.holds { rig.fx.coreLoading && rig.fx.buttonLabel == "FX\u{2026}" })
        #expect(rig.fx.statusText?.contains("Transmit waits") == true)
        core.finishLoading()
        #expect(await Eventually.holds { !rig.fx.coreLoading && rig.fx.lit })
        for (status, words) in [("bypassed", "too slow"), ("skipped", "Choose it again"),
                                ("notInstalled", "not installed"), ("somethingNew", "does not run")] {
            core.setStatus(status)
            #expect(await Eventually.holds { rig.fx.warning && rig.fx.statusText?.contains(words) == true })
        }
        core.setStatus("bypassed", reason: "Bypassed during RADE.")
        #expect(await Eventually.holds { rig.fx.statusText == "Bypassed during RADE." })
    }

    @Test("a Core without plugins leaves FX greyed with the reason")
    func olderCore() async throws {
        let rig = try Rig(arguments: [UITestBand.argument, UITestBand.bandMenuArgument])
        defer { rig.close() }
        #expect(await Eventually.holds { rig.fx.reason == FxModel.needsNewerCoreText })
        rig.fx.tap()
        #expect(rig.fx.sheet == nil)
        #expect(!rig.fx.coreLoading)
    }
}
