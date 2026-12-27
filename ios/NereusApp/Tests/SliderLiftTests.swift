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

    @Test("a finger that rests on the thumb sends nothing, whatever the Core changes meanwhile", arguments: [false, true], [45, 45.3])
    func stillPress(systemLook: Bool, value: Double) throws {
        var log: [String] = []
        let slider = Self.setup(systemLook: systemLook) { log.append($0) }
        slider.show(value)
        let window = Self.window(slider)
        defer { window.isHidden = true }
        for core in [value, 20] {
            log = []
            let finger = Self.finger(on: slider)
            try #require(slider.beginTracking(finger, with: nil))
            // UISlider tells of the value it has at the touch.
            slider.sendActions(for: .valueChanged)
            slider.show(core)
            finger.now = .ended
            slider.endTracking(nil, with: nil)
            slider.sendActions(for: .valueChanged)
            #expect(log == ["began", "ended"], "\(log)")
            #expect(slider.value == Float(core))
        }
    }

    @Test("after a move the Core's newer value is the thumb's once the finger lifts, and is not sent", arguments: [false, true])
    func coreDuringADrag(systemLook: Bool) throws {
        var log: [String] = []
        let slider = Self.setup(systemLook: systemLook) { log.append($0) }
        let window = Self.window(slider)
        defer { window.isHidden = true }
        let finger = Self.finger(on: slider)
        try #require(slider.beginTracking(finger, with: nil))
        slider.setValue(60, animated: false)
        slider.sendActions(for: .valueChanged)
        slider.show(60)
        slider.show(70)
        #expect(abs(slider.value - 60) < 0.01, "the Core's value moved a thumb the finger holds")
        finger.now = .ended
        slider.endTracking(nil, with: nil)
        #expect(log == ["began", "60", "ended"], "\(log)")
        #expect(slider.value == 70)
    }

    @Test("a slider grayed out under the finger ends its edit, after the update that did it, and sends nothing more",
          arguments: [false, true])
    func grayedOut(systemLook: Bool) async throws {
        var log: [String] = []
        let slider = Self.setup(systemLook: systemLook) { log.append($0) }
        let window = Self.window(slider)
        defer { window.isHidden = true }
        let finger = Self.finger(on: slider)
        try #require(slider.beginTracking(finger, with: nil))
        slider.update(enabled: false)
        #expect(log == ["began"], "the edit ended inside the update: \(log)")
        finger.x -= 60
        finger.now = .ended
        slider.endTracking(nil, with: nil)
        try await Task.sleep(for: .milliseconds(50))
        #expect(log == ["began", "ended"], "\(log)")
        #expect(slider.value == 45)
    }

    /// A slider at 45 and a grip on its thumb, which the test moves.
    private static func grip(_ body: (UISlider, Finger, inout SliderGrip, CGFloat) -> Void) {
        let slider = UISlider()
        slider.maximumValue = 100
        slider.value = 45
        let window = Self.window(slider)
        defer { window.isHidden = true }
        let finger = Self.finger(on: slider)
        var grip = SliderGrip(finger, on: slider)
        body(slider, finger, &grip, Self.usable(slider) / 100)
    }

    @Test("a thumb that goes with the finger takes what came with the lift, and only that")
    func goesWithTheFinger() {
        Self.grip { slider, finger, grip, one in
            let start = finger.x
            finger.now = .moved
            finger.x = start - 10 * one
            grip.move(finger, on: slider)
            finger.now = .ended
            #expect(grip.missedValue(on: slider, followsAtOnce: true) == nil)
            finger.x = start - 20 * one
            #expect(abs((grip.missedValue(on: slider, followsAtOnce: true) ?? 0) - 25) < 0.01)
            finger.x = start - 400 * one
            #expect(grip.missedValue(on: slider, followsAtOnce: true) == 0)
            finger.now = .cancelled
            #expect(grip.missedValue(on: slider, followsAtOnce: true) == nil)
        }
    }

    @Test("the system's thumb: its glide past the finger stands, and one that rests short of the finger is put under it")
    func systemsThumb() {
        Self.grip { slider, finger, grip, one in
            let start = finger.x
            finger.now = .moved
            finger.x = start - 20 * one
            grip.move(finger, on: slider)
            finger.now = .ended
            // It was told of the move and stayed where it was.
            #expect(abs((grip.missedValue(on: slider, followsAtOnce: false) ?? 0) - 25) < 0.01)
            slider.value = 25.5
            #expect(grip.missedValue(on: slider, followsAtOnce: false) == nil)
            slider.value = 15
            #expect(grip.missedValue(on: slider, followsAtOnce: false) == nil, "a glide past the finger was undone")
            // The rest of the way came with the lift.
            slider.value = 22
            finger.x = start - 40 * one
            #expect(abs((grip.missedValue(on: slider, followsAtOnce: false) ?? 0) - 5) < 0.01)
            // A little way back at the end is no reason to rest short of the finger.
            finger.x = start - 15 * one
            slider.value = 38
            #expect(abs((grip.missedValue(on: slider, followsAtOnce: false) ?? 0) - 30) < 0.01)
            finger.x = start - 20 * one + 1
            slider.value = 45
            #expect(abs((grip.missedValue(on: slider, followsAtOnce: false) ?? 0) - 25) < 1)
            // Back to where it started.
            finger.x = start
            slider.value = 25
            #expect(abs((grip.missedValue(on: slider, followsAtOnce: false) ?? 0) - 45) < 0.01)
        }
    }

    @Test("the system's thumb, dropped on the way back: 45 to the furthest place and back ends at the finger, both ways",
          arguments: [(80.0, 60.0), (10.0, 30.0)])
    func turnedBack(furthest: Double, lift: Double) {
        Self.grip { slider, finger, grip, one in
            let start = finger.x
            finger.now = .moved
            finger.x = start + (furthest - 45) * one
            grip.move(finger, on: slider)
            slider.value = Float(furthest)
            finger.now = .ended
            finger.x = start + (lift - 45) * one
            #expect(abs((grip.missedValue(on: slider, followsAtOnce: false) ?? 0) - lift) < 0.01)
        }
    }

    @Test("a drag that crossed its start and flicked on keeps its glide, also right to left", arguments: [false, true])
    func crossedTheStart(rightToLeft: Bool) {
        Self.grip { slider, finger, grip, one in
            slider.semanticContentAttribute = rightToLeft ? .forceRightToLeft : .forceLeftToRight
            let start = finger.x, way = rightToLeft ? -one : one
            finger.now = .moved
            finger.x = start - 25 * way
            grip.move(finger, on: slider)
            finger.x = start + 15 * way
            grip.move(finger, on: slider)
            finger.now = .ended
            slider.value = 70
            #expect(grip.missedValue(on: slider, followsAtOnce: false) == nil)
            slider.value = 45
            #expect(abs((grip.missedValue(on: slider, followsAtOnce: false) ?? 0) - 60) < 0.01)
        }
    }

    @Test("a finger that hardly moved is a tap on the system's thumb")
    func smallMove() {
        Self.grip { slider, finger, grip, _ in
            finger.x -= SliderGrip.shortPoints - 1
            finger.now = .ended
            #expect(grip.missedValue(on: slider, followsAtOnce: false) == nil)
        }
    }

    @Test("the system's look is SwiftUI's own slider, size and picture", arguments: [9.0, 100.0], [true, false])
    func systemLook(steps: Double, enabled: Bool) async throws {
        let at = (steps * 0.45).rounded()
        let stock = try await Self.shot(Slider(value: .constant(at), in: 0...steps, step: 1).tint(ChromeColours.accent)
            .disabled(!enabled))
        let ours = try await Self.shot(SetupSlider(value: .constant(at), range: 0...steps, step: 1,
                                                   systemTint: ChromeColours.accent).disabled(!enabled))
        #expect(stock.size == ours.size)
        try #require(stock.bytes.count == ours.bytes.count)
        let off = zip(stock.bytes, ours.bytes).count { abs(Int($0) - Int($1)) > 8 }
        #expect(off < 200, "\(off) of \(stock.bytes.count) bytes differ")
    }

    private static func shot(_ view: some View) async throws -> (size: CGSize, bytes: [UInt8]) {
        let size = UIHostingController(rootView: view).sizeThatFits(in: CGSize(width: 240, height: 500))
        let host = UIHostingController(rootView: view.frame(width: 240).padding(20)
            .frame(width: 280, height: 120).background(Color.black).ignoresSafeArea().preferredColorScheme(.dark))
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(x: 0, y: 0, width: 280, height: 120)
        window.windowLevel = .alert + 1
        window.rootViewController = host
        window.isHidden = false
        defer { window.isHidden = true }
        window.layoutIfNeeded()
        try await Task.sleep(for: .milliseconds(500))
        let format = UIGraphicsImageRendererFormat()
        format.scale = 2
        format.preferredRange = .standard
        let image = UIGraphicsImageRenderer(bounds: window.bounds, format: format).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        let drawn = try #require(image.cgImage)
        var bytes = [UInt8](repeating: 0, count: drawn.width * drawn.height * 4)
        let context = try #require(CGContext(data: &bytes, width: drawn.width, height: drawn.height, bitsPerComponent: 8,
                                             bytesPerRow: drawn.width * 4, space: CGColorSpaceCreateDeviceRGB(),
                                             bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
        context.draw(drawn, in: CGRect(x: 0, y: 0, width: drawn.width, height: drawn.height))
        return (size, bytes)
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
