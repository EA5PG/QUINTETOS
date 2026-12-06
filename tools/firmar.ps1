# Firma digitalmente (Authenticode) uno o varios archivos con un certificado de FIRMA DE CODIGO ("Code Signing").
# Es lo unico que hace que Windows/SmartScreen y los antivirus confien en el programa. Ojo: el certificado tiene que ser de tipo
# "firma de codigo" emitido por una CA publica reconocida por Microsoft; un certificado de representante / firma de documentos
# (p. ej. FNMT "Representante de persona juridica") NO sirve y este script lo rechaza.
#
# Configuracion (una vez): copia tools\firma.config.ejemplo.ps1 a tools\firma.config.ps1 (esta ignorado por git) y rellena los datos,
# o define las variables de entorno:
#   certificado en archivo .pfx : $env:FIRMA_PFX, $env:FIRMA_PASS
#   certificado instalado / token USB / HSM : $env:FIRMA_HUELLA (huella SHA1 del certificado; el token pedira su PIN)
#   opcional: $env:FIRMA_TSA (sello de tiempo; por defecto DigiCert)
# Uso: .\tools\firmar.ps1 .\datosfeb.exe [otro.exe ...]
param([Parameter(Mandatory, ValueFromRemainingArguments)][string[]]$Archivos)
$ErrorActionPreference = 'Stop'
$cfg = Join-Path $PSScriptRoot 'firma.config.ps1'
if (Test-Path $cfg) { . $cfg }
$st = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin\*\x64\signtool.exe" -ErrorAction SilentlyContinue | Sort-Object FullName | Select-Object -Last 1
if (-not $st) { throw 'No se encuentra signtool.exe (instala el Windows SDK).' }
$tsa = if ($env:FIRMA_TSA) { $env:FIRMA_TSA } else { 'http://timestamp.digicert.com' }
$a = @('sign', '/fd', 'SHA256', '/td', 'SHA256', '/tr', $tsa, '/d', 'DATOS FEB', '/du', 'https://www.arpamedia.es')
$cert = $null
if ($env:FIRMA_PFX) {
    $cert = New-Object Security.Cryptography.X509Certificates.X509Certificate2($env:FIRMA_PFX, $env:FIRMA_PASS)
    $a += @('/f', $env:FIRMA_PFX); if ($env:FIRMA_PASS) { $a += @('/p', $env:FIRMA_PASS) }
} elseif ($env:FIRMA_HUELLA) {
    $cert = Get-ChildItem Cert:\CurrentUser\My, Cert:\LocalMachine\My -ErrorAction SilentlyContinue | Where-Object Thumbprint -eq $env:FIRMA_HUELLA | Select-Object -First 1
    $a += @('/sha1', $env:FIRMA_HUELLA)
} else { throw 'Falta el certificado: define FIRMA_PFX (+FIRMA_PASS) o FIRMA_HUELLA (ver tools\firma.config.ejemplo.ps1).' }
if ($cert) {
    $ok = $cert.Extensions | Where-Object { $_ -is [Security.Cryptography.X509Certificates.X509EnhancedKeyUsageExtension] } | ForEach-Object { $_.EnhancedKeyUsages } | Where-Object { $_.Value -eq '1.3.6.1.5.5.7.3.3' }
    if (-not $ok) { throw "El certificado '$($cert.Subject)' no es de firma de codigo (le falta el uso 'Firma de codigo'). Hace falta un certificado Code Signing." }
    "Firmando con: $($cert.Subject) (caduca $($cert.NotAfter.ToString('yyyy-MM-dd')))"
}
foreach ($f in $Archivos) { & $st.FullName @a $f; if ($LASTEXITCODE) { throw "Fallo al firmar $f" }; & $st.FullName verify /pa $f; if ($LASTEXITCODE) { throw "La firma de $f no es valida/confiable" } }
