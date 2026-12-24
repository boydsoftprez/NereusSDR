// NereusSDR for iOS: pictures of the contacts that are only on this device, an activation's own grid, and what Remove Core says of them
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import NereusKitTesting
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// The fixes after the station logbook's final review. With `NEREUS_MAIN_SHOTS` set, each picture is written there.
@Suite("Logbook offer pictures", .serialized, .timeLimit(.minutes(10)))
@MainActor
struct LogbookOfferShotTests {
    @Test("the offer on the Logbook page and in its settings, and the grid of an activation, each way up")
    func pictures() async throws {
        let shack = try await IPadLogbookPageTests.shack(), app = shack.app, logbook = shack.logbook, study = app.logStudy
        let core = shack.station.coreLog, backup = core.backup()
        try shack.log((1...9).map {
            ["CALL": "K\($0)QSH", "QSO_DATE": "20261222", "TIME_ON": "12000\($0)", "BAND": "20m", "MODE": "CW", "GRIDSQUARE": "EM85"]
        })
        await shack.tell()
        core.putBack(backup)
        try shack.log([["CALL": "W1QRA", "QSO_DATE": "20261222", "TIME_ON": "130000", "BAND": "20m", "MODE": "CW"]])
        await shack.station.deliverLogbook()
        #expect(await shack.settle { logbook.client.onlyHere.count == 9 && logbook.client.state == .ready })

        let size = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first?.screen.bounds.size ?? .zero
        let isPad = UIDevice.current.userInterfaceIdiom == .pad, device = isPad ? "ipad" : "phone"
        let up = CGSize(width: min(size.width, size.height), height: max(size.width, size.height))
        for (way, size) in [("up", up), ("side", CGSize(width: up.height, height: up.width))] {
            let edges = isPad ? UIEdgeInsets(top: 24, left: 0, bottom: 20, right: 0)
                : way == "side" ? UIEdgeInsets(top: 0, left: 47, bottom: 21, right: 47) : UIEdgeInsets(top: 47, left: 0, bottom: 34, right: 0)
            @MainActor func shoot(_ name: String, _ segment: LogbookPage.Segment, route: [ToolsTab.Page] = [.logbook],
                       type: DynamicTypeSize = .large, notice: Bool? = nil) async throws {
                study.segment = segment
                try await LogbookWindow.open(shack, size, edges: edges, route: route, type: type) { page in
                    await page.settle()
                    if let notice {
                        #expect((page.element("logbook.notice") != nil) == notice, "\(way) \(name)")
                    }
                    LogButtonShotTests.write(page.window, "\(device)-\(way)-\(name)")
                }
            }
            logbook.dismissDone()
            try await shoot("offer", .contacts, notice: false)
            try await shoot("offer-settings", .contacts, route: [.logbook, .logbookSettings])
            await logbook.leaveOnlyHere()
            try await shoot("offer-left-out", .contacts, notice: true)
            await logbook.undo(try #require(logbook.done).group)
            #expect(logbook.onlyHereTitle != nil)
            study.activations.program = .pota
            study.activations.typed = "US-9007"
            study.activations.grid = ""
            try await shoot("activate-start", .activate)
            study.activations.grid = "EM85aa"
            try await shoot("activate-start-grid", .activate)
            await study.activations.start()
            try await shoot("activate-running", .activate)
            await study.activations.finish(.pota)
            #expect(study.activations.problem == nil && study.activations.shared == nil)
            try await shoot("activate-finished-empty", .activate)
            study.desk.award = .states
            study.desk.entry = "TX"
            try await shoot("awards", .awards)
            study.desk.entry = nil
            try await shoot("map", .map)
        }
        await logbook.addOnlyHere()
        study.segment = .contacts
        try await LogbookWindow.open(shack, up) { page in
            #expect(page.element("logbook.onlyHere") == nil && page.element("logbook.done") != nil)
            LogButtonShotTests.write(page.window, "\(device)-up-offer-added")
        }
        await app.disconnect()
    }

    @Test("the Core has no log it can use: the Logbook page and its settings, each way up and at the largest text")
    func coreHasNoLog() async throws {
        let shack = try await IPadLogbookPageTests.shack(), logbook = shack.logbook
        shack.app.logStudy.segment = .contacts
        shack.station.coreLog.loseLog("The log file is missing or empty.")
        await shack.station.deliverLogbook()
        #expect(await shack.settle { logbook.coreProblemText != nil })
        let size = UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first?.screen.bounds.size ?? .zero
        let isPad = UIDevice.current.userInterfaceIdiom == .pad, device = isPad ? "ipad" : "phone"
        let up = CGSize(width: min(size.width, size.height), height: max(size.width, size.height))
        let side = CGSize(width: up.height, height: up.width)
        @MainActor func shoot(_ name: String, _ size: CGSize, _ route: [ToolsTab.Page], type: DynamicTypeSize = .large) async throws {
            try await LogbookWindow.open(shack, size, route: route, type: type) { page in
                await page.settle()
                #expect(page.element(route.count == 1 ? "logbook.coreProblem" : "logSettings.coreProblem") != nil, "\(name)")
                LogButtonShotTests.write(page.window, "\(device)-\(name)")
            }
        }
        try await shoot("up-no-core-log", up, [.logbook])
        for call in ["W1QRA", "W2QRA", "W3QRA"] {
            _ = try await logbook.save(ChangeSet(title: "Logged \(call)", ContactChange(uid: UUID(), action: .add, fields:
                ["CALL": call, "QSO_DATE": "20261222", "TIME_ON": "130000", "BAND": "20m", "MODE": "CW"])))
        }
        for (way, size) in [("up", up), ("side", side)] {
            try await shoot("\(way)-no-core-log-waiting", size, [.logbook])
            try await shoot("\(way)-no-core-log-settings", size, [.logbook, .logbookSettings])
        }
        try await shoot("up-no-core-log-largest", up, [.logbook], type: .accessibility5)
        await shack.app.disconnect()
    }

    @Test("Remove Core's question, with contacts that still wait")
    func remove() async throws {
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.windowLevel = .alert + 1
        window.rootViewController = ShotHosting.host(ChromeColours.page.ignoresSafeArea()
            .alert("Remove Core?", isPresented: .constant(true)) {
                Button("Remove Core", role: .destructive) {}
                Button("Cancel", role: .cancel) {}
            } message: {
                Text(ConnectionFlow.removeConfirmation(waiting: 3))
            }
            .preferredColorScheme(.dark))
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        #expect(await ShotWait.until { window.rootViewController?.presentedViewController?.isBeingPresented == false })
        LogButtonShotTests.write(window, UIDevice.current.userInterfaceIdiom == .pad ? "ipad-remove" : "phone-remove")
    }
}
