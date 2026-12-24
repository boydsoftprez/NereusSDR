// NereusSDR for iOS: what the logbook's screens show of a station alike: its country with the flag, and its photo
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusModels
import SwiftUI
import UIKit

/// Words that name a country, after its flag. VoiceOver reads the words
/// alone, and a country without a flag has only those.
struct FlaggedText: View {
    let text: String
    /// The country's main prefix.
    let country: String

    var body: some View {
        let flag = CountryFlags.bundled.flag(prefix: country)
        Text(verbatim: flag.isEmpty || text.isEmpty ? text : "\(flag) \(text)")
            .accessibilityLabel(Text(verbatim: text))
    }
}

/// The station's photo from QRZ, as wide as it is high. Its place is there
/// before it is, so nothing moves when it arrives.
struct StationPhoto: View {
    let call: String
    let photo: Data?
    let side: CGFloat

    var body: some View {
        Group {
            if let image = photo.flatMap(UIImage.init(data:)) {
                Image(uiImage: image)
                    .resizable()
                    .scaledToFill()
                    .accessibilityLabel("Photo of \(call) from QRZ")
            } else {
                Image(systemName: "person.fill")
                    .font(.system(size: side * 40 / 96))
                    .foregroundStyle(ChromeColours.textFaint)
                    .frame(width: side, height: side)
                    .background(ChromeColours.inset)
                    .accessibilityHidden(true)
            }
        }
        .frame(width: side, height: side)
        .clipShape(RoundedRectangle(cornerRadius: WorkspacePalette.panelRadius))
    }
}
