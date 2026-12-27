// NereusSDR for iOS: the tab bar's tabs and their order
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

@testable import NereusSDR
import Testing

@Suite("AppTab")
struct AppTabTests {
    @Test("with Driving Mode off, five tabs: Panadapter, Modes, Tools, Radio, Setup")
    func five() {
        #expect(AppTab.shown(drivingMode: false) == [.panadapter, .modes, .tools, .radio, .setup])
        #expect(AppTab.shown(drivingMode: false).map(\.title) == ["Panadapter", "Modes", "Tools", "Radio", "Setup"])
    }

    @Test("with Driving Mode on, Driving stands second of six")
    func six() {
        #expect(AppTab.shown(drivingMode: true) == [.panadapter, .driving, .modes, .tools, .radio, .setup])
        #expect(AppTab.shown(drivingMode: true).map(\.title)
            == ["Panadapter", "Driving", "Modes", "Tools", "Radio", "Setup"])
    }

    @Test("the saved tab comes back, and Panadapter in place of none or of a Driving tab that is off")
    func restored() {
        #expect(AppTab.restored(.driving, drivingMode: false) == .panadapter)
        #expect(AppTab.restored(.driving, drivingMode: true) == .driving)
        for on in [false, true] {
            #expect(AppTab.restored(nil, drivingMode: on) == .panadapter)
            #expect(AppTab.restored(.tools, drivingMode: on) == .tools)
        }
    }

    @Test("the Panadapter and Driving show the band, and the other four do not")
    func showsBand() {
        #expect(AppTab.allCases.filter(\.showsBand) == [.panadapter, .driving])
    }
}
