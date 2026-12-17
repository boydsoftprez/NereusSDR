# Export the WD5Y overlay as an ordered patch series.
#
#   powershell -ExecutionPolicy Bypass -File overlay\export.ps1
#   powershell ... -BaseRef 9cf603d51 -WipRef HEAD -OutDir overlay\patches
#
# Each patch is a plain diff of the WD5Y tree against the upstream anchor.
# Files are partitioned into feature groups so every file appears in exactly
# one patch and the series applies cleanly to a clean upstream checkout.
[CmdletBinding()]
param(
    [string]$BaseRef = "9cf603d51",
    [string]$WipRef = "HEAD",
    [string]$OutDir = ""
)

$ErrorActionPreference = "Stop"
$overlay = $PSScriptRoot
$repo = Split-Path -Parent $overlay
if (-not $OutDir) { $OutDir = Join-Path $overlay "patches" }
Push-Location $repo
try {
    if (Test-Path $OutDir) { Remove-Item $OutDir -Recurse -Force }
    New-Item -ItemType Directory -Path $OutDir | Out-Null

    # Ordered groups: first matching pattern wins. Keep each file in one group
    # so the patches never overlap.
    $groups = @(
        @{ Id = "0001"; Name = "version-and-packaging"; Patterns = @(
            '^CMakeLists\.txt$', '^CMakePresets', '^packaging/', '^scripts/', '^resources/',
            '^\.github/', '^\.claude/', '^README', '^WD5Y-README', '^RELEASE-', '^CHANGELOG',
            '^LICENSE', '^Third_Party_Notices', '^\.gitattributes$', '^\.gitignore$',
            '^bin/Installers', '^docs/attribution') },
        @{ Id = "0002"; Name = "containers-and-workspace"; Patterns = @('^src/gui/containers/') },
        @{ Id = "0003"; Name = "wavenode"; Patterns = @(
            'WaveNode', '^src/wavenode/') },
        @{ Id = "0004"; Name = "hf-auto"; Patterns = @(
            'HfAuto', 'hfauto', 'HF-Auto') },
        @{ Id = "0005"; Name = "helpers-and-scripts"; Patterns = @(
            'HelperApps', 'HelperContent', 'StationHelperOptions', 'SetupHelpers',
            'ScriptRunner', 'SDR Scripts') },
        @{ Id = "0006"; Name = "rx-tx-applets"; Patterns = @(
            'RxApplet', 'TxApplet', 'TxChainSection', 'TxPowerSection', 'TxKeyingSection',
            'PhoneCw', 'SectionContent', 'RxDashboard') },
        @{ Id = "0007"; Name = "audio-and-dsp"; Patterns = @(
            'AudioTools', 'AudioChain', 'RxEqDialog', 'TxEqDialog', 'TxCfcDialog',
            'ParametricEq', 'PowerServo', 'StageGuard', 'AudioEngine', 'TxChannel',
            '^src/core/audio/') },
        @{ Id = "0008"; Name = "chrome-and-status"; Patterns = @(
            'MainWindow', 'VfoWidget', 'StationBlock', 'SystemTile', 'StartupSplash',
            'AboutDialog', 'Chrome', 'ProfileRail') },
        @{ Id = "0009"; Name = "models-and-core"; Patterns = @(
            '^src/models/', '^src/core/') },
        @{ Id = "0010"; Name = "meters-and-presets"; Patterns = @('^src/gui/meters/') },
        @{ Id = "0011"; Name = "setup-and-dialogs"; Patterns = @('^src/gui/setup/') },
        @{ Id = "0012"; Name = "tests"; Patterns = @('^tests/') },
        @{ Id = "0013"; Name = "third-party"; Patterns = @('^third_party/', '^container-files/') },
        @{ Id = "0014"; Name = "docs"; Patterns = @('^docs/') },
        @{ Id = "0015"; Name = "misc-gui-and-root"; Patterns = @('.') }
    )

    # --no-renames: a moved or renamed file must appear under both its old
    # path (deletion) and its new path (addition), or applying the series
    # leaves the old file behind. The file list and the per-group diff use
    # the same option so every changed path lands in exactly one group.
    $files = @(git diff --name-only --no-renames $BaseRef $WipRef | Where-Object { $_ -notmatch "^overlay/" -and $_ -notmatch "^build/" -and $_ -notmatch "^bin/" })
    if ($LASTEXITCODE -ne 0) { throw "git diff failed" }

    $assigned = @{}
    $counts = @{}
    foreach ($group in $groups) { $counts[$group.Id] = 0 }
    foreach ($file in $files) {
        $norm = $file -replace '\\', '/'
        foreach ($group in $groups) {
            $hit = $false
            foreach ($pattern in $group.Patterns) {
                if ($norm -match $pattern) { $hit = $true; break }
            }
            if ($hit) {
                if (-not $assigned.ContainsKey($group.Id)) { $assigned[$group.Id] = @() }
                $assigned[$group.Id] += $file
                $counts[$group.Id]++
                break
            }
        }
    }

    $manifest = New-Object System.Collections.Generic.List[string]
    $manifest.Add("# WD5Y overlay patch manifest")
    $manifest.Add("")
    $manifest.Add("Base: ``$BaseRef``")
    $manifest.Add("WD5Y tree: ``$WipRef``")
    $manifest.Add("Generated: $(Get-Date -Format 'yyyy-MM-dd HH:mm')")
    $manifest.Add("")
    $manifest.Add("Apply in filename order with ``git apply --3way`` (or ``overlay/apply.ps1``).")
    $manifest.Add("")
    $manifest.Add("| # | Patch | Group | Files |")
    $manifest.Add("|---|---|---|---:|")

    $index = 0
    foreach ($group in $groups) {
        if (-not $assigned.ContainsKey($group.Id)) { continue }
        $index++
        $patchName = "{0:D4}-{1}.patch" -f $index, $group.Name
        $patchPath = Join-Path $OutDir $patchName
        $groupFiles = $assigned[$group.Id]
        # Let git write the patch itself (byte-safe, binary included). The
        # pathspec file keeps long groups under the command-line limit.
        $args = @('diff','--binary','--no-ext-diff','--no-renames',$BaseRef,$WipRef,'--') + $groupFiles
        $proc = Start-Process -FilePath 'git' -ArgumentList $args -NoNewWindow -Wait -PassThru -RedirectStandardOutput $patchPath
        if ($proc.ExitCode -ne 0) { throw "git diff failed for group $($group.Id)" }
        $manifest.Add(("| {0} | ``{1}`` | {2} ``{3}`` | {4} |" -f $index, $patchName, $group.Id, $group.Name, $groupFiles.Count))
    }

    $manifestPath = Join-Path $OutDir "MANIFEST.md"
    [System.IO.File]::WriteAllLines($manifestPath, $manifest, (New-Object System.Text.UTF8Encoding($false)))
    "Wrote $index patches ($($files.Count) files) to $OutDir"
    "Manifest: $manifestPath"
}
finally {
    Pop-Location
}
