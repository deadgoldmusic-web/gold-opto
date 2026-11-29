; Gold Opto — Dead Gold Plugins — Windows installer (Inno Setup 6.3+)
;   iscc /DAppVersion=1.0.0 /DArtefacts="C:\path\to\build\GoldOpto_artefacts\Release" /DOutDir="C:\path\to\dist" GoldOpto.iss
;
; Installs:
;   VST3        → C:\Program Files\Common Files\VST3\Dead Gold Plugins\Gold Opto.vst3
;   Standalone  → C:\Program Files\Dead Gold Plugins\Gold Opto\Gold Opto.exe  (+ Start-menu shortcut)

#ifndef AppVersion
  #define AppVersion "1.0.0"
#endif
#ifndef Artefacts
  #define Artefacts "..\..\build\GoldOpto_artefacts\Release"
#endif
#ifndef OutDir
  #define OutDir "..\..\dist"
#endif

[Setup]
AppId={{E34F0F05-E7E0-46D2-9441-78B0B3D49A41}
AppName=Gold Opto
AppVersion={#AppVersion}
AppVerName=Gold Opto {#AppVersion}
AppPublisher=Dead Gold Plugins
DefaultDirName={autopf}\Dead Gold Plugins\Gold Opto
DefaultGroupName=Dead Gold Plugins
DisableProgramGroupPage=yes
OutputDir={#OutDir}
OutputBaseFilename=Gold Opto {#AppVersion} Setup
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
MinVersion=10.0
UninstallDisplayName=Gold Opto (Dead Gold Plugins)

[Types]
Name: "full";   Description: "Full installation"
Name: "custom"; Description: "Custom installation"; Flags: iscustom

[Components]
Name: "vst3";       Description: "VST3 plug-in";   Types: full custom; Flags: checkablealone
Name: "standalone"; Description: "Standalone app"; Types: full custom; Flags: checkablealone

[Files]
Source: "{#Artefacts}\VST3\Gold Opto.vst3\*"; DestDir: "{commoncf64}\VST3\Dead Gold Plugins\Gold Opto.vst3"; Components: vst3; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Artefacts}\Standalone\Gold Opto.exe"; DestDir: "{app}"; Components: standalone; Flags: ignoreversion

[Icons]
Name: "{group}\Gold Opto"; Filename: "{app}\Gold Opto.exe"; Components: standalone
Name: "{group}\Uninstall Gold Opto"; Filename: "{uninstallexe}"

[Messages]
FinishedLabel=Gold Opto is installed.%n%nRescan plug-ins in your DAW. You'll find it under "Dead Gold Plugins".
