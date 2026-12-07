# Historial de versiones

Formato de versión: MAYOR.MENOR.PARCHE (la versión se define en `version.h`).

## 2.3.8
- Grafismos 10_ESTADISTICAS y 11_RANKINGS más abajo (92 y 63 px) para no pisar los logotipos y otros grafismos de la parte superior. No llegan con la actualización automática: hay que copiar los .gtzip o usar el instalador.
- Fotos y escudos: si no se puede escribir en la carpeta del programa se guardan en C:\ProgramData\DATOS FEB y se avisa en el registro. Antes todos los jugadores salían "sin foto" y vMix respondía "Formato de la imagen no válido".
- El registro explica por qué falta cada foto (descarga o guardado), no se envían a vMix imágenes que no existen y avisa si vMix está en otro ordenador.
- Corregida la instalación de la tipografía desde la carpeta fuentes (rutas mal escritas).

## 2.3.7
- El desplegable del año incorpora el año nuevo en **enero** (antes en agosto): la lista empieza en el año natural en curso y baja hasta 2015.

## 2.3.6
- El desplegable del año ya no muestra el año futuro: empieza en el de la temporada en curso (2026 hasta julio de 2027; en agosto de 2027 pasa a 2027, etc.).
- La ficha que se abre por defecto es INICIALIZAR DATOS, que es lo primero que hay que hacer.

## 2.3.5
- Botón "Ir a la web" a la derecha de la fila de ayuda: abre en el navegador la página de resultados del año elegido. El texto de ayuda se acorta a "Localízala en:".

## 2.3.4
- Junto a la URL del partido, indicación de dónde localizarla (https://www.feb.es/competiciones/resultados/primerafeb/1/, enlace clicable) seguida de un desplegable con el año, que completa la dirección (…/primerafeb/1/2026). Por defecto, el año de la temporada en curso.

## 2.3.3
- Al cerrar el programa se borran todos los datos, incluida la URL del partido y toda la configuración (IP y puerto de vMix, entradas, nombres de campos, tema): el siguiente arranque empieza desde cero y sin URL.

## 2.3.2
- Instalador `DATOSFEB_Setup.exe` (Inno Setup): instala en C:\Program Files\DATOS FEB (con permiso de escritura para los usuarios) con carpetas grafismos, fotos y escudos, acceso directo y desinstalador. Se crea con `tools\crear_instalador.ps1`.
- Menos avisos de antivirus: manifiesto, datos de empresa y copyright en el exe, CRT estático y endurecimiento de compilación. Scripts de firma digital (`tools\firmar.ps1`); si el programa está firmado, solo instala actualizaciones firmadas.

## 2.3.1
- La barra de menú (Acerca de) ahora también es oscura en modo oscuro.

## 2.3.0
- Partidos en directo: si la ficha estática no trae jugadores ni parciales (partido en juego), la app lee las estadísticas en vivo de la FEB (la misma API de solo lectura que usa la pestaña Directo de la web, con el token público de la propia página). Quintetos, rankings, estadísticas y parciales por cuarto funcionan durante el partido. El quinteto inicial se deduce de las sustituciones de entrada al comienzo del cuarto 1.
- Los botones Enviar (quinteto, rankings, estadísticas) y INICIALIZAR DATOS leen la web en el momento de pulsarlos. Nueva casilla "Si está en juego, actualizar cada 10 s": si el partido está en directo se relee cada 10 s (y se reenvía a vMix si "Enviar a vMix al leer" está activo). El título de la ventana muestra EN DIRECTO con el cuarto y el reloj.
- La actualización cada 10 s en directo funciona en todas las pestañas (también PARCIALES, que muestra el cuarto en juego, e INICIALIZAR DATOS). La jornada se busca una sola vez.
- PARCIALES se rellena solo desde la web: cada lectura (y cada 10 s en directo) guarda los cuartos ya terminados y, con "Enviar a vMix al leer" activo, reenvía el grafismo. Al cambiar de partido se borran los parciales del anterior.
- En directo, con "Enviar a vMix al leer" activo, cada 10 s se reenvían ESTADÍSTICAS, RANKINGS y PARCIALES aunque su pestaña no sea la abierta (antes solo se enviaba la pestaña activa).
- Una ficha sin tablas de jugadores ya no es un error: INICIALIZAR DATOS y PARCIALES siguen funcionando.
- 10_ESTADISTICAS: los nombres de equipo (EQUIPO LOC/VIS) son ahora más estrechos (360 px en vez de 430) para dejar más separación con el marcador; los nombres largos se reducen para caber.
- Nuevo menú "Acerca de": autor (Arpamedia Broadcast Service, S.L.), web https://www.arpamedia.es y licencia (distribución libre, sin modificación ni venta; también en el archivo LICENSE).
- Actualizaciones automáticas: al arrancar y cada 30 min el programa mira la carpeta de Drive donde se publica DATOSFEB.exe (sin versión en el nombre). Si el exe de Drive es más reciente muestra, arriba a la derecha, el botón naranja "Nueva versión X.Y.Z"; al pulsarlo instala el exe ya descargado, comprueba que es DATOS FEB con esa versión, se sustituye a sí mismo y se reinicia conservando la URL y los parciales del partido.

## 2.2.0
- Nueva primera pestaña INICIALIZAR DATOS: lee todos los grafismos del proyecto de vMix y rellena el nombre de cada equipo (EQUIPO LOC/VIS, NOMB EQUI..., o campos que pongan EQUIPO LOCAL/EQUIPO VISITANTE) y el escudo donde haya campos ESCUDO LOC/VIS (p. ej. MATCH ID). Los escudos se bajan de la web a la carpeta escudos y se borran al cerrar.
- INICIALIZAR DATOS también rellena pabellón, ciudad, número de jornada (se busca en el calendario de la FEB), fecha, hora, liga y temporada en cualquier grafismo con campos de ese nombre (MATCH ID: PABELLON-CIUDAD, NUMERO JORNADA).
- Los splash de arranque y de cierre usan la paleta (gris #232427, naranja #FF6B00) y la tipografía Ciutadella de los grafismos.
- Al arrancar, si el equipo no tiene la tipografía Ciutadella la instala desde la carpeta fuentes (solo para el usuario actual, sin permisos de administrador). Las fuentes no se suben al repositorio (licencia Emtype).

## 2.1.0
- Nueva pestaña PARCIALES (justo después de QUINTETOS) para el grafismo 09_PUNTOS_CUARTOS: al acabar cada cuarto lee la web, guarda los puntos de ese cuarto de cada equipo (se conservan en datosfeb.ini) y envía el grafismo con los cuartos y el total acumulados. Botón Reiniciar para un partido nuevo.
- Al cerrar la app aparece una barra de limpieza: borra las fotos de jugadores (carpeta fotos), los parciales guardados, la URL del partido y el archivo de pruebas, para que no quede nada residual en el siguiente partido. Reiniciar parciales también actualiza el grafismo.

## 2.0.0
- La aplicación pasa a llamarse **DATOS FEB** (datosfeb.exe), con pestañas: QUINTETOS, RANKINGS y ESTADÍSTICAS.
- Nueva pestaña RANKINGS: los 3 mejores por equipo en puntos, rebotes, asistencias y faltas, con foto del jugador (carpeta `fotos`) y nuevo grafismo `11_RANKINGS.gtzip` (`tools/gen_rankings.ps1`).
- Estadísticas separadas de quintetos en su propia pestaña; los porcentajes ya no se truncan: se muestran con los decimales de la web (p. ej. 54,8%).
- Rankings animado fila a fila y las fotos entran después, con la tabla ya construida (11_RANKINGS, 6,4 s). Interfaz con la paleta (naranja #FF6B00, gris #232427, #F1F1EF) y la tipografía Ciutadella de los grafismos.

## 1.4.0
- Nuevo grafismo `10_ESTADISTICAS.gtzip` (carpeta `grafismos`): estadísticas de equipo (puntos, TC, T2, T3, TL, rebotes, asistencias, robos, pérdidas, tapones, faltas, valoración) en la línea gráfica de la serie, con la misma animación.
- Nuevo botón "3. Enviar estadísticas" y selector de entrada propio. Los datos salen de la fila de totales de las tablas de la ficha, el marcador y los parciales por cuarto.
- `tools/gen_estadisticas.ps1` regenera el .gtzip.

## 1.3.0
- Modo oscuro / modo claro con botón en la ventana (barra de título incluida). Por defecto sigue el tema de Windows y se recuerda en quintetos.ini.

## 1.2.1
- Corregido: con vMix real fallaba "No se pudo leer el proyecto (XML)". vMix envía un saludo al conectar que se confundía con la respuesta a los comandos.

## 1.2.0
- Logo de baloncesto + emisión (splash) e icono de la aplicación (ventana, barra de tareas y .exe).

## 1.1.0
- Selección de entrada de vMix: nombre, número, lista detectada o **todas las entradas** que contengan el grafismo.
- Botón "Detectar" que lista las entradas del proyecto vMix que tienen los campos del grafismo.
- Splash screen con barra de carga.
- Versión visible en splash, título de ventana y propiedades del .exe.

## 1.0.0
- Lectura del quinteto inicial desde la web de la FEB (columna I = `*`).
- Envío por TCP (puerto 8099) a los textos del GT Title en vMix.


