@echo off
setlocal
set "VS=C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools"
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
rc /nologo quintetos.rc || exit /b 1
cl /nologo /EHsc /O2 /W3 /std:c++17 /utf-8 /DUNICODE /D_UNICODE quintetos.cpp quintetos.res /Fe:quintetos.exe /link /SUBSYSTEM:WINDOWS
del quintetos.obj quintetos.res 2>nul
