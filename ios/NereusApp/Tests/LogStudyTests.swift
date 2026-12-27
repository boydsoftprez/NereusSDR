// NereusSDR for iOS: the Logbook's Activate, Awards and Map pages against a fake Core: activations, spots, nearby places and answers to Wavelog's questions
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusKitTesting
import NereusLink
import NereusMirror
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Station logbook plan Task 33 (design sections 7, 8 and 9.1, acceptance
/// row 12). Every contact, park and summit is invented. The Core, its DX
/// cluster and the phone's place are stand-ins, and nothing opens a page.
@Suite("Logbook study pages", .serialized, .timeLimit(.minutes(5)))
@MainActor
struct LogStudyTests {
    /// What a park or a summit is near: the stand-in's place, and one far away.
    static let parks = [("US-9004", "Invented Forest", 41.60, -72.70), ("US-9005", "Sample Beach", 41.40, -72.60),
                        ("US-9006", "Far Desert", 36.0, -115.0), ("US-9007", "Made Up Lake", 41.72, -72.74)]
    static let summits = [("W1/QR-001", "Pretend Hill", 41.80, -72.90), ("W6/QR-002", "Nowhere Peak", 37.0, -119.0)]

    /// A callsign, a list of parks and a place for the app of the shack.
    static func shack(call: String = "W1QRA", places: Bool = true) async throws
        -> (LogbookShack, LogbookSettingsTests.FakeLocator) {
        let shack = try await LogbookShack(), locator = LogbookSettingsTests.FakeLocator(permission: .allowed)
        shack.app.phonePlace = PhonePlace(locator: { locator })
        if places {
            shack.station.coreLog.setPlaces("sota", summits)
            shack.station.coreLog.setPlaces("pota", parks, page: 3)
        }
        await shack.connect()
        await setting(shack, "User/Callsign", call)
        await setting(shack, "User/GridSquare", "EM85aa")
        #expect(await shack.settle { shack.app.freedv.callsign == call && shack.logbook.stationGrid() == "EM85aa" })
        return (shack, locator)
    }

    private static func setting(_ shack: LogbookShack, _ key: String, _ value: String) async {
        await shack.station.deliver(.settingsValue(LinkMessage.SettingsValue(
            key: key, origin: "", properties: [.init(name: key, value: .utf8(value))])))
    }

    /// No request says where the stand-in's phone is, as a place or as a grid.
    static func expectNoPlace(_ core: FakeCoreLog) {
        for text in core.requestTexts {
            for secret in ["41.71", "72.72", "FN31PR", "FN31", "\"lat", "\"lon", "\"grid"] {
                #expect(!text.uppercased().contains(secret.uppercased()), "\(secret) in \(text.prefix(300))")
            }
        }
    }

    // MARK: Awards and the map

    @Test("awards and the map are worked out from this phone's copy, and stay with no signal")
    func study() async throws {
        let (shack, _) = try await Self.shack(places: false)
        let study = shack.app.logStudy
        #expect(!LogMapOutlines.land.isEmpty && !LogMapOutlines.states.isEmpty, "the outlines are in the app")
        #expect(LogMapOutlines.land.boundingRect.width <= 360)
        func contact(_ call: String, _ more: [String: String]) -> [String: String] {
            ["CALL": call, "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW"].merging(more) { $1 }
        }
        try shack.log([contact("W1QRA", ["STATE": "MA", "GRIDSQUARE": "FN42", "LOTW_QSL_RCVD": "Y"]),
                       contact("DL3QRF", ["EQSL_QSL_RCVD": "Y"]), contact("K4QSH/MM", ["STATE": "VA", "COUNTRY": "United States"])])
        await shack.tell()
        await study.read()
        #expect(study.awards[.dxcc]?.total == LogAwards.Count(worked: 2, confirmed: 1))
        #expect(study.awards[.states]?.rows.map(\.key) == ["MA"])
        shack.logbook.state = LogAwards.entries(.states).first { $0.key == "MA" }
        await shack.logbook.refresh()
        #expect(shack.logbook.rows.map(\.call) == ["W1QRA"], "a state's contacts open from its tile")
        shack.logbook.state = nil
        #expect(study.awards[.wpx]?.total == LogAwards.Count(worked: 3, confirmed: 2))
        #expect(study.places.contacts == 3 && study.places.atCountry == 1 && study.places.nowhere == 1)
        #expect(LogMapPage.notes(study.places) == ["1 contact has no grid square. It is drawn hollow, at its country.",
                                                   "1 contact has no place to show."])
        #expect(AwardsPage.words(.dxcc, LogAwards.Count(worked: 2, confirmed: 1)) == "2 worked \u{00B7} 99 more to confirm")
        #expect(study.home == LogMapGeometry.square("EM85aa")?.middle)
        await shack.app.disconnect()
        shack.logbook.noSignal = true
        try await shack.logbook.save(ChangeSet(title: "Logged JA1QRX", ContactChange(uid: UUID(), action: .add, fields:
            contact("JA1QRX", ["GRIDSQUARE": "PM95"]))))
        await study.read()
        #expect(study.awards[.dxcc]?.total.worked == 3 && study.places.contacts == 4)
    }

    @Test("a tap finds the dot under it at any zoom, and the map stays over the world")
    func mapView() throws {
        let size = CGSize(width: 390, height: 500)
        func place(_ grid: String) throws -> LogMapGeometry.Place {
            let point = try #require(LogMapGeometry.square(grid)).middle
            return try #require(LogMapGeometry.places(of: [LogContact(
                uid: UUID(), revision: 1, deletedAt: nil, record: AdifRecord(fields: ["CALL": "W1QRA", "GRIDSQUARE": grid]),
                place: LogPlace(), isConfirmed: false, needsYou: false, isWaiting: false)]).all.first { $0.point == point })
        }
        let places = [try place("FN31"), try place("JN58"), try place("RE78")]
        for zoom in [1.0, 4, 60] {
            for one in places {
                let view = LogMapView(zoom: zoom).over(one.point, size), at = view.point(one.point, size)
                #expect(CGRect(origin: .zero, size: size).contains(at), "\(zoom)")
                #expect(view.hit(CGPoint(x: at.x + 5, y: at.y - 5), places, size) == one)
                #expect(view.hit(CGPoint(x: at.x + 200, y: at.y + 200), [one], size) == nil)
            }
        }
        let far = LogMapView().moved(CGSize(width: 1e6, height: -1e6), in: size)
        #expect(far.point(LogMapGeometry.Point(latitude: 0, longitude: -180), size).x <= 0.001)
        #expect(LogMapView().zoomed(1e-3, in: size).zoom == 1 && LogMapView().zoomed(1e6, in: size).zoom == LogMapView.mostZoom)
    }

    // MARK: Activations

    private static func entry(_ shack: LogbookShack, _ activations: ActivationModel, _ now: @escaping () -> Date) -> EntryModel {
        EntryModel(logbook: shack.logbook, settings: shack.app.phoneSettings, place: shack.app.phonePlace,
                   nearby: shack.app.nearbyPlaces, activations: activations, rest: .zero, now: now) {
            EntryModel.Radio(hertz: 14_250_000, mode: "USB")
        }
    }

    @Test("a park from Start to the file, with no signal, through a restart of the app")
    func park() async throws {
        let (shack, _) = try await Self.shack(places: false)
        var now = try #require(LogTime.date("2026-12-20T13:05:00Z"))
        func activations() -> ActivationModel {
            ActivationModel(logbook: shack.logbook, now: { now }) { shack.app.freedv.callsign }
        }
        var model = activations()
        model.typed = "the park"
        await model.start()
        #expect(model.running.isEmpty && model.problem == "Enter a park such as US-0001. Put a comma between two parks.")
        model.typed = "us-9004"
        #expect(model.canStart)
        model.grid = "over there"
        await model.start()
        #expect(model.running.isEmpty && model.problem == "Enter a grid square such as EM85 or EM85aa, or leave it empty.")
        model.grid = "fn31PR"
        await model.start()
        #expect(model.running.map(\.reference) == ["US-9004"] && model.problem == nil)
        #expect(model.running.first?.grid == "FN31pr" && model.fields["MY_GRIDSQUARE"] == "FN31pr" && model.grid.isEmpty)
        await shack.app.disconnect()
        shack.logbook.noSignal = true

        // The app starts again: the activation goes on, and the callsign is still known.
        model = activations()
        #expect(model.fields["MY_POTA_REF"] == "US-9004" && model.fields["STATION_CALLSIGN"] == "W1QRA")
        let entry = Self.entry(shack, model) { now }
        for number in 0..<10 {
            now += 60
            entry.call = "K\(number)QSH"
            entry.reference = number == 0 ? "US-9010" : ""
            #expect(await entry.log(), "\(entry.problem ?? "")")
        }
        now += 60
        entry.call = "K1QSH"
        #expect(await entry.log())
        await model.read()
        let shown = try #require(model.shown[.pota])
        #expect(shown.progress.on(now) == .init(date: "2026-12-20", counted: 10, duplicates: 1))
        #expect(shown.contacts.count == 11 && shown.contacts.first?.call == "K1QSH")
        #expect(ActivationModel.words(shown.progress, shown.activation, now: now)
            == ["The park is activated for today.", "1 duplicate does not count.", "Park to park: 1."])

        #expect(model.shared == nil)
        await model.finish(.pota)
        #expect(model.running.isEmpty && model.fields.isEmpty)
        let shared = try #require(model.shared)
        #expect(shared.urls.map(\.lastPathComponent) == ["W1QRA@US-9004-20261220.adi"] && shared.note == nil)
        let file = try #require(shared.urls.first), text = try String(contentsOf: file, encoding: .utf8)
        model.removeShared()
        #expect(!FileManager.default.fileExists(atPath: file.path), "the share sheet closed: nothing of it stays")
        #expect(text.components(separatedBy: "<EOR>").count == 12)
        #expect(text.contains("<CALL:5>K0QSH <QSO_DATE:8>20261220 <TIME_ON:6>130600 <BAND:3>20m <MODE:3>SSB <SUBMODE:3>USB "
            + "<MY_SIG:4>POTA <MY_SIG_INFO:7>US-9004 <SIG:4>POTA <SIG_INFO:7>US-9010 <EOR>"))
        // A contact logged after it is not from the park.
        entry.call = "W6QUV"
        #expect(try entry.fields()["MY_POTA_REF"] == nil)
    }

    @Test("where no grid was given for an activation, its contacts have none, and never Home's")
    func noGridThere() async throws {
        let (shack, _) = try await Self.shack(places: false)
        let model = ActivationModel(logbook: shack.logbook) { "W1QRA" }, entry = Self.entry(shack, model) { Date() }
        entry.call = "K4QSH"
        #expect(try entry.fields()["MY_GRIDSQUARE"] == "EM85aa" && entry.fromText == "From Home \u{00B7} EM85aa")
        model.typed = "US-9004"
        await model.start()
        #expect(try entry.fields()["MY_GRIDSQUARE"] == nil && entry.fromText == "From US-9004 \u{00B7} no grid")
        #expect(try entry.fields()["MY_POTA_REF"] == "US-9004" && entry.fields()["STATION_CALLSIGN"] == "W1QRA")
        await model.finish(.pota)
        #expect(try entry.fields()["MY_GRIDSQUARE"] == "EM85aa" && entry.fields()["STATION_CALLSIGN"] == "W1QRA")
        // Filled from where the phone is only once the operator lets contacts be logged from there.
        let app = shack.app, own = app.logStudy.activations
        await app.phonePlace.find()
        #expect(app.phonePlace.grid == "FN31pr" && own.grid.isEmpty)
        app.phoneSettings.logFromHere = true
        #expect(own.grid == "FN31pr")
        own.grid = ""
        #expect(own.grid.isEmpty, "what was cleared stays empty")
        await app.disconnect()
    }

    @Test("a station is spotted where it is heard, Spot myself where the radio transmits, and a contact's own receive frequency counts")
    func spotWhereHeard() async throws {
        let screen = try await LogRadioScreen(additions: [.remoteTx, .txStageReadings, .notchAtSlice, .logbook])
        let app = screen.model, study = app.logStudy
        await app.logbook.use(core: "invented core")
        // A listens to a station, B transmits 5 kHz up with XIT.
        await screen.station.deliver(.delta(LinkMessage.Delta(key: "slice:0", properties: [
            .init(ordinal: 12, name: "txSlice", value: .bool(false)), .init(ordinal: 1, name: "frequency", value: .f64(7_195_000)),
        ])))
        await screen.station.deliver(.delta(LinkMessage.Delta(key: "slice:1", properties: [
            .init(ordinal: 12, name: "txSlice", value: .bool(true)), .init(ordinal: 1, name: "frequency", value: .f64(7_200_000)),
            .init(ordinal: 56, name: "xitEnabled", value: .bool(true)), .init(ordinal: 57, name: "xitHz", value: .i64(500)),
        ])))
        #expect(await ShotWait.until { app.logEntry.radio()?.hertz == 7_200_500 && app.logEntry.radio()?.heard == 7_195_000 },
                "\(String(describing: app.logEntry.radio()))")
        app.logEntry.call = "K7QRC"
        #expect(study.spot("K7QRC", nil).draft.hertz == 7_195_000 && study.spot(app.logEntry).draft.hertz == 7_195_000)
        let activation = LogActivation(program: .pota, reference: "US-9004", start: Date())
        #expect(study.spotMyself(activation, nil).draft.hertz == 7_200_500)
        #expect(try app.logEntry.fields()["FREQ"] == "7.2005" && app.logEntry.fields()["FREQ_RX"] == "7.195")
        let contact = LogContact(uid: UUID(), revision: 1, deletedAt: nil,
                                 record: AdifRecord(fields: ["CALL": "K7QRC", "FREQ": "7.2005", "FREQ_RX": "7.195", "MODE": "SSB"]),
                                 place: LogPlace(), isConfirmed: false, needsYou: false, isWaiting: false)
        #expect(study.spot("K7QRC", contact).draft.hertz == 7_195_000)
        await screen.close()
    }

    @Test("an activation reads the log up to the end of the UTC day it ended on")
    func activationDays() throws {
        let start = try #require(LogTime.date("2026-12-20T13:05:00Z")), end = try #require(LogTime.date("2026-12-21T00:10:00Z"))
        var activation = LogActivation(program: .pota, reference: "US-9004", start: start)
        #expect(ActivationModel.filter(for: activation).to == nil, "it still runs")
        activation.end = end
        let filter = ActivationModel.filter(for: activation)
        #expect(filter.from == LogTime.date("2026-12-20T00:00:00Z") && filter.to == LogTime.date("2026-12-21T23:59:59Z"))
    }

    @Test("a summit and a park run at once; a new UTC day starts a new count, and finishing with nothing logged says so")
    func summit() async throws {
        let (shack, _) = try await Self.shack(places: false)
        var now = try #require(LogTime.date("2026-12-20T23:30:00Z"))
        let model = ActivationModel(logbook: shack.logbook, now: { now }) { "W1QRA" }
        model.program = .sota
        model.typed = "w1/qr-001"
        await model.start()
        model.program = .pota
        model.typed = "US-9004,US-9005"
        await model.start()
        #expect(model.running.map(\.reference) == ["US-9004,US-9005", "W1/QR-001"])
        let entry = Self.entry(shack, model) { now }
        #expect(entry.activating == ["US-9004", "US-9005", "W1/QR-001"])
        entry.call = "K4QSH"
        let fields = try entry.fields()
        #expect(fields["MY_POTA_REF"] == "US-9004,US-9005" && fields["MY_SOTA_REF"] == "W1/QR-001")
        #expect(await entry.log())
        await model.read()
        let words = ActivationModel.words(try #require(model.shown[.sota]).progress, try #require(model.latest(.sota)), now: now)
        #expect(words == ["3 more callsigns today, by 00:00 UTC, earn the points.",
                          "The UTC day ends in 30 minutes. Contacts after 00:00 UTC start a new count."])
        now += 3600
        #expect(ActivationModel.words(try #require(model.shown[.sota]).progress, try #require(model.latest(.sota)), now: now)
            == ["4 more callsigns today, by 00:00 UTC, earn the points.", "A new UTC day has begun, and a new count with it.",
                "2026-12-20: 1, not complete."])
        await model.finish(.sota)
        #expect(model.shared?.urls.map(\.lastPathComponent) == ["W1QRA-SOTA-W1-QR-001-20261220.csv"])
        await model.finish(.pota)
        #expect(model.shared?.urls.count == 2 && model.shared?.note == "Each park gets a file of its own.")
        model.shared = nil
        model.typed = "US-9007"
        await model.start()
        await model.finish(.pota)
        // The page says it once, under the button to share again.
        #expect(model.shared == nil && model.problem == nil && model.shown[.pota]?.contacts.isEmpty == true)
        await shack.app.disconnect()
    }

    // MARK: Spot myself

    @Test("a spot goes out only on Send, once, and says what became of it; the park's page gets the details copied")
    func spot() async throws {
        let (shack, _) = try await Self.shack(places: false)
        let core = shack.station.coreLog, activation = LogActivation(program: .pota, reference: "US-9004", start: Date())
        var draft = SpotDraft(call: "W1QRA", hertz: 14_250_000, mode: "SSB", program: .pota, reference: "US-9004")
        #expect(draft.line == "DX 14250.0 W1QRA SSB US-9004" && draft.problem == nil)
        #expect(shack.app.logStudy.spotMyself(activation, nil).draft.call == "W1QRA")
        for (edit, problem) in [
            ({ $0.call = "" }, "Enter a callsign."), ({ $0.call = "ALMA" }, "Check the callsign."),
            ({ $0.megahertz = " " }, "Enter the frequency in MHz, such as 14.250."),
            ({ $0.megahertz = "13.5" }, "This frequency is outside the amateur bands."),
            ({ $0.comment = "a;b" }, "The comment cannot have a semicolon. The cluster would read a command after it."),
            ({ $0.comment = "caf\u{00E9}" }, "The cluster only takes plain English letters, numbers and signs in a comment."),
            ({ $0.comment = String(repeating: "a", count: 31) }, "The comment is too long. The cluster takes 30 characters."),
        ] as [((inout SpotDraft) -> Void, String)] {
            var wrong = draft
            edit(&wrong)
            #expect(wrong.problem == problem)
        }
        var cluster: String? = "The DX cluster is not connected."
        let model = SpotModel(draft, logbook: shack.logbook) { cluster }
        #expect(model.reason == "The DX cluster is not connected.")
        await model.send()
        cluster = nil
        #expect(core.spots.isEmpty && !core.requests.contains("spot"), "nothing goes by itself")
        await model.send()
        #expect(core.spots == ["DX 14250.0 W1QRA SSB US-9004"] && model.words == "Spot of W1QRA sent to the DX cluster.")
        #expect(model.reason == SpotModel.sentReason)
        await model.send()
        #expect(core.spots.count == 1)
        core.refuseSpots("The DX cluster is not connected.")
        model.draft.comment = "QRV"
        await model.send()
        #expect(model.wentWrong && model.words == "The DX cluster is not connected." && model.reason == nil)

        var copied: [String] = [], opened: [URL] = []
        model.copy({ copied.append($0) }, { opened.append($0) })
        #expect(copied == ["Callsign: W1QRA\nPark: US-9004\nFrequency: 14250.0 kHz\nMode: SSB\nComment: QRV"])
        #expect(opened.map(\.absoluteString) == ["https://pota.app/#/"] && model.copied == "Copied. Paste it on the POTA page.")
        draft = SpotDraft(call: "W1QRA", hertz: 14_250_000, mode: "CW", program: .sota, reference: "W1/QR-001")
        #expect(draft.details == "Callsign: W1QRA\nSummit: W1/QR-001\nFrequency: 14.2500 MHz\nMode: CW\nComment: CW W1/QR-001")
        #expect(draft.page.title == "SOTAwatch")
        await shack.app.disconnect()
        #expect(model.reason == "Core offline" && model.pageReason == nil)
        shack.logbook.noSignal = true
        #expect(model.reason == "No signal" && model.pageReason == "No signal")
        #expect(core.requests.filter { $0 == "spot" }.count == 2)
    }

    @Test("a station is spotted on its contact's frequency or as it is typed, the form stays as it was, and nothing goes by itself")
    func spotStation() async throws {
        let (shack, _) = try await Self.shack(places: false)
        let core = shack.station.coreLog, study = shack.app.logStudy, entry = shack.app.logEntry
        #expect(study.spotReason == nil)
        let uid = try shack.log([["CALL": "K4QSH", "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "FREQ": "14.285",
                                  "MODE": "SSB", "SUBMODE": "USB", "POTA_REF": "US-9010"]])[0]
        await shack.tell()
        let contact = try #require(try await shack.logbook.client.copy?.contact(uid))
        let model = study.spot("K4QSH", contact)
        #expect(model.draft.line == "DX 14285.0 K4QSH SSB US-9010" && model.title == "Spot K4QSH" && model.reason == nil)
        entry.choose(other: true)
        entry.otherMegahertz = "7.030"
        entry.otherMode = "CW"
        entry.call = "k7qrc"
        entry.note = "Porch"
        #expect(study.spot(entry).draft.line == "DX 7030.0 K7QRC CW")
        #expect(entry.call == "k7qrc" && entry.note == "Porch")
        #expect(core.spots.isEmpty && !core.requests.contains("spot"), "nothing goes by itself")
        await model.send()
        #expect(core.spots == ["DX 14285.0 K4QSH SSB US-9010"])
        entry.clear()
        #expect(study.spot(entry).reason == "Enter a callsign.")
        await shack.app.disconnect()
        #expect(study.spotReason == "Core offline" && model.reason == "Core offline")
    }

    // MARK: Nearby

    @Test("nearby parks and summits come only with the setting on, are worked out here, and no request says where the phone is")
    func nearby() async throws {
        let (shack, locator) = try await Self.shack()
        let core = shack.station.coreLog, app = shack.app, nearby = app.nearbyPlaces, settings = app.logbookSettings
        await app.logStudy.look()
        await app.logEntry.opened()
        #expect(nearby.near.isEmpty && core.serviceRequests.isEmpty && locator.located == 0, "off, nothing is asked or read")
        #expect(nearby.reason(.pota) == NearbyPlaces.offText)
        await settings.read()
        #expect(settings.nearbyReason == nil)
        await settings.setNearby(true)
        #expect(await shack.settle { nearby.near[.sota]?.isEmpty == false && !nearby.isFetching })
        #expect(nearby.near[.pota]?.map(\.reference) == ["US-9007", "US-9004", "US-9005"], "nearest first, and none far away")
        #expect(nearby.near[.sota]?.map(\.reference) == ["W1/QR-001"])
        #expect(nearby.near[.pota]?.first?.distanceText == "about 2 miles" && nearby.reason(.pota) == nil)
        // The whole country's lists, page by page, by the country of the callsign.
        #expect(core.serviceRequests == ["pota places after country", "pota places after country", "sota places after country"])
        await app.logEntry.opened()
        #expect(core.serviceRequests.count == 3, "the lists are kept")

        // One press fills in their park, and only that is saved.
        app.logEntry.choose(other: true)
        app.logEntry.chooseBand("2m")
        app.logEntry.call = "K4QSH"
        app.logEntry.reference = "US-9007"
        #expect(await app.logEntry.log(), "\(app.logEntry.problem ?? "")")
        #expect(await shack.settle { shack.logbook.client.waiting == 0 })
        Self.expectNoPlace(core)

        // With no signal, and after the app starts again, they are still there.
        await app.disconnect()
        let again = NearbyPlaces(logbook: shack.logbook, settings: app.phoneSettings, place: app.phonePlace) { "" }
        await again.refresh()
        #expect(again.near[.pota]?.count == 3)
        await settings.setNearby(false)
        #expect(nearby.near.isEmpty && app.phonePlace.grid == nil)
    }

    @Test("a list the Core does not have yet is said, and asked for again")
    func nearbyLater() async throws {
        let (shack, _) = try await Self.shack(places: false)
        let nearby = shack.app.nearbyPlaces
        await shack.app.logbookSettings.setNearby(true)
        #expect(await shack.settle { !nearby.isFetching })
        #expect(nearby.reason(.pota) == "The list is being fetched.")
        shack.station.coreLog.setPlaces("pota", Self.parks)
        await shack.app.logStudy.look()
        #expect(nearby.reason(.pota) == nil && nearby.near[.pota]?.count == 3)
        await shack.app.disconnect()
    }

    // MARK: Wavelog's questions

    private func question(_ shack: LogbookShack, _ kind: LogQuestion.Kind, _ uids: [UUID], lines: [[String: String]] = [],
                          more: [String: Any] = [:]) async throws -> LogQuestion {
        shack.station.coreLog.ask(kind, about: uids, lines: lines, more: more)
        // Questions come with a change of the log.
        try shack.log([["CALL": "N5QTO", "QSO_DATE": "20250101", "TIME_ON": "120000", "BAND": "40m", "MODE": "CW"]])
        await shack.tell()
        return try #require(shack.logbook.openQuestions.first { $0.kind == kind })
    }

    @Test("changed here and in Wavelog is answered line by line, and only as it was shown")
    func merge() async throws {
        let (shack, _) = try await Self.shack(places: false)
        let core = shack.station.coreLog, logbook = shack.logbook
        let uid = try shack.log([["CALL": "W1QRA", "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW",
                                  "NAME": "Alma", "COMMENT": "Here"]])[0]
        let question = try await question(shack, .bothChanged, [uid], lines: [
            ["field": "COMMENT", "ours": "Here", "theirs": "There"], ["field": "NAME", "ours": "Alma", "theirs": "Alma B"]])
        #expect(question.lines.map { [$0.field, $0.ours, $0.theirs] } == [["COMMENT", "Here", "There"], ["NAME", "Alma", "Alma B"]])
        #expect(await logbook.answer(question, .merge, picks: ["NAME": .theirs]) == "Choose one of the two for every line.")
        #expect(core.contact(uid)?.fields["NAME"] == "Alma")
        #expect(await logbook.answer(question, .merge, picks: ["NAME": .theirs, "COMMENT": .ours]) == nil)
        #expect(await shack.settle { logbook.questions == 0 })
        #expect(core.contact(uid)?.fields["NAME"] == "Alma B" && core.contact(uid)?.fields["COMMENT"] == "Here")
        #expect(try #require(core.requestTexts.last { $0.contains("\"merge\"") }).contains("\"state\":\"shown-1\""))
        await shack.app.disconnect()
    }

    @Test("gone from Wavelog is put back or deleted here, one contact or many")
    func gone() async throws {
        let (shack, _) = try await Self.shack(places: false)
        let core = shack.station.coreLog, logbook = shack.logbook
        let uids = try shack.log((1...3).map {
            ["CALL": "K\($0)QSH", "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW"]
        })
        let one = try await question(shack, .goneFromWavelog, [uids[0]])
        #expect(LogbookText.question(one).title == "K1QSH was deleted in Wavelog.")
        #expect(await logbook.answer(one, .putBack) == nil)
        #expect(core.contact(uids[0])?.deleted == false)
        #expect(await shack.settle { logbook.questions == 0 })
        let many = try await question(shack, .goneFromWavelog, Array(uids[1...]), more: [
            "count": 24, "checkFirst": true, "words": "24 contacts are gone from Wavelog at once.", "calls": ["K2QSH", "K3QSH"]])
        #expect(LogbookText.question(many).title == "24 contacts are gone from Wavelog." && many.count == 24)
        #expect(await logbook.answer(many, .deleteHere) == nil)
        #expect(uids[1...].allSatisfy { core.contact($0)?.deleted == true })
        #expect(await shack.settle { logbook.questions == 0 })
        await shack.app.disconnect()
    }

    @Test("a Wavelog that may have been filled again has its own words, and its answer deletes nothing")
    func refilled() async throws {
        let (shack, _) = try await Self.shack(places: false)
        let logbook = shack.logbook
        let uid = try shack.log([["CALL": "K1QSH", "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW"]])[0]
        let question = try await question(shack, .goneFromWavelog, [uid], more: [
            "count": 31, "checkFirst": true, "refilled": true, "words": "Wavelog has another callsign for 31 contacts at once.",
            "calls": ["K1QSH"]])
        #expect(question.isRefilled && LogbookText.question(question).title == "Wavelog may have been filled again.")
        #expect(await logbook.answer(question, .deleteHere)
            == "Nothing is deleted for this question. Keep the contacts, and look at both logs again.")
        #expect(await logbook.answer(question, .firstLook) == nil)
        #expect(shack.station.coreLog.contact(uid)?.deleted == false)
        #expect(await shack.settle { logbook.questions == 0 })
        await shack.app.disconnect()
    }

    @Test("many contacts corrected in Wavelog at once are taken from there or compared again, and an older Core has only the second")
    func corrected() async throws {
        let (shack, _) = try await Self.shack(places: false), logbook = shack.logbook
        let uids = try shack.log(["K1QSH", "K2QSH"].map {
            ["CALL": $0, "QSO_DATE": "20261220", "TIME_ON": "120000", "BAND": "20m", "MODE": "CW", "NAME": "Alma"]
        })
        for (uid, answer) in [(uids[0], QuestionAnswer.useWavelog), (uids[1], .firstLook)] {
            let question = try await question(shack, .goneFromWavelog, [uid], more: [
                "count": 31, "checkFirst": true, "refilled": true, "corrected": true, "calls": ["K1QSH"]])
            #expect(question.isCorrected && LogbookText.question(question).title == "31 contacts are different in Wavelog now.")
            #expect(await logbook.answer(question, answer) == nil)
            #expect(await shack.settle { logbook.questions == 0 })
            #expect(shack.station.coreLog.contact(uid)?.fields["NAME"] == (answer == .useWavelog ? "As Wavelog has it" : "Alma"))
        }
        let older = try await question(shack, .goneFromWavelog, [uids[0]], more: ["count": 31, "refilled": true])
        #expect(!older.isCorrected && LogbookText.question(older).title == "Wavelog may have been filled again.")
        #expect(await logbook.answer(older, .useWavelog) == "This question cannot be answered like that.")
        await shack.app.disconnect()
    }
}
