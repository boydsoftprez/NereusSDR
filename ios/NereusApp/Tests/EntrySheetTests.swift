// NereusSDR for iOS: the entry sheet: what a contact is saved with, what QRZ adds, another radio, and its pictures
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import Foundation
import NereusBand
import NereusKitTesting
import NereusMirror
import NereusModels
@testable import NereusSDR
import SwiftUI
import Testing
import UIKit

/// Station logbook plan Task 32 (design section 9.2). Every contact is
/// invented; the Core and QRZ are stand-ins.
@Suite("Entry sheet", .serialized, .timeLimit(.minutes(5)))
@MainActor
struct EntrySheetTests {
    final class Dial {
        var radio: EntryModel.Radio? = EntryModel.Radio(hertz: 14_250_000, mode: "USB")
    }

    /// 2026-12-20 22:33:05 UTC.
    private static let at = Date(timeIntervalSince1970: 1_797_805_985)

    private func entry(_ shack: LogbookShack, _ dial: Dial, place: PhonePlace? = nil) -> EntryModel {
        shack.logbook.stationGrid = { "EM85aa" }
        return EntryModel(logbook: shack.logbook, settings: shack.app.phoneSettings,
                          place: place ?? PhonePlace(locator: { LogbookSettingsTests.FakeLocator() }), rest: .zero,
                          now: { Self.at }, radio: { dial.radio })
    }

    @Test("frequency, band and mode come from the radio, and the report is the usual one for the mode")
    func fromTheRadio() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        entry.call = " w1qra "
        var fields = try entry.fields()
        #expect(fields == ["CALL": "W1QRA", "QSO_DATE": "20261220", "TIME_ON": "223305", "BAND": "20m", "FREQ": "14.250",
                           "MODE": "SSB", "SUBMODE": "USB", "RST_SENT": "59", "RST_RCVD": "59", "MY_GRIDSQUARE": "EM85aa"])
        #expect(entry.tunedText == "14.250.000 USB")
        // The radio is tuned while the sheet is open: the contact follows.
        dial.radio = EntryModel.Radio(hertz: 7_030_500, mode: "CWU")
        fields = try entry.fields()
        #expect(fields["FREQ"] == "7.0305" && fields["BAND"] == "40m" && fields["MODE"] == "CW" && fields["SUBMODE"] == nil)
        #expect(fields["RST_SENT"] == "599")
        dial.radio = EntryModel.Radio(hertz: 14_236_000, mode: "RADE-U")
        #expect(try entry.fields()["MODE"] == "DIGITALVOICE" && entry.fields()["SUBMODE"] == "FREEDV")
        // A data mode the radio cannot name is asked for.
        dial.radio = EntryModel.Radio(hertz: 14_074_000, mode: "DIGU")
        #expect(entry.asksDataMode)
        #expect(throws: EntryModel.Problem(text: "Choose the mode of this contact.")) { try entry.fields() }
        entry.dataMode = "FT4"
        fields = try entry.fields()
        #expect(fields["MODE"] == "MFSK" && fields["SUBMODE"] == "FT4" && fields["RST_SENT"] == nil)
        dial.radio = EntryModel.Radio(hertz: 10_500_000, mode: "USB")
        #expect(throws: EntryModel.Problem(text: "10.500 MHz is not in an amateur band.")) { try entry.fields() }
        entry.call = "alma"
        #expect(throws: EntryModel.Problem(text: "Enter a callsign.")) { try entry.fields() }
    }

    @Test("NORA V2, PACE V1 and MONDRIAN are digital voice, and the note names the mode until one is typed",
          arguments: [("NORA2", "NORA V2"), ("PACE", "PACE V1"), ("MONDRIAN", "MONDRIAN 1")])
    func voiceModes(label: String, note: String) async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        entry.call = "W1QRA"
        dial.radio = EntryModel.Radio(hertz: 14_225_000, mode: label)
        #expect(!entry.asksDataMode && entry.note == note)
        var fields = try entry.fields()
        #expect(fields["MODE"] == "DIGITALVOICE" && fields["SUBMODE"] == nil && fields["COMMENT"] == note)
        #expect(fields["RST_SENT"] == "59")
        // The field writes back what it shows: that is not typing.
        entry.note = note
        dial.radio = EntryModel.Radio(hertz: 14_250_000, mode: "USB")
        #expect(entry.note.isEmpty)
        #expect(try entry.fields()["COMMENT"] == nil)
        // What is typed stays, and so does an emptied note.
        dial.radio = EntryModel.Radio(hertz: 14_225_000, mode: label)
        entry.note = "First one"
        fields = try entry.fields()
        #expect(fields["COMMENT"] == "First one")
        entry.note = ""
        #expect(try entry.fields()["COMMENT"] == nil)
    }

    @Test("the frequency saved is the one transmitted on, XIT included, and the receive frequency is saved for a split on one band")
    func split() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        func slice(_ hertz: Double, rit: Double = 0, xit: Double = 0) -> BandSlicesModel.Entry {
            BandSlicesModel.Entry(slice: BandSlice(id: 0, frequencyHz: hertz, filterLowHz: 0, filterHighHz: 0, colour: "#102030",
                                                   lowerSideband: false),
                                  rxAntenna: "", txAntenna: "", modeLabel: "USB", panKey: nil, stepHz: nil, ritHz: rit, xitHz: xit,
                                  sampleRateHz: nil, locked: false, muted: false)
        }
        entry.call = "W1QRA"
        let up = slice(14_205_000, xit: 1_500), dx = slice(14_195_000, rit: -200)
        dial.radio = EntryModel.Radio(sending: up, listening: dx)
        var fields = try entry.fields()
        #expect(fields["FREQ"] == "14.2065" && fields["FREQ_RX"] == "14.195" && fields["BAND"] == "20m" && fields["BAND_RX"] == nil)
        #expect(dial.radio?.heardOn.hertz == 14_194_800, "a spot is on what is heard, RIT included")
        dial.radio = EntryModel.Radio(sending: dx, listening: dx)
        fields = try entry.fields()
        #expect(fields["FREQ"] == "14.195" && fields["FREQ_RX"] == nil, "RIT alone is no split")
        dial.radio = EntryModel.Radio(sending: up, listening: up)
        fields = try entry.fields()
        #expect(fields["FREQ"] == "14.2065" && fields["FREQ_RX"] == "14.205", "XIT moves only what is transmitted")
        dial.radio = EntryModel.Radio(sending: slice(14_195_000), listening: slice(14_195_000))
        #expect(try entry.fields()["FREQ_RX"] == nil)
        dial.radio = EntryModel.Radio(sending: slice(14_195_000), listening: slice(7_100_000))
        fields = try entry.fields()
        #expect(fields["FREQ_RX"] == nil && fields["BAND_RX"] == nil && fields["FREQ"] == "14.195" && fields["BAND"] == "20m",
                "a slice on another band is only listened to")
        #expect(dial.radio?.heardOn.hertz == 7_100_000)
        dial.radio = EntryModel.Radio(sending: up, listening: dx)
        entry.choose(other: true)
        entry.otherMegahertz = "7.030"
        #expect(try entry.fields()["FREQ_RX"] == nil)
    }

    @Test("Another radio sets band, frequency and mode by hand, and the Core's radio is left alone")
    func anotherRadio() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        entry.call = "K4QSH"
        entry.choose(other: true)
        #expect(throws: EntryModel.Problem(text: "Set the band and mode first.")) { try entry.fields() }
        entry.chooseBand("2m")
        entry.otherMode = "FM"
        var fields = try entry.fields()
        #expect(fields["BAND"] == "2m" && fields["MODE"] == "FM" && fields["FREQ"] == nil)
        entry.otherMegahertz = "146,52"
        fields = try entry.fields()
        #expect(fields["FREQ"] == "146.520" && fields["BAND"] == "2m" && entry.tunedText == "146.520 FM")
        // The frequency sets the band, and another band drops the frequency.
        entry.otherMegahertz = "14.074"
        #expect(entry.otherBand == "20m")
        entry.chooseBand("40m")
        #expect(entry.otherMegahertz.isEmpty)
        entry.otherMegahertz = "fourteen"
        #expect(throws: EntryModel.Problem(text: "Enter the frequency in MHz, such as 14.250.")) { try entry.fields() }
        #expect(dial.radio == EntryModel.Radio(hertz: 14_250_000, mode: "USB"))
        entry.choose(other: false)
        #expect(try entry.fields()["FREQ"] == "14.250")
        // With no radio to read, the sheet opens on another one.
        dial.radio = nil
        await entry.opened()
        #expect(entry.usesOther)
        // And goes back to the Core's when there is one again.
        dial.radio = EntryModel.Radio(hertz: 14_250_000, mode: "USB")
        await entry.opened()
        #expect(!entry.usesOther)
        entry.choose(other: true)
        await entry.opened()
        #expect(entry.usesOther, "another radio by choice stays")
    }

    @Test("Log again never throws away a half-typed contact, and says that it was kept")
    func logAgain() async throws {
        let shack = try await LogbookShack(), entry = entry(shack, Dial())
        entry.start(with: "W1QRA")
        #expect(entry.call == "W1QRA" && entry.passedOver == nil)
        // Nothing was typed since, so the next one takes its place.
        entry.start(with: "K4QSH")
        #expect(entry.call == "K4QSH" && entry.passedOver == nil)
        entry.note = "Porch"
        entry.start(with: "K7QRC")
        #expect(entry.call == "K4QSH" && entry.note == "Porch" && entry.passedOver == "K7QRC")
        // The same station goes on with what is typed.
        entry.start(with: "K4QSH")
        #expect(entry.note == "Porch" && entry.passedOver == nil)
        entry.start(with: "K7QRC")
        entry.use("K7QRC")
        #expect(entry.call == "K7QRC" && entry.note.isEmpty && entry.passedOver == nil)
        entry.clear()
        entry.call = "W1"
        entry.start(with: "K7QRC")
        #expect(entry.call == "W1" && entry.passedOver == "K7QRC")
        entry.clear()
        entry.start(with: "K7QRC")
        #expect(entry.call == "K7QRC" && entry.passedOver == nil)
    }

    @Test("a park or a summit is saved by its own name, and anything else is asked again")
    func references() throws {
        #expect(try EntryModel.reference(" us-1234 ") == ["POTA_REF": "US-1234"])
        #expect(try EntryModel.reference("w4c/em-001") == ["SOTA_REF": "W4C/EM-001"])
        #expect(try EntryModel.reference(" ") == [:])
        #expect(throws: EntryModel.Problem.self) { try EntryModel.reference("the big hill") }
    }

    @Test("QRZ fills what was not typed, and what is typed stays")
    func fromQrz() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        shack.station.coreLog.setStation("W1QRA", ["call": "W1QRA", "name": "Alma Example", "city": "Sampletown", "state": "ME",
                                                   "country": "United States", "grid": "FN54AA"])
        await shack.connect()
        entry.call = "W1QRA"
        await entry.look()
        #expect(entry.name == "Alma Example" && entry.nameIsFromQrz && entry.grid == "FN54aa" && entry.gridIsFromQrz)
        #expect(entry.station?.all.isEmpty == true && entry.station?.status.newCountry == true)
        #expect(entry.path != nil && entry.placeText == "Sampletown, ME, United States")
        entry.name = "Al"
        entry.received = "57"
        #expect(!entry.nameIsFromQrz)
        #expect(await entry.log())
        #expect(entry.message?.text == "Logged W1QRA on 20m \u{00B7} New country" && entry.call.isEmpty && entry.name.isEmpty)
        #expect(await shack.settle { shack.station.coreLog.head == 1 })
        let row = try #require(try await shack.logbook.client.copy?.page(LogFilter(), offset: 0, limit: 1).rows.first)
        #expect(row.name == "Al" && row.record["RST_RCVD"] == "57" && row.record["GRIDSQUARE"] == "FN54aa" && row.record["QTH"] == "Sampletown")
        // The same station again: worked, and on this band and mode today.
        entry.call = "W1QRA"
        await entry.look()
        #expect(entry.station?.all.count == 1 && entry.station?.status.newCountry == false)
    }

    @Test("Undo takes back the contact just logged, here and on the Core, and the message goes by itself")
    func undo() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial), core = shack.station.coreLog
        // QRZ would fill it in: not while its Undo is there, or the Undo would be refused.
        core.setStation("W1QRA", ["call": "W1QRA", "name": "Alma Example"])
        core.setStation("K7QRC", ["call": "K7QRC", "name": "Enid Example"])
        await shack.connect()
        entry.messageTime = .seconds(60)
        entry.call = "W1QRA"
        #expect(await entry.log())
        #expect(await shack.settle { shack.logbook.client.waiting == 0 && core.head == 1 })
        await shack.logbook.lookUp("W1QRA")
        try await Task.sleep(for: .milliseconds(300))
        #expect(core.head == 1, "it was filled in under its Undo")
        await entry.undo()
        #expect(entry.message?.kind == .undone && entry.message?.text == "Undone. W1QRA is out of the log.")
        #expect(await shack.settle { shack.logbook.client.waiting == 0 && core.head == 2 })
        await shack.logbook.refresh()
        #expect(shack.logbook.total == 0)
        // Pressed again it does nothing.
        await entry.undo()
        #expect(core.head == 2)
        // The next one is logged, and its message goes after its time, when QRZ fills it in.
        entry.messageTime = .milliseconds(200)
        entry.call = "K7QRC"
        #expect(await entry.log())
        #expect(await shack.settle { entry.message == nil })
        #expect(await shack.settle { core.head == 4 })
        await shack.logbook.refresh()
        #expect(shack.logbook.total == 1 && shack.logbook.rows.first?.name == "Enid Example")
    }

    @Test("a contact that waits for the Core is taken back at once, and is neither lost nor doubled when the Core comes")
    func undoWaiting() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial), core = shack.station.coreLog
        entry.messageTime = .seconds(60)
        entry.call = "K7QRC"
        #expect(await entry.log())
        let kept = try #require(entry.message)
        #expect(kept.text.hasSuffix("it waits on this \(entry.here)"), "\(kept.text)")
        entry.call = "W1QRA"
        #expect(await entry.log())
        let undone = try #require(entry.message)
        await entry.undo()
        #expect(entry.message?.kind == .undone && entry.message?.text.contains("the Core follows") == true)
        await shack.logbook.refresh()
        #expect(shack.logbook.rows.map(\.call) == ["K7QRC"])
        await shack.connect()
        #expect(await shack.settle { shack.logbook.client.waiting == 0 && core.head == 3 })
        #expect(core.contact(kept.contact)?.deleted == false && core.contact(undone.contact)?.deleted == true)
        await shack.logbook.refresh()
        #expect(shack.logbook.rows.map(\.uid) == [kept.contact])
    }

    @Test("an Undo that is refused says why, and stays until it is read")
    func undoRefused() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        await shack.connect()
        entry.messageTime = .seconds(1)
        entry.call = "W1QRA"
        #expect(await entry.log())
        let message = try #require(entry.message)
        let contact = try #require(try await shack.logbook.client.copy?.contact(message.contact))
        #expect(await shack.logbook.edit(contact, ["COMMENT": "Porch"], title: "Edited W1QRA") == nil)
        await entry.undo()
        #expect(entry.message?.kind == .refused)
        #expect(entry.message?.text == "W1QRA was changed after this. Undo that change first.")
        try await Task.sleep(for: .milliseconds(1300))
        #expect(entry.message?.kind == .refused)
        entry.dismissMessage()
        #expect(entry.message == nil)
        await shack.logbook.refresh()
        #expect(shack.logbook.total == 1)
    }

    @Test("Log contact and Spot wait for a callsign, and say so")
    func dimmed() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        for (call, missing) in [("", true), ("W1", true), ("not a call", true), ("w1qra", false)] {
            entry.call = call
            #expect((entry.missing == "Enter a callsign.") == missing, "\(call)")
        }
    }

    @Test("a contact logged before QRZ answered, or with no Core, gets its details later")
    func detailsLater() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        shack.station.coreLog.setStation("K7QRC", ["call": "K7QRC", "name": "Enid Example", "city": "Example Hill", "grid": "CN87UO"])
        shack.station.coreLog.setStation("W1QRA", ["call": "W1QRA", "name": "Alma Example"])
        entry.call = "K7QRC"
        await entry.look()
        #expect(entry.lookupNote?.contains("saved on this \(entry.here)") == true)
        #expect(await entry.log())
        await shack.connect()
        func name(_ call: String) async -> String? {
            try? await shack.logbook.client.copy?.page(LogFilter(text: call), offset: 0, limit: 1).rows.first?.name
        }
        #expect(await shack.holds { await name("K7QRC") == "Enid Example" })
        // Connected, and logged at once: no answer was waited for.
        entry.call = "W1QRA"
        #expect(await entry.log())
        #expect(await shack.holds { await name("W1QRA") == "Alma Example" })
    }

    @Test("what the log refuses, or cannot save, keeps what was typed")
    func notSaved() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        entry.call = "W1QRA"
        entry.grid = "somewhere"
        #expect(await !entry.log())
        #expect(entry.problem == "Enter their grid as FN31 or FN31pr." && entry.call == "W1QRA")
        entry.grid = ""
        await shack.logbook.use(core: nil)
        #expect(await !entry.log())
        #expect(entry.problem?.isEmpty == false && entry.call == "W1QRA")
    }

    @Test("from where this phone is, a contact has this phone's grid, and Home is one press away")
    func fromHere() async throws {
        let shack = try await LogbookShack(), dial = Dial()
        let locator = LogbookSettingsTests.FakeLocator(permission: .allowed)
        let entry = entry(shack, dial, place: PhonePlace(locator: { locator }))
        entry.call = "W1QRA"
        await entry.opened()
        #expect(locator.located == 0 && entry.fromText == "From Home \u{00B7} EM85aa")
        shack.app.phoneSettings.logFromHere = true
        #expect(throws: EntryModel.Problem.self) { try entry.fields() }
        await entry.opened()
        #expect(locator.located == 1 && locator.asked == 0)
        #expect(try entry.fields()["MY_GRIDSQUARE"] == "FN31pr" && entry.fromText.hasSuffix("FN31pr"))
        #expect(try entry.fields().keys.allSatisfy { !["LAT", "LON", "MY_LAT", "MY_LON"].contains($0) })
        entry.chosenFromPhone = false
        #expect(try entry.fields()["MY_GRIDSQUARE"] == "EM85aa")
    }

    @Test("the Note field on the sheet shows the mode's name, and keeps what is typed there")
    func voiceModeNoteOnTheSheet() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        entry.call = "W1QRA"
        dial.radio = EntryModel.Radio(hertz: 14_225_000, mode: "NORA2")
        func fields(in view: UIView) -> [UITextField] {
            [view as? UITextField].compactMap { $0 } + view.subviews.flatMap(fields(in:))
        }
        let phone = try #require(LogPhone.all.first)
        try await window(phone, sideways: false, type: .large, shack, entry) { window in
            var note: UITextField?
            #expect(await ShotWait.until {
                note = fields(in: window).first { $0.text == "NORA V2" }
                return note != nil
            }, "no field reads NORA V2")
            let field = try #require(note)
            #expect(field.becomeFirstResponder())
            field.insertText(", 599")
            #expect(await ShotWait.until { entry.note == "NORA V2, 599" })
            field.resignFirstResponder()
        }
        dial.radio = EntryModel.Radio(hertz: 14_250_000, mode: "PACE")
        #expect(entry.note == "NORA V2, 599")
        #expect(try entry.fields()["COMMENT"] == "NORA V2, 599")
    }

    @Test("a sheet opened with no Core goes to the Core's radio when the Core is there again, unless another radio was described")
    func radioComesBack() async throws {
        for described in [false, true] {
            let shack = try await LogbookShack(), entry = shack.app.logEntry
            let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
            let window = UIWindow(windowScene: scene)
            window.rootViewController = ShotHosting.host(LogEntryHost(app: shack.app))
            window.isHidden = false
            defer {
                window.isHidden = true
                window.rootViewController = nil
            }
            #expect(await ShotWait.until { entry.usesOther })
            if described {
                entry.chooseBand("2m")
            }
            await shack.connect()
            try await MainScreenShotTests.fill(shack.station)
            #expect(await ShotWait.until { entry.radio() != nil })
            if described {
                try await Task.sleep(for: .milliseconds(300))
                #expect(entry.usesOther && entry.otherBand == "2m")
            } else {
                #expect(await ShotWait.until { !entry.usesOther })
            }
            await shack.app.disconnect()
        }
    }

    @Test("a phone that moved while the form was open logs from where it is now, and never waits long to know")
    func moved() async throws {
        final class Moving: PhoneLocator {
            let permission = PhoneLocatorPermission.allowed
            var place: (latitude: Double, longitude: Double)? = (41.7148, -72.7272)
            var hangs = false
            func ask() async -> PhoneLocatorPermission { permission }
            func locate() async -> (latitude: Double, longitude: Double)? {
                if hangs {
                    try? await Task.sleep(for: .seconds(30))
                }
                return place
            }
        }
        let shack = try await LogbookShack(), dial = Dial(), locator = Moving(), phone = PhonePlace(locator: { locator })
        let entry = entry(shack, dial, place: phone)
        shack.app.phoneSettings.logFromHere = true
        await entry.opened()
        func grid() async throws -> String? {
            entry.call = "W1QRA"
            #expect(await entry.log(), "\(entry.problem ?? "")")
            return try await shack.logbook.client.copy?.page(LogFilter(), offset: 0, limit: 1).rows.first?.record["MY_GRIDSQUARE"]
        }
        locator.place = (36.0, -115.0)
        #expect(try await grid() == "FN31pr", "read just now")
        phone.staysGood = .zero
        #expect(try await grid() == "DM26ma")
        // It cannot tell now: the last one stays, and the contact is saved.
        locator.place = nil
        #expect(try await grid() == "DM26ma")
        (locator.hangs, phone.longestWait) = (true, .milliseconds(50))
        let taken = try await ContinuousClock().measure { _ = try await grid() }
        #expect(taken < .seconds(10))
    }

    // MARK: Pictures

    @Test("pictures of the sheet: empty, filled, another radio, logged, without a Core, sideways and at the largest text",
          .enabled("The sheet is drawn on an iPhone simulator") { await MainActor.run { UIDevice.current.userInterfaceIdiom == .phone } })
    func pictures() async throws {
        let phone = try LogButtonShotTests.thisPhone()
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial)
        dial.radio = EntryModel.Radio(hertz: 7_236_400, mode: "LSB")
        shack.station.coreLog.setStation("T8XX", ["call": "T8XX", "name": "Invented Operator", "city": "Koror", "country": "Palau",
                                                  "grid": "PJ77FI", "photoUrl": "https://example.invalid/t8xx.jpg"],
                                         photo: LogbookPagesShotTests.photo())
        await shack.connect()
        try shack.log(try LogbookShack.invented())
        await shack.tell()
        func shoot(_ name: String, sideways: Bool = false, type: DynamicTypeSize = .large) async throws {
            try await window(phone, sideways: sideways, type: type, shack, entry) { window in
                await entry.look()
                try await Task.sleep(for: .milliseconds(300))
                await ShotWait.laidOut(window)
                LogButtonShotTests.write(window, "entry-\(name)")
                // PTT and Log contact are whole on the screen, and apart.
                let bounds = window.bounds
                let ptt = try #require(Self.frame("ptt", window)), log = try #require(Self.frame("entry.log", window))
                #expect(bounds.contains(ptt) && bounds.contains(log) && !ptt.intersects(log), "\(name): \(ptt) \(log)")
            }
        }
        try await shoot("empty")
        try await shoot("empty-sideways", sideways: true)
        entry.call = "T8XX"
        try await shoot("filled")
        #expect(shack.logbook.photos["T8XX"] != nil)
        try await shoot("filled-sideways", sideways: true)
        try await shoot("filled-largest", type: .accessibility5)
        entry.messageTime = .seconds(600)
        #expect(await entry.log())
        try await shoot("logged")
        try await shoot("logged-sideways", sideways: true)
        try await shoot("logged-largest", type: .accessibility5)
        entry.dismissMessage()
        entry.call = "W1QRA"
        try await shoot("worked")
        entry.choose(other: true)
        entry.clear()
        try await shoot("another-radio")
        try await shoot("another-radio-sideways", sideways: true)
        entry.choose(other: false)
        dial.radio = EntryModel.Radio(hertz: 14_074_000, mode: "DIGU")
        try await shoot("data-mode")
        dial.radio = EntryModel.Radio(hertz: 7_236_400, mode: "LSB")
        await shack.app.disconnect()
        entry.call = "K7QRC"
        try await shoot("no-core")
    }

    @Test("no field moves when the photo arrives, and nothing is asked for it but the lookup that was made anyway")
    func photo() async throws {
        let shack = try await LogbookShack(), dial = Dial(), entry = entry(shack, dial), core = shack.station.coreLog
        core.setStation("T8XX", ["call": "T8XX", "photoUrl": "https://example.invalid/t8xx.jpg"], photo: LogbookPagesShotTests.photo())
        entry.call = "T8XX"
        try await window(try #require(LogPhone.all.first { $0.name == "17e" }), sideways: false, type: .large, shack, entry) { window in
            @MainActor func frames() async -> [CGRect?] {
                await ShotWait.laidOut(window)
                var out: [CGRect?] = []
                for id in ["entry.call", "entry.sent", "entry.name", "entry.grid", "entry.reference", "entry.log", "ptt"] {
                    out.append(Self.frame(id, window))
                }
                return out
            }
            let before = await frames()
            #expect(!before.contains(nil))
            await shack.connect()
            #expect(await shack.settle { shack.logbook.photos["T8XX"] != nil })
            try await Task.sleep(for: .milliseconds(300))
            #expect(await frames() == before)
        }
        // The answer and its picture, once each, as the station page asks them.
        #expect(core.requests.filter { $0 == "lookup" }.count <= 2)
    }

    private static func frame(_ id: String, _ window: UIWindow) -> CGRect? {
        IPadShotTests.element(id, in: window).map { window.convert($0.accessibilityFrame, from: window.screen.coordinateSpace) }
    }

    private func window(_ phone: LogPhone, sideways: Bool, type: DynamicTypeSize, _ shack: LogbookShack, _ entry: EntryModel,
                        body: (UIWindow) async throws -> Void) async throws {
        let accessibility = SetupTypedEntryTests.applicationAccessibility()
        SetupTypedEntryTests.setApplicationAccessibility(true)
        defer { SetupTypedEntryTests.setApplicationAccessibility(accessibility) }
        // The large sheet: under the top bar upright, the whole screen sideways.
        var size = phone.size(sideways: sideways)
        let insets = phone.insets(sideways: sideways)
        size.height -= sideways ? 0 : insets.top + 10
        let scene = try #require(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let window = UIWindow(windowScene: scene)
        window.frame = CGRect(origin: CGPoint(x: 0, y: sideways ? 120 : insets.top + 10), size: size)
        window.windowLevel = .alert + 1
        let app = shack.app
        let host = ShotHosting.host(EntrySheet(model: entry, transmit: app.main.transmit, slices: app.main.slices,
                                               settings: app.phoneSettings, linkUp: true, opensKeyboard: false)
            .background(ConnectChrome.sheetFill.ignoresSafeArea())
            .preferredColorScheme(.dark).dynamicTypeSize(type))
        window.rootViewController = host
        window.isHidden = false
        defer {
            window.isHidden = true
            window.rootViewController = nil
        }
        let own = host.view.safeAreaInsets
        host.additionalSafeAreaInsets = UIEdgeInsets(top: -own.top, left: insets.left - own.left,
                                                     bottom: insets.bottom - own.bottom, right: insets.right - own.right)
        await ShotWait.laidOut(window)
        try await body(window)
    }
}
