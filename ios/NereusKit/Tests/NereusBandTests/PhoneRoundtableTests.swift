// NereusSDR for iOS: phone ruler, listener reports and unkey timing
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// no-port-check: NereusSDR-original.
// Modification history (NereusSDR):
// 2026-12-19: J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.

import Foundation
import NereusBand
import Testing

struct PhoneRoundtableTests {
    @Test func releaseFreezesLastSampleEvenIfRoomEndsFirst() {
        var hold = PhoneReportHold<Int>()
        hold.update(keyed: true, scope: "A", turn: "room/1", rows: [1], now: 0)
        hold.update(keyed: true, scope: "A", turn: "room/1", rows: [2], now: 1)
        hold.update(keyed: true, scope: "A", turn: nil, rows: [], now: 2)
        #expect(hold.rows.isEmpty) // No live turn while waiting for the PTT event.
        hold.update(keyed: false, scope: "A", turn: nil, rows: [], now: 3)
        hold.update(keyed: false, scope: "A", turn: "other", rows: [9], now: 5)
        #expect(hold.rows == [2])
        #expect(hold.secondsLeft(at: 3) == 5)
        #expect(hold.secondsLeft(at: 7.99) == 1)
        #expect(hold.secondsLeft(at: 8) == 0)
    }

    @Test func conflictingTurnClearsLiveAndPendingReports() {
        var hold = PhoneReportHold<Int>()
        hold.update(keyed: true, scope: "A", turn: "our turn", rows: [1], now: 0)
        hold.update(keyed: true, scope: "A", turn: nil, rows: [], now: 1)
        hold.update(keyed: true, scope: "A", turn: nil, rows: [], now: 2, conflictingTurn: true)
        #expect(hold.rows.isEmpty)
        hold.update(keyed: true, scope: "A", turn: "our turn", rows: [1], now: 3)
        #expect(hold.rows.isEmpty)
        hold.update(keyed: false, scope: "A", turn: nil, rows: [], now: 4)
        #expect(hold.rows.isEmpty && hold.deadline == nil)
    }

    @Test func staleListenersExpireIndividuallyEvenWithoutAnotherBatch() {
        var hold = PhoneReportHold<Int>()
        hold.update(keyed: true, scope: "A", turn: "first", rows: [1, 4], now: 10) { Double($0) }
        #expect(hold.nextExpiry == 11)
        hold.expire(at: 11)
        #expect(hold.rows == [4] && hold.nextExpiry == 14)
        hold.update(keyed: true, scope: "A", turn: nil, rows: [], now: 12)
        #expect(hold.rows.isEmpty && hold.nextExpiry == 14)
        // Unkey can beat a delayed timer callback.
        hold.update(keyed: false, scope: "A", turn: nil, rows: [], now: 14)
        #expect(hold.rows.isEmpty && hold.deadline == nil)
    }

    @Test func newTurnReplacesReportsAndFreshAtReleaseGetsFullFiveSeconds() {
        var hold = PhoneReportHold<Int>()
        hold.update(keyed: true, scope: "A", turn: "first", rows: [1], now: 0)
        hold.update(keyed: true, scope: "A", turn: "second", rows: [], now: 1)
        #expect(hold.rows.isEmpty)
        hold.update(keyed: true, scope: "A", turn: "second", rows: [2], now: 2) { _ in 1 }
        hold.update(keyed: false, scope: "A", turn: nil, rows: [], now: 2.5)
        hold.expire(at: 3)
        #expect(hold.rows == [2] && hold.nextExpiry == nil && hold.deadline == 7.5)
    }

    @Test func rekeyNeverReplaysPreviousTurn() {
        var hold = PhoneReportHold<Int>()
        hold.update(keyed: true, scope: "A", turn: "first", rows: [1], now: 0)
        hold.update(keyed: false, scope: "A", turn: nil, rows: [], now: 1)
        hold.update(keyed: true, scope: "A", turn: "first", rows: [1], now: 2)
        #expect(hold.rows.isEmpty)
        #expect(hold.deadline == nil)
        hold.update(keyed: true, scope: "A", turn: "next", rows: [3], now: 3)
        #expect(hold.rows == [3])
        hold.update(keyed: false, scope: "A", turn: nil, rows: [], now: 4)
        hold.dismiss()
        #expect(hold.deadline == nil && hold.rows.isEmpty)
    }

    @Test func oneSecondRekeyAcceptsOnlyNewSamplesOfTheResumedTurn() {
        struct Report: Equatable {
            let call: String
            let t: Int64
        }
        let epoch: Int64 = 1_797_685_000_000
        var hold = PhoneReportHold<Report>()
        let turn = "room/42/1797685000000"
        func update(_ uptime: Double, keyed: Bool, rows: [Report], visible: Bool = true) {
            hold.update(keyed: keyed, scope: "A", turn: visible ? turn : nil, rows: rows,
                        now: uptime, wallNowMs: epoch + Int64(uptime * 1000), measuredAt: \.t)
        }
        let old = Report(call: "A", t: epoch + 500)
        let fastClock = Report(call: "B", t: epoch + 3_000)
        update(0.8, keyed: true, rows: [old, fastClock])
        update(1, keyed: false, rows: [], visible: false)
        #expect(hold.rows == [old, fastClock])
        update(2, keyed: true, rows: [], visible: false)
        #expect(hold.rows.isEmpty && hold.deadline == nil)
        let inGap = Report(call: "C", t: epoch + 1_999)
        update(2.1, keyed: true, rows: [old, fastClock, inGap])
        #expect(hold.rows.isEmpty)
        // Keep the original rekey cutoff even if a report arrives later.
        let fresh = Report(call: "A", t: epoch + 2_050)
        update(2.5, keyed: true, rows: [fastClock, fresh, inGap])
        #expect(hold.rows == [fresh])
        let next = Report(call: "D", t: epoch + 2_800)
        update(3, keyed: true, rows: [fresh, inGap, next])
        #expect(hold.rows == [fresh, next])
        update(3.5, keyed: false, rows: [], visible: false)
        #expect(hold.rows == [fresh, next] && hold.deadline == 8.5)
    }

    @Test func optimisticDialOrModeChangeCannotReadmitTheOldTurn() {
        for (hz, family) in [(7_237_400.0, "lsb"), (7_236_400.0, "usb")] {
            var hold = PhoneReportHold<Int>()
            let old = "A/7236400/lsb"
            let shown = "A/\(hz)/\(family)"
            hold.update(keyed: true, scope: old, turn: "first", rows: [1], now: 0)
            #expect(hold.rows == [1])
            let matches = PhoneReportHold<Int>.matchesDial(hz: hz, family: family,
                                                           contextHz: 7_236_400, contextFamily: "lsb")
            #expect(!matches)
            hold.update(keyed: true, scope: shown, turn: "first", rows: [1], now: 1, conflictingTurn: !matches)
            #expect(hold.rows.isEmpty)
            hold.update(keyed: false, scope: shown, turn: nil, rows: [], now: 2)
            #expect(hold.rows.isEmpty && hold.deadline == nil)
        }
    }

    @Test func disconnectAndRetuneInvalidateReports() {
        for change: String? in [nil, "B"] {
            for keyed in [true, false] {
                var hold = PhoneReportHold<Int>()
                hold.update(keyed: true, scope: "A", turn: "t", rows: [8], now: 1)
                hold.update(keyed: keyed, scope: change, turn: nil, rows: [], now: 2)
                #expect(hold.deadline == nil && hold.rows.isEmpty)
            }
        }
    }

    @Test func markersShareHitsUntilZoomSeparatesThem() {
        let bounds = CGRect(x: 40, y: 150, width: 300, height: 26)
        let groups = PhoneRoundtableLayout.groups(xs: [39, 41, 41, 60, 90, 339, 345], bounds: bounds)
        #expect(groups.map(\.indices) == [[1, 2, 3], [4], [5]])
        for group in groups { #expect(bounds.contains(group.frame)) }
        #expect(groups[0].frame.maxX <= groups[1].frame.minX)
        let band = BandGeometry(centerHz: 7_236_400, spanHz: 48_000, size: CGSize(width: 380, height: 200),
                                dbmRange: -140 ... -40)
        let zoom = band.zoomed(by: 0.25, about: band.centerHz)
        func positions(_ geometry: BandGeometry) -> [CGFloat] {
            [7_236_400, 7_238_400].map { CGFloat(geometry.x(forHz: $0)) }
        }
        #expect(PhoneRoundtableLayout.groups(xs: positions(band), bounds: bounds).count == 1)
        #expect(PhoneRoundtableLayout.groups(xs: positions(zoom), bounds: bounds).count == 2)
    }

    @Test func landscapeVFOLeavesItsTriangleAndBothListenerRowsVisible() throws {
        // 17e landscape capture. Normalize screenshot coordinates by the
        // measured 330-pixel VFO width, working relative to its bottom edge.
        let scale = 330 / FlagLayout.flagSize.width
        let flag = CGRect(x: 0, y: -160, width: FlagLayout.flagSize.width, height: 160)
        let top = (CGFloat(561) - 571) / scale
        let slot = CGRect(x: (430 - 518) / scale, y: top, width: (661 - 430) / scale, height: 105)
        let hud = CGRect(x: slot.maxX + 3, y: top, width: 330, height: 104)
        let ruler = CGRect(x: -240, y: top - 28, width: 640, height: 27)
        let groups = PhoneRoundtableLayout.groups(xs: [-100, 0], bounds: ruler, avoiding: [flag])
        let active = try #require(groups.last)
        #expect(active.frame.midX == 0 && active.pins.midX == 0)
        #expect(active.pins.minY >= flag.maxY && active.frame.minY >= flag.maxY)
        #expect(active.frame.contains(active.pins))
        #expect(groups.first?.frame.minY == ruler.minY)
        let before = try #require(PhoneRoundtableLayout.panel(in: slot, avoiding: [hud], count: 2))
        #expect(before.frame.intersects(flag))
        let panel = try #require(PhoneRoundtableLayout.panel(in: slot,
            avoiding: [hud, flag, active.pins], count: 2))
        #expect(panel.frame.minY >= active.pins.maxY && panel.capacity == 2)
        #expect(slot.contains(panel.frame) && !panel.frame.intersects(hud))
    }

    @Test func shortLandscapeKeepsAListenerBesideTheGauges() throws {
        let safe = CGRect(x: 52, y: 10, width: 620, height: 105)
        let controls = [CGRect(x: 215, y: 0, width: 330, height: 115),
                        CGRect(x: 57, y: 42, width: 76, height: 76),
                        CGRect(x: 565, y: 65, width: 95, height: 44)]
        let panel = try #require(PhoneRoundtableLayout.panel(in: safe, avoiding: controls, count: 3))
        #expect(safe.contains(panel.frame))
        #expect(!controls.contains { $0.intersects(panel.frame) })
        #expect(panel.capacity >= 1)
    }

    @Test func waterfallFitsBesideOrBelowMeters() throws {
        for size in [CGSize(width: 390, height: 380), CGSize(width: 740, height: 160)] {
            let bounds = CGRect(origin: .zero, size: size)
            let obstacles = [CGRect(x: bounds.midX - 165, y: 8, width: 330, height: 104),
                             CGRect(x: 8, y: size.height - 84, width: 80, height: 80),
                             CGRect(x: size.width - 100, y: size.height - 50, width: 100, height: 50)]
            let panel = try #require(PhoneRoundtableLayout.panel(in: bounds, avoiding: obstacles, count: 5))
            #expect(bounds.contains(panel.frame))
            #expect(!obstacles.contains { $0.intersects(panel.frame) })
            #expect(panel.capacity > 0)
            #expect(PhoneRoundtableLayout.panel(in: bounds, avoiding: [bounds], count: 5) == nil)
        }
    }
}
