// NereusSDR for iOS: a described number shown in the desktop's units, 1 to 1000, where the Core keeps a small fraction
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusMirror

/// Gain and Leak of NR1 and ANF: the desktop's boxes and the Modes tab count
/// in whole steps, and the Core's property is the count times the
/// catalogue's `scale`. The value sent is the Core's, as before.
struct SetupShownUnits: Equatable {
    static let properties: Set = ["nr1Gain", "nr1Leakage", "anfGain", "anfLeakage"]

    let scale: Double
    let range: ClosedRange<Double>

    /// Nil for any other control, without a scale, and where a step of the
    /// row is not one unit: the row then shows the Core's own number.
    init?(_ control: SetupDescription.Control, range: SetupDescription.Range, scale: ((String) -> Double?)?) {
        guard case .property(let property)? = control.binding, Self.properties.contains(property.name),
              let scale = scale?(property.name), scale > 0, abs(range.step / scale - 1) < 0.000001 else {
            return nil
        }
        self.scale = scale
        self.range = (range.minimum / scale).rounded()...(range.maximum / scale).rounded()
    }

    func shown(_ value: Double) -> Double { (value / scale).rounded() }
    func value(_ shown: Double) -> Double { shown * scale }
}
