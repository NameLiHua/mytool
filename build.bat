@echo off
setlocal
set "VCVARS=C:\Program Files (x86)\Microsoft Visual Studio\2017\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" goto novc
call "%VCVARS%" >nul
if errorlevel 1 goto fail
cd /d "%~dp0"
if not exist build mkdir build
if not exist dist mkdir dist
pushd src
rc /nologo /fo ..\build\app.res app.rc
if errorlevel 1 goto failpop
popd
cl /nologo /std:c++17 /O2 /MT /W3 /EHsc /utf-8 /DUNICODE /D_UNICODE /Fo:build\ /Fe:dist\MyLauncher.exe src\*.cpp build\app.res /link /SUBSYSTEM:WINDOWS /MACHINE:X64 /MANIFEST:NO /OPT:REF /OPT:ICF /INCREMENTAL:NO user32.lib gdi32.lib gdiplus.lib shell32.lib shlwapi.lib advapi32.lib ole32.lib oleaut32.lib uuid.lib comctl32.lib dwmapi.lib msimg32.lib version.lib psapi.lib imm32.lib
if errorlevel 1 goto fail
exit /b 0
:novc
echo vcvars64.bat not found
exit /b 1
:failpop
popd
:fail
exit /b 1