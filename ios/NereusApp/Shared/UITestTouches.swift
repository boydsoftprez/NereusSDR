// NereusSDR for iOS: a UI test's busy phone: the app gets a touch and its lift, and none of the sideways moves between
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

#if DEBUG
import ObjectiveC
import UIKit

/// A busy phone can hand the app a touch and its lift together. With this
/// launch argument a debug build drops every sideways move before the app
/// sees it. Moves up and down get through, so a test can scroll to a slider.
enum UITestTouches {
    static let flag = "-NereusDropTouchMoves"

    @MainActor
    static func start(_ arguments: [String]) {
        guard arguments.contains(flag),
              let system = class_getInstanceMethod(UIWindow.self, #selector(UIWindow.sendEvent(_:))),
              let ours = class_getInstanceMethod(UIWindow.self, #selector(UIWindow.nereusSendEventWithoutMoves(_:))) else {
            return
        }
        method_exchangeImplementations(system, ours)
    }
}

private extension UIWindow {
    @objc func nereusSendEventWithoutMoves(_ event: UIEvent) {
        if event.type == .touches, let touches = event.allTouches, !touches.isEmpty,
           touches.allSatisfy({ touch in
               let now = touch.location(in: nil), before = touch.previousLocation(in: nil)
               return touch.phase == .stationary
                   || touch.phase == .moved && abs(now.y - before.y) <= abs(now.x - before.x)
           }) {
            return
        }
        // The system's own sendEvent, since the two are exchanged.
        nereusSendEventWithoutMoves(event)
    }
}
#endif
