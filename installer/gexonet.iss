; GexoNet installer.
;
; What it does: copies the app and the native core into Program Files, adds a
; Start Menu entry and a desktop shortcut, registers an uninstaller in Windows'
; Apps list, and creates one scheduled task called "GexoNet measurement service"
; that starts the meter at logon with the rights the kernel traffic session
; needs, so the user approves once here instead of at every launch. It does not
; install a service, a driver or a browser extension, and it writes no firewall
; rule by itself.
;
; What it removes: the same files and shortcuts, the scheduled task, and every
; firewall rule the app wrote. User data (the SQLite history
; under %LOCALAPPDATA%\GexoNet and the window state under
; HKCU\Software\GexoNet) is left in place on purpose, and the notes say where
; it is so it can be deleted by hand if wanted.

#define AppName "GexoNet"
#define AppVersion "0.1.0"
#define AppExe "gexonet.exe"

[Setup]
AppId={{6F3C2A54-9E1B-4E4B-9C57-3F1C7A2D9B10}
AppName={#AppName}
AppVersion={#AppVersion}
AppPublisher=GexoNet
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
OutputBaseFilename=gexonet-setup-{#AppVersion}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
; The app asks for administrator rights in its own manifest; installing to
; Program Files needs them here too.
PrivilegesRequired=admin
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
UninstallDisplayIcon={app}\{#AppExe}

[Languages]
Name: "en"; MessagesFile: "compiler:Default.isl"
Name: "ar"; MessagesFile: "compiler:Languages\Arabic.isl"

[Tasks]
Name: "desktopicon"; Description: "Create a desktop shortcut"; GroupDescription: "Shortcuts:"

[Files]
Source: "..\app\build\windows\x64\runner\Release\*"; DestDir: "{app}"; Flags: recursesubdirs ignoreversion
; The Dart side opens gexonet_core.dll, so the build output is installed under that name.
Source: "..\core\build\Release\gx_core.dll"; DestDir: "{app}"; DestName: "gexonet_core.dll"; Flags: ignoreversion

[Icons]
Name: "{group}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{group}\Uninstall {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[UninstallRun]
; Nothing this app created may outlive it: the scheduled task and the firewall
; rules both go.
Filename: "{sys}\schtasks.exe"; Parameters: "/Delete /TN ""GexoNet measurement service"" /F"; Flags: runhidden; RunOnceId: "RemoveGexoNetTask"
Filename: "{app}\{#AppExe}"; Parameters: "--revert-firewall"; Flags: runhidden; RunOnceId: "RemoveGexoNetRules"

[Run]
; The logon task is what runs the meter with the rights it needs without asking
; again. Its name is shown in the notes so it is never a surprise in Task
; Scheduler.
Filename: "{sys}\schtasks.exe"; Parameters: "/Create /TN ""GexoNet measurement service"" /SC ONLOGON /RL HIGHEST /TR ""{app}\{#AppExe}"" /F"; Flags: runhidden; StatusMsg: "Registering the GexoNet measurement service (a logon task for the meter)"
Filename: "{app}\{#AppExe}"; Description: "Start GexoNet"; Flags: nowait postinstall skipifsilent
