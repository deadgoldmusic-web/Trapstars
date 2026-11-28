; TRAP STARS — Windows installer (Inno Setup 6)
; Build:  iscc installer\windows\TrapStars.iss   (after building the Release plug-in)
; Version comes from the TS_VERSION environment variable (default 1.0.0).

#define AppVersion GetEnv("TS_VERSION")
#if AppVersion == ""
  #define AppVersion "1.0.0"
#endif
#define Artefacts "..\..\build\TrapStars_artefacts\Release"

[Setup]
AppId={{6C1E7B5A-3F0D-4B8E-9A2C-7D54A1E9F3B2}
AppName=TRAP STARS
AppVersion={#AppVersion}
AppPublisher=TrapStars Audio
DefaultDirName={autopf}\TRAP STARS
DefaultGroupName=TRAP STARS
DisableProgramGroupPage=yes
OutputDir=..\..\dist
OutputBaseFilename=TRAP-STARS-{#AppVersion}-Windows-Setup
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
WizardStyle=modern
Compression=lzma2
SolidCompression=yes
UninstallDisplayName=TRAP STARS

[Types]
Name: "full"; Description: "VST3 plug-in + Standalone app"
Name: "custom"; Description: "Custom"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3 plug-in (for your DAW)"; Types: full custom; Flags: fixed
Name: "standalone"; Description: "Standalone app"; Types: full

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut for the Standalone app"; Components: standalone; Flags: unchecked

[Files]
Source: "{#Artefacts}\VST3\TRAP STARS.vst3\*"; DestDir: "{commoncf64}\VST3\TRAP STARS.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\TRAP STARS.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\TRAP STARS"; Filename: "{app}\TRAP STARS.exe"; Components: standalone
Name: "{group}\Uninstall TRAP STARS"; Filename: "{uninstallexe}"
Name: "{autodesktop}\TRAP STARS"; Filename: "{app}\TRAP STARS.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\TRAP STARS.exe"; Description: "Launch TRAP STARS Standalone"; Components: standalone; Flags: nowait postinstall skipifsilent unchecked

[Messages]
FinishedLabel=TRAP STARS is installed.%n%nThe VST3 plug-in is in C:\Program Files\Common Files\VST3. Open your DAW and rescan plug-ins to find it.
