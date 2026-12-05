# Install Cathode Drift binaries (VST3 / Standalone) from a build directory.
#
# Usage (PowerShell, from the project root):
#   .\scripts\install.ps1                 # uses .\build
#   .\scripts\install.ps1 -BuildDir "D:\bygg\cathode-drift\build"
#
# VST3       -> %COMMONPROGRAMFILES%\VST3   (all users; run as admin, or falls back to per-user)
# Standalone -> %LOCALAPPDATA%\Programs\Cathode Drift
# (AU is macOS only and is not built on Windows.)
param(
    [string]$BuildDir = "$PSScriptRoot\..\build"
)

$ErrorActionPreference = "Stop"
$Artefacts = Join-Path (Resolve-Path $BuildDir) "CathodeDrift_artefacts\Release"

if (-not (Test-Path $Artefacts)) {
    Write-Error "No built artefacts in $Artefacts`nBuild first:  cmake -S . -B build -G `"Visual Studio 17 2022`" -A x64; cmake --build build --config Release"
}

$Vst3Src = Join-Path $Artefacts "VST3\Cathode Drift.vst3"
$ExeSrc  = Join-Path $Artefacts "Standalone\Cathode Drift.exe"

# VST3: common folder (all users) needs admin; fall back to per-user folder.
$Vst3Dst = "$env:COMMONPROGRAMFILES\VST3"
try {
    New-Item -ItemType Directory -Force -Path $Vst3Dst | Out-Null
} catch {
    $Vst3Dst = "$env:LOCALAPPDATA\VST3"
    New-Item -ItemType Directory -Force -Path $Vst3Dst | Out-Null
    Write-Host "Could not write to all-users folder, using per-user: $Vst3Dst"
}
Remove-Item "$Vst3Dst\Cathode Drift.vst3" -Recurse -Force -ErrorAction SilentlyContinue
Copy-Item -Recurse -Force $Vst3Src $Vst3Dst
Write-Host "VST3 installed: $Vst3Dst\Cathode Drift.vst3"

if (Test-Path $ExeSrc) {
    $AppDst = "$env:LOCALAPPDATA\Programs\Cathode Drift"
    New-Item -ItemType Directory -Force -Path $AppDst | Out-Null
    Copy-Item -Force $ExeSrc "$AppDst\Cathode Drift.exe"
    Write-Host "Standalone installed: $AppDst\Cathode Drift.exe"
}

Write-Host "Done. Rescan plugins in your DAW."
