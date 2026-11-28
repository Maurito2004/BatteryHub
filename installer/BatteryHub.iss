; Instalador de BatteryHub (Inno Setup 6.7+). Lo compila GitHub Actions en cada release:
;   ISCC /DAppVersion=1.4.2 /DSourceExe=..\build\BatteryHub.exe installer\BatteryHub.iss
; Se instala por usuario (sin permisos de administrador) en %LOCALAPPDATA%\Programs\BatteryHub.
; El arte sale de installer/make_art.py.

#ifndef AppVersion
  #define AppVersion "0.0.0"
#endif
#ifndef SourceExe
  #define SourceExe "..\build\BatteryHub.exe"
#endif
#define AppName "BatteryHub"
#define AppExe "BatteryHub.exe"
#define AppUrl "https://github.com/Maurito2004/BatteryHub"

[Setup]
AppId={{0A98EC14-3920-4B90-A5C2-0228639441ED}
AppName={#AppName}
AppVersion={#AppVersion}
AppVerName={#AppName} {#AppVersion}
AppPublisher=Maurito2004
AppPublisherURL={#AppUrl}
AppSupportURL={#AppUrl}/issues
AppUpdatesURL={#AppUrl}/releases
AppCopyright=Copyright (c) 2026 Maurito2004 - MIT
VersionInfoVersion={#AppVersion}
VersionInfoDescription=Instalador de {#AppName}
DefaultDirName={localappdata}\Programs\{#AppName}
DisableWelcomePage=no
DisableProgramGroupPage=yes
DisableDirPage=auto
DisableReadyPage=yes
PrivilegesRequired=lowest
ArchitecturesAllowed=x64compatible
ArchitecturesInstallIn64BitMode=x64compatible
MinVersion=10.0
OutputDir=..\dist
OutputBaseFilename={#AppName}-Setup-{#AppVersion}
SetupIconFile=..\assets\app.ico
UninstallDisplayIcon={app}\{#AppExe}
UninstallDisplayName={#AppName}
Compression=lzma2/max
SolidCompression=yes
InfoBeforeFile=privacidad.txt
; Look propio: oscuro, grafito con verde de carga, sin líneas divisorias.
WizardStyle=modern dark hidebevels
WizardBackColor=#15171B
WizardBackImageFile=art\back-100.png,art\back-125.png,art\back-150.png,art\back-200.png
WizardImageFile=art\side-100.png,art\side-125.png,art\side-150.png,art\side-200.png
WizardSmallImageFile=art\small-100.png,art\small-125.png,art\small-150.png,art\small-200.png
WizardImageAlphaFormat=defined

[Languages]
Name: "es"; MessagesFile: "compiler:Languages\Spanish.isl"

[Messages]
WelcomeLabel1=Te damos la bienvenida a BatteryHub
WelcomeLabel2=BatteryHub muestra la batería de tus auriculares, mouse, teclados y joysticks inalámbricos en la barra de tareas, con un color para cada uno y una ficha con el historial al pasar el mouse.%n%nSe instala solo para tu usuario, sin permisos de administrador. Tocá Siguiente para continuar.
FinishedHeadingLabel=¡Listo! BatteryHub quedó instalado
FinishedLabel=Vas a ver tus dispositivos a la izquierda de la barra de tareas. Pasá el mouse por encima de uno para ver su ficha, o hacé clic para abrir el menú.
InfoBeforeLabel=Qué hace BatteryHub con tus datos (resumen).

[Tasks]
Name: "autostart"; Description: "Iniciar BatteryHub con Windows"
Name: "desktopicon"; Description: "Crear un acceso directo en el escritorio"; Flags: unchecked

[Files]
Source: "{#SourceExe}"; DestDir: "{app}"; Flags: ignoreversion
Source: "..\LICENSE"; DestDir: "{app}"; DestName: "LICENSE.txt"; Flags: ignoreversion

[Icons]
Name: "{userprograms}\{#AppName}"; Filename: "{app}\{#AppExe}"; Comment: "Batería de tus dispositivos inalámbricos"
Name: "{userdesktop}\{#AppName}"; Filename: "{app}\{#AppExe}"; Tasks: desktopicon

[Registry]
; El mismo valor que escribe Configuración -> Iniciar con Windows (comillas incluidas).
Root: HKCU; Subkey: "Software\Microsoft\Windows\CurrentVersion\Run"; ValueType: string; ValueName: "{#AppName}"; ValueData: """{app}\{#AppExe}"""; Tasks: autostart; Flags: uninsdeletevalue

[Run]
Filename: "{app}\{#AppExe}"; Description: "Abrir BatteryHub ahora"; Flags: nowait postinstall skipifsilent

[UninstallDelete]
Type: files; Name: "{app}\{#AppExe}.old"
Type: dirifempty; Name: "{app}"

[Code]
procedure CloseApp();
var
  Code: Integer;
begin
  { Tray app without a visible window: close it so its exe can be replaced or removed. }
  Exec(ExpandConstant('{sys}\taskkill.exe'), '/F /IM {#AppExe}', '', SW_HIDE, ewWaitUntilTerminated, Code);
  Sleep(400);
end;

function PrepareToInstall(var NeedsRestart: Boolean): String;
begin
  CloseApp();
  Result := '';
end;

function InitializeUninstall(): Boolean;
begin
  CloseApp();
  Result := True;
end;

procedure CurUninstallStepChanged(CurUninstallStep: TUninstallStep);
begin
  if CurUninstallStep = usPostUninstall then
  begin
    RegDeleteValue(HKCU, 'Software\Microsoft\Windows\CurrentVersion\Run', '{#AppName}');
    if UninstallSilent() then Exit;
    if MsgBox('¿Borrar también tu configuración de BatteryHub (nombres de dispositivos, orden e historial de batería)?',
              mbConfirmation, MB_YESNO or MB_DEFBUTTON2) = IDYES then
      RegDeleteKeyIncludingSubkeys(HKCU, 'Software\BatteryHub');
  end;
end;
