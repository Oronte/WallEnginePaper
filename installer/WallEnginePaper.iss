; WallEnginePaper installer (Inno Setup 6): per-user install, no administrator rights.
; Built by tools/package.ps1 -Installer:  ISCC /DAppVersion=x.y.z /DSourceDir=<portable folder> WallEnginePaper.iss

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #define SourceDir "..\dist\WallEnginePaper-" + AppVersion
#endif

[Setup]
AppId={{6E8F5A3C-2B71-4C9D-9A4E-5D1F0B7C3E21}
AppName=WallEnginePaper
AppVersion={#AppVersion}
AppPublisher=Oronte
AppPublisherURL=https://github.com/Oronte/WallEnginePaper
DefaultDirName={localappdata}\Programs\WallEnginePaper
DisableProgramGroupPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
OutputBaseFilename=WallEnginePaper-{#AppVersion}-setup
SetupIconFile=..\res\app.ico
UninstallDisplayIcon={app}\WallEnginePaper.exe
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes

[Languages]
Name: "french"; MessagesFile: "compiler:Languages\French.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[CustomMessages]
french.AutoStart=Lancer WallEnginePaper au démarrage de Windows
english.AutoStart=Start WallEnginePaper with Windows
french.LaunchNow=Lancer WallEnginePaper
english.LaunchNow=Launch WallEnginePaper

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "autostart"; Description: "{cm:AutoStart}"

[Files]
Source: "{#SourceDir}\WallEnginePaper.exe"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\WallEnginePaperTaskbar.dll"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\README.md"; DestDir: "{app}"; Flags: ignoreversion
Source: "{#SourceDir}\assets\*"; DestDir: "{app}\assets"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\WallEnginePaper"; Filename: "{app}\WallEnginePaper.exe"
Name: "{autodesktop}\WallEnginePaper"; Filename: "{app}\WallEnginePaper.exe"; Tasks: desktopicon

[Registry]
; Same value as the one written by the application (Settings > Startup): removed on uninstall.
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "WallEnginePaper"; \
  ValueData: """{app}\WallEnginePaper.exe"" --minimized"; Tasks: autostart; Flags: uninsdeletevalue

[Run]
Filename: "{app}\WallEnginePaper.exe"; Description: "{cm:LaunchNow}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
; Closes the running instance (the desktop gets its original wallpaper back) before deleting the files.
Filename: "{app}\WallEnginePaper.exe"; Parameters: "--quit"; Flags: runhidden waituntilterminated; RunOnceId: "QuitWallEnginePaper"

[Code]
const
  RunKey = 'Software\Microsoft\Windows\CurrentVersion\Run';

// "Start with Windows" unchecked: the application enables it by default on first launch, unless a
// configuration says otherwise. A minimal one is written (only if none exists yet).
procedure CurStepChanged(CurStep: TSetupStep);
var
  ConfigDir: String;
begin
  if (CurStep = ssPostInstall) and not WizardIsTaskSelected('autostart') then
  begin
    ConfigDir := ExpandConstant('{userappdata}\WallEnginePaper');
    if not FileExists(ConfigDir + '\config.json') then
    begin
      ForceDirectories(ConfigDir);
      SaveStringToFile(ConfigDir + '\config.json', '{ "version": 2, "startWithWindows": false }', False);
    end;
    RegDeleteValue(HKCU, RunKey, 'WallEnginePaper');
  end;
end;

// Clean uninstall: Run key (even when written by the application) and .wep package association.
procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
var
  ProgId: String;
begin
  if CurUninstallStep = usPostUninstall then
  begin
    RegDeleteValue(HKCU, RunKey, 'WallEnginePaper');
    if RegQueryStringValue(HKCU, 'Software\Classes\.wep', '', ProgId) and (ProgId = 'WallEnginePaper.Package') then
      RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\.wep');
    RegDeleteKeyIncludingSubkeys(HKCU, 'Software\Classes\WallEnginePaper.Package');
  end;
end;
