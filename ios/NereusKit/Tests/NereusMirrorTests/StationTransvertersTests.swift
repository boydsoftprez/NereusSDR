// NereusSDR for iOS: tests for the Core's transverters, what a slice says of its jack, and the notch ceiling they set
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-12-23: Transverters (VHF0-VHF13): first version. J.J. Boyd (KG4VCF),
//   AI-assisted via Claude Code.

import NereusLink
import NereusModels
import Testing
@testable import NereusMirror

@Suite struct StationTransvertersTests {
    static let json = """
    {"ready":true,"transverters":[
      {"slot":0,"name":"144H","enabled":true,"beginMhz":144,"endMhz":146,"loMhz":116,"input":"XvtrIn","transmitThrough":"XvtrOutput"},
      {"slot":1,"name":"144V","enabled":true,"beginMhz":144,"endMhz":146,"loMhz":116,"input":"Rx2","transmitThrough":"ReceiveOnly"},
      {"slot":13,"name":"1296","enabled":false,"beginMhz":1296,"endMhz":1298,"loMhz":1268,"input":"SameAsIfBand","transmitThrough":"AntennaOutput"}]}
    """

    @Test func theTableIsReadBySlotBandAndStackKey() throws {
        let table = try #require(StationTransverters(json: Self.json))
        #expect(table.transverter(slot: 0)?.name == "144H")
        #expect(table.transverter(slot: 1)?.receiveOnly == true)
        #expect(table.transverter(slot: 0)?.receiveOnly == false)
        #expect(table.transverter(band: 28)?.name == "144H")
        #expect(table.transverter(band: 41)?.name == "1296")
        #expect(table.transverter(band: 27) == nil)
        #expect(table.transverter(key: "VHF13")?.name == "1296")
        #expect(table.transverter(key: "20m") == nil)
        #expect(table.transverter(slot: -1) == nil)
        #expect(table.transverter(slot: 5) == nil)
        #expect(StationTransverters(json: "not json") == nil)
    }

    @Test func aRangeCoversItsEdgesOnly() throws {
        let transverter = try #require(StationTransverters(json: Self.json)?.transverter(slot: 0))
        #expect(transverter.covers(hz: 144_000_000))
        #expect(transverter.covers(hz: 144_120_000))
        #expect(!transverter.covers(hz: 143_999_999))
        #expect(!transverter.covers(hz: 146_000_001))
    }

    @Test func anAbsentConflictHasNoWords() {
        #expect(ReceiveConflict(json: nil) == nil)
        #expect(ReceiveConflict(json: "") == nil)
        #expect(ReceiveConflict(json: "[]") == nil)
    }

    /// The words are the desktop flag's (src/gui/SliceFlagPresentationBinding.cpp, receiveConflictText).
    @Test func aConflictReadsAsTheDesktopFlagSaysIt() throws {
        func words(_ holder: Int, tx: Bool = false, kept: Bool = false, names: String = "") throws -> String {
            try #require(ReceiveConflict(json: """
            {"wanted":"XvtrIn","held":"RxOnly1","holderSlice":\(holder),"holderIsTx":\(tx),\
            "keptForListeners":\(kept),"listenerNames":[\(names)]}
            """)).text(rxOnlyInputs: ["EXT1", "EXT2"])
        }
        #expect(try words(1) == "Not receiving: the first receiver is listening on EXT1 for slice B. This slice needs XVTR IN.")
        #expect(try words(0, tx: true)
                == "Not receiving: the first receiver is listening on EXT1 for the transmit slice. This slice needs XVTR IN.")
        #expect(try words(-1, kept: true) == "Not receiving: the first receiver is staying on EXT1. This slice needs XVTR IN.")
        #expect(try words(-1, kept: true, names: #""Phone","Shack""#)
                == "Not receiving: the first receiver is staying on EXT1 while Phone and Shack listen on it. This slice needs XVTR IN.")
    }

    @Test @MainActor func onlyACoreThatOffersThemHasTransverters() {
        let store = MirrorStore(send: { _ in })
        store.apply(.objectCreate(.init(key: "transverters", className: "TransverterFacade", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(Self.json)),
        ])))
        #expect(!store.transvertersOffered)
        #expect(store.transverters == nil)
        #expect(store.notchCeilingHz(radio: 61_440_000) == 61_440_000)
        store.apply(.capabilities(.init(properties: [.init(name: "transvertersVersion", value: .i64(1))])))
        #expect(store.transvertersOffered)
        #expect(store.transverters?.transverters.map(\.name) == ["144H", "144V", "1296"])
        #expect(store.notchCeilingHz(radio: 61_440_000) == 1_298_000_000)
    }
}
