# DATOS FEB

Lee la página de un partido de la FEB y envía quintetos, parciales, estadísticas y rankings a los títulos GT de vMix (API TCP, puerto 8099).
Creado por **Arpamedia Broadcast Service, S.L.** · https://www.arpamedia.es · Licencia: ver [LICENSE](LICENSE) (distribución libre, sin modificación ni venta).

## Instalación
Ejecuta `DATOSFEB_Setup.exe`. Se instala en `C:\Program Files\DATOS FEB` (pide permisos de administrador) con esta estructura:

```
DATOS FEB\
  DATOSFEB.exe          el programa (se actualiza solo desde el botón "Nueva versión")
  grafismos\            los GT Title (.gtzip) para cargar en vMix
  fotos\  escudos\      se rellenan durante el partido y se vacían al cerrar
  fuentes\              (opcional) tipografía Ciutadella
  LICENSE  CHANGELOG.md  unins000.exe
```
La carpeta de instalación queda con permiso de escritura para los usuarios (el programa guarda ahí su configuración, fotos y escudos, y se actualiza solo). Crea acceso directo en el menú Inicio (y en el escritorio, si se marca) y una entrada en "Aplicaciones instaladas" para desinstalarlo.
La tipografía Ciutadella tiene licencia propia y no va en el instalador por defecto: copia su carpeta `fuentes` junto al programa y se instalará sola al arrancar.

## Crear el instalador (equipo de desarrollo)
Requisitos: MSVC Build Tools 2022, Inno Setup 6 (`winget install JRSoftware.InnoSetup`) y, para firmar, el Windows SDK.
```powershell
.\tools\crear_instalador.ps1            # compila y genera release\DATOSFEB_Setup.exe y release\DATOSFEB.exe
.\tools\crear_instalador.ps1 -Firmar    # además firma el exe y el instalador (ver abajo)
```
`release\DATOSFEB.exe` es el archivo que se sube a la carpeta de Drive para las actualizaciones automáticas; `release\DATOSFEB_Setup.exe` es el que se publica en la web.
Para sacar una versión nueva: cambia los números en `version.h`, anótalo en `CHANGELOG.md` y ejecuta el script. Al terminar **copia `DATOSFEB.exe` a la carpeta de Drive automáticamente** (`tools\publicar_drive.ps1`, vía Google Drive para escritorio en `G:\Mi unidad\DATOS FEB`) y comprueba que la descarga pública es idéntica; así los usuarios reciben el botón "Nueva versión". Con `-NoPublicar` no se sube.

## Antivirus y confianza
Un programa nuevo y sin firmar que lee la web, abre conexiones de red y se actualiza descargando un exe es muy propenso a falsos positivos (p. ej. Avast "Evo-gen"). Lo que de verdad lo resuelve:
1. **Firma digital (Authenticode)** con un certificado de **firma de código (Code Signing)** emitido a nombre de la empresa por una CA pública (OV/EV, o Azure Trusted Signing). Un certificado de representante / firma de documentos (p. ej. FNMT) no sirve. Configuración: copia `tools\firma.config.ejemplo.ps1` a `tools\firma.config.ps1` y rellénalo (huella del certificado/token o .pfx); después `.\tools\crear_instalador.ps1 -Firmar`. El programa, si está firmado, solo acepta actualizaciones también firmadas.
2. **Informar del falso positivo** a cada antivirus con el archivo ya firmado: Avast https://www.avast.com/false-positive-file-form.php · Microsoft https://www.microsoft.com/en-us/wdsi/filesubmission
3. Publicar siempre el mismo instalador desde una web con HTTPS y mantener el nombre de archivo y el firmante: la reputación (SmartScreen/Avast) se acumula con las descargas.
