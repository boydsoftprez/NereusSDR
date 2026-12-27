// NereusSDR for iOS: DIAGNOSTIC ONLY, never joined: counts how often each drawing redraws
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import os

enum DrawCount {
    static let calm = ProcessInfo.processInfo.arguments.contains("-NereusCalm")
    private static let counts = OSAllocatedUnfairLock(initialState: [String: Int]())

    @discardableResult
    static func hit(_ name: String) -> Bool {
        counts.withLock { $0[name, default: 0] += 1 }
        return true
    }

    /// Every 5 seconds: the redraws since the last line.
    static func start() {
        Thread.detachNewThread {
            while true {
                let from = Date()
                Thread.sleep(forTimeInterval: 5)
                let took = Date().timeIntervalSince(from)
                let now = counts.withLock { state in
                    let kept = state
                    state = [:]
                    return kept
                }
                let line = "calm \(calm) over \(String(format: "%.1f", took)) s: "
                    + now.sorted { $0.key < $1.key }.map { "\($0.key) \($0.value)" }.joined(separator: ", ")
                try? line.write(toFile: "/tmp/nereus-draws.txt", atomically: false, encoding: .utf8)
            }
        }
    }
}
