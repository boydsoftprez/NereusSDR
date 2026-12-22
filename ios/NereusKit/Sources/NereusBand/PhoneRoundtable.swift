// NereusSDR for iOS: iPhone Roundtable ruler hit regions and last transmission
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-19: J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

import Foundation

/// PTT and the directory arrive independently. Freeze what was actually
/// displayed, never a subsequent talker's readings. Times are monotonic seconds.
public struct PhoneReportHold<Row: Equatable> {
    private var samples: [(row: Row, expiry: TimeInterval)] = []
    public private(set) var deadline: TimeInterval?
    public private(set) var liveTurn: String?
    private var scope: String?
    private var transmitting = false
    private var currentTurn: String?
    private var releasedTurn: String?
    private var releasedRows: [Row] = []
    private var rekeyCutoffMs: Int64?

    public init() {}

    /// BandSlicesModel may already display a drag while the room is still
    /// keyed to the previous frequency or mode family in the mirror.
    public static func matchesDial(hz: Double, family: String?, contextHz: Int64, contextFamily: String) -> Bool {
        hz.rounded() == Double(contextHz) && family == contextFamily
    }

    /// When the room ends just before PTT, the last sample is eligible for
    /// release but must no longer appear as a live measurement.
    public var rows: [Row] {
        liveTurn != nil || deadline != nil ? samples.map(\.row) : []
    }

    public var nextExpiry: TimeInterval? {
        guard transmitting, let expiry = samples.map(\.expiry).min(), expiry.isFinite else { return nil }
        return expiry
    }

    public mutating func expire(at now: TimeInterval) {
        guard transmitting else { return }
        samples.removeAll { $0.expiry <= now }
    }

    public mutating func update(keyed: Bool, scope: String?, turn: String?, rows: [Row], now: TimeInterval,
                                conflictingTurn: Bool = false, wallNowMs: Int64? = nil,
                                measuredAt: KeyPath<Row, Int64>? = nil,
                                lifetime: (Row) -> TimeInterval = { _ in .infinity }) {
        if self.scope != scope {
            self = Self()
            self.scope = scope
        }
        guard scope != nil else { return }
        expire(at: now)
        liveTurn = nil
        if keyed {
            if !transmitting {
                dismiss()
                // turns.py:388-395,416-421 resumes the same turn within 3 s.
                // Capture the wall-clock edge even if its room is not here yet.
                rekeyCutoffMs = wallNowMs
            }
            if conflictingTurn {
                // A double or another speaker invalidates even the pending
                // release sample. Ignore delayed repeats of the old turn.
                releasedTurn = currentTurn ?? releasedTurn
                currentTurn = nil
                rekeyCutoffMs = nil
                samples = []
            } else if let turn {
                currentTurn = turn
                liveTurn = turn
                samples = rows.compactMap { row in
                    if turn == releasedTurn {
                        // rooms.py:389 carries the reporter's Unix ms. A clock
                        // slightly ahead is allowed (service.py:693-695), so
                        // never replay an unchanged pre-release measurement.
                        guard let rekeyCutoffMs, let measuredAt,
                              row[keyPath: measuredAt] >= rekeyCutoffMs,
                              !releasedRows.contains(row) else { return nil }
                    }
                    let remaining = lifetime(row)
                    return remaining > 0 ? (row, now + remaining) : nil
                }
            }
        } else if transmitting {
            if let currentTurn {
                releasedTurn = currentTurn
                releasedRows = samples.map(\.row)
            }
            currentTurn = nil
            if !samples.isEmpty { deadline = now + 5 }
        }
        transmitting = keyed
    }

    public func secondsLeft(at now: TimeInterval) -> Int {
        guard let deadline else { return 0 }
        return Int(max(0, deadline - now).rounded(.up))
    }

    public mutating func dismiss() {
        guard !transmitting else { return }
        samples = []
        deadline = nil
    }
}

public enum PhoneRoundtableLayout {
    public struct Group: Equatable {
        public let indices: [Int]
        public let frame: CGRect
        public let pins: CGRect
    }

    /// The ink stays on the dial. Only the tap targets are grouped. Bound
    /// each group by its first pin so a dense band cannot become one button.
    public static func groups(xs: [CGFloat], bounds: CGRect, avoiding flags: [CGRect] = []) -> [Group] {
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
            var frame = CGRect(x: x, y: bounds.minY, width: min(right, end + 22) - x, height: bounds.height)
            // The dial lies on the edge of its VFO. Keep the full glyph
            // (including a double) and its tap target clear of the flag.
            var pins = CGRect(x: start - 9, y: bounds.maxY - 11, width: end - start + 18, height: 10)
            for flag in flags.sorted(by: { $0.maxY < $1.maxY }) where flag.intersects(pins) {
                frame.origin.y = flag.maxY
                pins.origin.y = frame.minY + 2
            }
            return Group(indices: indices, frame: frame, pins: pins)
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
