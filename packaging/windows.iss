; Inno Setup 6 script: iscc packaging\windows.iss
[Setup]
AppName=Resonance Hunter
AppVersion=1.0.0
DefaultDirName={autopf}\Resonance Hunter
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputDir=..\build
OutputBaseFilename=ResonanceHunter-1.0.0-win64
Compression=lzma2
[Files]
Source: "..\build\windows-release\ResonanceHunter_artefacts\Release\VST3\Resonance Hunter.vst3\*"; DestDir: "{commoncf64}\VST3\Resonance Hunter.vst3"; Flags: recursesubdirs ignoreversion
Source: "..\build\windows-release\ResonanceHunter_artefacts\Release\Standalone\Resonance Hunter.exe"; DestDir: "{app}"; Flags: ignoreversion
[Icons]
Name: "{autoprograms}\Resonance Hunter"; Filename: "{app}\Resonance Hunter.exe"
