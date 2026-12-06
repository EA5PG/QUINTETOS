@echo off
setlocal
set "VS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
rem Salida: datosfeb.exe (o el nombre que se pase como 1er parametro)
set "OUT=%~1"
if "%OUT%"=="" set "OUT=datosfeb.exe"
rc /nologo datosfeb.rc || exit /b 1
rem /MT: CRT enlazado estaticamente (sin dependencias de VC++ Redistributable); /guard:cf + ASLR/DEP = endurecimiento estandar
cl /nologo /EHsc /O2 /W3 /MT /guard:cf /std:c++17 /utf-8 /DUNICODE /D_UNICODE datosfeb.cpp datosfeb.res /Fe:%OUT% /link /SUBSYSTEM:WINDOWS /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /guard:cf
del datosfeb.obj datosfeb.res 2>nul
