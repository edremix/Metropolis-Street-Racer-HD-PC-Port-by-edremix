#ifndef Payload
#error Payload is required
#endif
#ifndef Version
#define Version "1.5.0"
#endif
#define ProductTitle "MSR - Metropolis Street Racer HD Dreamcast PC-Port by edremix"
[Setup]
AppId=MSRHD.edremix.1
AppName={#ProductTitle}
AppVersion={#Version}
AppVerName={#ProductTitle} {#Version}
AppPublisher=edremix
DefaultDirName={localappdata}\Programs\MSR-HD
DefaultGroupName=MSR HD by edremix
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
WizardStyle=modern
SetupIconFile={#Payload}\assets\msr-hd.ico
DisableProgramGroupPage=yes
AllowNoIcons=yes
DisableDirPage=no
AlwaysShowDirOnReadyPage=yes
UsePreviousAppDir=yes
UsePreviousTasks=yes
Compression=lzma2/fast
SolidCompression=yes
LZMANumBlockThreads=2
OutputDir={#Output}
#ifdef WithRom
OutputBaseFilename=MSR-HD-{#Version}-WITH-ROM-Setup
InfoBeforeFile={#Payload}\INSTALLATION-WITH-ROM.md
#else
OutputBaseFilename=MSR-HD-{#Version}-NO-ROM-Setup
InfoBeforeFile={#Payload}\INSTALLATION-NO-ROM.md
#endif
UninstallDisplayName={#ProductTitle}
UninstallDisplayIcon={app}\assets\msr-hd.ico
CreateUninstallRegKey=not PortableMode
ChangesAssociations=no
CloseApplications=yes
RestartApplications=no

[Languages]
Name: english; MessagesFile: compiler:Default.isl
[Tasks]
Name: desktopicon; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"; Flags: unchecked
[Files]
Source: "{#Payload}\*"; DestDir: "{app}"; Excludes: "data\*,rom\*,SHA256SUMS.txt"; Flags: ignoreversion recursesubdirs createallsubdirs
Source: "{#Payload}\data\graphics.json"; DestDir: "{app}\data"; Flags: onlyifdoesntexist uninsneveruninstall
#ifdef WithRom
Source: "{#Rom}"; DestDir: "{app}\rom"; DestName: "MSR.chd"; Flags: ignoreversion uninsneveruninstall
#else
Source: "{code:RomSource}"; DestDir: "{app}\rom"; DestName: "MSR.chd"; ExternalSize: 660556360; Flags: external ignoreversion uninsneveruninstall; Check: NeedRomCopy
#endif
[Dirs]
Name: "{app}\data"; Flags: uninsneveruninstall
Name: "{app}\rom"; Flags: uninsneveruninstall
[Icons]
Name: "{group}\MSR HD"; Check: not PortableMode; Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; Parameters: "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File ""{app}\Graphics-Start.ps1"""; WorkingDir: "{app}"; IconFilename: "{app}\assets\msr-hd.ico"
Name: "{group}\Setup guide"; Check: not PortableMode; Filename: "{app}\SETUP.md"
Name: "{group}\Uninstall MSR HD"; Check: not PortableMode; Filename: "{uninstallexe}"
Name: "{autodesktop}\MSR HD"; Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; Parameters: "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File ""{app}\Graphics-Start.ps1"""; WorkingDir: "{app}"; Tasks: desktopicon; IconFilename: "{app}\assets\msr-hd.ico"
[Run]
Filename: "{sys}\WindowsPowerShell\v1.0\powershell.exe"; Parameters: "-NoProfile -ExecutionPolicy Bypass -WindowStyle Hidden -File ""{app}\Graphics-Start.ps1"""; Description: "Open MSR HD graphics and game launcher"; Flags: nowait postinstall skipifsilent unchecked
[Code]
var
  RomPage: TInputFileWizardPage;
  ValidatedPath: String;

function PortableMode: Boolean;
begin
  Result := ExpandConstant('{param:PORTABLE|0}') = '1';
end;

#ifndef WithRom
function ValidateRom(const Path: String): String;
begin
  Result := '';
  if not FileExists(Path) then begin
    Result := 'Select the supported MSR PAL V1.009 game ROM (.chd). The file was not found.';
    exit;
  end;
  if CompareText(ExtractFileExt(Path), '.chd') <> 0 then begin
    Result := 'Select a Dreamcast CHD image (.chd). Other image formats are not supported by this installer.';
    exit;
  end;
  if CompareText(ValidatedPath, Path) = 0 then exit;
  WizardForm.StatusLabel.Caption := 'Verifying the game ROM. Please wait...';
  try
    if CompareText(GetSHA256OfFile(Path), '6a2fd8a386029314236a6407a674a1f886b832458d93de2b3bd62177a7217173') <> 0 then
      Result := 'This is not the supported MSR PAL V1.009 CHD. The image does not match this build. Select the original supported CHD; other regions, revisions or recompressed images are not accepted.'
    else ValidatedPath := Path;
  except
    Result := 'The selected ROM could not be read. Select a readable local CHD file.';
  end;
end;

function RomSource(Param: String): String;
begin
  Result := RomPage.Values[0];
  if (Result = '') and FileExists(ExpandConstant('{app}\rom\MSR.chd')) then
    Result := ExpandConstant('{app}\rom\MSR.chd');
end;

function NeedRomCopy: Boolean;
begin
  Result := CompareText(ExpandFileName(RomSource('')), ExpandFileName(ExpandConstant('{app}\rom\MSR.chd'))) <> 0;
end;

procedure InitializeWizard;
begin
  RomPage := CreateInputFilePage(wpSelectDir, 'Game ROM',
    'Select your Metropolis Street Racer PAL V1.009 CHD',
    'Setup will verify and copy this image into the installation. Your source file will not be changed.');
  RomPage.Add('Game ROM (.chd):', 'Dreamcast CHD image|*.chd', '.chd');
  RomPage.Values[0] := ExpandConstant('{param:ROMFILE|}');
end;

function NextButtonClick(CurPageID: Integer): Boolean;
var Error: String;
begin
  Result := True;
  if CurPageID = RomPage.ID then begin
    Error := ValidateRom(RomSource(''));
    if Error <> '' then begin
      MsgBox(Error, mbError, MB_OK);
      Result := False;
    end;
  end;
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  Result := ValidateRom(RomSource(''));
end;
#endif
