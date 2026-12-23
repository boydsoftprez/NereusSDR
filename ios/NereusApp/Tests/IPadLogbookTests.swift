// NereusSDR for iOS: logging on the iPad: where the card goes, the panel's place in the column, Tab's way round, and the settings
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Station logbook plan Task 34, first half (design section 9.3).
@Suite("Logging on the iPad")
@MainActor
struct IPadLogbookTests {
    /// The bands of the three iPads: on their side with the column and without, and upright; and one of two stacked pans' screens is the same band.
    private static let bands: [(name: String, size: CGSize, keyboards: [CGFloat])] = [
        ("mini column", CGSize(width: 813, height: 610), [.infinity, 280]),
        ("mini hidden", CGSize(width: 1133, height: 610), [.infinity, 280]),
        ("mini upright", CGSize(width: 744, height: 545), [.infinity]),
        ("air column", CGSize(width: 860, height: 686), [.infinity, 330]),
        ("air hidden", CGSize(width: 1180, height: 686), [.infinity, 330]),
        ("air upright", CGSize(width: 820, height: 570), [.infinity]),
        ("pro column", CGSize(width: 1056, height: 898), [.infinity, 480]),
        ("pro hidden", CGSize(width: 1376, height: 898), [.infinity, 480]),
        ("pro upright", CGSize(width: 1032, height: 678), [.infinity]),
    ]

    @Test("wherever the slices are, the card is whole on the band and off PTT, the button column and the frequency")
    func cardPlace() {
        var checked = 0
        for band in Self.bands {
            for keyboard in band.keyboards {
                let column = CGRect(x: 4, y: 4, width: 84, height: band.size.height - 8)
                let ptt = CGRect(x: 96, y: band.size.height - 88, width: 76, height: 76)
                for x in stride(from: CGFloat(0), through: band.size.width - 242, by: 23) {
                    for other in [CGFloat?.none, 96, band.size.width / 2, band.size.width - 242] {
                        // A flag with its RADE row and buttons, and another slice's.
                        let flag = CGRect(x: x, y: 0, width: 242, height: 150)
                        let flags = other.map { [CGRect(x: $0, y: 0, width: 242, height: 150)] }?.filter { !$0.intersects(flag) } ?? []
                        let place = LogCardPlace(band: band.size, never: [column, ptt], frequency: flag, flags: flags, keyboard: keyboard)
                        let card = place.frame
                        checked += 1
                        let name = "\(band.name) keyboard \(keyboard) flag \(x) other \(other ?? -1): \(card)"
                        #expect(!card.isNull && card.height >= LogCardPlace.leastHeight, "\(name)")
                        #expect(CGRect(x: 0, y: 0, width: band.size.width, height: min(band.size.height, keyboard)).contains(card), "\(name)")
                        #expect(![column, ptt].contains { $0.intersects(card) }, "\(name)")
                        // Beside the column with the keyboard up, a flag in the middle can leave no room on either side.
                        let gap = max(x - 104, band.size.width - x - 242 - 16)
                        if gap >= LogCardPlace.narrow.width || keyboard == .infinity {
                            #expect(!card.intersects(flag), "\(name)")
                        }
                        if keyboard == .infinity, flags.isEmpty {
                            #expect(LogCardPlace.shown(card) >= 0.7, "\(name): the form is cut")
                        }
                    }
                }
            }
        }
        #expect(checked > 1000)
    }

    @Test("the transmit meters have room beside the card on every band without the keyboard, whole or narrowed")
    func metersFirst() {
        for band in Self.bands where !band.name.hasSuffix("column") {
            let size = band.size, sideways = !band.name.hasSuffix("upright")
            let column = CGRect(x: 4, y: 4, width: 84, height: 340)
            let ptt = CGRect(x: 96, y: size.height - 88, width: 76, height: 76), voice = VoiceButton.frame(besidePtt: ptt)
            let meters = KeyedOverlay.usualFrame(bandSize: size, waterfallTop: (size.height * 0.43).rounded(), sideways: sideways,
                                                 avoid: [column], movedPtt: nil)
            for x in stride(from: CGFloat(96), through: size.width - 242, by: 23) {
                let flag = CGRect(x: x, y: 0, width: 242, height: 157)
                let card = LogCardPlace(band: size, never: [column, ptt], frequency: flag, rather: [voice], meters: meters).frame
                let name = "\(band.name) flag \(x): card \(card), meters \(meters)"
                #expect(!card.isNull && ![column, ptt, voice, flag].contains { $0.intersects(card) }, "\(name)")
                if card.insetBy(dx: -8, dy: -8).intersects(meters) {
                    let moved = LogCardPlace.metersMoved(meters, by: card, width: size.width)
                    #expect(moved != nil, "\(name)")
                    if let moved {
                        #expect(!moved.intersects(card) && !moved.intersects(ptt) && !moved.intersects(voice) && moved.maxX <= size.width - 10
                                && moved.width >= KeyedOverlay.gaugesNarrowest, "\(name), moved \(moved)")
                    }
                }
            }
        }
    }

    @Test("the card stays put as the radio is tuned, until a flag comes under it or the keyboard does")
    func cardStays() {
        var place = LogCardPlace(band: CGSize(width: 1133, height: 610), never: [],
                                 frequency: CGRect(x: 500, y: 0, width: 242, height: 110))
        let card = place.frame
        #expect(place.keeps(card))
        place.frequency = CGRect(x: 520, y: 0, width: 242, height: 110)
        #expect(place.keeps(card))
        place.frequency = CGRect(x: card.midX, y: card.minY, width: 242, height: 110)
        #expect(!place.keeps(card) && !place.frame.intersects(place.frequency))
        place.frequency = .null
        place.keyboard = card.maxY - 20
        #expect(!place.keeps(card) && place.frame.maxY <= place.keyboard)
    }

    @Test("the Log panel is under the S-Meter, over the Recordings panel, and Roundtable's place counts without it")
    func order() {
        #expect(AppletOrder.order(roundtableAt: 1, recordings: true, log: true)
                == [.sMeter, .log, .recordings, .roundtable, .bandStack, .rx, .tx])
        #expect(AppletOrder.order(roundtableAt: 0, recordings: false, log: true) == [.roundtable, .sMeter, .log, .bandStack, .rx, .tx])
        #expect(AppletOrder.order(roundtableAt: 4, recordings: false) == [.sMeter, .bandStack, .rx, .tx, .roundtable])
    }

    @Test("Tab goes round the form's own fields, and never out of it")
    func tab() {
        let order: [EntrySheet.Field] = [.call, .sent, .received, .name, .grid, .reference, .note]
        #expect(EntrySheet.next(after: .call, in: order, back: false) == .sent)
        #expect(EntrySheet.next(after: .note, in: order, back: false) == .call)
        #expect(EntrySheet.next(after: .call, in: order, back: true) == .note)
        #expect(EntrySheet.next(after: .megahertz, in: order, back: false) == .call)
    }

    @Test("Escape has something to clear once anything is typed, and only then")
    func hasTyped() async throws {
        let shack = try await LogbookShack(), entry = shack.app.logEntry
        #expect(!entry.hasTyped)
        for type in [{ entry.call = "W" }, { entry.sent = "57" }, { entry.name = "Al" }, { entry.note = "x" }, { entry.reference = "U" }] {
            type()
            #expect(entry.hasTyped)
            entry.clear()
            #expect(!entry.hasTyped)
        }
    }

    @Test("both of the iPad's switches in Logbook settings work, and start on",
          .enabled("An iPad's settings") { await MainActor.run { UIDevice.current.userInterfaceIdiom == .pad } })
    func settings() async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let shack = try await LogbookShack(), settings = shack.app.phoneSettings
        #expect(settings.logButtonShown && settings.logPanelShown)
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(x: 0, y: 0, width: 744, height: 1133)
        window.windowLevel = .alert + 1
        window.rootViewController = ShotHosting.host(LogbookSettingsPage(model: shack.app.logbookSettings, settings: settings)
            .preferredColorScheme(.dark))
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        #expect(await ShotWait.until { IPadShotTests.element("logSettings.panel", in: window) != nil })
        await ShotWait.laidOut(window)
        LogButtonShotTests.write(window, "settings")
        for id in ["logSettings.button", "logSettings.panel"] {
            let row = try #require(IPadShotTests.element(id, in: window))
            #expect(!row.accessibilityTraits.contains(.notEnabled), "\(id)")
            #expect(row.accessibilityActivate(), "\(id)")
        }
        #expect(await ShotWait.until { !settings.logButtonShown && !settings.logPanelShown })
    }

    @Test("a contact in the Log panel says the time if it was made today, else the day")
    func when() throws {
        let now = try Date("2026-12-22T14:30:00Z", strategy: .iso8601)
        #expect(LogPanel.when(now.addingTimeInterval(-3600), now: now) == "13:30")
        #expect(LogPanel.when(now.addingTimeInterval(-86400), now: now) == "12-21")
        #expect(LogPanel.when(nil, now: now) == "-")
    }
}
