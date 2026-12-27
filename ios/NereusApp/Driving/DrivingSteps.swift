// NereusSDR for iOS: what one press of a Driving tab button changes: the next value, step and filter preset
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror
import NereusModels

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
