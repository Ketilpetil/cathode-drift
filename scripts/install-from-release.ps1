# One-line install of Cathode Drift from GitHub Releases (Windows, PowerShell):
#
#   irm https://raw.githubusercontent.com/Ketilpetil/cathode-drift/main/scripts/install-from-release.ps1 | iex
#
# Run as Administrator for the all-users VST3 folder; without admin it falls
# back to the per-user VST3 folder.
$ErrorActionPreference = "Stop"
$Repo = "Ketilpetil/cathode-drift"
$Api  = "https://api.github.com/repos/$Repo/releases/latest"

Write-Host "==> Finding latest release of $Repo..."
$Release = Invoke-RestMethod $Api
$Asset = $Release.assets | Where-Object { $_.name -match 'Windows\.zip$' } | Select-Object -First 1
if (-not $Asset) { throw "No Windows asset found in the latest release. See https://github.com/$Repo/releases/latest" }

$Tmp = Join-Path ([System.IO.Path]::GetTempPath()) ("cathode-drift-" + [Guid]::NewGuid().ToString("n"))
New-Item -ItemType Directory -Path $Tmp | Out-Null
try {
    Write-Host "==> Downloading $($Asset.name)..."
    $Zip = Join-Path $Tmp $Asset.name
    Invoke-WebRequest -Uri $Asset.browser_download_url -OutFile $Zip

    Write-Host "==> Extracting..."
    Expand-Archive -Path $Zip -DestinationPath $Tmp -Force

    $Vst3 = Get-ChildItem -Path $Tmp -Recurse -Filter "*.vst3" -Directory | Select-Object -First 1
    $Exe  = Get-ChildItem -Path $Tmp -Recurse -Filter "Cathode Drift.exe" -File | Select-Object -First 1
    if (-not $Vst3) { throw "No .vst3 found in the downloaded bundle!" }

    # All-users VST3 folder needs admin; fall back to per-user.
    $Dst = "$env:COMMONPROGRAMFILES\VST3"
    try { New-Item -ItemType Directory -Force -Path $Dst | Out-Null }
    catch { $Dst = "$env:LOCALAPPDATA\VST3"; New-Item -ItemType Directory -Force -Path $Dst | Out-Null }

    Write-Host "==> Installing VST3..."
    Remove-Item "$Dst\Cathode Drift.vst3" -Recurse -Force -ErrorAction SilentlyContinue
    Copy-Item -Recurse -Force $Vst3.FullName "$Dst\Cathode Drift.vst3"
    Write-Host "    -> $Dst\Cathode Drift.vst3"

    if ($Exe) {
        Write-Host "==> Installing Standalone..."
        $AppDst = "$env:LOCALAPPDATA\Programs\Cathode Drift"
        New-Item -ItemType Directory -Force -Path $AppDst | Out-Null
        Copy-Item -Force $Exe.FullName "$AppDst\Cathode Drift.exe"
        Write-Host "    -> $AppDst\Cathode Drift.exe"
    }

    Write-Host ""
    Write-Host "==> Done! Rescan plugins in your DAW to pick up Cathode Drift."
}
finally {
    Remove-Item -Recurse -Force $Tmp -ErrorAction SilentlyContinue
}
