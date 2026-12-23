// NereusSDR for iOS: which layout the main screen takes: the phone's, the iPad's applet column, or its front panel
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-11-17: PR 808 design calls, the arrangement as an environment value
//   for pages (the Recordings panel's switch). J.J. Boyd (KG4VCF),
//   AI-assisted via Claude Code.
// 2026-12-22: Station logbook plan Task 34, the keyboard's top, for what stays
//   above it while the band stays put. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import CoreGraphics
import SwiftUI

/// The main screen's arrangement (spec section 5.6, D30, D31, R-IOS-24).
/// A phone, or an iPad sharing its screen with another app in a narrow
/// window, takes the phone's layout. A full iPad window on its side takes
/// the applet column, like the desktop's main window: the band on the left
/// and the S-meter, RX and TX in one column on the right. Upright it takes
/// the front panel: the band keeps the whole width, with the S-meter, RX and
/// TX in three columns below it.
enum IPadLayout: Equatable {
    case phone
    case column
    case frontPanel

    /// The applet column's width on its side (the board's column).
    static let columnWidth: CGFloat = 320
    /// Upright, the share of the room under the toolbar the three columns
    /// take; the band keeps the rest (the board's front panel).
    static let frontPanelShare: CGFloat = 0.45
    /// The iPad's layouts need an iPad's room: a window whose shorter side
    /// is at least this, and a regular width. Every iPhone is narrower, and
    /// so is an iPad window shared narrowly with another app.
    static let minimumShorterSide: CGFloat = 600

    /// The arrangement for a screen of `size` (the room under the status
    /// bar, over the tab bar) with the window's width class.
    static func arrangement(horizontal: UserInterfaceSizeClass?, size: CGSize) -> IPadLayout {
        guard horizontal == .regular, min(size.width, size.height) >= minimumShorterSide else {
            return .phone
        }
        return size.width > size.height ? .column : .frontPanel
    }

    /// A bottom safe area taller than any home indicator is a keyboard's.
    private static let keyboardMinimumHeight: CGFloat = 100

    /// The height a keyboard has taken from a root view whose bottom safe area
    /// is `bottomInset`; 0 with none, so the home indicator is not counted.
    static func keyboardRoom(bottomInset: CGFloat) -> CGFloat {
        bottomInset > keyboardMinimumHeight ? bottomInset : 0
    }

    /// The arrangement with a keyboard up: its room comes off the height, which
    /// says nothing of how the iPad is held, so it is read with that room back.
    /// Typing in an applet does not rearrange the screen around the field.
    static func arrangement(horizontal: UserInterfaceSizeClass?, size: CGSize, keyboardRoom: CGFloat) -> IPadLayout {
        arrangement(horizontal: horizontal,
                    size: CGSize(width: size.width, height: size.height + keyboardRoom))
    }

    /// The band's width in a screen `width` wide: on its side, less the
    /// column while it shows.
    func bandWidth(screenWidth width: CGFloat, columnShown: Bool) -> CGFloat {
        switch self {
        case .column:
            return columnShown ? max(width - Self.columnWidth, 0) : width
        case .phone, .frontPanel:
            return width
        }
    }

    /// Upright, the three columns' height under a band and toolbar `height` tall.
    static func frontPanelHeight(underToolbar height: CGFloat) -> CGFloat {
        (max(height, 0) * frontPanelShare).rounded()
    }

    /// The toolbar's corner button that hides the column shows only on its side.
    var hasColumnButton: Bool {
        self == .column
    }

    /// The Core's name sits in the toolbar's middle on an iPad either way up.
    var isIPad: Bool {
        self != .phone
    }
}

extension EnvironmentValues {
    /// The height a keyboard has taken from the app's root (``IPadLayout``).
    @Entry var keyboardRoom: CGFloat = 0
    /// The top of a keyboard that lies over the radio screen, down the whole
    /// screen: while the iPad's Log panel or card has the typing, the band
    /// and PTT stay where they are under it. Infinite otherwise.
    @Entry var keyboardTop: CGFloat = .infinity
    /// The main screen's arrangement as the app's root reads it, for pages
    /// that depend on it (the Recordings panel's switch: no column upright).
    @Entry var iPadLayout: IPadLayout = .phone
}
