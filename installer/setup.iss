; setup.iss - the Windows installer, built by Inno Setup 6 from the release layout: python tools/build_installer.py.
;
; The installer puts the release layout, as the zip has it, in %LOCALAPPDATA%\Programs\<product name>, for the player
; alone and without administrator rights: the mod and the launcher write their settings, log and report beside
; themselves, where Program Files would not let them. A Start menu shortcut, a desktop one the player can untick, and
; the launcher started at the end if the player likes. A new version installs over the old one: the old one's program
; files go first, what the mod and the launcher wrote stays; uninstalling removes the program's files, and those too
; only if the player says so.
;
; tools/build_installer.py gives it, with /J, the product's name, version, publisher and address, which CMake writes to
; the build's generated/dtvr_product.iss (DTVR_PRODUCT_NAME in CMakeLists.txt), and, with /D, Layout: the folder
; cmake --install made.

#ifndef ProductName
  #error The product's name is not defined: build the installer with tools/build_installer.py
#endif
#ifndef Layout
  #error Layout is not defined: build the installer with tools/build_installer.py
#endif
#define LauncherExe ProductName + ".exe"

[Setup]
; Who the program is to Windows, which finds an earlier install by it: never changed, a rename of the product included,
; so that a new version still installs over the old one, in its folder, with the player's settings.
AppId={{C72B7E56-E8A1-4061-8466-3BB8CCA0B4FD}
AppName={#ProductName}
AppVersion={#ProductVersion}
AppVerName={#ProductName} {#ProductVersion}
AppPublisher={#Publisher}
AppPublisherURL={#ProductUrl}
AppSupportURL={#ProductUrl}/issues
AppUpdatesURL={#ProductUrl}/releases
VersionInfoVersion={#ProductVersion}
VersionInfoProductName={#ProductName}
; Without administrator rights, in the player's own programs folder (%LOCALAPPDATA%\Programs); never Program Files.
PrivilegesRequired=lowest
DefaultDirName={userpf}\{#ProductName}
DisableProgramGroupPage=yes
UninstallDisplayName={#ProductName}
UninstallDisplayIcon={app}\{#LauncherExe}
SetupIconFile=..\src\launcher\launcher.ico
; The mod and the game are 64-bit Windows 10 or 11.
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
WizardStyle=modern
; The language dialog only when Windows' own is none of the three.
ShowLanguageDialog=auto
; NVIDIA's and AMD's libraries are most of it (120 MB): a solid LZMA2 archive is about half the zip's size.
Compression=lzma2/max
SolidCompression=yes
OutputBaseFilename=dirt-town-augmented-setup-v{#ProductVersion}
; A launcher or a game with the mod still open holds its files: the installer offers to close them, and does not start
; the game again.
CloseApplications=yes
RestartApplications=no

[Languages]
; Those of the launcher.
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "fr"; MessagesFile: "compiler:Languages\French.isl"
Name: "de"; MessagesFile: "compiler:Languages\German.isl"

[CustomMessages]
en.RemoveSettings=Also remove your settings, your log and your bug report?%n%nChoose No to keep them for a later install.
fr.RemoveSettings=Supprimer aussi vos réglages, votre journal et votre rapport de bogue ?%n%nChoisissez Non pour les garder pour une prochaine installation.
de.RemoveSettings=Auch Ihre Einstellungen, Ihr Protokoll und Ihren Fehlerbericht entfernen?%n%nWählen Sie Nein, um sie für eine spätere Installation zu behalten.

[Tasks]
; Ticked unless the player unticks it.
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"

[Files]
; The release layout as it is, the same files where the zip has them. ignoreversion: a new version's files always
; replace the old ones, whatever their own version numbers.
Source: "{#Layout}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#ProductName}"; Filename: "{app}\{#LauncherExe}"
Name: "{autodesktop}\{#ProductName}"; Filename: "{app}\{#LauncherExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#LauncherExe}"; Description: "{cm:LaunchProgram,{#StringChange(ProductName, '&', '&&')}}"; \
  Flags: nowait postinstall skipifsilent
; Started by the launcher's Update button (src/launcher/update_file.cpp), silently and with /STARTLAUNCHER: the launcher,
; which closed for its files to be replaced, comes back by itself. Not after any other silent install.
Filename: "{app}\{#LauncherExe}"; Flags: nowait; Check: StartsLauncher

[Code]
// Updating: just before the new files go in (after the launcher and the game, if open, were offered to be closed), the
// installed version's own uninstaller runs, silently, which keeps what the mod and the launcher wrote: so a program file
// the new version no longer ships does not stay behind. Its log lists exactly the files that version installed, where
// a pattern could not tell an old version's language file from a player's own translation, nor know the names of files
// a version to come drops. Should it fail, the new files go over the old ones, as without it, and the log says why.
const
  UninstallKey = 'Software\Microsoft\Windows\CurrentVersion\Uninstall\{#StringChange(SetupSetting("AppId"), "{{", "{")}_is1';
  UninstallWaitMs = 60000; // the uninstaller runs a copy of itself and returns before that copy is done

function HasParam(const Name: String): Boolean;
var
  I: Integer;
begin
  Result := False;
  for I := 1 to ParamCount do
    if CompareText(ParamStr(I), Name) = 0 then
      Result := True;
end;

function StartsLauncher(): Boolean;
begin
  Result := WizardSilent and HasParam('/STARTLAUNCHER');
end;

function InstalledUninstaller(): String;
var
  Command: String;
begin
  Result := '';
  if RegQueryStringValue(HKCU, UninstallKey, 'UninstallString', Command) then
    Result := RemoveQuotes(Command);
end;

procedure RemoveInstalledVersion();
var
  Uninstaller: String;
  ResultCode: Integer;
  Waited: Integer;
begin
  Uninstaller := InstalledUninstaller();
  if (Uninstaller = '') or not FileExists(Uninstaller) then
    Exit;
  Log('Removing the installed version first: ' + Uninstaller);
  if not Exec(Uninstaller, '/VERYSILENT /SUPPRESSMSGBOXES /NORESTART', '', SW_HIDE, ewWaitUntilTerminated,
              ResultCode) then
  begin
    Log('Its uninstaller did not start: ' + SysErrorMessage(ResultCode));
    Exit;
  end;
  Waited := 0;
  while (FileExists(Uninstaller) or RegKeyExists(HKCU, UninstallKey)) and (Waited < UninstallWaitMs) do
  begin
    Sleep(250);
    Waited := Waited + 250;
  end;
  if Waited >= UninstallWaitMs then
    Log('Its uninstaller did not finish in time; installing over what is left');
end;

procedure CurStepChanged(CurStep: TSetupStep);
begin
  if CurStep = ssInstall then
    RemoveInstalledVersion();
end;

// Uninstalling removes the files the installer put there; what the mod and the launcher wrote (DirtTownAugmented.ini,
// DirtTownAugmented-performance.txt, DirtTownAugmented.log and DirtTownAugmented-frames.csv beside the mod,
// DirtTownAugmented-report.txt beside the launcher, a translation the player added) stays, unless the player asks to
// remove it: then the whole folder goes. Silently, only with /REMOVESETTINGS on the uninstaller's command line.
var
  RemoveEverything: Boolean;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usUninstall then
  begin
    if UninstallSilent then
      RemoveEverything := HasParam('/REMOVESETTINGS')
    else
      RemoveEverything := MsgBox(CustomMessage('RemoveSettings'), mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES;
  end
  else if (CurUninstallStep = usPostUninstall) and RemoveEverything then
    DelTree(ExpandConstant('{app}'), True, True, True);
end;
