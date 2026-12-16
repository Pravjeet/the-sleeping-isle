; Windows installer for The Sleeping Isle (Inno Setup 6).
; Build:  ISCC.exe Tools\Installer\SleepingIsle.iss   (after packaging the game into Build\Package)
; Output: Build\Installer\SleepingIsle_Setup.exe (+ SleepingIsle_Setup-N.bin parts, keep them together)

#define AppName "The Sleeping Isle"
#define AppVersion "1.0.0"
#define AppPublisher "Your Name Here"
#define GameExe "PCGCabin.exe"
#define PackageDir "..\..\Build\Package\Windows"

[Setup]
AppId={{6B0E3C2A-8F4D-4C55-9B1E-5A7D2E1F9C3B}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher={#AppPublisher}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
UninstallDisplayIcon={app}\{#GameExe}
UninstallDisplayName={#AppName}
OutputDir=..\..\Build\Installer
OutputBaseFilename=SleepingIsle_Setup
; The game is several GB of already-compressed data: fast compression, split into 2 GB parts.
Compression=lzma2/fast
SolidCompression=no
DiskSpanning=yes
DiskSliceSize=max
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
; "Setup.exe /CURRENTUSER" installs for this user only, without admin rights.
PrivilegesRequiredOverridesAllowed=commandline
MinVersion=10.0
WizardStyle=modern
ExtraDiskSpaceRequired=104857600

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
Source: "{#PackageDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#GameExe}"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#GameExe}"; Tasks: desktopicon

[Run]
; Visual C++ / DirectX runtimes the engine needs (installs quietly; skipped if already present).
Filename: "{app}\Engine\Extras\Redist\en-us\UEPrereqSetup_x64.exe"; Parameters: "/quiet /norestart"; StatusMsg: "Installing required Windows components..."; Flags: waituntilterminated skipifdoesntexist; Check: IsAdminInstallMode
Filename: "{app}\{#GameExe}"; Description: "{cm:LaunchProgram,{#AppName}}"; Flags: nowait postinstall skipifsilent
