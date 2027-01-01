// =================================================================
// src/core/session/SessionCommandDispatcher.cpp  (NereusSDR)
// =================================================================
//
// no-port-check: NereusSDR-original. Remote-daemon R2 Task 11.
//
// =================================================================
// Modification history (NereusSDR):
//   2026-12-25: startPaGainCalibration and paGainCalibration.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-25: setPowerLimit.
//   2026-12-25: setOutputAmp.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-12-21: Receive plugins phase 2: the rxPlugins.* verbs
//               (rxPluginsVersion 1); all but scan are slice verbs. Brian
//               Sutton (W4KZO), AI-assisted via Anthropic Claude Code.
//   2026-12-22: Transverters (VHF0-VHF13): the transverter.* verbs, and
//               slice.selectBand takes a transverter's band. J.J. Boyd
//               (KG4VCF), AI-assisted via Claude Code.
//   2026-12-07  Simo / IU3QEZ       Zero beat: the zeroBeat verb
//                                    (zeroBeatVersion 1), a slice verb.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-11-16: recordings.rename and recordings.delete go through the
//               recording service, which lets go of the file first.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan final review fix: dsr.rewind, dsr.live,
//               dsr.seek and recordings.openStretch (slice A) are refused
//               on a slice the device may not change; dsr.rows and
//               dsr.spectrum carry the Core's receive calibration, as the
//               live frames do.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 26: dsr.eraseAll, erase what the
//               Digital Spectrum Recorder keeps (handleDsr,
//               recordingsVersion 4).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 25: dsr.saveStretch,
//               recordings.saveSoundOnly and recordings.openStretch
//               (handleDsr, recordingsVersion 4).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 24: dsr.rows and dsr.spectrum take the
//               pan's width in `pixels` and answer each row's `transmit`.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 22: rewind sound's verbs dsr.rewind,
//               dsr.live and dsr.seek (handleDsr, recordingsVersion 4).
//   2026-11-16: Recording plan Task 23: the past picture's verbs dsr.rows,
//               dsr.spectrum and dsr.hours (handleDsr, recordingsVersion 4),
//               answered once the Core's recordings worker has drawn them.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 21: recordings.setSettings takes the
//               Digital Spectrum Recorder's dsrEnabled, dsrDisk and
//               dsrSizeLimitGb (recordingsVersion 4).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: JJ's ruling on PR 797: voiceKeyer.beginImport takes an
//               optional `imported` (false when not sent): a file imported
//               goes out at the fixed level, a mic recording at the mic gain.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 11: the voiceKeyer.* verbs
//               (handleVoiceKeyer, recordingsVersion 3).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 11 review fixes: voiceKeyer.stop from a
//               device that is not the sender is refused (ruling 8.5);
//               finishImport is answered once the Core's worker has
//               converted the file; the sender's wire id in `sending`; a
//               session's import goes with it.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-16: Recording plan Task 11 fix round 2: a session's waiting
//               repeat goes with it; voiceKeyer.setRepeat off under another
//               device's message is refused (ruling 8.5); voiceKeyer.send's
//               answer names the sender as `sending` does.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-15: Recording plan Task 10: recordings.setSettings takes the five
//               on-air switches (recordingsVersion 2).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-15: Recording plan Task 7: recordings.list takes slice, kind and
//               reader; the answer names the reader.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-15: Recording plan Task 5: the recordings.* verbs (handleRecordings).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-05: The station device's fill at connect restores the receiver, on its
//                own frequency, mode, filter and sample rate.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude.
//   2026-11-05: A new receiver asks for RIT and XIT off; the station device's fill does not.
//                J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude.
//   2026-11-05: Band stack plan Task 5: parseBandStackRecall.
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-05: Band stack plan Task 4: the bandStack.* verbs (handleBandStack).
//               J.J. Boyd (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-11-05: Hot keys (R-HK-13), remote dot and dash: cw.paddle.
//               J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-10-30: Bound retained-history validation and correlate its one-shot answers.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-30: Versioned guarded frequency-context actions and records.
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-27: Add approved remote CW hold/activity integration for
//               J.J. Boyd (KG4VCF), AI-assisted via OpenAI Codex.
//   2026-10-26  J.J. Boyd / KG4VCF  CW transmit (R-CW-49): cw.send {text},
//                                    cw.memory {number}, cw.stop {} and
//                                    cw.key {down} (remoteCwVersion 1),
//                                    read here and answered by the Core's
//                                    TransmitAccess::cw. AI-assisted via
//                                    Claude Code.
//   2026-10-22  J.J. Boyd / KG4VCF  setAlexRxAntennaForRadio takes an
//                                    RX-only value 0..5 (Thetis's checkbox
//                                    sum). AI-assisted via Anthropic Claude
//                                    Code.
//   2026-09-30  J.J. Boyd / KG4VCF  Level Cal 2: startLevelCalibration
//                                    calibrates only a slice the device may
//                                    change, named or active. AI-assisted
//                                    via Anthropic Claude Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Level Cal: startLevelCalibration and
//                                    cancelLevelCalibration
//                                    (radioHardwareVersion 12). AI-assisted
//                                    via Anthropic Claude Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Level Cal: resetLevelCalibration
//                                    (radioHardwareVersion 12). AI-assisted
//                                    via Anthropic Claude Code.
//   2026-09-28  J.J. Boyd / KG4VCF  Parity ruling C4: setRadioSampleRate
//                                    (radioHardwareVersion 9). AI-assisted
//                                    via Anthropic Claude Code.
//   2026-09-27  J.J. Boyd / KG4VCF  Task 24: Core-owned Settings Hygiene
//                                    commands and current-radio guards.
//                                    AI-assisted implementation via Codex.
//   2026-08-05  J.J. Boyd / KG4VCF  Remote daemon R2 Task 11: command
//                                    dispatch (addSlice / removeSlice /
//                                    requestSliceSampleRate /
//                                    addSliceOnPan). AI-assisted
//                                    transformation via Anthropic Claude
//                                    Code.
//   2026-08-05  J.J. Boyd / KG4VCF  Remote daemon R2 Task 11 fix round 1:
//                                    added setActiveSliceById (review
//                                    Important 1) plus same-thread-
//                                    invariant notes on the by-reference
//                                    lambda captures (Minor 7). AI-assisted
//                                    transformation via Anthropic Claude
//                                    Code.
//   2026-08-09  J.J. Boyd / KG4VCF  Whole-branch review, Important 1:
//                                    findIntArgument() replaces four bare
//                                    QVariant::toInt() narrows that
//                                    silently truncated an out-of-range
//                                    id to 32 bits. AI-assisted
//                                    transformation via Anthropic Claude
//                                    Code.
//   2026-09-23  J.J. Boyd / KG4VCF  R-R3-40: nnr.tryAgain (a slice ID)
//                                    clears the runtime NNR limit; the
//                                    server admits it from minor 11.
//                                    AI-assisted implementation via
//                                    Anthropic Claude Code.
//   2026-09-23  J.J. Boyd / KG4VCF  R-R3-21 / R-R3-09: notch.add,
//                                    notch.move, notch.setActive and
//                                    notch.delete on the Core's notch list.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-23  J.J. Boyd / KG4VCF  R-R3-46: requestIoBoardProbe, the HL2
//                                    I/O board probe for a remote window.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-23  J.J. Boyd / KG4VCF  R-R3-46 fix wave (radioHardwareVersion
//                                    3): setAlexRxAntenna, one band's RX or
//                                    RX-only antenna. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  R-R3-46 / R-R3-21 (radioHardwareVersion
//                                    4): setAlexBpfMode, one receive filter
//                                    chain's filter policy. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  R-R3-47 / R-R3-22: configurePgxl,
//                                    disconnectPgxl and
//                                    setPgxlConnectionSettings for the
//                                    Core's Power Genius XL. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  iPhone app Task 1 (R-IOS-01):
//                                    verbSpecs(), the declared verb table.
//                                    Routing unchanged. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  R-R3-47 / R-R3-48: configureRfKit,
//                                    disconnectRfKit and setRfKitEnabled
//                                    for the Core's RF-Kit RF2K-S, and
//                                    setStationTci for the station's TCI
//                                    server. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  iPhone app Task 2 (R-IOS-01): the
//                                    RF-Kit and station TCI verbs in
//                                    verbSpecs(). AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  R-R3-47 / R-R3-22: setTxInterlockPolicy,
//                                    setPgxlPowerCap and clearAccessoryFaults
//                                    (accessoryDataVersion 1). AI-assisted
//                                    via Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  iPhone app Task 4 (R-IOS-01): the
//                                    accessory record verbs in
//                                    verbSpecs(). AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  iPhone app Task 4b (R-IOS-01,
//                                    R-R3-21): every refusal reason in
//                                    operator words. AI-assisted via
//                                    Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  iPhone app Part A fix wave (R-IOS-01):
//                                    a PureSignal request's arguments are
//                                    read before the transmit gate.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  R-R3-47 / R-R3-22: the amp's and
//                                    tuner's own settings (setPgxlName,
//                                    setPgxlHardware, setPgxlNetwork,
//                                    savePgxlSettings, readPgxlSettings and
//                                    the four setTgxl* / *TgxlSettings
//                                    verbs). AI-assisted via Anthropic
//                                    Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  R-R3-47: resetRfKitError (the RF-Kit
//                                    page's Reset amp error). AI-assisted
//                                    via Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  Lane B takes integration (R-IOS-01,
//                                    R-R3-21): the filter policy request's
//                                    unreadable-request reason in plain
//                                    words.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  R-R3-49 / R-R3-47: setTgxlAntenna,
//                                    setTgxlOperate and setTgxlBypass
//                                    (remoteTgxlControlVersion 2).
//   2026-09-24  J.J. Boyd / KG4VCF  iPhone app Task 13 (R-IOS-08):
//                                    devices.revoke, station.rename,
//                                    station.acknowledgeKeyBackup and
//                                    station.retireToken.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  iPhone app Task 14 (R-IOS-08):
//                                    pairing.open and pairing.close.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-24  J.J. Boyd / KG4VCF  R-R3-49 (parity Task 2):
//                                    setTunePowerForTxBand
//                                    (transmitSettingsVersion 2).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  R-R3-49 (parity Task 3):
//                                    txProfile.select, txProfile.save,
//                                    txProfile.delete and rade.resetVocoder
//                                    (transmitSettingsVersion 3).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25: iPhone app Task 71 (R-IOS-02): session.leave
//               (sessionHolderVersion 1). J.J. Boyd (KG4VCF), with AI-assisted
//               implementation via Anthropic Claude Code.
//   2026-09-25: iPhone app Task 72 (R-IOS-02, ruling 5.8): the owner per
//               session; ending one owner cancels only its DSP-asset jobs.
//               J.J. Boyd (KG4VCF), with AI-assisted implementation via
//               Anthropic Claude Code.
//   2026-09-25: iPhone app Task 73 (R-IOS-02, rulings 5.9, 5.10): the
//               requesting device; removeSlice, setActiveSliceById, nnr.*
//               and notch.add refused for another device's slice; a new
//               slice is its requester's; setActiveSliceById sets the
//               requester's own active slice. J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  iPhone app plan Task 34 (R-IOS-02):
//                                    tx.setTxSlice and the on-air refusals
//                                    (setTransmitAccess), refusals with
//                                    refusalCode and refusalFix values.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  iPhone app plan Task 35 (R-IOS-13):
//                                    tx.key, tx.unkey, tx.tune and
//                                    tx.twoTone, routed to the Core's
//                                    RemoteKeying; an accepted key's
//                                    epoch in the result's values.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  iPhone app plan Task 37 (R-IOS-13):
//                                    tx.keepalive {sequence, epoch} for the
//                                    transmit watchdog.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  R-IOS-27, R-IOS-06: slice.selectBand
//                                    (bandSelectVersion 1), the desktop's
//                                    band button on a slice.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  R-IOS-27, R-IOS-06: notch.addAtSlice
//                                    (notchControlVersion 2), the desktop's
//                                    +TNF on a slice.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  Checkpoint join (R-IOS-02, R-IOS-27):
//                                    slice.selectBand and notch.addAtSlice
//                                    refused for another device's slice.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  R-R3-49 (parity Task 7): ps3.single,
//                                    ps3.automatic, ps3.applyCurrent and
//                                    ps3.restoreCorrection taken off the air
//                                    from a peer offered
//                                    transmitSettingsVersion 7; ps3.twoTone
//                                    stays with remote transmit.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  R-R3-49 (parity Task 8): moveTgxlRelay,
//                                    scanTgxlLan and setTgxlAddress
//                                    (remoteTgxlControlVersion 4).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  R-R3-49 (parity Task 9): setPgxlOperate,
//                                    scanPgxlLan and setPgxlAddress
//                                    (remotePgxlControlVersion 4).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  R-R3-49 (parity Task 10):
//                                    setRfKitOperate, setRfKitAntenna,
//                                    setRfKitTciMode and setRfKitAddress
//                                    (remoteRfKitControlVersion 4).
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-25  J.J. Boyd / KG4VCF  R-R3-49 / R-R3-46 parity mini-round
//                                    (radioHardwareVersion 6):
//                                    setAlexTxAntenna, one band's TX
//                                    antenna. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-09-26  J.J. Boyd / KG4VCF  R-R3-46 (parity Task 14,
//                                    radioHardwareVersion 7):
//                                    requestIoBoardI2c and setIoBoardOutput.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-26: Transmit group fix wave: M2 TransmitAccess::release, a
//               two-tone stop from another device refused. J.J. Boyd
//               (KG4VCF), with AI-assisted implementation via Anthropic
//               Claude Code.
//   2026-09-26  J.J. Boyd / KG4VCF  R-R3-49 (parity Task 16,
//                                    dspInfoVersion 1): dsp.filterResponse,
//                                    the filter graph's curve.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-26  J.J. Boyd / KG4VCF  iPhone app plan Task 77 (R-IOS-02,
//                                    R-IOS-03, R-IOS-13): tx.take,
//                                    tx.tunerTune, ps3.twoTone on as a key,
//                                    txProfile.select held by the holder,
//                                    tx.setTxSlice for the holder's own
//                                    slices. AI-assisted via Anthropic Claude
//                                    Code.
//   2026-09-26  J.J. Boyd / KG4VCF  R-IOS-25 / R-R3-49 (parity Task 19,
//                                    recordStreamVersion 1):
//                                    records.subscribe, records.unsubscribe
//                                    and the spots.* verbs.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-26  J.J. Boyd / KG4VCF  R-IOS-18 / R-R3-49 (parity Task 21,
//                                    stationRadiosVersion 1): the station
//                                    radio verbs.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-27  J.J. Boyd / KG4VCF  R-IOS-26 / R-R3-49 (iPhone plan Task
//                                    22, parity Task 20,
//                                    stationFreedvVersion 1): the freedv.*
//                                    verbs. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-09-27: iPhone app plan Task 29 (R-IOS-16): session.pathTicket in
//               the verb table (controlSwitchVersion 1). J.J. Boyd (KG4VCF),
//               with AI-assisted implementation via Anthropic Claude Code.
//   2026-09-27: remote-window parity Task 22 / iPhone app plan Task 25
//               (R-R3-49, R-IOS-18, supportBundleVersion 1): support.collect
//               and support.setLogCategories. J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
//   2026-09-27: Parity Task 23 (R-R3-48, R-R3-42, R-R3-49,
//               stationTciVersion 2): setStationTciOptions and
//               disconnectStationTciClient, refused while the radio is on
//               the air. J.J. Boyd (KG4VCF), with AI-assisted implementation
//               via Anthropic Claude Code.
//   2026-09-29: setStationTciSettings (JJ's ruling of 2026-09-28,
//               stationTciSettingsVersion 1), refused while the radio is on
//               the air. J.J. Boyd (KG4VCF), with AI-assisted implementation
//               via Anthropic Claude Code.
//   2026-09-27: R-IOS-13 / R-R3-49: txModMonitor.reset in the verb table
//               (txModMonitorVersion 1), answered by the station server
//               beside the record streams. J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
//   2026-09-28 - 2 m as its own band (R-IOS-26, R-R3-49). J.J. Boyd
//                (KG4VCF), AI-assisted via Anthropic Claude Code.
//   2026-09-28: R-IOS-13 / R-R3-49: txEq.setCurve and txEq.resetCurve
//               (txEqCurveVersion 2), applied by the station server as its
//               txEqParaEqData write (TxEqCurveAccess). J.J. Boyd (KG4VCF),
//               with AI-assisted implementation via Anthropic Claude Code.
//   2026-09-29: Remote parity on the air (transmitSettingsVersion 13): the
//               transmit-setting commands, PureSignal arming and
//               tx.twoTonePreset are taken on the air from a peer that may
//               change the transmit settings. J.J. Boyd (KG4VCF), with
//               AI-assisted implementation via Anthropic Claude Code.
//   2026-09-29: setTunePowerForTxBand, txProfile.save / delete and
//               rade.resetVocoder are the holder's while transmit is held
//               (refusedForTheHolder, ruling 7.7), as txProfile.select was.
//               J.J. Boyd (KG4VCF), with AI-assisted implementation via
//               Anthropic Claude Code.
//   2026-09-29 - R-R3-49 / R-IOS-18 (paProfileVersion 1): the paProfile
//                 verbs (handlePaProfile). J.J. Boyd (KG4VCF), AI-assisted
//                 via Anthropic Claude Code.
//   2026-09-29: transmitSettingsVersion 15: cfc.setProfile, applied by the
//               station server as its cfcParaEqData write
//               (CfcProfileAccess). J.J. Boyd (KG4VCF), AI-assisted via
//               Anthropic Claude Code.
//   2026-09-28  J.J. Boyd / KG4VCF  Slice control plan Task 2: the
//                                    slice access check is the change
//                                    predicate (SliceAccessPolicy), so a
//                                    listener's verbs are refused.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-09-28  J.J. Boyd / KG4VCF  Slice control plan Task 4:
//                                    slice.listen, slice.stopListening,
//                                    slice.takeControl and slice.release;
//                                    setActiveSliceById on a listened
//                                    slice; removeSlice as a release from a
//                                    controller others listen with (ruling
//                                    Q6). AI-assisted via Anthropic Claude
//                                    Code.
//   2026-09-28  J.J. Boyd / KG4VCF  Slice control fix wave (Important 4):
//                                    TransmitAccess::txSliceChosen, a
//                                    device's explicit tx.setTxSlice
//                                    choice. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Slice control plan Task 7: a device
//                                    closing the Core's last slice with
//                                    nobody else on it releases it, and it
//                                    closes. AI-assisted via Anthropic
//                                    Claude Code.
//   2026-09-29  J.J. Boyd / KG4VCF  Slice control plan Task 6:
//                                    slice.setListenLevel, a listener's own
//                                    level and mute for a slice it hears.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-07  J.J. Boyd / KG4VCF  CAT setup from a connected desktop:
//                                    setStationCatChannel,
//                                    setStationCatGlobal,
//                                    testStationCatCommand and
//                                    refreshStationCatDevices
//                                    (stationCatVersion 1); the tester's
//                                    reply in its result. AI tooling:
//                                    Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Rotor control plan Task 4b: the seven
//                                    rotor verbs on the Core's
//                                    StationRotorController, the setup
//                                    checked against the contract's tables
//                                    first (enum and integer widths, baud,
//                                    range, Hamlib model, offset), and a
//                                    session's end ends its rotor hold.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-10-08  J.J. Boyd / KG4VCF  Final review I3: refreshRotorPorts, a
//                                    setup view's ask for the Core's serial
//                                    ports. AI-assisted via Anthropic Claude
//                                    Code.
//   2026-10-09  J.J. Boyd / KG4VCF  Two-tone plan fix wave: a taken
//                                    txProfile.*, paProfile.*,
//                                    setTunePowerForTxBand or
//                                    tx.twoTonePreset asks for the Core's
//                                    coalesced settings save. AI-assisted
//                                    via Anthropic Claude Code.
//   2026-10-24  J.J. Boyd / KG4VCF  Roundtable plan Task 11: the thirteen
//                                    roundtable.* verbs, read here and
//                                    answered by the station server.
//                                    AI-assisted via Anthropic Claude Code.
//   2026-11-04 - SSB Mod Monitor added. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-17 - txProfile.import (name, keysJson), read with
//                 TxProfileFile::parseKeys. Brian Sutton (W4KZO),
//                 AI-assisted via xAI Grok.
//   2026-11-22 - The TxProfileFile include moved to the core includes.
//                 J.J. Boyd (KG4VCF), AI-assisted via Claude Code.
//   2026-11-19  J.J. Boyd / KG4VCF  dsr.saveStretch takes an optional
//                                    `slice` whose sound it keeps (JJ's
//                                    phone run, PR 808). AI-assisted via
//                                    Anthropic Claude Code.
//   2026-12-22  J.J. Boyd / KG4VCF  Transverters (VHF0-VHF13): the antenna
//                                    verbs take their bands. AI-assisted
//                                    via Claude Code.
// =================================================================

#include "core/roundtable/RoundtableWire.h"
#include "core/session/SessionCommandDispatcher.h"

#include "core/TxProfileFile.h"
#include "core/TxSliceArbiter.h"

#include "core/SliceOwnership.h"
#include "core/session/SliceAccessPolicy.h"
#include "models/bandstack/BandStackController.h"
#include "models/RxPluginController.h"
#include "core/accessories/TransverterFacade.h"
#include "models/TransverterTable.h"
#include "core/recordings/RecordingDisks.h"
#include "core/recordings/RecordingNames.h"
#include "core/recordings/RecordingService.h"
#include "core/recordings/RecordingStore.h"
#include "core/security/StationIdentity.h"
#include "core/session/RecordingsFacade.h"
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonValue>
#include <algorithm>
#include <optional>
#include "core/SpotSourceHost.h"
#include "core/LogCategories.h"
#include "core/PaGainCalibrationStatus.h"
#include "core/station/StationRadios.h"
#include "core/AppSettings.h"
#include "core/SettingsHygiene.h"
#include "core/session/SettingsHygieneWire.h"
#include "core/session/ObjectRegistry.h"
#include "core/session/SliceAccessController.h"
#include "core/dsp/DspAssetService.h"
#include "DspCommandValues.h"
#include "PureSignalSessionFacade.h"
#include "core/accessories/AlexAntennaFacade.h"
#include "core/session/StationDevicesFacade.h"
#include "core/session/IStationLink.h"
#include "core/session/StationServer.h"
#include "core/StationRotorController.h"
#include "models/BandGrid.h"
#include "models/RadioModel.h"
#include "models/SpotModel.h"
#include "models/RotorModel.h"
#include "models/StationTciModel.h"
#include "models/StationCatModel.h"
#include "core/cat/StationCatController.h"
#include "models/SliceModel.h"

#include <QHash>
#include <QMetaObject>
#include <QMetaType>
#include <QSet>
#include <QThread>
#include <QVariant>

#include <algorithm>
#include <array>
#include <limits>
#include <initializer_list>
#include <cmath>

namespace NereusSDR {

namespace {

// Looks up one named argument out of a CommandInvoke's arguments list.
// `arguments` reuses MirrorUpdate as a generic {name, kind, value} triple
// (SessionMessage::arguments' own doc comment) -- `kind` and `ordinal` are
// not consulted here, only `name` and `value`. Every INTEGER argument goes
// through findIntArgument() below rather than narrowing the QVariant at
// the call site; only the string arguments (initialPanId, panId) still
// read this directly, and QVariant::toString() has no range to fall off.
bool findArgument(const QList<MirrorUpdate>& arguments, const QByteArray& name, QVariant* out)
{
    for (const MirrorUpdate& arg : arguments) {
        if (arg.name == name) {
            *out = arg.value;
            return true;
        }
    }
    return false;
}

bool findUtf8Argument(const QList<MirrorUpdate>& arguments, const QByteArray& name,
                      QString* out)
{
    for (const MirrorUpdate& arg : arguments) {
        if (arg.name == name) {
            if (arg.kind != MirrorWireKind::Utf8 || arg.value.typeId() != QMetaType::QString) {
                return false;
            }
            *out = arg.value.toString();
            return true;
        }
    }
    return false;
}

bool hasWireKind(const QList<MirrorUpdate>& arguments, const QByteArray& name,
                 MirrorWireKind kind)
{
    for (const MirrorUpdate& arg : arguments) {
        if (arg.name == name) {
            return arg.kind == kind;
        }
    }
    return false;
}

// What findIntArgument() found. Three states rather than a bool, because
// "you did not send sliceId" and "the sliceId you sent is not a number
// this station can act on" are different things: the peer is told the
// Core could not read the request, or could not use one of its values.
// Both are in operator words (R-IOS-01).
enum class ArgumentStatus {
    Ok,
    Missing,
    NotRepresentable,
};

// Every id and rate argument in this file is an `int` on RadioModel's
// side, and every one of them arrives from the far side of a socket.
//
// Fix round 5 review finding (Important 1): each of these used to be a
// bare QVariant::toInt() with the `ok` flag discarded. Measured on this
// tree's Qt, QVariant(qlonglong 4294967296).toInt() returns 0 with
// ok == true and 4294967297 returns 1, so a peer asking to remove slice
// 4294967296 removed slice 0 and got back accepted with affected
// ["slice:0"] -- a request naming an object that does not exist
// destroying a DIFFERENT object that does. One helper rather than four
// checked narrows at four call sites: the four sites want identical
// semantics, the next verb added to this file gets the safe behaviour by
// construction, and the wording a peer sees stays in one place.
//
// The runtime type is checked, not the declared MirrorWireKind. The two
// carry the same information -- SessionMessages' decoder collapses each
// wire kind onto exactly one QVariant runtime type (fromJsonValue:
// bool / qlonglong for Int64 and Enum / double / QString) -- but the
// runtime type is the stronger statement, since it also holds for an
// in-process caller that built the MirrorUpdate directly. Refusing a
// double outright also keeps this code out of QVariant's own
// floating-to-integral conversion, which is not a narrowing this layer
// should be performing on untrusted input.
ArgumentStatus findIntArgument(const QList<MirrorUpdate>& arguments,
                               const QByteArray& name, int* out)
{
    QVariant raw;
    if (!findArgument(arguments, name, &raw)) {
        return ArgumentStatus::Missing;
    }
    switch (raw.typeId()) {
    case QMetaType::Short:
    case QMetaType::UShort:
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::Long:
    case QMetaType::ULong:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
        break;
    default:
        return ArgumentStatus::NotRepresentable;
    }
    bool ok = false;
    const qlonglong wide = raw.toLongLong(&ok);
    if (!ok || wide < static_cast<qlonglong>(std::numeric_limits<int>::min())
        || wide > static_cast<qlonglong>(std::numeric_limits<int>::max())) {
        return ArgumentStatus::NotRepresentable;
    }
    *out = static_cast<int>(wide);
    return ArgumentStatus::Ok;
}

bool hasExactlyArguments(const QList<MirrorUpdate>& arguments,
                         std::initializer_list<QByteArray> expected)
{
    if (arguments.size() != static_cast<qsizetype>(expected.size())) {
        return false;
    }
    QSet<QByteArray> expectedNames(expected.begin(), expected.end());
    QSet<QByteArray> seen;
    for (const MirrorUpdate& argument : arguments) {
        if (!expectedNames.contains(argument.name) || seen.contains(argument.name)) {
            return false;
        }
        seen.insert(argument.name);
    }
    return true;
}

bool findFiniteDoubleArgument(const QList<MirrorUpdate>& arguments,
                              const QByteArray& name, double* out)
{
    QVariant raw;
    if (!findArgument(arguments, name, &raw) || raw.typeId() != QMetaType::Double) {
        return false;
    }
    const double value = raw.toDouble();
    if (!std::isfinite(value)) {
        return false;
    }
    *out = value;
    return true;
}

QString notRepresentableReason()
{
    return QStringLiteral("The Core could not use one of the values in this request.");
}

// ── The rotor (rotor control plan Task 4b) ───────────────────────────

// A rotor request whose arguments are missing, extra or of the wrong kind.
QString rotorUnreadableReason()
{
    return QStringLiteral("The Core could not read this request.");
}

// A configureRotor of the right wire kinds whose values cannot be used
// (contract, "Refusals"): a driver, axes or end stop outside its table, a
// port outside 1 to 65535, a baud of 0 or below, an integer that does not
// fit an int, a range other than 360 or 450, a Hamlib model of 0 or below
// with driver 4, or an offset that is NaN or infinite.
QString rotorSetupInvalidReason()
{
    return StationRotorController::setupInvalidReason();
}

// A Core without a rotor controller (the server refuses these verbs first;
// this answers a dispatch that reaches here anyway). The one wording is
// IStationLink's.
QString rotorUnavailableReason()
{
    return IStationLink::rotorUnavailableReason();
}

// A double argument of wire kind f64, finite or not: the controller says
// "That heading is not a number." for NaN or infinity, word for word.
bool findRotorDoubleArgument(const QList<MirrorUpdate>& arguments, const QByteArray& name,
                             double* out)
{
    QVariant raw;
    if (!hasWireKind(arguments, name, MirrorWireKind::Float64)
        || !findArgument(arguments, name, &raw) || raw.typeId() != QMetaType::Double) {
        return false;
    }
    *out = raw.toDouble();
    return true;
}

// An enum argument (wire kind enum, carried as an integer). Any integer
// reads; whether it is in the table is the caller's to say.
bool findRotorEnumArgument(const QList<MirrorUpdate>& arguments, const QByteArray& name,
                           int* out)
{
    return hasWireKind(arguments, name, MirrorWireKind::Enum)
        && findIntArgument(arguments, name, out) == ArgumentStatus::Ok;
}

// A configureRotor integer of wire kind `kind` (i64 or enum). Missing when
// it is absent or not an integer of that kind (the request cannot be
// read); NotRepresentable when it is an integer that does not fit an int
// (a setup that is not valid, contract "Refusals").
ArgumentStatus findRotorSetupInt(const QList<MirrorUpdate>& arguments, const QByteArray& name,
                                 MirrorWireKind kind, int* out)
{
    QVariant raw;
    if (!hasWireKind(arguments, name, kind) || !findArgument(arguments, name, &raw)) {
        return ArgumentStatus::Missing;
    }
    switch (raw.typeId()) {
    case QMetaType::Short:
    case QMetaType::UShort:
    case QMetaType::Int:
    case QMetaType::UInt:
    case QMetaType::Long:
    case QMetaType::ULong:
    case QMetaType::LongLong:
    case QMetaType::ULongLong:
        break;
    default:
        return ArgumentStatus::Missing;
    }
    return findIntArgument(arguments, name, out);
}

bool findBoolArgument(const QList<MirrorUpdate>& arguments, const QByteArray& name, bool* out)
{
    QVariant raw;
    if (!hasWireKind(arguments, name, MirrorWireKind::Bool)
        || !findArgument(arguments, name, &raw) || raw.typeId() != QMetaType::Bool) {
        return false;
    }
    *out = raw.toBool();
    return true;
}

} // namespace

// ── The declared verb table (R-IOS-01) ───────────────────────────────────
//
// Each row is what dispatch() and the handler behind it accept: argument
// names and wire kinds as the handler checks them (every handler requires
// every argument it names, so none is optional today), and the gate a
// client applies before sending the verb, as StationClient applies it:
//
//   slice verbs            none: they predate capability gating
//   requestStreamCtun*     remoteCtunAvailable()          (StationClient.cpp)
//   configure/disconnectTgxl remoteTgxlConfigAvailable()
//   setTgxlAntenna/Operate/Bypass tgxlControlAvailable() (version 2)
//   moveTgxlRelay, scanTgxlLan, setTgxlAddress
//                          tgxlFullControlAvailable() (version 4)
//   setFourO3AEnabled      remoteFourO3AControlAvailable()
//   *Pgxl*                 remotePgxlControlAvailable() (version 2)
//   setPgxlOperate, scanPgxlLan, setPgxlAddress
//                          pgxlFullControlAvailable() (version 4)
//   *RfKit*                remoteRfKitControlAvailable() (version 2)
//   setRfKitOperate, setRfKitAntenna, setRfKitTciMode, setRfKitAddress
//                          rfKitFullControlAvailable() (version 4)
//   setStationTci          stationTciAvailable() (version 1)
//   setStationTciOptions, disconnectStationTciClient
//                          stationTciVersion 2 (requestStationTciOptions,
//                          requestDisconnectStationTciClient)
//   setStationTciSettings  stationTciSettingsVersion 1
//                          (requestStationTciSetting)
//   setStationCatChannel, setStationCatGlobal, testStationCatCommand,
//   refreshStationCatDevices
//                          stationCatVersion 1, to a peer whose hello
//                          declared stationCat (requestStationCatChannel,
//                          requestStationCatGlobal, requestStationCatTest,
//                          requestStationCatRefreshDevices)
//   setTxInterlockPolicy, setPgxlPowerCap, clearAccessoryFaults
//                          accessoryDataAvailable() (version 1)
//   setRotorTarget, turnRotorToCall, stopRotor, nudgeRotor, configureRotor,
//   disconnectRotor, setRotorPresets, refreshRotorPorts
//                          rotorControlAvailable() (remoteRotorControlVersion
//                          1)
//   requestIoBoardProbe    remoteHardwareConfigAvailable() (version 2)
//   setAlexRxAntenna       radioHardwareVersion 3 (requestAlexRxAntenna)
//   setAlexTxAntenna       radioHardwareVersion 6 (requestAlexTxAntenna)
//   requestIoBoardI2c, setIoBoardOutput
//                          radioHardwareVersion 7 (requestIoBoardI2c,
//                          requestIoBoardOutput)
//   setRadioSampleRate     radioHardwareVersion 9 (requestRadioSampleRate)
//   resetLevelCalibration  radioHardwareVersion 12
//                          (requestResetLevelCalibration)
//   startLevelCalibration, cancelLevelCalibration
//                          radioHardwareVersion 12
//                          (requestStartLevelCalibration,
//                          requestCancelLevelCalibration)
//   zeroBeat               zeroBeatVersion 1, to a peer whose hello declared
//                          zeroBeat (requestZeroBeat)
//   rxPlugins.choose, rxPlugins.clear, rxPlugins.setOn,
//   rxPlugins.setParameter, rxPlugins.scan
//                          rxPluginsVersion 1, to a peer whose hello declared
//                          rxPlugins (sendRxPluginsCommand)
//   dsp.filterResponse     dspInfoVersion 1 (requestFilterResponse)
//   records.subscribe, records.unsubscribe, spots.connect, spots.disconnect,
//   spots.sendCommand, spots.clearAll
//                          recordStreamVersion 1 (the window subscribes after
//                          its snapshot; requestSpotSource)
//   txEq.setCurve, txEq.resetCurve
//                          txEqCurveVersion 2, to a peer whose hello declared
//                          txEqCurve 2 (StationServer applies them as its
//                          txEqParaEqData write)
//   txModMonitor.reset     txModMonitorVersion 1 (the Mod Monitor's RESET in
//                          a remote window; StationServer answers it)
//   station.selectRadio, station.rescanRadios, station.setRadioModel,
//   station.forgetRadio    stationRadiosVersion 1 (requestStationRadio)
//   freedv.setMessage, freedv.sendQsy, freedv.setHidden
//                          stationFreedvVersion 1 (requestFreedv)
//   roundtable.post, roundtable.delete, roundtable.name, roundtable.report,
//   roundtable.read, roundtable.unread, roundtable.setHidden,
//   roundtable.answerFirstRun, roundtable.mute, roundtable.unmute,
//   roundtable.markMentionRead, roundtable.webSignIn,
//   roundtable.deleteArchive
//                          stationRoundtableVersion 1, to a peer whose hello
//                          declared roundtable (requestRoundtable*;
//                          StationServer answers them)
//   nnr.*                  nnrControlAvailable(); nnr.tryAgain adds
//                          kNnrLimitSessionProtocolMinor
//   nnr.applyModelSelection dspAssetVersion 1 (requestApplyNnrModels)
//   dspAssets.*            dspAssetVersion 1; selectNr3Model version 2
//   ps3.subscribeDisplay   psDisplayVersion 1 with media
//   ps3.<action>           psAlgorithmVersion 3
//   notch.*                remoteNotchControlAvailable()
//   devices.revoke, station.rename, station.acknowledgeKeyBackup,
//   station.retireToken    deviceAdminVersion 1, to a device whose hello
//                          declares deviceAuth (the `devices` object)
//   pairing.open,
//   pairing.close          pairingVersion 1, to the same peers
//   session.pathTicket     controlSwitchVersion 1 (StationServer answers it,
//                          link section 21.2; StationClient asks it only to
//                          move its session)
//   support.collect,
//   support.setLogCategories supportBundleVersion 1 (the bundle is written
//                          on a worker thread; its answer comes later)
//   slice.listen, slice.stopListening, slice.takeControl, slice.release,
//   slice.setListenLevel   sliceAccessVersion 1, to a device whose hello
//                          declares sliceAccess with sessionHolder
//                          (SliceAccessController answers them)
//
// tst_link_surface_manifest keeps this table and the routing in step: a
// source scan of dispatch() and of each prefix family's handler, and a
// dispatch of every row on a live RadioModel.
const QList<CommandVerbSpec>& SessionCommandDispatcher::verbSpecs()
{
    constexpr MirrorWireKind kInt = MirrorWireKind::Int64;
    constexpr MirrorWireKind kUtf8 = MirrorWireKind::Utf8;
    constexpr MirrorWireKind kBool = MirrorWireKind::Bool;
    constexpr MirrorWireKind kDouble = MirrorWireKind::Float64;
    constexpr MirrorWireKind kEnum = MirrorWireKind::Enum;
    const auto arg = [](const char* name, MirrorWireKind kind) {
        return CommandArgumentSpec{QByteArray(name), kind, false};
    };
    const auto optionalArg = [](const char* name, MirrorWireKind kind) {
        return CommandArgumentSpec{QByteArray(name), kind, true};
    };
    static const QList<CommandVerbSpec> specs{
        // Slices (R2 Task 11).
        {"addSlice", {arg("initialPanId", kUtf8)}, {}, 0, 0},
        {"removeSlice", {arg("sliceId", kInt)}, {}, 0, 0},
        {"requestSliceSampleRate", {arg("sliceId", kInt), arg("rateHz", kInt)}, {}, 0, 0},
        {"addSliceOnPan", {arg("panId", kUtf8)}, {}, 0, 0},
        {"setActiveSliceById", {arg("sliceId", kInt)}, {}, 0, 0},
        // A slice's band buttons (R-IOS-27, R-IOS-06): the desktop's per-pan
        // BAND grid, for a band the catalogue's `bands` lists.
        {"slice.selectBand", {arg("sliceId", kInt), arg("band", kInt)}, "bandSelectVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // C-Tune.
        {"requestStreamCtunPinned", {arg("sliceId", kInt), arg("pinned", kBool)},
         "remoteCtunVersion", 1, kRemoteCtunSessionProtocolMinor},
        {"requestStreamCentre", {arg("sliceId", kInt), arg("centreHz", kDouble)},
         "remoteCtunVersion", 1, kRemoteCtunSessionProtocolMinor},
        // 4O3A accessories.
        {"configureTgxl", {arg("host", kUtf8), arg("port", kInt)},
         "remoteTgxlConfigVersion", 1, kRemoteTgxlConfigSessionProtocolMinor},
        {"disconnectTgxl", {}, "remoteTgxlConfigVersion", 1,
         kRemoteTgxlConfigSessionProtocolMinor},
        {"setFourO3AEnabled", {arg("enabled", kBool)}, "remoteFourO3AControlVersion", 1,
         kRemoteFourO3AControlSessionProtocolMinor},
        {"configurePgxl", {arg("host", kUtf8), arg("port", kInt)},
         "remotePgxlControlVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"disconnectPgxl", {}, "remotePgxlControlVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        {"setPgxlConnectionSettings",
         {arg("autoReconnect", kBool), arg("keepaliveSec", kInt), arg("pingSec", kInt)},
         "remotePgxlControlVersion", 2, kRadioIdentitySessionProtocolMinor},
        // The amp's and the tuner's own settings (R-R3-47, R-R3-22).
        // setPgxlHardware takes exactly one of its three arguments.
        {"setPgxlName", {arg("name", kUtf8)}, "remotePgxlControlVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"setPgxlHardware",
         {optionalArg("biasMode", kUtf8), optionalArg("fanMode", kUtf8),
          optionalArg("ledIntensity", kInt)},
         "remotePgxlControlVersion", 3, kRadioIdentitySessionProtocolMinor},
        {"setPgxlNetwork",
         {arg("dhcp", kBool), arg("address", kUtf8), arg("netmask", kUtf8),
          arg("gateway", kUtf8)},
         "remotePgxlControlVersion", 3, kRadioIdentitySessionProtocolMinor},
        {"savePgxlSettings", {}, "remotePgxlControlVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"readPgxlSettings", {}, "remotePgxlControlVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        // The Power Genius's OPERATE and STANDBY, LAN scan and saved address
        // (R-R3-49, parity Task 9).
        {"setPgxlOperate", {arg("on", kBool)}, "remotePgxlControlVersion", 4,
         kRadioIdentitySessionProtocolMinor},
        {"scanPgxlLan", {}, "remotePgxlControlVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"setPgxlAddress", {arg("host", kUtf8), arg("port", kInt)},
         "remotePgxlControlVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"setTgxlName", {arg("name", kUtf8)}, "remoteTgxlControlVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"setTgxlNetwork",
         {arg("dhcp", kBool), arg("address", kUtf8), arg("netmask", kUtf8),
          arg("gateway", kUtf8)},
         "remoteTgxlControlVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"saveTgxlSettings", {}, "remoteTgxlControlVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"readTgxlSettings", {}, "remoteTgxlControlVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Tuner Genius's antenna, operate and bypass (R-R3-49, R-R3-47).
        {"setTgxlAntenna", {arg("port", kInt)}, "remoteTgxlControlVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        {"setTgxlOperate", {arg("on", kBool)}, "remoteTgxlControlVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        {"setTgxlBypass", {arg("on", kBool)}, "remoteTgxlControlVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        // The Tuner Genius's relay nudge, LAN scan and saved address
        // (R-R3-49, parity Task 8).
        {"moveTgxlRelay", {arg("relay", kInt), arg("direction", kInt)},
         "remoteTgxlControlVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"scanTgxlLan", {}, "remoteTgxlControlVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"setTgxlAddress", {arg("host", kUtf8), arg("port", kInt)},
         "remoteTgxlControlVersion", 4, kRadioIdentitySessionProtocolMinor},
        // The TX applet's Tune Power slider (R-R3-49, parity Task 2).
        {"setTunePowerForTxBand", {arg("watts", kInt)}, "transmitSettingsVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        // The TX profile combos, Setup > Audio > TX Profile and the RADE
        // applet's Reset vocoder (R-R3-49, parity Task 3).
        {"txProfile.select", {arg("name", kUtf8)}, "transmitSettingsVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"txProfile.save", {arg("name", kUtf8)}, "transmitSettingsVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"txProfile.delete", {arg("name", kUtf8)}, "transmitSettingsVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        // One transmit profile from a file (transmitSettingsVersion 17).
        {"txProfile.import", {arg("name", kUtf8), arg("keysJson", kUtf8)},
         "transmitSettingsVersion", kTransmitSettingsTxProfileFileVersion,
         kRadioIdentitySessionProtocolMinor},
        {"rade.resetVocoder", {}, "transmitSettingsVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        // The TX EQ panel's curve from an app (R-IOS-13, R-R3-49,
        // txEqCurveVersion 2).
        {"txEq.setCurve", {arg("curveJson", kUtf8)}, "txEqCurveVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        {"txEq.resetCurve", {}, "txEqCurveVersion", 2, kRadioIdentitySessionProtocolMinor},
        // The CFC dialog's band editor from an app, applied at once against
        // the revision it last saw (transmitSettingsVersion 15).
        {"cfc.setProfile", {arg("profileJson", kUtf8), arg("expectedRevision", kUtf8)},
         "transmitSettingsVersion", 15, kRadioIdentitySessionProtocolMinor},
        // Setup > PA > PA Gain's profiles and table, as the local page
        // changes them (R-R3-49, R-IOS-18; paProfileVersion 1).
        {"paProfile.select", {arg("name", kUtf8)}, "paProfileVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"paProfile.new", {arg("name", kUtf8)}, "paProfileVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"paProfile.copy", {arg("name", kUtf8)}, "paProfileVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"paProfile.delete", {arg("name", kUtf8)}, "paProfileVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"paProfile.reset", {}, "paProfileVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"paProfile.setGain", {arg("band", kInt), arg("value", kDouble)}, "paProfileVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"paProfile.setAdjust", {arg("band", kInt), arg("step", kInt), arg("value", kDouble)},
         "paProfileVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"paProfile.setMaxPower", {arg("band", kInt), arg("value", kDouble)},
         "paProfileVersion", 1, kRadioIdentitySessionProtocolMinor},
        // Band stack plan Task 4 (bandStackVersion 1): the Core's band stack.
        // `band` is a band key name, shortwave and GEN included; `ids` is a
        // JSON array of entry ids, as text.
        {"bandStack.press",
         {arg("sliceId", kInt), arg("band", kUtf8), arg("direction", kUtf8),
          optionalArg("viewCenterHz", kInt), optionalArg("viewSpanHz", kInt)},
         "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.step",
         {arg("sliceId", kInt), arg("direction", kUtf8), optionalArg("viewCenterHz", kInt),
          optionalArg("viewSpanHz", kInt)},
         "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.goTo",
         {arg("sliceId", kInt), arg("entryId", kUtf8), optionalArg("viewCenterHz", kInt),
          optionalArg("viewSpanHz", kInt)},
         "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.add",
         {arg("sliceId", kInt), optionalArg("viewCenterHz", kInt), optionalArg("viewSpanHz", kInt)},
         "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.saveHere",
         {arg("sliceId", kInt), arg("entryId", kUtf8), optionalArg("viewCenterHz", kInt),
          optionalArg("viewSpanHz", kInt)},
         "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.edit",
         {arg("entryId", kUtf8), optionalArg("name", kUtf8), optionalArg("locked", kBool)},
         "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.delete", {arg("entryId", kUtf8)}, "bandStackVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"bandStack.reorder", {arg("band", kUtf8), arg("ids", kUtf8)}, "bandStackVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"bandStack.setReturn",
         {arg("band", kUtf8), arg("mode", kUtf8), optionalArg("entryId", kUtf8)},
         "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.clear", {optionalArg("band", kUtf8)}, "bandStackVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"bandStack.reseed", {}, "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.options",
         {optionalArg("dupeProtection", kBool), optionalArg("expiryMinutes", kInt),
          optionalArg("dwellSeconds", kInt)},
         "bandStackVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"bandStack.restoreExpired", {arg("batchId", kUtf8)}, "bandStackVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Transverters (transvertersVersion 1): Setup's changes to the Core's
        // transverters. `fields` is a JSON object, as text, of the fields that
        // changed, named as in the `transverters` object. The answer to add
        // carries the slot taken.
        {"transverter.add", {}, "transvertersVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"transverter.set", {arg("slot", kInt), arg("fields", kUtf8)}, "transvertersVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"transverter.remove", {arg("slot", kInt)}, "transvertersVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"transverter.setTunePower", {arg("enabled", kBool)}, "transvertersVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"transverter.setPower", {arg("slot", kInt), arg("percent", kInt)},
         "transvertersVersion", 1, kRadioIdentitySessionProtocolMinor},
        // Recording plan Task 5 (recordingsVersion 1): the Core's recordings.
        // `slice` is a slice id; `ids` is a JSON array of recording ids, as
        // text. The answers to list and export carry values.
        {"recordings.start", {arg("slice", kInt)}, "recordingsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"recordings.stop", {arg("slice", kInt)}, "recordingsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Recording plan Task 7: `slice` and `kind` (Contact, WholePan,
        // Sound) narrow the list; `reader` comes back in the answer.
        {"recordings.list",
         {arg("offset", kInt), arg("count", kInt), optionalArg("slice", kInt),
          optionalArg("kind", kUtf8), optionalArg("reader", kInt)},
         "recordingsVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"recordings.play", {arg("id", kUtf8)}, "recordingsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"recordings.stopPlay", {}, "recordingsVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"recordings.seek", {arg("positionMs", kInt)}, "recordingsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"recordings.rename", {arg("id", kUtf8), arg("name", kUtf8)}, "recordingsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"recordings.delete", {arg("ids", kUtf8)}, "recordingsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"recordings.export", {arg("id", kUtf8), arg("offset", kInt)}, "recordingsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"recordings.setSettings",
         {optionalArg("keepMyVoice", kBool), optionalArg("sidesApart", kBool),
          optionalArg("autoStart", kBool), optionalArg("autoStop", kBool),
          optionalArg("quietMinutes", kInt), optionalArg("format", kUtf8),
          optionalArg("disk", kUtf8),
          // Recording plan Task 10 (recordingsVersion 2): the on-air switches.
          optionalArg("onAirUseTxEq", kBool), optionalArg("onAirUseCompressor", kBool),
          optionalArg("onAirUseLeveler", kBool), optionalArg("onAirUseCfc", kBool),
          optionalArg("onAirUsePhaseRotator", kBool),
          // Recording plan Task 21 (recordingsVersion 4): the Digital
          // Spectrum Recorder's settings.
          optionalArg("dsrEnabled", kBool), optionalArg("dsrDisk", kUtf8),
          optionalArg("dsrSizeLimitGb", kInt),
          // recordingsVersion 5: how loud each side goes into a recording.
          optionalArg("receiveLevelDb", kInt), optionalArg("myVoiceLevelDb", kInt)},
         "recordingsVersion", 1, kRadioIdentitySessionProtocolMinor},
        // Recording plan Task 11 (recordingsVersion 3): the voice keyer.
        // `n` is a message, 1 to 8. send keys the radio as the requester;
        // the import is beginImport, chunks of base64 `data` in order, then
        // finishImport, one at a time per session (the dspAssets pattern).
        {"voiceKeyer.send", {arg("n", kInt)}, "recordingsVersion", 3, kRadioIdentitySessionProtocolMinor},
        {"voiceKeyer.stop", {}, "recordingsVersion", 3, kRadioIdentitySessionProtocolMinor},
        // `imported` (JJ, 2026-11-16): a file the operator chose, sent at the
        // fixed level; absent (an older client) is false, the mic gain.
        {"voiceKeyer.beginImport",
         {arg("n", kInt), arg("name", kUtf8), arg("size", kInt), optionalArg("imported", kBool)},
         "recordingsVersion", 3, kRadioIdentitySessionProtocolMinor},
        {"voiceKeyer.chunk", {arg("data", kUtf8)}, "recordingsVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"voiceKeyer.finishImport", {}, "recordingsVersion", 3, kRadioIdentitySessionProtocolMinor},
        {"voiceKeyer.export", {arg("n", kInt), arg("offset", kInt)}, "recordingsVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"voiceKeyer.rename", {arg("n", kInt), arg("name", kUtf8)}, "recordingsVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"voiceKeyer.clear", {arg("n", kInt)}, "recordingsVersion", 3, kRadioIdentitySessionProtocolMinor},
        {"voiceKeyer.setRepeat", {arg("on", kBool), arg("delaySec", kInt)}, "recordingsVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"voiceKeyer.listen", {arg("n", kInt)}, "recordingsVersion", 3, kRadioIdentitySessionProtocolMinor},
        // Recording plan Task 22 (recordingsVersion 4): rewind sound. A slice
        // plays the past from the Digital Spectrum Recorder (`utcNs`, ns
        // since 1970 UTC, at `frequencyHz`), goes live again, or moves to
        // another moment. None keys the radio.
        {"dsr.rewind", {arg("slice", kInt), arg("utcNs", kInt), arg("frequencyHz", kInt)},
         "recordingsVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"dsr.live", {arg("slice", kInt)}, "recordingsVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"dsr.seek", {arg("slice", kInt), arg("utcNs", kInt)}, "recordingsVersion", 4,
         kRadioIdentitySessionProtocolMinor},
        // Recording plan Task 23 (recordingsVersion 4): the past picture.
        // The window sends its pan's own FFT settings (as its display
        // subscription does) and a slice on that pan, naming the receiver.
        {"dsr.rows",
         {arg("slice", kInt), arg("fromUtcNs", kInt), arg("toUtcNs", kInt), arg("rowCount", kInt),
          arg("fftSize", kInt), arg("windowType", kInt), arg("centreHz", kInt), arg("spanHz", kInt),
          arg("pixels", kInt)},
         "recordingsVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"dsr.spectrum",
         {arg("slice", kInt), arg("utcNs", kInt), arg("fftSize", kInt), arg("windowType", kInt),
          arg("centreHz", kInt), arg("spanHz", kInt), arg("pixels", kInt)},
         "recordingsVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"dsr.hours", {}, "recordingsVersion", 4, kRadioIdentitySessionProtocolMinor},
        // Recording plan Task 25 (recordingsVersion 4): SAVE a stretch of the
        // Digital Spectrum Recorder (`kind` WholePan or Sound, as the index
        // names kinds), sound only from a saved whole-pan stretch, and a
        // saved whole-pan stretch opened on slice A like rewind. None keys
        // the radio.
        // `slice` (2026-11-19, optional): whose sound `Sound` keeps; slice A
        // when left out, as before.
        {"dsr.saveStretch", {arg("fromUtcNs", kInt), arg("toUtcNs", kInt), arg("kind", kUtf8),
                             optionalArg("slice", kInt)},
         "recordingsVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"recordings.saveSoundOnly", {arg("id", kUtf8)}, "recordingsVersion", 4,
         kRadioIdentitySessionProtocolMinor},
        {"recordings.openStretch", {arg("id", kUtf8)}, "recordingsVersion", 4,
         kRadioIdentitySessionProtocolMinor},
        // Recording plan Task 26 (recordingsVersion 4): Setup's "Erase what
        // is kept now", after its confirm. Saved stretches stay; the
        // recorder goes on from now. Never keys the radio.
        {"dsr.eraseAll", {}, "recordingsVersion", 4, kRadioIdentitySessionProtocolMinor},
        {"paProfile.setUseMax", {arg("band", kInt), arg("on", kBool)}, "paProfileVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's RF-Kit RF2K-S and the station TCI server (R-R3-47,
        // R-R3-48).
        {"configureRfKit", {arg("host", kUtf8), arg("port", kInt)},
         "remoteRfKitControlVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"disconnectRfKit", {}, "remoteRfKitControlVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        {"setRfKitEnabled", {arg("enabled", kBool)}, "remoteRfKitControlVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        {"resetRfKitError", {}, "remoteRfKitControlVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        // The RF-Kit's OPERATE and STANDBY, antenna, TCI mode and saved
        // address (R-R3-49, parity Task 10).
        {"setRfKitOperate", {arg("on", kBool)}, "remoteRfKitControlVersion", 4,
         kRadioIdentitySessionProtocolMinor},
        {"setRfKitAntenna", {arg("port", kInt)}, "remoteRfKitControlVersion", 4,
         kRadioIdentitySessionProtocolMinor},
        {"setRfKitTciMode", {}, "remoteRfKitControlVersion", 4,
         kRadioIdentitySessionProtocolMinor},
        {"setRfKitAddress", {arg("host", kUtf8), arg("port", kInt)},
         "remoteRfKitControlVersion", 4, kRadioIdentitySessionProtocolMinor},
        // Task 42: station-owned transmit-coupled accessory actions.
        {"amp.operate", {}, "accessoryTxVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"amp.standby", {}, "accessoryTxVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"tuner.tune", {}, "accessoryTxVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"tuner.operate", {arg("on", kBool)}, "accessoryTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"tuner.bypass", {arg("on", kBool)}, "accessoryTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"tuner.antenna", {arg("port", kInt)}, "accessoryTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"rfkit.operate", {}, "accessoryTxVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"rfkit.standby", {}, "accessoryTxVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"rfkit.antenna", {arg("port", kInt)}, "accessoryTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"notifyStationSpotClick",
         {arg("sliceId", kInt), arg("spotIndex", kInt), arg("call", kUtf8), arg("hz", kDouble)},
         "stationTciVersion", 3, kRadioIdentitySessionProtocolMinor},
        {"setStationTci", {arg("enabled", kBool), arg("port", kInt)}, "stationTciVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's station TCI server's options and apps (R-R3-48,
        // R-R3-42, parity Task 23).
        {"setStationTciOptions",
         {arg("emulateExpertSdr3", kBool), arg("emulateSunSdr2Pro", kBool),
          arg("cwluBecomesCw", kBool), arg("sendInitialState", kBool)},
         "stationTciVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"disconnectStationTciClient", {arg("id", kUtf8)}, "stationTciVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        // JJ's ruling of 2026-09-28: the rest of the Core's TCI server
        // settings, any of them at once (StationTciModel::settingsTable()).
        {"setStationTciSettings",
         {optionalArg("rateLimitMs", kInt), optionalArg("cwBecomesCwuAbove10mhz", kBool),
          optionalArg("iqSwap", kBool), optionalArg("alwaysStreamIq", kBool),
          optionalArg("audioBlockSamples", kInt), optionalArg("txChannel", kInt),
          optionalArg("rxSensorIntervalMs", kInt), optionalArg("txSensorIntervalMs", kInt),
          optionalArg("forgetRx2VfoBOnDisconnect", kBool),
          optionalArg("useRx1VfoaForRx2Vfoa", kBool), optionalArg("copyRx2VfobToVfoa", kBool)},
         "stationTciSettingsVersion", 1, kRadioIdentitySessionProtocolMinor},
        // CAT setup from a connected desktop: the Core's CAT channels, its
        // global settings, its tester and its serial ports (CatService).
        {"setStationCatChannel", {arg("channel", kInt), arg("config", kUtf8)},
         "stationCatVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"setStationCatGlobal", {arg("config", kUtf8)}, "stationCatVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"testStationCatCommand",
         {arg("requestId", kInt), arg("channel", kInt), arg("command", kUtf8)},
         "stationCatVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"refreshStationCatDevices", {}, "stationCatVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's accessory records and settings (R-R3-47, R-R3-22).
        {"setTxInterlockPolicy",
         {arg("mode", kInt), arg("graceMs", kInt), arg("swrGateEnabled", kBool),
          arg("swrGateMax", kDouble)},
         "accessoryDataVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"setPgxlPowerCap", {arg("enabled", kBool), arg("watts", kInt)},
         "accessoryDataVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"clearAccessoryFaults", {arg("device", kUtf8)}, "accessoryDataVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's antenna rotor (rotor control plan Task 4b).
        {"setRotorTarget", {arg("azimuthDeg", kDouble), arg("elevationDeg", kDouble)},
         "remoteRotorControlVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"turnRotorToCall", {arg("call", kUtf8), arg("longPath", kBool)},
         "remoteRotorControlVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"stopRotor", {}, "remoteRotorControlVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"nudgeRotor", {arg("direction", kEnum), arg("active", kBool)},
         "remoteRotorControlVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"configureRotor",
         {arg("driver", kEnum), arg("serialPort", kUtf8), arg("baud", kInt), arg("host", kUtf8),
          arg("port", kInt), arg("hamlibModel", kInt), arg("axes", kEnum), arg("endStop", kEnum),
          arg("rangeDeg", kInt), arg("offsetDeg", kDouble)},
         "remoteRotorControlVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"disconnectRotor", {}, "remoteRotorControlVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"setRotorPresets", {arg("presets", kUtf8)}, "remoteRotorControlVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"refreshRotorPorts", {}, "remoteRotorControlVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Roundtable plan Task 11 (stationRoundtableVersion 1): the Core's
        // Roundtable connection. Ids travel as their decimal text.
        {"roundtable.post", {arg("roomId", kUtf8), arg("text", kUtf8), arg("clientId", kUtf8)},
         "stationRoundtableVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"roundtable.postAt", {arg("sliceId", kInt), arg("hz", kInt), arg("family", kUtf8),
                                arg("text", kUtf8), arg("clientId", kUtf8)},
         "stationRoundtableVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"roundtable.history", {arg("ids", kUtf8)},
         "stationRoundtableVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"roundtable.readAt", {arg("hz", kInt), arg("family", kUtf8)},
         "stationRoundtableVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"roundtable.unreadAt", {arg("hz", kInt), arg("family", kUtf8)},
         "stationRoundtableVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"roundtable.delete", {arg("messageId", kUtf8)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.name", {arg("turnId", kUtf8), arg("name", kUtf8)},
         "stationRoundtableVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"roundtable.report", {arg("kind", kUtf8), arg("target", kUtf8), arg("reason", kUtf8)},
         "stationRoundtableVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"roundtable.read", {arg("roomId", kUtf8)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.unread", {arg("roomId", kUtf8)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.setHidden", {arg("hidden", kBool)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.answerFirstRun", {arg("live", kBool)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.mute", {arg("callsign", kUtf8)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.unmute", {arg("callsign", kUtf8)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.markMentionRead", {arg("upToMs", kInt)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.webSignIn", {}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"roundtable.deleteArchive", {arg("confirm", kUtf8)}, "stationRoundtableVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's radio hardware (R-R3-46).
        {"requestIoBoardProbe", {}, "radioHardwareVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        {"setAlexRxAntenna", {arg("band", kInt), arg("antenna", kInt), arg("rxOnly", kBool)},
         "radioHardwareVersion", 3, kRadioIdentitySessionProtocolMinor},
        {"setAlexRxAntennaForRadio",
         {arg("mac", kUtf8), arg("band", kInt), arg("antenna", kInt), arg("rxOnly", kBool)},
         "radioAntennaRowsVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"setAlexBpfMode", {arg("chain", kInt), arg("mode", kInt)}, "radioHardwareVersion", 4,
         kRadioIdentitySessionProtocolMinor},
        // iPhone app plan Task 34 (R-IOS-02, ruling 8.10): move the TX flag
        // to one of the holder's slices, by its id (never a list position).
        {"tx.setTxSlice", {arg("sliceId", kInt)}, "remoteTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // iPhone app plan Task 35 (R-IOS-13): keying from a device. Each is
        // sent three times as the same command; the Core acts once.
        {"tx.setMicSource", {arg("source", kUtf8)}, "radioMicVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        {"tx.key", {arg("trigger", kUtf8)}, "remoteTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"tx.unkey", {arg("epoch", kInt)}, "remoteTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"tx.tune", {arg("on", kBool)}, "remoteTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"tx.twoTone", {arg("on", kBool)}, "remoteTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Setup > Test's two Thetis frequency presets change both mirrored
        // frequencies as one request, so a remote renderer needs no local
        // assumptions about either preset.
        {"tx.twoTonePreset", {arg("name", kUtf8)}, "setupDescriptionVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // iPhone app plan Task 37 (R-IOS-13): the transmit watchdog's
        // keepalive, every 100 ms while the device is keyed or has VOX
        // armed. Sent once each (a lost one is overtaken by the next).
        {"tx.keepalive", {arg("sequence", kInt), arg("epoch", kInt), optionalArg("cwEpoch", kInt)}, "remoteTxVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // iPhone app plan Task 77 (R-IOS-02, R-IOS-03; rulings 8.4, 8.6,
        // 8.7): take transmit without keying; and the Tuner Genius
        // autotune from a device, a key under the holder rules.
        {"tx.take",
         {{"holderEpoch", MirrorWireKind::Int64, true}, {"shownKeyed", MirrorWireKind::Bool, true}},
         "remoteTxVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"tx.tunerTune", {arg("on", kBool)}, "remoteTxVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        // CW transmit (R-CW-49): CW from the device that holds transmit,
        // sent by the Core's CWX sender behind its keying gate. cw.key holds
        // the hand key; the Core releases it 3 s after its last press.
        {"cw.send", {arg("text", kUtf8)}, "remoteCwVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"cw.memory", {arg("number", kInt)}, "remoteCwVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"cw.stop", {}, "remoteCwVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"cw.key", {arg("down", kBool)}, "remoteCwVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Hot keys (R-HK-13): dot and dash on the radio's own keyer, released
        // 3 s after the last press as cw.key is.
        {"cw.paddle", {arg("dot", kBool), arg("dash", kBool)}, "remoteCwVersion", 3,
         kRadioIdentitySessionProtocolMinor},
        {"setAlexTxAntenna", {arg("band", kInt), arg("antenna", kInt)},
         "radioHardwareVersion", 6, kRadioIdentitySessionProtocolMinor},
        {"setAlexTxAntennaForRadio", {arg("mac", kUtf8), arg("band", kInt), arg("antenna", kInt)},
         "radioAntennaRowsVersion", 1, kRadioIdentitySessionProtocolMinor},
        // HL2 Options' I2C tool and Pin Control (R-R3-46, parity Task 14).
        {"requestIoBoardI2c",
         {arg("bus", kInt), arg("address", kInt), arg("register", kInt), arg("write", kBool),
          arg("value", kInt)},
         "radioHardwareVersion", 7, kRadioIdentitySessionProtocolMinor},
        {"setIoBoardOutput", {arg("pin", kInt), arg("on", kBool)}, "radioHardwareVersion", 7,
         kRadioIdentitySessionProtocolMinor},
        // Parity ruling C4: the radio's sample rate, every receiver and the
        // radio's own rate, as a local window's Radio Info change.
        {"setRadioSampleRate", {arg("rateHz", kInt)}, "radioHardwareVersion", 9,
         kRadioIdentitySessionProtocolMinor},
        // Level Cal: Setup's Reset, the meter and display calibration back
        // to the radio's defaults.
        {"resetLevelCalibration", {}, "radioHardwareVersion", 12,
         kRadioIdentitySessionProtocolMinor},
        // Level Cal: the Core's calibration run on one slice, and its stop.
        {"startLevelCalibration",
         {arg("levelDbm", kDouble), arg("frequencyHz", kDouble), arg("sliceId", kInt)},
         "radioHardwareVersion", 12, kRadioIdentitySessionProtocolMinor},
        {"cancelLevelCalibration", {}, "radioHardwareVersion", 12,
         kRadioIdentitySessionProtocolMinor},
        // PA gain calibration: the Core's run over the named bands, and the
        // answers of the device that started it.
        {"startPaGainCalibration", {arg("bands", kUtf8)}, "paGainCalibrationVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"paGainCalibration", {arg("action", kUtf8)}, "paGainCalibrationVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Power limits: one band's RF Power or Tune limit.
        {"setPowerLimit", {arg("slider", kUtf8), arg("band", kUtf8), arg("watts", kInt)},
         "powerLimitsVersion", 1, kRadioIdentitySessionProtocolMinor},
        // The AMP button: the output pins ticked for an amplifier.
        {"setOutputAmp", {arg("on", kBool)}, "outputPinsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Zero beat: Thetis's zero beat on one slice, run by the Core.
        {"zeroBeat", {arg("sliceId", kInt)}, "zeroBeatVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Receive plugins phase 2: a slice's plugin (FX) on the Core.
        {"rxPlugins.choose", {arg("sliceId", kInt), arg("identifier", kUtf8)},
         "rxPluginsVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"rxPlugins.clear", {arg("sliceId", kInt)}, "rxPluginsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"rxPlugins.setOn", {arg("sliceId", kInt), arg("on", kBool)},
         "rxPluginsVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"rxPlugins.setParameter",
         {arg("sliceId", kInt), arg("parameterId", kInt), arg("value", kDouble)},
         "rxPluginsVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"rxPlugins.scan", {arg("force", kBool)}, "rxPluginsVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The filter graph's curve (R-R3-49, parity Task 16).
        {"dsp.filterResponse", {arg("sliceId", kInt), arg("highResolution", kBool)},
         "dspInfoVersion", 1, kRadioIdentitySessionProtocolMinor},
        // Record streams and the Core's spot sources (R-IOS-25, R-R3-49,
        // parity Task 19).
        {"records.subscribe", {arg("stream", kUtf8), arg("backlog", kInt)},
         "recordStreamVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"records.unsubscribe", {arg("stream", kUtf8)}, "recordStreamVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"spots.connect", {arg("source", kUtf8)}, "recordStreamVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"spots.disconnect", {arg("source", kUtf8)}, "recordStreamVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"spots.sendCommand", {arg("source", kUtf8), arg("text", kUtf8)},
         "recordStreamVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"spots.clearAll", {}, "recordStreamVersion", 1, kRadioIdentitySessionProtocolMinor},
        // The AM Mod Monitor's RESET (R-IOS-13, R-R3-49): the Core's
        // analyzer for a source, 0 TX I/Q or 1 PA feedback.
        {"txModMonitor.reset", {arg("source", kInt)}, "txModMonitorVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"txSsbModMonitor.reset", {arg("source", kInt)}, "txSsbModMonitorVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's radio (R-IOS-18, R-R3-49, parity Task 21).
        {"station.selectRadio", {arg("mac", kUtf8)}, "stationRadiosVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"station.rescanRadios", {}, "stationRadiosVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"station.setRadioModel", {arg("mac", kUtf8), arg("model", kInt)},
         "stationRadiosVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"station.forgetRadio", {arg("mac", kUtf8)}, "stationRadiosVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"station.validateSettings", {arg("mac", kUtf8)}, "settingsHygieneVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"station.forgetSettings", {arg("mac", kUtf8)}, "settingsHygieneVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // G-38: Diagnostics' Repair invalid settings from a remote window.
        {"station.repairSettings", {arg("mac", kUtf8)}, "settingsHygieneVersion", 2,
         kRadioIdentitySessionProtocolMinor},
        // The Core's FreeDV Reporter (R-IOS-26, R-R3-49, iPhone plan Task
        // 22, parity Task 20).
        {"freedv.setMessage", {arg("text", kUtf8)}, "stationFreedvVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"freedv.sendQsy", {arg("callsign", kUtf8), arg("frequencyHz", kInt)},
         "stationFreedvVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"freedv.setHidden", {arg("on", kBool)}, "stationFreedvVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's reports to the HamDV map (R-DV-14), to a peer whose
        // hello declared hamdv.
        {"hamdv.start", {}, "stationHamdvVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"hamdv.stop", {}, "stationHamdvVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"hamdv.setAutoStart", {arg("on", kBool)}, "stationHamdvVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"hamdv.setMessage", {arg("text", kUtf8)}, "stationHamdvVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's support bundle and logging categories (R-R3-49,
        // R-IOS-18, parity Task 22, iPhone plan Task 25).
        {"support.collect", {}, "supportBundleVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"support.setLogCategories", {arg("categories", kUtf8)}, "supportBundleVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Neural noise reduction.
        {"nnr.setDiagnostics",
         {arg("sliceId", kInt), arg("testMode", kInt), arg("outputMode", kInt)},
         "nnrVersion", 1, kDspControlSessionProtocolMinor},
        {"nnr.resetTuning", {arg("sliceId", kInt)}, "nnrVersion", 1,
         kDspControlSessionProtocolMinor},
        {"nnr.tryAgain", {arg("sliceId", kInt)}, "nnrVersion", 1,
         kNnrLimitSessionProtocolMinor},
        {"nnr.applyModelSelection", {arg("revision", kInt)}, "dspAssetVersion", 1,
         kDspControlSessionProtocolMinor},
        // DSP assets (DspAssetService::execute).
        {"dspAssets.list", {}, "dspAssetVersion", 1, kDspControlSessionProtocolMinor},
        {"dspAssets.beginImport",
         {arg("kind", kInt), arg("label", kUtf8), arg("size", kInt), arg("hash", kUtf8),
          arg("radioIdentity", kUtf8)},
         "dspAssetVersion", 1, kDspControlSessionProtocolMinor},
        {"dspAssets.chunk",
         {arg("transferId", kUtf8), arg("offset", kInt), arg("data", kUtf8)},
         "dspAssetVersion", 1, kDspControlSessionProtocolMinor},
        {"dspAssets.finishImport", {arg("transferId", kUtf8)}, "dspAssetVersion", 1,
         kDspControlSessionProtocolMinor},
        {"dspAssets.cancelImport", {arg("transferId", kUtf8)}, "dspAssetVersion", 1,
         kDspControlSessionProtocolMinor},
        {"dspAssets.export", {arg("id", kUtf8), arg("offset", kInt)}, "dspAssetVersion", 1,
         kDspControlSessionProtocolMinor},
        {"dspAssets.selectNnrModel", {arg("slot", kInt), arg("id", kUtf8)},
         "dspAssetVersion", 1, kDspControlSessionProtocolMinor},
        {"dspAssets.selectNr3Model", {arg("id", kUtf8)}, "dspAssetVersion", 2,
         kDspControlSessionProtocolMinor},
        // PureSignal (PureSignalSessionFacade::actionVerb and the display
        // subscription handled here).
        {"ps3.subscribeDisplay", {arg("enabled", kBool)}, "psDisplayVersion", 1,
         kMediaSessionProtocolMinor},
        {"ps3.off", {}, "psAlgorithmVersion", 3, kDspControlSessionProtocolMinor},
        {"ps3.single", {}, "psAlgorithmVersion", 3, kDspControlSessionProtocolMinor},
        {"ps3.automatic", {}, "psAlgorithmVersion", 3, kDspControlSessionProtocolMinor},
        {"ps3.applyCurrent", {}, "psAlgorithmVersion", 3, kDspControlSessionProtocolMinor},
        {"ps3.twoTone", {arg("enabled", kBool)}, "psAlgorithmVersion", 3,
         kDspControlSessionProtocolMinor},
        {"ps3.saveCorrection", {arg("label", kUtf8)}, "psAlgorithmVersion", 3,
         kDspControlSessionProtocolMinor},
        {"ps3.restoreCorrection", {arg("assetId", kUtf8)}, "psAlgorithmVersion", 3,
         kDspControlSessionProtocolMinor},
        // Notches (R-R3-21 / R-R3-09).
        {"notch.add", {arg("sliceId", kInt), arg("centreHz", kDouble), arg("widthHz", kDouble)},
         "notchControlVersion", 1, kDspControlSessionProtocolMinor},
        {"notch.move", {arg("id", kInt), arg("centreHz", kDouble), arg("widthHz", kDouble)},
         "notchControlVersion", 1, kDspControlSessionProtocolMinor},
        {"notch.setActive", {arg("id", kInt), arg("active", kBool)}, "notchControlVersion", 1,
         kDspControlSessionProtocolMinor},
        {"notch.delete", {arg("id", kInt)}, "notchControlVersion", 1,
         kDspControlSessionProtocolMinor},
        // R-IOS-27, R-IOS-06: the desktop's +TNF on a slice.
        {"notch.addAtSlice", {arg("sliceId", kInt)}, "notchControlVersion", 2,
         kDspControlSessionProtocolMinor},
        // The Core's paired devices, its name, its key backup and its old
        // pairing token (iPhone app Task 13, R-IOS-08).
        {"devices.revoke", {arg("id", kUtf8)}, "deviceAdminVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"station.rename", {arg("label", kUtf8)}, "deviceAdminVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"station.acknowledgeKeyBackup", {}, "deviceAdminVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"station.retireToken", {}, "deviceAdminVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // The Core's pairing window (iPhone app Task 14, R-IOS-08).
        {"pairing.open", {}, "pairingVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"pairing.close", {}, "pairingVersion", 1, kRadioIdentitySessionProtocolMinor},
        // Leaving the Core on purpose (iPhone app Task 71, R-IOS-02).
        {"session.leave", {}, "sessionHolderVersion", 1, kRadioIdentitySessionProtocolMinor},
        // Answering the Core's questions and taking back (iPhone app Task
        // 74, R-IOS-30; the several-devices design, section 10.4).
        {"confirm.proceed",
         {{"id", MirrorWireKind::Int64, false}, {"choice", MirrorWireKind::Int64, false}},
         "sessionHolderVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"confirm.cancel", {{"id", MirrorWireKind::Int64, false}}, "sessionHolderVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        {"notice.takeBack", {{"id", MirrorWireKind::Int64, false}}, "sessionHolderVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Moving a session to another connection (iPhone app plan Task 29,
        // R-IOS-16; the link document, section 21.2). StationServer answers
        // it itself; the dispatcher never routes it.
        {"session.pathTicket", {}, "controlSwitchVersion", 1,
         kRadioIdentitySessionProtocolMinor},
        // Slice control plan Task 4: listening to another device's slice
        // and taking or releasing control of one, each naming the slice by
        // its id and incarnation (`access:<id>`), take and release with the
        // control revision the device saw.
        {"diversity.setAutoNull",
         {arg("enabled", kBool), arg("stateRevision", kInt), arg("sourceSliceId", kInt),
          arg("sourceIncarnation", kInt), arg("sourceControlRevision", kInt)},
         "diversityControlVersion", 2, kRadioIdentitySessionProtocolMinor},
        {"diversity.setTarget",
         {arg("enabled", kBool), arg("stateRevision", kInt), arg("sourceSliceId", kInt),
          arg("sourceIncarnation", kInt), arg("sourceControlRevision", kInt),
          arg("targetSliceId", kInt), arg("targetIncarnation", kInt), arg("targetControlRevision", kInt)},
         "diversityControlVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"slice.listen", {arg("sliceId", kInt), arg("incarnation", kInt)}, "sliceAccessVersion",
         1, kRadioIdentitySessionProtocolMinor},
        {"slice.stopListening", {arg("sliceId", kInt), arg("incarnation", kInt)},
         "sliceAccessVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"slice.takeControl",
         {arg("sliceId", kInt), arg("incarnation", kInt), arg("controlRevision", kInt)},
         "sliceAccessVersion", 1, kRadioIdentitySessionProtocolMinor},
        {"slice.release",
         {arg("sliceId", kInt), arg("incarnation", kInt), arg("controlRevision", kInt)},
         "sliceAccessVersion", 1, kRadioIdentitySessionProtocolMinor},
        // Slice control plan Task 6: a listener's own level (0..1) and mute
        // for a slice it hears; the controller's AF is not touched.
        {"slice.setListenLevel",
         {arg("sliceId", kInt), arg("incarnation", kInt), arg("level", kDouble),
          arg("muted", kBool)},
         "sliceAccessVersion", 1, kRadioIdentitySessionProtocolMinor},
    };
    return specs;
}

QString SessionCommandDispatcher::radioAntennaRowRefusal(const SessionMessage& invoke,
                                                          const RadioModel* radioModel)
{
    const bool rx = invoke.commandVerb == "setAlexRxAntennaForRadio";
    const bool tx = invoke.commandVerb == "setAlexTxAntennaForRadio";
    if (!rx && !tx) {
        return {};
    }

    QString mac;
    int band = 0;
    int antenna = 0;
    QVariant rxOnly;
    const auto exactInt64 = [&invoke](const QByteArray& name, int* value) {
        for (const MirrorUpdate& argument : invoke.arguments) {
            if (argument.name != name) {
                continue;
            }
            return argument.kind == MirrorWireKind::Int64
                && argument.value.typeId() == QMetaType::LongLong
                && findIntArgument(invoke.arguments, name, value) == ArgumentStatus::Ok;
        }
        return false;
    };
    if (!hasExactlyArguments(invoke.arguments, rx
            ? std::initializer_list<QByteArray>{"mac", "band", "antenna", "rxOnly"}
            : std::initializer_list<QByteArray>{"mac", "band", "antenna"})
        || !findUtf8Argument(invoke.arguments, "mac", &mac)
        || !exactInt64("band", &band) || !exactInt64("antenna", &antenna)
        || (rx && (!hasWireKind(invoke.arguments, "rxOnly", MirrorWireKind::Bool)
                   || !findArgument(invoke.arguments, "rxOnly", &rxOnly)
                   || rxOnly.typeId() != QMetaType::Bool))) {
        return QStringLiteral("The Core could not read this request.");
    }
    // A band number: 160m .. XVTR (0-13), 2 m (27, R-IOS-26) or a
    // transverter's band (28-41).
    if (band < 0 || band >= static_cast<int>(Band::Count)
        || !hasPerBandState(static_cast<Band>(band))) {
        return QStringLiteral("The Core keeps antennas for 160 m to 6 m, 2 m, GEN, WWV and transverters.");
    }
    // The shared-setting classifier reads this row before the facade's
    // setter. Reject an unusable port here so no other device is asked to
    // confirm a change the existing one-band setter would refuse.
    // RX-only: 0..5, Thetis's checkbox sum (AlexController::kRxOnlyAntMax).
    // StationServer::radioAntennaRowRefusal keeps 4 and 5 from a peer that
    // did not declare radioAntennaRows 2.
    const bool receiveOnly = rx && rxOnly.toBool();
    if (antenna < (receiveOnly ? 0 : 1)
        || antenna > (receiveOnly ? AlexController::kRxOnlyAntMax : 3)) {
        return receiveOnly
            ? QStringLiteral("The receive-only input is a value from 0 to 5.")
            : QStringLiteral("Antennas are numbered 1 to 3.");
    }
    if (radioModel == nullptr || radioModel->thread() != QThread::currentThread()
        || radioModel->role() != RadioModel::Role::Local
        || !radioModel->boardCapabilities().hasAlexFilters
        || radioModel->alexAntennaFacade() == nullptr
        || !radioModel->alexAntennaFacade()->isBound()) {
        return QStringLiteral("The Core has no antenna settings ready.");
    }
    const QString current = radioModel->currentRadioMac();
    if (mac.isEmpty() || AppSettings::normalizedRadioMac(mac) != mac
        || current.isEmpty() || AppSettings::normalizedRadioMac(current) != current
        || mac != current) {
        return QStringLiteral("This antenna change is for another radio or a disconnected radio.");
    }
    return {};
}

SessionCommandDispatcher::SessionCommandDispatcher(RadioModel* radioModel, QObject* parent)
    : QObject(parent)
    , m_radioModel(radioModel)
{
    if (radioModel) {
        connect(radioModel->pureSignalFacade(), &PureSignalSessionFacade::actionResult,
                this, [this](quint32 id, Ps3ActionPhase phase, const QString& reason,
                             QVariantMap values) {
            const auto found = m_pureSignalCommands.constFind(id);
            if (found == m_pureSignalCommands.cend()) {
                return;
            }
            const PendingPureSignalCommand command = *found;
            QString state;
            switch (phase) {
            case Ps3ActionPhase::Accepted: state = "accepted"; break;
            case Ps3ActionPhase::Pending: state = "pending"; break;
            case Ps3ActionPhase::Completed: state = "completed"; break;
            case Ps3ActionPhase::Failed: state = "failed"; break;
            }
            if (phase == Ps3ActionPhase::Completed || phase == Ps3ActionPhase::Failed) {
                m_pureSignalCommands.remove(id);
            }
            values.insert("phase", state);
            emitResultAs(command.owner, SessionMessages::commandResult(command.verb, command.commandId,
                phase != Ps3ActionPhase::Failed, reason, {"pureSignal"},
                dspCommandValues(values).value_or(QList<MirrorUpdate>{})));
        });
    }
}

void SessionCommandDispatcher::setSessionOwner(const QString& owner)
{
    // iPhone app Task 72: before, this also cancelled the previous owner's
    // jobs and reset the session state, because there was one session. The
    // owner now changes with every dispatch; those two are their own calls.
    m_sessionOwner = owner;
}

SessionCommandDispatcher::DispatchContext
SessionCommandDispatcher::exchangeDispatchContext(DispatchContext context)
{
    DispatchContext previous{m_sessionOwner, m_requester, m_requesterSharesSlices,
                             m_pureSignalArmingOffered, m_transmitSettingsOnAir, m_resultOwner};
    setSessionOwner(context.owner);
    setRequester(context.requester);
    setRequesterSharesSlices(context.requesterSharesSlices);
    setPureSignalArmingOffered(context.pureSignalArmingOffered);
    setTransmitSettingsOnAir(context.transmitSettingsOnAir);
    m_resultOwner = std::move(context.resultOwner);
    return previous;
}

void SessionCommandDispatcher::endSessionOwner(const QString& owner)
{
    if (m_radioModel && !owner.isEmpty()) {
        m_radioModel->dspAssets()->cancelOwner(owner);
        // Recording plan Task 11: a voice message the session was loading,
        // and its file, go with it.
        if (RecordingService* recordings = m_radioModel->recordingService()) {
            if (VoiceKeyer* voice = recordings->voiceKeyer()) {
                voice->cancelImport(owner);
                // Fix round 2: and a repeat its message was waiting on.
                voice->sessionEnded(owner);
            }
        }
        // Rotor control plan Task 4b (contract, "The hold dead man"): a
        // turn button this session was holding lets go, and the rotor
        // stops.
        if (StationRotorController* rotor = m_radioModel->stationRotorController()) {
            const quint64 sessionId = StationServer::sessionIdOfOwner(owner);
            if (sessionId != 0) {
                rotor->sessionEnded(sessionId);
            }
        }
    }
}

void SessionCommandDispatcher::resetSessionState()
{
    m_pureSignalCommands.clear();
    if (m_radioModel) {
        for (SliceModel* slice : m_radioModel->slices()) {
            // Diagnostic modes are operator actions. A new session always
            // starts on normal audio and never replays a prior test signal.
            m_radioModel->setNnrDiagnosticMode(slice->sliceIndex(), 0, 1);
        }
    }
    // R-R3-49 (parity Task 7): the arming offer is set before each dispatch
    // (setPureSignalArmingOffered); a Core with no session offers none. A
    // Tuner Genius or Power Genius scan still due is dropped.
    m_pureSignalArmingOffered = false;
    m_transmitSettingsOnAir = false;
    ++m_sessionGeneration;
}

void SessionCommandDispatcher::dispatch(const SessionMessage& invoke)
{
    if (invoke.kind != SessionMessageKind::CommandInvoke) {
        // Not this class's concern -- a caller routing error, not a
        // command failure worth reporting back.
        return;
    }
    // iPhone app Task 13: the Core's device administration needs no radio.
    if (invoke.commandVerb == "devices.revoke" || invoke.commandVerb == "station.rename"
        || invoke.commandVerb == "station.acknowledgeKeyBackup"
        || invoke.commandVerb == "station.retireToken") {
        handleDeviceAdmin(invoke);
        return;
    }
    // iPhone app Task 14: the pairing window needs no radio either.
    if (invoke.commandVerb == "pairing.open" || invoke.commandVerb == "pairing.close") {
        handlePairingWindow(invoke);
        return;
    }
    // iPhone app Task 71: nor does leaving the Core.
    if (invoke.commandVerb == "session.leave") {
        handleSessionLeave(invoke);
        return;
    }
    // iPhone app plan Task 29: StationServer answers session.pathTicket for
    // a signed-in session before the dispatcher sees it (link section
    // 21.2). Reaching here, there is no session whose connection could
    // move.
    if (invoke.commandVerb == "session.pathTicket") {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not move this connection."), {});
        return;
    }
    // Coordinated Diversity is admitted by StationServer with both
    // participants and the current session. Standalone dispatch has no
    // admitted peer and cannot mutate it.
    if (invoke.commandVerb == "diversity.setTarget" || invoke.commandVerb == "diversity.setAutoNull") {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("Update this app and Core to move Diversity between slices."), {});
        return;
    }
    // iPhone app Task 74: an answer to the Core's question, or Take it
    // back; the Core's confirm step decides.
    if (invoke.commandVerb == "confirm.proceed" || invoke.commandVerb == "confirm.cancel"
        || invoke.commandVerb == "notice.takeBack") {
        handleConfirmAnswer(invoke);
        return;
    }
    if (m_radioModel.isNull()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core has no radio ready."), {});
        return;
    }

    if (invoke.commandVerb.startsWith("ps3.")) {
        // Task 34 (ruling 7.4): PureSignal waits while the holder is on the
        // air, two-tone and the display subscription aside.
        if (refusedWhileOnAir(invoke)) {
            return;
        }
        handlePureSignalAction(invoke);
        return;
    }

    if (invoke.commandVerb.startsWith("dspAssets.")) {
        const auto arguments = dspCommandValues(invoke.arguments);
        const auto result = arguments && !m_sessionOwner.isEmpty()
            ? m_radioModel->dspAssets()->execute(invoke.commandVerb, *arguments, m_sessionOwner)
            : DspAssetServiceResult{false, QStringLiteral("The Core could not read this request."), {}};
        const auto values = dspCommandValues(result.values);
        emit commandResultReady(SessionMessages::commandResult(invoke.commandVerb,
            invoke.commandId, result.accepted, result.reason, {}, values.value_or(QList<MirrorUpdate>{})));
        return;
    }
    if (invoke.commandVerb == "nnr.applyModelSelection") {
        quint32 revision = 0;
        QString reason;
        const bool shape = hasExactlyArguments(invoke.arguments, {"revision"});
        const QVariant value = shape ? invoke.arguments.first().value : QVariant();
        const bool integer = value.typeId() == QMetaType::Int || value.typeId() == QMetaType::UInt
            || value.typeId() == QMetaType::LongLong || value.typeId() == QMetaType::ULongLong;
        bool converted = false;
        const qlonglong wide = value.toLongLong(&converted);
        const bool valid = shape && integer && converted
            && invoke.arguments.first().kind == MirrorWireKind::Int64
            && wide > 0 && wide <= std::numeric_limits<quint32>::max();
        if (valid) {
            revision = static_cast<quint32>(wide);
        }
        const bool accepted = valid && m_radioModel->applyNnrModelSelection(revision, &reason);
        if (!valid) {
            reason = QStringLiteral("The model choice changed on the Core before this request arrived. Try again.");
        }
        emitResult(invoke.commandVerb, invoke.commandId, accepted, reason, {"dspAssets"});
        return;
    }

    // Slice control plan Task 4: listening and control, answered by the
    // Core's SliceAccessController, which checks the slice itself.
    if (invoke.commandVerb == "slice.listen" || invoke.commandVerb == "slice.stopListening"
        || invoke.commandVerb == "slice.takeControl" || invoke.commandVerb == "slice.release") {
        handleSliceAccessVerb(invoke);
        return;
    }
    if (invoke.commandVerb == "slice.setListenLevel") {
        handleSliceListenLevel(invoke);
        return;
    }
    // Slice control plan Task 4: a device that shares slices may make any
    // slice it listens to its active receive slice
    // (RadioModel::setActiveRxFor); an older window keeps today's rule.
    if (invoke.commandVerb == "setActiveSliceById" && m_requesterSharesSlices
        && !m_requester.isEmpty() && !m_sliceAccessController.isNull()) {
        int sliceId = -1;
        if (findIntArgument(invoke.arguments, "sliceId", &sliceId) == ArgumentStatus::Ok) {
            const int previous = m_radioModel->sliceOwnership()->activeRxFor(m_requester);
            const SliceAccessController::Result result =
                m_sliceAccessController->selectRx(m_requester, sliceId);
            QList<QByteArray> affected = result.affected;
            if (result.accepted && previous >= 0 && previous != sliceId) {
                affected.append(ObjectRegistry::keyForSlice(previous));
            }
            emitResult(invoke.commandVerb, invoke.commandId, result.accepted, result.reason,
                       result.accepted ? affected : QList<QByteArray>{});
            return;
        }
    }

    // iPhone app Task 73 (ruling 5.9): a device addresses only its own
    // slices. Refused before anything is looked at or changed.
    if (refusedForAnotherDevice(invoke)) {
        return;
    }
    // iPhone app plan Task 34 (ruling 7.4, D60): a change to the transmit
    // path, a Protocol 1 rate change or a move of the holder's transmit
    // slice waits while another device's holder is on the air.
    if (refusedWhileOnAir(invoke)) {
        return;
    }
    if (invoke.commandVerb == "tx.twoTonePreset") {
        QString onAir;
        // Version 13: taken on the air from a peer that may change the
        // transmit settings, as the local Two-Tone page's presets are.
        if (!m_transmitSettingsOnAir && m_radioModel->stationOnAirRefusal(&onAir)) {
            emitResult(invoke.commandVerb, invoke.commandId, false, onAir, {});
            return;
        }
        if (m_transmitAccess.transmitter) {
            if (const TxRefusal refusal = m_transmitAccess.transmitter(m_requester);
                !refusal.isEmpty()) {
                emitRefusal(invoke.commandVerb, invoke.commandId, refusal);
                return;
            }
        }
        QString name;
        if (!hasExactlyArguments(invoke.arguments, {"name"})
            || !findUtf8Argument(invoke.arguments, "name", &name)
            || (name != QLatin1String("defaults") && name != QLatin1String("stealth"))) {
            emitResult(invoke.commandVerb, invoke.commandId, false,
                       QStringLiteral("Choose a two-tone frequency preset."), {});
            return;
        }
        auto& transmit = m_radioModel->transmitModel();
        transmit.setTwoToneFrequencies(name == QLatin1String("defaults") ? 700 : 70,
                                       name == QLatin1String("defaults") ? 1900 : 190);
        // Two-tone plan fix wave: the frequencies are kept in the in-memory
        // settings only (TransmitModel::persistOne); the Core's coalesced
        // save writes them to its file.
        m_radioModel->requestSettingsSave();
        emitResult(invoke.commandVerb, invoke.commandId, true, {}, {"transmit"});
        return;
    }
    if (invoke.commandVerb == "tx.setTxSlice") {
        handleSetTxSlice(invoke);
        return;
    }
    if (invoke.commandVerb == "amp.operate" || invoke.commandVerb == "amp.standby"
        || invoke.commandVerb == "tuner.tune" || invoke.commandVerb == "tuner.operate"
        || invoke.commandVerb == "tuner.bypass" || invoke.commandVerb == "tuner.antenna"
        || invoke.commandVerb == "rfkit.operate" || invoke.commandVerb == "rfkit.standby"
        || invoke.commandVerb == "rfkit.antenna") {
        handleAccessoryTx(invoke);
        return;
    }
    if (invoke.commandVerb == "tx.setMicSource") {
        handleTxMicSource(invoke);
        return;
    }
    if (invoke.commandVerb == "tx.key" || invoke.commandVerb == "tx.unkey"
        || invoke.commandVerb == "tx.tune" || invoke.commandVerb == "tx.twoTone"
        || invoke.commandVerb == "tx.tunerTune") {
        handleTxKeying(invoke);
        return;
    }
    if (invoke.commandVerb == "tx.keepalive") {
        handleTxKeepalive(invoke);
        return;
    }
    if (invoke.commandVerb == "tx.take") {
        handleTxTake(invoke);
        return;
    }
    if (invoke.commandVerb == "cw.send" || invoke.commandVerb == "cw.memory"
        || invoke.commandVerb == "cw.stop" || invoke.commandVerb == "cw.key"
        || invoke.commandVerb == "cw.paddle") {
        handleCw(invoke);
        return;
    }

    if (invoke.commandVerb.startsWith("notch.")) {
        handleNotchAction(invoke);
        return;
    }

    if (invoke.commandVerb == "addSlice") {
        handleAddSlice(invoke);
    } else if (invoke.commandVerb == "removeSlice") {
        handleRemoveSlice(invoke);
    } else if (invoke.commandVerb == "requestSliceSampleRate") {
        handleRequestSliceSampleRate(invoke);
    } else if (invoke.commandVerb == "addSliceOnPan") {
        handleAddSliceOnPan(invoke);
    } else if (invoke.commandVerb == "setActiveSliceById") {
        handleSetActiveSliceById(invoke);
    } else if (invoke.commandVerb == "slice.selectBand") {
        handleSelectBand(invoke);
    } else if (invoke.commandVerb == "requestStreamCtunPinned") {
        handleRequestStreamCtunPinned(invoke);
    } else if (invoke.commandVerb == "requestStreamCentre") {
        handleRequestStreamCentre(invoke);
    } else if (invoke.commandVerb == "configureTgxl") {
        handleConfigureTgxl(invoke);
    } else if (invoke.commandVerb == "disconnectTgxl") {
        handleDisconnectTgxl(invoke);
    } else if (invoke.commandVerb == "setFourO3AEnabled") {
        handleSetFourO3AEnabled(invoke);
    } else if (invoke.commandVerb == "configurePgxl") {
        handleConfigurePgxl(invoke);
    } else if (invoke.commandVerb == "disconnectPgxl") {
        handleDisconnectPgxl(invoke);
    } else if (invoke.commandVerb == "setPgxlConnectionSettings") {
        handleSetPgxlConnectionSettings(invoke);
    } else if (invoke.commandVerb == "configureRfKit") {
        handleConfigureRfKit(invoke);
    } else if (invoke.commandVerb == "disconnectRfKit") {
        handleDisconnectRfKit(invoke);
    } else if (invoke.commandVerb == "setRfKitEnabled") {
        handleSetRfKitEnabled(invoke);
    } else if (invoke.commandVerb == "resetRfKitError") {
        handleResetRfKitError(invoke);
    } else if (invoke.commandVerb == "setRfKitOperate") {
        handleSetRfKitOperate(invoke);
    } else if (invoke.commandVerb == "setRfKitAntenna") {
        handleSetRfKitAntenna(invoke);
    } else if (invoke.commandVerb == "setRfKitTciMode") {
        handleSetRfKitTciMode(invoke);
    } else if (invoke.commandVerb == "setRfKitAddress") {
        handleSetRfKitAddress(invoke);
    } else if (invoke.commandVerb == "notifyStationSpotClick") {
        handleStationSpotClick(invoke);
    } else if (invoke.commandVerb == "setStationTci") {
        handleSetStationTci(invoke);
    } else if (invoke.commandVerb == "setStationTciOptions"
               || invoke.commandVerb == "disconnectStationTciClient") {
        handleStationTciServer(invoke);
    } else if (invoke.commandVerb == "setStationTciSettings") {
        handleSetStationTciSettings(invoke);
    } else if (invoke.commandVerb == "setStationCatChannel"
               || invoke.commandVerb == "setStationCatGlobal"
               || invoke.commandVerb == "testStationCatCommand"
               || invoke.commandVerb == "refreshStationCatDevices") {
        handleStationCat(invoke);
    } else if (invoke.commandVerb == "setTxInterlockPolicy") {
        handleSetTxInterlockPolicy(invoke);
    } else if (invoke.commandVerb == "setPgxlPowerCap") {
        handleSetPgxlPowerCap(invoke);
    } else if (invoke.commandVerb == "clearAccessoryFaults") {
        handleClearAccessoryFaults(invoke);
    } else if (invoke.commandVerb == "setRotorTarget") {
        handleSetRotorTarget(invoke);
    } else if (invoke.commandVerb == "turnRotorToCall") {
        handleTurnRotorToCall(invoke);
    } else if (invoke.commandVerb == "stopRotor") {
        handleStopRotor(invoke);
    } else if (invoke.commandVerb == "nudgeRotor") {
        handleNudgeRotor(invoke);
    } else if (invoke.commandVerb == "configureRotor") {
        handleConfigureRotor(invoke);
    } else if (invoke.commandVerb == "disconnectRotor") {
        handleDisconnectRotor(invoke);
    } else if (invoke.commandVerb == "setRotorPresets") {
        handleSetRotorPresets(invoke);
    } else if (invoke.commandVerb == "refreshRotorPorts") {
        handleRefreshRotorPorts(invoke);
    } else if (invoke.commandVerb == "setPgxlName" || invoke.commandVerb == "setPgxlHardware"
               || invoke.commandVerb == "setPgxlNetwork"
               || invoke.commandVerb == "savePgxlSettings"
               || invoke.commandVerb == "readPgxlSettings"
               || invoke.commandVerb == "setTgxlName" || invoke.commandVerb == "setTgxlNetwork"
               || invoke.commandVerb == "saveTgxlSettings"
               || invoke.commandVerb == "readTgxlSettings") {
        handleAccessoryDeviceSettings(invoke);
    } else if (invoke.commandVerb == "setTgxlAntenna" || invoke.commandVerb == "setTgxlOperate"
               || invoke.commandVerb == "setTgxlBypass") {
        handleTgxlControl(invoke);
    } else if (invoke.commandVerb == "moveTgxlRelay") {
        handleMoveTgxlRelay(invoke);
    } else if (invoke.commandVerb == "scanTgxlLan") {
        handleScanTgxlLan(invoke);
    } else if (invoke.commandVerb == "setTgxlAddress") {
        handleSetTgxlAddress(invoke);
    } else if (invoke.commandVerb == "setPgxlOperate") {
        handleSetPgxlOperate(invoke);
    } else if (invoke.commandVerb == "scanPgxlLan") {
        handleScanPgxlLan(invoke);
    } else if (invoke.commandVerb == "setPgxlAddress") {
        handleSetPgxlAddress(invoke);
    } else if (invoke.commandVerb == "setTunePowerForTxBand") {
        handleTunePowerForTxBand(invoke);
    } else if (invoke.commandVerb == "txProfile.select" || invoke.commandVerb == "txProfile.save"
               || invoke.commandVerb == "txProfile.delete"
               || invoke.commandVerb == "txProfile.import") {
        handleTxProfile(invoke);
    } else if (invoke.commandVerb == "rade.resetVocoder") {
        handleRadeResetVocoder(invoke);
    } else if (invoke.commandVerb == "txEq.setCurve" || invoke.commandVerb == "txEq.resetCurve") {
        handleTxEqCurve(invoke);
    } else if (invoke.commandVerb == "cfc.setProfile") {
        handleCfcProfile(invoke);
    } else if (invoke.commandVerb == "paProfile.select" || invoke.commandVerb == "paProfile.new"
               || invoke.commandVerb == "paProfile.copy" || invoke.commandVerb == "paProfile.delete"
               || invoke.commandVerb == "paProfile.reset"
               || invoke.commandVerb == "paProfile.setGain"
               || invoke.commandVerb == "paProfile.setAdjust"
               || invoke.commandVerb == "paProfile.setMaxPower"
               || invoke.commandVerb == "paProfile.setUseMax") {
        handlePaProfile(invoke);
    } else if (invoke.commandVerb == "bandStack.press" || invoke.commandVerb == "bandStack.step"
               || invoke.commandVerb == "bandStack.goTo" || invoke.commandVerb == "bandStack.add"
               || invoke.commandVerb == "bandStack.saveHere"
               || invoke.commandVerb == "bandStack.edit"
               || invoke.commandVerb == "bandStack.delete"
               || invoke.commandVerb == "bandStack.reorder"
               || invoke.commandVerb == "bandStack.setReturn"
               || invoke.commandVerb == "bandStack.clear"
               || invoke.commandVerb == "bandStack.reseed"
               || invoke.commandVerb == "bandStack.options"
               || invoke.commandVerb == "bandStack.restoreExpired") {
        handleBandStack(invoke);
    } else if (invoke.commandVerb.startsWith("transverter.")) {
        handleTransverter(invoke);
    } else if (invoke.commandVerb == "recordings.start" || invoke.commandVerb == "recordings.stop"
               || invoke.commandVerb == "recordings.list"
               || invoke.commandVerb == "recordings.play"
               || invoke.commandVerb == "recordings.stopPlay"
               || invoke.commandVerb == "recordings.seek"
               || invoke.commandVerb == "recordings.rename"
               || invoke.commandVerb == "recordings.delete"
               || invoke.commandVerb == "recordings.export"
               || invoke.commandVerb == "recordings.setSettings") {
        handleRecordings(invoke);
    } else if (invoke.commandVerb == "voiceKeyer.send" || invoke.commandVerb == "voiceKeyer.stop"
               || invoke.commandVerb == "voiceKeyer.beginImport" || invoke.commandVerb == "voiceKeyer.chunk"
               || invoke.commandVerb == "voiceKeyer.finishImport" || invoke.commandVerb == "voiceKeyer.export"
               || invoke.commandVerb == "voiceKeyer.rename" || invoke.commandVerb == "voiceKeyer.clear"
               || invoke.commandVerb == "voiceKeyer.setRepeat" || invoke.commandVerb == "voiceKeyer.listen") {
        handleVoiceKeyer(invoke);
    } else if (invoke.commandVerb == "dsr.rewind" || invoke.commandVerb == "dsr.live"
               || invoke.commandVerb == "dsr.seek" || invoke.commandVerb == "dsr.rows"
               || invoke.commandVerb == "dsr.spectrum" || invoke.commandVerb == "dsr.hours"
               || invoke.commandVerb == "dsr.saveStretch" || invoke.commandVerb == "recordings.saveSoundOnly"
               || invoke.commandVerb == "recordings.openStretch" || invoke.commandVerb == "dsr.eraseAll") {
        handleDsr(invoke);
    } else if (invoke.commandVerb == "requestIoBoardProbe") {
        handleRequestIoBoardProbe(invoke);
    } else if (invoke.commandVerb == "setAlexRxAntenna") {
        handleSetAlexRxAntenna(invoke);
    } else if (invoke.commandVerb == "setAlexRxAntennaForRadio") {
        const QString refusal = radioAntennaRowRefusal(invoke, m_radioModel);
        if (!refusal.isEmpty()) {
            emitResult(invoke.commandVerb, invoke.commandId, false, refusal, {});
        } else {
            SessionMessage row = invoke;
            row.arguments.removeIf([](const MirrorUpdate& arg) { return arg.name == "mac"; });
            handleSetAlexRxAntenna(row);
        }
    } else if (invoke.commandVerb == "setAlexBpfMode") {
        handleSetAlexBpfMode(invoke);
    } else if (invoke.commandVerb == "setAlexTxAntenna") {
        handleSetAlexTxAntenna(invoke);
    } else if (invoke.commandVerb == "setAlexTxAntennaForRadio") {
        const QString refusal = radioAntennaRowRefusal(invoke, m_radioModel);
        if (!refusal.isEmpty()) {
            emitResult(invoke.commandVerb, invoke.commandId, false, refusal, {});
        } else {
            SessionMessage row = invoke;
            row.arguments.removeIf([](const MirrorUpdate& arg) { return arg.name == "mac"; });
            handleSetAlexTxAntenna(row);
        }
    } else if (invoke.commandVerb == "requestIoBoardI2c") {
        handleRequestIoBoardI2c(invoke);
    } else if (invoke.commandVerb == "setIoBoardOutput") {
        handleSetIoBoardOutput(invoke);
    } else if (invoke.commandVerb == "setRadioSampleRate") {
        handleSetRadioSampleRate(invoke);
    } else if (invoke.commandVerb == "resetLevelCalibration") {
        handleResetLevelCalibration(invoke);
    } else if (invoke.commandVerb == "startLevelCalibration") {
        handleStartLevelCalibration(invoke);
    } else if (invoke.commandVerb == "cancelLevelCalibration") {
        handleCancelLevelCalibration(invoke);
    } else if (invoke.commandVerb == "startPaGainCalibration"
               || invoke.commandVerb == "paGainCalibration") {
        handlePaGainCalibration(invoke);
    } else if (invoke.commandVerb == "setPowerLimit") {
        handleSetPowerLimit(invoke);
    } else if (invoke.commandVerb == "setOutputAmp") {
        handleSetOutputAmp(invoke);
    } else if (invoke.commandVerb == "zeroBeat") {
        handleZeroBeat(invoke);
    } else if (invoke.commandVerb == "rxPlugins.choose"
               || invoke.commandVerb == "rxPlugins.clear"
               || invoke.commandVerb == "rxPlugins.setOn"
               || invoke.commandVerb == "rxPlugins.setParameter"
               || invoke.commandVerb == "rxPlugins.scan") {
        handleRxPlugins(invoke);
    } else if (invoke.commandVerb == "dsp.filterResponse") {
        handleFilterResponse(invoke);
    } else if (invoke.commandVerb == "records.subscribe"
               || invoke.commandVerb == "records.unsubscribe"
               || invoke.commandVerb == "txModMonitor.reset"
               || invoke.commandVerb == "txSsbModMonitor.reset") {
        handleRecords(invoke);
    } else if (invoke.commandVerb == "station.selectRadio"
               || invoke.commandVerb == "station.rescanRadios"
               || invoke.commandVerb == "station.setRadioModel"
               || invoke.commandVerb == "station.forgetRadio") {
        handleStationRadios(invoke);
    } else if (invoke.commandVerb == "station.validateSettings"
               || invoke.commandVerb == "station.forgetSettings"
               || invoke.commandVerb == "station.repairSettings") {
        handleSettingsHygiene(invoke);
    } else if (invoke.commandVerb == "spots.connect" || invoke.commandVerb == "spots.disconnect"
               || invoke.commandVerb == "spots.sendCommand"
               || invoke.commandVerb == "spots.clearAll") {
        handleSpotSources(invoke);
    } else if (invoke.commandVerb == "freedv.setMessage" || invoke.commandVerb == "freedv.sendQsy"
               || invoke.commandVerb == "freedv.setHidden") {
        handleFreedv(invoke);
    } else if (invoke.commandVerb == "hamdv.start" || invoke.commandVerb == "hamdv.stop"
               || invoke.commandVerb == "hamdv.setAutoStart"
               || invoke.commandVerb == "hamdv.setMessage") {
        handleHamdv(invoke);
    } else if (invoke.commandVerb == "roundtable.post" || invoke.commandVerb == "roundtable.postAt"
               || invoke.commandVerb == "roundtable.readAt" || invoke.commandVerb == "roundtable.unreadAt"
               || invoke.commandVerb == "roundtable.history"
               || invoke.commandVerb == "roundtable.delete"
               || invoke.commandVerb == "roundtable.name"
               || invoke.commandVerb == "roundtable.report"
               || invoke.commandVerb == "roundtable.read"
               || invoke.commandVerb == "roundtable.unread"
               || invoke.commandVerb == "roundtable.setHidden"
               || invoke.commandVerb == "roundtable.answerFirstRun"
               || invoke.commandVerb == "roundtable.mute"
               || invoke.commandVerb == "roundtable.unmute"
               || invoke.commandVerb == "roundtable.markMentionRead"
               || invoke.commandVerb == "roundtable.webSignIn"
               || invoke.commandVerb == "roundtable.deleteArchive") {
        handleRoundtable(invoke);
    } else if (invoke.commandVerb == "support.collect"
               || invoke.commandVerb == "support.setLogCategories") {
        handleSupport(invoke);
    } else if (invoke.commandVerb == "nnr.setDiagnostics" || invoke.commandVerb == "nnr.resetTuning"
               || invoke.commandVerb == "nnr.tryAgain") {
        handleNnrAction(invoke);
    } else {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core does not know this request. Updating the Core may help."), {});
    }
}

void SessionCommandDispatcher::emitRefusal(const QByteArray& verb, quint32 commandId,
                                           const TxRefusal& refusal)
{
    emit commandResultReady(SessionMessages::commandResult(
        verb, commandId, false, refusal.text, {},
        {{0, "refusalCode", MirrorWireKind::Utf8, QString::fromUtf8(refusal.code)},
         {0, "refusalFix", MirrorWireKind::Utf8, QString::fromUtf8(refusal.fix)}}));
}

bool SessionCommandDispatcher::refusedForTheHolder(const QByteArray& verb, quint32 commandId)
{
    // Ruling 7.7 (iPhone app plan Task 77): a change to the transmitter's
    // own settings from a device that does not hold transmit, while another
    // does, is refused with the holder's name (the Core's rule,
    // TransmitAccess::transmitter). True when it answered.
    if (!m_transmitAccess.transmitter) {
        return false;
    }
    const TxRefusal refusal = m_transmitAccess.transmitter(m_requester);
    if (refusal.isEmpty()) {
        return false;
    }
    emitRefusal(verb, commandId, refusal);
    return true;
}

bool SessionCommandDispatcher::refusedWhileOnAir(const SessionMessage& invoke)
{
    if (m_requester.isEmpty() || !m_transmitAccess.onAir || m_radioModel.isNull()) {
        return false;
    }
    // Ruling 7.4's list, as it exists when Task 34 lands. The transmit
    // path: the amplifier and its settings verbs, the tuner, a receive or
    // transmit antenna (setAlexRxAntenna; the slices' and alexAntennas'
    // antennas are property writes, refused in StationServer), PureSignal
    // (ps3.* but two-tone), the interlock and the power cap. Task 42 adds
    // its own verbs.
    static const QSet<QByteArray> kTransmitPath{
        QByteArrayLiteral("configurePgxl"), QByteArrayLiteral("disconnectPgxl"),
        QByteArrayLiteral("setPgxlConnectionSettings"), QByteArrayLiteral("setPgxlName"),
        QByteArrayLiteral("setPgxlHardware"), QByteArrayLiteral("setPgxlNetwork"),
        QByteArrayLiteral("savePgxlSettings"), QByteArrayLiteral("configureTgxl"),
        QByteArrayLiteral("disconnectTgxl"), QByteArrayLiteral("setTgxlName"),
        QByteArrayLiteral("setTgxlNetwork"), QByteArrayLiteral("saveTgxlSettings"),
        QByteArrayLiteral("setTgxlAntenna"), QByteArrayLiteral("setTgxlOperate"),
        QByteArrayLiteral("setTgxlBypass"), QByteArrayLiteral("setAlexRxAntenna"),
        QByteArrayLiteral("setAlexRxAntennaForRadio"),
        QByteArrayLiteral("amp.operate"), QByteArrayLiteral("amp.standby"),
        QByteArrayLiteral("tuner.operate"), QByteArrayLiteral("tuner.bypass"),
        QByteArrayLiteral("tuner.antenna"), QByteArrayLiteral("rfkit.operate"),
        QByteArrayLiteral("rfkit.standby"), QByteArrayLiteral("rfkit.antenna"),
        QByteArrayLiteral("setTxInterlockPolicy"), QByteArrayLiteral("setPgxlPowerCap"),
        // A transverter's range, LO, output and power are the transmit path.
        QByteArrayLiteral("transverter.add"), QByteArrayLiteral("transverter.set"),
        QByteArrayLiteral("transverter.remove"), QByteArrayLiteral("transverter.setTunePower"),
        QByteArrayLiteral("transverter.setPower")};
    bool waits = kTransmitPath.contains(invoke.commandVerb);
    if (invoke.commandVerb.startsWith("ps3.")) {
        waits = invoke.commandVerb != "ps3.twoTone" && invoke.commandVerb != "ps3.subscribeDisplay";
    }
    if (invoke.commandVerb == "requestSliceSampleRate") {
        // A Protocol 1 rate change stops the radio's data flow. The
        // Protocol 2 rate changes are Task 75's to route.
        waits = m_radioModel->currentRadioInfo().protocol == ProtocolVersion::Protocol1;
    }
    if (invoke.commandVerb == "requestStreamCentre") {
        // A C-Tune centre change on the receiver of the holder's transmit
        // slice moves that slice's receiver.
        int sliceId = -1;
        const SliceModel* txSlice = m_radioModel->txBoundSlice();
        if (findIntArgument(invoke.arguments, "sliceId", &sliceId) == ArgumentStatus::Ok
            && txSlice != nullptr) {
            const SliceModel* slice = m_radioModel->sliceById(sliceId);
            waits = slice != nullptr
                && (slice == txSlice
                    || (slice->streamIndex() >= 0 && slice->streamIndex() == txSlice->streamIndex()));
        }
    }
    if (!waits) {
        return false;
    }
    const TxRefusal refusal = m_transmitAccess.onAir(m_requester);
    if (refusal.isEmpty()) {
        return false;
    }
    emitRefusal(invoke.commandVerb, invoke.commandId, refusal);
    return true;
}

void SessionCommandDispatcher::handleAccessoryTx(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    // The Core checks this again on confirm.proceed. The holder is omitted
    // from this gate: an idle holder is asked by handleSharedSetting.
    if (!m_transmitAccess.accessory) {
        emitRefusal(verb, invoke.commandId, TxRefusals::stationReceiveOnly());
        return;
    }
    if (const TxRefusal refusal = m_transmitAccess.accessory(m_requester); !refusal.isEmpty()) {
        emitRefusal(verb, invoke.commandId, refusal);
        return;
    }
    const bool portVerb = verb == "tuner.antenna" || verb == "rfkit.antenna";
    const bool boolVerb = verb == "tuner.operate" || verb == "tuner.bypass";
    int port = 0;
    QVariant on;
    const bool readable = portVerb
        ? hasExactlyArguments(invoke.arguments, {"port"})
              && hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
              && findIntArgument(invoke.arguments, "port", &port) == ArgumentStatus::Ok
        : boolVerb
            ? hasExactlyArguments(invoke.arguments, {"on"})
                  && findArgument(invoke.arguments, "on", &on)
                  && on.typeId() == QMetaType::Bool
            : hasExactlyArguments(invoke.arguments, {});
    if (!readable) {
        emitRefusal(verb, invoke.commandId,
                    {"invalidRequest", QStringLiteral("The Core could not read this request."), {}});
        return;
    }
    if (verb == "tuner.tune") {
        // RemoteKeying::TunerTune takes unheld transmit before starting the
        // Core's PGXL/TGXL cycle, and refuses another holder or an on-air
        // cycle before either accessory receives a command.
        handleTxKeying(invoke);
        return;
    }
    QString reason;
    const bool sent = verb == "amp.operate" ? m_radioModel->setPgxlOperateForStation(true, &reason)
        : verb == "amp.standby" ? m_radioModel->setPgxlOperateForStation(false, &reason)
        : verb == "tuner.operate" ? m_radioModel->setTgxlOperateForStation(on.toBool(), &reason)
        : verb == "tuner.bypass" ? m_radioModel->setTgxlBypassForStation(on.toBool(), &reason)
        : verb == "tuner.antenna" ? m_radioModel->setTgxlAntennaForStation(port, &reason)
        : verb == "rfkit.operate" ? m_radioModel->setRfKitOperateForStation(true, &reason)
        : verb == "rfkit.standby" ? m_radioModel->setRfKitOperateForStation(false, &reason)
                                     : m_radioModel->setRfKitAntennaForStation(port, &reason);
    if (!sent) {
        emitRefusal(verb, invoke.commandId,
                    {"accessoryUnavailable",
                     reason.isEmpty() ? QStringLiteral("The Core could not switch this accessory.")
                                      : reason, {}});
        return;
    }
    emitResult(verb, invoke.commandId, true, {}, {});
}

void SessionCommandDispatcher::handleTxMicSource(const SessionMessage& invoke)
{
    QString name;
    const bool readable = hasExactlyArguments(invoke.arguments, {"source"})
        && invoke.arguments.first().ordinal == 0
        && findUtf8Argument(invoke.arguments, "source", &name);
    const auto source = readable ? remoteMicSourceFromName(name) : std::nullopt;
    if (!m_transmitAccess.micSource) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   source ? remoteMicLegacyReason() : QStringLiteral("The Core could not read this request."), {});
        return;
    }
    const QString owner = m_sessionOwner;
    const auto result = m_transmitAccess.micSource(invoke, owner, m_requester, source);
    emitResultAs(owner, result);
}

// PA gain calibration (paGainCalibrationVersion 1): the Core keys TUNE on
// each band as the device that started it, by that device's own transmit
// rules (StationServer, RemoteKeying). This reads the arguments.
void SessionCommandDispatcher::handlePaGainCalibration(const SessionMessage& invoke)
{
    QVector<Band> bands;
    QByteArray action;
    bool readable = false;
    QString text;
    if (invoke.commandVerb == "startPaGainCalibration") {
        if (hasExactlyArguments(invoke.arguments, {"bands"})
            && findUtf8Argument(invoke.arguments, "bands", &text)) {
            if (const auto read = PaGainCalibrationStatus::bandsFromText(text)) {
                bands = *read;
                readable = true;
            }
        }
    } else if (hasExactlyArguments(invoke.arguments, {"action"})
               && findUtf8Argument(invoke.arguments, "action", &text)) {
        action = text.toUtf8();
        readable = action == "go" || action == "skip" || action == "stop" || action == "keep"
            || action == "revert";
    }
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (!m_transmitAccess.paGainCalibration) {
        emitRefusal(invoke.commandVerb, invoke.commandId, TxRefusals::stationReceiveOnly());
        return;
    }
    const TxRefusal refusal =
        m_transmitAccess.paGainCalibration(m_requester, m_sessionOwner, bands, action);
    if (!refusal.code.isEmpty()) {
        emitRefusal(invoke.commandVerb, invoke.commandId, refusal);
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, refusal.text.isEmpty(), refusal.text, {});
}

void SessionCommandDispatcher::handleTxKeying(const SessionMessage& invoke)
{
    // iPhone app plan Task 35 (R-IOS-13): keying from a device. The rules
    // are RemoteKeying's; this reads the arguments and answers.
    RemoteKeying::Command command;
    command.deviceId = m_requester;
    command.session = m_sessionOwner;
    command.commandId = invoke.commandId;
    bool readable = false;
    if (invoke.commandVerb == "tx.key") {
        command.verb = RemoteKeying::Verb::Key;
        QString trigger;
        readable = hasExactlyArguments(invoke.arguments, {"trigger"})
            && findUtf8Argument(invoke.arguments, "trigger", &trigger)
            && RemoteKeying::isTrigger(trigger.toUtf8());
        command.trigger = trigger.toUtf8();
    } else if (invoke.commandVerb == "tx.unkey") {
        command.verb = RemoteKeying::Verb::Unkey;
        QVariant raw;
        bool converted = false;
        readable = hasExactlyArguments(invoke.arguments, {"epoch"})
            && hasWireKind(invoke.arguments, "epoch", MirrorWireKind::Int64)
            && findArgument(invoke.arguments, "epoch", &raw);
        const qlonglong epoch = readable ? raw.toLongLong(&converted) : 0;
        // An epoch the Core issued: 1 to 4294967295.
        readable = readable && converted && epoch >= 1
            && epoch <= static_cast<qlonglong>(std::numeric_limits<quint32>::max());
        command.epoch = readable ? static_cast<quint32>(epoch) : 0;
    } else {
        command.verb = invoke.commandVerb == "tx.tune"        ? RemoteKeying::Verb::Tune
                     : invoke.commandVerb == "tx.tunerTune"
                           || invoke.commandVerb == "tuner.tune" ? RemoteKeying::Verb::TunerTune
                                                            : RemoteKeying::Verb::TwoTone;
        QVariant on;
        readable = invoke.commandVerb == "tuner.tune"
            ? hasExactlyArguments(invoke.arguments, {})
            : hasExactlyArguments(invoke.arguments, {"on"})
            && findArgument(invoke.arguments, "on", &on) && on.typeId() == QMetaType::Bool;
        command.on = readable && (invoke.commandVerb == "tuner.tune" || on.toBool());
    }
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (!m_transmitAccess.keying) {
        // No Core transmit rules behind this dispatcher: nothing keys.
        emitRefusal(invoke.commandVerb, invoke.commandId, TxRefusals::stationReceiveOnly());
        return;
    }
    // Task 36: answered through the reply, now or once a key's microphone
    // buffer has filled or timed out.
    //
    // Merge of the trunk into the transmit lane (the multi-client fix wave
    // I1): a result is named by the session it answers, so every answer,
    // at once or later, is emitted as this dispatch's session owner's.
    const QPointer<SessionCommandDispatcher> self(this);
    const QByteArray verb = invoke.commandVerb;
    const quint32 id = invoke.commandId;
    const QString owner = m_sessionOwner;
    m_transmitAccess.keying(command, [self, verb, id, owner](const RemoteKeying::Result& result) {
        if (self.isNull()) {
            return;
        }
        QList<MirrorUpdate> values;
        QString reason;
        if (result.accepted) {
            if (result.epoch != 0) {
                values.append({0, "epoch", MirrorWireKind::Int64,
                               QVariant(static_cast<qlonglong>(result.epoch))});
            }
        } else if (!result.refusal.isEmpty()) {
            reason = result.refusal.text;
            values = {{0, "refusalCode", MirrorWireKind::Utf8, QString::fromUtf8(result.refusal.code)},
                      {0, "refusalFix", MirrorWireKind::Utf8, QString::fromUtf8(result.refusal.fix)}};
        } else if (verb == "tuner.tune") {
            reason = result.reason;
            values = {{0, "refusalCode", MirrorWireKind::Utf8,
                       QStringLiteral("accessoryUnavailable")},
                      {0, "refusalFix", MirrorWireKind::Utf8, QString()}};
        } else {
            reason = result.reason;
        }
        self->emitResultAs(owner, SessionMessages::commandResult(verb, id, result.accepted,
                                                                 reason, {}, values));
    });
}

void SessionCommandDispatcher::handleCw(const SessionMessage& invoke)
{
    // CW transmit (R-CW-49): the rules are the Core's (TransmitAccess::cw);
    // this reads the arguments.
    CwRequest request;
    bool readable = false;
    if (invoke.commandVerb == "cw.send") {
        request.kind = CwRequest::Kind::Send;
        readable = hasExactlyArguments(invoke.arguments, {"text"})
            && findUtf8Argument(invoke.arguments, "text", &request.text);
    } else if (invoke.commandVerb == "cw.memory") {
        request.kind = CwRequest::Kind::Memory;
        QVariant raw;
        bool converted = false;
        readable = hasExactlyArguments(invoke.arguments, {"number"})
            && hasWireKind(invoke.arguments, "number", MirrorWireKind::Int64)
            && findArgument(invoke.arguments, "number", &raw);
        const qlonglong number = readable ? raw.toLongLong(&converted) : 0;
        readable = readable && converted && number >= std::numeric_limits<int>::min()
            && number <= std::numeric_limits<int>::max();
        request.number = readable ? static_cast<int>(number) : 0;
    } else if (invoke.commandVerb == "cw.stop") {
        request.kind = CwRequest::Kind::Stop;
        readable = hasExactlyArguments(invoke.arguments, {});
    } else if (invoke.commandVerb == "cw.paddle") {
        request.kind = CwRequest::Kind::Paddle;
        QVariant dot;
        QVariant dash;
        readable = hasExactlyArguments(invoke.arguments, {"dot", "dash"})
            && findArgument(invoke.arguments, "dot", &dot) && dot.typeId() == QMetaType::Bool
            && findArgument(invoke.arguments, "dash", &dash) && dash.typeId() == QMetaType::Bool;
        request.dot = readable && dot.toBool();
        request.dash = readable && dash.toBool();
    } else {
        request.kind = CwRequest::Kind::Key;
        QVariant down;
        readable = hasExactlyArguments(invoke.arguments, {"down"})
            && findArgument(invoke.arguments, "down", &down) && down.typeId() == QMetaType::Bool;
        request.down = readable && down.toBool();
    }
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (!m_transmitAccess.cw) {
        // No Core transmit rules behind this dispatcher: nothing keys.
        emitRefusal(invoke.commandVerb, invoke.commandId, TxRefusals::stationReceiveOnly());
        return;
    }
    const QString owner = m_sessionOwner;
    emitResultAs(owner, m_transmitAccess.cw(invoke, owner, m_requester, request));
}

void SessionCommandDispatcher::handleTxTake(const SessionMessage& invoke)
{
    // iPhone app plan Task 77 (R-IOS-02, R-IOS-03; rulings 8.4, 8.6,
    // 8.7): the rules are the Core's (TransmitAccess::take); this reads the
    // arguments. Both are optional, and sent together or not at all.
    std::optional<quint64> holderEpoch;
    std::optional<bool> shownKeyed;
    bool readable = true;
    for (const MirrorUpdate& argument : invoke.arguments) {
        if (argument.name == "holderEpoch" && argument.kind == MirrorWireKind::Int64
            && !holderEpoch.has_value()) {
            bool converted = false;
            const qlonglong value = argument.value.toLongLong(&converted);
            readable = readable && converted && value >= 0;
            holderEpoch = static_cast<quint64>(std::max<qlonglong>(0, value));
        } else if (argument.name == "shownKeyed" && argument.kind == MirrorWireKind::Bool
                   && argument.value.typeId() == QMetaType::Bool && !shownKeyed.has_value()) {
            shownKeyed = argument.value.toBool();
        } else {
            readable = false;
        }
    }
    if (holderEpoch.has_value() != shownKeyed.has_value()) {
        readable = false;
    }
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (!m_transmitAccess.take) {
        emitRefusal(invoke.commandVerb, invoke.commandId, TxRefusals::stationReceiveOnly());
        return;
    }
    const QPointer<SessionCommandDispatcher> self(this);
    const QString owner = m_sessionOwner;
    m_transmitAccess.take(invoke, holderEpoch, shownKeyed,
                          [self, owner](const SessionMessage& result) {
                              if (!self.isNull()) {
                                  self->emitResultAs(owner, result);
                              }
                          });
}

void SessionCommandDispatcher::handleTxKeepalive(const SessionMessage& invoke)
{
    // iPhone app plan Task 37 (R-IOS-13): the watchdog's rules are
    // RemoteTxWatchdog's; this reads the arguments and answers. sequence
    // is 1 or more (a whole number a JSON number carries exactly); epoch is
    // the device's key's, 0 to 4294967295.
    constexpr qlonglong kMaxExactInteger = 9007199254740991LL;
    QVariant rawSequence;
    QVariant rawEpoch;
    bool sequenceOk = false;
    bool epochOk = false;
    QVariant rawCwEpoch;
    const bool hasCwEpoch = findArgument(invoke.arguments, "cwEpoch", &rawCwEpoch);
    bool cwEpochOk = !hasCwEpoch;
    const qlonglong cwEpoch = hasCwEpoch ? rawCwEpoch.toLongLong(&cwEpochOk) : 0;
    bool readable = (hasCwEpoch
        ? hasExactlyArguments(invoke.arguments, {"sequence", "epoch", "cwEpoch"})
        : hasExactlyArguments(invoke.arguments, {"sequence", "epoch"}))
        && (!hasCwEpoch || hasWireKind(invoke.arguments, "cwEpoch", MirrorWireKind::Int64))
        && cwEpochOk && cwEpoch >= 0
        && cwEpoch <= static_cast<qlonglong>(std::numeric_limits<quint32>::max())
        && hasWireKind(invoke.arguments, "sequence", MirrorWireKind::Int64)
        && hasWireKind(invoke.arguments, "epoch", MirrorWireKind::Int64)
        && findArgument(invoke.arguments, "sequence", &rawSequence)
        && findArgument(invoke.arguments, "epoch", &rawEpoch);
    const qlonglong sequence = readable ? rawSequence.toLongLong(&sequenceOk) : 0;
    const qlonglong epoch = readable ? rawEpoch.toLongLong(&epochOk) : -1;
    readable = readable && sequenceOk && epochOk && sequence >= 1 && sequence <= kMaxExactInteger
        && epoch >= 0 && epoch <= static_cast<qlonglong>(std::numeric_limits<quint32>::max());
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (!m_transmitAccess.keepalive && !m_transmitAccess.keepaliveV2) {
        emitRefusal(invoke.commandVerb, invoke.commandId, TxRefusals::stationReceiveOnly());
        return;
    }
    if (m_transmitAccess.keepaliveV2) {
        m_transmitAccess.keepaliveV2(m_requester,
            {static_cast<quint64>(sequence), static_cast<quint32>(epoch), static_cast<quint32>(cwEpoch)});
    } else if (cwEpoch == 0) {
        m_transmitAccess.keepalive(m_requester, static_cast<quint64>(sequence), static_cast<quint32>(epoch));
    }
    // Answered accepted whether or not it counted (a keepalive while
    // nothing is watched, a copy, an older epoch): it changes nothing then.
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

void SessionCommandDispatcher::handleSetTxSlice(const SessionMessage& invoke)
{
    // iPhone app plan Task 34 (R-IOS-02, ruling 8.10): the holder's verb.
    // The argument is a slice's id (SliceModel::sliceIndex), never a list
    // position (remote design section 7.1).
    int sliceId = -1;
    if (!hasExactlyArguments(invoke.arguments, {"sliceId"})
        || !hasWireKind(invoke.arguments, "sliceId", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (m_transmitAccess.txSlice) {
        const TxRefusal refusal = m_transmitAccess.txSlice(m_requester);
        if (!refusal.isEmpty()) {
            emitRefusal(invoke.commandVerb, invoke.commandId, refusal);
            return;
        }
    }
    if (m_radioModel->sliceById(sliceId) == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("That slice is no longer on the Core."), {});
        return;
    }
    // iPhone app plan Task 77 (ruling 8.10): the holder's own slices only.
    if (m_sliceAccess && !m_requester.isEmpty()) {
        const QString reason = m_sliceAccess(m_requester, sliceId);
        if (!reason.isEmpty()) {
            emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
            return;
        }
    }
    // While keyed the transmitter unkeys through the unkey gate first and
    // the flag moves once it is confirmed (TxSliceArbiter); unkeyed it
    // moves at once. Either way the slices' txSlice deltas carry it.
    TxSliceArbiter* arbiter = m_radioModel->txSliceArbiter();
    const bool moved = arbiter != nullptr && !m_requester.isEmpty()
        ? arbiter->requestHandoff(sliceId, m_requester)
        : m_radioModel->requestTxHandoffToSlice(sliceId);
    if (!moved) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("That slice is no longer on the Core."), {});
        return;
    }
    // Slice control fix wave (Important 4): the device's explicit choice.
    // Without a requester the Core's own window chose, and RadioModel's
    // txSliceSelected records it.
    if (!m_requester.isEmpty() && m_transmitAccess.txSliceChosen) {
        m_transmitAccess.txSliceChosen(m_requester, sliceId);
    }
    QList<QByteArray> affected;
    for (const SliceModel* slice : m_radioModel->slices()) {
        if (slice != nullptr) {
            affected.append(ObjectRegistry::keyForSlice(slice->sliceIndex()));
        }
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), affected);
}

bool SessionCommandDispatcher::refusedForAnotherDevice(const SessionMessage& invoke)
{
    // Every verb that names a slice by `sliceId` (ruling 5.9): a device
    // addresses only its own slices. requestSliceSampleRate,
    // requestStreamCtunPinned and requestStreamCentre are routes on the
    // requester's own slice (D53, the anchor rules; Tasks 74 and 75, which
    // run before this), and refusals on anyone else's, a slice nobody owns
    // or one held for a device, whatever receivers are in use (fix wave
    // C1). slice.selectBand and notch.addAtSlice (R-IOS-27) joined at the
    // checkpoint merge: a band button or +TNF acts on its own slice only.
    // Slice control plan Task 2: "its own" is the change predicate, so a
    // listener's verbs on a slice it hears are refused as well.
    // startLevelCalibration (Level Cal 2): a run retunes the slice and
    // switches its preamp, so a device calibrates only a slice it may change.
    // zeroBeat: it moves the slice's dial or RIT, likewise.
    static const QSet<QByteArray> kSliceVerbs{
        QByteArrayLiteral("removeSlice"), QByteArrayLiteral("setActiveSliceById"),
        QByteArrayLiteral("nnr.setDiagnostics"), QByteArrayLiteral("nnr.resetTuning"),
        QByteArrayLiteral("nnr.tryAgain"), QByteArrayLiteral("notch.add"),
        QByteArrayLiteral("requestSliceSampleRate"), QByteArrayLiteral("requestStreamCentre"),
        QByteArrayLiteral("requestStreamCtunPinned"), QByteArrayLiteral("slice.selectBand"),
        QByteArrayLiteral("notch.addAtSlice"), QByteArrayLiteral("startLevelCalibration"),
        QByteArrayLiteral("zeroBeat"),
        // Receive plugins phase 2: a plugin changes its slice's audio.
        QByteArrayLiteral("rxPlugins.choose"), QByteArrayLiteral("rxPlugins.clear"),
        QByteArrayLiteral("rxPlugins.setOn"), QByteArrayLiteral("rxPlugins.setParameter"),
        // Band stack plan Task 4: a recall or a save acts on its own slice only.
        QByteArrayLiteral("bandStack.press"), QByteArrayLiteral("bandStack.step"),
        QByteArrayLiteral("bandStack.goTo"), QByteArrayLiteral("bandStack.add"),
        QByteArrayLiteral("bandStack.saveHere")};
    if (m_requester.isEmpty() || !m_sliceAccess || !kSliceVerbs.contains(invoke.commandVerb)) {
        return false;
    }
    int sliceId = -1;
    if (findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok) {
        return false;
    }
    const QByteArray& verb = invoke.commandVerb;
    const QString reason = verb.startsWith("bandStack.") ? bandStackSliceRefusal(sliceId)
                                                         : m_sliceAccess(m_requester, sliceId);
    if (reason.isEmpty()) {
        return false;
    }
    emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
    return true;
}

void SessionCommandDispatcher::handlePureSignalAction(const SessionMessage& invoke)
{
    PureSignalSessionFacade* facade = m_radioModel->pureSignalFacade();
    const auto arguments = dspCommandValues(invoke.arguments);
    if (m_sessionOwner.isEmpty() || invoke.commandId == 0 || !arguments) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not use this PureSignal request."), {});
        return;
    }
    if (invoke.commandVerb == "ps3.subscribeDisplay") {
        if (arguments->size() != 1 || !arguments->contains("enabled")
            || arguments->value("enabled").typeId() != QMetaType::Bool) {
            emitResult(invoke.commandVerb, invoke.commandId, false,
                       QStringLiteral("The Core could not read the PureSignal display request."), {});
            return;
        }
        const bool enabled = arguments->value("enabled").toBool();
        QString refusal;
        const QPointer<SessionCommandDispatcher> self(this);
        const QPointer<PureSignalSessionFacade> currentFacade(facade);
        const QString owner = m_sessionOwner;
        const Ps3DisplayAdmissionHandler admission = m_ps3DisplayAdmission;
        if (admission && !admission(enabled, &refusal)) {
            if (self && owner == m_sessionOwner) {
                emitResult(invoke.commandVerb, invoke.commandId, false, refusal, {});
            }
            return;
        }
        if (!self || !currentFacade || owner != m_sessionOwner) { return; }
        facade->setRemoteAmpViewSubscribed(enabled);
        if (!self || owner != m_sessionOwner) { return; }
        emitResult(invoke.commandVerb, invoke.commandId, true, {}, {"pureSignal"});
        return;
    }
    const auto action = PureSignalSessionFacade::actionForVerb(invoke.commandVerb);
    if (!action) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core does not know this PureSignal action."), {});
        return;
    }
    // Read the request before deciding on it: a request that is not one
    // this action takes is refused as unreadable, not with the transmit
    // gate's reason below, so the app learns what it sent was wrong.
    if (!PureSignalSessionFacade::argumentsFit(*action, *arguments)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this PureSignal request."), {});
        return;
    }
    const bool stop = *action == Ps3Action::OffReset
        || (*action == Ps3Action::SetTwoTone && arguments->size() == 1
            && arguments->value("enabled").typeId() == QMetaType::Bool
            && !arguments->value("enabled").toBool());
    // The session currently advertises txPermitted=false. Keep the same hard
    // gate here even when a client bypasses its disabled controls. R4 owns
    // replacing this gate with negotiated, station-authorized transmit.
    // R-R3-49 (parity Task 7): arming keys nothing (Single Cal, Automatic,
    // Apply current correction, Restore a saved correction), so a peer
    // offered transmitSettingsVersion 7 may ask for it while the radio is
    // off the air. The two-tone test keys the radio and stays here.
    const bool arming = *action == Ps3Action::Single || *action == Ps3Action::StartAutomatic
        || *action == Ps3Action::ApplyCurrentCorrection
        || *action == Ps3Action::RestoreCorrection;
    // iPhone app plan Task 77 (rulings 7.7, 8.3): the two-tone test puts a
    // carrier on the air, so starting it is a key: the same key as
    // tx.twoTone {on:true}, under every holder rule (a person's start on
    // unheld transmit takes it and keys; another device's while held is
    // refused otherDeviceHolds) and watched as the device's key.
    if (*action == Ps3Action::SetTwoTone && !stop && m_transmitAccess.keying
        && !m_requester.isEmpty()) {
        RemoteKeying::Command command;
        command.verb = RemoteKeying::Verb::TwoTone;
        command.deviceId = m_requester;
        command.session = m_sessionOwner;
        command.commandId = invoke.commandId;
        command.on = true;
        const QPointer<SessionCommandDispatcher> self(this);
        const QByteArray verb = invoke.commandVerb;
        const quint32 commandId = invoke.commandId;
        const QString owner = m_sessionOwner;
        m_transmitAccess.keying(command, [self, verb, commandId, owner](
                                             const RemoteKeying::Result& result) {
            if (self.isNull()) {
                return;
            }
            QList<MirrorUpdate> values;
            QString reason;
            if (result.accepted) {
                values.append({0, "phase", MirrorWireKind::Utf8, QStringLiteral("completed")});
                if (result.epoch != 0) {
                    values.append({0, "epoch", MirrorWireKind::Int64,
                                   QVariant(static_cast<qlonglong>(result.epoch))});
                }
            } else if (!result.refusal.isEmpty()) {
                reason = result.refusal.text;
                values = {{0, "refusalCode", MirrorWireKind::Utf8,
                           QString::fromUtf8(result.refusal.code)},
                          {0, "refusalFix", MirrorWireKind::Utf8,
                           QString::fromUtf8(result.refusal.fix)}};
            } else {
                reason = result.reason;
            }
            self->emitResultAs(owner, SessionMessages::commandResult(
                                          verb, commandId, result.accepted, reason,
                                          result.accepted ? QList<QByteArray>{"pureSignal"}
                                                          : QList<QByteArray>{},
                                          values));
        });
        return;
    }
    if (!stop && *action != Ps3Action::SaveCorrection
        && !(arming && m_pureSignalArmingOffered)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("PureSignal cannot be run from a remote window."), {});
        return;
    }
    // Fix wave M2 (ruling 8.5): stopping the two-tone test is a release of
    // the transmission, the holder's; another device stops it only by
    // taking transmit.
    if (*action == Ps3Action::SetTwoTone && stop && m_transmitAccess.release) {
        if (const TxRefusal refusal = m_transmitAccess.release(m_requester); !refusal.isEmpty()) {
            emitRefusal(invoke.commandVerb, invoke.commandId, refusal);
            return;
        }
    }
    // Version 13: arming is taken on the air from a peer that may change
    // the transmit settings, as the local PureSignal dialog arms keyed.
    if (arming && !m_transmitSettingsOnAir) {
        QString onAir;
        if (m_radioModel->stationOnAirRefusal(&onAir)) {
            emitResult(invoke.commandVerb, invoke.commandId, false, onAir, {});
            return;
        }
    }
    for (const PendingPureSignalCommand& command : std::as_const(m_pureSignalCommands)) {
        // Fix wave I1: ids are counted per client, so another session's
        // action with the same id is not this one.
        if (command.commandId == invoke.commandId && command.owner == m_sessionOwner) {
            emitResult(invoke.commandVerb, invoke.commandId, false,
                       QStringLiteral("This PureSignal request is already in progress."), {});
            return;
        }
    }
    const quint32 id = facade->requestAction(*action, *arguments);
    if (!id) {
        emitResult(invoke.commandVerb, invoke.commandId, false, facade->lastActionError(), {});
        return;
    }
    m_pureSignalCommands.insert(id, {invoke.commandId, invoke.commandVerb, m_sessionOwner});
    emit commandResultReady(SessionMessages::commandResult(invoke.commandVerb, invoke.commandId,
        true, {}, {}, {{0, "phase", MirrorWireKind::Utf8, QStringLiteral("accepted")}}));
}

void SessionCommandDispatcher::handleNnrAction(const SessionMessage& invoke)
{
    const bool diagnostics = invoke.commandVerb == "nnr.setDiagnostics";
    const bool shapeValid = diagnostics
        ? hasExactlyArguments(invoke.arguments, {"sliceId", "testMode", "outputMode"})
        : hasExactlyArguments(invoke.arguments, {"sliceId"});
    int sliceId = -1;
    int testMode = 0;
    int outputMode = 1;
    bool typesValid = shapeValid && findIntArgument(invoke.arguments, "sliceId", &sliceId) == ArgumentStatus::Ok;
    for (const auto& argument : invoke.arguments) {
        typesValid = typesValid && argument.kind == MirrorWireKind::Int64;
    }
    if (diagnostics) {
        typesValid = typesValid && findIntArgument(invoke.arguments, "testMode", &testMode) == ArgumentStatus::Ok
            && findIntArgument(invoke.arguments, "outputMode", &outputMode) == ArgumentStatus::Ok;
    }
    SliceModel* slice = typesValid ? m_radioModel->sliceById(sliceId) : nullptr;
    if (!slice) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not apply this NNR change to that receiver."), {});
        return;
    }
    QString reason;
    bool accepted = false;
    if (diagnostics) {
        accepted = m_radioModel->setNnrDiagnosticMode(sliceId, testMode, outputMode, &reason);
    } else if (invoke.commandVerb == "nnr.tryAgain") {
        // R-R3-40: the operator asks for the saved NNR choice back. The
        // Core's RadioModel clears the runtime limit synchronously.
        slice->requestNnrRetry();
        accepted = slice->nnrLimit() == static_cast<int>(NnrLimit::None);
        if (!accepted) {
            reason = QStringLiteral("Noise reduction could not try again.");
        }
    } else {
        slice->resetNnrTuning();
        reason = slice->nnrLastError();
        accepted = reason.isEmpty();
    }
    emitResult(invoke.commandVerb, invoke.commandId, accepted, reason,
               accepted ? QList<QByteArray>{ObjectRegistry::keyForSlice(sliceId)} : QList<QByteArray>{});
}

void SessionCommandDispatcher::handleNotchAction(const SessionMessage& invoke)
{
    // Exact shapes, exact wire kinds: a remote window's notch edit either
    // names one notch (or one receiver, for an add) in the expected form or
    // changes nothing.
    const QByteArray& verb = invoke.commandVerb;
    const auto kindIs = [&invoke](const QByteArray& name, MirrorWireKind kind) {
        return hasWireKind(invoke.arguments, name, kind);
    };
    int id = -1;
    int sliceId = -1;
    double centreHz = 0.0;
    double widthHz = 0.0;
    bool active = false;
    bool valid = false;
    if (verb == "notch.add") {
        valid = hasExactlyArguments(invoke.arguments, {"sliceId", "centreHz", "widthHz"})
            && kindIs("sliceId", MirrorWireKind::Int64)
            && findIntArgument(invoke.arguments, "sliceId", &sliceId) == ArgumentStatus::Ok
            && kindIs("centreHz", MirrorWireKind::Float64)
            && kindIs("widthHz", MirrorWireKind::Float64)
            && findFiniteDoubleArgument(invoke.arguments, "centreHz", &centreHz)
            && findFiniteDoubleArgument(invoke.arguments, "widthHz", &widthHz);
    } else if (verb == "notch.move") {
        valid = hasExactlyArguments(invoke.arguments, {"id", "centreHz", "widthHz"})
            && kindIs("id", MirrorWireKind::Int64)
            && findIntArgument(invoke.arguments, "id", &id) == ArgumentStatus::Ok
            && kindIs("centreHz", MirrorWireKind::Float64)
            && kindIs("widthHz", MirrorWireKind::Float64)
            && findFiniteDoubleArgument(invoke.arguments, "centreHz", &centreHz)
            && findFiniteDoubleArgument(invoke.arguments, "widthHz", &widthHz);
    } else if (verb == "notch.setActive") {
        QVariant raw;
        valid = hasExactlyArguments(invoke.arguments, {"id", "active"})
            && kindIs("id", MirrorWireKind::Int64)
            && findIntArgument(invoke.arguments, "id", &id) == ArgumentStatus::Ok
            && kindIs("active", MirrorWireKind::Bool)
            && findArgument(invoke.arguments, "active", &raw)
            && raw.typeId() == QMetaType::Bool;
        active = raw.toBool();
    } else if (verb == "notch.delete") {
        valid = hasExactlyArguments(invoke.arguments, {"id"})
            && kindIs("id", MirrorWireKind::Int64)
            && findIntArgument(invoke.arguments, "id", &id) == ArgumentStatus::Ok;
    } else if (verb == "notch.addAtSlice") {
        // R-IOS-27, R-IOS-06 (notchControlVersion 2): the desktop's +TNF.
        // The Core composes the centre and width from its own slice.
        valid = hasExactlyArguments(invoke.arguments, {"sliceId"})
            && kindIs("sliceId", MirrorWireKind::Int64)
            && findIntArgument(invoke.arguments, "sliceId", &sliceId) == ArgumentStatus::Ok;
    } else {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The Core does not know this request. Updating the Core may help."), {});
        return;
    }
    if (!valid) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("This notch change is not one this Core understands."), {});
        return;
    }

    QString reason;
    bool accepted = false;
    int addedId = -1;
    if (verb == "notch.add") {
        accepted = m_radioModel->addNotchFromStation(sliceId, centreHz, widthHz, &addedId, &reason);
    } else if (verb == "notch.addAtSlice") {
        accepted = m_radioModel->addTnfFromStation(sliceId, &addedId, &reason);
    } else if (verb == "notch.move") {
        accepted = m_radioModel->moveNotchFromStation(id, centreHz, widthHz, &reason);
    } else if (verb == "notch.setActive") {
        accepted = m_radioModel->setNotchActiveFromStation(id, active, &reason);
    } else {
        accepted = m_radioModel->deleteNotchFromStation(id, &reason);
    }

    QList<MirrorUpdate> values;
    if (accepted) {
        // The list revision after this change, so the window can hold its
        // own view of the edit until the mirror has caught up with it.
        values.append({0, "revision", MirrorWireKind::Int64,
                       static_cast<qlonglong>(m_radioModel->notchListRevision())});
        if (verb == "notch.add" || verb == "notch.addAtSlice") {
            values.append({0, "id", MirrorWireKind::Int64, static_cast<qlonglong>(addedId)});
        }
    }
    emit commandResultReady(SessionMessages::commandResult(
        verb, invoke.commandId, accepted, accepted ? QString() : reason,
        accepted ? QList<QByteArray>{"notches"} : QList<QByteArray>{}, values));
}

void SessionCommandDispatcher::emitResult(const QByteArray& verb, quint32 commandId,
                                          bool accepted, const QString& reason,
                                          const QList<QByteArray>& affectedKeys)
{
    emit commandResultReady(
        SessionMessages::commandResult(verb, commandId, accepted, reason, affectedKeys));
}

void SessionCommandDispatcher::emitResultAs(const QString& owner, const SessionMessage& result)
{
    // Fix wave I1: saved and restored, so a later result emitted inside
    // another session's dispatch leaves that dispatch's owner in place.
    const std::optional<QString> previous = m_resultOwner;
    const QPointer<SessionCommandDispatcher> self(this);
    m_resultOwner = owner;
    emit commandResultReady(result);
    if (self) { m_resultOwner = previous; }
}

// ── addSlice ─────────────────────────────────────────────────────────────

void SessionCommandDispatcher::handleAddSlice(const SessionMessage& invoke)
{
    QVariant panIdArg;
    if (!findArgument(invoke.arguments, "initialPanId", &panIdArg)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }

    // RadioModel::addSlice() (RadioModel.cpp) can reject a placement after
    // partial construction, rolling back and returning -1 -- but only
    // after already emitting sliceAddRejected with the real, human-
    // readable reason (design addendum: "Rejected creation is first-class
    // ... The command result carries the reason"). A temporary connection
    // captures it; the call is synchronous, so the emission (if any)
    // happens before addSlice() returns and before this connection is torn
    // down. The by-reference capture below is correct only under the
    // class-level same-thread invariant: it relies on the connected signal
    // firing synchronously, inside this call, before `rejectionReason`
    // goes out of scope. A future thread split that made this connection
    // cross-thread would auto-queue it and turn this into a dangling read.
    QString rejectionReason;
    const QMetaObject::Connection conn = connect(
        m_radioModel, &RadioModel::sliceAddRejected, this,
        [&rejectionReason](const QString& reason) { rejectionReason = reason; });
    int id = -1;
    {
        // iPhone app Task 73: the new slice is the requesting device's.
        const SliceOwnership::CreatorScope creator(m_radioModel->sliceOwnership(), m_requester);
        // A requested slice is a new receiver: RIT and XIT off.
        id = m_radioModel->addSlice(panIdArg.toString(), /*restoreSavedState=*/false,
                                    /*newReceiver=*/true);
    }
    QObject::disconnect(conn);

    if (id < 0) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   rejectionReason.isEmpty()
                       ? QStringLiteral("The Core could not add another receiver.")
                       : rejectionReason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(),
               { ObjectRegistry::keyForSlice(id) });
}

// ── removeSlice ──────────────────────────────────────────────────────────

void SessionCommandDispatcher::handleRemoveSlice(const SessionMessage& invoke)
{
    int sliceId = 0;
    switch (findIntArgument(invoke.arguments, "sliceId", &sliceId)) {
    case ArgumentStatus::Missing:
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    case ArgumentStatus::NotRepresentable:
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   notRepresentableReason(), {});
        return;
    case ArgumentStatus::Ok:
        break;
    }

    // Fix wave 3 (Important 1): the slice asked about, by identity, so a
    // slice closed and its id reused before the change runs (by any
    // device, the asker included) is never changed in its place.
    const QPointer<SliceModel> askedSlice(m_radioModel->sliceById(sliceId));
    if (askedSlice.isNull()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("That receiver is no longer on the Core."), {});
        return;
    }
    // Slice control plan Task 4 (ruling Q6): closing a slice other devices
    // still listen to, from its controller, releases it instead: it stays
    // for them. An older window's close follows the same rule.
    if (!m_requester.isEmpty() && !m_sliceAccessController.isNull()
        && m_sliceAccessController->closeIsRelease(m_requester, sliceId)) {
        const SliceOwnership* ownership = m_radioModel->sliceOwnership();
        const SliceAccessController::Result result = m_sliceAccessController->release(
            m_requester, ownership->refOf(sliceId), ownership->controlRevision(sliceId));
        emitResult(invoke.commandVerb, invoke.commandId, result.accepted, result.reason,
                   result.accepted ? QList<QByteArray>{ObjectRegistry::keyForSlice(sliceId)}
                                   : QList<QByteArray>{});
        return;
    }
    // Slice control plan Task 7: the Core's last slice closes by the claims
    // rule when its controller closes it and nobody else is on it (a
    // release that leaves nobody on it); the Core then has no slice.
    if (m_radioModel->slices().size() <= 1 && !m_requester.isEmpty()
        && !m_sliceAccessController.isNull()) {
        const SliceOwnership* ownership = m_radioModel->sliceOwnership();
        const SliceAccessController::Result result = m_sliceAccessController->release(
            m_requester, ownership->refOf(sliceId), ownership->controlRevision(sliceId));
        emitResult(invoke.commandVerb, invoke.commandId, result.accepted, result.reason,
                   result.accepted ? QList<QByteArray>{ObjectRegistry::keyForSlice(sliceId)}
                                   : QList<QByteArray>{});
        return;
    }
    if (m_radioModel->slices().size() <= 1) {
        // RadioModel::removeSlice() (RadioModel.cpp) silently no-ops rather
        // than remove the last remaining slice -- no signal marks this
        // rejection (there is nothing wrong with the request itself, only
        // with the station's state), so it has to be caught here, before
        // the call, or the result would wrongly claim success.
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The last receiver cannot be removed."), {});
        return;
    }

    const QByteArray key = ObjectRegistry::keyForSlice(sliceId);
    m_radioModel->removeSlice(sliceId);
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), { key });
}

// ── slice.selectBand ─────────────────────────────────────────────────────

// R-IOS-27, R-IOS-06 (bandSelectVersion 1): a band button of the desktop's
// per-pan BAND grid, for one slice. The Core runs the desktop's own band
// change on that slice (RadioModel::onBandButtonClicked(SliceModel*, Band),
// as ContainerButtonDispatcher does for a container's slice), so the band's
// saved frequency, mode and filter come back, or its seed on a first visit.
// The desktop offers every grid band on every radio and does not hold a
// band change while the radio is on the air, so neither is refused here.
// Its own refusal (a locked slice) comes back through bandClickIgnored with
// the desktop's words. A band the slice is already on changes nothing and
// is accepted, as the desktop's click is silently a no-op.
void SessionCommandDispatcher::handleSelectBand(const SessionMessage& invoke)
{
    int sliceId = -1;
    int bandId = -1;
    if (!hasExactlyArguments(invoke.arguments, { "sliceId", "band" })
        || !hasWireKind(invoke.arguments, "sliceId", MirrorWireKind::Int64)
        || !hasWireKind(invoke.arguments, "band", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "band", &bandId) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to change band was not understood."), {});
        return;
    }
    SliceModel* const slice = m_radioModel->sliceById(sliceId);
    if (slice == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("That receiver is no longer on the Core."), {});
        return;
    }
    std::optional<Band> band;
    for (const BandGridEntry& candidate : kBandGrid) {
        if (static_cast<int>(candidate.band) == bandId) {
            band = candidate.band;
        }
    }
    // One of the radio's transverters. onBandButtonClicked says why when it
    // is off.
    for (int slot = 0; slot < kTransverterCount; ++slot) {
        if (static_cast<int>(bandForTransverterSlot(slot)) == bandId
            && m_radioModel->transverterTable().slot(slot).used) {
            band = bandForTransverterSlot(slot);
        }
    }
    if (!band) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core has no band button for that band."), {});
        return;
    }

    // onBandButtonClicked returns nothing; a refusal is its bandClickIgnored
    // signal, emitted synchronously inside the call (the same-thread
    // invariant handleAddSlice relies on).
    QString ignoredReason;
    const QMetaObject::Connection conn = connect(
        m_radioModel, &RadioModel::bandClickIgnored, this,
        [&ignoredReason](Band, const QString& reason) { ignoredReason = reason; });
    m_radioModel->onBandButtonClicked(slice, *band);
    QObject::disconnect(conn);

    if (!ignoredReason.isEmpty()) {
        emitResult(invoke.commandVerb, invoke.commandId, false, ignoredReason, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(),
               { ObjectRegistry::keyForSlice(sliceId) });
}

// ── addSliceOnPan ────────────────────────────────────────────────────────

void SessionCommandDispatcher::handleAddSliceOnPan(const SessionMessage& invoke)
{
    QVariant panIdArg;
    if (!findArgument(invoke.arguments, "panId", &panIdArg)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }

    // addSliceOnPan() returns void (RadioModel.h), unlike addSlice(), so
    // the outcome has to be read off the two signals its own cap check and
    // its addSlice() delegate can each produce: sliceAdded(id) on success,
    // sliceAddRejected(reason) either from the cap check itself or from
    // addSlice()'s own allocator rollback. Both connections are torn down
    // immediately after the synchronous call returns. As in handleAddSlice
    // above, the by-reference captures below depend on the class-level
    // same-thread invariant -- a cross-thread connection would auto-queue
    // and read `newId`/`rejectionReason` after they are gone.
    int newId = -1;
    QString rejectionReason;
    const QMetaObject::Connection addedConn = connect(
        m_radioModel, &RadioModel::sliceAdded, this,
        [&newId](int id) { newId = id; });
    const QMetaObject::Connection rejectedConn = connect(
        m_radioModel, &RadioModel::sliceAddRejected, this,
        [&rejectionReason](const QString& reason) { rejectionReason = reason; });

    // A requested slice is a new receiver: RIT and XIT off. The exception is
    // the station device's own window filling its pans at connect, which
    // brings back a saved layout's receiver (HostingSliceActions::addOnPan) on
    // its own frequency, mode, filter and sample rate, as a window without a
    // Core does. Any other device's request is new whatever it sends, so a
    // device on the link cannot take a letter back this way.
    QVariant restoredFillArg;
    const bool restoredFill = m_requester == SliceOwnership::stationDevice()
        && findArgument(invoke.arguments, "restoredFill", &restoredFillArg)
        && restoredFillArg.toBool();
    {
        // iPhone app Task 73: the new slice is the requesting device's.
        const SliceOwnership::CreatorScope creator(m_radioModel->sliceOwnership(), m_requester);
        m_radioModel->addSliceOnPan(panIdArg.toString(), /*restoreSavedState=*/restoredFill,
                                    /*newReceiver=*/!restoredFill);
    }

    QObject::disconnect(addedConn);
    QObject::disconnect(rejectedConn);

    if (newId < 0) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   rejectionReason.isEmpty()
                       ? QStringLiteral("The Core could not add another receiver.")
                       : rejectionReason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(),
               { ObjectRegistry::keyForSlice(newId) });
}

// ── requestSliceSampleRate ───────────────────────────────────────────────

void SessionCommandDispatcher::handleRequestSliceSampleRate(const SessionMessage& invoke)
{
    // Fix wave: a confirmed rate change's closes, for this dispatch only.
    const QHash<int, ClosingSlice> closingOwners = std::exchange(m_rateClosing, {});
    const std::function<void(int)> close = std::exchange(m_rateClose, {});
    const QString changedReason = std::exchange(m_rateChangedReason, {});
    int sliceId = 0;
    int rateHz = 0;
    const ArgumentStatus sliceIdStatus =
        findIntArgument(invoke.arguments, "sliceId", &sliceId);
    const ArgumentStatus rateHzStatus = findIntArgument(invoke.arguments, "rateHz", &rateHz);
    // One combined message for the missing case, as before -- naming both
    // is what tells a peer this verb needs the pair. The out-of-range
    // case names the offending argument specifically, because there the
    // peer sent something and needs to know WHICH one was refused.
    if (sliceIdStatus == ArgumentStatus::Missing || rateHzStatus == ArgumentStatus::Missing) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (sliceIdStatus == ArgumentStatus::NotRepresentable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   notRepresentableReason(), {});
        return;
    }
    if (rateHzStatus == ArgumentStatus::NotRepresentable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   notRepresentableReason(), {});
        return;
    }

    // Fix wave 3 (Important 1): the slice asked about, by identity, so a
    // slice closed and its id reused before the change runs (by any
    // device, the asker included) is never changed in its place.
    const QPointer<SliceModel> askedSlice(m_radioModel->sliceById(sliceId));
    if (askedSlice.isNull()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("That receiver is no longer on the Core."), {});
        return;
    }

    // A rate off the radio's ladder is refused here, as handleSetRadioSampleRate
    // refuses it. Taken, a stale or hand-made request moves the radio off its
    // ladder: the wire saturates at the board's top rate while WDSP and the
    // display run at the rate asked for. With no radio connected there is no
    // ladder and no wire to move: the change is the model's, as before.
    const QVector<int> allowed = m_radioModel->allowedStreamSampleRates();
    if (!allowed.isEmpty() && !allowed.contains(rateHz)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("This radio cannot run at that sample rate."), {});
        return;
    }

    // Deferred to a LATER turn of RadioModel's own event loop -- see the
    // class comment for why this is the one verb that cannot run inline.
    // self/radioModel are QPointer copies so the daemon tearing either one
    // down before this queued call runs leaves nothing dangling; the
    // by-value capture of verb/commandId/sliceId/rateHz keeps this
    // self-contained once dispatch() (and `invoke`, which is a reference to
    // a caller-owned temporary) has returned.
    const QByteArray verb = invoke.commandVerb;
    const quint32 commandId = invoke.commandId;
    // Fix wave I1: the result is this session's, whichever dispatch is
    // running when it arrives.
    const QString owner = m_sessionOwner;
    // Fix wave 2 (Important 4): the device this change acts for, and the
    // check that refused another device's slice here, run again when the
    // change is applied: the slice may have closed and its id gone to
    // another device's new slice in between.
    const QByteArray requester = m_requester;
    const SliceAccess access = m_sliceAccess;
    const QPointer<SessionCommandDispatcher> self(this);
    const QPointer<RadioModel> radioModel(m_radioModel);

    QMetaObject::invokeMethod(
        m_radioModel,
        [self, radioModel, verb, commandId, sliceId, rateHz, owner, closingOwners, close,
         changedReason, requester, access, askedSlice]() {
            if (self.isNull() || radioModel.isNull()) {
                return;
            }
            if (!requester.isEmpty() && access) {
                const QString refusal = access(requester, sliceId);
                if (!refusal.isEmpty()) {
                    self->emitResultAs(owner, SessionMessages::commandResult(
                        verb, commandId, false, refusal, {}));
                    return;
                }
            }
            // Fix wave 3 (Important 1): the id must still name the slice
            // asked about; a reuse by another device is refused above as
            // that device's, a reuse by the asker (or by nobody) here.
            if (askedSlice.isNull() || radioModel->sliceById(sliceId) != askedSlice.data()) {
                self->emitResultAs(owner, SessionMessages::commandResult(
                    verb, commandId, false,
                    QStringLiteral("That receiver is no longer on the Core."), {}));
                return;
            }
            // A confirmed change closes exactly the slices it was confirmed
            // for: each id must still name the same slice, with the owner
            // it had at the proceed, or the whole change is refused and
            // nothing closes (fix wave 3: identity, so an id reused by the
            // same owner, or by nobody, is caught too).
            QSet<int> closing;
            for (auto it = closingOwners.cbegin(); it != closingOwners.cend(); ++it) {
                SliceModel* const now = radioModel->sliceById(it.key());
                if (now == nullptr || it.value().slice.isNull() || now != it.value().slice.data()
                    || radioModel->sliceOwnership()->mark(it.key()).subject()
                           != it.value().owner) {
                    self->emitResultAs(owner, SessionMessages::commandResult(
                        verb, commandId, false,
                        changedReason.isEmpty()
                            ? QStringLiteral("That setting changed since you asked. "
                                             "Make the change again.")
                            : changedReason,
                        {}));
                    return;
                }
                closing.insert(it.key());
            }

            // Actual scope, not requested scope (see the class comment):
            // snapshot every slice's rate before, act, then report
            // whichever slices' rates actually differ afterward. Correct
            // regardless of WHY more than one moved -- co-hosted slices
            // sharing requestSliceSampleRate's target DDC stream, or (on a
            // Protocol 1 board) the request escalating all the way to
            // RadioModel::setSampleRateLive's radio-wide sequence.
            QHash<int, int> before;
            for (SliceModel* slice : radioModel->slices()) {
                if (slice != nullptr) {
                    before.insert(slice->sliceIndex(), slice->sampleRateHz());
                }
            }

            // setStreamSampleRate (RadioModel.cpp) can refuse the retune
            // outright -- every slice stays exactly where it was -- and
            // reports that through sliceRetuneRejected with a human-
            // readable reason, the same pattern handleAddSlice's
            // sliceAddRejected capture uses. requestSliceSampleRate() is
            // synchronous, so the emission (if any) lands before it
            // returns and before this connection is torn down. This
            // by-reference capture is ALREADY running inside a queued
            // lambda on RadioModel's thread (see this method's own
            // deferral above), so it depends on the same same-thread
            // invariant as handleAddSlice's capture, one level further in.
            QString rejectionReason;
            const QMetaObject::Connection conn = connect(
                radioModel, &RadioModel::sliceRetuneRejected, self,
                [&rejectionReason](int, const QString& reason) { rejectionReason = reason; });
            radioModel->requestSliceSampleRateClosing(sliceId, rateHz, closing, close);
            QObject::disconnect(conn);

            if (!rejectionReason.isEmpty()) {
                self->emitResultAs(owner, SessionMessages::commandResult(
                                              verb, commandId, false, rejectionReason, {}));
                return;
            }

            QList<QByteArray> affected;
            for (SliceModel* slice : radioModel->slices()) {
                if (slice == nullptr) {
                    continue;
                }
                const int id = slice->sliceIndex();
                if (before.value(id, -1) != slice->sampleRateHz()) {
                    affected.append(ObjectRegistry::keyForSlice(id));
                }
            }
            // An empty `affected` here is a legitimate no-op (the slice was
            // not yet bound to a stream, or was already at this rate --
            // requestSliceSampleRate()'s own idempotent-check paths,
            // RadioModel.cpp), not a failure: RadioModel raised no
            // rejection, so nothing here second-guesses that.
            self->emitResultAs(owner, SessionMessages::commandResult(verb, commandId, true,
                                                                     QString(), affected));
        },
        Qt::QueuedConnection);
}

// ── setActiveSliceById ───────────────────────────────────────────────────

// Fix round 1 review finding (Important 1): before this verb existed, a
// remote operator's active-slice click had no path to the daemon at all.
// SliceModel::active carries no WRITE (SliceModel.h), so StateMirror::
// applyInbound() always fell through to applyMirroredValue(), which
// refused it outright (SliceModel.cpp) -- both inbound doors were shut.
// This verb is the one that was missing.
//
// Mechanically identical to handleRemoveSlice above: resolve the id,
// check the RadioModel entry point's own success/failure signal (here a
// bool return rather than an existence probe plus a separate guard), and
// report the resulting scope. RadioModel::setActiveSliceById() already
// does its own "no such slice" check internally (sliceById(sliceId) ==
// nullptr) and returns false, so this handler does not duplicate it --
// unlike handleRemoveSlice, which has a SECOND rejection RadioModel
// signals nothing about (the last-slice guard) and therefore does have to
// duplicate.
void SessionCommandDispatcher::handleSetActiveSliceById(const SessionMessage& invoke)
{
    int sliceId = 0;
    switch (findIntArgument(invoke.arguments, "sliceId", &sliceId)) {
    case ArgumentStatus::Missing:
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    case ArgumentStatus::NotRepresentable:
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   notRepresentableReason(), {});
        return;
    case ArgumentStatus::Ok:
        break;
    }

    // Captured BEFORE the call: this is the slice that is ABOUT to stop
    // being active, and setActiveSliceById() (RadioModel.cpp) reassigns
    // m_activeSlice as its very first side effect on success, so reading
    // this afterward would already show the NEW slice.
    //
    // iPhone app Task 73 (ruling 5.10): with a requesting device, its own
    // active slice among its own, which is the one that stops being active.
    SliceModel* const previouslyActive = m_radioModel->activeSlice();
    const int previouslyActiveId = !m_requester.isEmpty()
        ? m_radioModel->sliceOwnership()->activeFor(m_requester)
        : ((previouslyActive != nullptr) ? previouslyActive->sliceIndex() : -1);

    const bool activated = !m_requester.isEmpty()
        ? m_radioModel->setActiveSliceByIdFor(m_requester, sliceId)
        : m_radioModel->setActiveSliceById(sliceId);
    if (!activated) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("That receiver is no longer on the Core."), {});
        return;
    }

    // The newly-active key, plus the previously-active one when it is a
    // DIFFERENT slice -- requesting the slice that was already active is a
    // legitimate no-op accept (RadioModel::setActiveSlice()'s own
    // change-guard makes it one), and reporting the same key twice would
    // not describe two objects moving, just one.
    QList<QByteArray> affected{ ObjectRegistry::keyForSlice(sliceId) };
    if (previouslyActiveId >= 0 && previouslyActiveId != sliceId) {
        affected.append(ObjectRegistry::keyForSlice(previouslyActiveId));
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), affected);
}

void SessionCommandDispatcher::handleRequestStreamCtunPinned(const SessionMessage& invoke)
{
    int sliceId = 0;
    QVariant pinned;
    if (!hasExactlyArguments(invoke.arguments, { "sliceId", "pinned" })
        || findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok
        || !findArgument(invoke.arguments, "pinned", &pinned)
        || pinned.typeId() != QMetaType::Bool) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (!m_radioModel->requestStreamCtunPinned(sliceId, pinned.toBool())) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("That receiver is not running on the Core."), {});
        return;
    }
    QList<QByteArray> affected;
    if (SliceModel* slice = m_radioModel->sliceById(sliceId)) {
        for (int id : m_radioModel->slicesOnStream(slice->streamIndex())) {
            affected.append(ObjectRegistry::keyForSlice(id));
        }
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), affected);
}

void SessionCommandDispatcher::handleRequestStreamCentre(const SessionMessage& invoke)
{
    int sliceId = 0;
    double centreHz = 0.0;
    if (!hasExactlyArguments(invoke.arguments, { "sliceId", "centreHz" })
        || findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok
        || !findFiniteDoubleArgument(invoke.arguments, "centreHz", &centreHz)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    SliceModel* const slice = m_radioModel->sliceById(sliceId);
    const int stream = slice ? slice->streamIndex() : -1;
    if (!m_radioModel->requestStreamCentre(sliceId, centreHz)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("C-Tune cannot center there while other receivers share this spectrum."), {});
        return;
    }
    QList<QByteArray> affected;
    for (int id : m_radioModel->slicesOnStream(stream)) {
        affected.append(ObjectRegistry::keyForSlice(id));
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), affected);
}

void SessionCommandDispatcher::handleConfigureTgxl(const SessionMessage& invoke)
{
    QString host;
    int port = 0;
    if (!hasExactlyArguments(invoke.arguments, { "host", "port" })
        || !findUtf8Argument(invoke.arguments, "host", &host)
        || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok
        || port < 1 || port > 65535) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }

    QString reason;
    if (!m_radioModel->configureTgxlForStation(host, static_cast<quint16>(port), &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not set up the Tuner Genius XL.") : reason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

void SessionCommandDispatcher::handleDisconnectTgxl(const SessionMessage& invoke)
{
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }

    QString reason;
    if (!m_radioModel->disconnectTgxlForStation(&reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not disconnect the Tuner Genius XL.") : reason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// R-R3-47 / R-R3-22: the Power Genius's address, as configureTgxl's.
// Accepted means saved and identifying; `amplifier`.connectionPhase says
// whether it connected.
void SessionCommandDispatcher::handleConfigurePgxl(const SessionMessage& invoke)
{
    QString host;
    int port = 0;
    if (!hasExactlyArguments(invoke.arguments, { "host", "port" })
        || !findUtf8Argument(invoke.arguments, "host", &host)
        || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok
        || port < 1 || port > 65535) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->configurePgxlForStation(host, static_cast<quint16>(port), &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not set up the Power Genius.") : reason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// R-R3-47 / R-R3-22: the RF-Kit's configure rule, as the Power Genius's.
void SessionCommandDispatcher::handleConfigureRfKit(const SessionMessage& invoke)
{
    QString host;
    int port = 0;
    if (!hasExactlyArguments(invoke.arguments, { "host", "port" })
        || !findUtf8Argument(invoke.arguments, "host", &host)
        || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok
        || port < 1 || port > 65535) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->configureRfKitForStation(host, static_cast<quint16>(port), &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not set up the RF-Kit amplifier.")
                                    : reason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

void SessionCommandDispatcher::handleDisconnectRfKit(const SessionMessage& invoke)
{
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The disconnect request for the RF-Kit amplifier was not "
                                  "understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->disconnectRfKitForStation(&reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not disconnect the RF-Kit "
                                                     "amplifier.")
                                    : reason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// I4 (R-R3-47, remoteRfKitControlVersion 3): the local page's Reset amp
// error, sent by the Core to its admitted amp.
void SessionCommandDispatcher::handleResetRfKitError(const SessionMessage& invoke)
{
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to reset the RF-Kit amplifier's error was not "
                                  "understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->resetRfKitErrorForStation(&reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not reset the RF-Kit "
                                                     "amplifier's error.")
                                    : reason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 10, remoteRfKitControlVersion 4): the RF-Kit's
// OPERATE or STANDBY, sent to the Core's admitted amp as the local applet's
// request. Refused while the radio is on the air or the Core is not
// connected to the amp; nothing is sent then.
void SessionCommandDispatcher::handleSetRfKitOperate(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QVariant on;
    if (!hasExactlyArguments(invoke.arguments, { "on" })
        || !findArgument(invoke.arguments, "on", &on) || on.typeId() != QMetaType::Bool) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to put the RF-Kit amplifier in operate or "
                                  "standby was not understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setRfKitOperateForStation(on.toBool(), &reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not switch the RF-Kit "
                                                     "amplifier.")
                                    : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 10): the applet's ANT 1 to 4, an internal antenna.
void SessionCommandDispatcher::handleSetRfKitAntenna(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    int port = 0;
    if (!hasExactlyArguments(invoke.arguments, { "port" })
        || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to switch the RF-Kit amplifier's antenna was "
                                  "not understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setRfKitAntennaForStation(port, &reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not switch the RF-Kit "
                                                     "amplifier's antenna.")
                                    : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 10): the RF-Kit page's "Set amp to TCI mode".
void SessionCommandDispatcher::handleSetRfKitTciMode(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to put the RF-Kit amplifier in TCI mode was not "
                                  "understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setRfKitTciModeForStation(&reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not put the RF-Kit amplifier "
                                                     "in TCI mode.")
                                    : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 10): the RF-Kit page's Host and Port, saved on the
// Core for its radio without dialling.
void SessionCommandDispatcher::handleSetRfKitAddress(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QString host;
    int port = 0;
    if (!hasExactlyArguments(invoke.arguments, { "host", "port" })
        || !findUtf8Argument(invoke.arguments, "host", &host)
        || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to save the RF-Kit amplifier address was not "
                                  "understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setRfKitAddressForStation(host, port, &reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not save the RF-Kit "
                                                     "amplifier address.")
                                    : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

void SessionCommandDispatcher::handleSetRfKitEnabled(const SessionMessage& invoke)
{
    QVariant enabled;
    if (!hasExactlyArguments(invoke.arguments, { "enabled" })
        || !findArgument(invoke.arguments, "enabled", &enabled)
        || enabled.typeId() != QMetaType::Bool) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to turn the RF-Kit amplifier on or off was not "
                                  "understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setRfKitEnabledForStation(enabled.toBool(), &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not change its RF-Kit "
                                                     "amplifier switch.")
                                    : reason, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// iPhone app Task 71 (R-IOS-02, ruling 4.12, sessionHolderVersion 1): the
// device leaves the Core on purpose. StationServer answers a peer without
// sessionHolderVersion 1 before this runs; here the request is checked, the
// result goes out, and StationServer frees the place and ends the
// connection.
void SessionCommandDispatcher::handleSessionLeave(const SessionMessage& invoke)
{
    if (!invoke.arguments.isEmpty()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to leave the Core was not understood."), {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
    emit sessionLeaveRequested();
}

// iPhone app Task 74 (R-IOS-30): confirm.proceed {id, choice},
// confirm.cancel {id}, notice.takeBack {id}. The arguments are read here;
// what they do is the Core's confirm step (StationServer).
void SessionCommandDispatcher::setSliceAccessController(SliceAccessController* controller)
{
    m_sliceAccessController = controller;
}

// Slice control plan Task 4 (sliceAccessVersion 1): the slice by its id and
// incarnation, take and release with the control revision the device saw.
// StationServer refuses these to a device that did not declare
// sliceAccess before they reach here.
void SessionCommandDispatcher::handleSliceAccessVerb(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const bool withRevision = verb == "slice.takeControl" || verb == "slice.release";
    const auto exactUnsigned = [&invoke](const QByteArray& name, quint64* value) {
        for (const MirrorUpdate& argument : invoke.arguments) {
            if (argument.name != name) {
                continue;
            }
            if (argument.kind != MirrorWireKind::Int64
                || argument.value.typeId() != QMetaType::LongLong
                || argument.value.toLongLong() < 0) {
                return false;
            }
            *value = static_cast<quint64>(argument.value.toLongLong());
            return true;
        }
        return false;
    };
    quint64 sliceId = 0;
    SliceOwnership::SliceRef ref;
    quint64 revision = 0;
    const bool shape = withRevision
        ? hasExactlyArguments(invoke.arguments, {"sliceId", "incarnation", "controlRevision"})
        : hasExactlyArguments(invoke.arguments, {"sliceId", "incarnation"});
    if (!shape || !exactUnsigned("sliceId", &sliceId) || sliceId > 63
        || !exactUnsigned("incarnation", &ref.incarnation)
        || (withRevision && !exactUnsigned("controlRevision", &revision))) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    ref.sliceId = static_cast<int>(sliceId);
    if (m_sliceAccessController.isNull() || m_requester.isEmpty()) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("This Core cannot share slices between devices."), {});
        return;
    }
    SliceAccessController::Result result;
    if (verb == "slice.listen") {
        result = m_sliceAccessController->listen(m_requester, ref);
    } else if (verb == "slice.stopListening") {
        result = m_sliceAccessController->stopListening(m_requester, ref);
    } else if (verb == "slice.takeControl") {
        result = m_sliceAccessController->takeControl(m_requester, ref, revision);
    } else {
        result = m_sliceAccessController->release(m_requester, ref, revision);
    }
    QList<MirrorUpdate> values;
    if (result.accepted && (verb == "slice.listen" || verb == "slice.takeControl")) {
        values.append(MirrorUpdate{0, QByteArrayLiteral("controlRevision"), MirrorWireKind::Int64,
                                   QVariant(static_cast<qlonglong>(result.controlRevision))});
    }
    emit commandResultReady(SessionMessages::commandResult(
        verb, invoke.commandId, result.accepted, result.reason,
        result.accepted ? result.affected : QList<QByteArray>{}, values));
}

// Slice control plan Task 6 (sliceAccessVersion 1): a listener's own level
// and mute for one slice. The level is 0..1 and is applied in the Core's
// mixer to this device's audio only (SliceAccessController::setListenLevel).
void SessionCommandDispatcher::handleSliceListenLevel(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const auto refuseUnread = [this, &invoke, &verb] {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
    };
    if (!hasExactlyArguments(invoke.arguments, {"sliceId", "incarnation", "level", "muted"})) {
        refuseUnread();
        return;
    }
    qint64 sliceId = -1;
    qint64 incarnation = -1;
    double level = -1.0;
    bool muted = false;
    bool haveLevel = false;
    bool haveMuted = false;
    for (const MirrorUpdate& argument : invoke.arguments) {
        if (argument.name == "sliceId" || argument.name == "incarnation") {
            if (argument.kind != MirrorWireKind::Int64
                || argument.value.typeId() != QMetaType::LongLong) {
                refuseUnread();
                return;
            }
            (argument.name == "sliceId" ? sliceId : incarnation) = argument.value.toLongLong();
        } else if (argument.name == "level") {
            if (argument.kind != MirrorWireKind::Float64
                || argument.value.typeId() != QMetaType::Double) {
                refuseUnread();
                return;
            }
            level = argument.value.toDouble();
            haveLevel = true;
        } else if (argument.name == "muted") {
            if (argument.kind != MirrorWireKind::Bool
                || argument.value.typeId() != QMetaType::Bool) {
                refuseUnread();
                return;
            }
            muted = argument.value.toBool();
            haveMuted = true;
        }
    }
    if (!haveLevel || !haveMuted || sliceId < 0 || sliceId > 63 || incarnation < 0
        || !std::isfinite(level) || level < 0.0 || level > 1.0) {
        refuseUnread();
        return;
    }
    if (m_sliceAccessController.isNull() || m_requester.isEmpty()) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("This Core cannot share slices between devices."), {});
        return;
    }
    SliceOwnership::SliceRef ref;
    ref.sliceId = static_cast<int>(sliceId);
    ref.incarnation = static_cast<quint64>(incarnation);
    const SliceAccessController::Result result =
        m_sliceAccessController->setListenLevel(m_requester, ref, level, muted);
    emit commandResultReady(SessionMessages::commandResult(
        verb, invoke.commandId, result.accepted, result.reason,
        result.accepted ? result.affected : QList<QByteArray>{}, {}));
}

void SessionCommandDispatcher::handleConfirmAnswer(const SessionMessage& invoke)
{
    const bool proceed = invoke.commandVerb == "confirm.proceed";
    int id = 0;
    int choice = -1;
    const bool shape = proceed ? hasExactlyArguments(invoke.arguments, {"id", "choice"})
                               : hasExactlyArguments(invoke.arguments, {"id"});
    if (!shape || findIntArgument(invoke.arguments, "id", &id) != ArgumentStatus::Ok
        || (proceed && findIntArgument(invoke.arguments, "choice", &choice) != ArgumentStatus::Ok)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (!m_confirmAnswer) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("That question is no longer open. Make the change again."), {});
        return;
    }
    emit commandResultReady(m_confirmAnswer(invoke, id, choice));
}

// R-R3-48: the one TCI switch and port, kept by the Core.
// iPhone app Task 13 (R-IOS-08, deviceAdminVersion 1). The facade answers in
// plain words; the connection a revoke or a token retirement ends is
// StationServer's to end, after this result has gone out.
void SessionCommandDispatcher::handleDeviceAdmin(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    if (m_deviceAdmin.isNull()) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("This Core cannot manage its paired devices."), {});
        return;
    }
    DeviceAdminResult result;
    if (verb == "devices.revoke" || verb == "station.rename") {
        const QByteArray name = verb == "devices.revoke" ? QByteArrayLiteral("id")
                                                          : QByteArrayLiteral("label");
        QVariant value;
        if (!hasExactlyArguments(invoke.arguments, {name})
            || !hasWireKind(invoke.arguments, name, MirrorWireKind::Utf8)
            || !findArgument(invoke.arguments, name, &value)
            || value.typeId() != QMetaType::QString) {
            if (verb == "devices.revoke") {
                emitResult(verb, invoke.commandId, false,
                           QStringLiteral("The request to remove a device was not understood."),
                           {});
            } else {
                emitResult(verb, invoke.commandId, false,
                           QStringLiteral("The request to rename the Core was not understood."),
                           {});
            }
            return;
        }
        result = verb == "devices.revoke" ? m_deviceAdmin->revoke(value.toString())
                                          : m_deviceAdmin->rename(value.toString());
    } else {
        if (!invoke.arguments.isEmpty()) {
            if (verb == "station.retireToken") {
                emitResult(verb, invoke.commandId, false,
                           QStringLiteral("The request to stop accepting the pairing token "
                                          "was not understood."),
                           {});
            } else {
                emitResult(verb, invoke.commandId, false,
                           QStringLiteral("The request to confirm the key backup was not "
                                          "understood."),
                           {});
            }
            return;
        }
        result = verb == "station.retireToken" ? m_deviceAdmin->retireToken()
                                               : m_deviceAdmin->acknowledgeKeyBackup();
    }
    emitResult(verb, invoke.commandId, result.accepted, result.reason,
               result.accepted ? QList<QByteArray>{"devices"} : QList<QByteArray>{});
}

// iPhone app Task 14 (R-IOS-08, pairingVersion 1). pairing.open answers
// with the window's code in `code` ("" while no code is shown);
// StationServer blanks it for any connection not signed in with a paired
// device's key before the result leaves the Core.
void SessionCommandDispatcher::handlePairingWindow(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const bool open = verb == "pairing.open";
    if (m_deviceAdmin.isNull()) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("This Core cannot pair new devices."), {});
        return;
    }
    if (!invoke.arguments.isEmpty()) {
        emitResult(verb, invoke.commandId, false,
                   open ? QStringLiteral("The request to open pairing was not understood.")
                        : QStringLiteral("The request to close pairing was not understood."),
                   {});
        return;
    }
    const DeviceAdminResult result =
        open ? m_deviceAdmin->openPairing() : m_deviceAdmin->closePairing();
    if (!result.accepted || !open) {
        emitResult(verb, invoke.commandId, result.accepted, result.reason,
                   result.accepted ? QList<QByteArray>{"devices"} : QList<QByteArray>{});
        return;
    }
    emit commandResultReady(SessionMessages::commandResult(
        verb, invoke.commandId, true, QString(), {"devices"},
        {MirrorUpdate{0, QByteArrayLiteral("code"), MirrorWireKind::Utf8,
                      QVariant(m_deviceAdmin->pairingCode())}}));
}

// CAT setup from a connected desktop (stationCatVersion 1): the Core's CAT
// through StationCatController, as the local CAT pages change it through
// CatService. No on-air refusal: the local pages apply while transmitting,
// and CatService releases a reconfigured session's transmit itself.
void SessionCommandDispatcher::handleStationCat(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    StationCatController* cat = m_radioModel->stationCatController();
    if (cat == nullptr) {
        emitResult(verb, invoke.commandId, false, QStringLiteral("This Core does not run CAT."),
                   {});
        return;
    }
    const auto notUnderstood = [this, &invoke]() {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to set up the Core's CAT was not understood."),
                   {});
    };
    const auto readText = [&invoke](const char* name, QString* out) {
        QVariant value;
        if (!hasWireKind(invoke.arguments, name, MirrorWireKind::Utf8)
            || !findArgument(invoke.arguments, name, &value)
            || value.typeId() != QMetaType::QString) {
            return false;
        }
        *out = value.toString();
        return true;
    };
    const auto readInt = [&invoke](const char* name, int* out) {
        return hasWireKind(invoke.arguments, name, MirrorWireKind::Int64)
            && findIntArgument(invoke.arguments, name, out) == ArgumentStatus::Ok;
    };
    QString reason;
    bool accepted = false;
    if (verb == "setStationCatChannel") {
        int channel = 0;
        QString config;
        if (!hasExactlyArguments(invoke.arguments, { "channel", "config" })
            || !readInt("channel", &channel) || !readText("config", &config)
            || channel < 1 || channel > StationCatModel::kChannels) {
            notUnderstood();
            return;
        }
        accepted = cat->setChannel(channel, config, &reason);
    } else if (verb == "setStationCatGlobal") {
        QString config;
        if (!hasExactlyArguments(invoke.arguments, { "config" }) || !readText("config", &config)) {
            notUnderstood();
            return;
        }
        accepted = cat->setGlobal(config, &reason);
    } else if (verb == "testStationCatCommand") {
        QVariant requestId;
        int channel = 0;
        QString command;
        if (!hasExactlyArguments(invoke.arguments, { "requestId", "channel", "command" })
            || !hasWireKind(invoke.arguments, "requestId", MirrorWireKind::Int64)
            || !findArgument(invoke.arguments, "requestId", &requestId)
            || !readInt("channel", &channel) || !readText("command", &command)
            || channel < 1 || channel > StationCatModel::kChannels) {
            notUnderstood();
            return;
        }
        // The reply goes back in the result, to the window that sent it.
        QString reply;
        accepted = cat->testCommand(requestId.toLongLong(), channel, command, &reply, &reason);
        if (accepted) {
            emit commandResultReady(SessionMessages::commandResult(
                verb, invoke.commandId, true, QString(), {},
                {MirrorUpdate{0, QByteArrayLiteral("reply"), MirrorWireKind::Utf8,
                              QVariant(reply)}}));
            return;
        }
    } else {
        if (!invoke.arguments.isEmpty()) {
            notUnderstood();
            return;
        }
        cat->refreshDevices();
        accepted = true;
    }
    emitResult(verb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

void SessionCommandDispatcher::handleSetStationTci(const SessionMessage& invoke)
{
    QVariant enabled;
    int port = 0;
    if (!hasExactlyArguments(invoke.arguments, { "enabled", "port" })
        || !findArgument(invoke.arguments, "enabled", &enabled)
        || enabled.typeId() != QMetaType::Bool
        || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to turn the Core's TCI server on or off was "
                                  "not understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setStationTciForStation(enabled.toBool(), port, &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not change its TCI server.")
                                    : reason, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// A paired window can report a click only for a slice it controls and a
// spot the Core still has. The request neither retunes nor accepts TCI text.
void SessionCommandDispatcher::handleStationSpotClick(const SessionMessage& invoke)
{
    int sliceId = -1;
    int index = -1;
    QString call;
    double hz = 0.0;
    const auto& args = invoke.arguments;
    if (!hasExactlyArguments(args, {"sliceId", "spotIndex", "call", "hz"})
        || !hasWireKind(args, "sliceId", MirrorWireKind::Int64)
        || findIntArgument(args, "sliceId", &sliceId) != ArgumentStatus::Ok
        || !hasWireKind(args, "spotIndex", MirrorWireKind::Int64)
        || findIntArgument(args, "spotIndex", &index) != ArgumentStatus::Ok
        || !findUtf8Argument(args, "call", &call)
        || !hasWireKind(args, "hz", MirrorWireKind::Float64)
        || !findFiniteDoubleArgument(args, "hz", &hz)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    const bool accepted = !m_requester.isEmpty() && m_radioModel->sliceById(sliceId)
        && SliceAccessPolicy::mayChange(*m_radioModel->sliceOwnership(), m_requester, sliceId)
        && m_radioModel->spotModel()->reportClick(sliceId, index, call, hz);
    emitResult(invoke.commandVerb, invoke.commandId, accepted,
               accepted ? QString() : QStringLiteral("The spot or receiver is no longer available."), {});
}

// Parity Task 23 (R-R3-48, R-R3-42, stationTciVersion 2): the station TCI
// server's four options and closing one of its apps. Each is refused while
// the Core's radio is on the air (the parity plan's rule); nothing changes
// then.
void SessionCommandDispatcher::handleStationTciServer(const SessionMessage& invoke)
{
    const bool options = invoke.commandVerb == "setStationTciOptions";
    QVariant expert;
    QVariant sunSdr;
    QVariant cwlu;
    QVariant initial;
    QVariant id;
    const bool readable = options
        ? (hasExactlyArguments(invoke.arguments, {"emulateExpertSdr3", "emulateSunSdr2Pro",
                                                  "cwluBecomesCw", "sendInitialState"})
           && findArgument(invoke.arguments, "emulateExpertSdr3", &expert)
           && expert.typeId() == QMetaType::Bool
           && findArgument(invoke.arguments, "emulateSunSdr2Pro", &sunSdr)
           && sunSdr.typeId() == QMetaType::Bool
           && findArgument(invoke.arguments, "cwluBecomesCw", &cwlu)
           && cwlu.typeId() == QMetaType::Bool
           && findArgument(invoke.arguments, "sendInitialState", &initial)
           && initial.typeId() == QMetaType::Bool)
        : (hasExactlyArguments(invoke.arguments, {"id"})
           && findArgument(invoke.arguments, "id", &id) && id.typeId() == QMetaType::QString);
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   options ? QStringLiteral("The request to change the Core's TCI server "
                                            "settings was not understood.")
                           : QStringLiteral("The request to disconnect an app from the "
                                            "Core's TCI server was not understood."),
                   {});
        return;
    }
    QString reason;
    if (m_radioModel->stationOnAirRefusal(&reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
        return;
    }
    const bool accepted = options
        ? m_radioModel->setStationTciOptionsForStation(expert.toBool(), sunSdr.toBool(),
                                                       cwlu.toBool(), initial.toBool(), &reason)
        : m_radioModel->disconnectStationTciClientForStation(id.toString(), &reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

// JJ's ruling of 2026-09-28 (stationTciSettingsVersion 1): the rest of the
// Core's TCI server settings, one or more at once, each of its own kind
// (a whole number or on/off) and held to its range by the controller.
// Refused while the Core's radio is on the air; nothing changes then.
void SessionCommandDispatcher::handleSetStationTciSettings(const SessionMessage& invoke)
{
    QVariantMap changes;
    bool readable = !invoke.arguments.isEmpty();
    for (const MirrorUpdate& argument : invoke.arguments) {
        const StationTciModel::Setting* setting = StationTciModel::setting(argument.name);
        const bool boolKind = setting != nullptr
            && setting->kind == StationTciModel::Setting::Kind::Bool;
        if (setting == nullptr || changes.contains(QString::fromUtf8(argument.name))
            || (boolKind ? argument.value.typeId() != QMetaType::Bool
                         : argument.kind != MirrorWireKind::Int64)) {
            readable = false;
            break;
        }
        changes.insert(QString::fromUtf8(argument.name),
                       boolKind ? QVariant(argument.value.toBool())
                                : QVariant(int(std::clamp<qlonglong>(
                                      argument.value.toLongLong(),
                                      std::numeric_limits<int>::min(),
                                      std::numeric_limits<int>::max()))));
    }
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to change the Core's TCI server settings was "
                                  "not understood."), {});
        return;
    }
    QString reason;
    if (m_radioModel->stationOnAirRefusal(&reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
        return;
    }
    const bool accepted = m_radioModel->setStationTciSettingsForStation(changes, &reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

// R-R3-47 / R-R3-22 (accessoryDataVersion 1): the transmit interlock policy.
// The Core applies it and mirrors it back on `accessoryData`; its
// enforcement stays on the Core and a change keys nothing.
void SessionCommandDispatcher::handleSetTxInterlockPolicy(const SessionMessage& invoke)
{
    int mode = -1;
    int graceMs = -1;
    QVariant gate;
    double gateMax = 0.0;
    if (!hasExactlyArguments(invoke.arguments,
                             { "mode", "graceMs", "swrGateEnabled", "swrGateMax" })
        || !hasWireKind(invoke.arguments, "mode", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "mode", &mode) != ArgumentStatus::Ok
        || !hasWireKind(invoke.arguments, "graceMs", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "graceMs", &graceMs) != ArgumentStatus::Ok
        || !findArgument(invoke.arguments, "swrGateEnabled", &gate)
        || gate.typeId() != QMetaType::Bool
        || !hasWireKind(invoke.arguments, "swrGateMax", MirrorWireKind::Float64)
        || !findFiniteDoubleArgument(invoke.arguments, "swrGateMax", &gateMax)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to change the transmit interlock was not "
                                  "understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setTxInterlockPolicyForStation(mode, graceMs, gate.toBool(), gateMax,
                                                      &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not change the transmit "
                                                     "interlock.")
                                    : reason, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// R-R3-47 / R-R3-22: the Power Genius output limit that raises the alert.
void SessionCommandDispatcher::handleSetPgxlPowerCap(const SessionMessage& invoke)
{
    QVariant enabled;
    int watts = 0;
    if (!hasExactlyArguments(invoke.arguments, { "enabled", "watts" })
        || !findArgument(invoke.arguments, "enabled", &enabled)
        || enabled.typeId() != QMetaType::Bool
        || !hasWireKind(invoke.arguments, "watts", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "watts", &watts) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to change the Power Genius output limit was "
                                  "not understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setPgxlPowerCapForStation(enabled.toBool(), watts, &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not change the Power Genius "
                                                     "output limit.")
                                    : reason, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// R-R3-47 / R-R3-22: one device's fault history, cleared on the Core.
void SessionCommandDispatcher::handleClearAccessoryFaults(const SessionMessage& invoke)
{
    QString device;
    if (!hasExactlyArguments(invoke.arguments, { "device" })
        || !findUtf8Argument(invoke.arguments, "device", &device)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to clear the fault history was not understood."),
                   {});
        return;
    }
    QString reason;
    if (!m_radioModel->clearAccessoryFaultsForStation(device, &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not clear the fault history.")
                                    : reason, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// ── The rotor (rotor control plan Task 4b, remoteRotorControlVersion 1) ──
//
// Each verb goes to the Core's StationRotorController, which answers with
// the contract's refusal word for word, or takes it. A refusal changes
// nothing. The server admits these verbs as it admits the accessory
// settings verbs (minor 11 and the capability), Stop included.

void SessionCommandDispatcher::handleSetRotorTarget(const SessionMessage& invoke)
{
    double azimuth = 0.0;
    double elevation = 0.0;
    if (!hasExactlyArguments(invoke.arguments, { "azimuthDeg", "elevationDeg" })
        || !findRotorDoubleArgument(invoke.arguments, "azimuthDeg", &azimuth)
        || !findRotorDoubleArgument(invoke.arguments, "elevationDeg", &elevation)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnreadableReason(), {});
        return;
    }
    StationRotorController* rotor = m_radioModel->stationRotorController();
    if (rotor == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnavailableReason(), {});
        return;
    }
    QString reason;
    const bool accepted = rotor->setRotorTarget(azimuth, elevation, &reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

void SessionCommandDispatcher::handleTurnRotorToCall(const SessionMessage& invoke)
{
    QString call;
    bool longPath = false;
    if (!hasExactlyArguments(invoke.arguments, { "call", "longPath" })
        || !findUtf8Argument(invoke.arguments, "call", &call)
        || !findBoolArgument(invoke.arguments, "longPath", &longPath)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnreadableReason(), {});
        return;
    }
    StationRotorController* rotor = m_radioModel->stationRotorController();
    if (rotor == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnavailableReason(), {});
        return;
    }
    QString reason;
    const bool accepted = rotor->turnRotorToCall(call, longPath, &reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

void SessionCommandDispatcher::handleStopRotor(const SessionMessage& invoke)
{
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnreadableReason(), {});
        return;
    }
    StationRotorController* rotor = m_radioModel->stationRotorController();
    if (rotor == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnavailableReason(), {});
        return;
    }
    QString reason;
    const bool accepted = rotor->stopRotor(&reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

void SessionCommandDispatcher::handleNudgeRotor(const SessionMessage& invoke)
{
    int direction = -1;
    bool active = false;
    if (!hasExactlyArguments(invoke.arguments, { "direction", "active" })
        || !findRotorEnumArgument(invoke.arguments, "direction", &direction)
        || direction < static_cast<int>(RotorDirection::Ccw)
        || direction > static_cast<int>(RotorDirection::Up)
        || !findBoolArgument(invoke.arguments, "active", &active)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnreadableReason(), {});
        return;
    }
    StationRotorController* rotor = m_radioModel->stationRotorController();
    if (rotor == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnavailableReason(), {});
        return;
    }
    // The hold is this window session's: its end lets go
    // (endSessionOwner).
    QString reason;
    const bool accepted = rotor->nudgeRotor(static_cast<RotorDirection>(direction), active,
                                            StationServer::sessionIdOfOwner(m_sessionOwner),
                                            &reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

void SessionCommandDispatcher::handleConfigureRotor(const SessionMessage& invoke)
{
    int driver = -1;
    QString serialPort;
    int baud = 0;
    QString host;
    int port = 0;
    int hamlibModel = 0;
    int axes = -1;
    int endStop = -1;
    int rangeDeg = 0;
    double offsetDeg = 0.0;
    const std::array<ArgumentStatus, 7> integers = {
        findRotorSetupInt(invoke.arguments, "driver", MirrorWireKind::Enum, &driver),
        findRotorSetupInt(invoke.arguments, "baud", MirrorWireKind::Int64, &baud),
        findRotorSetupInt(invoke.arguments, "port", MirrorWireKind::Int64, &port),
        findRotorSetupInt(invoke.arguments, "hamlibModel", MirrorWireKind::Int64, &hamlibModel),
        findRotorSetupInt(invoke.arguments, "axes", MirrorWireKind::Enum, &axes),
        findRotorSetupInt(invoke.arguments, "endStop", MirrorWireKind::Enum, &endStop),
        findRotorSetupInt(invoke.arguments, "rangeDeg", MirrorWireKind::Int64, &rangeDeg),
    };
    const auto anyIs = [&integers](ArgumentStatus status) {
        return std::find(integers.begin(), integers.end(), status) != integers.end();
    };
    if (!hasExactlyArguments(invoke.arguments,
                             { "driver", "serialPort", "baud", "host", "port", "hamlibModel",
                               "axes", "endStop", "rangeDeg", "offsetDeg" })
        || anyIs(ArgumentStatus::Missing)
        || !findUtf8Argument(invoke.arguments, "serialPort", &serialPort)
        || !findUtf8Argument(invoke.arguments, "host", &host)
        || !findRotorDoubleArgument(invoke.arguments, "offsetDeg", &offsetDeg)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnreadableReason(), {});
        return;
    }
    // The wire's values against the contract's tables before anything
    // reaches the controller (contract, "Refusals"): an integer that does
    // not fit an int here, the rest in the one check RadioModel shares.
    const std::optional<RotorConfig> config =
        anyIs(ArgumentStatus::NotRepresentable)
            ? std::nullopt
            : StationRotorController::configFromSetup(driver, serialPort, baud, host, port,
                                                      hamlibModel, axes, endStop, rangeDeg,
                                                      offsetDeg);
    if (!config) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorSetupInvalidReason(), {});
        return;
    }
    StationRotorController* rotor = m_radioModel->stationRotorController();
    if (rotor == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnavailableReason(), {});
        return;
    }
    QString reason;
    const bool accepted = rotor->configureRotor(*config, &reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

void SessionCommandDispatcher::handleDisconnectRotor(const SessionMessage& invoke)
{
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnreadableReason(), {});
        return;
    }
    StationRotorController* rotor = m_radioModel->stationRotorController();
    if (rotor == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnavailableReason(), {});
        return;
    }
    QString reason;
    const bool accepted = rotor->disconnectRotor(&reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

// Final review I3: a window's rotor setup view is open. The Core reads its
// serial ports and looks for rotctld now, off the main thread, and keeps
// doing so for RotorModel::kRemoteSetupLeaseMs; the answer arrives on the
// `rotor` object's serialPorts and rotctldAvailable.
void SessionCommandDispatcher::handleRefreshRotorPorts(const SessionMessage& invoke)
{
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnreadableReason(), {});
        return;
    }
    if (m_radioModel->stationRotorController() == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnavailableReason(), {});
        return;
    }
    m_radioModel->rotorModel()->remoteSetupViewAsked();
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

void SessionCommandDispatcher::handleSetRotorPresets(const SessionMessage& invoke)
{
    QString presets;
    if (!hasExactlyArguments(invoke.arguments, { "presets" })
        || !findUtf8Argument(invoke.arguments, "presets", &presets)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnreadableReason(), {});
        return;
    }
    StationRotorController* rotor = m_radioModel->stationRotorController();
    if (rotor == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false, rotorUnavailableReason(), {});
        return;
    }
    QString reason;
    const bool accepted = rotor->setRotorPresets(presets, &reason);
    emitResult(invoke.commandVerb, invoke.commandId, accepted, accepted ? QString() : reason, {});
}

// R-R3-47 / R-R3-22 (remotePgxlControlVersion 3, remoteTgxlControlVersion
// 1): the amp's and the tuner's own settings. The Core sends each to the
// device as the local Advanced page's own command (StationDeviceSettings);
// accepted means it left for the device, and the device's answer comes
// back on `accessorySettings`. None keys a transmitter or operates the amp.
void SessionCommandDispatcher::handleAccessoryDeviceSettings(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const bool pgxl = verb.contains("Pgxl");
    const QString device = pgxl ? QStringLiteral("Power Genius") : QStringLiteral("Tuner Genius");
    const auto notUnderstood = [&](const QString& what) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to %1 was not understood.").arg(what), {});
    };
    QString reason;
    bool sent = false;
    if (verb == "setPgxlName" || verb == "setTgxlName") {
        QString name;
        if (!hasExactlyArguments(invoke.arguments, { "name" })
            || !findUtf8Argument(invoke.arguments, "name", &name)) {
            notUnderstood(QStringLiteral("rename the %1").arg(device));
            return;
        }
        sent = pgxl ? m_radioModel->setPgxlNameForStation(name, &reason)
                    : m_radioModel->setTgxlNameForStation(name, &reason);
    } else if (verb == "setPgxlHardware") {
        // Exactly one of biasMode (utf8), fanMode (utf8), ledIntensity (i64).
        const MirrorUpdate* only = invoke.arguments.size() == 1 ? &invoke.arguments.first()
                                                                : nullptr;
        QVariant value;
        bool shape = false;
        if (only && (only->name == "biasMode" || only->name == "fanMode")) {
            QString text;
            shape = findUtf8Argument(invoke.arguments, only->name, &text);
            value = text;
        } else if (only && only->name == "ledIntensity") {
            int led = 0;
            shape = hasWireKind(invoke.arguments, "ledIntensity", MirrorWireKind::Int64)
                && findIntArgument(invoke.arguments, "ledIntensity", &led) == ArgumentStatus::Ok;
            value = led;
        }
        if (!shape) {
            notUnderstood(QStringLiteral("change the Power Genius hardware"));
            return;
        }
        sent = m_radioModel->setPgxlHardwareForStation(QString::fromUtf8(only->name), value,
                                                       &reason);
    } else if (verb == "setPgxlNetwork" || verb == "setTgxlNetwork") {
        QVariant dhcp;
        QString address;
        QString netmask;
        QString gateway;
        if (!hasExactlyArguments(invoke.arguments, { "dhcp", "address", "netmask", "gateway" })
            || !findArgument(invoke.arguments, "dhcp", &dhcp)
            || dhcp.typeId() != QMetaType::Bool
            || !findUtf8Argument(invoke.arguments, "address", &address)
            || !findUtf8Argument(invoke.arguments, "netmask", &netmask)
            || !findUtf8Argument(invoke.arguments, "gateway", &gateway)) {
            notUnderstood(QStringLiteral("change the %1 network settings").arg(device));
            return;
        }
        sent = pgxl ? m_radioModel->setPgxlNetworkForStation(dhcp.toBool(), address, netmask,
                                                             gateway, &reason)
                    : m_radioModel->setTgxlNetworkForStation(dhcp.toBool(), address, netmask,
                                                             gateway, &reason);
    } else if (verb == "savePgxlSettings" || verb == "saveTgxlSettings") {
        if (!hasExactlyArguments(invoke.arguments, {})) {
            notUnderstood(QStringLiteral("save and restart the %1").arg(device));
            return;
        }
        sent = pgxl ? m_radioModel->savePgxlSettingsForStation(&reason)
                    : m_radioModel->saveTgxlSettingsForStation(&reason);
    } else {
        if (!hasExactlyArguments(invoke.arguments, {})) {
            notUnderstood(QStringLiteral("read the %1 settings").arg(device));
            return;
        }
        sent = pgxl ? m_radioModel->readPgxlSettingsForStation(&reason)
                    : m_radioModel->readTgxlSettingsForStation(&reason);
    }
    if (!sent) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty()
                       ? QStringLiteral("The Core did not send the request to the %1.").arg(device)
                       : reason,
                   {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 / R-R3-47 (remoteTgxlControlVersion 2): the Tuner Genius's
// antenna (port 1 to 3), operate and bypass, applied through the Core's own
// TunerModel. Accepted means the command left for the tuner; the tuner's
// report comes back on the `tuner` object. Refused while the radio is on
// the air, with no tuner admitted, and (antenna) with no antenna switch or
// a port outside 1 to 3; nothing is sent then.
void SessionCommandDispatcher::handleTgxlControl(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QString reason;
    bool sent = false;
    if (verb == "setTgxlAntenna") {
        int port = 0;
        if (!hasExactlyArguments(invoke.arguments, { "port" })
            || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
            || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok) {
            emitResult(verb, invoke.commandId, false,
                       QStringLiteral("The request to switch the Tuner Genius antenna was not "
                                      "understood."), {});
            return;
        }
        sent = m_radioModel->setTgxlAntennaForStation(port, &reason);
    } else {
        const bool operate = verb == "setTgxlOperate";
        QVariant on;
        if (!hasExactlyArguments(invoke.arguments, { "on" })
            || !findArgument(invoke.arguments, "on", &on) || on.typeId() != QMetaType::Bool) {
            emitResult(verb, invoke.commandId, false,
                       operate ? QStringLiteral("The request to put the Tuner Genius in operate "
                                                "or standby was not understood.")
                               : QStringLiteral("The request to bypass the Tuner Genius was not "
                                                "understood."), {});
            return;
        }
        sent = operate ? m_radioModel->setTgxlOperateForStation(on.toBool(), &reason)
                       : m_radioModel->setTgxlBypassForStation(on.toBool(), &reason);
    }
    if (!sent) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not switch the Tuner Genius.")
                                    : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 8, remoteTgxlControlVersion 4): a relay nudge
// (`relay` 0 C1, 1 L, 2 C2; `direction` -1 or 1), through the Core's own
// TunerModel. Refused as the switches are; nothing is sent then.
void SessionCommandDispatcher::handleMoveTgxlRelay(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    int relay = 0;
    int direction = 0;
    if (!hasExactlyArguments(invoke.arguments, { "relay", "direction" })
        || !hasWireKind(invoke.arguments, "relay", MirrorWireKind::Int64)
        || !hasWireKind(invoke.arguments, "direction", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "relay", &relay) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "direction", &direction) != ArgumentStatus::Ok) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to move a Tuner Genius relay was not understood."),
                   {});
        return;
    }
    QString reason;
    if (!m_radioModel->moveTgxlRelayForStation(relay, direction, &reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not switch the Tuner Genius.")
                                    : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 8): the Core listens for Tuner Genius announcements
// and answers once its window ends, with `values` devicesJson (utf8, a JSON
// array of {"address","port","model","serial","nickname"}). An answer due
// to an earlier session is dropped.
void SessionCommandDispatcher::handleScanTgxlLan(const SessionMessage& invoke)
{
    const QByteArray verb = invoke.commandVerb;
    const quint32 commandId = invoke.commandId;
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(verb, commandId, false,
                   QStringLiteral("The request to scan for a Tuner Genius was not understood."),
                   {});
        return;
    }
    QString reason;
    const QPointer<SessionCommandDispatcher> self(this);
    const quint64 generation = m_sessionGeneration;
    // Checkpoint join (R-IOS-02): the answer comes on a later turn, so it
    // is named for the session that asked (emitResultAs), not whichever
    // session is being dispatched then.
    const QString owner = m_sessionOwner;
    const bool started = m_radioModel->scanTgxlLanForStation(
        [self, generation, owner, verb, commandId](const QString& devicesJson) {
            if (!self || self->m_sessionGeneration != generation) { return; }
            self->emitResultAs(owner, SessionMessages::commandResult(
                verb, commandId, true, QString(), {},
                {{0, "devicesJson", MirrorWireKind::Utf8, devicesJson}}));
        },
        &reason);
    if (!started) {
        emitResult(verb, commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not scan for a Tuner Genius.")
                                    : reason, {});
    }
}

// R-R3-49 (parity Task 8): the Peripherals row's Host and Port, saved on
// the Core for its radio without dialling (configureTgxl's address rules).
void SessionCommandDispatcher::handleSetTgxlAddress(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QString host;
    int port = 0;
    if (!hasExactlyArguments(invoke.arguments, { "host", "port" })
        || !findUtf8Argument(invoke.arguments, "host", &host)
        || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to save the Tuner Genius address was not "
                                  "understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setTgxlAddressForStation(host, port, &reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty()
                       ? QStringLiteral("The Core did not save the Tuner Genius address.")
                       : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 9, remotePgxlControlVersion 4): the Power Genius's
// OPERATE or STANDBY, sent through the Core's own PgxlConnection as the
// local applet's line. Refused while the radio is on the air or the Core is
// not connected to the amp; nothing is sent then.
void SessionCommandDispatcher::handleSetPgxlOperate(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QVariant on;
    if (!hasExactlyArguments(invoke.arguments, { "on" })
        || !findArgument(invoke.arguments, "on", &on) || on.typeId() != QMetaType::Bool) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to put the Power Genius in operate or standby "
                                  "was not understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setPgxlOperateForStation(on.toBool(), &reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not switch the Power Genius.")
                                    : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 9): the Core listens for Power Genius announcements
// and answers once its window ends, as scanTgxlLan does.
void SessionCommandDispatcher::handleScanPgxlLan(const SessionMessage& invoke)
{
    const QByteArray verb = invoke.commandVerb;
    const quint32 commandId = invoke.commandId;
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(verb, commandId, false,
                   QStringLiteral("The request to scan for a Power Genius was not understood."),
                   {});
        return;
    }
    QString reason;
    const QPointer<SessionCommandDispatcher> self(this);
    const quint64 generation = m_sessionGeneration;
    // Checkpoint join (R-IOS-02): the answer comes on a later turn, so it
    // is named for the session that asked (emitResultAs), not whichever
    // session is being dispatched then.
    const QString owner = m_sessionOwner;
    const bool started = m_radioModel->scanPgxlLanForStation(
        [self, generation, owner, verb, commandId](const QString& devicesJson) {
            if (!self || self->m_sessionGeneration != generation) { return; }
            self->emitResultAs(owner, SessionMessages::commandResult(
                verb, commandId, true, QString(), {},
                {{0, "devicesJson", MirrorWireKind::Utf8, devicesJson}}));
        },
        &reason);
    if (!started) {
        emitResult(verb, commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not scan for a Power Genius.")
                                    : reason, {});
    }
}

// R-R3-49 (parity Task 9): the Peripherals row's Power Genius Host and
// Port, saved on the Core for its radio without dialling.
void SessionCommandDispatcher::handleSetPgxlAddress(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QString host;
    int port = 0;
    if (!hasExactlyArguments(invoke.arguments, { "host", "port" })
        || !findUtf8Argument(invoke.arguments, "host", &host)
        || !hasWireKind(invoke.arguments, "port", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "port", &port) != ArgumentStatus::Ok) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to save the Power Genius address was not "
                                  "understood."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setPgxlAddressForStation(host, port, &reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty()
                       ? QStringLiteral("The Core did not save the Power Genius address.")
                       : reason, {});
        return;
    }
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-R3-49 (parity Task 2, transmitSettingsVersion 2): the TX applet's Tune
// Power slider. The Core sets its transmit band's tune power and the tune
// drive source to the tune slider, as the local slider does; the window
// sees both on the `transmit` object. Refused while the radio is on the air
// and outside the tune power range; nothing changes then. StationServer has
// asked for transmit permission. Keys nothing.
void SessionCommandDispatcher::handleTunePowerForTxBand(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    int watts = 0;
    if (!hasExactlyArguments(invoke.arguments, { "watts" })
        || !hasWireKind(invoke.arguments, "watts", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "watts", &watts) != ArgumentStatus::Ok) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request to change the tune power was not understood."), {});
        return;
    }
    // Ruling 7.7: the transmitter's own settings are the holder's while
    // transmit is held (as txProfile.select), on the air or not.
    if (refusedForTheHolder(verb, invoke.commandId)) {
        return;
    }
    QString reason;
    if (!m_radioModel->setTunePowerForTxBandForStation(watts, &reason, m_transmitSettingsOnAir)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not change the tune power.")
                                    : reason, {});
        return;
    }
    // Two-tone plan fix wave: the per-band tune power reaches the file
    // through the Core's coalesced save (TransmitModel::save from
    // saveSliceState), which nothing else asks for here.
    m_radioModel->requestSettingsSave();
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// Power limits (powerLimitsVersion 1): one band's RF Power or Tune limit.
// The Core saves it and holds its drive to it, by the same rules as the
// tune power above. Raising a limit, or taking it away, lets the drive go
// higher, so StationServer has asked for transmit permission. Keys nothing.
void SessionCommandDispatcher::handleSetPowerLimit(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QString slider;
    QString bandName;
    int watts = 0;
    const bool readable = hasExactlyArguments(invoke.arguments, { "slider", "band", "watts" })
        && findUtf8Argument(invoke.arguments, "slider", &slider)
        && findUtf8Argument(invoke.arguments, "band", &bandName)
        && hasWireKind(invoke.arguments, "watts", MirrorWireKind::Int64)
        && findIntArgument(invoke.arguments, "watts", &watts) == ArgumentStatus::Ok;
    // Not auto*: MSVC's array iterators are not pointers.
    const auto band = std::find_if(
        kPerBandStateBands.cbegin(), kPerBandStateBands.cend(),
        [&bandName](Band value) { return bandKeyName(value) == bandName; });
    const bool tune = slider == QLatin1String("tune");
    if (!readable || band == kPerBandStateBands.cend()
        || (!tune && slider != QLatin1String("rfPower"))) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (refusedForTheHolder(verb, invoke.commandId)) {
        return;
    }
    const QString reason = m_radioModel->setPowerLimitForStation(
        tune, *band, watts, m_transmitSettingsOnAir);
    if (reason.isEmpty()) {
        m_radioModel->requestSettingsSave();
    }
    emitResult(verb, invoke.commandId, reason.isEmpty(), reason, {});
}

// The AMP button (outputPinsVersion 1): the output pins ticked for an
// amplifier may switch, or not. Refused while the radio is on the air and
// with no pin ticked; StationServer has asked for transmit permission. It
// changes no drive and keys nothing.
void SessionCommandDispatcher::handleSetOutputAmp(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QVariant on;
    if (!hasExactlyArguments(invoke.arguments, { "on" })
        || !findArgument(invoke.arguments, "on", &on) || on.typeId() != QMetaType::Bool) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (refusedForTheHolder(verb, invoke.commandId)) {
        return;
    }
    const QString reason = m_radioModel->requestOutputAmp(on.toBool());
    emitResult(verb, invoke.commandId, reason.isEmpty(), reason, {});
}

// R-R3-49 (parity Task 3, transmitSettingsVersion 3): the TX profile
// combos and Setup > Audio > TX Profile, through the Core's own
// MicProfileManager as the local controls use it. The Core's active profile
// and list come back on `transmit`. Refused while the radio is on the air
// unless the peer may change the transmit settings (version 13); nothing
// changes then. Keys nothing.
void SessionCommandDispatcher::handleTxProfile(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const bool importing = verb == "txProfile.import";
    QString name;
    QString keysJson;
    const bool shape = importing
        ? hasExactlyArguments(invoke.arguments, { "name", "keysJson" })
            && findUtf8Argument(invoke.arguments, "name", &name)
            && findUtf8Argument(invoke.arguments, "keysJson", &keysJson)
        : hasExactlyArguments(invoke.arguments, { "name" })
            && findUtf8Argument(invoke.arguments, "name", &name);
    if (!shape) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request for the transmit profile was not understood."), {});
        return;
    }
    // iPhone app plan Task 77 (ruling 7.7): selecting, saving, deleting or
    // importing a transmit profile is the holder's while transmit is held.
    if (refusedForTheHolder(verb, invoke.commandId)) {
        return;
    }
    QString reason;
    bool done = false;
    if (verb == "txProfile.select") {
        done = m_radioModel->selectTxProfileForStation(name, &reason, m_transmitSettingsOnAir);
    } else if (verb == "txProfile.save") {
        done = m_radioModel->saveTxProfileForStation(name, &reason, m_transmitSettingsOnAir);
    } else if (importing) {
        QHash<QString, QString> parsed;
        if (!TxProfileFile::parseKeys(keysJson, &parsed, &reason)) {
            emitResult(verb, invoke.commandId, false,
                       reason.isEmpty()
                           ? QStringLiteral("The transmit profile was not understood.")
                           : reason, {});
            return;
        }
        QHash<QString, QVariant> values;
        for (auto it = parsed.constBegin(); it != parsed.constEnd(); ++it) {
            values.insert(it.key(), it.value());
        }
        done = m_radioModel->importTxProfileForStation(name, values, &reason,
                                                       m_transmitSettingsOnAir);
    } else {
        done = m_radioModel->deleteTxProfileForStation(name, &reason, m_transmitSettingsOnAir);
    }
    if (!done) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not change the transmit profile.")
                                    : reason, {});
        return;
    }
    // Two-tone plan fix wave: MicProfileManager and TransmitModel keep the
    // profile bank, the active profile and its values in the in-memory
    // settings only; the Core's coalesced save writes them to its file.
    m_radioModel->requestSettingsSave();
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// R-IOS-13 / R-R3-49 (txEqCurveVersion 2): the TX EQ panel's curve and its
// Reset from an app. The write is the asking connection's, under every
// rule a txEqParaEqData write from it meets, so the station server applies
// it (TxEqCurveAccess). Without one (a dispatcher on its own) there is
// nothing to apply it through.
void SessionCommandDispatcher::handleTxEqCurve(const SessionMessage& invoke)
{
    if (m_txEqCurveAccess && m_txEqCurveAccess(invoke)) {
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, false,
               QStringLiteral("This Core cannot change the TX EQ curve from here. "
                              "Updating the Core may help."),
               {});
}

// transmitSettingsVersion 15: the CFC dialog's band editor from an app. The
// write is the asking connection's, under every rule a cfcParaEqData write
// from it meets, so the station server applies it (CfcProfileAccess).
// Without one (a dispatcher on its own) there is nothing to apply it
// through.
void SessionCommandDispatcher::handleCfcProfile(const SessionMessage& invoke)
{
    if (m_cfcProfileAccess && m_cfcProfileAccess(invoke)) {
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, false,
               QStringLiteral("This Core cannot change the CFC settings from here. "
                              "Updating the Core may help."),
               {});
}

// R-R3-49 / R-IOS-18 (paProfileVersion 1): PA Gain's profiles and table,
// through the Core's own PaProfileManager as the local page uses it
// (RadioModel::paProfileActionForStation). StationServer has already
// applied the gates the desktop's own PA profile writes meet. Keys nothing.
void SessionCommandDispatcher::handlePaProfile(const SessionMessage& invoke)
{
    using Action = RadioModel::PaProfileAction;
    const QByteArray& verb = invoke.commandVerb;
    RadioModel::PaProfileRequest request;
    bool understood = false;
    int band = -1;
    int step = -1;
    const auto bandOk = [&]() {
        return hasWireKind(invoke.arguments, "band", MirrorWireKind::Int64)
            && findIntArgument(invoke.arguments, "band", &band) == ArgumentStatus::Ok;
    };
    const auto valueOk = [&]() {
        return findFiniteDoubleArgument(invoke.arguments, "value", &request.value);
    };
    if (verb == "paProfile.select" || verb == "paProfile.new" || verb == "paProfile.copy"
        || verb == "paProfile.delete") {
        request.action = verb == "paProfile.select" ? Action::Select
            : verb == "paProfile.new" ? Action::New
            : verb == "paProfile.copy" ? Action::Copy : Action::Delete;
        understood = hasExactlyArguments(invoke.arguments, { "name" })
            && findUtf8Argument(invoke.arguments, "name", &request.name);
    } else if (verb == "paProfile.reset") {
        request.action = Action::Reset;
        understood = hasExactlyArguments(invoke.arguments, {});
    } else if (verb == "paProfile.setGain" || verb == "paProfile.setMaxPower") {
        request.action = verb == "paProfile.setGain" ? Action::SetGain : Action::SetMaxPower;
        understood = hasExactlyArguments(invoke.arguments, { "band", "value" }) && bandOk()
            && valueOk();
    } else if (verb == "paProfile.setAdjust") {
        request.action = Action::SetAdjust;
        understood = hasExactlyArguments(invoke.arguments, { "band", "step", "value" })
            && bandOk() && hasWireKind(invoke.arguments, "step", MirrorWireKind::Int64)
            && findIntArgument(invoke.arguments, "step", &step) == ArgumentStatus::Ok
            && valueOk();
    } else if (verb == "paProfile.setUseMax") {
        request.action = Action::SetUseMax;
        QVariant on;
        understood = hasExactlyArguments(invoke.arguments, { "band", "on" }) && bandOk()
            && findArgument(invoke.arguments, "on", &on) && on.typeId() == QMetaType::Bool;
        request.on = on.toBool();
    }
    if (!understood) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The request for the PA profile was not understood."), {});
        return;
    }
    request.band = band;
    request.step = step;
    request.requesterHoldsTransmit = m_transmitAccess.holdsTransmit
        && m_transmitAccess.holdsTransmit(m_requester);
    QString reason;
    if (!m_radioModel->paProfileActionForStation(request, &reason)) {
        emitResult(verb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not change the PA profile.")
                                    : reason, {});
        return;
    }
    // Two-tone plan fix wave: PaProfileManager keeps the bank in the
    // in-memory settings only; the Core's coalesced save writes it.
    m_radioModel->requestSettingsSave();
    emitResult(verb, invoke.commandId, true, QString(), {});
}

// ── bandStack.* ──────────────────────────────────────────────────────────

namespace {

// Each argument is one the verb's row in verbSpecs() names, with that row's
// kind, once; every required one is there.
bool bandStackArgumentsFit(const QList<MirrorUpdate>& arguments, const QByteArray& verb)
{
    const QList<CommandVerbSpec>& specs = SessionCommandDispatcher::verbSpecs();
    const auto spec = std::find_if(specs.cbegin(), specs.cend(), [&verb](const CommandVerbSpec& row) {
        return row.verb == verb;
    });
    if (spec == specs.cend()) {
        return false;
    }
    QSet<QByteArray> seen;
    for (const MirrorUpdate& argument : arguments) {
        const auto row = std::find_if(spec->arguments.cbegin(), spec->arguments.cend(),
                                      [&argument](const CommandArgumentSpec& candidate) {
                                          return candidate.name == argument.name;
                                      });
        if (row == spec->arguments.cend() || row->kind != argument.kind
            || seen.contains(argument.name)) {
            return false;
        }
        const int expected = argument.kind == MirrorWireKind::Int64 ? QMetaType::LongLong
            : argument.kind == MirrorWireKind::Bool                 ? QMetaType::Bool
                                                                    : QMetaType::QString;
        if (argument.value.typeId() != expected) {
            return false;
        }
        seen.insert(argument.name);
    }
    return std::all_of(spec->arguments.cbegin(), spec->arguments.cend(),
                       [&seen](const CommandArgumentSpec& row) {
                           return row.optional || seen.contains(row.name);
                       });
}

// The arguments as BandStackController::parseRecall reads them. Already checked
// by bandStackArgumentsFit.
QJsonObject bandStackArgumentsAsJson(const QList<MirrorUpdate>& arguments)
{
    QJsonObject object;
    for (const MirrorUpdate& argument : arguments) {
        const QString name = QString::fromUtf8(argument.name);
        if (argument.kind == MirrorWireKind::Int64) {
            object.insert(name, argument.value.toLongLong());
        } else if (argument.kind == MirrorWireKind::Bool) {
            object.insert(name, argument.value.toBool());
        } else {
            object.insert(name, argument.value.toString());
        }
    }
    return object;
}

// Nullopt for a view that could not be real. A frequency or a span below zero
// would be saved into the document, so it does not get that far.
std::optional<BandStackView> bandStackViewFrom(const QList<MirrorUpdate>& arguments)
{
    BandStackView view;
    for (const MirrorUpdate& argument : arguments) {
        if (argument.name != "viewCenterHz" && argument.name != "viewSpanHz") {
            continue;
        }
        const qint64 hz = argument.value.toLongLong();
        if (hz < 0) {
            return std::nullopt;
        }
        (argument.name == "viewCenterHz" ? view.centerHz : view.spanHz) = hz;
    }
    return view;
}

std::optional<QStringList> bandStackIdList(const QString& text)
{
    const QJsonDocument document = QJsonDocument::fromJson(text.toUtf8());
    if (!document.isArray()) {
        return std::nullopt;
    }
    QStringList ids;
    for (const QJsonValue& id : document.array()) {
        if (!id.isString()) {
            return std::nullopt;
        }
        ids.append(id.toString());
    }
    return ids;
}

std::optional<BandStackReturnMode> bandStackReturnModeFrom(const QString& name)
{
    if (name == QLatin1String("current")) {
        return BandStackReturnMode::Current;
    }
    if (name == QLatin1String("lastUsed")) {
        return BandStackReturnMode::LastUsed;
    }
    if (name == QLatin1String("specific")) {
        return BandStackReturnMode::Specific;
    }
    return std::nullopt;
}

} // namespace

std::optional<BandStackRecallRequest> SessionCommandDispatcher::parseBandStackRecall(
    const SessionMessage& invoke)
{
    if (!bandStackArgumentsFit(invoke.arguments, invoke.commandVerb)
        || !bandStackViewFrom(invoke.arguments).has_value()) {
        return std::nullopt;
    }
    return BandStackController::parseRecall(bandStackArgumentsAsJson(invoke.arguments),
                                            QString::fromLatin1(invoke.commandVerb));
}

QString SessionCommandDispatcher::bandStackSliceRefusal(int sliceId) const
{
    if (m_requester.isEmpty() || m_radioModel.isNull()) {
        return {};
    }
    const SliceOwnership* ownership = m_radioModel->sliceOwnership();
    if (!ownership->isLive(sliceId) || SliceAccessPolicy::mayChange(*ownership, m_requester, sliceId)) {
        return {};
    }
    if (ownership->isListening(m_requester, sliceId)) {
        return QStringLiteral("You are only listening to Slice %1. Take control of it to change its band.")
            .arg(QChar(QLatin1Char('A').unicode() + sliceId));
    }
    return m_sliceAccess ? m_sliceAccess(m_requester, sliceId) : QString();
}

// Design section 6.3. Every verb runs on BandStackController, on the main
// thread, and none reaches the I/Q, WDSP or audio path. A recall retunes through
// the setters a band button uses. StationServer has already applied the feature
// gate and, for a recall, the frozen transmit slice.
void SessionCommandDispatcher::handleBandStack(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const auto refuse = [&](const QString& reason) {
        emitResult(verb, invoke.commandId, false, reason, {});
    };
    const auto answer = [&](bool accepted, const QString& reason) {
        emitResult(verb, invoke.commandId, accepted, reason,
                   accepted ? QList<QByteArray>{QByteArrayLiteral("bandStack")}
                            : QList<QByteArray>{});
    };
    const QString notUnderstood =
        QStringLiteral("The request for the band stack was not understood.");

    if (!bandStackArgumentsFit(invoke.arguments, verb)) {
        refuse(notUnderstood);
        return;
    }
    const std::optional<BandStackView> view = bandStackViewFrom(invoke.arguments);
    if (!view.has_value()) {
        refuse(notUnderstood);
        return;
    }
    BandStackController* const controller = m_radioModel->bandStackController();
    if (controller == nullptr) {
        refuse(QStringLiteral("Connect to a radio to use band stacks."));
        return;
    }

    const QJsonObject arguments = bandStackArgumentsAsJson(invoke.arguments);
    const QString entryId = arguments.value(QStringLiteral("entryId")).toString();
    const auto bandArgument = [&arguments]() {
        return BandStackStore::bandFromKey(arguments.value(QStringLiteral("band")).toString());
    };

    // Design section 5.5 step 1: who may act on this slice. dispatch() asked
    // first; this is here so a recall that proceeds later is asked again.
    int sliceId = -1;
    const ArgumentStatus sliceStatus = findIntArgument(invoke.arguments, "sliceId", &sliceId);
    if (sliceStatus == ArgumentStatus::NotRepresentable) {
        refuse(notUnderstood);
        return;
    }
    if (sliceStatus == ArgumentStatus::Ok) {
        const QString access = bandStackSliceRefusal(sliceId);
        if (!access.isEmpty()) {
            refuse(access);
            return;
        }
    }

    QString refusal;
    if (verb == "bandStack.press" || verb == "bandStack.step" || verb == "bandStack.goTo") {
        const std::optional<BandStackRecallRequest> request =
            BandStackController::parseRecall(arguments, QString::fromLatin1(verb));
        if (!request.has_value()) {
            refuse(notUnderstood);
            return;
        }
        proceedBandStackRecall(invoke, *request);
    } else if (verb == "bandStack.add") {
        answer(controller->add(sliceId, *view, &refusal), refusal);
    } else if (verb == "bandStack.saveHere") {
        answer(controller->saveHere(sliceId, entryId, *view, &refusal), refusal);
    } else if (verb == "bandStack.edit") {
        const QJsonValue name = arguments.value(QStringLiteral("name"));
        const QJsonValue locked = arguments.value(QStringLiteral("locked"));
        if (name.isUndefined() && locked.isUndefined()) {
            refuse(notUnderstood);
            return;
        }
        answer(controller->edit(entryId,
                                name.isUndefined() ? std::nullopt
                                                   : std::make_optional(name.toString()),
                                locked.isUndefined() ? std::nullopt
                                                     : std::make_optional(locked.toBool()),
                                &refusal),
               refusal);
    } else if (verb == "bandStack.delete") {
        answer(controller->remove(entryId, &refusal), refusal);
    } else if (verb == "bandStack.reorder") {
        const std::optional<Band> band = bandArgument();
        const std::optional<QStringList> ids =
            bandStackIdList(arguments.value(QStringLiteral("ids")).toString());
        if (!band.has_value() || !ids.has_value()) {
            refuse(notUnderstood);
            return;
        }
        answer(controller->reorder(*band, *ids, &refusal), refusal);
    } else if (verb == "bandStack.setReturn") {
        const std::optional<Band> band = bandArgument();
        const std::optional<BandStackReturnMode> mode =
            bandStackReturnModeFrom(arguments.value(QStringLiteral("mode")).toString());
        if (!band.has_value() || !mode.has_value()) {
            refuse(notUnderstood);
            return;
        }
        answer(controller->setReturn(*band, *mode, entryId, &refusal), refusal);
    } else if (verb == "bandStack.clear") {
        std::optional<Band> band;
        if (arguments.contains(QStringLiteral("band"))) {
            band = bandArgument();
            if (!band.has_value()) {
                refuse(notUnderstood);
                return;
            }
        }
        answer(controller->clear(band, &refusal), refusal);
    } else if (verb == "bandStack.reseed") {
        answer(controller->reseed(&refusal), refusal);
    } else if (verb == "bandStack.options") {
        std::optional<bool> dupes;
        if (arguments.contains(QStringLiteral("dupeProtection"))) {
            dupes = arguments.value(QStringLiteral("dupeProtection")).toBool();
        }
        std::optional<int> expiry;
        int number = 0;
        if (findIntArgument(invoke.arguments, "expiryMinutes", &number) == ArgumentStatus::Ok) {
            expiry = number;
        }
        std::optional<int> dwell;
        if (findIntArgument(invoke.arguments, "dwellSeconds", &number) == ArgumentStatus::Ok) {
            dwell = number;
        }
        // A value too large for an int is no more an option than any other.
        const bool wideValue =
            (arguments.contains(QStringLiteral("expiryMinutes")) && !expiry.has_value())
            || (arguments.contains(QStringLiteral("dwellSeconds")) && !dwell.has_value());
        if (wideValue) {
            refuse(notUnderstood);
            return;
        }
        answer(controller->options(dupes, expiry, dwell, &refusal), refusal);
    } else {
        answer(controller->restoreExpired(arguments.value(QStringLiteral("batchId")).toString(),
                                          &refusal),
               refusal);
    }
}

void SessionCommandDispatcher::proceedBandStackRecall(const SessionMessage& invoke,
                                                      const BandStackRecallRequest& request)
{
    QString refusal;
    if (!m_radioModel->bandStackController()->performRecall(request, &refusal)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, refusal, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(),
               {QByteArrayLiteral("bandStack"), ObjectRegistry::keyForSlice(request.sliceId)});
}

// ── recordings.* ─────────────────────────────────────────────────────────

QString SessionCommandDispatcher::recordingsDeviceName() const
{
    // "" is the Core's own window (stopping there is "stopped here"); any
    // other device by its name.
    if (m_requester.isEmpty() || m_requester == SliceOwnership::stationDevice()) {
        return {};
    }
    const QString name = m_recordingsDeviceName ? m_recordingsDeviceName(m_requester) : QString();
    return name.isEmpty() ? QStringLiteral("Another device") : name;
}

// Recording plan Task 5 (design section 6.9). Every verb runs on the Core's
// RecordingService and RecordingStore, on the main thread; none reaches the
// I/Q, WDSP or audio path, and none keys the radio. StationServer has already
// applied the feature gate. Any device may start or stop any slice's
// recording (A1); playback is the requesting device's own (V6).
void SessionCommandDispatcher::handleRecordings(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const auto refuse = [&](const QString& reason) {
        emitResult(verb, invoke.commandId, false, reason, {});
    };
    const auto accept = [&](const QList<MirrorUpdate>& values = {}) {
        emit commandResultReady(SessionMessages::commandResult(
            verb, invoke.commandId, true, QString(), {QByteArrayLiteral("recordings")}, values));
    };
    const QString notUnderstood = QStringLiteral("The request for recordings was not understood.");
    if (!bandStackArgumentsFit(invoke.arguments, verb)) {
        refuse(notUnderstood);
        return;
    }
    RecordingService* const service = m_radioModel->recordingService();
    if (service == nullptr) {
        refuse(QStringLiteral("This Core cannot keep recordings."));
        return;
    }
    const QJsonObject arguments = bandStackArgumentsAsJson(invoke.arguments);
    const QString gone = QString::fromLatin1(RecordingService::kPlayGoneReason);
    const ListenerId listener = QString::fromLatin1(m_requester);

    if (verb == "recordings.start" || verb == "recordings.stop") {
        const qint64 sliceId = arguments.value(QStringLiteral("slice")).toInteger(-1);
        SliceModel* const slice = sliceId >= 0 && sliceId <= std::numeric_limits<int>::max()
            ? m_radioModel->sliceById(static_cast<int>(sliceId))
            : nullptr;
        if (slice == nullptr) {
            refuse(QStringLiteral("That slice is not open."));
            return;
        }
        const int id = static_cast<int>(sliceId);
        if (verb == "recordings.stop") {
            service->stopRecording(id, recordingsDeviceName());
            accept();
            return;
        }
        service->startRecording(id, recordingsDeviceName());
        for (const RecordingSliceState& state : service->sliceStates()) {
            if (state.sliceId == id && state.state == RecordState::Recording) {
                accept();
                return;
            }
        }
        refuse(QStringLiteral("Slice %1 could not start recording. Check where recordings are kept "
                              "in Setup.")
                   .arg(QChar(QLatin1Char('A').unicode() + id)));
    } else if (verb == "recordings.list") {
        const qint64 offset = arguments.value(QStringLiteral("offset")).toInteger(-1);
        const qint64 count = arguments.value(QStringLiteral("count")).toInteger(0);
        if (offset < 0 || count < 1) {
            refuse(notUnderstood);
            return;
        }
        std::optional<int> sliceFilter;
        if (arguments.contains(QStringLiteral("slice"))) {
            const qint64 slice = arguments.value(QStringLiteral("slice")).toInteger(-1);
            if (slice < -1 || slice > std::numeric_limits<int>::max()) {
                refuse(notUnderstood);
                return;
            }
            sliceFilter = static_cast<int>(slice);
        }
        std::optional<RecordingKind> kindFilter;
        if (arguments.contains(QStringLiteral("kind"))) {
            RecordingKind kind = RecordingKind::Contact;
            if (!recordingKindFromKey(arguments.value(QStringLiteral("kind")).toString(), &kind)) {
                refuse(notUnderstood);
                return;
            }
            kindFilter = kind;
        }
        const QList<RecordingEntry> entries =
            filterRecordings(service->store()->entries(), sliceFilter, kindFilter);
        QJsonArray page;
        const qint64 end = std::min<qint64>(
            entries.size(), offset + std::min<qint64>(count, RecordingsFacade::kListPageMax));
        for (qint64 i = offset; i < end; ++i) {
            page.append(RecordingsFacade::entryJson(entries.at(static_cast<qsizetype>(i))));
        }
        QList<MirrorUpdate> values{
            MirrorUpdate{0, "entries", MirrorWireKind::Utf8,
                         QVariant(QString::fromUtf8(QJsonDocument(page).toJson(QJsonDocument::Compact)))},
            MirrorUpdate{0, "offset", MirrorWireKind::Int64, QVariant(qlonglong(offset))},
            MirrorUpdate{0, "total", MirrorWireKind::Int64, QVariant(qlonglong(entries.size()))}};
        if (arguments.contains(QStringLiteral("reader"))) {
            values.append(MirrorUpdate{0, "reader", MirrorWireKind::Int64,
                                       QVariant(qlonglong(arguments.value(QStringLiteral("reader")).toInteger()))});
        }
        accept(values);
    } else if (verb == "recordings.play" || verb == "recordings.stopPlay"
               || verb == "recordings.seek") {
        if (listener.isEmpty()) {
            refuse(QStringLiteral("Recordings cannot be played on this connection."));
            return;
        }
        if (verb == "recordings.stopPlay") {
            service->stopPlayback(listener);
            accept();
            return;
        }
        if (verb == "recordings.seek") {
            const qint64 position = arguments.value(QStringLiteral("positionMs")).toInteger(-1);
            if (position < 0) {
                refuse(notUnderstood);
                return;
            }
            service->seek(listener, position);
            accept();
            return;
        }
        // A refusal the service gives at once answers this command; one that
        // comes later (the file cannot be decoded) StationServer sends on the
        // session.
        QString refusal;
        const QMetaObject::Connection capture = connect(
            service, &RecordingService::playbackRefused, this,
            [&refusal, &listener](const ListenerId& who, const QString& reason) {
                if (who == listener) {
                    refusal = reason;
                }
            });
        m_recordingsPlayInFlight = listener;
        service->play(listener, arguments.value(QStringLiteral("id")).toString());
        m_recordingsPlayInFlight.clear();
        disconnect(capture);
        if (!refusal.isEmpty()) {
            refuse(refusal);
            return;
        }
        accept();
    } else if (verb == "recordings.rename") {
        QString refusal;
        if (!service->renameRecording(arguments.value(QStringLiteral("id")).toString(),
                                      arguments.value(QStringLiteral("name")).toString(),
                                      &refusal)) {
            refuse(refusal);
            return;
        }
        accept();
    } else if (verb == "recordings.delete") {
        const std::optional<QStringList> ids =
            bandStackIdList(arguments.value(QStringLiteral("ids")).toString());
        if (!ids.has_value() || ids->isEmpty()) {
            refuse(notUnderstood);
            return;
        }
        // One another device deleted first is already gone; the rest go.
        RecordingStore* const store = service->store();
        QStringList known;
        for (const QString& id : *ids) {
            if (store->find(id).has_value() && !known.contains(id)) {
                known.append(id);
            }
        }
        if (known.isEmpty()) {
            refuse(gone);
            return;
        }
        QString refusal;
        if (!service->removeRecordings(known, &refusal)) {
            refuse(refusal);
            return;
        }
        accept();
    } else if (verb == "recordings.export") {
        const QString id = arguments.value(QStringLiteral("id")).toString();
        const qint64 offset = arguments.value(QStringLiteral("offset")).toInteger(-1);
        RecordingStore* const store = service->store();
        const std::optional<RecordingEntry> entry = store->find(id);
        if (!entry.has_value()) {
            refuse(gone);
            return;
        }
        QFile file(QDir(store->folder()).filePath(entry->fileName));
        if (!file.open(QIODevice::ReadOnly)) {
            qCWarning(lcRecordings) << "cannot read" << file.fileName() << "for a copy:"
                                    << file.errorString();
            refuse(QStringLiteral("That recording cannot be read on the Core."));
            return;
        }
        const qint64 size = file.size();
        if (offset < 0 || offset > size || !file.seek(offset)) {
            refuse(notUnderstood);
            return;
        }
        const QByteArray chunk = file.read(RecordingsFacade::kExportChunkBytes);
        if (chunk.size() < std::min(RecordingsFacade::kExportChunkBytes, size - offset)) {
            qCWarning(lcRecordings) << "short read of" << file.fileName() << "at" << offset;
            refuse(QStringLiteral("That recording cannot be read on the Core."));
            return;
        }
        accept({MirrorUpdate{0, "id", MirrorWireKind::Utf8, QVariant(id)},
                MirrorUpdate{0, "offset", MirrorWireKind::Int64, QVariant(qlonglong(offset))},
                MirrorUpdate{0, "size", MirrorWireKind::Int64, QVariant(qlonglong(size))},
                MirrorUpdate{0, "data", MirrorWireKind::Utf8,
                             QVariant(QString::fromLatin1(chunk.toBase64()))}});
    } else if (verb == "recordings.setSettings") {
        RecordingSettings settings = service->settings();
        QString refusal;
        if (!RecordingsFacade::applySettingsChange(arguments, service->recordingVolumes(), &settings,
                                                   &refusal)) {
            refuse(refusal);
            return;
        }
        service->setSettings(settings);
        m_radioModel->recordingsFacade()->refresh();
        accept();
    } else {
        refuse(notUnderstood);
    }
}

// Recording plan Task 22 (design sections 3, 6.7): rewind sound. Runs on the
// Core's RecordingService, on the main thread; StationServer has applied the
// feature gate. None keys the radio.
void SessionCommandDispatcher::handleDsr(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const auto refuse = [&](const QString& reason) {
        emitResult(verb, invoke.commandId, false, reason, {});
    };
    const QString notUnderstood = QStringLiteral("The request for recordings was not understood.");
    if (!bandStackArgumentsFit(invoke.arguments, verb)) {
        refuse(notUnderstood);
        return;
    }
    RecordingService* const service = m_radioModel->recordingService();
    if (service == nullptr) {
        refuse(QStringLiteral("This Core cannot keep recordings."));
        return;
    }
    const QJsonObject arguments = bandStackArgumentsAsJson(invoke.arguments);
    const qint64 sliceArg = arguments.value(QStringLiteral("slice")).toInteger(-1);
    // Out of range is no slice; the service words it.
    const int slice = sliceArg >= 0 && sliceArg <= std::numeric_limits<int>::max()
        ? static_cast<int>(sliceArg)
        : -1;
    QString refusal;
    bool ok = false;
    if (verb == "dsr.rows" || verb == "dsr.spectrum" || verb == "dsr.hours") {
        // Recording plan Task 23: drawn on the Core's recordings worker and
        // answered on a later turn (a refusal at once): the main thread
        // never waits on it.
        handleDsrPast(invoke, arguments, slice);
        return;
    }
    // Recording plan Task 25: SAVE, sound only and an opened stretch. The
    // copy or the sound runs on the Core's worker; the answer carries what
    // is being saved (`note`), and the list shows the recording when done.
    if (verb == "dsr.saveStretch" || verb == "recordings.saveSoundOnly") {
        QString note;
        if (verb == "dsr.saveStretch") {
            RecordingKind kind = RecordingKind::Contact;
            if (!recordingKindFromKey(arguments.value(QStringLiteral("kind")).toString(), &kind)
                || kind == RecordingKind::Contact) {
                refuse(notUnderstood);
                return;
            }
            // The device's slice (JJ's phone run, PR 808); slice A when none is named.
            const int soundSlice = arguments.contains(QStringLiteral("slice")) ? slice
                                                                               : RecordingService::kStretchSlice;
            ok = service->saveStretch(arguments.value(QStringLiteral("fromUtcNs")).toInteger(0),
                                      arguments.value(QStringLiteral("toUtcNs")).toInteger(0),
                                      kind == RecordingKind::WholePan, &note, &refusal, soundSlice);
        } else {
            ok = service->saveSoundOnly(arguments.value(QStringLiteral("id")).toString(), &note, &refusal);
        }
        if (!ok) {
            refuse(refusal.isEmpty() ? notUnderstood : refusal);
            return;
        }
        emit commandResultReady(SessionMessages::commandResult(
            verb, invoke.commandId, true, QString(), {QByteArrayLiteral("recordings")},
            {MirrorUpdate{0, "note", MirrorWireKind::Utf8, QVariant(note)}}));
        return;
    }
    // Rewind, LIVE, seek and an opened stretch retune a slice and replace
    // its sound: only a device that may change that slice (slice A for a
    // stretch), as the band stack verbs (bandStackSliceRefusal).
    if (verb == "dsr.rewind" || verb == "dsr.live" || verb == "dsr.seek" || verb == "recordings.openStretch") {
        const int target = verb == "recordings.openStretch" ? RecordingService::kStretchSlice : slice;
        if (m_sliceAccess && !m_requester.isEmpty()) {
            const QString access = m_sliceAccess(m_requester, target);
            if (!access.isEmpty()) {
                refuse(access);
                return;
            }
        }
    }
    if (verb == "recordings.openStretch") {
        ok = service->openStretch(arguments.value(QStringLiteral("id")).toString(), &refusal);
    } else if (verb == "dsr.eraseAll") {
        service->eraseDsr();
        ok = true;
    } else if (verb == "dsr.rewind") {
        ok = service->rewind(slice, arguments.value(QStringLiteral("utcNs")).toInteger(0),
                             arguments.value(QStringLiteral("frequencyHz")).toInteger(0), &refusal);
    } else if (verb == "dsr.live") {
        ok = service->goLive(slice, &refusal);
    } else {
        ok = service->seekRewind(slice, arguments.value(QStringLiteral("utcNs")).toInteger(0), &refusal);
    }
    if (!ok) {
        refuse(refusal.isEmpty() ? notUnderstood : refusal);
        return;
    }
    emit commandResultReady(SessionMessages::commandResult(
        verb, invoke.commandId, true, QString(), {QByteArrayLiteral("recordings")}, {}));
}

// Recording plan Task 23 (design sections 3, 6.7, A12): the past picture.
// The service checks the request and draws it on its worker; the answer
// carries the bin layout, the rows' times and their bins (DsrPastRenderer's
// wire form, base64) or the hours.
void SessionCommandDispatcher::handleDsrPast(const SessionMessage& invoke, const QJsonObject& arguments,
                                             int slice)
{
    RecordingService* const service = m_radioModel->recordingService();
    const QPointer<SessionCommandDispatcher> self(this);
    const QString owner = m_sessionOwner;
    const QByteArray verb = invoke.commandVerb;
    const quint32 commandId = invoke.commandId;
    if (verb == "dsr.hours") {
        service->pastHours([self, owner, verb, commandId](const QList<DsrHour>& hours) {
            if (self.isNull()) {
                return;
            }
            QList<qint64> starts;
            QJsonArray activity;
            for (const DsrHour& hour : hours) {
                starts.append(hour.startUtcNs);
                activity.append(std::round(hour.activity * 1000.0) / 1000.0);
            }
            self->emitResultAs(owner, SessionMessages::commandResult(
                verb, commandId, true, QString(), {},
                {MirrorUpdate{0, "starts", MirrorWireKind::Utf8,
                              QVariant(QString::fromLatin1(DsrPastRenderer::packTimes(starts).toBase64()))},
                 MirrorUpdate{0, "activity", MirrorWireKind::Utf8,
                              QVariant(QString::fromUtf8(
                                  QJsonDocument(activity).toJson(QJsonDocument::Compact)))}}));
        });
        return;
    }
    // Hz and sizes past what an int holds are out of range; the service
    // words the refusal.
    const auto intArg = [&arguments](const char* name) {
        const qint64 value = arguments.value(QLatin1String(name)).toInteger(-1);
        return value >= std::numeric_limits<int>::min() && value <= std::numeric_limits<int>::max()
            ? static_cast<int>(value)
            : -1;
    };
    DsrPanView view;
    view.fftSize = intArg("fftSize");
    view.windowType = intArg("windowType");
    view.centreHz = arguments.value(QStringLiteral("centreHz")).toInteger(0);
    view.spanHz = arguments.value(QStringLiteral("spanHz")).toInteger(0);
    // Recording plan Task 24: the pan's width in pixels, as its display
    // subscription's `pixels`; each row comes reduced to it. The wire asks
    // for 1 or more: 0 (unreduced, a caller on the Core only) is refused.
    view.pixels = intArg("pixels");
    if (view.pixels == 0) {
        view.pixels = -1;
    }
    const auto answer = [self, owner, verb, commandId](bool ok, const QString& refusal,
                                                      const DsrPastFrames& drawn) {
        if (self.isNull()) {
            return;
        }
        // The Core's receive calibration, as its live frames to a device
        // carry it (DaemonMediaController adds rxMeterOffsetDbForStream to
        // each), so the past meets the live rows with no step. A window on
        // the Core adds its own and never comes here.
        DsrPastFrames frames = drawn;
        const double offsetDb = ok && !self->m_radioModel.isNull()
            ? self->m_radioModel->rxMeterOffsetDbForSlice(frames.slice) : 0.0;
        if (std::isfinite(offsetDb) && offsetDb != 0.0) {
            for (QVector<float>& row : frames.rows) {
                for (float& dbm : row) {
                    dbm += float(offsetDb);
                }
            }
        }
        if (!ok) {
            self->emitResultAs(owner, SessionMessages::commandResult(
                verb, commandId, false,
                refusal.isEmpty() ? QStringLiteral("The request for recordings was not understood.") : refusal,
                {}));
            return;
        }
        self->emitResultAs(owner, SessionMessages::commandResult(
            verb, commandId, true, QString(), {},
            {MirrorUpdate{0, "slice", MirrorWireKind::Int64, QVariant(qlonglong(frames.slice))},
             MirrorUpdate{0, "firstBinHz", MirrorWireKind::Float64, QVariant(frames.firstBinHz)},
             MirrorUpdate{0, "hzPerBin", MirrorWireKind::Float64, QVariant(frames.hzPerBin)},
             MirrorUpdate{0, "binCount", MirrorWireKind::Int64, QVariant(qlonglong(frames.binCount))},
             MirrorUpdate{0, "times", MirrorWireKind::Utf8,
                          QVariant(QString::fromLatin1(DsrPastRenderer::packTimes(frames.utcNs).toBase64()))},
             MirrorUpdate{0, "bins", MirrorWireKind::Utf8,
                          QVariant(QString::fromLatin1(DsrPastRenderer::packRows(frames.rows).toBase64()))},
             MirrorUpdate{0, "transmit", MirrorWireKind::Utf8,
                          QVariant(QString::fromLatin1(DsrPastRenderer::packTransmit(frames.transmit).toBase64()))},
             MirrorUpdate{0, "rowsLeft", MirrorWireKind::Int64, QVariant(qlonglong(frames.rowsLeft))},
             MirrorUpdate{0, "nextToUtcNs", MirrorWireKind::Int64, QVariant(qlonglong(frames.nextToUtcNs))}}));
    };
    if (verb == "dsr.rows") {
        service->pastRows(slice, view, arguments.value(QStringLiteral("fromUtcNs")).toInteger(0),
                          arguments.value(QStringLiteral("toUtcNs")).toInteger(0), intArg("rowCount"), answer);
    } else {
        service->pastSpectrum(slice, view, arguments.value(QStringLiteral("utcNs")).toInteger(0), answer);
    }
}

// Recording plan Task 11 (design sections 6.6, 6.9, section 7). Runs on the
// Core's VoiceKeyer, on the main thread. Only voiceKeyer.send keys the
// radio, as the requesting device (its session's key), and only after the
// transmit holder's check; StationServer has applied the feature gate.
void SessionCommandDispatcher::handleVoiceKeyer(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const auto refuse = [&](const QString& reason) {
        emitResult(verb, invoke.commandId, false, reason, {});
    };
    const auto accept = [&](const QList<MirrorUpdate>& values = {}) {
        emit commandResultReady(SessionMessages::commandResult(
            verb, invoke.commandId, true, QString(), {QByteArrayLiteral("recordings")}, values));
    };
    const QString notUnderstood = QStringLiteral("The request for the voice keyer was not understood.");
    if (!bandStackArgumentsFit(invoke.arguments, verb)) {
        refuse(notUnderstood);
        return;
    }
    RecordingService* const service = m_radioModel->recordingService();
    VoiceKeyer* const keyer = service != nullptr ? service->voiceKeyer() : nullptr;
    if (keyer == nullptr) {
        refuse(QStringLiteral("This Core cannot keep voice messages."));
        return;
    }
    const QJsonObject arguments = bandStackArgumentsAsJson(invoke.arguments);
    const auto slotArgument = [&arguments]() {
        const qint64 n = arguments.value(QStringLiteral("n")).toInteger(0);
        return n >= 1 && n <= VoiceKeyer::kVoiceKeyerSlots ? static_cast<int>(n) : 0;
    };
    // One import at a time per session.
    const QString importOwner = m_sessionOwner.isEmpty() ? QString::fromLatin1(m_requester) : m_sessionOwner;
    QString refusal;
    bool ok = true;

    // Who asks, as the voice keyer keys and names it.
    VoiceKeyer::Requester who;
    if (m_requester.isEmpty() || m_requester == SliceOwnership::stationDevice()) {
        who.keyer = KeyerIdentity::station(PttMode::None);
        who.name = QString::fromLatin1(VoiceKeyer::kStationName);
    } else {
        who.keyer.deviceId = m_requester;
        who.keyer.source = PttMode::None;
        who.keyer.session = m_sessionOwner;
        who.name = recordingsDeviceName();
    }
    if (m_recordingsDeviceWireId) {
        who.wireId = m_recordingsDeviceWireId(who.keyer.deviceId);
    } else {
        who.wireId = who.keyer.isStation() ? QString::fromLatin1(who.keyer.deviceId)
                                           : StationIdentity::toBase64Url(who.keyer.deviceId);
    }

    if (verb == "voiceKeyer.send") {
        if (!keyer->send(slotArgument(), who, &refusal)) {
            refuse(refusal.isEmpty() ? notUnderstood : refusal);
            return;
        }
        // Fix round 2: the sender as `sending.deviceId` names it, so a
        // window that cannot work out the Core's id for itself (a token
        // sign-in) knows the message is its own.
        accept({MirrorUpdate{0, "deviceId", MirrorWireKind::Utf8, QVariant(who.wireId)}});
        return;
    } else if (verb == "voiceKeyer.stop") {
        // Ruling 8.5: only the sender (or the holder, after a take) stops
        // a message; another device is told to take transmit.
        TxRefusal stopRefusal;
        if (!keyer->stopFrom(who.keyer, &stopRefusal)) {
            emitRefusal(verb, invoke.commandId, stopRefusal);
            return;
        }
    } else if (verb == "voiceKeyer.beginImport") {
        ok = keyer->beginImport(importOwner, slotArgument(), arguments.value(QStringLiteral("name")).toString(),
                                arguments.value(QStringLiteral("size")).toInteger(-1), &refusal,
                                arguments.value(QStringLiteral("imported")).toBool(false));
    } else if (verb == "voiceKeyer.chunk") {
        const QByteArray::FromBase64Result data = QByteArray::fromBase64Encoding(
            arguments.value(QStringLiteral("data")).toString().toLatin1(),
            QByteArray::AbortOnBase64DecodingErrors);
        if (!data) {
            keyer->cancelImport(importOwner);
            refuse(notUnderstood);
            return;
        }
        ok = keyer->importChunk(importOwner, data.decoded, &refusal);
    } else if (verb == "voiceKeyer.finishImport") {
        // Answered once the Core's worker has converted the file (or
        // refused it), on a later turn: the main thread never waits on it.
        const QPointer<SessionCommandDispatcher> self(this);
        const QString owner = m_sessionOwner;
        const QByteArray verbCopy = verb;
        const quint32 commandId = invoke.commandId;
        keyer->finishImport(importOwner, [self, owner, verbCopy, commandId](bool kept, const QString& reason) {
            if (self.isNull()) {
                return;
            }
            self->emitResultAs(owner, kept
                ? SessionMessages::commandResult(verbCopy, commandId, true, QString(),
                                                 {QByteArrayLiteral("recordings")}, {})
                : SessionMessages::commandResult(
                      verbCopy, commandId, false,
                      reason.isEmpty() ? QStringLiteral("The request for the voice keyer was not understood.")
                                       : reason,
                      {}));
        });
        return;
    } else if (verb == "voiceKeyer.export") {
        const int n = slotArgument();
        const qint64 offset = arguments.value(QStringLiteral("offset")).toInteger(-1);
        QByteArray chunk;
        qint64 size = 0;
        if (!keyer->exportChunk(n, offset, &chunk, &size, &refusal)) {
            refuse(refusal);
            return;
        }
        accept({MirrorUpdate{0, "n", MirrorWireKind::Int64, QVariant(qlonglong(n))},
                MirrorUpdate{0, "offset", MirrorWireKind::Int64, QVariant(qlonglong(offset))},
                MirrorUpdate{0, "size", MirrorWireKind::Int64, QVariant(qlonglong(size))},
                MirrorUpdate{0, "data", MirrorWireKind::Utf8,
                             QVariant(QString::fromLatin1(chunk.toBase64()))}});
        return;
    } else if (verb == "voiceKeyer.rename") {
        ok = keyer->rename(slotArgument(), arguments.value(QStringLiteral("name")).toString(), &refusal);
    } else if (verb == "voiceKeyer.clear") {
        ok = keyer->clear(slotArgument(), &refusal);
    } else if (verb == "voiceKeyer.setRepeat") {
        const qint64 delay = arguments.value(QStringLiteral("delaySec")).toInteger(0);
        // Fix round 2 (ruling 8.5): Repeat off under a message is its
        // sender's or the holder's.
        TxRefusal held;
        ok = keyer->setRepeatFrom(who.keyer, arguments.value(QStringLiteral("on")).toBool(),
                                  static_cast<int>(std::clamp<qint64>(delay, -1, VoiceKeyer::kRepeatDelayMaxSec + 1)),
                                  &refusal, &held);
        if (!ok && !held.isEmpty()) {
            emitRefusal(verb, invoke.commandId, held);
            return;
        }
    } else if (verb == "voiceKeyer.listen") {
        const ListenerId listener = QString::fromLatin1(m_requester);
        if (listener.isEmpty()) {
            refuse(QStringLiteral("Voice messages cannot be played on this connection."));
            return;
        }
        // A refusal the player gives at once answers this command, as for
        // recordings.play.
        QString playRefusal;
        const QMetaObject::Connection capture = connect(
            service, &RecordingService::playbackRefused, this,
            [&playRefusal, &listener](const ListenerId& who, const QString& reason) {
                if (who == listener) {
                    playRefusal = reason;
                }
            });
        m_recordingsPlayInFlight = listener;
        ok = keyer->listen(slotArgument(), listener, &refusal);
        m_recordingsPlayInFlight.clear();
        disconnect(capture);
        if (ok && !playRefusal.isEmpty()) {
            ok = false;
            refusal = playRefusal;
        }
    } else {
        refuse(notUnderstood);
        return;
    }
    if (!ok) {
        refuse(refusal.isEmpty() ? notUnderstood : refusal);
        return;
    }
    accept();
}

// R-R3-49 (parity Task 3): the RADE applet's Reset vocoder, on the Core's
// RADE channel as the local button does. Keys nothing.
void SessionCommandDispatcher::handleRadeResetVocoder(const SessionMessage& invoke)
{
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The request to reset the RADE vocoder was not understood."), {});
        return;
    }
    // Ruling 7.7: the holder's while transmit is held.
    if (refusedForTheHolder(invoke.commandVerb, invoke.commandId)) {
        return;
    }
    QString reason;
    if (!m_radioModel->resetRadeVocoderForStation(&reason, m_transmitSettingsOnAir)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not reset the RADE vocoder.")
                                    : reason, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

void SessionCommandDispatcher::handleDisconnectPgxl(const SessionMessage& invoke)
{
    if (!hasExactlyArguments(invoke.arguments, {})) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->disconnectPgxlForStation(&reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not disconnect the Power Genius.") : reason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// R-R3-47: autoReconnect (bool), keepaliveSec (i64, 1 to 3600), pingSec
// (i64, 0 to 3600), saved together on the Core and applied at once.
void SessionCommandDispatcher::handleSetPgxlConnectionSettings(const SessionMessage& invoke)
{
    QVariant autoReconnect;
    int keepaliveSec = 0;
    int pingSec = 0;
    if (!hasExactlyArguments(invoke.arguments, { "autoReconnect", "keepaliveSec", "pingSec" })
        || !findArgument(invoke.arguments, "autoReconnect", &autoReconnect)
        || autoReconnect.typeId() != QMetaType::Bool
        || !hasWireKind(invoke.arguments, "keepaliveSec", MirrorWireKind::Int64)
        || !hasWireKind(invoke.arguments, "pingSec", MirrorWireKind::Int64)
        || findIntArgument(invoke.arguments, "keepaliveSec", &keepaliveSec) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "pingSec", &pingSec) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    QString reason;
    if (!m_radioModel->setPgxlConnectionSettingsForStation(autoReconnect.toBool(), keepaliveSec,
                                                           pingSec, &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not change the Power Genius connection settings.") : reason,
                   {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// R-R3-46 (radioHardwareVersion 2): Setup's Probe button on the HL2 I/O
// board tab, for a remote window. The Core makes the same call a local
// window's button makes (RadioModel::requestIoBoardProbe).
void SessionCommandDispatcher::handleRequestIoBoardProbe(const SessionMessage& invoke)
{
    if (!invoke.arguments.isEmpty()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    const RadioModel::IoBoardProbeOutcome outcome = m_radioModel->requestIoBoardProbe();
    emitResult(invoke.commandVerb, invoke.commandId, outcome.sent, outcome.reason, {});
}

// R-R3-46 fix wave (radioHardwareVersion 3): one band's receive antenna
// from a remote window. The window used to send the whole 14-band list, so
// a list built before a change the Core made to another band (the VFO
// flag, another window) put that band back. The Core changes only the band
// named, through its own AlexAntennaFacade and AlexController, and every
// window follows the `alexAntennas` delta.
void SessionCommandDispatcher::handleSetAlexRxAntenna(const SessionMessage& invoke)
{
    int band = 0;
    int antenna = 0;
    QVariant rxOnly;
    if (!hasExactlyArguments(invoke.arguments, { "band", "antenna", "rxOnly" })
        || findIntArgument(invoke.arguments, "band", &band) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "antenna", &antenna) != ArgumentStatus::Ok
        || !findArgument(invoke.arguments, "rxOnly", &rxOnly)
        || rxOnly.typeId() != QMetaType::Bool) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    AlexAntennaFacade* const alex = m_radioModel->alexAntennaFacade();
    if (alex == nullptr || !alex->isBound()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core has no antenna settings ready."), {});
        return;
    }
    // A band number: 160m .. XVTR (0-13), 2 m (27, R-IOS-26) or a
    // transverter's band (28-41).
    if (band < 0 || band >= static_cast<int>(Band::Count)
        || !hasPerBandState(static_cast<Band>(band))) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core keeps antennas for 160 m to 6 m, 2 m, GEN, WWV and transverters."), {});
        return;
    }
    const bool receiveOnly = rxOnly.toBool();
    const QString reason = receiveOnly ? alex->setRxOnlyAntForBand(Band(band), antenna)
                                       : alex->setRxAntForBand(Band(band), antenna);
    emitResult(invoke.commandVerb, invoke.commandId, reason.isEmpty(), reason, {});
}

// Parity mini-round (radioHardwareVersion 6): one band's TX antenna from a
// remote window's Antenna Control grid. Parity Task 12 sent the whole
// 14-band txAntennas list, so a list built before a change the Core made to
// another band put that band back; the Core now changes only the band
// named, through its own AlexAntennaFacade and AlexController (the local
// grid's setTxAnt), and every window follows the `alexAntennas` delta. A
// port blocked for transmit is kept off the band, with its reason. Like the
// whole list, it keys nothing and is taken on the air and on a receive-only
// Core, as Thetis's own TX antenna grid is (parity Task 12's reading of
// setup.cs ProcessAlexAntRadioButton).
void SessionCommandDispatcher::handleSetAlexTxAntenna(const SessionMessage& invoke)
{
    int band = 0;
    int antenna = 0;
    if (!hasExactlyArguments(invoke.arguments, { "band", "antenna" })
        || findIntArgument(invoke.arguments, "band", &band) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "antenna", &antenna) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    AlexAntennaFacade* const alex = m_radioModel->alexAntennaFacade();
    if (alex == nullptr || !alex->isBound()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core has no antenna settings ready."), {});
        return;
    }
    // A band number: 160m .. XVTR (0-13), 2 m (27, R-IOS-26) or a
    // transverter's band (28-41).
    if (band < 0 || band >= static_cast<int>(Band::Count)
        || !hasPerBandState(static_cast<Band>(band))) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core keeps antennas for 160 m to 6 m, 2 m, GEN, WWV and transverters."), {});
        return;
    }
    const QString reason = alex->setTxAntForBand(Band(band), antenna);
    emitResult(invoke.commandVerb, invoke.commandId, reason.isEmpty(), reason, {});
}

// Transverters (transvertersVersion 1): Setup > Hardware Config >
// Transverters from a remote window. The Core's own table refuses what the
// local page would, and StationServer has applied the feature gate and, for
// the drive and the transmit output, the transmit permission.
void SessionCommandDispatcher::handleTransverter(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const auto answer = [&](const QString& refusal) {
        emitResult(verb, invoke.commandId, refusal.isEmpty(), refusal,
                   refusal.isEmpty() ? QList<QByteArray>{QByteArrayLiteral("transverters")}
                                     : QList<QByteArray>{});
    };
    const QString notUnderstood = QStringLiteral("The transverter change was not understood.");
    TransverterFacade* const transverters = m_radioModel->transverterFacade();
    if (m_radioModel->role() != RadioModel::Role::Local || !transverters->hasRadio()) {
        answer(QStringLiteral("Connect the Core to a radio to set up its transverters."));
        return;
    }
    if (verb == "transverter.add") {
        if (!invoke.arguments.isEmpty()) {
            answer(notUnderstood);
            return;
        }
        const int slot = transverters->addSlot();
        if (slot < 0) {
            answer(QStringLiteral("All %1 transverters are used. Remove one first.")
                       .arg(kTransverterCount));
            return;
        }
        emitResultAs(m_sessionOwner, SessionMessages::commandResult(
            verb, invoke.commandId, true, {}, {QByteArrayLiteral("transverters")},
            {{0, "slot", MirrorWireKind::Int64, static_cast<qlonglong>(slot)}}));
        return;
    }
    if (verb == "transverter.setTunePower") {
        QVariant on;
        if (!hasExactlyArguments(invoke.arguments, {"enabled"})
            || !findArgument(invoke.arguments, "enabled", &on)
            || on.typeId() != QMetaType::Bool) {
            answer(notUnderstood);
        } else if (!refusedForTheHolder(verb, invoke.commandId)) {
            transverters->setTunePowerFromTransverter(on.toBool());
            answer({});
        }
        return;
    }
    int slot = -1;
    const bool hasSlot = hasWireKind(invoke.arguments, "slot", MirrorWireKind::Int64)
        && findIntArgument(invoke.arguments, "slot", &slot) == ArgumentStatus::Ok;
    if (verb == "transverter.remove") {
        if (!hasSlot || !hasExactlyArguments(invoke.arguments, {"slot"})) {
            answer(notUnderstood);
        } else if (!refusedForTheHolder(verb, invoke.commandId)) {
            answer(transverters->applyRemoteRemove(slot));
        }
        return;
    }
    if (verb == "transverter.setPower") {
        int percent = -1;
        if (!hasSlot || !hasExactlyArguments(invoke.arguments, {"slot", "percent"})
            || !hasWireKind(invoke.arguments, "percent", MirrorWireKind::Int64)
            || findIntArgument(invoke.arguments, "percent", &percent) != ArgumentStatus::Ok) {
            answer(notUnderstood);
        } else if (!refusedForTheHolder(verb, invoke.commandId)) {
            answer(transverters->applyRemotePower(slot, percent));
        }
        return;
    }
    QString text;
    if (verb != "transverter.set" || !hasSlot
        || !hasExactlyArguments(invoke.arguments, {"slot", "fields"})
        || !findUtf8Argument(invoke.arguments, "fields", &text)) {
        answer(notUnderstood);
        return;
    }
    const QJsonObject fields = QJsonDocument::fromJson(text.toUtf8()).object();
    if (TransverterFacade::changesTransmit(fields)
        && refusedForTheHolder(verb, invoke.commandId)) {
        return;
    }
    answer(transverters->applyRemoteEdit(slot, fields));
}

// R-R3-46 (parity Task 14, radioHardwareVersion 7): HL2 Options' I2C tool
// from a remote window. The Core runs the read or write as its own tool
// does (RadioModel::requestIoBoardI2c): a read is answered when the radio
// answers, with `values` value (i64: C1 << 24 | C2 << 16 | C3 << 8 | C4),
// or refused "The radio did not answer the I2C request." once the local
// tool's 21 ms pass; a write is answered once queued and refused while the
// radio is on the air. `value` is ignored on a read. An answer due to an
// earlier session is dropped.
void SessionCommandDispatcher::handleRequestIoBoardI2c(const SessionMessage& invoke)
{
    const QByteArray verb = invoke.commandVerb;
    const quint32 commandId = invoke.commandId;
    RadioModel::IoBoardI2cRequest request;
    QVariant write;
    if (!hasExactlyArguments(invoke.arguments, { "bus", "address", "register", "write", "value" })
        || findIntArgument(invoke.arguments, "bus", &request.bus) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "address", &request.address) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "register", &request.reg) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "value", &request.value) != ArgumentStatus::Ok
        || !findArgument(invoke.arguments, "write", &write)
        || write.typeId() != QMetaType::Bool) {
        emitResult(verb, commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    request.write = write.toBool();
    const QPointer<SessionCommandDispatcher> self(this);
    const quint64 generation = m_sessionGeneration;
    // Checkpoint join (R-IOS-02): a read's answer comes on a later turn,
    // named for the session that asked.
    const QString owner = m_sessionOwner;
    const bool isRead = !request.write;
    m_radioModel->requestIoBoardI2c(
        request, [self, generation, owner, verb, commandId, isRead](
                     bool ok, qint64 value, const QString& reason) {
            if (!self || self->m_sessionGeneration != generation) { return; }
            QList<MirrorUpdate> values;
            if (ok && isRead) {
                values.append({0, "value", MirrorWireKind::Int64, value});
            }
            self->emitResultAs(owner, SessionMessages::commandResult(
                verb, commandId, ok, ok ? QString() : reason, {}, values));
        });
}

// R-R3-49 (parity Task 16, dspInfoVersion 1): Setup > DSP > Options >
// High-resolution filter characteristics in a remote window. The Core
// computes its slice's receiver's curve as the local filter graph does
// (RadioModel::filterResponseForStation) and answers with `values`
// startHz and stepHz (f64) and magnitudesDbJson (utf8, a JSON array of dB,
// 0 at the peak). With `highResolution` false no curve is wanted and the
// array is empty. A read: it reaches no radio, so it is answered on and off
// the air.
void SessionCommandDispatcher::handleFilterResponse(const SessionMessage& invoke)
{
    int sliceId = -1;
    QVariant highResolution;
    if (!hasExactlyArguments(invoke.arguments, { "sliceId", "highResolution" })
        || findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok
        || !findArgument(invoke.arguments, "highResolution", &highResolution)
        || highResolution.typeId() != QMetaType::Bool) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    RadioModel::FilterResponse response;
    QString reason;
    if (!m_radioModel->filterResponseForStation(sliceId, highResolution.toBool(), &response,
                                                &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
        return;
    }
    emit commandResultReady(SessionMessages::commandResult(
        invoke.commandVerb, invoke.commandId, true, QString(), {},
        {{0, "startHz", MirrorWireKind::Float64, response.startHz},
         {0, "stepHz", MirrorWireKind::Float64, response.stepHz},
         {0, "magnitudesDbJson", MirrorWireKind::Utf8,
          RadioModel::filterResponseToJson(response.magnitudesDb)}}));
}

// R-R3-49 / R-IOS-18 (remote-window parity Task 22, the iPhone app plan's
// Task 25, supportBundleVersion 1). support.collect answers with `bundle`,
// the Core's support bundle (SupportBundle::buildCoreBundle: a ZIP of at
// most 2 MiB, secrets removed) in base64; the bundle is written on a worker
// thread and the answer follows on a later turn, so the radio never waits
// for it. support.setLogCategories turns on exactly the listed categories
// (ids this Core does not keep are ignored) and radio's logCategories
// follows. A window at the Core does both while the radio is on the air,
// so neither waits for it here.
void SessionCommandDispatcher::handleSupport(const SessionMessage& invoke)
{
    if (invoke.commandVerb == "support.setLogCategories") {
        QVariant categories;
        if (!hasExactlyArguments(invoke.arguments, {"categories"})
            || !findArgument(invoke.arguments, "categories", &categories)
            || categories.typeId() != QMetaType::QString) {
            emitResult(invoke.commandVerb, invoke.commandId, false,
                       QStringLiteral("The Core could not read this request."), {});
            return;
        }
        QStringList ids;
        for (const QString& id : categories.toString().split(QLatin1Char(','))) {
            if (!id.trimmed().isEmpty()) {
                ids.append(id.trimmed());
            }
        }
        LogManager::instance().setEnabledList(ids);
        emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
        return;
    }
    if (!invoke.arguments.isEmpty()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (m_supportBundleRunning) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core is already making a support bundle. Try again in a "
                                  "moment."),
                   {});
        return;
    }
    SupportBundle::Inputs inputs = m_supportInputs
        ? m_supportInputs()
        : SupportBundle::gatherInputs(m_radioModel.data());
    m_supportBundleRunning = true;
    const QByteArray verb = invoke.commandVerb;
    const quint32 commandId = invoke.commandId;
    // The answer comes on a later turn: it goes to the session that asked.
    const QString owner = m_sessionOwner;
    SupportBundle::buildCoreBundleAsync(this, std::move(inputs),
                                        [this, verb, commandId, owner](QByteArray bundle) {
        m_supportBundleRunning = false;
        if (bundle.isEmpty()) {
            emitResultAs(owner, SessionMessages::commandResult(
                verb, commandId, false,
                QStringLiteral("The Core could not make its support bundle."), {}));
            return;
        }
        emitResultAs(owner, SessionMessages::commandResult(
            verb, commandId, true, QString(), {},
            {{0, "bundle", MirrorWireKind::Utf8, QString::fromLatin1(bundle.toBase64())}}));
    });
}

// R-IOS-25 / R-R3-49 (parity Task 19, recordStreamVersion 1): a record
// stream subscription is the asking connection's, so the station server
// answers it (RecordAccess). Without one (a dispatcher on its own) there is
// no stream to follow.
void SessionCommandDispatcher::handleRecords(const SessionMessage& invoke)
{
    if (m_recordAccess && m_recordAccess(invoke)) {
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, false,
               invoke.commandVerb == "txModMonitor.reset"
                   ? QStringLiteral("This Core does not send the modulation monitor. "
                                    "Updating the Core may help.")
                   : invoke.commandVerb == "txSsbModMonitor.reset"
                       ? QStringLiteral("This Core does not send the SSB modulation monitor. "
                                        "Updating the Core may help.")
                       : QStringLiteral("This Core does not send its spots or console lines."),
               {});
}

// R-IOS-18 / R-R3-49 (parity Task 21, stationRadiosVersion 1): This Core's
// Change radio, Scan again, Edit radio and Forget radio. Each is refused
// while the Core's radio is on the air (the parity plan's rule), and
// nothing is saved or switched then.
void SessionCommandDispatcher::setStationRadios(StationRadios* radios)
{
    m_stationRadios = radios;
}

void SessionCommandDispatcher::handleStationRadios(const SessionMessage& invoke)
{
    const bool rescan = invoke.commandVerb == "station.rescanRadios";
    const bool setModel = invoke.commandVerb == "station.setRadioModel";
    QVariant mac;
    int model = 0;
    const bool readable = rescan
        ? invoke.arguments.isEmpty()
        : (hasExactlyArguments(invoke.arguments,
                               setModel ? std::initializer_list<QByteArray>{"mac", "model"}
                                        : std::initializer_list<QByteArray>{"mac"})
           && findArgument(invoke.arguments, "mac", &mac) && mac.typeId() == QMetaType::QString
           && (!setModel
               || findIntArgument(invoke.arguments, "model", &model) == ArgumentStatus::Ok));
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (m_stationRadios.isNull()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("This Core does not change its radio from this app."), {});
        return;
    }
    QString reason;
    if (m_radioModel->stationOnAirRefusal(&reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
        return;
    }
    bool accepted = false;
    if (rescan) {
        accepted = m_stationRadios->rescan(&reason);
    } else if (setModel) {
        accepted = m_stationRadios->setModel(mac.toString(), model, &reason);
    } else if (invoke.commandVerb == "station.forgetRadio") {
        accepted = m_stationRadios->forget(mac.toString(), &reason);
    } else {
        accepted = m_stationRadios->select(mac.toString(), &reason);
    }
    emitResult(invoke.commandVerb, invoke.commandId, accepted, reason, {});
}

void SessionCommandDispatcher::handleSettingsHygiene(const SessionMessage& invoke)
{
    QVariant supplied;
    if (!hasExactlyArguments(invoke.arguments, {"mac"})
        || !findArgument(invoke.arguments, "mac", &supplied)
        || supplied.typeId() != QMetaType::QString) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    const QString current = AppSettings::normalizedRadioMac(m_radioModel->currentRadioMac());
    const QString target = supplied.toString();
    if (current.isEmpty() || target != current) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("This radio changed. Open Settings Validation for the current radio."), {});
        return;
    }
    const bool mutation = invoke.commandVerb != "station.validateSettings";
    QString reason;
    if (mutation && m_radioModel->stationOnAirRefusal(&reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
        return;
    }
    SettingsHygiene& hygiene = m_radioModel->settingsHygiene();
    if (mutation) {
        hygiene.validate(current, m_radioModel->boardCapabilities());
        if (!SettingsHygieneWire::encode({current, hygiene.issues()})) {
            emitResult(invoke.commandVerb, invoke.commandId, false,
                       QStringLiteral("Settings Validation has too many details to show."), {});
            return;
        }
    }
    if (invoke.commandVerb == "station.forgetSettings") {
        hygiene.forgetRadio(current);
    } else if (invoke.commandVerb == "station.repairSettings") {
        // G-38: the same repair a local window runs (Diagnostics' Repair
        // invalid settings); it re-validates on its own.
        hygiene.resetSettingsToDefaults(current, m_radioModel->boardCapabilities());
    } else {
        hygiene.validate(current, m_radioModel->boardCapabilities());
    }
    const auto values = SettingsHygieneWire::encode({current, hygiene.issues()});
    if (!values) {
        // A mutation already ran; accepted must reflect that fact even if
        // its post-operation details cannot be encoded. The client treats
        // the missing details as unavailable and can re-validate.
        emit commandResultReady(SessionMessages::commandResult(
            invoke.commandVerb, invoke.commandId, mutation, mutation ? QString() :
                QStringLiteral("Settings Validation has too many details to show."), {}, {}));
        return;
    }
    emit commandResultReady(SessionMessages::commandResult(
        invoke.commandVerb, invoke.commandId, true, {}, {}, *values));
}

// R-IOS-25 / R-R3-49 (parity Task 19, recordStreamVersion 1): the Spot Hub's
// Connect, Start, Stop, typed cluster commands and Clear All Spots for the
// Core's own spot sources (SpotSourceHost). None touches the radio, so none
// waits while it is on the air.
void SessionCommandDispatcher::handleSpotSources(const SessionMessage& invoke)
{
    SpotSourceHost* host = m_radioModel->spotSourceHost();
    const bool clearAll = invoke.commandVerb == "spots.clearAll";
    const bool sendCommand = invoke.commandVerb == "spots.sendCommand";
    QVariant source;
    QVariant text;
    const bool readable = clearAll
        ? invoke.arguments.isEmpty()
        : (hasExactlyArguments(invoke.arguments, sendCommand
                                   ? std::initializer_list<QByteArray>{"source", "text"}
                                   : std::initializer_list<QByteArray>{"source"})
           && findArgument(invoke.arguments, "source", &source)
           && source.typeId() == QMetaType::QString
           && (!sendCommand
               || (findArgument(invoke.arguments, "text", &text)
                   && text.typeId() == QMetaType::QString)));
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (host == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("This Core does not run spot sources."), {});
        return;
    }
    QString reason;
    bool accepted = true;
    if (clearAll) {
        host->clearAll();
    } else if (invoke.commandVerb == "spots.connect") {
        accepted = host->connectSource(source.toString(), &reason);
    } else if (invoke.commandVerb == "spots.disconnect") {
        accepted = host->disconnectSource(source.toString(), &reason);
    } else {
        accepted = host->sendCommand(source.toString(), text.toString(), &reason);
    }
    emitResult(invoke.commandVerb, invoke.commandId, accepted, reason, {});
}

// R-IOS-26 / R-R3-49 (iPhone plan Task 22, parity Task 20,
// stationFreedvVersion 1): the FreeDV Reporter dialog's Send and Clear, its
// Send QSY and the FreeDV tab's "Hide my station", for the Core's own
// FreeDV Reporter (SpotSourceHost). None touches the radio, so none waits
// while it is on the air.
void SessionCommandDispatcher::handleFreedv(const SessionMessage& invoke)
{
    SpotSourceHost* host = m_radioModel->spotSourceHost();
    QVariant text;
    QVariant callsign;
    QVariant on;
    qint64 frequencyHz = 0;
    bool readable = false;
    if (invoke.commandVerb == "freedv.setMessage") {
        readable = hasExactlyArguments(invoke.arguments, {"text"})
            && findArgument(invoke.arguments, "text", &text)
            && text.typeId() == QMetaType::QString;
    } else if (invoke.commandVerb == "freedv.sendQsy") {
        QVariant hz;
        readable = hasExactlyArguments(invoke.arguments, {"callsign", "frequencyHz"})
            && findArgument(invoke.arguments, "callsign", &callsign)
            && callsign.typeId() == QMetaType::QString
            && findArgument(invoke.arguments, "frequencyHz", &hz)
            && hz.typeId() == QMetaType::LongLong;
        frequencyHz = hz.toLongLong();
    } else {
        readable = hasExactlyArguments(invoke.arguments, {"on"})
            && findArgument(invoke.arguments, "on", &on) && on.typeId() == QMetaType::Bool;
    }
    if (!readable) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (host == nullptr || m_radioModel->freeDvReporter() == nullptr) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core does not run FreeDV Reporter."), {});
        return;
    }
    QString reason;
    bool accepted = false;
    if (invoke.commandVerb == "freedv.setMessage") {
        accepted = host->setFreedvMessage(text.toString(), &reason);
    } else if (invoke.commandVerb == "freedv.sendQsy") {
        accepted = host->sendFreedvQsy(callsign.toString(), frequencyHz, &reason);
    } else {
        accepted = host->setFreedvHidden(on.toBool(), &reason);
    }
    emitResult(invoke.commandVerb, invoke.commandId, accepted, reason, {});
}

// R-DV-14 (stationHamdvVersion 1): the HamDV tab's Start, Stop, Auto-Start
// and Save. None touches the radio, so none waits while it is on the air.
void SessionCommandDispatcher::handleHamdv(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    QVariant value;
    bool readable = false;
    if (verb == "hamdv.setAutoStart") {
        readable = hasExactlyArguments(invoke.arguments, {"on"})
            && findArgument(invoke.arguments, "on", &value) && value.typeId() == QMetaType::Bool;
    } else if (verb == "hamdv.setMessage") {
        readable = hasExactlyArguments(invoke.arguments, {"text"})
            && findArgument(invoke.arguments, "text", &value)
            && value.typeId() == QMetaType::QString;
    } else {
        readable = invoke.arguments.isEmpty();
    }
    if (!readable) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    SpotSourceHost* host = m_radioModel->spotSourceHost();
    QString reason = QStringLiteral("The Core does not run the HamDV map.");
    bool accepted = false;
    if (host != nullptr && host->runsHamdv()) {
        reason.clear();
        accepted = verb == "hamdv.start"      ? host->startHamdv(&reason)
            : verb == "hamdv.stop"            ? host->stopHamdv(&reason)
            : verb == "hamdv.setAutoStart"    ? host->setHamdvAutoStart(value.toBool(), &reason)
                                              : host->setHamdvMessage(value.toString(), &reason);
    }
    emitResult(verb, invoke.commandId, accepted, reason, {});
}

// Roundtable plan Task 11 (stationRoundtableVersion 1): each roundtable.*
// verb's arguments, of the kinds its row lists, and nothing else; then the
// station server answers it for the asking connection.
void SessionCommandDispatcher::handleRoundtable(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const auto texts = [&invoke](std::initializer_list<QByteArray> names) {
        if (!hasExactlyArguments(invoke.arguments, names)) {
            return false;
        }
        QString value;
        for (const QByteArray& name : names) {
            if (!findUtf8Argument(invoke.arguments, name, &value)) {
                return false;
            }
        }
        return true;
    };
    bool readable = false;
    bool flag = false;
    if (verb == "roundtable.postAt" || verb == "roundtable.readAt" || verb == "roundtable.unreadAt") {
        QVariant hz;
        QString family;
        const bool post = verb == "roundtable.postAt";
        readable = (post ? hasExactlyArguments(invoke.arguments, {"sliceId", "hz", "family", "text", "clientId"})
                         : hasExactlyArguments(invoke.arguments, {"hz", "family"}))
            && hasWireKind(invoke.arguments, "hz", MirrorWireKind::Int64)
            && findArgument(invoke.arguments, "hz", &hz) && hz.typeId() == QMetaType::LongLong
            && hz.toLongLong() > 0 && findUtf8Argument(invoke.arguments, "family", &family);
        if (post) {
            int sliceId = -1;
            QString text, clientId;
            readable = readable && findIntArgument(invoke.arguments, "sliceId", &sliceId) == ArgumentStatus::Ok
                && sliceId >= 0 && sliceId <= 255
                && findUtf8Argument(invoke.arguments, "text", &text)
                && findUtf8Argument(invoke.arguments, "clientId", &clientId);
        }
    } else if (verb == "roundtable.history") {
        QString ids;
        readable = texts({"ids"}) && findUtf8Argument(invoke.arguments, "ids", &ids)
            && RoundtableWire::decodeHistoryIds(ids).ok;
    } else if (verb == "roundtable.post") {
        readable = texts({"roomId", "text", "clientId"});
    } else if (verb == "roundtable.delete") {
        readable = texts({"messageId"});
    } else if (verb == "roundtable.name") {
        readable = texts({"turnId", "name"});
    } else if (verb == "roundtable.report") {
        readable = texts({"kind", "target", "reason"});
    } else if (verb == "roundtable.read" || verb == "roundtable.unread") {
        readable = texts({"roomId"});
    } else if (verb == "roundtable.mute" || verb == "roundtable.unmute") {
        readable = texts({"callsign"});
    } else if (verb == "roundtable.deleteArchive") {
        readable = texts({"confirm"});
    } else if (verb == "roundtable.setHidden") {
        readable = hasExactlyArguments(invoke.arguments, {"hidden"})
            && findBoolArgument(invoke.arguments, "hidden", &flag);
    } else if (verb == "roundtable.answerFirstRun") {
        readable = hasExactlyArguments(invoke.arguments, {"live"})
            && findBoolArgument(invoke.arguments, "live", &flag);
    } else if (verb == "roundtable.markMentionRead") {
        QVariant raw;
        readable = hasExactlyArguments(invoke.arguments, {"upToMs"})
            && hasWireKind(invoke.arguments, "upToMs", MirrorWireKind::Int64)
            && findArgument(invoke.arguments, "upToMs", &raw)
            && raw.typeId() == QMetaType::LongLong;
    } else if (verb == "roundtable.webSignIn") {
        readable = invoke.arguments.isEmpty();
    }
    if (!readable) {
        emitResult(verb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    if (m_roundtableAccess && m_roundtableAccess(invoke)) {
        return;
    }
    emitResult(verb, invoke.commandId, false,
               QStringLiteral("This Core does not run Roundtable."), {});
}

// R-R3-46 (parity Task 14, radioHardwareVersion 7): Pin Control on HL2
// Options from a remote window: one of the Core's I/O board outputs on or
// off (RadioModel::setIoBoardOutput), read back into `ioBoard` outputs.
// Refused while the radio is on the air.
void SessionCommandDispatcher::handleSetIoBoardOutput(const SessionMessage& invoke)
{
    int pin = 0;
    QVariant on;
    if (!hasExactlyArguments(invoke.arguments, { "pin", "on" })
        || findIntArgument(invoke.arguments, "pin", &pin) != ArgumentStatus::Ok
        || !findArgument(invoke.arguments, "on", &on) || on.typeId() != QMetaType::Bool) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    bool accepted = false;
    QString refusal;
    m_radioModel->setIoBoardOutput(pin, on.toBool(),
                                   [&accepted, &refusal](bool ok, qint64, const QString& reason) {
                                       accepted = ok;
                                       refusal = reason;
                                   });
    emitResult(invoke.commandVerb, invoke.commandId, accepted, refusal, {});
}

// Level Cal (radioHardwareVersion 12): a remote window's Setup > Hardware >
// Calibration Reset, the call a local window's Reset makes
// (RadioModel::resetLevelCalibration, Thetis ResetLevelCalibration,
// console.cs:46868-46886 [v2.10.3.15]). Thetis has no MOX check there, so
// it is taken on the air too. The removed keys reach every window as
// settings.value with no entry.
void SessionCommandDispatcher::handleResetLevelCalibration(const SessionMessage& invoke)
{
    if (!invoke.arguments.isEmpty()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    m_radioModel->resetLevelCalibration();
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// Level Cal (radioHardwareVersion 12): a remote window's Setup > Hardware >
// Calibration Start, the call a local window makes
// (RadioModel::requestStartLevelCalibration): the Core runs Thetis
// CalibrateLevel (console.cs:9856-10232 [v2.10.3.15]) on the slice named.
// StationServer has already refused a window signed in with the pairing
// token and a radio on the air. The run's own refusals come back as the
// result; its progress reaches the window as the levelCal* properties.
void SessionCommandDispatcher::handleStartLevelCalibration(const SessionMessage& invoke)
{
    double levelDbm = 0.0;
    double frequencyHz = 0.0;
    int sliceId = -1;
    if (!hasExactlyArguments(invoke.arguments, {"levelDbm", "frequencyHz", "sliceId"})
        || !findFiniteDoubleArgument(invoke.arguments, "levelDbm", &levelDbm)
        || !findFiniteDoubleArgument(invoke.arguments, "frequencyHz", &frequencyHz)
        || findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    // A named slice was checked in refusedForAnotherDevice. No slice named
    // (-1) means the Core's active slice, which may be another device's:
    // a device calibrates it only when it may change it.
    if (sliceId < 0 && !m_requester.isEmpty() && m_sliceAccess) {
        const SliceModel* active = m_radioModel->activeSlice();
        const QString reason =
            active != nullptr ? m_sliceAccess(m_requester, active->sliceIndex()) : QString();
        if (!reason.isEmpty()) {
            emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
            return;
        }
    }
    const QString refusal = m_radioModel->requestStartLevelCalibration(
        static_cast<float>(levelDbm), frequencyHz, sliceId);
    emitResult(invoke.commandVerb, invoke.commandId, refusal.isEmpty(), refusal, {});
}

// Zero beat: the Core's ZeroBeatService on a slice. The answer says whether
// the search started; the dial or RIT move, when a peak is found, reaches
// the window as the slice's own properties. Thetis does nothing visible
// when its search fails, and nor does this.
void SessionCommandDispatcher::handleZeroBeat(const SessionMessage& invoke)
{
    int sliceId = -1;
    if (!hasExactlyArguments(invoke.arguments, {"sliceId"})
        || findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    // A named slice was checked in refusedForAnotherDevice. -1 is the Core's
    // active slice, which may be another device's (as startLevelCalibration).
    if (sliceId < 0 && !m_requester.isEmpty() && m_sliceAccess) {
        const SliceModel* active = m_radioModel->activeSlice();
        const QString reason =
            active != nullptr ? m_sliceAccess(m_requester, active->sliceIndex()) : QString();
        if (!reason.isEmpty()) {
            emitResult(invoke.commandVerb, invoke.commandId, false, reason, {});
            return;
        }
    }
    const QString refusal = m_radioModel->requestZeroBeat(sliceId);
    emitResult(invoke.commandVerb, invoke.commandId, refusal.isEmpty(), refusal, {});
}

// Receive plugins phase 2: a slice's plugin on the Core. A device chooses
// only from what the Core found (its id), so no file name comes from the
// link. The answer says the change was taken; the plugin, its controls and
// a load's outcome arrive as the rxPlugins object.
void SessionCommandDispatcher::handleRxPlugins(const SessionMessage& invoke)
{
    const QByteArray& verb = invoke.commandVerb;
    const auto refuse = [&](const QString& reason) {
        emitResult(verb, invoke.commandId, false, reason, {});
    };
    const auto accept = [&]() {
        emitResult(verb, invoke.commandId, true, QString(), {QByteArrayLiteral("rxPlugins")});
    };
    const QString unread = QStringLiteral("The Core could not read this request.");
    RxPluginController* const plugins = m_radioModel->rxPlugins();
    PluginListSource* const list = plugins != nullptr ? plugins->pluginList() : nullptr;
    if (list == nullptr || !plugins->cannotRunReason().isEmpty()) {
        refuse(QStringLiteral("Plugins are not part of this Core."));
        return;
    }

    if (verb == "rxPlugins.scan") {
        bool force = false;
        if (!hasExactlyArguments(invoke.arguments, {"force"})
            || !findBoolArgument(invoke.arguments, "force", &force)) {
            refuse(unread);
            return;
        }
        list->startScan(force);
        accept();
        return;
    }

    int sliceId = -1;
    if (findIntArgument(invoke.arguments, "sliceId", &sliceId) != ArgumentStatus::Ok) {
        refuse(unread);
        return;
    }
    SliceModel* const slice = m_radioModel->sliceById(sliceId);
    const QString noSlice = QStringLiteral("The slice for this plugin is not open.");

    if (verb == "rxPlugins.choose") {
        QString identifier;
        if (!hasExactlyArguments(invoke.arguments, {"sliceId", "identifier"})
            || !findUtf8Argument(invoke.arguments, "identifier", &identifier)) {
            refuse(unread);
            return;
        }
        if (slice == nullptr) {
            refuse(noSlice);
            return;
        }
        if (m_radioModel->isTransmitting()) {
            // Starting a plugin holds the Core for up to half a minute.
            refuse(QStringLiteral("The radio is transmitting. Choose the plugin when it stops."));
            return;
        }
        const QVector<PluginDescriptor> found = list->plugins();
        const auto chosen = std::find_if(found.cbegin(), found.cend(),
                                         [&identifier](const PluginDescriptor& d) {
            return d.identifier == identifier;
        });
        if (chosen == found.cend()) {
            refuse(QStringLiteral("This plugin is not installed on the computer running the Core."));
            return;
        }
        accept();   // before the load, which starts later and holds the Core
        plugins->choose(slice, *chosen);
        return;
    }
    if (verb == "rxPlugins.clear") {
        if (!hasExactlyArguments(invoke.arguments, {"sliceId"})) {
            refuse(unread);
            return;
        }
        if (slice == nullptr) {
            refuse(noSlice);
            return;
        }
        plugins->clear(slice);
        accept();
        return;
    }
    if (verb == "rxPlugins.setOn") {
        bool on = false;
        if (!hasExactlyArguments(invoke.arguments, {"sliceId", "on"})
            || !findBoolArgument(invoke.arguments, "on", &on)) {
            refuse(unread);
            return;
        }
        if (slice == nullptr) {
            refuse(noSlice);
            return;
        }
        if (slice->rxPluginId().isEmpty()) {
            refuse(QStringLiteral("Choose a plugin for this slice first."));
            return;
        }
        plugins->setOn(slice, on);
        accept();
        return;
    }

    // rxPlugins.setParameter
    qint64 parameterId = -1;
    double value = 0.0;
    QVariant rawId;
    if (!hasExactlyArguments(invoke.arguments, {"sliceId", "parameterId", "value"})
        || !hasWireKind(invoke.arguments, "parameterId", MirrorWireKind::Int64)
        || !findArgument(invoke.arguments, "parameterId", &rawId)
        || !findFiniteDoubleArgument(invoke.arguments, "value", &value)) {
        refuse(unread);
        return;
    }
    parameterId = rawId.toLongLong();
    if (parameterId < 0 || parameterId > std::numeric_limits<quint32>::max()
        || value < 0.0 || value > 1.0) {
        refuse(unread);
        return;
    }
    if (slice == nullptr) {
        refuse(noSlice);
        return;
    }
    // Only the controls the window was shown: never a hidden one.
    const QVector<PluginControl> controls = plugins->controls(slice);
    const bool offered = std::any_of(controls.cbegin(), controls.cend(),
                                     [parameterId](const PluginControl& c) {
        return static_cast<qint64>(c.parameter.id) == parameterId;
    });
    if (!offered) {
        refuse(QStringLiteral("The plugin does not have this control now."));
        return;
    }
    plugins->setParameter(slice, static_cast<quint32>(parameterId), static_cast<float>(value));
    accept();
}

// Level Cal: Cancel, Thetis closing the progress window. It only stops a
// run, so any window may send it; with nothing running it does nothing.
void SessionCommandDispatcher::handleCancelLevelCalibration(const SessionMessage& invoke)
{
    if (!invoke.arguments.isEmpty()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    m_radioModel->requestCancelLevelCalibration();
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

// Parity ruling C4 (radioHardwareVersion 8): a remote window's Setup >
// Hardware > Radio Info sample rate, the change a local window makes
// (RadioModel::setSampleRateLiveAsync): every receiver and the radio's own
// rate, which new receivers take. StationServer has already refused a
// window signed in with the pairing token and a radio on the air, and the
// confirm step has asked the other devices. Like requestSliceSampleRate it
// runs on a later turn, and answers when the change has finished, naming
// the slices whose rate moved.
void SessionCommandDispatcher::handleSetRadioSampleRate(const SessionMessage& invoke)
{
    int rateHz = 0;
    if (!hasExactlyArguments(invoke.arguments, { "rateHz" })
        || findIntArgument(invoke.arguments, "rateHz", &rateHz) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    const QVector<int> allowed = m_radioModel->allowedStreamSampleRates();
    if (allowed.isEmpty()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The radio is not connected, so its sample rate cannot change."),
                   {});
        return;
    }
    if (!allowed.contains(rateHz)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("This radio cannot run at that sample rate."), {});
        return;
    }
    const QByteArray verb = invoke.commandVerb;
    const quint32 commandId = invoke.commandId;
    const QString owner = m_sessionOwner;
    const QPointer<SessionCommandDispatcher> self(this);
    const QPointer<RadioModel> radioModel(m_radioModel);
    QMetaObject::invokeMethod(
        m_radioModel,
        [self, radioModel, verb, commandId, rateHz, owner]() {
            if (self.isNull() || radioModel.isNull()) {
                return;
            }
            QHash<int, int> before;
            for (SliceModel* slice : radioModel->slices()) {
                if (slice != nullptr) {
                    before.insert(slice->sliceIndex(), slice->sampleRateHz());
                }
            }
            radioModel->changeRadioSampleRate(
                rateHz, [self, radioModel, verb, commandId, owner, before](bool ok) {
                    if (self.isNull() || radioModel.isNull()) {
                        return;
                    }
                    if (!ok) {
                        self->emitResultAs(owner, SessionMessages::commandResult(
                            verb, commandId, false,
                            QStringLiteral("The sample rate did not change. Try again."), {}));
                        return;
                    }
                    QList<QByteArray> affected;
                    for (SliceModel* slice : radioModel->slices()) {
                        if (slice != nullptr
                            && before.value(slice->sliceIndex(), -1) != slice->sampleRateHz()) {
                            affected.append(ObjectRegistry::keyForSlice(slice->sliceIndex()));
                        }
                    }
                    self->emitResultAs(owner, SessionMessages::commandResult(
                        verb, commandId, true, QString(), affected));
                });
        },
        Qt::QueuedConnection);
}

// R-R3-46 / R-R3-21 (radioHardwareVersion 4): one receive filter chain's
// filter policy from a remote window's filter policy dialog. The Core makes
// the call its own dialog's Apply makes (AlexController::setBpfMode, through
// its AlexAntennaFacade), saves it for its radio and publishes the chain's
// state (rxFilter<N>Mode) to every window. The policy picks the receive
// band-pass filter only, so a receive-only Core applies it too.
void SessionCommandDispatcher::handleSetAlexBpfMode(const SessionMessage& invoke)
{
    int chain = 0;
    int mode = 0;
    if (!hasExactlyArguments(invoke.arguments, { "chain", "mode" })
        || findIntArgument(invoke.arguments, "chain", &chain) != ArgumentStatus::Ok
        || findIntArgument(invoke.arguments, "mode", &mode) != ArgumentStatus::Ok) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }
    AlexAntennaFacade* const alex = m_radioModel->alexAntennaFacade();
    if (alex == nullptr || !alex->isBound()) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core has no filter settings ready."), {});
        return;
    }
    const QString reason = alex->setBpfModeForChain(chain, mode);
    emitResult(invoke.commandVerb, invoke.commandId, reason.isEmpty(), reason, {});
}

void SessionCommandDispatcher::handleSetFourO3AEnabled(const SessionMessage& invoke)
{
    QVariant enabled;
    if (!hasExactlyArguments(invoke.arguments, { "enabled" })
        || !findArgument(invoke.arguments, "enabled", &enabled)
        || enabled.typeId() != QMetaType::Bool) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   QStringLiteral("The Core could not read this request."), {});
        return;
    }

    QString reason;
    if (!m_radioModel->setFourO3AEnabledForStation(enabled.toBool(), &reason)) {
        emitResult(invoke.commandVerb, invoke.commandId, false,
                   reason.isEmpty() ? QStringLiteral("The Core did not turn 4O3A on or off.") : reason, {});
        return;
    }
    emitResult(invoke.commandVerb, invoke.commandId, true, QString(), {});
}

} // namespace NereusSDR
