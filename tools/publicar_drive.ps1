# Publica en la carpeta de Drive release\DATOSFEB.exe (el que usa el actualizador) y release\DATOSFEB_Setup.exe (el instalador)
# y comprueba que la descarga publica de cada uno es identica. En cuanto el exe de Drive tiene una version mayor, los programas
# instalados muestran el boton "Nueva version".
# La carpeta se sincroniza con Google Drive para escritorio (por defecto G:\Mi unidad\DATOS FEB; se puede cambiar con $env:DATOSFEB_DRIVE).
param([string[]]$Archivos = @((Join-Path (Split-Path $PSScriptRoot) 'release\DATOSFEB.exe'),
                              (Join-Path (Split-Path $PSScriptRoot) 'release\DATOSFEB_Setup.exe')),
      [string]$Carpeta = $(if ($env:DATOSFEB_DRIVE) { $env:DATOSFEB_DRIVE } else { 'G:\Mi unidad\DATOS FEB' }),
      [int]$EsperaMax = 300)
$ErrorActionPreference = 'Stop'
$carpetaId = '1SSg-SHzbW1Mr31PL8JxiziEN65t6ajge'   # la misma que usa el actualizador del programa (datosfeb.cpp)
foreach ($a in $Archivos) { if (-not (Test-Path $a)) { throw "No existe $a" } }
if (-not (Test-Path $Carpeta)) { throw "No se encuentra la carpeta de Drive sincronizada: $Carpeta (Drive para escritorio iniciado?)" }

foreach ($a in $Archivos) {
    $nombre = Split-Path $a -Leaf
    $hash = (Get-FileHash $a).Hash
    $ver  = "$((Get-Item $a).VersionInfo.FileVersion)".Trim()
    Copy-Item $a (Join-Path $Carpeta $nombre) -Force
    "Copiado $nombre v$ver a $Carpeta; esperando a que Drive lo sirva..."
    $ini = Get-Date; $ok = $false
    while (-not $ok -and ((Get-Date) - $ini).TotalSeconds -lt $EsperaMax) {
        Start-Sleep 10
        try {
            $h = (Invoke-WebRequest "https://drive.google.com/embeddedfolderview?id=$carpetaId" -UseBasicParsing).Content
            $m = [regex]::Match($h, 'id="entry-([A-Za-z0-9_-]{20,})".{0,900}?flip-entry-title">' + [regex]::Escape($nombre) + '<', 'Singleline')
            if (-not $m.Success) { continue }
            $tmp = Join-Path $env:TEMP 'datosfeb_drive_check.bin'
            Invoke-WebRequest "https://drive.usercontent.google.com/download?export=download&confirm=t&id=$($m.Groups[1].Value)" -OutFile $tmp -UseBasicParsing
            $ok = (Get-FileHash $tmp).Hash -eq $hash
            Remove-Item $tmp -Force
        } catch { }
    }
    if (-not $ok) { throw "Drive aun no sirve $nombre v$ver tras $EsperaMax s (la sincronizacion puede tardar; vuelve a comprobarlo)." }
    "OK: Drive sirve $nombre v$ver (SHA256 $hash)."
}
