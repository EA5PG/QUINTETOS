@echo off
setlocal
set "VS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
rc /nologo datosfeb.rc || exit /b 1
cl /nologo /EHsc /O2 /W3 /std:c++17 /utf-8 /DUNICODE /D_UNICODE datosfeb.cpp datosfeb.res /Fe:datosfeb.exe /link /SUBSYSTEM:WINDOWS
del datosfeb.obj datosfeb.res 2>nul
