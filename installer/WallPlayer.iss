; Built by scripts\installer.ps1 from the folder that scripts\package.ps1 leaves in dist\stage.
#define App "WallPlayer"

[Setup]
AppId={{8739866F-57D3-4075-B4D6-17967C025454}
AppName={#App}
AppVersion={#AppVersion}
AppVerName={#App} {#AppVersion} by studio.krause
AppPublisher=Studio Krause
AppPublisherURL=https://github.com/studiokrause/wallplayer
AppUpdatesURL=https://github.com/studiokrause/wallplayer/releases
DefaultDirName={autopf}\{#App}
DefaultGroupName={#App}
DisableProgramGroupPage=yes
; For one person without administrator rights; the dialog offers the whole computer.
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
LicenseFile=..\LICENSE
SetupIconFile=..\res\icon.ico
UninstallDisplayIcon={app}\{#App}.exe
OutputDir=..\dist
OutputBaseFilename={#App}-{#AppVersion}-setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"
Name: "polish"; MessagesFile: "compiler:Languages\Polish.isl"
Name: "german"; MessagesFile: "compiler:Languages\German.isl"
Name: "spanish"; MessagesFile: "compiler:Languages\Spanish.isl"
Name: "italian"; MessagesFile: "compiler:Languages\Italian.isl"
Name: "french"; MessagesFile: "compiler:Languages\French.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Files]
Source: "..\dist\stage\{#App}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\{#App}"; Filename: "{app}\{#App}.exe"
Name: "{autodesktop}\{#App}"; Filename: "{app}\{#App}.exe"; Tasks: desktopicon

[Run]
Filename: "{app}\{#App}.exe"; Description: "{cm:LaunchProgram,{#App}}"; Flags: nowait postinstall skipifsilent

[UninstallRun]
; Takes back the file type registration of this copy. Settings and the playlist stay.
Filename: "{app}\{#App}.exe"; Parameters: "--unregister"; Flags: runhidden waituntilterminated; RunOnceId: "unregister"
