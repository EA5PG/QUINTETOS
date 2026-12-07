; Instalador de DATOS FEB (Inno Setup 6). Compilar con tools\crear_instalador.ps1
; Instala en C:\Program Files\DATOS FEB (pide permisos de administrador, como cualquier instalador).
; La carpeta queda con permiso de escritura para los usuarios: el programa guarda ahi su configuracion, fotos
; y escudos y se actualiza solo sustituyendo su exe.
#ifndef PRIVILEGIOS
#define PRIVILEGIOS "admin"
; (/DPRIVILEGIOS=lowest solo para pruebas automaticas sin UAC)
#endif
#define AppName "DATOS FEB"
#define AppExe  "DATOSFEB.exe"
#define AppVersion GetFileProductVersion("..\datosfeb.exe")

[Setup]
AppId={{B7C1A3E4-5D2F-4C8A-9E61-3F0A7D4B2C15}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Arpamedia Broadcast Service, S.L.
AppPublisherURL=https://www.arpamedia.es
AppSupportURL=https://www.arpamedia.es
AppCopyright=Copyright (C) 2026 Arpamedia Broadcast Service, S.L.
VersionInfoVersion={#AppVersion}
VersionInfoCompany=Arpamedia Broadcast Service, S.L.
VersionInfoDescription=Instalador de {#AppName}
VersionInfoProductName={#AppName}
DefaultDirName={autopf}\{#AppName}
DefaultGroupName={#AppName}
DisableProgramGroupPage=yes
PrivilegesRequired={#PRIVILEGIOS}
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
LicenseFile=licencia.txt
SetupIconFile=..\assets\quintetos.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
OutputDir=..\release
OutputBaseFilename=DATOSFEB_Setup
Compression=lzma2/max
SolidCompression=yes
WizardStyle=modern
CloseApplications=yes
RestartApplications=no
#ifdef FIRMAR
SignTool=firmar
SignedUninstaller=yes
#endif

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Tasks]
Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked

[Dirs]
Name: "{app}"; Permissions: users-modify
Name: "{app}\fotos"
Name: "{app}\escudos"
Name: "{app}\grafismos"

[Files]
Source: "..\datosfeb.exe"; DestDir: "{app}"; DestName: "{#AppExe}"; Flags: ignoreversion
Source: "..\grafismos\*.gtzip"; DestDir: "{app}\grafismos"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\CHANGELOG.md"; DestDir: "{app}"; Flags: ignoreversion
#ifdef INCLUIR_FUENTES
; solo si se compila con /DINCLUIR_FUENTES=1 (la tipografia Ciutadella tiene su propia licencia)
Source: "..\fuentes\*"; DestDir: "{app}\fuentes"; Flags: ignoreversion recursesubdirs
#endif

[Icons]
Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"
Name: "{autoprograms}\Desinstalar {#AppName}"; Filename: "{uninstallexe}"
Name: "{autodesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Run]
Filename: "{app}\{#AppExe}"; Description: "Iniciar {#AppName}"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
; ficheros que crea el programa al funcionar
Type: filesandordirs; Name: "{app}\fotos"
Type: filesandordirs; Name: "{app}\escudos"
Type: filesandordirs; Name: "{commonappdata}\DATOS FEB"
Type: files; Name: "{app}\datosfeb.ini"
Type: files; Name: "{app}\quintetos.ini"
Type: files; Name: "{app}\datosfeb_cli.txt"
Type: files; Name: "{app}\*.old"
Type: files; Name: "{app}\*.new"
