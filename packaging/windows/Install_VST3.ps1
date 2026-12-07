# SPDX-License-Identifier: GPL-3.0-or-later
# Installs MiniScratch VST3 plugins from the portable Windows ZIP into Common Files\VST3.
param(
    [switch]$CurrentUser
)

$ErrorActionPreference = "Stop"
$ScriptDir = Split-Path -Parent $MyInvocation.MyCommand.Path

if ($CurrentUser) {
    $Vst3Dest = Join-Path $env:LOCALAPPDATA "Programs\Common\VST3"
} else {
    $Vst3Dest = Join-Path $env:CommonProgramFiles "VST3"
}

New-Item -ItemType Directory -Force -Path $Vst3Dest | Out-Null

foreach ($Bundle in @("MiniScratch.vst3", "MiniScratch MIDI Bridge.vst3")) {
    $Src = Join-Path $ScriptDir "VST3\$Bundle"
    if (Test-Path $Src) {
        $Dst = Join-Path $Vst3Dest $Bundle
        if (Test-Path $Dst) { Remove-Item -Recurse -Force $Dst }
        Write-Host "Installing $Bundle -> $Dst"
        Copy-Item -Recurse -Force $Src $Dst
    }
}

Write-Host ""
Write-Host "VST3 installation complete! Rescan plugins in your DAW." -ForegroundColor Green
