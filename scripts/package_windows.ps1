# SPDX-License-Identifier: GPL-3.0-or-later
# Stage, optionally Authenticode-sign (PFX), and package Windows x64 MiniScratch release:
#   - dist/MiniScratch-Windows-x64.zip
#   - dist/MiniScratch-Windows-x64-Setup.exe (when Inno Setup iscc is available)
param(
    [string]$BuildDir = "build-win",
    [string]$Version = "0.1.0",
    [switch]$SkipInstaller
)

$ErrorActionPreference = "Stop"
$RootDir = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path
$BuildPath = if ([System.IO.Path]::IsPathRooted($BuildDir)) { $BuildDir } else { Join-Path $RootDir $BuildDir }
$DistDir = Join-Path $RootDir "dist"
$StageDir = Join-Path $DistDir "MiniScratch-Windows-x64"

function Find-Artefact {
    param([string]$RelRelease, [string]$RelPlain)
    $p1 = Join-Path $BuildPath $RelRelease
    if (Test-Path $p1) { return $p1 }
    $p2 = Join-Path $BuildPath $RelPlain
    if (Test-Path $p2) { return $p2 }
    throw "Missing Windows build artefact: $p1"
}

$ExeMain = Find-Artefact "MiniScratch_artefacts\Release\Standalone\MiniScratch.exe" "MiniScratch_artefacts\Standalone\MiniScratch.exe"
$Vst3Main = Find-Artefact "MiniScratch_artefacts\Release\VST3\MiniScratch.vst3" "MiniScratch_artefacts\VST3\MiniScratch.vst3"
$ExeBridge = Find-Artefact "MiniScratchMidiBridge_artefacts\Release\Standalone\MiniScratch MIDI Bridge.exe" "MiniScratchMidiBridge_artefacts\Standalone\MiniScratch MIDI Bridge.exe"
$Vst3Bridge = Find-Artefact "MiniScratchMidiBridge_artefacts\Release\VST3\MiniScratch MIDI Bridge.vst3" "MiniScratchMidiBridge_artefacts\VST3\MiniScratch MIDI Bridge.vst3"
$ExeProbe = Find-Artefact "miniscratch_probe_artefacts\Release\miniscratch_probe.exe" "miniscratch_probe_artefacts\miniscratch_probe.exe"
$ExeDaemon = Find-Artefact "miniscratchd_artefacts\Release\miniscratchd.exe" "miniscratchd_artefacts\miniscratchd.exe"

if (Test-Path $StageDir) { Remove-Item -Recurse -Force $StageDir }
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir "VST3") | Out-Null
New-Item -ItemType Directory -Force -Path (Join-Path $StageDir "CLI") | Out-Null

Write-Host "=== [Windows] Staging release binaries -> $StageDir ==="
Copy-Item -Force $ExeMain (Join-Path $StageDir "MiniScratch.exe")
Copy-Item -Force $ExeBridge (Join-Path $StageDir "MiniScratch MIDI Bridge.exe")
Copy-Item -Recurse -Force $Vst3Main (Join-Path $StageDir "VST3\MiniScratch.vst3")
Copy-Item -Recurse -Force $Vst3Bridge (Join-Path $StageDir "VST3\MiniScratch MIDI Bridge.vst3")
Copy-Item -Force $ExeProbe (Join-Path $StageDir "CLI\miniscratch_probe.exe")
Copy-Item -Force $ExeDaemon (Join-Path $StageDir "CLI\miniscratchd.exe")
Copy-Item -Force (Join-Path $RootDir "packaging\windows\Install_VST3.ps1") (Join-Path $StageDir "Install_VST3.ps1")
Copy-Item -Force (Join-Path $RootDir "LICENSE") (Join-Path $StageDir "LICENSE")
Copy-Item -Force (Join-Path $RootDir "README.md") (Join-Path $StageDir "README.md")
$UserGuide = Join-Path $RootDir "docs\USER_GUIDE.md"
if (Test-Path $UserGuide) {
    Copy-Item -Force $UserGuide (Join-Path $StageDir "USER_GUIDE.md")
}

# Optional PFX Authenticode Signing helper
$PfxB64 = if ($env:WINDOWS_CERT_PFX_BASE64) { $env:WINDOWS_CERT_PFX_BASE64 } else { $env:WINDOWS_CERT_PFX }
$PfxPass = $env:WINDOWS_CERT_PASSWORD
$TempPfx = $null

function Find-SignTool {
    $cmd = Get-Command signtool.exe -ErrorAction SilentlyContinue
    if ($cmd) { return $cmd.Source }
    $kits = Get-ChildItem "C:\Program Files (x86)\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue | Sort-Object FullName -Descending | Select-Object -First 1
    if ($kits) { return $kits.FullName }
    return $null
}

function Invoke-PfxSign {
    param([string[]]$Files)
    if (-not $TempPfx) { return }
    $SignTool = Find-SignTool
    if (-not $SignTool) { throw "signtool.exe not found on runner." }
    foreach ($f in $Files) {
        Write-Host "  -> Authenticode signing: $f"
        & $SignTool sign /f $TempPfx /p $PfxPass /fd SHA256 /tr http://timestamp.digicert.com /td SHA256 $f
        if ($LASTEXITCODE -ne 0) { throw "signtool failed for $f" }
    }
}

try {
    if ($PfxB64 -and $PfxPass) {
        Write-Host "=== [Windows] Decoding PFX certificate for Authenticode signing ==="
        $TempPfx = Join-Path ([System.IO.Path]::GetTempPath()) ("miniscratch-" + [Guid]::NewGuid().ToString() + ".pfx")
        [IO.File]::WriteAllBytes($TempPfx, [Convert]::FromBase64String($PfxB64))

        $BinariesToSign = @(
            (Join-Path $StageDir "MiniScratch.exe"),
            (Join-Path $StageDir "MiniScratch MIDI Bridge.exe"),
            (Join-Path $StageDir "CLI\miniscratch_probe.exe"),
            (Join-Path $StageDir "CLI\miniscratchd.exe")
        )
        $Vst3Dlls = Get-ChildItem -Path (Join-Path $StageDir "VST3") -Recurse -File -Filter "*.vst3" | ForEach-Object { $_.FullName }
        Invoke-PfxSign ($BinariesToSign + $Vst3Dlls)
    } else {
        Write-Host "[Windows] No PFX cert secrets provided (skipping local signtool; Azure Trusted Signing may run in CI)."
    }

    # Build portable ZIP
    $ZipOut = Join-Path $DistDir "MiniScratch-Windows-x64.zip"
    if (Test-Path $ZipOut) { Remove-Item -Force $ZipOut }
    Write-Host "=== [Windows] Creating $ZipOut ==="
    Compress-Archive -Path "$StageDir\*" -DestinationPath $ZipOut -Force

    # Build Inno Setup Installer EXE
    if (-not $SkipInstaller) {
        $Iscc = Get-Command iscc.exe -ErrorAction SilentlyContinue
        if (-not $Iscc) {
            $DefaultIscc = "C:\Program Files (x86)\Inno Setup 6\ISCC.exe"
            if (Test-Path $DefaultIscc) { $Iscc = Get-Item $DefaultIscc }
        }
        if ($Iscc) {
            Write-Host "=== [Windows] Building Inno Setup installer (v$Version) ==="
            $IssFile = Join-Path $RootDir "packaging\windows\miniscratch.iss"
            & $Iscc.FullName "/DMyAppVersion=$Version" "/DStageDir=$StageDir" "/DOutputDir=$DistDir" $IssFile
            if ($LASTEXITCODE -ne 0) { throw "ISCC failed with exit code $LASTEXITCODE" }

            $SetupExe = Join-Path $DistDir "MiniScratch-Windows-x64-Setup.exe"
            if ($TempPfx -and (Test-Path $SetupExe)) {
                Invoke-PfxSign @($SetupExe)
            }
            Write-Host "  Installer: $SetupExe"
        } else {
            Write-Host "[Windows] Inno Setup (ISCC.exe) not found; skipping installer .exe."
        }
    }
} finally {
    if ($TempPfx -and (Test-Path $TempPfx)) {
        Remove-Item -Force $TempPfx -ErrorAction SilentlyContinue
    }
}

Write-Host "=== [Windows] Packaging Complete ==="
