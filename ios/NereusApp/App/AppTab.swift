// NereusSDR for iOS: the app's tabs in their order on the tab bar, five of them and Driving
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

/// The tab bar's tabs, left to right (spec section 5.1 item 2). Driving is
/// there only with Driving Mode on (``shown(drivingMode:)``).
enum AppTab: String, CaseIterable, Identifiable, Sendable {
    case panadapter
    case driving
    case modes
    case tools
    case radio
    case setup

    var id: String { rawValue }

    /// The tab's name on the tab bar.
    var title: String {
        switch self {
        case .panadapter:
            return "Panadapter"
        case .driving:
            return "Driving"
        case .modes:
            return "Modes"
        case .tools:
            return "Tools"
        case .radio:
            return "Radio"
        case .setup:
            return "Setup"
        }
    }

    /// The tabs to draw, in order: Driving only with Driving Mode on.
    static func shown(drivingMode: Bool) -> [AppTab] {
        drivingMode ? allCases : allCases.filter { $0 != .driving }
    }

    /// The tab to open for the one last shown: Panadapter when there is none,
    /// or when it is not one of the tabs drawn.
    static func restored(_ saved: AppTab?, drivingMode: Bool) -> AppTab {
        guard let saved, shown(drivingMode: drivingMode).contains(saved) else {
            return .panadapter
        }
        return saved
    }

    /// The tab shows the band, so Keep the screen on counts it.
    var showsBand: Bool {
        self == .panadapter || self == .driving
    }
}
