; Inno Setup script for the Amiga Boing Ball Screensaver (v2.4.2)
; -------------------------------------------------------------------------
; Builds a Windows installer that places BoingBallSaver.scr into the system
; directory (System32) so it appears in the Screen Saver list.
;
; Original project by Sinphaltimus (MIT). Installer and v2.4.x enhancements
; by Markus Debus, CITRO Computer. The MIT license is retained.
;
; HOW TO BUILD THE INSTALLER
;   1. Build the screensaver (Visual Studio Release/x64 or MinGW, see BUILD.md)
;      and place the result as "BoingBallSaver_v2.4.2.scr" in the REPO ROOT
;      (one level above this installer/ folder) — or adjust MyScrSource below.
;   2. Install Inno Setup (https://jrsoftware.org/isdl.php).
;   3. Open this file in Inno Setup and click Compile (or run:
;      "%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" installer\BoingBallSaver.iss).
;   The output "BoingBallSaver_v2.4.2_Setup.exe" is written to the repo root.
;
; CODE SIGNING (recommended before publishing)
;   Sign the .scr first, then let Inno sign the installer. Define a sign tool in
;   Tools > Configure Sign Tools (e.g. named "signtool") pointing to your
;   SimplySign/Certum signtool command, then uncomment the SignTool line below.
; -------------------------------------------------------------------------

#define MyAppName        "Amiga Boing Ball Screensaver"
#define MyAppVersion     "2.4.2"
#define MyAppPublisher   "CITRO Computer (Markus Debus)"
#define MyAppURL         "https://github.com/citrocom/Amiga-Boing-Ball-Screensaver-for-Windows-10-and-11"
#define MyScrName        "BoingBallSaver.scr"
#define MyScrSource      "..\BoingBallSaver_v2.4.2.scr"
#define MyLicense        "..\LICENSE"

[Setup]
AppId={{B0A9F3C2-4E7D-4C21-9B3A-7F2E1D6C8A42}
AppName={#MyAppName}
AppVersion={#MyAppVersion}
AppVerName={#MyAppName} {#MyAppVersion}
AppPublisher={#MyAppPublisher}
AppPublisherURL={#MyAppURL}
AppSupportURL={#MyAppURL}
DefaultDirName={sys}
DisableDirPage=yes
DisableProgramGroupPage=yes
PrivilegesRequired=admin
; The .scr is 64-bit, so install into the real System32 (not SysWOW64).
; Inno 6.3+ users may use "x64compatible" (also covers ARM64 x64 emulation).
ArchitecturesAllowed=x64
ArchitecturesInstallIn64BitMode=x64
OutputDir=..
OutputBaseFilename=BoingBallSaver_v{#MyAppVersion}_Setup
LicenseFile={#MyLicense}
Compression=lzma2
SolidCompression=yes
WizardStyle=modern
UninstallDisplayName={#MyAppName}
; SignTool=signtool $f

[Languages]
Name: "german";  MessagesFile: "compiler:Languages\German.isl"
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "setactive";   GroupDescription: "Nach der Installation:"; Description: "Diesen Bildschirmschoner als aktiven festlegen"
Name: "opensettings"; GroupDescription: "Nach der Installation:"; Description: "Einstellungen jetzt oeffnen"; Flags: unchecked

[Files]
Source: "{#MyScrSource}"; DestDir: "{sys}"; DestName: "{#MyScrName}"; \
    Flags: ignoreversion restartreplace uninsrestartdelete

[Registry]
; Optional: activate this screensaver for the installing user (see note above:
; if a standard user elevates with another admin account, this writes to that
; admin's hive — hence it is an opt-in task, and the user can always just pick
; the saver in the Screen Saver settings instead).
Root: HKCU; Subkey: "Control Panel\Desktop"; ValueType: string; \
    ValueName: "SCRNSAVE.EXE"; ValueData: "{sys}\{#MyScrName}"; Tasks: setactive
Root: HKCU; Subkey: "Control Panel\Desktop"; ValueType: string; \
    ValueName: "ScreenSaveActive"; ValueData: "1"; Tasks: setactive

[Run]
Filename: "{sys}\{#MyScrName}"; Parameters: "/c"; \
    Description: "Einstellungen oeffnen"; Flags: postinstall skipifsilent nowait; Tasks: opensettings

[UninstallDelete]
Type: files; Name: "{sys}\{#MyScrName}"
