// NereusSDR for iOS: where LOG goes, on every phone, both ways up, and what it may never touch
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusBand
@testable import NereusSDR
import SwiftUI
import Testing

/// Station logbook plan Task 32: LOG's place is a pure function, held here
/// to a table of every phone and every way the screen can stand. The drawn
/// screen is held to the same in ``LogButtonShotTests``.
@Suite("LOG's place on the radio screen")
@MainActor
struct LogButtonTests {
    /// The bars over and under the band upright, and over it sideways, as the drawn screens have them.
    private static let barsUpright: CGFloat = 122, barsSideways: CGFloat = 103

    static func band(_ phone: LogPhone, sideways: Bool) -> CGSize {
        let size = phone.size(sideways: sideways), insets = phone.insets(sideways: sideways)
        return CGSize(width: size.width,
                      height: size.height - insets.top - insets.bottom - (sideways ? barsSideways : barsUpright))
    }

    static func inputs(_ phone: LogPhone, sideways: Bool, dial: DialKind, voice: Bool, meters: [CGRect] = [],
                       roundtable: LogButtonInputs.Roundtable = .closed) -> LogButtonInputs {
        let band = band(phone, sideways: sideways), inset = phone.insets(sideways: sideways).left
        let drop = roundtable == .strip ? PttButton.bottomInset - (DialLayer.stripHeight - PttButton.diameter) / 2 : 0
        var ptt = PttButton.frame(bandSize: band, leadingInset: inset).offsetBy(dx: 0, dy: drop)
        if sideways {
            // PTT beside the button block as it is without LOG.
            ptt = BandColumnLayout.pttFrame(home: ptt, avoid: [reported(band, inset: inset, log: false)])
        }
        return LogButtonInputs(band: band, waterfall: BandLayout(size: band, scale: 1).waterfall, leadingInset: inset,
                               trailingInset: inset, sideways: sideways, dial: dial, voiceShown: voice, ptt: ptt,
                               roundtable: roundtable, meters: meters)
    }

    /// The button block's frame as the screen reports it: down to the band's foot, however short it is.
    static func reported(_ band: CGSize, inset: CGFloat, log: Bool) -> CGRect {
        var frame = BandColumnLayout.frame(bandHeight: band.height, leadingInset: inset, folded: false, log: log)
        frame.size.height = BandColumnLayout.menuMaxHeight(bandHeight: band.height)
        return frame
    }

    /// The flags of one to four slices at their tallest: the first full, the others folded under it.
    static func flags(_ count: Int, band: CGSize, sideways: Bool) -> CGRect {
        CGRect(x: 0, y: 0, width: band.width, height: 158 + (sideways ? 0 : CGFloat(count - 1) * 36))
    }

    /// The transmit meters over the middle of the band, as the keyed screen draws them.
    static func meters(_ band: CGSize) -> CGRect {
        CGRect(x: (band.width - 330) / 2, y: (band.height - 220) * 0.65, width: 330, height: 220)
    }

    @Test("on every phone, both ways up, LOG touches nothing else, and is missing only where there is no room")
    func table() {
        var states = 0
        for phone in LogPhone.all {
            for sideways in [false, true] {
                for dial in [DialKind.off, .waterfallKnob, .thumbwheel] {
                    for voice in [true, false] {
                        for keyed in [false, true] {
                            for roundtable in [LogButtonInputs.Roundtable.closed, .open, .strip] {
                                if roundtable == .strip, dial == .off || sideways {
                                    continue
                                }
                                let band = Self.band(phone, sideways: sideways)
                                let inputs = Self.inputs(phone, sideways: sideways, dial: dial, voice: voice,
                                                         meters: keyed && !sideways ? [Self.meters(band)] : [],
                                                         roundtable: roundtable)
                                let log = LogButtonPlace.frame(for: inputs)
                                let name = "\(phone) sideways \(sideways) \(dial) voice \(voice) keyed \(keyed) \(roundtable)"
                                states += 1
                                if sideways {
                                    checkSideways(log, inputs, phone, name)
                                    continue
                                }
                                if log.isNull {
                                    #expect(mayBeMissing(phone, dial: dial, keyed: keyed, roundtable), "\(name)")
                                    continue
                                }
                                #expect(CGRect(origin: .zero, size: band).contains(log), "\(name)")
                                #expect(min(log.width, log.height) >= 44, "\(name)")
                                for taken in Self.others(inputs) {
                                    #expect(!log.intersects(taken), "\(name): \(log) on \(taken)")
                                }
                                for count in 1...4 where roundtable == .closed {
                                    #expect(!log.intersects(Self.flags(count, band: band, sideways: false)), "\(name), \(count) flags")
                                }
                            }
                        }
                    }
                }
            }
        }
        #expect(states == LogPhone.all.count * (3 * 2 * 2 * 2 + 2 * 2 * 2 + 3 * 2 * 2 * 2))
    }

    /// Under the open sheet nothing of the band is in sight; the wheel's
    /// strip is full; and keyed, a small phone's meters reach the row LOG has.
    private func mayBeMissing(_ phone: LogPhone, dial: DialKind, keyed: Bool, _ roundtable: LogButtonInputs.Roundtable) -> Bool {
        switch roundtable {
        case .open: true
        case .strip: dial == .thumbwheel || phone.width < 390
        case .closed: keyed && phone.height < 700
        }
    }

    /// The other controls' frames, each from what places it, not from LOG's own list.
    private static func others(_ inputs: LogButtonInputs) -> [CGRect] {
        var out = [inputs.ptt] + inputs.meters
        if inputs.roundtable == .strip {
            return out + [DialLayer.stripKnobFrame(bandSize: inputs.band)]
        }
        let controls = DialLayer.controlFrames(kind: inputs.dial, waterfall: inputs.waterfall, sideways: false)
        out += controls
        if inputs.dial == .thumbwheel {
            // The step box between PTT and the wheel.
            let wheel = DialLayer.wheelFrame(waterfall: inputs.waterfall)
            out.append(CGRect(x: inputs.ptt.maxX, y: wheel.minY, width: wheel.maxX - inputs.ptt.maxX, height: wheel.height))
        }
        if inputs.voiceShown {
            out.append(inputs.dial == .thumbwheel ? VoiceButton.frame(abovePtt: inputs.ptt) : VoiceButton.frame(besidePtt: inputs.ptt))
        }
        let recorder = DsrStripPlace(waterfall: inputs.waterfall, trailingInset: 0, avoid: controls)
        return out + [recorder.strip, recorder.map]
    }

    private func checkSideways(_ log: CGRect, _ inputs: LogButtonInputs, _ phone: LogPhone, _ name: String) {
        let height = inputs.band.height
        let block = BandColumnLayout.frame(bandHeight: height, leadingInset: inputs.leadingInset, folded: false, log: true)
        #expect(block.contains(log) && block.maxY <= height, "\(name): \(block) in \(height)")
        #expect(log.height >= BandColumnLayout.buttonHeight, "\(name)")
        // Under the other eight, which keep their places at the block's top.
        let columns = BandColumnLayout.columns(bandHeight: height, log: true)
        let others = BandColumnLayout.columnHeight(rows: BandColumnLayout.buttonCount / columns)
        #expect(log.minY >= block.minY + others - BandColumnLayout.padding, "\(name)")
        // PTT stays where it is without LOG, and the block with LOG touches neither it nor what VOICE has.
        let boxes = [Self.reported(inputs.band, inset: inputs.leadingInset, log: true)]
        let home = PttButton.frame(bandSize: inputs.band, leadingInset: inputs.leadingInset)
        let ptt = BandColumnLayout.pttFrame(home: home, avoid: BandColumnLayout.withoutLog(boxes, bandHeight: height))
        #expect(ptt == inputs.ptt, "\(name): PTT \(ptt), without LOG \(inputs.ptt)")
        #expect(!block.intersects(ptt), "\(name): \(block) on PTT \(ptt)")
        guard inputs.voiceShown, VoiceButton.frame(abovePtt: ptt).intersects(block) else {
            return
        }
        let voice = VoiceButton.frame(besidePtt: ptt)
        for taken in [block] + DialLayer.controlFrames(kind: inputs.dial, waterfall: inputs.waterfall, sideways: true,
                                                       trailingInset: inputs.trailingInset, uprightWidth: phone.width) {
            #expect(!voice.intersects(taken), "\(name): VOICE \(voice) on \(taken)")
        }
    }

    @Test("upright LOG is just past VOICE, in its place when it is off, and in the row above the thumbwheel")
    func places() throws {
        let phone = try #require(LogPhone.all.first { $0.name == "17e" })
        let ptt = Self.inputs(phone, sideways: false, dial: .off, voice: true).ptt
        func place(_ dial: DialKind, _ voice: Bool) -> CGRect {
            LogButtonPlace.frame(for: Self.inputs(phone, sideways: false, dial: dial, voice: voice))
        }
        #expect(place(.off, true) == CGRect(x: 164, y: ptt.midY - 26, width: 52, height: 52))
        #expect(place(.off, false) == VoiceButton.frame(besidePtt: ptt))
        #expect(place(.waterfallKnob, true) == place(.off, true))
        let wheel = Self.inputs(phone, sideways: false, dial: .thumbwheel, voice: true)
        #expect(place(.thumbwheel, true).maxY < DialLayer.wheelFrame(waterfall: wheel.waterfall).minY)
        #expect(place(.thumbwheel, true).minX == 164 && place(.thumbwheel, false) == place(.thumbwheel, true))
    }

    @Test("LOG gives way to an open menu and a folded block, and the iPad has none")
    func givesWay() {
        for phone in LogPhone.all {
            var inputs = Self.inputs(phone, sideways: false, dial: .off, voice: true)
            #expect(!LogButtonPlace.frame(for: inputs).isNull, "\(phone)")
            inputs.isCovered = true
            #expect(LogButtonPlace.frame(for: inputs).isNull)
            inputs.isCovered = false
            inputs.isIPad = true
            #expect(LogButtonPlace.frame(for: inputs).isNull)
            var turned = Self.inputs(phone, sideways: true, dial: .off, voice: true)
            #expect(!LogButtonPlace.frame(for: turned).isNull, "\(phone)")
            // A menu of the block takes LOG's room only where LOG makes the block wider.
            turned.isCovered = true
            let height = turned.band.height
            #expect(LogButtonPlace.frame(for: turned).isNull
                == (BandColumnLayout.columns(bandHeight: height, log: true) > BandColumnLayout.columns(bandHeight: height)))
            turned.isCovered = false
            turned.isFolded = true
            #expect(LogButtonPlace.frame(for: turned).isNull)
        }
    }

    @Test("without LOG the button block is what it was, on every phone")
    func blockWithoutLog() {
        for phone in LogPhone.all {
            let height = Self.band(phone, sideways: true).height
            let columns = BandColumnLayout.columnHeight(rows: 8) <= BandColumnLayout.menuMaxHeight(bandHeight: height) ? 1 : 2
            #expect(BandColumnLayout.columns(bandHeight: height) == columns)
            let frame = BandColumnLayout.frame(bandHeight: height, leadingInset: 0, folded: false)
            #expect(frame.height == BandColumnLayout.columnHeight(rows: 8 / columns))
            #expect(BandColumnLayout.frame(bandHeight: height, leadingInset: 0, folded: true, log: true)
                == BandColumnLayout.frame(bandHeight: height, leadingInset: 0, folded: true))
        }
    }
}
