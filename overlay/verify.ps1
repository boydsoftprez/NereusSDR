# Guard the WD5Y overlay against silent loss during upstream merges.
#
#   powershell -ExecutionPolicy Bypass -File overlay\verify.ps1
#
# Exits non-zero when a protected WD5Y item is missing from the tree or from
# the exported overlay patches.
[CmdletBinding()]
param()

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot
$failures = New-Object System.Collections.Generic.List[string]
$checks = 0

function Check-Contains([string]$path, [string]$needle, [string]$what) {
    $script:checks++
    $full = Join-Path $root $path
    if (-not (Test-Path $full)) {
        $script:failures.Add("$what`: missing file $path")
        return
    }
    if (-not (Select-String -Path $full -SimpleMatch -Pattern $needle -Quiet)) {
        $script:failures.Add("$what`: '$needle' not found in $path")
    }
}

function Check-Exists([string]$path, [string]$what) {
    $script:checks++
    if (-not (Test-Path (Join-Path $root $path))) {
        $script:failures.Add("$what`: missing $path")
    }
}

# --- PA Gain settings (groups 0011 / 0009 / 0006 / 0015) -------------------
Check-Contains "src/gui/setup/PaSetupPages.cpp" "Auto-Calibrate Sequence" "PA Gain Auto-Calibrate"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "m_autoCalPanel" "PA Gain Auto-Calibrate panel"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "m_autoCalTuneButton" "PA Gain TUNE keying"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "m_autoCalTargetWatts" "PA Gain target watts"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "onAutoCalWatchdog" "PA Gain watchdog"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "openLinearizationPopup" "PA Band Linearization popup"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "refreshAdjustTargets" "per-band watt targets"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "m_linearPointButtons" "wattage point buttons"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "selectLinearPoint" "wattage point selection"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "applyAutoCalGain" "Auto-Calibrate gain apply"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "PaAutoCal/PowerSource" "Auto-Calibrate power source"
Check-Contains "src/gui/setup/PaSetupPages.cpp" "setTunePowerForBand" "RF/Tune Power drive during calibration"
Check-Contains "src/core/CalibrationController.cpp" "m_loaded" "CalibrationController loaded guard"
Check-Contains "src/gui/applets/TxPowerSection.cpp" "LimitSlider" "RF/Tune Power LimitSlider"
Check-Exists "src/gui/widgets/LimitSlider.cpp" "LimitSlider widget"

# --- WaveNode / HF-Auto -----------------------------------------------------
Check-Exists "src/gui/applets/WaveNodeApplet.cpp" "WaveNode native applet"
Check-Exists "src/gui/applets/HfAutoApplet.cpp" "HF-Auto native applet"
Check-Exists "src/gui/HelperApps.cpp" "helper supervision"
Check-Exists "src/gui/HfAutoMmio.cpp" "HF-Auto MMIO client"
Check-Exists "src/gui/containers/HfAutoControls.cpp" "HF-Auto controls"
Check-Contains "src/gui/instruments/HelperContent.cpp" "helper.wavenode_spectrum" "WaveNode Output Spectrum"
Check-Contains "src/gui/MainWindow.cpp" "sendHfAutoStartupFrequency" "HF-Auto startup frequency"
Check-Contains "src/gui/MainWindow.cpp" "Helpers/HfAutoFollow" "HF-Auto follow switch"

# --- WaveNode SWR Protect test (WD5Y overlay) -------------------------------
Check-Exists "src/gui/applets/WaveNodeSwrTest.h" "WaveNode SWR test interface"
Check-Contains "src/gui/applets/WaveNodeSwrTest.h" "WaveNodeSwrTest" "WaveNode SWR test namespace"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "setLocalOverride" "WaveNode SWR test local override"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "SWR TRIPPED" "WaveNode SWR test fault text"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "outboundQueued" "SWRRESET clears the test"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "Reset SWR Test" "WaveNode right-click SWR reset"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "containerWaveNodeSwrTest" "Container Settings SWR test button"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "containerWaveNodeSwrTestStatus" "Container Settings SWR test status"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "refreshWaveNodeSwrTest" "Container Settings SWR test refresh"
Check-Contains "src/gui/containers/ContainerWidget.cpp" "WaveNodeSwrTest::start" "Container menu SWR test action"
Check-Contains "src/core/mmio/MmioEndpoint.cpp" "setLocalOverride" "MMIO local override support"
Check-Contains "src/core/mmio/ExternalVariableEngine.cpp" "outboundQueued" "MMIO outbound command notice"

# --- Anvelina Exciter TX protect (WD5Y overlay) ------------------------------
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "containerWaveNodeExciterTxProtect" "Container Settings Anvelina protect checkbox"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "containerWaveNodeExciterTuneBypass" "Container Settings Anvelina TUNE bypass checkbox"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "Helpers/WaveNodeAnvelinaTxProtect" "Anvelina protect setting key"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "Helpers/WaveNodeAnvelinaTuneBypass" "Anvelina TUNE bypass setting key"
Check-Contains "src/models/RadioModel.cpp" "updateWaveNodeExciterProtect" "RadioModel Anvelina protect interlock"
Check-Contains "src/models/RadioModel.cpp" "waveNodeSwrProtectEngaged" "RadioModel Zjjg SWR trip reader"
Check-Contains "src/models/RadioModel.cpp" "m_waveNodeTuneEntry" "RadioModel TUNE bypass entry"
Check-Contains "src/models/RadioModel.cpp" "setWaveNodeExciterBlocked" "RadioModel exciter block apply"
Check-Contains "src/core/MoxController.cpp" "setWaveNodeExciterBlocked" "MoxController exciter gate"
Check-Contains "src/core/MoxController.h" "m_waveNodeExciterBlocked" "MoxController exciter block field"

# --- WaveNode per-item fit / Arrange (WD5Y overlay) --------------------------
Check-Contains "src/gui/meters/TextOverlayItem.h" "setFitTextToItem" "TextOverlay per-item fit setter"
Check-Contains "src/gui/meters/TextOverlayItem.h" "m_fitTextToItem" "TextOverlay per-item fit field"
Check-Contains "src/gui/meters/TextOverlayItem.cpp" "fitSwapFont" "TextOverlay fit-to-item font"
Check-Contains "src/gui/meters/TextOverlayItem.cpp" "m_fitTextToItem" "TextOverlay fit-to-item paint branch"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "setFitTextToItem(true)" "WaveNode face per-item fit"

# --- Container width anchor (WD5Y overlay) -----------------------------------
Check-Contains "src/gui/containers/ContainerWidget.h" "setAnchorWidthPx" "container width anchor setter"
Check-Contains "src/gui/containers/ContainerWidget.h" "m_anchorWidthPx" "container width anchor field"
Check-Contains "src/gui/containers/ContainerWidget.cpp" "Anchor width (fixed)" "container menu width anchor"
Check-Contains "src/gui/containers/ContainerWidget.cpp" "applyWidthSizing" "container width anchor sizing"
Check-Contains "src/gui/containers/ContainerManager.cpp" "anchorWidthPx" "container width anchor persistence"
Check-Contains "src/gui/containers/ContainerManager.cpp" "widthAnchorRequested" "container width anchor wiring"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "containerAnchorWidth" "Container Settings width anchor"
Check-Contains "src/gui/containers/ContainerWidget.cpp" "setWidthAnchorAlongGroup" "horizontal group width anchor"
Check-Contains "src/gui/containers/ContainerWidget.cpp" "Anchor widths of all pallets" "group anchor-all menu action"
Check-Contains "src/gui/containers/ContainerManager.cpp" "setGroupWidthAnchored" "group anchor-all apply"
Check-Contains "src/gui/containers/GroupContainerHost.cpp" "isAnchoredChild" "group splitter honours anchored children"

# --- WaveNode add / delete items (WD5Y overlay) ------------------------------
Check-Exists "src/gui/applets/WaveNodeItemsDialog.h" "WaveNode items dialog header"
Check-Exists "src/gui/applets/WaveNodeItemsDialog.cpp" "WaveNode items dialog source"
Check-Contains "src/gui/applets/WaveNodeItemsDialog.cpp" "waveNodeItemsCatalog" "WaveNode item catalog list"
Check-Contains "src/gui/applets/WaveNodeItemsDialog.cpp" "waveNodeItemsMmio" "WaveNode MMIO value list"
Check-Contains "src/gui/applets/WaveNodeItemsDialog.cpp" "WAVENODEREADOUT" "WaveNode reading item creation"
Check-Contains "src/gui/applets/WaveNodeItemsDialog.cpp" "WAVENODEROUND" "WaveNode round meter item creation"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "addFaceEntry" "WaveNode add face item"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "removeFaceEntry" "WaveNode delete face item"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "Add, edit or delete items" "WaveNode items menu action"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "WAVENODEFACE" "WaveNode face option entry"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "readoutsDismissed" "WaveNode deleted readout stays deleted"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "Delete selected item" "WaveNode delete selected item"
Check-Contains "src/gui/containers/ContainerWidget.cpp" "waveNodeItemsRequested" "container menu items action"
Check-Contains "src/gui/containers/ContainerManager.cpp" "showItemsDialog" "container menu opens items window"
Check-Contains "CMakeLists.txt" "WaveNodeItemsDialog.cpp" "WaveNode items dialog in build"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "waveNodeTempPlaced" "placed temperature item marker"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "temperatureItemPlaced" "placed temperature item keeps its rectangle"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "temperatureCelsiusTwin" "temperature C/F twin mapping"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "temperatureTwinName" "temperature twin follows placed item"

# --- VFO / CPU / GPU --------------------------------------------------------
Check-Contains "src/gui/widgets/VfoWidget.cpp" "FrequencyDigitsLabel" "VFO per-digit toggle"
Check-Contains "src/gui/widgets/VfoWidget.cpp" "followWheelDigit" "VFO wheel-digit follow"
Check-Contains "src/gui/widgets/VfoWidget.cpp" "muteChanged" "VFO mute/audio icon"
Check-Contains "src/gui/MainWindow.cpp" "readGpuPercent" "GPU usage readout"
Check-Contains "src/gui/widgets/SystemTile.cpp" "setGpuPercent" "GPU tile row"
Check-Exists "src/gui/SystemUsageDialog.cpp" "process CPU/GPU usage window"
Check-Exists "src/core/platform/HybridCpu.cpp" "Intel P-core support"

# --- EQ / CFC / guards / Power Hold ----------------------------------------
Check-Contains "src/gui/applets/RxEqDialog.cpp" "setSpectrumSamples" "RX EQ live waveform"
Check-Contains "src/gui/applets/TxEqDialog.cpp" "setSpectrumSamples" "TX EQ live waveform"
Check-Contains "src/gui/applets/RxEqDialog.cpp" "Audio/RxEq/ShowAudio" "RX EQ waveform toggle persistence"
Check-Contains "src/gui/applets/TxEqDialog.cpp" "Audio/TxEq/ShowAudio" "TX EQ waveform toggle persistence"
Check-Contains "src/gui/applets/TxCfcDialog.cpp" "cfc/showAudio" "CFC waveform toggle persistence"
Check-Contains "src/core/RxChannel.cpp" "RXAGetaSipF" "RX waveform tap is the post-EQ siphon"
Check-Contains "src/core/TxChannel.cpp" "TXAGetaSipF" "TX waveform tap is the post-CFC siphon"
Check-Contains "src/gui/applets/TxEqDialog.cpp" "FollowSnapshot" "EQ follow snapshot"
Check-Contains "src/gui/applets/TxCfcDialog.cpp" "TxWaveformStrip" "CFC waveform strip"
Check-Contains "src/gui/applets/RxApplet.cpp" "pollRxEqMeters" "RX EQ guards/badges"
Check-Contains "src/gui/applets/RxApplet.cpp" "m_rxEqBadgeRow->isHidden()" "RX guards poll while applet hidden by a tab"
Check-Contains "src/core/TxChannel.cpp" "stageGuardTrimDb" "TX stage guard"
Check-Contains "src/core/TxChannel.cpp" "pollStageGuards" "TX stage guard poll"
Check-Contains "src/gui/applets/TxApplet.cpp" "pollStageGuards" "TX stage guard poll call"
Check-Contains "src/gui/applets/AudioChainDialog.cpp" "refreshStageGuardGroup" "Audio Chain stage guard rows"
Check-Contains "src/models/RadioModel.cpp" "setRxPanelGuardTrimDb" "RX panel guard trim apply"
Check-Exists "src/core/StageGuard.cpp" "StageGuard core"
Check-Exists "src/core/PowerServo.cpp" "Power Hold servo"

# --- Text and text box items (2026-12-19) ----------------------------------
Check-Contains "src/gui/applets/WaveNodeItemsDialog.cpp" "Text box" "WaveNode Text box catalog item"
Check-Contains "src/gui/applets/WaveNodeItemsDialog.cpp" "waveNodeItemsEdit" "WaveNode edit selected text/box button"
Check-Contains "src/gui/applets/WaveNodeItemsDialog.cpp" "setTextOverlayBox" "WaveNode text/box style helper"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "editFaceEntryText" "WaveNode text/box editor entry point"
Check-Contains "src/gui/applets/WaveNodeApplet.cpp" "waveNodeTextBoxCheck" "WaveNode background box toggle"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "Text box" "Container Add Text box menu"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "styleOverlay" "Container Text/Text box preset"
Check-Contains "src/gui/containers/ContainerContentHost.cpp" "Edit text / box" "Container quick text/box edit action"

# --- PA voltage/current display smoothing (2026-12-18) ----------------------
Check-Exists "src/core/PaReadingSmoother.h" "PA reading smoother header"
Check-Contains "src/models/RadioModel.cpp" "m_paVoltsSmoother" "PA voltage smoothing state"
Check-Contains "src/models/RadioModel.cpp" "m_paCurrentSmoother" "PA current smoothing state"
Check-Contains "src/models/RadioModel.cpp" "paVoltsChanged" "PA voltage change announcement"
Check-Contains "src/models/RadioModel.cpp" "m_paCurrentSmoother.reset()" "PA current smoother calibration reset"
Check-Contains "src/gui/MainWindow.cpp" "paTileRefreshTimer" "PA tile 10 Hz refresh pacing"
Check-Exists "tests/tst_pa_reading_smoother.cpp" "PA reading smoothing tests"

# --- Anvelina Pro 3 DX open collector outputs (DX OUT 7..10) ----------------
Check-Exists "src/core/AnvelinaDxOutputs.cpp" "Anvelina DX outputs model"
Check-Exists "src/core/AnvelinaDxOutputs.h" "Anvelina DX outputs header"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "Anvelina DX Outputs" "Anvelina DX Outputs group"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "DX OUT %1" "DX OUT 7..10 checkboxes"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "HPSDRModel::ANVELINAPRO3" "Anvelina DX group only on Anvelina Pro 3"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "m_dxAllOn" "Anvelina DX All on"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "m_dxAllOff" "Anvelina DX All off"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "m_dxReason" "Anvelina DX stopped note"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "Yury (EU2AV)" "Anvelina DX credit Yury"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "Aivars" "Anvelina DX credit Aivars"
Check-Contains "src/core/AnvelinaDxOutputs.cpp" "hardware/%1/oc/dx/out%2/%3" "Anvelina DX persistence keys"
Check-Contains "src/core/AnvelinaDxOutputs.cpp" "wireByte" "Anvelina DX wire byte"
Check-Contains "src/core/codec/CodecContext.h" "kDxWireMask = 0x1E" "Anvelina DX wire mask bits 1..4"
Check-Contains "src/core/codec/P2CodecOrionMkII.cpp" "buf[1397]" "Anvelina DX P2 byte 1397"
Check-Contains "src/core/codec/P1CodecAnvelinaPro3.cpp" "bank == 17" "Anvelina DX P1 bank 17"
Check-Contains "src/gui/setup/HardwarePage.cpp" "setDxOutputsAvailable" "Anvelina DX remote availability gate"
Check-Contains "src/core/OcMatrix.h" "dxMaskFor" "Anvelina DX extended P8..P11 matrix mask"
Check-Contains "src/core/OcMatrix.cpp" "dxMaskFor" "Anvelina DX extended P8..P11 matrix mask implementation"
Check-Contains "src/core/AnvelinaDxOutputs.h" "ExtendedPins" "Anvelina DX / extended P8..P11 mode"
Check-Contains "src/core/AnvelinaDxOutputs.cpp" "oc/dx/mode" "Anvelina DX mode persistence"
Check-Contains "src/core/RadioConnection.h" "setOcExtrasExtended" "Anvelina DX mode reaches the connection"
Check-Contains "src/core/P2RadioConnection.cpp" "composedOcExtrasByte" "Anvelina DX composed byte on P2"
Check-Contains "src/core/P1RadioConnection.cpp" "dxMaskFor" "Anvelina DX extended pins on P1"
Check-Contains "src/models/RadioModel.h" "bandOutputsExtras" "Anvelina DX live composed byte report"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "ocAnvelinaDxModeExtended" "Anvelina DX mode button"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "Extended OC pins" "Anvelina extended P8..P11 mode label"
Check-Contains "src/gui/setup/hardware/OcOutputsTab.cpp" "setAnvelinaDxPinsVisible" "Anvelina mode rearranges the OC tabs"
Check-Contains "src/gui/setup/hardware/OcOutputsHfTab.cpp" "setAnvelinaDxPinsVisible" "HF P8..P11 visibility"
Check-Contains "src/gui/setup/hardware/OcOutputsSwlTab.cpp" "setAnvelinaDxPinsVisible" "SWL P8..P11 visibility"
Check-Contains "src/gui/setup/hardware/OcOutputsHfTab.cpp" "setCurrentOcExtras" "Live OC state includes P8..P11"
Check-Contains "src/core/P2RadioConnection.cpp" "publishBandOutputExtras" "P2 reports composed DX byte for live LEDs"

# --- Containers / chrome / startup / scripts --------------------------------
Check-Contains "src/gui/containers/EdgeDockStrip.cpp" "setStripResizeLocked" "strip divider lock"
Check-Contains "src/gui/containers/ContainerManager.cpp" "setAllItemLocks" "universal item locks"
Check-Contains "src/gui/containers/ContainerManager.cpp" "setStripResizeLocked" "strip resize lock"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "containerSetMin" "container minimum set"
Check-Contains "src/gui/MainWindow.cpp" "Lock containers + items" "lock menu"
Check-Contains "src/gui/MainWindow.cpp" "m_actHelperWaveNode" "Helpers menu"
Check-Contains "src/gui/setup/StationHelperOptions.cpp" "Run at NereusSDR start" "start/exit script options"
Check-Contains "src/gui/ScriptRunner.cpp" "runStartScript" "ScriptRunner start script"
Check-Contains "src/models/RadioModel.cpp" "m_txAudioCheckMuteSaved" "TX/N RX mute model"
Check-Contains "src/gui/MainWindow.cpp" "scheduleAutoConnectRetry" "auto-connect retry"
Check-Contains "src/models/RadioModel.cpp" "withDiscoveredWireFacts" "Anvelina wire facts"

# --- 2026.12.20 release version and packaging ------------------------------
Check-Contains "CMakeLists.txt" "VERSION 2026.12.20" "CMake project version 2026.12.20"
Check-Contains "CMakeLists.txt" "2026.12.20-wd5y" "Display version 2026.12.20-wd5y"
Check-Contains "packaging/windows/build-msi.ps1" '"2026.12.20"' "MSI release version 2026.12.20"
Check-Contains "packaging/windows/build-msi.ps1" '"1.12.20.0"' "MSI product version 1.12.20.0"
Check-Contains "packaging/windows/build-msi.ps1" "RELEASE-2026.12.20-wd5y.md" "MSI docs stage 2026.12.20 release note"
Check-Contains "packaging/windows/build-portable.ps1" '"2026.12.20"' "Portable release version 2026.12.20"
Check-Contains "RELEASE-2026.12.20-wd5y.md" "WDSP 2.2.0" "2026.12.20 release note WDSP 2.2.0 upgrade"
Check-Contains "RELEASE-2026.12.20-wd5y.md" "Adaptive/Automatic Nulling" "2026.12.20 release note adaptive nulling"
Check-Contains "RELEASE-2026.12.20-wd5y.md" "PureSignal" "2026.12.20 release note PureSignal improvements"
Check-Contains "RELEASE-2026.12.20-wd5y.md" "384 kHz" "2026.12.20 release note Broadcast FM 384 kHz"
Check-Contains "RELEASE-2026.12.20-wd5y.md" "Half-band Resampler" "2026.12.20 release note Half-band Resampler"
Check-Contains "RELEASE-2026.12.20-wd5y.md" "portability" "2026.12.20 release note cross-platform portability"
Check-Contains "third_party/wdsp/src/anull.c" "SetEXTANULLRun" "WDSP 2.2.0 adaptive nulling source present"
Check-Contains "third_party/wdsp/src/wdsp_platform.h" "WDSP_INTERNAL" "WDSP 2.2.0 platform header present"
Check-Contains "third_party/wdsp/src/wdsp.h" "WDSP_API" "WDSP 2.2.0 public API macro present"
Check-Contains "third_party/wdsp/src/wdsp.h" "GetEXTANULL" "WDSP 2.2.0 public header present"
Check-Contains "third_party/wdsp/src/version.c" "220" "WDSP version 220"
Check-Contains "CHANGELOG.md" "WDSP 2.2.0" "CHANGELOG records WDSP 2.2.0 upgrade"
Check-Contains "RELEASE-2026.12.20-wd5y.md" "Post-release WD5Y overlay addition" "2026.12.20 release note Signal / Max Bin addendum"
Check-Contains "src/gui/SMeterWidget.cpp" "Signal / Max Bin" "S-meter right-click Signal / Max Bin mode"
Check-Contains "src/gui/SMeterWidget.cpp" "RxMode::SignalMaxBin" "S-meter SignalMaxBin mode"
Check-Contains "src/gui/SpectrumWidget.cpp" "hybridDbmInPassband" "Signal / Max Bin in-filter hybrid reading"
Check-Contains "src/gui/SpectrumWidget.cpp" "measureHybridSignal" "Signal / Max Bin linear outside-band noise estimate"
Check-Contains "src/gui/SpectrumWidget.cpp" "updateHybridPeakForOwnPassband" "Signal / Max Bin frame-rate peak hold"
Check-Contains "src/gui/SpectrumWidget.cpp" "kHybridPeakDecayDbPerSec" "Signal / Max Bin peak release rate"
Check-Contains "src/gui/SpectrumWidget.cpp" "kHybridNoiseSigmas" "Signal / Max Bin noise significance gate"
Check-Contains "src/gui/meters/MeterPoller.cpp" "already returns calibrated antenna" "Signal / Max Bin single RX offset"
Check-Contains "src/gui/meters/MeterPoller.cpp" "pollAdaptedSMeter" "Signal / Max Bin meter polling"
Check-Contains "src/core/meters/SliceMeterPump.cpp" "MeterSource::SignalMaxBin" "Signal / Max Bin flag pump"
Check-Contains "src/core/meters/SliceMeterPump.cpp" "documented fallback" "Signal / Max Bin flag Max Bin fallback"
Check-Exists "tests/tst_smeter_signal_maxbin.cpp" "Signal / Max Bin reference-signal test"
Check-Contains "tests/tst_smeter_signal_maxbin.cpp" "trueMinus73DbmCarrierReadsS9" "Signal / Max Bin true -73 dBm S9 alignment test"
Check-Contains "tests/tst_smeter_signal_maxbin.cpp" "quietBandKeepsExactMaxBinFloor" "Signal / Max Bin quiet-band Max Bin floor test"
Check-Contains "tests/tst_smeter_signal_maxbin.cpp" "burstReachesAndHoldsTruePeak" "Signal / Max Bin peak-response test"
Check-Contains "tests/tst_smeter_signal_maxbin.cpp" "kHybridPeakDecayDbPerSec" "Signal / Max Bin peak release covered by test"
Check-Contains "tests/CMakeLists.txt" "nereus_add_test(tst_smeter_signal_maxbin)" "Signal / Max Bin reference-signal test registered"
Check-Contains "docs/manual/10-customize.md" "fast attack and 10 dB/s release" "manual documents Signal / Max Bin peak response"
Check-Contains "docs/manual/17-hardware-antennas-calibration.md" "S9 = -73 dBm" "manual documents true -73 dBm level calibration reference"
Check-Contains "CHANGELOG.md" "tst_smeter_signal_maxbin.cpp" "CHANGELOG records Signal / Max Bin reference test"
Check-Contains "third_party/wdsp/src/nbp.c" "int getMp_nbp" "WDSP 2.2.0 test-build getMp_nbp accessor"
Check-Contains "third_party/wdsp/src/nbp.h" "extern int getMp_nbp" "WDSP 2.2.0 test-build getMp_nbp declaration"
Check-Contains "src/core/TxChannel.cpp" "getMp_nbp(rxa" "TxChannel test helper uses getMp_nbp"
Check-Contains "src/core/TxChannel.cpp" "getMp_bandpass(txa" "TxChannel test helper uses getMp_bandpass"
Check-Contains "RELEASE-2026.12.19-wd5y.md" "PaReadingSmoother" "2026.12.19 release note PA smoothing"
Check-Contains "RELEASE-2026.12.19-wd5y.md" "Text and text box items" "2026.12.19 release note text items"
Check-Exists "overlay/UPSTREAM-PR.md" "upstream PR notes"
Check-Contains "overlay/UPSTREAM-PR.md" "Overlay groups" "upstream PR group map"
Check-Contains "WD5Y-README.md" "49005f8ae" "WD5Y README records upstream 2026.12.2 merge"
Check-Contains "RELEASE-2026.12.19-wd5y.md" "49005f8ae" "release note records upstream 2026.12.2 merge"
Check-Contains "overlay/UPSTREAM-PR.md" "Upstream merged in 2026.12.19" "PR guide records upstream 2026.12.2 merge"
Check-Contains "src/gui/containers/ContainerManager.cpp" "placeNewCanvasPanel" "upstream 2026.12.2 placeNewCanvasPanel kept"
Check-Contains "src/gui/containers/ContainerManager.cpp" "!placedBelow && (d.dockMode != DockMode::PanelDocked || !edgeMode())" "upstream single-pass placement and WD5Y strip guard combined"
Check-Contains "src/gui/containers/ContainerContentHost.cpp" "restoreFitted" "WD5Y fill-height preserved through 2026.12.2 merge"
Check-Contains "src/gui/MainWindow.cpp" "HelperApps.h" "WD5Y helper includes preserved after merge"
Check-Contains "src/gui/meters/MeterWidget.cpp" "m_readingHold && isNoMeterReading(value)" "WD5Y reading hold preserved after merge"
Check-Contains "src/gui/meters/presets/CompositePresetItem.cpp" "applyHeldPowerValues" "WD5Y held power values preserved after merge"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "Restore legacy canvas" "WD5Y restore legacy canvas kept after merge"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "setTabGroups" "upstream 2026.12.2 tab groups adopted"
Check-Contains "src/gui/containers/ContainerSettingsDialog.cpp" "m_fitDock" "upstream 2026.12.2 fit-to-dock option adopted"

# --- overlay patch series ---------------------------------------------------
$patches = Get-ChildItem (Join-Path $root "overlay\patches") -Filter "*.patch" -ErrorAction SilentlyContinue
if (-not $patches) {
    $failures.Add("overlay patch series missing")
} else {
    $all = ($patches | ForEach-Object { Get-Content $_.FullName -Raw }) -join "`n"
    foreach ($needle in @("Auto-Calibrate Sequence", "m_autoCalPanel", "onAutoCalWatchdog",
                          "openLinearizationPopup", "refreshAdjustTargets", "m_linearPointButtons",
                          "selectLinearPoint", "applyAutoCalGain", "PaAutoCal/PowerSource",
                          "m_loaded", "WaveNodeSwrTest", "containerWaveNodeSwrTest",
                          "setLocalOverride", "outboundQueued", "SWR TRIPPED",
                          "containerWaveNodeExciterTxProtect",
                          "containerWaveNodeExciterTuneBypass",
                          "Helpers/WaveNodeAnvelinaTxProtect",
                          "Helpers/WaveNodeAnvelinaTuneBypass",
                          "updateWaveNodeExciterProtect", "waveNodeSwrProtectEngaged",
                          "setWaveNodeExciterBlocked", "m_waveNodeExciterBlocked",
                          "setFitTextToItem", "fitSwapFont", "m_fitTextToItem",
                          "setAnchorWidthPx", "applyWidthSizing", "anchorWidthPx",
                          "containerAnchorWidth", "setWidthAnchorAlongGroup",
                          "groupWidthAnchorRequested", "setGroupWidthAnchored",
                          "isAnchoredChild", "Anchor widths of all pallets",
                          "WaveNodeItemsDialog", "waveNodeItemsCatalog", "waveNodeItemsMmio",
                          "addFaceEntry", "removeFaceEntry", "WAVENODEFACE",
                          "readoutsDismissed", "waveNodeItemsRequested",
                          "waveNodeTempPlaced", "temperatureItemPlaced",
                          "temperatureCelsiusTwin", "temperatureTwinName",
                          "pollStageGuards", "stageGuardTrimDb",
                          "m_rxEqBadgeRow->isHidden()", "refreshStageGuardGroup",
                          "setRxPanelGuardTrimDb",
                          "Audio/RxEq/ShowAudio", "Audio/TxEq/ShowAudio", "cfc/showAudio",
                          "RXAGetaSipF", "TXAGetaSipF",
                          "Anvelina DX Outputs", "AnvelinaDxOutputs",
                          "Yury (EU2AV)", "Aivars",
                          "dxMaskFor", "ExtendedPins", "oc/dx/mode",
                          "Extended OC pins", "ocAnvelinaDxModeExtended",
                          "setAnvelinaDxPinsVisible", "composedOcExtrasByte",
                          "setOcExtrasExtended", "bandOutputsExtras",
                          "PaReadingSmoother", "m_paVoltsSmoother",
                          "m_paCurrentSmoother", "paTileRefreshTimer",
                          "tst_pa_reading_smoother", "Text box",
                          "waveNodeItemsEdit", "editFaceEntryText",
                          "styleOverlay", "Edit text / box",
                          "VERSION 2026.12.20", "RELEASE-2026.12.20-wd5y.md", "WDSP 2.2.0",
                          "Signal / Max Bin", "hybridDbmInPassband",
                          "tst_smeter_signal_maxbin", "measureHybridSignal",
                          "kHybridPeakDecayDbPerSec", "outside-passband",
                          "getMp_nbp", "getMp_bandpass",
                          "49005f8ae", "placeNewCanvasPanel", "setTabGroups",
                          "m_fitDock", "applyHeldPowerValues", "restoreFitted")) {
        $checks++
        if (-not $all.Contains($needle)) {
            $failures.Add("overlay patch series lacks '$needle'")
        }
    }
    Check-Contains "overlay\patches\0011-setup-and-dialogs.patch" "PaSetupPages.cpp" "PA Gain in group 0011"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "containerWaveNodeSwrTest" "SWR test settings in group 0002"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "containerWaveNodeExciterTxProtect" "Anvelina protect settings in group 0002"
    Check-Contains "overlay\patches\0003-wavenode.patch" "WaveNodeSwrTest" "SWR test interface in group 0003"
    Check-Contains "overlay\patches\0009-models-and-core.patch" "setLocalOverride" "SWR test MMIO override in group 0009"
    Check-Contains "overlay\patches\0009-models-and-core.patch" "updateWaveNodeExciterProtect" "Anvelina protect interlock in group 0009"
    Check-Contains "overlay\patches\0009-models-and-core.patch" "setWaveNodeExciterBlocked" "Anvelina exciter gate in group 0009"
    Check-Contains "overlay\patches\0003-wavenode.patch" "setFitTextToItem" "per-item fit enable in group 0003"
    Check-Contains "overlay\patches\0010-meters-and-presets.patch" "fitSwapFont" "per-item fit font in group 0010"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "containerAnchorWidth" "width anchor settings in group 0002"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "applyWidthSizing" "width anchor sizing in group 0002"
    Check-Contains "overlay\patches\0003-wavenode.patch" "WaveNodeItemsDialog" "WaveNode items dialog in group 0003"
    Check-Contains "overlay\patches\0003-wavenode.patch" "addFaceEntry" "WaveNode add item in group 0003"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "waveNodeItemsRequested" "WaveNode items menu action in group 0002"
    Check-Contains "overlay\patches\0008-chrome-and-status.patch" "paTileRefreshTimer" "PA tile pacing in group 0008"
    Check-Contains "overlay\patches\0009-models-and-core.patch" "PaReadingSmoother" "PA reading smoother in group 0009"
    Check-Contains "overlay\patches\0012-tests.patch" "tst_pa_reading_smoother" "PA reading smoother test in group 0012"
    Check-Contains "overlay\patches\0003-wavenode.patch" "editFaceEntryText" "WaveNode text/box edit in group 0003"
    Check-Contains "overlay\patches\0003-wavenode.patch" "Text box" "WaveNode Text box catalog in group 0003"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "styleOverlay" "Container Text/Text box preset in group 0002"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "Edit text / box" "Container quick text/box edit in group 0002"
    Check-Contains "overlay\patches\0001-version-and-packaging.patch" "VERSION 2026.12.20" "2026.12.20 version in group 0001"
    Check-Contains "overlay\patches\0001-version-and-packaging.patch" "RELEASE-2026.12.20-wd5y.md" "2026.12.20 release note in group 0001"
    Check-Contains "overlay\patches\0001-version-and-packaging.patch" "49005f8ae" "2026.12.2 merge recorded in group 0001"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "placeNewCanvasPanel" "upstream placeNewCanvasPanel in group 0002"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "setTabGroups" "upstream tab groups in group 0002"
    Check-Contains "overlay\patches\0002-containers-and-workspace.patch" "m_fitDock" "upstream fit-to-dock in group 0002"
    Check-Contains "overlay\patches\0008-chrome-and-status.patch" "HelperApps.h" "WD5Y helper includes in group 0008"
    Check-Contains "overlay\patches\0010-meters-and-presets.patch" "applyHeldPowerValues" "WD5Y held power values in group 0010"
    Check-Contains "overlay\patches\0015-misc-gui-and-root.patch" "measureHybridSignal" "Signal / Max Bin linear peak hybrid in group 0015"
    Check-Contains "overlay\patches\0015-misc-gui-and-root.patch" "kHybridPeakDecayDbPerSec" "Signal / Max Bin peak hold in group 0015"
    Check-Contains "overlay\patches\0012-tests.patch" "tst_smeter_signal_maxbin" "Signal / Max Bin reference test in group 0012"
    Check-Contains "overlay\patches\0007-audio-and-dsp.patch" "getMp_nbp(rxa" "WDSP 2.2.0 test-build RX getter in group 0007"
    Check-Contains "overlay\patches\0007-audio-and-dsp.patch" "getMp_bandpass(txa" "WDSP 2.2.0 test-build TX getter in group 0007"
    Check-Contains "overlay\patches\0013-third-party.patch" "getMp_nbp" "WDSP 2.2.0 test-build getter in group 0013"
}

if ($failures.Count -eq 0) {
    Write-Host "WD5Y overlay verification passed ($checks checks)." -ForegroundColor Green
    exit 0
}
Write-Host "WD5Y overlay verification FAILED ($($failures.Count) of $checks checks):" -ForegroundColor Red
foreach ($f in $failures) { Write-Host "  - $f" -ForegroundColor Red }
exit 1
