[Setup]
AppName=DAVI EQ e Supressor
AppVersion=0.4.0
DefaultDirName={autopf}\DAVI EQ
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\dist
OutputBaseFilename=DAVI-EQ-Windows-x64

[Files]
Source: "..\build\DaviEQ_artefacts\Release\VST3\DAVI EQ e Supressor.vst3\*"; DestDir: "{commoncf64}\VST3\DAVI EQ e Supressor.vst3"; Flags: recursesubdirs ignoreversion
Source: "..\build\DaviEQ_artefacts\Release\Standalone\DAVI EQ e Supressor.exe"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{autoprograms}\DAVI EQ e Supressor"; Filename: "{app}\DAVI EQ e Supressor.exe"
