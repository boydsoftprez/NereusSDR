// NereusSDR for iOS: the Core's receive plugins (FX), read from its mirrored rxPlugins object
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// The Core's receive plugins, as its `rxPlugins` object sends them (feature
/// `rxPlugins` 1, link document section 7.1): what the Core can load, and
/// each slice's plugin with its controls. The phone only reads it; the
/// `rxPlugins.*` verbs change it. Names and a control's words are the
/// plugin's own. Keys the phone does not know are ignored, and a document
/// of the wrong shape decodes to nil.
public struct RxPlugins: Equatable, Sendable {
    public static let objectKey = "rxPlugins"
    public static let capability = "rxPluginsVersion"
    /// The most controls the Core sends for one plugin.
    public static let maximumControls = 24
    /// A control has at most this many steps here, whatever a plugin says.
    static let maximumSteps = 10_000

    public struct Plugin: Equatable, Sendable, Identifiable, Decodable {
        public let id: String
        public let name: String
        public let vendor: String
    }

    /// What the slice's plugin is doing. One the phone does not know, from a
    /// newer Core, reads as ``unavailable``.
    public enum Status: String, Sendable {
        case none, off, on, bypassed, notInstalled, unavailable, loading, skipped
    }

    public struct Control: Equatable, Sendable, Identifiable {
        public let id: UInt32
        public let name: String
        public let unit: String
        /// 0 to 1.
        public let value: Double
        public let factory: Double
        /// 0 continuous, 1 a switch, more for that many steps.
        public let steps: Int
        /// The plugin's own words for ``value``.
        public let text: String

        public var isSwitch: Bool { steps == 1 }
        public var label: String { unit.isEmpty ? name : "\(name) (\(unit))" }
    }

    public struct Slice: Equatable, Sendable {
        public let slice: Int
        /// The plugin's id; empty when none is chosen.
        public let pluginId: String
        public let name: String
        public let vendor: String
        public let on: Bool
        public let status: Status
        /// The Core's words for ``Status/bypassed``; empty otherwise.
        public let reason: String
        public let delayMs: Double
        /// How many controls the plugin has; ``controls`` holds the first.
        public let controlCount: Int
        public let controls: [Control]
    }

    /// False on a Core built without plugins.
    public let available: Bool
    public let scanning: Bool
    /// An app too old to wait for a starting plugin is connected to the Core.
    public let olderAppConnected: Bool
    public let plugins: [Plugin]
    /// The files the Core could not read; an empty name is a search that did
    /// not finish.
    public let failures: [String]
    public let slices: [Slice]

    /// The Core is starting a plugin, which holds the thread that answers
    /// this phone and that would act on a key.
    public var isLoading: Bool { slices.contains { $0.status == .loading } }

    public func slice(_ id: Int?) -> Slice? {
        slices.first { $0.slice == id }
    }

    public init?(catalog: String, slices: String) {
        guard let catalog = try? JSONDecoder().decode(CatalogDocument.self, from: Data(catalog.utf8)),
              let document = try? JSONDecoder().decode(SlicesDocument.self, from: Data(slices.utf8)) else {
            return nil
        }
        available = catalog.available
        scanning = catalog.scanning
        olderAppConnected = catalog.olderAppConnected ?? false
        plugins = catalog.plugins.filter { !$0.id.isEmpty }
        failures = catalog.failures
        self.slices = document.slices.map { raw in
            Slice(slice: raw.slice, pluginId: raw.id, name: raw.name, vendor: raw.vendor, on: raw.on,
                  status: Status(rawValue: raw.status) ?? .unavailable, reason: raw.reason ?? "",
                  delayMs: raw.delayMs, controlCount: raw.controlCount,
                  controls: raw.controls.prefix(Self.maximumControls).compactMap { control in
                      guard let id = UInt32(exactly: control.id) else {
                          return nil
                      }
                      return Control(id: id, name: control.name, unit: control.unit,
                                     value: min(max(control.value, 0), 1),
                                     factory: min(max(control.default, 0), 1),
                                     steps: min(max(control.steps, 0), Self.maximumSteps), text: control.text)
                  })
        }
    }

    private struct CatalogDocument: Decodable {
        let available: Bool
        let scanning: Bool
        let olderAppConnected: Bool?
        let plugins: [Plugin]
        let failures: [String]
    }

    private struct SlicesDocument: Decodable {
        let slices: [RawSlice]
    }

    private struct RawSlice: Decodable {
        let slice: Int
        let id: String
        let name: String
        let vendor: String
        let on: Bool
        let status: String
        let reason: String?
        let delayMs: Double
        let controlCount: Int
        let controls: [RawControl]
    }

    private struct RawControl: Decodable {
        let id: Int64
        let name: String
        let unit: String
        let value: Double
        let `default`: Double
        let steps: Int
        let text: String
    }
}

extension MirrorStore {
    /// The Core's receive plugins; nil on a Core that sends none.
    public var rxPlugins: RxPlugins? {
        guard let object = object(RxPlugins.objectKey), case .text(let catalog)? = object["catalog"],
              case .text(let slices)? = object["slices"] else {
            return nil
        }
        return RxPlugins(catalog: catalog, slices: slices)
    }
}
