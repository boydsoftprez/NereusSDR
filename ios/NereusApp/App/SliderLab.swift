// NereusSDR for iOS: DIAGNOSTIC ONLY, never to be joined: one of each kind of slider, and what each does when no move reaches it
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

#if DEBUG
import NereusModels
import ObjectiveC
import SwiftUI
import UIKit

@MainActor final class SliderLabLog {
    static let shared = SliderLabLog()
    private(set) var lines: [String] = []
    private var start = CACurrentMediaTime()

    func add(_ line: String) {
        lines.append("\(Int((CACurrentMediaTime() - start) * 1_000)) \(line)")
    }

    func clear() {
        lines = []
        start = CACurrentMediaTime()
    }
}

extension UIWindow {
    /// 0 none, 1 every move, 2 every move after the third, 3 the touch is taken away at the fourth, 4 none but a slider grays out 0.6 s into its edit.
    static var labDrops = 0
    static var labMoves = 0
    static let labInstall: Void = {
        guard let old = class_getInstanceMethod(UIWindow.self, #selector(UIWindow.sendEvent(_:))),
              let new = class_getInstanceMethod(UIWindow.self, #selector(UIWindow.labSendEvent(_:))) else {
            return
        }
        method_exchangeImplementations(old, new)
    }()

    /// Passes everything on but, when asked, the moves: a busy app gets the
    /// touch and the lift together.
    @objc func labSendEvent(_ event: UIEvent) {
        if event.type == .touches, let touches = event.allTouches, let touch = touches.first {
            let moves = touches.allSatisfy { $0.phase == .moved || $0.phase == .stationary }
            if touch.phase == .began { UIWindow.labMoves = 0 }
            if moves { UIWindow.labMoves += 1 }
            if UIWindow.labDrops == 3, moves, UIWindow.labMoves == 4 {
                SliderLabLog.shared.add("touch taken away")
                let all = Selector(("_cancelAllTouches"))
                SliderLabLog.shared.add("can cancel \(UIApplication.shared.responds(to: all))")
                if UIApplication.shared.responds(to: all) {
                    _ = UIApplication.shared.perform(all)
                }
                return
            }
            let drops = moves && (UIWindow.labDrops == 1 || (UIWindow.labDrops == 2 && UIWindow.labMoves > 3))
            if !drops {
                SliderLabLog.shared.add("touch phase \(touch.phase.rawValue) x \(touch.location(in: nil).x)")
            }
            if drops {
                return
            }
        }
        labSendEvent(event)
    }
}

private final class RawSlider: UISlider {
    var name = "raw"
    private func say(_ what: String, _ touch: UITouch?) {
        SliderLabLog.shared.add("\(name) \(what) x \(touch.map { "\($0.location(in: self).x)" } ?? "nil") value \(value) tracking \(isTracking)")
    }

    override func beginTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
        say("begin.before", touch)
        let began = super.beginTracking(touch, with: event)
        say("begin.after \(began)", touch)
        return began
    }

    override func continueTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
        let went = super.continueTracking(touch, with: event)
        say("continue", touch)
        return went
    }

    override func endTracking(_ touch: UITouch?, with event: UIEvent?) {
        say("end.before", touch)
        super.endTracking(touch, with: event)
        say("end.after", touch)
    }

    override func cancelTracking(with event: UIEvent?) {
        say("cancel", nil)
        super.cancelTracking(with: event)
    }

    @objc func changed() {
        SliderLabLog.shared.add("\(name) changed \(value) tracking \(isTracking)")
    }
}

private struct RawRow: UIViewRepresentable {
    let reset: Int
    let enabled: Bool

    func makeUIView(context: Context) -> RawSlider {
        let slider = RawSlider(frame: .zero)
        slider.minimumValue = 0
        slider.maximumValue = 100
        slider.accessibilityIdentifier = "lab.raw"
        slider.addTarget(slider, action: #selector(RawSlider.changed), for: .valueChanged)
        return slider
    }

    func updateUIView(_ slider: RawSlider, context: Context) {
        slider.setValue(45, animated: false)
        if slider.isEnabled != enabled {
            SliderLabLog.shared.add("raw isEnabled \(enabled) starts, tracking \(slider.isTracking)")
            slider.isEnabled = enabled
            SliderLabLog.shared.add("raw isEnabled \(enabled) done, tracking \(slider.isTracking)")
        }
    }
}

struct SliderLab: View {
    @State private var reset = 0
    @State private var drops = 0
    @State private var grayed = false
    @State private var rawGrayed = false
    @State private var system = 45.0
    @State private var rotor = 0.0
    @State private var few = 4.0
    @State private var fewSystem = 4.0
    @State private var diversity = -2.0
    @State private var shown = ""
    @State private var stock = 45.0
    @State private var setup = 45.0
    @State private var row = 45.0
    @State private var panel = 45.0
    @State private var volume = 0.45

    private func log(_ line: String) { SliderLabLog.shared.add(line) }

    private func gray(_ began: Bool) {
        guard began, UIWindow.labDrops == 4 else { return }
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) { log("grays out"); grayed = true }
    }

    /// Where the stock slider's own thumb stands.
    private static func native(_ steps: Int) -> String {
        func find(_ view: UIView) -> [UISlider] { (view as? UISlider).map { [$0] } ?? view.subviews.flatMap(find) }
        let windows = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.flatMap(\.windows)
        return windows.flatMap(find).filter { type(of: $0) == UISlider.self }.map { "\($0.value)" }.joined(separator: ",")
    }

    var body: some View {
        VStack(spacing: 6) {
            HStack {
                Button("drops \(drops)") {
                    drops = (drops + 1) % 5
                    UIWindow.labDrops = drops
                }
                .accessibilityIdentifier("lab.drops")
                Button("reset") {
                    reset += 1
                    stock = 45; setup = 45; row = 45; panel = 45; volume = 0.45
                    grayed = false
                    rawGrayed = false
                    if UIWindow.labDrops == 4 { DispatchQueue.main.asyncAfter(deadline: .now() + 2.2) { rawGrayed = true } }
                    system = 45; few = 4; fewSystem = 4; diversity = -2
                    shown = ""
                    SliderLabLog.shared.clear()
                }
                .accessibilityIdentifier("lab.reset")
                Button("show") {
                    shown = SliderLabLog.shared.lines.joined(separator: "\n")
                        + "\nnow stock \(stock) setup \(setup) row \(row) panel \(panel) volume \(volume) system \(system) few \(few) fewSystem \(fewSystem) diversity \(diversity)"
                }
                .accessibilityIdentifier("lab.show")
            }
            .buttonStyle(.bordered)
            RawRow(reset: reset, enabled: !rawGrayed).frame(height: 44)
            Slider(value: Binding(get: { stock }, set: { log("stock set \($0)"); stock = $0 }), in: 0...100, step: 1) {
                log("stock editing \($0)")
            }
            .accessibilityIdentifier("lab.stock")
            SetupSlider(value: Binding(get: { system }, set: { log("system set \($0)"); system = $0 }), range: 0...100,
                        step: 1, identifier: "lab.system", systemTint: .blue) { log("system editing \($0)"); gray($0) }
                .disabled(grayed)
            Slider(value: Binding(get: { few }, set: { log("few set \($0) native \(Self.native(9))"); few = $0 }), in: 0...9, step: 1) {
                log("few editing \($0)")
            }
            .accessibilityIdentifier("lab.few")
            SetupSlider(value: Binding(get: { fewSystem }, set: { log("fewSystem set \($0)"); fewSystem = $0 }), range: 0...9,
                        step: 1, identifier: "lab.fewSystem", systemTint: .blue) { log("fewSystem editing \($0)") }
            ToolPageParts.SliderRow(title: "Div", value: diversity, range: -20...20, shown: { "\(Int($0))" },
                                    identifier: "lab.div", editingChanged: { log("div editing \($0)") },
                                    observesPhysicalLifetime: true, interactionGeneration: 1) {
                log("div sent \($0)")
                diversity = $0
            }
            SetupSlider(value: Binding(get: { setup }, set: { log("setup set \($0)"); setup = $0 }), range: 0...100,
                        step: 1, identifier: "lab.setup") { log("setup editing \($0)"); gray($0) }
                .disabled(grayed)
                .frame(height: 44)
            ToolPageParts.SliderRow(title: "Row", value: row, range: 0...100, shown: { "\(Int($0))" },
                                    identifier: "lab.row", editingChanged: { log("row editing \($0)") }) {
                log("row sent \($0)")
                row = $0
            }
            PanelSliderRow(label: nil, value: panel, range: .init(min: 0, max: 100, step: 1), accessibility: "lab panel") {
                log("panel sent \($0)")
                panel = $0
            }
            .onEditing { log("panel editing \($0)") }
            .accessibilityIdentifier("lab.panel")
            YourVolumeRow(letter: "B", colour: .orange, level: .init(level: volume, muted: false), large: true,
                          setLevel: { level, _ in log("volume sent \(level)"); volume = level }, place: "lab")
            RotorDial(state: .init(heading: 0, target: rotor), enabled: true) { log("rotor \($0)"); rotor = $0 }
                .frame(height: 160)
                .accessibilityIdentifier("lab.rotor")
            Text(shown)
                .font(.system(size: 6))
                .accessibilityIdentifier("lab.log")
            Spacer()
        }
        .padding(.horizontal, 60)
        .padding(.top, 70)
        .onAppear { _ = UIWindow.labInstall }
    }
}
#endif
