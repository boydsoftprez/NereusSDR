#Requires -Version 5.1
<#
.SYNOPSIS
    Read-only upstream check for the WD5Y Nereus tree.

.DESCRIPTION
    Fetches the jjboyd upstream repository and writes a report of the commits
    on upstream/main and on the active side branches (claude/*, fix/*, docs/*,
    website/*) that are newer than the report window.

    It never merges, rebases, checks out or modifies the working tree. The only
    output is a Markdown report under
    %LOCALAPPDATA%\NereusSDR\upstream-sync.

    The report flags files that overlap the WD5Y-owned areas (guards, Power
    hold, Anvelina/WaveNode, the TX/RX applets and the audio chain) so those
    changes can be reviewed before they are brought into a release branch.

.PARAMETER Repo
    The git working tree to inspect. Defaults to C:\NereusSDR-pr-2026-11-29.

.PARAMETER Days
    How far back to look for branch activity. Defaults to 14.

.PARAMETER ReportDir
    Where the report is written. Defaults to
    %LOCALAPPDATA%\NereusSDR\upstream-sync.

.PARAMETER NoFetch
    Skip `git fetch upstream` and report on the refs already present.

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File scripts\windows\sync-upstream.ps1

.EXAMPLE
    powershell -NoProfile -ExecutionPolicy Bypass -File scripts\windows\sync-upstream.ps1 -Days 30
#>
param(
    [string]$Repo = 'C:\NereusSDR-pr-2026-11-29',
    [int]$Days = 14,
    [string]$ReportDir = (Join-Path $env:LOCALAPPDATA 'NereusSDR\upstream-sync'),
    [switch]$NoFetch
)

$ErrorActionPreference = 'Stop'

function Invoke-Git {
    param([string[]]$GitArgs)
    $output = & git -C $Repo @GitArgs 2>$null
    return $output
}

if (-not (Test-Path (Join-Path $Repo '.git'))) {
    throw "Not a git working tree: $Repo"
}

if (-not $NoFetch) {
    Write-Host "Fetching upstream..."
    & git -C $Repo fetch upstream --prune 2>&1 | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "git fetch upstream failed (exit $LASTEXITCODE)"
    }
}

$head = (Invoke-Git @('rev-parse', '--abbrev-ref', 'HEAD')).Trim()
$headSha = (Invoke-Git @('rev-parse', '--short=9', 'HEAD')).Trim()
$since = (Get-Date).AddDays(-$Days).ToString('yyyy-MM-dd')
$now = Get-Date
$lines = New-Object System.Collections.Generic.List[string]

$lines.Add("# Nereus upstream check - $($now.ToString('yyyy-MM-dd HH:mm'))")
$lines.Add("")
$lines.Add("- Repository: ``$Repo``")
$lines.Add("- Current branch: ``$head`` at ``$headSha``")
$lines.Add("- Window: commits dated $since or later")
$lines.Add("- This report is read-only. Nothing was merged or checked out.")
$lines.Add("")

# ---------------------------------------------------------------------------
# upstream/main
# ---------------------------------------------------------------------------
$lines.Add("## upstream/main")
$lines.Add("")
$mainCommits = @(Invoke-Git @('log', '--oneline', '--no-merges', "$head..upstream/main"))
if ($mainCommits.Count -eq 0) {
    $lines.Add("No commits on upstream/main are missing from ``$head``.")
} else {
    $lines.Add("Commits not in ``$head``:")
    $lines.Add("")
    foreach ($c in $mainCommits) { $lines.Add("- $c") }
}
$lines.Add("")

# ---------------------------------------------------------------------------
# Active side branches
# ---------------------------------------------------------------------------
$lines.Add("## Active side branches")
$lines.Add("")
$lines.Add("A side branch is listed when its tip was committed inside the window.")
$lines.Add("A branch is **not** guaranteed to contain the others; each is its own PR.")
$lines.Add("")

$refs = @(Invoke-Git @(
    'for-each-ref',
    '--sort=-committerdate',
    '--format=%(refname:short)|%(committerdate:short)|%(subject)',
    'refs/remotes/upstream'
))

$watchPattern = '(^src/gui/applets/(TxApplet|RxApplet|AudioChainDialog|TxPowerSection)|^src/core/(TxChannel|PowerServo)|^src/models/RadioModel|WaveNode|Anvelina)'
$listed = 0

foreach ($refLine in $refs) {
    $parts = $refLine -split '\|', 3
    if ($parts.Count -lt 3) { continue }
    $name = $parts[0]
    $date = $parts[1]
    $subject = $parts[2]

    if ($name -eq 'upstream/main' -or $name -eq 'upstream/HEAD') { continue }
    if ($name -notmatch '^upstream/(claude|fix|docs|website)/') { continue }
    if ($date -lt $since) { continue }

    $listed++
    $lines.Add("### $name")
    $lines.Add("")
    $lines.Add("- Tip: ``$date`` - $subject")

    & git -C $Repo merge-base --is-ancestor $name HEAD 2>$null
    if ($LASTEXITCODE -eq 0) {
        $lines.Add("- Already contained in ``$head``: yes")
    } else {
        $lines.Add("- Already contained in ``$head``: no")
    }

    $recent = @(Invoke-Git @('log', '--oneline', '--no-merges', "--since=$since", $name) | Select-Object -First 12)
    if ($recent.Count -gt 0) {
        $lines.Add("- Recent commits:")
        foreach ($c in $recent) { $lines.Add("  - $c") }
    }

    $files = @(Invoke-Git @(
        'log', "--since=$since", '--name-only', '--pretty=format:', $name
    ) | Where-Object { $_ -and $_.Trim().Length -gt 0 } | Sort-Object -Unique)
    $overlap = @($files | Where-Object { $_ -match $watchPattern })
    if ($overlap.Count -gt 0) {
        $lines.Add("- **WD5Y-overlap files:**")
        foreach ($f in ($overlap | Select-Object -First 20)) { $lines.Add("  - ``$f``") }
    } else {
        $lines.Add("- WD5Y-overlap files: none in the window")
    }
    $lines.Add("")
}

if ($listed -eq 0) {
    $lines.Add("No side branch tips inside the window.")
    $lines.Add("")
}

# ---------------------------------------------------------------------------
# Write the report
# ---------------------------------------------------------------------------
New-Item -ItemType Directory -Force -Path $ReportDir | Out-Null
$reportPath = Join-Path $ReportDir ("upstream-sync-{0}.md" -f $now.ToString('yyyy-MM-dd_HHmm'))
$lines | Set-Content -Path $reportPath -Encoding UTF8

Write-Host ""
Write-Host "Current branch: $head ($headSha)"
Write-Host "Report:         $reportPath"
Write-Host ""
Write-Host "Review the report, then bring one branch at a time into a sync branch:"
Write-Host "  git switch -c wd5y/sync-<date> wd5y/2026.11.29"
Write-Host "  # cherry-pick or merge one upstream branch, build and test, then promote."
Write-Host ""
