; DataReel Desktop (DRDesk) installer (Inno Setup 6), 64-bit Windows 10
; and 11.
;
; The installer packs the files of a CMake install, it does not build
; anything. Build and install DRDesk first (see README.md in this
; folder), then from this folder:
;
;   build_installer.bat <stage folder> <vc_redist.x64.exe> <EPDB windows setup.exe>
;
; or call ISCC directly:
;
;   "C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DStageDir=C:\path\stage ^
;       /DRedist=C:\path\vc_redist.x64.exe ^
;       /DEpdbSetup=C:\path\encrypted_password_database_2026_108_windows_setup.exe drdesk.iss
;
; The Secure Browser's password database and encrypted profiles use
; epdb_auth_tool.exe, fcrypt.exe and fdecrypt.exe, and it runs them only
; from Program Files\DataReel\Encrypted Password Database (and
; Program Files\DataReel\fcrypt). The EPDB setup installs all three
; (it bundles the fcrypt release), so this setup carries the EPDB setup
; and runs it: EPDB keeps its own install, upgrades and uninstaller.
;
; The stage folder holds sbrowser\ (the DataReel Secure Browser with its
; manifest), as CMake installs it; the sample applications are not
; shipped. The output is output\drdesk-<version>-windows_setup.exe.
;
; User data is never touched: the Secure Browser keeps its sites and
; settings in %APPDATA%\sbrowser, and an upgrade or the uninstaller
; leaves them in place.

#define AppVersion "2.0.0"
#define AppName "DataReel Desktop"
#define SbName "DataReel Secure Browser"

#ifndef StageDir
  #error Define StageDir, the CMake install folder: ISCC /DStageDir=... /DRedist=... drdesk.iss
#endif
#ifndef Redist
  #error Define Redist, the path of vc_redist.x64.exe
#endif
#ifndef EpdbSetup
  #error Define EpdbSetup, the Encrypted Password Database Windows setup (it installs epdb_auth_tool, fcrypt and fdecrypt)
#endif

[Setup]
; Keep this AppId for every release so a new setup upgrades in place
AppId={{94E98081-452A-4A51-83C7-721B564DE267}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} (DRDesk) {#AppVersion}
AppPublisher=DataReel Software Development
AppPublisherURL=https://datareel.com
AppSupportURL=https://datareel.com/drdesk/index.php
AppCopyright=Copyright (c) 2001-2026 DataReel Software Development
VersionInfoVersion={#AppVersion}
VersionInfoCompany=DataReel Software Development
DefaultDirName={autopf}\DataReel\DataReel Desktop
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
; The Secure Browser must be in a folder that user accounts cannot
; change (Program Files), so the setup always runs as administrator
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
; Windows 10 version 1903 or later (WebView2, UTF-8)
MinVersion=10.0.18362
OutputBaseFilename=drdesk-{#AppVersion}-windows_setup
OutputDir=output
LicenseFile=..\..\LICENSE
SetupIconFile=..\..\images\icons\datareel.ico
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
CloseApplications=yes
UninstallDisplayName={#AppName} (DRDesk) {#AppVersion}
UninstallDisplayIcon={app}\sbrowser\sbrowser.exe

[Tasks]
Name: "epdb"; Description: "Install or update the Encrypted Password Database and fcrypt (the Secure Browser's password database and encrypted profiles need them)"; GroupDescription: "Tools for the Secure Browser:"
Name: "desktopicon"; Description: "Desktop icon for the {#SbName}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
; The Secure Browser folder exactly as installed by CMake: the guard
; checks every file against sbrowser.manifest before it starts
Source: "{#StageDir}\sbrowser\*"; DestDir: "{app}\sbrowser"; Flags: ignoreversion recursesubdirs
Source: "..\..\README.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\..\CHANGELOG.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion
Source: "..\..\sbrowser\README.md"; DestDir: "{app}\docs"; DestName: "sbrowser_README.md"; Flags: ignoreversion
Source: "..\..\sbrowser\docs\security.md"; DestDir: "{app}\docs"; DestName: "sbrowser_security.md"; Flags: ignoreversion
Source: "..\..\AGENTS.md"; DestDir: "{app}\docs"; Flags: ignoreversion
Source: "..\..\docs\ai\*.md"; DestDir: "{app}\docs\ai"; Flags: ignoreversion
Source: "{#EpdbSetup}"; DestDir: "{tmp}"; DestName: "epdb_setup.exe"; Flags: deleteafterinstall; Tasks: epdb
Source: "{#Redist}"; DestDir: "{tmp}"; DestName: "vc_redist.x64.exe"; Flags: deleteafterinstall; Check: VCRuntimeNeeded

[InstallDelete]
; The Secure Browser files of the release installed before, so the
; folder matches the new manifest exactly
Type: filesandordirs; Name: "{app}\sbrowser"

[Icons]
Name: "{group}\{#SbName}"; Filename: "{app}\sbrowser\sbrowser.exe"; WorkingDir: "{app}\sbrowser"
Name: "{group}\Secure Browser Help"; Filename: "{app}\sbrowser\help\index.html"
Name: "{group}\{cm:UninstallProgram,{#AppName}}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#SbName}"; Filename: "{app}\sbrowser\sbrowser.exe"; WorkingDir: "{app}\sbrowser"; Tasks: desktopicon

[Run]
Filename: "{tmp}\vc_redist.x64.exe"; Parameters: "/install /quiet /norestart"; StatusMsg: "Installing the Microsoft Visual C++ runtime..."; Flags: waituntilterminated; Check: VCRuntimeNeeded
Filename: "{tmp}\epdb_setup.exe"; Parameters: "/VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP-"; StatusMsg: "Installing the Encrypted Password Database and fcrypt..."; Flags: waituntilterminated; Tasks: epdb
Filename: "{app}\sbrowser\sbrowser.exe"; Description: "{cm:LaunchProgram,{#SbName}}"; WorkingDir: "{app}\sbrowser"; Flags: nowait postinstall skipifsilent unchecked

[Code]
// The programs are built with MSVC 14.4x or later (Visual Studio 2022
// or 2026) and need a VC++ 2015-2026 x64 runtime of version 14.40 or newer
// After the install: warn when the tools the Secure Browser needs are
// still missing (the EPDB task was not chosen and EPDB is not installed)
procedure CurStepChanged(CurStep: TSetupStep);
var
  Dir: String;
begin
  if CurStep <> ssPostInstall then exit;
  Dir := ExpandConstant('{commonpf64}\DataReel\Encrypted Password Database\');
  if not FileExists(Dir + 'epdb_auth_tool.exe') then
    MsgBox('The Encrypted Password Database is not installed. The Secure Browser needs its ' +
      'epdb_auth_tool, fcrypt and fdecrypt for the password database and encrypted profiles. ' +
      'Run this setup again with "Install or update the Encrypted Password Database and fcrypt", ' +
      'or install EPDB from https://datareel.com.', mbInformation, MB_OK);
end;

function VCRuntimeNeeded: Boolean;
var
  Installed, Minor: Cardinal;
begin
  Result := True;
  if RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Installed', Installed) and
     (Installed = 1) and
     RegQueryDWordValue(HKLM64, 'SOFTWARE\Microsoft\VisualStudio\14.0\VC\Runtimes\x64', 'Minor', Minor) then
    Result := Minor < 40;
end;
