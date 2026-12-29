// NereusSDR for iOS: the most RF Power and Tune can send on each band: the Core's numbers, the choices and their menu
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusMirror
import NereusModels
import SwiftUI

/// Each band's limit on the RF Power and the Tune slider (link document
/// section 7.1, `limitPowerByBandJson` and `limitTunePowerByBandJson`), in
/// slider steps; 100 is no limit. A limit only lowers power: the Core sends
/// the slider or the limit, whichever is lower.
struct PowerLimits: Equatable {
    enum Slider: String, CaseIterable {
        /// `setPowerLimit`'s names.
        case rfPower
        case tune

        var property: String {
            self == .rfPower ? "limitPowerByBandJson" : "limitTunePowerByBandJson"
        }

        /// The slider's name on the desktop's Power Limits group.
        var title: String {
            self == .rfPower ? "RF Power" : "Tune"
        }
    }

    static let off = 100
    /// The bands with a limit of their own, by the Core's keys, in the desktop's order.
    static let bands = SetupDescription.bandNames + [SetupDescription.twoMetreName]

    static let capability = "powerLimitsVersion"
    static let verb = "setPowerLimit"
    static let title = "Power Limits"
    static let note = "The most the RF Power and Tune sliders can send on each band. "
        + "A red mark on the slider shows the limit."
    static let offText = "Off"
    static let enterText = "Enter a number"
    static let olderCoreText = "This Core cannot set power limits for this app. Update the Core to use them."
    static let calibratingText = "PA gain calibration is running. Set the Tune limit when it has finished."
    static let noSliceText = "No slice here is set to transmit. Setup > Transmit > Power has the limits for every band."

    static func noBandText(_ band: String) -> String {
        "There is no limit for \(band). Tune the transmit slice to a ham band."
    }

    private var rfPower: [String: Int] = [:]
    private var tune: [String: Int] = [:]

    init(rfPower: String? = nil, tune: String? = nil) {
        self.rfPower = Self.numbers(rfPower)
        self.tune = Self.numbers(tune)
    }

    /// The band's limit; one the Core has not named is off.
    func limit(_ slider: Slider, _ band: String) -> Int {
        (slider == .rfPower ? rfPower : tune)[band] ?? Self.off
    }

    /// The slider's limits as the Core would send them with `band` at
    /// `limit`: what shows from the touch until the Core answers.
    func json(_ slider: Slider, _ band: String, _ limit: Int) -> String {
        var numbers = slider == .rfPower ? rfPower : tune
        numbers[band] = limit
        let data = try? JSONSerialization.data(withJSONObject: numbers, options: .sortedKeys)
        return data.flatMap { String(data: $0, encoding: .utf8) } ?? "{}"
    }

    /// Where a PA gain calibration at the Core stands (`radio`'s
    /// `paGainCalibration`); nil with none running.
    static func calibrationState(_ json: String?) -> String? {
        guard let json, let object = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any],
              let state = object["state"] as? String, !["idle", "done"].contains(state) else {
            return nil
        }
        return state
    }

    private static func numbers(_ json: String?) -> [String: Int] {
        guard let json, let object = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any] else {
            return [:]
        }
        return object.compactMapValues { ($0 as? NSNumber).map { min(max($0.intValue, 0), off) } }
    }

    // MARK: On a slider

    /// A limit at the slider's top or above it holds nothing back.
    static func holds(_ limit: Int, on control: StationCatalog.TransmitRange) -> Bool {
        Double(limit) < control.max
    }

    /// The limit as the slider's own number is shown, or Off.
    static func text(_ limit: Int, on control: StationCatalog.TransmitRange) -> String {
        holds(limit, on: control) ? control.text(Double(limit)) : offText
    }

    /// The menu's numbers, the desktop's: tenths of the slider from nine
    /// down, on the slider's own steps, with the limit in force.
    static func choices(on control: StationCatalog.TransmitRange, current: Int) -> [Int] {
        let step = control.step > 0 ? control.step : 1
        var values = (1...9).reversed().map { (tenth: Int) -> Int in
            Int((control.max * Double(tenth) / 10 / step).rounded() * step)
        }
        if holds(current, on: control), !values.contains(current) {
            values.append(current)
            values.sort(by: >)
        }
        return values
    }

    /// The slider step whose readout is nearest a typed number.
    static func value(typed: Double, on control: StationCatalog.TransmitRange) -> Int {
        let step = control.step > 0 ? control.step : 1
        func distance(_ value: Double) -> Double {
            abs((control.shownValue(value) ?? value) - typed)
        }
        let steps = stride(from: control.min, through: control.max, by: step)
        return Int(steps.min { distance($0) < distance($1) } ?? control.max)
    }
}

/// One slider's limit on one band: Off, the slider's place, and the
/// numbers, the limit in force ticked. Greyed with `reason`.
struct PowerLimitMenu: View {
    let slider: PowerLimits.Slider
    let band: String?
    let limit: Int
    let control: StationCatalog.TransmitRange
    let reason: String?
    /// What stands before the number on the button ("RF"); nil in a table
    /// whose column says it.
    var prefix: String? = nil
    /// Where the slider stands, offered as a choice beside it.
    var place: Double? = nil
    let identifier: String
    /// Opens a number pad; nil offers the listed numbers only.
    var enter: (() -> Void)? = nil
    let choose: (Int) -> Void

    @Environment(\.dynamicTypeSize) private var textSize

    private var held: Bool { PowerLimits.holds(limit, on: control) }
    private var words: String { band == nil ? "\u{2013}" : PowerLimits.text(limit, on: control) }

    var body: some View {
        Menu {
            choice(PowerLimits.offText, ticked: !held, PowerLimits.off)
            if let place, place < control.max {
                Button("At the slider's place (\(control.text(place)))") { choose(Int(place.rounded())) }
            }
            if let enter {
                Button(PowerLimits.enterText, action: enter)
            }
            Divider()
            ForEach(PowerLimits.choices(on: control, current: limit), id: \.self) { value in
                choice(control.text(Double(value)), ticked: value == limit, value)
            }
        } label: {
            HStack(spacing: 4) {
                Text(prefix.map { "\($0) \(words)" } ?? words)
                    .font(.system(size: textSize.isAccessibilitySize ? 18 : 12, weight: .semibold).monospacedDigit())
                    .lineLimit(1)
                    .minimumScaleFactor(0.75)
                Spacer(minLength: 0)
                Image(systemName: "chevron.up.chevron.down")
                    .font(.system(size: 10, weight: .semibold))
            }
            .foregroundStyle(reason == nil ? ChromeColours.text : ChromeColours.buttonOffText)
            .padding(.horizontal, 8)
            .frame(maxWidth: .infinity, minHeight: 44)
            .background(reason == nil ? ChromeColours.button : ChromeColours.buttonOff,
                        in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
            .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
                .strokeBorder(reason == nil ? ChromeColours.buttonBorder : ChromeColours.buttonOffBorder, lineWidth: 1))
        }
        .menuOrder(.fixed)
        .disabled(reason != nil)
        .accessibilityLabel(band.map { "\(slider.title) limit, \($0)" } ?? "\(slider.title) limit")
        .accessibilityValue(words)
        .accessibilityHint(reason ?? "")
        .accessibilityIdentifier(identifier)
    }

    private func choice(_ title: String, ticked: Bool, _ value: Int) -> some View {
        Button {
            choose(value)
        } label: {
            if ticked {
                Label(title, systemImage: "checkmark")
            } else {
                Text(title)
            }
        }
    }
}

/// The TX panel's Limit row, under RF Power and Tune Pwr: the band the
/// transmit slice is on, and each slider's limit there.
struct PowerLimitRow: View {
    @ObservedObject var transmit: TransmitModel
    @Environment(\.dynamicTypeSize) private var textSize

    var body: some View {
        let large = textSize.isAccessibilitySize
        let layout = large ? AnyLayout(VStackLayout(alignment: .leading, spacing: 6)) : AnyLayout(HStackLayout(spacing: 8))
        layout {
            Text(transmit.powerLimitBand.map { "Limit, \($0)" } ?? "Limit")
                .font(.system(size: large ? 16.5 : 11))
                .foregroundStyle(ChromeColours.textDim)
                .lineLimit(1)
                .minimumScaleFactor(0.8)
                .frame(width: large ? nil : 62, alignment: .leading)
            menu(.rfPower, prefix: "RF", place: transmit.rfPower, control: transmit.powerControl, id: "txRfPowerLimit")
            menu(.tune, prefix: "Tune", place: transmit.tunePower, control: transmit.tuneControl, id: "txTunePowerLimit")
        }
    }

    private func menu(_ slider: PowerLimits.Slider, prefix: String, place: Double?,
                      control: StationCatalog.TransmitRange, id: String) -> some View {
        let band = transmit.powerLimitBand
        return PowerLimitMenu(slider: slider, band: band,
                              limit: band.map { transmit.powerLimits.limit(slider, $0) } ?? PowerLimits.off,
                              control: control, reason: transmit.powerLimitRowReason ?? transmit.powerLimitsReason(slider),
                              prefix: prefix, place: place,
                              identifier: id) { value in
            if let band {
                transmit.setPowerLimit(slider, band: band, value)
            }
        }
    }
}
