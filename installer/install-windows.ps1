# ZeroLatencyLimiter — Windows installer (VST3)
# Copies the built plugin into the Windows VST3 folder.
# Usage:  powershell -ExecutionPolicy Bypass -File install-windows.ps1 [-Source <path>] [-Destination <path>]

param(
    [string]$Source = "$PSScriptRoot\..\build-win\VST3\ZeroLatencyLimiter.vst3",
    [string]$Destination = "$env:LOCALAPPDATA\Audio\Plug-Ins\VST3"
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path $Source)) {
    Write-Error "Plugin not found: $Source"
    exit 1
}

if (-not (Test-Path $Destination)) {
    New-Item -ItemType Directory -Path $Destination -Force | Out-Null
}

$destFile = Join-Path $Destination "ZeroLatencyLimiter.vst3"
Copy-Item -Path $Source -Destination $destFile -Force

Write-Host "Installed: $destFile"
Write-Host "VST3 folder: $Destination"
Write-Host "Restart your DAW and rescan VST3 plugins."
