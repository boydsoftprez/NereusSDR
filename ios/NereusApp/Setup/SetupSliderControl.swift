// NereusSDR for iOS: Setup's slider, a UISlider in the workspace look: the track in the inset, the filled part in the glass rim blue, a light raised thumb
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI
import UIKit

/// Where the finger took hold of a UISlider's thumb, and where it lets go.
/// UISlider follows only the moves it is told of, and the system's own thumb
/// can drop those that come right before the lift: on a busy phone, which
/// hands over the touch and the lift together, the drag was lost (measured
/// on iOS 27). The lift's own place then says the value.
@MainActor
struct SliderGrip {
    private let touch: UITouch
    private let startX: CGFloat
    /// The slider's value at the touch.
    let startValue: Double
    private var lastX: CGFloat
    /// The furthest the finger has been to the left and to the right.
    private var leftmost: CGFloat
    private var rightmost: CGFloat

    /// The system's thumb may rest this far short of the finger: it takes
    /// hold only after some movement, so less is a tap.
    static let shortPoints: CGFloat = 10

    init(_ touch: UITouch, on slider: UISlider) {
        self.touch = touch
        startX = touch.location(in: slider).x
        startValue = Double(slider.value)
        lastX = startX
        leftmost = startX
        rightmost = startX
    }

    /// UISlider was told of a move.
    mutating func move(_ touch: UITouch, on slider: UISlider) {
        guard touch === self.touch else {
            return
        }
        lastX = touch.location(in: slider).x
        leftmost = min(leftmost, lastX)
        rightmost = max(rightmost, lastX)
    }

    /// The value under the finger as it lifts, where UISlider missed the way
    /// there; nil when UISlider's own value stands. `followsAtOnce` is a
    /// thumb with its own picture, which goes with the finger point for
    /// point: it misses what came with the lift. The system's thumb glides
    /// on past the finger, away from where it started, and that stands. One
    /// that rests on the near side of the finger has missed the rest of the
    /// way, and one beyond a finger that turned back has missed the way back.
    func missedValue(on slider: UISlider, followsAtOnce: Bool) -> Double? {
        guard touch.phase == .ended else {
            return nil
        }
        let x = touch.location(in: slider).x
        let track = slider.trackRect(forBounds: slider.bounds)
        let thumb = slider.thumbRect(forBounds: slider.bounds, trackRect: track, value: slider.value)
        let low = Double(slider.minimumValue), high = Double(slider.maximumValue)
        guard high > low else {
            return nil
        }
        let mirrored: CGFloat = slider.effectiveUserInterfaceLayoutDirection == .rightToLeft ? -1 : 1
        let perPoint = Double(mirrored) * (high - low) / Double(max(track.width - thumb.width, 1))
        let under = min(max(startValue + Double(x - startX) * perPoint, low), high)
        if followsAtOnce {
            return abs(x - lastX) >= 1 ? under : nil
        }
        let left = min(leftmost, x), right = max(rightmost, x)
        guard max(startX - left, right - startX) >= Self.shortPoints else {
            return nil
        }
        let past = Double(slider.value) - under
        guard abs(past / perPoint) >= Double(Self.shortPoints) else {
            return nil
        }
        // Only the turn on the finger's own side of the start: a drag that
        // crossed the start and flicked on glides as any other.
        let cameBack = x > startX ? right - x : x - left
        let glides = past * (under - startValue) > 0 && cameBack < Self.shortPoints
        return glides ? nil : under
    }
}

/// The UISlider under ``SetupSlider``. Its touch handling is UISlider's own:
/// the value moves only while the thumb is dragged, a tap on the track
/// changes nothing, a drag that starts off the thumb belongs to the page's
/// scroll, and VoiceOver adjusts it. Only the images are the workspace's
/// (spec section 7.1, "Sliders"), and VoiceOver's adjust moves one step.
/// A drag always ends where the finger lifts (``SliderGrip``).
final class SetupUISlider: UISlider {
    /// The values the slider covers.
    var range: ClosedRange<Double> = 0...1 {
        didSet {
            minimumValue = Float(range.lowerBound)
            maximumValue = Float(range.upperBound)
        }
    }
    /// The step the value snaps to; 0 is a slider without steps.
    var step: Double = 0
    /// Called with each new value while the slider is edited.
    var onMove: (Double) -> Void = { _ in }
    /// Called with true when an edit starts and false when it ends, as `Slider` does.
    var onEditingChanged: (Bool) -> Void = { _ in }
    /// What VoiceOver reads as the value in place of UISlider's percentage;
    /// nil keeps the percentage.
    var spokenValue: String?
    /// True from an edit's start to its end.
    private(set) var isEditing = false
    /// The value last handed to `onMove`, so a move that snaps to the same
    /// step hands nothing.
    private var lastMoved: Double?
    /// The value the thumb belongs at while no finger holds it: the last one
    /// handed on, or the one the model has shown since.
    private var resting: Double?
    /// The finger holding the thumb.
    private var grip: SliderGrip?
    /// Drawn as the system draws a slider, not in the workspace look.
    let systemLook: Bool

    init(frame: CGRect, systemLook: Bool = false) {
        self.systemLook = systemLook
        super.init(frame: frame)
        if !systemLook {
            setMinimumTrackImage(SetupSliderImages.filledTrack, for: .normal)
            setMaximumTrackImage(SetupSliderImages.insetTrack, for: .normal)
            setThumbImage(SetupSliderImages.thumb, for: .normal)
            setThumbImage(SetupSliderImages.thumb, for: .highlighted)
        }
        addTarget(self, action: #selector(valueMoved), for: .valueChanged)
    }

    required init?(coder: NSCoder) {
        nil
    }

    /// Shows `number` while no edit is under way; an edit's own value is
    /// never pulled back to the model's.
    func show(_ number: Double) {
        resting = number
        guard !isEditing, !isTracking else {
            return
        }
        lastMoved = nil
        setValue(Float(number), animated: false)
    }

    override func beginTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
        let held = SliderGrip(touch, on: self)
        let began = super.beginTracking(touch, with: event)
        if began {
            grip = held
            editingBegan()
        }
        return began
    }

    override func continueTracking(_ touch: UITouch, with event: UIEvent?) -> Bool {
        grip?.move(touch, on: self)
        return super.continueTracking(touch, with: event)
    }

    override func endTracking(_ touch: UITouch?, with event: UIEvent?) {
        super.endTracking(touch, with: event)
        if isEnabled, let missed = grip?.missedValue(on: self, followsAtOnce: !systemLook) {
            setValue(Float(missed), animated: false)
        }
        if isEditing, isEnabled {
            valueMoved()
        }
        letGo()
    }

    override func cancelTracking(with event: UIEvent?) {
        super.cancelTracking(with: event)
        letGo()
    }

    /// The finger is gone: the edit ends, and the thumb goes to its value.
    private func letGo() {
        grip = nil
        editingEnded()
        if let resting {
            setValue(Float(resting), animated: false)
        }
    }

    override var accessibilityValue: String? {
        get { spokenValue ?? super.accessibilityValue }
        set { super.accessibilityValue = newValue }
    }

    /// VoiceOver's swipe up: one step, sent as one edit.
    override func accessibilityIncrement() {
        adjust(by: 1)
    }

    /// VoiceOver's swipe down: one step, sent as one edit.
    override func accessibilityDecrement() {
        adjust(by: -1)
    }

    /// An edit starts: the finger is on the thumb, or VoiceOver adjusts.
    func editingBegan() {
        guard !isEditing else {
            return
        }
        isEditing = true
        onEditingChanged(true)
    }

    /// An edit ends: the finger lifts or leaves, or VoiceOver's adjust is done.
    func editingEnded() {
        guard isEditing else {
            return
        }
        isEditing = false
        lastMoved = nil
        guard isUpdatingView else {
            onEditingChanged(false)
            return
        }
        // The slider was grayed out under the finger. SwiftUI's state may not
        // change while it updates its views.
        DispatchQueue.main.async { [onEditingChanged] in onEditingChanged(false) }
    }

    /// Enables or disables the slider from a SwiftUI update; a finger on a
    /// slider that can no longer change has let go.
    func update(enabled: Bool) {
        isUpdatingView = true
        defer { isUpdatingView = false }
        isEnabled = enabled
        if !enabled, isEditing {
            cancelTracking(with: nil)
        }
    }

    private var isUpdatingView = false

    /// The thumb moved: snap to the step and hand the value on. UISlider also
    /// tells of the value it had at the touch, which is nobody's choice, and
    /// can tell of one after the lift, when the edit has ended with its own.
    @objc func valueMoved() {
        guard isEditing else {
            if let resting {
                setValue(Float(resting), animated: false)
            }
            return
        }
        let snapped = Self.snapped(Double(value), range: range, step: step)
        if lastMoved == nil, let grip, snapped == Self.snapped(grip.startValue, range: range, step: step) {
            return
        }
        // The system's thumb glides after the finger, so it is put on its step at the lift.
        if Float(snapped) != value, !(systemLook && isTracking) {
            value = Float(snapped)
        }
        guard snapped != lastMoved else {
            return
        }
        lastMoved = snapped
        resting = snapped
        onMove(snapped)
    }

    /// `number` on the nearest step of `range`, inside it.
    static func snapped(_ number: Double, range: ClosedRange<Double>, step: Double) -> Double {
        let clamped = min(max(number, range.lowerBound), range.upperBound)
        guard step > 0 else {
            return clamped
        }
        let steps = ((clamped - range.lowerBound) / step).rounded()
        return min(max(range.lowerBound + steps * step, range.lowerBound), range.upperBound)
    }

    /// One VoiceOver adjust: a step, or a tenth of the range without steps,
    /// as UISlider moves it.
    private func adjust(by direction: Double) {
        guard isEnabled else {
            return
        }
        let amount = step > 0 ? step : (range.upperBound - range.lowerBound) / 10
        let next = Self.snapped(Double(value) + direction * amount, range: range, step: step)
        guard Float(next) != value else {
            return
        }
        editingBegan()
        value = Float(next)
        valueMoved()
        editingEnded()
    }
}

/// The slider's images, drawn once.
enum SetupSliderImages {
    /// The track's height and the thumb's diameter. The board draws a 4
    /// point track (setup-board.html:48); the inset's rim needs 6 to show.
    static let trackHeight: CGFloat = 6
    static let thumbDiameter: CGFloat = 22 // setup-board.html:50

    /// The filled part: kGlassSelBorder (setup-board.html:174).
    static let filledTrack = track(fill: UIColor(WorkspacePalette.glassSelBorder), rim: nil)

    /// The rest of the track: the inset, kInsetBg with its kInsetBorder rim
    /// (spec section 7.1, "Sliders").
    static let insetTrack = track(fill: UIColor(WorkspacePalette.insetBg), rim: UIColor(WorkspacePalette.insetBorder))

    /// The light raised thumb, as the board draws it (setup-board.html:175):
    /// kTitleText to kTextTertiary from top to bottom, a kTextInactive rim.
    static let thumb: UIImage = {
        let size = CGSize(width: thumbDiameter, height: thumbDiameter)
        return UIGraphicsImageRenderer(size: size).image { context in
            let cg = context.cgContext
            let circle = CGRect(origin: .zero, size: size)
            cg.saveGState()
            cg.addEllipse(in: circle)
            cg.clip()
            let colors = [UIColor(WorkspacePalette.titleText).cgColor, UIColor(WorkspacePalette.textTertiary).cgColor]
            if let gradient = CGGradient(colorsSpace: CGColorSpaceCreateDeviceRGB(), colors: colors as CFArray,
                                         locations: [0, 1]) {
                cg.drawLinearGradient(gradient, start: CGPoint(x: 0, y: circle.minY), end: CGPoint(x: 0, y: circle.maxY),
                                      options: [])
            }
            cg.restoreGState()
            cg.setStrokeColor(UIColor(WorkspacePalette.textInactive).cgColor)
            cg.setLineWidth(1)
            cg.strokeEllipse(in: circle.insetBy(dx: 0.5, dy: 0.5))
        }
    }()

    /// A capsule track piece, stretched between its round ends.
    private static func track(fill: UIColor, rim: UIColor?) -> UIImage {
        let radius = trackHeight / 2
        let size = CGSize(width: 2 * radius + 1, height: trackHeight)
        let image = UIGraphicsImageRenderer(size: size).image { _ in
            let shape = UIBezierPath(roundedRect: CGRect(origin: .zero, size: size), cornerRadius: radius)
            fill.setFill()
            shape.fill()
            if let rim {
                let edge = UIBezierPath(roundedRect: CGRect(origin: .zero, size: size).insetBy(dx: 0.5, dy: 0.5),
                                        cornerRadius: radius - 0.5)
                edge.lineWidth = 1
                rim.setStroke()
                edge.stroke()
            }
        }
        return image.resizableImage(withCapInsets: UIEdgeInsets(top: 0, left: radius, bottom: 0, right: radius),
                                    resizingMode: .stretch)
    }
}
