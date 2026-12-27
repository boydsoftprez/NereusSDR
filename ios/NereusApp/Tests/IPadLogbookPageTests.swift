// NereusSDR for iOS: the iPad's Logbook page: its list beside the station, sorting, several at once, one file to share, and the narrow window
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusKitTesting
import NereusLink
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// The Logbook in the Tools tab, title bar and tab bar included, as the app
/// draws it in a window of a size.
@MainActor
struct LogbookWindow {
    let window: UIWindow
    let shack: LogbookShack

    static func open(_ shack: LogbookShack, _ size: CGSize, edges: UIEdgeInsets = UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0),
                     route: [ToolsTab.Page] = [.logbook], router: ToolsRouter = ToolsRouter(), type: DynamicTypeSize = .large,
                     body: (LogbookWindow) async throws -> Void) async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: .zero, size: size)
        window.windowLevel = .alert + 1
        let wide: UserInterfaceSizeClass = min(size.width, size.height) >= 600 ? .regular : .compact
        let layout = IPadLayout.arrangement(horizontal: wide, size: size)
        let app = shack.app, flow = flow(app, shack.station)
        let host = ShotHosting.host(VStack(spacing: 0) {
            ToolsTab(app: app, flow: flow, spots: app.spots, router: router, route: route)
            TabBar(selection: .constant(.tools), sideways: size.width > size.height, iPad: layout.isIPad, logbook: shack.logbook)
        }
        .environment(\.iPadLayout, layout)
        .environment(\.horizontalSizeClass, wide)
        .background(ChromeColours.page)
        .dynamicTypeSize(type)
        .preferredColorScheme(.dark))
        host.view.frame = CGRect(origin: .zero, size: size)
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let own = window.safeAreaInsets
        host.additionalSafeAreaInsets = UIEdgeInsets(top: edges.top - own.top, left: edges.left - own.left,
                                                     bottom: edges.bottom - own.bottom, right: edges.right - own.right)
        await ShotWait.laidOut(window)
        let open = LogbookWindow(window: window, shack: shack)
        await open.settle()
        try await body(open)
    }

    private static func flow(_ app: AppModel, _ station: FakeStation) -> ConnectionFlow {
        ConnectionFlow(app: app, dependencies: ConnectionFlow.Dependencies(
            keyStore: KeychainKeyStore(item: InMemorySecretItem()),
            stations: PairedStationStore(item: InMemorySecretItem()), kind: .phone,
            transportFactory: station.transportFactory, clock: TestLinkClock(),
            microphone: ConnectionFlowTests.FakeMicrophone(), network: ConnectionFlowTests.FakeNetwork(),
            appMajors: [1], now: Date.init, browser: nil))
    }

    /// The log is read after the page shows, and the station after that.
    func settle() async {
        await shack.logbook.refresh()
        await shack.app.logStudy.read()
        await shack.app.logStudy.activations.read()
        try? await Task.sleep(for: .milliseconds(700))
        await ShotWait.laidOut(window)
    }

    func element(_ id: String) -> NSObject? { IPadShotTests.element(id, in: window) }

    func press(_ id: String) async throws {
        let found = try #require(element(id), "\(id) is not on the page")
        #expect(found.accessibilityActivate(), "\(id) cannot be pressed")
        await settle()
    }
}

@Suite("The iPad's Logbook page", .serialized, .timeLimit(.minutes(5)))
@MainActor
struct IPadLogbookPageTests {
    /// A log of 200 invented contacts on the Core and here.
    static func shack() async throws -> LogbookShack {
        let (shack, _) = try await LogStudyTests.shack()
        try shack.log(try LogbookShack.invented(), title: "Imported 200 contacts")
        await shack.tell()
        return shack
    }

    @Test("the columns that fit are shown, and a heading puts the list in its order and turns it round")
    func columns() {
        #expect(LogbookColumn.fitting(1000, scale: 1) == LogbookColumn.allCases.filter { $0 != .date })
        #expect(LogbookColumn.fitting(660, scale: 1) == [.time, .call, .band, .mode, .name, .country, .confirmed])
        #expect(LogbookColumn.fitting(730, scale: 1) == [.time, .call, .frequency, .band, .mode, .name, .country, .confirmed],
                "one report is not shown alone")
        #expect(LogbookColumn.fitting(451, scale: 1) == [.date, .call, .band, .mode, .name, .confirmed])
        #expect(LogbookColumn.fitting(420, scale: 1) == [.time, .call, .band, .mode, .confirmed])
        #expect(LogbookColumn.fitting(60, scale: 1) == [.call])
        #expect(LogbookColumn.fitting(660, scale: 2).count < 7)
        let first = LogSort()
        #expect(LogbookColumn.time.next(after: first) == LogSort(column: .time, descending: false))
        let call = LogbookColumn.call.next(after: first)
        #expect(call == LogSort(column: .call, descending: false))
        #expect(LogbookColumn.call.next(after: call) == LogSort(column: .call, descending: true))
        #expect(LogbookColumn.confirmed.next(after: first) == LogSort(column: .confirmed, descending: true))
        for (column, sort) in [(LogbookColumn.sent, LogSort.Column.sent), (.received, .received), (.name, .name)] {
            let once = column.next(after: first)
            #expect(once == LogSort(column: sort, descending: false) && column.next(after: once) == LogSort(column: sort, descending: true))
        }
    }

    @Test("the list sorts, leaves out what is confirmed, and the arrows go through it with the station beside it")
    func list() async throws {
        let shack = try await Self.shack(), logbook = shack.logbook, desk = shack.app.logStudy.desk
        await logbook.refresh()
        #expect(desk.page(of: logbook) == logbook.rows.first.map(LogbookDesk.page))
        let total = logbook.total
        logbook.sort = LogSort(column: .call, descending: false)
        await logbook.refresh()
        #expect(logbook.rows.map(\.call) == logbook.rows.map(\.call).sorted() && logbook.total == total)
        logbook.unconfirmed = true
        await logbook.refresh()
        #expect(logbook.total > 0 && logbook.total < total && !logbook.rows.contains(where: \.isConfirmed))
        let rows = logbook.rows
        #expect(desk.move(-1, in: logbook) == nil)
        #expect(desk.move(1, in: logbook) == rows[1].uid && desk.isMoving)
        #expect(desk.move(1, in: logbook) == rows[2].uid)
        #expect(desk.page(of: logbook) == LogbookDesk.page(rows[2]))
        desk.pick(LogbookDesk.page(rows[0]), of: logbook)
        #expect(!desk.isMoving && desk.contact(of: logbook) == rows[0].uid)

        // A callsign in the box is beside the list, also one never worked.
        logbook.search = "K9ZZZ"
        await logbook.refresh()
        #expect(logbook.rows.isEmpty && desk.page(of: logbook) == .logbookStation(call: "K9ZZZ", contact: nil))

        // A phone's window has no way to turn the order and the filter back.
        shack.app.logStudy.leaveSplit()
        logbook.search = ""
        await logbook.refresh()
        #expect(logbook.sort == LogSort() && !logbook.unconfirmed && logbook.total == total)
        await shack.app.disconnect()
    }

    @Test("several contacts are deleted as one change, which one Undo takes back, and a contact logged since stays")
    func several() async throws {
        let shack = try await Self.shack(), logbook = shack.logbook, desk = shack.app.logStudy.desk
        await logbook.refresh()
        let total = logbook.total
        #expect(total > logbook.rows.count, "more than one page")
        logbook.band = "20m"
        await logbook.refresh()
        let onBand = logbook.total
        #expect(onBand > 1 && onBand < total)
        desk.select()
        await desk.tickAll(of: logbook)
        #expect(desk.ticked.count == onBand)
        desk.tick(logbook.rows[0].uid)
        #expect(desk.ticked.count == onBand - 1)
        await desk.learnOfWavelog(from: logbook.client)
        #expect(desk.deletesInWavelog)
        #expect(LogbookDesk.deleteText(20, wavelog: true)
            == "They move to Deleted here, on the Core and on every device. Undo brings them back. They are deleted from Wavelog too.")
        #expect(LogbookDesk.deleteText(1, wavelog: false) == "It moves to Deleted here, on the Core and on every device. Undo brings it back.")
        await desk.delete(in: logbook)
        #expect(desk.problem == nil && !desk.isSelecting && desk.ticked.isEmpty)
        logbook.band = nil
        await logbook.refresh()
        #expect(logbook.total == total - onBand + 1)
        let done = try #require(logbook.done)
        #expect(done.text == "Deleted \(LogbookText.contacts(onBand - 1)).")
        #expect(await shack.settle { logbook.client.waiting == 0 })
        try shack.log([["CALL": "W1QRA", "QSO_DATE": "20261222", "TIME_ON": "010203", "BAND": "20m", "MODE": "CW"]])
        await shack.tell()
        await logbook.undo(done.group)
        await logbook.refresh()
        #expect(logbook.total == total + 1 && logbook.undoRefusal == nil && logbook.done == nil)
        await shack.app.disconnect()
    }

    @Test("the shared file has every chosen contact with all the log knows of it, oldest first")
    func share() async throws {
        let shack = try await Self.shack(), logbook = shack.logbook, desk = shack.app.logStudy.desk
        await logbook.refresh()
        desk.select()
        await desk.share(from: logbook)
        #expect(desk.shared == nil, "nothing chosen makes no file")
        let chosen = Array(logbook.rows.prefix(3))
        chosen.forEach { desk.tick($0.uid) }
        // What a search has left out since is still chosen.
        logbook.search = "nothing has this"
        await logbook.refresh()
        await desk.share(from: logbook, now: Date(timeIntervalSince1970: 1_797_811_200))
        let url = try #require(desk.shared?.url)
        defer { try? FileManager.default.removeItem(at: url) }
        #expect(url.lastPathComponent == "NereusSDR-logbook-2026-12-21.adi")
        let text = try String(contentsOf: url, encoding: .utf8)
        #expect(text.hasPrefix("NereusSDR logbook\n<ADIF_VER:5>3.1.4 <PROGRAMID:9>NereusSDR <EOH>\n"))
        let body = try #require(text.range(of: "<EOH>")).upperBound
        let records = text[body...].components(separatedBy: "<EOR>").map { AdifRecord(bytes: Data($0.utf8)) }.filter(\.isComplete)
        #expect(records.map(\.fields) == chosen.reversed().map(\.record.fields))
        await shack.app.disconnect()
    }

    @Test("what is listed for a state, a zone or a country is what the award counted, and the tile map has every state once")
    func awards() async throws {
        let shack = try await Self.shack(), study = shack.app.logStudy
        #expect(await shack.holds {
            await study.read()
            return study.places.contacts > 0
        })
        for award in LogAward.allCases {
            for row in study.awards[award]?.rows ?? [] {
                let listed = await study.contacts(for: award, row.key, most: 10_000)
                #expect(listed.count == row.contacts.worked, "\(award) \(row.key)")
                let times = listed.compactMap(\.madeAt)
                #expect(times == times.sorted(by: >) && Set(listed.map(\.uid)).count == listed.count)
            }
        }
        #expect(AwardsSplit.stateMap.joined().compactMap { $0 }.sorted() == LogAwards.entries(.states).map(\.key).sorted())
        #expect(AwardsSplit.stateMap.allSatisfy { $0.count == 11 })
        let all = study.places.contacts
        study.mapBand = "20m"
        #expect(study.places.contacts > 0 && study.places.contacts < all)
        #expect(study.places.all.allSatisfy { $0.contacts.allSatisfy { $0.band == "20m" } })
        study.mapBand = nil
        #expect(study.places.contacts == all)
        await shack.app.disconnect()
    }

    private static let isPad = UIDevice.current.userInterfaceIdiom == .pad

    @Test("a contact that arrives while the first one is edited leaves the edit and what was typed",
          .enabled("The iPad's page is drawn on an iPad simulator") { await MainActor.run { isPad } })
    func editStays() async throws {
        func field(_ view: UIView) -> UITextField? {
            (view as? UITextField) ?? view.subviews.lazy.compactMap(field).first
        }
        let shack = try await Self.shack(), logbook = shack.logbook
        try await LogbookWindow.open(shack, CGSize(width: 1180, height: 820)) { page in
            let first = try #require(logbook.rows.first)
            try await page.press("logbook.edit")
            #expect(await ShotWait.until { page.window.rootViewController?.presentedViewController?.isBeingPresented == false })
            let sheet = try #require(page.window.rootViewController?.presentedViewController)
            let call = try #require(field(sheet.view))
            #expect(call.text == first.call)
            call.becomeFirstResponder()
            call.insertText("/P")
            // Another device logs one: it is the first of the list now, and is beside it.
            try shack.log([["CALL": "W1QRA", "QSO_DATE": "20271222", "TIME_ON": "010203", "BAND": "20m", "MODE": "CW"]])
            await shack.tell()
            await page.settle()
            #expect(logbook.rows.first?.uid != first.uid)
            #expect(page.window.rootViewController?.presentedViewController === sheet && !sheet.isBeingDismissed)
            #expect(logbook.editing?.uid == first.uid)
            #expect(field(sheet.view)?.text == first.call + "/P")
            #expect(sheet.isModalInPresentation, "a pull down would lose what was typed")
            page.window.rootViewController?.dismiss(animated: false)
            #expect(await ShotWait.until { page.window.rootViewController?.presentedViewController == nil })
        }
        await shack.app.disconnect()
    }

    @Test("the page has the list and the station side by side; a dot of the map opens its contact beside the map",
          .enabled("The iPad's page is drawn on an iPad simulator") { await MainActor.run { isPad } })
    func page() async throws {
        let shack = try await Self.shack(), app = shack.app, logbook = shack.logbook, study = app.logStudy
        try await LogbookWindow.open(shack, CGSize(width: 1180, height: 820)) { page in
            #expect(page.element("logbook.sort.call") != nil && page.element("logbook.station.call") != nil)
            #expect(page.element("logbook.station.call")?.accessibilityLabel == logbook.rows.first?.call)
            try await page.press("logbook.sort.call")
            #expect(logbook.sort == LogSort(column: .call, descending: false))
            let first = try #require(logbook.rows.first)
            #expect(page.element("logbook.station.call")?.accessibilityLabel == first.call)

            // Log again opens the entry sheet with the callsign in it.
            try await page.press("logbook.logAgain")
            #expect(app.logEntry.call == first.call)
            #expect(await ShotWait.until { page.window.rootViewController?.presentedViewController != nil })
            page.window.rootViewController?.dismiss(animated: false)
            #expect(await ShotWait.until { page.window.rootViewController?.presentedViewController == nil })
            app.logEntry.clear()

            // Spot shows what would go out, and sends nothing.
            try await page.press("logbook.spot")
            #expect(await ShotWait.until { study.desk.spot != nil })
            let spot = try #require(study.desk.spot)
            #expect(spot.draft.station == first.call && spot.draft.hertz == LogText.hertz(of: first.record))
            #expect(await ShotWait.until { page.window.rootViewController?.presentedViewController != nil })
            #expect(shack.station.coreLog.spots.isEmpty && !shack.station.coreLog.requests.contains("spot"))
            page.window.rootViewController?.dismiss(animated: false)
            #expect(await ShotWait.until { page.window.rootViewController?.presentedViewController == nil })

            // While an activation runs, the form is open beside its count, with what is typed in it.
            study.segment = .activate
            await page.settle()
            #expect(page.element("activate.form") == nil && page.element("activate.count") == nil)
            app.logEntry.call = "K4QSH"
            study.activations.typed = "US-9007"
            await study.activations.start()
            await page.settle()
            let form = try #require(page.element("entry.call")).accessibilityFrame
            let count = try #require(page.element("activate.count")).accessibilityFrame
            #expect(form.maxX <= count.minX && page.element("activate.log") == nil && app.logEntry.call == "K4QSH")
            app.logEntry.choose(other: true)
            app.logEntry.chooseBand("20m")
            try await page.press("entry.log")
            #expect(await ShotWait.until { app.logEntry.message?.text.hasPrefix("Logged K4QSH on 20m") == true }, "\(app.logEntry.problem ?? "")")
            await page.settle()
            #expect(page.element("activate.count")?.accessibilityLabel == "1 of 10")
            await study.activations.finish(.pota)
            study.activations.shared = nil
            app.logEntry.choose(other: false)

            study.segment = .awards
            await page.settle()
            let state = try #require(study.awards[.states]?.rows.first)
            try await page.press("awards.states.\(state.key)")
            #expect(page.element("awards.entry")?.accessibilityLabel?.hasPrefix(state.name) == true)
            try await page.press("awards.entry.contacts")
            #expect(study.segment == .contacts && logbook.state?.key == state.key && logbook.total == state.contacts.worked)

            study.segment = .map
            await page.settle()
            #expect(page.element("logbook.station.call") == nil)
            try await page.press("logMap.next")
            let place = try #require(study.places.all.first { $0.point == study.desk.place })
            #expect(page.element("logbook.station.call")?.accessibilityLabel == place.contacts.first?.call)
            #expect(page.element("logMap") != nil, "the map stays beside it")
        }
        await app.disconnect()
    }

    @Test("a narrow shared window takes the phone's arrangement, with nothing hidden left on",
          .enabled("The iPad's page is drawn on an iPad simulator") { await MainActor.run { isPad } })
    func narrow() async throws {
        let shack = try await Self.shack(), logbook = shack.logbook
        logbook.sort = LogSort(column: .call, descending: false)
        logbook.unconfirmed = true
        shack.app.logStudy.desk.select()
        try await LogbookWindow.open(shack, CGSize(width: 375, height: 820)) { page in
            #expect(page.element("logbook.sort.call") == nil && page.element("logbook.station.call") == nil)
            #expect(page.element("logbook.search") != nil && page.element("logbook.logContact") != nil)
            #expect(logbook.sort == LogSort() && !logbook.unconfirmed && !shack.app.logStudy.desk.isSelecting)
        }
        await shack.app.disconnect()
    }
}
