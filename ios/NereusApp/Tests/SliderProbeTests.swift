// NereusSDR for iOS: DIAGNOSTIC ONLY, never to be joined: how SwiftUI sets up its own slider, against ours
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI
import Testing
import UIKit
@testable import NereusSDR

@MainActor @Suite("Slider probe", .serialized)
struct SliderProbeTests {
    private func find(_ view: UIView) -> UISlider? {
        if let slider = view as? UISlider { return slider }
        for sub in view.subviews { if let slider = find(sub) { return slider } }
        return nil
    }

    private func shot(_ view: AnyView, _ name: String) async throws -> (UIImage, CGSize) {
        let host = UIHostingController(rootView: view.frame(width: 240).padding(20).background(Color.black).ignoresSafeArea().preferredColorScheme(.dark))
        let own = UIHostingController(rootView: view).sizeThatFits(in: CGSize(width: 240, height: 500))
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(x: 0, y: 0, width: 280, height: 120)
        window.windowLevel = .alert + 1
        window.rootViewController = host
        window.isHidden = false
        window.layoutIfNeeded()
        try await Task.sleep(for: .milliseconds(500))
        let slider = try #require(find(host.view))
        var config = "none"
        if #available(iOS 26.0, *) { config = slider.trackConfiguration.map { "\($0)" } ?? "nil"; config += " style \(slider.sliderStyle)" }
        print("SLIDERPROBE \(name) fits \(own) frame \(slider.convert(slider.bounds, to: nil)) intrinsic \(slider.intrinsicContentSize) value \(slider.value) \(slider.minimumValue)...\(slider.maximumValue) tint \(String(describing: slider.minimumTrackTintColor)) \(slider.tintColor!) max \(String(describing: slider.maximumTrackTintColor)) thumb \(String(describing: slider.thumbTintColor)) config \(config)")
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in window.drawHierarchy(in: window.bounds, afterScreenUpdates: true) }
        window.isHidden = true
        return (image, own)
    }

    @Test("ours against SwiftUI's", arguments: [9, 27, 100, 1000], [true, false])
    func same(steps: Int, enabled: Bool) async throws {
        let range = 0...Double(steps)
        let at = (Double(steps) * 0.45).rounded()
        let (a, sa) = try await shot(AnyView(Slider(value: .constant(at), in: range, step: 1).tint(ChromeColours.accent).disabled(!enabled)), "stock \(steps) \(enabled)")
        let (b, sb) = try await shot(AnyView(SetupSlider(value: .constant(at), range: range, step: 1, systemTint: ChromeColours.accent).disabled(!enabled)), "ours \(steps) \(enabled)")
        let (x, y) = (bytes(a), bytes(b))
        let off = zip(x, y).filter { abs(Int($0) - Int($1)) > 4 }.count
        print("SLIDERPROBE compare \(steps) \(enabled) sizes \(sa) \(sb) bytes off \(off) of \(x.count)")
    }

    private func bytes(_ image: UIImage) -> [UInt8] {
        let cg = image.cgImage!
        var out = [UInt8](repeating: 0, count: cg.width * cg.height * 4)
        CGContext(data: &out, width: cg.width, height: cg.height, bitsPerComponent: 8, bytesPerRow: cg.width * 4,
                  space: CGColorSpaceCreateDeviceRGB(), bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
            .draw(cg, in: CGRect(x: 0, y: 0, width: cg.width, height: cg.height))
        return out
    }
}
