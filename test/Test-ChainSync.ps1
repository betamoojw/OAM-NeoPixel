#!/usr/bin/env pwsh
# Open #
# +----+  Test-ChainSync
# # KNX   2026 OpenKNX - Erkan Colak
#
# FILEPATH: test/Test-ChainSync.ps1

<#
.SYNOPSIS
    OpenKNX NeoPixel - host test of the Effektkette EM sync (master EM bytes, band, slave cue follow).

.DESCRIPTION
    Compiles test/test_chain_sync.cpp with src/EffektketteSync.h and the OFM sources EffektManager.cpp,
    Segment.cpp, VirtualStrip.cpp and effects/EffectSolid.cpp (C++17, ASan/UBSan where the compiler
    supports it) and checks:

      master:     bytes 9-11 = running EM, cue number, cue brightness (0/0/0 idle), also after a cue
                  trigger, a pause and an EM-to-EM chain; the virtual band stays while the EM runs;
      own EM:     without the keep flag an EM pauses the band and restores it after stop, also when
                  the flag is set while the EM runs;
      slave:      own cue for EM/cue number (disabled, suspended, out-of-range and null data give none),
                  restart only on another EM/cue or a changed effect, the cue keeps the slave's band;
      payload:    a telegram shorter than 9 bytes is rejected, 9-11 bytes are padded with 0 (= no EM),
                  14 bytes are cut to the 12 in use;
      follow:     a slave follows the master in mode 2 unless "Lokal hat Vorrang" after a local command,
                  and leaves a master EM state after 10 s without a telegram (also across the
                  millis() wrap);
      brightness: intent x global, then x cue brightness as the master renders it, also outside the
                  receive path; without following the cue brightness is 255.

    Stubs (Arduino.h with a settable millis(), OpenKNX.h, HardwareConfig.h) go to a temporary folder,
    the repository is not changed.

.PARAMETER Root
    Repository root to read the sources from (default: the folder above this script).

.PARAMETER KeepTemp
    Keep the temporary folder (path in the output) for inspection.

.EXAMPLE
    pwsh test/Test-ChainSync.ps1

.NOTES
    Author: Erkan Colak
    Needs clang++ or g++ in PATH (or the compiler in $env:CXX).
    Exit code: 0 = passed, 1 = check(s) failed or the build failed, 2 = compiler or source missing.
#>

[CmdletBinding()]
param(
    [Parameter(Mandatory = $false)]
    [string]$Root = "",

    [Parameter(Mandatory = $false)]
    [switch]$KeepTemp
)

$ErrorActionPreference = 'Stop'

function OpenKNX_ShowLogo($AddCustomText = $null) {
    Write-Host ""
    Write-Host "Open " -NoNewline
    Write-Host "$( [char]::ConvertFromUtf32(0x25A0) )" -ForegroundColor Green
    $unicodeString = "$( [char]::ConvertFromUtf32(0x252C) )$( [char]::ConvertFromUtf32(0x2500) )$( [char]::ConvertFromUtf32(0x2500) )$( [char]::ConvertFromUtf32(0x2500) )$( [char]::ConvertFromUtf32(0x2500) )$( [char]::ConvertFromUtf32(0x2534) ) "
    if ($AddCustomText) { Write-Host "$($unicodeString) $($AddCustomText)" -ForegroundColor Green }
    else { Write-Host "$($unicodeString)" -ForegroundColor Green }
    Write-Host "$( [char]::ConvertFromUtf32(0x25A0) )" -NoNewline -ForegroundColor Green
    Write-Host " KNX"
    Write-Host ""
}

OpenKNX_ShowLogo "Effektkette Sync Test"

if (-not $Root) { $Root = Split-Path -Parent $PSScriptRoot }
$ofm = Join-Path $Root 'lib/OFM-NeoPixel/src'
$src = Join-Path $Root 'src'
$testFile = Join-Path $Root 'test/test_chain_sync.cpp'
$onWindows = [System.Environment]::OSVersion.Platform -eq [System.PlatformID]::Win32NT
$utf8 = New-Object System.Text.UTF8Encoding($false)

$cxx = $null
if ($env:CXX) {
    $cmd = Get-Command $env:CXX -ErrorAction SilentlyContinue
    if ($cmd) { $cxx = $cmd.Path }
}
if (-not $cxx) {
    foreach ($name in @('clang++', 'g++')) {
        $cmd = Get-Command $name -ErrorAction SilentlyContinue
        if ($cmd) { $cxx = $cmd.Path; break }
    }
}
if (-not $cxx) {
    Write-Host "MISSING: clang++ or g++ in PATH" -ForegroundColor Red
    exit 2
}

$sources = @(
    $testFile,
    (Join-Path $ofm 'EffektManager.cpp'),
    (Join-Path $ofm 'Segment.cpp'),
    (Join-Path $ofm 'VirtualStrip.cpp'),
    (Join-Path $ofm 'effects/EffectSolid.cpp')
)
foreach ($file in ($sources + @((Join-Path $src 'EffektketteSync.h')))) {
    if (-not (Test-Path -LiteralPath $file -PathType Leaf)) {
        Write-Host "MISSING: $file" -ForegroundColor Red
        exit 2
    }
}

$arduinoStub = @'
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
extern uint32_t g_millis; // set by the test
inline uint32_t millis() { return g_millis; }
template <typename T> inline T constrain(T value, T lo, T hi) { return std::max(lo, std::min(hi, value)); }
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef pgm_read_word
#define pgm_read_word(p) (*(const uint16_t*)(p))
#endif
'@

$hardwareStub = @'
#pragma once
#define HW_LEVELSHIFTER_NONE 0
#define HW_LEVELSHIFTER_TXS0108E 1
#define HW_LEVELSHIFTER_SN74HCT125 2
#define HW_LEVELSHIFTER_SN74AHCT125 3
#define HW_LEVELSHIFTER_SN74LV8T245 4
'@

$openKnxStub = @'
#pragma once
#define logErrorP(...) ((void)0)
#define logDebugP(...) ((void)0)
#define logWarningP(...) ((void)0)
#define logInfoP(...) ((void)0)
inline int freeMemory() { return 1024 * 1024; }
'@

$tempRoot = Join-Path ([System.IO.Path]::GetTempPath()) ("neopixel-chain-test-" + [Guid]::NewGuid().ToString('N').Substring(0, 8))
$exitCode = 1
try {
    New-Item -ItemType Directory -Path $tempRoot -Force | Out-Null
    [System.IO.File]::WriteAllText((Join-Path $tempRoot 'Arduino.h'), $arduinoStub, $utf8)
    [System.IO.File]::WriteAllText((Join-Path $tempRoot 'OpenKNX.h'), $openKnxStub, $utf8)
    [System.IO.File]::WriteAllText((Join-Path $tempRoot 'HardwareConfig.h'), $hardwareStub, $utf8)

    $exe = Join-Path $tempRoot 'chain-test'
    if ($onWindows) { $exe += '.exe' }
    $compileArgs = @('-std=c++17', '-ffunction-sections', '-I', $tempRoot, '-I', $ofm, '-I', $src) + $sources + @('-o', $exe)
    # Drop unreferenced functions: the driver side of VirtualStrip (PhysicalStrip) is not linked
    if ($IsMacOS) { $compileArgs += '-Wl,-dead_strip' } else { $compileArgs += '-Wl,--gc-sections' }
    # ASan/UBSan where the host toolchain has them
    if (-not $onWindows) { $compileArgs = @('-fsanitize=address,undefined', '-fno-omit-frame-pointer') + $compileArgs }

    $runCode = 1
    $prev = $ErrorActionPreference
    $ErrorActionPreference = 'Continue'
    & $cxx @compileArgs
    $buildCode = $LASTEXITCODE
    if ($buildCode -eq 0) {
        & $exe
        $runCode = $LASTEXITCODE
    }
    $ErrorActionPreference = $prev

    if ($buildCode -ne 0) { Write-Host "FAIL: build of the Effektkette sync test (exit $buildCode)" -ForegroundColor Red }
    elseif ($runCode -ne 0) { Write-Host "FAIL: Effektkette sync checks (exit $runCode)" -ForegroundColor Red }
    else { $exitCode = 0 }
}
finally {
    if ($KeepTemp) { Write-Host "Temporary folder kept: $tempRoot" }
    else { Remove-Item -LiteralPath $tempRoot -Recurse -Force -ErrorAction SilentlyContinue }
}
exit $exitCode
