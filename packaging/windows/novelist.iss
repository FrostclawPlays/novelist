; SPDX-License-Identifier: GPL-3.0-or-later
; Copyright (C) 2026 FrostclawPlays
;
; Inno Setup script for the Windows installer. build-installer.ps1 runs it:
;   ISCC.exe /DAppVersion=1.0 /DSourceDir=<deployed program folder> novelist.iss

#ifndef AppVersion
  #error Pass the version with /DAppVersion=<version>.
#endif
#ifndef SourceDir
  #error Pass the folder with the deployed program with /DSourceDir=<folder>.
#endif
#ifndef OutputDir
  #define OutputDir AddBackslash(SourcePath) + "..\..\dist"
#endif
#define RepoRoot AddBackslash(SourcePath) + "..\.."

[Setup]
AppId={{265CC54A-7126-4A5E-873B-91E03A397589}
AppName=Novelist
AppVersion={#AppVersion}
AppVerName=Novelist {#AppVersion}
AppPublisher=FrostclawPlays
AppPublisherURL=https://github.com/FrostclawPlays/novelist
AppSupportURL=https://github.com/FrostclawPlays/novelist/issues
AppUpdatesURL=https://github.com/FrostclawPlays/novelist/releases
AppCopyright=Copyright (C) 2026 FrostclawPlays
DefaultDirName={autopf}\Novelist
DefaultGroupName=Novelist
DisableProgramGroupPage=yes
LicenseFile={#RepoRoot}\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename=Novelist-{#AppVersion}-windows-x64-setup
SetupIconFile={#RepoRoot}\packaging\windows\novelist.ico
UninstallDisplayIcon={app}\novelist.exe
UninstallDisplayName=Novelist
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
; Installs for the current user without an administrator prompt. The first page of the
; wizard offers an installation for all users.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\Novelist"; Filename: "{app}\novelist.exe"
Name: "{autodesktop}\Novelist"; Filename: "{app}\novelist.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\novelist.exe"; Description: "{cm:LaunchProgram,Novelist}"; Flags: nowait postinstall skipifsilent
