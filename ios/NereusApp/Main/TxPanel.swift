// NereusSDR for iOS: the TX panel: RF and tune power, TUNE and MOX, the amp's and tuner's OPERATE, the tuner's antennas, mic level and gain, PROC, VOX and MON
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// 2026-10-26: CW transmit, the CW rows in CW: speed, pitch, break-in and its
//             delay, the sidetone and its level (R-CW-50). J.J. Boyd (KG4VCF),
//             AI-assisted via Claude Code.
// 2026-10-27: CW transmit final fix wave F2: QSK greyed with the Core's
//             reason; VOX, its level and delay, LEV, EQ and CFC greyed in CW
//             with the desktop's words. J.J. Boyd (KG4VCF), AI-assisted via
//             Claude Code.
// 2026-12-26: Who holds transmit, and Take transmit, stand just below the keys
//             while another device holds it. J.J. Boyd (KG4VCF), AI-assisted
//             via Claude Code.
// 2026-12-23: Transverters (VHF0-VHF13): TUNE, MOX, 2-Tone and VOX greyed on a
//   receive-only one, with one line that says so. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

import Foundation
import NereusLink
import NereusModels
import SwiftUI

/// The approved quick controls share their live values and writes with Modes.
/// Settings and the four key actions stay pinned above the scrolling groups.
struct TxPanel: View {
    @ObservedObject var transmit: TransmitModel
    @ObservedObject var accessories: AccessoriesModel
    /// The mic level meter's own level before keying.
    let micLevel: LiveMicLevel
    /// Mic Gain's value, range and write, shared with the Modes tab's row.
    @ObservedObject var modes: ModesTabModel
    let meters: StationCatalog.Meters?
    /// Opens the Radio tab, where an amplifier or tuner is set up.
    var openRadio: () -> Void = {}
    /// The panel's width; nil fills the width it is given (the iPad's
    /// applet column and front panel).
    var width: CGFloat? = TxPanel.width
    /// The panel scrolls itself and shows its own number pad; in the iPad's
    /// applet column the column does both.
    var scrolls = true
    /// The AM Mod Monitor, below the usual controls while the transmitting
    /// slice is in AM, SAM or DSB (D102).
    var modMonitor: ModMonitorModel?
    /// The SSB Mod Monitor, in the same place while the transmitting slice
    /// is in USB or LSB.
    var ssbModMonitor: SsbModMonitorModel? = nil
    /// Take transmit, under the holder's line below the keys while another
    /// device holds transmit, as the desktop's TX applet offers it.
    var take: TransmitTakeModel? = nil

    /// The visible route to the full Transmit section in Modes.
    var openSettings: () -> Void = {}
    @State private var timingOpen = false
    @State var profileOwner = UUID()
    @Environment(\.dynamicTypeSize) private var textSize

    static let width: CGFloat = 300

    var body: some View {
        Group {
            if scrolls {
                VStack(alignment: .leading, spacing: 0) {
                    pinnedControls
                    ScrollView { content }
                        .overlay { ValuePadLayer(pad: transmit.pad) }
                }
            } else {
                // The iPad column owns the ScrollView. Its TX section pins
                // the same header when the operator scrolls through TX.
                LazyVStack(alignment: .leading, spacing: 0, pinnedViews: [.sectionHeaders]) {
                    Section {
                        content
                    } header: {
                        pinnedControls
                    }
                }
            }
        }
        .frame(width: width)
        .frame(maxWidth: width == nil ? .infinity : nil, maxHeight: scrolls ? .infinity : nil, alignment: .top)
        .background(ChromeColours.panel)
        .environment(\.panelButtonHeight, 44)
        .environment(\.panelSliderHeight, 44)
        .environment(\.panelTextScale, textSize.isAccessibilitySize ? 1.5 : 1)
        .accessibilityElement(children: .contain)
        .accessibilityLabel("TX panel")
        .accessibilityIdentifier("txPanelDrawer")
        .background {
            if let flow = transmit.profileFlow { TxProfileSurfaceQuestion(flow: flow, owner: profileOwner, identifier: "txProfile") }
        }
    }

    private var pinnedControls: some View {
        VStack(alignment: .leading, spacing: 0) {
            title
            VStack(alignment: .leading, spacing: 9) {
                keyControls
                if let reason = transmit.receiveOnlyReason {
                    note("TUNE, MOX, 2-Tone and VOX: " + reason)
                        .accessibilityIdentifier("txReceiveOnlyReason")
                }
            }
            .padding(10)
        }
        .background(ChromeColours.panel)
    }

    private var content: some View {
        VStack(alignment: .leading, spacing: 9) {
            // Another device holds transmit: who, and Take transmit, just
            // below the keys they gray out (JJ, 2026-12-26). They scroll with
            // the settings: pinned with the keys they would leave those no
            // room on a phone held sideways.
            if Self.heldByAnother(transmit) {
                transmitReason
            }
            caption("RF")
            HStack(spacing: 6) {
                LinearGauge(scale: .selectedPower(transmit.meterRule, meter: meters?.rfPower),
                            value: transmit.meterRule.forwardW, readout: MeterReadout.power(transmit.meterRule.forwardW))
                    .accessibilityIdentifier("txSelectedPower")
                if transmit.meterRule.amplifying && (transmit.report.keyed || transmit.coreOnAir || transmit.ptt.transmitting) {
                    Text("DRIVE " + MeterReadout.power(transmit.meterRule.driveW))
                        .font(.system(size: 9, design: .monospaced))
                        .foregroundStyle(ChromeColours.textFaint)
                        .accessibilityIdentifier("txDrivePower")
                }
            }
            TxSwrGauge(transmit: transmit, meters: meters)
            // Each radio's own range and readout, from the Core's catalogue
            // (on a Hermes Lite 2, drive in dB as its desktop shows it).
            PanelSliderRow(label: "RF Power", value: transmit.rfPower,
                           range: transmit.powerControl.range, accessibility: "RF power",
                           format: transmit.powerControl.text,
                           greyed: !transmit.settingsEditable(1) || transmit.rfPowerSourceReason != nil,
                           notConfirmed: transmit.isUnconfirmed("power"),
                           limit: transmit.limitInForce(.rfPower)) { transmit.setRfPower($0) }
                .accessibilityIdentifier("txRfPower")
                .accessibilityHint(transmit.rfPowerSourceReason ?? "")
            PanelSliderRow(label: "Tune Pwr", value: transmit.tunePower,
                           range: transmit.tuneControl.range, accessibility: "Tune power",
                           format: transmit.tuneControl.text,
                           greyed: !(transmit.settingsEditable(2) && transmit.tunePowerAvailable)
                               || transmit.tunePowerSourceReason != nil,
                           notConfirmed: transmit.isUnconfirmed("tunePowerForTxBand"),
                           limit: transmit.limitInForce(.tune)) { transmit.setTunePower($0) }
                .accessibilityIdentifier("txTunePower")
                .accessibilityHint(transmit.tunePowerSourceReason ?? "")
            // The most each sends on the transmit band: the desktop's
            // right-click menu, in the open here.
            PowerLimitRow(transmit: transmit)
            if let reason = transmit.powerLimitRowReason, transmit.settingsReason(1) == nil || reason == PowerLimits.olderCoreText {
                note("Limit: " + reason)
                    .accessibilityIdentifier("txPowerLimitReason")
            } else if transmit.powerLimitRowReason == nil, let reason = transmit.powerLimitsReason(.tune) {
                note("Tune limit: " + reason)
                    .accessibilityIdentifier("txTuneLimitReason")
            }
            if let reason = transmit.settingsReason(1) {
                note("RF Power, Tune Pwr, TX filter and the settings below: " + reason)
                    .accessibilityIdentifier("txSettingsReason")
            }
            // The drive sources the desktop's Setup chose (its TX applet's
            // drive source gate): the slider TUNE or the two-tone test is
            // not using is greyed, with why.
            if let reason = transmit.rfPowerSourceReason {
                note("RF Power: " + reason)
                    .accessibilityIdentifier("txRfPowerSourceReason")
            }
            if transmit.tunePowerAvailable, let reason = transmit.tunePowerSourceReason {
                note("Tune Pwr: " + reason)
                    .accessibilityIdentifier("txTunePowerSourceReason")
            }
            if let reason = transmit.twoToneReason, reason != transmit.receiveOnlyReason {
                note("2-Tone: " + reason)
                    .accessibilityIdentifier("twoToneReason")
            }
            if let reason = transmit.psaReason, !transmit.psa {
                note("PS-A: " + reason)
                    .accessibilityIdentifier("txPsaReason")
            }
            // Beside the keys' other reasons, so it is found without a scroll.
            // While the radio is on the air AMP's wait stands with the notes
            // below instead: a line here would move the controls under it at
            // each key.
            // A calibration's reason shows while its device holds transmit too.
            if let reason = transmit.ampPinsBlocked,
               transmit.permitted || reason == TransmitModel.ampPinsCalibratingText {
                note("AMP: " + reason)
                    .accessibilityIdentifier("txAmpPinsReason")
            }
            if transmit.inCw {
                // CW (R-CW-50): the operator's keyer controls, as the
                // desktop's CW page; greyed with the update note on a Core
                // that does not let this phone change them.
                caption("CW")
                CwTransmitRows(transmit: transmit, identifierPrefix: "tx")
            }
            if ampConfigured || tunerConfigured {
                caption("Equipment")
                if ampConfigured { ampRow }
                if tunerConfigured { tunerRow }
            }
            caption("Audio")
            MicLevelGauge(transmit: transmit, level: micLevel, liveText: LiveMicLevel.liveInTxPanelText)
            // Mic Gain directly under the mic level meter, as on the
            // desktop's Phone/CW applet (JJ, 2026-09-30).
            MicGainRow(model: modes, transmit: transmit, identifier: "txMicGain")
            // The seven transmit stage readings, directly under Mic level
            // and above PROC, VOX and MON (JJ, 2026-09-28).
            TxStageMeters(transmit: transmit)
            caption("Voice")
            voiceRows
            AntiVoxReasons(transmit: transmit)
            caption("Processing")
            grid(columns: textSize.isAccessibilitySize ? 2 : 4) {
                PanelButton(label: "PROC", lit: transmit.proc, style: .dsp, disabled: !chainEditable) {
                    transmit.toggleProc()
                }
                .accessibilityIdentifier("txProc")
                // In CW the radio's keyer makes the signal: LEV, EQ and CFC
                // are greyed with the desktop's words (TxApplet's CW layer).
                PanelButton(label: "LEV", lit: modes.leveler == true, style: .dsp,
                            disabled: !chainEditable || modes.leveler == nil || transmit.inCw) { modes.toggleLeveler() }
                    .accessibilityLabel("Leveler")
                    .accessibilityHint(transmit.cwNotUsedReason ?? "")
                    .accessibilityIdentifier("txLeveler")
                PanelButton(label: "EQ", lit: modes.eq == true, style: .dsp,
                            disabled: !chainEditable || modes.eq == nil || transmit.inCw) { modes.toggleEq() }
                    .accessibilityHint(transmit.cwNotUsedReason ?? "")
                    .accessibilityIdentifier("txEq")
                PanelButton(label: "CFC", lit: modes.cfc == true, style: .dsp,
                            disabled: !chainEditable || modes.cfc == nil || transmit.inCw) { modes.toggleCfc() }
                    .accessibilityHint(transmit.cwNotUsedReason ?? "")
                    .accessibilityIdentifier("txCfc")
                PanelButton(label: "DEXP", lit: transmit.dexp == true, style: .dsp,
                            disabled: !chainEditable || transmit.dexp == nil) { transmit.toggleDexp() }
                    .accessibilityLabel("Downward expander")
                    .accessibilityIdentifier("txDexp")
                PanelButton(label: "MON", lit: transmit.mon, style: .dsp, disabled: transmit.monReason != nil) {
                    transmit.toggleMon()
                }
                .accessibilityHint(transmit.monReason ?? "")
                .accessibilityIdentifier("txMon")
            }
            caption("Profile")
            profileRow
            PanelSliderRow(label: "AM carrier", value: transmit.amCarrier,
                           range: TransmitModel.amCarrierRange,
                           accessibility: "AM carrier level", format: { "\(Int($0.rounded()))%" },
                           greyed: !chainEditable, notConfirmed: transmit.isUnconfirmed("amCarrierLevel")) {
                transmit.setAmCarrier($0)
            }
            if let reason = transmit.inhibitReason {
                // Shown while the radio holds transmit off; a key already on
                // stays lit so this phone can let it go.
                note("TUNE and MOX: " + reason)
                    .accessibilityIdentifier("txInhibitReason")
            }
            if transmit.permitted {
                let amp = transmit.ampPinsNotes
                if let about = amp.about {
                    note("AMP: " + about)
                        .accessibilityIdentifier("txAmpPinsAbout")
                }
                if transmit.ampPinsBlocked == nil, let reason = amp.reason {
                    note("AMP: " + reason)
                        .accessibilityIdentifier("txAmpPinsReason")
                }
            }
            if let reason = transmit.cwNotUsedReason {
                note("VOX, LEV, EQ and CFC: " + reason)
                    .accessibilityIdentifier("txCwNotUsedReason")
            } else if let reason = Self.voxReason(transmit), reason != holderReason, reason != transmit.receiveOnlyReason {
                note("VOX: " + reason)
                    .accessibilityIdentifier("txVoxReason")
            }
            if let reason = transmit.monReason {
                note("MON: " + reason)
                    .accessibilityIdentifier("txMonReason")
            }
            if !transmit.tunePowerAvailable {
                note("Tune Pwr: " + TransmitModel.tunePowerOlderCoreText)
            }
            if !Self.heldByAnother(transmit) {
                transmitReason
            }
            if let reason = transmit.profileFlow?.problem(for: profileOwner) {
                note(reason).accessibilityIdentifier("txPanelProfileNote")
            }
            if let reason = transmit.note {
                note(reason)
                    .accessibilityIdentifier("txPanelNote")
            }
            if let modMonitor {
                ModMonitorSlot(model: modMonitor, transmit: transmit)
                    .padding(.horizontal, -10)
            }
            if let ssbModMonitor {
                SsbModMonitorSlot(model: ssbModMonitor, transmit: transmit)
                    .padding(.horizontal, -10)
            }
        }
        .padding(10)
    }

    private var keyControls: some View {
        // Two rows at a large text size, never three: on a phone held sideways
        // a third left the settings below no room to scroll in.
        grid(columns: textSize.isAccessibilitySize ? 3 : 5) {
            // One key at a time: TUNE waits while PTT is keyed, MOX while TUNE is on.
            PanelButton(label: PulsedTune.tuneLabel(tuning: transmit.ptt.tuning, pulsing: transmit.tunePulsing),
                        lit: transmit.ptt.tuning, style: .red,
                        disabled: !keys || transmit.ptt.pttKeyed || transmit.ptt.twoTone
                            || transmit.ptt.tunerTuning
                            || (keyReason != nil && !transmit.ptt.tuning)) {
                transmit.toggleTune()
            }
            .accessibilityHint(keyReason ?? "")
            .accessibilityIdentifier("txTune")
            // AMP, beside TUNE as on the desktop: the output pins ticked for
            // an amplifier may switch. It keys nothing, and stays amber
            // while it is on and the radio is on the air.
            PanelButton(label: "AMP", lit: transmit.ampPinsOn, style: .amber,
                        disabled: transmit.ampPinsReason != nil, litWhileDisabled: true) {
                transmit.toggleAmpPins()
            }
            .accessibilityLabel("Amplifier pins")
            .accessibilityHint(transmit.ampPinsReason ?? TransmitModel.ampPinsText)
            .accessibilityIdentifier("txAmpPins")
            PanelButton(label: "MOX", lit: transmit.ptt.pttKeyed, style: .red,
                        disabled: !keys || transmit.ptt.tuning || transmit.ptt.twoTone
                            || transmit.ptt.tunerTuning
                            || (keyReason != nil && !transmit.ptt.pttKeyed)) {
                transmit.tapPtt()
            }
            .accessibilityHint(keyReason ?? "")
            .accessibilityIdentifier("txMox")
            // 2-Tone keys the two-tone test, one key at a time as TUNE (M6).
            PanelButton(label: "2-Tone", lit: transmit.ptt.twoTone || transmit.twoToneOn, style: .red,
                        disabled: !keys || transmit.ptt.pttKeyed || transmit.ptt.tuning
                            || transmit.ptt.tunerTuning || transmit.twoToneReason != nil) {
                transmit.toggleTwoTone()
            }
            .accessibilityLabel("Two-tone test")
            .accessibilityHint(transmit.twoToneReason ?? "")
            .accessibilityIdentifier("txTwoTone")
            // PS-A: PureSignal's automatic calibration (M7).
            PanelButton(label: "PS-A", lit: transmit.psa, style: .dsp,
                        disabled: transmit.psa ? !transmit.psaVerbsOffered : transmit.psaReason != nil) {
                transmit.togglePsa()
            }
            .accessibilityLabel("PureSignal automatic calibration")
            .accessibilityHint(transmit.psaReason ?? "")
            .accessibilityIdentifier("txPsa")
        }
    }

    /// Why this phone may not transmit, and Take transmit under it where
    /// that is the fix.
    @ViewBuilder
    private var transmitReason: some View {
        if !transmit.offered {
            note(TransmitModel.noRemoteTransmitText)
                .accessibilityIdentifier("txPanelReason")
        } else if let reason = transmit.permission?.reason, !transmit.permitted {
            Text("TUNE, AMP, MOX, 2-Tone and VOX: " + reason)
                .font(.system(size: textSize.isAccessibilitySize ? 18 : 11))
                .foregroundStyle(ChromeColours.textFaint)
                .fixedSize(horizontal: false, vertical: true)
                .accessibilityIdentifier("txPanelReason")
        }
        if let take, Self.offersTake(transmit) {
            TakeTransmitButton(take: take, identifier: "txTakeTransmit")
                .padding(.top, 6)
        }
    }

    /// Another device holds transmit, by the Core's report or its refusal.
    static func heldByAnother(_ transmit: TransmitModel) -> Bool {
        transmit.offered && (transmit.report.heldElsewhere
            || (!transmit.permitted
                && TransmitTakeModel.holderRefusalCodes.contains(transmit.permission?.code ?? "")))
    }

    /// The reason below the keys while another device holds transmit. It
    /// names VOX and TUNE, so their own lines do not say it again.
    private var holderReason: String? {
        Self.heldByAnother(transmit) && !transmit.permitted ? transmit.permission?.reason : nil
    }

    /// Take transmit shows under the holder's line: another device holds
    /// transmit, or the Core's reason this phone may not transmit offers it.
    static func offersTake(_ transmit: TransmitModel) -> Bool {
        transmit.offered && (transmit.report.heldElsewhere
            || (!transmit.permitted && transmit.permission?.fix == TxRefusalInfo.takeTransmit))
    }

    /// Why TUNE and MOX may not start: a receive-only transverter, or the
    /// radio's transmit inhibit.
    private var keyReason: String? {
        transmit.receiveOnlyReason ?? transmit.inhibitReason
    }

    /// The version 2 settings (PROC, DEXP, VOX level and delay, AM carrier) may change.
    private var chainEditable: Bool {
        transmit.settingsEditable(2)
    }

    /// TUNE, MOX and 2-Tone may key: the Core lets this phone transmit.
    private var keys: Bool {
        transmit.permitted || transmit.ptt.transmitting
    }

    /// Why VOX cannot be armed: it keys, so it needs this phone's transmit
    /// permission, and its microphone line to the Core.
    static func voxReason(_ transmit: TransmitModel) -> String? {
        if let reason = transmit.cwNotUsedReason {
            return reason
        }
        if !transmit.offered {
            return TransmitModel.noRemoteTransmitText
        }
        if !transmit.permitted {
            return transmit.permission?.reason ?? TransmitModel.noRemoteTransmitText
        }
        if let reason = transmit.receiveOnlyReason {
            return reason
        }
        return transmit.microphoneLine ? nil : TransmitModel.voxNeedsMicrophone
    }

    /// The TX profile (I12): the Core's profiles in its order, the active
    /// one ticked; a pick asks the Core (`txProfile.select`).
    private var profileRow: some View {
        let editable = transmit.settingsEditable(3) && transmit.profileSelectionReason == nil && transmit.profileFlow?.busy != true && !transmit.profiles.isEmpty
        return VStack(alignment: .leading, spacing: 4) {
            HStack(spacing: 8) {
                Text("Profile")
                    .font(.system(size: 11))
                    .foregroundStyle(ChromeColours.textDim)
                    .frame(width: 62, alignment: .leading)
                Menu {
                    ForEach(transmit.profiles, id: \.self) { name in
                        Button {
                            transmit.selectProfile(name, owner: profileOwner)
                        } label: {
                            if name == transmit.activeProfile {
                                Label(name, systemImage: "checkmark")
                            } else {
                                Text(name)
                            }
                        }
                    }
                } label: {
                    HStack(spacing: 4) {
                        Text(transmit.activeProfile ?? "\u{2013}")
                            .font(.system(size: textSize.isAccessibilitySize ? 18 : 12, weight: .semibold))
                            .lineLimit(1)
                        Spacer(minLength: 0)
                        Image(systemName: "chevron.up.chevron.down")
                            .font(.system(size: 10, weight: .semibold))
                    }
                    .foregroundStyle(editable ? ChromeColours.text : ChromeColours.buttonOffText)
                    .padding(.horizontal, 8)
                    .frame(maxWidth: .infinity, minHeight: 44)
                    .background(editable ? ChromeColours.button : ChromeColours.buttonOff,
                                in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                    .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
                        .strokeBorder(editable ? ChromeColours.buttonBorder : ChromeColours.buttonOffBorder, lineWidth: 1))
                }
                .disabled(!editable)
                .accessibilityLabel("TX profile")
                .accessibilityValue(transmit.activeProfile ?? "")
                .accessibilityIdentifier("txProfile")
            }
            if let reason = transmit.settingsReason(3), transmit.settingsReason(1) == nil {
                note("Profile: " + reason)
            }
        }
    }

    /// The amplifier's row: the Core's Power Genius or RF-Kit, or greyed as not set up.
    @ViewBuilder
    private var ampRow: some View {
        if let amp = transmit.amp {
            let device: AccessoriesModel.Device = amp.kind == .rfKit ? .rfKit : .powerGenius
            accessoryRow(amp, available: transmit.ampOperateAvailable && accessories.switchReason(device) == nil) {
                transmit.setAmpOperate(!amp.operate)
            }
            if device == .powerGenius { powerGeniusReadouts }
            if let reason = accessories.switchReason(device) { note(reason) }
            else if !transmit.ampOperateAvailable { note(TransmitModel.ampOlderCoreText) }
            // The Core's warning while the Power Genius is over its output limit.
            if let alert = accessories.powerCapAlert {
                AccessoryChrome.Alert(text: alert)
                    .accessibilityIdentifier("txPowerCapAlert")
            }
        } else if let device = configuredAmp {
            blockedAccessory(device)
            if device == .powerGenius { powerGeniusReadouts }
        }
    }

    /// The tuner's row: the Core's Tuner Genius, or greyed as not set up.
    @ViewBuilder
    private var tunerRow: some View {
        if let tuner = transmit.tuner {
            accessoryRow(tuner, available: transmit.tunerOperateAvailable && accessories.switchReason(.tunerGenius) == nil,
                         tuneButton: true) {
                transmit.setTunerOperate(!tuner.operate)
            }
            tunerGeniusReadouts
            // The tuner's TUNE keys through the PTT (tx.tunerTune); greyed, its reason.
            if let reason = transmit.tunerTuneReason, reason != holderReason {
                note("Tuner TUNE: " + reason)
                    .accessibilityIdentifier("tunerTuneReason")
            }
            if let reason = accessories.switchReason(.tunerGenius) { note(reason) }
            else if !transmit.tunerOperateAvailable { note(TransmitModel.tunerOlderCoreText) }
            // Its three antennas, as on the Tuner Genius page, and the Core's
            // words when it refuses one.
            if let tunerGenius = accessories.tunerGenius, tunerGenius.hasAntennaSwitch {
                TunerAntennaRow(model: accessories, tuner: tunerGenius, identifierPrefix: "txTunerAntenna")
                if let refusal = accessories.notes[.tunerGenius] {
                    AccessoryChrome.Refusal(text: refusal) { accessories.dismissNote(.tunerGenius) }
                        .accessibilityIdentifier("txTunerRefusal")
                }
            }
        } else {
            blockedAccessory(.tunerGenius)
            tunerGeniusReadouts
            if let tuner = accessories.tunerGenius, tuner.hasAntennaSwitch {
                TunerAntennaRow(model: accessories, tuner: tuner, identifierPrefix: "txTunerAntenna")
            }
        }
    }

    private var powerGeniusReadouts: some View {
        let readings = accessories.powerGeniusReadings
        // Existing PGXL page meters: PowerGeniusPage.swift:42-45; desktop AmpApplet.cpp:95-145.
        return VStack(alignment: .leading, spacing: 4) {
            accessoryGauge(.ampPower, value: readings.forwardW, text: TxAccessoryReadoutText.power(readings.forwardW), device: "PGXL", id: "txPgxlPower")
            accessoryGauge(.ampSwr, value: readings.swr, text: TxAccessoryReadoutText.swr(readings.swr), device: "PGXL", id: "txPgxlSwr")
            accessoryGauge(.ampTemperature, value: readings.temperatureC, text: TxAccessoryReadoutText.temperature(readings.temperatureC), device: "PGXL", id: "txPgxlTemperature")
        }
    }

    private var tunerGeniusReadouts: some View {
        let readings = accessories.tunerGeniusReadings
        let amplifying = transmit.meterRule.amplifying
        // The control may be normalized or in dB; only its catalogue W readout is watts.
        let shown = transmit.powerControl.shown
        let radioWatts = shown?.unit == "W" ? shown?.max ?? 0 : 0
        return VStack(alignment: .leading, spacing: 4) {
            accessoryGauge(TxAccessoryMeterScale.tunerPower(maxWatts: radioWatts, amplifying: amplifying),
                           value: readings.forwardW, text: TxAccessoryReadoutText.power(readings.forwardW), device: "TGXL", id: "txTgxlPower")
            accessoryGauge(TxAccessoryMeterScale.tunerSwr, value: readings.swr,
                           text: TxAccessoryReadoutText.swr(readings.swr), device: "TGXL", id: "txTgxlSwr")
            // The page's read-only meter; its +/- command buttons are separate (TunerGeniusPage.swift:97-111).
            // Desktop stacks C1/L/C2: TunerApplet.cpp:204-219; RelayBar.cpp:86-130.
            ForEach(0..<3, id: \.self) { index in
                AccessoryChrome.RelayBar(label: ["C1", "L", "C2"][index], value: readings.relays[index])
                    .accessibilityIdentifier("txTgxlRelay\(index)")
            }
        }
    }

    private func accessoryGauge(_ scale: LinearGauge.Scale, value: Double?, text: String, device: String, id: String) -> some View {
        HStack(spacing: 8) {
            LinearGauge(scale: scale, value: value).accessibilityHidden(true)
            Text(text)
                .font(.system(size: textSize.isAccessibilitySize ? 17 : 11, weight: .semibold, design: .monospaced))
                .foregroundStyle(ChromeColours.text)
                .frame(width: textSize.isAccessibilitySize ? 110 : 74, alignment: .trailing)
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(device) \(scale.title)")
        .accessibilityValue(text)
        .accessibilityIdentifier(id)
    }

    private var configuredAmp: AccessoriesModel.Device? {
        if accessories.standing(.powerGenius) == .setUp { return .powerGenius }
        if accessories.standing(.rfKit) == .setUp { return .rfKit }
        return nil
    }

    private var ampConfigured: Bool { configuredAmp != nil }
    private var tunerConfigured: Bool { accessories.standing(.tunerGenius) == .setUp }

    private func blockedAccessory(_ device: AccessoriesModel.Device) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack {
                Text(device.title).font(.system(size: 12)).foregroundStyle(ChromeColours.textDim)
                Spacer(minLength: 4)
                if device == .tunerGenius {
                    PanelButton(label: "TUNE", lit: false, style: .red, disabled: true) {}
                        .frame(width: 60)
                        .accessibilityIdentifier("tunerTune")
                }
                PanelButton(label: "OPERATE", lit: false, style: .dsp, disabled: true) {}
                    .frame(width: 96)
                    .accessibilityIdentifier(device == .tunerGenius ? "txTunerOperate" : "txAmpOperate")
            }
            if let reason = accessories.switchReason(device) { note(reason) }
        }
    }

    private var voiceRows: some View {
        VStack(alignment: .leading, spacing: 9) {
            HStack(spacing: 6) {
                PanelButton(label: "VOX", lit: transmit.vox, style: .dsp,
                            disabled: (Self.voxReason(transmit) != nil && !transmit.vox) || transmit.inCw) { transmit.toggleVox() }
                    .frame(width: textSize.isAccessibilitySize ? 90 : 76)
                    .accessibilityHint(Self.voxReason(transmit) ?? "")
                    .accessibilityIdentifier("txVox")
                PanelSliderRow(label: nil, value: transmit.voxThresholdDb, range: TransmitModel.voxThresholdRange,
                               accessibility: "VOX level", format: { "\(Int($0.rounded())) dB" },
                               greyed: !chainEditable || transmit.inCw, notConfirmed: transmit.isUnconfirmed("voxThresholdDb")) { transmit.setVoxThreshold($0) }
                    .accessibilityIdentifier("txVoxLevel")
            }
            HStack(spacing: 6) {
                PanelButton(label: "Anti-VOX", lit: transmit.antiVoxRun == true, style: .dsp,
                            disabled: !transmit.settingsEditable(1) || transmit.antiVoxRun == nil) { transmit.toggleAntiVox() }
                    .frame(width: textSize.isAccessibilitySize ? 90 : 76)
                    .accessibilityIdentifier("txAntiVox")
                PanelSliderRow(label: nil, value: transmit.antiVoxGainDb, range: TransmitModel.antiVoxGainRange,
                               accessibility: "Anti-VOX gain", format: { "\(Int($0.rounded())) dB" },
                               greyed: !transmit.settingsEditable(5), notConfirmed: transmit.isUnconfirmed("antiVoxGainDb")) { transmit.setAntiVoxGain($0) }
                    .accessibilityIdentifier("txAntiVoxGain")
            }
            Button { timingOpen.toggle() } label: {
                Label("Timing", systemImage: timingOpen ? "chevron.down" : "chevron.right")
                    .frame(maxWidth: .infinity, minHeight: 44, alignment: .leading)
                    .contentShape(Rectangle())
            }
            .buttonStyle(.plain)
            .foregroundStyle(ChromeColours.text)
            .accessibilityValue(timingOpen ? "Expanded" : "Collapsed")
            .accessibilityIdentifier("txVoiceTiming")
            if timingOpen {
                PanelSliderRow(label: "VOX delay", value: transmit.voxHangMs, range: TransmitModel.voxHangRange,
                               accessibility: "VOX delay", format: { "\(Int($0.rounded())) ms" },
                               greyed: !chainEditable || transmit.inCw, notConfirmed: transmit.isUnconfirmed("voxHangTimeMs")) { transmit.setVoxHang($0) }
                    .accessibilityIdentifier("txVoxDelay")
                PanelSliderRow(label: "Anti-VOX time", value: transmit.antiVoxTauMs, range: TransmitModel.antiVoxTimeRange,
                               accessibility: "Anti-VOX time", format: { "\(Int($0.rounded())) ms" },
                               greyed: !transmit.settingsEditable(1), notConfirmed: transmit.isUnconfirmed("antiVoxTauMs")) { transmit.setAntiVoxTime($0) }
                    .accessibilityIdentifier("txAntiVoxTime")
            }
        }
    }

    /// "On at the Core, limit 2.0." and the like.
    static func swrProtectionText(_ protection: TransmitModel.SwrProtection?) -> String {
        guard let protection else {
            return "SWR protection: not known."
        }
        guard protection.on else {
            return "SWR protection: off at the Core."
        }
        guard let limit = protection.limit else {
            return "SWR protection: on at the Core."
        }
        return "SWR protection: on at the Core, limit " + String(format: "%.1f", limit) + "."
    }

    private var title: some View {
        HStack {
            Text("TX")
                .font(.system(size: textSize.isAccessibilitySize ? 18 : 11, weight: .bold))
                .foregroundStyle(ChromeColours.icon)
            Spacer(minLength: 8)
            Button(action: openSettings) {
                Text("Settings")
                    .font(.system(size: textSize.isAccessibilitySize ? 18 : 12, weight: .semibold))
                    .frame(minWidth: 80, minHeight: 44)
                    .contentShape(Rectangle())
            }
                .buttonStyle(.plain)
                .foregroundStyle(ChromeColours.text)
                .accessibilityLabel("Transmit settings in Modes")
                .accessibilityIdentifier("txSettings")
        }
        .padding(.horizontal, 8)
        .background(ChromeColours.bar)
        .overlay(alignment: .bottom) { Rectangle().fill(ChromeColours.titleBorder).frame(height: 1) }
    }

    private func accessoryRow(_ accessory: TransmitModel.Accessory, available: Bool, tuneButton: Bool = false,
                              toggle: @escaping () -> Void) -> some View {
        HStack(spacing: 8) {
            Text(accessory.name)
                .font(.system(size: textSize.isAccessibilitySize ? 18 : 12))
                .foregroundStyle(ChromeColours.text)
                .lineLimit(1)
                .frame(maxWidth: .infinity, alignment: .leading)
            if tuneButton {
                // The Tuner Genius's autotune, a key of this phone's: lit
                // while it is on, pressable to end it (desktop TunerApplet.cpp:620-651).
                PanelButton(label: "TUNE", lit: transmit.ptt.tunerTuning, style: .red,
                            disabled: transmit.tunerTuneReason != nil) {
                    transmit.toggleTunerTune()
                }
                .frame(width: 60)
                .accessibilityLabel("Tuner TUNE")
                .accessibilityHint(transmit.tunerTuneReason ?? "")
                .accessibilityIdentifier("tunerTune")
            }
            Button(action: toggle) {
                Text(accessory.operate ? "OPERATE" : "STANDBY")
                    .font(.system(size: textSize.isAccessibilitySize ? 18 : 12, weight: .bold))
                    .foregroundStyle(accessory.operate ? .white : ChromeColours.text)
                    .frame(minWidth: 96, minHeight: 44)
                    .background(accessory.operate ? ChromeColours.operateOn : ChromeColours.operateOff,
                                in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                    .overlay(RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius)
                        .strokeBorder(accessory.operate ? ChromeColours.operateOnBorder : ChromeColours.operateOffBorder,
                                      lineWidth: 1))
            }
            .buttonStyle(.plain)
            // OPERATE follows the Core's verb for the device, not transmit
            // permission; the Core refuses it on the air with its words (D60).
            .disabled(!available)
            .opacity(available ? 1 : 0.5)
            .accessibilityLabel(accessory.name)
            .accessibilityValue(accessory.operate ? "Operate" : "Standby")
            .accessibilityIdentifier(tuneButton ? "txTunerOperate" : "txAmpOperate")
        }
    }

    private func caption(_ text: String) -> some View {
        Text(text)
            .font(.system(size: textSize.isAccessibilitySize ? 18 : 11))
            .foregroundStyle(ChromeColours.caption)
            .padding(.bottom, -4)
    }

    private func note(_ text: String) -> some View {
        Text(text)
            .font(.system(size: 11))
            .foregroundStyle(ChromeColours.textFaint)
            .fixedSize(horizontal: false, vertical: true)
    }

    private func grid(columns: Int, @ViewBuilder content: () -> some View) -> some View {
        LazyVGrid(columns: Array(repeating: GridItem(.flexible(minimum: 0), spacing: 4), count: columns), spacing: 4) {
            content()
        }
    }
}

/// The CW rows of the TX panel and the Modes tab's Transmit section, while
/// the transmit slice is in CW (R-CW-50, C13): Speed, Pitch, Break-in (Off,
/// Semi, QSK) and its Delay, and the Sidetone with its level (the monitor
/// volume, as the desktop's MON and Mon Vol in CW, C9). Each writes the
/// Core's setting; against a Core that does not take them from this phone
/// every row stays shown, greyed, with the update note beneath. Nothing
/// here keys the radio.
struct CwTransmitRows: View {
    @ObservedObject var transmit: TransmitModel
    /// The rows' accessibility identifiers start with it: "tx" or "modes".
    let identifierPrefix: String
    @Environment(\.dynamicTypeSize) private var textSize

    var body: some View {
        let editable = transmit.cwSettingsEditable
        VStack(alignment: .leading, spacing: 9) {
            PanelSliderRow(label: "Speed", value: transmit.cwSpeedWpm, range: TransmitModel.cwSpeedRange,
                           accessibility: "CW speed", format: { "\(Int($0.rounded())) WPM" },
                           greyed: !editable, notConfirmed: transmit.isUnconfirmed("cwKeyerSpeed")) {
                transmit.setCwSpeed($0)
            }
            .accessibilityIdentifier(identifierPrefix + "CwSpeed")
            PanelSliderRow(label: "Pitch", value: Double(transmit.cwPitchHz), range: TransmitModel.cwPitchRange,
                           accessibility: "CW pitch", format: { "\(Int($0.rounded())) Hz" },
                           greyed: !editable, notConfirmed: transmit.cwPitchUnconfirmed) {
                transmit.setCwPitch($0)
            }
            .accessibilityIdentifier(identifierPrefix + "CwPitch")
            HStack(spacing: 4) {
                Text("Break-in")
                    .font(.system(size: textSize.isAccessibilitySize ? 17 : 11))
                    .foregroundStyle(ChromeColours.textDim)
                    .frame(width: 62, alignment: .leading)
                ForEach(TransmitModel.cwBreakInChoices, id: \.id) { choice in
                    // QSK where the Core does not offer it: greyed with the
                    // Core's reason, never hidden.
                    PanelButton(label: choice.label, lit: transmit.cwBreakInMode == choice.id, style: .dsp,
                                disabled: !editable || transmit.cwBreakInMode == nil
                                    || transmit.cwBreakInChoiceReason(choice.id) != nil) {
                        transmit.setCwBreakInMode(choice.id)
                    }
                    .accessibilityLabel("Break-in " + choice.label)
                    .accessibilityHint(transmit.cwBreakInChoiceReason(choice.id) ?? "")
                    .accessibilityAddTraits(transmit.cwBreakInMode == choice.id ? .isSelected : [])
                    .accessibilityIdentifier(identifierPrefix + "CwBreakIn" + choice.label)
                }
            }
            PanelSliderRow(label: "Delay", value: transmit.cwBreakInDelayMs, range: TransmitModel.cwBreakInDelayRange,
                           accessibility: "CW break-in delay", format: { "\(Int($0.rounded())) ms" },
                           greyed: !editable || transmit.cwBreakInDelayReason != nil,
                           notConfirmed: transmit.isUnconfirmed("cwBreakInDelayMs")) {
                transmit.setCwBreakInDelay($0)
            }
            .accessibilityHint(transmit.cwBreakInDelayReason ?? "")
            .accessibilityIdentifier(identifierPrefix + "CwDelay")
            HStack(spacing: 6) {
                PanelButton(label: "Sidetone", lit: transmit.cwSidetone == true, style: .dsp,
                            disabled: !editable || transmit.cwSidetone == nil) {
                    transmit.toggleCwSidetone()
                }
                .frame(width: textSize.isAccessibilitySize ? 110 : 76)
                .accessibilityIdentifier(identifierPrefix + "CwSidetone")
                PanelSliderRow(label: nil, value: transmit.monitorVolume, range: TransmitModel.monitorVolumeRange,
                               accessibility: "Sidetone level", format: { "\(Int(($0 * 100).rounded()))%" },
                               greyed: !editable || transmit.cwSidetoneLevelReason != nil,
                               notConfirmed: transmit.isUnconfirmed("monitorVolume")) {
                    transmit.setCwSidetoneLevel($0)
                }
                .accessibilityHint(transmit.cwSidetoneLevelReason ?? "")
                .accessibilityIdentifier(identifierPrefix + "CwSidetoneLevel")
            }
            if let reason = transmit.cwSettingsReason {
                note("Speed, Pitch, Break-in, Delay and Sidetone: " + reason)
                    .accessibilityIdentifier(identifierPrefix + "CwReason")
            } else {
                if let reason = transmit.cwQskReason {
                    note("QSK: " + reason)
                        .accessibilityIdentifier(identifierPrefix + "CwQskReason")
                }
                if let reason = transmit.cwBreakInDelayReason {
                    note("Delay: " + reason)
                        .accessibilityIdentifier(identifierPrefix + "CwDelayReason")
                }
                if let reason = transmit.cwSidetoneLevelReason {
                    note("Sidetone level: " + reason)
                        .accessibilityIdentifier(identifierPrefix + "CwSidetoneLevelReason")
                }
            }
        }
    }

    private func note(_ text: String) -> some View {
        Text(text)
            .font(.system(size: textSize.isAccessibilitySize ? 17 : 11))
            .foregroundStyle(ChromeColours.textFaint)
            .fixedSize(horizontal: false, vertical: true)
    }
}

/// Only an actual fresh transmit sample above a known configured limit qualifies.
struct TxSwrWarning: Equatable {
    let reading: Double
    let limit: Double
    static func evaluate(_ reading: Double?, limit: Double?) -> Self? {
        guard let reading, let limit, reading.isFinite, limit.isFinite,
              reading >= 1, limit >= 1, reading > limit else { return nil }
        return Self(reading: reading, limit: limit)
    }

    var explanation: String {
        String(format: "Fresh SWR %.1f is above the configured limit %.1f. The Core does not report a power-cut event.",
               reading, limit)
    }
}

/// Onset and toast lifetime use an injected monotonic time, without warning on absence.
struct TxSwrWarningState {
    private var active = false
    private var onset: Int64?
    mutating func update(_ warning: TxSwrWarning?, nowMilliseconds: Int64) {
        if warning == nil { active = false; onset = nil }
        else if !active { active = true; onset = nowMilliseconds }
    }
    func toastVisible(nowMilliseconds: Int64) -> Bool {
        guard active, let onset else { return false }
        return nowMilliseconds >= onset && nowMilliseconds - onset < 3_000
    }
}

/// The expiry tick rereads actual receipts; it never makes a telemetry sample.
private struct TxSwrGauge: View {
    @ObservedObject var transmit: TransmitModel
    let meters: StationCatalog.Meters?
    @State private var warningState = TxSwrWarningState()
    @State private var details = false
    @Environment(\.dynamicTypeSize) private var textSize

    var body: some View {
        TimelineView(.periodic(from: .now, by: 0.25)) { _ in
            let warning = transmit.highSwr
            let now = SystemLinkClock().nowMilliseconds
            VStack(alignment: .leading, spacing: 6) {
                HStack(spacing: 6) {
                    LinearGauge(scale: .swr(meters?.swr), value: transmit.meterRule.swr, readout: MeterReadout.swr(transmit.meterRule.swr))
                    if warning != nil {
                        Button { details = true } label: {
                            Text("High SWR")
                                .font(.system(size: textSize.isAccessibilitySize ? 18 : 12, weight: .bold))
                                .foregroundStyle(ConnectChrome.warn)
                                .padding(.horizontal, 8)
                                .frame(minHeight: 44)
                                .background(ChromeColours.notice, in: RoundedRectangle(cornerRadius: WorkspacePalette.chipRadius))
                                .contentShape(Rectangle())
                        }
                            .buttonStyle(.plain)
                            .accessibilityIdentifier("txHighSwr")
                    }
                }
                if let warning, warningState.toastVisible(nowMilliseconds: now) {
                    Text(warning.explanation)
                        .font(.system(size: textSize.isAccessibilitySize ? 17 : 12))
                        .foregroundStyle(ConnectChrome.warn)
                        .fixedSize(horizontal: false, vertical: true)
                        .accessibilityIdentifier("txHighSwrToast")
                }
            }
            .onChange(of: warning, initial: true) { _, current in
                warningState.update(current, nowMilliseconds: SystemLinkClock().nowMilliseconds)
                if current == nil { details = false }
            }
            .alert("High SWR", isPresented: $details) {
                Button("Close", role: .cancel) {}
            } message: {
                Text(warning?.explanation ?? "")
            }
        }
    }
}

/// Independent minimum versions and missing fields stay visible with their reason.
struct AntiVoxReasons: View {
    @ObservedObject var transmit: TransmitModel
    @Environment(\.dynamicTypeSize) private var textSize
    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            if let run = transmit.antiVoxRunReason, run == transmit.antiVoxTimeReason {
                Text("Anti-VOX Run/Time: " + run)
            } else {
                if let run = transmit.antiVoxRunReason { Text("Anti-VOX Run: " + run) }
                if let time = transmit.antiVoxTimeReason { Text("Anti-VOX time: " + time) }
            }
            if let gain = transmit.antiVoxGainReason { Text("Anti-VOX gain: " + gain) }
        }
        .font(.system(size: textSize.isAccessibilitySize ? 17 : 11))
        .foregroundStyle(ChromeColours.textFaint)
        .fixedSize(horizontal: false, vertical: true)
        .accessibilityIdentifier("antiVoxReasons")
    }
}

/// Compact wire-unit text; absent readings never masquerade as measured zero.
enum TxAccessoryReadoutText {
    static func power(_ value: Double?) -> String { MeterReadout.power(value) }
    static func swr(_ value: Double?) -> String { MeterReadout.swr(value) }
    static func temperature(_ value: Double?) -> String { MeterReadout.temperature(value) }
    static func relay(_ value: Int64?) -> String { value.map(String.init) ?? "--" }
}

/// Desktop TGXL meter limits (src/gui/applets/TunerApplet.cpp:180-197, 884-904).
/// Unlike PGXL, TGXL has no intermediate yellow power/SWR zone or explicit tick labels.
enum TxAccessoryMeterScale {
    static func tunerPower(maxWatts: Double, amplifying: Bool) -> LinearGauge.Scale {
        let maximum: Double = amplifying ? 2000 : maxWatts > 100 ? 600 : 200
        let red: Double = amplifying ? 1500 : maxWatts > 100 ? 500 : 125
        return LinearGauge.Scale(title: "Fwd Pwr", min: 0, max: maximum, yellowFrom: red, redFrom: red, ticks: [])
    }

    static let tunerSwr = LinearGauge.Scale(title: "SWR", min: 1, max: 3, yellowFrom: 2.5, redFrom: 2.5, ticks: [])
}
