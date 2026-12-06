# Hace que los nombres de equipo de un .gtzip ocupen una sola linea (AutoSize=Shrink + TextWordWrapping=NoWrap):
# si el nombre es largo, el texto se reduce hasta caber en el ancho de la caja en vez de pasar a dos lineas.
# Uso: powershell -File patch_gt_nombres.ps1 <origen.gtzip> <destino.gtzip>
param([Parameter(Mandatory)][string]$Src, [Parameter(Mandatory)][string]$Dst)
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$Src = (Resolve-Path $Src).Path
$bytes = [IO.File]::ReadAllBytes($Src)
$in = New-Object IO.Compression.ZipArchive((New-Object IO.MemoryStream (,$bytes)), 'Read')
$tmp = "$Dst.tmp"; if (Test-Path $tmp) { Remove-Item $tmp -Force }
$out = [IO.Compression.ZipFile]::Open($tmp, 'Create')
$n = 0
foreach ($e in $in.Entries) {
    $ms = New-Object IO.MemoryStream; $s = $e.Open(); $s.CopyTo($ms); $s.Dispose(); $data = $ms.ToArray()
    if ($e.FullName -eq 'document.xml') {
        $txt = (New-Object Text.UTF8Encoding $false).GetString($data)
        $txt = [regex]::Replace($txt, '<TextBlock Name="((?:EQUIPO|NOMB EQUI)[^"]*)"([^>]*?)(/?)>', {
            param($m)
            if ($m.Groups[2].Value -match 'AutoSize=') { return $m.Value }
            $script:n++
            return '<TextBlock Name="' + $m.Groups[1].Value + '"' + $m.Groups[2].Value + ' AutoSize="Shrink" TextWordWrapping="NoWrap"' + $m.Groups[3].Value + '>'
        })
        $data = (New-Object Text.UTF8Encoding $false).GetBytes($txt)
    }
    $ne = $out.CreateEntry($e.FullName, 'Optimal'); $w = $ne.Open(); $w.Write($data, 0, $data.Length); $w.Dispose()
}
$out.Dispose(); $in.Dispose()
if (Test-Path $Dst) { Remove-Item $Dst -Force }
Move-Item $tmp $Dst
Write-Host "$([IO.Path]::GetFileName($Dst)): $n nombre(s) de equipo ajustado(s)"
