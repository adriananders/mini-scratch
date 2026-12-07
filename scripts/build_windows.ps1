# Build Windows Desktop targets (Standalone, VST3, MIDI Bridge, Probe, Headless, Tests — no AU)
param(
    [string]$Config = "Release",
    [string]$BuildDir = "build-win"
)

$ErrorActionPreference = "Stop"

cmake -B $BuildDir -G Ninja `
  -DCMAKE_BUILD_TYPE=$Config `
  -DCMAKE_EXPORT_COMPILE_COMMANDS=ON `
  -DMINISCRATCH_BUILD_TESTS=ON `
  -DMINISCRATCH_BUILD_TOOLS=ON

cmake --build $BuildDir --parallel
ctest --test-dir $BuildDir --output-on-failure
Write-Host "=== Windows Build Complete ($BuildDir) ==="
