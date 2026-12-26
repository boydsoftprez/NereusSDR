// NereusSDR for iOS: a greyed row that is one element for VoiceOver, spoken as dimmed with why
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import SwiftUI

extension View {
    /// A row drawn as one element (`accessibilityElement(children: .ignore)`)
    /// does not tell VoiceOver that it is greyed: `disabled` reaches only the
    /// controls inside, which the element hides. While `reason` stands, a
    /// disabled button with nothing drawn speaks for the row: the same name
    /// and value, dimmed, and why. The row itself is unchanged on screen.
    func spokenAsGreyed(_ reason: String?, label: String, value: String, id: String) -> some View {
        accessibilityHidden(reason != nil)
            .overlay {
                if let reason {
                    Button {} label: {
                        Color.clear.contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .disabled(true)
                    .accessibilityLabel(label)
                    .accessibilityValue(value)
                    .accessibilityHint(reason)
                    .accessibilityIdentifier(id)
                }
            }
    }
}
