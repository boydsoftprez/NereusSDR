// NereusSDR for iOS: what one press of a Driving tab button changes: the next value, step and filter preset
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import CoreGraphics
import NereusMirror
import NereusModels
import SwiftUI

/// The Driving tab's − and + buttons, worked out apart from its views.
@MainActor
enum DrivingSteps {
    /// The value one press away: the next whole multiple of `press` in that
    /// direction, inside `range`.
    static func next(from value: Double, up: Bool, press: Double, in range: StationCatalog.Range) -> Double {
        let by = max(press, range.step)
        guard by > 0 else {
            return value
        }
        // A value already on a multiple moves a whole press, whatever the
        // last bits of its division say.
        let slack = 1e-6
        let units = value / by
        let target = up ? ((units + slack).rounded(.down) + 1) * by : ((units - slack).rounded(.up) - 1) * by
        return min(max(target, range.min), range.max)
    }

    /// What a press on a level sends, or nil when it changes nothing: the
    /// value one press from the one shown, which stops at `limit`.
    static func pressed(from value: Double, up: Bool, press: Double, in range: StationCatalog.Range,
                        limit: Double?) -> Double? {
        let shown = min(value, limit ?? value)
        let target = min(next(from: shown, up: up, press: press, in: range), limit ?? range.max)
        return target == shown ? nil : target
    }

    /// A power slider's press: a twentieth of its range (5 on 0 to 100),
    /// in the range's own steps.
    static func powerPress(_ range: StationCatalog.Range) -> Double {
        let step = range.step > 0 ? range.step : 1
        return max(step, ((range.max - range.min) / 20 / step).rounded() * step)
    }

    /// The tuning step beside `stepHz` in the Core's list; nil at its end.
    static func tuneStep(from stepHz: Double?, up: Bool, in steps: [StationCatalog.TuneStep]) -> StationCatalog.TuneStep? {
        guard let stepHz else {
            return nil
        }
        return up ? steps.filter { $0.hz > stepHz }.min { $0.hz < $1.hz }
            : steps.filter { $0.hz < stepHz }.max { $0.hz < $1.hz }
    }

    /// The mode's filter preset next wider or narrower than `widthHz`; nil
    /// when there is none.
    static func preset(from widthHz: Int64?, wider: Bool, in presets: [RxPanelModel.Preset]) -> RxPanelModel.Preset? {
        guard let widthHz else {
            return nil
        }
        func width(_ preset: RxPanelModel.Preset) -> Int64 { preset.highHz - preset.lowHz }
        return wider ? presets.filter { width($0) > widthHz }.min { width($0) < width($1) }
            : presets.filter { width($0) < widthHz }.max { width($0) < width($1) }
    }

    /// The TX filter's high edge one press away, on whole hundreds, kept
    /// inside its range and above the low edge.
    static func txHighEdge(from highHz: Int64, lowHz: Int64, up: Bool) -> Int64 {
        let limits = TransmitModel.txFilterHighRange
        let floor = min(max(limits.lowerBound, lowHz + txPressHz), limits.upperBound)
        let range = StationCatalog.Range(min: Double(floor), max: Double(limits.upperBound), step: 1)
        return Int64(next(from: Double(highHz), up: up, press: Double(txPressHz), in: range).rounded())
    }

    static let txPressHz: Int64 = 100
}

/// A drag along a Driving tab level: which way it went, and the value it
/// began from.
@MainActor
struct DrivingDrag {
    private enum Way {
        /// It scrolls the page and changes nothing.
        case upOrDown
        case sideways(from: Double)
    }

    private var way: Way?

    /// The value a drag that has gone `translation` stands at: the value it
    /// began from and the drag's length, a whole bar the whole range. Nil
    /// for one that began up or down.
    mutating func value(_ translation: CGSize, width: CGFloat, model: Double, range: StationCatalog.Range) -> Double? {
        let began = way ?? (abs(translation.width) > abs(translation.height) ? .sideways(from: model) : .upOrDown)
        way = began
        guard case .sideways(let origin) = began else {
            return nil
        }
        let moved = Double(translation.width / max(width, 1)) * (range.max - range.min)
        return RxPanelModel.snapped(origin + moved, to: range)
    }
}

/// The finger on a Driving tab level. Where it lifts is the last value
/// sent, as on the app's other sliders (``SliderFinger``): a busy phone can
/// hand over the touch and the lift with no move between.
@MainActor
struct DrivingFinger {
    let way: Binding<DrivingDrag>
    let slider: SliderFinger
    /// Nil while the level cannot change.
    let range: StationCatalog.Range?
    let width: CGFloat

    func move(by translation: CGSize, model: Double?) {
        if let next = value(translation, model: model) {
            slider.move(to: next)
        }
    }

    func lift(at translation: CGSize, model: Double?) {
        slider.lift(at: value(translation, model: model), model: model)
        way.wrappedValue = DrivingDrag()
    }

    /// The touch was taken away (a scroll, a call, another app): nothing
    /// more goes, and the level shows the Core's value. After a lift this
    /// changes nothing.
    func cancel(model: Double?) {
        way.wrappedValue = DrivingDrag()
        if slider.draft.wrappedValue.editing {
            slider.cancel(model: model)
        }
    }

    /// The drag's value; nil when it changes nothing.
    private func value(_ translation: CGSize, model: Double?) -> Double? {
        guard let range, let model,
              let next = way.wrappedValue.value(translation, width: width, model: model, range: range),
              slider.draft.wrappedValue.value != nil || next != model else {
            return nil
        }
        return next
    }
}
