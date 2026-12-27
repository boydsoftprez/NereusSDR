// NereusSDR for iOS: DIAGNOSTIC ONLY, never to be joined: whether a made touch drives Apple's slider
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI
import Testing
import UIKit
@testable import NereusSDR

@MainActor private final class MadeTouch: UITouch {
    var x: CGFloat = 0
    var made = UITouch.Phase.began
    var time: TimeInterval = 100
    weak var target: UIView?
    override var phase: UITouch.Phase { made }
    override var timestamp: TimeInterval { time }
    override var view: UIView? { target }
    override var window: UIWindow? { target?.window }
    override var tapCount: Int { 1 }
    override func location(in view: UIView?) -> CGPoint {
        guard let target else { return .zero }
        return target.convert(CGPoint(x: x, y: target.bounds.midY), to: view)
    }
    override func previousLocation(in view: UIView?) -> CGPoint { location(in: view) }
}

@MainActor @Suite("Slider probe", .serialized)
struct SliderProbeTests {
    private func find(_ view: UIView) -> UISlider? {
        if let slider = view as? UISlider { return slider }
        for sub in view.subviews { if let slider = find(sub) { return slider } }
        return nil
    }

    @Test("made touches", arguments: ["raw", "setup", "stock"], [false, true])
    func made(kind: String, moves: Bool) async throws {
        var log: [String] = []
        var value = 45.0
        let binding = Binding<Double>(get: { value }, set: { value = $0; log.append("set \($0)") })
        let host: UIViewController
        switch kind {
        case "setup":
            host = UIHostingController(rootView: SetupSlider(value: binding, range: 0...100, step: 1) { log.append("editing \($0)") }
                .frame(width: 234, height: 44))
        case "stock":
            host = UIHostingController(rootView: Slider(value: binding, in: 0...100, step: 1) { log.append("editing \($0)") }
                .frame(width: 234, height: 44))
        default:
            host = UIViewController()
            let slider = UISlider(frame: CGRect(x: 50, y: 200, width: 234, height: 44))
            slider.maximumValue = 100
            slider.value = 45
            slider.addAction(UIAction { _ in log.append("changed \(slider.value)") }, for: .valueChanged)
            host.view.addSubview(slider)
        }
        let window = UIWindow(frame: CGRect(x: 0, y: 0, width: 402, height: 874))
        window.rootViewController = host
        window.makeKeyAndVisible()
        window.layoutIfNeeded()
        try await Task.sleep(for: .milliseconds(300))
        let slider = try #require(find(host.view))
        let touch = MadeTouch()
        touch.target = slider
        touch.x = 105
        slider.touchesBegan([touch], with: nil)
        log.append("began tracking \(slider.isTracking) value \(slider.value)")
        if moves {
            for step in 1...6 {
                touch.made = .moved
                touch.x = 105 - CGFloat(step) * 47 / 6
                touch.time += 0.016
                slider.touchesMoved([touch], with: nil)
                log.append("moved \(slider.value)")
            }
        }
        touch.made = .ended
        touch.x = 58
        touch.time += 0.016
        slider.touchesEnded([touch], with: nil)
        log.append("ended tracking \(slider.isTracking) value \(slider.value)")
        try await Task.sleep(for: .milliseconds(1_200))
        log.append("later value \(slider.value) type \(type(of: slider)) thumb \(slider.thumbRect(forBounds: slider.bounds, trackRect: slider.trackRect(forBounds: slider.bounds), value: 45))")
        for line in log { print("SLIDERPROBE \(kind) moves \(moves) | \(line)") }
    }
}
