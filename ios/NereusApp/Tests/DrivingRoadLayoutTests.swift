// NereusSDR for iOS: the Driving road page's parts at every size: inside the safe area, none over another, the buttons large
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

@testable import NereusSDR
import SwiftUI
import Testing

/// One screen the road page is drawn on.
struct DrivingScreen: Sendable, CustomStringConvertible {
    let description: String
    let size: CGSize
    let safeArea: UIEdgeInsets
    var type = DynamicTypeSize.large
    var iPad = false

    var sideways: Bool { size.width > size.height }

    /// The tab bar's own height under the page, as it draws on each.
    var barHeight: CGFloat { iPad ? 61 : sideways ? 35 : 55 }

    static let all: [DrivingScreen] = WalkShape.all.map {
        DrivingScreen(description: $0.description, size: $0.screen, safeArea: $0.safeArea, type: $0.type)
    } + [
        DrivingScreen(description: "402-upright", size: CGSize(width: 402, height: 874),
                      safeArea: UIEdgeInsets(top: 62, left: 0, bottom: 34, right: 0)),
        DrivingScreen(description: "402-sideways", size: CGSize(width: 874, height: 402),
                      safeArea: UIEdgeInsets(top: 0, left: 62, bottom: 21, right: 62)),
    ] + [("mini", CGSize(width: 744, height: 1133)), ("13inch", CGSize(width: 1032, height: 1376))].flatMap { name, size in
        [DrivingScreen(description: "ipad-\(name)-upright", size: size,
                       safeArea: UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0), iPad: true),
         DrivingScreen(description: "ipad-\(name)-sideways", size: CGSize(width: size.height, height: size.width),
                       safeArea: UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0), iPad: true)]
    }
}

@Suite("Driving road layout")
struct DrivingRoadLayoutTests {
    @Test("the six parts lie inside the safe area, none over another, and the buttons are large", arguments: DrivingScreen.all)
    func fits(_ screen: DrivingScreen) throws {
        let size = CGSize(width: screen.size.width, height: screen.size.height - screen.barHeight)
        let insets = EdgeInsets(top: screen.safeArea.top, leading: screen.safeArea.left,
                                bottom: screen.safeArea.bottom, trailing: screen.safeArea.right)
        let frames = DrivingRoadLayout.frames(in: size, insets: insets)
        let safe = CGRect(origin: .zero, size: size).inset(by: screen.safeArea)
        #expect(Set(frames.keys) == Set(DrivingRoadLayout.Part.allCases))
        for (part, frame) in frames {
            #expect(safe.contains(frame), "\(part) at \(frame) leaves \(safe)")
            #expect(frame.width > 0 && frame.height > 0, "\(part) is \(frame.size)")
            for (other, place) in frames where other != part {
                #expect(!frame.intersects(place), "\(part) lies over \(other)")
            }
        }
        let measures = DrivingRoadLayout.Measures(safe.size)
        #expect(measures.sideways == screen.sideways && measures.large == screen.iPad)
        let buttons = try #require(frames[.buttons])
        let ptt = try #require(frames[.ptt])
        let meter = try #require(frames[.meter])
        let frequency = try #require(frames[.frequency])
        #expect(try #require(frames[.bandView]).height >= 56)
        if screen.sideways {
            #expect(buttons.height >= 50)
            #expect(ptt.minY == safe.minY + measures.margins.top && ptt.maxY == safe.maxY - measures.margins.bottom)
            #expect(ptt.maxX == safe.maxX - measures.margins.trailing)
            #expect(meter.minX > frequency.maxX && meter.midY == frequency.midY)
        } else {
            #expect((buttons.height - measures.buttonGap) / 2 >= 60)
            #expect(ptt.height >= 68)
            #expect(meter.minY > frequency.maxY)
        }
    }
}
