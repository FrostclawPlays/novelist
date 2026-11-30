# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 FrostclawPlays

<#
.SYNOPSIS
Installs the setup program silently, starts the installed program, and uninstalls it again.

.DESCRIPTION
Fails when the installer does not run, a file is missing, novelist.exe does not start (for
example because a library is missing), or the uninstaller leaves the program behind.

.EXAMPLE
powershell -ExecutionPolicy Bypass -File packaging\windows\test-installer.ps1 -Installer dist\Novelist-1.0-windows-x64-setup.exe
#>
param(
    [Parameter(Mandatory = $true)][string]$Installer,
    # The version that "novelist.exe --version" must report. By default the version in the file name.
    [string]$Version = ""
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

$Installer = (Resolve-Path $Installer).Path
if (-not $Version) {
    if ((Split-Path $Installer -Leaf) -notmatch '^Novelist-([0-9][0-9.]*)-windows') {
        throw "Cannot read the version from the installer name. Pass -Version."
    }
    $Version = $Matches[1]
}

$work = Join-Path ([IO.Path]::GetTempPath()) ("novelist-installer-test-" + [Guid]::NewGuid().ToString("N").Substring(0, 8))
$target = Join-Path $work "Novelist"
New-Item -ItemType Directory -Force -Path $work | Out-Null

function Wait-ForGone {
    param([string]$Path, [int]$Seconds)
    $deadline = (Get-Date).AddSeconds($Seconds)
    while ((Test-Path $Path) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
    return -not (Test-Path $Path)
}

try {
    # ---- Install ----
    $log = Join-Path $work "install.log"
    $install = Start-Process -FilePath $Installer -Wait -PassThru -ArgumentList @(
        "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/SP-", "/CURRENTUSER", "/NOICONS",
        "/DIR=`"$target`"", "/LOG=`"$log`"")
    if ($install.ExitCode -ne 0) {
        if (Test-Path $log) { Get-Content $log -Tail 40 }
        throw "The installer exited with code $($install.ExitCode)"
    }
    foreach ($file in @("novelist.exe", "Qt6Core.dll", "platforms\qwindows.dll", "vcruntime140.dll", "LICENSE.txt", "unins000.exe")) {
        if (-not (Test-Path (Join-Path $target $file))) { throw "Not installed: $file" }
    }
    Write-Host "Installed to $target"

    # ---- Start the program ----
    # Qt prints the version to the redirected output instead of opening a message box.
    $env:QT_COMMAND_LINE_PARSER_NO_GUI_MESSAGE_BOXES = "1"
    $out = Join-Path $work "version.txt"
    $err = Join-Path $work "version-error.txt"
    $process = Start-Process -FilePath (Join-Path $target "novelist.exe") -ArgumentList "--version" `
        -RedirectStandardOutput $out -RedirectStandardError $err -PassThru
    $null = $process.Handle  # keeps the exit code readable after the process ends
    if (-not $process.WaitForExit(60000)) {
        $process.Kill()
        throw "novelist.exe --version did not finish within 60 seconds (is a dialog waiting?)"
    }
    $parts = @((Get-Content $out -Raw -ErrorAction SilentlyContinue), (Get-Content $err -Raw -ErrorAction SilentlyContinue)) |
        Where-Object { $_ }
    $text = ($parts -join "`n").Trim()
    Write-Host "novelist.exe --version printed: $text (exit code $($process.ExitCode))"
    if ($process.ExitCode -ne 0) { throw "novelist.exe exited with code $($process.ExitCode)" }
    if ($text -notmatch [regex]::Escape("novelist $Version")) {
        throw "Expected 'novelist $Version' in the output of novelist.exe --version"
    }

    # ---- Uninstall ----
    Start-Process -FilePath (Join-Path $target "unins000.exe") -Wait -ArgumentList @(
        "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART") | Out-Null
    # The uninstaller hands over to a temporary copy of itself, so wait for the files to go.
    if (-not (Wait-ForGone (Join-Path $target "novelist.exe") 60)) {
        throw "The uninstaller left novelist.exe behind"
    }
    Write-Host "Uninstalled"
}
finally {
    Remove-Item Env:QT_COMMAND_LINE_PARSER_NO_GUI_MESSAGE_BOXES -ErrorAction SilentlyContinue
    Remove-Item -Recurse -Force $work -ErrorAction SilentlyContinue
}
Write-Host "Installer test passed"
