// NereusSDR for iOS: the features the app declares in its hello
// SPDX-License-Identifier: GPL-3.0-or-later WITH AdditionRef-NereusSDR-AppStore-permission
// Modification history (NereusSDR):
// 2026-10-31: Declare measured NNR load warnings without changing legacy limits.
//   J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-22: the app declares displayCodec 2 (NSDC v2).
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-24: the app declares setupDescription 30 (General's Filters page).
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-30: Declare frequency-context Roundtable version 2. J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-10-24: the app declares roundtable 1. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-26: CW transmit, the app declares remoteCw 1 and cwSettings 1
//   (R-CW-50). J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-10-28: CW v2 lease, heartbeat and retirement integration.
//   J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
// 2026-12-23: Transverters (VHF0-VHF13): the app declares transverters 1.
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-11-16: the app declares recordings 1 (recording plan Task 15).
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-25: the app declares anfTuning 1, apfShape 1,
//   wattMeterCorrection 1, powerLimits 1, pulsedTune 1, outputPins 1 and
//   paGainCalibration 1. J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-22: the app declares logbook 2 (the station logbook).
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
// 2026-12-31: the app declares hamdv 1 (the HamDV page).
//   J.J. Boyd (KG4VCF), AI-assisted via Claude Code.

/// The `features` object of the app's `hello` (link document section 6.1):
/// what the Core must know about this app before it sends capabilities.
/// Each feature the Core gates on a declaration adds its entry here, name
/// to version, when the app gains it.
///
/// `deviceAuth` 1: the app signs in with its device key (section 3.5), and
/// the Core may send it the `devices` object. The app never declares
/// `pairing`, which only a Core declares (section 3.6).
///
/// `sessionHolder` 1: the app shares a Core with other devices (the
/// several-devices design, ruling 10.1): it draws other devices' slices as
/// markers, and answers the Core's confirmations and notices. A Core reads
/// it only beside `deviceAuth`, which the app always declares.
///
/// `remoteTx` 1: the app transmits through the Core (section 18): it keys
/// with `tx.key`, `tx.unkey`, `tx.tune` and `tx.twoTone`, sends
/// `tx.keepalive` every 100 ms while its key is on or its VOX is armed, and
/// reads `txState`. A Core that is sent it at minor 11 watches the app's
/// keepalives and stops a key of the app's that goes quiet.
///
/// `setupDescription` 31: the app draws every Setup page the Core
/// describes, through description version 31 (Display's Grid & Scales,
/// 3D View and the rest of Setup > Display, Appearance's Reset all
/// colors, then the pages versions 13 to 24 add: 17 the Alex-1 low-pass
/// rows, 18 the HL2 clock rows, 19 the CFC band editor, 20 the PA
/// profile rows' on-air state, 21 the TCI Forget row's dependency, 22
/// the RX buffer rows' on-air state, 23 Calibration's Rx1 6m LNA row and
/// 24 Audio > TX Input's Line In Gain in 1.5 dB steps and the Saturn G2's
/// Mic Tip-Ring row, 25 Audio > Outputs' radio speaker rows and TX Input
/// retitled Microphone, 26 Waterfall Defaults' level rows gated on
/// Clarity, Use spectrum min/max and AGC, 27 Appearance's Trace Color row
/// beside Fill Color, 28 Spectrum Defaults' Sizing row with the Size and
/// Hz/bin Target rows it gates, and the two averaging times from 1 ms,
/// 29 the regrouped Display pages, 30 General's Filters page with Limit
/// filter edges to sidebands, 31 Display’s RX Passband toggle), and sends each control to its owner
/// (the Setup description contract); the Core sends the `setup` object
/// and projects each category to this version. A Core that offers less
/// is read at its own version; rows it cannot run on a phone stay greyed
/// with a plain reason.
///
/// `cfcProfile` 1: the app's CFC band editor reads `transmit.cfcProfile`
/// and sends `cfc.setProfile` with the whole profile and the revision it
/// was edited from.
///
/// `paProfiles` 1: the app's PA Gain page reads the Core's profile bank
/// through `paProfiles` and sends the nine `paProfile` lifecycle and cell
/// commands. The Core then sends `paProfileVersion` and, at 1, the
/// `PaProfilesFacade` object. Values and row availability come from the Core.
///
/// `settingsHygiene` 2: the app's Settings Validation panel sends
/// `station.validateSettings`, `station.repairSettings` and
/// `station.forgetSettings` with the connected radio's address and reads
/// their bounded answer; the Core then sends `settingsHygieneVersion`. At
/// 1 the Core has no repair, and its greyed Reset is shown as it words it.
///
/// `radioAntennaRows` 2: the app's per-band antenna tables send
/// `setAlexTxAntennaForRadio` and `setAlexRxAntennaForRadio` with the
/// connected radio's address; the Core then sends `radioAntennaRowsVersion`.
/// At 2 a band's receive-only value is the checkbox sum 0 to 5 (XVTR with
/// the first or second receive-only input is 4 or 5); at 1 it is 0 to 3.
///
/// `vax` 1: the app's VAX Audio page shows the VAX channels of the
/// computer the Core runs on; the Core then sends `vaxVersion` and, at 1,
/// the `vax` object and the `vaxLevels` record stream.
///
/// `txEqCurve` 2: the app reads the TX EQ curve as the link document's
/// section 7.1 gives it and changes it through `txEq.setCurve` and
/// `txEq.resetCurve`; the Core then sends `txEqCurveVersion` and
/// `transmit`'s `txEqCurve`. A Core that knows only 1 answers 1, and the
/// curve stays read-only.
///
/// `diversityPattern` 1: the app draws the Diversity page's sensitivity
/// pattern from the Core's samples; the Core then sends
/// `diversityPatternVersion` and each slice's `diversityPattern`.
///
/// `logCategoryList` 1: the app names the Core's logging categories by the
/// Core's own labels; the Core then sends `logCategoryListVersion` and
/// `radio`'s `logCategoryList`.
///
/// `radioModels` 1: the app names each radio the Core can see by its model
/// and offers the models it can run as; the Core then sends
/// `radioModelsVersion` and, at 1, `modelLabel` and `models` on each
/// `stationRadios` record.
///
/// `band2m` 1: the app knows 2 m as a band of its own, band 27 (section
/// 6.1): its band grid, spot and FreeDV Reporter filters take the band the
/// Core's catalogue and records name, its antenna tables take the Core's
/// fifteenth row and list entry, and its RF Power write carries the `2m`
/// key. The Core then sends `band2mVersion`; a Core that sends none keeps
/// 2 m as GEN (11) and the 14-band lists.
///
/// `radeStatus` 1: the app's RADE row on the VFO flag reads whether the
/// receiver is locked on and the frequency offset. The Core then sends
/// `radeStatusVersion` and, at 1, `radeSynced` and `radeFreqOffsetHz` on
/// each slice; a Core that sends none leaves the row greyed with its reason.
/// 4 brings what NORA V2, PACE V1 and MONDRIAN add, of which the row shows
/// `digitalVoiceNotice`, such as a callsign that cannot be sent.
///
/// `coreAddresses` 1: the app dials the Core at the addresses the Core
/// itself reports (``CoreAddressList``), so a phone away from home reaches
/// the Core's global IPv6 address directly. A Core sends
/// `coreAddressesVersion` and `devices`' `coreAddresses` only to a device
/// signed in with its own key, as this app always signs in.
///
/// `stationTciSettings` 1: the app's described Setup draws the Core TCI
/// server settings rows (rate limit, IQ swap, audio block size, TX
/// channel, sensor intervals and the VFO quirks) and sends each through
/// `setStationTciSettings`. The Core then sends
/// `stationTciSettingsVersion` and the settings on `stationTci`; a Core
/// that sends none leaves those rows greyed with their reason.
///
/// `txInhibitReason` 1: the app reads why the radio's transmit inhibit
/// input holds transmit off. The Core then sends `txInhibitReasonVersion`
/// and `radio`'s `txInhibitReason`; a Core that sends none leaves the
/// phone's own plain words under greyed MOX and TUNE.
///
/// `alexLpf` 1: the app marks the Alex-1 low-pass filter the radio is
/// using beside its rows on Setup > Hardware > Alex-1 Filters. The Core
/// then sends `radio`'s `alexLpfBits` (read only, never written); a Core
/// that sends none, or sends -1, leaves the rows unmarked.
///
/// `mediaDirect` 1: the app tries a direct-only media connection while
/// its media rides the Core's tunnel, and moves back to the tunnel when a
/// direct path goes quiet (the direct media ladder, section 6.3). The Core
/// then sends `mediaDirectVersion` and `mediaStunUrls`, and takes a
/// `replace` carrying `"mediaDirectVersion": 1`.
///
/// `sliceAccess` 3: the app shares slices with the other devices on the
/// Core (the slice access contract note): it reads each joined slice's
/// `access:<id>`, names who controls a slice it only listens to, offers
/// Take control (`slice.takeControl`), offers Take it back on the
/// `controlTaken` notice (2; 1 is the wire before Take it back), and
/// offers Take control on the Core's own slice too (3; 2 is the wire
/// before it). A Core reads it only beside `sessionHolder` and
/// `deviceAuth`, which the app always declares; the Core then sends
/// `sliceAccessVersion`, the lower of its version and 3.
///
/// `levelCalibration` 1: the app's Setup > Hardware > Calibration shows
/// the Core's level calibration run; the Core then sends `radio`'s
/// `levelCalRunning`, `levelCalPercent`, `levelCalMessage` and
/// `levelCalSucceeded`.
///
/// `adcAttenuators` 1: the app shows each slice the step attenuator of the
/// receiver input that slice is on; the Core then sends
/// `adcAttenuatorVersion` and `stepAtt`'s `rx2AttenuationDb`,
/// `rx2SliceMask`, RX2's own enable and auto-attenuate settings and, at
/// `radioHardwareVersion` 12, `rx2PreampMode`.
///
/// `rx2Attenuator` 1: the app reads RX2's own input control from the
/// catalogue's `board` (`rx2Attenuator`, `rx2PreampItems`,
/// `rx2AttenuatorReason`); the Core then sends `rx2AttenuatorVersion`.
///
/// `radioMic` 1: the app reads whether the radio's own mic input can be
/// chosen, and the note that goes with it, from the catalogue's `board`
/// (`radioMic`, `radioMicNote`); the Core then sends `radioMicVersion`.
///
/// `rxFilterLowPass` 1: the app shows why the receive low-pass on the
/// first receiver input is set for another slice, beside the Core's words
/// for that input's filters, as the desktop's Filter Policy dialog shows
/// them; the Core then sends `rxFilterLowPassVersion` and `radio`'s
/// `rxFilter0LowPassReason` and `rxFilter0LowPassSlice`. A Core that sends
/// neither shows the input's own words alone.
///
/// `radeReason` 1: the app shows why a slice in RADE has no working RADE
/// decoder on the flag's RADE row (`RADE ○ off` and the Core's sentence),
/// as the desktop's flag shows it. The Core then sends `radeReasonVersion`
/// and each slice's `radeReason`; a Core that sends none leaves the row as
/// it was.
///
/// `audioQuality` 1: the app chooses the Opus bitrate of its own main
/// audio from the catalogue's `audio.opusProfiles` and sends it as the
/// `audio` control's `opusBitrate`, beside `profile` (the media control
/// document, "Per-device audio quality"). The Core then sends
/// `audioQualityVersion` 1 while it offers media; a Core that sends none
/// plays its own bitrate and the phone's choice of quality stays greyed.
///
/// `stationCat` 1: the app's CAT Control page sets up the Core's CAT, as a
/// connected desktop's CAT pages do: it reads the `stationCat` object's four
/// channels, global settings, the limits of the Core's computer and the
/// last test, sends `setStationCatChannel`, `setStationCatGlobal`,
/// `testStationCatCommand` and `refreshStationCatDevices`, and reads the
/// `catLog` record stream. The Core then sends `stationCatVersion`; a Core
/// that sends none leaves CAT Control greyed with its reason.
///
/// `radioSpeaker` 1: the app's Sound panel reads and sets the speaker at
/// the radio (`radio`'s `radioSpeakerVolume` and `radioSpeakerMuted`, with
/// `radioSpeakerAvailability` beside them), and its described Setup >
/// Audio > Outputs sets the speaker amplifier (`speakerAmplifierMode`,
/// greyed while `speakerAmplifierAvailable` is false). The Core then sends
/// `radioSpeakerVersion` 1 and the five properties; a Core that sends none
/// leaves the panel's radio speaker greyed with its reason.
///
/// `coreSpeaker` 1: the app's Sound panel reads and sets the speaker or
/// sound card plugged into the Core's own computer (`radio`'s
/// `coreSpeakerVolume` and `coreSpeakerMuted`, with `coreSpeakerState`
/// beside them); choosing the Core's card stays on the desktop. The Core
/// then sends `coreSpeakerVersion` 1 and the six `coreSpeaker` properties;
/// the panel leaves the section out while the Core plays on no card, and a
/// Core that sends none leaves it greyed with its reason.
///
/// `spectrumPicture` 1: R-DISP-RETUNE. The Core then sends
/// `spectrumPictureVersion` 1, a media `start` may declare it, and each
/// spectrum context states the picture its frames continue
/// (`pictureGeneration`), by which the app decides what a pan keeps when a
/// context renews it. A Core that sends none is read by the rule before it.
///
/// `firmwareBeta` 1: the app words the firmware release of the Core's radio
/// in full ("22.14"), as the desktop does. The Core then sends
/// `firmwareBeta`, the release's second number, beside `firmwareVersion`,
/// which is the first alone; a Core that sends none is worded by the first
/// number alone.
///
/// `tuneDriveSource` 1: the app changes TUNE's drive source
/// (`transmit`'s `tuneDrivePowerSource`) only as Setup > Transmit > Power
/// does, never from the RF Power or Tune Pwr slider. The Core takes a
/// change of it only from a client that declares this; it refuses one from
/// an older app, whose RF Power slider set it to the drive slider. A Core
/// from before this ignores the name.
///
/// `displayCodec` 2: the app decodes NSDC v2 display rows (the display
/// codec v2 document): Rice-coded planes, frames split in two parts that
/// it pairs, and rows that carry on without keyframes. The Core then sends
/// `displayCodecVersion` 2 while it offers media and its NSDC v2 setting is
/// on, and a media `start` may ask for it; a connection that did not ask
/// gets NSDC v1 as before.
///
/// `roundtable` 1: the app shows the Core's Roundtable, the chat rooms of
/// the stations heard on each frequency. The Core then sends
/// `stationRoundtableVersion`, the `roundtable` object, the
/// `roundtableRooms` and `roundtableRoom:<id>` record streams, takes the
/// `roundtable.*` verbs, and sends its `Roundtable/` settings and the spot
/// sources' `roundtableState` and `roundtableText`; a Core that sends none
/// leaves Roundtable unavailable.
/// `remoteCw` 2: the app sends CW through the Core's CWX sender (CWX on
/// Tools: `cw.send`, `cw.memory` and `cw.stop`). The Core then sends
/// `remoteCwVersion` 2 beside `remoteTx`, and takes those verbs from this
/// app. CW liveness carries cwEpoch on the shared heartbeat. A v1 Core
/// keeps Stop available and leaves CW start greyed with its reason.
///
/// `cwSettings` 1: the app reads and changes the CW settings on `transmit`
/// (the keyer speed, break-in and its delay, the sidetone, the CWX
/// memories). The Core then sends them at `transmitSettingsVersion` 16; a
/// Core that sends none leaves the CW controls greyed with the update note.
///
/// `bandStack` 1: the app reads the Core's band stack document. The Core then
/// sends `bandStackVersion` and the `bandStack` object, and takes the
/// `bandStack.*` verbs from this app; a Core that sends none leaves the band
/// stack greyed with the update note.
///
/// `recordings` 1: the app shows and works the Core's recordings and its
/// voice keyer. The Core then sends `recordingsVersion` (1 to 3) and the
/// `recordings` object, takes the `recordings.*` verbs and, at 3, the
/// `voiceKeyer.*` verbs, and sends this device's own playback as
/// `recordings.playback`; a Core that sends none leaves every recording
/// control greyed with "This Core needs an update for recordings.".
///
/// `anfTuning` 1: the app shows the automatic notch's settings (the Modes
/// tab and Setup > DSP > NR/ANF). The Core then sends `anfTuningVersion`
/// and each slice's `anfTaps`, `anfDelay`, `anfGain`, `anfLeakage` and
/// `anfPosition`; a Core that sends none leaves them greyed with the reason.
///
/// `apfShape` 1: the app sets the CW peak filter's type, bandwidth and gain.
/// The Core then sends `apfShapeVersion` and each slice's `apfType`,
/// `apfBandwidthHz` and `apfGain`; a Core that sends none leaves them greyed.
///
/// `wattMeterCorrection` 1: the app's Watt Meter page sets the correction
/// for each band, which are the Core's settings. The Core then sends
/// `wattMeterCorrectionVersion`; without it the page's boxes stay greyed.
///
/// `powerLimits` 1: the app marks each band's limit on RF Power and Tune and
/// sets it with `setPowerLimit`. The Core then sends `powerLimitsVersion` and
/// `transmit`'s `limitPowerByBandJson` and `limitTunePowerByBandJson`; a Core
/// that sends none leaves the limits greyed with the reason.
///
/// `pulsedTune` 1: Setup shows and sets the Core's pulsed TUNE option, and
/// TUNE says when it pulses. The Core then sends `pulsedTuneVersion` and
/// `transmit`'s `pulsedTune`, `pulsedTuneRate`, `pulsedTuneOnPercent`,
/// `pulsedTuneRampMs`, `tunePulsing` and `pulsedTuneMinOnMs`.
///
/// `outputPins` 1: the TX panel's AMP button lets the output pins ticked for
/// an amplifier switch (`setOutputAmp`). The Core then sends
/// `outputPinsVersion` and `radio`'s `outputAmpInUse` and `outputAmpOn`. The
/// app has no page for the pins themselves.
///
/// `paGainCalibration` 1: the app follows the Core's PA gain calibration, so
/// the Tune limits wait while one runs. The Core then sends
/// `paGainCalibrationVersion` and `radio`'s `paGainCalibration`. The app does
/// not run one, and PA Gain says where to.
///
/// `rxPlugins` 1: the app shows and controls the Core's receive plugins (FX).
/// The Core then sends `rxPluginsVersion` and the `rxPlugins` object, and
/// takes the `rxPlugins.*` verbs from this app; a Core that sends none
/// leaves FX greyed with the update note.
/// `logbook` 2: the app keeps a copy of the Core's station log and sends its
/// own changes. The Core then sends `logbookVersion` 2 and the `logbook`
/// object, and answers `logbook.exchange.v2`; with a Core that sends none
/// contacts are saved on the phone and wait, with "This Core needs an
/// update for the logbook.".
///
/// `hamdv` 1: the app shows and changes the Core's reports to the HamDV map.
/// The Core then sends `stationHamdvVersion` 1 and `spotSources`' five
/// `hamdv` properties, and takes the `hamdv.*` verbs from this app; a Core
/// that sends none leaves the page grayed with the update note.
/// `transverters` 1: the app knows the Core's transverters, whose bands are
/// 28 to 41 (`VHF0` to `VHF13`): its band picker lists them by name, a
/// slice's flag says which it is on and why it does not hear its jack, and
/// the per-band lists it reads have 29 entries. The Core then sends
/// `transvertersVersion`, the `transverters` object and each slice's
/// `transverterSlot` and `receiveConflictJson`; one whose build has no
/// transverters sends none of it and the app is as it was.
///
/// The PA readings need no declaration: the Core sends its telemetry to
/// every peer at `stationTelemetryVersion` 4 or later.
public enum LinkFeatures {
    public static let app: [String: Int] = ["deviceAuth": 1, "sessionHolder": 1, "remoteTx": 1,
                                            "setupDescription": 31, "settingsHygiene": 2,
                                            "radioAntennaRows": 2,
                                            "vax": 1, "txEqCurve": 2,
                                            "diversityPattern": 1, "diversityControl": 1, "logCategoryList": 1, "radioModels": 1, "band2m": 1,
                                            CoreAddressList.featureName: 1,
                                            "radeStatus": 4, "stationTciSettings": 1,
                                            "txInhibitReason": 1, "alexLpf": 1, "mediaDirect": 1,
                                            "sliceAccess": 3, "cfcProfile": 1, "paProfiles": 1,
                                            "levelCalibration": 1, "adcAttenuators": 1, "rx2Attenuator": 1,
                                            "radioMic": 1, "rxFilterLowPass": 1, "radeReason": 1,
                                            "audioQuality": 1, "stationCat": 1,
                                            "radioSpeaker": 1, "coreSpeaker": 1,
                                            "spectrumPicture": 1, "firmwareBeta": 1,
                                            "tuneDriveSource": 1, "displayCodec": 2,
                                            "roundtable": 2, "remoteCw": 2, "cwSettings": 1, "nnrLoadWarning": 1,
                                            "bandStack": 1, "recordings": 1,
                                            "anfTuning": 1, "apfShape": 1, "wattMeterCorrection": 1,
                                            "powerLimits": 1, "pulsedTune": 1, "outputPins": 1, "paGainCalibration": 1, "rxPlugins": 1, "logbook": 2,
                                            "hamdv": 1, "transverters": 1]
}
