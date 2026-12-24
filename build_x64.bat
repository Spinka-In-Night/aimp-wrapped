@echo off
setlocal
chcp 65001 >nul

set "ROOT=%~dp0"
if "%ROOT:~-1%"=="\" set "ROOT=%ROOT:~0,-1%"

if not exist "%ROOT%\sdk\Sources\Cpp\apiPlugin.h" (
    echo [ERROR] AIMP SDK headers not found in "%ROOT%\sdk\Sources\Cpp\"
    echo Run setup_deps.ps1 first or extract AIMP SDK v5.40 into sdk\
    exit /b 1
)
if not exist "%ROOT%\third_party\sqlite\sqlite3.c" (
    echo [ERROR] SQLite3 amalgamation not found in "%ROOT%\third_party\sqlite\"
    echo Run setup_deps.ps1 first or extract sqlite3.c and sqlite3.h into third_party\sqlite\
    exit /b 1
)

where cl >nul 2>&1
if not errorlevel 1 goto :have_cl

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] Visual Studio / MSVC x64 Build Tools not found.
    exit /b 1
)
set "VSINSTALL="
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    set "VSINSTALL=%%i"
)
if "%VSINSTALL%"=="" (
    echo [ERROR] Could not locate Visual Studio installation with C++ x64 tools.
    exit /b 1
)
call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 exit /b 1

:have_cl

set "OUT=%ROOT%\build\x64"
if not exist "%OUT%" mkdir "%OUT%"

if not exist "%OUT%\sqlite3.obj" (
    echo Compiling sqlite3.c...
    cl /nologo /c /O2 /MT /DNDEBUG /DSQLITE_THREADSAFE=1 /I"%ROOT%\third_party\sqlite" "%ROOT%\third_party\sqlite\sqlite3.c" /Fo"%OUT%\sqlite3.obj"
    if errorlevel 1 exit /b 1
)

echo Compiling C++ sources and linking aimp_music_recap.dll...
cl /nologo /std:c++17 /utf-8 /O2 /MT /W4 /EHsc /DNDEBUG /DUNICODE /D_UNICODE /DNOMINMAX ^
   /I"%ROOT%\sdk\Sources\Cpp" ^
   /I"%ROOT%\third_party\sqlite" ^
   /I"%ROOT%\src" ^
   "%ROOT%\src\plugin.cpp" ^
   "%ROOT%\src\history_store.cpp" ^
   "%ROOT%\src\report_generator.cpp" ^
   "%OUT%\sqlite3.obj" ^
   /Fe"%OUT%\aimp_music_recap.dll" ^
   /Fo"%OUT%\\" ^
   /link /DLL /DEF:"%ROOT%\src\aimp_wrapped.def" /MACHINE:X64 ^
   user32.lib shell32.lib ole32.lib advapi32.lib
if errorlevel 1 exit /b 1

echo === DUMPBIN HEADERS / EXPORTS / DEPENDENTS ===
dumpbin /headers "%OUT%\aimp_music_recap.dll" | findstr /i "machine DLL"
dumpbin /exports "%OUT%\aimp_music_recap.dll"
dumpbin /dependents "%OUT%\aimp_music_recap.dll"
