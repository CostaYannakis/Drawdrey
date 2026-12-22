#define Repo "https://github.com/CostaYannakis/Drawdrey"
#define ReleaseVersion GetStringFileInfo(AppExe, "ProductVersion")
#define Publisher GetStringFileInfo(AppExe, "CompanyName")

[Setup]
AppId=CostaYannakis.Drawdrey
AppName=Drawdrey
AppVersion={#ReleaseVersion}
AppPublisher={#Publisher}
AppPublisherURL={#Repo}
AppSupportURL={#Repo}/issues
AppUpdatesURL={#Repo}/releases/latest
VersionInfoVersion={#GetVersionNumbersString(AppExe)}
VersionInfoProductTextVersion={#ReleaseVersion}
VersionInfoCompany={#Publisher}
VersionInfoDescription=Drawdrey Setup
SetupArchitecture=x64
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
PrivilegesRequired=lowest
DefaultDirName={localappdata}\Programs\Drawdrey
DisableDirPage=yes
DisableProgramGroupPage=yes
UninstallDisplayName=Drawdrey
UninstallDisplayIcon={app}\Drawdrey.exe
AppMutex=Local\DrawdreyInstalledApp
CloseApplications=no
RestartApplications=no
SetupIconFile=src\drawdrey.ico
WizardStyle=modern
OutputDir=.build
OutputBaseFilename=Drawdrey-Setup
Compression=lzma2
SolidCompression=yes

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "{#AppExe}"; DestDir: "{app}"; DestName: "Drawdrey.exe"
Source: "Start here.txt"; DestDir: "{app}"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\Drawdrey"; Filename: "{app}\Drawdrey.exe"; WorkingDir: "{app}"
Name: "{userdesktop}\Drawdrey"; Filename: "{app}\Drawdrey.exe"; WorkingDir: "{app}"; Tasks: desktopicon

[Run]
Filename: "{app}\Drawdrey.exe"; Description: "{cm:LaunchProgram,Drawdrey}"; WorkingDir: "{app}"; Flags: nowait postinstall skipifsilent

[Code]
function PrepareToInstall(var NeedsRestart: Boolean): String;
var
  Existing, Incoming: Int64;
begin
  Result := '';
  if GetPackedVersion(ExpandConstant('{app}\Drawdrey.exe'), Existing) and
     StrToVersion('{#GetVersionNumbersString(AppExe)}', Incoming) and
     (Existing > Incoming) then
    Result := 'A newer version of Drawdrey is already installed. Open it from the Start menu.';
end;
