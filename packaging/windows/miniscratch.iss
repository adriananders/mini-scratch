; SPDX-License-Identifier: GPL-3.0-or-later
; Inno Setup Installer Script for MiniScratch (Windows x64)
; Installs Standalone Apps, VST3 Plugins, Hardware Probe CLI, and Documentation.

#ifndef MyAppVersion
  #define MyAppVersion "0.1.0"
#endif

#ifndef StageDir
  #define StageDir "..\..\dist\MiniScratch-Windows-x64"
#endif

#ifndef OutputDir
  #define OutputDir "..\..\dist"
#endif

[Setup]
AppId={{7D54E4B4-8B9A-4F79-91F2-5C0D94E2C1B8}
AppName=MiniScratch
AppVersion={#MyAppVersion}
AppPublisher=GlitchyGloomy
AppPublisherURL=https://github.com/adriananders/mini-scratch
DefaultDirName={autopf}\GlitchyGloomy\MiniScratch
DefaultGroupName=GlitchyGloomy\MiniScratch
LicenseFile=..\..\LICENSE
OutputDir={#OutputDir}
OutputBaseFilename=MiniScratch-Windows-x64-Setup
Compression=lzma2/max
SolidCompression=yes
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
PrivilegesRequiredOverridesAllowed=dialog
WizardStyle=modern
UninstallDisplayName=MiniScratch (GlitchyGloomy)

[Types]
Name: "full"; Description: "Full installation (Standalone Apps + VST3 Plugins + CLI Tools)"
Name: "plugins"; Description: "VST3 Plugins only"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "standalone"; Description: "MiniScratch & MIDI Bridge Standalone Apps"; Types: full custom
Name: "vst3"; Description: "VST3 Plugins (MiniScratch.vst3 & MiniScratch MIDI Bridge.vst3)"; Types: full plugins custom
Name: "tools"; Description: "Hardware Probe & Headless CLI (miniscratch_probe.exe, miniscratchd.exe)"; Types: full custom

[Files]
Source: "{#StageDir}\MiniScratch.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#StageDir}\MiniScratch MIDI Bridge.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion
Source: "{#StageDir}\CLI\miniscratch_probe.exe"; DestDir: "{app}\CLI"; Components: tools; Flags: ignoreversion
Source: "{#StageDir}\CLI\miniscratchd.exe"; DestDir: "{app}\CLI"; Components: tools; Flags: ignoreversion
Source: "{#StageDir}\VST3\MiniScratch.vst3\*"; DestDir: "{commoncf64}\VST3\MiniScratch.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\VST3\MiniScratch MIDI Bridge.vst3\*"; DestDir: "{commoncf64}\VST3\MiniScratch MIDI Bridge.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#StageDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#StageDir}\USER_GUIDE.md"; DestDir: "{app}"; Flags: ignoreversion skipifsourcedoesntexist

[Icons]
Name: "{group}\MiniScratch"; Filename: "{app}\MiniScratch.exe"; Components: standalone
Name: "{group}\MiniScratch MIDI Bridge"; Filename: "{app}\MiniScratch MIDI Bridge.exe"; Components: standalone
Name: "{group}\User Guide"; Filename: "{app}\USER_GUIDE.md"
Name: "{group}\Uninstall MiniScratch"; Filename: "{uninstallexe}"
Name: "{autodesktop}\MiniScratch"; Filename: "{app}\MiniScratch.exe"; Components: standalone; Tasks: desktopicon

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut for MiniScratch"; GroupDescription: "Additional icons:"; Components: standalone; Flags: unchecked

[Run]
Filename: "{app}\MiniScratch.exe"; Description: "Launch MiniScratch"; Components: standalone; Flags: nowait postinstall skipifsilent
