// NereusSDR for iOS: the Driving tab: whichever of its pages is open
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI

/// The Driving tab: the page ``DrivingModel`` says shows. It opens to the
/// road page (``DrivingRoadPage``); Settings holds the receive and transmit rows.
struct DrivingTab: View {
    private let app: AppModel
    private let main: MainScreenModel
    private let flow: ConnectionFlow
    /// The page's own state, which the app keeps. It says nothing when the
    /// band draws: only the band's own view redraws with the band.
    @ObservedObject private var driving: DrivingModel
    /// Whether this tab is the one showing (`tabShown`).
    @Environment(\.bandOnScreen) private var onScreen

    init(app: AppModel, main: MainScreenModel, flow: ConnectionFlow, driving: DrivingModel) {
        self.app = app
        self.main = main
        self.flow = flow
        self.driving = driving
        #if DEBUG
        app.drivingPagesMadeForTesting += 1
        #endif
    }

    var body: some View {
        Group {
            switch driving.page {
            case .settings:
                DrivingSettingsPage(app: app, main: main, flow: flow, model: driving)
            case .road, .wheel:
                // The wheel stands on the road page, in place of its six buttons.
                DrivingRoadPage(app: app, main: main, flow: flow, model: driving)
            case .band, .modes, .slices, .steps:
                DrivingPicker(app: app, main: main, model: driving)
            }
        }
        .background(ChromeColours.panel.ignoresSafeArea(edges: [.top, .horizontal]))
        .onChange(of: onScreen, initial: true) { _, shown in
            if shown {
                driving.appeared()
            } else {
                driving.disappeared()
            }
        }
        .onDisappear { driving.disappeared() }
    }
}

/// The page of large buttons that is open: the bands, the modes, the slices or the steps.
private struct DrivingPicker: View {
    @ObservedObject var app: AppModel
    let main: MainScreenModel
    @ObservedObject var model: DrivingModel

    var body: some View {
        let linkUp = app.connection == .connected
        switch model.page {
        case .band: DrivingBandPage(main: main, model: model, linkUp: linkUp)
        case .modes: DrivingModePage(main: main, model: model, linkUp: linkUp)
        case .slices: DrivingSlicePage(main: main, model: model, linkUp: linkUp)
        case .steps: DrivingStepPage(main: main, model: model, linkUp: linkUp)
        case .road, .wheel, .settings: EmptyView()
        }
    }
}
