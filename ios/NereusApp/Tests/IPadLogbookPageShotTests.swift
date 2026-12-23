// NereusSDR for iOS: pictures of the iPad's Logbook page at this iPad's size, each way up and in a narrow window, and of the phone's page under its title bar
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusKitTesting
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Station logbook plan Task 34. With `NEREUS_MAIN_SHOTS` set, each picture is written there.
@Suite("iPad Logbook page pictures", .serialized, .timeLimit(.minutes(20)))
@MainActor
struct IPadLogbookPageShotTests {
    private static var screen: CGSize {
        let size = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first?.screen.bounds.size ?? .zero
        return CGSize(width: min(size.width, size.height), height: max(size.width, size.height))
    }

    @Test("Contacts, Activate, Awards and Map on this iPad, sideways, upright and in a narrow window",
          .enabled("The iPad's page is drawn on an iPad simulator") {
              await MainActor.run { UIDevice.current.userInterfaceIdiom == .pad }
          })
    func pictures() async throws {
        let shack = try await IPadLogbookPageTests.shack()
        let app = shack.app, logbook = shack.logbook, study = app.logStudy, desk = study.desk
        let screen = Self.screen
        for (way, size) in [("side", CGSize(width: screen.height, height: screen.width)), ("up", screen)] {
            try await LogbookWindow.open(shack, size) { page in
                @MainActor func shoot(_ name: String) async {
                    await page.settle()
                    check(page.window, "\(way)-\(name)")
                    LogButtonShotTests.write(page.window, "\(way)-\(name)")
                }
                study.segment = .contacts
                await shoot("contacts")
                logbook.sort = LogSort(column: .country, descending: false)
                await shoot("contacts-by-country")
                logbook.sort = LogSort()
                await logbook.refresh()
                desk.select()
                logbook.rows.prefix(4).dropFirst().forEach { desk.tick($0.uid) }
                await shoot("select")
                desk.stopSelecting()
                logbook.search = "K9ZZZ"
                await shoot("not-worked")
                logbook.search = ""
                study.segment = .activate
                await shoot("activate-start")
                study.segment = .awards
                for award in [LogAward.states, .cqZones, .dxcc] {
                    desk.award = award
                    await shoot("awards-\(award.rawValue)")
                }
                desk.award = .states
                desk.entry = study.awards[.states]?.rows.first?.key
                await shoot("awards-entry")
                desk.entry = nil
                study.segment = .map
                await shoot("map")
                try await page.press("logMap.next")
                await shoot("map-open")
                desk.place = nil
            }
        }
        try await LogbookWindow.open(shack, CGSize(width: 375, height: screen.width)) { page in
            for segment in LogbookPage.Segment.allCases {
                study.segment = segment
                await page.settle()
                LogButtonShotTests.write(page.window, "narrow-\(segment)")
            }
        }

        // An activation that runs, with a contact.
        study.activations.typed = "US-9007"
        await study.activations.start()
        let entry = app.logEntry
        entry.choose(other: true)
        entry.chooseBand("20m")
        entry.messageTime = .seconds(600)
        shack.station.coreLog.setStation("K4QSH", ["call": "K4QSH", "name": "Alma Example", "country": "United States", "grid": "EM85",
                                                   "photoUrl": "https://example.invalid/k4qsh.jpg"], photo: LogbookPagesShotTests.photo())
        for call in ["K4QSH", "K7QRC"] {
            entry.call = call
            #expect(await entry.log())
        }
        entry.otherMegahertz = "14.285"
        study.segment = .activate
        for (way, size) in [("side", CGSize(width: screen.height, height: screen.width)), ("up", screen)] {
            try await LogbookWindow.open(shack, size) { page in
                check(page.window, "\(way)-activate-running")
                LogButtonShotTests.write(page.window, "\(way)-activate-running")
                entry.call = "K4QSH"
                await page.settle()
                try await Task.sleep(for: .milliseconds(600))
                check(page.window, "\(way)-activate-typed")
                LogButtonShotTests.write(page.window, "\(way)-activate-typed")
                try await page.press("entry.spot")
                #expect(await ShotWait.until { page.window.rootViewController?.presentedViewController?.isBeingPresented == false })
                LogButtonShotTests.write(page.window, "\(way)-spot")
                page.window.rootViewController?.dismiss(animated: false)
                #expect(await ShotWait.until { page.window.rootViewController?.presentedViewController == nil })
                // Log again for another station keeps it.
                entry.start(with: "K7QRC")
                await page.settle()
                LogButtonShotTests.write(page.window, "\(way)-activate-kept")
                entry.clear()
            }
        }
        study.segment = .contacts
        // The entry sheet closed over the page: what was logged is said there, with its Undo.
        for (way, size) in [("side", CGSize(width: screen.height, height: screen.width)), ("up", screen)] {
            try await LogbookWindow.open(shack, size) { page in
                #expect(page.element("entry.undo") != nil)
                LogButtonShotTests.write(page.window, "\(way)-contacts-logged")
            }
        }
        entry.dismissMessage()
        try await LogbookWindow.open(shack, CGSize(width: screen.height, height: screen.width), type: .xxxLarge) { page in
            check(page.window, "side-contacts-large-text")
            LogButtonShotTests.write(page.window, "side-contacts-large-text")
        }
        // Without a Core nothing can be spotted: the button stays, with why under it.
        await app.disconnect()
        entry.call = "K4QSH"
        for (way, size) in [("side", CGSize(width: screen.height, height: screen.width)), ("up", screen)] {
            for segment in [LogbookPage.Segment.contacts, .activate] {
                study.segment = segment
                try await LogbookWindow.open(shack, size) { page in
                    let id = segment == .contacts ? "logbook.spot" : "entry.spot"
                    #expect(page.element(id)?.accessibilityTraits.contains(.notEnabled) == true)
                    #expect(page.element("\(id).reason")?.accessibilityLabel == "Spot: Core offline")
                    check(page.window, "\(way)-offline-\(segment)")
                    LogButtonShotTests.write(page.window, "\(way)-offline-\(segment)")
                }
            }
        }
    }

    /// The pages whose top the system's scroll edge blurred, under the app's
    /// own title bar and as sheets, each way up.
    @Test("the top of every Logbook page and sheet is sharp at rest")
    func tops() async throws {
        let shack = try await IPadLogbookPageTests.shack(), app = shack.app, study = app.logStudy
        let screen = Self.screen, isPad = UIDevice.current.userInterfaceIdiom == .pad
        let contact = try #require(try await shack.logbook.client.copy?.page(LogFilter(), offset: 0, limit: 1).rows.first)
        shack.station.coreLog.ask(.goneFromWavelog, about: [contact.uid], lines: [], more: [:])
        try shack.log([["CALL": "N5QTO", "QSO_DATE": "20250101", "TIME_ON": "120000", "BAND": "40m", "MODE": "CW"]])
        await shack.tell()
        let question = try #require(shack.logbook.openQuestions.first)
        for sideways in [false, true] {
            let size = sideways ? CGSize(width: screen.height, height: screen.width) : screen
            let edges = isPad ? UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0)
                : sideways ? UIEdgeInsets(top: 0, left: 59, bottom: 21, right: 59) : UIEdgeInsets(top: 54, left: 0, bottom: 34, right: 0)
            let way = sideways ? "side" : "up"
            for segment in LogbookPage.Segment.allCases {
                study.segment = segment
                try await LogbookWindow.open(shack, size, edges: edges) { sharp($0.window, "\(way)-top-\(segment)") }
            }
            for (name, page) in [("station", ToolsTab.Page.logbookStation(call: contact.call, contact: contact.uid)),
                                 ("changes", .logbookChanges), ("settings", .logbookSettings)] {
                try await LogbookWindow.open(shack, size, edges: edges, route: [.logbook, page]) {
                    sharp($0.window, "\(way)-top-\(name)")
                }
            }
            let spot = SpotModel(SpotDraft(call: "W1QRA", hertz: 14_250_000, mode: "SSB", program: .pota, reference: "US-9007"),
                                 logbook: shack.logbook) { nil }
            for (name, sheet) in [("sheet-spot", AnyView(SpotSheet(model: spot, spots: app.spots))),
                                  ("sheet-edit", AnyView(ContactEditor(model: shack.logbook, contact: contact))),
                                  ("sheet-question", AnyView(QuestionPage(model: shack.logbook, question: question)))] {
                try await present(sheet, size) { sharp($0, "\(way)-top-\(name)") }
            }
        }
        await app.disconnect()
    }

    /// A sheet over an empty page, as the app opens it.
    private func present(_ sheet: AnyView, _ size: CGSize, body: (UIWindow) -> Void) async throws {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        window.rootViewController = ShotHosting.host(ChromeColours.page.ignoresSafeArea()
            .sheet(isPresented: .constant(true)) { sheet }.preferredColorScheme(.dark))
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        #expect(await ShotWait.until { window.rootViewController?.presentedViewController?.isBeingPresented == false })
        await ShotWait.laidOut(window)
        try await Task.sleep(for: .milliseconds(700))
        body(window)
    }

    /// Every scroll view that stands on the screen has the system's top edge effect off.
    private func sharp(_ window: UIWindow, _ name: String) {
        LogButtonShotTests.write(window, name)
        guard #available(iOS 26.0, *) else {
            return
        }
        var queue: [UIView] = [window]
        while let view = queue.popLast() {
            queue += view.subviews
            if let scroll = view as? UIScrollView, !(view is UITextView), scroll.contentSize.height > 60, scroll.bounds.height > 60 {
                #expect(scroll.topEdgeEffect.isHidden, "\(name): a page of \(scroll.contentSize) has a blurred top")
            }
        }
    }

    /// Everything named lies inside the window and has a name to speak, and what is pressed is not cut.
    private func check(_ window: UIWindow, _ name: String) {
        for id in ["logbook.segment.0", "logbook.segment.3", "logbook.search", "logbook.logContact", "logbook.unconfirmed", "logbook.select",
                   "logbook.sort.call", "logbook.count", "logbook.changes", "logbook.select.count", "logbook.select.all",
                   "logbook.select.share", "logbook.select.delete", "logbook.edit", "logbook.logAgain", "logbook.spot", "logbook.station.call",
                   "awards.states", "awards.needed", "awards.states.CA", "awards.entry", "awards.entry.close", "logMap.in",
                   "logMap.reset", "logMap.next", "logMap.here", "activate.contacts", "entry.call", "entry.log", "entry.spot", "activate.spot", "activate.finish"] {
            guard let element = IPadShotTests.element(id, in: window) else {
                continue
            }
            let frame = element.accessibilityFrame
            #expect(frame.minX >= 0 && frame.maxX <= window.bounds.width + 0.5, "\(name): \(id) at \(frame)")
            #expect(frame.width >= 20 && element.accessibilityLabel?.isEmpty == false, "\(name): \(id) at \(frame)")
        }
    }
}
