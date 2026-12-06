# Genera el GT Title "10_ESTADISTICAS.gtzip" (estadisticas de equipo) en la linea grafica de los
# grafismos 01/04/06/09 (naranja #FF6B00, negro #232427, filas #F1F1EF/#DEDFDF, pie #76777A, fuente Ciutadella).
# Uso: powershell -File gen_estadisticas.ps1 [-Out ..\grafismos]
param([string]$Out = (Join-Path $PSScriptRoot '..\grafismos'))
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$NAME = '10_ESTADISTICAS'

# ------------------------------------------------------------- geometria (px, lienzo 1920x1080)
$X0 = 460; $X1 = 1460; $W = $X1 - $X0
$HDR_Y = 104; $HDR_H = 70; $HDR_CUT = 32
$BAR_Y = 178; $BAR_H = 72; $STRIP_Y = 250; $STRIP_H = 6
$ROW_Y0 = 261; $ROW_H = 48; $ROW_PITCH = 50; $NROWS = 12
$FOOT_Y = $ROW_Y0 + $NROWS * $ROW_PITCH + 1 ; $FOOT_H = 76
$FPS = 50; $DUR = 3.0; $NF = [int]($FPS * $DUR)
$ORANGE = [Drawing.Color]::FromArgb(255,255,107,0)
$DARK   = [Drawing.Color]::FromArgb(255,35,36,39)
$LIGHT  = [Drawing.Color]::FromArgb(255,241,241,239)
$ALT    = [Drawing.Color]::FromArgb(255,222,223,223)
$GREY   = [Drawing.Color]::FromArgb(255,118,119,122)

$labels = 'PUNTOS','TIROS DE CAMPO','TIROS DE 2','TIROS DE 3','TIROS LIBRES','REBOTES','ASISTENCIAS','ROBOS','PÉRDIDAS','TAPONES','FALTAS','VALORACIÓN'
$ph     = '888','88/88 (88,8%)','88/88 (88,8%)','88/88 (88,8%)','88/88 (88,8%)','888','888','888','888','888','888','888'

function Ease([double]$x) { if ($x -le 0) { return 0.0 }; if ($x -ge 1) { return 1.0 }
    if ($x -lt 0.5) { return 4*$x*$x*$x } else { return 1 - [Math]::Pow(-2*$x+2,3)/2 } }
function Prog([double]$t,[double]$t0,[double]$d) { return (Ease (($t-$t0)/$d)) }
function Brush($c) { New-Object Drawing.SolidBrush $c }

# ------------------------------------------------------------- un fotograma de la animacion
function Draw-Frame([double]$t, [bool]$final) {
    $bmp = New-Object Drawing.Bitmap 1920,1080,([Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'; $g.PixelOffsetMode = 'Half'
    $g.Clear([Drawing.Color]::Transparent)
    $bO = Brush $ORANGE; $bD = Brush $DARK; $bG = Brush $GREY

    # cabecera naranja (esquina inferior derecha en diagonal)
    $f = Prog $t 0.15 0.5
    if ($f -gt 0) {
        $g.SetClip([Drawing.RectangleF]::new($X0,$HDR_Y,$W*$f,$HDR_H))
        $pts = @([Drawing.PointF]::new($X0,$HDR_Y),[Drawing.PointF]::new($X1-$HDR_CUT,$HDR_Y),[Drawing.PointF]::new($X1,$HDR_Y+$HDR_H),[Drawing.PointF]::new($X0,$HDR_Y+$HDR_H))
        $g.FillPolygon($bO,[Drawing.PointF[]]$pts); $g.ResetClip()
    }
    # barra oscura de equipos + linea naranja inferior
    $f = Prog $t 0.35 0.5
    if ($f -gt 0) {
        $g.SetClip([Drawing.RectangleF]::new($X0,$BAR_Y,$W*$f,$BAR_H+$STRIP_H))
        $g.FillRectangle($bD,$X0,$BAR_Y,$W,$BAR_H); $g.FillRectangle($bO,$X0,$STRIP_Y,$W,$STRIP_H); $g.ResetClip()
    }
    # filas
    for ($i=0; $i -lt $NROWS; $i++) {
        $f = Prog $t (0.8 + 0.07*$i) 0.4
        if ($f -le 0) { continue }
        $y = $ROW_Y0 + $i*$ROW_PITCH
        $g.SetClip([Drawing.RectangleF]::new($X0,$y,$W*$f,$ROW_H))
        $c = if ($i % 2 -eq 0) { $LIGHT } else { $ALT }
        $b = Brush $c; $g.FillRectangle($b,$X0,$y,$W,$ROW_H); $b.Dispose()
        $lp = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(150,150,150,150)),1
        $g.DrawLine($lp,$X0,$y+$ROW_H-1,$X1,$y+$ROW_H-1); $lp.Dispose()
        $g.FillRectangle($bO,$X1-6,$y,6,$ROW_H)
        $g.ResetClip()
    }
    # pie gris
    $f = Prog $t 2.0 0.4
    if ($f -gt 0) {
        $g.SetClip([Drawing.RectangleF]::new($X0,$FOOT_Y,$W*$f,$FOOT_H))
        $g.FillRectangle($bG,$X0,$FOOT_Y,$W,$FOOT_H); $g.ResetClip()
    }
    $g.Dispose(); $bO.Dispose(); $bD.Dispose(); $bG.Dispose()
    return $bmp
}

# ------------------------------------------------------------- textos (TextBlocks del GT)
$fm = [Drawing.Font]::new('Ciutadella Light',38,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$tmp = [Drawing.Graphics]::FromImage((New-Object Drawing.Bitmap 10,10))
$wCab = [int][Math]::Ceiling($tmp.MeasureString('ESTADÍSTICAS',$fm,2000,[Drawing.StringFormat]::GenericTypographic).Width) + 14

$tb = New-Object System.Collections.Generic.List[object]
function Add-TB($name,$x,$y,$w,$h,$text,$weight,$size,$align,$fill) {
    $tb.Add([pscustomobject]@{ Name=$name; X=$x; Y=$y; W=$w; H=$h; Text=$text; Weight=$weight; Size=$size; Align=$align; Fill=$fill })
}
# de atras hacia delante (el orden del XML es el orden de capas)
for ($i=$NROWS; $i -ge 1; $i--) {
    $y = $ROW_Y0 + ($i-1)*$ROW_PITCH; $n = '{0:D2}' -f $i
    Add-TB "R$n VIS" 1120 $y 330 $ROW_H $ph[$i-1] 'Medium' 32 'Center' '#FF000000'
    Add-TB "R$n LOC" 470  $y 330 $ROW_H $ph[$i-1] 'Medium' 32 'Center' '#FF000000'
    Add-TB "R$n LAB" 810  $y 300 $ROW_H $labels[$i-1] 'Bold' 26 'Center' '#FF000000'
}
Add-TB 'PIE'        ($X0+20) $FOOT_Y ($W-40) $FOOT_H 'PARCIALES  00-00  /  00-00  /  00-00  /  00-00' 'Medium' 30 'Left' '#FF000000'
Add-TB 'EQUIPO VIS' 1085 $BAR_Y 360 $BAR_H 'EQUIPO VISITANTE' 'Bold' 40 'Right' '#FFFFFFFF'
Add-TB 'MARCADOR'   860  $BAR_Y 200 $BAR_H '00 - 00' 'Bold' 44 'Center' '#FFFF6B00'
Add-TB 'EQUIPO LOC' ($X0+15) $BAR_Y 360 $BAR_H 'EQUIPO LOCAL' 'Bold' 40 'Left' '#FFFFFFFF'
Add-TB 'CABECERA1'  ($X0+15+$wCab) ($HDR_Y) 360 $HDR_H 'DEL PARTIDO' 'Bold' 38 'Left' '#FF000000'
Add-TB 'CABECERA'   ($X0+15) ($HDR_Y) ($wCab+10) $HDR_H 'ESTADÍSTICAS' 'Thin' 38 'Left' '#FF000000'

function Esc($s) { [Security.SecurityElement]::Escape($s) }
$sbT = New-Object Text.StringBuilder
foreach ($b in $tb) {
    $attr = "Name=`"$($b.Name)`" Dimensions=`"$($b.W),$($b.H),0`" Location=`"$($b.X),$($b.Y),0`" Text=`"$(Esc $b.Text)`" FontFamily=`"Ciutadella`" FontWeight=`"$($b.Weight)`" FontSize=`"$($b.Size)`""
    if ($b.Align -ne 'Left') { $attr += " TextAlign=`"$($b.Align)`"" }
    $attr += ' VerticalAlign="Center"'
    if ($b.Name -match '^EQUIPO ') { $attr += ' AutoSize="Shrink" TextWordWrapping="NoWrap"' }   # nombre largo: una sola linea, reduce el texto para caber
    [void]$sbT.AppendLine("        <TextBlock $attr>")
    [void]$sbT.AppendLine("          <TextBlock.Fill>`r`n            <Brush Color=`"$($b.Fill)`" />`r`n          </TextBlock.Fill>")
    [void]$sbT.AppendLine("          <TextBlock.Stroke>`r`n            <Brush Color=`"#FFFFFFFF`" />`r`n          </TextBlock.Stroke>")
    [void]$sbT.AppendLine('        </TextBlock>')
}

# ------------------------------------------------------------- animaciones (mismas que el resto de la serie)
$INTERP = 'Interpolation="CubicEasingInOut"'
$anim = New-Object Text.StringBuilder
function A($s) { [void]$anim.AppendLine("      $s") }
A "<Reveal Object=`"CABECERA`" Delay=`"0.7`" Duration=`"0.5`" $INTERP Direction=`"Right`" />"
A "<Reveal Object=`"CABECERA1`" Delay=`"0.7`" Duration=`"0.5`" $INTERP Direction=`"Right`" />"
A "<Reveal Object=`"EQUIPO LOC`" Delay=`"1.05`" Duration=`"0.3`" $INTERP />"
A "<Reveal Object=`"EQUIPO VIS`" Delay=`"1.05`" Duration=`"0.3`" $INTERP Direction=`"Right`" />"
A "<Fade Object=`"MARCADOR`" Delay=`"1.3`" Duration=`"0.4`" $INTERP />"
for ($i=1; $i -le $NROWS; $i++) {
    $n = '{0:D2}' -f $i; $d = [Math]::Round(2.0 + 0.04*($i-1),2)
    A "<Fade Object=`"R$n LAB`" Delay=`"$d`" Duration=`"0.5`" $INTERP />"
    A "<Fade Object=`"R$n LOC`" Delay=`"$d`" Duration=`"0.5`" $INTERP />"
    A "<Fade Object=`"R$n VIS`" Delay=`"$d`" Duration=`"0.5`" $INTERP />"
}
A "<Fade Object=`"PIE`" Delay=`"2.5`" Duration=`"0.5`" $INTERP />"
A "<ImageSequence Object=`"NO TOCAR`" Duration=`"$DUR`" />"

# ------------------------------------------------------------- fotogramas + paquete
$folder = [guid]::NewGuid().ToString()
$tmpDir = Join-Path ([IO.Path]::GetTempPath()) "gt_$NAME"
if (Test-Path $tmpDir) { Remove-Item $tmpDir -Recurse -Force }
New-Item -ItemType Directory $tmpDir | Out-Null
$frames = @()
for ($k=0; $k -lt $NF; $k++) {
    $t = $k / $FPS
    $bmp = Draw-Frame $t $false
    $guid = [guid]::NewGuid().ToString()
    $bmp.Save((Join-Path $tmpDir $guid),[Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
    $frames += [pscustomobject]@{ Guid=$guid; Name = "$folder\${NAME}_{0:D5}.png" -f $k }
    if ($k % 25 -eq 0) { Write-Host "fotograma $k/$NF" }
}

$docXml = @"
<?xml version="1.0" encoding="utf-16"?>
<Composition Width="1920" Height="1080">
  <Layer Name="Layer1" Dimensions="1920,1080,0">
    <Layer.Composition>
      <Composition Width="1920" Height="1080">
        <Image Name="NO TOCAR" Dimensions="1920,1080,0">
          <Image.Bitmap>
            <Bitmap Source="$($frames[0].Name)" Position="1" />
          </Image.Bitmap>
        </Image>
$($sbT.ToString().TrimEnd())
      </Composition>
    </Layer.Composition>
  </Layer>
  <Storyboard>
    <Storyboard.Animations>
$($anim.ToString().TrimEnd())
    </Storyboard.Animations>
  </Storyboard>
</Composition>
"@
$res = New-Object Text.StringBuilder
[void]$res.Append("<resources><resource filename=`"$($frames[0].Name)`">")
foreach ($f in $frames) { [void]$res.Append("<source guid=`"$($f.Guid)`">$($f.Name)</source>") }
[void]$res.Append('</resource></resources>')
$ct = New-Object Text.StringBuilder
[void]$ct.Append('<?xml version="1.0" encoding="utf-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="xml" ContentType="text/xml" /><Default Extension="png" ContentType="image/png" />')
foreach ($f in $frames) { [void]$ct.Append("<Override PartName=`"/$($f.Guid)`" ContentType=`"application/octet-stream`" />") }
[void]$ct.Append('</Types>')

# ------------------------------------------------------------- vista previa / miniatura (texto aproximado con GDI+)
function Draw-Text($g,$b) {
    $w = switch ($b.Weight) { 'Bold' {'Ciutadella Bold'} 'Thin' {'Ciutadella Light'} default {'Ciutadella Medium'} }
    $font = [Drawing.Font]::new($w,[float]$b.Size,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
    $sf = New-Object Drawing.StringFormat; $sf.LineAlignment = 'Center'; $sf.FormatFlags = 'NoWrap'
    $sf.Alignment = switch ($b.Align) { 'Center' {'Center'} 'Right' {'Far'} default {'Near'} }
    $col = [Drawing.ColorTranslator]::FromHtml('#' + $b.Fill.Substring(3))
    $br = Brush $col
    $g.DrawString($b.Text,$font,$br,[Drawing.RectangleF]::new($b.X,$b.Y,$b.W,$b.H),$sf); $br.Dispose(); $font.Dispose()
}
$final = Draw-Frame 5 $true
$pg = [Drawing.Graphics]::FromImage($final); $pg.TextRenderingHint = 'AntiAliasGridFit'
foreach ($b in $tb) { Draw-Text $pg $b }; $pg.Dispose()
# fondo ajedrezado para la miniatura (como las de los demas grafismos)
$th = New-Object Drawing.Bitmap 640,360; $tg = [Drawing.Graphics]::FromImage($th)
$c1 = Brush ([Drawing.Color]::FromArgb(255,150,150,150)); $c2 = Brush ([Drawing.Color]::FromArgb(255,110,110,110))
for ($yy=0; $yy -lt 360; $yy+=10) { for ($xx=0; $xx -lt 640; $xx+=10) { $c = if ((($xx+$yy)/10) % 2 -eq 0) {$c1} else {$c2}; $tg.FillRectangle($c,$xx,$yy,10,10) } }
$tg.InterpolationMode = 'HighQualityBicubic'; $tg.DrawImage($final,0,0,640,360); $tg.Dispose()
$thumbPath = Join-Path $tmpDir 'thumbnail.png'; $th.Save($thumbPath,[Drawing.Imaging.ImageFormat]::Png); $th.Dispose()
$final.Save((Join-Path $Out "$NAME`_preview.png"),[Drawing.Imaging.ImageFormat]::Png); $final.Dispose()

# ------------------------------------------------------------- zip .gtzip
$zipPath = Join-Path $Out "$NAME.gtzip"
if (Test-Path $zipPath) { Remove-Item $zipPath -Force }
$utf8 = New-Object Text.UTF8Encoding $false
$zip = [IO.Compression.ZipFile]::Open($zipPath,'Create')
function Add-Text($zip,$name,$text) { $e = $zip.CreateEntry($name,'Optimal'); $s = $e.Open(); $by = $utf8.GetBytes($text); $s.Write($by,0,$by.Length); $s.Dispose() }
Add-Text $zip 'document.xml' $docXml
Add-Text $zip 'resources.xml' $res.ToString()
Add-Text $zip '[Content_Types].xml' $ct.ToString()
[void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,$thumbPath,'thumbnail.png','Optimal')
foreach ($f in $frames) { [void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,(Join-Path $tmpDir $f.Guid),$f.Guid,'Optimal') }
$zip.Dispose()
Remove-Item $tmpDir -Recurse -Force
Write-Host "OK -> $zipPath ($([Math]::Round((Get-Item $zipPath).Length/1MB,1)) MB)"

