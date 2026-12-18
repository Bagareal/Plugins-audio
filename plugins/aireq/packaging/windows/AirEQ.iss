; Inno Setup script for the Windows installer.
; Build: iscc /DAppVersion=0.2.0 /DSourceDir=<build>\AirEQ_artefacts\Release /DOutputDir=<dir> packaging\windows\AirEQ.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif

[Setup]
; Keep this AppId the same in every version: it lets a new installer update the old one.
AppId={{6C1F3B2A-8E4D-4F7A-9B21-5D3E0A7C4B19}
AppName=Air EQ
AppVersion={#AppVersion}
AppPublisher=Bagareal
AppPublisherURL=https://github.com/Bagareal/Air-EQ
DefaultDirName={autopf}\Bagareal\Air EQ
DefaultGroupName=Air EQ
DisableProgramGroupPage=yes
OutputDir={#OutputDir}
OutputBaseFilename=AirEQ-{#AppVersion}-windows-setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName=Air EQ
CloseApplications=yes

[Types]
Name: "full"; Description: "VST3 plug-in and standalone app"
Name: "custom"; Description: "Choose"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (Ableton Live, Cubase, Reaper, FL Studio...)"; Types: full custom; Flags: fixed
Name: "app"; Description: "Standalone app"; Types: full

[Files]
Source: "{#SourceDir}\VST3\Air EQ.vst3\*"; DestDir: "{commoncf64}\VST3\Air EQ.vst3"; Components: vst3; Flags: recursesubdirs createallsubdirs ignoreversion
Source: "{#SourceDir}\Standalone\Air EQ.exe"; DestDir: "{app}"; Components: app; Flags: ignoreversion

[Icons]
Name: "{group}\Air EQ"; Filename: "{app}\Air EQ.exe"; Components: app
Name: "{group}\Uninstall Air EQ"; Filename: "{uninstallexe}"

[UninstallDelete]
Type: filesandordirs; Name: "{commoncf64}\VST3\Air EQ.vst3"
