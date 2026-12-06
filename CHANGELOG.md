# Historial de versiones

Formato de versión: MAYOR.MENOR.PARCHE (la versión se define en `version.h`).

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
