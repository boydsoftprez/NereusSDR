// NereusSDR for iOS: a slider built on UISlider ends where the finger lifts, though no move came between
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI
import Testing
import UIKit
@testable import NereusSDR

/// A busy phone can hand over the touch and the lift together. UISlider
/// then keeps the value it had at the touch, so the drag was lost.
@Suite("Slider lift", .serialized)
@MainActor
struct SliderLiftTests {
    /// A finger these tests move by hand.
    private final class Finger: UITouch {
        var x: CGFloat = 0
        var now = UITouch.Phase.began
        weak var slider: UIView?
        override var phase: UITouch.Phase { now }
        override var timestamp: TimeInterval { 100 }
        override func location(in view: UIView?) -> CGPoint {
            guard let slider else {
                return .zero
            }
            return slider.convert(CGPoint(x: x, y: slider.bounds.midY), to: view)
        }
        override func previousLocation(in view: UIView?) -> CGPoint { location(in: view) }
    }

    private static func window(_ slider: UISlider) -> UIWindow {
        let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 402, height: 300))
        let host = UIViewController()
        slider.frame = CGRect(x: 40, y: 100, width: 260, height: 44)
        host.view.addSubview(slider)
        window.rootViewController = host
        window.isHidden = false
        window.layoutIfNeeded()
        return window
    }

    /// How far the thumb's middle goes from one end to the other.
    private static func usable(_ slider: UISlider) -> CGFloat {
        let track = slider.trackRect(forBounds: slider.bounds)
        return track.width - slider.thumbRect(forBounds: slider.bounds, trackRect: track, value: slider.value).width
    }

    private static func finger(on slider: UISlider) -> Finger {
        let track = slider.trackRect(forBounds: slider.bounds)
        let finger = Finger()
        finger.slider = slider
        finger.x = slider.thumbRect(forBounds: slider.bounds, trackRect: track, value: slider.value).midX
        return finger
    }

    private static func setup(systemLook: Bool, _ log: @escaping (String) -> Void) -> SetupUISlider {
        let slider = SetupUISlider(frame: .zero, systemLook: systemLook)
        slider.range = 0...100
        slider.step = 1
        slider.onMove = { log("\(Int($0))") }
        slider.onEditingChanged = { log($0 ? "began" : "ended") }
        slider.show(45)
        return slider
    }

    @Test("Setup's slider and the system's: touch and lift together end at the lift", arguments: [false, true], [-20.0, 30.0])
    func setupLift(systemLook: Bool, way: Double) throws {
        var log: [String] = []
        let slider = Self.setup(systemLook: systemLook) { log.append($0) }
        let window = Self.window(slider)
        defer { window.isHidden = true }
        let finger = Self.finger(on: slider)
        try #require(slider.beginTracking(finger, with: nil))
        finger.x += Self.usable(slider) * way / 100
        finger.now = .ended
        slider.endTracking(nil, with: nil)
        let last = "\(45 + Int(way))"
        #expect(log.first == "began" && log.suffix(2) == [last, "ended"], "\(log)")
        #expect(slider.value == Float(45 + way))
        // UISlider can tell of a value of its own after the lift.
        let count = log.count
        slider.setValue(39, animated: false)
        slider.sendActions(for: .valueChanged)
        #expect(log.count == count, "\(log)")
        #expect(slider.value == Float(45 + way))
    }

    @Test("a tap keeps the value, and a slider grayed out under the finger sends nothing more", arguments: [false, true])
    func setupTap(systemLook: Bool) throws {
        var log: [String] = []
        let slider = Self.setup(systemLook: systemLook) { log.append($0) }
        let window = Self.window(slider)
        defer { window.isHidden = true }
        let finger = Self.finger(on: slider)
        try #require(slider.beginTracking(finger, with: nil))
        finger.now = .ended
        slider.endTracking(nil, with: nil)
        #expect(log.filter { $0 != "45" } == ["began", "ended"], "\(log)")
        #expect(slider.value == 45)

        let second = Self.finger(on: slider)
        try #require(slider.beginTracking(second, with: nil))
        slider.isEnabled = false
        second.x -= 60
        second.now = .ended
        slider.endTracking(nil, with: nil)
        #expect(!log.contains { Int($0).map { $0 != 45 } ?? false }, "\(log)")
        #expect(slider.value == 45)
    }

    @Test("once UISlider has followed the finger its own value stands; a thumb that goes with the finger takes the last move from the lift")
    func followed() {
        let slider = UISlider()
        slider.maximumValue = 100
        slider.value = 45
        let window = Self.window(slider)
        defer { window.isHidden = true }
        let finger = Self.finger(on: slider)
        var grip = SliderGrip(finger, on: slider)
        let start = finger.x
        finger.now = .moved
        finger.x = start - Self.usable(slider) / 10
        grip.move(finger, on: slider)
        finger.now = .ended
        #expect(grip.missedValue(on: slider, followsAtOnce: true) == nil)
        #expect(grip.missedValue(on: slider, followsAtOnce: false) == nil)
        finger.x = start - Self.usable(slider) / 5
        #expect(grip.missedValue(on: slider, followsAtOnce: false) == nil)
        #expect(abs((grip.missedValue(on: slider, followsAtOnce: true) ?? 0) - 25) < 0.01)
        finger.x = start - 4 * Self.usable(slider)
        #expect(grip.missedValue(on: slider, followsAtOnce: true) == 0)
        finger.now = .cancelled
        #expect(grip.missedValue(on: slider, followsAtOnce: true) == nil)
    }

    @Test("Diversity's slider: touch and lift together end at the lift, and a later value of UISlider's own is not the operator's",
          arguments: [-10.0, 12.0])
    func diversityLift(way: Double) throws {
        var log: [String] = []
        let slider = ToolPageParts.DiversitySliderControl(frame: .zero)
        slider.configure(value: -2, range: -20...20, step: 1, generation: 1, enabled: true, callbacks: .init(
            canBegin: { true }, began: { log.append("began") }, moved: { next, _ in log.append("moved \(next)"); return true },
            ended: { last, _ in log.append("ended \(last)") }, cancelled: { log.append("cancelled") }, adjusted: { _, _ in true }))
        let window = Self.window(slider)
        defer { window.isHidden = true }
        let finger = Self.finger(on: slider)
        try #require(slider.beginTracking(finger, with: nil))
        finger.x += Self.usable(slider) * way / 40
        finger.now = .ended
        slider.endTracking(nil, with: nil)
        #expect(log.first == "began" && log.last == "ended \(-2 + way)", "\(log)")
        let count = log.count
        slider.setValue(-5.6, animated: false)
        slider.sendActions(for: .valueChanged)
        #expect(log.count == count, "\(log)")
        #expect(slider.presentationValue == -2 + way)
    }
}
