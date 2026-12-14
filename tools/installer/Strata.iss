; Windows installer for Strata (Inno Setup 6 or 7). Built in CI:
;   iscc /DAppVersion=0.4.2 /DBuildDir=<build>\Strata_artefacts\Release tools\installer\Strata.iss
; Installs the VST3 into the common VST3 folder and the standalone app into Program Files.
; Back up the program files before replacement. Never move or remove user folders.
; Presets are owned by the user, including presets saved inside a program folder.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef BuildDir
  #define BuildDir "..\..\build\Strata_artefacts\Release"
#endif

[Setup]
#if Ver >= EncodeVer(7, 0, 0)
SetupArchitecture=x64
#endif
DisableWelcomePage=no
UsePreviousAppDir=yes
UsePreviousSetupType=yes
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

[CustomMessages]
de.ManageTitle=Strata verwalten
en.ManageTitle=Manage Strata
de.ManageFound=Gefundene Version %1
en.ManageFound=Installed version %1
de.ManageInfo=Schließe Strata und deine DAW. Eigene Presets bleiben bei beiden Optionen erhalten.
en.ManageInfo=Close Strata and your DAW. Both options keep your own presets.
de.Upgrade=Auf {#AppVersion} aktualisieren oder Installation reparieren
en.Upgrade=Update to {#AppVersion} or repair installation
de.Downgrade=Auf die ältere Version {#AppVersion} zurückgehen (installiert ist eine neuere)
en.Downgrade=Go back to the older version {#AppVersion} (a newer one is installed)
de.Remove=Installierte Version deinstallieren
en.Remove=Uninstall the installed version
de.NoBackup=Die bisherige Version konnte nicht gesichert werden. Die Installation wurde gestoppt. Prüfe den freien Speicher und die Zugriffsrechte.
en.NoBackup=Could not back up the existing version. Setup stopped. Check disk space and permissions.
de.NoUninstaller=Die Deinstallation konnte nicht gestartet werden. Versuche es über die Windows-Einstellungen.
en.NoUninstaller=Could not start the uninstaller. Try Windows Settings.
de.Full=VST3 und Standalone-App
en.Full=VST3 and standalone app
de.Custom=Auswahl
en.Custom=Custom

[Messages]
de.ConfirmUninstall=Möchtest du %1 deinstallieren?%n%nEigene Presets und Sicherungen bleiben erhalten.
en.ConfirmUninstall=Uninstall %1?%n%nYour presets and backups will be kept.

[Types]
Name: "full"; Description: "{cm:Full}"
Name: "custom"; Description: "{cm:Custom}"; Flags: iscustom

[Components]
Name: "vst3"; Description: "VST3-Plugin (Common Files\VST3)"; Types: full custom
Name: "app"; Description: "Standalone-App"; Types: full custom

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; Components: app; Flags: unchecked

[Files]
Source: "{#BuildDir}\VST3\Strata.vst3\*"; DestDir: "{commoncf64}\VST3\Strata.vst3"; Excludes: "*.strata"; Flags: recursesubdirs createallsubdirs ignoreversion; Components: vst3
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

[Registry]
; The 0.2 NSIS uninstaller uses this flag to decide whether it owns the shared DLL.
; Once Inno takes ownership, removing the old standalone must not remove the new VST3.
Root: HKLM64; Subkey: "Software\Microsoft\Windows\CurrentVersion\Uninstall\StrataAudioSuite"; ValueType: dword; ValueName: "Vst"; ValueData: "0"; Flags: dontcreatekey; Components: vst3; Check: LegacyOwnsPlugin

[Code]
const
  CurrentKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{254572EA-F7AE-5F7E-8E5A-EF02DDF7C341}_is1';
  LegacyKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\StrataAudioSuite';
  ModulePath = '\Contents\x86_64-win\Strata.vst3';
  InfoPath = '\Contents\Resources\moduleinfo.json';
  { Backups go to ProgramData: an elevated setup may run under another account than the
    person using Strata, and that account's local app data is not theirs. }
  BackupRoot = '{commonappdata}\Strata\Backups';
  KeepBackups = 5;
var
  Maintenance: TInputOptionWizardPage;
  Uninstaller: String;
  FinishedRemoval: Boolean;

function LegacyOwnsPlugin: Boolean;
var
  Flag: Cardinal;
begin
  Result := RegQueryDWordValue(HKLM64, LegacyKey, 'Vst', Flag) and (Flag = 1);
end;

function FindInstalled(var Version: String): Boolean;
var
  Dir, Candidate: String;
begin
  Result := False;
  if RegQueryStringValue(HKLM64, CurrentKey, 'DisplayVersion', Version) then
  begin
    if not RegQueryStringValue(HKLM64, CurrentKey, 'InstallLocation', Dir) then exit;
    if not RegQueryStringValue(HKLM64, CurrentKey, 'UninstallString', Candidate) then exit;
    Candidate := RemoveQuotes(Candidate);
    if CompareText(ExtractFileDir(Candidate), RemoveBackslashUnlessRoot(Dir)) <> 0 then exit;
    if CompareText(ExtractFileName(Candidate), 'unins000.exe') <> 0 then exit;
  end
  else
  begin
    if not RegQueryStringValue(HKLM64, LegacyKey, 'DisplayVersion', Version) then exit;
    if not RegQueryStringValue(HKLM64, LegacyKey, 'UninstallString', Candidate) then exit;
    Candidate := RemoveQuotes(Candidate);
    if CompareText(Candidate, ExpandConstant('{commonpf64}\Strata Audio\Strata\Deinstallieren.exe')) <> 0 then exit;
  end;
  if not FileExists(Candidate) then exit;
  Uninstaller := Candidate;
  Result := True;
end;

{ Takes the next dot-separated number off the front of S. Missing parts count as 0. }
function VersionPart(var S: String): Integer;
var
  P: Integer;
begin
  P := Pos('.', S);
  if P = 0 then
  begin
    Result := StrToIntDef(Trim(S), 0);
    S := '';
  end
  else
  begin
    Result := StrToIntDef(Trim(Copy(S, 1, P - 1)), 0);
    Delete(S, 1, P);
  end;
end;

{ -1 if A is older than B, 1 if newer, 0 if the same (up to four parts). }
function CompareVersions(A, B: String): Integer;
var
  I, X, Y: Integer;
begin
  Result := 0;
  for I := 1 to 4 do
  begin
    X := VersionPart(A);
    Y := VersionPart(B);
    if X < Y then Result := -1;
    if X > Y then Result := 1;
    if Result <> 0 then exit;
  end;
end;

procedure InitializeWizard;
var
  Version: String;
begin
  if WizardSilent then exit;
  if not FindInstalled(Version) then exit;
  Maintenance := CreateInputOptionPage(wpWelcome, CustomMessage('ManageTitle'),
    FmtMessage(CustomMessage('ManageFound'), [Version]), CustomMessage('ManageInfo'), True, False);
  if CompareVersions(Version, '{#AppVersion}') > 0 then
    Maintenance.Add(CustomMessage('Downgrade'))
  else
    Maintenance.Add(CustomMessage('Upgrade'));
  Maintenance.Add(CustomMessage('Remove'));
  Maintenance.SelectedValueIndex := 0;
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var
  Status: Integer;
begin
  Result := True;
  if Maintenance = nil then exit;
  if CurPageID <> Maintenance.ID then exit;
  if Maintenance.SelectedValueIndex <> 1 then exit;
  Result := False;
  { The installed uninstaller supplies its own confirmation. No silent switches. }
  if not Exec(Uninstaller, '', '', SW_SHOW, ewNoWait, Status) then
  begin
    MsgBox(CustomMessage('NoUninstaller'), mbError, MB_OK);
    exit;
  end;
  { The uninstaller now owns confirmation and completion. Queue the close
    until NextButtonClick has returned, avoiding a second setup session. }
  FinishedRemoval := True;
  PostMessage(WizardForm.Handle, $0010, 0, 0);
end;

procedure CancelButtonClick(CurPageID: Integer; var Cancel, Confirm: Boolean);
begin
  if FinishedRemoval then
  begin
    Cancel := True;
    Confirm := False;
  end;
end;

function SaveOne(const Source, Destination: String): Boolean;
begin
  Result := True;
  if not FileExists(Source) then exit;
  Log('Backing up ' + Source + ' to ' + Destination);
  if not ForceDirectories(ExtractFileDir(Destination)) then
  begin
    Result := False;
    exit;
  end;
#if Ver >= EncodeVer(6, 4, 0)
  Result := CopyFile(Source, Destination, True);
#else
  Result := FileCopy(Source, Destination, True);
#endif
end;

{ Copies every file below Source. Used for the 0.2 prototype, whose bundle may hold more
  than the module (its own resources, presets saved inside it). Nothing is moved. }
function SaveTree(const Source, Destination: String): Boolean;
var
  Find: TFindRec;
begin
  Result := True;
  if not FindFirst(Source + '\*', Find) then exit;
  try
    repeat
      if (Find.Name <> '.') and (Find.Name <> '..') then
      begin
        if (Find.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0 then
          Result := SaveTree(Source + '\' + Find.Name, Destination + '\' + Find.Name)
        else
          Result := SaveOne(Source + '\' + Find.Name, Destination + '\' + Find.Name);
        if not Result then exit;
      end;
    until not FindNext(Find);
  finally
    FindClose(Find);
  end;
end;

{ Names made by PrepareToInstall: yyyy-mm-dd_hh-nn-ss, maybe with -n after it. }
function IsBackupName(const Name: String): Boolean;
begin
  Result := (Length(Name) >= 19) and (Name[5] = '-') and (Name[8] = '-') and (Name[11] = '_')
    and (Name[14] = '-') and (Name[17] = '-') and (StrToIntDef(Copy(Name, 1, 4), 0) >= 2000);
end;

{ Keeps the newest backups. Only folders named like a backup are touched; any other
  file or folder in the backup folder stays. }
procedure PruneBackups(const Root: String);
var
  Names: TStringList;
  Find: TFindRec;
  I: Integer;
begin
  Names := TStringList.Create;
  try
    if FindFirst(Root + '\*', Find) then
    try
      repeat
        if ((Find.Attributes and FILE_ATTRIBUTE_DIRECTORY) <> 0) and IsBackupName(Find.Name) then
          Names.Add(Find.Name);
      until not FindNext(Find);
    finally
      FindClose(Find);
    end;
    Names.Sort;
    for I := 0 to Names.Count - 1 - KeepBackups do
    begin
      Log('Removing old backup ' + Root + '\' + Names[I]);
      DelTree(Root + '\' + Names[I], True, True, True);
    end;
  finally
    Names.Free;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Bundle, Backups, Base, Target, Previous, AppFile: String;
  Index: Integer;
begin
  { Only copy known binaries and metadata. Inno handles replacement and rollback.
    A failed backup must never result in deleting a directory or a preset. }
  Result := CustomMessage('NoBackup');
  Base := ExpandConstant(BackupRoot) + '\' + GetDateTimeString('yyyy-mm-dd_hh-nn-ss', '-', '-');
  Backups := Base;
  Index := 0;
  while DirExists(Backups) do
  begin
    Index := Index + 1;
    Backups := Base + '-' + IntToStr(Index);
  end;
  if WizardIsComponentSelected('app') then
  begin
    AppFile := ExpandConstant('{app}\Strata.exe');
    if not SaveOne(AppFile, Backups + '\Strata.exe') then exit;
  end;
  if WizardIsComponentSelected('vst3') then
  begin
    Bundle := ExpandConstant('{commoncf64}\VST3\Strata.vst3');
    Target := Backups + '\Strata.vst3';
    if not SaveOne(Bundle + ModulePath, Target + ModulePath) then exit;
    if not SaveOne(Bundle + InfoPath, Target + InfoPath) then exit;
    Previous := ExpandConstant('{commoncf64}\VST3\Strata-0.2.vst3');
    if (not FileExists(Bundle + InfoPath)) and (not DirExists(Previous)) and FileExists(Bundle + ModulePath) then
      if not SaveTree(Bundle, Previous) then exit;
  end;
  if DirExists(Backups) then PruneBackups(ExpandConstant(BackupRoot));
  Result := '';
end;
