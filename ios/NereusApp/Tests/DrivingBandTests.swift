// NereusSDR for iOS: the Driving page's small band: the view it borrows and gives back, and the picture it makes
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Combine
import CoreGraphics
import Foundation
import NereusBand
import NereusKitTesting
import NereusLink
import NereusMedia
import NereusMirror
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// R-IOS-63, the band view: about 50 kHz around the slice in view, drawn
/// from the display its pan already has.
@Suite("Driving band", .serialized)
@MainActor
struct DrivingBandTests {
    private static let sliceHz = 7_236_400.0
    private static let panadapter = TuneGestures.View(centerHz: 7_200_000, spanHz: 192_000)
    private static let second = PanIdentity(number: 2)

    private static func small(_ hz: Double) -> TuneGestures.View {
        TuneGestures.View(centerHz: hz, spanHz: 50_000)
    }

    // MARK: Lending the pan's view

    @Test("the page asks for 50 kHz about the slice, follows its tuning, and gives back the Panadapter's view")
    func borrowsAndReturns() async throws {
        let rig = try await connected()
        let before = rig.band.settings
        #expect(before.rxViewSpanHz == nil)
        var kept = 0
        let keep = rig.band.keepSettings
        rig.band.keepSettings = { kept += 1; keep($0) }

        rig.small.appeared()
        #expect(rig.band.requestedView == Self.small(Self.sliceHz))
        await rig.tune(7_237_000)
        #expect(await settle { rig.band.requestedView == Self.small(7_237_000) })
        rig.small.disappeared()
        #expect(rig.band.requestedView == Self.panadapter)
        #expect(rig.band.settings == before && kept == 0)

        // Hidden, the page asks for nothing.
        await rig.tune(7_236_400)
        #expect(await settle { rig.main.slices.active?.slice.frequencyHz == 7_236_400 })
        await quiet()
        #expect(rig.band.requestedView == Self.panadapter)
        await rig.model.disconnect()
    }

    @Test("a slice that left the earlier view is centered at that view's width, never at 50 kHz")
    func sliceLeftTheEarlierView() async throws {
        let rig = try await connected()
        rig.small.appeared()
        await rig.tune(7_100_000)
        #expect(await settle { rig.band.requestedView == Self.small(7_100_000) })
        rig.small.disappeared()
        #expect(rig.band.requestedView == TuneGestures.View(centerHz: 7_100_000, spanHz: 192_000))
        await rig.model.disconnect()
    }

    @Test("opened before the band had a view, the page leaves it the width the band opens at")
    func noEarlierView() async throws {
        let rig = try await connected(view: nil)
        rig.small.appeared()
        #expect(rig.band.requestedView == Self.small(Self.sliceHz))
        rig.small.disappeared()
        #expect(rig.band.requestedView == TuneGestures.View(centerHz: Self.sliceHz, spanHz: 192_000))
        await rig.model.disconnect()
    }

    @Test("appearing twice, or another slice on the same pan, keeps the view first borrowed")
    func keptFromTheFirstAppearance() async throws {
        let rig = try await connected()
        rig.small.appeared()
        rig.small.appeared()
        #expect(rig.station.inView?.id == 0)
        #expect(rig.station.controlled.map(\.id) == [0, 1])
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 11, name: "active", value: .bool(false)),
        ])))
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:1", properties: [
            .init(ordinal: 11, name: "active", value: .bool(true)),
        ])))
        let other = try #require(rig.main.slices.entries.first { $0.id == 1 }).slice.frequencyHz
        #expect(await settle { rig.station.inView?.id == 1 && rig.band.requestedView == Self.small(other) })
        rig.small.disappeared()
        #expect(rig.band.requestedView == Self.panadapter)
        await rig.model.disconnect()
    }

    @Test("a slice on another pan gives the first pan's view back, then borrows its own pan's")
    func anotherPan() async throws {
        let rig = try await connected(slices: 1)
        let stack = rig.main.panStack
        stack.allowsMorePans = true
        rig.main.pan.addSlice(on: .first)
        #expect(await settle { rig.main.slices.entries.count == 2 })
        stack.addPan()
        #expect(await settle { stack.band(for: Self.second).slices.entries.map(\.id) == [1] })
        await rig.fake.deliver(.delta(LinkMessage.Delta(key: "slice:1", properties: [
            .init(ordinal: 1, name: "frequency", value: .f64(7_050_000)),
            .init(ordinal: 28, name: "sampleRateHz", value: .i64(192_000)),
        ])))
        let below = stack.band(for: Self.second)
        #expect(await settle { below.slices.active?.sampleRateHz == 192_000 })
        let itsView = TuneGestures.View(centerHz: 7_060_000, spanHz: 96_000)
        below.band.requestView(itsView)
        stack.lastTouched = .first
        rig.small.appeared()
        #expect(rig.band.requestedView == Self.small(Self.sliceHz) && below.band.requestedView == itsView)
        #expect(rig.station.controlled.map(\.id) == [0, 1])

        rig.station.show(1)
        #expect(stack.lastTouched == Self.second && rig.station.inView?.id == 1)
        #expect(rig.band.requestedView == Self.panadapter)
        #expect(below.band.requestedView == Self.small(7_050_000))
        rig.small.disappeared()
        #expect(below.band.requestedView == itsView && rig.band.requestedView == Self.panadapter)
        await rig.model.disconnect()
    }

    @Test("with CTUN off the slice is centered at the earlier view's width, though it never left that view")
    func ctunOff() async throws {
        let rig = try await connected()
        var settings = rig.band.settings
        settings.ctun = false
        rig.band.settings = settings
        rig.small.appeared()
        await rig.tune(7_237_000)
        #expect(await settle { rig.band.requestedView == Self.small(7_237_000) })
        rig.small.disappeared()
        #expect(rig.band.requestedView == TuneGestures.View(centerHz: 7_237_000, spanHz: 192_000))
        await rig.model.disconnect()
    }

    /// One pan's list holds both; the band goes to the other receiver's and comes back.
    @Test("a slice on another receiver and back, on one pan: the Panadapter's view returns as it was",
          arguments: [false, true])
    func anotherReceiver(recalledThere: Bool) async throws {
        let rig = try await connected(station: FakeStation(additions: [.all, .bandStack]))
        let stack = rig.main.controls(for: .first).bandStack
        await rig.core(0, [.init(ordinal: 27, name: "panKey", value: .utf8("pan-0"))])
        await rig.core(1, [.init(ordinal: 27, name: "panKey", value: .utf8("pan-1")),
                           .init(ordinal: 1, name: "frequency", value: .f64(14_200_000)),
                           .init(ordinal: 28, name: "sampleRateHz", value: .i64(192_000))])
        #expect(await settle {
            rig.main.slices.entries.map(\.panKey) == ["pan-0", "pan-1"] && stack.availability == .ready
                && rig.main.slices.entries.last?.slice.frequencyHz == 14_200_000
        })
        rig.small.appeared()
        rig.station.show(1)
        #expect(rig.main.slices.showingAnotherBand && rig.station.inView?.id == 1)
        #expect(rig.band.requestedView == Self.small(14_200_000))
        if recalledThere {
            await rig.fake.deliverBandStack(BandStackModelTests.document(seq: 900, sliceId: 1, centerHz: 14_210_000))
            #expect(await settle { stack.stack?.lastRecall.seq == 900 })
        }
        await quiet()
        rig.station.show(0)
        #expect(!rig.main.slices.showingAnotherBand && rig.station.inView?.id == 0)
        await quiet()
        #expect(rig.band.requestedView == Self.small(Self.sliceHz))
        rig.small.disappeared()
        #expect(rig.band.requestedView == Self.panadapter)
        await rig.model.disconnect()
    }

    @Test("a band picked on the page: the Core gets the Panadapter's own view, never the page's, and a recall's view goes to the Panadapter")
    func bandStackAndTheLoan() async throws {
        let rig = try await connected(station: FakeStation(additions: [.all, .bandStack]), slices: 1)
        let stack = rig.main.controls(for: .first).bandStack
        let page = DrivingModel(main: rig.main, settings: rig.model.phoneSettings,
                                haptics: DialHaptics(generator: DialTests.Recorder()))
        await rig.core(0, [.init(ordinal: 14, name: "band", value: .enumeration(3))])
        #expect(await settle {
            stack.availability == .ready && stack.currentBand == "40m" && page.station.inView?.band == 3
        })
        func pick(_ band: Int, count: Int) async throws -> [String: LinkMessage.PropertyValue] {
            page.open(.band)
            page.pickBand(band)
            #expect(await settle { rig.fake.bandStackCommands.count == count })
            let sent = try #require(rig.fake.bandStackCommands.last)
            #expect(sent.verb == "bandStack.press")
            return Dictionary(sent.args.map { ($0.name, $0.value) }) { first, _ in first }
        }
        page.appeared()
        #expect(rig.band.requestedView == Self.small(Self.sliceHz))
        var sent = try await pick(5, count: 1)
        #expect(sent["band"] == .utf8("20m"))
        #expect(sent["viewCenterHz"] == .i64(7_200_000) && sent["viewSpanHz"] == .i64(192_000))

        // The Core opens 20 m on its saved spot, 96 kHz wide.
        await rig.core(0, [.init(ordinal: 1, name: "frequency", value: .f64(14_240_000)),
                           .init(ordinal: 14, name: "band", value: .enumeration(5))])
        await rig.fake.deliverBandStack(BandStackModelTests.document(seq: 900, centerHz: 14_230_000, spanHz: 96_000))
        #expect(await settle { stack.stack?.lastRecall.seq == 900 && page.station.inView?.band == 5 })
        await quiet()
        #expect(rig.band.requestedView == Self.small(14_240_000))
        // The next band leaves 20 m with the width it came with.
        sent = try await pick(3, count: 2)
        #expect(sent["viewCenterHz"] == .i64(14_230_000) && sent["viewSpanHz"] == .i64(96_000))
        page.disappeared()
        #expect(rig.band.requestedView == TuneGestures.View(centerHz: 14_230_000, spanHz: 96_000))
        await rig.model.disconnect()
    }

    @Test("while this phone transmits nothing is asked for; the view goes back once it stops")
    func nothingWhileTransmitting() async throws {
        let rig = try await connected()
        rig.small.appeared()
        rig.band.keyed = true
        await rig.tune(7_237_000)
        #expect(await settle { rig.station.inView?.slice.frequencyHz == 7_237_000 })
        await quiet()
        #expect(rig.band.requestedView == Self.small(Self.sliceHz))
        rig.small.disappeared()
        await quiet()
        #expect(rig.band.requestedView == Self.small(Self.sliceHz))
        rig.band.keyed = false
        #expect(await settle { rig.band.requestedView == Self.panadapter })
        await rig.model.disconnect()
    }

    @Test("while the recorder shows the past nothing is asked for, and the picture shows what the band has")
    func nothingInThePast() async throws {
        let rig = try await connected()
        rig.band.receive(.context(try #require(Self.context(center: 7_240_000, span: 100_000))))
        rig.band.receive(.displayFrame(Self.frame(strong: 400, of: 1_000)))
        rig.band.viewHeld = { true }
        rig.small.appeared()
        await quiet()
        #expect(rig.band.requestedView == Self.panadapter)
        #expect(rig.small.picture.trace.contains { $0 == -40 })
        rig.small.disappeared()
        #expect(rig.band.requestedView == Self.panadapter)
        await rig.model.disconnect()
    }

    // MARK: Words in place of the picture, and how often it draws

    @Test("the words for a paused band and for no frame within 3 seconds")
    func emptyWords() async throws {
        let rig = try await connected()
        rig.band.receive(.context(try #require(Self.context(center: 7_240_000, span: 100_000))))
        // A picture from before the page appeared is not a frame coming.
        rig.band.receive(.displayFrame(Self.frame(strong: 400, of: 1_000)))
        rig.small.appeared()
        await rig.clock.advance(by: 2_900)
        #expect(rig.small.emptyText == nil)
        await rig.clock.advance(by: 100)
        #expect(rig.small.emptyText == "No band picture from the Core.")
        rig.band.receive(.displayFrame(Self.frame(strong: 400, of: 1_000, sequence: 2)))
        #expect(rig.small.emptyText == nil)
        rig.band.paused = true
        #expect(rig.small.emptyText == "The band picture is paused to save data.")
        rig.band.paused = false
        #expect(rig.small.emptyText == nil)
        await rig.model.disconnect()
    }

    @Test("frames that stop for 3 seconds give the words again, and the next frame takes them away")
    func framesStop() async throws {
        let rig = try await connected()
        rig.band.receive(.context(try #require(Self.context(center: 7_240_000, span: 100_000))))
        rig.small.appeared()
        for frame in 1...5 {
            await rig.clock.advance(by: 1_000)
            rig.band.receive(.displayFrame(Self.frame(strong: 400, of: 1_000, sequence: UInt32(frame))))
            #expect(rig.small.emptyText == nil)
        }
        await rig.clock.advance(by: 2_900)
        #expect(rig.small.emptyText == nil)
        await rig.clock.advance(by: 100)
        #expect(rig.small.emptyText == "No band picture from the Core.")
        rig.band.receive(.displayFrame(Self.frame(strong: 400, of: 1_000, sequence: 6)))
        #expect(rig.small.emptyText == nil)
        // While this phone transmits the band holds its frames, and that is no fault of the Core's.
        rig.band.keyed = true
        await rig.clock.advance(by: 20_000)
        #expect(rig.small.emptyText == nil)
        rig.band.keyed = false
        await rig.clock.advance(by: 2_900)
        #expect(rig.small.emptyText == nil)
        await rig.clock.advance(by: 100)
        #expect(rig.small.emptyText == "No band picture from the Core.")
        await rig.model.disconnect()
    }

    @Test("a tap tunes only where there is a picture: not before one, nor while it is paused or has stopped; a drag always does")
    func tapNeedsAPicture() async throws {
        let rig = try await connected()
        let tuning = DrivingTuning(station: rig.station, settings: rig.model.phoneSettings,
                                   haptics: DialHaptics(generator: DialTests.Recorder()))
        await rig.core(0, [.init(ordinal: 6, name: "stepHz", value: .i64(1_000))])
        #expect(await settle { rig.station.inView?.stepHz == 1_000 && tuning.reason == nil })
        rig.small.appeared()
        var dragged: CGFloat?
        let finger = DrivingBandFinger(dragged: Binding(get: { dragged }, set: { dragged = $0 }), band: rig.small,
                                       tuning: tuning, tunes: true, width: 400)
        func hz() -> Double? { rig.main.slices.active?.slice.frequencyHz }
        func drag(_ points: CGFloat) {
            finger.move(to: points)
            finger.lift()
        }
        rig.band.receive(.context(try #require(Self.context(center: 7_240_000, span: 100_000))))
        finger.tap(atX: 300)
        #expect(hz() == Self.sliceHz)
        await rig.clock.advance(by: 3_000)
        #expect(rig.small.emptyText == DrivingBand.noPictureText)
        finger.tap(atX: 300)
        #expect(hz() == Self.sliceHz)
        // 40 of 400 points are 5 kHz.
        drag(-40)
        #expect(hz() == 7_241_000)

        rig.band.receive(.displayFrame(Self.frame(strong: 400, of: 1_000)))
        #expect(rig.small.hasPicture)
        finger.tap(atX: 300)
        #expect(hz() == 7_254_000)

        rig.band.paused = true
        finger.tap(atX: 300)
        #expect(hz() == 7_254_000)
        drag(40)
        #expect(hz() == 7_249_000)
        await rig.model.disconnect()
    }

    @Test("at most 20 pictures a second, and none while the page is hidden")
    func redraws() async throws {
        let rig = try await connected()
        rig.band.receive(.context(try #require(Self.context(center: 7_240_000, span: 100_000))))
        rig.small.appeared()
        await rig.clock.advance(by: 100)
        var drawn = 0
        let watch = rig.small.objectWillChange.sink { drawn += 1 }
        defer { watch.cancel() }
        // 60 frames in a second: 0, 17, 33, 50 ms...
        for frame in 1...60 {
            rig.band.receive(.displayFrame(Self.frame(strong: 400, of: 1_000, sequence: UInt32(frame))))
            await rig.clock.advance(by: frame % 3 == 0 ? 16 : 17)
        }
        // One every 50 ms, both ends of the second counted.
        #expect((15...21).contains(drawn), "\(drawn) pictures")
        await rig.clock.advance(by: 100)
        rig.small.disappeared()
        drawn = 0
        rig.band.receive(.displayFrame(Self.frame(strong: 400, of: 1_000, sequence: 61)))
        await rig.clock.advance(by: 100)
        #expect(drawn == 0)
        await rig.model.disconnect()
    }

    @Test("the page adds no display: the Core sees one endpoint with it shown and hidden")
    func noSecondEndpoint() async throws {
        let station = try FakeStation(additions: .wideband)
        let rig = try await connected(station: station, media: true, slices: 1, view: nil)
        _ = rig.band.prepareToDraw(size: CGSize(width: 1206, height: 1500), scale: 3)
        #expect(await settle { !Self.displays(station).isEmpty })
        #expect(Set(Self.displays(station).map(\.endpoint)) == [1])
        rig.small.appeared()
        #expect(await settle { Self.displays(station).last?.span == 50_000 })
        rig.small.disappeared()
        #expect(await settle { (Self.displays(station).last?.span ?? 0) > 50_000 })
        #expect(Set(Self.displays(station).map(\.endpoint)) == [1])
        await rig.model.disconnect()
    }

    // MARK: The picture

    @Test("a strong sample stands in the column of its own frequency, and each line in its own row and place")
    func placedByFrequency() {
        var state = BandState(waterfallLines: 4)
        // The older line came over 7.150 to 7.250 MHz: its sample 800 is 7.230.
        state.note(context: 1, coverage: BandCoverage(centerHz: 7_200_000, spanHz: 100_000))
        state.receive(frame: Self.frame(strong: 800, of: 1_000), manualLevels: Self.levels)
        state.note(context: 2, coverage: BandCoverage(centerHz: 7_250_000, spanHz: 100_000))
        state.receive(frame: Self.frame(strong: 400, of: 1_000, context: 2, sequence: 2), manualLevels: Self.levels)
        let picture = DrivingBandPicture.make(state: state, centerHz: 7_240_000, spanHz: 50_000, columns: 101, rows: 3,
                                              palette: BandPalette.table(for: nil))
        #expect(picture.trace.count == 101 && picture.pixels.count == 101 * 3 * 4)
        #expect(picture.trace.indices.filter { picture.trace[$0] == -40 } == [50])
        func bright(_ row: Int) -> [Int] {
            (0..<101).filter { picture.pixels[(row * 101 + $0) * 4] == 255 }
        }
        #expect(bright(0) == [50])
        // 7.230 is 15 kHz above the picture's low edge, 7.215: column 30.
        #expect(bright(1) == [30])
        #expect(bright(2).isEmpty)
    }

    @Test("columns the frame does not reach have no level and the palette's darkest color")
    func unreached() {
        var state = BandState(waterfallLines: 2)
        state.note(context: 1, coverage: BandCoverage(centerHz: 7_250_000, spanHz: 100_000))
        // Every sample at the top level, so only what is not reached is dark.
        state.receive(frame: Self.frame(floor: 0, strong: 0, of: 1_000), manualLevels: Self.levels)
        // The palette's darkest color is not its first.
        var palette = [UInt8](repeating: 200, count: 1_024)
        palette.replaceSubrange((7 * 4)..<(8 * 4), with: [1, 2, 3, 255])
        // 7.175 to 7.225: the frame begins at 7.200, the middle.
        let picture = DrivingBandPicture.make(state: state, centerHz: 7_200_000, spanHz: 50_000, columns: 100, rows: 1,
                                              palette: palette)
        #expect(picture.trace[..<50].allSatisfy { $0 == nil })
        #expect(picture.trace[50...].allSatisfy { $0 != nil })
        #expect(Array(picture.pixels[(49 * 4)..<(51 * 4)]) == [1, 2, 3, 255, 200, 200, 200, 200])
        // Before any frame there is nothing but the darkest color.
        let none = DrivingBandPicture.make(state: BandState(waterfallLines: 2), centerHz: 7_200_000, spanHz: 50_000,
                                           columns: 4, rows: 1, palette: palette)
        #expect(none.trace == [nil, nil, nil, nil])
        #expect(none.pixels == [1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255, 1, 2, 3, 255])
    }

    /// With `NEREUS_DRIVING_SHOTS` set, written as `driving-band.png`.
    @Test("the band view on screen borrows the view and draws, the newest line just under the spectrum")
    func shot() async throws {
        let rig = try await connected()
        rig.band.receive(.context(try #require(BandFlagShotTests.context())))
        _ = rig.band.prepareToDraw(size: CGSize(width: 1206, height: 1500), scale: 3)
        BandFlagShotTests.feed(rig.band, width: 1_206, lines: 200)
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(x: 0, y: 0, width: 382, height: 120)
        window.windowLevel = .alert + 1
        rig.small.appeared()
        let host = ShotHosting.host(DrivingBandView(band: rig.small, station: rig.station).preferredColorScheme(.dark))
        host.view.frame = window.bounds
        window.rootViewController = host
        window.isHidden = false
        // The window has the screen's status bar and home indicator insets, which the page's header and
        // tab bar take up in the app: taken back out, so the view has its whole 120 points.
        let insets = window.safeAreaInsets
        host.additionalSafeAreaInsets = UIEdgeInsets(top: -insets.top, left: -insets.left, bottom: -insets.bottom,
                                                     right: -insets.right)
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        await ShotWait.laidOut(window)
        #expect(rig.band.requestedView == Self.small(Self.sliceHz))
        #expect(rig.small.columns >= 382 && rig.small.rows == 72)
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        if let directory = ProcessInfo.processInfo.environment["NEREUS_DRIVING_SHOTS"], !directory.isEmpty,
           let data = image.pngData() {
            try data.write(to: URL(fileURLWithPath: directory).appendingPathComponent("driving-band.png"))
        }
        // The feed's signals are off in lines 192 to 199 and back in line 200, the newest: it is the
        // waterfall's top row, one point tall under the 48 points of spectrum, and the row below is bare noise.
        let signal = (7_247_500 - (Self.sliceHz - DrivingBand.spanHz / 2)) / DrivingBand.spanHz * 382
        let newest = Pixels.colour(image, at: CGPoint(x: signal, y: 48.5))
        let before = Pixels.colour(image, at: CGPoint(x: signal, y: 49.5))
        #expect(newest.green > 0.5, "the newest line's signal does not show: \(newest)")
        #expect(before.green < 0.2, "the line before it has no signal: \(before)")
        await rig.model.disconnect()
    }

    // MARK: Inside

    private static let levels = WaterfallHistory.Levels(lowDbm: -120, highDbm: -40)

    /// A frame of `count` samples at `floor`, one of them at -40 dBm.
    private static func frame(floor: Float = -120, strong: Int, of count: Int, context: UInt32 = 1,
                              sequence: UInt32 = 1) -> DisplayFrame {
        var line = [Float](repeating: floor, count: count)
        line[strong] = max(floor, -40)
        return DisplayFrame(endpointId: 1, contextGeneration: context, encoderSequence: sequence,
                            producerTimestamp: UInt64(sequence) * 33_000_000, isKeyframe: true, waterfallAdvance: true,
                            minDbm: -160, maxDbm: 0, traceDbm: line, waterfallDbm: line, wideDbm: [])
    }

    private static func context(center: Double, span: Double) -> MediaControlEvent.DisplayContext? {
        var context = BandFlagShotTests.context(centreHz: center)
        context?.spanHz = span
        return context
    }

    /// Each `subscribe` the app sent the fake: its endpoint and span.
    private static func displays(_ station: FakeStation) -> [(endpoint: Double, span: Double)] {
        station.messages.compactMap {
            guard case .mediaControl(let control) = $0, control.payload["op"] == .string("subscribe"),
                  case .number(let endpoint)? = control.payload["endpointId"],
                  case .number(let span)? = control.payload["spanHz"] else {
                return nil
            }
            return (endpoint, span)
        }
    }

    @MainActor
    private struct Rig {
        let model: AppModel
        let fake: FakeStation
        let station: DrivingStation
        let small: DrivingBand
        let clock: TestLinkClock
        var main: MainScreenModel { model.main }
        var band: BandModel { model.main.band }

        func tune(_ hz: Double) async {
            await core(0, [.init(ordinal: 1, name: "frequency", value: .f64(hz))])
        }

        /// What the Core says of a slice.
        func core(_ slice: Int, _ entries: [LinkMessage.PropertyEntry]) async {
            await fake.deliver(.delta(LinkMessage.Delta(key: "slice:\(slice)", properties: entries)))
        }
    }

    /// A model connected to a fake Core with slice A at 7.236.400, slice B
    /// beside it unless `slices` is 1, and the band's view at `view`. The
    /// band is fed by hand unless `media` is up.
    private func connected(station given: FakeStation? = nil, media: Bool = false, slices: Int = 2,
                           view: TuneGestures.View? = panadapter) async throws -> Rig {
        let suite = "DrivingBandTests-\(UUID().uuidString)"
        let defaults = try #require(UserDefaults(suiteName: suite))
        defaults.removePersistentDomain(forName: suite)
        let station = try given ?? FakeStation()
        let model = AppModel(phoneSettings: PhoneSettings(defaults: defaults),
                             mediaPeerFactory: media ? station.mediaPeerFactory : { QuietDrivingPeer() },
                             displaySettings: BandDisplaySettingsStore(defaults: defaults))
        await model.connect(to: station.endpoint, trust: station.trust, authenticator: station.authenticator,
                            transportFactory: station.transportFactory)
        #expect(await station.waitUntilLive())
        let json = try #require(MainScreenTests.catalogueJSON())
        await station.deliver(.delta(LinkMessage.Delta(key: "catalog", properties: [
            .init(ordinal: 0, name: "json", value: .utf8(station.catalogue(json))),
            .init(ordinal: 1, name: "revision", value: .i64(2)),
        ])))
        if slices > 1 {
            await station.deliver(BandFlagShotTests.slice(1, active: false))
        }
        await station.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 1, name: "frequency", value: .f64(Self.sliceHz)),
            .init(ordinal: 3, name: "filterLow", value: .i64(-3_000)),
            .init(ordinal: 4, name: "filterHigh", value: .i64(-100)),
            .init(ordinal: 28, name: "sampleRateHz", value: .i64(192_000)),
        ])))
        let main = model.main
        try #require(await settle {
            main.slices.entries.count == slices && main.slices.active?.slice.frequencyHz == Self.sliceHz
                && main.slices.active?.sampleRateHz == 192_000 && main.band.catalog != nil
        })
        if !media {
            main.band.endpointId = 1
        }
        if let view {
            main.band.requestView(view)
        }
        let clock = TestLinkClock()
        let driving = DrivingStation(main: main)
        return Rig(model: model, fake: station, station: driving, small: DrivingBand(station: driving, clock: clock),
                   clock: clock)
    }

    private func settle(_ condition: () -> Bool) async -> Bool {
        let deadline = Date().addingTimeInterval(30)
        while Date() < deadline {
            if condition() {
                return true
            }
            try? await Task.sleep(for: .milliseconds(10))
        }
        return condition()
    }

    /// Lets every queued main-actor turn run, for checks that nothing was asked.
    private func quiet() async {
        for _ in 0..<2_000 {
            await Task.yield()
        }
    }
}

/// A media peer that never connects: the band is fed by hand.
private final class QuietDrivingPeer: MediaPeerConnection, @unchecked Sendable {
    let localDescription = AsyncStream<String> { _ in }
    let localCandidates = AsyncStream<(candidate: String, mid: String)> { _ in }
    let audioPackets = AsyncStream<RtpPacket> { _ in }
    let displayDatagrams = AsyncStream<Data> { _ in }
    let state = AsyncStream<MediaPeer.State> { _ in }

    func setRemoteDescription(_ sdp: String) throws {}
    func addRemoteCandidate(_ candidate: String, mid: String) throws {}
    func setExpectedAudioSsrc(_ ssrc: UInt32?) {}
    func close() {}
}
