# Genera el GT Title "11_RANKINGS.gtzip": los 3 mejores de cada equipo en puntos, rebotes, asistencias y faltas,
# con la foto pequena de cada jugador. Misma linea grafica y animacion que 01/04/06/09/10.
# Campos de texto: L01..L12 / V01..V12 + " NOM" / " VAL"; imagenes: L01..V12 + " FOTO"; EQUIPO LOC / EQUIPO VIS.
# Uso: powershell -File gen_rankings.ps1 [-Out ..\grafismos]
param([string]$Out = (Join-Path $PSScriptRoot '..\grafismos'))
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem
$ErrorActionPreference = 'Stop'
New-Item -ItemType Directory -Force $Out | Out-Null
$Out = (Resolve-Path $Out).Path
$NAME = '11_RANKINGS'

# ------------------------------------------------------------- geometria (lienzo 1920x1080)
$CW = 790                      # ancho de cada columna
$XL = 150; $XV = 980           # x de las columnas local / visitante
$HDR_Y = 70; $HDR_H = 70; $HDR_CUT = 32
$BAR_Y = 144; $BAR_H = 72; $STRIP_Y = 216; $STRIP_H = 6
$G_Y0 = 233; $G_PITCH = 198    # cuatro bloques (puntos, rebotes, asistencias, faltas)
$CAT_H = 34; $ROW_DY = 38; $ROW_H = 48; $ROW_PITCH = 50
$DY = 63                       # desplazamiento hacia abajo para dejar libre la parte superior (logotipos)
$FPS = 50; $DUR = 6.4; $NF = [int]($FPS * $DUR)
$ORANGE = [Drawing.Color]::FromArgb(255,255,107,0)
$DARK   = [Drawing.Color]::FromArgb(255,35,36,39)
$LIGHT  = [Drawing.Color]::FromArgb(255,241,241,239)
$ALT    = [Drawing.Color]::FromArgb(255,222,223,223)
$GREY   = [Drawing.Color]::FromArgb(255,118,119,122)
$cats   = 'PUNTOS','REBOTES','ASISTENCIAS','FALTAS'
$samp   = @(@('31. M. TEAGUE','16 PTS'),@('20. W. DREAMER','15 PTS'),@('33. M. TORRES CUEVAS','11 PTS'),
            @('20. W. DREAMER','8 REB'),@('12. G. KORSANTIA','6 REB'),@('31. M. TEAGUE','4 REB'),
            @('28. R. DIAS MARQUES LISBOA SANTOS','5 ASI'),@('31. M. TEAGUE','4 ASI'),@('33. M. TORRES CUEVAS','3 ASI'),
            @('20. W. DREAMER','4 FP'),@('10. A. PARRADO CALABRIA','3 FP'),@('12. G. KORSANTIA','3 FP'))

function Ease([double]$x) { if ($x -le 0) { return 0.0 }; if ($x -ge 1) { return 1.0 }
    if ($x -lt 0.5) { return 4*$x*$x*$x } else { return 1 - [Math]::Pow(-2*$x+2,3)/2 } }
function Prog([double]$t,[double]$t0,[double]$d) { return (Ease (($t-$t0)/$d)) }
function Brush($c) { New-Object Drawing.SolidBrush $c }

# rectangulo revelado: columna local de izquierda a derecha, visitante de derecha a izquierda
function Clip-Reveal($g,[int]$col,[double]$x0,[double]$y,[double]$h,[double]$f) {
    $wv = $CW * $f
    if ($col -eq 0) { $g.SetClip([Drawing.RectangleF]::new($x0,$y,$wv,$h)) } else { $g.SetClip([Drawing.RectangleF]::new($x0+$CW-$wv,$y,$wv,$h)) }
}

function Draw-Frame([double]$t) {
    $bmp = New-Object Drawing.Bitmap 1920,1080,([Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'; $g.PixelOffsetMode = 'Half'
    $g.Clear([Drawing.Color]::Transparent)
    $g.TranslateTransform(960,540+$DY); $g.ScaleTransform(0.765,0.765); $g.TranslateTransform(-960,-540)
    $bO = Brush $ORANGE; $bD = Brush $DARK; $bG = Brush $GREY
    foreach ($col in 0,1) {
        $x0 = if ($col -eq 0) { $XL } else { $XV }; $x1 = $x0 + $CW
        # cabecera naranja (corte diagonal hacia el centro)
        $f = Prog $t 0.15 0.5
        if ($f -gt 0) {
            Clip-Reveal $g $col $x0 $HDR_Y $HDR_H $f
            if ($col -eq 0) { $pts = @([Drawing.PointF]::new($x0,$HDR_Y),[Drawing.PointF]::new($x1-$HDR_CUT,$HDR_Y),[Drawing.PointF]::new($x1,$HDR_Y+$HDR_H),[Drawing.PointF]::new($x0,$HDR_Y+$HDR_H)) }
            else            { $pts = @([Drawing.PointF]::new($x0+$HDR_CUT,$HDR_Y),[Drawing.PointF]::new($x1,$HDR_Y),[Drawing.PointF]::new($x1,$HDR_Y+$HDR_H),[Drawing.PointF]::new($x0,$HDR_Y+$HDR_H)) }
            $g.FillPolygon($bO,[Drawing.PointF[]]$pts); $g.ResetClip()
        }
        # barra oscura + linea naranja
        $f = Prog $t 0.35 0.5
        if ($f -gt 0) {
            Clip-Reveal $g $col $x0 $BAR_Y ($BAR_H+$STRIP_H) $f
            $g.FillRectangle($bD,$x0,$BAR_Y,$CW,$BAR_H); $g.FillRectangle($bO,$x0,$STRIP_Y,$CW,$STRIP_H); $g.ResetClip()
        }
        # bloques: barra de categoria + 3 filas
        for ($gi=0; $gi -lt 4; $gi++) {
            $yb = $G_Y0 + $gi*$G_PITCH
            $k = $gi*4
            $f = Prog $t (1.6 + 0.14*$k) 0.4
            if ($f -gt 0) { Clip-Reveal $g $col $x0 $yb $CAT_H $f; $g.FillRectangle($bG,$x0,$yb,$CW,$CAT_H); $g.ResetClip() }
            for ($r=0; $r -lt 3; $r++) {
                $f = Prog $t (1.6 + 0.14*($k+1+$r)) 0.4
                if ($f -le 0) { continue }
                $y = $yb + $ROW_DY + $r*$ROW_PITCH
                Clip-Reveal $g $col $x0 $y $ROW_H $f
                $c = if ($r % 2 -eq 0) { $LIGHT } else { $ALT }
                $b = Brush $c; $g.FillRectangle($b,$x0,$y,$CW,$ROW_H); $b.Dispose()
                $lp = New-Object Drawing.Pen ([Drawing.Color]::FromArgb(150,150,150,150)),1
                $g.DrawLine($lp,$x0,$y+$ROW_H-1,$x1,$y+$ROW_H-1); $lp.Dispose()
                if ($col -eq 0) { $g.FillRectangle($bO,$x1-6,$y,6,$ROW_H) } else { $g.FillRectangle($bO,$x0,$y,6,$ROW_H) }
                $g.ResetClip()
            }
        }
    }
    $g.Dispose(); $bO.Dispose(); $bD.Dispose(); $bG.Dispose()
    return $bmp
}

# ------------------------------------------------------------- imagen de relleno para las fotos (silueta)
$ph = New-Object Drawing.Bitmap 96,96,([Drawing.Imaging.PixelFormat]::Format32bppArgb)
$pg = [Drawing.Graphics]::FromImage($ph); $pg.SmoothingMode = 'AntiAlias'
$pg.Clear([Drawing.Color]::FromArgb(255,222,223,223))
$sb = Brush ([Drawing.Color]::FromArgb(255,160,161,164))
$pg.FillEllipse($sb,30,14,36,40); $pg.FillEllipse($sb,10,58,76,70); $pg.Dispose(); $sb.Dispose()

# ------------------------------------------------------------- textos e imagenes
$fmL = [Drawing.Font]::new('Ciutadella Light',38,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$fmB = [Drawing.Font]::new('Ciutadella Bold',38,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
$tmp = [Drawing.Graphics]::FromImage((New-Object Drawing.Bitmap 10,10)); $gt = [Drawing.StringFormat]::GenericTypographic
$bR = [int][Math]::Ceiling($tmp.MeasureString('RANKING',$fmL,2000,$gt).Width)
$bL = [int][Math]::Ceiling($tmp.MeasureString('LOCAL',$fmB,2000,$gt).Width)
$bV = [int][Math]::Ceiling($tmp.MeasureString('VISITANTE',$fmB,2000,$gt).Width)
$wRank = $bR + 40; $wLoc = $bL + 40; $wVis = $bV + 40

$tb = New-Object System.Collections.Generic.List[object]
$im = New-Object System.Collections.Generic.List[object]
function Add-TB($name,$x,$y,$w,$h,$text,$weight,$size,$align,$fill) {
    $tb.Add([pscustomobject]@{ Name=$name; X=$x; Y=$y; W=$w; H=$h; Text=$text; Weight=$weight; Size=$size; Align=$align; Fill=$fill })
}
for ($col=0; $col -lt 2; $col++) {
    $x0 = if ($col -eq 0) { $XL } else { $XV }; $x1 = $x0 + $CW; $p = if ($col -eq 0) { 'L' } else { 'V' }
    for ($gi=0; $gi -lt 4; $gi++) {
        $yb = $G_Y0 + $gi*$G_PITCH
        for ($r=0; $r -lt 3; $r++) {
            $idx = $gi*3 + $r + 1; $n = '{0}{1:D2}' -f $p,$idx; $y = $yb + $ROW_DY + $r*$ROW_PITCH
            $s = $samp[$idx-1]
            if ($col -eq 0) {
                $im.Add([pscustomobject]@{ Name="$n FOTO"; X=$x0+4; Y=$y+2; S=44 })
                Add-TB "$n NOM" ($x0+58) $y 520 $ROW_H 'JUGADOR' 'Medium' 30 'Left' '#FF000000'
                Add-TB "$n VAL" ($x1-18-170) $y 170 $ROW_H $s[1] 'Bold' 30 'Right' '#FF000000'
            } else {
                $im.Add([pscustomobject]@{ Name="$n FOTO"; X=$x1-4-44; Y=$y+2; S=44 })
                Add-TB "$n NOM" ($x1-58-520) $y 520 $ROW_H 'JUGADOR' 'Medium' 30 'Right' '#FF000000'
                Add-TB "$n VAL" ($x0+20) $y 170 $ROW_H $s[1] 'Bold' 30 'Left' '#FF000000'
            }
        }
        if ($col -eq 0) { Add-TB ("CAT LOC {0}" -f ($gi+1)) ($x0+15) $yb 400 $CAT_H $cats[$gi] 'Bold' 22 'Left' '#FFFFFFFF' }
        else            { Add-TB ("CAT VIS {0}" -f ($gi+1)) ($x1-15-400) $yb 400 $CAT_H $cats[$gi] 'Bold' 22 'Right' '#FFFFFFFF' }
    }
}
Add-TB 'EQUIPO VIS' ($XV+$CW-15-700) $BAR_Y 700 $BAR_H 'EQUIPO VISITANTE' 'Bold' 40 'Right' '#FFFFFFFF'
Add-TB 'EQUIPO LOC' ($XL+15) $BAR_Y 700 $BAR_H 'EQUIPO LOCAL' 'Bold' 40 'Left' '#FFFFFFFF'
Add-TB 'CABECERA VIS 1' ($XV+$CW-15-$wVis) $HDR_Y $wVis $HDR_H 'VISITANTE' 'Bold' 38 'Right' '#FF000000'
Add-TB 'CABECERA VIS'   ($XV+$CW-15-$bV-14-$wRank) $HDR_Y $wRank $HDR_H 'RANKING' 'Thin' 38 'Right' '#FF000000'
Add-TB 'CABECERA LOC 1' ($XL+15+$bR+14) $HDR_Y $wLoc $HDR_H 'LOCAL' 'Bold' 38 'Left' '#FF000000'
Add-TB 'CABECERA LOC'   ($XL+15) $HDR_Y $wRank $HDR_H 'RANKING' 'Thin' 38 'Left' '#FF000000'

# ------------------------------------------------------------- escala global (el grafismo ocupa menos para no pisar otros)
$K = 0.765; $CX = 960; $CY = 540
foreach ($b in $tb) {
    $b.X = [Math]::Round($CX + ($b.X-$CX)*$K,2); $b.Y = [Math]::Round($CY + ($b.Y-$CY)*$K + $DY,2)
    $b.W = [Math]::Round($b.W*$K,2); $b.H = [Math]::Round($b.H*$K,2); $b.Size = [Math]::Round($b.Size*$K,2)
}
foreach ($i in $im) {
    $i.X = [Math]::Round($CX + ($i.X-$CX)*$K,2); $i.Y = [Math]::Round($CY + ($i.Y-$CY)*$K + $DY,2); $i.S = [Math]::Round($i.S*$K,2)
}

function Esc($s) { [Security.SecurityElement]::Escape($s) }

# ------------------------------------------------------------- fotogramas
$folder = [guid]::NewGuid().ToString(); $folderImg = [guid]::NewGuid().ToString()
$tmpDir = Join-Path ([IO.Path]::GetTempPath()) "gt_$NAME"
if (Test-Path $tmpDir) { Remove-Item $tmpDir -Recurse -Force }
New-Item -ItemType Directory $tmpDir | Out-Null
$frames = @()
for ($k=0; $k -lt $NF; $k++) {
    $bmp = Draw-Frame ($k / $FPS)
    $guid = [guid]::NewGuid().ToString()
    $bmp.Save((Join-Path $tmpDir $guid),[Drawing.Imaging.ImageFormat]::Png); $bmp.Dispose()
    $frames += [pscustomobject]@{ Guid=$guid; Name = "$folder\${NAME}_{0:D5}.png" -f $k }
    if ($k % 40 -eq 0) { Write-Host "fotograma $k/$NF" }
}
$phGuid = [guid]::NewGuid().ToString(); $phName = "$folderImg\FOTO.png"
$ph.Save((Join-Path $tmpDir $phGuid),[Drawing.Imaging.ImageFormat]::Png)

# ------------------------------------------------------------- document.xml
$sb = New-Object Text.StringBuilder
foreach ($i in $im) {
    [void]$sb.AppendLine("        <Image Name=`"$($i.Name)`" Dimensions=`"$($i.S),$($i.S),0`" Location=`"$($i.X),$($i.Y),0`">")
    [void]$sb.AppendLine('          <Image.Bitmap>')
    [void]$sb.AppendLine("            <Bitmap Source=`"$phName`" />")
    [void]$sb.AppendLine('          </Image.Bitmap>')
    [void]$sb.AppendLine('        </Image>')
}
foreach ($b in $tb) {
    $attr = "Name=`"$($b.Name)`" Dimensions=`"$($b.W),$($b.H),0`" Location=`"$($b.X),$($b.Y),0`" Text=`"$(Esc $b.Text)`" FontFamily=`"Ciutadella`" FontWeight=`"$($b.Weight)`" FontSize=`"$($b.Size)`""
    if ($b.Align -ne 'Left') { $attr += " TextAlign=`"$($b.Align)`"" }
    $attr += ' VerticalAlign="Center"'
    if ($b.Name -match '^EQUIPO |NOM$') { $attr += ' AutoSize="Shrink" TextWordWrapping="NoWrap"' }   # nombre largo: una sola linea, reduce el texto para caber
    [void]$sb.AppendLine("        <TextBlock $attr>")
    [void]$sb.AppendLine("          <TextBlock.Fill>`r`n            <Brush Color=`"$($b.Fill)`" />`r`n          </TextBlock.Fill>")
    [void]$sb.AppendLine("          <TextBlock.Stroke>`r`n            <Brush Color=`"#FFFFFFFF`" />`r`n          </TextBlock.Stroke>")
    [void]$sb.AppendLine('        </TextBlock>')
}
$INTERP = 'Interpolation="CubicEasingInOut"'
$anim = New-Object Text.StringBuilder
function A($s) { [void]$anim.AppendLine("      $s") }
A "<Reveal Object=`"CABECERA LOC`" Delay=`"0.7`" Duration=`"0.5`" $INTERP Direction=`"Right`" />"
A "<Reveal Object=`"CABECERA LOC 1`" Delay=`"0.7`" Duration=`"0.5`" $INTERP Direction=`"Right`" />"
A "<Reveal Object=`"CABECERA VIS`" Delay=`"0.7`" Duration=`"0.5`" $INTERP Direction=`"Right`" />"
A "<Reveal Object=`"CABECERA VIS 1`" Delay=`"0.7`" Duration=`"0.5`" $INTERP Direction=`"Right`" />"
A "<Reveal Object=`"EQUIPO LOC`" Delay=`"1.05`" Duration=`"0.3`" $INTERP />"
A "<Reveal Object=`"EQUIPO VIS`" Delay=`"1.05`" Duration=`"0.3`" $INTERP Direction=`"Right`" />"
for ($gi=1; $gi -le 4; $gi++) {
    $d = [Math]::Round(1.9 + 0.56*($gi-1),2)
    A "<Fade Object=`"CAT LOC $gi`" Delay=`"$d`" Duration=`"0.4`" $INTERP />"
    A "<Fade Object=`"CAT VIS $gi`" Delay=`"$d`" Duration=`"0.4`" $INTERP />"
    foreach ($p in 'L','V') { for ($r=0; $r -lt 3; $r++) {
        $n = '{0}{1:D2}' -f $p,(($gi-1)*3+$r+1); $dd = [Math]::Round($d + 0.14*($r+1),2)
        $dp = [Math]::Round(4.6 + 0.1*(($gi-1)*3+$r),2)   # fotos al final, con la tabla ya construida
        A "<Fade Object=`"$n NOM`" Delay=`"$dd`" Duration=`"0.4`" $INTERP />"
        A "<Fade Object=`"$n VAL`" Delay=`"$dd`" Duration=`"0.4`" $INTERP />"
        A "<Fade Object=`"$n FOTO`" Delay=`"$dp`" Duration=`"0.5`" $INTERP />"
    } }
}
A "<ImageSequence Object=`"NO TOCAR`" Duration=`"$DUR`" />"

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
$($sb.ToString().TrimEnd())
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
[void]$res.Append("</resource><resource filename=`"$phName`"><source guid=`"$phGuid`">$phName</source></resource></resources>")
$ct = New-Object Text.StringBuilder
[void]$ct.Append('<?xml version="1.0" encoding="utf-8"?><Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="xml" ContentType="text/xml" /><Default Extension="png" ContentType="image/png" />')
foreach ($f in $frames) { [void]$ct.Append("<Override PartName=`"/$($f.Guid)`" ContentType=`"application/octet-stream`" />") }
[void]$ct.Append("<Override PartName=`"/$phGuid`" ContentType=`"application/octet-stream`" /></Types>")

# ------------------------------------------------------------- vista previa y miniatura
function Draw-Text($g,$b) {
    $w = switch ($b.Weight) { 'Bold' {'Ciutadella Bold'} 'Thin' {'Ciutadella Light'} default {'Ciutadella Medium'} }
    $font = [Drawing.Font]::new($w,[float]$b.Size,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
    $sf = New-Object Drawing.StringFormat; $sf.LineAlignment = 'Center'; $sf.FormatFlags = 'NoWrap'
    $sf.Alignment = switch ($b.Align) { 'Center' {'Center'} 'Right' {'Far'} default {'Near'} }
    $br = Brush ([Drawing.ColorTranslator]::FromHtml('#' + $b.Fill.Substring(3)))
    $g.DrawString($b.Text,$font,$br,[Drawing.RectangleF]::new($b.X,$b.Y,$b.W,$b.H),$sf); $br.Dispose(); $font.Dispose()
}
$final = Draw-Frame 6
$fg = [Drawing.Graphics]::FromImage($final); $fg.TextRenderingHint = 'AntiAliasGridFit'; $fg.InterpolationMode = 'HighQualityBicubic'
foreach ($i in $im) { $fg.DrawImage($ph,$i.X,$i.Y,$i.S,$i.S) }
foreach ($b in $tb) { Draw-Text $fg $b }; $fg.Dispose()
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
[void][IO.Compression.ZipFileExtensions]::CreateEntryFromFile($zip,(Join-Path $tmpDir $phGuid),$phGuid,'Optimal')
$zip.Dispose()
Remove-Item $tmpDir -Recurse -Force
Write-Host "OK -> $zipPath ($([Math]::Round((Get-Item $zipPath).Length/1MB,1)) MB)"
