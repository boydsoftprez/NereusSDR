// NereusSDR for iOS: the questions before contacts are deleted, and the message on an answer the Core has not given, as they stand on the screen
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusKitTesting
import NereusMirror
import NereusModels
@testable import NereusSDR
import Testing
import UIKit

/// Each is opened as an operator opens it, at this device's own size. With
/// `NEREUS_MAIN_SHOTS` set, each picture is written there.
@Suite("Logbook questions on the screen", .serialized, .timeLimit(.minutes(5)))
@MainActor
struct LogbookQuestionShotTests {
    private static var isPad: Bool { UIDevice.current.userInterfaceIdiom == .pad }

    private func open(_ shack: LogbookShack, _ route: [ToolsTab.Page], body: (LogbookWindow) async throws -> Void) async throws {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let edges = Self.isPad ? UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0) : UIEdgeInsets(top: 59, left: 0, bottom: 34, right: 0)
        try await LogbookWindow.open(shack, scene.screen.bounds.size, edges: edges, route: route, body: body)
    }

    private static func scrolls(in view: UIView) -> [UIScrollView] {
        ((view as? UIScrollView).map { [$0] } ?? []) + view.subviews.flatMap(scrolls(in:))
    }

    /// The question over the page: its title and its words, once it stands still.
    private func question(_ page: LogbookWindow) async throws -> (title: String, words: String) {
        func top() -> UIViewController? {
            var top = page.window.rootViewController
            while let next = top?.presentedViewController {
                top = next
            }
            return top
        }
        #expect(await ShotWait.until { top() is UIAlertController && top()?.isBeingPresented == false }, "no question: \(String(describing: top()))")
        try await Task.sleep(for: .milliseconds(600))
        let alert = try #require(top() as? UIAlertController)
        return (alert.title ?? "", alert.message ?? "")
    }

    @Test("one contact: the question says that Wavelog's copy goes too, where the Core deletes there")
    func one() async throws {
        let shack = try await IPadLogbookPageTests.shack(), logbook = shack.logbook
        await logbook.refresh()
        let contact = try #require(logbook.rows.first)
        // On an iPad the first contact is beside the list by itself.
        try await open(shack, Self.isPad ? [.logbook] : [.logbook, .logbookStation(call: contact.call, contact: contact.uid)]) { page in
            for _ in 0..<6 where page.element("logbook.delete") == nil || !Self.isPad {
                for scroll in Self.scrolls(in: page.window) where scroll.contentSize.height > scroll.bounds.height + 1 && scroll.bounds.height > 200 {
                    scroll.setContentOffset(CGPoint(x: scroll.contentOffset.x, y: scroll.contentSize.height + scroll.adjustedContentInset.bottom
                        - scroll.bounds.height), animated: false)
                }
                await page.settle()
            }
            try await page.press("logbook.delete")
            let asked = try await question(page)
            #expect(asked.title == "Delete \(contact.call), \(LogbookText.day(contact))?")
            #expect(asked.words == "It moves to Deleted here, on the Core and on every device. Undo brings it back. It is deleted from Wavelog too.")
            LogButtonShotTests.write(page.window, "delete-one")
        }
        #expect(logbook.client.waiting == 0 && logbook.done == nil, "only asked")
        await shack.app.disconnect()
    }

    @Test("several contacts: the same", .enabled("Only an iPad selects several") { await MainActor.run { isPad } })
    func several() async throws {
        let shack = try await IPadLogbookPageTests.shack(), logbook = shack.logbook
        try await open(shack, [.logbook]) { page in
            try await page.press("logbook.select")
            logbook.rows.prefix(3).forEach { shack.app.logStudy.desk.tick($0.uid) }
            await page.settle()
            try await page.press("logbook.select.delete")
            let asked = try await question(page)
            #expect(asked.title == "Delete 3 contacts?")
            #expect(asked.words == "They move to Deleted here, on the Core and on every device. Undo brings them back. They are deleted from Wavelog too.")
            LogButtonShotTests.write(page.window, "delete-several")
        }
        shack.app.logStudy.desk.stopSelecting()
        #expect(logbook.done == nil, "only asked")
        await shack.app.disconnect()
    }

    @Test("no answer in time: the question stays, and says that the Core may still be working on it")
    func unanswered() async throws {
        // The fifteen minutes, made short.
        let shack = try await LogbookShack(longAnswer: .seconds(2)), logbook = shack.logbook
        await shack.connect()
        let uids = try shack.log([["CALL": "W1QRA", "QSO_DATE": "20261220", "TIME_ON": "143200", "BAND": "20m", "FREQ": "14.250",
                                   "MODE": "SSB", "RST_SENT": "59", "RST_RCVD": "57", "NAME": "Alma"]])
        await shack.tell()
        shack.station.coreLog.ask(.goneFromWavelog, about: uids)
        try shack.log([["CALL": "K4QSH", "QSO_DATE": "20250101", "TIME_ON": "120000", "BAND": "40m", "MODE": "CW"]])
        await shack.tell()
        shack.station.coreLog.leaveUnanswered("answer")
        try await open(shack, [.logbook]) { page in
            logbook.asking = try #require(logbook.openQuestions.first)
            #expect(await ShotWait.until { page.element("logbook.answer.deleteHere") != nil })
            await page.settle()
            try await page.press("logbook.answer.deleteHere")
            #expect(await ShotWait.until { page.element("logbook.answer.problem") != nil }, "no message")
            await page.settle()
            #expect(page.element("logbook.answer.problem")?.accessibilityLabel == "The Core has not answered so far. It may still be working on it.")
            #expect(page.element("logbook.answer.deleteHere") != nil, "it can be answered again")
            LogButtonShotTests.write(page.window, "answer-not-given")
            logbook.asking = nil
            await page.settle()
        }
        await shack.app.disconnect()
    }

    @Test("the words, and the Core's answer over what its list of services says")
    func words() async throws {
        #expect(LogbookText.deleting(1, wavelog: false) == "It moves to Deleted here, on the Core and on every device. Undo brings it back.")
        #expect(LogbookText.deleting(20, wavelog: false) == "They move to Deleted here, on the Core and on every device. Undo brings them back.")
        let shack = try await LogbookShack(), logbook = shack.logbook
        #expect(!logbook.deletesInWavelog)
        await shack.connect()
        #expect(logbook.deletesInWavelog, "Wavelog is on")
        // A key that only adds contacts has no check of Wavelog's log.
        shack.station.coreLog.setService("wavelog", FakeCoreLog.Service())
        await logbook.learnOfWavelog()
        #expect(!logbook.deletesInWavelog)
        // Without the Core, what it said last holds.
        await shack.app.disconnect()
        await logbook.learnOfWavelog()
        #expect(!logbook.deletesInWavelog)
        await logbook.use(core: "another core")
        #expect(!logbook.deletesInWavelog)
    }
}
