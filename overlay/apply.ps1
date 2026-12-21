# Apply the WD5Y overlay to a clean NereusSDR checkout.
#
#   powershell -ExecutionPolicy Bypass -File overlay\apply.ps1 -Repo C:\NereusSDR-upstream
#
# The checkout must be at the upstream anchor the patches were exported against
# (default 9cf603d51 for the 2026.12.13/17/19/20 overlay; the 2026.12.20 series
# uses the same base with the 2026.12.13/16 upstream merges folded in). Patches
# apply in filename order with git apply --3way.
[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)][string]$Repo,
    [string]$PatchDir = ""
)

$ErrorActionPreference = "Stop"
if (-not $PatchDir) { $PatchDir = Join-Path $PSScriptRoot "patches" }
$patches = Get-ChildItem $PatchDir -Filter '*.patch' | Sort-Object Name
if (-not $patches) { throw "No patches found in $PatchDir" }

Push-Location $Repo
try {
    foreach ($patch in $patches) {
        Write-Host "Applying $($patch.Name)"
        git apply --binary --3way $patch.FullName
        if ($LASTEXITCODE -ne 0) { throw "Patch failed: $($patch.Name)" }
    }
    Write-Host "Applied $($patches.Count) patches." -ForegroundColor Green
}
finally {
    Pop-Location
}
