// NereusSDR for iOS: opens each screen the release changes, in every state it can reach, and keeps a picture of it
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission

import XCTest

/// Release 2026.12.3's screens in the running app, against the stand-in Core
/// ``UITestReleaseTour`` describes: as it is now, with no radio, and as a
/// Core from before them. Each control is checked where it is pictured, and
/// each picture stays in the result bundle under
/// `release-<device>-<screen>-<state>`; `.github/workflows/ios.yml` saves
/// them. Runs on an iPhone and, once, on an iPad. A later feature adds its
/// screen as one more step in the state's test.
final class ReleaseTourUITests: XCTestCase {
    override func setUp() {
        // A fault on one screen still leaves the other screens' pictures.
        continueAfterFailure = true
    }

    override func tearDown() {
        XCUIDevice.shared.orientation = .portrait
    }

    @MainActor
    func testScreensOnACurrentCore() throws {
        let app = launch("current")

        // Modes: the CW peak filter, NNR's models, ANF's settings, the RX1 preamp.
        tab(app, "Modes")
        let type = app.buttons["modesApfType2"]
        show(type, app, "APF type")
        XCTAssertTrue(type.isEnabled)
        type.tap()
        XCTAssertTrue(waitUntil { type.isSelected }, "Gaussian did not light")
        show(item(app, "modesApfGain"), app, "APF gain")
        shoot("modes-cw-peak-filter-on")
        let nnr = app.buttons["modesNnrSettings"]
        show(nnr, app, "NNR settings")
        nnr.tap()
        show(app.buttons["modesNnrModel3"], app, "the fourth NNR model")
        shoot("modes-nnr-models")
        let mnr = app.buttons["modesMNRSettings"]
        show(mnr, app, "MNR settings", up: true)
        mnr.tap()
        XCTAssertTrue(item(app, "modesMNRSettingsGroup").waitForExistence(timeout: 5), "MNR's settings did not open")
        shoot("modes-mnr-labels")
        let anf = app.buttons["modesANFSettings"]
        show(anf, app, "ANF settings")
        XCTAssertTrue(anf.isEnabled)
        anf.tap()
        show(item(app, "modesANFanfLeakage"), app, "ANF leak")
        shoot("modes-anf-settings-open")
        let preamp = app.buttons["modesRx1Preamp"]
        show(preamp, app, "RX1 preamp")
        XCTAssertFalse(preamp.isEnabled)
        XCTAssertTrue(says(app, "This radio has no switchable RX1 preamp."))
        shoot("modes-rx1-preamp-cannot-switch")

        // Spot Hub's FreeDV page: its spots on the band, on and off.
        // The TX panel: each slider's limit on 20 m, its mark and its choices.
        txPanel(app)
        let rfLimit = app.buttons["txRfPowerLimit"]
        show(rfLimit, app, "the RF Power limit")
        XCTAssertEqual(rfLimit.value as? String, "40")
        XCTAssertEqual(item(app, "txRfPower").value as? String, "40, limit 40")
        shoot("tx-panel-limits-set")
        rfLimit.tap()
        XCTAssertTrue(app.buttons["At the slider's place (80)"].waitForExistence(timeout: 5))
        shoot("tx-panel-limit-choices")
        app.buttons["Off"].firstMatch.tap()
        XCTAssertTrue(waitUntil { rfLimit.value as? String == "Off" }, "Off left the limit at \(rfLimit.value ?? "nothing")")
        XCTAssertEqual(item(app, "txRfPower").value as? String, "80")
        shoot("tx-panel-limit-off")

        tools(app)
        open(app, "tools.spotHub")
        shoot("spot-hub")
        open(app, "spotHub.freeDv")
        let spots = app.buttons["freedv.spotsOnBand"]
        show(spots, app, "FreeDV Reporter spots")
        shoot("freedv-spots-on")
        spots.tap()
        wait(0.5)
        shoot("freedv-spots-off")
        spots.tap()

        // Setup: ANF's rows, the watt meter's correction, the PA calibration's place.
        setup(app, "DSP", "NR/ANF")
        show(app.staticTexts["Automatic Notch Filter"], app, "Setup's ANF rows", up: true)
        shoot("setup-dsp-anf")
        show(item(app, "dsp.nrAnf.anfLeakage"), app, "Setup's ANF leak")
        XCTAssertEqual(item(app, "dsp.nrAnf.anfGain").value as? String, "100")
        XCTAssertEqual(item(app, "dsp.nrAnf.anfLeakage").value as? String, "100")
        shoot("setup-dsp-anf-gain-and-leak")
        setup(app, "PA", "Watt Meter")
        let band = item(app, "wattMeterCorrection.20m")
        show(item(app, "wattMeterCorrection.160m"), app, "the 160m correction", up: true)
        XCTAssertEqual(item(app, "wattMeterCorrection.160m").value as? String, "0.87")
        shoot("setup-watt-meter-defaults")
        item(app, "wattMeterCorrection.160m").coordinate(withNormalizedOffset: CGVector(dx: 1, dy: 0.5))
            .withOffset(CGVector(dx: -145, dy: 0)).tap()
        XCTAssertTrue(item(app, "valuePad").waitForExistence(timeout: 5), "a tap on the number opened no pad")
        shoot("setup-watt-meter-typing-from-the-start-value")
        app.buttons["valuePadCancel"].tap()
        show(band, app, "the 20m correction")
        XCTAssertEqual(band.value as? String, "0.96")
        band.coordinate(withNormalizedOffset: CGVector(dx: 1, dy: 0.5)).withOffset(CGVector(dx: -30, dy: 0)).tap()
        XCTAssertTrue(waitUntil { band.value as? String == "0.97" }, "plus left 20m at \(band.value ?? "nothing")")
        band.coordinate(withNormalizedOffset: CGVector(dx: 1, dy: 0.5)).withOffset(CGVector(dx: -145, dy: 0)).tap()
        XCTAssertTrue(item(app, "valuePad").waitForExistence(timeout: 5), "a tap on the number opened no pad")
        shoot("setup-watt-meter-typing")
        app.buttons["valuePadCancel"].tap()
        let reset = app.buttons["wattMeterCorrection.reset"]
        show(reset, app, "Reset to defaults")
        shoot("setup-watt-meter-own-number")
        reset.tap()
        XCTAssertTrue(waitUntil { band.value as? String == "0.90" }, "Reset left 20m at \(band.value ?? "nothing")")
        shoot("setup-watt-meter-after-reset")
        setup(app, "PA", "PA Gain")
        if pad {
            show(item(app, "pa.gain.table.useMax.reason"), app, "why Use Max is grayed out")
            XCTAssertTrue(says(app, "Max W does not limit power."))
            shoot("setup-pa-gain-table")
        }
        paGainCalibration(app, "setup-pa-gain-calibration")

        // Setup's limits for every band.
        setup(app, "Transmit", "Power")
        let twenty = app.buttons["powerLimits.tune.20m"]
        show(item(app, "powerLimits.note"), app, "Power Limits", up: true)
        shoot("setup-power-limits")
        show(twenty, app, "the 20m Tune limit")
        XCTAssertEqual(twenty.value as? String, "55")
        twenty.tap()
        app.buttons["Enter a number"].tap()
        XCTAssertTrue(item(app, "valuePad").waitForExistence(timeout: 5), "Enter a number opened no pad")
        shoot("setup-power-limits-typing")
        app.buttons["valuePadCancel"].tap()
        show(app.buttons["powerLimits.tune.2m"], app, "the last band's limits")
        shoot("setup-power-limits-last-bands")
    }

    @MainActor
    func testPulsedTuneAndAmp() throws {
        let app = launch("current", keyed: true)

        setup(app, "Transmit", "Power")
        let option = app.switches["pulsedTune.on"]
        show(option, app, "Pulsed tune", up: true)
        XCTAssertEqual(option.value as? String, "0")
        XCTAssertFalse(app.buttons["pulsedTune.pulsedTuneRate"].isEnabled)
        shoot("setup-pulsed-tune-off")
        option.coordinate(withNormalizedOffset: CGVector(dx: 1, dy: 0.5)).withOffset(CGVector(dx: -25, dy: 0)).tap()
        XCTAssertTrue(waitUntil { option.value as? String == "1" }, "Pulsed tune stayed off")
        let fit = item(app, "pulsedTune.fit")
        XCTAssertTrue(fit.label.contains("It fits."), fit.label)
        let onTime = item(app, "pulsedTune.pulsedTuneOnPercent")
        show(onTime, app, "On time")
        shoot("setup-pulsed-tune-on")
        onTime.coordinate(withNormalizedOffset: CGVector(dx: 1, dy: 0.5)).withOffset(CGVector(dx: -145, dy: 0)).tap()
        XCTAssertTrue(item(app, "valuePad").waitForExistence(timeout: 5), "a tap on the number opened no pad")
        shoot("setup-pulsed-tune-typing")
        // A twentieth of 100 ms is less than this radio's 8 ms.
        type("5", over: 2, app)
        XCTAssertTrue(waitUntil { (onTime.value as? String)?.hasPrefix("5") == true && fit.label.contains("too short") },
                      "the on time stayed at \(onTime.value ?? "nothing")")
        show(fit, app, "why TUNE is steady")
        XCTAssertTrue(fit.label.contains("This radio needs 8 ms to read the SWR, so TUNE sends a steady carrier."), fit.label)
        shoot("setup-pulsed-tune-too-short")
        // Two 80 ms ramps are longer than the tenth of a second a pulse has.
        let ramp = item(app, "pulsedTune.pulsedTuneRampMs")
        show(ramp, app, "Ramp")
        ramp.coordinate(withNormalizedOffset: CGVector(dx: 1, dy: 0.5)).withOffset(CGVector(dx: -145, dy: 0)).tap()
        XCTAssertTrue(item(app, "valuePad").waitForExistence(timeout: 5), "a tap on the number opened no pad")
        type("80", over: 1, app)
        XCTAssertTrue(waitUntil { ramp.value as? String == "80 ms" }, "the ramp stayed at \(ramp.value ?? "nothing")")
        show(fit, app, "whether the pulse fits")
        XCTAssertTrue(fit.label.contains("It does not fit, so TUNE sends a steady carrier."), fit.label)
        shoot("setup-pulsed-tune-does-not-fit")

        txPanel(app)
        let amp = app.buttons["txAmpPins"]
        if pad {
            // The right column shows the TX panel only once it is scrolled to.
            show(amp, app, "AMP")
        }
        XCTAssertTrue(amp.waitForExistence(timeout: 10) && amp.isEnabled)
        shoot("tx-panel-amp-off")
        amp.tap()
        XCTAssertTrue(waitUntil { amp.isSelected }, "AMP stayed off")
        shoot("tx-panel-amp-on")
        let tune = app.buttons["txTune"]
        tune.tap()
        XCTAssertTrue(waitUntil { tune.label == "PULSING..." }, "TUNE says \(tune.label)")
        XCTAssertFalse(amp.isEnabled)
        shoot("tx-panel-pulsing")
        tune.tap()
        XCTAssertTrue(waitUntil { tune.label == "TUNE" && amp.isEnabled }, "TUNE says \(tune.label)")
        show(item(app, "txAmpPinsAbout"), app, "what AMP is for")
        shoot("tx-panel-amp-note")
    }

    /// While a PA gain calibration runs on the computer at the Core, that
    /// computer holds transmit: the keys wait, the Tune limits wait, and a
    /// limit set here is refused in the Core's words.
    @MainActor
    func testTuneLimitDuringCalibration() throws {
        let app = launch("calibrating")
        txPanel(app)
        holderIsBelowTheKeys(app)
        shoot("tx-panel-calibrating-who-holds-transmit")
        show(app.buttons["txTunePowerLimit"], app, "the Tune limit")
        XCTAssertFalse(app.buttons["txTunePowerLimit"].isEnabled)
        XCTAssertTrue(app.buttons["txRfPowerLimit"].isEnabled)
        XCTAssertTrue(says(app, "PA gain calibration is running."))
        for key in ["txTune", "txAmpPins", "txMox", "txTwoTone"] {
            XCTAssertFalse(app.buttons[key].isEnabled, "\(key) looks usable while another device holds transmit")
        }
        // AMP says why itself: it is off until the calibration ends.
        let amp = item(app, "txAmpPinsReason")
        show(amp, app, "why AMP is grayed out")
        XCTAssertEqual(amp.label, "AMP: PA gain calibration keeps the amplifier pins off. AMP comes back when it ends.")
        shoot("tx-panel-limits-calibrating")
        setup(app, "Transmit", "Power")
        show(item(app, "powerLimits.tuneReason"), app, "Power Limits", up: true)
        XCTAssertFalse(app.buttons["powerLimits.tune.160m"].isEnabled)
        XCTAssertTrue(app.buttons["powerLimits.rfPower.160m"].isEnabled)
        shoot("setup-power-limits-calibrating")
        // A limit the Core refuses: the old number, and why, under its band.
        let refused = app.buttons["powerLimits.rfPower.160m"]
        refused.tap()
        app.buttons["50"].firstMatch.tap()
        XCTAssertTrue(says(app, "Shack PC has the transmitter."))
        XCTAssertEqual(refused.value as? String, "Off")
        shoot("setup-power-limits-refused")
    }

    /// While another device holds transmit, who, and Take transmit, stand
    /// just below the keys, and nowhere else in the panel.
    @MainActor
    func testTxPanelWhileAnotherDeviceHoldsTransmit() throws {
        for size in [nil, "UICTContentSizeCategoryAccessibilityXXXL"] {
            let app = launch("held", textSize: size)
            let name = "tx-panel-held" + (size == nil ? "" : "-largest-type")
            txPanel(app)
            holderIsBelowTheKeys(app)
            shoot(name)
            if !pad {
                XCUIDevice.shared.orientation = .landscapeLeft
                wait(1.5)
                holderIsBelowTheKeys(app)
                shoot(name + "-sideways")
            }
        }
    }

    /// The band's button column is its buttons alone to VoiceOver, not the
    /// reasons drawn beside it.
    @MainActor
    func testBandButtonColumn() throws {
        let app = launch("current")
        if !pad {
            XCUIDevice.shared.orientation = .landscapeLeft
            wait(1.5)
        }
        let column = item(app, "bandColumn")
        XCTAssertTrue(column.waitForExistence(timeout: 10))
        let buttons = ["fold", "rx", "tnf", "band", "antenna", "display", "vax", "attenuator"]
            .map { app.buttons["bandColumn.\($0)"].frame }.reduce(CGRect.null) { $0.union($1) }
        XCTAssertTrue(column.frame.insetBy(dx: -1, dy: -1).contains(buttons), "\(column.frame), its buttons \(buttons)")
        XCTAssertLessThan(column.frame.width, buttons.width + 10)
        shoot("band-button-column")
        if !pad {
            // An open panel takes the buttons out of reach, and closing it gives
            // them back. A test's tree keeps what is hidden, so this asks for a
            // tap; SwipeShortcutsTests asks what VoiceOver reads.
            let band = app.buttons["bandColumn.band"]
            XCTAssertTrue(band.isHittable, "BAND cannot be tapped with no panel open")
            for panel in ["txPanel", "rxPanel"] {
                let button = app.buttons[panel]
                button.tap()
                XCTAssertTrue(item(app, panel + "Drawer").waitForExistence(timeout: 10), "no \(panel)")
                XCTAssertTrue(waitUntil { button.value as? String == "Open" }, "\(panel) is not open")
                wait(0.7)
                XCTAssertFalse(band.isHittable, "BAND can be tapped under \(panel)")
                button.tap()
                XCTAssertTrue(waitUntil { button.value as? String == "Closed" }, "\(panel) is not closed")
                XCTAssertTrue(waitUntil { band.isHittable }, "BAND cannot be tapped after \(panel) closed")
            }
        }
    }

    /// DIAGNOSTIC ONLY: what each kind of slider does, with its moves and without.
    @MainActor
    func testSliderLab() throws {
        let app = XCUIApplication()
        app.launchArguments = ["-NereusSliderLab"]
        app.launch()
        XCTAssertTrue(app.buttons["lab.reset"].waitForExistence(timeout: 30))
        wait(2)
        func run(_ id: String, _ from: Double, _ to: Double, _ note: String, hold: Bool = false) {
            app.buttons["lab.reset"].tap()
            wait(0.5)
            let slider = item(app, id)
            let start = slider.coordinate(withNormalizedOffset: CGVector(dx: from, dy: 0.5))
            let end = slider.coordinate(withNormalizedOffset: CGVector(dx: to, dy: 0.5))
            if hold {
                start.press(forDuration: 0.1, thenDragTo: end, withVelocity: .slow, thenHoldForDuration: 1)
            } else {
                start.press(forDuration: 0.1, thenDragTo: end)
            }
            wait(1.5)
            app.buttons["lab.show"].tap()
            wait(0.5)
            print("SLIDERLAB == \(id) \(from) to \(to) \(note) frame \(slider.frame)")
            for line in item(app, "lab.log").label.split(separator: "\n") {
                print("SLIDERLAB " + line)
            }
        }
        shoot("slider-lab")
        app.buttons["lab.drops"].tap()
        for (from, to) in [(0.3, 0.7), (0.7, 0.4)] {
            run("lab.rotor", from, to, "NO MOVES")
        }
        app.buttons["lab.drops"].tap()
        app.buttons["lab.drops"].tap()
        for id in ["lab.panel", "labVolumeB", "lab.setup"] {
            run(id, 0.45, 0.25, "TAKEN AWAY", hold: true)
        }
        app.buttons["lab.drops"].tap()
        for id in ["lab.setup", "lab.system"] {
            run(id, 0.45, 0.25, "GRAYS OUT", hold: true)
        }
        for id in ["lab.setup", "lab.system", "lab.row"] {
            app.buttons["lab.reset"].tap()
            item(app, id).coordinate(withNormalizedOffset: CGVector(dx: 0.45, dy: 0.5)).press(forDuration: 0.4)
            app.buttons["lab.show"].tap()
            wait(0.5)
            print("SLIDERLAB == \(id) STILL")
            for line in item(app, "lab.log").label.split(separator: "\n") { print("SLIDERLAB " + line) }
        }
        app.terminate()
        app.launchArguments = ["-NereusShowBand", "-NereusFlagsOnBand", "-NereusRoundtableFixture", "-NereusRoundtableFrequency", "-NereusSliderLabDrops"]
        let root = URL(fileURLWithPath: #filePath)
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent()
        app.launchEnvironment["NEREUS_UITEST_CATALOGUE"] = root
            .appendingPathComponent("tests/data/link/v1/sessions/catalog-anan-g2.json").path
        app.launchFresh()
        let save = item(app, "dsr.save")
        XCTAssertTrue(save.waitForExistence(timeout: 30))
        save.tap()
        for which in 0...1 {
            let handle = item(app, "dsr.handle\(which)")
            XCTAssertTrue(handle.waitForExistence(timeout: 10))
            let before = "\(handle.frame.midY) \(handle.value ?? "none")"
            let middle = handle.coordinate(withNormalizedOffset: CGVector(dx: 0.5, dy: 0.5))
            middle.press(forDuration: 0.1, thenDragTo: middle.withOffset(CGVector(dx: 0, dy: which == 0 ? 50 : -30)))
            wait(1)
            print("SLIDERLAB == handle\(which) before \(before) after \(handle.frame.midY) \(handle.value ?? "none")")
        }
        shoot("slider-lab-brackets")
    }

    /// A busy phone hands the app the touch and the lift of a drag, and none
    /// of its moves: RF Power and Setup's Max Power still end at the lift.
    @MainActor
    func testADragEndsAtTheLiftWithoutItsMoves() throws {
        let app = launch("current", keyed: true, arguments: ["-NereusDropTouchMoves"])
        setup(app, "Transmit", "Power")
        let most = app.sliders["transmit.power.power"].firstMatch
        XCTAssertTrue(most.waitForExistence(timeout: 10), "no Max Power slider")
        let thumb: CGFloat = 22
        func place(_ part: CGFloat) -> XCUICoordinate {
            most.coordinate(withNormalizedOffset: CGVector(dx: (thumb / 2 + part * (most.frame.width - thumb)) / most.frame.width, dy: 0.5))
        }
        XCTAssertEqual(most.value as? String, "80%")
        place(0.8).press(forDuration: 0.1, thenDragTo: place(0.5))
        XCTAssertTrue(waitUntil { Self.number(most.value).map { abs($0 - 50) <= 3 } ?? false },
                      "Max Power is \(most.value ?? "nothing"), not where the finger lifted")
        shoot("drag-without-moves-setup")

        txPanel(app)
        let power = item(app, "txRfPower")
        XCTAssertTrue(power.waitForExistence(timeout: 10) && power.isHittable, "RF Power is not in view")
        let before = Self.number(power.value)
        power.coordinate(withNormalizedOffset: CGVector(dx: 0.6, dy: 0.5))
            .press(forDuration: 0.1, thenDragTo: power.coordinate(withNormalizedOffset: CGVector(dx: 0.35, dy: 0.5)))
        XCTAssertTrue(waitUntil { Self.number(power.value).map { $0 > 3 && $0 < 30 } ?? false },
                      "RF Power went from \(before ?? -1) to \(power.value ?? "nothing"), not to where the finger lifted")
        shoot("drag-without-moves-tx-panel")
    }

    /// The number a control's value starts with.
    private static func number(_ value: Any?) -> Double? {
        (value as? String).flatMap { Double($0.prefix { $0.isNumber || $0 == "." }) }
    }

    @MainActor
    func testAmpOnARadioWithoutOutputPins() throws {
        let app = launch("noPins")
        txPanel(app)
        show(app.buttons["txRfPowerLimit"], app, "the RF Power limit")
        ampReasonIsBesideTheLimits(app)
        XCTAssertFalse(app.buttons["txAmpPins"].isEnabled)
        XCTAssertTrue(app.buttons["txTune"].isEnabled)
        XCTAssertTrue(says(app, "This radio has no output pins for an amplifier."))
        shoot("tx-panel-amp-no-pins")
    }

    /// At a large text size the keys take two rows, three to a row, and the
    /// settings below them still show, held upright or on its side.
    @MainActor
    func testTxPanelAtLargeType() throws {
        let app = launch("current", keyed: true, textSize: "UICTContentSizeCategoryAccessibilityM")
        txPanel(app)
        keysTakeTwoRows(app)
        shoot("tx-panel-large-type")
        show(app.buttons["txRfPowerLimit"], app, "the RF Power limit")
        shoot("tx-panel-limits-large-type")
        if !pad {
            XCUIDevice.shared.orientation = .landscapeLeft
            wait(1.5)
            keysTakeTwoRows(app)
            shoot("tx-panel-large-type-sideways")
        }
    }

    @MainActor
    func testWattMeterWithNoRadio() throws {
        let app = launch("noRadio")
        setup(app, "PA", "Watt Meter")
        // The grayed row speaks as a disabled button.
        let first = app.buttons["wattMeterCorrection.160m"]
        show(first, app, "the 160m correction", up: true)
        XCTAssertFalse(first.isEnabled)
        XCTAssertTrue(says(app, "Connect to a radio to change this."))
        shoot("setup-watt-meter-no-radio")
        txPanel(app)
        show(item(app, "txAmpPinsReason"), app, "why AMP is grayed out")
        XCTAssertFalse(app.buttons["txAmpPins"].isEnabled)
        XCTAssertTrue(says(app, "Connect to a radio to switch the amplifier pins."))
        shoot("tx-panel-amp-no-radio")
    }

    @MainActor
    func testScreensOnAnOlderCore() throws {
        let app = launch("older")

        tab(app, "Modes")
        let type = app.buttons["modesApfType2"]
        show(type, app, "APF type")
        XCTAssertFalse(type.isEnabled)
        show(item(app, "modesApfGain"), app, "APF gain")
        XCTAssertFalse(item(app, "modesApfGain").isEnabled)
        XCTAssertFalse(item(app, "modesApfBandwidth").isEnabled)
        XCTAssertTrue(says(app, "This Core does not have these CW peak filter settings."))
        shoot("modes-cw-peak-filter-older-core")
        let anf = app.buttons["modesANFSettings"]
        show(anf, app, "ANF settings")
        XCTAssertFalse(anf.isEnabled)
        XCTAssertTrue(says(app, "This Core does not have these ANF settings."))
        shoot("modes-anf-settings-older-core")
        let preamp = app.buttons["modesRx1Preamp"]
        show(preamp, app, "RX1 preamp")
        XCTAssertFalse(preamp.isEnabled)
        XCTAssertTrue(says(app, "Update the Core to change this."))
        shoot("modes-rx1-preamp-older-core")

        txPanel(app)
        show(app.buttons["txRfPowerLimit"], app, "the RF Power limit")
        XCTAssertFalse(app.buttons["txRfPowerLimit"].isEnabled)
        XCTAssertTrue(says(app, "This Core cannot set power limits for this app."))
        ampReasonIsBesideTheLimits(app)
        shoot("tx-panel-limits-older-core")
        XCTAssertFalse(app.buttons["txAmpPins"].isEnabled)
        show(item(app, "txAmpPinsReason"), app, "why AMP is grayed out")
        XCTAssertTrue(says(app, "This Core cannot switch amplifier pins for this app."))
        shoot("tx-panel-amp-older-core")

        tools(app)
        open(app, "tools.spotHub")
        let freedv = app.buttons["spotHub.freeDv"]
        XCTAssertTrue(freedv.waitForExistence(timeout: 10))
        XCTAssertFalse(freedv.isEnabled)
        shoot("spot-hub-older-core")

        setup(app, "DSP", "NR/ANF")
        show(app.staticTexts["Automatic Notch Filter"], app, "Setup's ANF rows", up: true)
        shoot("setup-dsp-anf-older-core")
        setup(app, "PA", "Watt Meter")
        // The grayed row speaks as a disabled button.
        let first = app.buttons["wattMeterCorrection.160m"]
        show(first, app, "the 160m correction", up: true)
        XCTAssertFalse(first.isEnabled)
        XCTAssertEqual(first.value as? String, "1.00")
        XCTAssertTrue(says(app, "This Core does not have a watt meter correction for each band."))
        shoot("setup-watt-meter-older-core")
        setup(app, "PA", "PA Gain")
        paGainCalibration(app, "setup-pa-gain-calibration-older-core")
        setup(app, "Transmit", "Power")
        show(app.switches["pulsedTune.on"], app, "Pulsed tune", up: true)
        XCTAssertFalse(app.switches["pulsedTune.on"].isEnabled)
        XCTAssertTrue(says(app, "This Core cannot pulse TUNE for this app."))
        shoot("setup-pulsed-tune-older-core")
        show(item(app, "powerLimits.reason"), app, "Power Limits", up: true)
        XCTAssertFalse(app.buttons["powerLimits.rfPower.160m"].isEnabled)
        XCTAssertTrue(says(app, "This Core cannot set power limits for this app."))
        shoot("setup-power-limits-older-core")
    }

    // MARK: Going places

    @MainActor
    private func launch(_ state: String, keyed: Bool = false, textSize: String? = nil,
                        arguments: [String] = []) -> XCUIApplication {
        XCUIDevice.shared.orientation = pad ? .landscapeLeft : .portrait
        let app = XCUIApplication()
        app.launchArguments = ["-NereusShowBand", "-NereusFlagsOnBand"] + (keyed ? ["-NereusKeyedFixture"] : [])
            + (textSize.map { ["-UIPreferredContentSizeCategoryName", $0] } ?? []) + arguments
        let root = URL(fileURLWithPath: #filePath)
            .deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent()
        app.launchEnvironment["NEREUS_UITEST_CATALOGUE"] = root
            .appendingPathComponent("tests/data/link/v1/sessions/catalog-anan-g2.json").path
        app.launchEnvironment["NEREUS_UITEST_TOUR"] = state
        app.launchEnvironment["NEREUS_UITEST_TOUR_SETUP"] = root.appendingPathComponent("resources/setup").path
        app.launchFresh()
        return app
    }

    @MainActor
    private var pad: Bool { UIDevice.current.userInterfaceIdiom == .pad }

    @MainActor
    private func item(_ app: XCUIApplication, _ id: String) -> XCUIElement {
        app.descendants(matching: .any)[id].firstMatch
    }

    @MainActor
    private func tab(_ app: XCUIApplication, _ name: String) {
        let button = app.otherElements["Sections"].buttons[name]
        XCTAssertTrue(button.waitForExistence(timeout: 30), "no \(name) tab")
        button.tap()
        wait(0.5)
    }

    @MainActor
    private func open(_ app: XCUIApplication, _ id: String) {
        let row = app.buttons[id].firstMatch
        XCTAssertTrue(row.waitForExistence(timeout: 10), "no row \(id)")
        show(row, app, id)
        row.tap()
        wait(0.7)
    }

    /// The TX panel: a drawer over the band on an iPhone; on an iPad it is
    /// always in the right column.
    @MainActor
    private func txPanel(_ app: XCUIApplication) {
        tab(app, "Panadapter")
        let button = app.buttons["txPanel"]
        if button.waitForExistence(timeout: pad ? 1 : 10) {
            button.tap()
        }
        XCTAssertTrue(item(app, "txPanelDrawer").waitForExistence(timeout: 10), "no TX panel")
        wait(0.7)
    }

    /// The Tools list, back out of the page the app kept from last time.
    @MainActor
    private func tools(_ app: XCUIApplication) {
        tab(app, "Tools")
        leave(app) { app.buttons["connectBack"].firstMatch }
    }

    /// A page under Setup: the category, then the page. An iPhone goes back
    /// to Setup's list first; an iPad keeps its list beside the page.
    @MainActor
    private func setup(_ app: XCUIApplication, _ category: String, _ page: String) {
        tab(app, "Setup")
        if !pad {
            leave(app) { app.navigationBars.buttons.firstMatch }
        }
        if !app.buttons[page].firstMatch.exists {
            open(app, category)
        }
        open(app, page)
    }

    /// Taps the page's way back until there is none.
    @MainActor
    private func leave(_ app: XCUIApplication, _ back: () -> XCUIElement) {
        for _ in 0..<4 {
            let button = back()
            // Tapped by its place, read in one look that may find nothing: the
            // page can still be on its way out when the button is seen, and be
            // gone when XCTest looks again.
            guard button.exists, button.isHittable, let frame = try? button.snapshot().frame else {
                return
            }
            let window = app.windows.firstMatch
            window.coordinate(withNormalizedOffset: .zero)
                .withOffset(CGVector(dx: frame.midX - window.frame.minX, dy: frame.midY - window.frame.minY)).tap()
            wait(0.7)
        }
    }

    @MainActor
    private func paGainCalibration(_ app: XCUIApplication, _ picture: String) {
        let start = app.buttons["paGainCalibration.start"]
        show(item(app, "paGainCalibration.reason"), app, "the PA gain calibration")
        XCTAssertFalse(start.isEnabled)
        shoot(picture)
    }

    /// Types on the open pad in place of its `count` digits, and enters it.
    @MainActor
    private func type(_ digits: String, over count: Int, _ app: XCUIApplication) {
        let keys = item(app, "valuePad")
        for _ in 0..<count {
            keys.buttons["Delete"].tap()
        }
        for digit in digits {
            keys.buttons[String(digit)].tap()
        }
        app.buttons["valuePadEnter"].tap()
    }

    // MARK: Looking

    /// Scrolls until `element` can be seen, by the page's margin, so no
    /// slider under the finger moves; `up` then brings it near the top.
    @MainActor
    private func show(_ element: XCUIElement, _ app: XCUIApplication, _ name: String, up: Bool = false) {
        let window = app.windows.firstMatch.frame
        // The iPad's Setup page and applet column, and an iPhone's TX panel
        // over the band, scroll by themselves. Each look for one takes
        // seconds on a busy runner, so only a drag asks, and once.
        var foundArea: CGRect?
        func area() -> CGRect {
            if let foundArea {
                return foundArea
            }
            let ids = pad ? ["setupSplitPage", "appletColumn"] : ["txPanelDrawer"]
            let frame = ids.map { item(app, $0) }.first { $0.exists && $0.isHittable }?.frame ?? window
            foundArea = frame
            return frame
        }
        let low = window.minY + window.height * 0.72
        let high = window.minY + window.height * 0.22
        // Down the page from its middle, clear of the title bar.
        let middle = window.minY + window.height * 0.4
        var stuck = 0
        // An iPad's page glides past where the finger stops, so each time the
        // way turns round the next drag is half as long.
        var share: CGFloat = 1
        var wentDown: Bool?
        func toward(down: Bool, _ distance: CGFloat) -> CGFloat {
            if let wentDown, wentDown != down {
                share /= 2
            }
            wentDown = down
            return distance * share
        }
        // A drag that did nothing is made again from another place, and longer.
        func drag(from start: CGFloat, to: CGFloat, fling: Bool = false) {
            let from = start + (to < start ? 1 : -1) * CGFloat(stuck) * 40
            let origin = app.windows.firstMatch.coordinate(withNormalizedOffset: .zero)
            let x = area().minX - window.minX + 5
            origin.withOffset(CGVector(dx: x, dy: from - window.minY))
                .press(forDuration: 0.05, thenDragTo: origin.withOffset(CGVector(dx: x, dy: to - window.minY)),
                       withVelocity: .fast, thenHoldForDuration: fling ? 0 : 0.1)
        }
        for _ in 0..<40 {
            guard element.exists else {
                drag(from: low, to: high)
                continue
            }
            let frame = element.frame
            if frame.maxY > low + 30 {
                // Far off, the page may glide on, about 400 points.
                drag(from: low, to: max(high, low - toward(down: true, frame.maxY - low + 20)), fling: frame.maxY - low > low - high + 500)
            } else if frame.minY < high - 60 {
                drag(from: middle, to: min(low, middle + toward(down: false, high - frame.minY)))
            } else if up, frame.minY > high + 40 {
                drag(from: low, to: max(high, low - toward(down: true, frame.minY - high)))
            } else {
                return
            }
            // The page's end: it is as near as it comes. A busy simulator can
            // also miss a drag, so an element out of sight gets two more.
            if abs(element.frame.minY - frame.minY) < 4 {
                if element.isHittable {
                    return
                }
                stuck += 1
                if stuck == 3 {
                    break
                }
            } else {
                stuck = 0
            }
        }
        XCTFail("could not bring \(name) into view")
        shoot("could-not-show-" + name.replacingOccurrences(of: " ", with: "-"))
    }

    @MainActor
    private func keysTakeTwoRows(_ app: XCUIApplication) {
        let keys = ["txTune", "txAmpPins", "txMox", "txTwoTone", "txPsa"].map { app.buttons[$0] }
        show(keys[0], app, "the keys")
        // Whole, inside the panel and above the tab bar.
        let panel = item(app, pad ? "appletColumn" : "txPanelDrawer").frame.intersection(app.windows.firstMatch.frame)
        let foot = min(panel.maxY, app.otherElements["Sections"].frame.minY)
        for key in keys {
            // Nothing under the panel answers for a key over it: slice A's
            // flag did, on an iPhone held upright.
            XCTAssertTrue(key.isHittable, "\(key.label) is not on the screen")
            let frame = key.frame
            XCTAssertTrue(panel.insetBy(dx: -0.5, dy: -0.5).contains(frame) && frame.maxY <= foot + 0.5,
                          "\(key.label) at \(frame) is not whole in the panel at \(panel), whose foot is at \(foot)")
        }
        // And a finger reaches them.
        let amp = keys[1]
        for on in [true, false] {
            amp.tap()
            XCTAssertTrue(waitUntil { amp.isSelected == on }, "a tap on AMP did not turn it \(on ? "on" : "off")")
        }
        let rows = keys.map { $0.frame.midY }
        XCTAssertLessThan(abs(rows[0] - rows[2]), 10, "TUNE, AMP and MOX share the first row")
        XCTAssertLessThan(abs(rows[3] - rows[4]), 10, "2-Tone and PS-A share the second")
        XCTAssertGreaterThan(rows[3], rows[0] + 10)
    }

    /// Who holds transmit, and Take transmit under it: both whole on the
    /// screen between the keys and the RF meter, with no scrolling on an
    /// iPhone, and said once in the panel.
    @MainActor
    private func holderIsBelowTheKeys(_ app: XCUIApplication) {
        let line = item(app, "txPanelReason")
        let take = app.buttons["txTakeTransmit"]
        if pad {
            // The right column shows the TX panel only once it is scrolled to.
            show(take, app, "Take transmit")
        }
        XCTAssertTrue(line.waitForExistence(timeout: 5) && take.exists, "no line for who holds transmit")
        XCTAssertEqual(line.label, "TUNE, AMP, MOX, 2-Tone and VOX: Shack PC has the transmitter.")
        XCTAssertTrue(line.isHittable && take.isHittable && take.isEnabled)
        let foot = app.otherElements["Sections"].frame.minY
        XCTAssertLessThanOrEqual(take.frame.maxY, foot + 0.5, "Take transmit is cut off at the panel's foot")
        for key in ["txTune", "txAmpPins", "txMox", "txTwoTone", "txPsa"] {
            XCTAssertGreaterThanOrEqual(line.frame.minY, app.buttons[key].frame.maxY - 0.5, "\(key) is below the line")
        }
        XCTAssertGreaterThanOrEqual(take.frame.minY, line.frame.maxY - 0.5)
        XCTAssertLessThanOrEqual(take.frame.maxY, item(app, "txSelectedPower").frame.minY + 0.5)
        let said = item(app, "txPanelDrawer").staticTexts
            .matching(NSPredicate(format: "label CONTAINS %@", "Shack PC has the transmitter."))
        XCTAssertEqual(said.count, 1, "the panel says who holds transmit \(said.count) times")
    }

    /// Why AMP is grayed out shows with the limits on the screen, before any
    /// more scrolling, and above the panel's next group.
    @MainActor
    private func ampReasonIsBesideTheLimits(_ app: XCUIApplication) {
        let reason = item(app, "txAmpPinsReason")
        guard reason.exists else {
            XCTFail("AMP is grayed out with no reason in the panel")
            return
        }
        let limit = app.buttons["txRfPowerLimit"].frame
        XCTAssertGreaterThan(reason.frame.minY, limit.maxY)
        XCTAssertTrue(reason.isHittable, "AMP's reason is off the screen at \(reason.frame)")
        let next = item(app, "txCwSpeed")
        if next.exists {
            XCTAssertLessThan(reason.frame.maxY, next.frame.minY, "AMP's reason is below the CW controls")
        }
    }

    @MainActor
    private func says(_ app: XCUIApplication, _ words: String) -> Bool {
        app.staticTexts.matching(NSPredicate(format: "label CONTAINS %@", words)).firstMatch.waitForExistence(timeout: 5)
    }

    @MainActor
    private func wait(_ seconds: TimeInterval) {
        RunLoop.current.run(until: Date().addingTimeInterval(seconds))
    }

    @MainActor
    private func waitUntil(_ condition: () -> Bool) -> Bool {
        let deadline = Date().addingTimeInterval(10)
        while Date() < deadline {
            if condition() {
                return true
            }
            wait(0.2)
        }
        return condition()
    }

    @MainActor
    private func shoot(_ name: String) {
        wait(0.3)
        let picture = XCTAttachment(screenshot: XCUIScreen.main.screenshot())
        picture.name = "release-\(pad ? "ipad" : "iphone")-\(name)"
        picture.lifetime = .keepAlways
        add(picture)
    }
}
