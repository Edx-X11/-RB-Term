; RB-Term installer for Windows 10 and 11 (Inno Setup 6). Built by .github/workflows/release.yml:
;   iscc /DAppVersion=0.1.42 /DSourceDir=..\..\dist\rb-term-0.1.42-windows-x64 /DOutputDir=..\..\out packaging\windows\rb-term.iss
; Installs for you alone (no admin needed) or for everyone on the PC; upgrades in place; uninstalls from Settings > Apps.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceDir
  #error Pass /DSourceDir=<the folder windeployqt filled>
#endif
#ifndef OutputDir
  #define OutputDir "out"
#endif

[Setup]
AppId={{AAC02940-1FF8-46FA-8744-ADFAF2A96484}
AppName=RB-Term
AppVersion={#AppVersion}
AppVerName=RB-Term {#AppVersion}
AppPublisher=RBIndustries (E_DX)
AppPublisherURL=https://etworks.xyz/
AppSupportURL=https://github.com/Edx-X11/-RB-Term/issues
AppUpdatesURL=https://github.com/Edx-X11/-RB-Term/releases
AppCopyright=MIT licence
VersionInfoVersion={#AppVersion}
VersionInfoProductName=RB-Term
DefaultDirName={autopf}\RB-Term
DefaultGroupName=RB-Term
DisableProgramGroupPage=yes
; "Only for me" needs no admin; "For everyone" asks for it
PrivilegesRequired=lowest
PrivilegesRequiredOverridesAllowed=dialog
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0.17763
LicenseFile=..\..\LICENSE
SetupIconFile=..\..\data\rb-term.ico
UninstallDisplayIcon={app}\rb-term.exe
UninstallDisplayName=RB-Term
WizardStyle=modern
WizardImageFile=wizard.bmp,wizard-200.bmp
WizardSmallImageFile=wizard-small.bmp,wizard-small-200.bmp
OutputDir={#OutputDir}
OutputBaseFilename=rb-term-{#AppVersion}-windows-x64-setup
Compression=lzma2/max
SolidCompression=yes
CloseApplications=yes
ChangesAssociations=yes

[Languages]
Name: "english"; MessagesFile: "compiler:Default.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked
Name: "contextmenu"; Description: "Add ""Open RB-Term here"" when you right-click a folder"; GroupDescription: "Explorer:"

[Files]
Source: "{#SourceDir}\*"; DestDir: "{app}"; Flags: ignoreversion recursesubdirs createallsubdirs

[Icons]
Name: "{autoprograms}\RB-Term"; Filename: "{app}\rb-term.exe"; Comment: "A terminal in E_DX Rose, with profiles for RBIScript and the RBI Kernel"
Name: "{autodesktop}\RB-Term"; Filename: "{app}\rb-term.exe"; Tasks: desktopicon

[Registry]
; so Win+R "rb-term" starts it
Root: HKA; Subkey: "Software\Microsoft\Windows\CurrentVersion\App Paths\rb-term.exe"; ValueType: string; ValueData: "{app}\rb-term.exe"; Flags: uninsdeletekey
; right-click a folder, or the empty space inside one: Open RB-Term here (Windows 11: under "Show more options").
; "%V\." keeps a drive like C:\ from ending in \", which Windows reads as an escaped quote
Root: HKA; Subkey: "Software\Classes\Directory\shell\RBTerm"; ValueType: string; ValueData: "Open RB-Term here"; Flags: uninsdeletekey; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\shell\RBTerm"; ValueType: string; ValueName: "Icon"; ValueData: "{app}\rb-term.exe"; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\shell\RBTerm\command"; ValueType: string; ValueData: """{app}\rb-term.exe"" --workdir ""%V\."""; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\Background\shell\RBTerm"; ValueType: string; ValueData: "Open RB-Term here"; Flags: uninsdeletekey; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\Background\shell\RBTerm"; ValueType: string; ValueName: "Icon"; ValueData: "{app}\rb-term.exe"; Tasks: contextmenu
Root: HKA; Subkey: "Software\Classes\Directory\Background\shell\RBTerm\command"; ValueType: string; ValueData: """{app}\rb-term.exe"" --workdir ""%V\."""; Tasks: contextmenu

[Run]
Filename: "{app}\rb-term.exe"; Description: "{cm:LaunchProgram,RB-Term}"; Flags: nowait postinstall skipifsilent
