# Build a portable ZIP of the staged NereusSDR release tree.
#
#   powershell -ExecutionPolicy Bypass -File packaging\windows\build-portable.ps1
#
# The deploy tree (bin\Release) must already be staged, for example by
#   build-msi.ps1 -SkipMsi
# The ZIP is self-contained: app, Qt, helpers, SDR Scripts/JRE, bridge,
# container files and docs.
[CmdletBinding()]
param(
    [string]$DeployDir = "",
    [string]$OutFile = "",
    [string]$Version = "2026.12.13"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
if (-not $DeployDir) { $DeployDir = Join-Path $root "bin\Release" }
if (-not $OutFile) {
    $OutFile = Join-Path $root "bin\Installers\NereusSDR-$Version-wd5y-portable.zip"
}
if (-not (Test-Path (Join-Path $DeployDir "NereusSDR.exe"))) {
    throw "Deploy tree not staged: $DeployDir"
}
$outDir = Split-Path -Parent $OutFile
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
if (Test-Path $OutFile) { Remove-Item $OutFile -Force }

Write-Host "Compressing $DeployDir to $OutFile"
Compress-Archive -Path (Join-Path $DeployDir "*") -DestinationPath $OutFile -CompressionLevel Optimal
$size = (Get-Item $OutFile).Length / 1MB
Write-Host ("Portable ZIP: {0} ({1:N1} MB)" -f $OutFile, $size) -ForegroundColor Green
