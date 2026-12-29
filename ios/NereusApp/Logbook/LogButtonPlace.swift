// NereusSDR for iOS: where LOG goes on the radio screen, clear of tuning, PTT, VOICE, zoom, the recorder and the transmit meters
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
import SwiftUI

/// What decides LOG's place. Frames are the band's own points.
struct LogButtonInputs: Equatable {
    /// The Roundtable sheet over the band.
    enum Roundtable: Equatable {
        case closed
        /// Down to the band's foot.
        case open
        /// Open, with PTT and the dial kept in a strip under it.
        case strip
    }

    var band: CGSize
    /// The waterfall's frame on the band.
    var waterfall: CGRect
    var leadingInset: CGFloat = 0
    var trailingInset: CGFloat = 0
    var sideways = false
    /// The iPad has its Log panel instead.
    var isIPad = false
    var dial = DialKind.off
    var voiceShown = true
    var ptt: CGRect
    /// Sideways, the button block is folded to its one button.
    var isFolded = false
    /// A menu, a panel or a sheet is open over the band's foot; sideways, a menu of the button block.
    var isCovered = false
    var roundtable = Roundtable.closed
    /// The transmit meters, while they show.
    var meters: [CGRect] = []
}

/// LOG's place on the radio screen (design section 9.2), a pure function of
/// how the screen stands. Nothing else moves for LOG upright: it takes the
/// first of its places that is free, and where none is it waits, as VOICE
/// does under an open menu.
@MainActor
enum LogButtonPlace {
    static let diameter = VoiceButton.diameter
    /// On the narrowest phone, between VOICE and zoom: still a finger wide.
    static let smallDiameter: CGFloat = 44
    private static let smallGap: CGFloat = 5

    static func frame(for inputs: LogButtonInputs) -> CGRect {
        guard !inputs.isIPad, inputs.band.width > 0, inputs.band.height > 0 else {
            return .null
        }
        if inputs.sideways {
            return inputs.isFolded || BandColumnLayout.logWaits(bandHeight: inputs.band.height, menuOpen: inputs.isCovered) ? .null
                : BandColumnLayout.logFrame(bandHeight: inputs.band.height, leadingInset: inputs.leadingInset)
        }
        guard !inputs.isCovered, inputs.roundtable != .open else {
            return .null
        }
        let inside = CGRect(origin: .zero, size: inputs.band)
        let taken = taken(inputs)
        return places(inputs).first { place in
            inside.contains(place) && !taken.contains { $0.intersects(place) }
        } ?? .null
    }

    /// Its places upright, the best first.
    private static func places(_ inputs: LogButtonInputs) -> [CGRect] {
        let ptt = inputs.ptt, step = diameter + VoiceButton.gap, first = ptt.maxX + VoiceButton.gap
        func round(_ x: CGFloat, middle: CGFloat, _ size: CGFloat = diameter) -> CGRect {
            CGRect(x: x, y: middle - size / 2, width: size, height: size)
        }
        if inputs.roundtable == .strip {
            return [round(first, middle: ptt.midY)]
        }
        if inputs.dial == .thumbwheel {
            // The row above the wheel, on zoom's line. VOICE is above PTT.
            let foot = zoom(inputs).maxY - diameter / 2
            return [round(first + step, middle: foot), round(first, middle: foot)]
        }
        guard inputs.voiceShown else {
            return [round(first, middle: ptt.midY)]
        }
        return [
            round(first + step, middle: ptt.midY),
            round(first + diameter + smallGap, middle: ptt.midY, smallDiameter),
            round(first, middle: ptt.midY - step),
        ]
    }

    private static func zoom(_ inputs: LogButtonInputs) -> CGRect {
        DialLayer.controlFrames(kind: inputs.dial, waterfall: inputs.waterfall, sideways: false)[0]
    }

    /// What LOG may not touch upright.
    static func taken(_ inputs: LogButtonInputs) -> [CGRect] {
        var out = [inputs.ptt] + inputs.meters
        if inputs.roundtable == .strip {
            out.append(inputs.dial == .thumbwheel ? DialLayer.wheelFrame(waterfall: inputs.waterfall)
                : DialLayer.stripKnobFrame(bandSize: inputs.band))
            return out
        }
        let controls = DialLayer.controlFrames(kind: inputs.dial, waterfall: inputs.waterfall, sideways: false)
        out += controls
        if inputs.voiceShown {
            out.append(inputs.dial == .thumbwheel ? VoiceButton.frame(abovePtt: inputs.ptt)
                : VoiceButton.frame(besidePtt: inputs.ptt))
        }
        let recorder = DsrStripPlace(waterfall: inputs.waterfall, trailingInset: 0, avoid: controls)
        return out + [recorder.strip, recorder.map]
    }
}
