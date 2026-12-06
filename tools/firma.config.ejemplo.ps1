# Copia este archivo a firma.config.ps1 (ignorado por git; no subas contrasenas) y deja SOLO una de las dos opciones.

# Opcion A: certificado en un archivo .pfx
# $env:FIRMA_PFX  = 'C:\ruta\certificado_firma_codigo.pfx'
# $env:FIRMA_PASS = 'contrasena'

# Opcion B: certificado instalado en Windows o en un token USB / HSM (los emitidos desde 2023 suelen ir en token).
# La huella se ve con:  Get-ChildItem Cert:\CurrentUser\My -CodeSigningCert | Select Subject,Thumbprint
# $env:FIRMA_HUELLA = 'HUELLA_SHA1_DEL_CERTIFICADO'

# Sello de tiempo (opcional; el de la propia entidad certificadora si lo indica)
# $env:FIRMA_TSA = 'http://timestamp.digicert.com'
