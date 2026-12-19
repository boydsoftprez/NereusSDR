// NereusSDR for iOS: iPhone Roundtable ruler hit regions and last transmission
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-19: J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

import Foundation

/// PTT and the directory arrive independently. Freeze what was actually
/// displayed, never a subsequent talker's readings. Times are monotonic seconds.
public struct PhoneReportHold<Row> {
    public private(set) var rows: [Row] = []
    public private(set) var deadline: TimeInterval?
    private var scope: String?
    private var transmitting = false
    private var currentTurn: String?
    private var releasedTurn: String?

    public init() {}

    public mutating func update(keyed: Bool, scope: String?, turn: String?, rows: [Row], now: TimeInterval) {
        if self.scope != scope {
            self = Self()
            self.scope = scope
        }
        guard scope != nil else { return }
        if keyed {
            if !transmitting { dismiss() }
            if let turn, turn != releasedTurn {
                currentTurn = turn
                self.rows = rows
            }
        } else if transmitting {
            releasedTurn = currentTurn ?? releasedTurn
            currentTurn = nil
            if !self.rows.isEmpty { deadline = now + 5 }
        }
        transmitting = keyed
    }

    public func secondsLeft(at now: TimeInterval) -> Int {
        guard let deadline else { return 0 }
        return Int(max(0, deadline - now).rounded(.up))
    }

    public mutating func dismiss() {
        guard !transmitting else { return }
        rows = []
        deadline = nil
    }
}

public enum PhoneRoundtableLayout {
    public struct Group: Equatable {
        public let indices: [Int]
        public let frame: CGRect
    }

    /// The ink stays on the dial. Only the tap targets are grouped. Bound
    /// each group by its first pin so a dense band cannot become one button.
    public static func groups(xs: [CGFloat], bounds: CGRect) -> [Group] {
        let visible = xs.indices.filter { xs[$0] >= bounds.minX && xs[$0] <= bounds.maxX }
            .sorted { xs[$0] == xs[$1] ? $0 < $1 : xs[$0] < xs[$1] }
        var groups: [[Int]] = []
        for i in visible {
            if let first = groups.last?.first, xs[i] - xs[first] < 32 {
                groups[groups.count - 1].append(i)
            } else {
                groups.append([i])
            }
        }
        return groups.indices.map { i in
            let indices = groups[i]
            let start = xs[indices[0]]
            let end = xs[indices[indices.count - 1]]
            let left = i == 0 ? bounds.minX : (xs[groups[i - 1].last ?? indices[0]] + start) / 2
            let right = i + 1 == groups.count ? bounds.maxX : (end + xs[groups[i + 1][0]]) / 2
            let x = max(left, start - 22)
            return Group(indices: indices, frame: CGRect(x: x, y: bounds.minY, width: min(right, end + 22) - x,
                                                         height: bounds.height))
        }
    }

    public struct Panel: Equatable {
        public let frame: CGRect
        public let columns: Int
        public let capacity: Int
        public static let header: CGFloat = 21
        public static let row: CGFloat = 19
    }

    /// Subtract occupied areas without moving any of the radio controls.
    /// Prefer all listeners, then the widest meters. Leave a gap on each edge.
    public static func panel(in bounds: CGRect, avoiding obstacles: [CGRect], count: Int) -> Panel? {
        let minWidth: CGFloat = 112
        let minHeight = Panel.header + Panel.row
        guard bounds.width >= minWidth, bounds.height >= minHeight else { return nil }
        let blocks = obstacles.map { $0.insetBy(dx: -3, dy: -3).intersection(bounds) }.filter { !$0.isEmpty }
        var best: Panel?
        for top in [bounds.minY] + blocks.map(\.maxY) where top + minHeight <= bounds.maxY {
            for bottom in [bounds.maxY] + blocks.map(\.minY) where bottom - top >= minHeight {
                var left = bounds.minX
                let inRow = blocks.filter { $0.maxY > top && $0.minY < bottom }.sorted { $0.minX < $1.minX }
                for block in inRow + [CGRect(x: bounds.maxX, y: top, width: 0, height: 0)] {
                    defer { left = max(left, block.maxX) }
                    let width = min(510, block.minX - left)
                    guard width >= minWidth else { continue }
                    let columns = width >= 360 && count > 1 ? 2 : 1
                    let rows = min(5, Int((bottom - top - Panel.header) / Panel.row),
                                   max(1, (count + columns - 1) / columns))
                    let height = Panel.header + CGFloat(rows) * Panel.row
                    let frame = CGRect(x: left + (block.minX - left - width) / 2, y: top, width: width, height: height)
                    let candidate = Panel(frame: frame, columns: columns, capacity: rows * columns)
                    if let best, (min(best.capacity, count), best.frame.width, -best.frame.minY)
                        >= (min(candidate.capacity, count), width, -top) { continue }
                    best = candidate
                }
            }
        }
        return best
    }
}
