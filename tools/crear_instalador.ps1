# Compila el programa y crea el instalador release\DATOSFEB_Setup.exe (necesita Inno Setup 6: winget install JRSoftware.InnoSetup).
#   .\tools\crear_instalador.ps1              -> sin firmar (los antivirus pueden avisar)
#   .\tools\crear_instalador.ps1 -Firmar      -> firma el exe y el instalador (ver tools\firmar.ps1)
#   .\tools\crear_instalador.ps1 -Fuentes     -> incluye la carpeta "fuentes" (solo si la licencia de Ciutadella lo permite)
param([switch]$Firmar, [switch]$Fuentes, [switch]$SinCompilar, [switch]$NoPublicar)
$ErrorActionPreference = 'Stop'
$raiz = Split-Path $PSScriptRoot
Set-Location $raiz
$iscc = @("$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe", "${env:ProgramFiles(x86)}\Inno Setup 6\ISCC.exe", "$env:ProgramFiles\Inno Setup 6\ISCC.exe") | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $iscc) { throw 'Falta Inno Setup 6: winget install JRSoftware.InnoSetup' }
if (-not $SinCompilar) { cmd /c ".\build.bat datosfeb_build.exe >nul 2>&1"; if (-not (Test-Path datosfeb_build.exe)) { throw 'Fallo la compilacion' }; Move-Item datosfeb_build.exe datosfeb.exe -Force }
if ($Firmar) { & "$PSScriptRoot\firmar.ps1" "$raiz\datosfeb.exe" }
# la licencia del asistente se lee como ANSI salvo que lleve BOM UTF-8
[IO.File]::WriteAllText("$raiz\installer\licencia.txt", [IO.File]::ReadAllText("$raiz\LICENSE", [Text.Encoding]::UTF8), (New-Object Text.UTF8Encoding $true))
$args = @()
if ($Fuentes) { $args += '/DINCLUIR_FUENTES=1' }
if ($Firmar)  { $args += '/DFIRMAR=1'; $args += "/Sfirmar=powershell -NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\firmar.ps1`" `$f" }
& $iscc @args "$raiz\installer\datosfeb.iss"
if ($LASTEXITCODE) { throw 'Fallo Inno Setup' }
if ($Firmar) { & "$PSScriptRoot\firmar.ps1" "$raiz\release\DATOSFEB_Setup.exe" }
Copy-Item "$raiz\datosfeb.exe" "$raiz\release\DATOSFEB.exe" -Force   # el exe suelto es el que lee el actualizador desde Drive
Get-ChildItem "$raiz\release" | Select-Object Name, Length, @{n='SHA256';e={(Get-FileHash $_.FullName).Hash}}
# a Drive automaticamente: el exe (para que los programas instalados muestren "Nueva version") y el instalador
if (-not $NoPublicar) { & "$PSScriptRoot\publicar_drive.ps1" -Archivos "$raiz\release\DATOSFEB.exe", "$raiz\release\DATOSFEB_Setup.exe" }
