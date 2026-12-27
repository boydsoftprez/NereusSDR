// NereusSDR for iOS: the Core's receive plugin documents, whole, odd and malformed
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusMirror
import Testing

@Suite struct RxPluginsTests {
    private static let catalog = """
    {"available":true,"scanning":false,"plugins":[{"id":"vst3:1","name":"Clear","vendor":"Maker"},{"id":"","name":"x","vendor":""}],\
    "failures":["Broken.vst3"],"later":1}
    """

    private static func slices(status: String = "on", controls: String = "[]") -> String {
        """
        {"slices":[{"slice":2,"id":"vst3:1","name":"Clear","vendor":"Maker","on":true,"status":"\(status)","delayMs":21.3,\
        "controlCount":15,"controls":\(controls)}]}
        """
    }

    @Test func readsBothDocuments() throws {
        let plugins = try #require(RxPlugins(catalog: Self.catalog, slices: Self.slices(controls: """
        [{"id":4294967295,"name":"Gain","unit":"dB","value":0.25,"default":0.5,"steps":0,"text":"-12.0"},\
        {"id":7,"name":"Eco","unit":"","value":1,"default":0,"steps":1,"text":"On"}]
        """)))
        #expect(plugins.available)
        #expect(plugins.plugins.map(\.id) == ["vst3:1"])
        #expect(plugins.failures == ["Broken.vst3"])
        let slice = try #require(plugins.slice(2))
        #expect(slice.status == .on)
        // An earlier Core sends neither of these.
        #expect(slice.reason.isEmpty && !plugins.olderAppConnected)
        #expect(slice.controlCount == 15)
        #expect(slice.controls.map(\.id) == [UInt32.max, 7])
        #expect(slice.controls[0].label == "Gain (dB)")
        #expect(slice.controls[1].isSwitch)
        #expect(plugins.slice(0) == nil)
        #expect(!plugins.isLoading)
    }

    @Test func boundsWhatAPluginSays() throws {
        let many = (0..<40).map { #"{"id":\#($0),"name":"c","unit":"","value":9,"default":-3,"steps":2000000,"text":""}"# }
        let plugins = try #require(RxPlugins(catalog: Self.catalog,
                                             slices: Self.slices(controls: "[" + many.joined(separator: ",") + "]")))
        let controls = try #require(plugins.slice(2)).controls
        #expect(controls.count == RxPlugins.maximumControls)
        #expect(controls[0].value == 1 && controls[0].factory == 0 && controls[0].steps == 10_000)
        let odd = try #require(RxPlugins(catalog: Self.catalog, slices: Self.slices(
            controls: #"[{"id":-1,"name":"c","unit":"","value":0,"default":0,"steps":0,"text":""}]"#)))
        #expect(odd.slice(2)?.controls.isEmpty == true)
    }

    @Test func statusesAndShapes() throws {
        #expect(RxPlugins(catalog: Self.catalog, slices: Self.slices(status: "loading"))?.isLoading == true)
        #expect(RxPlugins(catalog: Self.catalog, slices: Self.slices(status: "somethingNew"))?.slice(2)?.status == .unavailable)
        #expect(RxPlugins(catalog: "", slices: "") == nil)
        #expect(RxPlugins(catalog: Self.catalog, slices: #"{"slices":[{"slice":"two"}]}"#) == nil)
    }
}
