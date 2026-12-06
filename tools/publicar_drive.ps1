# Publica release\DATOSFEB.exe en la carpeta de Drive desde la que se actualizan los usuarios y comprueba que la descarga publica
# es identica. En cuanto el exe de Drive tiene una version mayor, los programas instalados muestran el boton "Nueva version".
# La carpeta se sincroniza con Google Drive para escritorio (por defecto G:\Mi unidad\DATOS FEB; se puede cambiar con $env:DATOSFEB_DRIVE).
param([string]$Exe = (Join-Path (Split-Path $PSScriptRoot) 'release\DATOSFEB.exe'),
      [string]$Carpeta = $(if ($env:DATOSFEB_DRIVE) { $env:DATOSFEB_DRIVE } else { 'G:\Mi unidad\DATOS FEB' }),
      [int]$EsperaMax = 300)
$ErrorActionPreference = 'Stop'
$carpetaId = '1SSg-SHzbW1Mr31PL8JxiziEN65t6ajge'   # la misma que usa el actualizador del programa (datosfeb.cpp)
if (-not (Test-Path $Exe)) { throw "No existe $Exe" }
if (-not (Test-Path $Carpeta)) { throw "No se encuentra la carpeta de Drive sincronizada: $Carpeta (Drive para escritorio iniciado?)" }
$hash = (Get-FileHash $Exe).Hash
$ver  = (Get-Item $Exe).VersionInfo.FileVersion
Copy-Item $Exe (Join-Path $Carpeta 'DATOSFEB.exe') -Force
"Copiado DATOSFEB.exe v$ver a $Carpeta; esperando a que Drive lo sirva..."
$ini = Get-Date
while (((Get-Date) - $ini).TotalSeconds -lt $EsperaMax) {
    Start-Sleep 10
    try {
        $h = (Invoke-WebRequest "https://drive.google.com/embeddedfolderview?id=$carpetaId" -UseBasicParsing).Content
        $m = [regex]::Match($h, 'id="entry-([A-Za-z0-9_-]{20,})".{0,900}?flip-entry-title">DATOSFEB\.exe<', 'Singleline')
        if (-not $m.Success) { continue }
        $tmp = Join-Path $env:TEMP 'datosfeb_drive_check.exe'
        Invoke-WebRequest "https://drive.usercontent.google.com/download?export=download&confirm=t&id=$($m.Groups[1].Value)" -OutFile $tmp -UseBasicParsing
        if ((Get-FileHash $tmp).Hash -eq $hash) { Remove-Item $tmp -Force; "OK: Drive sirve la v$ver (SHA256 $hash). Los usuarios recibiran el aviso de actualizacion."; return }
    } catch { }
}
throw "Drive aun no sirve la v$ver tras $EsperaMax s (la sincronizacion puede tardar; vuelve a comprobarlo)."
