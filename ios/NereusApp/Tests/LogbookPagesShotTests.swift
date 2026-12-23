// NereusSDR for iOS: pictures of the Logbook's pages, for comparing with the mockup, and proof that a question opens nothing
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
import ObjectiveC
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Station logbook plan Task 31. Every page is drawn as the app draws it at
/// this simulator's own size, with invented contacts, at the default text
/// size and the largest one. With `NEREUS_MAIN_SHOTS` set, each picture is
/// written there.
@Suite("Logbook pages pictures", .serialized, .timeLimit(.minutes(15)))
@MainActor
struct LogbookPagesShotTests {
    private static let largest = DynamicTypeSize.accessibility5

    @Test("the Logbook's pages, with a Core and without one, and at the largest text size")
    func pictures() async throws {
        let shack = try await LogbookShack()
        let app = shack.app, logbook = shack.logbook
        shack.station.coreLog.setStation("W1QRA", Self.record, photo: Self.photo())
        await shack.connect()
        try shack.log(try LogbookShack.invented(), title: "Imported 200 contacts")
        await shack.tell()
        let flow = Self.flow(app, shack.station)
        func tab(_ route: [ToolsTab.Page]) -> ToolsTab { ToolsTab(app: app, flow: flow, spots: app.spots, route: route) }

        try await shoot("tools", shack) { tab([]) }
        try await shoot("contacts", shack) { tab([.logbook]) }
        logbook.search = "W1QRA"
        try await shoot("search-worked", shack) { tab([.logbook]) }
        logbook.search = "T8XX"
        try await shoot("search-never-worked", shack) { tab([.logbook]) }
        logbook.search = ""

        let uids = try await shack.ask()
        try await shoot("tools-question", shack) { tab([]) }
        try await shoot("contacts-question", shack) { tab([.logbook]) }
        let question = try #require(logbook.openQuestions.first)
        let contact = try #require(try await logbook.client.copy?.contact(uids[0]))
        let contactPage: [ToolsTab.Page] = [.logbook, .logbookStation(call: "W1QRA", contact: uids[0])]
        await logbook.lookUp("W1QRA")
        try await shoot("station", shack) { tab([.logbook, .logbookStation(call: "W1QRA", contact: nil)]) }
        try await shoot("contact", shack) { tab(contactPage) }
        try await shoot("contact-whole", shack, height: 2300) { tab(contactPage) }
        try await shoot("edit", shack) { ContactEditor(model: logbook, contact: contact) }
        try await shoot("question-same-contact", shack) { QuestionPage(model: logbook, question: question) }
        for kind in [LogQuestion.Kind.bothChanged, .goneFromWavelog] {
            shack.station.coreLog.ask(kind, about: [uids[0]], lines: kind == .bothChanged
                ? [["field": "NAME", "ours": "Alma", "theirs": "Alma B"]] : [])
            // Questions come with a change of the log.
            try shack.log([["CALL": "K4QSH", "QSO_DATE": "20250101", "TIME_ON": "120000", "BAND": "40m", "MODE": "CW"]])
            await shack.tell()
            let other = try #require(logbook.openQuestions.first { $0.kind == kind })
            try await shoot("question-\(kind.rawValue)", shack) { QuestionPage(model: logbook, question: other) }
        }
        try await shoot("largest-question", shack, type: Self.largest, bottomToo: true) {
            QuestionPage(model: logbook, question: question)
        }
        _ = await logbook.edit(contact, ["NAME": "Alma B"], title: "Edited W1QRA")
        let again = try #require(try await logbook.client.copy?.contact(uids[0]))
        _ = await logbook.edit(again, ["COMMENT": "Invented note"], title: "Edited W1QRA")
        let groups = try #require(try await logbook.client.copy?.groups(offset: 0, limit: 5))
        await logbook.undo(groups[1].id)
        #expect(logbook.undoRefusal != nil)
        try await shoot("changes-refused", shack) { tab([.logbook, .logbookChanges]) }
        let second = try #require(try await logbook.client.copy?.contact(uids[1]))
        #expect(await logbook.delete(second) == nil)
        try await shoot("contacts-deleted", shack) { tab([.logbook]) }
        logbook.dismissDone()

        for (name, route) in [("contacts", [.logbook]), ("contact", contactPage), ("changes", [.logbook, .logbookChanges])]
            as [(String, [ToolsTab.Page])] {
            try await shoot("largest-\(name)", shack, type: Self.largest, bottomToo: name == "contact") { tab(route) }
        }
        logbook.search = "T8XX"
        try await shoot("largest-search", shack, type: Self.largest, bottomToo: true) { tab([.logbook]) }
        logbook.search = ""
        try await shoot("largest-edit", shack, type: Self.largest, bottomToo: true) { ContactEditor(model: logbook, contact: contact) }

        // The Core goes away: the log stays, and what needs it says why.
        await app.disconnect()
        logbook.noSignal = true
        try await logbook.save(ChangeSet(title: "Logged K7QRC", ContactChange(uid: UUID(), action: .add, fields: [
            "CALL": "K7QRC", "QSO_DATE": "20261221", "TIME_ON": "120000", "FREQ": "14.025", "BAND": "20m", "MODE": "CW",
            "RST_SENT": "599", "RST_RCVD": "579"])))
        try await shoot("no-signal-contacts", shack) { tab([.logbook]) }
        logbook.search = "K7QRC"
        try await shoot("no-signal-search", shack) { tab([.logbook]) }
        logbook.search = ""
        try await shoot("no-signal-station", shack, height: 1500) { tab([.logbook, .logbookStation(call: "K7QRC", contact: nil)]) }
        logbook.noSignal = false
        try await shoot("core-offline-tools", shack) { tab([]) }
    }

    // MARK: A question opens nothing

    /// One arrangement of the radio screen.
    private struct Arrangement {
        let name: String
        let size: CGSize
        var insets = UIEdgeInsets.zero
        let root: AnyView
    }

    @Test("a question that arrives presents nothing in any arrangement of the radio screen, and changes no part of it")
    func questionPresentsNothing() async throws {
        let shack = try await LogbookShack()
        await shack.connect()
        let app = shack.app
        let flow = Self.flow(app, shack.station)
        flow.show(.band)
        // The two contacts the questions are about are in the log from the
        // start: the iPad's Log panel lists the last contacts, and a new one changes it.
        let pair = try await shack.ask()
        await shack.logbook.refresh()
        #expect(await shack.logbook.answer(try #require(shack.logbook.openQuestions.first), .keepBoth) == nil)
        #expect(await shack.settle { shack.logbook.questions == 0 })
        PresentationCount.start()
        defer { PresentationCount.stop() }
        for arrangement in arrangements(app, flow) {
            let window = try window(arrangement.size, insets: arrangement.insets) { arrangement.root }
            defer { Self.close(window) }
            await ShotWait.laidOut(window)
            let before = try await still(window)
            let shown = PresentationCount.presented
            #expect(shack.logbook.questions == 0)
            shack.station.coreLog.ask(.sameContact, about: pair)
            await shack.tell()
            #expect(shack.logbook.questions == 1)
            await ShotWait.laidOut(window)
            let after = try await still(window)
            #expect(PresentationCount.presented == shown, "\(arrangement.name): something was presented")
            #expect(window.rootViewController?.presentedViewController == nil, "\(arrangement.name)")
            #expect(before.controls == after.controls, "\(arrangement.name): its controls changed")
            #expect(before.picture == after.picture, "\(arrangement.name): the radio screen changed")
            if before != after {
                write(window, "changed-\(arrangement.name)")
            }
            // Answered, so that the next arrangement starts without one.
            await shack.logbook.refresh()
            let question = try #require(shack.logbook.openQuestions.first)
            #expect(await shack.logbook.answer(question, .keepBoth) == nil)
            #expect(await shack.settle { shack.logbook.questions == 0 })
        }
        await app.disconnect()
    }

    private func arrangements(_ app: AppModel, _ flow: ConnectionFlow) -> [Arrangement] {
        var out: [Arrangement] = []
        // The whole app on its Panadapter tab, as RootView draws it, on the
        // smallest and the largest phone and an iPad, each way up.
        for shape in WalkShape.all where !shape.larger {
            out.append(Arrangement(name: "app-\(shape)", size: shape.screen, insets: shape.safeArea,
                                   root: AnyView(RootView().environmentObject(app).environmentObject(flow))))
        }
        for size in [CGSize(width: 834, height: 1194), CGSize(width: 1194, height: 834)] {
            out.append(Arrangement(name: "ipad-\(Int(size.width))", size: size,
                                   root: AnyView(RootView().environmentObject(app).environmentObject(flow)
                                       .environment(\.horizontalSizeClass, .regular))))
        }
        // The radio screen with what opens over it.
        func screen(_ name: String, _ size: CGSize, _ main: MainScreen) {
            out.append(Arrangement(name: name, size: size, root: AnyView(VStack(spacing: 0) {
                main
                TabBar(selection: .constant(.panadapter), sideways: size.width > size.height, logbook: app.logbook)
            })))
        }
        let upright = CGSize(width: 402, height: 874), sideways = CGSize(width: 874, height: 402)
        screen("rx-panel", upright, MainScreen(app: app, main: app.main, rxPanelOpen: true))
        screen("tx-panel", upright, MainScreen(app: app, main: app.main, txPanelOpen: true))
        screen("rx-panel-sideways", sideways, MainScreen(app: app, main: app.main, rxPanelOpen: true))
        screen("tx-panel-sideways", sideways, MainScreen(app: app, main: app.main, txPanelOpen: true))
        return out
    }

    /// What the radio screen shows: the picture under its header, once two
    /// in a row are alike, and every named control with its place. The tab bar is
    /// left out, whose dot is the one thing a question draws, and of the
    /// header only the names count: its round trip and rates change by themselves.
    private struct Seen: Equatable {
        let picture: Data
        let controls: [String]
    }

    private func still(_ window: UIWindow) async throws -> Seen {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        await ShotWait.laidOut(window)
        func place(_ id: String) throws -> CGRect {
            window.convert(try #require(IPadShotTests.element(id, in: window), "\(id)").accessibilityFrame, from: nil)
        }
        let top = try place("connectionSummary").maxY.rounded(.up)
        let bar = try place(TabBar.accessibilityIdentifier)
        let area = CGRect(x: 0, y: top, width: window.bounds.width, height: bar.minY.rounded(.down) - top)
        try #require(area.height > window.bounds.height / 3, "the radio screen is what is compared")
        func picture() throws -> Data {
            let format = UIGraphicsImageRendererFormat()
            format.scale = 1
            let image = UIGraphicsImageRenderer(bounds: area, format: format).image { _ in
                window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
            }
            return try #require(image.pngData())
        }
        var last = try picture()
        for _ in 0..<50 {
            try await Task.sleep(for: .milliseconds(100))
            let next = try picture()
            if next == last {
                let controls = Self.elements(in: window).compactMap { element -> String? in
                    guard let id = SetupTypedEntryTests.identifier(element), !id.isEmpty, !id.hasPrefix("tab.") else {
                        return nil
                    }
                    let frame = window.convert(element.accessibilityFrame, from: nil)
                    return frame.minY < top ? id : "\(id) \(Int(frame.minX)) \(Int(frame.minY)) \(Int(frame.width)) \(Int(frame.height))"
                }
                return Seen(picture: next, controls: Array(Set(controls)).sorted())
            }
            last = next
        }
        Issue.record("The screen never stood still")
        write(window, "moving")
        return Seen(picture: last, controls: [])
    }

    // MARK: Helpers

    /// What QRZ would know of an invented station.
    private static let record = [
        "call": "W1QRA", "name": "Alma Invented", "street": "1 Sample Street", "city": "Sampletown", "state": "MA", "zip": "00000",
        "county": "Sample", "country": "United States", "grid": "FN42AM", "class": "Extra", "email": "alma@example.invalid",
        "web": "https://example.invalid", "qslVia": "Direct or LoTW", "lotw": "yes", "eqsl": "no", "mailQsl": "yes",
        "photoUrl": "https://example.invalid/w1qra.jpg",
    ]

    private static func photo() -> Data {
        UIGraphicsImageRenderer(size: CGSize(width: 200, height: 160)).jpegData(withCompressionQuality: 0.8) { context in
            UIColor.systemTeal.setFill()
            context.fill(CGRect(x: 0, y: 0, width: 200, height: 160))
            UIColor.systemIndigo.setFill()
            context.cgContext.fillEllipse(in: CGRect(x: 60, y: 30, width: 80, height: 80))
        }
    }

    private static func flow(_ app: AppModel, _ station: FakeStation) -> ConnectionFlow {
        ConnectionFlow(app: app, dependencies: ConnectionFlow.Dependencies(
            keyStore: KeychainKeyStore(item: InMemorySecretItem()),
            stations: PairedStationStore(item: InMemorySecretItem()), kind: .phone,
            transportFactory: station.transportFactory, clock: TestLinkClock(),
            microphone: ConnectionFlowTests.FakeMicrophone(), network: ConnectionFlowTests.FakeNetwork(),
            appMajors: [1], now: Date.init, browser: nil))
    }

    private func window(_ size: CGSize, insets: UIEdgeInsets = .zero, @ViewBuilder _ content: () -> some View) throws -> UIWindow {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        let host = ShotHosting.host(content().preferredColorScheme(.dark))
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        let own = window.safeAreaInsets
        if insets != .zero {
            host.additionalSafeAreaInsets = UIEdgeInsets(top: insets.top - own.top, left: insets.left - own.left,
                                                         bottom: insets.bottom - own.bottom, right: insets.right - own.right)
        }
        return window
    }

    private static func close(_ window: UIWindow) {
        window.isHidden = true
        window.rootViewController = nil
    }

    /// One page over the tab bar, at this simulator's size or taller.
    /// Everything on it lies inside the screen's width and says nothing a
    /// program would.
    private func shoot(_ name: String, _ shack: LogbookShack, height: CGFloat? = nil, type: DynamicTypeSize = .large,
                       bottomToo: Bool = false, @ViewBuilder content: () -> some View) async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        var size = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first).screen.bounds.size
        size.height = height ?? size.height
        let window = try window(size) {
            VStack(spacing: 0) {
                content()
                TabBar(selection: .constant(.tools), sideways: false, logbook: shack.logbook)
            }
            .background(ChromeColours.page)
            .dynamicTypeSize(type)
        }
        defer { Self.close(window) }
        await ShotWait.laidOut(window)
        // The list and a station are read from the log after the page shows.
        await shack.logbook.refresh()
        try await Task.sleep(for: .milliseconds(500))
        await ShotWait.laidOut(window)
        check(window, name, width: size.width)
        write(window, name)
        if bottomToo, let scroll = Self.scrollViews(in: window).max(by: { $0.contentSize.height < $1.contentSize.height }) {
            for part in 1...4 {
                let end = scroll.contentSize.height + scroll.adjustedContentInset.bottom - scroll.bounds.height
                let next = min(end, scroll.contentOffset.y + scroll.bounds.height * 0.9)
                guard next > scroll.contentOffset.y + 1 else {
                    break
                }
                scroll.setContentOffset(CGPoint(x: 0, y: next), animated: false)
                await ShotWait.laidOut(window)
                check(window, name, width: size.width)
                write(window, "\(name)-\(part + 1)")
            }
        }
    }

    private func check(_ window: UIWindow, _ name: String, width: CGFloat) {
        var unnamed = 0
        for element in Self.elements(in: window) {
            let said = [element.accessibilityLabel, element.accessibilityValue, element.accessibilityHint].compactMap { $0 }
            for word in ["nil", "Optional", "null", "undefined", "NaN"] {
                #expect(!said.contains { $0.split { !$0.isLetter && $0 != "(" }.contains(Substring(word)) || $0.contains(word + "(") },
                        "\(name): \(said)")
            }
            guard let id = SetupTypedEntryTests.identifier(element), id.hasPrefix("logbook."), !id.hasPrefix("logbook.band.") else {
                continue
            }
            if element.accessibilityLabel?.isEmpty != false {
                unnamed += 1
                Issue.record("\(name): \(id) has no name to speak")
            }
            let frame = element.accessibilityFrame
            #expect(frame.minX >= 0 && frame.maxX <= width + 0.5, "\(name): \(id) runs from \(frame.minX) to \(frame.maxX)")
        }
        #expect(unnamed == 0)
    }

    private static func elements(in root: NSObject) -> [NSObject] {
        var queue: [NSObject] = [root], next = 0
        while next < queue.count, next < 50_000 {
            let node = queue[next]
            next += 1
            if let elements = node.accessibilityElements as? [NSObject] {
                queue += elements
            } else {
                let count = node.accessibilityElementCount()
                if count != NSNotFound, count > 0 {
                    queue += (0..<count).compactMap { node.accessibilityElement(at: $0) as? NSObject }
                }
            }
            if let view = node as? UIView {
                queue += view.subviews
            }
        }
        return queue
    }

    private static func scrollViews(in view: UIView) -> [UIScrollView] {
        ((view as? UIScrollView).map { [$0] } ?? []) + view.subviews.flatMap(scrollViews(in:))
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

/// Counts what any view controller presents while a test watches.
@MainActor
enum PresentationCount {
    private(set) static var presented = 0

    static func start() {
        presented = 0
        exchange()
    }

    static func stop() { exchange() }

    fileprivate static func add() { presented += 1 }

    private static func exchange() {
        guard let own = class_getInstanceMethod(UIViewController.self, #selector(UIViewController.present(_:animated:completion:))),
              let counted = class_getInstanceMethod(UIViewController.self, #selector(UIViewController.countedPresent(_:animated:completion:)))
        else {
            return
        }
        method_exchangeImplementations(own, counted)
    }
}

extension UIViewController {
    @objc fileprivate func countedPresent(_ controller: UIViewController, animated: Bool, completion: (() -> Void)?) {
        PresentationCount.add()
        // The two are exchanged, so this is the real one.
        countedPresent(controller, animated: animated, completion: completion)
    }
}
