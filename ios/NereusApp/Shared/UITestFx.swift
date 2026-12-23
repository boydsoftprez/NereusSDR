// NereusSDR for iOS: a stand-in for a Core's receive plugins, for the FX tests and the band fixture
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

#if DEBUG
import Foundation
import NereusLink
import NereusMirror

/// A Core's `rxPlugins` object and the answers to its verbs, holding one
/// slice's plugin as the Core would. Beside ``UITestBand/bandMenuArgument``,
/// ``argument`` puts it behind the band fixture. No plugin runs.
@MainActor
final class UITestFx {
    /// Beside ``UITestBand/bandMenuArgument``: a Core with two plugins and none chosen.
    static let argument = "-NereusFxFixture"
    static let voice = (id: "vst3:11", name: "Voice Clean", vendor: "Example Audio")
    static let slow = (id: "vst3:22", name: "Slow Starter", vendor: "Example Audio")
    static let refusedText = "Choose a plugin for this slice first."

    private let mirror: MirrorStore
    private(set) var log: [LinkMessage.CommandInvoke] = []
    /// The next verb is refused with these words.
    var refusal: String?
    /// Off, a chosen plugin stays loading until ``finishLoading()``.
    var loadsAtOnce = true

    private var chosen: (id: String, name: String, vendor: String)?
    private(set) var on = false
    private var status = "none"
    private var reason = ""
    private var gain = 0.5
    private var eco = 0.0
    private var scanning = false
    private var revision: Int64 = 1

    init(mirror: MirrorStore) {
        self.mirror = mirror
    }

    static let capabilities: [LinkMessage.PropertyEntry] = [
        .init(ordinal: 17, name: RxPlugins.capability, value: .i64(1)),
    ]

    func create() {
        mirror.apply(.schema(.init(className: "RxPluginsFacade", fields: [
            .init(ordinal: 0, name: "catalog", kind: .utf8), .init(ordinal: 1, name: "slices", kind: .utf8),
            .init(ordinal: 2, name: "revision", kind: .i64),
        ])))
        mirror.apply(.objectCreate(.init(key: RxPlugins.objectKey, className: "RxPluginsFacade", properties: [
            .init(ordinal: 0, name: "catalog", value: .utf8(catalog)),
            .init(ordinal: 1, name: "slices", value: .utf8(slices)),
            .init(ordinal: 2, name: "revision", value: .i64(revision)),
        ])))
    }

    /// The slice's plugin as the Core moves it by itself.
    func setGain(_ value: Double) {
        gain = value
        sendSlices()
    }

    func setStatus(_ next: String, reason: String = "") {
        status = next
        self.reason = reason
        sendSlices()
    }

    func finishLoading() {
        setStatus(on ? "on" : "off")
    }

    /// The Core's answer to a verb, after it has acted on it.
    func answer(_ invoke: LinkMessage.CommandInvoke) -> LinkMessage {
        log.append(invoke)
        func result(_ accepted: Bool, _ reason: String = "") -> LinkMessage {
            .commandResult(.init(verb: invoke.verb, id: invoke.id, accepted: accepted, reason: reason,
                                 affected: accepted ? [RxPlugins.objectKey] : []))
        }
        if let words = refusal {
            refusal = nil
            return result(false, words)
        }
        func value(_ name: String) -> LinkMessage.PropertyValue? {
            invoke.args.first { $0.name == name }?.value
        }
        switch invoke.verb {
        case "rxPlugins.scan":
            break
        case "rxPlugins.choose":
            guard case .utf8(let id)? = value("identifier"),
                  let plugin = [Self.voice, Self.slow].first(where: { $0.id == id }) else {
                return result(false, "This plugin is not installed on the computer running the Core.")
            }
            chosen = plugin
            on = true
            status = loadsAtOnce && plugin.id != Self.slow.id ? "on" : "loading"
        case "rxPlugins.clear":
            chosen = nil
            on = false
            status = "none"
        case "rxPlugins.setOn":
            guard chosen != nil, case .bool(let next)? = value("on") else {
                return result(false, Self.refusedText)
            }
            on = next
            status = next ? "on" : "off"
        case "rxPlugins.setParameter":
            guard case .i64(let id)? = value("parameterId"), case .f64(let next)? = value("value") else {
                return result(false, "The Core could not read this request.")
            }
            if id == 1 {
                gain = next
            } else {
                eco = next
            }
        default:
            return result(false, "The Core does not know this request. Updating the Core may help.")
        }
        sendSlices()
        return result(true)
    }

    private func sendSlices() {
        revision += 1
        mirror.apply(.delta(.init(key: RxPlugins.objectKey, properties: [
            .init(ordinal: 1, name: "slices", value: .utf8(slices)),
            .init(ordinal: 2, name: "revision", value: .i64(revision)),
        ])))
    }

    private var catalog: String {
        Self.json(["available": true, "scanning": scanning, "failures": ["Broken.vst3"],
                   "plugins": [Self.voice, Self.slow].map { ["id": $0.id, "name": $0.name, "vendor": $0.vendor] }])
    }

    private var slices: String {
        let running = chosen != nil && status != "loading"
        let controls: [[String: Any]] = running ? [
            ["id": 1, "name": "Voice Gain", "unit": "", "value": gain, "default": 0.5, "steps": 0,
             "text": String(format: "%.1f dB", gain * 48 - 24)],
            ["id": 2, "name": "EcoMode", "unit": "", "value": eco, "default": 0, "steps": 1, "text": eco < 0.5 ? "Off" : "On"],
        ] : []
        return Self.json(["slices": [[
            "slice": 0, "id": chosen?.id ?? "", "name": chosen?.name ?? "", "vendor": chosen?.vendor ?? "", "on": on,
            "status": status, "reason": reason, "delayMs": running ? 21.3 : 0, "controlCount": controls.isEmpty ? 0 : controls.count + 3,
            "controls": controls,
        ] as [String: Any]]])
    }

    private static func json(_ object: [String: Any]) -> String {
        (try? JSONSerialization.data(withJSONObject: object, options: .sortedKeys))
            .flatMap { String(data: $0, encoding: .utf8) } ?? "{}"
    }
}
#endif
