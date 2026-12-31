#ifndef Version
  #error Supply /DVersion=MAJOR.MINOR.PATCH
#endif

[Setup]
AppId=com.pukestudio.pitch
AppName=Puke Pitch
AppVersion={#Version}
AppPublisher=Puke Studio
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
DefaultDirName={commoncf64}\VST3
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallFilesDir={commonappdata}\Puke Studio\Puke Pitch
LicenseFile=..\LicenseText.rtf
OutputDir=..\dist
OutputBaseFilename=Puke-Pitch-{#Version}-Windows-x64
Compression=lzma2
SolidCompression=yes
WizardStyle=modern

[Files]
Source: "..\build\PukePitch_artefacts\Release\VST3\Puke Pitch.vst3\*"; DestDir: "{commoncf64}\VST3\Puke Pitch.vst3"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "..\LicenseText.rtf"; DestDir: "{commonappdata}\Puke Studio\Puke Pitch"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{commonappdata}\Puke Studio\Puke Pitch"; Flags: ignoreversion
Source: "..\THIRD_PARTY.md"; DestDir: "{commonappdata}\Puke Studio\Puke Pitch"; Flags: ignoreversion
