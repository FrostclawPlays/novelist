# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 FrostclawPlays

<#
.SYNOPSIS
Builds the Windows installer and the zip archive of Novelist from a finished Release build.

.DESCRIPTION
Stages the program with "cmake --install", adds the Qt libraries with windeployqt and the
Visual C++ runtime next to them, writes Novelist-<version>-windows-x64.zip, and (unless
-SkipInstaller is given) Novelist-<version>-windows-x64-setup.exe with Inno Setup 6.
Both files and SHA256SUMS.txt end up in the output folder.

.EXAMPLE
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 -DCMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
cmake --build build --config Release
powershell -ExecutionPolicy Bypass -File packaging\windows\build-installer.ps1
#>
param(
    [string]$BuildDir = "build",
    [string]$OutDir = "dist",
    # Folder with windeployqt.exe. By default the one on PATH, or in QT_ROOT_DIR\bin.
    [string]$QtBin = "",
    # Only stage the program and write the zip archive.
    [switch]$SkipInstaller
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$root = (Resolve-Path (Join-Path $PSScriptRoot "..\..")).Path
$BuildDir = (Resolve-Path $BuildDir).Path
New-Item -ItemType Directory -Force -Path $OutDir | Out-Null
$OutDir = (Resolve-Path $OutDir).Path

function Invoke-Native {
    param([string]$Program, [string[]]$Arguments)
    & $Program @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "$Program failed with exit code $LASTEXITCODE"
    }
}

# The version comes from CMakeLists.txt, the one place that defines it.
$cmakeText = Get-Content (Join-Path $root "CMakeLists.txt") -Raw
if ($cmakeText -notmatch 'project\(Novelist VERSION ([0-9][0-9.]*)') {
    throw "Could not find the version in CMakeLists.txt"
}
$version = $Matches[1]
Write-Host "Novelist $version"

# ---- Stage the program ----
$stageRoot = Join-Path $OutDir "stage"
$stage = Join-Path $stageRoot "Novelist"
if (Test-Path $stageRoot) {
    Remove-Item -Recurse -Force $stageRoot
}
Invoke-Native "cmake" @("--install", $BuildDir, "--config", "Release", "--prefix", $stage)

# ---- Qt libraries and plugins ----
$deployTool = $null
if ($QtBin) {
    $deployTool = Join-Path $QtBin "windeployqt.exe"
} elseif ($env:QT_ROOT_DIR -and (Test-Path (Join-Path $env:QT_ROOT_DIR "bin\windeployqt.exe"))) {
    $deployTool = Join-Path $env:QT_ROOT_DIR "bin\windeployqt.exe"
} else {
    $found = Get-Command "windeployqt.exe" -ErrorAction SilentlyContinue
    if ($found) { $deployTool = $found.Source }
}
if (-not $deployTool -or -not (Test-Path $deployTool)) {
    throw "windeployqt.exe not found. Pass -QtBin <Qt folder>\bin or put it on PATH."
}
Invoke-Native $deployTool @("--release", "--no-translations", "--no-opengl-sw", "--no-compiler-runtime",
                            (Join-Path $stage "novelist.exe"))

# ---- Visual C++ runtime, next to the program (app-local deployment) ----
function Find-CrtFolder {
    $vswhere = Join-Path ${env:ProgramFiles(x86)} "Microsoft Visual Studio\Installer\vswhere.exe"
    if (-not (Test-Path $vswhere)) { return $null }
    $install = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
    if (-not $install) { return $null }
    $redist = Join-Path $install "VC\Redist\MSVC"
    if (-not (Test-Path $redist)) { return $null }
    $versions = Get-ChildItem $redist -Directory | Where-Object { $_.Name -match '^\d+\.\d+\.\d+' } |
        Sort-Object { [version]$_.Name } -Descending
    foreach ($versionDir in $versions) {
        $crt = Get-ChildItem (Join-Path $versionDir.FullName "x64") -Directory -Filter "Microsoft.VC*.CRT" -ErrorAction SilentlyContinue |
            Select-Object -First 1
        if ($crt) { return $crt.FullName }
    }
    return $null
}
$crt = Find-CrtFolder
if (-not $crt) {
    throw "The Visual C++ runtime was not found. Install Visual Studio 2022 with the C++ tools."
}
Write-Host "Visual C++ runtime from $crt"
Copy-Item (Join-Path $crt "*.dll") $stage

# ---- Check that the folder is complete ----
$required = @("novelist.exe", "Qt6Core.dll", "Qt6Gui.dll", "Qt6Widgets.dll", "platforms\qwindows.dll",
              "vcruntime140.dll", "msvcp140.dll", "LICENSE.txt", "README.md", "THIRD-PARTY-NOTICES.txt",
              "licenses\LGPL-3.0.txt")
$missing = $required | Where-Object { -not (Test-Path (Join-Path $stage $_)) }
if ($missing) {
    throw "The staged program is missing: $($missing -join ', ')"
}

# ---- Zip archive ----
$zip = Join-Path $OutDir "Novelist-$version-windows-x64.zip"
if (Test-Path $zip) { Remove-Item -Force $zip }
Add-Type -AssemblyName System.IO.Compression.FileSystem
[System.IO.Compression.ZipFile]::CreateFromDirectory($stage, $zip, [System.IO.Compression.CompressionLevel]::Optimal, $true)
Write-Host "Wrote $zip"

# ---- Installer ----
if (-not $SkipInstaller) {
    $iscc = $null
    $found = Get-Command "ISCC.exe" -ErrorAction SilentlyContinue
    if ($found) { $iscc = $found.Source }
    if (-not $iscc) {
        foreach ($candidate in @(
                (Join-Path ${env:ProgramFiles(x86)} "Inno Setup 6\ISCC.exe"),
                (Join-Path $env:ProgramFiles "Inno Setup 6\ISCC.exe"),
                (Join-Path $env:LOCALAPPDATA "Programs\Inno Setup 6\ISCC.exe"))) {
            if (Test-Path $candidate) { $iscc = $candidate; break }
        }
    }
    if (-not $iscc) {
        throw "Inno Setup 6 (ISCC.exe) not found. Install it from https://jrsoftware.org/isinfo.php or use -SkipInstaller."
    }
    Invoke-Native $iscc @("/Qp", "/DAppVersion=$version", "/DSourceDir=$stage", "/DOutputDir=$OutDir",
                          (Join-Path $PSScriptRoot "novelist.iss"))
}

# ---- Checksums ----
$sums = Get-ChildItem $OutDir -File | Where-Object { $_.Extension -in ".exe", ".zip" } | Sort-Object Name |
    ForEach-Object { "{0}  {1}" -f (Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.Name }
Set-Content -Path (Join-Path $OutDir "SHA256SUMS.txt") -Value $sums -Encoding ascii
Write-Host ($sums -join [Environment]::NewLine)
