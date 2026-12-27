// NereusSDR for iOS: pictures of the Logbook's Activate, Awards and Map pages and their sheets, for comparing with the mockup
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusKitTesting
import NereusLink
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Station logbook plan Task 33. Every page is drawn as the app draws it at
/// this simulator's own size, upright and sideways, with invented contacts.
/// With `NEREUS_MAIN_SHOTS` set, each picture is written there.
@Suite("Logbook study pictures", .serialized, .timeLimit(.minutes(15)))
@MainActor
struct LogStudyShotTests {
    @Test("Activate, Awards and Map, and the sheets over them, upright, sideways and at the largest text size")
    func pictures() async throws {
        let (shack, _) = try await LogStudyTests.shack()
        let app = shack.app, logbook = shack.logbook, study = app.logStudy, activations = study.activations
        let uids = try shack.log(try LogbookShack.invented(), title: "Imported 200 contacts")
        await shack.tell()
        func page(_ segment: LogbookPage.Segment) -> some View {
            study.segment = segment
            return LogbookPage(model: logbook, study: study, open: { _ in }, logContact: {})
        }

        try await shoot("contacts", shack) { page(.contacts) }
        try await shoot("activate-start-nearby-off", shack) { page(.activate) }
        await app.logbookSettings.setNearby(true)
        #expect(await shack.settle { study.nearby.near[.sota]?.isEmpty == false })
        try await shoot("activate-start", shack) { page(.activate) }
        activations.program = .sota
        try await shoot("activate-summit", shack) { page(.activate) }
        activations.program = .pota
        activations.typed = "US-9007"
        await activations.start()
        try await shoot("activate-started", shack) { page(.activate) }
        let entry = app.logEntry
        entry.choose(other: true)
        entry.chooseBand("20m")
        entry.call = "K4QSH"
        try await shoot("entry-near", shack, sheet: true) {
            EntrySheet(model: entry, transmit: app.main.transmit, slices: app.main.slices, settings: app.phoneSettings,
                       linkUp: true, holdObserver: { _ in }, opensKeyboard: false)
        }
        for number in 0..<3 {
            entry.call = "K\(number)QSH"
            entry.reference = number == 0 ? "US-9010" : ""
            #expect(await entry.log())
        }
        try await shoot("activate-running", shack) { page(.activate) }
        let activation = try #require(activations.latest(.pota))
        let spot = SpotModel(SpotDraft(call: "W1QRA", hertz: 14_250_000, mode: "SSB", program: .pota, reference: "US-9007"),
                             logbook: logbook) { nil }
        try await shoot("spot", shack, sheet: true) { SpotSheet(model: spot, spots: app.spots) }
        #expect(study.spotMyself(activation, nil).draft.reference == "US-9007")
        for number in 3..<11 {
            entry.call = "K\(number % 10)QT\(number < 10 ? "O" : "P")"
            #expect(await entry.log())
        }
        try await shoot("activate-activated", shack) { page(.activate) }
        try await shoot("activate-largest", shack, type: .accessibility5) { page(.activate) }
        await activations.finish(.pota)
        #expect(activations.shared?.urls.count == 1)
        activations.shared = nil
        try await shoot("activate-finished", shack) { page(.activate) }

        try await shoot("awards", shack) { page(.awards) }
        try await shoot("awards-whole", shack, height: 1500) { page(.awards) }
        for award in [LogAward.states, .cqZones, .dxcc] {
            try await shoot("awards-\(award.rawValue)", shack) {
                // As the app's own page scrolls it.
                ScrollView { AwardsPage(study: study, opened: award) { _, _ in }.padding(12) }.logbookSharpTop()
            }
        }
        logbook.state = LogAwards.entries(.states).first { $0.key == "TX" }
        try await shoot("contacts-state", shack) { page(.contacts) }
        logbook.state = nil
        try await shoot("awards-largest", shack, type: .accessibility5) { page(.awards) }

        try await shoot("map", shack) { page(.map) }
        let place = try #require(study.places.all.last { !$0.isCountry })
        try await shoot("map-chosen", shack) { LogMapPage(study: study, open: { _ in }, chosen: place.point, zoom: 4).padding(12) }
        try await shoot("map-largest", shack, type: .accessibility5) {
            LogMapPage(study: study, open: { _ in }, chosen: place.point).padding(12)
        }

        // The questions from Wavelog.
        let core = shack.station.coreLog
        func ask(_ name: String, _ kind: LogQuestion.Kind, picks: [String: LogQuestion.Pick] = [:], lines: [[String: String]] = [],
                 more: [String: Any] = [:]) async throws {
            core.ask(kind, about: [uids[0]], lines: lines, more: more)
            try shack.log([["CALL": "N5QTO", "QSO_DATE": "20250101", "TIME_ON": "120000", "BAND": "40m", "MODE": "CW"]])
            await shack.tell()
            let question = try #require(logbook.openQuestions.last { $0.kind == kind })
            try await shoot(name, shack, sheet: true) { QuestionPage(model: logbook, question: question, picks: picks) }
        }
        try await ask("question-both-changed", .bothChanged, picks: ["NAME": .theirs], lines: [
            ["field": "COMMENT", "ours": "Worked from the porch", "theirs": "Worked from the garden, a longer note than fits on a line"],
            ["field": "NAME", "ours": "Alma", "theirs": "Alma B"], ["field": "RST_RCVD", "ours": "", "theirs": "57"]])
        try await ask("question-gone", .goneFromWavelog)
        try await ask("question-gone-many", .goneFromWavelog, more: [
            "count": 24, "checkFirst": true, "calls": ["K4QSH", "W1QRA", "DL3QRF"],
            "words": "24 contacts are gone from Wavelog at once. Check Wavelog first: they may have been removed by mistake, or this key may no longer see them."])
        try await ask("question-corrected", .goneFromWavelog, more: [
            "count": 31, "checkFirst": true, "refilled": true, "corrected": true, "calls": ["K4QSH", "W1QRA", "DL3QRF"]])
        try await ask("question-refilled", .goneFromWavelog, more: [
            "count": 31, "checkFirst": true, "refilled": true, "calls": ["K4QSH", "W1QRA", "DL3QRF"],
            "words": "Wavelog has another callsign or start time for 31 contacts at once. It may have been replaced or filled again. Nothing was changed here or there, and nothing is sent until you answer. Keep the contacts to look at both logs again as the first time."])

        // No signal: all three pages still work, and what needs one says so.
        await app.disconnect()
        logbook.noSignal = true
        activations.typed = "US-9004"
        await activations.start()
        entry.call = "K7QRC"
        #expect(await entry.log())
        try await shoot("no-signal-activate", shack) { page(.activate) }
        try await shoot("no-signal-awards", shack) { page(.awards) }
        try await shoot("no-signal-map", shack) { page(.map) }
        #expect(study.places.contacts > 200)
    }

    // MARK: Helpers

    /// The page over the tab bar, or a sheet by itself, each way up.
    private func shoot(_ name: String, _ shack: LogbookShack, height: CGFloat? = nil, type: DynamicTypeSize = .large,
                       sheet: Bool = false, @ViewBuilder content: () -> some View) async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let upright = scene.screen.bounds.size
        for sideways in height == nil ? [false, true] : [false] {
            let size = sideways ? CGSize(width: upright.height, height: upright.width)
                : CGSize(width: upright.width, height: height ?? upright.height)
            let window = UIWindow(windowScene: scene)
            window.frame = CGRect(origin: .zero, size: size)
            window.windowLevel = .alert + 1
            let host = ShotHosting.host(VStack(spacing: 0) {
                content()
                if !sheet {
                    Spacer(minLength: 0)
                    TabBar(selection: .constant(.tools), sideways: sideways, logbook: shack.logbook)
                }
            }
            .background(ChromeColours.page)
            .dynamicTypeSize(type)
            .preferredColorScheme(.dark))
            host.view.frame = CGRect(origin: .zero, size: size)
            window.rootViewController = host
            window.isHidden = false
            // The room a phone keeps at its edges, each way up.
            let own = window.safeAreaInsets
            let edges = sideways ? UIEdgeInsets(top: 0, left: 59, bottom: 21, right: 59) : UIEdgeInsets(top: 54, left: 0, bottom: 34, right: 0)
            host.additionalSafeAreaInsets = UIEdgeInsets(top: edges.top - own.top, left: edges.left - own.left,
                                                         bottom: edges.bottom - own.bottom, right: edges.right - own.right)
            defer {
                window.isHidden = true
                window.rootViewController = nil
            }
            await ShotWait.laidOut(window)
            await shack.logbook.refresh()
            await shack.app.logStudy.read()
            await shack.app.logStudy.activations.read()
            try await Task.sleep(for: .milliseconds(500))
            await ShotWait.laidOut(window)
            let shown = name + (sideways ? "-sideways" : "")
            check(window, shown, width: size.width)
            write(window, shown)
        }
    }

    /// Everything named lies inside the screen's width, has a name to speak, and says nothing a program would.
    private func check(_ window: UIWindow, _ name: String, width: CGFloat) {
        var queue: [NSObject] = [window], next = 0
        while next < queue.count, next < 50_000 {
            let element = queue[next]
            next += 1
            if let elements = element.accessibilityElements as? [NSObject] {
                queue += elements
            } else {
                let count = element.accessibilityElementCount()
                if count != NSNotFound, count > 0 {
                    queue += (0..<count).compactMap { element.accessibilityElement(at: $0) as? NSObject }
                }
            }
            queue += (element as? UIView)?.subviews ?? []
            let said = [element.accessibilityLabel, element.accessibilityValue, element.accessibilityHint].compactMap { $0 }
            for word in ["nil", "Optional", "null", "undefined", "NaN"] {
                #expect(!said.contains { $0.split { !$0.isLetter && $0 != "(" }.contains(Substring(word)) || $0.contains(word + "(") },
                        "\(name): \(said)")
            }
            guard let id = SetupTypedEntryTests.identifier(element),
                  ["logbook.", "activate.", "awards.", "logMap", "spot.", "entry."].contains(where: id.hasPrefix),
                  !id.hasPrefix("logbook.band."), !id.hasPrefix("entry.near."), !id.hasPrefix("entry.band."),
                  !id.hasPrefix("entry.mode.") else {
                continue
            }
            #expect(element.accessibilityLabel?.isEmpty == false, "\(name): \(id) has no name to speak")
            let frame = element.accessibilityFrame
            #expect(frame.minX >= 0 && frame.maxX <= width + 0.5, "\(name): \(id) runs from \(frame.minX) to \(frame.maxX)")
        }
    }

    private func write(_ window: UIWindow, _ name: String) {
        guard let directory = ProcessInfo.processInfo.environment["NEREUS_MAIN_SHOTS"], !directory.isEmpty else {
            return
        }
        let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
            window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
        }
        try? image.pngData()?.write(to: URL(fileURLWithPath: directory).appendingPathComponent("\(name).png"))
    }
}
