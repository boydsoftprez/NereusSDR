// NereusSDR for iOS: a UI test's calm app: the pictures that move all the time hold still, so a slow runner has time for the test
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation

/// With this launch argument a debug build draws the time strip beside the
/// waterfall once a second and keeps the link's dot and a Roundtable talker's
/// from pulsing: a test waits up to a minute a step for a pulse to end.
/// Nothing a test checks changes. On GitHub's Mac the iPad's longest picture test
/// took 305 to 356 seconds without it and 143 to 151 with it (run
/// 52105906187, 2026-12-27).
enum UITestCalm {
    static let flag = "-NereusCalmDrawing"
    #if DEBUG
    static let on = ProcessInfo.processInfo.arguments.contains(flag)
    #else
    static let on = false
    #endif
}
