# Verify the WD5Y integration after an upstream merge.
#
# The 64/64 file audit is not enough: the helper-container behaviour lives in
# shared files (ContainerManager, ContainerContentHost, ContainerWidget) and a
# normal three-way merge can drop a small call without dropping a file.  Run
# this after every upstream sync and before packaging; it exits non-zero when
# a WD5Y invariant is missing.
#
#   powershell -ExecutionPolicy Bypass -File scripts\windows\verify-wd5y.ps1
#
# Optional:
#   -UpstreamRef upstream/release/v2026.12.0
#   -Wd5yBaseline wd5y/2026.11.29
#   -RepoRoot C:\path\to\tree

[CmdletBinding()]
param(
    [string]$UpstreamRef = "upstream/release/v2026.12.0",
    [string]$Wd5yBaseline = "wd5y/2026.11.29",
    [string]$RepoRoot = ""
)

$ErrorActionPreference = "Stop"
if (-not $RepoRoot) {
    $RepoRoot = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
}
$failures = New-Object System.Collections.Generic.List[string]
$checks = 0

function Check-Contains([string]$relativePath, [string]$needle, [string]$what) {
    $script:checks++
    $path = Join-Path $script:RepoRoot $relativePath
    if (-not (Test-Path $path)) {
        $script:failures.Add("$what`: missing file $relativePath")
        return
    }
    if (-not (Select-String -Path $path -SimpleMatch -Pattern $needle -Quiet)) {
        $script:failures.Add("$what`: '$needle' not found in $relativePath")
    }
}

function Check-Exists([string]$relativePath, [string]$what) {
    $script:checks++
    if (-not (Test-Path (Join-Path $script:RepoRoot $relativePath))) {
        $script:failures.Add("$what`: missing $relativePath")
    }
}

# --- WD5Y-only files -------------------------------------------------------
$script:checks++
if (Get-Command git -ErrorAction SilentlyContinue) {
    $upstream = @(git -C $RepoRoot ls-tree -r --name-only $UpstreamRef 2>$null)
    $baseline = @(git -C $RepoRoot ls-tree -r --name-only $Wd5yBaseline 2>$null)
    if ($upstream.Count -eq 0 -or $baseline.Count -eq 0) {
        $script:failures.Add("WD5Y files: cannot read $UpstreamRef or $Wd5yBaseline")
    } else {
        $set = New-Object 'System.Collections.Generic.HashSet[string]'
        foreach ($f in $upstream) { [void]$set.Add($f) }
        $wd5yOnly = $baseline | Where-Object { -not $set.Contains($_) }
        $missing = @($wd5yOnly | Where-Object { -not (Test-Path (Join-Path $RepoRoot $_)) })
        if ($missing.Count -gt 0) {
            $script:failures.Add("WD5Y files: $($missing.Count) of $($wd5yOnly.Count) missing, first: $($missing[0])")
        }
    }
} else {
    $script:failures.Add("WD5Y files: git not found")
}

# --- helper-container wiring ----------------------------------------------
Check-Contains "src/gui/containers/ContainerManager.cpp" `
    'setHelperKind(d.config.value("helperContainer").toString())' `
    "HF-Auto/WaveNode helper kind is applied on restore"
Check-Contains "src/gui/containers/ContainerManager.cpp" `
    'helper.wavenode_spectrum' `
    "WaveNode Output Spectrum helper container"
Check-Exists "src/gui/containers/HfAutoControls.cpp" "HfAutoControls implementation"
Check-Exists "src/gui/containers/HfAutoControls.h" "HfAutoControls header"
Check-Contains "src/gui/containers/ContainerWidget.cpp" `
    'new HfAutoControls' `
    "HF-Auto control strip"
Check-Contains "src/gui/containers/ContainerWidget.cpp" `
    'm_waveNodeControls' `
    "WaveNode control strip"

# --- legacy Thetis canvas layout ------------------------------------------
Check-Contains "src/gui/containers/ContainerContentHost.cpp" `
    'm_document.layout == ContentLayout::VerticalStack' `
    "entry headers are limited to vertical stacks (legacy canvases stay absolute)"
Check-Contains "src/gui/containers/ContainerContentHost.cpp" `
    'document.layout != ContentLayout::LegacyCanvas' `
    "legacy canvases fill their container (no trailing stretch)"

# --- WD5Y feature markers --------------------------------------------------
Check-Contains "src/gui/containers/ContainerWidget.cpp" 'HfAuto' "HF-Auto UI"
Check-Contains "src/gui/applets/TxApplet.cpp" 'pollTxStageBadges' "TX stage badges"
Check-Contains "src/core/StageGuard.cpp" 'StageGuard' "stage guard core"
Check-Contains "src/core/PowerServo.cpp" 'PowerServo' "Power hold core"
Check-Contains "src/core/AnvelinaDxOutputs.h" 'Anvelina' "Anvelina outputs"
Check-Contains "src/gui/applets/AudioChainDialog.cpp" 'AudioChain' "Audio Chain dialog"
Check-Contains "src/gui/HfAutoMmio.cpp" 'HfAuto' "HF-Auto MMIO"
Check-Contains "src/gui/HelperApps.cpp" 'WaveNode' "WaveNode helper"

# --- result ----------------------------------------------------------------
if ($failures.Count -eq 0) {
    Write-Host "WD5Y verification passed ($checks checks)." -ForegroundColor Green
    exit 0
}
Write-Host "WD5Y verification FAILED ($($failures.Count) of $checks checks):" -ForegroundColor Red
foreach ($f in $failures) { Write-Host "  - $f" -ForegroundColor Red }
Write-Host ""
Write-Host "Re-apply the WD5Y edits before packaging. See docs/upstream-sync.md." -ForegroundColor Yellow
exit 1
