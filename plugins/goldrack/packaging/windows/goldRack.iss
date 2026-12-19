; Inno Setup script for the Windows installer.
; Build: iscc /DAppVersion=0.2.0 /DSourceDir=<build>\goldRack_artefacts\Release /DOutputDir=<dir> packaging\windows\goldRack.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

[Setup]
; Keep this AppId the same in every version: it lets a new installer update the old one.
AppId={{7FBDDB0E-8615-4699-9FAB-8462317BA3F7}
AppName=goldRack
AppVersion={#AppVersion}
AppPublisher=Bagareal
AppPublisherURL=https://github.com/Bagareal/goldRack
DefaultDirName={autopf}\Bagareal\goldRack
DefaultGroupName=goldRack
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=goldRack-{#AppVersion}-windows-setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=goldRack
CloseApplications=yes

[Types]
Name: "full"; Description: "VST3 plug-in and standalone app"
Name: "custom"; Description: "Choose"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (Ableton Live, Cubase, Reaper, FL Studio...)"; Types: full custom; Flags: fixed
Name: "app"; Description: "Standalone app"; Types: full

[Files]
Source: "{#SourceDir}\VST3\goldRack.vst3\*"; DestDir: "{commoncf64}\VST3\goldRack.vst3"; Components: vst3; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#SourceDir}\Standalone\goldRack.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\goldRack"; Filename: "{app}\goldRack.exe"; Components: app
Name: "{group}\Uninstall goldRack"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\goldRack.vst3"
