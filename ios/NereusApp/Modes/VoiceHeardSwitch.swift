// NereusSDR for iOS: the Modes tab's switch for naming the digital voice modes heard
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2027-01-01: New (R-DV-18). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import SwiftUI

/// Show Digital Voice Modes Heard, under the modes (R-DV-18): the Core's
/// setting, so it counts for every device on that Core. Disabled with the
/// reason on a Core without it.
struct VoiceHeardSwitch: View {
    @ObservedObject var model: ModesTabModel

    static let title = "Show Digital Voice Modes Heard"

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack(spacing: 10) {
                Text(Self.title)
                    .font(.system(size: 13))
                    .foregroundStyle(ChromeColours.text)
                    .fixedSize(horizontal: false, vertical: true)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .accessibilityHidden(true)
                PanelButton(label: model.showsVoiceHeard ? "On" : "Off", lit: model.showsVoiceHeard, style: .dsp,
                            disabled: model.voiceHeardReason != nil) {
                    model.toggleVoiceHeard()
                }
                .environment(\.panelButtonHeight, 44)
                .frame(width: 62)
                .accessibilityLabel(Self.title)
                .accessibilityValue(model.showsVoiceHeard ? "On" : "Off")
                .accessibilityHint(model.voiceHeardReason ?? "")
                .accessibilityIdentifier("modesVoiceHeard")
            }
            if let reason = model.voiceHeardReason {
                ModesChrome.note(reason)
            }
        }
        .padding(.horizontal, 10)
        .padding(.bottom, 10)
    }
}
