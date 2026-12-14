; Windows installer for Strata (Inno Setup 6). Built in CI:
;   iscc /DAppVersion=0.4.0 /DBuildDir=<build>\Strata_artefacts\Release tools\installer\Strata.iss
; Installs the VST3 into the common VST3 folder and the standalone app into Program Files.
; A Strata already in the VST3 folder is handled like Install-Strata.ps1 does: the 0.2 prototype
; (no moduleinfo.json) is renamed to Strata-0.2.vst3, an earlier build of this project moves to
; %LOCALAPPDATA%\Strata\Backups (two copies with the same plugin ID would collide in the host).

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\Strata_artefacts\Release"
#endif

[Setup]
AppId={{254572EA-F7AE-5F7E-8E5A-EF02DDF7C341}
AppName=Strata
AppVersion={#AppVersion}
AppPublisher=Strata contributors
AppPublisherURL=https://github.com/Tra1c0/strata
DefaultDirName={autopf}\Strata
DefaultGroupName=Strata
DisableProgramGroupPage=yes
LicenseFile=..\..\LICENSE
OutputDir=Output
OutputBaseFilename=Strata-Setup-{#AppVersion}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
PrivilegesRequired=admin
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
UninstallDisplayName=Strata {#AppVersion}

[Languages]
Name: "de"; MessagesFile: "compiler:Languages\German.isl"
Name: "en"; MessagesFile: "compiler:Default.isl"

[Types]
Name: "full"; Description: "VST3 und Standalone-App"
Name: "custom"; Description: "Auswahl"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3-Plugin (Common Files\VST3)"; Types: full custom
Name: "app"; Description: "Standalone-App"; Types: full custom

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Components: app; Flags: unchecked

[Files]
Source: "{#BuildDir}\VST3\Strata.vst3\*"; DestDir: "{commoncf64}\VST3\Strata.vst3"; Flags: recursesubdirs createallsubdirs ignoreversion; Components: vst3
Source: "{#BuildDir}\Standalone\Strata.exe"; DestDir: "{app}"; Flags: ignoreversion; Components: app
Source: "..\..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\THIRD_PARTY.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\..\docs\Schnellstart.md"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{group}\Strata"; Filename: "{app}\Strata.exe"; Components: app
Name: "{group}\Schnellstart"; Filename: "{app}\Schnellstart.md"
Name: "{autodesktop}\Strata"; Filename: "{app}\Strata.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\Strata.exe"; Description: "{cm:LaunchProgram,Strata}"; Flags: nowait postinstall skipifsilent; Components: app

[Code]
// Before files are copied: keep the 0.2 prototype under another name, back up an earlier build.
procedure CurStepChanged(CurStep: TSetupStep);
var
  Installed, Prototype, Backups: String;
begin
  if (CurStep = ssInstall) and WizardIsComponentSelected('vst3') then
  begin
    Installed := ExpandConstant('{commoncf64}\VST3\Strata.vst3');
    Prototype := ExpandConstant('{commoncf64}\VST3\Strata-0.2.vst3');
    if DirExists(Installed) then
    begin
      if (not FileExists(Installed + '\Contents\Resources\moduleinfo.json')) and (not DirExists(Prototype)) then
      begin
        if not RenameFile(Installed, Prototype) then
          Log('Could not rename the 0.2 prototype');
      end
      else
      begin
        Backups := ExpandConstant('{localappdata}\Strata\Backups');
        ForceDirectories(Backups);
        if not RenameFile(Installed, Backups + '\Strata-' + GetDateTimeString('yyyy-mm-dd_hh-nn-ss', '-', '-') + '.vst3') then
        begin
          Log('Could not back up the earlier build; it is replaced');
          DelTree(Installed, True, True, True);
        end;
      end;
    end;
  end;
end;
