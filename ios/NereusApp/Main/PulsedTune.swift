// NereusSDR for iOS: the Core's pulsed TUNE option, its three numbers and whether the pulse fits
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusMirror

/// Pulsed TUNE as the Core keeps it (link document section 7.1,
/// `pulsedTune` and the three numbers after it). The Core reads them when
/// TUNE goes on, so a change waits for the next TUNE.
struct PulsedTune: Equatable {
    /// The numbers the operator sets.
    enum Number: CaseIterable {
        case rate
        case onPercent
        case rampMs

        var property: String {
            switch self {
            case .rate: return "pulsedTuneRate"
            case .onPercent: return "pulsedTuneOnPercent"
            case .rampMs: return "pulsedTuneRampMs"
            }
        }

        var title: String {
            switch self {
            case .rate: return "Pulses per second"
            case .onPercent: return "On time"
            case .rampMs: return "Ramp"
            }
        }

        var unit: String {
            switch self {
            case .rate: return ""
            case .onPercent: return "%"
            case .rampMs: return "ms"
            }
        }

        /// What the Core takes, from the link document.
        var range: ClosedRange<Double> {
            switch self {
            case .rate: return 1...50
            case .onPercent: return 1...99
            case .rampMs: return 1...100
            }
        }
    }

    static let capability = "pulsedTuneVersion"
    static let onProperty = "pulsedTune"
    static let pulsingProperty = "tunePulsing"
    static let minOnProperty = "pulsedTuneMinOnMs"

    static let title = "Pulsed tune"
    static let detail = "TUNE sends short pulses instead of a steady carrier, at the same tune power. "
        + "A change takes effect the next time you press TUNE."
    static let olderCoreText = "This Core cannot pulse TUNE for this app. Update the Core to use it."
    static let turnOnText = "Turn on Pulsed tune to use this."
    static let fitsText = "It fits."
    static let doesNotFitText = "It does not fit, so TUNE sends a steady carrier."
    static func tooShortText(_ minOnMs: Int) -> String {
        "The on time is too short. This radio needs \(minOnMs) ms to read the SWR, so TUNE sends a steady carrier."
    }

    /// The TUNE button: it says when it pulses, as on the desktop, and goes
    /// back when the Core turns this TUNE steady.
    static func tuneLabel(tuning: Bool, pulsing: Bool) -> String {
        tuning && pulsing ? "PULSING..." : "TUNE"
    }

    var on = false
    /// The link document's starting numbers, until the Core sends its own.
    var rate = 10
    var onPercent = 25
    var rampMs = 9
    /// The full power each pulse needs for the Core's radio to read its SWR,
    /// in milliseconds; 0 where the Core knows no radio or does not say.
    var minOnMs = 0

    init(on: Bool = false, rate: Int = 10, onPercent: Int = 25, rampMs: Int = 9, minOnMs: Int = 0) {
        self.on = on
        self.rate = rate
        self.onPercent = onPercent
        self.rampMs = rampMs
        self.minOnMs = minOnMs
    }

    @MainActor
    init(_ transmit: MirrorObject?) {
        if case .bool(let on)? = transmit?[Self.onProperty] {
            self.on = on
        }
        rate = Self.whole(transmit?[Number.rate.property]) ?? rate
        onPercent = Self.whole(transmit?[Number.onPercent.property]) ?? onPercent
        rampMs = Self.whole(transmit?[Number.rampMs.property]) ?? rampMs
        minOnMs = Self.whole(transmit?[Self.minOnProperty]) ?? minOnMs
    }

    private static func whole(_ value: MirrorValue?) -> Int? {
        if case .int(let number)? = value {
            return Int(number)
        }
        return nil
    }

    func value(_ number: Number) -> Int {
        switch number {
        case .rate: return rate
        case .onPercent: return onPercent
        case .rampMs: return rampMs
        }
    }

    // MARK: Whether the pulse fits

    // Single precision, in the Core's order: at a time that is just enough,
    // the page must say what the Core does.

    /// The time one pulse has, in milliseconds.
    var periodMs: Float { 1000 / Float(max(rate, 1)) }
    var onMs: Float { periodMs * (Float(onPercent) / 100) }
    var rampsMs: Float { 2 * Float(rampMs) }
    /// Why the Core would send a steady carrier; nil when TUNE pulses.
    var steadyReason: String? {
        if periodMs < onMs + rampsMs {
            return Self.doesNotFitText
        }
        return onMs < Float(minOnMs) ? Self.tooShortText(minOnMs) : nil
    }

    /// The desktop's line below the numbers.
    var figures: String {
        String(format: "One pulse takes %.2f ms (%.2f ms on, %.0f ms of ramps) of the %.2f ms it has.",
               onMs + rampsMs, onMs, rampsMs, periodMs)
    }
}
