// NereusSDR for iOS: the fold rule: where each slice's flag sits, and which flags fold to a one-line tag
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-11-15: `folded`, the flags folded by a tap on their letter, which
// stay folded wherever they land, the active slice's too. J.J. Boyd
// (KG4VCF), AI-assisted via Claude Code.
// 2026-11-19: keepsSide, whether a wider tag stays on the same side of its
//   line, so the recorder's PAST chip never moves a tag across its dial line
//   (JJ's phone run of PR 808). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-19: fullRight, where a full flag must end: the dBm scale's arrows
//   at the band's top right hid the flag's slice letter (JJ's phone run of
//   PR 808): it slides left to end at their edge, keeping its side of its
//   line, so sideways both flags stay full.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import CoreGraphics

/// The one flag rule for the phone and the iPad (D9, R-IOS-11): every slice
/// keeps its full flag unless it would land on another flag, and then it
/// folds to a one-line tag (letter, frequency, TX badge). The active slice
/// is always full and is placed first, at the top edge, unless its flag
/// was folded by a tap on its letter: a flag folded that way stays folded
/// wherever it lands, until a tap on its tag opens it again.
///
/// Each flag hangs on the side of its line away from the passband, as the
/// desktop's flag does: to the right for a lower-sideband mode, to the left
/// otherwise, and on the other side when that side would leave the band. A
/// folded tag that would land on a flag or a tag already placed drops below
/// it, as the board draws the stack.
///
/// A full flag's footprint is the flag and the column of buttons
/// (close, lock, Record, Play and more) beside it on its line's side, as JJ's board
/// "Flag controls at finger size" places them: two flags hanging the same
/// way fold the second when their lines are closer than the flag, the gap
/// and the column, 246 points at every text size (the redrawn flag of
/// JJ's 2026-09-30 approval: one layout at every size, the round buttons
/// 44 points across).
public enum FlagLayout {
    /// The full flag in the desktop's rows (the board's `#flagbtn-review`,
    /// approved 2026-09-30), 200 points wide: the 44-point header, the
    /// 40-point frequency, a 4-point gap, the 24-point level row and the
    /// 44-point tabs, 158 points in all with its border.
    public static let flagSize = CGSize(width: 200, height: 158)
    /// The same flag in large type: one layout at every text size, where
    /// only the words grow, so the same height.
    public static let largeFlagHeight: CGFloat = 158
    /// The flag with the RADE row (16 points and its 2-point gap).
    public static let radeFlagHeight: CGFloat = 176
    /// The listening flag's owner row, as tall as the header.
    public static let ownerRowHeight: CGFloat = 44
    /// The buttons beside a full flag: close, lock, Record, Play and more,
    /// gray icons with no box, all inside the flag's height (the recording
    /// design of 2026-11-15, the phone's flag look): a column 44 points
    /// across at every text size, five rows 30 points tall, 2 points
    /// apart, 158 points in all, the column 2 points from the flag.
    public static let sideButton: CGFloat = 44
    public static let largeSideButton: CGFloat = 44
    public static let sideGap: CGFloat = 2
    public static let sideButtonCount = 5
    /// One button's row in the column.
    public static let sideRowHeight: CGFloat = 30
    /// The folded tag's height.
    public static let foldedHeight: CGFloat = 28
    /// The gap between a tag and the flag or tag above it.
    public static let stackGap: CGFloat = 6
    /// The folded tag's frequency: bold monospaced at 15 points, whose
    /// characters are 0.6 of the size wide.
    public static let foldedFrequencyPoints: CGFloat = 15
    public static let foldedCharacterWidth: CGFloat = 9
    /// The tag's parts beside its frequency: the padding and border (12),
    /// the letter badge (18), two gaps (12) and the TX badge (28).
    public static let foldedFixedWidth: CGFloat = 70

    /// The column of buttons for buttons `button` points across.
    public static func sideColumnSize(button: CGFloat = sideButton) -> CGSize {
        CGSize(width: button,
               height: CGFloat(sideButtonCount) * sideRowHeight + CGFloat(sideButtonCount - 1) * sideGap)
    }

    /// The `index`th button's place in a column at `column` (0 is close, 4 more).
    public static func sideButtonRect(_ index: Int, column: CGRect) -> CGRect {
        CGRect(x: column.minX, y: column.minY + CGFloat(index) * (sideRowHeight + sideGap),
               width: column.width, height: sideRowHeight)
    }

    /// Where a full flag's column of round buttons sits: beside the flag
    /// on its line's side, and on the flag's far side when the near side
    /// would leave the band, so it never lands on its own flag. A flag the
    /// band has moved away takes its column along.
    public static func sideColumnRect(flag: CGRect, lineX: Double, bandWidth: Double,
                                      column: CGSize = sideColumnSize()) -> CGRect {
        let flagOnLeft = Double(flag.maxX) <= lineX + 0.5
        let right = flag.maxX + sideGap
        let left = flag.minX - sideGap - column.width
        var x = flagOnLeft ? right : left
        if lineX >= 0, lineX <= bandWidth {
            if x < 0 {
                x = right
            } else if Double(x + column.width) > bandWidth {
                x = left
            }
        }
        return CGRect(x: x, y: flag.minY, width: column.width, height: column.height)
    }

    /// The folded tag's size for `frequencyText`.
    public static func foldedSize(frequencyText: String) -> CGSize {
        CGSize(width: foldedFixedWidth + CGFloat(frequencyText.count) * foldedCharacterWidth, height: foldedHeight)
    }

    /// Each slice's placement, in the order of `slices`. `geometry` is the
    /// band's frequency axis in points (its width is the band's width).
    /// `foldedSize` gives a slice's tag size; the default fits its
    /// frequency. `flagHeight` gives a slice's full flag height, which
    /// grows while the flag carries the RADE row or large type; the flag
    /// keeps `flagSize`'s width. `sideColumn` is the round buttons' column
    /// beside each full flag, part of the flag's footprint. `top` is where
    /// the flags start: below the Back to your band bar while the band
    /// shows another slice's display. `folded` names the slices whose flag
    /// was folded by a tap on its letter: always a tag. `keepOut` is what a
    /// folded tag never sits on (the frequency scale, the recorder's play
    /// label): a tag that would land on one drops below it, as below a flag
    /// (PR 808). `fullRight` is where a full flag must end when it is less
    /// than the band's width (the dBm scale's arrows at the top right): a
    /// flag that would run past it keeps its side of its line and slides
    /// left to end there, so its slice letter is never under them (PR 808).
    public static func layout(slices: [BandSlice], activeSliceId: Int?, geometry: BandGeometry,
                              flagSize: CGSize = FlagLayout.flagSize,
                              foldedSize: (BandSlice) -> CGSize = { FlagLayout.foldedSize(frequencyText: $0.frequencyText) },
                              flagHeight: (BandSlice) -> CGFloat = { _ in FlagLayout.flagSize.height },
                              sideColumn: CGSize = FlagLayout.sideColumnSize(), top: CGFloat = 0,
                              folded: (BandSlice) -> Bool = { _ in false },
                              keepOut: [CGRect] = [], fullRight: Double? = nil)
        -> [FlagPlacement] {
        let width = Double(geometry.size.width)
        let fullWidth = min(width, fullRight ?? width)
        // The active slice first, then the others in slice order; the flags
        // folded by their letter last, so their tags stack below the open
        // flags rather than fold them.
        let order = slices.indices.sorted { a, b in
            let aFolded = folded(slices[a])
            let bFolded = folded(slices[b])
            if aFolded != bFolded {
                return bFolded
            }
            let aActive = slices[a].id == activeSliceId
            let bActive = slices[b].id == activeSliceId
            if aActive != bActive {
                return aActive
            }
            return slices[a].id < slices[b].id
        }
        var placed: [CGRect] = []
        var result = [FlagPlacement?](repeating: nil, count: slices.count)
        for index in order {
            let slice = slices[index]
            let lineX = geometry.x(forHz: slice.frequencyHz)
            let isActive = slice.id == activeSliceId
            func footprint(_ flag: CGRect) -> CGRect {
                flag.union(sideColumnRect(flag: flag, lineX: lineX, bandWidth: width, column: sideColumn))
            }
            var fullX = sideX(lineX: lineX, width: Double(flagSize.width), bandWidth: width,
                              lowerSideband: slice.lowerSideband)
            if fullRight != nil {
                // Under the arrows the flag keeps its side and slides left to end at their edge, at
                // most their width off its line: turned to the other side it would land on the
                // other flag sideways and fold it (CI, FlagButtonsShotTests' landscape frames).
                fullX = min(fullX, max(0, fullWidth - Double(flagSize.width)))
            }
            let full = CGRect(x: fullX, y: top, width: flagSize.width, height: flagHeight(slice))
            let fullFootprint = footprint(full)
            if !folded(slice), isActive || !placed.contains(where: { overlaps($0, fullFootprint) }) {
                // A full flag always sits at the top; one that would land on another folds instead.
                placed.append(fullFootprint)
                result[index] = .full(full)
                continue
            }
            let size = foldedSize(slice)
            var rect = CGRect(x: sideX(lineX: lineX, width: Double(size.width), bandWidth: width,
                                       lowerSideband: slice.lowerSideband),
                              y: top, width: size.width, height: size.height)
            var moved = true
            while moved {
                moved = false
                for other in placed + keepOut where overlaps(other, rect) {
                    rect.origin.y = other.maxY + stackGap
                    moved = true
                }
            }
            placed.append(rect)
            result[index] = .folded(rect)
        }
        return result.compactMap { $0 }
    }

    /// The flag's left edge for a line at `lineX`: away from the passband,
    /// flipped when that side would leave the band, then kept on the band.
    /// A line off the band (the band moved away from the slice, D74) takes
    /// its flag with it, so the flag slides off and comes back with the line.
    static func sideX(lineX: Double, width: Double, bandWidth: Double, lowerSideband: Bool) -> Double {
        var x: Double
        if lowerSideband {
            x = lineX
            if x + width > bandWidth {
                x = lineX - width
            }
        } else {
            x = lineX - width
            if x < 0 {
                x = lineX
            }
        }
        guard lineX >= 0, lineX <= bandWidth else {
            return x
        }
        return min(max(x, 0), max(0, bandWidth - width))
    }

    /// A tag `wider` than its usual `width` hangs on the same side of its
    /// line at `lineX` as the usual one, without being pushed back over the
    /// line by the band's edge: what grows the tag (the recorder's PAST
    /// chip) then never moves it across its line, so the tag does not jump
    /// sides when the past starts or ends.
    public static func keepsSide(lineX: Double, width: Double, wider: Double, bandWidth: Double,
                                 lowerSideband: Bool) -> Bool {
        let usual = sideX(lineX: lineX, width: width, bandWidth: bandWidth, lowerSideband: lowerSideband)
        let grown = sideX(lineX: lineX, width: wider, bandWidth: bandWidth, lowerSideband: lowerSideband)
        // Right of the line: starts at it; left: ends at it. Either way within half a point.
        func side(_ x: Double, _ w: Double) -> Int? {
            if abs(x - lineX) < 0.5 {
                return 1
            }
            if abs(x + w - lineX) < 0.5 {
                return -1
            }
            return nil
        }
        guard let before = side(usual, width) else {
            // The usual tag already sits pushed in by an edge: the grown one keeps its left edge.
            return abs(grown - usual) < 0.5
        }
        return side(grown, wider) == before
    }

    /// True when the two rectangles share some area (touching edges do not).
    public static func overlaps(_ a: CGRect, _ b: CGRect) -> Bool {
        a.minX < b.maxX && b.minX < a.maxX && a.minY < b.maxY && b.minY < a.maxY
    }
}
