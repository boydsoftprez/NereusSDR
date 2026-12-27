// NereusSDR for iOS: where each part of the Driving tab's road page stands, at every size, with nothing to scroll
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI

/// The road page's six parts (docs/architecture/2026-12-27-driving-mode-design.md,
/// section 5). Upright they stand one under the other; sideways PTT takes the
/// right edge from top to bottom, the meter stands beside the frequency and
/// the six buttons are one row. Everything always fits: the band view gives
/// up its height first, so the buttons and PTT stay large.
enum DrivingRoadLayout {
    enum Part: CaseIterable {
        case top, frequency, meter, bandView, buttons, ptt
    }

    /// The smallest a button may be, upright and sideways.
    static let smallestButton: CGFloat = 60
    static let smallestButtonSideways: CGFloat = 50
    /// The smallest band view and PTT, where there is room for them.
    private static let smallestBand: CGFloat = 64
    private static let smallestPtt: CGFloat = 68
    private static let topHeight: CGFloat = 44
    /// From this much in its shorter direction the page is an iPad's.
    private static let largeFrom: CGFloat = 600

    /// The page's sizes, from the room it has.
    struct Measures: Equatable {
        let sideways: Bool
        /// An iPad's: everything larger.
        let large: Bool
        /// An upright phone less than 400 points wide.
        let narrow: Bool
        let gap: CGFloat
        /// Between the page and PTT, sideways.
        let columnGap: CGFloat
        /// Between the six buttons.
        let buttonGap: CGFloat
        let margins: EdgeInsets
        /// The frequency's size below 10 MHz, and from there up, a digit longer.
        let frequencyPoints: CGFloat
        let longFrequencyPoints: CGFloat
        let scalePoints: CGFloat
        let scaleHeight: CGFloat
        let barHeight: CGFloat
        let readingPoints: CGFloat
        /// The reading's unit, and the SWR.
        let unitPoints: CGFloat
        let readingWidth: CGFloat

        init(_ size: CGSize) {
            sideways = size.width > size.height
            large = min(size.width, size.height) >= DrivingRoadLayout.largeFrom
            narrow = size.width < 400 && !sideways
            gap = large ? 16 : sideways ? 8 : narrow ? 7 : 10
            columnGap = large ? 16 : 12
            buttonGap = large ? 16 : sideways ? 8 : narrow ? 7 : 10
            margins = large ? EdgeInsets(top: 16, leading: 20, bottom: 20, trailing: 20)
                : EdgeInsets(top: 8, leading: 10, bottom: 10, trailing: 10)
            if sideways {
                frequencyPoints = min(max(size.width * 0.06, 30), 60)
                longFrequencyPoints = frequencyPoints
            } else {
                frequencyPoints = min(max(size.width * 0.176, 40), 132)
                longFrequencyPoints = min(max(size.width * 0.158, 34), 118)
            }
            scalePoints = large ? 22 : sideways ? 12 : 14
            scaleHeight = large ? 32 : sideways ? 17 : 20
            barHeight = large ? 28 : 20
            readingPoints = large ? 44 : sideways ? 21 : 26
            unitPoints = large ? 22 : sideways ? 12 : 14
            readingWidth = large ? 170 : sideways ? 74 : 92
        }

        var frequencyHeight: CGFloat { (frequencyPoints + 10).rounded(.up) }

        var meterHeight: CGFloat {
            max(scaleHeight + barHeight, (readingPoints * 1.05 + unitPoints * 1.2).rounded(.up))
        }
    }

    /// Each part's place on a page of `size`, `insets` of it outside the safe area.
    static func frames(in size: CGSize, insets: EdgeInsets) -> [Part: CGRect] {
        let safe = CGSize(width: max(size.width - insets.leading - insets.trailing, 0),
                          height: max(size.height - insets.top - insets.bottom, 0))
        let measures = Measures(safe)
        let margins = measures.margins
        let page = CGRect(x: insets.leading + margins.leading, y: insets.top + margins.top,
                          width: max(safe.width - margins.leading - margins.trailing, 0),
                          height: max(safe.height - margins.top - margins.bottom, 0))
        return measures.sideways ? sideways(page, measures) : upright(page, measures)
    }

    private static func upright(_ page: CGRect, _ measures: Measures) -> [Part: CGRect] {
        let gap = measures.gap
        let free = page.height - topHeight - measures.frequencyHeight - measures.meterHeight - 5 * gap
        let buttons = max((free * 1.25 / 3.25).rounded(.down), 2 * smallestButton + measures.buttonGap)
        let ptt = max(((free - buttons) / 2).rounded(.down), smallestPtt)
        var y = page.minY
        func next(_ height: CGFloat) -> CGRect {
            defer { y += max(height, 0) + gap }
            return CGRect(x: page.minX, y: y, width: page.width, height: max(height, 0))
        }
        return [.top: next(topHeight), .frequency: next(measures.frequencyHeight), .meter: next(measures.meterHeight),
                .bandView: next(free - buttons - ptt), .buttons: next(buttons), .ptt: next(ptt)]
    }

    private static func sideways(_ page: CGRect, _ measures: Measures) -> [Part: CGRect] {
        let gap = measures.gap
        let pttWidth = (page.width * 0.27).rounded(.down)
        let left = max(page.width - pttWidth - measures.columnGap, 0)
        // Wide enough for ten digits and dots, and never most of the row.
        let frequencyWidth = min((measures.frequencyPoints * 5.8 + 16).rounded(.up), left * 0.62)
        let between: CGFloat = 18
        let row = max(measures.frequencyHeight, measures.meterHeight)
        let free = page.height - topHeight - row - 3 * gap
        let buttons = min(max((free / 2.15).rounded(.down), smallestButtonSideways),
                          max(free - smallestBand, smallestButtonSideways))
        let rowY = page.minY + topHeight + gap
        let bandY = rowY + row + gap
        let band = max(free - buttons, 0)
        return [
            .top: CGRect(x: page.minX, y: page.minY, width: left, height: topHeight),
            .frequency: CGRect(x: page.minX, y: rowY, width: frequencyWidth, height: row),
            .meter: CGRect(x: page.minX + frequencyWidth + between, y: rowY,
                           width: max(left - frequencyWidth - between, 0), height: row),
            .bandView: CGRect(x: page.minX, y: bandY, width: left, height: band),
            .buttons: CGRect(x: page.minX, y: bandY + band + gap, width: left, height: buttons),
            .ptt: CGRect(x: page.maxX - pttWidth, y: page.minY, width: pttWidth, height: page.height),
        ]
    }
}
