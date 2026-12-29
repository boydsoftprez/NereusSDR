// NereusSDR for iOS: LOG on the radio screen: a round button beside PTT and VOICE that opens the entry sheet
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI

/// LOG upright (design section 9.2). It opens the entry sheet and does
/// nothing else: it has no part in keying the radio.
struct LogButton: View {
    let diameter: CGFloat
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            LogCount { tally in
                VStack(spacing: 0) {
                    Text("LOG")
                        .font(.system(size: 15 * diameter / LogButtonPlace.diameter, weight: .heavy))
                    if let tally {
                        Text("\(tally.counted) of \(tally.needed)")
                            .font(.system(size: 11 * diameter / LogButtonPlace.diameter, weight: .semibold))
                            .monospacedDigit()
                            .lineLimit(1)
                            .minimumScaleFactor(0.6)
                            .frame(maxWidth: diameter * 0.82)
                    }
                }
            }
                .foregroundStyle(WorkspacePalette.glassSelText)
                .frame(width: diameter, height: diameter)
                .background(WorkspacePalette.glassSelBot.opacity(0.9), in: Circle())
                .overlay { Circle().strokeBorder(WorkspacePalette.glassSelBorderTop, lineWidth: 1.5) }
                .shadow(color: .black.opacity(0.5), radius: 6, y: 4)
                // The whole square takes the touch, so a corner never tunes the band under it.
                .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel("Log a contact")
        .modifier(LogCountSpoken())
        .accessibilityIdentifier("logButton")
    }
}

/// A LOG button's face with the count of the activation that runs, or nil.
/// It counts from this phone's copy of the log, so it needs no connection.
struct LogCount<Face: View>: View {
    @ViewBuilder let face: (ActivationModel.Tally?) -> Face
    @Environment(\.logActivations) private var activations

    var body: some View {
        if let activations, !activations.running.isEmpty {
            // A new UTC day begins a new count.
            TimelineView(.periodic(from: .now, by: 30)) { time in
                face(activations.tally(at: time.date))
            }
            .task(id: activations.readKey) { await activations.read() }
        } else {
            face(nil)
        }
    }
}

/// Says the count after the button's name.
struct LogCountSpoken: ViewModifier {
    @Environment(\.logActivations) private var activations

    func body(content: Content) -> some View {
        content.accessibilityValue(activations?.tally(at: Date()).map { "\($0.counted) of \($0.needed) in this activation" } ?? "")
    }
}

/// LOG at its place on the band, while this phone shows it.
struct LogButtonLayer: View {
    @ObservedObject var settings: PhoneSettings
    /// How the screen stands, but for what the phone's settings say.
    let inputs: LogButtonInputs
    let action: () -> Void

    var body: some View {
        let place = settings.logButtonShown ? LogButtonPlace.frame(for: standing) : .null
        if !place.isNull {
            LogButton(diameter: place.width, action: action)
                .offset(x: place.minX, y: place.minY)
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
        }
    }

    private var standing: LogButtonInputs {
        var out = inputs
        out.dial = settings.dialKind
        out.voiceShown = settings.voiceButtonShown
        return out
    }
}

extension EnvironmentValues {
    /// The button block at the band's top-left has its LOG row (``BandColumnLayout``).
    @Entry var logInColumn = false
    /// And is two columns wide for it, whatever its height (``BandColumnLayout/logMeets(_:bandHeight:leadingInset:)``).
    @Entry var logIsWide = false
    /// The activations whose count the LOG buttons show.
    @Entry var logActivations: ActivationModel?
}
