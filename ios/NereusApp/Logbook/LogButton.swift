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
            Text("LOG")
                .font(.system(size: 15 * diameter / LogButtonPlace.diameter, weight: .heavy))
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
        .accessibilityIdentifier("logButton")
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
}
